# 派单 F01 — 主工程融合前清点与冲突核对（只读/文档单）

> 致 反重力：**本单零代码改动、零主工程改动，只清点、核对、出清单与整改建议。**
> 派单人：WorkBuddy ｜ 时间：2026-12-24 10:30 ｜ 依据：沙盒阶段 4 全部闭环，转入融合准备
> 前置：**G01~G05 + G03B ✅ 全部实车验收通过**；正式融合须人类批准 + Codex 阶段末总览（正式文档归 Codex 接 MiMo）

---

## 0. 本单性质与分工

```text
你（反重力）执行：
  1. 逐项核对沙盒与主工程 breathing.ioc 的引脚/外设/中断/时钟资源总账
  2. 整理待移植文件清单、必须保留的关键加固与优化清单
  3. 识别融合风险（尤其主工程 OLED 90ms 刷新 vs 30fps 视觉 / 脉冲流式续帧）
  4. 出硬件整改清单与《融合前核对清单》md（只写沙盒 AI_COLLAB\）
用户执行：
  1. 确认清单、安排硬件整改（Pitch 编码器加长线+扎带等）
  2. 拍板是否启动正式融合
★ 本单严禁改主工程 breathing 任何文件，严禁改沙盒源码，严禁改 .ioc
```

## 1. 沙盒交付现状（G01~G05 + G03B 全通过）

```text
待移植代码（沙盒 Core\ 下）：
  gimbal.h/.c   ← 双轴闭环 + TIM6/7 异步脉冲引擎 + 同向在线流式续帧 + 梯形变速
  vision.h/.c   ← USART3 DMA/IDLE + 12B 帧解析 + 四条硬件加固
  follow.h/.c   ← 竖屏 90° 映射 + 视觉跟随状态机
  main.c 中的初始化/调度/帧同步错峰刷 OLED 逻辑（需融入主工程调度）
  maixcam_blob_uart.py ← MaixCAM 端脚本

★ 必须随融合带走的关键经验/机制：
  1. Yaw=D36A 第 2 路(ST2/DIR2/EN2)，Pitch=第 1 路(ST1/DIR1/EN1)
  2. Pitch 编码器 PB0/PB1 → EXTI0/1 双边沿软件正交解码，★ VCC=3.3V（TTa 非 5V 容忍）
  3. Yaw 编码器 PC6/PC7 → TIM8 硬件编码器，16 位有符号强转 (int16_t)(uint16_t)
  4. 视觉四条加固：PC11 内部上拉 + USART_CR3_ONEBIT + 清 CR3.EIE + 清 CR1.PEIE
  5. 串口短整线 + 双绞远离 12V 电机线
  6. 同向在线流式续帧（消 10Hz 启停顿挫）+ 帧同步错峰刷 OLED
  7. Gimbal_IsSafeForBlockingIO() 机制：距批尾 >30ms 或两轴静止才允许长阻塞 I/O
  8. MaixCAM 竖屏 90° 安装映射（FOLLOW_MOUNT_VERTICAL=1，YAW_SIGN=-1 / PITCH_SIGN=+1）
  9. 安全参数：Yaw ±90°/1600 步，Pitch ±100°/1800 步，20 cnt 到位，100 cnt LOST 锁死，
     EN 常高防 Pitch 下坠，NO_TGT/TIMEOUT 锁停当前位
 10. 视觉 12B 帧格式：AA55 0C 01 cx cy area XOR 0D；>500ms TIMEOUT
```

## 2. 资源总账核对（V2 §10 / VISION_MAIXCAM_INTERFACE §8）

```text
底盘（主工程已占）：
  TIM1(PWM) + TIM2~5(编码器) + I2C1(OLED) + I2C2(IMU) + USART1(HC-12@9600)
  PA0/PA1=TIM5(M3_1/M3_2 Locked)、PA5/PB3=TIM2(M4)
云台（沙盒新增，按 V2 核对主工程空闲）：
  TIM6(Yaw 脉冲) + TIM7(Pitch 脉冲) + TIM8(Yaw 编码器) + EXTI0/1(Pitch 编码器)
  6 GPIO：PA2/PA3/PA4(Yaw) + PC0/PC1/PC2(Pitch)
视觉（沙盒新增）：
  USART3 PC10(TX)/PC11(RX) @115200 + DMA1_Stream1_CH4 + IDLE
中断优先级（沙盒已实证，须核对与主工程 1ms PID 共存）：
  SysTick=0（主工程 1ms PID）> TIM6/7=1 > EXTI0/1=2 > USART3 IDLE/DMA1_Stream1=3
```

## 3. 具体工作项

### W1 — 逐项核对冲突（必做）

