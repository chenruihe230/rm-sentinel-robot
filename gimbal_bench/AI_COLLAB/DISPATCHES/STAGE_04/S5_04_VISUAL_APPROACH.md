# 派单 S5-04 — 模式二：视觉自主趋近（P2）

> 派单：WorkBuddy ｜ 执行：反重力（带用户实现 + 实车标定）｜ 2026-12-29 11:30
> 权威规划：`D:\stm32\stm32f4\breath\AI_COLLAB\PLAN_STAGE_05.md`（§四 S5-04、§五 模式二架构）
> 前置：S5-01 ✅、S5-02 ✅、S5-02B ✅、S5-03 ✅ 全部通过（YOLO 后门禁与 OLED 精简闭环）
> 状态：**已派发（反重力持锁）**

---

## 1. 性质与硬范围（安全关键，按 Codex §五严格执行）

```text
做：模式二状态机 + 转向/面积趋近控制 + 人工命令入口与遥测 + ★ 内建安全强制退出链；
    实车标定控制参数（K/阈值/速度上限）。
不做：不写 S5-05 故障注入专项与全项联合回归（下一单）；
      不直接修改 PWM、不绕过 Chassis_SetVelocity()、不绕过四轮 PID、
      不让 HC-12 进入趋近内环、不改 1ms 差速运动学、不改 12B 视觉帧与四条加固、
      不改 P1 优先级、不改 L1/L2 与全部既有安全常量、不碰硬件、不做激光/发射机构。
★ 安全退出链是本单【强制实现内容】，不是 S5-05 才补：绝不允许先写一个无保护的趋近。
```

## 2. 控制链与输入（Codex §五原文）

```text
输入（全部复用现有只读数据，不改 12B 帧）：
  gimbalYawRad  = Gimbal_Yaw_GetCurrDeg() 转 rad（符号方向须实车标定，不许猜）
  targetArea    = Vision_GetData()->area
  targetValid / visionTimeout = Vision_GetData()->state / valid
  imuAvailable  = 已有 imuAvailable
  gimbalHealthy = Yaw/Pitch 两轴均非 GIMBAL_LOST

唯一底盘入口：Chassis_SetVelocity(vx, omega)  → 现有 1ms 差速运动学 → 四轮 PID → 四路 PWM
转向：yawError = gimbalYawRad；omega = clamp(K_yaw * yawError, ±OMEGA_MAX)
      要求：小角度死区、左右方向实车标定、低速上限、斜率限制、面积无效时停止转向
趋近（仅 targetValid、云台健康且 yawAligned = |yawError| < YAW_ALIGN_THRESHOLD 时允许前进）：
      area < AREA_APPROACH_THRESHOLD           → 缓慢前进
      AREA_APPROACH_THRESHOLD ≤ area < AREA_STOP_THRESHOLD → 减速靠近
      area ≥ AREA_STOP_THRESHOLD               → vx = 0，到位保持
      第一版：★ 禁止倒车(vx ≥ 0)、禁止高速、必须面积滞回、必须限制 vx 与加速度、
              必须无遮挡/空旷地面/人工监护
```

**安全护栏（WorkBuddy 定死，不得突破）**：首版 `vx ≤ 0.2 m/s`、`|omega| ≤ 0.5 rad/s` 为硬上限；
实际 K_yaw、死区、AREA 双阈值、斜率与速度值**由实车标定**，回传具体参数与依据，不许拍脑袋写死。

## 3. 模式、命令与遥测（Codex §5.5）

```text
模式：MODE_MANUAL / MODE_GIMBAL_ONLY / MODE_VISUAL_APPROACH
上电默认不处于趋近（交付态维持现有视觉跟随 = GIMBAL_ONLY 等效），CMD_STOP/超时退出不自动重进。
建议新增独立命令（最小增量接入，不重构 HC-12 协议）：
  0x30 CMD_VISUAL_APPROACH    0=退出趋近，1=进入趋近（仅人工明确发送时启用）
  0x31 TELEMETRY_VISUAL_APPROACH  mode / yawError / area / vxCmd / omegaCmd / 状态 / 故障原因
★ 硬约束：现有 26B TELEMETRY 与 0x01~0x05 / 0x10 帧定义、CH002/9600/半双工轮询、
  400ms 超时与方案 A commEmergencyStopFlag 零回归；新命令只增不改。
```

## 4. ★ 安全强制退出链（本单强制实现，方案 A 最高优先级）

