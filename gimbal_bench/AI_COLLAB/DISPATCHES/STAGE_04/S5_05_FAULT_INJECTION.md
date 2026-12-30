# 派单 S5-05 — 模式二安全联动与故障注入专项压测

> 派单：WorkBuddy ｜ 执行：反重力（出测试指南、判断现象、整理数据）｜ 人类实车注入与签收
> 2026-12-29 12:10 ｜ 前置：S5-04 ✅ 通过（两轮实车标定完成）
> 状态：**已派发（反重力持实测记录锁）**

---

## 1. 性质与硬范围（纯压测单）

```text
★ 本单不新增功能、不修改任何代码/参数/护栏/阈值/协议/硬件；只做故障注入与安全联动压测。
★ 若压测暴露真 bug：只回报证据链（复现步骤、OLED/0x31/RPM 读数、日志），
  由 WorkBuddy 裁决是否另开补丁单，本单严禁擅自改代码调参掩盖问题。
★ 测试条件：空旷地面 + 人工监护 + 随时可用上位机空格急停与硬件断电；
  每次注入前确认周边无人无障碍；★ 禁止为测试放宽 0.20 m/s / 0.50 rad/s 硬护栏。
```

## 2. 冻结基线（S5-04 已交付）

```text
15 个手动 .c；hex 101,346B @2026-12-29 11:54:57；0 Error/0 Warning。
模式：0=MANUAL / 1=GIMBAL_ONLY(上电默认不趋近) / 2=VISUAL_APPROACH(仅人工 0x30=1 进入)。
0x30(1B)：0=退出、1=进入、2=纯查询 0x31；0x31(12B LE) 含 mode/state/fault/flags/
  yaw_err_001deg/target_area/vx_cmd_mmps/omega_cmd_mradps；0x10(26B) 旧遥测零改。
实车定型参数：YawSign +1 / KpYaw 1.35 / OmegaMax 0.50、Min 0.14 / Dead·Wake 3.5°·5.5° /
  Align·Lose 18°·24° / VxCruise 0.20、Crawl 0.11 / AreaSlow·Stop·Resume 6000·11000·8800 /
  SlewVx·Omega 0.80 m/s²·3.00 rad/s² / NO_TGT_EXIT_MS 8000。
统一安全动作（9 项强制退出链）：Chassis_ForceStop() + Gimbal_SafeHoldCurrent() +
  退出 MODE_VISUAL_APPROACH + 锁存故障码(0x31) + 不自动重进；方案 A 最高优先级。
```

## 3. 压测矩阵（逐条记录，不许填「差不多」）

### W1 — 单故障注入（每一项从 `0x30=1` 进入趋近后注入）

```text
1. CMD_STOP（上位机空格急停）
2. HC-12 >400ms 断链（关上位机 / 拔通信）
3. 视觉 TIMEOUT（停发 YOLO 脚本 >500ms）
4. 持续 NO_TGT（遮挡 >8s；同时核对前 8s 原地零速停等、满 8s 退出）
5. GIMBAL_LOST：不强求拆编码器线；按 S5-02 规则如实标注沿用 F02/G03B 真机实证，
   并代码审查 Approach_IsGimbalHealthy() 在两轴 LOST 时返回 0、退出链调用双停
6. IMU 不可用（代码审查 + 若现场可安全复现则实测；不可复现如实标注）
7. 云台或底盘故障（代码审查 + 0x31 fault 码核对）
8. 目标角度/面积越界（超阈值注入）
9. 人工接管（WASD / 动作指令）

每项记录：注入前 vx/omega/area → 注入后双停耗时(约值) → 0x31 mode/state/fault →
  上位机四轮 RPM 是否归 0 → Pitch 是否保持不下坠 → 是否自动重进 →
  恢复条件后是否仍需人工再次发 0x30=1。
```

### W2 — 组合与边界故障

```text
- 趋近中同时 CMD_STOP + 400ms 断链（方案 A 优先级确认）
- 目标短暂丢失又恢复：<8s 原地零速停等后恢复 vs >8s 退出后恢复（绝不自动重进）
- Yaw 偏角反复越过对准阈值 18°/24°：确认未对准时 vx=0、无倒车
- 面积滞回边界 6000 / 11000 / 8800 附近反复抖动：确认无反复启停震荡
- 0x31 遥测持续校验：vx ≥ 0、vx ≤ 0.20、|omega| ≤ 0.50、斜率不超限
- 4Hz 0x30=2 纯查询：确认不打断动作、不改模式、不自动重进
```

### W3 — 恢复语义与安全锁存

```text
- 任一退出后 Approach_IsSafetyLatched() 与 Follow_SetSafetyHold() 联动状态核对
- 视觉/通信恢复后保持锁停，直到人工明确 0x30=1 才允许再次进入
- 退出后 EN1/EN2 常高、Pitch 不下坠、GIMBAL_LOST 未被强行解锁补发
- 硬件断电再上电：默认 GIMBAL_ONLY 不趋近
```

### W4 — 零回归核对

```text
方案 A、1ms PID、IMU、里程计、HC-12 旧 0x01~0x05/0x10(26B) 遥测、
OLED 双页（MODE:APPROACH / SAFE:HOLD）、YOLO F≈38~40 E0 U0、四方向跟随、
30s 连续跟踪 Pitch 抬头不复现。
```

## 4. 允许 / 禁止

