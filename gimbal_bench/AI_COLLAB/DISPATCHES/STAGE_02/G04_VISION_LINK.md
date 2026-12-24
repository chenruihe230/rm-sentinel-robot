# 派单 G04 — 视觉 MaixCAM 链路打通 + 色块坐标上屏

> 致 反重力：**本单是代码单 + 实测单，只打通链路、解析坐标、上屏显示，不做跟随闭环。**
> 派单人：WorkBuddy ｜ 时间：2026-12-23 17:10 ｜ 依据：作战地图 STAGE_02 第 1 单
> 前置：**G01 ✅ / G02 ✅ / G03 ✅ 全部实车验收通过**（双轴闭环稳定）；主工程 `breathing` 全程零改动

---

## 0. 本单性质与分工

```text
你（反重力）执行：
  1. 出 MaixCAM 端 MaixPy 发帧代码 + STM32 端 USART3 DMA/IDLE 接收与帧解析
  2. 出分步指南、判断现象、核对验收、整理回传
用户执行：
  1. 亲手接线 + CubeMX 增量配置（USART3 PC10/PC11 + DMA + IDLE）
  2. 编译下载、MaixCAM 上跑 MaixPy、实车验证、放行
边界：本单不做云台跟随（留 G05）；不碰开火（留 G06）；主工程零改动。
```

## 1. ★ 引脚与资源硬约束（与 V2 §10 / VISION_MAIXCAM_INTERFACE 一致，融合零冲突）

```text
视觉串口：USART3 PC10(TX) / PC11(RX) @115200 8N1
  ★ PC10/PC11 在 breathing.ioc 中全部未出现，主工程 USART3 未启用 ✓
  ★ 主工程 DMA 当前完全未配置 → 不抢底盘资源 ✓
  ★ PB10/PB11 不可用（被主工程 I2C2 IMU 占用），必须用 PC10/PC11

接线（沙盒 = 融合后，同一组）：
  MaixCAM IO13 (UART1_TX) → F407 PC11 (USART3_RX)
  MaixCAM IO12 (UART1_RX) ← F407 PC10 (USART3_TX)
  GND ↔ GND（必须共地）
  MaixCAM 独立供电（不要从 F407 取电）

中断优先级（Cortex-M4 数值越小越高，沿用现有配置）：
  SysTick = 0  >  EXTI0/1 = 2（Pitch 编码器）  >  USART3 IDLE = 3
```

## 2. ★ 帧格式定死（WorkBuddy 拍板，MaixPy 与 STM32 两侧必须一致）

之前 `VISION_MAIXCAM_INTERFACE.md` §4 只是建议，本单定死为 **12 字节定长二进制帧**：

```text
偏移  长度  字段        说明
[0]   1     帧头1       0xAA
[1]   1     帧头2       0x55
[2]   1     长度        0x0C（固定 12 字节）
[3]   1     类型        0x01 = 色块坐标
[4]   2     cx          uint16 小端，色块中心 X（0~画面宽）
[6]   2     cy          uint16 小端，色块中心 Y（0~画面高）
[8]   2     area        uint16 小端，色块面积
[10]  1     校验        XOR([0]..[9])
[11]  1     帧尾        0x0D

MaixPy 侧发送示例：
  chk = 0
  for b in frame[:10]: chk ^= b
  uart.write(frame + bytes([chk, 0x0D]))
  帧间隔 >= 2ms（MaixCAM 30fps 按帧发天然满足，IDLE 才能分出帧边界）
```

**定死理由**：定长帧 + 双字节帧头 + XOR + 帧尾，解析简单、抗干扰、IDLE 一次收一帧；不用裸 ASCII `"x,y\n"`（漂浮小数解析开销大、易受乱码干扰）。后续 G05 跟随闭环直接用同一帧格式，无需改协议。

## 3. 已确定事实（不用再问）

```text
G01/G02/G03 全部通过，双轴已稳定闭环：
- Yaw：TIM8 PC6/PC7 硬件编码器，PA2/PA3/PA4 → D36A 第 2 路，±90° 限幅
- Pitch：PB0/PB1 EXTI0/1 双边沿软件正交解码（VCC=3.3V！），PC0/PC1/PC2 → D36A 第 1 路，±100° 钳位
- main.c 双轴交替非阻塞 Update + OLED 双轴同屏显示，上电默认 YAW=0 / PITCH=中位 0 不动
- 中断优先级现状：SysTick=0 > EXTI0/1=2
★ 不要改任何已验证的云台闭环逻辑、引脚、安全参数
```

