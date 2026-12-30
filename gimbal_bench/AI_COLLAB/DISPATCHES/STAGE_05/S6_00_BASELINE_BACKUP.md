# 派单 S6-00 — 阶段 5 基线冻结与批准确认（阶段 6 第一道门禁）

> 派单：WorkBuddy ｜ 执行：人类（备份）+ 反重力/WorkBuddy（核对）｜ 2026-12-30 10:35
> 权威规划：`D:\stm32\stm32f4\breath\AI_COLLAB\PLAN_STAGE_06.md`（§五 S6-00、§八 启动前置）
> 状态：**已派发（当前唯一可执行单，未过门禁不得进 S6-01）**

---

## 1. 分工与性质

```text
人类：执行阶段 5 最终基线备份（Git 标签 + 整包压缩归档），确认备份可恢复
反重力：不写代码；协助核对文件清单与时间戳
WorkBuddy：核对备份证据、登记批准记录与文件锁、放行 S6-01
★ 本单零源码改动、零 .ioc 改动；未过门禁不得修改任何代码
```

## 2. 阶段 5 冻结基线（Codex §一/§五确认）

```text
15 个手动 .c：oled / motor / encoder / pid / control / chassis / imu /
  comm_protocol / comm_uart / comm_session / comm_actions / gimbal / vision / follow / approach
breathing.hex：101,346 B @ 2026-12-29 11:54:57
breathing.axf：1,101,892 B @ 2026-12-29 11:54:57
Keil：0 Error / 0 Warning；.ioc 不变
L1 强 EMI E 偏高（接受现状，硬件封板）、L2 PITCH_ARRIVE_ERR_CNT=20 保持
模式二硬护栏：0 ≤ vx ≤ 0.20 m/s、|omega| ≤ 0.50 rad/s、禁倒车（默认不放宽）
方案 A 最高优先级、9/9 故障退出、上电默认 GIMBAL_ONLY
```

## 3. 工作项

```text
W1 人类批准记录：阶段 6 已明确批准启动（已满足，2026-12-30）；确认不提前放宽硬护栏、
   不做实体发射机构、激光不混入阶段 6
W2 备份执行：Git 标签 stage-05-final（或等价可追溯标签）+ 整包压缩归档，包含
   breathing\（源码/.ioc/MDK-ARM/hex/axf/uvprojx）+ TOOL\maixcam_yolo_uart.py +
   TOOL\yolo_model\ + TOOL\hmi\，归档名带日期与 hex 时间（如 breathing_stage5_20261229_115457.zip）
W3 可恢复核对：记录归档路径、大小、15 个手动 .c 清单、hex/axf 大小与时间戳；
   人类确认归档完好可恢复
W4 现状确认：L1/L2 不变、15 个手动 .c 在册、hex/axf 与 11:54:57 一致、MaixCAM 可手动运行与回退、
   空旷测试区域/人工监护/硬件急停可用
```

## 4. 门禁（Codex §五 S6-00）

```text
- [ ] 人类批准记录存在
- [ ] 12-29 11:54:57 的 hex/axf/源码备份可恢复
- [ ] 15 个手动 .c 清单、L1/L2 与硬护栏现状已记录
- [ ] 未批准不得修改代码（本单零改动）
```

## 5. 允许 / 禁止

```text
允许：人类创建备份归档与 Git 标签；WorkBuddy 更新同步板/流水/CHANGELOG
禁止：任何源码/.ioc/模型/参数改动；跳过 S6-00 直接执行 S6-01~07
```

## 6. 可复制提示词（整段粘给反重力）

```
你是反重力。这是 RM 哨兵机器人项目【派单 S6-00：阶段 5 基线冻结与批准确认】。
阶段 6 已由人类明确批准启动，依据 D:\stm32\stm32f4\breath\AI_COLLAB\PLAN_STAGE_06.md
按 S6-00～S6-07 严格串行执行；任何步骤未过门禁不得跳到下一步。
本单是【备份与确认单】：零源码改动、零 .ioc 改动、不写代码；你协助人类核对清单与时间戳，
WorkBuddy 核对备份证据后放行 S6-01。称呼统一「反重力」，不写 Argon。

【阶段 5 冻结基线（必须原样保留）】
15 个手动 .c：oled/motor/encoder/pid/control/chassis/imu/comm_protocol/comm_uart/
  comm_session/comm_actions/gimbal/vision/follow/approach
breathing.hex 101,346 B @ 2026-12-29 11:54:57；breathing.axf 1,101,892B 同时间；
Keil 0 Error/0 Warning；.ioc 不变；L1 接受现状、L2 PITCH_ARRIVE_ERR_CNT=20 不改；
模式二硬护栏 0≤vx≤0.20m/s、|omega|≤0.50rad/s、禁倒车（默认不放宽）；
方案 A 最高优先级、9/9 故障退出、上电默认 GIMBAL_ONLY。

【工作项】
W1 确认人类批准记录（已满足 2026-12-30）与边界：不放宽硬护栏、不做实体发射机构、激光不混入阶段 6
W2 人类备份：Git 标签 stage-05-final（或等价）+ 整包压缩归档（含 breathing\ 源码/.ioc/
   MDK-ARM/hex/axf/uvprojx、TOOL\maixcam_yolo_uart.py、TOOL\yolo_model\、TOOL\hmi\）
W3 记录归档路径/大小/15 个手动 .c 清单/hex 与 axf 大小时间戳，人类确认可恢复
W4 确认 MaixCAM 可手动运行与回退、L1/L2 不变、空旷测试区/人工监护/硬件急停可用

【门禁】人类批准记录存在 / 备份可恢复 / 15 手动 .c 与 L1/L2/硬护栏现状已记录 / 本单零改动
【禁止】任何源码/.ioc/模型/参数改动；跳过本单执行 S6-01~07

【回传】备份归档路径与大小、Git 标签、15 个手动 .c 清单、hex/axf 时间戳核对、
L1/L2 与硬护栏现状确认、门禁是否全过。
```
