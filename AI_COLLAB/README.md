# 协作文档索引 (AI_COLLAB)

> 这里是所有**协作过程文档**的统一位置。工程源码与正式文档仍在 Keil 工程目录，不要混放。
> 维护：WorkBuddy ｜ 建立：2026-11-20 ｜ 项目：RM 哨兵机器人四轮底盘

---

## 1. 目录约定

```text
项目根目录：D:\stm32\stm32f4\breath
Keil 工程目录：D:\stm32\stm32f4\breath\breathing
协作文档目录：D:\stm32\stm32f4\breath\AI_COLLAB  ← 本目录
```

## 2. 本目录结构

```text
AI_COLLAB\
├── README.md                          ← 本文件：索引与阅读顺序
├── BRIEF_FOR_CODEX.md                 ← Codex 决策速览卡（阶段末只读这一张）
├── PLAN_STAGE_02.md                   ← 阶段 2 正式规划 + WorkBuddy 拍板的 6 条细则
├── REVIEW_STAGE_03_PLAN.md            ← 阶段 3 规划审单意见 V1（3 必改 + 4 建议，全采纳）
├── REVIEW_STAGE_03_PLAN_V2.md         ← 阶段 3 规划审单意见 V2（1 真 bug + 2 说清项）
├── REVIEW_STAGE_04_PLAN.md            ← 阶段 4 规划审单（状态越权 + 2 处技术空白）
├── GIMBAL_HARDWARE_FACTS.md           ← 阶段 4 云台硬件事实（WHEELTEC 步进云台，源码查证）
├── GIMBAL_BENCH_TEST.md               ← 云台单线熟悉清单（人类台架测试，不碰工程）
├── GIMBAL_BENCH_PROJECT_PLAN.md       ← 云台独立工程方案（第二块 F407，隔离沙盒 + 融合路径）
├── GIMBAL_HANDOFF.md                  ← ★ 云台专项接手包（给新对话整段粘贴）
├── GIMBAL_PIN_PLAN.md                 ← ⛔ 已作废（旧假设：智能云台+7B串口）
├── GIMBAL_PIN_PLAN_V2.md              ← ★ 有效：按实物重写（D36A + GPIO 发脉冲）
├── VISION_MAIXCAM_INTERFACE.md        ← 视觉 MaixCAM Pro 接口（USART3 PC10/11，融合预留）
├── AI_SYNC.md                         ← 所有 AI 共用的状态同步板（第一入口）
├── AI_WORKLOG_WORKBUDDY.md            ← WorkBuddy 自己的工作流水
├── CHANGELOG.md                       ← 代码/文档改动历史（追加式）
├── DISPATCHES\                        ← 派单（按阶段分目录）
│   ├── STAGE_01\
│   │   ├── DISPATCH_01_ENCODER.md     ← 编码器测速夯实 + 里程计
│   │   ├── DISPATCH_02_PID_1MS.md     ← 1 ms 速度 PID（方案 A）
│   │   └── DISPATCH_03_TUNE_AND_TEST.md ← 开环标定 + KP/KI 整定 + 阶跃验收
│   ├── STAGE_02\
│   │   ├── S2_01_INTERFACE.md         ← 阶段 2 接口与数据结构（骨架）✅完成
│   │   ├── S2_02_KINEMATICS.md        ← 差速运动学 vx/omega→四轮RPM ✅完成
│   │   ├── S2_03_ODOMETRY.md          ← 整车里程计（累计距离→x/y/yaw）✅完成
│   │   ├── S2_04_IMU_FUSION.md        ← IMU 接入与 yaw 融合 ✅完成
│   │   ├── S2_05_CALIBRATION.md       ← 等效轮距/左右轮差异标定 ✅完成
│   │   ├── S2_06_HEADING_CONTROL.md   ← 航向闭环纠偏 ✅完成
│   │   └── S2_06B_HEADING_TUNE.md     ← 定点转向精度微调（2°→≤1°）✅完成
│   └── STAGE_03\
│       ├── S3_01_PROTOCOL.md          ← HC-12 协议与帧格式 ✅完成
│       ├── S3_01B_HC12_CONFIG.md      ← HC-12 模块配置 ✅完成
│       ├── S3_02_UART_COMM.md         ← USART1 收发 + 会话 + 强制停车 ✅完成
│       ├── S3_03_PYTHON_TOOL.md       ← Python + pyserial 上位机 ✅完成
│       ├── S3_03B_TIMEOUT_TUNE.md     ← 无线超时 200→400ms ✅完成
│       ├── S3_04_05_RETESTS.md        ← 阶段 2 遗留五项补测 ✅完成
│       ├── S3_DEMO_VISUAL_HMI.md      ← 参数化动作 API + 可视化上位机 v2 ✅完成
│       ├── S3_DEMO_V3_ENHANCE.md      ← v3 增强：梯形减速/WASD/双击地图/剧本 ✅完成
│   └── STAGE_04\
│       └── S4_01_HW_CONFIRM.md        ← 云台硬件现场确认 + USART6 架构变更（人类主导）
└── ACCEPTANCE\
    ├── STAGE_01.md                    ← 阶段 1 验收记录
    ├── STAGE_02.md                    ← 阶段 2 验收记录（收官）
    └── STAGE_03.md                    ← 阶段 3 验收记录（收官）
```

