"""
MaixCAM Pro NPU YOLO 目标检测与 12 字节二进制串口发帧脚本 — 【S5-01 正式版】
文件位置: D:\\stm32\\stm32f4\\breath\\TOOL\\maixcam_yolo_uart.py

【与旧色块基线脚本 maixcam_blob_uart_v5_f04.py 的严格兼容说明】
  1. 12 字节定长二进制帧协议 100% 锁死不变（逐字沿用 pack_blob_frame）：
     [0]=0xAA [1]=0x55 [2]=0x0C [3]=0x01 [4..5]=cx(u16 LE) [6..7]=cy(u16 LE)
     [8..9]=area(u16 LE) [10]=XOR([0..9]) [11]=0x0D
     无目标发 cx=0, cy=0, area=0（area==0 区分 NO_TGT 与 >500ms TIMEOUT）。
  2. 坐标系 100% 与旧色块一致（320x240 物理画面坐标，不交换 x/y、不旋转、不归一化）：
     MaixCAM Pro 竖屏 90° 安装，STM32 follow.c 已按原始 320x240 物理坐标标定
     （右 cy>120、左 cy<120、上 cx>160、下 cx<160）。
     nn.YOLOv5.detect() 自动 FIT_CONTAIN 缩放并将检测框映射回原始 320x240 坐标。
  3. STM32 端 vision.c / follow.c / 通信层零改动。
  4. 模型来源：MaixHub 云端迁移训练 YOLOv5s (320x320 INT8, 200 张近中远景, 150 epochs, val_acc=1.0)
     本地备份：D:\\stm32\\stm32f4\\breath\\TOOL\\yolo_model\\v2_320\\model_339564.mud(.cvimodel)
     板端路径：/root/models/maixhub/339564/model_339564.mud

【硬件接线（单向抗 EMI 接法，3.3V TTL，独立 5V 供电 + 共地）】
  - MaixCAM IO13 (UART0_TX / /dev/ttyS0) -> STM32F407 PC11 (USART3_RX)
  - MaixCAM GND                          -> STM32F407 GND（与 IO13 紧密双绞）
  - MaixCAM IO12 (UART0_RX)              -> 悬空不接（防止电机 EMI 唤醒 Linux 终端）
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

# ===================== 版本标识与 YOLO 跟踪参数 (S5-01) =====================
SCRIPT_VERSION   = "YOLO-S5-01"
MODEL_PATH       = "/root/models/maixhub/339564/model_339564.mud"
CAM_W            = 320
CAM_H            = 240
UART_PORT        = "/dev/ttyS0"
UART_BAUD        = 115200

# 双阈值置信度滞回：放宽运动模糊容忍度，防止快速移动中丢锁（单类专属模型误检极低）
CONF_ACQUIRE     = 0.40
CONF_TRACK       = 0.25
IOU_TH           = 0.45
MIN_BOX_AREA     = 120      # 兼容远距离小目标（目标有效时 area 钳位 1~65535）

# 低延迟透传平滑（关键：STM32 follow.c:317 已有 0.45/0.85 低通与 2 帧唤醒，
# MaixCAM 侧必须避免双重重滤波叠加相位滞后导致“憋住->蹿一下”的顿挫感）
CONFIRM_FRAMES   = 1        # YOLO 高置信度直锁，避免与 STM32 2 帧唤醒叠加起步迟滞
MAX_JUMP_PX      = 120.0    # 放宽快速甩动时的单帧位移上限，防运动中拒锁
HOLD_MISS_FRAMES = 5        # 短暂抗运动模糊/边缘漏检保持不断流，真遮挡 ~150ms 即转 NO_TGT
ALPHA_STILL      = 0.72     # 仅轻度抹平网格毛刺，把主滤波交给 STM32 follow.c，消除双重滞后
ALPHA_FAST       = 0.95     # 中大位移几乎零延迟跟手
FAST_MOVE_PX     = 10.0
FRAME_PERIOD_MS  = 25       # 消除多余 sleep，保证串口实收稳锁 ~30~38fps（帧间隔 >>2ms IDLE 分帧）
DISP_DIV         = 8        # 每 8 帧刷 1 次板载屏，最大化释放 NPU+串口帧率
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


def main():
    model_file = MODEL_PATH
    if not os.path.exists(model_file):
        fallback = "model_339564.mud"
        if os.path.exists(fallback):
            model_file = fallback
        else:
            raise FileNotFoundError(f"YOLO model not found: {MODEL_PATH}")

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

        # 优先发 12 字节二进制帧（无目标发 cx=0, cy=0, area=0）
        serial_dev.write(pack_blob_frame(cx, cy, area))

        # 屏幕预览在节拍补偿之前执行，让 sleep_ms 自动吸收刷屏耗时，保证串口实发稳达 ~30fps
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

        # 稳定约 30fps（帧间隔 >= 15ms，保证 STM32 USART3 IDLE 分帧）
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
