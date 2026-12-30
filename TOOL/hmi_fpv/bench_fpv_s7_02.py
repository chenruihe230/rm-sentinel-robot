"""
S7-02 PC 侧 FPV 独立链路自动化基准测量脚本（纯标准库、纯观察链、只读拉流）
用法：
  python bench_fpv_s7_02.py --ip 192.168.x.x --duration 10
自动采集并输出 S7-02 全部定量指标：
  1. 无客户端对照：连续 3 秒读取 /health 验证 fpv_enc_count 增量 = 0（零编码开销）与 uart_fps 基线
  2. 单客户端拉流（默认 10s）：实际 FPV 帧率、分辨率、平均单帧大小、带宽 (Mbps/KB/s)、帧间隔 P50/P95、
     以及同阶段 /health 中的 uart_fps 对比
  3. 断线自动重连耗时：主动断开后重新建链收到首帧的耗时 (ms)
  4. HTTP /health 往返 RTT（作为网络传输基线，配合画面毫秒时间戳评估端到端延迟）
"""

import argparse
import http.client
import json
import statistics
import time


def get_health(ip: str, port: int, timeout: float = 2.0):
    t0 = time.perf_counter()
    conn = http.client.HTTPConnection(ip, port, timeout=timeout)
    try:
        conn.request("GET", "/health", headers={"Connection": "close"})
        resp = conn.getresponse()
        body = resp.read()
        rtt_ms = (time.perf_counter() - t0) * 1000.0
        if resp.status != 200:
            raise RuntimeError(f"/health HTTP {resp.status}")
        return json.loads(body.decode("utf-8")), rtt_ms
    finally:
        conn.close()


def jpeg_dim(data: bytes):
    i = 2
    n = len(data)
    while i + 8 < n:
        if data[i] != 0xFF:
            break
        m = data[i + 1]
        if m in (0xC0, 0xC1, 0xC2):
            h = (data[i + 5] << 8) + data[i + 6]
            w = (data[i + 7] << 8) + data[i + 8]
            return w, h
        length = (data[i + 2] << 8) + data[i + 3]
        if length < 2:
            break
        i += 2 + length
    return 0, 0


def read_next_jpeg(sock_fp, buf: bytearray):
    while True:
        soi = buf.find(b"\xff\xd8")
        if soi != -1:
            eoi = buf.find(b"\xff\xd9", soi + 2)
            if eoi != -1:
                jpg = bytes(buf[soi : eoi + 2])
                del buf[: eoi + 2]
                return jpg
            if soi > 0:
                del buf[:soi]
        elif len(buf) > 256 * 1024:
            del buf[:-16]
        chunk = sock_fp.read(8192)
        if not chunk:
            return b""
        buf.extend(chunk)


