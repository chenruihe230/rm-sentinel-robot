r"""
G04+FPV MaixCAM Pro 色块检测与跟踪 (30fps 串口优先) + 后台轻量 WiFi HTTP MJPEG 推流副本脚本
保存位置: D:\stm32\stm32f4\breath\TOOL\hmi_fpv\maixcam_blob_uart_stream.py
只读参考原件: D:\stm32\stm32f4\breath\gimbal_bench\maixcam_blob_uart.py (原件零改动)

核心设计保证：
  1. 视觉与串口协议 100% 一致：
     - 分辨率 320x240，LAB 阈值 [[22, 65, 32, 65, 2, 35]]，四重形态过滤，抗跳变平滑跟踪；
     - /dev/ttyS0 @ 115200 每帧优先发送 12B 定长帧: AA 55 0C 01 cx cy area XOR 0D (~30fps 不降帧)。
  2. 防阻塞 WiFi MJPEG 推流服务 (0.0.0.0:8080)：
     - 独立后台 daemon 线程运行 ThreadingHTTPServer，提供 `/stream` (MJPEG 流) 与 `/` (浏览器预览页)；
     - 无客户端连接时 **零 JPEG 编码开销**；
     - 有客户端连接时默认每 STREAM_DIV=2 帧编码一次 (~15fps, quality=65)，写入单槽最新帧缓冲（覆盖旧帧、不排队），
       且编码耗时吸收在 30ms 帧周期余量内，绝不拖慢串口 30fps 发帧；
     - 客户端套接字设置 2.0s 发送超时与 TCP_NODELAY，网络拥塞或断线自动清理连接，绝不反压主循环；
     - 启动时在终端与 MaixCAM 本机屏幕角标实时打印本机 WiFi IP 与 `:8080/stream` 地址。
"""

try:
    import fcntl
except ImportError:
    fcntl = None  # Windows PC 离线导入与本地回环自检兼容；MaixCAM Pro (Linux) 原生支持 fcntl
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
import math
import socket
import struct
import threading
import time as py_time

try:
    from maix import camera, display, image, uart, time as maix_time
except ImportError:
    # 允许在 PC 端直接导入本模块进行 py_compile 与 12B 协议一致性核验
    camera = None
    display = None
    image = None
    uart = None
    maix_time = None

# ===================== 视觉与跟踪参数 (与原脚本 100% 一致) =====================
CAM_W = 320
CAM_H = 240

UART_PORT = "/dev/ttyS0"
UART_BAUD = 115200

# 现场实测定制阈值（MID LAB: 42, 42, 17）
BLOB_THRESHOLDS    = [[22, 65, 32, 65, 2, 35]]

# 四重形态过滤
AREA_THRESHOLD     = 400    # 外接框最小面积
PIXELS_THRESHOLD   = 300    # 有效像素数下限
MIN_FILL_RATIO     = 0.35   # 填充度 >= 35%（滤掉稀疏虚影）
MIN_ASPECT_RATIO   = 0.35   # 长宽比 w/h 下限（滤掉细长反光条）
MAX_ASPECT_RATIO   = 2.80   # 长宽比 w/h 上限

# 跟踪稳定性与抗跳变参数
CONFIRM_FRAMES     = 2      # 首次出现或大跳变时需连续确认帧数
MAX_JUMP_PX        = 90.0   # 超过此像素位移视为突跳，需重新连续确认
HOLD_MISS_FRAMES   = 2      # 偶发模糊漏检 <=2 帧短时保持，>=3 帧判丢目标
ALPHA_STILL        = 0.35   # 小幅微动时强平滑（抗抖）
ALPHA_FAST         = 0.80   # 快速移动时高权重（跟手）
FAST_MOVE_PX       = 6.0    # 判定快速移动的位移阈值(px)
DISP_DIV           = 2      # 每 2 帧刷一次屏幕预览，串口仍每帧 30fps 发
# ==============================================================================

