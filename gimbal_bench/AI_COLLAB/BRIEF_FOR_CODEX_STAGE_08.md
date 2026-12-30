# Codex 决策速览卡 — 阶段 7 全部收口与阶段 8 规划移交（一页读完）

> 给 Codex 接 MiMo 的**必读文件**。阶段 7 末总览与阶段 8（树莓派导航）规划看这张卡即可，细节按需跳读末尾指针。
> 更新：2026-12-30 21:30 ｜ 状态：**✅ 阶段 7 主线 + 附单全部收口，阶段 8 未启动**
> 维护：WorkBuddy ｜ 人类已完成全部实车签收（待做 `stage-07-final` 冻结备份）

## 一句话

阶段 7 S7-00~S7-05（Codex §九 11/11）+ 附单 S7-06（4/4）全链路闭环：L8 无手静置重训 v4、WiFi FPV 观察链独立跑通并与 YOLO/视觉串口共存、HMI 融合 0x30/0x31 与视频丢失监督、键盘手动云台看路 0x32。最终 hex 103,932B @12-30 21:13:39。请做阶段 7 阶段末总览验收与阶段 8（树莓派导航）规划（正式文档归你维护），并特别核对 `breath\breathing\docs\PROJECT_OVERVIEW.md` 目前仍停留在「阶段 7 已规划待批准」的旧状态，须更新。

## 冻结基线（已交付，阶段 8 不得推翻）

```text
工程：D:\stm32\stm32f4\breath\breathing（主工程，阶段 4 融合 + 5 + 6 + 7 全部完成）
分工：反重力 = 带用户写代码出效果；WorkBuddy = 派单+规划+指挥+收口；
      Codex 接 MiMo = 阶段末总览与正式规划（正式文档归你）；
      人类 = 拍板/接线/CubeMX/编译下载/实车签收。★ 称呼统一「反重力」，不写 Argon。
15 个手动 .c；hex 103,932B / axf 1,109,012B @12-30 21:13:39（SHA256 前缀 0B36901C858C1C41）；
Keil Armcc V5.06 0 Error/0 Warning；.ioc 零改。
恢复基线：stage-06-final_2026-12-30.zip（36,715,514B CRC0）+ 标签 stage-06-final(2c640107)、
          stage-05-final_2026-12-30.zip + stage-05-final、默认护栏 s6-05-default-guardrail(811fd69c)。
待人类执行：stage-07-final 冻结备份（含 103,932B hex 与当前全部源码/TOOL/模型）。

硬件/协议（不可回退）：
  .ioc、P1 优先级 TIM6/7=1 > EXTI0/1=2 > SysTick=3 > USART3/DMA=4 > USART1=5
  底盘 1ms PID / IMU(I2C2) / 里程计 / HC-12 CH002/9600/半双工轮询 400ms 超时
  方案 A commEmergencyStopFlag + 400ms 双停联动为最高安全优先级
  12B 视觉帧 AA55 0C 01 cx cy area XOR 0D + vision.c 四条加固
  旧 0x01~0x05 / 0x10(26B) 遥测零改；增量 0x30 CMD_VISUAL_APPROACH(0/1/2) +
  0x31 TELEMETRY_APPROACH(12B) + ★ 0x32 CMD_GIMBAL_MANUAL(5B，S7-06)
  ★ 0x32 只走 HC-12 绝不走 WiFi；急停/400ms/锁存/模式二运行/LOST 时拒收且不清急停标志
  ★ 0x32 角度字段名为 yaw_01deg/pitch_01deg 但实际 0.1°/LSB（与 0x05 一致），两端均 ×0.1
视觉运行态：MaixCAM-Pro maixpy-v4.12.5，v4 model_340099 + maixcam_yolo_uart_v4.py
  （无手静置 120 张三路分离，未见 test 18 组；v3 model_340040 与 v2 model_339564 秒级回退）；
  内置电池脱机自启 red_2027 与三条 MaixPy 排障保留。
WiFi FPV（仅观察链，三链隔离）：maixcam_yolo_uart_fpv.py 高优 YOLO+12B / 后台 MJPEG+HTTP :8080，
  单客户端单槽最新帧、无客户端零编码、串口优先四级降级(25/22/18)；实测 640×360、10s 均值
  15.55fps、带宽 3.44Mbps、端到端 ≤150.1ms、重连 144.9ms、control_over_wifi=false。
OLED：I2C1 400kHz，双页精简（页0 通信与安全 / 页1 视觉与云台，手动看路态 G:MAN），
  OLED_RefreshPage ~3ms + Gimbal_IsSafeForBlockingIO() + 3s 轮换，车端无 RPM/PWM/里程计。
云台跟随：follow.h KP=0.10 / KD=0.22、Yaw ±60°、Pitch ±45°、ARR_ACTIVE=9U(500步/s)、
  FOLLOW_PITCH_INHIBIT_EN=0；新增 FOLLOW_STATE_MANUAL_LOOK + PRIMASK 信箱
  Follow_SetManualTarget/ExitManualLook/IsManualLook；键盘 I/J/K/L 与 ↑↓←→ + C 回中 + F3 切换 +
  HUD 显示 MANUAL_LOOK/AUTO_FOLLOW；0x30=1 自动退出手动看路。
模式二 approach.h/.c：APPROACH_GUARDRAIL_CANDIDATE_EN=1（0≤vx≤0.25m/s、|omega|≤0.65rad/s、
  禁倒车），默认 0.20/0.50 保留在 #else + 独立备份 + 标签 s6-05-default-guardrail；
  死区 6.0°/9.0°、Slew 0.80/3.00、9/9 故障统一收口 Approach_ExecuteSafetyExit()，
  上电默认 GIMBAL_ONLY 不趋近。
HMI：TOOL\hmi_fpv 双线程 SerialLinkWorker + MjpegStreamWorker；0x30/0x31 + F1/F2 + fault=1~9；
  视频丢失 >1s 由 HMI 发 0x30=0 退出趋近（上位机监督，不替代 STM32 安全链）。
★ L1/L2 不改；不做实体发射机构，无未批准激光实现；激光后续独立小任务。
```

