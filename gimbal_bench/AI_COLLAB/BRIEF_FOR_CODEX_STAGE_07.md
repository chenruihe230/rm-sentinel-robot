# Codex 决策速览卡 — 阶段 6 实现收口与阶段 7 规划移交（一页读完）

> 给 Codex 接 MiMo 的**必读文件**。阶段 6 末总览与后续规划看这张卡即可，细节按需跳读末尾指针。
> 更新：2026-12-30 16:25 ｜ 状态：**✅ 阶段 6 实现正式收口（Codex §七 11/11 全过），阶段 7 未启动**
> 维护：WorkBuddy ｜ 人类已完成全部实车签收与硬护栏二次确认

## 一句话

阶段 6 S6-00~S6-07 全串行闭环，11/11 门禁全过：MaixCAM 既有脱机自启确认、L6 逆光重训（10%→100%）、L7 中心慢摆治理、Yaw 跟随速度分步 417→500 步/秒、模式二死区 6°/9°、硬护栏经 9 项安全论证 + 人类双重批准启用 0.25/0.65 候选第一步（默认 0.20/0.50 一键回退）。最终 hex 101,240B @12-30 16:05:35。请做阶段 6 阶段末总览验收与阶段 7 规划（正式文档归你维护）。

## 冻结基线（已交付，后续不得推翻）

```text
工程：D:\stm32\stm32f4\breath\breathing（主工程，阶段 4 融合 + 阶段 5 + 阶段 6 全部完成）
分工：反重力 = 带用户写代码出效果；WorkBuddy = 派单+规划+指挥+收口；
      Codex 接 MiMo = 阶段末总览与正式规划（正式文档归你）；
      人类 = 拍板/接线/CubeMX/编译下载/实车签收。★ 称呼统一「反重力」，不写 Argon。
15 个手动 .c；hex 101,240B / axf 1,101,956B @12-30 16:05:35；0 Error/0 Warning；
阶段 6 全程源码变动仅 3 个文件：follow.h(S6-03/04)、gimbal.c(S6-04)、approach.h(S6-05/06)。

硬件/协议（零改）：
  .ioc、P1 优先级 TIM6/7=1 > EXTI0/1=2 > SysTick=3 > USART3/DMA=4 > USART1=5
  底盘 1ms PID / IMU(I2C2) / 里程计 / HC-12 CH002/9600/半双工轮询 400ms 超时
  方案 A commEmergencyStopFlag + 400ms 双停联动为最高安全优先级
  12B 视觉帧 AA55 0C 01 cx cy area XOR 0D + vision.c 四条加固
  旧 0x01~0x05 / 0x10(26B) 遥测零改；0x30 CMD_VISUAL_APPROACH(0/1/2) +
  0x31 TELEMETRY_APPROACH(12B LE)
视觉运行态（v3）：MaixCAM-Pro maixpy-v4.12.5，TOOL\yolo_model\v3\model_340040.mud/.cvimodel，
  配套 TOOL\yolo_model\v3\maixcam_yolo_uart_v3.py（12B 帧与三条排障逐字沿用）；
  竖屏 90° 物理坐标对齐；旧 model_339564 + TOOL\maixcam_yolo_uart.py 零改可一键回退；
  MaixCAM 内置电池脱机自启应用 red_2027 已确认可靠。
OLED：I2C1 400kHz，双页精简（页0 通信与安全 / 页1 视觉与云台），
  OLED_RefreshPage ~3ms + Gimbal_IsSafeForBlockingIO() + 3s 轮换，车端无 RPM/PWM/里程计。
云台跟随现行参数：follow.h KP_YAW/PITCH=0.10 / KD=0.22（S6-03 治理中心慢摆），
  FOLLOW_MAX_YAW_DEG=60.0（S6-04 裁定不外扩）、FOLLOW_MAX_PITCH_DEG=45.0（人类指令收紧，回退 60），
  gimbal.c GIMBAL_FOLLOW_ARR_ACTIVE=9U（500 步/秒，gimbal.h ARR_FOLLOW=11U 保留回退）；
  L2 PITCH_ARRIVE_ERR_CNT=20 不改。
模式二 approach.h/.c：唯一底盘入口 Chassis_SetVelocity(vx, omega)，严格禁倒车；
  ★ 现行硬护栏 APPROACH_GUARDRAIL_CANDIDATE_EN=1（S6-06 W3 经 9 项安全论证 +
  人类 15:59 单独批准 + 16:14 二次确认）：0 ≤ vx ≤ 0.25 m/s、|omega| ≤ 0.65 rad/s；
  默认 0.20/0.50 完整保留在 #else + 独立备份 hex/zip + Git 标签 s6-05-default-guardrail。
  死区 6.0°/9.0°；SlewVx=0.80 m/s²、SlewOmega=3.00 rad/s² 不放宽；
  Omega0.65·0.14 / Align·Lose18°·24° / VxCruise·Crawl0.25·0.11 /
  Area6000·11000·8800 / NO_TGT_EXIT_MS8000；
  9/9 故障统一收口 Approach_ExecuteSafetyExit()（Chassis_ForceStop +
  Gimbal_SafeHoldCurrent + 退出趋近 + 锁存 0x31 fault=1~9 + 不自动重进）；
  上电默认 GIMBAL_ONLY 不趋近，仅人工 0x30=1 进入。
★ 不做：不做实体发射机构，无未批准激光实现；激光后续独立小任务。
```