# ===================== WiFi HTTP MJPEG 推流参数 =====================
STREAM_HOST         = "0.0.0.0"
STREAM_PORT         = 8080
STREAM_DIV          = 2     # 有客户端连接时每 2 帧推流 1 次 (~15fps)，可设为 3 (~10fps)
STREAM_JPEG_QUALITY = 65    # JPEG 压缩质量 (兼顾清晰度与局域网低延迟)
CLIENT_SOCK_TIMEOUT = 2.0   # 客户端发送超时 (秒)，网络拥塞立即断开清理
STARTUP_BANNER_FRMS = 150   # 启动前 150 帧 (~5s) 在本机屏幕醒目提示连接地址
# ====================================================================


def pack_blob_frame(cx: int, cy: int, area: int) -> bytes:
    """打包 12 字节定长二进制帧（与 STM32 vision.c 及原脚本完全一致）"""
    cx = max(0, min(65535, int(cx)))
    cy = max(0, min(65535, int(cy)))
    area = max(0, min(65535, int(area)))
    payload = struct.pack("<BBBBHHH", 0xAA, 0x55, 0x0C, 0x01, cx, cy, area)
    xor_chk = 0
    for b in payload:
        xor_chk ^= b
    return payload + bytes([xor_chk, 0x0D])


def select_best_blob(blobs, locked: bool, prev_cx: float, prev_cy: float):
    """四重形态过滤 + 距离连续性加权，选出最可信目标（与原脚本完全一致）"""
    best = None
    best_score = 0.0

    for b in blobs:
        w = b.w()
        h = b.h()
        if w <= 0 or h <= 0:
            continue

        aspect = w / float(h)
        if aspect < MIN_ASPECT_RATIO or aspect > MAX_ASPECT_RATIO:
            continue

        pixels = b.pixels()
        fill_ratio = pixels / float(w * h)
        if fill_ratio < MIN_FILL_RATIO:
            continue

        if locked:
            dist = math.hypot(b.cx() - prev_cx, b.cy() - prev_cy)
            score = pixels / (1.0 + dist / 80.0)
        else:
            score = float(pixels)

        if score > best_score:
            best_score = score
            best = b

    return best


def _get_iface_ipv4(ifname: str) -> str:
    """Linux 下零子进程直接通过 ioctl SIOCGIFADDR 读取指定网卡 (如 wlan0) IPv4 地址。"""
    if fcntl is None:
        return ""
    s = None
    try:
        s = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
        ifreq = struct.pack("256s", ifname[:15].encode("utf-8"))
        res = fcntl.ioctl(s.fileno(), 0x8915, ifreq)  # SIOCGIFADDR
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


def detect_local_wifi_ip() -> str:
    """优先检测 MaixCAM Pro 的 wlan0 / 无线网卡 IP，兜底走路由探测。"""
    for iface in ("wlan0", "wlan1", "ap0", "eth0", "usb0"):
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


def encode_image_to_jpeg_bytes(img, quality: int = STREAM_JPEG_QUALITY) -> bytes:
    """将 MaixPy v4 Image 编码为 JPEG bytes（带多层兼容异常兜底，绝不抛异常中断主循环）。"""
    try:
        jpg_img = img.to_jpeg(quality=quality)
        if jpg_img is None:
            return b""
        if hasattr(jpg_img, "to_bytes"):
            return jpg_img.to_bytes()
        return bytes(jpg_img)
    except TypeError:
        try:
            jpg_img = img.to_jpeg()
            if jpg_img is not None and hasattr(jpg_img, "to_bytes"):
                return jpg_img.to_bytes()
        except Exception:
            pass
    except Exception:
        pass
    return b""


