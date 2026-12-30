# 派单 F02 — 正式融合 Step 1：底盘 + 云台双轴（不接视觉）

> 致 反重力：**本单是主工程 `breathing` 首次改动，属架构级 + 安全关键改动，严格按 Codex 规划 Step 1 执行。**
> 派单人：WorkBuddy ｜ 时间：2026-12-24 15:42 ｜ 依据：`breath\AI_COLLAB\PLAN_STAGE_04.md` §五 Step 1 + F01 `FUSION_PRECHECK.md`
> 前置：**人类已明确批准启动正式融合（2026-12-24 15:41）**；B1/B2/B3 及附带决策已由 Codex 拍板；Step 0 门禁须由人类现场确认完成
> 责任分工：**人类做 CubeMX / 编译下载 / 实车签收；反重力带用户实现；WorkBuddy 派单收口**

---

## 0. ★ Step 0 门禁（动手前人类逐项确认，未满足不得改 breathing）

```text
[ ] H1~H6 硬件整改全项完成（Pitch 编码器加长线+扎带、PB0/PB1 严格 3.3V、
    视觉串口短整线双绞、MaixCAM 独立供电共地、满载 12V 实测、星型共地 <0.5Ω）
[ ] breathing 可工作基线备份完成（Git 标签 + 整包压缩归档，可恢复）
[ ] 人类明确批准放开主工程零改动铁律 —— 已签字（12-24 15:41）
[ ] B1/B2/B3 和附带决策确认 —— Codex 已拍板（PLAN_STAGE_04.md）
[ ] USART3/MaixCAM/云台供电和共地检查完成
[ ] CubeMX 变更单确认
★ 任一项未打勾，停在 Step 0，不许动 breathing 任何文件。
```

## 1. Step 1 范围（严格按 Codex 规划，不叠加新功能）

```text
做：
1. 新增 6 GPIO + TIM6/7/8 + EXTI0/1（CubeMX 由人类点选）
2. I2C1=400kHz、StackSize=0x800
3. 设置 P1 中断优先级（见 §3）
4. 移植 gimbal.h/.c
5. 接入 OLED 分页刷新（OLED_RefreshPage）和切页 UI（底盘页 / 云台页）
6. 接入 Gimbal_IsSafeForBlockingIO() 与帧同步错峰刷屏机制

不做（留 F03 / F04，本单严禁提前塞入）：
✗ 不新增 USART3 / DMA1_Stream1_CH4 / IDLE
✗ 不移植 vision.c/.h、follow.c/.h、maixcam_blob_uart.py
✗ 不落地 B1 统一错误回调分发（F03 做）
✗ 不做实体发射机构、不写激光 GPIO、不新增 HC-12 云台模式命令
✗ 不重写底盘控制算法、不重构 HC-12 协议、不在 F407 重做云台内部位置 PID
```

## 2. CubeMX 变更单（人类亲手点，模型不得改 .ioc）

```text
新增 6 GPIO（均为主工程空闲脚，F01 已核对零冲突）：
  Yaw   PA2=STEP1、PA3=DIR1、PA4=EN1  → 物理接 D36A 第 2 路(ST2/DIR2/EN2)
  Pitch PC0=STEP2、PC1=DIR2、PC2=EN2  → 物理接 D36A 第 1 路(ST1/DIR1/EN1)
  全部 GPIO_Output 推挽；EN1/EN2 高电平使能

新增定时器/中断：
  TIM6 = Yaw 脉冲：Activated，PSC=8399，ARR=49，auto-reload preload Enable，
         NVIC TIM6_DAC_IRQn 抢占优先级 1
  TIM7 = Pitch 脉冲：同上，NVIC TIM7_IRQn 抢占优先级 1
  TIM8 = Yaw 编码器：Encoder Mode TI1/TI2，PC6/PC7(AF3)，四倍频，DIV1，Filter=4
  EXTI0/1 = Pitch 编码器：PB0=GPIO_EXTI0、PB1=GPIO_EXTI1，
            Rising/Falling 双边沿 + Pull-up，NVIC EXTI0_IRQn / EXTI1_IRQn 抢占优先级 2

修改已有配置：
  I2C1 (PB6/PB7 OLED)：100kHz → 400kHz  ★ 只改 I2C1，绝不动 I2C2(PB10/PB11 IMU)
  StackSize：0x400 → 0x800
  ★ 主工程 28 个已占脚（TIM1 PWM / TIM2~5 编码器 / I2C2 / USART1）严禁触动
  ★ 时钟树保持 HSI→PLL 168MHz / APB1=42MHz / APB1 Timers=84MHz
  ★ USART3 / DMA 本单不启用（留 F03）

Generate Code 后：Keil 重新 Add 手动 .c —— 原有 11 个 + 新增 gimbal.c = 12 个
  pid.c / control.c / encoder.c / motor.c / oled.c / chassis.c / imu.c /
  comm_protocol.c / comm_uart.c / comm_session.c / comm_actions.c / gimbal.c
```

