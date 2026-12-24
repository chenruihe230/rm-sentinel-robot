# 派单 G03B — TIM6/TIM7 定时中断发脉冲 + 变速平滑

> 致 反重力：**本单是架构级重构 + 安全关键改动，把阻塞式发脉冲改成双轴并行异步发脉冲。**
> 派单人：WorkBuddy ｜ 时间：2026-12-24 09:50 ｜ 依据：G05 遗留（用户明确要求优先派发）
> 前置：**G01~G05 全部实车验收通过**；主工程 `breathing` 全程零改动

---

## 0. 本单性质与分工

```text
你（反重力）执行：
  1. 设计并实现 TIM6(Yaw) / TIM7(Pitch) 异步脉冲引擎 + 梯形加减速
  2. 把 gimbal.c 的阻塞式 Gimbal_StepDir() 调用改为异步装载 + 完成回调
  3. 保持所有已验证安全参数与视觉/跟随链路无回归
  4. 出分步指南、核对验收、整理回传
用户执行：
  1. 亲手 CubeMX 增量配置 TIM6 / TIM7（不动已有配置）
  2. 编译下载、实车验证丝滑度与所有安全回归、放行
```

## 1. ★ 阻塞瓶颈（本单要解决什么）

G05 实车确认：当前 `gimbal.c` 的 `Gimbal_StepDir()` 用 `HAL_Delay(2)` 半周期阻塞发脉冲，实际每步约 6ms；双轴轮流发批 + I2C OLED 刷屏交替执行，导致跟随明显顿挫，且视觉链路端到端延迟被拖长。

**目标**：双轴脉冲由 TIM6/TIM7 硬件定时中断异步产生，两轴真正并行、变速平滑，主循环只做决策与显示，不再被发脉冲阻塞。

## 2. ★ 定时器与中断优先级裁决（WorkBuddy 拍板，融合零冲突）

```text
资源（V2 §10 已核对 breathing.ioc 无冲突）：
  TIM6 → Yaw 脉冲；TIM7 → Pitch 脉冲
  两者都是基本定时器（无 PWM 通道、无编码器接口），主工程 TIM6/7 未启用 ✓
  时钟：APB1 定时器 84MHz（沙盒与主工程一致，HSI→PLL 168MHz、APB1 div4=42MHz）

★ 抢占优先级裁决 = 1（不是建议的 0）：
  SysTick = 0   → 1ms HAL 时基 / 融合后 1ms PID，必须最高，不能被同级 TIM 拖慢
  TIM6/7  = 1   → 脉冲节拍，★ 高于 EXTI 保不丢步、低于 SysTick 保时基
  EXTI0/1 = 2   → Pitch 编码器双边沿软件解码
  USART3 IDLE / DMA1_Stream1 = 3 → 视觉帧（最低，不抢脉冲节拍）
  理由：若 TIM6/7 设 0 与 SysTick 同级，Cortex-M4 同级不可抢占，
        TIM 中断若叠加会拖慢 HAL_Delay 时基；设 1 兼顾三者且融合主工程后仍成立。
```

## 3. 已确定事实（全部实车验证，严禁改坏）

```text
Yaw：TIM8 PC6/PC7 硬件编码器，PA2/PA3/PA4 → D36A 第 2 路；
     ±90° 限幅 / 1600 步硬上限 / 20 cnt 到位 / 100 cnt 丢步 LOST / 1.25125 cnt/step
Pitch：PB0/PB1 EXTI0/1 双边沿软件正交解码（VCC=3.3V，TTa 非 5V 容忍！），
       PC0/PC1/PC2 → D36A 第 1 路；±100° 钳位(±1111 cnt) / 1800 步硬上限 /
       20 cnt 到位 / 100 cnt 丢步 LOST；机械限位 -114.8°~+113.9°
EN：高电平使能，Pitch EN2 全程保持使能防重力下坠
视觉：USART3 PC10/PC11 + DMA1_Stream1_CH4 Circular + IDLE(3)，12B 帧，~30fps；
      ★ vision.c 四条加固必留：PC11 内部上拉 + USART_CR3_ONEBIT + 清 CR3.EIE + 清 CR1.PEIE
      ★ 串口用短整线 + 双绞远离 12V 电机线
跟随：follow.h/.c，FOLLOW_MOUNT_VERTICAL=1（竖屏 90° 安装，dx=cy-120 / dy=cx-160），
      KP=0.22 deg/px，死区 10px，限幅 ±60°，2.5°/帧限速，YAW_SIGN=-1 / PITCH_SIGN=+1
中断优先级现状：SysTick=0 > EXTI0/1=2 > USART3 IDLE/DMA=3
```

