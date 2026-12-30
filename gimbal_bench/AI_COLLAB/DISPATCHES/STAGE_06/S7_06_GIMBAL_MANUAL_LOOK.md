# 派单 S7-06（阶段 7 附单）— 键盘手动控制云台看路模式

> 派单：WorkBuddy ｜ 执行：反重力（带用户实现/排障）+ 人类编译下载实车签收 ｜ 2026-12-30 18:20
> 定位：**阶段 7 附单**（阶段 8 树莓派导航之前完成；不改变阶段 7 已冻结的底盘/视觉/FPV/安全基线）
> 前置：**阶段 7 主线 S7-00~S7-05 11/11 已全过并正式收口** ｜ 状态：**已派发（当前唯一可执行单）**

---

## 1. 用户痛点与目标

```text
FPV 出车巡逻且画面无目标时，左手 WASD 控底盘，右手键盘其他键位（I/J/K/L 或方向键 ↑↓←→）
自由转云台环顾看路 + 一键回中位 + 一键切回 YOLO 视觉自动跟随。
★ 控制走 HC-12/USART1 控制链，绝不走 WiFi；WiFi 仍只传 MJPEG 图像。
```

## 2. 协议增量（只增不改，旧帧零回归）

```text
现有帧格式：AA 55 TYPE SEQ DATA CRC8 0D 0A；CRC8 Poly=0x07 Init=0x00；
  COMM_FRAME_MAX_DATA_LEN=26B、COMM_FRAME_OVERHEAD_BYTES=7B（现有 5B 载荷总帧 12B，余量充足）。
新增 TYPE 0x32 CMD_GIMBAL_MANUAL，载荷固定 5B：
  [0]     op(u8)：0=切回 YOLO 视觉自动跟随；1=相对增角微调；2=绝对角度 / 一键回中位(0°,0°)
  [1..2]  yaw_01deg(i16 LE)   （0.01°，如 +3000 = +30.00°）
  [3..4]  pitch_01deg(i16 LE) （0.01°）
仅新增 COMM_TYPE_CMD_GIMBAL_MANUAL / COMM_LEN_CMD_GIMBAL_MANUAL / 解包结构
Comm_CmdGimbalManual_t 与 Comm_UnpackCmdGimbalManual()；
旧 0x01~0x05 / 0x10(26B) / 0x30 / 0x31 定义、CRC8 参数、半双工轮询与 400ms 超时零改动。
```

## 3. 车端最小改动与安全红线

```text
允许改（仅 4 个 .c/.h + 上位机）：comm_protocol.h/.c、comm_session.c（仅新增 0x32 分支，
  严禁触碰 CMD_STOP、commEmergencyStopFlag 清零条件与 B1 统一 HAL_UART_ErrorCallback）、
  follow.h/.c、main.c；TOOL/hmi_fpv/{protocol_ext.py,link.py,hmi_widget.py,video_stream.py}。
不增新 .c → 维持 15 个手动 .c；.ioc 零改；Keil 0 Error/0 Warning。

状态机与门控：
- 上电默认仍为视觉跟随（GIMBAL_ONLY），手动看路不自动启用；
- 手动看路态仅暂停 Follow_Update() 的视觉目标计算；main.c 的 Gimbal_Yaw_Update() /
  Gimbal_Pitch_Update() 继续运行，闭环、TIM6/7 异步脉冲与 GIMBAL_LOST 保护全有效；
- 所有手动目标经新增 Follow_SetManualTarget(gimbal_yaw_deg, gimbal_pitch_deg) 或等价接口，
  ★ 严格钳位在 Yaw ±60.0° / Pitch ±45.0°（跟随层软限幅），不得直达 Gimbal 底层 ±90°/±100°；
- op=1 相对增角以当前手动目标角为基准（切入手动时以当前目标角/curr_deg 初始化），
  op=2 绝对角度（一键回中发 0°,0°），op=0 切回 YOLO 自动跟随；
- 0x30=1 进入模式二时自动退出手动看路、恢复视觉跟随；
- ★ 安全优先：commEmergencyStopFlag !=0 / commTimedOutFlag !=0 /
  Approach_IsSafetyLatched() !=0 / 任一轴 GIMBAL_LOST 时，0x32 指令一律拒收（不解锁、
  不移动云台）；0x32 ★ 不得清除 commEmergencyStopFlag（方案 A 仅由底盘恢复指令清除）；
  CMD_STOP、400ms 断链、EN 常高防 Pitch 下坠保持最高优先级。
```