## 3. P1 中断优先级（Codex 拍板，代码实证）

```text
TIM6_DAC_IRQn / TIM7_IRQn = 1  （双轴脉冲节拍）
EXTI0_IRQn / EXTI1_IRQn    = 2  （Pitch 编码器双边沿）
SysTick_IRQn               = 3  （1ms PID + 每 10ms IMU 轮询）
USART3_IRQn / DMA1_Stream1 = 4  （本单暂不启用，F03 预留）
USART1_IRQn                = 5  （HC-12）
★ 否决现阶段 P2；不得把 SysTick 设 0（主工程 SysTick 内含 400μs~2ms IMU 同步轮询）
```

## 4. 移植与共享资源整合

```text
1. 移植沙盒 gimbal.h/.c 到主工程 Core\Inc / Core\Src：
   保留全部已验证机制：双轴闭环、TIM6/7 异步脉冲、5 步梯形变速、
   同向在线流式续帧、Gimbal_PulseChan_ISR 极短 ISR、Gimbal_IsSafeForBlockingIO()、
   Yaw TIM8 16 位有符号强转 (int16_t)(uint16_t)、Pitch PB0/PB1 EXTI 查表 4 倍频解码、
   Yaw ±90°/1600 步、Pitch ±100°/1800 步、20 cnt 到位、100 cnt LOST 锁死、EN 常高
   ★ 通道映射不变：Yaw=D36A 第 2 路，Pitch=第 1 路
   ★ Pitch 编码器 PB0/PB1 硬件必须 3.3V（TTa 非 5V 容忍），Yaw PC6/PC7 可 5V

2. OLED 整合（B2 方案）：
   - oled.c 追加 OLED_RefreshPage(page)，一次只刷一页 128B（~3ms @400kHz）
   - UI 改为双页切换：底盘页（RPM/占空比/里程等原样）+ 云台页（双轴 TARGET/CURR/ERR/STATE）
   - 保留 Gimbal_IsSafeForBlockingIO() 与帧同步错峰调度；
     ★ 绝不允许主循环里出现 90ms 全屏阻塞刷屏（现 I2C1 已升 400kHz，全屏 ~23.6ms，
       但分页后应 ~3ms）
   - ★ 只改 I2C1 速率与 oled.c，不动 I2C2 与 IMU 采集逻辑

3. main.c 融合：
   - 保留原有底盘初始化与 1ms PID / IMU / 里程计 / HC-12 / 400ms 超时全部逻辑
   - 追加 Gimbal_Init() / Gimbal_Yaw_ZeroInit() / Gimbal_Pitch_ZeroInit()
   - 主循环非阻塞交替调用两轴 Update() + OLED 分页/切页调度
   - 上电默认双轴目标 0° / 中位不动，EN 常高
```

## 5. 允许修改（仅限）

```text
breathing\breathing.ioc       ← 仅人类亲手点（模型不改）
Core\Src\tim.c / tim.h        ← 仅 CubeMX 生成产物
Core\Src\gpio.c / main.h      ← 仅 CubeMX 生成产物
Core\Src\stm32f4xx_it.c/.h    ← 仅 CubeMX 生成产物
Core\Src\i2c.c                ← 仅速率 100kHz→400kHz（人类 CubeMX 生成）
MDK-ARM\breathing.uvprojx     ← 新增 gimbal.c 时 Keil Add
Core\Inc\gimbal.h             ← 新建（从沙盒移植）
Core\Src\gimbal.c             ← 新建（从沙盒移植）
Core\Inc\oled.h / Core\Src\oled.c ← 仅追加 OLED_RefreshPage 与双页 UI
Core\Src\main.c               ← 初始化、非阻塞调用、切页调度
```

## 6. 禁止修改（硬边界）

```text
Core\Src\pid.c / control.c / encoder.c / motor.c / chassis.c / imu.c
Core\Src\comm_protocol.c / comm_uart.c / comm_session.c / comm_actions.c
  ★ 底盘 1ms PID、IMU、里程计、HC-12 与 400ms 超时零回归；不得改 HAL_UART_ErrorCallback
    （F03 才做 B1 统一分发）
Core\Src\i2c.c 的 I2C2 部分 / PB10/PB11
TIM1~5 配置 / 主工程 28 个已占脚
沙盒 gimbal_bench 任何文件（本单只往主工程移植，不改沙盒）
vision.c/.h、follow.c/.h、maixcam_blob_uart.py（F03/F04 才移植）
激光 GPIO / 实体发射机构 / HC-12 云台模式命令
```

