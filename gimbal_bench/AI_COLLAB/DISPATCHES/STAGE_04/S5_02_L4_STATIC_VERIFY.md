# 派单 S5-02 — L4 静态补测（YOLO 切换后第一道实车门禁）

> 派单：WorkBuddy ｜ 执行：反重力（带用户实测）｜ 人类 2026-12-28 15:58 已批准阶段 5
> 权威规划：`D:\stm32\stm32f4\breath\AI_COLLAB\PLAN_STAGE_05.md`（§四 S5-02）
> 状态：**已派发（反重力持实测记录锁）**

---

## 1. 分工与性质

```text
★ 本单是【纯实测单】：零代码改动、零模型改动、零硬件整改、零 .ioc 改动。
人类：亲手实车操作、抄录 OLED 读数与现象、确认安全；反重力：出分步测试指南、
      判断现象是否通过、整理实测数据；WorkBuddy 核对收口并派 S5-03（OLED 精简）。
★ 称呼统一「反重力」，不写 Argon / Argon4。
```

## 2. 前置与冻结基线

```text
S5-01 ✅ 核心交付签收（12-29）：MaixCAM Pro NPU YOLO（MaixHub 自训练 red 类，
  model_339564.mud/.cvimodel）已部署，TOOL\maixcam_yolo_uart.py 运行态，
  12B 帧与 STM32 零改动；MaixCAM GND 已复接，12V 独立供电消除 TIMOUT。
人类实车反馈：「不会出现 timeout 现象」「现在挺丝滑的」「目前视觉跟云台差不多了」。
冻结：breathing\ 全部源码/.ioc/hex（12-28 15:21:45）、旧色块脚本、YOLO 脚本与模型、
      L1（强 EMI E 偏高接受现状）、L2（PITCH_ARRIVE_ERR_CNT=20）、全部安全常量。
```

## 3. 必测项与记录口径（Codex §四 S5-02 原文 + S5-01 顺延定量项）

### W1 — 静态四方向收敛残差与时间（Yaw/Pitch）

```text
色块（红色「2027」牌）依次放画面 右 / 左 / 上 / 下（竖屏 90°：dx=cy-120、dy=cx-160），
每方向记录：
  起始 CX/CY → 目标角 YT/PT → 到位后 CURR 角 → 实时 CX/CY → 残余像素误差
  → 收敛时间(约值) → 是否无明显 10Hz 顿挫
★ 必须四方向读数完整，不许用「差不多」「挺好」代替数值；客观记录，不达标就如实报。
```

### W2 — NO_TGT 专项

```text
遮挡目标（或移出检测区）→ 记录 OLED 状态（NO_TGT）、双轴是否锁停当前位（不回中位、
不甩动）、NO_TGT 持续期间 CX/CY/A 读数；恢复目标后记录是否自动续跟、恢复耗时。
```

### W3 — >500ms TIMEOUT 专项

```text
停发 YOLO 脚本 / 断串口 >500ms → 记录 OLED 状态（TIMOUT）、双轴锁停当前位；
恢复发帧后记录自动恢复 OK 与续跟表现。
```

### W4 — GIMBAL_LOST 专项

```text
★ 安全优先、断电操作：若人类愿意配合，可在断电状态下轻拔 Pitch 编码器一根信号线，
  上电发小幅目标复现 PS:LOST（锁死不补发、EN 保持高电平不下坠），随即断电插回复测 OK。
★ 若人类不愿再动线束：不得强求拆装，如实标注「YOLO 下未复现，沿用 F02/F03/G03B
  已实车验证的 GIMBAL_LOST 结论」，由 WorkBuddy 判定门禁是否接受，禁止编造读数。
```

### W5 — 视觉目标丢失后的安全锁停联动

```text
NO_TGT / TIMEOUT 期间：确认 Follow_Update 不续跟、不回中位；
若顺手验证 CMD_STOP（空格急停）与 400ms 断链：确认方案 A 双停联动仍生效（底盘+云台同时锁停）。
```

### W6 — 多光照 F/E/U 定量（S5-01 顺延）

```text
亮灯 / 阴影 / 背光三种光照下测同一「2027」红牌，每种各抄录 OLED：
  F（帧率）、E（错帧）、U（硬件错）、CX/CY/A 与检测是否稳定。
与 L1 基线（F04 只动云台 E:999 / 地上跑 E:102）对照，只记录不整改。
```

### W7 — 30s 连续跟踪 Pitch 抬头观察（L3 验证）

```text
连续跟踪 30s，观察 Pitch 偶发抬头抽搐是否复现；
若复现，记录发生时刻、PT/PC/PE/PS 与 CX/CY/A；未复现则如实记「30s 未复现」。
```

### W8 — 底盘与满载零回归（复测确认）

```text
底盘 1ms PID / IMU / 里程计 / HC-12 / 400ms 断链停车、12V 满载不复位、
MaixCAM 不掉电、D36A 不过热 —— 人类确认无回归。
```

## 4. 门禁（Codex §四 S5-02 原文）

```text
- [ ] 四方向读数完整
- [ ] NO_TGT / TIMOUT 数值和状态可观察
- [ ] GIMBAL_LOST 能锁死并保持安全（或按 W4 如实标注沿用基线）
- [ ] YOLO 下 Pitch 异常抬头不复现或有明确记录
- [ ] 现有双轴跟随和安全逻辑不回退
★ 未通过不得进入 S5-03（OLED 精简）与 S5-04（模式二视觉自主趋近）。
```

## 5. 允许 / 禁止

