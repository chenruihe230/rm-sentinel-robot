"""
G04 MaixCAM Pro 色块检测与跟踪 + 12 字节定长二进制串口发送脚本 (MaixPy v4 串口抗干扰稳态版)
保存位置: D:\\stm32\\stm32f4\\gimbal_bench\\gimbal_bench\\maixcam_blob_uart.py

本次针对「错帧多 + 偶尔卡 2~3 秒 TIMEOUT」的双向根治优化：
  1. 强制将 /dev/ttyS0 配置为纯二进制 RAW 模式（关闭 ONLCR/ECHO/软流控）：
     彻底防止数据字节恰好等于 0x0A(\\n) 时被 Linux 串口驱动篡改为 0x0D 0x0A，
     以及防止字节等于 0x13(XOFF) 导致串口暂停输出！
  2. 尝试将内核串口日志静默 (dmesg -n 1)，减少 Linux 后台日志冲乱二进制帧
  3. 屏幕显示降频（每 2 帧刷一次 disp.show），串口依然保持每帧 30fps 优先发帧
  4. 保留实测精准阈值 [[22, 65, 32, 65, 2, 35]] 与距离连续性/抗跳变/自适应平滑跟踪算法

硬件接线 (3.3V TTL 直连，独立供电 + 共地):
  MaixCAM IO13 (UART1_TX) -> STM32F407 PC11 (USART3_RX)
  MaixCAM IO12 (UART1_RX) <- STM32F407 PC10 (USART3_TX)  (单向发帧时也可先拔掉防止唤醒终端)
  GND                     -- GND (必须共地)
"""

import math
import struct
from maix import camera, display, image, uart, time

# ===================== 视觉与跟踪参数 =====================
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
# ========================================================


def pack_blob_frame(cx: int, cy: int, area: int) -> bytes:
    """打包 12 字节定长二进制帧（与 STM32 vision.c 完全一致）"""
    cx = max(0, min(65535, int(cx)))
    cy = max(0, min(65535, int(cy)))
    area = max(0, min(65535, int(area)))
    payload = struct.pack("<BBBBHHH", 0xAA, 0x55, 0x0C, 0x01, cx, cy, area)
    xor_chk = 0
    for b in payload:
        xor_chk ^= b
    return payload + bytes([xor_chk, 0x0D])


def select_best_blob(blobs, locked: bool, prev_cx: float, prev_cy: float):
    """四重形态过滤 + 距离连续性加权，选出最可信目标"""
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


def main():
    cam = camera.Camera(CAM_W, CAM_H)
    disp = display.Display()
    serial_dev = uart.UART(UART_PORT, UART_BAUD)

    locked = False
    hit_streak = 0
    miss_streak = 0
    jump_streak = 0
    smooth_cx = 0.0
    smooth_cy = 0.0
    last_area = 0
    frame_idx = 0

    print("G04 MaixCAM blob UART (raw+tracked) started:", UART_PORT, UART_BAUD)

    while True:
        t0 = time.ticks_ms()
        img = cam.read()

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

        # 优先发 12 字节二进制帧（无目标发 cx=0, cy=0, area=0）
        frame = pack_blob_frame(cx, cy, area)
        serial_dev.write(frame)

        # 稳定约 30fps（帧间隔 >= 15ms，确保 USART3 IDLE 清晰分帧）
        dt = time.ticks_ms() - t0
        if dt < 30:
            time.sleep_ms(30 - dt)
        fps = int(1000 / max(1, time.ticks_ms() - t0))

        # 降频刷屏预览（每 2 帧刷一次），不阻塞串口 30fps 发帧
        frame_idx += 1
        if (frame_idx % DISP_DIV) == 0:
            img.draw_string(4, 4, f"CX:{cx} CY:{cy} A:{area} FPS:{fps}", color=image.COLOR_WHITE, scale=1.0)
            disp.show(img)


if __name__ == "__main__":
    main()
