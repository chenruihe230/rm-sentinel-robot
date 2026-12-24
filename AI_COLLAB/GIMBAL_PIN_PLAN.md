# 云台沙盒引脚配置方案（不冲突 + 方便融合）

> ## ⛔ 本文档已作废（2026-12-05 18:40 标注）请勿依据本文件配置引脚
>
> 作废原因：本文件基于 **11-22 的旧假设**（云台 = 自带 C12H 主控的智能外设、走 7B 串口角度帧），
> 而 **11-30~12-04 台架实物已推翻该假设**：
> ```text
> 实物只有 D36A 纯驱动板 + 步进电机，没有 C12H 主控板
> → 没有串口接收端，7B 角度帧协议不成立
> → 实际做法：F407 用 GPIO 直接发 STEP/DIR/EN（已实测跑通，3200 脉冲/圈）
> ```
> 另本文件另有两处硬错误：① 误称 TIM9/TIM12 支持编码器模式（RM0090：编码器接口只在
> TIM1~TIM5、TIM8 上，TIM9~TIM14 没有）② 沙盒时钟实为 HSI 16MHz（main.c
> `RCC_OSCILLATORTYPE_HSI`），非 HSE 25MHz。
>
> **当前有效的引脚方案：另见 `GIMBAL_PIN_PLAN_V2.md`（按实物重写）。**
> 本文仅作错误留档，不再维护。

> 原作者：WorkBuddy ｜ 原时间：2026-12-05 18:27（已作废）
> 依据：主工程 `breathing.ioc` 实际占用 + 沙盒 `gimbal_bench.ioc` 现状 + STM32F407 引脚复用表（已查证）
> 目标：**沙盒选的引脚 = 主工程将来也能用的同一组** → 融合时只搬代码、不改引脚

---

## 0. 核心策略（先说结论）

```text
★ 沙盒不要"随便选空闲脚"，要故意选「主工程上同样空闲」的那一组
  这样将来合并时：
    - gimbal.c/h 直接拷过去，一个引脚宏都不用改
    - CubeMX 只需把相同的 USART6/TIM 配置手工加进 breathing.ioc
    - 接线不用重焊
```

## 1. 两边现状（12-05 实查）

### 主工程 breathing（底盘板）

```text
PA0/PA1   TIM5 (M3 编码器)
PA5/PB3   TIM2 (M4 编码器)
PA6/PA7   TIM3 (M1 编码器)
PD12/PD13 TIM4 (M2 编码器)
PE9/PE11/PE13/PE14  TIM1 PWM
PE0~PE7  GPIO_Output（8 个电机方向/使能）
PA9/PA10  USART1 (HC-12)
PB6/PB7   I2C1 (OLED)
PB10/PB11 I2C2 (IMU)
PA13/PA14 SWD
PC14/PC15 OSC32
时钟：HSI 16MHz → PLL 168MHz，APB2=84MHz
```

### 沙盒 gimbal_bench（第二块板）

```text
文件：D:\stm32\stm32f4\gimbal_bench\gimbal_bench\gimbal_bench.ioc（12-04 已建）
现状：空白起步 —— 只有 PA0/PA1/PA2 三个 GPIO_Output + SWD(PA13/14) + OSC32(PC14/15)
      ★ 没有任何 USART/TIM/I2C 配置，正好从零规划
时钟：HSE 25MHz → PLL 168MHz（与主工程 HSI 16MHz 不同源，但都出 168MHz，
      USART6 分频结果一致；融合时建议统一时钟树，见 §5）
```

## 2. 推荐引脚方案（两层，按需选）

### 第 1 层：基础级（必做，先只做这个）

```text
USART6  PC6 = TX → 云台 RX
        PC7 = RX ← 云台 TX（标准固件不回传，接上备用）
        128000 bps 8N1 无流控

★ PC6/PC7 在主工程完全空闲（已核对 .ioc 无此引脚行）
★ 这是 STM32F407 上 USART6 的默认 AF8 引脚，也是 LQFP100 唯一实用选择
  （另一组 PG14/PG15 在 100 脚封装上没有）
★ 只需 2 根信号线 + 共地 → 零冲突、最容易融合
```

**结论：基础级只要 PC6/PC7，没有引脚冲突问题。** 沙盒就这样配，融合时照抄。

### 第 2 层：增强级（可选，台架确认有 6 芯编码器线才做）

两轴编码器各需一个支持编码器模式的定时器（必须 CH1+CH2 双通道）：

| 轴 | 定时器 | 引脚 | AF | 主工程占用 | 沙盒占用 |
|---|---|---|---|---|---|
| Yaw | **TIM9** | PA2 / PA3 | AF3 | ✅ 空闲 | ⚠️ PA2 现为 GPIO_Output（可释放） |
| Pitch | **TIM12** | PB14 / PB15 | AF9 | ✅ 空闲 | ✅ 空闲 |

