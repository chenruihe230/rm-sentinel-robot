# 派单 F04 — 正式融合 Step 3：双轴视觉跟随 + 全车满载联合回归

> 致 反重力：**本单是阶段 4 融合收官单，开启视觉跟随并做全车满载联合回归，属安全关键改动，严格按 Codex `PLAN_STAGE_04.md` §五 Step 3 执行。**
> 派单人：WorkBuddy ｜ 时间：2026-12-26 15:42 ｜ 依据：`breath\AI_COLLAB\PLAN_STAGE_04.md` Step 3 + F03 已签收
> 前置：**F02 ✅ / F03 ✅ 全部门禁通过**（底盘零回归、P1 实证、强 EMI 下 30fps 无死锁、B1 唯一回调、四条加固）
> 责任：人类做 CubeMX（本单预计无需改 .ioc）/ 编译下载 / 实车签收；反重力带用户实现；WorkBuddy 派单收口

---

## 0. Step 3 范围（严格按 Codex 规划，本单为融合收官）

```text
做：
1. 移植 follow.h/.c（沙盒已标定竖屏 90° 映射 + 跟随状态机）
2. 开启 Follow_Update()（主循环按新视觉帧算目标、限幅限速、双轴非阻塞交替）
3. 使用帧同步错峰 + OLED 分页刷新（沿用 F02/F03 机制）
4. 测试：静态跟随、底盘运动中跟随、全车满载联合回归
5. 顺手抄录 F03 遗留：强 EMI 瞬间的 F / E / U 读数归档
6. 评估 F02 遗留：Pitch 单次阶跃死区余量（+30° 曾停在 +28.8° / PE:+13）

不做（范围外）：
✗ 不写激光 GPIO / 实体发射机构 / HC-12 云台模式命令
✗ 不重写底盘控制算法、不重构 HC-12 协议、不在 F407 重做云台内部位置 PID
✗ 不改已定 P1 优先级 1/2/3/4/5、不擅自改安全阈值（Pitch 死区评估后须回报 WorkBuddy 决定）

★ WorkBuddy 裁决（12-26 15:50，方案 A 放行）：
  原 F04"禁改 comm_*.c"与门禁 #6"CMD_STOP 急停同时作用于底盘与云台"存在实证冲突
  （comm_session.h 仅公开 commTimedOutFlag；comm_session.c:86 CMD_STOP 只调
  Comm_Action_Abort()+Chassis_ForceStop() 后 return；link.py 随后每 ~170ms 发 CMD_POLL 心跳，
  不改 comm_session.c 无法感知 CMD_STOP）。
  → 批准精准小豁免：仅在 comm_session.h/.c 新增 1 个只读标志 commEmergencyStopFlag（约 6~8 行），
    零改底盘算法、HC-12 协议与 26B 遥测；与 F03 对 comm_uart.c 的 6 行豁免同级。
```

## 1. 已确定事实（F02/F03 交付态，不要推翻）

```text
主工程已融合（F02+F03 ✅，13 个手动 .c，0 Error / 0 Warning）：
  双轴：PA2/3/4 → D36A 第 2 路(Yaw)，PC0/1/2 → 第 1 路(Pitch)；
        TIM8 PC6/PC7 硬件编码器（相序已现场对正）、PB0/PB1 EXTI0/1 双边沿 4 倍频(3.3V)；
        TIM6/7 异步脉冲 + 5 步梯形变速 + 同向流式续帧 + PRIMASK 临界区；
        Yaw ±90°/1600 步、Pitch ±100°/1800 步、20 cnt 到位、100 cnt LOST 锁死、EN 常高；
        Gimbal_SafeHoldCurrent() 已联动 commTimedOutFlag（400ms 断链锁停云台、EN 保持高）。
  视觉：USART3 PC10/PC11 @115200 + DMA1_Stream1_CH4 Circular + IDLE(4)；
        12B 帧 AA55 0C 01 cx cy area XOR 0D；~30fps；>500ms TIMEOUT；
        四条加固（PC11 上拉 / ONEBIT / 清 CR3.EIE / 清 CR1.PEIE）；
        B1 统一 HAL_UART_ErrorCallback 于 comm_uart.c:218（USART1→原逻辑 / USART3→Vision_OnUartError）。
  OLED：I2C1=400kHz，OLED_RefreshPage(page) ~3ms + Gimbal_IsSafeForBlockingIO 门控 +
        3s 双页轮换，主循环零全屏刷屏。
  P1 优先级：TIM6/7=1 > EXTI0/1=2 > SysTick=3 > USART3/DMA1_Stream1=4 > USART1=5（代码实证）。
  硬件：H1~H6 完成；云台底座已机械旋转 180° 对正车头；Yaw ±90° 全线束扫角零干涉；
        MaixCAM 竖屏 90° 安装于 Pitch 支架，独立 5V 供电共地。
```