## 7. Step 1 验收门禁（Codex 规划原文，逐项核对）

```text
1. Keil Build 0 Error / 0 Warning；12 个手动 .c 全部在 Keil 工程树中
2. 底盘零回归：1ms PID、IMU、里程计、HC-12、400ms 断链停车全部正常
3. 上电双轴不误动，Pitch 不下坠（EN1/EN2 常高）
4. Yaw ±45°、Pitch 中位 ±30° 精度 ≤0.5°
5. 双轴并行无卡顿（TIM6/7 异步脉冲 + 流式续帧 + OLED 分页错峰生效）
6. 越界钳位、GIMBAL_LOST 锁死、安全停位有效
7. OLED 双页切换正常，底盘页显示与融合前一致；无长阻塞刷屏
8. 中断优先级 P1 实证：TIM6/7=1 > EXTI0/1=2 > SysTick=3 > USART1=5
9. 禁改文件零触碰；I2C2/IMU 未受影响；未提前塞入视觉/跟随/激光
```

## 8. 回传要求

```text
1. Step 0 门禁核对结果（H1~H6、备份基线、供电共地）
2. CubeMX 变更单执行记录（人类点选步骤）
3. 修改文件清单 + Keil 编译结果（Error/Warning、hex 时间、12 个手动 .c 核对）
4. 中断优先级代码实证（含 SysTick=3 与 TICK_INT_PRIORITY 核对）
5. OLED 分页刷新与双页 UI 实现说明
6. 底盘零回归核对 + 云台定点/并行/越界/LOST 实车数据
7. 遗留问题与是否建议进入 F03（Step 2 视觉链路）
```

---

## 9. 可复制提示词（整段粘给反重力）

