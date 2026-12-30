"""FPV WiFi MJPEG 独立拉流线程 (MjpegStreamWorker) 与暗色科技风 HUD 视频显示面板 (零 OpenCV 依赖)."""

from datetime import datetime
import http.client
import json
import math
import os
import re
import socket
import subprocess
import threading
import time
from typing import List, Optional, Tuple
from urllib.parse import urlparse

try:
    from PySide6.QtCore import QPointF, QRect, QRectF, Qt, QThread, Signal
    from PySide6.QtGui import (
        QColor,
        QFont,
        QFontMetrics,
        QImage,
        QPainter,
        QPen,
        QTransform,
    )
    from PySide6.QtWidgets import (
        QCheckBox,
        QComboBox,
        QFrame,
        QHBoxLayout,
        QLabel,
        QLineEdit,
        QPushButton,
        QSizePolicy,
        QVBoxLayout,
        QWidget,
    )
except ImportError:
    from PyQt6.QtCore import QPointF, QRect, QRectF, Qt, QThread, pyqtSignal as Signal  # type: ignore
    from PyQt6.QtGui import (  # type: ignore
        QColor,
        QFont,
        QFontMetrics,
        QImage,
        QPainter,
        QPen,
        QTransform,
    )
    from PyQt6.QtWidgets import (  # type: ignore
        QCheckBox,
        QComboBox,
        QFrame,
        QHBoxLayout,
        QLabel,
        QLineEdit,
        QPushButton,
        QSizePolicy,
        QVBoxLayout,
        QWidget,
    )

DEFAULT_STREAM_URL = "http://10.34.114.1:8080/stream"
DEFAULT_STREAM_PORT = 8080
DEFAULT_STREAM_PATH = "/stream"


def _collect_local_candidate_ips(extra_hosts: Optional[List[str]] = None) -> List[str]:
    """收集本机 USB-RNDIS/NCM 与局域网接口对应的常见 MaixCAM 候选 IP（零阻塞、纯标准库）。"""
    candidates: List[str] = []

    def _add(ip: str) -> None:
        ip = ip.strip()
        if ip and not ip.startswith("127.") and ip not in candidates:
            candidates.append(ip)

    if extra_hosts:
        for h in extra_hosts:
            _add(h)

    # 1) 实测 MaixCAM Pro 双 USB 网卡常用默认 IP
    for known in ("10.34.114.1", "10.34.113.1"):
        _add(known)

    # 2) 从本机多网卡 IPv4 自动推导 *.1 (USB 网卡对端设备常为 .1)
    try:
        for info in socket.getaddrinfo(socket.gethostname(), None, socket.AF_INET):
            local_ip = info[4][0]
            if local_ip.startswith(("127.", "169.254.", "198.18.")):
                continue
            parts = local_ip.split(".")
            if len(parts) == 4:
                _add(f"{parts[0]}.{parts[1]}.{parts[2]}.1")
    except Exception:
        pass

    # 3) 从系统 ARP 缓存快速提取当前活跃邻居 IP（无需发广播风暴）
    try:
        flags = getattr(subprocess, "CREATE_NO_WINDOW", 0)
        out = subprocess.check_output(
            ["arp", "-a"],
            timeout=1.0,
            stderr=subprocess.DEVNULL,
            creationflags=flags,
        ).decode("mbcs", errors="ignore")
        for m in re.findall(r"\b(\d{1,3}(?:\.\d{1,3}){3})\b", out):
            if m.startswith(("127.", "169.254.", "198.18.", "224.", "239.", "255.")):
                continue
            if m.endswith(".255") or m.endswith(".0"):
                continue
            _add(m)
    except Exception:
        pass

    return candidates[:24]


def _probe_maixcam_health(ip: str, port: int = DEFAULT_STREAM_PORT, timeout_s: float = 0.55) -> Optional[dict]:
    """探测单个 IP:port 的 /health 接口，判断是否为在线的 MaixCAM MJPEG 推流端。"""
    conn: Optional[http.client.HTTPConnection] = None
    try:
        conn = http.client.HTTPConnection(ip, port, timeout=timeout_s)
        conn.request("GET", "/health", headers={"Connection": "close"})
        resp = conn.getresponse()
        if resp.status == 200:
            raw = resp.read(512).decode("utf-8", errors="ignore")
            data = json.loads(raw)
            if isinstance(data, dict) and data.get("ok"):
                return {
                    "ip": ip,
                    "port": int(data.get("port", port)),
                    "url": f"http://{ip}:{int(data.get('port', port))}/stream",
                    "reported_ip": str(data.get("ip", ip)),
                    "clients": int(data.get("clients", 0)),
                }
    except Exception:
        pass
    finally:
        if conn is not None:
            try:
                conn.close()
            except Exception:
                pass
    return None


class StreamDiscoveryWorker(QThread):
    """后台并行探测本机 USB 与局域网在线的 MaixCAM Pro 图传服务（绝不阻塞 GUI）。"""

    sig_found = Signal(list)  # list of dicts: [{"ip", "port", "url", ...}]

    def __init__(self, current_url: str = "", parent=None) -> None:
        super().__init__(parent)
        self.current_url = current_url

    def run(self) -> None:
        extra = []
        try:
            p = urlparse(normalize_stream_url(self.current_url))
            if p.hostname:
                extra.append(p.hostname)
        except Exception:
            pass

        ips = _collect_local_candidate_ips(extra)
        found: List[dict] = []
        lock = threading.Lock()
        threads: List[threading.Thread] = []

        def _worker(target_ip: str) -> None:
            res = _probe_maixcam_health(target_ip, DEFAULT_STREAM_PORT, timeout_s=0.60)
            if res is not None:
                with lock:
                    found.append(res)

        for ip in ips:
            t = threading.Thread(target=_worker, args=(ip,), daemon=True)
            t.start()
            threads.append(t)

        deadline = time.monotonic() + 0.85
        for t in threads:
            rem = deadline - time.monotonic()
            if rem <= 0:
                break
            t.join(timeout=rem)

        # 优先排 WiFi/非保留地址或 USB 10.34.114.1
        found.sort(key=lambda d: (0 if d["ip"] == "10.34.114.1" else 1, d["ip"]))
        self.sig_found.emit(found)


