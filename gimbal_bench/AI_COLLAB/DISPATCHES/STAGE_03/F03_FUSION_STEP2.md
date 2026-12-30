# 派单 F03 — 正式融合 Step 2：视觉链路（云台静止，强 EMI 验证）

> 致 反重力：**本单是主工程视觉链路接入 + B1 统一错误回调分发，属安全关键改动，严格按 Codex `PLAN_STAGE_04.md` §五 Step 2 执行。**
> 派单人：WorkBuddy ｜ 时间：2026-12-25 13:10 ｜ 依据：`breath\AI_COLLAB\PLAN_STAGE_04.md` Step 2 + F02 已签收
> 前置：**F02 ✅ 全部 9 项门禁通过**（底盘零回归、P1 优先级实证、双轴并行、机械朝向与线束扫角闭环）；H1~H6 硬件整改已完成（含提前布好视觉线束与竖屏支架）
> 责任：人类做 CubeMX / 编译下载 / 实车签收；反重力带用户实现；WorkBuddy 派单收口

---

## 0. Step 2 范围（严格按 Codex 规划，不叠加新功能）

```text
做：
1. CubeMX 新增 USART3 PC10(TX)/PC11(RX) @115200 8N1 + DMA1_Stream1_CH4 Circular + IDLE，
   NVIC USART3_IRQn / DMA1_Stream1_IRQn 抢占优先级 4（P1 阶梯）
2. 移植 vision.h/.c（12B 帧解析 + 四条硬件加固 + >500ms TIMEOUT + 256B 环形缓冲）
3. 落地 B1：HAL_UART_ErrorCallback 按 USART1/USART3 统一分发（消 L6200E）
4. 云台固定目标角、不开启视觉跟随（不移植 follow.c/.h）
5. 在底盘电机转动的强 EMI 工况下验证视觉链路
6. OLED 显示 CX/CY/FPS≈30（沿用 F02 分页刷新 + 门控，不长阻塞）

不做（留 F04）：
✗ 不移植 follow.h/.c、不开启 Follow_Update()、不做视觉跟随
✗ 不写激光 GPIO、不做实体发射机构、不新增 HC-12 云台模式命令
✗ 不改底盘 PID/IMU/里程计/HC-12 协议，不改已定 P1 优先级 0/1/2/3/5
```

## 1. 已确定事实（F02 交付态，不要推翻）

```text
主工程已融合双轴（F02 ✅）：
  Yaw   PA2/PA3/PA4 → D36A 第 2 路；TIM8 PC6/PC7 硬件编码器（现场已对正相序）
  Pitch PC0/PC1/PC2 → D36A 第 1 路；PB0/PB1 EXTI0/1 双边沿软件 4 倍频，VCC=3.3V
  TIM6/TIM7 异步脉冲 + 梯形变速 + 同向流式续帧 + PRIMASK 临界区 + Gimbal_IsSafeForBlockingIO()
  Gimbal_SafeHoldCurrent() 已联动 commTimedOutFlag 上升沿（400ms 断链锁停云台、EN 保持高）
  OLED：I2C1=400kHz、OLED_RefreshPage(page) ~3ms、底盘页/云台页每 3s 轮换、门控 + 35ms 兜底
  StackSize=0x800；12 个手动 .c 齐备；0 Error / 0 Warning
P1 中断优先级（已实证，本单只插入 4）：
  TIM6/7=1 > EXTI0/1=2 > SysTick=3 > [USART3/DMA=4 本单新增] > USART1=5
硬件（H1~H6 已完成）：
  Pitch 编码器加长线+扎带；PB0/PB1=3.3V；全车星型共地；
  ★ 视觉线束已按 H3/H4 提前布好（短整线 + 双绞远离动力线），MaixCAM 竖屏支架已就位
机械朝向：云台底座已机械旋转 180° 对正车头，Yaw ±90° 带全线束扫角零干涉
```

