# 派单 S5-03 — OLED 双页精简（P1）

> 派单：WorkBuddy ｜ 执行：反重力（带用户改 main.c OLED 绘制 + 实车验收）｜ 2026-12-29 11:15
> 权威规划：`D:\stm32\stm32f4\breath\AI_COLLAB\PLAN_STAGE_05.md`（§四 S5-03、§六 OLED 精简双页 UI）
> 前置：S5-01 ✅ 签收、S5-02 ✅ 通过、S5-02B ✅ 通过（YOLO 后第一道实车门禁全闭环）
> 状态：**已派发（反重力持锁）**

---

## 1. 范围（严格按 Codex §四 S5-03 + §六）

```text
做：车端 OLED 精简为双页，只显示串口/视觉/云台/安全关键状态；
    删除车端四轮 RPM、四路 PWM、x/y/yaw 里程计显示；
    沿用 OLED_RefreshPage（~3ms）、Gimbal_IsSafeForBlockingIO() 门控、3s 自动双页轮换。
不做：不改底盘遥测协议与电脑上位机（TOOL\hmi 已有 RPM/里程计显示，只需零回归确认）；
      不实现模式二（APPROACH 仅作页面模式字符串预留，不开放趋近）；
      不改 gimbal/vision/follow/oled 内核与刷新机制、不改任何安全常量、不碰硬件。
```

## 2. 页面定义（Codex §六原文）

```text
页面 0：通信与安全
  USART1：OK / TIMEOUT / E计数
  VISION：OK / NO_TGT / TIMOUT / FPS
  MODE：MANUAL / FOLLOW / APPROACH（APPROACH 本单仅显示预留，不实现切换）
  SAFE：STOP / HOLD / OK（对应方案 A commEmergencyStopFlag / commTimedOutFlag）

页面 1：视觉与云台
  Yaw 当前/目标
  Pitch 当前/目标
  目标 area
  CX / CY 或中心偏差
  GIMBAL：OK / LOST / INHIBIT（INHIBIT 对应 Follow_GetInfo()->pitch_inhibited，
          S5-02B 后恒为 0，但保留显示位）

★ 车端 OLED 不再显示：四轮 RPM、四路 PWM、x/y/yaw 里程计 → 改由 Python 上位机显示。
```

## 3. 当前代码与冻结基线

```text
main.c 现有：OLED_DrawChassisPage()（底盘 RPM/PWM/速度页）+ OLED_DrawVisionGimbalPage()
（F05 视觉云台 5 行），3s 轮换；主循环禁用全屏 OLED_Refresh，统一 OLED_RefreshPage(~3ms)
+ Gimbal_IsSafeForBlockingIO() 门控。

冻结（零改动）：.ioc、gimbal.h/.c（ARR_FOLLOW=11 / PITCH_ARRIVE_ERR_CNT=20）、
  vision.h/.c（四条加固 + 12B 帧）、follow.h/.c（FOLLOW_PITCH_INHIBIT_EN=0）、
  oled.c/.h 分页刷新机制、P1 优先级 1/2/3/4/5、maixcam_yolo_uart.py、旧色块脚本、YOLO 模型、
  TOOL\hmi 上位机、全部安全常量、任何硬件接线。
现基线 hex：94,887B @2026-12-29 11:03:16（14 个手动 .c）。
```

## 4. 允许 / 禁止

```text
允许改：breathing\Core\Src\main.c（仅 OLED 页面绘制与轮换调度）
禁止改：.ioc、gimbal.h/.c、vision.h/.c、follow.h/.c、oled.c/.h、其它任何 .c/.h、
        TOOL\hmi 与 TOOL\maixcam_yolo_uart.py、YOLO 模型、P1 优先级、安全常量、硬件
```

## 5. 验收门禁（Codex §四 S5-03 原文）

```text
- [ ] 30fps 视觉帧率不下降（当前 YOLO F38~40，不得低于 30）
- [ ] TIM6/TIM7 步进续帧无抽干（分页 ~3ms + Gimbal_IsSafeForBlockingIO 门控生效）
- [ ] OLED 不再显示底盘速度（无四轮 RPM/PWM/里程计）
- [ ] 串口 / 视觉 / 云台状态清晰可读（页面 0 与页面 1 各字段齐全、3s 轮换正常）
- [ ] 电脑上位机仍能读取完整底盘遥测（RPM/PWM/里程计零回归）
附加零回归：NO_TGT / TIMOUT / 方案 A CMD_STOP 与 400ms 双停、四方向跟随、30s 抬头不复现
```

## 6. 可复制提示词（整段粘给反重力）