def normalize_stream_url(raw_text: str) -> str:
    """将用户输入的裸 IP、IP:Port 或完整 URL 自动规范化为可拉流的 HTTP MJPEG URL。"""
    text = (raw_text or "").strip()
    if not text:
        return DEFAULT_STREAM_URL

    has_explicit_scheme = "://" in text
    candidate = text if has_explicit_scheme else f"http://{text}"
    parsed = urlparse(candidate)

    scheme = (parsed.scheme or "http").lower()
    if scheme not in ("http", "https"):
        scheme = "http"

    host = (parsed.hostname or "").strip()
    if not host:
        return DEFAULT_STREAM_URL

    try:
        port = parsed.port
    except ValueError:
        port = DEFAULT_STREAM_PORT

    # 若用户仅输入了 IP 或 http://IP 未带端口，默认补全 MaixCAM 推流端口 8080
    if port is None:
        port = DEFAULT_STREAM_PORT

    path = parsed.path or ""
    if not path or path == "/":
        path = DEFAULT_STREAM_PATH
    if parsed.query:
        path = f"{path}?{parsed.query}"

    # IPv6 字面量括号包裹
    host_fmt = f"[{host}]" if (":" in host and not host.startswith("[")) else host
    return f"{scheme}://{host_fmt}:{port}{path}"


def _extract_jpegs_from_buffer(buf: bytearray) -> list:
    """从流式字节缓冲中提取所有已收齐的完整 JPEG 帧，支持 Content-Length 精确切帧与 SOI/EOI 双模式。"""
    frames = []
    max_buf_bytes = 1024 * 1024  # 1MB 安全上限，防止异常流无限堆积

    while True:
        # 优先尝试解析 multipart 段头中的 Content-Length（O(1) 精确切帧）
        cl_idx = buf.find(b"Content-Length:")
        if cl_idx == -1:
            cl_idx = buf.find(b"content-length:")

        soi_idx = buf.find(b"\xff\xd8\xff")

        if cl_idx != -1 and (soi_idx == -1 or cl_idx < soi_idx):
            hdr_end = buf.find(b"\r\n\r\n", cl_idx)
            if hdr_end == -1:
                # 段头尚未收齐
                if cl_idx > 0:
                    del buf[:cl_idx]
                break

            cl_line_end = buf.find(b"\r\n", cl_idx, hdr_end)
            if cl_line_end == -1:
                cl_line_end = hdr_end
            val_bytes = bytes(buf[cl_idx + 15 : cl_line_end]).strip()
            try:
                jpg_len = int(val_bytes)
            except ValueError:
                del buf[: hdr_end + 4]
                continue

            if jpg_len <= 0 or jpg_len > max_buf_bytes:
                del buf[: hdr_end + 4]
                continue

            data_start = hdr_end + 4
            data_end = data_start + jpg_len
            if len(buf) < data_end:
                # 当前帧尚未收完，丢弃 cl_idx 之前的边界垃圾字节后等待下次读取
                if cl_idx > 0:
                    del buf[:cl_idx]
                break

            frames.append(bytes(buf[data_start:data_end]))
            del buf[:data_end]
            continue

        # 兜底模式：无 Content-Length 时按 JPEG SOI (FF D8 FF) 与 EOI (FF D9) 扫描
        if soi_idx == -1:
            if len(buf) > 64:
                del buf[:-32]
            break

        if soi_idx > 0:
            del buf[:soi_idx]

        eoi_idx = buf.find(b"\xff\xd9", 3)
        if eoi_idx == -1:
            if len(buf) > max_buf_bytes:
                del buf[:-4096]
            break

        frames.append(bytes(buf[: eoi_idx + 2]))
        del buf[: eoi_idx + 2]

    return frames