## 2. CubeMX 变更单（人类亲手点，模型不得改 .ioc）

```text
1. USART3：Asynchronous，PC10=USART3_TX / PC11=USART3_RX，115200 8N1，无流控
   ★ 必须 PC10/PC11，绝不用 PB10/PB11（主工程 I2C2 IMU 占用）
2. USART3_RX 加 DMA1_Stream1_CH4（或 CubeMX 自动选），Circular 模式、
   Peripheral→Memory、Byte 宽度、Memory 自增
3. NVIC：USART3_IRQn 与 DMA1_Stream1_IRQn 抢占优先级均为 4（SubPriority 0）
   ★ 不动 TIM6/7=1、EXTI0/1=2、SysTick=3、USART1=5
4. Generate Code → Keil 重新 Add 手动 .c：原 12 个 + vision.c = 13 个
   （新增 vision.c，不动已有 12 个）
5. ★ 时钟树保持 168MHz / APB1=42MHz / TIM=84MHz；28 个底盘占脚零触动
```

## 3. ★ B1 统一错误回调分发（本单必做，Codex 已拍板）

```text
冲突实证：breathing\Core\Src\comm_uart.c:218 与沙盒 vision.c:270
          都定义了 HAL_UART_ErrorCallback，直接合并必报 L6200E。

实现要求（严格限定范围）：
- 全工程只保留【一处】HAL_UART_ErrorCallback 定义（建议放在 comm_uart.c 作为统一分发入口）
- 按 huart->Instance 分发：
    USART1 → 原 comm_uart 错误处理逻辑（完全保留原行为，HC-12 零回归）
    USART3 → 调用 Vision_OnUartError()（清 ORE/NE/FE 等错误标志 + 计错 + 置复位 DMA 标志）
    其他   → 调用 HAL_UART_ErrorCallback 默认/安全处理
- vision.c 中不得再定义同名 HAL_UART_ErrorCallback，改为导出 Vision_OnUartError(UART_HandleTypeDef*)
- ★ 严禁改动 comm_uart.c 中除 HAL_UART_ErrorCallback 以外的任何代码（HC-12 协议/会话/400ms 超时零回归）
```

## 4. 移植 vision.h/.c（四条硬件加固必留）

```text
从沙盒 gimbal_bench\Core\Inc\vision.h、Core\Src\vision.c 移植，保留全部已验证机制：
1. ★ 四条硬件加固（Vision_StartRxDma() 内，缺一不可）：
   ① PC11 内部上拉（GPIOC->PUPDR 防毛刺跌落假起始位）
   ② USART_CR3_ONEBIT 单点采样（放宽 HSI 对 115200 容差、消 NE 误报）
   ③ 清 USART_CR3_EIE（禁错误中断强杀 DMA）
   ④ 清 USART_CR1_PEIE（HAL_UARTEx_ReceiveToIdle_DMA 默认置 PEIE，
      仅清 EIE 会因电机 EMI 触发 HAL_UART_IRQHandler 错误分支提前 return 不清 IDLE → 死锁）
2. 12B 定长帧：AA55 0C 01 cx cy area(uint16 LE) XOR 0D；无目标发 area=0
3. 256B Circular DMA 缓冲 + 硬件 NDTR 读指针；匹配 0xAA55 后先逐字节拷贝出 12B 再校验
   （长度=12、类型=0x01、帧尾=0x0D、XOR([0..9])），不符丢弃并滑窗重同步
4. >500ms 无合法帧 → VISION_STATE_TIMEOUT / valid=0
5. ISR 极简：HAL_UARTEx_RxEventCallback / HAL_UART_ErrorCallback 仅置标志/计错即退出
   ★ 不得在中断里解析帧、刷 OLED、控云台
6. 视觉线束已按 H3/H4 布好；MaixCAM 独立 5V 供电共地，UART1 IO13(TX)→PC11 / IO12(RX)←PC10
```

## 5. 主循环与 OLED 整合（本单云台固定目标角，不跟随）

