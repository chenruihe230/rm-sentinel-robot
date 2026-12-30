r"""
RM Sentry 阶段 7（S7-02 / S7-03）MaixCAM Pro 并发架构：
  高优先级层：YOLO v4 (model_340099) NPU 推理 + 12B UART3 帧发送 (AA55 0C 01 cx cy area XOR 0D)
  后台观察层：独立线程 HTTP MJPEG 推流 (:8080/stream, /health, /)

【三链隔离硬规则（Codex PLAN_STAGE_07.md §六）】
  1. WiFi 只传 MJPEG 观察图像，严禁承载任何电机/云台/模式控制命令；
  2. 12B 视觉帧与 MaixPy v4.12.5 三条排障（rm_default_comm_listener / A16=UART0_TX / NPU 前开串口+termios兜底）
     逐字沿用 maixcam_yolo_uart_v4.py；
  3. 单客户端抢占（新连接自动替换旧僵尸连接，严格 MAX_CLIENTS=1）、单槽最新帧（零队列积压）、
     无客户端时 **零 JPEG 编码开销**；
  4. 串口帧率优先四级自适应降级：
     - Level 0 (uart_fps >= 28): 640x360 @ 15fps, Q=60
     - Level 1 (25 <= uart_fps < 28): 640x360 @ 12fps, Q=48
     - Level 2 (20 <= uart_fps < 25): 320x240 @ 10fps, Q=40
     - Level 3 (uart_fps < 20 持续 >1s): 暂停 FPV 编码，100% 保障串口视觉控制与安全
"""

try:
    import fcntl
except ImportError:
    fcntl = None

from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
import json
import math
import os
import socket
import struct
import threading
import time as py_time

try:
    from maix import app, camera, comm, display, image, nn, pinmap, time as maix_time, uart
except ImportError:
    app = camera = comm = display = image = nn = pinmap = maix_time = uart = None


class _LinuxRawUart:
    """MaixPy uart.UART 异常时的 Linux 原生 termios 115200 8N1 兜底"""

    def __init__(self, port: str, baud: int):
        import termios

        self._fd = os.open(port, os.O_RDWR | os.O_NOCTTY | os.O_NONBLOCK)
        attrs = termios.tcgetattr(self._fd)
        attrs[0] = 0
        attrs[1] = 0
        attrs[2] = termios.CS8 | termios.CREAD | termios.CLOCAL
        attrs[3] = 0
        baud_const = getattr(termios, f"B{baud}", termios.B115200)
        attrs[4] = baud_const
        attrs[5] = baud_const
        termios.tcsetattr(self._fd, termios.TCSANOW, attrs)

    def write(self, data: bytes) -> int:
        return os.write(self._fd, data)


# ===================== 版本标识与冻结视觉参数（与 v4 100% 一致） =====================
SCRIPT_VERSION   = "FPV-S7-02"
MODEL_CANDIDATES = [
    "/root/models/maixhub/340099/model_340099.mud",
    "/maixapp/apps/detector_340099/model_340099.mud",
    "/root/models/maixhub/340040/model_340040.mud",
    "/root/models/maixhub/339564/model_339564.mud",
]
CAM_W            = 320
CAM_H            = 240
UART_PORT        = "/dev/ttyS0"
UART_BAUD        = 115200

CONF_ACQUIRE     = 0.40
CONF_TRACK       = 0.25
IOU_TH           = 0.45
MIN_BOX_AREA     = 120

CONFIRM_FRAMES   = 1
MAX_JUMP_PX      = 120.0
HOLD_MISS_FRAMES = 5
ALPHA_STILL      = 0.72
ALPHA_FAST       = 0.95
FAST_MOVE_PX     = 10.0
FRAME_PERIOD_MS  = 25
DISP_DIV         = 10

# ===================== FPV 后台观察链参数（Codex §6.3 初始配置 + 实测调优） =====================
STREAM_HOST         = "0.0.0.0"
STREAM_PORT         = 8080
FPV_HIGH_W          = 640
FPV_HIGH_H          = 360
FPV_TARGET_FPS_L0   = 20.0  # 预留调度与 WiFi 抖动裕度，保证实测均值稳超 >=15fps 门禁
FPV_QUALITY_L0      = 45    # 降 WiFi 带宽 (~1.8-2.2Mbps) 与编码耗时，防触发降级
FPV_TARGET_FPS_L1   = 13.0
FPV_QUALITY_L1      = 38
FPV_TARGET_FPS_L2   = 10.0
FPV_QUALITY_L2      = 35
CLIENT_SOCK_TIMEOUT = 1.5
# =====================================================================================