```text
以下任一条件触发，立即退出 MODE_VISUAL_APPROACH 并执行统一安全动作：
  CMD_STOP / HC-12 400ms 超时 / 视觉 TIMEOUT / 持续 NO_TGT / GIMBAL_LOST /
  IMU 不可用 / 云台或底盘故障 / 目标角度或面积越界 / 人工接管
统一动作（禁止只清 vx/omega）：
  Chassis_ForceStop()          (chassis.h:316)
  Gimbal_SafeHoldCurrent()     (gimbal.h/.c，保持 EN 常高)
  退出 MODE_VISUAL_APPROACH（回到 GIMBAL_ONLY/MANUAL，不自动重进）
  0x31 上报故障原因
100% 复用阶段 3/4 强制停车与安全保持函数；Follow_Update() 在安全锁停期间不得续跟。
```

## 5. 允许 / 禁止修改

```text
允许改（最小增量）：
  新建 Core\Inc\approach.h、Core\Src\approach.c（Keil Add → 15 个手动 .c）
  Core\Src\main.c（接入 Approach_Init/Approach_Update 与 OLED 模式显示）
  Core\Inc\comm_protocol.h / Core\Src\comm_protocol.c / comm_session.c（仅新增 0x30/0x31 分支与只读状态）
  TOOL\hmi（仅新增进入/退出趋近按钮与 0x31 遥测显示，保留原有 RPM/PWM/里程计页面）
禁止改：.ioc、pid/control/encoder/motor/chassis/imu.c、gimbal.h/.c、vision.h/.c、follow.h/.c、
        oled.c/.h、B1 统一 HAL_UART_ErrorCallback、P1 优先级 1/2/3/4/5、
        26B 遥测与旧命令定义、maixcam_yolo_uart.py、YOLO 模型、硬件接线、沙盒任何文件
```

## 6. 验收（Codex §四/§五 + WorkBuddy 补充）

```text
1. Keil 0 Error/0 Warning；15 个手动 .c 在册；新 hex 时间戳记录
2. 上电默认不趋近；仅人工发 0x30=1 才进入；0x30=0 退出
3. 空旷地面 + 人工监护下实车标定：参数表（K_yaw、死区、AREA 双阈值、vx/omega 上限与斜率）
   及标定依据；vx ≥ 0 无倒车、面积滞回生效、Yaw 未对准时 vx=0
4. 左右转向方向实车标定正确；omega 转向使云台 Yaw 偏角收敛
5. 安全退出逐条实测：CMD_STOP、400ms 超时、NO_TGT、视觉 TIMEOUT、GIMBAL_LOST（或按规则
   沿用基线标注）、人工接管 → 均执行 Chassis_ForceStop + Gimbal_SafeHoldCurrent + 退出趋近
6. 方案 A 与 1ms PID、HC-12 旧命令/26B 遥测、OLED 双页、YOLO F≈30~40 零回归
★ 本单不做故障注入专项压测（S5-05）；未通过不得进 S5-05/S5-06。
```

## 7. 可复制提示词（整段粘给反重力）