## 4. 架构设计（本单核心，按此实现）

### W1 — CubeMX 增量配置（用户亲手点）

```text
1. TIM6：启用（基本定时器，无通道），NVIC 使能 TIM6_DAC_IRQn，抢占优先级 1
2. TIM7：启用（基本定时器，无通道），NVIC 使能 TIM7_IRQn，抢占优先级 1
3. 不动 TIM8 / USART3 / DMA / EXTI0/1 / I2C1 / 任何已有 GPIO
4. Generate Code → 重新 Add 手动 .c（gimbal.c / oled.c / vision.c / follow.c）
```

### W2 — 异步脉冲引擎（必做）

```text
设计要点（保持现有上层闭环框架，只替换"批内发脉冲"方式）：
1. 在 gimbal.c 为两轴各建一个脉冲通道状态：
   - 方向 dir、剩余步数 remain、本批总步数、当前半周期 ARR、加减速阶段、busy 标志
2. TIM6/TIM7 更新中断（ISR 极短，几微秒）：
   - 翻转对应 STEP 引脚（SET / RESET 各一次中断，即半周期触发一次）
   - 递减剩余半周期计数；按加减速曲线更新 ARR
   - 发完本批最后一步 → 停定时器、STEP 拉低、清 busy、置「批完成」标志
   ★ ISR 内禁止 HAL_Delay、禁止刷 OLED、禁止读编码器、禁止调用上层闭环
3. 上层 Gimbal_Yaw_Update() / Gimbal_Pitch_Update() 改为：
   - 若本轴 busy → 直接返回 GIMBAL_MOVING（不阻塞）
   - 若空闲 → 读编码器算 err、判到位/丢步 → 计算本批方向+步数 →
     装载 TIM6/7 的 ARR 与步数并启动 → 立即返回
4. 两轴各自独立 TIM，天然并行；主循环里 Vision_Update + Follow_Update +
   两轴 Update + OLED 全部非阻塞
```

### W3 — 梯形加减速变速（必做）

```text
时基：PSC = 8400-1 → 10kHz（0.1ms/tick），ARR = 半周期 tick 数 - 1
  100 步/秒 → 半周期 5.0ms → ARR=49（起步/收尾）
  500 步/秒 → 半周期 1.0ms → ARR=9（匀速）
  最高建议 <= 800 步/秒 → ARR >= 6（再快中断太密、易丢步）
曲线：起步加速 → 匀速 → 到目标前减速（梯形），按剩余步数决定当前阶段
★ 首次上机先用保守上限（如 400~500 步/秒）实测不丢步，再逐步提速；
  回传说明最终速度上限与实测依据
★ 变速不得改变总脉冲数 —— 到位精度仍由编码器闭环保证
```

### W4 — 安全参数零回归（必做，逐项核对）

