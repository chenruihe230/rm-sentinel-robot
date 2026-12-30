# 云台沙盒协作文档索引 (AI_COLLAB)

> 所有**协作过程文档**的统一位置。工程源码在 Keil 工程目录，方案权威文档在主工程 `breath\AI_COLLAB\`，不混放、不复制副本。
> 维护：WorkBuddy ｜ 建立：2026-12-05 ｜ 项目：二维云台 + 视觉沙盒（第二块 F407VET6）

---

## 1. 分工（2026-12-05 20:41 用户裁定）

```text
反重力：直接带用户上手写代码、出效果（代码实操、分步引导）
WorkBuddy（本对话）：派单 + 任务规划 + 当反重力的指挥
  → 拆任务、定验收、出可粘贴提示词、核对回传、整理记录
用户：硬件接线 / CubeMX 点选亲手来；编译、下载、实车验证、放行
主工程 breathing：全程零改动，所有实验在本沙盒
```

## 2. 目录约定

```text
沙盒根：        D:\stm32\stm32f4\gimbal_bench
Keil 工程：     D:\stm32\stm32f4\gimbal_bench\gimbal_bench
协作文档：      ...\gimbal_bench\AI_COLLAB  ← 本目录
实测数据：      ...\gimbal_bench\实测记录.md
方案权威文档：  D:\stm32\stm32f4\breath\AI_COLLAB\（见下）
```

## 3. 本目录结构

```text
AI_COLLAB\
├── README.md                       ← 本文件：索引与阅读顺序
├── BRIEF_FOR_CODEX_STAGE_04.md     ← ★ Codex 阶段 4 决策速览卡（已交付，规划见主工程 PLAN_STAGE_04.md）
├── BRIEF_FOR_CODEX_STAGE_05.md     ← Codex 阶段 5 移交速览卡（L1~L4 + 三项需求，一页读完）
├── BRIEF_FOR_CODEX_STAGE_06.md     ← Codex 阶段 6 移交速览卡（阶段 5 收口 10/10 + 后续调优，一页读完）
├── BRIEF_FOR_CODEX_STAGE_07.md     ← Codex 阶段 7 移交速览卡（阶段 6 收口 11/11 + L8/WiFi FPV，一页读完）
├── BRIEF_FOR_CODEX_STAGE_08.md     ← ★ Codex 阶段 8 移交速览卡（阶段 7 全部收口 + 0x32 手动看路，一页读完）
├── AI_SYNC.md                      ← 状态同步板（第一入口：当前状态/文件锁/广播）
├── AI_WORKLOG_WORKBUDDY.md         ← WorkBuddy 工作流水
├── CHANGELOG.md                    ← 代码/文档改动历史（追加式）
├── DISPATCHES\
│   ├── STAGE_01\
│   │   ├── G01_ENCODER_VERIFY.md   ← 派单 G01：真编码器接线与读数验证 ✅完成
│   │   ├── G02_YAW_CLOSED_LOOP.md  ← 派单 G02：Yaw 单轴位置闭环 ✅完成
│   │   ├── G03_PITCH_AXIS.md       ← 派单 G03：Pitch 轴驱动 + 反馈/钳位 ✅完成
│   │   └── G03B_TIM_PULSE.md       ← 派单 G03B：TIM6/7 中断发脉冲 + 变速平滑 ✅完成
│   ├── STAGE_02\
│   │   ├── G04_VISION_LINK.md      ← 派单 G04：视觉链路 + 色块坐标上屏 ✅完成
│   │   └── G05_VISION_FOLLOW.md    ← 派单 G05：双轴视觉色块跟随闭环 ✅完成
│   └── STAGE_03\
│       ├── F01_FUSION_AUDIT.md     ← 派单 F01：主工程融合前清点 ✅完成
│       ├── F02_FUSION_STEP1.md     ← 派单 F02：正式融合 Step 1 底盘+双轴 ✅完成
│       ├── F03_FUSION_STEP2.md     ← 派单 F03：正式融合 Step 2 视觉链路 ✅完成
│       ├── F04_FUSION_STEP3.md     ← 派单 F04：正式融合 Step 3 跟随+满载 🟡有条件通过
│       └── F05_EMI_PITCH_CLEANUP.md← 派单 F05 v2：软件侧轻量收口 + 补测 ✅交付收口
│   └── STAGE_04\
│       ├── S5_01_YOLO_FRONTEND.md  ← 派单 S5-01：MaixCAM NPU YOLO 前端 ✅核心交付签收
│       ├── S5_02_L4_STATIC_VERIFY.md← 派单 S5-02：L4 静态补测 ✅通过
│       ├── S5_02B_PINH_FIX.md      ← 派单 S5-02B：P_INH 禁用 + 上方向复测 ✅通过
│       ├── S5_03_OLED_SIMPLIFY.md  ← 派单 S5-03：OLED 双页精简 ✅通过
│       ├── S5_04_VISUAL_APPROACH.md← 派单 S5-04：模式二视觉自主趋近 ✅通过（P2）
│       ├── S5_05_FAULT_INJECTION.md← 派单 S5-05：安全联动与故障注入压测 ✅通过
│       └── S5_06_FINAL_REGRESSION.md← 派单 S5-06：全车联合回归与阶段 5 验收 ✅通过（收官单）
│   └── STAGE_05\
│       ├── S6_00_BASELINE_BACKUP.md ← 派单 S6-00：基线冻结与批准 ✅通过
│       ├── S6_01_MAIXCAM_AUTOBOOT.md← 派单 S6-01：MaixCAM 既有自启确认回归 ✅通过
│       ├── S6_02_BACKLIGHT_YOLO.md  ← 派单 S6-02：L6 逆光数据与 YOLO 重训 ✅通过
│       ├── S6_03_YAW_WOBBLE.md      ← 派单 S6-03：L7 中心 Yaw 慢摆治理 ✅通过
│       ├── S6_04_YAW_LIMIT_SPEED.md ← 派单 S6-04：Yaw 限幅/速度分步优化 ✅通过
│       ├── S6_05_APPROACH_DEADZONE.md←派单 S6-05：模式二死区优化 ✅通过
│       ├── S6_06_GUARDRAIL_SAFETY.md← 派单 S6-06：硬护栏论证+候选版 ✅通过（0.25/0.65 候选，默认一键回退）
│       └── S6_07_FINAL_REGRESSION.md← 派单 S6-07：全车联合回归与阶段 6 验收 ✅通过（收官单）
│   └── STAGE_06\
│       ├── S7_00_BASELINE_FREEZE.md← 派单 S7-00：基线冻结与批准 ✅通过
│       ├── S7_01_L8_RETRAIN.md     ← 派单 S7-01：L8 无手静置数据与 YOLO 重训 ✅通过（v4 model_340099）
│       ├── S7_02_FPV_LINK.md       ← 派单 S7-02：FPV 独立链路/带宽/延迟 ✅通过
│       ├── S7_03_COEXIST_EMI.md    ← 派单 S7-03：FPV/YOLO/视觉串口共存与 EMI ✅通过
│       ├── S7_04_HMI_FUSION.md     ← 派单 S7-04：HMI 融合模式二 0x30/0x31 ✅通过
│       ├── S7_05_FINAL_REGRESSION.md←派单 S7-05：全车联合回归与阶段 7 验收 ✅通过（主线收官）
│       └── S7_06_GIMBAL_MANUAL_LOOK.md←阶段 7 附单 S7-06：键盘手动云台看路 ✅通过（4/4）
├── FUSION_PRECHECK.md              ← ★ 融合前核对清单（B1~B4 阻塞项与整改清单）
└── ACCEPTANCE\
    ├── STAGE_01.md                 ← 阶段 1 验收记录（✅G01/G02/G03/G03B 全通过）
    ├── STAGE_02.md                 ← 阶段 2 验收记录（✅G04/G05 通过）
    ├── STAGE_03.md                 ← 阶段 3 验收记录（✅阶段 4 带已知限制正式收口）
    ├── STAGE_04.md                 ← 阶段 5 验收记录（✅S5-01~06 全过，阶段 5 正式收口）
    ├── STAGE_05.md                 ← 阶段 6 验收记录（✅S6-00~S6-07 全通过，11/11 正式收口）
    └── STAGE_06.md                 ← 阶段 7 验收记录（✅主线 11/11 + 附单 4/4，全部收口）