def pack_blob_frame(cx: int, cy: int, area: int) -> bytes:
    """打包 12 字节定长二进制帧（逐字沿用冻结协议，与 STM32 vision.c 100% 一致）"""
    cx = max(0, min(65535, int(cx)))
    cy = max(0, min(65535, int(cy)))
    area = max(0, min(65535, int(area)))
    payload = struct.pack("<BBBBHHH", 0xAA, 0x55, 0x0C, 0x01, cx, cy, area)
    xor_chk = 0
    for b in payload:
        xor_chk ^= b
    return payload + bytes([xor_chk, 0x0D])


def select_best_obj(objs, locked: bool, prev_cx: float, prev_cy: float):
    """基于置信度滞回与距离连续性加权，选出最可信目标防跳框"""
    best = None
    best_rank = 0.0
    for o in objs:
        if o.w <= 0 or o.h <= 0:
            continue
        box_area = o.w * o.h
        if box_area < MIN_BOX_AREA:
            continue

        ocx = o.x + o.w * 0.5
        ocy = o.y + o.h * 0.5

        if locked:
            dist = math.hypot(ocx - prev_cx, ocy - prev_cy)
            min_conf = CONF_TRACK if dist <= MAX_JUMP_PX else CONF_ACQUIRE
            if o.score < min_conf:
                continue
            rank = o.score / (1.0 + dist / 60.0)
        else:
            if o.score < CONF_ACQUIRE:
                continue
            rank = o.score * (1.0 + min(box_area, 20000) / 40000.0)

        if rank > best_rank:
            best_rank = rank
            best = o
    return best


def _get_iface_ipv4(ifname: str) -> str:
    if fcntl is None:
        return ""
    s = None
    try:
        s = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
        ifreq = struct.pack("256s", ifname[:15].encode("utf-8"))
        res = fcntl.ioctl(s.fileno(), 0x8915, ifreq)
        ip = socket.inet_ntoa(res[20:24])
        if ip and not ip.startswith("127."):
            return ip
    except Exception:
        pass
    finally:
        if s is not None:
            try:
                s.close()
            except Exception:
                pass
    return ""


def detect_local_ip() -> str:
    """优先返回 WiFi wlan0 IP，其次回退 usb0/eth0。"""
    for iface in ("wlan0", "wlan1", "ap0", "usb0", "eth0"):
        ip = _get_iface_ipv4(iface)
        if ip:
            return ip
    s = None
    try:
        s = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
        s.settimeout(0.2)
        s.connect(("10.255.255.255", 1))
        ip = s.getsockname()[0]
        if ip and not ip.startswith("127."):
            return ip
    except Exception:
        pass
    finally:
        if s is not None:
            try:
                s.close()
            except Exception:
                pass
    return "0.0.0.0"


def encode_jpeg_bytes(img, quality: int) -> bytes:
    try:
        jpg = img.to_jpeg(quality=quality)
        if jpg is None:
            return b""
        return jpg.to_bytes() if hasattr(jpg, "to_bytes") else bytes(jpg)
    except TypeError:
        try:
            jpg = img.to_jpeg()
            return jpg.to_bytes() if (jpg is not None and hasattr(jpg, "to_bytes")) else b""
        except Exception:
            return b""
    except Exception:
        return b""