class LatestJpegSlot:
    """单槽最新帧缓冲：O(1) 轻锁覆盖旧帧、零队列积压，无客户端时零编码。"""

    def __init__(self, port: int = STREAM_PORT) -> None:
        self.port = port
        self.ip_str = detect_local_wifi_ip()
        self._lock = threading.Lock()
        self._cond = threading.Condition(self._lock)
        self._jpeg_bytes: bytes = b""
        self._frame_seq: int = 0
        self._client_count: int = 0

    @property
    def client_count(self) -> int:
        return self._client_count

    def has_clients(self) -> bool:
        return self._client_count > 0

    def add_client(self) -> None:
        with self._lock:
            self._client_count += 1

    def remove_client(self) -> None:
        with self._lock:
            self._client_count = max(0, self._client_count - 1)

    def push_frame(self, jpeg_bytes: bytes) -> None:
        if not jpeg_bytes:
            return
        with self._cond:
            self._jpeg_bytes = jpeg_bytes
            self._frame_seq += 1
            self._cond.notify_all()

    def wait_latest_frame(self, last_seq: int, timeout: float = 1.0):
        """等待比 last_seq 更新的一帧；若客户端慢了多帧，直接跳到最新帧（自动丢弃中间旧帧）。"""
        with self._cond:
            if self._frame_seq == last_seq:
                self._cond.wait(timeout=timeout)
            if self._frame_seq == last_seq or not self._jpeg_bytes:
                return last_seq, b""
            return self._frame_seq, self._jpeg_bytes


class _MjpegThreadingServer(ThreadingHTTPServer):
    daemon_threads = True
    allow_reuse_address = True

    def __init__(self, server_address, handler_cls, slot: LatestJpegSlot):
        self.slot = slot
        super().__init__(server_address, handler_cls)


class _MjpegRequestHandler(BaseHTTPRequestHandler):
    protocol_version = "HTTP/1.1"

    def log_message(self, fmt, *args):
        # 静默 HTTP 访问日志，禁止刷屏干扰串口与终端实时性
        return

    def do_GET(self):
        path = self.path.split("?", 1)[0]
        slot: LatestJpegSlot = self.server.slot  # type: ignore[attr-defined]

        if path in ("/", "/index.html"):
            stream_url = f"http://{slot.ip_str}:{slot.port}/stream"
            html = (
                "<!DOCTYPE html><html><head><meta charset='utf-8'>"
                "<title>MaixCAM Pro FPV Stream</title>"
                "<style>"
                "body{margin:0;background:#0B0F19;color:#E2E8F0;font-family:Consolas,sans-serif;"
                "display:flex;flex-direction:column;align-items:center;padding:18px;}"
                "h2{color:#00E5FF;margin:4px 0 8px 0;}"
                ".box{background:#111827;border:1px solid #1E293B;border-radius:8px;padding:10px 16px;margin-bottom:12px;}"
                "code{color:#FACC15;font-size:15px;font-weight:bold;}"
                "img{border:2px solid #0284C7;border-radius:6px;max-width:92vw;height:auto;background:#000;}"
                "</style></head><body>"
                "<h2>MaixCAM Pro FPV Live Stream (UART 30fps Priority)</h2>"
                f"<div class='box'>上位机填流地址: <code>{stream_url}</code> "
                f"| 分辨率: {CAM_W}x{CAM_H} | 串口: {UART_PORT} @ {UART_BAUD}</div>"
                "<img src='/stream' alt='FPV MJPEG Stream' />"
                "</body></html>"
            ).encode("utf-8")
            try:
                self.send_response(200)
                self.send_header("Content-Type", "text/html; charset=utf-8")
                self.send_header("Content-Length", str(len(html)))
                self.send_header("Cache-Control", "no-store")
                self.send_header("Connection", "close")
                self.end_headers()
                self.wfile.write(html)
            except OSError:
                pass
            return

        if path == "/health":
            body = (
                f'{{"ok":true,"ip":"{slot.ip_str}","port":{slot.port},'
                f'"clients":{slot.client_count}}}'
            ).encode("utf-8")
            try:
                self.send_response(200)
                self.send_header("Content-Type", "application/json")
                self.send_header("Content-Length", str(len(body)))
                self.send_header("Connection", "close")
                self.end_headers()
                self.wfile.write(body)
            except OSError:
                pass
            return

        if path in ("/stream", "/stream.mjpg", "/mjpeg"):
            try:
                self.connection.settimeout(CLIENT_SOCK_TIMEOUT)
                self.connection.setsockopt(socket.IPPROTO_TCP, socket.TCP_NODELAY, 1)
            except OSError:
                pass

            slot.add_client()
            try:
                self.send_response(200)
                self.send_header("Age", "0")
                self.send_header("Cache-Control", "no-cache, private, no-store, must-revalidate")
                self.send_header("Pragma", "no-cache")
                self.send_header("Content-Type", "multipart/x-mixed-replace; boundary=frame")
                self.send_header("Connection", "close")
                self.end_headers()

                last_seq = -1
                while True:
                    seq, jpg = slot.wait_latest_frame(last_seq, timeout=1.0)
                    if not jpg or seq == last_seq:
                        # 轻探测连接存活，超时或对端关闭时自动退出
                        continue
                    last_seq = seq
                    part_hdr = (
                        b"--frame\r\n"
                        b"Content-Type: image/jpeg\r\n"
                        b"Content-Length: " + str(len(jpg)).encode("ascii") + b"\r\n\r\n"
                    )
                    self.wfile.write(part_hdr)
                    self.wfile.write(jpg)
                    self.wfile.write(b"\r\n")
                    self.wfile.flush()
            except (BrokenPipeError, ConnectionResetError, socket.timeout, OSError):
                pass
            finally:
                slot.remove_client()
            return

        try:
            self.send_error(404, "Not Found (Use / or /stream)")
        except OSError:
            pass