```

## 4. 方案权威文档（不在本目录，去主工程看）

| 文件 | 内容 | 状态 |
|---|---|---|
| `breath\AI_COLLAB\GIMBAL_PIN_PLAN_V2.md` | 引脚方案权威版：两轴 6 脚、编码器 TIM8+EXTI、视觉串口、§10.1 视觉整合 | ✅ 有效 |
| `breath\AI_COLLAB\PLAN_STAGE_06.md` | 阶段 6 正式规划：阶段 5 总览验收 + S6-00~07 门禁与验收总表 | ✅ 已执行收口 |
| `breath\AI_COLLAB\PLAN_STAGE_07.md` | 阶段 7 正式规划：P0 L8 / P1 FPV 共存与 HMI / P2 卷尺量化，S7-00~05 门禁与三链隔离 | ✅ 有效（已批准启动） |
| `breath\AI_COLLAB\S6_06_GUARDRAIL_SAFETY_CASE.md` | S6-06 硬护栏 9 项安全论证与 5 条强制安全条件 | ✅ 有效（W2 单独批准 + W3 通过 + 人类二次确认） |
| `breath\AI_COLLAB\PLAN_STAGE_05.md` | 阶段 5 正式规划：P0 YOLO / P1 OLED / P2 趋近，S5-01~06 与门禁 | ✅ 已执行收口 |
| `breath\AI_COLLAB\PLAN_STAGE_04.md` | 阶段 4 正式融合规划：B1/B2/B3 拍板与 Step 0~3 | ✅ 已执行收口 |
| `breath\AI_COLLAB\VISION_MAIXCAM_INTERFACE.md` | MaixCAM Pro 接口：硬件、接线、协议、§8/§9 定夺 | ✅ 有效 |
| `breath\AI_COLLAB\GIMBAL_HARDWARE_FACTS.md` | 硬件参数部分有效；核心结论部分已作废 | ⚠️ 部分 |
| `breath\AI_COLLAB\GIMBAL_PIN_PLAN.md` | 旧假设"智能云台+7B串口" | ⛔ 作废 |
| `breath\AI_COLLAB\GIMBAL_HANDOFF.md` | 接手包已过期（11-30 版本） | ⛔ 作废 |

> 本目录只放**协作过程文档**（派单/验收/流水/同步）；方案变更改主工程的权威文档，别在这里复制副本——副本会过期。

## 5. 新加入的 AI：从这里开始

```text
1. README.md（本文件）—— 目录约定与分工
2. AI_SYNC.md —— 读 §2 状态快照 → §4 文件锁 → §6 广播 → §7 待确认
3. CHANGELOG.md —— 只看最后 2~3 个日期段
4. 若领派单：DISPATCHES\STAGE_01~04\ 下对应派单全文 + 末尾「可复制提示词」
5. 实测数据：Keil 工程根\实测记录.md
6. 方案权威文档：主工程 AI_COLLAB 的有效文档（见 §4）
7. 再打开 Keil 工程里的实际源码
```

**省 token 原则**：先读摘要/速览，需要时按指针跳到具体章节，不要默认全文通读。

## 6. 各文件职责（不重叠）

| 文件 | 写什么 | 谁能写 |
|---|---|---|
| `AI_SYNC.md` | 公共状态：快照、文件锁、广播、待确认 | §2/§4/§6 仅 WorkBuddy；其余按文件内规则 |
| `AI_WORKLOG_WORKBUDDY.md` | WorkBuddy 工作流水、判断、待办 | 仅 WorkBuddy |
| `CHANGELOG.md` | 每次代码/文档改动的追加记录 | 产生改动的人追加 |
| `DISPATCHES\STAGE_01\*.md` | 单张派单全文 + 可复制提示词 | 仅 WorkBuddy 出派单 |
| `ACCEPTANCE\STAGE_01.md` | 阶段验收记录：对照、实测、遗留、移交 | WorkBuddy 整理，用户确认数据 |

**红线**：同一文件同一时间只能一个模型改；任务与报错一律从 WorkBuddy 起手；实车结论由用户实测确认，模型推测不写成实测。
