# 派单 S6-05 — 模式二死区优化（P2）

> 派单：WorkBuddy ｜ 执行：反重力 + 人类实车验证 ｜ 2026-12-30 10:35
> 权威规划：`D:\stm32\stm32f4\breath\AI_COLLAB\PLAN_STAGE_06.md`（§五 S6-05）
> 前置：**S6-04 门禁全过** ｜ 状态：**门禁待放行**

---

## 1. 范围（先调死区，不改硬护栏）

```text
做：把模式二转向死区从当前 3.5°/5.5° 小步调整至候选 6°/9°（保持 Wake > Dead 滞回），
    一次只改一组，空旷地面 + 人工监护实车验证，减少轻微晃动时的底盘频繁微调。
不做：不改模式二硬护栏（0≤vx≤0.20m/s、|omega|≤0.50rad/s、禁倒车）、
      不改其余 approach 参数、不改 0x30/0x31 协议与 9/9 故障退出链、
      不改云台跟随参数与 L1/L2。
```

## 2. 冻结基线

```text
approach.h 定型参数：approachYawDead=3.5° / approachYawWake=5.5°；
  YawSign+1 / KpYaw1.35 / OmegaMax 0.50、Min 0.14 / Align·Lose 18°·24° /
  VxCruise·Crawl 0.20·0.11 / Area 6000·11000·8800 / Slew 0.80·3.00 / NO_TGT_EXIT_MS 8000。
统一安全出口 Approach_ExecuteSafetyExit() 9/9 故障退出；方案 A 最高优先级；上电默认 GIMBAL_ONLY。
测试条件：空旷地面 + 人工监护 + 随时可用上位机空格急停与硬件断电。
```

## 3. 工作项

```text
W1 仅改 approachYawDead / approachYawWake 一组（候选 6°/9°，必须 Wake > Dead），
   记录旧值与回退值；独立编译烧录并记录 hex
W2 空旷地面实车对比：目标轻微晃动时底盘微调频次下降（前后对比记录）；
   大偏角仍能正确转向，omega 使 Yaw 偏角收敛；四轮无明显打滑
W3 安全门禁逐条：NO_TGT / 视觉 TIMEOUT / CMD_STOP / HC-12 400ms 全部有效；
   目标丢失后不继续转；上电默认 GIMBAL_ONLY；9/9 故障链不回退
```

## 4. 门禁（Codex §五 S6-05）

```text
- [ ] 目标轻微晃动时底盘频繁微调减少（前后对比有记录）
- [ ] 大偏角仍能正确转向、不出现目标丢失后继续转
- [ ] NO_TGT / TIMEOUT / CMD_STOP / 400ms 全部有效
- [ ] 四轮无明显打滑；Wake > Dead 滞回关系成立
- [ ] 硬护栏与 9/9 故障退出零改动实证（代码 + git diff）
```

## 5. 允许 / 禁止

```text
允许改：Core\Inc\approach.h（或 approach.c）中 approachYawDead / approachYawWake 一组
禁止改：硬护栏 0.20/0.50 与禁倒车、其余 approach 参数、0x30/0x31 协议与故障退出链、
        云台跟随参数、gimbal/vision/oled/main/.ioc、L1/L2、P1 优先级、硬件与模型
```

## 6. 可复制提示词（整段粘给反重力）

```
你是反重力。这是 RM 哨兵机器人项目【派单 S6-05：模式二死区优化（P2）】。
依据 D:\stm32\stm32f4\breath\AI_COLLAB\PLAN_STAGE_06.md §五 S6-05；S6-04 门禁须已通过。
目标：减少目标轻微晃动时底盘频繁微调；先调死区，不改硬护栏。称呼统一「反重力」，不写 Argon。

【冻结基线】
approach.h：YawDead/YawWake = 3.5°/5.5°（候选 6°/9°，必须 Wake > Dead）；
  YawSign+1 / KpYaw1.35 / Omega 0.50·0.14 / Align·Lose 18°·24° /
  VxCruise·Crawl 0.20·0.11 / Area 6000·11000·8800 / Slew 0.80·3.00 / NO_TGT_EXIT_MS 8000；
硬护栏 0≤vx≤0.20m/s、|omega|≤0.50rad/s、禁倒车；9/9 故障统一退出；方案 A 最高优先级；
上电默认 GIMBAL_ONLY。★ 测试条件：空旷地面 + 人工监护 + 随时空格急停/硬件断电。

【工作项】
W1 仅改 approachYawDead / approachYawWake 一组（候选 6°/9°，保持 Wake > Dead），
   记录旧值/新值/回退值，独立编译烧录并记录 hex
W2 实车对比：目标轻微晃动时底盘微调频次下降；大偏角仍能正确转向、Yaw 偏角收敛；无打滑
W3 安全逐条：NO_TGT / 视觉 TIMEOUT / CMD_STOP / HC-12 400ms 全部有效；
   目标丢失后不继续转；上电默认 GIMBAL_ONLY；9/9 故障链零回归

【门禁（Codex §五 S6-05）】
微调频次减少(前后对比) / 大偏角正确转向且丢失后不继续转 /
NO_TGT·TIMEOUT·CMD_STOP·400ms 全有效 / 四轮无明显打滑且 Wake>Dead /
硬护栏与 9/9 故障退出零改动实证

【允许改】Core\Inc\approach.h(或 approach.c)中 YawDead/YawWake 一组
【禁止改】硬护栏 0.20/0.50 与禁倒车、其余 approach 参数、0x30/0x31 与故障退出链、
          云台跟随参数、gimbal/vision/oled/main/.ioc、L1/L2、P1 优先级、硬件与模型

【回传】参数旧值新值与回退值、编译与 hex、微调频次前后对比、大偏角与打滑观察、
安全逐条实证、零改动核对、门禁是否全过、是否可进 S6-06。
```
