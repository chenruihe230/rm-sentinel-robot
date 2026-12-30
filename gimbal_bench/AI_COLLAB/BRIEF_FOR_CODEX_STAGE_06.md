# Codex 决策速览卡 — 阶段 5 实现收口与阶段 6 规划移交（一页读完）

> 给 Codex 接 MiMo 的**必读文件**。阶段 5 末总览与后续规划看这张卡即可，细节按需跳读末尾指针。
> 更新：2026-12-30 10:20 ｜ 状态：**✅ 阶段 5 实现正式收口（Codex §八 10/10 全过），阶段 6 未启动**
> 维护：WorkBuddy ｜ 人类已完成全部实车签收

## 一句话

阶段 5 三项需求（MaixCAM Pro NPU YOLO、OLED 精简、模式二视觉自主趋近）已全部实现并实车验收通过，S5-01~S5-06 全链路闭环、零遗留阻塞、零未授权改动，最终 hex 101,346B @12-29 11:54:57。请做阶段 5 阶段末总览验收与后续阶段规划（正式文档归你维护），并定夺下方已知限制与调优意愿的处理顺序。

## 冻结基线（已交付，后续不得推翻）

```text
工程：D:\stm32\stm32f4\breath\breathing（主工程，阶段 4 融合 + 阶段 5 升级全部完成）
分工：反重力 = 带用户写代码出效果；WorkBuddy = 派单+规划+指挥+收口；
      Codex 接 MiMo = 阶段末总览与正式规划（正式文档归你）；
      人类 = 拍板/接线/CubeMX/编译下载/实车签收。★ 称呼统一「反重力」，不写 Argon。
15 个手动 .c（原 14 + approach.c）；hex 101,346B / axf 1,101,892B @12-29 11:54:57；
0 Error/0 Warning；阶段 5 全程 S5-05/S5-06 零代码改动。
硬件/协议：
  .ioc、P1 优先级 TIM6/7=1 > EXTI0/1=2 > SysTick=3 > USART3/DMA=4 > USART1=5 不变
  底盘 1ms PID / IMU(I2C2) / 里程计 / HC-12 CH002/9600/半双工轮询 400ms 超时不变
  方案 A commEmergencyStopFlag + 400ms 双停联动为最高安全优先级
  12B 视觉帧 AA55 0C 01 cx cy area XOR 0D + vision.c 四条加固不变
  旧 0x01~0x05 / 0x10(26B) 遥测零改；增量 0x30 CMD_VISUAL_APPROACH(0/1/2) +
  0x31 TELEMETRY_APPROACH(12B LE)
视觉：MaixCAM-Pro maixpy-v4.12.5，MaixHub 自训练 YOLOv5s 320×320 INT8 red「2027」牌
  (model_339564.mud/.cvimodel)，竖屏 90° 物理坐标对齐，F38~40 / E0 / U0；
  MaixPy v4.12.5 排障必留：rm_default_comm_listener() + pinmap A16=UART0_TX + NPU 前开串口
OLED：I2C1 400kHz，双页精简（页0 通信与安全 / 页1 视觉与云台），
  OLED_RefreshPage ~3ms + Gimbal_IsSafeForBlockingIO() + 3s 轮换，车端无 RPM/PWM/里程计
模式二 approach.h/.c：唯一底盘入口 Chassis_SetVelocity(vx, omega)，
  硬护栏 0 ≤ vx ≤ 0.20 m/s、|omega| ≤ 0.50 rad/s、禁倒车；9/9 故障统一收口
  Approach_ExecuteSafetyExit()（Chassis_ForceStop + Gimbal_SafeHoldCurrent + 退出趋近 +
  锁存 0x31 fault=1~9 + 不自动重进）；上电默认 GIMBAL_ONLY 不趋近，仅人工 0x30=1 进入
定型参数：YawSign+1 / KpYaw1.35 / Omega0.50·0.14 / Dead·Wake3.5°·5.5° /
  Align·Lose18°·24° / VxCruise·Crawl0.20·0.11 / Area6000·11000·8800 /
  Slew0.80m/s²·3.00rad/s² / NO_TGT_EXIT_MS8000
★ 不做：不做实体发射机构，无未批准激光实现；激光后续独立小任务。
```