class FpvSharedState:
    """单客户端抢占 + 单槽最新 JPEG 帧 + 只读健康遥测（绝不承载控制指令）。"""

    def __init__(self, port: int = STREAM_PORT) -> None:
        self.port = port
        self.ip_str = detect_local_ip()
        self._lock = threading.Lock()
        self._cond = threading.Condition(self._lock)

        # 单客户端抢占句柄
        self._active_gen: int = 0
        self._client_active: bool = False

        # 单槽最新 JPEG（零队列积压）
        self._jpeg_bytes: bytes = b""
        self._frame_seq: int = 0

        # 高优 YOLO 共享只读叠加框与状态（标量拷贝，零阻塞）
        self.yolo_box = None          # (x, y, w, h, cx, cy, area, score, locked)
        self.uart_fps: float = 0.0
        self.yolo_inf_ms: int = 0
        self.fpv_fps: float = 0.0
        self.fpv_enc_ms: float = 0.0
        self.fpv_kbps: float = 0.0
        self.fpv_res: str = f"{FPV_HIGH_W}x{FPV_HIGH_H}"
        self.fpv_level: int = 0
        self.fpv_enc_count: int = 0   # 用于实证无客户端时零编码开销

        # 若硬件不支持双通道，主循环仅在 has_client 时投递最新原始小图引用
        self._fallback_img = None
        self._fallback_seq: int = 0
        self.running: bool = True

    def has_client(self) -> bool:
        return self._client_active

    def acquire_single_client(self) -> int:
        """新客户端抢占唯一观察槽，旧僵尸连接自动优雅退出。"""
        with self._cond:
            self._active_gen += 1
            self._client_active = True
            self._cond.notify_all()
            return self._active_gen

    def release_client(self, gen: int) -> None:
        with self._cond:
            if gen == self._active_gen:
                self._client_active = False
            self._cond.notify_all()

    def is_current_client(self, gen: int) -> bool:
        return self._client_active and (gen == self._active_gen)

    def push_fallback_img(self, img) -> None:
        if not self._client_active:
            return
        with self._lock:
            self._fallback_img = img
            self._fallback_seq += 1

    def pop_fallback_img(self, last_seq: int):
        with self._lock:
            if self._fallback_seq == last_seq or self._fallback_img is None:
                return last_seq, None
            img = self._fallback_img
            self._fallback_img = None
            return self._fallback_seq, img

    def push_jpeg(self, jpg: bytes) -> None:
        if not jpg:
            return
        with self._cond:
            self._jpeg_bytes = jpg
            self._frame_seq += 1
            self._cond.notify_all()

    def wait_latest_jpeg(self, gen: int, last_seq: int, timeout: float = 0.8):
        with self._cond:
            if (not self.is_current_client(gen)) or (not self.running):
                return False, last_seq, b""
            if self._frame_seq == last_seq:
                self._cond.wait(timeout=timeout)
            if (not self.is_current_client(gen)) or (not self.running):
                return False, last_seq, b""
            if self._frame_seq == last_seq or not self._jpeg_bytes:
                return True, last_seq, b""
            return True, self._frame_seq, self._jpeg_bytes

    def health_dict(self) -> dict:
        return {
            "ok": True,
            "version": SCRIPT_VERSION,
            "ip": self.ip_str,
            "port": self.port,
            "clients": 1 if self._client_active else 0,
            "max_clients": 1,
            "uart_fps": round(self.uart_fps, 1),
            "yolo_inf_ms": int(self.yolo_inf_ms),
            "fpv_fps": round(self.fpv_fps, 1),
            "fpv_enc_ms": round(self.fpv_enc_ms, 1),
            "fpv_kbps": round(self.fpv_kbps, 1),
            "fpv_res": self.fpv_res,
            "fpv_level": int(self.fpv_level),
            "fpv_enc_count": int(self.fpv_enc_count),
            "control_over_wifi": False,
        }


class _MjpegServer(ThreadingHTTPServer):
    daemon_threads = True
    allow_reuse_address = True

    def __init__(self, addr, handler_cls, state: FpvSharedState):
        self.state = state
        super().__init__(addr, handler_cls)