```text
允许写：实测数据回传（由 WorkBuddy 归档入 ACCEPTANCE\STAGE_04.md）
禁止改：任何源码/参数/护栏/协议/配置/硬件/模型/上位机、沙盒任何文件
```

## 5. 可复制提示词（整段粘给反重力）

```
你是反重力。这是 RM 哨兵机器人项目【派单 S5-05：模式二安全联动与故障注入专项压测】。
★ 本单是【纯压测单】：不新增功能、不改任何代码/参数/护栏/阈值/协议/硬件；只做故障注入、
判断现象、整理人类抄录的实测数据。若暴露真 bug，只回报证据链由 WorkBuddy 裁决补丁单，
★ 严禁擅自改代码调参掩盖问题。
若你是新对话，先读 D:\stm32\stm32f4\breath\AI_COLLAB\PLAN_STAGE_05.md（§四/§五）
与 D:\stm32\stm32f4\gimbal_bench\gimbal_bench\AI_COLLAB\ACCEPTANCE\STAGE_04.md（§8）建立上下文。
项目全景：主工程 breathing（D:\stm32\stm32f4\breath\breathing）四轮底盘 + 双轴云台 +
NPU YOLO + OLED 双页 + 模式二视觉自主趋近(S5-04 ✅)已交付；15 个手动 .c，
hex 101,346B @12-29 11:54:57。分工：人类空旷地面+人工监护下亲手注入与签收；
你出分步指南与判断；WorkBuddy 收口派 S5-06；称呼统一「反重力」，不写 Argon。

【★ 安全条件（不满足不得开测）】
空旷地面 + 人工监护 + 随时可用上位机空格急停与硬件断电；每次注入前确认周边无人无障碍；
★ 禁止为测试放宽 0.20 m/s / 0.50 rad/s 硬护栏，禁止改任何参数。

【冻结基线】
模式 0=MANUAL / 1=GIMBAL_ONLY(上电默认不趋近) / 2=VISUAL_APPROACH(仅人工 0x30=1 进入)；
0x30(1B)：0=退出、1=进入、2=纯查询 0x31；0x31(12B LE)：mode/state/fault/flags/
  yaw_err_001deg/target_area/vx_cmd_mmps/omega_cmd_mradps；0x10(26B) 旧遥测零改。
定型参数：YawSign+1 / KpYaw 1.35 / OmegaMax·Min 0.50·0.14 / Dead·Wake 3.5°·5.5° /
  Align·Lose 18°·24° / VxCruise·Crawl 0.20·0.11 / AreaSlow·Stop·Resume 6000·11000·8800 /
  Slew 0.80 m/s²·3.00 rad/s² / NO_TGT_EXIT_MS 8000。
统一安全动作：Chassis_ForceStop() + Gimbal_SafeHoldCurrent() + 退出趋近 + 锁存 0x31 fault +
  不自动重进；方案 A 最高优先级。

【W1 单故障注入（每项均从 0x30=1 进入趋近后注入）】
1 CMD_STOP 空格急停；2 HC-12 >400ms 断链；3 视觉 TIMEOUT(停发 >500ms)；
4 持续 NO_TGT(>8s，核对前 8s 原地零速停等、满 8s 退出)；
5 GIMBAL_LOST：不强求拆线，按 S5-02 规则如实标注沿用 F02/G03B 真机实证 +
  代码审查 Approach_IsGimbalHealthy() 在两轴 LOST 返回 0、退出链调双停；
6 IMU 不可用（代码审查 + 现场可安全复现则实测，否则如实标注）；
7 云台/底盘故障（代码审查 + 0x31 fault 码）；8 目标角度/面积越界；9 人工接管(WASD/动作指令)。
每项记录：注入前 vx/omega/area → 双停耗时(约值) → 0x31 mode/state/fault →
  上位机四轮 RPM 是否归 0 → Pitch 不下坠 → 是否自动重进 → 恢复后是否仍需人工 0x30=1。

【W2 组合与边界故障】
趋近中同时 CMD_STOP + 400ms 断链；目标短暂丢失<8s 恢复 vs >8s 退出；
Yaw 反复越过 18°/24°（未对准 vx=0、无倒车）；面积滞回 6000/11000/8800 附近抖动；
0x31 持续校验 vx≥0、≤0.20、|omega|≤0.50、斜率不超限；
4Hz 0x30=2 纯查询不打断动作/不改模式/不自动重进。

【W3 恢复语义与安全锁存】
Approach_IsSafetyLatched() 与 Follow_SetSafetyHold() 联动；视觉/通信恢复后仍保持锁停直到人工
再次 0x30=1；退出后 EN 常高 Pitch 不下坠、LOST 未强行解锁；断电再上电默认 GIMBAL_ONLY。

【W4 零回归】
方案 A、1ms PID、IMU、里程计、HC-12 旧 0x01~0x05/0x10(26B)、OLED 双页、
YOLO F≈38~40 E0 U0、四方向跟随、30s 抬头不复现。

【允许改】仅实测数据回传（WorkBuddy 归档）
【禁止改】任何源码/参数/护栏/协议/配置/硬件/模型/上位机、沙盒任何文件

【回传】W1~W4 逐项数值、0x31 fault 码与双停实证、是否自动重进、异常与证据链、
明确结论是否可派 S5-06（全车联合回归与阶段 5 验收）。
```