def start_mjpeg_background_server(
    host: str = STREAM_HOST,
    port: int = STREAM_PORT,
) -> LatestJpegSlot:
    """启动后台守护线程运行 MJPEG HTTP 服务 + 低频 WiFi IP 自动刷新。"""
    slot = LatestJpegSlot(port=port)

    def _server_loop():
        try:
            httpd = _MjpegThreadingServer((host, port), _MjpegRequestHandler, slot)
            print(f"[FPV Stream] HTTP MJPEG server listening on {host}:{port}")
            print(f"[FPV Stream] PC HMI Stream URL : http://{slot.ip_str}:{port}/stream")
            print(f"[FPV Stream] Browser Preview   : http://{slot.ip_str}:{port}/")
            httpd.serve_forever(poll_interval=0.5)
        except Exception as exc:
            print(f"[FPV Stream] WARN: HTTP server failed to start ({exc}); UART 30fps unaffected.")

    def _ip_refresh_loop():
        while True:
            py_time.sleep(3.0)
            new_ip = detect_local_wifi_ip()
            if new_ip and new_ip != slot.ip_str:
                slot.ip_str = new_ip
                print(f"[FPV Stream] WiFi IP updated -> http://{slot.ip_str}:{port}/stream")

    t_srv = threading.Thread(target=_server_loop, name="MjpegHttpServer", daemon=True)
    t_srv.start()
    t_ip = threading.Thread(target=_ip_refresh_loop, name="WifiIpWatcher", daemon=True)
    t_ip.start()
    return slot


