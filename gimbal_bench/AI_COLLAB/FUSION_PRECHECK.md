# FUSION_PRECHECK — 云台 + 视觉并入主工程 `breathing` 融合前核对清单

> 产出：反重力（Argon）｜ 派单：`F01_FUSION_AUDIT` ｜ 时间：2026-12-24
> 审计方式：**纯只读实证核对**（逐行比对 `breathing.ioc`、`gimbal_bench.ioc`、两工程 Keil `.uvprojx` 与全部底层驱动源码；零代码改动、零主工程触碰、零 `.ioc` 改动）。
> 关联基准：
> - 主工程（只读审计）：`D:\stm32\stm32f4\breath\breathing\`（阶段 1/2/3 已收官，四轮差速底盘 + 1ms PID + 维特 IMU + HC-12）
> - 沙盒工程（阶段 4 闭环）：`D:\stm32\stm32f4\gimbal_bench\gimbal_bench\`（G01~G05 + G03B 全部实车验收通过）
> - 权威参考：`D:\stm32\stm32f4\breath\AI_COLLAB\GIMBAL_PIN_PLAN_V2.md`、`VISION_MAIXCAM_INTERFACE.md`

---

## 0. 一句话结论与阻塞项总览

**结论：硬件引脚、外设、DMA 与时钟树 100% 零冲突，具备启动正式融合的基础条件；但实读主工程源码发现了 4 项必须在正式融合动代码前解决/拍板的阻塞项（详见下表），目前属于「条件就绪（Conditional Go）」，须先由人类完成硬件整改并由 Codex 接 MiMo 在正式融合规划中定夺 3 项架构决策后再开干。**

| 编号 | 阻塞/风险项 | 严重度 | 实证来源 | 放行前提 |
|---|---|---|---|---|
| **B1** | **链接符号冲突：`HAL_UART_ErrorCallback` 重复定义** | 🔴 必报错（L6200E） | `breathing\Core\Src\comm_uart.c:218` vs `gimbal_bench\Core\Src\vision.c:270` | 融合规划中拆为统一分发入口（`USART1` → `comm_uart`、`USART3` → `Vision_OnUartError`） |
| **B2** | **主工程 OLED 刷新 ~90ms 会抽干脉冲续帧缓冲、拖垮 30fps 跟随**（实证根因：主工程 `I2C1` 仍为 `100 kHz`，沙盒为 `400 kHz`） | 🔴 高风险 | `breathing\Core\Src\i2c.c:42` (`100000`) vs `gimbal_bench\Core\Src\i2c.c:41` (`400000`) | Codex/人类拍板 OLED 优化方案（推荐：`I2C1` 升 `400kHz` + `OLED_RefreshPage` 按页分片刷新 + 保留 `Gimbal_IsSafeForBlockingIO()` 与帧同步调度） |
| **B3** | **中断优先级与 `SysTick` 内含 400μs~2ms IMU 同步轮询冲突** | 🔴 高风险 | `breathing.ioc:74` (`SysTick=15`)、`stm32f4xx_it.c:191 -> chassis.c:438 -> imu.c:210` | Codex/人类拍板采用 **方案 P1（`TIM6/7=1 > EXTI=2 > SysTick=3 > USART3=4 > USART1=5`）**，或采用 **方案 P2（先将 `IMU_Update10ms` 移出 `SysTick` 再设 `SysTick=0`）** |
| **B4** | **硬件线束与供电整改未完成**（Pitch 编码器线偏短易拉脱、12V 整机满载电流与压降未实测） | 🟠 硬件前置 | G03B 实车（曾拉松触发 `PS:LOST`）、`实测记录.md` §1/§2 空白项 | 人类完成 Pitch 编码器换加长线+扎带、确认 `PB0/PB1` 3.3V、实测底盘+D36A+MaixCAM 满载 12V 压降 |

---

## 1. W1 — 资源总账逐项冲突核对（基于两工程 `.ioc` 与源码实证）

### 1.1 引脚冲突核对表（新增 12 脚 + 共享 I2C1 + 禁碰脚）

| 归属 | 信号功能 | 沙盒引脚 | 沙盒配置（`gimbal_bench.ioc`） | 主工程占用情况（`breathing.ioc` 实查） | 冲突判定 | 融合注意事项 |
|---|---|---|---|---|---|---|
| 云台 Yaw | `STEP1`（接 D36A `ST2`） | **PA2** | `GPIO_Output`, Label=`STEP1` | **空闲**（未配置） | ✅ 无冲突 | D36A 第 2 路，宏名沿用 `STEP1` |
| 云台 Yaw | `DIR1`（接 D36A `DIR2`） | **PA3** | `GPIO_Output`, Label=`DIR1` | **空闲**（未配置） | ✅ 无冲突 | DIR=0 逆时针(cnt 增)，DIR=1 顺时针(cnt 减) |
| 云台 Yaw | `EN1`（接 D36A `EN2`） | **PA4** | `GPIO_Output`, Label=`EN1` | **空闲**（未配置） | ✅ 无冲突 | 高电平使能，常高不断电 |
| 云台 Pitch | `STEP2`（接 D36A `ST1`） | **PC0** | `GPIO_Output`, Label=`STEP2` | **空闲**（未配置） | ✅ 无冲突 | D36A 第 1 路，宏名沿用 `STEP2` |
| 云台 Pitch | `DIR2`（接 D36A `DIR1`） | **PC1** | `GPIO_Output`, Label=`DIR2` | **空闲**（未配置） | ✅ 无冲突 | 校正后 DIR=1 抬头(cnt 增)，DIR=0 低头(cnt 减) |
| 云台 Pitch | `EN2`（接 D36A `EN1`） | **PC2** | `GPIO_Output`, Label=`EN2` | **空闲**（未配置） | ✅ 无冲突 | 高电平使能，常高防重力下坠 |
| 云台 Yaw 反馈 | TIM8 编码器 A/B | **PC6 / PC7** | `TIM8_CH1/CH2` (AF3), TI12 四倍频, Filter=4, DIV1 | **空闲**（未配置） | ✅ 无冲突 | 5V 容忍（FT）；VCC=5V 共地；`(int16_t)(uint16_t)` 强转 |
| 云台 Pitch 反馈 | EXTI 软件正交 A/B | **PB0 / PB1** | `GPIO_EXTI0/1` Rising/Falling 双边沿 + `PULL_UP` | **空闲**（主工程 `PA0/PA1` 走 TIM5 AF2，不占 EXTI0/1） | ✅ 无冲突 | **★ TTa 非 5V 容忍（上限 3.6V），VCC 严禁接 5V，必须 3.3V** |
| 视觉 MaixCAM | USART3 TX / RX | **PC10 / PC11** | `USART3_TX/RX` (AF7), 115200 8N1 | **空闲**（`PB10/PB11` 被主工程 `I2C2` 占，已避开） | ✅ 无冲突 | `IO13(TX)→PC11(RX)`、`IO12(RX)←PC10(TX)`，3.3V 直连共地 |
| 共用显示 | I2C1 OLED | **PB6 / PB7** | `I2C1_SCL/SDA`, **400 kHz Fast** | **已占**：`I2C1_SCL/SDA` OLED，**100 kHz Standard** | ⚠️ 速率/界面差异 | 见 §2.1：速率差异导致 90ms vs 23.6ms；且需合并底盘/云台两套显示 |
| 主工程已占（禁碰） | 底盘 PWM / 编码器 / IMU / HC-12 | — | 未占用 | `PE9/11/13/14`(TIM1)、`PE0~7`(电机方向)、`PA0/1`(TIM5)、`PA5/PB3`(TIM2)、`PA6/7`(TIM3)、`PD12/13`(TIM4)、`PB10/11`(I2C2)、`PA9/10`(USART1) | ✅ 零重叠 | 融合 CubeMX 严禁触动上述 28 脚 |

### 1.2 外设资源总账核对表

| 外设 | 主工程 `breathing` | 沙盒 `gimbal_bench` | 融合后状态 | 冲突判定 |
|---|---|---|---|---|
| `TIM1` | 4 路底盘 PWM（20kHz, `ARR=8399`, 无中断） | 未使用 | 保留给底盘 | ✅ 无冲突 |
| `TIM2 ~ TIM5` | 4 路底盘编码器（M4/M1/M2/M3, TI12, Filter=15） | 未使用 | 保留给底盘 | ✅ 无冲突 |
| **`TIM6`** | **未启用** | Yaw 异步步进脉冲（`PSC=8399, ARR=49, ARPE=EN`） | 新增给云台 Yaw | ✅ 无冲突 |
| **`TIM7`** | **未启用** | Pitch 异步步进脉冲（`PSC=8399, ARR=49, ARPE=EN`） | 新增给云台 Pitch | ✅ 无冲突 |
| **`TIM8`** | **未启用** | Yaw 硬件 4 倍频编码器（PC6/PC7, Filter=4） | 新增给云台 Yaw | ✅ 无冲突 |
| `I2C1` | OLED（PB6/PB7, **100kHz**） | OLED（PB6/PB7, **400kHz**） | 共用（建议提速+分页） | ⚠️ 速率与 UI 需整合 |
| `I2C2` | 维特 IMU（PB10/PB11, 400kHz, DWT 轮询） | 未使用 | 保留给底盘 IMU | ✅ 无冲突（需防 SysTick 阻塞嵌套） |
| `USART1` | HC-12 遥控（PA9/PA10, 9600bps, 字节中断） | 未使用 | 保留给底盘通信 | ✅ 无冲突（需合并 ErrorCallback） |
| **`USART3`** | **未启用** | MaixCAM 视觉（PC10/PC11, 115200, DMA+IDLE） | 新增给视觉 | ✅ 无冲突 |
| **`EXTI0 / EXTI1`** | **未启用** | Pitch 编码器 PB0/PB1 双边沿软件解码 | 新增给云台 Pitch | ✅ 无冲突 |
| `DWT->CYCCNT` | `imu.c` 用于 2ms I2C2 硬超时 | 未使用 | 保留给底盘 IMU | ✅ 无冲突 |

### 1.3 DMA 通道 / 流核对表

| DMA 控制器与流 | 主工程 `breathing.ioc` | 沙盒 `gimbal_bench.ioc` | 冲突判定 | 备注 |
|---|---|---|---|---|
| `DMA1_Stream1_CH4` | **主工程当前完全未启用 DMA**（无 `dma.c/.h`） | `USART3_RX`（Circular, Byte, `LOW` 优先级） | ✅ 无冲突 | 首次在主工程开启 DMA 时，务必确认 `MX_DMA_Init()` 排在 `MX_USART3_UART_Init()` 之前 |
| `DMA1_Stream6/7_CH1` | 空闲 | 未使用 | ✅ 空闲预留 | 若将来考虑 `I2C1_TX` DMA 可用（不作为首选，见 §2.1） |

### 1.4 中断向量、优先级与 HAL 弱回调冲突核对（★ 重大实证发现）

#### (A) HAL 弱回调符号全量比对（扫描全部 `.c` 实证）

| HAL 弱回调符号 | 主工程定义位置 | 沙盒定义位置 | 冲突判定 | 融合改造要求 |
|---|---|---|---|---|
| `HAL_UART_RxCpltCallback` | `comm_uart.c:203` (`USART1`) | 未定义 | ✅ 无冲突 | 保持不变 |
| **`HAL_UART_ErrorCallback`** | **`comm_uart.c:218` (`USART1`)** | **`vision.c:270` (`USART3`)** | 🔴 **硬冲突（L6200E）** | **必改**：将 `vision.c` 中实现改名为 `Vision_OnUartError(huart)`，在统一的 `HAL_UART_ErrorCallback` 中按 `USART1`/`USART3` 分别调用 |
| `HAL_UARTEx_RxEventCallback` | 未定义 | `vision.c:260` (`USART3`) | ✅ 无冲突 | 直接移植 |
| `HAL_TIM_PeriodElapsedCallback` | 未定义 | `gimbal.c:422` (`TIM6/TIM7`) | ✅ 无冲突 | 直接移植 |
| `HAL_GPIO_EXTI_Callback` | 未定义 | `gimbal.c:512` (`PIN_0/PIN_1`) | ✅ 无冲突 | 直接移植 |

#### (B) 中断向量与优先级现状核对（★ 发现主工程 `SysTick=15` 与 400μs IMU 轮询陷阱）

两工程均采用 `NVIC_PRIORITYGROUP_4`（4 位全抢占优先级 `0~15`，数值越小越高，无子优先级）。实查两工程当前实际中断优先级如下：

| 中断向量 | 主工程现状（实查） | 沙盒现状（实查） | 触发频率 | 单次 ISR 耗时（实证估算） | 说明 |
|---|---|---|---|---|---|
| `SysTick_IRQn` | **`15`**（`breathing.ioc:74`, `hal_conf.h:151`） | **`0`** | 1000 Hz（1ms） | 常规 `~30~50 μs`；**每 10ms 读 IMU 达 `~440 μs`，总线超时最坏 `2000 μs`！** | 主工程 `SysTick_Handler` 调 `Control_Update -> Chassis_Update -> IMU_Update10ms` |
| `TIM6_DAC_IRQn` | 未启用 | **`1`** | ≤1000 Hz（500步/s） | `~2~3 μs`（极短） | 步进脉冲节拍，怕被百微秒级以上阻塞 |
| `TIM7_IRQn` | 未启用 | **`1`** | ≤1000 Hz（500步/s） | `~2~3 μs`（极短） | 同上 |
| `EXTI0_IRQn / EXTI1_IRQn` | 未启用 | **`2`** | ≤625 Hz（500步/s） | `~1.5 μs`（极短） | Pitch 4 倍频软解码，若被阻塞 >1.6ms 会丢边沿 |
| `USART3_IRQn / DMA1_Stream1` | 未启用 | **`3`** | 30 Hz（IDLE） | `~3 μs`（仅置标志） | 视觉 30fps 帧就绪 |
| `USART1_IRQn` | **`5`**（`usart.c:84`） | 未启用 | ≤960 Hz（9600bps） | `~5~15 μs`（进环+解析） | HC-12 底盘遥控通信 |

> **★ 关键优先级冲突剖析**：
> 派单原定阶梯 `SysTick(0) > TIM6/7(1) > EXTI0/1(2) > USART3(3)` 在沙盒中完全成立，是因为沙盒的 `SysTick_Handler` 只有 1 句 `HAL_IncTick()`（耗时 `<0.3 μs`）。
> **但主工程 `breathing` 的 `SysTick_Handler` 内嵌了每 10ms 执行一次的 `IMU_Update10ms()`（DWT 同步轮询 `I2C2` 读 14 字节，正常 `~400 μs`，最坏超时 `2000 μs`）**！若融合时直接设 `SysTick = 0` 高于 `TIM6/7 = 1` 与 `EXTI0/1 = 2`，每 10ms 就会出现一次 400μs 抢占，将 500步/秒（半周期 1000μs）的脉冲节拍拉长 40%，并在 IMU 偶发 2ms 超时时造成步进失步与 Pitch 编码器漏计数！
>
> **两种可选裁决方案（交由 Codex 正式规划 + 人类拍板）**：
> - **方案 P1（★ 强烈推荐，零改底盘 IMU 架构）**：
>   `TIM6/TIM7 = 1` > `EXTI0/EXTI1 = 2` > `SysTick = 3` > `USART3 / DMA1_Stream1 = 4` > `USART1 = 5`
>   - 安全性校验：已实查 `TIM6/7`、`EXTI0/1`、`USART3`、`USART1` 全部 ISR 源码，**没有任何一个 ISR 调用 `HAL_Delay()` 或等待 `HAL_GetTick()` 递增**（仅单次读取 `uwTick` 记时间戳），因此 `SysTick` 优先级低于 `TIM6/7` 和 `EXTI0/1` **绝无 HAL 死锁风险**！
>   - 实时性收益：`TIM6/7`（`<3μs`）和 `EXTI0/1`（`<1.5μs`）完全免疫 `SysTick` 内 400μs~2ms 的 IMU 阻塞，脉冲零抖动、编码器零漏计数；反过来，即使双轴满载同时打断 `SysTick`，对 1ms PID 周期造成的最大抖动仅 `~6 μs`（`<0.6%`），对底盘速度环完全无感！
> - **方案 P2（坚持 `SysTick=0 > TIM6/7=1 > EXTI=2 > USART3=3 > USART1=5`）**：
>   - **强制前提**：必须先将 `IMU_Update10ms()` 从 `SysTick_Handler` 移出（迁至主循环 10ms 分频或改为 I2C2 DMA 异步读取），确保 `SysTick` 单次耗时严格 `< 50 μs` 后方可启用。

### 1.5 时钟树、波特率与定时器时基核对表

| 时钟节点 | 主工程 `breathing.ioc` | 沙盒 `gimbal_bench.ioc` | 一致性 | 影响说明 |
|---|---|---|---|---|
| PLL 时钟源 | `HSI = 16 MHz`（`PH0/PH1` 虽勾 HSE 但 `PLLSource=HSI`） | `HSI = 16 MHz`（同左） | ✅ 100% 一致 | — |
| PLL 参数 | `PLLM=8, PLLN=168, PLLP=/2, PLLQ=4` | `PLLM=8, PLLN=168, PLLP=/2, PLLQ=4` | ✅ 100% 一致 | — |
| `SYSCLK / HCLK` | `168 MHz` | `168 MHz` | ✅ 100% 一致 | — |
| `APB1 (PCLK1)` | `42 MHz` (`DIV4`) | `42 MHz` (`DIV4`) | ✅ 100% 一致 | `USART3` 挂载 APB1：`42M / (16 × 115200) = 22.786`，理论误差仅 `0.06%`，HSI 温漂容差 ±1% |
| **`APB1 Timers`** | **`84 MHz`** | **`84 MHz`** | ✅ 100% 一致 | **`TIM6/TIM7` `PSC=8399` → `10 kHz (0.1ms/tick)` 及全部 `ARR` 参数原封不动直接复用** |
| `APB2 / APB2 Timers` | `84 MHz / 168 MHz` | `84 MHz / 168 MHz` | ✅ 100% 一致 | `TIM1` (20kHz PWM) 与 `TIM8` (编码器) 时基一致 |

> **★ 若主工程后续改切 HSE 外部晶振**：
> 需先实测底盘核心板实际焊接晶振频率（8MHz 或 25MHz）调整 `PLLM` 保持 168MHz；切 HSE 后 `USART3 @115200` 与 `USART1 @9600` 的时钟精度可由 ±1% 提升至 ±0.005%。**但即便切 HSE，仍必须完整保留 `vision.c` 的全部 4 条硬件加固**（PC11 内部上拉防接触毛刺 + `USART_CR3_ONEBIT` 抗边沿抖动 + 成对清零 `CR3.EIE` 与 `CR1.PEIE` 防止底盘 4 路直流电机/步进电机 EMI 触发 `HAL_UART_IRQHandler` 提前 return 导致 IDLE 死锁）。

### 1.6 Keil 工程、宏命名与栈空间核对

| 核对项 | 主工程 `breathing` | 沙盒 `gimbal_bench` | 核对结果与建议 |
|---|---|---|---|
| 编译器与 C 标准 | ARMCC `V5.06 update 7 (build 960)`, `uC99 = 1` | ARMCC `V5.06 update 7 (build 960)`, `uC99 = 1` | ✅ 完全一致 |
| HAL 固件包版本 | `STM32Cube FW_F4 V1.28.3` | `STM32Cube FW_F4 V1.28.3` | ✅ 完全一致 |
| 全局宏 / 标识符冲突 | 已扫描 `Core/Inc/*.h` | `STEP1/2`、`DIR1/2`、`EN1/2`、`YAW_*`、`PITCH_*`、`VISION_*`、`FOLLOW_*` | ✅ 零重名冲突（主工程用 `M1~M4`、`CHASSIS_*`、`COMM_*`、`IMU_*`） |
| `StackSize / HeapSize` | `0x400` (1 KB) / `0x200` | `0x400` (1 KB) / `0x200` | ⚠️ **建议扩栈**：融合后 3~4 层中断嵌套 + FPU Lazy Stacking + `sprintf` + `comm_uart` 帧缓冲，建议融合时在 CubeMX 将 `StackSize` 增至 **`0x800`（2 KB）** |
| 手动 `.c` 文件管理 | 现有 **11 个**（`oled/motor/encoder/pid/control/chassis/imu/comm_*`） | 新增 **3 个**（`gimbal/vision/follow`） | 融合后共 **14 个手动 `.c`**，每次 CubeMX 生成后须全数核对 Add |
| 临界区 `PRIMASK` 规范 | `comm_uart.c`/`chassis.c` 均先保存 `__get_PRIMASK()` 再恢复 | `gimbal.c:274` 裸用 `__disable_irq()/__enable_irq()` | 建议融合时顺手统一为 `PRIMASK` 保存/恢复写法，更安全 |

---

## 2. W2 — 融合最大风险专项评估

### 2.1 ★ 头号风险：主工程 OLED 刷新 ~90ms vs 30fps 视觉 & TIM6/7 流式续帧

#### (1) 根因实锤与定量冲击分析
经逐行比对，**两工程的 `Core/Src/oled.c` 为完全相同的 525 行 SSD1306 驱动**（`OLED_Refresh()` 连续阻塞发送 8 页 × 128B 数据 + 24B 命令 ≈ 1048B）。耗时相差近 4 倍的直接原因在于：
- 沙盒 `gimbal_bench`：`hi2c1.Init.ClockSpeed = 400000`（400 kHz）→ 全屏刷新 **`~23.6 ms`**；
- 主工程 `breathing`：`hi2c1.Init.ClockSpeed = 100000`（100 kHz）→ 全屏刷新 **`~94 ms`（即惯性导航阶段实测的 ~90ms）**。

若按主工程现状 `90 ms` 直接融合，定量冲击如下：
1. **必然抽干 TIM6/TIM7 流式续帧缓冲**：视觉跟随下 `follow.c` 每 33.3ms 下发最多 `2.5°`（~22 步），在 `ARR_FOLLOW = 11`（417 步/秒）下，整份 22 步缓冲的完整寿命仅为 **`~52~61 ms`**（含末尾 5 步减速）。**`90 ms > 61 ms`**，无论何时刷屏都会在刷屏中途把脉冲缓冲抽干，导致云台每刷一次屏就硬性停车重起一次，G03B 刚消掉的“一卡一卡”会彻底复发！
2. **必然拖垮 30fps 视觉帧响应**：`90 ms` 横跨近 **3 个 33.3ms 视觉周期**。虽然 `DMA1_Stream1`（256B 环形缓冲）不会丢底层字节，但主循环卡死 90ms 无法执行 `Vision_Update()` 与 `Follow_Update()`，视觉跟随端到端控制延迟会周期性叠加 **`+90 ms` 尖峰**。
3. **帧同步错峰失效**：沙盒 G03B 能把 23.6ms 刷屏精准塞进 33.3ms 帧间空窗是因为 `23.6 < 33.3`；但 `90 ms >> 33.3 ms`，空窗装不下。

#### (2) 候选方案对比（仅建议，本单不改代码）

| 候选方案 | 单次主循环阻塞耗时 | 改动范围 | 优点 | 缺点 / 风险 | 推荐度 |
|---|---|---|---|---|---|
| **方案 A：主工程 `I2C1` 提速至 `400 kHz`（Fast Mode）+ 保留 G03B 帧同步错峰刷屏** | **`~23.6 ms`**（< 33.3ms 帧间隔） | 仅 CubeMX 改 `I2C1` 为 Fast Mode（零改 `oled.c`） | 与沙盒及主工程 `I2C2`（已 400kHz 稳跑）完全一致；直接复用 G03B 已验证的帧同步错峰逻辑 | 需实测主工程底盘 OLED 排线在 400kHz 下无 NACK（通常 SSD1306 原生支持 400kHz） | ★★★★☆ |
| **方案 B：增量按页分片刷新（`OLED_RefreshPage(page)`，每轮或每帧空窗只刷 1 页 128B）** | 100kHz 下 **`~11.8 ms`**；配 400kHz 仅 **`~3.0 ms`** | `oled.h/.c` 仅追加 1 个 10 行新函数（保留原 `OLED_Refresh` 兼容） | **彻底解除 90ms 魔咒**；即使硬件受限退回 100kHz，11.8ms 也远小于 33.3ms 帧间隔与 52ms 脉冲缓冲；8 帧（~266ms）完成全屏，肉眼流畅 | 画面自上而下分 8 拍更新（266ms 整屏，纯文字数值无撕裂感） | ★★★★★ |
| **方案 C：`I2C1_TX` 改用 DMA（`DMA1_Stream6/7_CH1`）异步刷新** | `< 0.2 ms` | 动 `.ioc` 配 DMA+I2C 中断 + 重写 `oled.c` 为状态机 | CPU 阻塞最低 | 改造复杂度高，需维护 `HAL_I2C_MemTxCpltCallback` 状态机与页命令/数据交替发送，调试与回归风险大 | ★★☆☆☆ |
| **方案 D：不改 100kHz / 不分页，仅靠降频 + `Gimbal_IsSafeForBlockingIO()` 门控** | 仍为 **`~90 ms`** | 仅改 `main.c` | 几乎不改驱动 | 连续追踪期间 `IsSafeForBlockingIO()` 长期返回 0，屏幕冻结；一旦触发兜底刷屏仍会卡顿 90ms，治标不治本 | ★☆☆☆☆ |

> **★ 强烈推荐组合方案**：**「方案 A（`I2C1` 提至 400kHz）+ 方案 B（追加 `OLED_RefreshPage()` 分页刷新，单次阻塞 ~3ms）+ 保留 G03B `Gimbal_IsSafeForBlockingIO()` 与帧同步调度」**。
> - 400kHz 下单页仅 **~3ms**，哪怕底盘+云台+视觉全开也完全零阻塞、零抽干缓冲、零视觉延迟惩罚；
> - 即使底盘实际走线因电容偏大需退回 100kHz，单页 **11.8ms** 依然稳稳落在 33.3ms 视觉帧间空窗与 52ms 脉冲缓冲内，进退自如！
> - **共享 UI 补充**：主工程 OLED 现有 4 行底盘 RPM/PWM，沙盒有 5 行云台/视觉状态，融合时须统一规划显示布局（建议采用 `oledPageMode` 切页或紧凑双区同屏：上 2 行底盘状态 + 下 3 行视觉/云台状态）。

### 2.2 底盘 1ms PID + `TIM1` 与 `TIM6/TIM7` 并存的 CPU 负载与中断嵌套评估

| 任务 / 中断源 | 机制 | 最高频率 | 单次耗时 | 平均 CPU 占比 | 关键风险点 |
|---|---|---|---|---|---|
| `TIM1` 底盘 4 路 PWM | 纯硬件定时器输出 | 20 kHz | 0 μs（无中断） | **0.00%** | 零 CPU 负担，但 20kHz H 桥开关会产生较强电源/空间 EMI |
| `TIM2~5` 底盘编码器 + `TIM8` Yaw 编码器 | 纯硬件正交计数 | — | 0 μs（无中断） | **0.00%** | 零 CPU 负担 |
| `TIM6` + `TIM7` 双轴步进脉冲 | 更新中断翻转 GPIO + 5 步梯形 ARR | 合计 2000 Hz（@500步/s）；峰值 2856 Hz（@714步/s） | `~2~3 μs` | **0.60% ~ 0.86%** | 极怕被高优先级长耗时中断（如 IMU 轮询）阻塞 |
| `EXTI0` + `EXTI1` Pitch 软解码 | 双边沿查表法 | 625 Hz（@500步/s）；峰值 893 Hz | `~1.5 μs` | **0.09% ~ 0.13%** | 边沿间隔 ≥1.1ms，须确保任何高优先级中断持续时间 `< 500 μs` |
| `USART3` IDLE + `DMA1_Stream1` | 帧尾 IDLE 仅置标志 | 30 Hz | `~3 μs` | **0.01%** | 必须保留四条硬件加固防 EMI 触发中断死锁 |
| `USART1` HC-12 通信 | 9600bps 单字节中断 | ≤960 Hz | `~5~15 μs` | **0.48% ~ 1.44%** | 优先级 5 最低，不抢实时脉冲与控制环 |
| `SysTick` 1ms 底盘闭环 | 4 路 PID + 差速里程计 + 10ms IMU + 通信会话 | 1000 Hz（IMU 100 Hz） | 无 IMU `~40 μs`；**含 IMU `~440 μs`（超时最坏 `2000 μs`）** | **~8.0%** | **唯一长耗时中断源**！见 §1.4(B) 方案 P1/P2 必须处理 |
| **中断层总计** | — | — | — | **~9.2% ~ 10.5%** | **平均 CPU 余量接近 90%**，主循环充裕；瓶颈不在平均算力，而在单次阻塞尖峰 |

### 2.3 整机 12V 供电功耗与 EMI 风险评估（须人类实测确认）
- **供电叠加**：合并后全车负载同时包含「4 台底盘有刷直流电机（启停/堵转峰值电流大）+ D36A 两路步进电机（`EN1/EN2` 常高，即使静止也持续消耗两轴保持电流）+ MaixCAM Pro（Linux + NPU 峰值电流约 0.5~1A，独立供电共地）+ F407 / IMU / HC-12 / OLED」。
- **已知空白项**（见沙盒 `实测记录.md` §1/§2）：电源额定电流尚未填、D36A 拨码 `CUR1/2/3` 全 OFF 对应相电流档位尚未查/测。
- **EMI 升级风险**：底盘 4 路 20kHz PWM 有刷电机启停时的地线反弹与空间辐射远高于沙盒静止台架，容易干扰 `USART3`（115200bps）与 `PB0/PB1`（EXTI0/1）。除软件保留四条视觉加固与 4 倍频抗毛刺查表外，**物理上必须做到星型/粗线共地、串口短整线双绞远离电机动力线**，并由人类实测底盘急启急停时 12V 母线压降及 `vision` 错帧/TIMEOUT 表现。

---

## 3. W3 — 待移植清单、10 条必留机制、硬件整改与融合顺序

### 3.1 待移植文件清单

| 沙盒文件 | 职责 | 外部依赖 | 是否需改 `breathing.ioc` | 融合时必做适配点 |
|---|---|---|---|---|
| `Core/Inc/gimbal.h`<br>`Core/Src/gimbal.c` | 双轴闭环（TIM8 + EXTI0/1）、TIM6/7 异步脉冲、5 步梯形变速、同向流式续帧、`Gimbal_IsSafeForBlockingIO()` | `main.h`（需 `STEP1/DIR1/EN1/STEP2/DIR2/EN2` 宏）、`tim.h`（需 `htim6/7/8`） | **是**（加 6 GPIO、TIM6、TIM7、TIM8、PB0/PB1 EXTI0/1 及 NVIC） | ① 保留 `(int16_t)(uint16_t)` 强转；② 建议将 `ExtendInFlight` 的 `__disable_irq` 升级为 `PRIMASK` 保护；③ 确认 `HAL_TIM_PeriodElapsedCallback` 与 `HAL_GPIO_EXTI_Callback` 归属唯一 |
| `Core/Inc/vision.h`<br>`Core/Src/vision.c` | USART3 DMA+IDLE 接收、256B 环形滑窗解析 12B 帧、500ms TIMEOUT、FPS 统计、四条硬件加固 | `main.h`、`usart.h`（需 `huart3` 与 `hdma_usart3_rx`） | **是**（加 `USART3` PC10/11 @115200 + `DMA1_Stream1_CH4` Circular + NVIC） | **★ 必改冲突**：将 `HAL_UART_ErrorCallback` 改为 `Vision_OnUartError(huart)`，交由主工程统一 `HAL_UART_ErrorCallback` 按 `USART1`/`USART3` 分发；四条加固一字不动 |
| `Core/Inc/follow.h`<br>`Core/Src/follow.c` | 竖屏 90° 偏差映射、±10px 死区、增量比例限幅限速、`NO_TGT`/`TIMEOUT` 锁停当前位、`LOST` 保护 | `gimbal.h`、`vision.h` | **否** | 直接移植；如装车后 MaixCAM 安装姿态改变再按实测调 `FOLLOW_MOUNT_VERTICAL` 与符号 |
| `Core/Src/main.c`（片段融入） | `Gimbal_Init` / `TIM8 Start` / `ZeroInit` / `Vision_Init` / `Follow_Init` 初始化；主循环 `Vision/Follow/Yaw/Pitch_Update` 非阻塞轮询与帧同步错峰刷 OLED | `gimbal.h`、`vision.h`、`follow.h`、`oled.h` | **是**（CubeMX 自动追加 `MX_DMA/TIM6/7/8/USART3_Init`） | ① 核对 `MX_DMA_Init()` 在 `MX_USART3_UART_Init()` 前；② 接入 §2.1 推荐的 OLED 分页/提速错峰调度与共享 UI；③ 主循环严禁恢复 `Gimbal_Step(800)` |
| `maixcam_blob_uart.py` | MaixCAM Pro 320×240 红块识别 + 滤波抗跳变 + 12B 二进制帧 `/dev/ttyS0` @115200 输出 | 运行在 MaixCAM Pro 侧（与 STM32 固件解耦） | **否** | 保持 12B 帧格式不变，严禁加回 `stty`；换场地光照后只微调 LAB 阈值 |

### 3.2 必须随融合带走的 10 条关键机制逐项确认

| 序号 | 必须保留的关键机制 | 当前代码落位（沙盒已实证） | 融合保护要求 |
|---|---|---|---|
| 1 | **D36A 物理通道对应**：Yaw = 第 2 路（`ST2/DIR2/EN2`），Pitch = 第 1 路（`ST1/DIR1/EN1`） | `PA2/3/4`→第2路，`PC0/1/2`→第1路；`gimbal.h` 宏名沿用 `STEP1/2` | 接线与 CubeMX User Label 严禁互换 |
| 2 | **Pitch 编码器 `PB0/PB1` EXTI0/1 双边沿软件 4 倍频，VCC = 3.3V** | `gimbal.c:512` 查表法（已方向校正取反）；`gimbal_bench.ioc:98-107` | CubeMX 必选 Rising/Falling + Pull-up；硬件严禁接 5V（TTa 上限 3.6V） |
| 3 | **Yaw 编码器 `PC6/PC7` TIM8 硬件编码器 + 16 位有符号强转** | `gimbal.c:77`: `(int16_t)(uint16_t)__HAL_TIM_GET_COUNTER(&htim8)` | 严禁改回无符号强转（否则过零跳 65535） |
| 4 | **视觉四条硬件加固**：PC11 内部上拉 + `USART_CR3_ONEBIT` + 成对清 `CR3.EIE` 与 `CR1.PEIE` | `vision.c:26,29,49-50` | 逐行原样保留，即便主工程切 HSE 也不删 |
| 5 | **串口短整线 + 双绞远离 12V 电机线** | 物理布线规范（G05 实测验证） | 装车布线强制验收项（远离 4 路底盘电机线与 D36A 12V 线） |
| 6 | **同向在线流式续帧 + 帧同步错峰刷 OLED** | `gimbal.c:248` (`ExtendInFlight`) + `main.c:268-305` | 必留，并在主工程配合 I2C1 400kHz / 分页刷新防抽干缓冲 |
| 7 | **`Gimbal_IsSafeForBlockingIO()` 长阻塞 I/O 门控** | `gimbal.h:100`、`gimbal.c:967-990` | 距批尾 >30ms 或两轴静止才放行主循环阻塞 I/O |
| 8 | **MaixCAM 竖屏 90° 安装映射** | `follow.h:17-19` (`FOLLOW_MOUNT_VERTICAL=1`, `YAW_SIGN=-1`, `PITCH_SIGN=+1`) | 若装车沿用竖屏支架则原样保留；若改横屏须改宏并重做四向标定 |
| 9 | **双轴安全参数零回归**：Yaw ±90°/1600 步、Pitch ±100°/1800 步、20 cnt 到位、100 cnt `LOST` 锁死、`EN1/EN2` 常高、`NO_TGT`/`TIMEOUT` 锁停当前位 | `gimbal.h:17-50`、`gimbal.c`、`follow.c:31-45` | 全部硬安全常量与急停逻辑原封不动带入主工程 |
| 10 | **视觉 12B 定长二进制帧协议与 >500ms `TIMEOUT`** | `vision.h` / `vision.c` / `maixcam_blob_uart.py` (`AA 55 0C 01 cx cy area XOR 0D`) | 两侧帧格式锁死不动 |

### 3.3 ★ 硬件整改清单（融合上电前必须完成）

| 序号 | 整改项 | 风险/背景 | 具体整改动作 | 验收标准 | 责任人 |
|---|---|---|---|---|---|
| **H1** | **Pitch 编码器线束加长与防拉脱固定** | G03B 实车抬头至大角度时杜邦线曾被拉松，触发 `PS:LOST` | 更换余量充足的 4 芯加长线（A/B/VCC/GND），在 Pitch 支架活动转轴处留出 ±115° 柔性弯折弧度，两端扎带/热缩管固定 | 手动将 Pitch 推至上下机械限位（-114.8°~+113.9°）时线束零拉扯、插头无松动 | 人类 |
| **H2** | **Pitch 编码器 3.3V 供电防呆确认** | `PB0/PB1` 为 TTa 非 5V 容忍脚（上限 3.6V），接 5V 会烧板 | 接主工程核心板前用万用表实测 Pitch 编码器 VCC 端确为 **3.3V**（与 Yaw 编码器 5V 物理区分标记，防插混） | 上电前断电通断核对 + 上电空载万用表测得 3.3V ±0.1V | 人类 |
| **H3** | **视觉串口抗 EMI 布线** | 融合后底盘多了 4 台 20kHz PWM 有刷电机，EMI 更强 | MaixCAM `IO13/IO12/GND` 至主工程 `PC11/PC10/GND` 采用短整线 + TX/RX 与 GND 双绞（或屏蔽线），物理远离底盘电机线与 D36A 12V 动力线 | 线路无长杜邦线串联飞线、与动力线间距合理、3.3V 直连无 5V 灌入 | 人类 |
| **H4** | **MaixCAM 独立供电共地与竖屏装机** | MaixCAM 峰值电流大，禁止从 STM32 取电 | 保持独立 5V 电源供电 + 与 F407 稳定共地；确认竖屏 90° 支架锁紧且线束在 Yaw ±90° / Pitch ±100° 全行程不缠绕 | 上电稳定输出 30fps，全行程转动不扯线 | 人类 |
| **H5** | **整机 12V 供电余量与 D36A 电流档位摸底** | `实测记录.md` §1/§2 中电源额定电流与 `CUR1/2/3` 电流档位仍空白 | 查明 D36A `CUR1/2/3` 全 OFF 对应电流档位；整机同时使能云台（EN1/EN2 高）+ 底盘四轮启停时实测 12V 电压压降与总电流 | 满载运行 F407 不复位、MaixCAM 不掉电、D36A 电机不过热不丢步 | 人类 |
| **H6** | **全车星型/可靠共地核对** | 涉及 12V 电池、底盘驱动、D36A、F407、MaixCAM 多路电源 | 确认主电源 GND、底盘驱动 GND、D36A GND、F407 GND、MaixCAM GND 全部可靠共地且接触电阻小 | 万用表通断档确认各模块 GND 间阻值 <0.5Ω | 人类 |

### 3.4 融合顺序建议与分步验收门禁（不求一步到位，按“先稳底盘、再叠功能”分 4 步）

| 阶段 | 实施内容 | 关键验收点（每步不通过不进下一步） |
|---|---|---|
| **Step 0：前置冻结与基线备份** | ① 人类完成 H1~H6 硬件整改；② 备份当前可工作的 `breathing` 工程整包（git commit 或压缩归档）；③ 确认 Codex 规划拍板 B1/B2/B3（回调拆分、OLED 方案、优先级 P1/P2、StackSize=0x800） | 主工程基线备份完成、硬件整改验收表全勾、CubeMX 变更单定稿 |
| **Step 1：底盘 + 云台双轴融合（不接视觉）** | ① 人类按规划在 `breathing.ioc` 增量加 6 GPIO + TIM6/7/8 + EXTI0/1 + `I2C1=400kHz` + `StackSize=0x800`，生成后重新 Add 全部手动 `.c`（11+1=12 个）；② 拷入 `gimbal.h/.c`，接入 OLED 分页刷新（先停在定角测试态） | ① 0 Error 0 Warning；② **底盘回归**：1ms PID 四轮闭环、里程计、IMU 航向、HC-12 遥控与 400ms 断链停车零回归；③ **云台验证**：上电双轴静止 Pitch 不下坠；Yaw ±45° / Pitch ±30° 精度 ≤0.5°、双轴并行丝滑无卡顿、越界 +200° 钳位 +100° |
| **Step 2：接入 MaixCAM 视觉链路（云台先保持静止）** | ① 人类在 `breathing.ioc` 加 `USART3`(PC10/11 @115200) + `DMA1_Stream1_CH4` Circular + NVIC，核对 `MX_DMA_Init()` 顺序，重新 Add 手动 `.c`（13 个）；② 拷入 `vision.h/.c` 并完成 `HAL_UART_ErrorCallback` 统一分发（B1）；③ 保留四条硬件加固 | ① 0 Error 0 Warning；② OLED 正常显示 `CX/CY/FPS≈30`、`NO_TGT` 与 >500ms `TIMEOUT`；③ **底盘电机转动（强 EMI 工况）下**：USART3 保持 ~30fps、不出现死锁或高频 TIMEOUT、HC-12(USART1) 通信无丢包回归 |
| **Step 3：接入双轴视觉跟随 + 全车满载联合回归** | ① 拷入 `follow.h/.c`（14 个手动 `.c`），开启主循环 `Follow_Update()` 与帧同步错峰刷 OLED；② 配置联调模式（静态跟随 + 底盘遥控运动中云台跟随） | ① 双轴视觉跟随丝滑无 10Hz 顿挫、30fps 稳定；② `NO_TGT` / `TIMEOUT` / `GIMBAL_LOST` 安全保护全部生效、Pitch 不顶挡块；③ **全车联调**：底盘移动/原地转向时云台追踪与底盘 1ms PID、HC-12 急停互不干扰、电源不跌落复位 |

### 3.5 权责分工界定（人类批准 vs Codex 规划 vs WorkBuddy/反重力执行）

| 决策 / 工作项 | 责任角色 | 说明 |
|---|---|---|
| 是否批准启动阶段 4 正式融合（放开“主工程零改动”铁律） | **人类（用户）拍板** | 未获人类明确批准前，任何 AI 不得触碰 `breathing` |
| 硬件整改 H1~H6、12V 整机功耗实测、CubeMX `.ioc` 点选、编译下载与实车签收 | **人类（用户）亲手执行** | 含确认 `PB0/PB1=3.3V`、更换 Pitch 加长线与扎带 |
| 阶段 4 阶段末总览、主工程正式融合架构规划与版本里程碑文档（含拍板 B2 OLED 策略、B3 中断优先级 P1/P2、共享 OLED UI 及是否同步引入 HC-12 云台模式命令） | **Codex 接 MiMo** | 正式规划文档归 Codex；本清单作为其核心输入依据 |
| 依据 Codex 正式规划拆分融合派单（如 F02/F03/F04）、维护文件锁/同步板与验收收口 | **WorkBuddy** | 按 Step 1→Step 2→Step 3 拆单与归档 |
| 按派单带用户逐项落地融合代码、排查现象与整理实测记录 | **反重力（Argon）** | 严格在每张融合派单允许的文件边界内执行 |

---

## 4. 审计核对结论

1. **资源零冲突确认**：主工程 `breathing.ioc` 与沙盒 `gimbal_bench.ioc` 在 **12 个新增 GPIO 引脚、TIM6/7/8、EXTI0/1、USART3、DMA1_Stream1_CH4 及 168MHz/APB1=42MHz/TIM=84MHz 时钟树**上 **100% 零硬件冲突**。
2. **源码级隐藏风险已提前扫清**：提前暴露了 `HAL_UART_ErrorCallback` 链接重定义（B1）、主工程 `I2C1=100kHz` 导致 OLED 90ms 抽干流式缓冲（B2）、主工程 `SysTick=15` 且每 10ms 同步轮询 IMU 400μs~2ms 与 `SysTick=0` 设想冲突（B3）以及 `StackSize=0x400` 偏小四项深层问题，避免了“盲目合并后连环踩坑”。
3. **当前状态**：本单为纯只读/文档单，**主工程 `breathing` 与沙盒所有源码/`.ioc` 均零改动**；完成人类硬件整改（H1~H6）并经 Codex 出正式融合规划、人类拍板放行后，即可按 Step 0→Step 3 稳妥启动正式融合。