```
你是反重力。这是 RM 哨兵机器人项目【派单 S5-04：模式二视觉自主趋近（P2）】。
若你是新对话，先读 D:\stm32\stm32f4\breath\AI_COLLAB\PLAN_STAGE_05.md（§四 S5-04、§五全文）
与 D:\stm32\stm32f4\gimbal_bench\gimbal_bench\AI_COLLAB\ACCEPTANCE\STAGE_04.md 建立上下文。
项目全景：主工程 breathing（D:\stm32\stm32f4\breath\breathing）四轮底盘 + 双轴异步闭环云台 +
USART3 DMA 视觉链路 + 方案 A 双停联动 + MaixCAM Pro NPU YOLO + OLED 双页精简均已交付；
S5-01/02/02B/03 全通过（F38~40 E0 U0，四方向静态收敛全闭环）。
人类已于 12-28 15:58 批准阶段 5。分工：人类提供空旷地面+人工监护+实车签收；
你带用户实现与参数标定；WorkBuddy 派单收口；称呼统一「反重力」，不写 Argon。

【★ 硬范围】
做：模式二状态机 + 转向/面积趋近控制 + 人工命令入口与遥测 + ★ 内建安全强制退出链 +
    实车标定控制参数。
不做：不直接改 PWM、不绕过 Chassis_SetVelocity()、不绕过四轮 PID、不让 HC-12 进趋近内环、
      不改 1ms 差速运动学/12B 视觉帧/四条加固/P1 优先级/L1/L2 与既有安全常量、不碰硬件。
★ 安全退出链是本单强制实现内容，不是 S5-05 才补：绝不允许先写无保护趋近。
★ 实车测试条件：空旷地面、人工监护、随时可用上位机空格急停与硬件断电；未确认不得开放趋近。

【控制链（Codex §五）】
输入（复用现有只读数据）：gimbalYawRad = Gimbal_Yaw_GetCurrDeg() 转 rad（符号须实车标定，
不许猜）；targetArea = Vision_GetData()->area；targetValid/visionTimeout = vision.state/valid；
imuAvailable；gimbalHealthy = Yaw/Pitch 两轴均非 GIMBAL_LOST。
唯一底盘入口：Chassis_SetVelocity(vx, omega)(chassis.h:82) → 现有 1ms 差速运动学 → 四轮 PID。
转向：yawError = gimbalYawRad；omega = clamp(K_yaw*yawError, ±OMEGA_MAX)；
      小角度死区、左右方向实车标定、低速上限、斜率限制、面积无效时停止转向。
趋近（仅 targetValid、云台健康且 |yawError| < YAW_ALIGN_THRESHOLD 时允许前进）：
      area < AREA_APPROACH_THRESHOLD → 缓慢前进；
      AREA_APPROACH_THRESHOLD ≤ area < AREA_STOP_THRESHOLD → 减速靠近；
      area ≥ AREA_STOP_THRESHOLD → vx=0 到位保持。
★ 禁止倒车(vx≥0)、禁止高速、必须面积滞回、必须限制 vx 与加速度。
★ 安全护栏：首版 vx ≤ 0.2 m/s、|omega| ≤ 0.5 rad/s 为硬上限；
  K_yaw/死区/AREA 双阈值/斜率与速度值由实车标定，回传具体参数与依据，不许拍脑袋写死。

【模式与命令（Codex §5.5）】
MODE_MANUAL / MODE_GIMBAL_ONLY / MODE_VISUAL_APPROACH；上电默认不趋近（维持现有视觉跟随
GIMBAL_ONLY 等效），退出不自动重进。
建议新增独立命令：0x30 CMD_VISUAL_APPROACH(0=退出/1=进入，仅人工明确发送时启用)、
  0x31 TELEMETRY_VISUAL_APPROACH(mode/yawError/area/vxCmd/omegaCmd/状态/故障原因)。
★ 现有 26B TELEMETRY 与 0x01~0x05/0x10 帧定义、CH002/9600/半双工轮询、400ms 超时与
  方案 A commEmergencyStopFlag 零回归；新命令只增不改。

【★ 安全强制退出链（本单强制实现）】
CMD_STOP / HC-12 400ms 超时 / 视觉 TIMEOUT / 持续 NO_TGT / GIMBAL_LOST / IMU 不可用 /
云台或底盘故障 / 目标角度或面积越界 / 人工接管 → 任一触发立即：
  Chassis_ForceStop()(chassis.h:316) + Gimbal_SafeHoldCurrent()(保持 EN 常高) +
  退出 MODE_VISUAL_APPROACH + 0x31 上报故障原因；禁止只清 vx/omega；
  Follow_Update() 在安全锁停期间不得续跟；方案 A 仍最高优先级。

【允许改】新建 Core\Inc\approach.h、Core\Src\approach.c(Keil Add → 15 个手动 .c)、
          main.c、comm_protocol.h/.c、comm_session.c(仅 0x30/0x31 最小增量)、
          TOOL\hmi(仅进入/退出按钮与 0x31 遥测，保留原 RPM/PWM/里程计页面)
【禁止改】.ioc、pid/control/encoder/motor/chassis/imu.c、gimbal.h/.c、vision.h/.c、
          follow.h/.c、oled.c/.h、B1 统一错误回调、P1 优先级、26B 遥测与旧命令、
          maixcam_yolo_uart.py、YOLO 模型、硬件接线、沙盒任何文件

【验收】
1. Keil 0 Error/0 Warning；15 个手动 .c 在册；新 hex 时间戳
2. 上电默认不趋近，仅人工 0x30=1 进入、0x30=0 退出
3. 空旷地面人工监护实车标定：参数表与依据；vx≥0 无倒车、面积滞回、Yaw 未对准 vx=0
4. 左右转向实车标定正确，omega 使云台 Yaw 偏角收敛
5. 安全退出逐条实测：CMD_STOP/400ms 超时/NO_TGT/视觉 TIMEOUT/GIMBAL_LOST(或按规则沿用
   基线标注)/人工接管 → 均执行 Chassis_ForceStop + Gimbal_SafeHoldCurrent + 退出趋近
6. 方案 A、1ms PID、HC-12 旧命令/26B 遥测、OLED 双页、YOLO F≈30~40 零回归
★ 本单不做故障注入专项压测(S5-05)；未通过不得进 S5-05/S5-06。

【回传】改动清单与 git diff、编译结果与 hex、模式与 0x30/0x31 协议说明、
实车标定参数表与依据、左右转向与趋近实测、安全退出逐条结果、零回归核对、是否可派 S5-05。
```