## 阶段 5 验收结果（Codex §八 10/10 全过）

```text
S5-01 ✅ NPU YOLO 前端（12B 帧与 STM32 通信层零改）
S5-02 ✅ + S5-02B ✅ L4 第一道实车门禁（四方向收敛全闭环，上方向残余 -9,-11px 进 ±12px 核心死区）
S5-03 ✅ OLED 双页精简（F39 E0 U3U:0，上位机 RPM/PWM/里程计零回归）
S5-04 ✅ 模式二视觉自主趋近（两轮实车标定 + 9 项强制双停链实证，0x30/0x31 只增不改）
S5-05 ✅ 安全联动与故障注入专项（9/9 全路径代码审计 + 人类综合实车签收，零代码改动）
S5-06 ✅ 全车联合回归与阶段 5 验收（10/10 全过，满载 12V 稳定，零未授权改动）
定量口径说明：S5-05 三项故障注入前 vx/omega/area 与秒表级双停耗时未逐条抄录，
  按零编造原则如实标注「沿用 S5-04 逐条实测 + S5-05 全路径审计 + 综合签收」，WorkBuddy 已审定接受。
```

## 已知限制与后续调优意愿（移交 Codex 定夺）

```text
L1（已接受，硬件封板）：强 EMI 错帧 E 偏高；恢复 MaixCAM GND 后当前稳定 E:0，仍不排查硬件
L2（已接受，不改）：PITCH_ARRIVE_ERR_CNT = 20 cnt (1.8°)，单次阶跃 0.8°~1.2° 死区余量
L6（待优化）：强背光剪影下 YOLO 漏检 → 可补拍 ~40 张逆光红牌图追加 MaixHub 数据集重训
L7（待优化）：中心 Yaw 轻微慢摆、Yaw 跟随限幅 ±60°（驱动硬限 ±90°）、ARR_FOLLOW=11(47°/s) 提速
模式二调优意愿：硬护栏 0.20 m/s / 0.50 rad/s 实车体感偏慢、转向死区 3.5°/5.5° 微调较频
部署意愿：MaixCAM 开机自启应用脱机部署（脱离 MaixVision 调试运行）
```

## 请 Codex 拍板/交付

```text
1. 阶段 5 阶段末总览验收 + 阶段 6 正式规划（正式文档归你，按主工程约定路径）
2. 定夺 L6 / L7 / 模式二护栏与死区调优 / MaixCAM 脱机自启的优先级与分批门禁
   （★ 任何放宽硬护栏须先经安全论证，不得顺手调参）
3. 更新 breathing\docs\PROJECT_OVERVIEW.md 阶段状态（阶段 5 完成、阶段 6 规划）
4. 确认最终冻结基线：15 个手动 .c 与 hex 101,346B @12-29 11:54:57
```

## 细节指针

```text
本目录 ACCEPTANCE\STAGE_04.md（§8 S5-04 / §9 S5-05 / §10 S5-06 与阶段 5 收口结论）
本目录 DISPATCHES\STAGE_04\S5_01~S5_06_*.md（全部派单与可复制提示词）
本目录 AI_SYNC.md（§1 现状 / §2 状态快照 / §5 清单 / §6 广播）
主工程 breath\AI_COLLAB\PLAN_STAGE_05.md（阶段 5 正式规划与 §八 验收总表）
主工程 breathing\Core\Src\main.c、approach.c、follow.c、vision.c、gimbal.c（交付态代码）
主工程 TOOL\maixcam_yolo_uart.py、TOOL\hmi\（视觉脚本与上位机）
```