## 2. 移植 follow.h/.c（沙盒已实车标定参数，原样移植）

```text
来自 gimbal_bench\Core\Inc\follow.h、Core\Src\follow.c：
  FOLLOW_MOUNT_VERTICAL = 1（竖屏 90° 安装：dx = cy - 120，dy = cx - 160）
  FOLLOW_YAW_SIGN = -1.0f、FOLLOW_PITCH_SIGN = +1.0f
  FOLLOW_DEADZONE_PX = 10
  FOLLOW_KP_YAW = FOLLOW_KP_PITCH = 0.22f deg/px
  FOLLOW_MAX_YAW_DEG = FOLLOW_MAX_PITCH_DEG = 60.0f
  FOLLOW_MAX_STEP_DEG = 2.5f
  状态机：TIMEOUT / NO_TGT / HOLD / FOLLOW
  增量式 curr_deg + delta（无积分过冲）；仅新视觉帧（frame_cnt 变化）时更新；
  GIMBAL_LOST 严禁调用 SetTargetDeg 强行解锁补发；
  NO_TGT / TIMEOUT 瞬间锁停当前角不回中位。
```

## 3. ★ 融合独有安全联动（本单最关键，沙盒没有底盘急停）

```text
1. 急停与 400ms 超时必须【同时作用于底盘与云台】：
   - 已有：commTimedOutFlag 上升沿 → Gimbal_SafeHoldCurrent()（F02 落地，保持 EN 高）
   - 方案 A 新增 commEmergencyStopFlag（comm_session.h/.c，约 6~8 行）：
     · comm_session.h 追加 `extern uint8_t commEmergencyStopFlag;`
     · comm_session.c 定义 `uint8_t commEmergencyStopFlag = 0U;`
     · CMD_STOP 分支（is_dup 判断之前，保证重复序号急停仍安全优先）置 1U；
       底盘强停 + 云台立即 Gimbal_SafeHoldCurrent() 锁停
     · 收到非 CMD_POLL 的新恢复指令（CMD_VEL / CMD_MODE / CMD_ACTION，即
       Comm_ExecuteCommand 中统一的 `if (rx->type != COMM_TYPE_CMD_POLL)` 入口）清 0U；
       CMD_POLL 心跳期间保持 1U，绝不误续跟
     · 未连 HC-12 时该标志为 0，不影响静态跟随独立测试
     · ★ 零改底盘算法、HC-12 协议与 26B 遥测（status 位不新增 bit）
   - 本单须保证：Follow_Update() 由 `commTimedOutFlag || commEmergencyStopFlag` 统一门控，
     ★ 立即停止下发新目标角，不得绕过 Gimbal_SafeHoldCurrent() 强行续跟
   - 恢复后按 ±2.5°/帧 平滑自动续跟，不得猛甩；OLED 显示 ESTOP 状态
2. 视觉 NO_TGT / TIMEOUT：Follow_Update() 锁停当前角，不回中位
3. 云台 GIMBAL_LOST：Follow 不得调用 SetTargetDeg 补发；仅能由人类/复位清除
4. Pitch 不顶机械挡块（跟随 ±60° 远小于机械 ±114.8°/+113.9° 与驱动 ±100° 钳位）
5. 帧同步错峰 + OLED 分页：沿用 F02/F03 的 Gimbal_IsSafeForBlockingIO() 门控，
   ★ 绝不允许全屏刷屏抽干 TIM6/7 流式续帧缓冲
```