```
你是反重力。这是 RM 哨兵机器人项目【派单 F02：正式融合 Step 1 — 底盘 + 云台双轴，不接视觉】。
若你是新对话，先读 D:\stm32\stm32f4\breath\AI_COLLAB\PLAN_STAGE_04.md（尤其 §五 Step 0/1）
与 D:\stm32\stm32f4\gimbal_bench\gimbal_bench\AI_COLLAB\FUSION_PRECHECK.md 建立上下文。
项目全景：主工程 breathing（D:\stm32\stm32f4\breath\breathing）是四轮差速底盘，
阶段 1/2/3 已收官；沙盒 gimbal_bench 的云台+视觉 G01~G05+G03B 全部实车验收通过。
人类已于 2026-12-24 15:41 明确批准放开主工程零改动铁律，正式融合启动。
分工：人类做 CubeMX / 编译下载 / 实车签收；你带用户实现排障；WorkBuddy 派单收口；
      称呼统一「反重力」，不写 Argon。

【★ Step 0 门禁（动手前先与用户逐项确认，未满足不得改 breathing）】
H1~H6 硬件整改完成；breathing 基线 Git 标签 + 整包压缩备份可恢复；人类批准记录存在；
B1/B2/B3 和附带决策已由 Codex 拍板（PLAN_STAGE_04.md）；供电共地检查完成；CubeMX 变更单确认。

【Step 1 范围（严格按 Codex 规划，不叠加新功能）】
做：新增 6 GPIO + TIM6/7/8 + EXTI0/1；I2C1=400kHz、StackSize=0x800；P1 优先级；
    移植 gimbal.h/.c；OLED 分页刷新 OLED_RefreshPage + 双页 UI（底盘页/云台页）；
    接入 Gimbal_IsSafeForBlockingIO() 与帧同步错峰刷屏。
不做：不新增 USART3/DMA/IDLE；不移植 vision/follow/MaixPy 脚本；
      不落地 B1 统一错误回调分发（F03 做）；不写激光/发射机构/HC-12 云台命令；
      不重写底盘算法、不重构 HC-12 协议、不在 F407 重做云台内部位置 PID。

【CubeMX 变更单（用户亲手点，你不改 .ioc）】
新增 6 GPIO：PA2=STEP1/PA3=DIR1/PA4=EN1 → D36A 第 2 路；
             PC0=STEP2/PC1=DIR2/PC2=EN2 → D36A 第 1 路；全 GPIO_Output 推挽，EN 高使能。
TIM6(Yaw 脉冲)/TIM7(Pitch 脉冲)：PSC=8399、ARR=49、auto-reload preload Enable，
  NVIC TIM6_DAC_IRQn / TIM7_IRQn 抢占优先级 1。
TIM8(Yaw 编码器)：PC6/PC7(AF3) Encoder TI1/TI2 四倍频 DIV1 Filter=4。
EXTI0/1(Pitch 编码器)：PB0=EXTI0、PB1=EXTI1，Rising/Falling 双边沿 + Pull-up，
  NVIC EXTI0/EXTI1 抢占优先级 2。
改：I2C1(PB6/PB7 OLED) 100kHz→400kHz（★ 只改 I2C1，绝不动 I2C2/PB10/PB11 IMU）；
    StackSize 0x400→0x800；时钟树保持 168MHz/APB1=42MHz/TIM=84MHz。
★ 主工程 28 个已占脚（TIM1 PWM/TIM2~5 编码器/I2C2/USART1）严禁触动；USART3/DMA 本单不启用。
Generate 后 Keil 重新 Add 手动 .c：原 11 个 + gimbal.c = 12 个。

【P1 中断优先级（Codex 拍板）】
TIM6/7=1 > EXTI0/1=2 > SysTick=3 > USART3/DMA=4(预留) > USART1=5。
★ 否决 P2；不得设 SysTick=0（主工程 SysTick 含 400μs~2ms IMU 同步轮询）。

【移植与整合】
从沙盒移植 gimbal.h/.c，保留全部已验证机制：双轴闭环、TIM6/7 异步脉冲、5 步梯形变速、
同向在线流式续帧、极短 ISR、Gimbal_IsSafeForBlockingIO()、Yaw TIM8 16 位强转
(int16_t)(uint16_t)、Pitch PB0/PB1 EXTI 查表 4 倍频、Yaw ±90°/1600 步、
Pitch ±100°/1800 步、20 cnt 到位、100 cnt LOST 锁死、EN 常高、Yaw=D36A 第2路/Pitch=第1路。
★ Pitch 编码器 PB0/PB1 硬件必须 3.3V（TTa 非 5V 容忍），Yaw PC6/PC7 可 5V。
oled.c 追加 OLED_RefreshPage(page)（一次 128B ~3ms @400kHz），UI 改底盘页/云台页切换，
保留 Gimbal_IsSafeForBlockingIO() 与帧同步错峰，绝不允许长阻塞刷屏。
main.c 保留底盘 1ms PID/IMU/里程计/HC-12/400ms 超时全部逻辑，追加云台初始化与
两轴非阻塞 Update，上电目标 0°/中位不动、EN 常高。

【允许改】.ioc(仅用户点)/CubeMX 生成的 tim.c、gpio.c、main.h、stm32f4xx_it.c/.h、i2c.c(仅速率)、
  MDK-ARM 工程配置(Add gimbal.c)、Core/Inc/gimbal.h、Core/Src/gimbal.c、oled.h/.c、main.c
【禁止改】pid.c/control.c/encoder.c/motor.c/chassis.c/imu.c/comm_*.c(全部底盘，含
  HAL_UART_ErrorCallback 留 F03)、I2C2/PB10/PB11、TIM1~5、主工程 28 个已占脚、
  沙盒 gimbal_bench 任何文件、vision/follow/MaixPy、激光/发射机构/HC-12 云台命令

【Step 1 验收门禁（Codex 规划原文）】
1. Keil 0 Error/0 Warning；12 个手动 .c 全部在册
2. 底盘零回归：1ms PID、IMU、里程计、HC-12、400ms 断链停车全部正常
3. 上电双轴不误动、Pitch 不下坠（EN 常高）
4. Yaw ±45°、Pitch 中位 ±30° 精度 ≤0.5°
5. 双轴并行无卡顿（异步脉冲+流式续帧+OLED 分页错峰生效）
6. 越界钳位、GIMBAL_LOST 锁死、安全停位有效
7. OLED 双页切换正常，底盘页与融合前一致，无长阻塞刷屏
8. 中断优先级 P1 代码实证
9. 禁改文件零触碰，未提前塞入视觉/跟随/激光

【回传】Step 0 门禁核对、CubeMX 步骤、文件清单与编译结果、优先级实证、
OLED 分页与双页 UI 说明、底盘零回归与云台实车数据、遗留问题与是否建议进入 F03。
```

---

**下一位提示**：Step 1 门禁任一项不通过，必须先回退或修复，不得进入 F03（Step 2 视觉链路）叠加新功能掩盖问题。F03 将新增 USART3/DMA/IDLE、移植 `vision.c/.h` 并落地 B1 统一错误回调分发；F04 移植 `follow.c/.h` 做跟随与全车满载联合回归。