## 4. 允许修改（仅限）

```text
gimbal_bench.ioc                  ← 仅用户亲手点：USART3 + DMA1_Stream1_CH4 + IDLE（模型不改）
Core/Src/usart.c / usart.h        ← 仅 CubeMX 重生成产物（用户操作，模型不改）
Core/Src/dma.c / dma.h            ← 同上（如生成）
Core/Src/stm32f4xx_it.c / .h      ← 仅 CubeMX 重生成产物（用户操作，模型不改）
Core/Inc/vision.h                 ← 新建：视觉接收接口与帧结构
Core/Src/vision.c                 ← 新建：DMA/IDLE 接收 + 帧解析 + 超时判定
Core/Src/main.c                   ← 调用 Vision_Init/Update、OLED 显示坐标与帧率
```

## 5. 禁止修改（硬边界）

```text
Core/Src/gpio.c / i2c.c / oled.c / tim.c（除 CubeMX 增量生成外）
Core/Src/gimbal.c / Core/Inc/gimbal.h   ← 双轴闭环已验证，本单不动
Core/Inc/main.h                         ← User Label 宏不动
TIM8 / EXTI0/1 / Pitch 3.3V 供电 / 16 位强转 / Gimbal_Step(800) 均不动
主工程 breathing\ 任何文件
AI_COLLAB\ 下文档（由 WorkBuddy 收口）
```

## 6. 具体工作项

### W1 — CubeMX 增量配置 + 接线（用户执行，你出指南）

```text
CubeMX（用户亲手点，不动已有配置）：
1. USART3：Mode=Asynchronous，PC10=TX / PC11=RX，115200 8N1，无流控
2. DMA：USART3_RX 加 DMA1_Stream1_CH4（或 CubeMX 自动选），Circular 循环模式，
   Peripheral→Memory，字节宽度
3. NVIC：使能 USART3_IRQn，抢占优先级 = 3（低于 EXTI0/1 的 2、SysTick 的 0）
4. Generate Code → 重新 Add 手动 .c（gimbal.c / oled.c / vision.c）

接线（断电操作）：
  MaixCAM IO13 → PC11；IO12 ← PC10；GND ↔ GND；MaixCAM 独立供电
  ★ 3.3V TTL 直连，不要灌 5V 到 PC10/PC11
```

### W2 — MaixCAM 端 MaixPy 发帧（必做）

```text
用 MaixCAM 内置「找色块」或自写 MaixPy 脚本：
- 设定目标颜色阈值，检测最大色块
- 按 §2 定死的 12 字节帧格式，通过 UART1(115200 8N1, IO13=TX) 按帧发送
  cx, cy, area（无目标时发一帧全 0 或特定标志，由你定并写清）
- 帧率约 30fps（帧间隔 ≥2ms），连续发送
- 脚本存沙盒工程内合适位置（如 tools/maixcam_color_blob.py），回传路径
```

### W3 — STM32 接收与解析（必做）

```text
1. USART3 IDLE 中断里只做：
   - 清 IDLE 标志（读 SR 再读 DR，HAL 用 __HAL_UART_CLEAR_IDLEFLAG）
   - 算本帧长度 = DMA 缓冲大小 - __HAL_DMA_GET_COUNTER()
   - 置「帧就绪」标志 + 记录长度，立即退出
   ★ 严禁在中断里做帧解析、OLED 刷新、云台控制

2. 主循环 vision.c 的 Vision_Update() 做解析：
   - 校验长度=12、帧头 0xAA55、帧尾 0x0D、XOR 校验；任一不符则丢弃并计错误帧
   - 环形缓冲绕回要正确处理（拷贝出 12 字节再解析）
   - 合法帧更新 vision_valid / cx / cy / area / frame_cnt
   - 帧超时保护：>500ms 无合法帧 → vision_valid=0（供 G05 跟随安全使用）
```

### W4 — OLED 显示与验收（必做）