```
你是反重力。这是 RM 哨兵机器人项目【派单 S5-03：OLED 双页精简（P1）】。
若你是新对话，先读 D:\stm32\stm32f4\breath\AI_COLLAB\PLAN_STAGE_05.md（§四 S5-03、§六）
与 D:\stm32\stm32f4\gimbal_bench\gimbal_bench\AI_COLLAB\ACCEPTANCE\STAGE_04.md 建立上下文。
项目全景：主工程 breathing（D:\stm32\stm32f4\breath\breathing）阶段 4 已正式收口；
阶段 5 已批准启动，S5-01（NPU YOLO）✅、S5-02（L4 静态补测）✅、S5-02B（P_INH 修复）✅
全部通过，YOLO 下 F38~40、E0、U0，四方向静态收敛全闭环。
分工：人类编译下载/实车签收；你改 main.c OLED 页面并带用户验收；WorkBuddy 收口派 S5-04；
      称呼统一「反重力」，不写 Argon。

【本单范围（严格按 Codex §四 S5-03 + §六）】
做：车端 OLED 精简为双页，只显示串口/视觉/云台/安全关键状态；
    删除车端四轮 RPM、四路 PWM、x/y/yaw 里程计显示；
    沿用 OLED_RefreshPage（~3ms）、Gimbal_IsSafeForBlockingIO() 门控、3s 自动双页轮换。
不做：不改底盘遥测协议与电脑上位机（TOOL\hmi 已有 RPM/里程计，只需零回归确认）；
      不实现模式二（APPROACH 仅作页面模式字符串预留，不开放趋近）；
      不改 gimbal/vision/follow/oled 内核与刷新机制、不改任何安全常量、不碰硬件。

【页面定义（Codex §六原文）】
页面 0：通信与安全
  USART1：OK / TIMEOUT / E计数；VISION：OK / NO_TGT / TIMOUT / FPS；
  MODE：MANUAL / FOLLOW / APPROACH（APPROACH 本单仅显示预留，不实现切换）；
  SAFE：STOP / HOLD / OK（对应 commEmergencyStopFlag / commTimedOutFlag）
页面 1：视觉与云台
  Yaw 当前/目标；Pitch 当前/目标；目标 area；CX/CY 或中心偏差；
  GIMBAL：OK / LOST / INHIBIT（INHIBIT 对应 Follow_GetInfo()->pitch_inhibited，
  S5-02B 后恒 0，保留显示位）
★ 车端不再显四轮 RPM、四路 PWM、x/y/yaw 里程计 → 改由 Python 上位机显示。

【当前代码与冻结基线】
main.c 现有 OLED_DrawChassisPage()（RPM/PWM/速度）+ OLED_DrawVisionGimbalPage()（F05 5 行），
3s 轮换；主循环禁用全屏 OLED_Refresh，统一 OLED_RefreshPage(~3ms) + 门控。
冻结零改：.ioc、gimbal.h/.c(ARR_FOLLOW=11/PITCH_ARRIVE_ERR_CNT=20)、vision.h/.c(四条加固+12B帧)、
  follow.h/.c(FOLLOW_PITCH_INHIBIT_EN=0)、oled.c/.h 分页机制、P1 优先级 1/2/3/4/5、
  maixcam_yolo_uart.py、旧色块脚本、YOLO 模型、TOOL\hmi 上位机、全部安全常量、硬件接线。
现基线 hex 94,887B @2026-12-29 11:03:16（14 个手动 .c）。

【允许改】breathing\Core\Src\main.c（仅 OLED 页面绘制与轮换调度）
【禁止改】.ioc、gimbal.h/.c、vision.h/.c、follow.h/.c、oled.c/.h、其它任何 .c/.h、
          TOOL\hmi 与 TOOL\maixcam_yolo_uart.py、YOLO 模型、P1 优先级、安全常量、硬件

【验收门禁（Codex §四 S5-03）】
30fps 视觉帧率不下降（当前 F38~40，不得低于 30）/ TIM6/TIM7 步进续帧无抽干 /
OLED 不再显示底盘速度 / 串口·视觉·云台状态清晰可读（两页字段齐全、3s 轮换正常）/
电脑上位机仍能读取完整底盘遥测（RPM/PWM/里程计零回归）
附加零回归：NO_TGT / TIMOUT / 方案 A CMD_STOP 与 400ms 双停、四方向跟随、30s 抬头不复现

【回传】改动行与 git diff、编译结果与 hex 时间戳、两页实拍状态与 3s 轮换实测、
F/E/U 与帧率、上位机遥测零回归、安全联动零回归，明确结论是否可派 S5-04。
```