**阶段 2 开始后**：派单放 `DISPATCHES\STAGE_02\`，验收记录放 `ACCEPTANCE\STAGE_02.md`，依此类推。

**不在本目录的正式文档**（归 Codex 接 MiMo 维护）：

```text
breathing\docs\PROJECT_OVERVIEW.md     架构 / 阶段计划 / AI 分工 / 安全底线
breathing\docs\TASK_STAGE_01_PID.md    阶段 1 任务单
```

## 3. 新加入的 AI：从这里开始

```text
1. README.md（本文件）—— 搞清目录约定和分工
2. BRIEF_FOR_CODEX.md —— 若你是阶段末的 Codex，只读这一张即可决策（~60 行）
3. AI_SYNC.md —— 日常主力读 §3 协作流程 → §2 状态快照 → §4 文件锁 → §6 广播 → §7 待裁决
4. CHANGELOG.md —— 只看最后 2～3 个日期段，别读全文
5. breathing\docs\PROJECT_OVERVIEW.md 与当前阶段任务单
6. 若领派单：DISPATCHES\STAGE_xx\ 下对应派单全文
7. 再打开 Keil 工程里的实际源码
```

**省 token 原则**：每个文档末尾都给了「细节指针」，先读摘要/速览，需要时按指针跳到具体章节，**不要默认全文通读**。


## 4. 各文件职责（不重叠）

| 文件 | 写什么 | 谁能写 |
|---|---|---|
| `AI_SYNC.md` | **公共状态**：当前快照、文件锁、待办、广播、存疑 | §2 仅 WorkBuddy；其余按文件内 §0 规则 |
| `AI_WORKLOG_WORKBUDDY.md` | WorkBuddy 个人工作流水、判断、待办、交接 | 仅 WorkBuddy |
| `CHANGELOG.md` | 每次代码/文档改动的追加记录（日期+改了什么+涉及文件+是否动 CubeMX） | 产生改动的人追加 |
| `DISPATCHES\STAGE_xx\*.md` | 单张派单全文：目标、允许/禁止文件、当前状态、安全、验收、回传 | 仅 WorkBuddy 出派单 |
| `ACCEPTANCE\STAGE_xx.md` | 阶段验收记录：任务单对照、实测数据、遗留、移交结论 | WorkBuddy 整理，人类确认数据 |

**红线**：同一文件同一时间只能一个模型改；任务与报错一律从 WorkBuddy 起手；实车结论由人类确认。