```text
打开 breathing.ioc 与 gimbal_bench.ioc，逐项核对并给出表格：
1. 全部引脚（PA2/3/4、PC0/1/2、PC6/7、PC10/11、PB0/1）与主工程是否冲突
2. 全部外设（TIM6/7/8、EXTI0/1、USART3、DMA1_Stream1）与主工程是否冲突
3. DMA 通道/流是否已被主工程占用（主工程当前 DMA 未配置，须再次确认）
4. 中断向量与优先级：SysTick=0 跑 1ms PID 时，TIM6/7=1 是否会造成 PID 抖动或丢步
5. 时钟树：两工程均为 HSI→PLL 168MHz / APB1=42MHz / TIM clock=84MHz，
   核对 115200 波特率误差与 TIM6/7 10kHz 时基是否一致；
   标注"主工程若切 HSE 则波特率更准，但四条视觉加固仍须保留"
```

### W2 — ★ 融合最大风险专项评估（必做）

```text
主工程 OLED 经 I2C1 刷新一次耗时约 90ms（惯性导航阶段实测），
而沙盒 SSD1306 全屏刷新仅 ~23.6ms，且 G03B 靠「帧同步错峰刷屏」避开脉冲批尾。
评估并给出方案（只出建议，不改代码）：
1. 90ms OLED 刷新会抽干 TIM6/7 同向流式续帧缓冲、拖垮 30fps 视觉跟随，如何处理？
   - 选项 A：主工程 OLED 改分区局部刷新（只刷变化行）
   - 选项 B：提高 I2C1 速率 / 改用 DMA 传输
   - 选项 C：把 OLED 刷新降频或放低优先级调度，严格用 Gimbal_IsSafeForBlockingIO() 门控
2. 主工程 1ms PID + 底盘 PWM TIM1 与 TIM6/7(1) 并存时的 CPU 负载与中断嵌套风险
3. 云台 + 视觉加入后主工程整体功耗与 12V 供电余量（需人类实测确认）
```

### W3 — 待移植清单与硬件整改清单（必做）

```text
1. 待移植文件清单（文件名、职责、依赖项、是否需改 .ioc）
2. ★ 硬件整改清单（重要）：
   - Pitch 编码器 4 针杜邦线余量偏紧（G03B 实测曾拉松触发 PS:LOST）→ 换加长线 + 扎带固定
   - Pitch 编码器 PB0/PB1 必须 3.3V，严禁 5V
   - 视觉串口用短整线 + 双绞远离 12V 电机线
   - MaixCAM Pro 独立供电 + 共地；竖屏 90° 安装与线束余量
3. 融合顺序建议（先加云台双轴 → 再加法励视觉 → 最后跟随，每步验收点）
4. 标注哪些工作须由人类批准、哪些须 Codex 出正式规划
```

### W4 — 产出《融合前核对清单》（必做）

```text
写入沙盒 AI_COLLAB\FUSION_PRECHECK.md（只写这一个文档，不改其他文件）：
  - 资源总账核对表（引脚/外设/DMA/中断/时钟）
  - 必须保留的关键机制清单（上面 §1 的 10 条）
  - W2 风险与方案建议
  - W3 移植清单 + 硬件整改清单 + 融合顺序
  - 结论：是否具备启动正式融合的条件，阻塞项是什么
```

## 4. 允许修改（仅限）

```text
D:\stm32\stm32f4\gimbal_bench\gimbal_bench\AI_COLLAB\FUSION_PRECHECK.md  ← 新建，唯一产出
```

## 5. 禁止修改（硬边界）

```text
主工程 breathing\ 任何文件（含 .ioc、AI_COLLAB\、源码）
沙盒任何源码（Core\ 下全部）、gimbal_bench.ioc、maixcam_blob_uart.py
沙盒 AI_COLLAB\ 下已有文档（README/AI_SYNC/ACCEPTANCE/CHANGELOG/DISPATCHES）
```

## 6. 验收标准

1. 资源总账逐项核对完成，无冲突或明确列出冲突项。
2. 主工程 OLED 90ms 刷新风险有明确评估与候选方案。
3. 待移植清单、10 条必须保留机制、硬件整改清单齐全。
4. `FUSION_PRECHECK.md` 已产出，结论明确。
5. 零代码改动，主工程零触碰。

## 7. 回传要求

```text
1. 资源总账核对表（引脚/外设/DMA/中断/时钟，逐项标注冲突与否）
2. OLED 90ms 刷新风险评估与推荐方案
3. 待移植文件清单 + 必须保留的 10 条机制确认
4. 硬件整改清单（尤其 Pitch 编码器线束与 3.3V）
5. 融合顺序建议与阻塞项
6. FUSION_PRECHECK.md 路径
```

---

## 9. 可复制提示词（整段粘给反重力）