class MjpegStreamWorker(QThread):
    """独立 WiFi HTTP MJPEG 拉流与 Mock 仿真图传线程（单槽丢旧帧保实时，绝不阻塞 GUI 或串口遥控）。"""

    sig_frame_ready = Signal()           # 单槽就绪通知（队列中最多只有 1 个待处理事件，零延迟积压）
    sig_stream_state = Signal(bool, str) # (is_streaming, badge_text)
    sig_log = Signal(str, str)           # (level, message)

    def __init__(self, parent=None) -> None:
        super().__init__(parent)
        self.stream_url: str = DEFAULT_STREAM_URL
        self.use_mock: bool = False
        self.auto_reconnect: bool = True
        self.connect_timeout_s: float = 2.0
        self.read_timeout_s: float = 3.0
        self._poll_slice_s: float = 0.35
        self.reconnect_delay_s: float = 1.5
        self.mock_fps: float = 15.0

        self._running: bool = False
        self._conn_lock = threading.Lock()
        self._active_conn: Optional[http.client.HTTPConnection] = None
        self._active_sock: Optional[socket.socket] = None

        # 单槽最新帧信箱（GUI 侧通过 take_latest_frame 取走最新帧）
        self._frame_lock = threading.Lock()
        self._latest_image: Optional[QImage] = None
        self._latest_meta: dict = {}
        self._gui_pending: bool = False
        self._dropped_frames: int = 0

        # 供 Mock 图传联动车端位姿的只读快照
        self._mock_pose_lock = threading.Lock()
        self._mock_car_pose = (0.0, 0.0, 0.0)  # (x_m, y_m, yaw_deg)

    def configure(self, url: str, use_mock: bool = False, auto_reconnect: bool = True) -> None:
        self.stream_url = normalize_stream_url(url)
        self.use_mock = use_mock
        self.auto_reconnect = auto_reconnect

    def set_auto_reconnect(self, enabled: bool) -> None:
        self.auto_reconnect = bool(enabled)

    def update_mock_car_pose(self, x_m: float, y_m: float, yaw_deg: float) -> None:
        with self._mock_pose_lock:
            self._mock_car_pose = (x_m, y_m, yaw_deg)

    def stop_stream(self) -> None:
        """非阻塞立即通知停止，并主动关闭底层 socket 以快速唤醒阻塞中的 connect/read。"""
        self._running = False
        with self._conn_lock:
            conn = self._active_conn
            sock = self._active_sock
            self._active_conn = None
            self._active_sock = None
        if sock is not None:
            try:
                sock.shutdown(socket.SHUT_RDWR)
            except OSError:
                pass
            try:
                sock.close()
            except OSError:
                pass
        if conn is not None:
            try:
                conn.close()
            except Exception:
                pass

    def take_latest_frame(self) -> Tuple[Optional[QImage], dict]:
        """GUI 主线程取走当前最新一帧，同时清除 pending 门控。"""
        with self._frame_lock:
            img = self._latest_image
            meta = dict(self._latest_meta)
            self._gui_pending = False
        return img, meta

    def _publish_frame(self, qimg: QImage, meta: dict) -> None:
        with self._frame_lock:
            if self._gui_pending:
                self._dropped_frames += 1
            meta["dropped"] = self._dropped_frames
            self._latest_image = qimg
            self._latest_meta = meta
            should_emit = not self._gui_pending
            self._gui_pending = True
        if should_emit:
            self.sig_frame_ready.emit()

    def _sleep_interruptible(self, duration_s: float) -> None:
        deadline = time.monotonic() + duration_s
        while self._running and time.monotonic() < deadline:
            time.sleep(min(0.06, max(0.005, deadline - time.monotonic())))

    def _build_mock_frame(self, seq: int, t_rel: float, fps_val: float) -> QImage:
        """离线生成 320x240 仿真 MaixCAM Pro FPV 视角画面（含动态透视网格与移动红色色块跟踪框）。"""
        w, h = 320, 240
        img = QImage(w, h, QImage.Format.Format_RGB32)
        img.fill(QColor("#0A101D"))

        with self._mock_pose_lock:
            car_x, car_y, car_yaw = self._mock_car_pose

        p = QPainter(img)
        p.setRenderHint(QPainter.RenderHint.Antialiasing, True)

        # 1) 绘制天际线与随车头航向平移的透视地面网格
        horizon_y = 92
        p.fillRect(0, 0, w, horizon_y, QColor("#0C1629"))
        p.fillRect(0, horizon_y, w, h - horizon_y, QColor("#09111E"))
        p.setPen(QPen(QColor("#1E3A5F"), 1))
        p.drawLine(0, horizon_y, w, horizon_y)

        yaw_shift = ((car_yaw % 45.0) / 45.0) * 40.0
        vanish_x = w * 0.5 - yaw_shift
        p.setPen(QPen(QColor(30, 58, 95, 130), 1))
        for i in range(-6, 7):
            bx = vanish_x + i * 52.0
            p.drawLine(QPointF(vanish_x, horizon_y), QPointF(bx, h))

        fwd_phase = ((car_x * math.cos(math.radians(car_yaw)) + car_y * math.sin(math.radians(car_yaw))) * 2.5) % 1.0
        for row in range(1, 6):
            ry = horizon_y + int(((row + fwd_phase) / 6.0) ** 1.45 * (h - horizon_y))
            if horizon_y < ry < h:
                p.drawLine(0, ry, w, ry)

        # 2) 绘制移动红色目标色块 (Lissajous 轨迹模拟实车云台视野中的红球)
        cx_f = w * 0.5 + 78.0 * math.sin(t_rel * 1.35) - yaw_shift * 0.35
        cy_f = h * 0.52 + 44.0 * math.cos(t_rel * 0.95)
        cx = max(28, min(w - 28, int(round(cx_f))))
        cy = max(28, min(h - 28, int(round(cy_f))))
        radius = int(round(19.0 + 3.0 * math.sin(t_rel * 1.8)))
        area = int(math.pi * radius * radius)

        p.setPen(Qt.PenStyle.NoPen)
        p.setBrush(QColor(239, 68, 68, 70))
        p.drawEllipse(QPointF(cx, cy), radius + 6, radius + 6)
        p.setBrush(QColor("#EF4444"))
        p.drawEllipse(QPointF(cx, cy), radius, radius)
        p.setBrush(QColor(254, 202, 202, 160))
        p.drawEllipse(QPointF(cx - radius * 0.3, cy - radius * 0.3), radius * 0.28, radius * 0.28)

        # 3) 绘制与 MaixCAM G04/G05 完全一致的绿色外接框 + 红色锁定十字
        bx0, by0 = cx - radius - 2, cy - radius - 2
        bw, bh = (radius + 2) * 2, (radius + 2) * 2
        p.setBrush(Qt.BrushStyle.NoBrush)
        p.setPen(QPen(QColor("#22C55E"), 2))
        p.drawRect(bx0, by0, bw, bh)

        p.setPen(QPen(QColor("#FACC15"), 2))
        p.drawLine(cx - 7, cy, cx + 7, cy)
        p.drawLine(cx, cy - 7, cx, cy + 7)

        p.end()
        return img

    def _run_mock_loop(self) -> None:
        self.sig_stream_state.emit(True, "MOCK 图传在线")
        self.sig_log.emit("OK", "🎥 已启动内置 Mock FPV 仿真图传 (320×240 @ 15fps，带红色色块跟踪与 12B 协议预览)")

        period = 1.0 / max(1.0, self.mock_fps)
        t_start = time.monotonic()
        fps_win_start = t_start
        fps_win_cnt = 0
        cur_fps = self.mock_fps
        seq = 0

        while self._running:
            t0 = time.monotonic()
            seq += 1
            fps_win_cnt += 1
            dt_win = t0 - fps_win_start
            if dt_win >= 0.5:
                cur_fps = fps_win_cnt / dt_win
                fps_win_cnt = 0
                fps_win_start = t0

            qimg = self._build_mock_frame(seq, t0 - t_start, cur_fps)
            self._publish_frame(
                qimg,
                {
                    "fps": cur_fps,
                    "width": qimg.width(),
                    "height": qimg.height(),
                    "rx_frames": seq,
                    "kbps": 0.0,
                    "source": "MOCK FPV",
                    "is_mock": True,
                },
            )

            elapsed = time.monotonic() - t0
            if elapsed < period:
                self._sleep_interruptible(period - elapsed)

        self.sig_stream_state.emit(False, "图传已断开")
        self.sig_log.emit("INFO", "Mock FPV 仿真图传已停止")

    def _run_network_loop(self) -> None:
        parsed = urlparse(self.stream_url)
        use_https = parsed.scheme == "https"
        host = parsed.hostname or "192.168.1.100"
        port = parsed.port or (443 if use_https else DEFAULT_STREAM_PORT)
        req_path = parsed.path or DEFAULT_STREAM_PATH
        if parsed.query:
            req_path = f"{req_path}?{parsed.query}"

        fail_streak = 0
        total_rx_frames = 0

        while self._running:
            conn: Optional[http.client.HTTPConnection] = None
            resp: Optional[http.client.HTTPResponse] = None
            try:
                if fail_streak == 0:
                    self.sig_stream_state.emit(False, f"正在连接 {host}:{port}...")
                    self.sig_log.emit("INFO", f"📡 正在连接 MaixCAM WiFi 图传: {self.stream_url}")

                if use_https:
                    conn = http.client.HTTPSConnection(host, port, timeout=self.connect_timeout_s)
                else:
                    conn = http.client.HTTPConnection(host, port, timeout=self.connect_timeout_s)

                with self._conn_lock:
                    if not self._running:
                        conn.close()
                        break
                    self._active_conn = conn

                conn.connect()
                raw_sock = conn.sock
                with self._conn_lock:
                    if not self._running:
                        conn.close()
                        break
                    self._active_sock = raw_sock

                conn.request(
                    "GET",
                    req_path,
                    headers={
                        "User-Agent": "RM-Sentry-HMI-FPV/1.0",
                        "Accept": "multipart/x-mixed-replace, image/jpeg, */*",
                        "Cache-Control": "no-cache",
                        "Connection": "close",
                    },
                )
                resp = conn.getresponse()
                if resp.status != 200:
                    raise RuntimeError(f"HTTP {resp.status} {resp.reason}")

                # 注意：Connection: close 下 getresponse() 会将 conn.sock 移交给 resp 并置 None，
                # 因此必须对提前捕获的 raw_sock 设置短时间片超时，确保 Windows Winsock 下停止零挂起
                if raw_sock is not None:
                    raw_sock.settimeout(self._poll_slice_s)

                fail_streak = 0
                self.sig_stream_state.emit(True, f"在线 {host}:{port}")
                self.sig_log.emit("OK", f"🎥 WiFi FPV 图传已连接: {self.stream_url}")

                rx_buf = bytearray()
                fps_t0 = time.monotonic()
                last_data_t = fps_t0
                fps_frames = 0
                fps_bytes = 0
                cur_fps = 0.0
                cur_kbps = 0.0

                while self._running:
                    try:
                        if hasattr(resp, "read1"):
                            chunk = resp.read1(65536)  # type: ignore[attr-defined]
                        else:
                            chunk = resp.read(16384)
                    except (TimeoutError, socket.timeout):
                        if not self._running:
                            break
                        if (time.monotonic() - last_data_t) >= self.read_timeout_s:
                            raise TimeoutError(f"超过 {self.read_timeout_s:.1f}s 未收到视频流数据")
                        continue

                    if not chunk:
                        raise ConnectionError("远端推流连接已关闭 (EOF)")

                    last_data_t = time.monotonic()

                    fps_bytes += len(chunk)
                    rx_buf.extend(chunk)
                    jpegs = _extract_jpegs_from_buffer(rx_buf)
                    if not jpegs:
                        continue

                    # ★ 丢旧帧保实时：若单次缓冲中积压了多帧 JPEG，直接丢弃旧帧，仅解码最后一帧！
                    if len(jpegs) > 1:
                        with self._frame_lock:
                            self._dropped_frames += len(jpegs) - 1

                    newest_jpg = jpegs[-1]
                    qimg = QImage.fromData(newest_jpg, "JPG")
                    if qimg.isNull():
                        qimg = QImage.fromData(newest_jpg)
                    if qimg.isNull():
                        continue

                    total_rx_frames += 1
                    fps_frames += 1
                    now_t = time.monotonic()
                    dt_stat = now_t - fps_t0
                    if dt_stat >= 0.6:
                        cur_fps = fps_frames / dt_stat
                        cur_kbps = (fps_bytes * 8.0 / 1000.0) / dt_stat
                        fps_frames = 0
                        fps_bytes = 0
                        fps_t0 = now_t
                        self.sig_stream_state.emit(True, f"{cur_fps:.1f} FPS | {host}")

                    self._publish_frame(
                        qimg,
                        {
                            "fps": cur_fps,
                            "width": qimg.width(),
                            "height": qimg.height(),
                            "rx_frames": total_rx_frames,
                            "kbps": cur_kbps,
                            "source": f"{host}:{port}",
                            "is_mock": False,
                        },
                    )

            except Exception as exc:
                if not self._running:
                    break
                fail_streak += 1
                if fail_streak == 1 or (fail_streak % 5) == 0:
                    retry_hint = (
                        f"{self.reconnect_delay_s:.1f}s 后自动重连 (第 {fail_streak} 次)"
                        if self.auto_reconnect
                        else "自动重连已关闭"
                    )
                    self.sig_log.emit("WARN", f"图传连接断开或超时 ({self.stream_url}): {exc} -> {retry_hint}")

                if not self.auto_reconnect:
                    self.sig_stream_state.emit(False, "连接失败/已断开")
                    break

                self.sig_stream_state.emit(False, f"重连等待 ({fail_streak})...")
                self._sleep_interruptible(self.reconnect_delay_s)

            finally:
                with self._conn_lock:
                    self._active_conn = None
                    self._active_sock = None
                if resp is not None:
                    try:
                        resp.close()
                    except Exception:
                        pass
                if conn is not None:
                    try:
                        conn.close()
                    except Exception:
                        pass

        if not self._running:
            self.sig_stream_state.emit(False, "图传已断开")
            self.sig_log.emit("INFO", "WiFi FPV 图传链路已安全关闭")

    def run(self) -> None:
        self._running = True
        with self._frame_lock:
            self._dropped_frames = 0
            self._gui_pending = False

        if self.use_mock:
            self._run_mock_loop()
        else:
            self._run_network_loop()
        self._running = False


