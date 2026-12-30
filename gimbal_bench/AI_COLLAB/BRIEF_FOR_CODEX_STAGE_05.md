# Codex 决策速览卡 — 阶段 5 规划移交（一页读完）

> 给 Codex 接 MiMo 的**必读文件**。阶段 4 已收口，阶段 5 总览与规划看这张卡即可，细节按需跳读末尾指针。
> 更新：2026-12-28 15:45 ｜ 状态：**阶段 4 ✅ 带已知限制正式收口（Closed with Known Limitations）**；阶段 5 未启动
> 维护：WorkBuddy ｜ 人类已裁定硬件到此为止，不再开排查单

## 一句话

阶段 4 融合已正式交付（四轮底盘 + 双轴异步闭环云台 + USART3 DMA 视觉链路 + B1/B2/P1 + 方案 A 双停联动 + 双轴视觉跟随，14 个手动 .c，最新 hex 12-28 15:21:45）。L1~L4 已知限制登记移交，人类提出阶段 5 三项需求：**YOLO 视觉升级 / OLED 精简 / 视觉自主趋近模式**。请做阶段 4 阶段末总览与阶段 5 正式规划（正式文档归你维护）。

## 冻结基线（已交付，阶段 5 不得推翻）

```text
工程：D:\stm32\stm32f4\breath\breathing（主工程，已完成 F02~F05 融合）
分工：反重力 = 带用户写代码出效果；WorkBuddy = 派单+规划+指挥+收口；
      Codex 接 MiMo = 阶段末总览与正式规划（正式文档归你）；
      人类 = 拍板/接线/CubeMX/编译下载/实车签收。★ 称呼统一「反重力」，不写 Argon。
硬件：D36A 双路纯 STEP/DIR/EN；Yaw=第 2 路，Pitch=第 1 路；MS1/2/3 全 OFF = 3200 脉冲/圈。
      Yaw 编码 TIM8 PC6/PC7(VCC=5V)；Pitch 编码 PB0/PB1 EXTI0/1 双边沿 4 倍频(★ VCC=3.3V，
      TTa 非 5V 容忍)；机械行程 228.7°(-114.8°~+113.9°)，软件钳位 ±100°。
脉冲：TIM6(Yaw)/TIM7(Pitch) 异步中断 + 5 步梯形变速 + 同向在线流式续帧 +
      PRIMASK 临界区 + 帧同步错峰刷 OLED + Gimbal_IsSafeForBlockingIO()
视觉：USART3 PC10/PC11 @115200 + DMA1_Stream1_CH4 Circular + IDLE(4)；
      12B 帧 AA55 0C 01 cx cy area(uint16 LE) XOR 0D；~30fps；>500ms TIMEOUT；
      四条加固(PC11 上拉 + ONEBIT + 清 CR3.EIE + 清 CR1.PEIE)；
      B1 唯一 HAL_UART_ErrorCallback 于 comm_uart.c:218(USART1/USART3 分发)。
OLED：I2C1=400kHz，OLED_RefreshPage ~3ms + 门控 + 3s 双页轮换，主循环零全屏刷屏。
安全：Yaw ±90°/1600 步、Pitch ±100°/1800 步、PITCH_ARRIVE_ERR_CNT=20 cnt、100 cnt LOST 锁死、
      EN 常高防下坠；P1 优先级 TIM6/7=1 > EXTI0/1=2 > SysTick=3 > USART3/DMA=4 > USART1=5；
      方案 A commEmergencyStopFlag(+10 行)：CMD_STOP/400ms 超时同时锁停底盘与云台，
      Follow_SetSafetyHold() 门控，绝不绕过 Gimbal_SafeHoldCurrent()。
跟随：follow.h/.c 竖屏 90°(FOLLOW_MOUNT_VERTICAL=1，YAW_SIGN=-1/PITCH_SIGN=+1)，
      PD 软着陆 KP=0.16/KD=0.08、MAX_STEP_DEG=3.3、±12/18px 滞回、抗单帧跳变 75px；
      F05 新增 Pitch 连续 12 帧(~400ms)单调抬头但 dy 降幅<4px 抑制 + pitch_inhibited。
★ 不做：不做实体发射机构；激光指示（1 GPIO）后续独立小任务
      （上电默认关，CMD_STOP / 目标丢失 / 通信超时均须关）。
```

## 已知限制 L1~L4（移交阶段 5，不再开排查单）

```text
L1（已接受，硬件到此为止）：强 EMI 串口错帧 E 偏高（F04 只动云台 E:999 / 地上跑 E:102，
   F=26~30、U=0、无死锁）。人类裁定不加分槽/外部上拉，接受现状；将来另立独立硬件任务。
L2（已接受，不改安全常量）：PITCH_ARRIVE_ERR_CNT = 20 cnt (1.8°) 保持不变，单次大角度阶跃
   存在 0.8°~1.2° 死区余量。
L3（转阶段 5 替换解决）：纯 LAB 红色块对光照/色温高度敏感；Pitch 偶发抬头在色块方案下
   未确凿归因、F05 软件侧未能压制（上机时视觉链路一直 TIMOUT）。→ 换 YOLO 后统一复测。
L4（转阶段 5 补齐）：静态四方向收敛残差/时间、NO_TGT / TIMOUT 专项读数与 GIMBAL_LOST
   核对顺延至阶段 5 视觉切换后一次性验收。
```

## 人类已明确提出的阶段 5 三项需求

```text
1. 视觉前端升级：MaixCAM Pro NPU YOLO 目标检测，替换纯 LAB 色块；
   ★ 保持现有 12B 串口帧协议不变，STM32 通信层零改动（从根上解决光照敏感与误检）。
2. OLED 显示精简：车端 OLED 常显串口/视觉/云台关键状态；底盘速度等遥测改由电脑上位机查看。
3. 模式二「视觉自主趋近」：基于现有云台 Yaw 偏角与视觉目标面积，在 STM32 端控制底盘
   自动转向并向目标区域靠近。★ 须与方案 A 急停/400ms 双停联动、安全边界统一设计。
```

## 请 Codex 拍板/交付

```text
1. 阶段 4 阶段末总览 + 阶段 5 正式规划（正式文档归你，按主工程约定路径）
2. 三项需求的优先级、分步门禁与验收标准；是否将 L4 静态补测作为阶段 5 第一道门禁
3. 模式二的转向/趋近控制架构与安全边界（与底盘 1ms PID、HC-12、急停/超时的关系）
4. 更新 breathing\docs\PROJECT_OVERVIEW.md 阶段状态与分工表（现分工表已统一「反重力」）
5. OLED 精简后的双页分页 UI 方案（沿用 OLED_RefreshPage ~3ms + Gimbal_IsSafeForBlockingIO 门控）
```

## 细节指针

```text
本目录 AI_SYNC.md（§1 现状 / §2 状态快照 / §5 已知限制 / §6 广播）
本目录 ACCEPTANCE\STAGE_03.md（§10 F05 数据与 L1~L4 清单）
本目录 FUSION_PRECHECK.md（33KB 融合清点：10 条必留机制、资源总账）
主工程 breath\AI_COLLAB\PLAN_STAGE_04.md（阶段 4 正式融合规划与 B1/B2/B3 拍板）
主工程 breathing\Core\Src\main.c、follow.c、vision.c、gimbal.c（交付态代码）
主工程 TOOL\maixcam_blob_uart_v5_f04.py（v5.3-F05，12B 帧协议）
```