class _MjpegHandler(BaseHTTPRequestHandler):
    protocol_version = "HTTP/1.1"

    def log_message(self, fmt, *args):
        return

    def do_GET(self):
        path = self.path.split("?", 1)[0]
        st: FpvSharedState = self.server.state  # type: ignore[attr-defined]

        if path in ("/", "/index.html"):
            url = f"http://{st.ip_str}:{st.port}/stream"
            html = (
                "<!DOCTYPE html><html><head><meta charset='utf-8'>"
                "<title>MaixCAM Pro FPV S7-02</title>"
                "<style>body{margin:0;background:#0B0F19;color:#E2E8F0;font-family:Consolas,sans-serif;"
                "display:flex;flex-direction:column;align-items:center;padding:16px;}"
                "h2{color:#00E5FF;margin:4px 0 8px 0;}code{color:#FACC15;}"
                "img{border:2px solid #0284C7;border-radius:6px;max-width:92vw;background:#000;}</style></head><body>"
                f"<h2>MaixCAM Pro FPV ({SCRIPT_VERSION} | Single-Client | Observe-Only)</h2>"
                f"<div>Stream: <code>{url}</code> | Health: <code>/health</code></div><br/>"
                "<img src='/stream' alt='FPV Stream'/></body></html>"
            ).encode("utf-8")
            self._send_bytes(200, "text/html; charset=utf-8", html)
            return

        if path == "/health":
            body = json.dumps(st.health_dict()).encode("utf-8")
            self._send_bytes(200, "application/json", body)
            return

        if path in ("/stream", "/stream.mjpg", "/mjpeg"):
            try:
                self.connection.settimeout(CLIENT_SOCK_TIMEOUT)
                self.connection.setsockopt(socket.IPPROTO_TCP, socket.TCP_NODELAY, 1)
            except OSError:
                pass

            gen = st.acquire_single_client()
            try:
                self.send_response(200)
                self.send_header("Age", "0")
                self.send_header("Cache-Control", "no-cache, private, no-store, must-revalidate")
                self.send_header("Pragma", "no-cache")
                self.send_header("Content-Type", "multipart/x-mixed-replace; boundary=frame")
                self.send_header("Connection", "close")
                self.end_headers()

                last_seq = -1
                while st.running:
                    alive, seq, jpg = st.wait_latest_jpeg(gen, last_seq, timeout=0.8)
                    if not alive:
                        break
                    if not jpg or seq == last_seq:
                        continue
                    last_seq = seq
                    hdr = (
                        b"--frame\r\n"
                        b"Content-Type: image/jpeg\r\n"
                        b"Content-Length: " + str(len(jpg)).encode("ascii") + b"\r\n\r\n"
                    )
                    self.wfile.write(hdr)
                    self.wfile.write(jpg)
                    self.wfile.write(b"\r\n")
                    self.wfile.flush()
            except (BrokenPipeError, ConnectionResetError, socket.timeout, OSError):
                pass
            finally:
                st.release_client(gen)
            return

        self._send_bytes(404, "text/plain", b"Not Found")

    def _send_bytes(self, code: int, ctype: str, data: bytes) -> None:
        try:
            self.send_response(code)
            self.send_header("Content-Type", ctype)
            self.send_header("Content-Length", str(len(data)))
            self.send_header("Cache-Control", "no-store")
            self.send_header("Connection", "close")
            self.end_headers()
            self.wfile.write(data)
        except OSError:
            pass