```text
1. Yaw ±90° / Pitch ±100° 目标限幅不变
2. Yaw 1600 / Pitch 1800 步硬上限不变；脉冲预算与丢步检测（|err|>100 cnt → LOST 锁死）不变
3. 到位阈值 20 cnt 不变；GIMBAL_LOST 锁死时跟随不得补发（follow.c 逻辑不变）
4. 上电默认不动（YAW=0 / PITCH=中位 0），EN 保持使能，Pitch 不下坠
5. TIM8 16 位强转 (int16_t)(uint16_t) 不动；Pitch EXTI 双边沿 4 倍频不动
6. vision.c 四条加固不动；follow.c 竖屏映射与参数不动
7. 主工程零改动；不改 .ioc（用户点）、不改 usart.c/dma.c/gpio.c/i2c.c/oled.c/main.h
```

### W5 — 实车验收（必做）

```text
1. 上电：双轴不动、Pitch 不下坠、视觉 30fps、OLED 正常
2. 单轴定点：Yaw +45°/-45°、Pitch 中位 ±30° → 精度不劣于 G02/G03（≤0.5°）
3. 双轴同时大角度指令 → 确认两轴并行、无互相阻塞、无顿挫
4. 视觉跟随：色块移动 → 丝滑度明显改善（用户实车主观确认）；
   NO_TGT / TIMEOUT 仍锁停当前位；Pitch 不顶挡块、无猛甩
5. 安全回归：越界钳位、GIMBAL_LOST 锁死、上电不动
6. ★ 实测视觉链路端到端总延迟（填实测记录 §7，G05 遗留项）
7. 观察 30fps 视觉链路无回归（TIM6/7 优先级 1 不影响 USART3 IDLE）
```

## 5. 允许修改（仅限）

```text
gimbal_bench.ioc                 ← 仅用户亲手点：启用 TIM6/TIM7 + NVIC 优先级 1（模型不改）
Core/Src/tim.c / tim.h           ← 仅 CubeMX 重生成产物（用户操作，模型不改）
Core/Src/stm32f4xx_it.c / .h     ← 仅 CubeMX 重生成产物（用户操作，模型不改）
Core/Inc/gimbal.h                ← 异步接口/状态扩展（如 IsBusy 等）
Core/Src/gimbal.c                ← 脉冲引擎 + 梯形变速 + 上层闭环对接
Core/Src/main.c                  ← 若需配合非阻塞调度微调（尽量少动）
```

## 6. 禁止修改（硬边界）

```text
Core/Src/usart.c / dma.c / gpio.c / i2c.c / oled.c / main.h
Core/Src/vision.c / Core/Inc/vision.h   ← 四条加固 + 帧解析已验证，本单不动
Core/Src/follow.c / Core/Inc/follow.h   ← 跟随参数已标定，本单不动
maixcam_blob_uart.py 帧格式
TIM8 配置 / Pitch 3.3V 供电 / 16 位强转 / EXTI0/1 双边沿
主工程 breathing\ 任何文件
AI_COLLAB\ 下文档（由 WorkBuddy 收口）
```

## 7. 安全要求

```text
★ 先保守速度上限上机实测不丢步，再提速；丢步则降速，不许靠加大电流硬顶
★ ISR 极短：TIM6/7 中断只翻 GPIO + 减计数 + 改 ARR，禁止 HAL_Delay/刷屏/读编码器
★ 优先级 1（低于 SysTick 0、高于 EXTI 2、高于 USART3 IDLE 3）
★ 所有已验证安全参数与保护逻辑零回归（见 W4）
★ 接线/换线断电；Pitch 编码器仍 3.3V；串口短整线远离 12V 电机线
★ 不写开火/激光逻辑（用户已决定不做实体发射机构，激光指示后续可选、先跳过）
```

## 8. 验收标准

1. Keil Build **0 Error / 0 Warning**，下载运行稳定。
2. TIM6/TIM7 异步脉冲引擎工作，双轴并行、梯形变速；ISR 极短。
3. 单轴定点精度不劣于 G02/G03（≤0.5°），无丢步。
4. 视觉跟随丝滑度用户实车确认明显改善，NO_TGT/TIMEOUT 锁停保持当前位。
5. 视觉链路端到端总延迟实测并记录（填实测记录 §7）。
6. W4 全部安全参数零回归；30fps 视觉无回归。
7. 禁改文件零触碰；主工程零改动。