class FpvCanvasWidget(QWidget):
    """FPV 视频渲染画布：支持 0/90/180/270° 旋转、水平/垂直镜像、四角半透明矢量 HUD 叠加与高清截图。"""

    def __init__(self, parent=None) -> None:
        super().__init__(parent)
        self.setMinimumSize(320, 240)
        self.setSizePolicy(QSizePolicy.Policy.Expanding, QSizePolicy.Policy.Expanding)
        self.setFocusPolicy(Qt.FocusPolicy.ClickFocus)

        self._raw_image: Optional[QImage] = None
        self._stream_connected: bool = False
        self._status_text: str = "未连接"
        self._target_url: str = DEFAULT_STREAM_URL

        self.rotate_deg: int = 0
        self.flip_h: bool = False
        self.flip_v: bool = False
        self.show_hud: bool = True

        self._video_meta: dict = {
            "fps": 0.0,
            "width": 0,
            "height": 0,
            "rx_frames": 0,
            "kbps": 0.0,
            "dropped": 0,
            "source": "离线",
            "is_mock": False,
        }
        self._chassis_hud: dict = {
            "serial_ok": False,
            "rtt_ms": 0.0,
            "hz": 0.0,
            "drop_cnt": 0,
            "timeout_cnt": 0,
            "loss_pct": 0.0,
            "x_m": 0.0,
            "y_m": 0.0,
            "yaw_deg": 0.0,
            "yaw_src": "IMU",
            "wasd_on": False,
            "gear_text": "2档 0.30m/s",
            "keys_text": "待命",
            "act_text": "IDLE",
            "appr_mode": 1,
            "appr_mode_name": "GIMBAL_ONLY",
            "appr_state_name": "IDLE",
            "appr_fault": 0,
            "appr_fault_name": "NONE",
            "appr_yaw_deg": 0.0,
            "appr_area": 0,
            "appr_vx": 0.0,
            "appr_omega": 0.0,
            "video_lost_alert": False,
            "est_latency_ms": 0.0,
            "gimbal_ctrl_src": "AUTO_FOLLOW",
            "gimbal_man_yaw": 0.0,
            "gimbal_man_pitch": 0.0,
            "gimbal_keys_text": "",
        }

    def set_frame(self, img: QImage, meta: dict) -> None:
        self._raw_image = img
        self._video_meta.update(meta)
        self.update()

    def clear_frame(self) -> None:
        self._raw_image = None
        self._video_meta["fps"] = 0.0
        self.update()

    def set_stream_status(self, connected: bool, status_text: str, target_url: str) -> None:
        self._stream_connected = connected
        self._status_text = status_text
        self._target_url = target_url
        if not connected:
            self._video_meta["fps"] = 0.0
        self.update()

    def set_transform_options(self, rotate_deg: int, flip_h: bool, flip_v: bool, show_hud: bool) -> None:
        self.rotate_deg = rotate_deg % 360
        self.flip_h = flip_h
        self.flip_v = flip_v
        self.show_hud = show_hud
        self.update()

    def update_chassis_hud(self, **kwargs) -> None:
        self._chassis_hud.update(kwargs)
        if self.show_hud:
            self.update()

    def _get_transformed_image(self) -> Optional[QImage]:
        if self._raw_image is None or self._raw_image.isNull():
            return None
        img = self._raw_image
        if self.rotate_deg != 0:
            tr_rot = QTransform()
            tr_rot.rotate(float(self.rotate_deg))
            img = img.transformed(tr_rot, Qt.TransformationMode.SmoothTransformation)
        if self.flip_h or self.flip_v:
            tr_flip = QTransform()
            tr_flip.scale(-1.0 if self.flip_h else 1.0, -1.0 if self.flip_v else 1.0)
            img = img.transformed(tr_flip, Qt.TransformationMode.SmoothTransformation)
        return img

    @staticmethod
    def _draw_hud_pill(
        painter: QPainter,
        x: int,
        y: int,
        lines: list,
        accent_color: QColor,
        align_right: bool = False,
    ) -> None:
        font = QFont("Consolas", 9, QFont.Weight.Bold)
        painter.setFont(font)
        fm = QFontMetrics(font)
        pad_x, pad_y, line_gap = 9, 6, 3

        max_w = max((fm.horizontalAdvance(line) for line in lines), default=60)
        line_h = fm.height()
        box_w = max_w + pad_x * 2 + 6
        box_h = len(lines) * line_h + max(0, len(lines) - 1) * line_gap + pad_y * 2

        rx = (x - box_w) if align_right else x
        rect = QRectF(rx, y, box_w, box_h)

        painter.setPen(QPen(QColor(accent_color.red(), accent_color.green(), accent_color.blue(), 155), 1.2))
        painter.setBrush(QColor(9, 13, 22, 182))
        painter.drawRoundedRect(rect, 5.0, 5.0)

        # 左侧彩色侧边竖条
        painter.setPen(Qt.PenStyle.NoPen)
        painter.setBrush(accent_color)
        painter.drawRoundedRect(QRectF(rx + 3, y + 4, 3, box_h - 8), 1.5, 1.5)

        painter.setPen(QColor("#F1F5F9"))
        cur_y = y + pad_y + fm.ascent()
        for idx, text in enumerate(lines):
            if idx == 0:
                painter.setPen(accent_color)
            else:
                painter.setPen(QColor("#E2E8F0"))
            painter.drawText(int(rx + pad_x + 5), int(cur_y), text)
            cur_y += line_h + line_gap

    def _paint_scene(self, painter: QPainter, canvas_rect: QRect) -> None:
        painter.setRenderHint(QPainter.RenderHint.Antialiasing, True)
        painter.setRenderHint(QPainter.RenderHint.SmoothPixmapTransform, True)

        # 背景与外框
        painter.fillRect(canvas_rect, QColor("#060A12"))
        painter.setPen(QPen(QColor("#1E293B"), 1))
        painter.drawRect(canvas_rect.adjusted(0, 0, -1, -1))

        transformed = self._get_transformed_image()
        inner = canvas_rect.adjusted(3, 3, -3, -3)

        if transformed is not None and not transformed.isNull():
            iw, ih = transformed.width(), transformed.height()
            scale = min(inner.width() / max(1, iw), inner.height() / max(1, ih))
            dw = max(1, int(round(iw * scale)))
            dh = max(1, int(round(ih * scale)))
            dx = inner.left() + (inner.width() - dw) // 2
            dy = inner.top() + (inner.height() - dh) // 2
            target_rect = QRect(dx, dy, dw, dh)
            painter.drawImage(target_rect, transformed)
            painter.setPen(QPen(QColor("#0284C7"), 1))
            painter.drawRect(target_rect.adjusted(0, 0, -1, -1))
            reticle_rect = target_rect
            # 竖屏 90°/270° 画面较窄时适度外扩四角 HUD 锚点，避免四角胶囊挤压遮挡竖屏视野
            if target_rect.width() < 480 and inner.width() > target_rect.width():
                hud_w = min(inner.width(), 560)
                hud_x = inner.left() + (inner.width() - hud_w) // 2
                hud_rect = QRect(hud_x, target_rect.top(), hud_w, target_rect.height())
            else:
                hud_rect = target_rect
        else:
            reticle_rect = inner
            hud_rect = inner
            # 待命背景占位提示卡
            cx_mid, cy_mid = inner.center().x(), inner.center().y()
            card_w = min(450, max(280, inner.width() - 28))
            card_h = 114
            card = QRectF(cx_mid - card_w / 2, cy_mid - card_h / 2, card_w, card_h)
            painter.setPen(QPen(QColor("#1E3A5F"), 1.2))
            painter.setBrush(QColor(15, 23, 42, 200))
            painter.drawRoundedRect(card, 8.0, 8.0)

            painter.setFont(QFont("Microsoft YaHei", 11, QFont.Weight.Bold))
            painter.setPen(QColor("#00E5FF"))
            painter.drawText(
                card.adjusted(10, 14, -10, -60),
                Qt.AlignmentFlag.AlignHCenter | Qt.AlignmentFlag.AlignTop,
                f"📡 MaixCAM Pro FPV 图传 [{self._status_text}]",
            )
            painter.setFont(QFont("Consolas", 9))
            painter.setPen(QColor("#94A3B8"))
            painter.drawText(
                card.adjusted(12, 46, -12, -10),
                Qt.AlignmentFlag.AlignHCenter | Qt.AlignmentFlag.AlignTop | Qt.TextFlag.TextWordWrap,
                f"目标流: {self._target_url}\n点击「🔍 搜设备」自动发现，或「▶ 连接图传」/ 勾选「Mock图传」",
            )

        if not self.show_hud:
            return

        # ==================== HUD 叠加层（四角半透明胶囊 + 中心战术准星） ====================
        # 1) 中心准星（仅在有画面时绘制在画面光学中心，避免待命时压住提示文字）
        if transformed is not None and not transformed.isNull():
            cx_p = reticle_rect.center().x()
            cy_p = reticle_rect.center().y()
            cross_pen = QPen(QColor(0, 229, 255, 195), 1.4)
            painter.setPen(cross_pen)
            painter.setBrush(Qt.BrushStyle.NoBrush)
            painter.drawEllipse(QPointF(cx_p, cy_p), 20.0, 20.0)
            gap, arm = 6, 30
            painter.drawLine(cx_p - arm, cy_p, cx_p - gap, cy_p)
            painter.drawLine(cx_p + gap, cy_p, cx_p + arm, cy_p)
            painter.drawLine(cx_p, cy_p - arm, cx_p, cy_p - gap)
            painter.drawLine(cx_p, cy_p + gap, cx_p, cy_p + arm)
            painter.setPen(Qt.PenStyle.NoPen)
            painter.setBrush(QColor(250, 204, 21, 225))
            painter.drawEllipse(QPointF(cx_p, cy_p), 2.2, 2.2)

        margin = 8
        meta = self._video_meta
        ch = self._chassis_hud

        # 2) 左上角：图传 FPS / 延迟估计 / 分辨率 / 视频丢失告警
        fps_v = meta.get("fps", 0.0)
        lat_ms = float(ch.get("est_latency_ms", 0.0))
        if transformed is not None:
            res_str = f"{transformed.width()}×{transformed.height()}"
        else:
            res_str = "--×--"
        video_lost = bool(ch.get("video_lost_alert", False))
        mode_tag = "LOST!" if video_lost else ("MOCK" if meta.get("is_mock") else ("LIVE" if self._stream_connected else "IDLE"))
        flip_tag = (
            (" H" if self.flip_h else "") + (" V" if self.flip_v else "")
        ).strip() or "NONE"
        tl_color = QColor("#F43F5E") if video_lost else (QColor("#10B981") if self._stream_connected else QColor("#94A3B8"))
        lat_txt = f"~{lat_ms:.0f}ms" if (self._stream_connected and lat_ms > 0.1) else "--ms"
        self._draw_hud_pill(
            painter,
            hud_rect.left() + margin,
            hud_rect.top() + margin,
            [
                f"FPV [{mode_tag}] {fps_v:4.1f} FPS | LAT {lat_txt}",
                f"RES {res_str} | ROT {self.rotate_deg}° FLIP:{flip_tag}",
            ],
            tl_color,
            align_right=False,
        )

        # 3) 右上角：HC-12 通信状态、往返 RTT 与 drop/timeout
        if ch["serial_ok"]:
            tr_lines = [
                f"HC-12 RTT: {ch['rtt_ms']:.1f}ms | {ch['hz']:.1f}Hz",
                f"DROP:{ch['drop_cnt']} TO:{ch['timeout_cnt']} LOSS:{ch['loss_pct']:.1f}%",
            ]
            tr_color = QColor("#F43F5E") if ch["loss_pct"] >= 10.0 else QColor("#00E5FF")
        else:
            tr_lines = [
                "HC-12 RTT: --.- ms",
                "LINK: DISCONNECTED",
            ]
            tr_color = QColor("#F59E0B")
        self._draw_hud_pill(
            painter,
            hud_rect.right() - margin,
            hud_rect.top() + margin,
            tr_lines,
            tr_color,
            align_right=True,
        )

        # 4) 左下角：底盘实时 X / Y / Yaw
        bl_lines = [
            f"X:{ch['x_m']:+6.3f}m  Y:{ch['y_m']:+6.3f}m",
            f"YAW: {ch['yaw_deg']:+6.2f}° ({ch['yaw_src']})",
        ]
        # 预估两行胶囊高度约 42px
        pill_h_est = 44
        self._draw_hud_pill(
            painter,
            hud_rect.left() + margin,
            max(hud_rect.top() + 56, hud_rect.bottom() - margin - pill_h_est),
            bl_lines,
            QColor("#38BDF8"),
            align_right=False,
        )

        # 5) 右下角：模式二 0x31 状态/故障优先叠加，其余显示 WASD / 动作状态 + S7-06 云台控制源
        appr_mode = int(ch.get("appr_mode", 1))
        appr_fault = int(ch.get("appr_fault", 0))
        gim_src = str(ch.get("gimbal_ctrl_src", "AUTO_FOLLOW"))
        gim_y = float(ch.get("gimbal_man_yaw", 0.0))
        gim_p = float(ch.get("gimbal_man_pitch", 0.0))
        gim_k = str(ch.get("gimbal_keys_text", ""))
        if gim_src == "MANUAL_LOOK":
            gim_line = f"GIM:MANUAL_LOOK Y:{gim_y:+.0f}° P:{gim_p:+.0f}°" + (f" [{gim_k}]" if gim_k else "")
        else:
            gim_line = "GIM:AUTO_FOLLOW (YOLO)"

        if appr_mode == 2 or appr_fault != 0:
            br_lines = [
                f"M2:{ch['appr_mode_name']} | {ch['appr_state_name']} | F:{ch['appr_fault_name']}",
                f"YE:{ch['appr_yaw_deg']:+.1f}° A:{ch['appr_area']} vx:{ch['appr_vx']:+.2f} w:{ch['appr_omega']:+.2f}",
                gim_line,
            ]
            br_color = QColor("#F43F5E") if appr_fault != 0 else QColor("#10B981")
        elif ch["wasd_on"]:
            br_lines = [
                f"WASD: {ch['gear_text']} | KEYS: [{ch['keys_text']}]",
                gim_line,
            ]
            br_color = QColor("#A855F7") if gim_src == "MANUAL_LOOK" else QColor("#10B981")
        else:
            br_lines = [
                f"MODE: {ch['appr_mode_name']} | ACT: {ch['act_text']} | A:{ch['appr_area']}",
                gim_line,
            ]
            br_color = QColor("#A855F7") if gim_src == "MANUAL_LOOK" else QColor("#FACC15")
        br_pill_h = 62 if len(br_lines) >= 3 else pill_h_est
        self._draw_hud_pill(
            painter,
            hud_rect.right() - margin,
            max(hud_rect.top() + 56, hud_rect.bottom() - margin - br_pill_h),
            br_lines,
            br_color,
            align_right=True,
        )

    def paintEvent(self, event) -> None:
        painter = QPainter(self)
        self._paint_scene(painter, self.rect())
        painter.end()

    def save_snapshot(self, save_dir: str, explicit_path: str = "") -> Tuple[bool, str]:
        """一键保存当前 FPV 画面（含旋转/镜像及当前 HUD 开关效果）为 PNG 文件。"""
        try:
            if explicit_path:
                out_path = explicit_path
                os.makedirs(os.path.dirname(os.path.abspath(out_path)), exist_ok=True)
            else:
                os.makedirs(save_dir, exist_ok=True)
                ts = datetime.now().strftime("%Y%m%d_%H%M%S_%f")[:-3]
                out_path = os.path.join(save_dir, f"fpv_{ts}.png")

            w = max(640, self.width())
            h = max(480, self.height())
            snap_img = QImage(w, h, QImage.Format.Format_RGB32)
            painter = QPainter(snap_img)
            self._paint_scene(painter, QRect(0, 0, w, h))
            painter.end()

            ok = snap_img.save(out_path, "PNG")
            if ok:
                return True, out_path
            return False, f"QImage.save 写入失败: {out_path}"
        except Exception as exc:
            return False, str(exc)