## 4. 实车验收门禁（Codex 规划原文，逐项核对）

```text
1. Keil Build 0 Error / 0 Warning；14 个手动 .c 全部在册（13 + follow.c）
2. 视觉跟随无明显 10Hz 顿挫；30fps 稳定
3. NO_TGT / TIMEOUT / GIMBAL_LOST 全部有效（锁停当前位，不回中位、不补发）
4. Pitch 不顶机械挡块
5. 底盘移动、转向时云台跟随不干扰 1ms PID 和 HC-12
6. 急停（CMD_STOP）和 400ms 超时同时作用于底盘与云台
7. 12V 满载不复位、MaixCAM 不掉电、D36A 不过热
8. 静态跟随、底盘运动中跟随、全车满载三类场景实车通过
9. 顺手抄录强 EMI 瞬间 F / E / U 读数归档；评估 Pitch 阶跃死区余量并回报
```

## 5. 允许修改（仅限）

```text
Core\Inc\follow.h                  ← 新建（从沙盒移植）
Core\Src\follow.c                  ← 新建（从沙盒移植）
Core\Inc\comm_session.h            ← ★ 方案 A 精准豁免：仅追加 extern uint8_t commEmergencyStopFlag;
Core\Src\comm_session.c            ← ★ 方案 A 精准豁免：仅增该标志定义、CMD_STOP 置 1、
                                     非 CMD_POLL 新指令入口清 0（共约 6~8 行，其余零改动）
Core\Src\main.c                    ← Follow_Init/Follow_Update 接入、急停/超时联动、
                                     OLED 显示跟随状态（沿用分页与门控）
MDK-ARM\breathing.uvprojx/.uvoptx  ← 新增 follow.c 时 Keil Add
Core\Inc\vision.h / Core\Src\vision.c ← 仅在必要时追加只读状态字段（不改接收与四条加固）
```

## 6. 禁止修改（硬边界）

```text
Core\Src\pid.c / control.c / encoder.c / motor.c / chassis.c / imu.c
Core\Src\comm_protocol.c / comm_uart.c / comm_actions.c
Core\Src\comm_session.c 除 commEmergencyStopFlag 外零改动（禁改底盘算法/协议/26B 遥测）
Core\Src\gimbal.c / Core\Inc\gimbal.h（F02 已验证，本单不改安全参数）
Core\Src\oled.c / oled.h（沿用分页刷新）
Core\Src\vision.c 四条硬件加固与 12B 帧解析；P1 优先级 1/2/3/4/5
breathing.ioc / TIM1~5 / I2C2 / 28 个底盘占脚
激光 GPIO / 实体发射机构 / HC-12 云台模式命令
沙盒 gimbal_bench 任何文件
```

## 7. 回传要求

```text
1. 修改文件清单 + Keil 编译结果（Error/Warning、hex 时间、14 个手动 .c 核对）
2. 急停/400ms 超时与 Follow_Update 联动实现说明
3. 静态跟随 / 底盘运动中跟随 / 全车满载三类实车数据（含收敛误差、30fps、无顿挫确认）
4. NO_TGT / TIMEOUT / GIMBAL_LOST 锁停行为实证
5. 底盘 1ms PID / IMU / 里程计 / HC-12 零回归与 12V 满载供电表现
6. 强 EMI 瞬间 F/E/U 读数抄录；Pitch 阶跃死区余量评估意见（是否需微调，本单不改）
7. 遗留问题与阶段 4 融合收官结论
```

---

## 8. 可复制提示词（整段粘给反重力）

