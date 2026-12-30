"""
MaixCAM Pro NPU YOLO 目标检测与 12 字节二进制串口发帧脚本 — 【S7-01 v4 无手静置+逆光增强版】
文件位置: D:\\stm32\\stm32f4\\breath\\TOOL\\yolo_model\\v4\\maixcam_yolo_uart_v4.py

【与 S6-02 基线脚本 TOOL\\yolo_model\\v3\\maixcam_yolo_uart_v3.py 的严格兼容说明】
  1. 12 字节定长二进制帧协议 100% 锁死不变（逐字沿用 pack_blob_frame）：
     [0]=0xAA [1]=0x55 [2]=0x0C [3]=0x01 [4..5]=cx(u16 LE) [6..7]=cy(u16 LE)
     [8..9]=area(u16 LE) [10]=XOR([0..9]) [11]=0x0D
     无目标发 cx=0, cy=0, area=0（area==0 区分 NO_TGT 与 >500ms TIMEOUT）。
  2. MaixPy v4.12.5 三条排障 100% 保留不变：
     rm_default_comm_listener() + pinmap A16=UART0_TX + NPU 前开 uart.UART (termios 兜底)。
  3. 仅将模型切换为 S7-01 重训模型 model_340099.mud；
     旧 v3 (model_340040 / maixcam_yolo_uart_v3.py) 与 v2 (model_339564 / maixcam_yolo_uart.py)
     全部零改动保留作一键回退。
"""

import math
import os
import struct
from maix import app, camera, comm, display, image, nn, pinmap, time, uart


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


# ===================== 版本标识与 YOLO 跟踪参数 (S7-01 v4) =====================
SCRIPT_VERSION   = "YOLO-S7-01"
MODEL_CANDIDATES = [
    "/root/models/maixhub/340099/model_340099.mud",
    "/maixapp/apps/detector_340099/model_340099.mud",
    "model_340099.mud",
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
DISP_DIV         = 8
# =========================================================================


def pack_blob_frame(cx: int, cy: int, area: int) -> bytes:
    """打包 12 字节定长二进制帧（逐字沿用旧脚本，与 STM32 vision.c 协议 100% 一致）"""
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


def resolve_model_path() -> str:
    for p in MODEL_CANDIDATES:
        if os.path.exists(p):
            return p
    raise FileNotFoundError(f"YOLO v4 model not found! Tried: {MODEL_CANDIDATES}")


def main():
    model_file = resolve_model_path()

    # MaixPy v4.12+ 默认会在 /dev/ttyS0 启动 Maix Comm Protocol 监听线程，
    # 必须先释放该默认监听、锁定 A16=UART0_TX，并在初始化 NPU/相机之前打开串口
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
    disp = display.Display()

    locked = False
    hit_streak = 0
    miss_streak = 0
    jump_streak = 0
    smooth_cx = 0.0
    smooth_cy = 0.0
    last_area = 0
    last_score = 0.0
    frame_idx = 0
    last_log_ms = 0

    print(
        "MaixCAM YOLO UART started:",
        SCRIPT_VERSION,
        model_file,
        f"cam={CAM_W}x{CAM_H}",
        f"in={detector.input_width()}x{detector.input_height()}",
        UART_PORT,
        UART_BAUD,
    )

    while not app.need_exit():
        t0 = time.ticks_ms()
        img = cam.read()

        t_inf0 = time.ticks_ms()
        objs = detector.detect(img, conf_th=CONF_TRACK, iou_th=IOU_TH)
        inf_ms = time.ticks_ms() - t_inf0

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
                img.draw_rect(best.x, best.y, best.w, best.h, color=image.COLOR_GREEN, thickness=2)
                img.draw_cross(cx, cy, color=image.COLOR_RED, size=6, thickness=2)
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

        serial_dev.write(pack_blob_frame(cx, cy, area))

        frame_idx += 1
        if (frame_idx % DISP_DIV) == 0:
            img.draw_cross(CAM_W // 2, CAM_H // 2, color=image.COLOR_YELLOW, size=5, thickness=1)
            img.draw_string(4, 4, f"CX:{cx} CY:{cy} A:{area}", color=image.COLOR_GREEN, scale=1.0)
            img.draw_string(
                4,
                222,
                f"{SCRIPT_VERSION} S:{last_score:.2f} {inf_ms}ms {'LOCK' if locked else 'NO_TGT'}",
                color=image.COLOR_YELLOW,
                scale=1.0,
            )
            disp.show(img)

        dt = time.ticks_ms() - t0
        if dt < FRAME_PERIOD_MS:
            time.sleep_ms(FRAME_PERIOD_MS - dt)
        fps = int(1000 / max(1, time.ticks_ms() - t0))

        now = time.ticks_ms()
        if now - last_log_ms >= 1000:
            last_log_ms = now
            print(f"TX cx={cx:3d} cy={cy:3d} A={area:5d} s={last_score:.2f} inf={inf_ms:2d}ms fps={fps:2d}")


if __name__ == "__main__":
    main()