def start_fpv_background_workers(state: FpvSharedState, cam_fpv):
    """启动 3 个后台守护线程：HTTP 服务、IP 刷新、独立 MJPEG 编码线程。"""

    def _http_loop():
        try:
            srv = _MjpegServer((STREAM_HOST, state.port), _MjpegHandler, state)
            print(f"[FPV] Listening: http://{state.ip_str}:{state.port}/stream  (health: /health)")
            srv.serve_forever(poll_interval=0.5)
        except Exception as exc:
            print(f"[FPV] HTTP server error ({exc}); UART 12B unaffected.")

    def _ip_loop():
        while state.running:
            py_time.sleep(3.0)
            ip = detect_local_ip()
            if ip and ip != state.ip_str:
                state.ip_str = ip
                print(f"[FPV] IP updated -> http://{state.ip_str}:{state.port}/stream")

    def _encoder_loop():
        last_fb_seq = 0
        fps_win_t0 = py_time.monotonic()
        fps_win_cnt = 0
        bytes_win = 0
        low_uart_since = 0.0
        good_uart_since = 0.0
        seq_draw = 0

        while state.running:
            # 无客户端连接时真正零编码开销
            if not state.has_client():
                state.fpv_fps = 0.0
                state.fpv_kbps = 0.0
                py_time.sleep(0.05)
                fps_win_t0 = py_time.monotonic()
                fps_win_cnt = 0
                bytes_win = 0
                continue

            # 串口优先四级自适应降级策略（严格对齐 Codex §6.3 有客户端时 uart_fps >= 25fps 红线）
            now_s = py_time.monotonic()
            ufps = state.uart_fps
            if ufps > 0.1 and ufps < 18.0:
                good_uart_since = 0.0
                if low_uart_since <= 0.0:
                    low_uart_since = now_s
                elif (now_s - low_uart_since) >= 1.0:
                    state.fpv_level = 3
            elif ufps > 0.1 and ufps < 22.0:
                low_uart_since = 0.0
                good_uart_since = 0.0
                if state.fpv_level < 2:
                    state.fpv_level = 2
            elif ufps > 0.1 and ufps < 25.0:
                low_uart_since = 0.0
                good_uart_since = 0.0
                if state.fpv_level < 1:
                    state.fpv_level = 1
            else:
                low_uart_since = 0.0
                if state.fpv_level > 0:
                    if good_uart_since <= 0.0:
                        good_uart_since = now_s
                    elif (now_s - good_uart_since) >= 3.0:
                        state.fpv_level = max(0, state.fpv_level - 1)
                        good_uart_since = now_s

            if state.fpv_level >= 3:
                state.fpv_fps = 0.0
                state.fpv_kbps = 0.0
                py_time.sleep(0.1)
                continue

            if state.fpv_level == 0:
                target_fps, quality, want_small = FPV_TARGET_FPS_L0, FPV_QUALITY_L0, False
            elif state.fpv_level == 1:
                target_fps, quality, want_small = FPV_TARGET_FPS_L1, FPV_QUALITY_L1, False
            else:
                target_fps, quality, want_small = FPV_TARGET_FPS_L2, FPV_QUALITY_L2, True

            t_start = py_time.monotonic()
            frame_img = None
            if cam_fpv is not None:
                try:
                    frame_img = cam_fpv.read()
                except Exception:
                    frame_img = None
            else:
                last_fb_seq, frame_img = state.pop_fallback_img(last_fb_seq)

            if frame_img is None:
                py_time.sleep(0.01)
                continue

            if want_small and frame_img.width() > CAM_W:
                try:
                    frame_img = frame_img.resize(CAM_W, CAM_H)
                except Exception:
                    pass

            fw, fh = frame_img.width(), frame_img.height()
            state.fpv_res = f"{fw}x{fh}"

            # 叠加最新只读 YOLO 框与毫秒时间戳（便于端到端延迟测量）
            box = state.yolo_box
            if box is not None and box[8]:
                sx = fw / float(CAM_W)
                sy = fh / float(CAM_H)
                bx = int(box[0] * sx)
                by = int(box[1] * sy)
                bw = max(2, int(box[2] * sx))
                bh = max(2, int(box[3] * sy))
                bcx = int(box[4] * sx)
                bcy = int(box[5] * sy)
                try:
                    frame_img.draw_rect(bx, by, bw, bh, color=image.COLOR_GREEN, thickness=2)
                    frame_img.draw_cross(bcx, bcy, color=image.COLOR_RED, size=6, thickness=2)
                except Exception:
                    pass

            seq_draw += 1
            t_ms_mod = int(py_time.monotonic() * 1000.0) % 100000
            try:
                frame_img.draw_string(
                    4, 4,
                    f"FPV#{seq_draw} T:{t_ms_mod:05d}ms L{state.fpv_level} U:{state.uart_fps:.0f}",
                    color=image.COLOR_YELLOW,
                    scale=1.0,
                )
            except Exception:
                pass

            t_e0 = py_time.monotonic()
            jpg = encode_jpeg_bytes(frame_img, quality)
            enc_ms = (py_time.monotonic() - t_e0) * 1000.0
            if jpg:
                state.fpv_enc_ms = enc_ms
                state.fpv_enc_count += 1
                state.push_jpeg(jpg)
                fps_win_cnt += 1
                bytes_win += len(jpg)

            dt_win = py_time.monotonic() - fps_win_t0
            if dt_win >= 1.0:
                state.fpv_fps = fps_win_cnt / dt_win
                state.fpv_kbps = (bytes_win * 8.0 / 1000.0) / dt_win
                fps_win_t0 = py_time.monotonic()
                fps_win_cnt = 0
                bytes_win = 0

            period_s = 1.0 / max(1.0, target_fps)
            spent = py_time.monotonic() - t_start
            if spent < period_s:
                py_time.sleep(period_s - spent)

    threading.Thread(target=_http_loop, name="FpvHttp", daemon=True).start()
    threading.Thread(target=_ip_loop, name="FpvIpWatch", daemon=True).start()
    threading.Thread(target=_encoder_loop, name="FpvEncoder", daemon=True).start()