def run_bench(ip: str, port: int, duration: float):
    print(f"=== S7-02 FPV Benchmark -> http://{ip}:{port} ===")

    # 1) 无客户端零编码开销对照（3 秒）
    h0, rtt0 = get_health(ip, port)
    time.sleep(3.0)
    h1, rtt1 = get_health(ip, port)
    enc_delta_idle = h1.get("fpv_enc_count", 0) - h0.get("fpv_enc_count", 0)
    print(
        f"[W3 No-Client 3s] clients={h0.get('clients')}->{h1.get('clients')} | "
        f"enc_count_delta={enc_delta_idle} (expect 0) | "
        f"uart_fps={h0.get('uart_fps')}->{h1.get('uart_fps')} | "
        f"health_RTT={rtt0:.1f}/{rtt1:.1f} ms"
    )

    # 2) 单客户端拉流测量
    conn = http.client.HTTPConnection(ip, port, timeout=4.0)
    t_conn0 = time.perf_counter()
    conn.request("GET", "/stream", headers={"Connection": "close"})
    resp = conn.getresponse()
    if resp.status != 200:
        raise RuntimeError(f"/stream HTTP {resp.status}")

    buf = bytearray()
    first_jpg = read_next_jpeg(resp, buf)
    first_frame_ms = (time.perf_counter() - t_conn0) * 1000.0
    w, h = jpeg_dim(first_jpg)
    frame_sizes = [len(first_jpg)]
    intervals_ms = []
    t_prev = time.perf_counter()
    t_end = t_prev + duration

    while time.perf_counter() < t_end:
        jpg = read_next_jpeg(resp, buf)
        if not jpg:
            break
        t_now = time.perf_counter()
        intervals_ms.append((t_now - t_prev) * 1000.0)
        t_prev = t_now
        frame_sizes.append(len(jpg))

    elapsed = max(0.001, t_prev - (t_end - duration))
    h_active, rtt_act = get_health(ip, port)
    conn.close()

    total_frames = len(frame_sizes)
    total_bytes = sum(frame_sizes)
    fps = (total_frames - 1) / elapsed if total_frames > 1 else 0.0
    kbps = (total_bytes * 8.0 / 1000.0) / elapsed
    avg_kb = (total_bytes / total_frames) / 1024.0 if total_frames else 0.0
    p50 = statistics.median(intervals_ms) if intervals_ms else 0.0
    p95 = sorted(intervals_ms)[int(0.95 * (len(intervals_ms) - 1))] if intervals_ms else 0.0
    enc_ms = float(h_active.get("fpv_enc_ms", 0.0))
    est_e2e_ms = enc_ms + (rtt_act * 0.5) + p50  # 编码 + 单向网络 + 1 帧周期预算估算

    print(
        f"[W2 Single-Client {elapsed:.1f}s] res={w}x{h} | frames={total_frames} | "
        f"FPV_FPS={fps:.2f} | avg_frame={avg_kb:.1f} KB | BW={kbps/1000.0:.2f} Mbps ({kbps:.0f} kbps) | "
        f"dt_P50={p50:.1f}ms dt_P95={p95:.1f}ms | first_frame={first_frame_ms:.1f}ms"
    )
    print(
        f"[W2 Device Health Active] uart_fps={h_active.get('uart_fps')} | "
        f"yolo_inf={h_active.get('yolo_inf_ms')}ms | fpv_enc={enc_ms:.1f}ms | "
        f"level={h_active.get('fpv_level')} | health_RTT={rtt_act:.1f}ms | "
        f"est_e2e<= {est_e2e_ms:.1f}ms | control_over_wifi={h_active.get('control_over_wifi')}"
    )

    # 3) 断线自动重连恢复耗时测量
    time.sleep(0.5)
    t_rec0 = time.perf_counter()
    conn2 = http.client.HTTPConnection(ip, port, timeout=4.0)
    try:
        conn2.request("GET", "/stream", headers={"Connection": "close"})
        resp2 = conn2.getresponse()
        buf2 = bytearray()
        jpg2 = read_next_jpeg(resp2, buf2)
        reconn_ms = (time.perf_counter() - t_rec0) * 1000.0
        print(f"[W2 Reconnect] HTTP {resp2.status} | first_frame_after_reconnect={reconn_ms:.1f} ms | size={len(jpg2)} B")
    finally:
        conn2.close()

    # 4) 断开 2.5 秒（待 TCP 清理）后再验 3 秒零编码恢复
    time.sleep(2.5)
    h2, _ = get_health(ip, port)
    time.sleep(3.0)
    h3, _ = get_health(ip, port)
    enc_delta_after = h3.get("fpv_enc_count", 0) - h2.get("fpv_enc_count", 0)
    print(
        f"[W3 Post-Disconnect 3s] clients={h2.get('clients')}->{h3.get('clients')} | "
        f"enc_count_delta={enc_delta_after} (expect 0) | uart_fps={h3.get('uart_fps')}"
    )


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description="S7-02 FPV Link Benchmark")
    parser.add_argument("--ip", default="10.34.113.1", help="MaixCAM WiFi or USB IP")
    parser.add_argument("--port", type=int, default=8080, help="FPV HTTP port")
    parser.add_argument("--duration", type=float, default=10.0, help="Stream measure seconds")
    args = parser.parse_args()
    run_bench(args.ip, args.port, args.duration)