class FpvVideoPanel(QWidget):
    """FPV 图传控制栏 + 视频渲染画布复合面板（支持分屏/大屏专注模式切换）。"""

    sig_log = Signal(str, str)
    sig_view_mode_changed = Signal(str)  # "split" | "focus"
    sig_stream_state = Signal(bool, str)  # (connected, desc) 供主窗口做视频丢失 >1s 监督

    def __init__(self, default_mock: bool = False, snapshot_dir: str = "", parent=None) -> None:
        super().__init__(parent)
        self.snapshot_dir = snapshot_dir or os.path.join(os.path.dirname(os.path.abspath(__file__)), "snapshots")
        self.stream_worker = MjpegStreamWorker(self)
        self._discovery_worker: Optional[StreamDiscoveryWorker] = None
        self._view_mode = "split"
        self.is_stream_connected: bool = False
        self.last_frame_mono: float = 0.0
        self.est_latency_ms: float = 0.0
        self._prev_frame_mono: float = 0.0

        root = QVBoxLayout(self)
        root.setContentsMargins(4, 4, 4, 4)
        root.setSpacing(5)

        # ==================== 图传控制栏（两行紧凑防截断布局） ====================
        ctrl_frame = QFrame()
        ctrl_frame.setStyleSheet("background-color:#0D1322;border:1px solid #1E293B;border-radius:5px;")
        ctrl_v = QVBoxLayout(ctrl_frame)
        ctrl_v.setContentsMargins(8, 5, 8, 5)
        ctrl_v.setSpacing(4)

        # 第一行：地址输入 + Mock图传 + 连接/断开 + 自动重连 + 状态徽章
        row1 = QHBoxLayout()
        row1.setSpacing(6)
        lbl_url = QLabel("MaixCAM流:")
        lbl_url.setStyleSheet("color:#94A3B8;font-weight:bold;")
        row1.addWidget(lbl_url)

        self.ed_url = QLineEdit(DEFAULT_STREAM_URL)
        self.ed_url.setPlaceholderText("输入 IP (如 10.34.114.1 / 192.168.x.x) 或点右侧『搜设备』")
        self.ed_url.setMinimumWidth(175)
        self.ed_url.returnPressed.connect(self._on_url_return_pressed)
        row1.addWidget(self.ed_url, 1)

        self.btn_discover = QPushButton("🔍 搜设备")
        self.btn_discover.setToolTip("自动扫描 USB (10.34.x.1) 与局域网内在线的 MaixCAM Pro 图传服务并自动连接")
        self.btn_discover.clicked.connect(self.start_auto_discover)
        row1.addWidget(self.btn_discover)

        self.chk_fpv_mock = QCheckBox("Mock图传")
        self.chk_fpv_mock.setChecked(default_mock)
        self.chk_fpv_mock.setStyleSheet("color:#FF9100;font-weight:bold;")
        row1.addWidget(self.chk_fpv_mock)

        self.btn_connect_fpv = QPushButton("▶ 连接图传")
        self.btn_connect_fpv.setStyleSheet("background-color:#0284C7;color:#FFFFFF;padding:4px 11px;")
        self.btn_connect_fpv.clicked.connect(self.toggle_stream)
        row1.addWidget(self.btn_connect_fpv)

        self.chk_reconnect = QCheckBox("自动重连")
        self.chk_reconnect.setChecked(True)
        self.chk_reconnect.toggled.connect(self.stream_worker.set_auto_reconnect)
        row1.addWidget(self.chk_reconnect)

        self.lbl_stream_badge = QLabel("● 未连接")
        self.lbl_stream_badge.setStyleSheet("color:#94A3B8;font-weight:bold;padding:0 4px;")
        row1.addWidget(self.lbl_stream_badge)

        ctrl_v.addLayout(row1)

        # 第二行：旋转下拉 (适配竖屏 90° 安装) + 水平/垂直镜像 + HUD 叠加 + 截图 + 分屏/大屏切换
        row2 = QHBoxLayout()
        row2.setSpacing(6)

        lbl_rot = QLabel("旋转:")
        lbl_rot.setStyleSheet("color:#94A3B8;")
        row2.addWidget(lbl_rot)

        self.cmb_rotate = QComboBox()
        self.cmb_rotate.addItem("0° (横屏)", 0)
        self.cmb_rotate.addItem("90° (竖装顺时针)", 90)
        self.cmb_rotate.addItem("180° (倒装)", 180)
        self.cmb_rotate.addItem("270° (竖装逆时针)", 270)
        self.cmb_rotate.setFixedWidth(132)
        self.cmb_rotate.currentIndexChanged.connect(self._sync_canvas_options)
        row2.addWidget(self.cmb_rotate)

        self.chk_flip_h = QCheckBox("水平镜像")
        self.chk_flip_h.toggled.connect(self._sync_canvas_options)
        row2.addWidget(self.chk_flip_h)

        self.chk_flip_v = QCheckBox("垂直镜像")
        self.chk_flip_v.toggled.connect(self._sync_canvas_options)
        row2.addWidget(self.chk_flip_v)

        self.chk_hud = QCheckBox("HUD叠加")
        self.chk_hud.setChecked(True)
        self.chk_hud.setStyleSheet("color:#00E5FF;font-weight:bold;")
        self.chk_hud.toggled.connect(self._sync_canvas_options)
        row2.addWidget(self.chk_hud)

        self.btn_snapshot = QPushButton("📷 截图PNG")
        self.btn_snapshot.clicked.connect(self.trigger_snapshot)
        row2.addWidget(self.btn_snapshot)

        row2.addStretch()

        self.btn_mode_split = QPushButton("📺 驾驶分屏(FPV+曲线)")
        self.btn_mode_split.clicked.connect(lambda: self.set_view_mode("split"))
        row2.addWidget(self.btn_mode_split)

        self.btn_mode_focus = QPushButton("🖥 FPV大屏专注")
        self.btn_mode_focus.clicked.connect(lambda: self.set_view_mode("focus"))
        row2.addWidget(self.btn_mode_focus)

        ctrl_v.addLayout(row2)
        root.addWidget(ctrl_frame)

        # ==================== FPV 视频主渲染区 ====================
        self.canvas = FpvCanvasWidget(self)
        root.addWidget(self.canvas, 1)

        # 信号连接
        self.stream_worker.sig_frame_ready.connect(self._on_worker_frame_ready)
        self.stream_worker.sig_stream_state.connect(self._on_worker_stream_state)
        self.stream_worker.sig_log.connect(self.sig_log)

        self._update_mode_buttons_style()
        self._sync_canvas_options()

    def _on_url_return_pressed(self) -> None:
        norm = normalize_stream_url(self.ed_url.text())
        self.ed_url.setText(norm)
        self.ed_url.clearFocus()
        self.canvas.setFocus()
        if self.stream_worker.isRunning():
            self.stop_stream()
        self.start_stream()

    def _sync_canvas_options(self) -> None:
        rot_deg = int(self.cmb_rotate.currentData() or 0)
        self.canvas.set_transform_options(
            rotate_deg=rot_deg,
            flip_h=self.chk_flip_h.isChecked(),
            flip_v=self.chk_flip_v.isChecked(),
            show_hud=self.chk_hud.isChecked(),
        )

    def _update_mode_buttons_style(self) -> None:
        active_qss = (
            "background-color:#0284C7;color:#FFFFFF;border:1px solid #00E5FF;"
            "font-weight:bold;padding:4px 9px;"
        )
        idle_qss = (
            "background-color:#1E293B;color:#CBD5E1;border:1px solid #334155;"
            "padding:4px 9px;"
        )
        if self._view_mode == "focus":
            self.btn_mode_focus.setStyleSheet(active_qss)
            self.btn_mode_split.setStyleSheet(idle_qss)
        else:
            self.btn_mode_split.setStyleSheet(active_qss)
            self.btn_mode_focus.setStyleSheet(idle_qss)

    def set_view_mode(self, mode: str) -> None:
        if mode not in ("split", "focus"):
            return
        if self._view_mode != mode:
            self._view_mode = mode
            self._update_mode_buttons_style()
            self.sig_view_mode_changed.emit(mode)

    def toggle_view_mode(self) -> None:
        self.set_view_mode("focus" if self._view_mode == "split" else "split")

    def start_stream(self) -> None:
        if self.stream_worker.isRunning():
            return
        use_mock = self.chk_fpv_mock.isChecked()
        norm_url = normalize_stream_url(self.ed_url.text())
        if not use_mock:
            self.ed_url.setText(norm_url)
        self.ed_url.clearFocus()
        self.canvas.setFocus()
        self.canvas.set_stream_status(False, "连接中...", "MOCK FPV" if use_mock else norm_url)
        self.stream_worker.configure(
            url=norm_url,
            use_mock=use_mock,
            auto_reconnect=self.chk_reconnect.isChecked(),
        )
        self.stream_worker.start()
        self.btn_connect_fpv.setText("■ 断开图传")
        self.btn_connect_fpv.setStyleSheet("background-color:#475569;color:#FFFFFF;padding:4px 11px;")

    def stop_stream(self) -> None:
        if self._discovery_worker is not None and self._discovery_worker.isRunning():
            self._discovery_worker.wait(900)
        if self.stream_worker.isRunning():
            self.stream_worker.stop_stream()
            self.stream_worker.wait(1200)
        self.btn_connect_fpv.setText("▶ 连接图传")
        self.btn_connect_fpv.setStyleSheet("background-color:#0284C7;color:#FFFFFF;padding:4px 11px;")
        self.canvas.set_stream_status(False, "未连接", normalize_stream_url(self.ed_url.text()))

    def start_auto_discover(self) -> None:
        """后台自动扫描本机 USB 与局域网内在线的 MaixCAM Pro 图传地址。"""
        if self._discovery_worker is not None and self._discovery_worker.isRunning():
            return
        self.btn_discover.setEnabled(False)
        self.btn_discover.setText("扫描中...")
        self.sig_log.emit("INFO", "🔍 正在扫描 USB 与局域网中在线的 MaixCAM Pro (:8080/health)...")
        self._discovery_worker = StreamDiscoveryWorker(self.ed_url.text(), self)
        self._discovery_worker.sig_found.connect(self._on_discover_finished)
        self._discovery_worker.start()

    def _on_discover_finished(self, found: list) -> None:
        self.btn_discover.setEnabled(True)
        self.btn_discover.setText("🔍 搜设备")
        if not found:
            self.sig_log.emit(
                "WARN",
                "未扫描到在线的 MaixCAM Pro (:8080)，请确认 maixcam_blob_uart_stream.py 已启动或手动填写 IP。",
            )
            return

        best = found[0]
        all_urls = ", ".join(item["url"] for item in found)
        self.sig_log.emit("OK", f"🎯 自动发现 MaixCAM Pro 图传服务: {all_urls} -> 自动接入 {best['url']}")
        self.chk_fpv_mock.setChecked(False)
        self.ed_url.setText(best["url"])
        if self.stream_worker.isRunning():
            self.stop_stream()
        self.start_stream()

    def toggle_stream(self) -> None:
        if self.stream_worker.isRunning():
            self.stop_stream()
        else:
            self.start_stream()

    def _on_worker_frame_ready(self) -> None:
        img, meta = self.stream_worker.take_latest_frame()
        if img is not None and not img.isNull():
            now_m = time.monotonic()
            if self._prev_frame_mono > 0.0:
                dt_ms = (now_m - self._prev_frame_mono) * 1000.0
                if 5.0 <= dt_ms <= 2000.0:
                    # 帧间隔 + 编码/传输保守余量 (~35ms) 作为实时端到端延迟参考估计
                    inst_lat = dt_ms + 35.0
                    self.est_latency_ms = inst_lat if self.est_latency_ms <= 0.1 else (0.75 * self.est_latency_ms + 0.25 * inst_lat)
            self._prev_frame_mono = now_m
            self.last_frame_mono = now_m
            self.canvas.set_frame(img, meta)

    def _on_worker_stream_state(self, connected: bool, desc: str) -> None:
        self.is_stream_connected = connected
        target_str = "MOCK FPV (320×240)" if self.chk_fpv_mock.isChecked() else normalize_stream_url(self.ed_url.text())
        self.canvas.set_stream_status(connected, desc, target_str)
        if connected:
            self.lbl_stream_badge.setText(f"● {desc}")
            self.lbl_stream_badge.setStyleSheet("color:#10B981;font-weight:bold;padding:0 4px;")
            self.btn_connect_fpv.setText("■ 断开图传")
            self.btn_connect_fpv.setStyleSheet("background-color:#475569;color:#FFFFFF;padding:4px 11px;")
        else:
            is_running = self.stream_worker.isRunning()
            self.lbl_stream_badge.setText(f"● {desc}")
            color = "#F43F5E" if is_running else "#94A3B8"
            self.lbl_stream_badge.setStyleSheet(f"color:{color};font-weight:bold;padding:0 4px;")
            if not is_running:
                self.btn_connect_fpv.setText("▶ 连接图传")
                self.btn_connect_fpv.setStyleSheet("background-color:#0284C7;color:#FFFFFF;padding:4px 11px;")
        self.sig_stream_state.emit(connected, desc)

    def trigger_snapshot(self, explicit_path: str = "") -> Optional[str]:
        ok, info = self.canvas.save_snapshot(self.snapshot_dir, explicit_path=explicit_path)
        if ok:
            self.sig_log.emit("OK", f"📸 FPV 画面截图已保存: {info}")
            return info
        self.sig_log.emit("ERR", f"FPV 截图保存失败: {info}")
        return None