## 阶段 6 验收结果（Codex §七 11/11 全过）

```text
S6-00 ✅ 阶段 5 基线冻结备份（39,064,102B CRC0 + 标签 stage-05-final）
S6-01 ✅ MaixCAM 既有脱机自启确认（不新增自启开发，零改动）
S6-02 ✅ L6 逆光数据 40 张 + YOLO 重训（10 张未见逆光图 10%→100%，推理 22.9 vs 22.5ms）
S6-03 ✅ L7 中心慢摆治理（KP 0.16→0.10 / KD 0.08→0.22，根因视频逐帧确凿）
S6-04 ✅ Yaw 限幅/速度分步（Yaw 维持 ±60°，ARR_ACTIVE 11→10→9U，Pitch 软限 45°）
S6-05 ✅ 模式二死区 3.5°/5.5°→6.0°/9.0°（Wake>Dead，硬护栏当时零改）
S6-06 ✅ 硬护栏 9 项安全论证 + 人类双重批准 + 0.25/0.65 独立可回退候选版
S6-07 ✅ 全车联合回归与阶段 6 验收（11/11 全过，满载 12V 与 9/9 安全复测通过）
定量口径说明：CMD_STOP / 400ms 断链停止距离未用卷尺单量厘米数（人类定性「滑的肯定不多」），
  AREA_STOP 实测约 20+cm 稳停未碰目标，论证保守上界 6cm/17cm；
  S6-07 全车联合为综合签收，未逐项抄录 OLED/上位机数值；按零编造原则如实标注，WorkBuddy 已审定接受。
```

## 已知限制与新需求（移交 Codex 定夺）

```text
L1（已接受，硬件封板）：强 EMI 错帧 E 偏高；恢复 MaixCAM GND 后稳定 E:0，不排查硬件
L2（已接受，不改）：PITCH_ARRIVE_ERR_CNT = 20 cnt (1.8°)
L6（本阶段已改善）：逆光 10%→100%；强逆光极端场景仍可继续扩样本
L8（新登记，待评估）：v3 model_340040 对「红牌无手单独静置桌面」易漏检
  （训练样本几乎全为手持，模型学到「手+红牌」伴随特征）→ 可补拍无手静置样本重训
阶段 7 新需求（人类 12-30 提出）：将 TOOL/hmi_fpv 的 WiFi FPV 实时图传与现有
  模式二 0x30/0x31 + YOLO v3 融合（须先明确带宽/延迟/EMI 与视觉串口共存方案）
安全量化备选（非阻塞）：若未来需正式安全报告，单独安排 CMD_STOP/400ms 卷尺量化
激光指示（1 GPIO）仍为后续独立小任务（上电默认关，CMD_STOP/目标丢失/通信超时均须关）
★ 任何进一步放宽模式二硬护栏须重新安全论证并经人类单独批准
```

## 请 Codex 拍板/交付

```text
1. 阶段 6 阶段末总览验收 + 阶段 7 正式规划（正式文档归你，按主工程约定路径）
2. 定夺 L8（无手静置重训）与 WiFi FPV 融合需求的优先级、技术路线与分批门禁
3. 更新 breathing\docs\PROJECT_OVERVIEW.md 阶段状态（阶段 6 完成、阶段 7 规划）
4. 确认最终冻结基线：15 个手动 .c 与 hex 101,240B @12-30 16:05:35，
   现行 0.25/0.65 候选硬护栏与默认 0.20/0.50 一键回退路径
```

## 细节指针

```text
本目录 ACCEPTANCE\STAGE_05.md（§3~§11 阶段 6 全量实测与收口结论）
本目录 DISPATCHES\STAGE_05\S6_00~S6_07_*.md（全部派单与可复制提示词）
本目录 AI_SYNC.md（§1 现状 / §2 状态快照 / §5 清单 / §6 广播）
主工程 breath\AI_COLLAB\PLAN_STAGE_06.md（阶段 6 正式规划与 §七 验收总表）
主工程 breath\AI_COLLAB\S6_06_GUARDRAIL_SAFETY_CASE.md（9 项硬护栏安全论证）
主工程 backups\s6-05-default-020-050\（默认 0.20/0.50 版 hex 与标签 s6-05-default-guardrail）
主工程 TOOL\yolo_model\MODEL_LEDGER.md（数据集/模型版本台账）
```