```text
OLED 显示（与双轴状态共存，可分页或压缩行）：
  色块坐标：BLOB cx:### cy:###
  面积/帧率：AREA:####  FPS:##
  链路状态：VISION OK / TIMEOUT / ERR

用户实车步骤：
1. 上电，确认双轴仍不动、不下坠，OLED 双轴状态 OK
2. 运行 MaixPy 脚本，色块在镜头前移动 → 看 OLED 的 cx/cy 是否跟着变化
3. 遮挡色块 / 停发帧 >500ms → 看是否显示 TIMEOUT
4. 记录帧率、错帧数、延迟观察
```

## 7. 安全要求

```text
接线/换线断电操作；MaixCAM 独立供电 + 与 F407 共地
USART3 Rx 不灌 5V；PB0/PB1 仍必须 3.3V（不因本单改动）
IDLE 中断极短，只置标志；解析放主循环
帧校验不严直接丢弃，不信任脏数据
帧超时 500ms 置 vision_valid=0
★ 本单不驱动云台跟随、不接开火 —— 双轴目标保持 0 / 中位不动
不改主工程、不改已验证双轴闭环
```

## 8. 验收标准

1. Keil Build **0 Error / 0 Warning**（CubeMX 增量配置 + 重新 Add 手动 .c 后）。
2. MaixPy 按 §2 帧格式发帧，STM32 稳定解析，帧头/长度/校验/帧尾全检。
3. 色块移动 → OLED 上 cx/cy/area 实时跟随变化，帧率统计正常。
4. 停发 >500ms → 显示 TIMEOUT / vision_valid=0；错帧被丢弃不污染数据。
5. 双轴闭环无回归：上电不动、Pitch 不下坠、OLED 双轴状态 OK。
6. 禁改文件零触碰；主工程零改动；无跟随、无开火逻辑。

## 9. 回传要求

```text
1. 修改文件清单 + CubeMX 增量配置步骤（用户执行）
2. MaixPy 脚本路径与关键参数（波特率、帧率、颜色阈值）
3. Keil 编译结果（Error/Warning、hex 时间）
4. vision.h 接口清单 + 帧解析与超时实现说明（含环形缓冲绕回处理）
5. 实车数据：帧率、错帧数、cx/cy 跟随现象、TIMEOUT 触发结果
6. 双轴回归核对结果
7. 遗留问题与建议（是否进入 G05 色块跟随 / 是否先做 G03B 平滑）
```

---

## 11. 可复制提示词（整段粘给反重力）