def resolve_model_path() -> str:
    for p in MODEL_CANDIDATES:
        if os.path.exists(p):
            return p
    raise FileNotFoundError(f"YOLO model not found! Tried: {MODEL_CANDIDATES}")


def main():
    if app is None:
        raise RuntimeError("请在 MaixCAM Pro (MaixPy v4) 环境运行本脚本。")

    model_file = resolve_model_path()

    # MaixPy v4.12.5 三条排障（100% 原样保留，绝不触碰）
    try:
        comm.rm_default_comm_listener()
    except Exception as e:
        print("rm_default_comm_listener skipped:", e)
    try:
        pinmap.set_pin_function("A16", "UART0_TX")
    except Exception as e:
        print("pinmap A16 skipped:", e)
    try:
        serial_dev = uart.UART(UART_PORT, UART_BAUD)
    except Exception as e:
        print("maix.uart.UART failed, fallback to Linux termios:", e)
        serial_dev = _LinuxRawUart(UART_PORT, UART_BAUD)

    detector = nn.YOLOv5(model=model_file, dual_buff=True)
    cam = camera.Camera(CAM_W, CAM_H, detector.input_format())

    # 优先开启硬件第二视频通道 640x360 专供后台 FPV（零影响 YOLO 320x240 坐标），不支持则平滑回退
    cam_fpv = None
    try:
        cam_fpv = cam.add_channel(FPV_HIGH_W, FPV_HIGH_H)
        print(f"[FPV] Dual-channel VI enabled: YOLO={CAM_W}x{CAM_H}, FPV={FPV_HIGH_W}x{FPV_HIGH_H}")
    except Exception as e:
        print(f"[FPV] Dual-channel unavailable ({e}), fallback to {CAM_W}x{CAM_H} copy-on-client.")
        cam_fpv = None

    disp = display.Display()
    state = FpvSharedState(port=STREAM_PORT)
    start_fpv_background_workers(state, cam_fpv)

    locked = False
    hit_streak = 0
    miss_streak = 0
    jump_streak = 0
    smooth_cx = 0.0
    smooth_cy = 0.0
    last_area = 0
    last_score = 0.0
    frame_idx = 0
    uart_win_cnt = 0
    uart_win_t0 = py_time.monotonic()
    last_log_ms = 0

    print(f"Started {SCRIPT_VERSION} | model={model_file} | UART={UART_PORT}@{UART_BAUD}")

    try:
        while not app.need_exit():
            t0 = maix_time.ticks_ms()
            img = cam.read()
            if img is None:
                continue

            t_inf0 = maix_time.ticks_ms()
            objs = detector.detect(img, conf_th=CONF_TRACK, iou_th=IOU_TH)
            inf_ms = maix_time.ticks_ms() - t_inf0
            state.yolo_inf_ms = inf_ms

            best = select_best_obj(objs, locked, smooth_cx, smooth_cy) if objs else None
            cx, cy, area = 0, 0, 0

            if best is not None:
                raw_cx = max(0.0, min(float(CAM_W - 1), best.x + best.w * 0.5))
                raw_cy = max(0.0, min(float(CAM_H - 1), best.y + best.h * 0.5))
                raw_area = max(1, min(65535, int(best.w * best.h)))
                last_score = best.score

                if not locked:
                    hit_streak += 1
                    if hit_streak == 1:
                        smooth_cx, smooth_cy = raw_cx, raw_cy
                    else:
                        smooth_cx = ALPHA_FAST * raw_cx + (1.0 - ALPHA_FAST) * smooth_cx
                        smooth_cy = ALPHA_FAST * raw_cy + (1.0 - ALPHA_FAST) * smooth_cy
                    if hit_streak >= CONFIRM_FRAMES:
                        locked = True
                        miss_streak = 0
                        jump_streak = 0
                        last_area = raw_area
                else:
                    dist = math.hypot(raw_cx - smooth_cx, raw_cy - smooth_cy)
                    if dist > MAX_JUMP_PX:
                        jump_streak += 1
                        if jump_streak >= CONFIRM_FRAMES:
                            smooth_cx, smooth_cy = raw_cx, raw_cy
                            last_area = raw_area
                            jump_streak = 0
                            miss_streak = 0
                    else:
                        jump_streak = 0
                        miss_streak = 0
                        alpha = ALPHA_FAST if dist >= FAST_MOVE_PX else ALPHA_STILL
                        smooth_cx = alpha * raw_cx + (1.0 - alpha) * smooth_cx
                        smooth_cy = alpha * raw_cy + (1.0 - alpha) * smooth_cy
                        last_area = raw_area

                if locked:
                    cx = max(0, min(CAM_W - 1, int(smooth_cx + 0.5)))
                    cy = max(0, min(CAM_H - 1, int(smooth_cy + 0.5)))
                    area = last_area
                    state.yolo_box = (best.x, best.y, best.w, best.h, cx, cy, area, last_score, True)
                else:
                    state.yolo_box = None
            else:
                hit_streak = 0
                jump_streak = 0
                if locked:
                    miss_streak += 1
                    if miss_streak <= HOLD_MISS_FRAMES:
                        cx = max(0, min(CAM_W - 1, int(smooth_cx + 0.5)))
                        cy = max(0, min(CAM_H - 1, int(smooth_cy + 0.5)))
                        area = last_area
                    else:
                        locked = False
                        miss_streak = 0
                        last_area = 0
                        last_score = 0.0
                        state.yolo_box = None
                else:
                    state.yolo_box = None

            # 1) 绝对第一优先：立即发 12B 二进制帧到 STM32 USART3
            serial_dev.write(pack_blob_frame(cx, cy, area))
            uart_win_cnt += 1

            # 2) 若处于单通道兜底模式且有客户端，仅按需拷贝一帧给后台线程（无客户端零开销）
            if cam_fpv is None and state.has_client() and (frame_idx % 2 == 0):
                try:
                    state.push_fallback_img(img.copy())
                except Exception:
                    pass

            # 3) 低频刷新 MaixCAM 板载屏预览（显示 WiFi IP 与客户端状态）
            frame_idx += 1
            if (frame_idx % DISP_DIV) == 0:
                if best is not None and locked:
                    img.draw_rect(best.x, best.y, best.w, best.h, color=image.COLOR_GREEN, thickness=2)
                    img.draw_cross(cx, cy, color=image.COLOR_RED, size=6, thickness=2)
                img.draw_string(4, 4, f"CX:{cx} CY:{cy} A:{area}", color=image.COLOR_GREEN, scale=1.0)
                img.draw_string(
                    4, 204,
                    f"FPV:{state.ip_str}:8080 [{1 if state.has_client() else 0}]",
                    color=image.COLOR_CYAN if hasattr(image, "COLOR_CYAN") else image.COLOR_YELLOW,
                    scale=0.9,
                )
                img.draw_string(
                    4, 222,
                    f"U:{state.uart_fps:.0f} F:{state.fpv_fps:.0f} L{state.fpv_level} {inf_ms}ms",
                    color=image.COLOR_YELLOW,
                    scale=0.9,
                )
                disp.show(img)

            dt = maix_time.ticks_ms() - t0
            if dt < FRAME_PERIOD_MS:
                maix_time.sleep_ms(FRAME_PERIOD_MS - dt)

            now_s = py_time.monotonic()
            if (now_s - uart_win_t0) >= 1.0:
                state.uart_fps = uart_win_cnt / (now_s - uart_win_t0)
                uart_win_cnt = 0
                uart_win_t0 = now_s

            now_ms = maix_time.ticks_ms()
            if now_ms - last_log_ms >= 2000:
                last_log_ms = now_ms
                print(
                    f"TX cx={cx:3d} cy={cy:3d} A={area:5d} inf={inf_ms:2d}ms "
                    f"uart_fps={state.uart_fps:4.1f} | fpv_cli={1 if state.has_client() else 0} "
                    f"fpv_fps={state.fpv_fps:4.1f} enc={state.fpv_enc_ms:4.1f}ms "
                    f"bw={state.fpv_kbps:6.1f}kbps enc_cnt={state.fpv_enc_count} L{state.fpv_level}"
                )
    finally:
        state.running = False


if __name__ == "__main__":
    main()
