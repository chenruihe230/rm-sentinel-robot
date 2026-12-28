"""
MaixCAM Pro 红色色块识别与 12 字节二进制串口发帧脚本 — 【v5 (F04 整机联调优化版)】
文件位置: D:\\stm32\\stm32f4\\breath\\TOOL\\maixcam_blob_uart_v5_f04.py

【版本变更说明（相对沙盒 v4 maixcam_blob_uart.py，沙盒原文件零改动）】
  1. 12 字节定长二进制帧协议 100% 锁死不变：
     [0]=0xAA [1]=0x55 [2]=0x0C [3]=0x01 [4..5]=cx(u16 LE) [6..7]=cy(u16 LE)
     [8..9]=area(u16 LE) [10]=XOR([0..9]) [11]=0x0D（无目标发 cx=0, cy=0, area=0）
  2. 解决「近处反光/艳红反而识别不到 + 误框地板/墙面」：
     - 旧阈值 [[22, 65, 32, 65, 2, 35]] 的 L/A/B 上限过窄，靠近反光(L>65)或鲜红(A>65)即丢失
     - 新阈值 [[15, 88, 30, 127, -5, 65]]：放宽亮度域 L(15~88) 且 A 不截顶(30~127)，同时 A>=30 滤除低饱和背景
  3. 解决「稍远漏检 + 闭环相位滞后抖动」：
     - 放宽面积/像素下限（AREA=200, PIXELS=150, FILL>=0.38）兼顾远近目标
     - ALPHA_STILL 由 0.35 提至 0.50 减少滤波滞后；锁定目标后加强距离连续性权重防背景跳框
  4. 新增屏幕正中十字 + 底角实时 LAB 均值读数（仅用于现场快速核对阈值，不影响串口 30fps 发帧）

【硬件接线（F04 推荐单向抗 EMI 接法，3.3V TTL，独立 5V 供电 + 共地）】
  - MaixCAM IO13 (UART1_TX) -> STM32F407 PC11 (USART3_RX)
  - MaixCAM GND             -> STM32F407 GND（与 IO13 紧密双绞，远离步进/底盘电机动力线）
  - MaixCAM IO12 (UART1_RX) -> 建议悬空不接（防止电机 EMI 唤醒 Linux 终端吐乱码）
"""

import math
import struct
from maix import camera, display, image, uart, time

# ===================== 版本标识与视觉跟踪参数 (v5.3-F05) =====================
SCRIPT_VERSION   = "v5.3-F05"
CAM_W            = 320
CAM_H            = 240
UART_PORT        = "/dev/ttyS0"
UART_BAUD        = 115200

# 现场实测黄金阈值 (红块标准 LAB=40,60,45 vs 手指 LAB=45,20,12)
BLOB_THRESHOLDS  = [[18, 85, 42, 127, 22, 85]]

# 过滤背景小红杂物与物理顶部边缘误框（竖屏 90° 安装：物理画面顶部对应 x 靠近 CAM_W=320 一侧）
TOP_MARGIN_PX    = 28       # 排除物理画面最顶部 28px（顶灯/天花板边缘误框区），不改 12B 帧协议
AREA_THRESHOLD   = 650
PIXELS_THRESHOLD = 450
MIN_FILL_RATIO   = 0.48
MIN_ASPECT_RATIO = 0.35
MAX_ASPECT_RATIO = 2.80

# 锁定连续性与低滞后平滑
CONFIRM_FRAMES   = 2
MAX_JUMP_PX      = 85.0
HOLD_MISS_FRAMES = 2
ALPHA_STILL      = 0.50    # 相对 v4(0.35) 降低相位滞后，配合 STM32 follow.c 滞回死区消抖
ALPHA_FAST       = 0.85
FAST_MOVE_PX     = 6.0
DISP_DIV         = 2       # 每 2 帧刷新 1 次屏幕预览，串口保持满 30fps 发帧
# =========================================================================


def pack_blob_frame(cx: int, cy: int, area: int) -> bytes:
    """打包 12 字节定长二进制帧（与 STM32 vision.c 协议 100% 一致）"""
    cx = max(0, min(65535, int(cx)))
    cy = max(0, min(65535, int(cy)))
    area = max(0, min(65535, int(area)))
    payload = struct.pack("<BBBBHHH", 0xAA, 0x55, 0x0C, 0x01, cx, cy, area)
    xor_chk = 0
    for b in payload:
        xor_chk ^= b
    return payload + bytes([xor_chk, 0x0D])


def select_best_blob(blobs, locked: bool, prev_cx: float, prev_cy: float):
    """四重形态过滤 + 强距离连续性加权，选出最可信目标防跳背景"""
    best = None
    best_score = 0.0
    for b in blobs:
        if b.cx() > (CAM_W - TOP_MARGIN_PX):
            continue  # 竖屏 90°：排除物理顶部边缘误框区（防持续抬头）
        w, h = b.w(), b.h()
        if w <= 0 or h <= 0:
            continue
        aspect = w / float(h)
        if aspect < MIN_ASPECT_RATIO or aspect > MAX_ASPECT_RATIO:
            continue
        pixels = b.pixels()
        if (pixels / float(w * h)) < MIN_FILL_RATIO:
            continue
        if locked:
            dist = math.hypot(b.cx() - prev_cx, b.cy() - prev_cy)
            score = pixels / (1.0 + dist / 50.0)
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

    print("MaixCAM blob UART started:", SCRIPT_VERSION, UART_PORT, UART_BAUD)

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
        serial_dev.write(pack_blob_frame(cx, cy, area))

        # 稳定约 30fps（帧间隔 >= 15ms，保证 STM32 USART3 IDLE 分帧）
        dt = time.ticks_ms() - t0
        if dt < 30:
            time.sleep_ms(30 - dt)
        fps = int(1000 / max(1, time.ticks_ms() - t0))

        frame_idx += 1
        if (frame_idx % DISP_DIV) == 0:
            lab_str = ""
            try:
                st = img.get_statistics(roi=[CAM_W // 2 - 8, CAM_H // 2 - 8, 16, 16])
                lab_str = f"{SCRIPT_VERSION} LAB:{st.l_mean()},{st.a_mean()},{st.b_mean()}"
            except Exception:
                lab_str = SCRIPT_VERSION
            img.draw_cross(CAM_W // 2, CAM_H // 2, color=image.COLOR_YELLOW, size=5, thickness=1)
            img.draw_string(4, 4, f"CX:{cx} CY:{cy} A:{area} F:{fps}", color=image.COLOR_WHITE, scale=1.0)
            img.draw_string(4, 222, lab_str, color=image.COLOR_YELLOW, scale=1.0)
            disp.show(img)


if __name__ == "__main__":
    main()