```text
1. main.c 初始化追加 Vision_Init()；主循环非阻塞调用 Vision_Update()
   ★ 云台目标角固定（0° / 中位），不调用 Follow_Update()，不根据 cx/cy 改目标角
   ★ 保留 Gimbal_Yaw_Update() / Gimbal_Pitch_Update() 两轴非阻塞闭环
2. OLED 沿用 F02 的分页刷新（OLED_RefreshPage ~3ms）+ 门控（Gimbal_IsSafeForBlockingIO）
   与底盘页/云台页轮换，在云台页或新增视觉页显示 CX / CY / AREA / FPS / VISION 状态
   （OK / NO_TGT / TIMEOUT），★ 禁用全屏刷屏
3. 保持 F02 已联动的 commTimedOutFlag → Gimbal_SafeHoldCurrent() 不变
```

## 6. 允许修改（仅限）

```text
breathing\breathing.ioc            ← 仅人类亲手点（模型不改）
Core\Inc\usart.h / Core\Src\usart.c ← 仅 CubeMX 生成产物
Core\Src\dma.c / dma.h             ← 仅 CubeMX 生成产物
Core\Inc\stm32f4xx_it.h / Core\Src\stm32f4xx_it.c ← 仅 CubeMX 生成产物
MDK-ARM\breathing.uvprojx/.uvoptx  ← 新增 vision.c 时 Keil Add
Core\Inc\vision.h                  ← 新建（从沙盒移植）
Core\Src\vision.c                  ← 新建（从沙盒移植，去掉同名 HAL_UART_ErrorCallback）
Core\Src\comm_uart.c               ← ★ 严格只改 HAL_UART_ErrorCallback 统一分发（B1）
Core\Src\main.c                    ← Vision_Init/Update + OLED 视觉显示 + 15 个 .c 调度
```

## 7. 禁止修改（硬边界）

```text
Core\Src\pid.c / control.c / encoder.c / motor.c / chassis.c / imu.c
Core\Src\comm_protocol.c / comm_session.c / comm_actions.c
Core\Src\comm_uart.c 中除 HAL_UART_ErrorCallback 外的任何代码
Core\Inc\gimbal.h / Core\Src\gimbal.c（F02 已验证，本单不动）
Core\Src\oled.c / oled.h（沿用 F02 分页刷新；仅必要时 main.c 调配显示内容）
I2C2 / PB10/PB11 / TIM1~5 / 28 个底盘占脚 / 已定 P1 优先级 1/2/3/5
follow.c/.h、激光 GPIO、实体发射机构、HC-12 云台模式命令
沙盒 gimbal_bench 任何文件
```

## 8. Step 2 验收门禁（Codex 规划原文，逐项核对）

```text
1. Keil Build 0 Error / 0 Warning；13 个手动 .c 全部在册（F02 的 12 个 + vision.c）
2. OLED 可显示 CX / CY / FPS≈30；NO_TGT 与 >500ms TIMEOUT 有效
3. 强 EMI 下 USART3 保持约 30fps，无死锁、无高频 TIMEOUT（底盘电机转动工况实测）
4. 四条视觉加固代码实证（PC11 上拉 / ONEBIT / 清 EIE / 清 PEIE）
5. B1 统一错误回调分发实证：全工程仅一处 HAL_UART_ErrorCallback，USART1/USART3 分支正确
6. HC-12 遥控与 >400ms 断链停车无回归；底盘 1ms PID / IMU / 里程计零回归
7. 云台固定目标角静止不动（不跟随）、Pitch 不下坠；P1 优先级 1/2/3/4/5 实证
8. 禁改文件零触碰；未提前塞入跟随/激光/发射机构
```

## 9. 回传要求