## 4. 上位机增量

```text
仅 TOOL/hmi_fpv/：新增云台手动看路快捷控区，I/J/K/L 及方向键 ↑↓←→ 与 WASD 并行操控、
一键回中位、一键切换「手动看路 ↔ 自动跟随」；HUD 同步显示当前云台控制源
（MANUAL_LOOK / AUTO_FOLLOW）与当前目标角/状态；旧 TOOL/hmi/ 与 TOOL/protocol.py 零改。
```

## 5. 工作项与验收

```text
W1 协议与车端实现（仅允许清单）；0x32 解包 CRC8 与 5B 长度校验
W2 手动看路态：I/J/K/L 与方向键转云台、一键回中、一键切回自动跟随；HUD 显示控制源
W3 安全逐条：CMD_STOP / 400ms / GIMBAL_LOST / 模式二 0x30=1 自动退出手动 /
   急停·超时·LOST 期间 0x32 拒收；上电默认视觉跟随；软限幅 ±60°/±45° 不被突破
W4 回归：12B 视觉帧、四条加固、v4 模型、FPV 15.55fps 与四级降级、方案 A 与 9/9、
   0.25/0.65 候选护栏与 0.20/0.50 回退、旧 26B 遥测与 0x30/0x31、OLED 分页与门控全零回归
```

## 6. 允许 / 禁止

```text
允许：comm_protocol.h/.c、comm_session.c（仅 0x32 分支）、follow.h/.c、main.c、
      TOOL/hmi_fpv/{protocol_ext.py,link.py,hmi_widget.py,video_stream.py}
禁止：.ioc、gimbal.h/.c、vision.h/.c、approach.h/.c、oled.h/.c 分页机制、底盘 6 个 .c、
      B1 统一错误回调、P1 优先级、0.25/0.65 与 0.20/0.50 护栏、L1/L2、旧 TOOL/hmi/ 与
      TOOL/protocol.py、模型、硬件接线、沙盒任何文件、不新增 .c（维持 15 手动 .c）
```

## 7. 可复制提示词（整段粘给反重力）