## 阶段 7 验收结果

```text
主线 S7-00 ✅ 基线冻结（36,715,514B + stage-06-final）
S7-01 ✅ L8 无手静置重训（v4 model_340099，18 组未见集，val_acc=0.909/loss=0.433）
S7-02 ✅ FPV 独立链路（中位 15.87fps、延迟 ≤145.1ms、三链隔离；10s 均值 14.67fps 待 S7-03 复核）
S7-03 ✅ 共存与强 EMI（★ 10s 均值 15.55fps 闭环、串口 31.2fps、四级降级真机触发验证）
S7-04 ✅ HMI 融合 0x30/0x31（双线程、故障显示、视频丢失 >1s 监督 0x30=0）
S7-05 ✅ 全车联合回归（Codex §九 11/11 全过，人类 18:14「整车都通过了，可以阶段收官了」）
S7-06 ✅ 附单键盘手动云台看路（4/4，0x32 协议增量与急停拒收实证，人类 21:25「ok全部好使！」）
定量口径说明：S7-01 离线 18 组批量对比脚本未跑、S7-03 W2/W3 未逐帧抄 OLED F/E/U 与丢包率，
  均按零编造原则如实标注「人类实车综合签收 + 自动化实测」，WorkBuddy 已审定接受。
```

## 已知限制与移交项（阶段 8 参考）

```text
L1 强 EMI E 偏高（接受现状，硬件封板）；L2 PITCH_ARRIVE_ERR_CNT=20 不改
L6 逆光已改善至 10/10（v4 融合原逆光样本）；L8 无手静置已由 v4 改善（极端场景可继续扩样本）
0x32 命名歧义：字段名 _01deg 实际 0.1°/LSB（两端一致），建议阶段 8 文档或后续重构时统一
PROJECT_OVERVIEW.md 当前仍写「阶段 7 已规划待批准」，须由 Codex 更新为阶段 7 完成 + 阶段 8 规划
P2 CMD_STOP/400ms 卷尺量化：仅当需要正式安全报告时另立
激光指示（1 GPIO）仍为后续独立小任务（上电默认关，CMD_STOP/目标丢失/通信超时均须关）
```

## 请 Codex 拍板/交付

```text
1. 阶段 7 阶段末总览验收 + 阶段 8（树莓派导航）正式规划（正式文档归你，按主工程约定路径）
2. 明确树莓派与 STM32/HC-12/USART3/WiFi 的职责边界：
   ★ 不得把 WiFi 或上位机放进实时控制/安全链；方案 A 与 9/9 故障退出必须继续由 STM32 独立执行
3. 更新 breathing\docs\PROJECT_OVERVIEW.md 阶段状态（阶段 7 完成含 S7-06、阶段 8 规划）与分工表
4. 确认最终冻结基线：15 个手动 .c 与 hex 103,932B @12-30 21:13:39，
   0x32 手动看路、0x25/0.65 候选护栏与 0.20/0.50 回退路径
```

## 细节指针

```text
本目录 ACCEPTANCE\STAGE_06.md（§3~§8 阶段 7 全量实测与收口结论）
本目录 DISPATCHES\STAGE_06\S7_00~S7_06_*.md（全部派单与可复制提示词）
本目录 AI_SYNC.md（§1 现状 / §2 状态快照 / §5 清单 / §6 广播）
主工程 breath\AI_COLLAB\PLAN_STAGE_07.md（阶段 7 正式规划与 §九 验收总表）
主工程 backups\stage-06-final_2026-12-30.zip、s6-05-default-020-050_2026-12-30.zip
主工程 TOOL\yolo_model\MODEL_LEDGER.md、TOOL\hmi_fpv\（FPV HMI 与 0x32 键位）
```