```text
允许写：实测数据回传（由 WorkBuddy 归档入 AI_COLLAB\ACCEPTANCE\STAGE_04.md）；
        如需本地留档，仅可追加 D:\stm32\stm32f4\breath\TOOL\ 下的纯文本实测记录文件
禁止改：breathing\ 全部源码/.ioc/hex、TOOL\maixcam_yolo_uart.py、TOOL\maixcam_blob_uart_v5_f04.py、
        YOLO 模型与阈值、P1 优先级、全部安全常量、任何硬件接线与整改、沙盒任何文件
```

## 6. 回传要求

```text
W1~W8 逐项实测数值/现象（不代填、不推测）；明确结论：S5-02 门禁是否全过、
是否可派 S5-03；遗留问题如实列出。
```

## 7. 可复制提示词（整段粘给反重力）

```
你是反重力。这是 RM 哨兵机器人项目【派单 S5-02：L4 静态补测 — YOLO 切换后第一道实车门禁】。
★ 本单是【纯实测单】：零代码改动、零模型/阈值改动、零硬件整改；只出测试指南、判断现象、
整理人类抄录的实测数据。
若你是新对话，先读 D:\stm32\stm32f4\breath\AI_COLLAB\PLAN_STAGE_05.md（§四 S5-02）与
D:\stm32\stm32f4\gimbal_bench\gimbal_bench\AI_COLLAB\ACCEPTANCE\STAGE_04.md 建立上下文。
项目全景：主工程 breathing（D:\stm32\stm32f4\breath\breathing）四轮底盘，阶段 4 已正式收口；
阶段 5 已批准启动，S5-01（MaixCAM Pro NPU YOLO 自训练 red 模型、12B 帧与 STM32 零改动）
已核心交付签收。人类实车反馈「不会 timeout」「现在挺丝滑」「目前视觉跟云台差不多了」。
分工：人类亲手实测与抄录；你出分步指南与判断；WorkBuddy 核对收口并派 S5-03；
      称呼统一「反重力」，不写 Argon。

【冻结基线（严禁触碰）】
breathing\ 全部源码/.ioc/hex（12-28 15:21:45）、TOOL\maixcam_yolo_uart.py、
旧色块脚本 TOOL\maixcam_blob_uart_v5_f04.py、YOLO 模型与阈值、
12B 帧 AA55 0C 01 cx cy area XOR 0D、P1 优先级 1/2/3/4/5、
L1（强 EMI E 偏高接受现状）、L2（PITCH_ARRIVE_ERR_CNT=20）、全部安全常量。
竖屏 90° 映射：dx=cy-120、dy=cx-160。

【W1 静态四方向收敛残差与时间（Yaw/Pitch）】
红色「2027」牌依次放画面 右/左/上/下，每方向记录：
起始 CX/CY → 目标角 YT/PT → 到位 CURR 角 → 实时 CX/CY → 残余像素误差 →
收敛时间(约值) → 是否无明显 10Hz 顿挫。四方向读数必须完整，不许用「差不多」代替数值。

【W2 NO_TGT 专项】
遮挡目标 → 记录 OLED 状态、双轴是否锁停当前位(不回中位/不甩动)、CX/CY/A；
恢复目标后记录自动续跟与恢复耗时。

【W3 >500ms TIMEOUT 专项】
停发 YOLO 脚本 / 断串口 >500ms → 记录 OLED TIMOUT 与双轴锁停；恢复后记录自动恢复 OK 与续跟。

【W4 GIMBAL_LOST 专项（安全优先）】
若人类愿意配合：断电状态下轻拔 Pitch 编码器一根信号线，上电发小幅目标复现 PS:LOST
（锁死不补发、EN 常高不下坠），随即断电插回复测 OK。
★ 若人类不愿动线束：不得强求拆装，如实标注「YOLO 下未复现，沿用 F02/F03/G03B 已验证结论」，
由 WorkBuddy 判定，禁止编造读数。

【W5 视觉目标丢失后的安全锁停联动】
NO_TGT / TIMEOUT 期间确认 Follow_Update 不续跟、不回中位；
顺手验证 CMD_STOP 与 400ms 断链：方案 A 双停联动仍生效（底盘+云台同时锁停）。

【W6 多光照 F/E/U 定量（S5-01 顺延）】
亮灯 / 阴影 / 背光三种光照测同一红牌，各抄录 OLED F/E/U 与 CX/CY/A、检测稳定性；
与 L1 基线（F04 只动云台 E:999 / 地上跑 E:102）对照，只记录不整改。

【W7 30s 连续跟踪 Pitch 抬头观察（L3 验证）】
连续跟踪 30s，观察 Pitch 偶发抬头抽搐是否复现；复现则记时刻、PT/PC/PE/PS 与 CX/CY/A，
未复现如实记「30s 未复现」。

【W8 底盘与满载零回归】
底盘 1ms PID / IMU / 里程计 / HC-12 / 400ms 断链停车、12V 满载不复位、
MaixCAM 不掉电、D36A 不过热 —— 人类确认无回归。

【门禁（Codex §四 S5-02）】
四方向读数完整 / NO_TGT 与 TIMOUT 数值状态可观察 / GIMBAL_LOST 能锁死并保持安全(或按 W4
如实标注沿用基线) / YOLO 下 Pitch 异常抬头不复现或有明确记录 / 现有双轴跟随与安全逻辑不回退
★ 未通过不得进入 S5-03（OLED 精简）与 S5-04（模式二视觉自主趋近）。

【允许改】仅实测数据回传（WorkBuddy 归档）；如需本地留档仅可追加 TOOL\ 下纯文本实测记录
【禁止改】breathing\ 全部源码/.ioc/hex、maixcam_yolo_uart.py、旧色块脚本、YOLO 模型与阈值、
          P1 优先级、全部安全常量、任何硬件接线与整改、沙盒任何文件

【回传】W1~W8 逐项数值与现象（不代填、不推测）、门禁是否全过、是否可派 S5-03、遗留问题。
```