```
你是反重力。这是 RM 哨兵机器人云台专项【派单 F01：主工程融合前清点与冲突核对】。
若你是新对话，先读 D:\stm32\stm32f4\gimbal_bench\gimbal_bench\AI_COLLAB\README.md 和 AI_SYNC.md
建立上下文；项目全景：主工程 breathing（D:\stm32\stm32f4\breath\breathing）是四轮底盘，
阶段 1/2/3 已收官；本沙盒 gimbal_bench 是阶段 4，调通后要一次性融合进主工程。
我（用户）负责拍板与硬件整改，WorkBuddy 在另一对话派单收口。

★ 本单是【只读/文档单】：零代码改动、零主工程改动、零 .ioc 改动。
唯一产出：D:\stm32\stm32f4\gimbal_bench\gimbal_bench\AI_COLLAB\FUSION_PRECHECK.md

【前置：G01~G05 + G03B 全部实车验收通过，沙盒阶段 4 核心功能已闭环】
待移植文件：gimbal.h/.c、vision.h/.c、follow.h/.c、main.c 中的调度/帧同步刷 OLED 逻辑、
            maixcam_blob_uart.py。

★ 必须随融合带走的 10 条关键机制：
1. Yaw=D36A 第 2 路(ST2/DIR2/EN2)，Pitch=第 1 路(ST1/DIR1/EN1)
2. Pitch 编码器 PB0/PB1 → EXTI0/1 双边沿软件 4 倍频正交解码，★ VCC=3.3V（TTa 非 5V 容忍）
3. Yaw 编码器 PC6/PC7 → TIM8 硬件编码器，16 位有符号强转 (int16_t)(uint16_t)
4. 视觉四条加固：PC11 内部上拉 + USART_CR3_ONEBIT + 清 CR3.EIE + 清 CR1.PEIE
5. 串口短整线 + 双绞远离 12V 电机线
6. 同向在线流式续帧（消 10Hz 启停顿挫）+ 帧同步错峰刷 OLED
7. Gimbal_IsSafeForBlockingIO()：距批尾 >30ms 或两轴静止才允许长阻塞 I/O
8. MaixCAM 竖屏 90° 安装映射（FOLLOW_MOUNT_VERTICAL=1，YAW_SIGN=-1 / PITCH_SIGN=+1）
9. 安全参数：Yaw ±90°/1600 步，Pitch ±100°/1800 步，20 cnt 到位，100 cnt LOST 锁死，
   EN 常高防 Pitch 下坠，NO_TGT/TIMEOUT 锁停当前位
10. 视觉 12B 帧 AA55 0C 01 cx cy area XOR 0D；>500ms TIMEOUT

资源总账（V2 §10）：
  底盘：TIM1(PWM)+TIM2~5(编码器)+I2C1(OLED)+I2C2(IMU)+USART1(HC-12@9600)
  云台：TIM6(Yaw 脉冲)+TIM7(Pitch 脉冲)+TIM8(Yaw 编码器)+EXTI0/1(Pitch 编码器)+6 GPIO
        (PA2/3/4、PC0/1/2)
  视觉：USART3 PC10/PC11 @115200 + DMA1_Stream1_CH4 + IDLE
  优先级：SysTick=0(主工程 1ms PID) > TIM6/7=1 > EXTI0/1=2 > USART3 IDLE/DMA=3

【W1 逐项核对冲突】打开 breathing.ioc 与 gimbal_bench.ioc，逐项核对引脚、外设、
DMA 通道/流、中断向量与优先级、时钟树（两工程均 HSI→PLL 168MHz / APB1=42MHz / TIM=84MHz；
标注主工程若切 HSE 波特率更准但四条加固仍须留），出核对表。

【W2 ★ 最大风险专项评估】
主工程 OLED 经 I2C1 刷新一次约 90ms（惯性导航阶段实测），沙盒 SSD1306 仅 ~23.6ms，
G03B 靠帧同步错峰刷屏避开脉冲批尾。评估 90ms 刷新会否抽干 TIM6/7 流式续帧缓冲、
拖垮 30fps 视觉跟随，给出候选方案（分区局部刷新 / I2C DMA / 降频+IsSafeForBlockingIO 门控），
只出建议不改代码。另评估 1ms PID + TIM1 与 TIM6/7(1) 并存的中断嵌套与 CPU 负载。

【W3 清单】
待移植文件清单（职责/依赖/是否需动 .ioc）；
★ 硬件整改清单：Pitch 编码器杜邦线余量偏紧（G03B 曾拉松触发 PS:LOST）→ 换加长线+扎带；
  PB0/PB1 必须 3.3V；串口短整线双绞远离 12V 电机线；MaixCAM 独立供电共地+竖屏线束余量；
融合顺序建议（先双轴 → 再视觉 → 最后跟随，每步验收点）；
标注哪些须人类批准、哪些须 Codex 出正式规划。

【W4 产出】把以上内容整理成 FUSION_PRECHECK.md（路径见开头），结论写明
是否具备启动正式融合的条件、阻塞项是什么。

【边界】唯一允许写：沙盒 AI_COLLAB\FUSION_PRECHECK.md。
禁止改：主工程 breathing 任何文件、沙盒任何源码、任何 .ioc、沙盒 AI_COLLAB 已有文档。

【回传】资源总账核对表、OLED 90ms 风险评估与推荐方案、待移植清单与 10 条机制确认、
硬件整改清单、融合顺序与阻塞项、FUSION_PRECHECK.md 路径。
```

---

**下一位提示**：本单完成后，正式融合须由人类拍板启动，并由 Codex 接 MiMo 做阶段总览与正式规划（正式文档归 Codex）；WorkBuddy 再按流程出融合派单。不做实体发射机构；激光指示（1 GPIO）后续可选。