## 9. 回传要求

```text
1. 修改文件清单 + CubeMX 步骤（用户执行）
2. Keil 编译结果（Error/Warning、hex 时间）
3. 异步引擎架构说明（ISR 职责、上层对接、batch 流转）
4. 速度参数：PSC/ARR、起停/最高步每秒、加减速策略，及实测不丢步依据
5. 优先级配置核对（SysTick0 / TIM6-7=1 / EXTI2 / USART3_IDLE3）
6. 实车数据：单轴精度、双轴并行、跟随丝滑度、端到端总延迟、安全回归
7. 遗留问题与建议（是否进入主工程融合准备）
```

---

## 11. 可复制提示词（整段粘给反重力）

```
你是反重力。这是 RM 哨兵机器人云台专项【派单 G03B：TIM6/TIM7 定时中断发脉冲 + 变速平滑】。
若你是新对话，先读 D:\stm32\stm32f4\gimbal_bench\gimbal_bench\AI_COLLAB\README.md 和 AI_SYNC.md
建立上下文；项目全景与分工链：主工程 breathing 全程零改动，沙盒调通后一次性融合；
你带我写代码出效果，我（用户）亲手 CubeMX/编译下载实车验证，WorkBuddy 在另一对话派单收口。

【前置：G01~G05 全部实车验收通过，双轴闭环 + 视觉跟随已跑通】
- Yaw：TIM8 PC6/PC7 硬件编码器，PA2/PA3/PA4 → D36A 第 2 路，
       ±90° 限幅 / 1600 步硬上限 / 20 cnt 到位 / 100 cnt 丢步 LOST / 1.25125 cnt/step
- Pitch：PB0/PB1 EXTI0/1 双边沿软件正交解码（VCC=3.3V，TTa 非 5V 容忍！），
         PC0/PC1/PC2 → D36A 第 1 路；±100° 钳位(±1111 cnt) / 1800 步硬上限 / 20 cnt 到位 / 100 cnt LOST
- 视觉：USART3 PC10/PC11 + DMA1_Stream1_CH4 Circular + IDLE(3)，12B 帧，~30fps；
        ★ vision.c 四条加固必留：PC11 内部上拉 + USART_CR3_ONEBIT + 清 CR3.EIE + 清 CR1.PEIE
- 跟随：follow.h/.c，FOLLOW_MOUNT_VERTICAL=1（竖屏 90° 安装），KP=0.22，死区 10px，
        ±60° 限幅，2.5°/帧限速，YAW_SIGN=-1 / PITCH_SIGN=+1
- 当前中断优先级：SysTick=0 > EXTI0/1=2 > USART3 IDLE/DMA=3

【本单要解决的瓶颈】
gimbal.c 的 Gimbal_StepDir() 用 HAL_Delay(2) 阻塞发脉冲（实际每步 ~6ms），
双轴轮流发批 + OLED 刷屏交替 → 跟随明显顿挫。改成 TIM6/TIM7 异步发脉冲 + 变速平滑。

【★ 资源与优先级（WorkBuddy 拍板，融合零冲突）】
TIM6 → Yaw 脉冲；TIM7 → Pitch 脉冲（基本定时器，breathing.ioc 中 TIM6/7 均未启用 ✓）
APB1 定时器时钟 84MHz。
★ 抢占优先级 = 1（不是 0）：SysTick=0 保持最高（保 1ms HAL 时基/融合后 1ms PID），
  TIM6/7=1 高于 EXTI=2（保脉冲节拍不丢步），USART3 IDLE=3 最低不抢脉冲。
  同级 0 会与 SysTick 互相阻塞，故定为 1。

【W1 CubeMX（用户亲手点，你出指南）】
启用 TIM6、TIM7（无通道），NVIC 使能 TIM6_DAC_IRQn / TIM7_IRQn，抢占优先级 1；
不动 TIM8/USART3/DMA/EXTI0/1/I2C1/已有 GPIO；Generate 后重新 Add 手动 .c。

【W2 异步脉冲引擎（保持现有上层闭环框架，只替换"批内发脉冲"）】
- gimbal.c 为两轴各建脉冲通道状态（dir/remain/总步数/当前ARR/加减速阶段/busy）
- TIM6/7 更新 ISR 极短：只翻转 STEP 引脚 + 递减半周期计数 + 改 ARR；
  本批发完 → 停定时器、STEP 拉低、清 busy、置批完成标志。
  ★ ISR 内禁止 HAL_Delay / 刷 OLED / 读编码器 / 调上层闭环
- Gimbal_Yaw_Update / Gimbal_Pitch_Update 改为：busy 直接返回 MOVING（不阻塞）；
  空闲时读编码器算 err → 判到位/丢步 → 算本批方向+步数 → 装载 TIM 并启动 → 立即返回
- 两轴各自独立 TIM 天然并行；主循环 Vision/Follow/两轴 Update/OLED 全非阻塞

【W3 梯形加减速】
PSC=8400-1 → 10kHz（0.1ms/tick），ARR=半周期 tick 数-1：
  100 步/秒 → ARR=49（起停）；500 步/秒 → ARR=9（匀速）；最高 <=800 步/秒 → ARR>=6
梯形：起步加速 → 匀速 → 收尾减速（按剩余步数分段）。
★ 首次上机用保守上限（400~500 步/秒）实测不丢步再提速，回传最终上限与依据；
  变速不得改变总脉冲数，到位精度仍由编码器闭环保证。

【W4 安全零回归（逐项核对）】
Yaw ±90°/1600 步、Pitch ±100°/1800 步、20 cnt 到位、100 cnt LOST 锁死全部不变；
上电不动、Pitch EN2 保持使能不下坠；TIM8 16 位强转、Pitch EXTI 双边沿 3.3V、
vision.c 四条加固、follow.c 竖屏映射与参数全部不动。

【W5 实车验收】
上电不动 → Yaw ±45° / Pitch 中位 ±30° 精度不劣于 0.5° → 双轴同时大角度确认并行无顿挫 →
视觉跟随丝滑度用户确认明显改善、NO_TGT/TIMEOUT 仍锁停当前位、不顶挡块 →
越界钳位与 LOST 回归 → ★ 实测视觉链路端到端总延迟填实测记录 §7 → 30fps 视觉无回归。

【边界】
允许改：.ioc(仅用户点 TIM6/7)、CubeMX 生成的 tim.c/.h 与 stm32f4xx_it.c/.h、
        Core/Inc/gimbal.h、Core/Src/gimbal.c、Core/Src/main.c(尽量少动)
禁止改：usart.c/dma.c/gpio.c/i2c.c/oled.c/main.h、vision.c/.h、follow.c/.h、
        TIM8 配置、Pitch 3.3V、16 位强转、EXTI0/1、maixcam_blob_uart.py 帧格式、
        主工程任何文件；★ 不写开火或激光逻辑（用户已决定不做实体发射机构，激光后续可选先跳过）

【回传】改动文件清单、CubeMX 步骤、编译结果、异步引擎架构与 ISR 职责、
速度参数(PSC/ARR/上限与不丢步依据)、优先级核对、单轴精度/双轴并行/跟随丝滑度/
端到端总延迟/安全回归、遗留问题。
```

---

**下一位提示**：本单完成后云台双轴追踪丝滑度拉满，进入「主工程融合准备」阶段（资源总账见 V2 §10 / VISION_MAIXCAM_INTERFACE §8）。用户已明确**不做实体发射机构**；激光指示（单独 1 个 GPIO，先跳过）作为后续可选扩展，不单独立 G06 开火单。
