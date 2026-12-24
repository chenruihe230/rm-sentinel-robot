# CHANGELOG — 云台沙盒改动历史

> 追加式。格式：日期 + 改了什么 + 涉及文件 + 是否需动 CubeMX。
> 只记本沙盒 `gimbal_bench`；主工程 `breathing` 的改动记在 `breath\AI_COLLAB\CHANGELOG.md`。

---

## 2026-12-24

### 14:55 — F01 验收通过（融合前清点完成，条件就绪）

```text
改了什么：F01 融合前清点与冲突核对完成，产出 FUSION_PRECHECK.md；新建 STAGE_03 验收记录。
涉及文件：AI_COLLAB\FUSION_PRECHECK.md（新建，33KB）、ACCEPTANCE\STAGE_03.md（新建）、
          AI_COLLAB\AI_SYNC.md、AI_WORKLOG_WORKBUDDY.md
是否动 CubeMX：否
备注：硬件引脚/外设/DMA/时钟 100% 零冲突；4 项阻塞 B1(HAL_UART_ErrorCallback 重定义)、
      B2(OLED 90ms)、B3(SysTick-IMU 优先级)、B4(硬件整改+供电实测)。
      ★ 正式融合未启动，主工程 breathing 零改动，沙盒源码零改动。
```

### 10:30 — G03B 验收通过（沙盒阶段 4 全闭环）+ 派发 F01

```text
改了什么：G03B（TIM6/7 异步脉冲 + 变速平滑）实车验收通过；派发 F01（融合前清点与冲突核对）。
涉及文件：gimbal_bench.ioc / Core/Inc/tim.h / Core/Src/tim.c / stm32f4xx_it.c/.h
          （用户 CubeMX 增量启用 TIM6/7，优先级 1）；Core/Inc/gimbal.h、Core/Src/gimbal.c、
          Core/Src/main.c（反重力实现）；实测记录.md §7/§8；
          AI_COLLAB\AI_SYNC.md、ACCEPTANCE\STAGE_01.md、AI_WORKLOG_WORKBUDDY.md、
          DISPATCHES\STAGE_03\F01_FUSION_AUDIT.md（新建）
是否动 CubeMX：是（用户亲手点 TIM6/TIM7 + NVIC 优先级 1）；F01 不动 CubeMX
备注：★ 同向在线流式续帧 + 帧同步错峰刷 OLED（消微顿挫）；★ 真机验证 GIMBAL_LOST 锁死有效；
      ★ 融合风险：主工程 OLED 90ms 刷新 vs 视觉 30fps / 脉冲流式续帧；
      ★ 沙盒阶段 4 全部闭环（G01~G05+G03B），正式融合须人类批准 + Codex 总览。
```

### 09:50 — G05 验收通过 + 派发 G03B + 取消发射机构

```text
改了什么：G05（双轴视觉色块跟随闭环）实车验收通过；派发 G03B（TIM6/7 中断发脉冲 + 变速平滑）；
          用户决定不做实体发射机构，原 G06 开火互锁取消。
涉及文件：Core/Inc/follow.h、Core/Src/follow.c（新建）、Core/Src/main.c、Core/Src/vision.c
          （补清 CR1.PEIE）；实测记录.md §7/§8；
          AI_COLLAB\AI_SYNC.md、ACCEPTANCE\STAGE_02.md、AI_WORKLOG_WORKBUDDY.md、
          DISPATCHES\STAGE_01\G03B_TIM_PULSE.md（新建）
是否动 CubeMX：否（G05 未动；G03B 预计由用户增量启用 TIM6/TIM7）
备注：★ 竖屏 90° 装机（FOLLOW_MOUNT_VERTICAL=1）；★ 视觉第 4 条加固：成对清零 CR3.EIE + CR1.PEIE
      根治电机 EMI 导致的 USART3 中断死锁；★ G03B 优先级定为 1（低于 SysTick 0、高于 EXTI 2），
      安全参数零回归；激光指示（1 GPIO）后续可选、先跳过。
```

## 2026-12-23

### 21:40 — G04 验收通过 + 派发 G05

```text
改了什么：G04（视觉 MaixCAM 链路 + 色块坐标上屏）实车验收通过；派发 G05（双轴视觉跟随闭环）。
涉及文件：gimbal_bench.ioc / Core/Src/usart.c/.h / dma.c/.h / stm32f4xx_it.c/.h
          （用户 CubeMX 增量配置）；maixcam_blob_uart.py、Core/Inc/vision.h、Core/Src/vision.c
          （新建）、Core/Src/main.c（反重力实现）；实测记录.md §7；
          AI_COLLAB\AI_SYNC.md、ACCEPTANCE\STAGE_02.md（新建）、AI_WORKLOG_WORKBUDDY.md、
          DISPATCHES\STAGE_02\G05_VISION_FOLLOW.md（新建）
是否动 CubeMX：是（用户亲手点 USART3 PC10/PC11 + DMA1_Stream1_CH4 + IDLE 优先级 3）
备注：★ 视觉链路三条硬件加固必保留（PC11 内部上拉 + USART_CR3_ONEBIT + 清 EIE，
      根治 HSI 容差 + 无上拉导致的 NE/FE 错帧与周期性 TIMEOUT）；
      G05 只做跟随不接开火，先装机+方向标定，不改 gimbal.c/.h。
```

### 17:10 — G03 验收通过 + 派发 G04