def main():
    if camera is None or display is None or image is None or uart is None or maix_time is None:
        raise RuntimeError("此脚本需在 MaixCAM Pro (MaixPy v4) 环境下运行 main()。")

    cam = camera.Camera(CAM_W, CAM_H)
    disp = display.Display()
    serial_dev = uart.UART(UART_PORT, UART_BAUD)

    # 启动后台轻量 HTTP MJPEG 推流线程（不阻塞主线程）
    stream_slot = start_mjpeg_background_server(STREAM_HOST, STREAM_PORT)

    locked = False
    hit_streak = 0
    miss_streak = 0
    jump_streak = 0
    smooth_cx = 0.0
    smooth_cy = 0.0
    last_area = 0
    frame_idx = 0

    print("G04+FPV MaixCAM blob UART (30fps) + WiFi MJPEG started:", UART_PORT, UART_BAUD)

    while True:
        t0 = maix_time.ticks_ms()
        img = cam.read()
        if img is None:
            continue

        blobs = img.find_blobs(
            BLOB_THRESHOLDS,
            pixels_threshold=PIXELS_THRESHOLD,
            area_threshold=AREA_THRESHOLD,
            merge=True,
        )

        best = select_best_blob(blobs, locked, smooth_cx, smooth_cy) if blobs else None

        cx, cy, area = 0, 0, 0

        if best is not None:
            raw_cx = float(best.cx())
            raw_cy = float(best.cy())
            raw_area = min(65535, best.pixels())

            if not locked:
                hit_streak += 1
                if hit_streak == 1:
                    smooth_cx = raw_cx
                    smooth_cy = raw_cy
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
                        smooth_cx = raw_cx
                        smooth_cy = raw_cy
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
                cx = int(smooth_cx + 0.5)
                cy = int(smooth_cy + 0.5)
                area = last_area
                img.draw_rect(best.x(), best.y(), best.w(), best.h(), color=image.COLOR_GREEN, thickness=2)
                img.draw_cross(cx, cy, color=image.COLOR_RED, size=6, thickness=2)
        else:
            hit_streak = 0
            jump_streak = 0
            if locked:
                miss_streak += 1
                if miss_streak <= HOLD_MISS_FRAMES:
                    cx = int(smooth_cx + 0.5)
                    cy = int(smooth_cy + 0.5)
                    area = last_area
                else:
                    locked = False
                    miss_streak = 0
                    last_area = 0

        # ★ 第一优先级：立即发送 12 字节二进制串口帧（无目标发 cx=0, cy=0, area=0）
        frame = pack_blob_frame(cx, cy, area)
        serial_dev.write(frame)

        frame_idx += 1

        # ★ 第二优先级：仅当存在已连接 HTTP 客户端且命中推流分频时才编码 JPEG 覆盖单槽缓冲
        # 在文字角标绘制前编码，使得竖屏 90° 安装旋转后画面中无倒置文字，由 PC 上位机叠加正向矢量 HUD
        if stream_slot.has_clients() and (frame_idx % STREAM_DIV) == 0:
            jpg_bytes = encode_image_to_jpeg_bytes(img, quality=STREAM_JPEG_QUALITY)
            if jpg_bytes:
                stream_slot.push_frame(jpg_bytes)

        # 稳定约 30fps（帧间隔 >= 15ms，确保 USART3 IDLE 清晰分帧；编码耗时吸收在 30ms 余量中）
        dt = maix_time.ticks_ms() - t0
        if dt < 30:
            maix_time.sleep_ms(30 - dt)
        fps = int(1000 / max(1, maix_time.ticks_ms() - t0))

        # 降频刷本机屏幕预览（每 2 帧刷一次），并在角标持续显示本机 WiFi 推流地址
        if (frame_idx % DISP_DIV) == 0:
            img.draw_string(4, 4, f"CX:{cx} CY:{cy} A:{area} FPS:{fps}", color=image.COLOR_WHITE, scale=1.0)
            url_hint = f"{stream_slot.ip_str}:{STREAM_PORT}/stream [{stream_slot.client_count}]"
            if frame_idx <= STARTUP_BANNER_FRMS:
                img.draw_string(4, 24, f"FPV-> http://{url_hint}", color=image.COLOR_GREEN, scale=1.0)
            img.draw_string(4, CAM_H - 16, url_hint, color=image.COLOR_GREEN, scale=0.9)
            disp.show(img)


if __name__ == "__main__":
    main()