**已查证的复用表**（STM32F405/407 AF mapping）：

```text
TIM9_CH1 = PA2 或 PE5 (AF3)     TIM9_CH2 = PA3 或 PE6 (AF3)
TIM12_CH1 = PB14 或 PH6 (AF9)  TIM12_CH2 = PB15 或 PH9 (AF9)
TIM1/8/9/10/11 挂 APB2；TIM2~7/12/13/14 挂 APB1
```

**为什么不用 PE5/PE6**：主工程 PE0~PE7 全是 GPIO_Output（电机控制），**已占用** —— 我上轮把 PE5/PE6 写成"空闲"是错的，此处纠正。所以 TIM9 必须用 **PA2/PA3**。

**为什么不能用其他定时器**：

```text
TIM2/3/4/5  主工程被四路编码器占满
TIM1        主工程被 PWM 占（PE9/PE11/PE13/PE14）；PA8 虽空但 CH2 需 PA9(USART1占)
TIM8        CH1/CH2 = PC6/PC7 与 USART6 冲突（AF3），且编码器模式只用 CH1/CH2
TIM6/7      基本定时器，无编码器接口
TIM10/11/13/14  单通道，不支持编码器模式
```

**沙盒操作**：把现有 `PA2 = GPIO_Output` 释放（改回未配置），PA2/PA3 一起配成 TIM9 编码器模式。

## 3. 调试口（可选，避开融合冲突）

```text
建议 USART3  PC10 = TX / PC11 = RX（AF7，两边都空闲）
  ★ 不要用 USART1(PA9/PA10) 做沙盒调试口 —— 主工程那两脚是 HC-12，
    用了将来融合就得改代码
  ★ 不要用 PA2/PA3(UART2) —— 增强级给 TIM9 了
PC10/PC11 主工程空闲已核对
```

用途：电脑串口助手发角度命令 → 沙盒收到 → 转 7B 帧发 USART6 → 云台，等价于把 S3-DEMO 工具搬到云台。

## 4. 完整接线表（沙盒板 ↔ 云台）

```text
F407 PC6  (USART6_TX)  → 云台 RX
F407 PC7  (USART6_RX)  ← 云台 TX     （标准固件静默，备用）
F407 GND               ↔ 云台 GND    ★ 必须共地
云台 VCC               → 独立电源     ★ 禁止从 F407 取电

【增强级时追加】
Yaw 编码器 A/B  → PA2 / PA3   (TIM9, AF3, 上拉)
Pitch 编码器 A/B → PB14 / PB15 (TIM12, AF9, 上拉)
编码器 VCC/GND  → 按模块规格（注意电平，可能需 3.3V/5V 匹配）
Z / PWM 相      → 悬空（官方绘图例程也是悬空）
```

## 5. 融合时的确切动作（现在就写清）

```text
1. 基础级：gimbal.c/h 直接拷进 breathing/Core；
   CubeMX 在 breathing.ioc 加 USART6(PC6/PC7, 128000 8N1)，人类 GUI 操作；
   重生成后重新 Add 手动 .c（11 个 + gimbal.c = 12 个）；
   接线不用动（PC6/PC7 主工程本来就空着）。

2. 增强级：再把 TIM9(PA2/PA3)、TIM12(PB14/PB15) 配置合并进 breathing.ioc；
   这四脚主工程也空着 → 同样不用重焊。
   ★ 注意：沙盒若曾用 TIM2/TIM5（官方绘图例程方案）做验证，
     融合时必须改成 TIM9/TIM12 —— 不要照搬。

3. 时钟树：沙盒 HSE25MHz vs 主工程 HSI16MHz，都出 168MHz；
   融合后以主工程的 HSI 配置为准，USART6 波特率不受影响，
   但若沙盒代码里有依赖 HSE_VALUE 的计算需复核。
```

## 6. 一句话给新对话/反重力

```text
沙盒 CubeMX：USART6 = PC6(TX)/PC7(RX)，128000 8N1；
调试口 USART3 = PC10/PC11（别占 USART1 的 PA9/PA10）；
增强级编码器 Yaw=TIM9(PA2/PA3 AF3)、Pitch=TIM12(PB14/PB15 AF9)，
先释放沙盒现有的 PA2 GPIO_Output；
★ 这些脚在主工程 breathing 全部空闲，融合时一个都不用改，也不用重焊。
```

---

**来源**：主工程 `.ioc`（12-05 实查）、沙盒 `.ioc`（12-04 实查）、STM32F405/407 AF mapping 表（已查证）、`GIMBAL_HARDWARE_FACTS.md` §6.5。