```text
改了什么：G03（Pitch 轴驱动 + EXTI 反馈 + 机械限位钳位 + 双轴共存）实车验收通过；
          派发 G04（视觉 MaixCAM 链路打通 + 色块坐标上屏），并定死 12 字节视觉帧格式。
涉及文件：gimbal_bench.ioc / Core/Src/gpio.c / Core/Inc/main.h / Core/Src/stm32f4xx_it.c/.h
          （用户 CubeMX 增量配置生成）；Core/Inc/gimbal.h、Core/Src/gimbal.c、Core/Src/main.c
          （反重力实现）；实测记录.md §3/§4/§5/§6/§8（反重力/用户更新）；
          AI_COLLAB\AI_SYNC.md、ACCEPTANCE\STAGE_01.md、AI_WORKLOG_WORKBUDDY.md、
          DISPATCHES\STAGE_02\G04_VISION_LINK.md（新建，STAGE_02 目录新建）
是否动 CubeMX：是（G03 用户亲手点 PB0/PB1 EXTI0/1 + PC0/PC1/PC2；G04 预计配 USART3+DMA）
备注：★ Pitch 编码器 VCC=3.3V（PB0/PB1 为 TTa 非 5V 容忍，纠正 G03 提示词中 5V 的错误）；
      ★ 机械行程实测 228.7°（非原估 270°），软件钳位 ±100°；
      ★ 视觉帧格式定死 12B 二进制帧，G04 不做跟随（留 G05），G03B 平滑待排。
```

### 16:35 — G02 验收通过 + 派发 G03

```text
改了什么：G02（Yaw 单轴位置闭环）实车验收通过；派发 G03（Pitch 轴驱动 + 反馈 + 钳位）。
          修正实测记录 §3 的 Pitch 通道归属（第 2 路 → 第 1 路）、§4 补视角说明。
涉及文件：Core/Inc/gimbal.h、Core/Src/gimbal.c、Core/Src/main.c（反重力实现，用户烧录验证）；
          实测记录.md §3/§4/§8（反重力/用户更新）；
          AI_COLLAB\AI_SYNC.md、ACCEPTANCE\STAGE_01.md、AI_WORKLOG_WORKBUDDY.md、
          DISPATCHES\STAGE_01\G03_PITCH_AXIS.md（新建）
是否动 CubeMX：否（G02 未动；G03 预计由用户配 PB0/PB1 EXTI0/1 双边沿 + NVIC）
备注：★ 通道纠正 Yaw=D36A 第 2 路、Pitch=第 1 路；★ Pitch 编码器严格沿用 V2 §10 的
      PB0/PB1 → EXTI0/1 双边沿软件正交解码（与主工程融合零冲突，PA0/PA1/TIM2/TIM5 被底盘占用禁用）；
      期间用户更换了新 STM32F407VET6 核心板，全链路验证完好。
```

## 2026-12-05

### 21:10 — G01 验收通过 + 派发 G02

```text
改了什么：G01（真编码器接线与读数验证）回传核对通过、验收归档；派发 G02（Yaw 单轴位置闭环）。
涉及文件：AI_COLLAB\AI_SYNC.md、ACCEPTANCE\STAGE_01.md、AI_WORKLOG_WORKBUDDY.md、
          DISPATCHES\STAGE_01\G02_YAW_CLOSED_LOOP.md（新建）
是否动 CubeMX：否
备注：G01 零代码改动，仅用户填了实测记录.md §1/§4/§6；G02 预计改 gimbal.h/.c、main.c。
```

### 20:39 — 编码器读数符号修正

```text
改了什么：TIM8 编码器 16 位计数绕回，反转时读数跳 65535 而非负数。
          读数由 (int32_t)__HAL_TIM_GET_COUNTER(&htim8) 改为
          (int16_t)(uint16_t)__HAL_TIM_GET_COUNTER(&htim8)；
          显示格式符 %ld 改为 %d。
涉及文件：Core/Src/main.c（while 循环内两行）
是否动 CubeMX：否
备注：用户实测反馈触发；根因是 16 位寄存器强转 32 位不改变符号解释。
```

### 20:47 — 建立协作文档体系 + 派单 G01

```text
改了什么：新建 AI_COLLAB\ 目录体系（README/AI_SYNC/AI_WORKLOG/CHANGELOG/
          DISPATCHES/ACCEPTANCE）；写派单 G01《真编码器接线与读数验证》
          （含 §11 可复制提示词）。
涉及文件：AI_COLLAB\ 下全部新建文件
是否动 CubeMX：否
备注：参考主工程 breath\AI_COLLAB 的组织方式；方案权威文档不复制，仍指主工程。
```

---

## 更早（沙盒建立阶段，补记）

```text
- CubeMX 最小工程建立，168MHz；PA0/PA1 翻转验证 GPIO
- STEP1=PA2/DIR1=PA3/EN1=PA4 配 User Label；EN 高电平使能验证通过
- gimbal.c/h 骨架：Gimbal_Init() + Gimbal_Step(uint32_t steps)
- 3200 脉冲/圈标定（MS1/2/3 全 OFF = 1/16 细分）
- TIM8 编码器模式配置（PC6/PC7，四倍频，DIV1，Filter=4），手碰验证计数变化
- OLED 接入（I2C1 PB6/PB7），显示 YAW CNT 调试
- Gimbal_Step(800) 注释（消除上电 OLED 8 秒黑屏）
以上细节见 Keil 工程根 README.md 与 实测记录.md。
```
