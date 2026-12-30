# 派单 S7-00 — 阶段 6 基线冻结与阶段 7 启动批准（阶段 7 第一道门禁）

> 派单：WorkBuddy ｜ 执行：人类（备份）+ 反重力/WorkBuddy（核对）｜ 2026-12-30 16:36
> 权威规划：`D:\stm32\stm32f4\breath\AI_COLLAB\PLAN_STAGE_07.md`（§七 S7-00、§十 启动前置）
> 状态：**已派发（当前唯一可执行单，未过门禁不得进 S7-01）**

---

## 1. 性质与分工

```text
人类：明确批准启动阶段 7；备份 15 个手动 .c / 101,240B hex / v3 模型 / 默认 0.20/0.50 护栏版；
      准备无手静置红牌、同局域网电脑与 MaixCAM Pro、确认 WiFi 天线与 EMI 测试条件
反重力：不写代码；协助核对清单、时间戳与标签
WorkBuddy：核对备份证据、登记批准与文件锁、放行 S7-01
★ 本单零源码改动、零 .ioc 改动；★ FPV 仅用于观察，不作为实时控制链路
```

## 2. 阶段 6 冻结基线（Codex §一/§七确认）

```text
15 个手动 .c：oled/motor/encoder/pid/control/chassis/imu/comm_protocol/comm_uart/
  comm_session/comm_actions/gimbal/vision/follow/approach
breathing.hex 101,240 B @ 2026-12-30 16:05:35；breathing.axf 1,101,956 B 同时间；
Keil 0 Error/0 Warning；.ioc 不变
视觉运行态 v3：TOOL\yolo_model\v3\model_340040.{mud,cvimodel} + maixcam_yolo_uart_v3.py；
  v2 model_339564 + TOOL\maixcam_yolo_uart.py 零改可一键回退
模式二硬护栏：APPROACH_GUARDRAIL_CANDIDATE_EN=1（0≤vx≤0.25m/s、|omega|≤0.65rad/s、禁倒车）
默认回退：0.20/0.50 保留在 #else + backups\s6-05-default-020-050\ + 标签 s6-05-default-guardrail
L1/L2 不改、方案 A 最高优先级、9/9 故障退出、上电默认 GIMBAL_ONLY
不做实体发射机构，无未批准激光实现
```

## 3. 工作项（Codex §七 S7-00 + §十）

```text
W1 确认人类明确批准启动阶段 7（2026-12-30 16:35）与边界：先 L8 后 FPV、WiFi 不进实时控制链、
   不放宽硬护栏、不做发射机构、激光不混入
W2 人类备份：Git 标签 stage-06-final（或等价）+ 整包压缩归档，含 breathing\（源码/.ioc/
   MDK-ARM/hex/axf/uvprojx）、TOOL\yolo_model\v3\ 与 v2、TOOL\maixcam_yolo_uart_v3.py、
   TOOL\hmi\、TOOL\hmi_fpv\；确认 0.20/0.50 默认护栏备份与 s6-05-default-guardrail 仍在册
W3 记录归档路径/大小、标签、15 手动 .c 清单、hex/axf 大小时间戳、L1/L2 现状，人类确认可恢复
W4 前置准备核对：无手静置红牌与测试场景；同局域网电脑 + MaixCAM Pro；WiFi 天线位置远离
   底盘电机线与 D36A 12V 动力线；强 EMI 测试条件与人工监护/空格急停/硬件断电可用
```

## 4. 门禁（Codex §七 S7-00）

```text
[ ] 人类批准记录存在
[ ] 15 手动 .c、101,240B hex、v3 模型备份可恢复
[ ] 0.20/0.50 默认护栏 hex 与 s6-05-default-guardrail 仍在册
[ ] L1/L2 与安全常量不变
[ ] 本单零源码/.ioc/模型改动
```

## 5. 允许 / 禁止

```text
允许：人类创建备份归档与标签；WorkBuddy 更新同步板/流水/CHANGELOG
禁止：任何源码/.ioc/模型/参数改动；跳过 S7-00 直接执行 S7-01~05
```

## 6. 可复制提示词（整段粘给反重力）

```
你是反重力。这是 RM 哨兵机器人项目【派单 S7-00：阶段 6 基线冻结与阶段 7 启动批准】。
阶段 7 已由人类明确批准启动，依据 D:\stm32\stm32f4\breath\AI_COLLAB\PLAN_STAGE_07.md
按 S7-00～S7-05 严格串行执行；任何步骤未过门禁不得跳到下一步。
本单是【备份与确认单】：零源码改动、零 .ioc 改动、不写代码；你协助人类核对清单与时间戳，
WorkBuddy 核对备份证据后放行 S7-01。称呼统一「反重力」，不写 Argon。

【核心原则（Codex §四）】
先修复目标漏检（L8）→ 再引入视频显示（FPV）→ 不把 WiFi 放进实时控制链。
★ WiFi 只传图像；0x30/0x31 和 CMD_STOP 继续走 HC-12/USART1；YOLO 12B 帧继续走 USART3/DMA。

【阶段 6 冻结基线（必须原样保留）】
15 个手动 .c：oled/motor/encoder/pid/control/chassis/imu/comm_protocol/comm_uart/
  comm_session/comm_actions/gimbal/vision/follow/approach
breathing.hex 101,240B @12-30 16:05:35；breathing.axf 1,101,956B 同时间；0 Error/0 Warning；
视觉运行态 v3 model_340040 + maixcam_yolo_uart_v3.py（v2 model_339564 零改可回退）；
硬护栏 APPROACH_GUARDRAIL_CANDIDATE_EN=1（0.25/0.65、禁倒车），
默认 0.20/0.50 在 #else + backups\s6-05-default-020-050\ + 标签 s6-05-default-guardrail；
L1/L2 不改、方案 A 最高优先级、9/9 故障退出、上电默认 GIMBAL_ONLY；
不做实体发射机构，激光不混入阶段 7。

【工作项】
W1 确认人类批准记录（2026-12-30 16:35）与边界（先 L8 后 FPV、WiFi 不进实时控制链、
   不放宽硬护栏、不做发射机构）
W2 人类备份：Git 标签 stage-06-final（或等价）+ 整包压缩归档，含 breathing\ 源码/.ioc/
   MDK-ARM/hex/axf/uvprojx、TOOL\yolo_model\v3\ 与 v2、TOOL\maixcam_yolo_uart_v3.py、
   TOOL\hmi\、TOOL\hmi_fpv\；确认 0.20/0.50 默认护栏备份与标签仍在册
W3 记录归档路径/大小、标签、15 手动 .c 清单、hex/axf 时间戳、L1/L2 现状，人类确认可恢复
W4 核对前置：无手静置红牌与测试场景；同局域网电脑 + MaixCAM Pro；WiFi 天线远离底盘电机线与
   D36A 12V 动力线；强 EMI 条件与人工监护/空格急停/硬件断电可用

【门禁】人类批准记录存在 / 15 手动 .c + 101,240B hex + v3 模型备份可恢复 /
  默认 0.20/0.50 护栏备份与标签在册 / L1/L2 不变 / 本单零改动
【禁止】任何源码/.ioc/模型/参数改动；跳过本单执行 S7-01~05

【回传】备份归档路径与大小、Git 标签、15 手动 .c 清单、hex/axf 与 v3 模型核对、
默认护栏回退路径确认、W4 前置准备情况、门禁是否全过。
```