```
你是反重力。这是 RM 哨兵机器人项目【派单 F04：正式融合 Step 3 — 双轴视觉跟随 + 全车满载联合回归】，
阶段 4 融合收官单。
若你是新对话，先读 D:\stm32\stm32f4\breath\AI_COLLAB\PLAN_STAGE_04.md（尤其 §五 Step 3）
与 D:\stm32\stm32f4\gimbal_bench\gimbal_bench\AI_COLLAB\AI_SYNC.md 建立上下文。
项目全景：主工程 breathing（D:\stm32\stm32f4\breath\breathing）四轮底盘，阶段 1/2/3 收官；
F02（底盘+云台双轴）✅、F03（视觉链路 + B1 统一分发 + 强 EMI 验证）✅ 均已签收；
沙盒 G01~G05 + G03B 全部实车通过，H1~H6 硬件整改完成，MaixCAM 竖屏 90° 已装机。
分工：人类编译下载 / 实车签收；你带用户实现排障；WorkBuddy 派单收口；
      称呼统一「反重力」，不写 Argon。

【Step 3 范围（严格按 Codex 规划，本单为融合收官）】
做：移植 follow.h/.c；开启 Follow_Update()；帧同步错峰 + OLED 分页；
    测试静态跟随、底盘运动中跟随、全车满载联合回归；
    顺手抄录强 EMI 瞬间 F/E/U 读数；评估 Pitch 单次阶跃死区余量并回报。
不做：不写激光 GPIO / 发射机构 / HC-12 云台模式命令；不重写底盘算法、不重构 HC-12 协议、
      不在 F407 重做云台内部位置 PID；不改已定 P1 优先级 1/2/3/4/5；
      ★ 不擅自改安全阈值（Pitch 死区评估后回报 WorkBuddy 决定）。

【★ WorkBuddy 裁决：方案 A 放行（12-26 15:50）】
原"禁改 comm_*.c"与门禁 #6"CMD_STOP 急停同时作用于底盘与云台"存在实证冲突：
comm_session.h 仅公开 commTimedOutFlag；comm_session.c:86 CMD_STOP 只调
Comm_Action_Abort()+Chassis_ForceStop() 后 return；link.py 随后每 ~170ms 发 CMD_POLL 心跳，
不改 comm_session.c 无法感知 CMD_STOP。
批准精准小豁免（与 F03 对 comm_uart.c 的 6 行豁免同级）：
  仅在 comm_session.h 加 `extern uint8_t commEmergencyStopFlag;`，
  comm_session.c 加定义 `uint8_t commEmergencyStopFlag = 0U;`、
  CMD_STOP 分支（is_dup 判断之前）置 1U、
  非 CMD_POLL 新恢复指令统一入口（Comm_ExecuteCommand 中
  `if (rx->type != COMM_TYPE_CMD_POLL)`）清 0U —— 共约 6~8 行。
  ★ 零改底盘算法、HC-12 协议与 26B 遥测（status 位不新增 bit）；
    CMD_POLL 心跳期间保持 1U 绝不误续跟；未连 HC-12 时为 0 不影响静态跟随独立测试。

【已交付态（F02+F03，13 个手动 .c，0 Error/0 Warning，别推翻）】
双轴：PA2/3/4→D36A 第2路(Yaw)，PC0/1/2→第1路(Pitch)；TIM8 PC6/PC7 硬件编码器(相序已对正)、
      PB0/PB1 EXTI0/1 双边沿 4 倍频(3.3V)；TIM6/7 异步脉冲 + 5 步梯形变速 + 同向流式续帧 +
      PRIMASK 临界区；Yaw ±90°/1600 步、Pitch ±100°/1800 步、20 cnt 到位、100 cnt LOST 锁死、
      EN 常高；Gimbal_SafeHoldCurrent() 已联动 commTimedOutFlag(400ms 断链锁停云台、EN 保持高)。
视觉：USART3 PC10/PC11 @115200 + DMA1_Stream1_CH4 Circular + IDLE(4)；12B 帧
      AA55 0C 01 cx cy area XOR 0D；~30fps；>500ms TIMEOUT；四条加固(PC11 上拉/ONEBIT/
      清 CR3.EIE/清 CR1.PEIE)；B1 统一 HAL_UART_ErrorCallback 于 comm_uart.c:218。
OLED：I2C1=400kHz，OLED_RefreshPage ~3ms + Gimbal_IsSafeForBlockingIO 门控 + 3s 双页轮换，
      主循环零全屏刷屏。
P1 优先级：TIM6/7=1 > EXTI0/1=2 > SysTick=3 > USART3/DMA1_Stream1=4 > USART1=5。
硬件：H1~H6 完成；云台底座已转 180° 对正车头，Yaw ±90° 全线束扫角零干涉。

【移植 follow.h/.c（沙盒已实车标定，原样移植）】
FOLLOW_MOUNT_VERTICAL=1（竖屏 90°：dx=cy-120, dy=cx-160）；YAW_SIGN=-1 / PITCH_SIGN=+1；
FOLLOW_DEADZONE_PX=10；KP_YAW=KP_PITCH=0.22 deg/px；跟随限幅 ±60°；MAX_STEP_DEG=2.5；
状态机 TIMEOUT/NO_TGT/HOLD/FOLLOW；增量式 curr_deg+delta 无积分过冲；
仅新视觉帧(frame_cnt 变化)时更新；GIMBAL_LOST 严禁调 SetTargetDeg 补发；
NO_TGT/TIMEOUT 瞬间锁停当前角不回中位。

【★ 融合独有安全联动（本单最关键，沙盒没有底盘急停）】
- 急停(CMD_STOP) 与 400ms 超时必须【同时作用于底盘与云台】：Follow_Update() 由
  `commTimedOutFlag || commEmergencyStopFlag` 统一门控，立即停止下发新目标，
  ★ 不得绕过 Gimbal_SafeHoldCurrent() 强行续跟；OLED 显示 ESTOP；
  恢复后按 ±2.5°/帧 平滑自动续跟，不得猛甩
- 视觉 NO_TGT / TIMEOUT 锁停当前角不回中位；GIMBAL_LOST 不补发
- Pitch 不顶机械挡块；沿用帧同步错峰 + OLED 分页 + Gimbal_IsSafeForBlockingIO 门控，
  ★ 绝不全屏刷屏抽干 TIM6/7 流式续帧缓冲

【允许改】Core/Inc/follow.h、Core/Src/follow.c（新建并 Keil Add）、Core/Src/main.c、
          Core/Inc/comm_session.h 与 Core/Src/comm_session.c（★ 仅限方案 A 的 6~8 行急停标志）、
          vision.h/.c(仅必要时追加只读状态，不改接收与四条加固)、MDK-ARM 工程配置
【禁止改】pid/control/encoder/motor/chassis/imu/comm_protocol/comm_uart/comm_actions.c、
          comm_session.c 除急停标志外的任何代码、gimbal.c/.h、oled.c/.h、
          vision.c 四条加固与 12B 帧解析、P1 优先级 1/2/3/4/5、.ioc、TIM1~5、I2C2、
          28 个底盘占脚、激光/发射机构/HC-12 云台命令、沙盒任何文件

【Step 3 验收门禁（Codex 规划原文）】
1. Keil 0 Error/0 Warning；14 个手动 .c 在册（13 + follow.c）
2. 视觉跟随无明显 10Hz 顿挫；30fps 稳定
3. NO_TGT / TIMEOUT / GIMBAL_LOST 全部有效（锁停当前位，不回中位、不补发）
4. Pitch 不顶机械挡块
5. 底盘移动、转向时云台跟随不干扰 1ms PID 和 HC-12
6. 急停(CMD_STOP)和 400ms 超时同时作用于底盘与云台
7. 12V 满载不复位、MaixCAM 不掉电、D36A 不过热
8. 静态跟随 / 底盘运动中跟随 / 全车满载三类实车通过
9. 抄录强 EMI 瞬间 F/E/U；评估 Pitch 阶跃死区余量并回报（不改安全参数）

【回传】改动文件清单与编译结果、急停/超时与 Follow_Update 联动说明、
三类跟随实车数据、NO_TGT/TIMEOUT/LOST 实证、底盘与 12V 满载零回归、
强 EMI F/E/U 读数、Pitch 死区评估意见、阶段 4 融合收官结论。
```

---

**下一位提示**：F04 门禁全过后，阶段 4 云台+视觉融合正式收官，届时由 Codex 接 MiMo 做阶段末总览与后续阶段规划（阶段 5/6）。激光指示（1 GPIO，上电默认关，CMD_STOP/目标丢失/通信超时均须关）作为后续独立小任务另立，本轮不做。