```
你是反重力。这是 RM 哨兵机器人云台专项【派单 G04：视觉 MaixCAM 链路打通 + 色块坐标上屏】。
若你是新对话，先读 D:\stm32\stm32f4\gimbal_bench\gimbal_bench\AI_COLLAB\README.md 和 AI_SYNC.md
建立上下文；项目全景与分工链：主工程 breathing 全程零改动，沙盒调通后一次性融合；
你带我写代码出效果，我（用户）亲手接线/CubeMX/编译下载实车验证，WorkBuddy 在另一对话派单收口。

【前置：G01/G02/G03 全部实车验收通过，二维云台双轴闭环已稳定】
- Yaw：TIM8 PC6/PC7 硬件编码器，PA2/PA3/PA4 → D36A 第 2 路，±90° 限幅
- Pitch：PB0/PB1 EXTI0/1 双边沿软件正交解码，VCC=3.3V（TTa 非 5V 容忍！），
  PC0/PC1/PC2 → D36A 第 1 路，±100° 钳位
- main.c 双轴交替非阻塞 Update + OLED 双轴同屏，上电默认 YAW=0 / PITCH=中位 0 不动
- 中断优先级现状：SysTick=0 > EXTI0/1=2
★ 本单不动任何已验证的云台闭环逻辑、引脚、安全参数

【引脚与资源硬约束（融合零冲突，V2 §10 / VISION_MAIXCAM_INTERFACE）】
USART3 PC10(TX) / PC11(RX) @115200 8N1 —— PC10/PC11 在 breathing.ioc 中空闲，主工程 DMA 未配置；
PB10/PB11 不可用（主工程 I2C2 IMU 占）。
接线：MaixCAM IO13(TX)→PC11(RX)、IO12(RX)←PC10(TX)、GND 共地、MaixCAM 独立供电；
3.3V TTL 直连，不灌 5V。
NVIC：USART3_IRQn 抢占优先级 = 3（低于 EXTI0/1 的 2、SysTick 的 0）。

【★ 帧格式定死（WorkBuddy 已拍板，MaixPy 与 STM32 两侧必须完全一致）】
12 字节定长二进制帧：
  [0]=0xAA [1]=0x55 [2]=0x0C(长度) [3]=0x01(色块类型)
  [4..5]=cx uint16 LE  [6..7]=cy uint16 LE  [8..9]=area uint16 LE
  [10]=XOR([0]..[9])  [11]=0x0D(帧尾)
帧间隔 >=2ms（30fps 按帧发天然满足，IDLE 才能分帧）。不用裸 ASCII。

【目标】打通 MaixCAM → STM32 色块坐标链路，OLED 显示坐标/面积/帧率/链路状态。
★ 本单不做云台跟随、不接开火 —— 双轴目标保持 0/中位不动（跟随留 G05，开火留 G06）。
每一步先告诉我"看什么算通过"，我确认后再进下一步。

【W1 CubeMX + 接线（用户亲手点，你出指南）】
USART3 Asynchronous PC10/PC11 @115200 8N1；USART3_RX 加 DMA1_Stream1_CH4(或自动选)
Circular、Peripheral→Memory、字节宽度；NVIC USART3_IRQn 抢占优先级 3；
Generate 后重新 Add 手动 .c（gimbal.c/oled.c/vision.c）。断电接线见上。

【W2 MaixCAM 端 MaixPy】
用内置找色块或自写脚本：设颜色阈值检测最大色块，按上面 12 字节帧格式经 UART1(IO13=TX)
按帧发送 cx/cy/area，约 30fps；无目标时发标志帧（你定并写清）。脚本存沙盒工程内并回传路径。

【W3 STM32 接收与解析（新建 vision.h/.c）】
- USART3 IDLE 中断只置「帧就绪」标志 + 记录 DMA 剩余计数算出的帧长，立即退出；
  ★ 严禁在中断里解析帧、刷 OLED、控云台
- 主循环 Vision_Update() 解析：校验长度=12、帧头 0xAA55、帧尾 0x0D、XOR；
  任一不符丢弃并计错帧；环形缓冲绕回要正确处理（先拷贝出 12 字节再解析）
- 合法帧更新 cx/cy/area/frame_cnt；>500ms 无合法帧 → vision_valid=0（供 G05 安全使用）

【W4 OLED 显示与验收】
OLED 显示坐标/面积/帧率/状态（BLOB cx/cy、AREA/FPS、VISION OK/TIMEOUT/ERR），与双轴状态共存。
实车：上电确认双轴不动不下坠 → 跑 MaixPy，色块移动看 cx/cy 跟随 → 遮挡/停发 >500ms 看 TIMEOUT。

【边界】
允许改：.ioc(仅用户点)、CubeMX 生成的 usart.c/.h、dma.c/.h、stm32f4xx_it.c/.h、
        Core/Inc/vision.h(新建)、Core/Src/vision.c(新建)、Core/Src/main.c
禁止改：gimbal.c/.h、i2c.c/oled.c/tim.c、main.h、TIM8/EXTI0/1、Pitch 3.3V 供电、
        16 位强转、Gimbal_Step(800)、主工程任何文件；禁止写跟随闭环与开火逻辑

【回传】改动文件清单、CubeMX 步骤、MaixPy 脚本路径与参数、编译结果、
vision.h 接口与帧解析/超时/环形缓冲说明、帧率与错帧数、cx/cy 跟随与 TIMEOUT 实测、
双轴回归核对、遗留问题。
```

---

**下一位提示**：本单只打通视觉链路并上屏，不动云台。G05 才做色块跟随闭环（把 cx/cy 偏差映射到双轴目标角，复用现有 SetTargetDeg 与安全钳位，并加视觉超时停跟随）；建议 G05 前先做 G03B（切 TIM6/7 定时中断发脉冲，消除双轴顿挫，跟随效果会明显更顺）。G06 才涉及开火互锁与硬件安全。