```
你是反重力。这是 RM 哨兵机器人项目【派单 S7-06（阶段 7 附单）：键盘手动控制云台看路模式】。
阶段 7 主线 S7-00~S7-05 已 11/11 全过并正式收口；本附单在阶段 8 树莓派导航之前完成，
不改变已冻结的底盘/视觉/FPV/安全基线。称呼统一「反重力」，不写 Argon。

【痛点与目标】
FPV 出车巡逻且画面无目标时，左手 WASD 控底盘，右手键盘其他键位（I/J/K/L 或方向键 ↑↓←→）
自由转云台环顾看路 + 一键回中位 + 一键切回 YOLO 视觉自动跟随。
★ 控制走 HC-12/USART1 控制链，绝不走 WiFi；WiFi 仍只传 MJPEG 图像。

【协议增量（只增不改）】
现有帧：AA 55 TYPE SEQ DATA CRC8 0D 0A，CRC8 Poly=0x07 Init=0x00，
  COMM_FRAME_MAX_DATA_LEN=26B，总开销 7B。
新增 TYPE 0x32 CMD_GIMBAL_MANUAL，固定 5B 载荷：
  [0] op(u8)：0=切回 YOLO 视觉自动跟随；1=相对增角微调；2=绝对角度/一键回中位(0°,0°)
  [1..2] yaw_01deg(i16 LE)   [3..4] pitch_01deg(i16 LE)
仅新增常量/解包结构与 Comm_UnpackCmdGimbalManual()；
旧 0x01~0x05 / 0x10(26B) / 0x30 / 0x31、CRC8 参数、半双工轮询与 400ms 超时零改。

【车端最小改动与硬安全】
允许改：comm_protocol.h/.c、comm_session.c（仅新增 0x32 分支，严禁触碰 CMD_STOP、
  commEmergencyStopFlag 清零条件与 B1 统一 HAL_UART_ErrorCallback）、follow.h/.c、main.c；
  不增新 .c → 维持 15 个手动 .c，.ioc 零改，Keil 0 Error/0 Warning。
状态机：上电默认仍为 YOLO 视觉跟随 GIMBAL_ONLY；手动看路态仅暂停 Follow_Update() 的视觉
  目标计算，main.c 的 Gimbal_Yaw_Update()/Gimbal_Pitch_Update() 继续运行，闭环与 LOST 保护有效；
  所有手动目标经新增 Follow_SetManualTarget()（或等价）严格钳位在 Yaw ±60.0° / Pitch ±45.0°
  （跟随层软限幅），不得直达 Gimbal 底层 ±90°/±100°；op=1 相对增角以当前手动目标为基准
  （切入手动时以当前目标/curr_deg 初始化），op=2 绝对角度（一键回中发 0°,0°），op=0 切回自动跟随；
  0x30=1 进入模式二自动退出手动看路恢复视觉跟随。
★ 安全优先：commEmergencyStopFlag!=0 / commTimedOutFlag!=0 / Approach_IsSafetyLatched()!=0 /
  任一轴 GIMBAL_LOST 时，0x32 一律拒收（不解锁、不移动云台）；
  ★ 0x32 不得清除 commEmergencyStopFlag（方案 A 仅由底盘恢复指令清除）；
  CMD_STOP、400ms 断链、EN 常高防 Pitch 下坠最高优先级不变。

【上位机增量（仅 TOOL/hmi_fpv/）】
新增云台手动看路快捷控区，I/J/K/L 与方向键 ↑↓←→ 与 WASD 并行操控、一键回中、
一键切换「手动看路 ↔ 自动跟随」；HUD 同步显示当前云台控制源（MANUAL_LOOK / AUTO_FOLLOW）
与目标角/状态；旧 TOOL/hmi/ 与 TOOL/protocol.py 零改。

【冻结基线】
v4 model_340099 与 12B 帧四条加固、FPV 15.55fps 与四级降级、0x30/0x31 与旧 26B 遥测、
硬件三链隔离、0.25/0.65 候选护栏与 0.20/0.50 回退、L1/L2、方案 A 与 9/9 故障退出、
P1 优先级 1/2/3/4/5、OLED 分页 ~3ms 与门控、15 个手动 .c、不做发射机构/激光。

【验收】
1 Keil 0 Error/0 Warning、15 手动 .c、记录新 hex 时间戳与 git diff
2 键盘 I/J/K/L 与方向键转云台、一键回中、一键切回自动跟随；HUD 控制源显示正确
3 软限幅 ±60°/±45° 不被突破；0x32 在急停/400ms/锁存/LOST 期间拒收；上电默认视觉跟随
4 0x30=1 进入模式二自动退出手动看路；CMD_STOP/400ms/9/9 与 12B/FPV/0x30/0x31 零回归

【允许改】comm_protocol.h/.c、comm_session.c(仅 0x32 分支)、follow.h/.c、main.c、
          TOOL/hmi_fpv/{protocol_ext.py,link.py,hmi_widget.py,video_stream.py}
【禁止改】.ioc、gimbal/vision/approach/oled 内核、底盘 6 个 .c、B1 回调、P1 优先级、
          硬护栏与回退、L1/L2、旧 TOOL/hmi/ 与 TOOL/protocol.py、模型、硬件、沙盒、
          不新增 .c（维持 15 手动 .c）

【回传】协议与车端改动清单/git diff、编译与 hex、键位与 HUD 实测、软限幅与安全拒收实证、
0x30 联动与全项零回归、门禁是否全过、是否可宣布阶段 7 附单收口并移交 Codex 阶段 8 规划。
```