```text
1. Step 2 范围核对与 CubeMX 变更单执行步骤（人类点选）
2. 修改文件清单 + Keil 编译结果（Error/Warning、hex 时间、手动 .c 在册清单）
3. B1 统一错误回调分发实现说明（唯一定义位置 + USART1/USART3 分支）
4. 四条视觉加固代码实证 + 12B 帧解析与环形缓冲说明
5. 强 EMI 实测数据：底盘电机转动下 FPS、错帧数、TIMEOUT 次数、NO_TGT 行为
6. HC-12 与底盘零回归核对 + P1 优先级实证
7. 遗留问题与是否建议进入 F04（Step 3 跟随 + 满载联合回归）
```

---

## 10. 可复制提示词（整段粘给反重力）

```
你是反重力。这是 RM 哨兵机器人项目【派单 F03：正式融合 Step 2 — 视觉链路（云台静止，强 EMI 验证）】。
若你是新对话，先读 D:\stm32\stm32f4\breath\AI_COLLAB\PLAN_STAGE_04.md（尤其 §五 Step 2）与
D:\stm32\stm32f4\gimbal_bench\gimbal_bench\AI_COLLAB\FUSION_PRECHECK.md 建立上下文。
项目全景：主工程 breathing（D:\stm32\stm32f4\breath\breathing）四轮底盘，阶段 1/2/3 收官；
F02 已完成底盘+云台双轴融合（9 项门禁全过，底盘零回归、P1 优先级实证、机械朝向与线束扫角闭环）；
沙盒 G01~G05 + G03B 全部实车通过，H1~H6 硬件整改完成，视觉线束已提前布好。
分工：人类做 CubeMX / 编译下载 / 实车签收；你带用户实现排障；WorkBuddy 派单收口；
      称呼统一「反重力」，不写 Argon。

【Step 2 范围（严格按 Codex 规划，不叠加新功能）】
做：新增 USART3 PC10/PC11 @115200 + DMA1_Stream1_CH4 Circular + IDLE(优先级4)；
    移植 vision.h/.c（12B 帧 + 四条加固 + >500ms TIMEOUT + 256B 环形缓冲）；
    落地 B1 统一 HAL_UART_ErrorCallback 分发；云台固定目标角不跟随；
    OLED 显示 CX/CY/FPS≈30（沿用 F02 分页刷新 + 门控）；强 EMI 工况验证。
不做：不移植 follow.c/.h、不开启视觉跟随、不写激光/发射机构、不新增 HC-12 云台命令、
      不改底盘 PID/IMU/里程计/HC-12 协议、不改已定 P1 优先级 1/2/3/5。

【CubeMX（用户亲手点，你不改 .ioc）】
USART3 Asynchronous，PC10=TX / PC11=RX @115200 8N1（★ 绝不用 PB10/PB11，I2C2 IMU 占用）；
USART3_RX 加 DMA1_Stream1_CH4（或自动选），Circular，Peripheral→Memory，Byte，Memory 自增；
NVIC USART3_IRQn 与 DMA1_Stream1_IRQn 抢占优先级 4；
不动 TIM6/7=1、EXTI0/1=2、SysTick=3、USART1=5，不动时钟树与 28 个底盘占脚；
Generate 后 Keil 重新 Add vision.c（原 12 个手动 .c + vision.c）。

【★ B1 统一错误回调（Codex 已拍板）】
breathing\Core\Src\comm_uart.c:218 与沙盒 vision.c:270 都定义了 HAL_UART_ErrorCallback，
直接合并必报 L6200E。全工程只保留【一处】定义（建议 comm_uart.c 作统一分发入口）：
  USART1 → 原 comm_uart 错误处理逻辑（完全保留，HC-12 零回归）
  USART3 → Vision_OnUartError()（清错误标志+计错+置复位 DMA 标志）
vision.c 不得再定义同名回调，改为导出 Vision_OnUartError(UART_HandleTypeDef*)。
★ 严禁改 comm_uart.c 除 HAL_UART_ErrorCallback 外的任何代码。

【移植 vision.h/.c（四条硬件加固必留）】
① PC11 内部上拉（GPIOC->PUPDR）；② USART_CR3_ONEBIT 单点采样；
③ 清 USART_CR3_EIE；④ 清 USART_CR1_PEIE
（④ 必须：HAL_UARTEx_ReceiveToIdle_DMA 默认置 PEIE，仅清 EIE 会因电机 EMI 触发
  HAL_UART_IRQHandler 错误分支提前 return 不清 IDLE 标志 → 100% USART3 中断死锁）。
12B 帧 AA55 0C 01 cx cy area(uint16 LE) XOR 0D；无目标发 area=0；
256B Circular DMA + NDTR 读指针，先拷贝出 12B 再校验长度/类型/帧尾/XOR，不符滑窗重同步；
>500ms 无合法帧 → VISION_STATE_TIMEOUT / valid=0；ISR 极简只置标志/计错即退出。
MaixCAM 独立 5V 供电共地，IO13(TX)→PC11、IO12(RX)←PC10，竖屏支架与线束已就位。

【主循环与 OLED】
main.c 初始化追加 Vision_Init()、主循环非阻塞 Vision_Update()；
★ 云台目标角固定（0°/中位），不调用 Follow_Update()、不根据 cx/cy 改目标角；
沿用 F02 的 OLED_RefreshPage(~3ms) + Gimbal_IsSafeForBlockingIO 门控 + 双页轮换，
在云台页/视觉页显示 CX/CY/AREA/FPS/状态（OK/NO_TGT/TIMEOUT），禁用全屏刷屏；
保留 commTimedOutFlag → Gimbal_SafeHoldCurrent() 联动不变。

【允许改】.ioc(仅用户点)/CubeMX 生成 usart.c/.h、dma.c/.h、stm32f4xx_it.c/.h、
  MDK-ARM 工程配置(Add vision.c)、Core/Inc/vision.h、Core/Src/vision.c、
  Core/Src/comm_uart.c(严格只改 HAL_UART_ErrorCallback)、Core/Src/main.c
【禁止改】pid/control/encoder/motor/chassis/imu/comm_protocol/comm_session/comm_actions.c、
  comm_uart.c 除回调外任何代码、gimbal.c/.h、oled.c/.h、I2C2/PB10/PB11、TIM1~5、
  28 个底盘占脚、已定优先级 1/2/3/5、follow.c/.h、激光/发射机构、沙盒任何文件

【Step 2 验收门禁（Codex 规划原文）】
1. Keil 0 Error/0 Warning；手动 .c 在册（原 12 + vision.c = 13）
2. OLED 显示 CX/CY/FPS≈30；NO_TGT 与 >500ms TIMEOUT 有效
3. 强 EMI（底盘电机转动）下 USART3 保持约 30fps、无死锁、无高频 TIMEOUT
4. 四条视觉加固代码实证；5. B1 唯一回调定义 + USART1/USART3 分支实证
6. HC-12 遥控与 >400ms 断链停车无回归；底盘 1ms PID/IMU/里程计零回归
7. 云台固定目标角静止不动、Pitch 不下坠；P1 优先级 1/2/3/4/5 实证
8. 禁改文件零触碰，未提前塞入跟随/激光

【回传】CubeMX 步骤、文件清单与编译结果、B1 分发实现、四条加固与帧解析实证、
强 EMI 实测（FPS/错帧/TIMEOUT/NO_TGT）、HC-12 与底盘零回归、P1 实证、遗留问题与是否进 F04。
```

---

**下一位提示**：Step 2 门禁任一项不通过，先回退或修复，不得叠加 F04 掩盖。F04 将移植 `follow.h/.c`、开启 `Follow_Update()`、做静态/运动中跟随与全车满载联合回归，并评估 F02 遗留的 Pitch 单次阶跃死区余量（首测 +30° 曾停在 +28.8° / PE:+13，落在 20 cnt 死区内，本单严守红线未改安全参数）。
