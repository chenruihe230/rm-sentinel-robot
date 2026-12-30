# CHANGELOG — 云台沙盒改动历史

> 追加式。格式：日期 + 改了什么 + 涉及文件 + 是否需动 CubeMX。
> 只记本沙盒 `gimbal_bench`；主工程 `breathing` 的改动记在 `breath\AI_COLLAB\CHANGELOG.md`。

---

## 2026-12-30

### 21:32 — S7-06 ✅ 通过，阶段 7 全部收口（移交 Codex 阶段 8）

```text
改了什么：HC-12 新增 0x32 键盘手动云台看路，阶段 7 主线 + 附单全部收口，
          新建给 Codex 的阶段 8 移交速览卡；待人类 stage-07-final 冻结备份。
涉及文件：breathing/Core/Inc/{comm_protocol.h,follow.h}、Core/Src/{comm_protocol.c,
          comm_session.c,follow.c,main.c}、TOOL/hmi_fpv 四文件；hex 103,932B @21:13:39；
          ACCEPTANCE\STAGE_06.md §8、BRIEF_FOR_CODEX_STAGE_08.md、同步板/流水/README。
是否需动 CubeMX：否（.ioc 零改，15 手动 .c 不变）。
```

### 18:22 — S7-05 ✅ 阶段 7 主线正式收口 + 派发附单 S7-06

```text
改了什么：阶段 7 主线 S7-00~05 全过（Codex §九 11/11），STM32 全程零改动，
          仅 TOOL\hmi_fpv 四文件更新；人类申请附单 S7-06 键盘手动控制云台看路，
          按 HC-12 0x32 增量与严格安全边界派单。
涉及文件：ACCEPTANCE\STAGE_06.md §7、DISPATCHES\STAGE_06\S7_06_GIMBAL_MANUAL_LOOK.md（新建）、
          AI_SYNC.md、AI_WORKLOG、README、沙盒根 README；阶段 7 主线源码/.ioc/hex 零改动。
是否需动 CubeMX：否（S7-06 预计亦零改 .ioc）。
```

### 17:58 — S7-03 ✅ 通过，放行 S7-04（HMI 融合模式二）

```text
改了什么：FPV/YOLO/视觉串口共存与强 EMI 通过（含 S7-02 必复核项 10s 均值 ≥15fps 闭环），
          放行 HMI 融合 0x30/0x31 单。
涉及文件：TOOL\hmi_fpv\maixcam_yolo_uart_fpv.py（FPV_TARGET_FPS_L0=20.0/Q45，四级降级阈值
          25/22/18）、ACCEPTANCE\STAGE_06.md §6、同步板/流水/README；
          STM32 源码/.ioc/hex 与旧脚本/模型/TOOL\hmi\ 零改动。
是否需动 CubeMX：否。
```

### 17:52 — S7-02 ✅ 通过，放行 S7-03（共存与 EMI）

```text
改了什么：MaixCAM 侧 WiFi FPV 观察链独立跑通（纯观察、三链隔离），放行共存与强 EMI 验证。
涉及文件：新增 TOOL\hmi_fpv\maixcam_yolo_uart_fpv.py、bench_fpv_s7_02.py；
          ACCEPTANCE\STAGE_06.md §5、AI_SYNC.md、AI_WORKLOG、README、沙盒根 README；
          STM32 源码/.ioc/hex 与旧脚本/模型/TOOL\hmi\ 零改动。
是否需动 CubeMX：否。
```

### 17:15 — S7-01 ✅ 通过，放行 S7-02（FPV 独立链路）

```text
改了什么：L8 无手静置重训完成，v4 model_340099 成为现行视觉运行态，放行 FPV 独立链路验证。
涉及文件：新增 TOOL\yolo_model\v4\（model_340099.*、maixcam_yolo_uart_v4.py）、
          TOOL\yolo_dataset_s7_01\、MODEL_LEDGER.md 追加、ACCEPTANCE\STAGE_06.md §4、
          同步板/流水/README；STM32 源码/.ioc/hex 与旧 v3/v2 零改动。
是否需动 CubeMX：否。
```

### 16:44 — S7-00 ✅ 通过，放行 S7-01（L8 无手静置重训，P0）

```text
改了什么：阶段 6 基线冻结备份完成并核对通过，放行阶段 7 P0 视觉重训单。
涉及文件：backups\stage-06-final_2026-12-30.zip、Git 标签 stage-06-final(2c640107)、
          ACCEPTANCE\STAGE_06.md §3、AI_SYNC.md、AI_WORKLOG、README、沙盒根 README；
          本单源码/.ioc/模型零改动（git diff stage-06-final 为空）。
是否需动 CubeMX：否。
```

### 16:38 — 人类批准阶段 7 + 拆出 S7-00~S7-05 共 6 单

```text
改了什么：按 PLAN_STAGE_07.md 拆 S7-00 基线冻结与批准、S7-01 L8 重训(P0)、
          S7-02 FPV 独立链路、S7-03 共存与 EMI、S7-04 HMI 融合 0x30/0x31、
          S7-05 全车联合回归；新建阶段 7 验收记录；当前唯一可执行 S7-00。
涉及文件：DISPATCHES\STAGE_06\S7_00~S7_05_*.md、ACCEPTANCE\STAGE_06.md、
          AI_SYNC.md、AI_WORKLOG、README、沙盒根 README；源码/.ioc/hex 零改动。
是否需动 CubeMX：否。
```

### 16:35 — Codex 阶段 7 正式规划定稿收口（待人类批准）

```text
改了什么：Codex 新增 PLAN_STAGE_07.md 并更新 PROJECT_OVERVIEW.md；WorkBuddy 归档阶段 7
          优先级、三链隔离架构与 S7-00~S7-05 分批门禁，阶段 7 未启动、未派实现单。
涉及文件：breath\AI_COLLAB\PLAN_STAGE_07.md、breath\breathing\docs\PROJECT_OVERVIEW.md；
          沙盒 AI_SYNC.md / AI_WORKLOG / README / 索引；源码/.ioc/hex 零改动。
是否需动 CubeMX：否。
```

### 16:25 — S6-07 ✅ 通过，阶段 6 实现正式收口（移交 Codex）

```text
改了什么：阶段 6 全车联合回归与 §七 11/11 验收通过，零代码改动；新建给 Codex 的阶段 7
          移交速览卡 BRIEF_FOR_CODEX_STAGE_07.md，登记 L8 与 WiFi FPV 融合需求。
涉及文件：ACCEPTANCE\STAGE_05.md §11、AI_SYNC.md、AI_WORKLOG_WORKBUDDY.md、
          README.md、BRIEF_FOR_CODEX_STAGE_07.md（新建）；主工程源码仅保留已签收的
          follow.h / gimbal.c / approach.h，本单零触碰。
是否需动 CubeMX：否。
```

### 16:20 — S6-06 W3 ✅ 通过，放行 S6-07（阶段 6 收官单）

```text
改了什么：默认 0.20/0.50 版完整备份 + 编译期宏开关启用 0.25/0.65 候选第一步；
          停止距离/9 项故障/满载实车复测通过，人类 16:14 二次确认采用候选版进 S6-07。
涉及文件：breath\breathing\Core\Inc\approach.h（APPROACH_GUARDRAIL_CANDIDATE_EN=1，
          默认 0.20/0.50 保留在 #else）；backups\s6-05-default-020-050\breathing_s6_05_default_020_050.hex、
          backups\s6-05-default-020-050_2026-12-30.zip、Git 标签 s6-05-default-guardrail；
          hex 101,240B @12-30 16:05:35；ACCEPTANCE\STAGE_05.md §10 与同步板等文档。
是否需动 CubeMX：否。
```

### 16:05 — S6-06 W1✅+W2✅，放行 W3（人类单独批准 0.25/0.65 独立候选）

```text
改了什么：9 项硬护栏安全论证归档；人类 15:59 单独批准候选第一步；放行独立可回退候选版实测。
涉及文件：breath\AI_COLLAB\S6_06_GUARDRAIL_SAFETY_CASE.md（新建，反重力产出）、
          AI_COLLAB\ACCEPTANCE\STAGE_05.md（§9）、AI_COLLAB\AI_SYNC.md、
          AI_WORKLOG_WORKBUDDY.md、CHANGELOG.md、README.md
是否动 CubeMX：否（W1 零源码/护栏改动，hex 仍 101,211B @12:06:15）
备注：W3 须先备份默认 0.20/0.50 hex + 标签，编译期宏开关建候选（禁倒车、斜率不变），
      贴尺实测停止距离、9/9 故障与满载复测；任一不过一键回退默认版，
      W3 全过且人类二次确认后 S6-07 才可采用候选版。
```

### 15:52 — S6-05 ✅ 通过，放行 S6-06（仅 W1 安全论证，默认不放宽）

```text
改了什么：模式二转向死区优化通过；放行硬护栏安全论证阶段（严禁未批准放宽）。
涉及文件：AI_COLLAB\ACCEPTANCE\STAGE_05.md（§8）、AI_COLLAB\AI_SYNC.md、
          AI_WORKLOG_WORKBUDDY.md、CHANGELOG.md、README.md
          （主工程仅 approach.h:40-41 两行：YawDead 3.5→6.0、YawWake 5.5→9.0，
            回退 3.5/5.5；hex 101,211B @12-30 12:06:15）
是否动 CubeMX：否（.ioc/硬护栏 0.20·0.50·禁倒车/9/9 故障链零改）
备注：人类「希望做放宽论证与候选评估」≠ 单独批准；W1 仅论证零代码改动，
      候选 ≤0.25/0.65 须 9 项论证 + 人类单独批准后才允许建立/启用。
```

### 12:05 — S6-04 ✅ 通过，放行 S6-05（模式二死区优化）

```text
改了什么：Yaw 限幅裁定维持 ±60°、跟随速度分步提至 500 步/s；按人类指令收紧 Pitch 软限幅；
          放行模式二死区优化单。
涉及文件：AI_COLLAB\ACCEPTANCE\STAGE_05.md（§7）、AI_COLLAB\AI_SYNC.md、
          AI_WORKLOG_WORKBUDDY.md、CHANGELOG.md、README.md
          （主工程仅 follow.h FOLLOW_MAX_PITCH_DEG=45.0f 与 gimbal.c
            GIMBAL_FOLLOW_ARR_ACTIVE=9U；hex 101,211B @12-30 11:58:27）
是否动 CubeMX：否（.ioc/gimbal.h/15 手动 .c 清单零改）
备注：ARR_FOLLOW=11U 与 FOLLOW_MAX_PITCH_DEG=60.0f 均保留回退值；
      S6-05 仅改 approachYawDead/YawWake 一组，硬护栏 0.20/0.50/禁倒车禁改。
```

### 11:48 — S6-03 ✅ 通过，放行 S6-04（Yaw 限幅/速度分步优化）

```text
改了什么：L7 中心 Yaw 慢摆治理通过；放行 Yaw 限幅与跟随速度分步单因素优化。
涉及文件：AI_COLLAB\ACCEPTANCE\STAGE_05.md（§6）、AI_COLLAB\AI_SYNC.md、
          AI_WORKLOG_WORKBUDDY.md、CHANGELOG.md、README.md
          （主工程仅 follow.h +9/-4：KP 0.16→0.10、KD 0.08→0.22，hex @11:40:51）
是否动 CubeMX：否（.ioc 零改，15 手动 .c；限幅 60°、ARR_FOLLOW=11、Pitch 死区 20 未动）
备注：L8 新登记（v3 模型对无手静置红牌易漏检）移交后续评估，不混入 S6-04~07；
      S6-04 严格 W1 余量验证 → 仅扩限幅 → 仅提 ARR_FOLLOW，一次一因素可回退。
```

### 11:30 — S6-02 ✅ 通过，放行 S6-03（L7 中心 Yaw 慢摆治理）

```text
改了什么：L6 逆光数据集与 YOLO v3 重训通过；车端运行态切至 v3，放行 S6-03。
涉及文件：AI_COLLAB\ACCEPTANCE\STAGE_05.md（§5）、AI_COLLAB\AI_SYNC.md、
          AI_WORKLOG_WORKBUDDY.md、CHANGELOG.md、README.md
          （MaixCAM 侧新增 TOOL\yolo_dataset_s6_02\、TOOL\yolo_model\v3\、
            TOOL\yolo_model\MODEL_LEDGER.md，由反重力执行）
是否动 CubeMX：否（STM32 源码/.ioc/hex 与旧模型/旧脚本零改动）
备注：独立逆光验证集 10%→100%，推理 22.9ms 持平；v2 model_339564 完整保留一键回退；
      S6-03 只允许 follow.h/.c 死区/阻尼/软着陆单变量小步，固定 Yaw 限幅与 ARR_FOLLOW。
```

### 10:52 — S6-01 ✅ 通过，放行 S6-02（L6 逆光数据与 YOLO 重训）

```text
改了什么：MaixCAM 既有脱机自启确认回归通过；放行 L6 逆光数据重训单。
涉及文件：AI_COLLAB\ACCEPTANCE\STAGE_05.md（§4）、AI_COLLAB\AI_SYNC.md、
          AI_WORKLOG_WORKBUDDY.md、CHANGELOG.md、README.md
是否动 CubeMX：否（S6-01 零改动；git status 空、hex 仍 101,346B @11:54:57）
备注：10 行逐次冷启动 F/E/U 未抄录，按 S5-05/S5-06 一致口径接受综合确认、不编造；
      S6-02 旧 model_339564.* 完整保留可回退，12B 帧与 STM32 零改。
```

### 10:45 — S6-00 ✅ 通过，放行 S6-01（MaixCAM 既有自启确认回归）

```text
改了什么：阶段 5 基线备份可恢复核对通过；放行阶段 6 第二单 S6-01。
涉及文件：AI_COLLAB\ACCEPTANCE\STAGE_05.md（新建）、AI_COLLAB\AI_SYNC.md、
          AI_WORKLOG_WORKBUDDY.md、CHANGELOG.md、README.md
是否动 CubeMX：否（S6-00 零改动；备份 D:\stm32\stm32f4\backups\stage-05-final_2026-12-30.zip
              39,064,102B + 附注标签 stage-05-final）
备注：S6-01 不新增自启开发，仅冷启动 10 次/串口恢复/模型加载/FPS/手动回退验证。
```

### 10:40 — 阶段 6 批准启动，拆出 S6-00~S6-07 共 8 单

```text
改了什么：依据 Codex PLAN_STAGE_06.md 与人类明确批准（10:33），按严格串行门禁拆单。
涉及文件：AI_COLLAB\DISPATCHES\STAGE_05\S6_00_BASELINE_BACKUP.md ~
          S6_07_FINAL_REGRESSION.md（8 单新建，各含可复制提示词）、
          AI_COLLAB\AI_SYNC.md、AI_WORKLOG_WORKBUDDY.md、CHANGELOG.md、README.md
是否动 CubeMX：否（本轮纯拆单与登记文件锁；当前唯一可执行 S6-00 备份，零代码改动）
备注：S6-01 不新增自启开发；S6-04 一次只改一因素；S6-06 默认不放宽硬护栏，
      候选须安全论证 + 人类单独批准；任何门禁未过不得跳下一步。
```

### 10:20 — S5-06 ✅ 通过，阶段 5 实现正式收口（移交 Codex）

```text
改了什么：Codex §八 10/10 全过，阶段 5 实现收口；新建给 Codex 的阶段 6 移交速览卡。
涉及文件：AI_COLLAB\BRIEF_FOR_CODEX_STAGE_06.md（新建）、
          AI_COLLAB\ACCEPTANCE\STAGE_04.md（§10 收口结论）、
          AI_COLLAB\AI_SYNC.md、AI_WORKLOG_WORKBUDDY.md、CHANGELOG.md、README.md
是否动 CubeMX：否（S5-05/S5-06 零代码改动；最终 hex 仍 101,346B @12-29 11:54:57）
备注：15 个手动 .c、无激光/发射机构、零未授权改动；当前无派单无锁，
      L1/L2/L6/L7、模式二护栏/死区调优与 MaixCAM 脱机自启移交 Codex 定夺。
```

### 10:10 — S5-05 ✅ 通过 + 派发 S5-06（全车联合回归与阶段 5 验收，收官单）

```text
改了什么：9 项故障安全链全路径审计与人类综合签收；按 Codex §八 派发阶段 5 收官单。
涉及文件：AI_COLLAB\DISPATCHES\STAGE_04\S5_06_FINAL_REGRESSION.md（新建）、
          AI_COLLAB\ACCEPTANCE\STAGE_04.md（§9）、AI_COLLAB\AI_SYNC.md、
          AI_WORKLOG_WORKBUDDY.md、CHANGELOG.md、README.md
是否动 CubeMX：否（S5-05 零代码改动，hex 仍 101,346B @12-29 11:54:57）
备注：定量快照缺失并入 S5-06 补录关键 3 项，不另开压测单；
      L1/L2/L6/L7 与模式二护栏/死区调优意愿随阶段 5 收口移交 Codex。
```

## 2026-12-29

### 12:10 — S5-04 ✅ 通过 + 派发 S5-05（安全联动与故障注入专项）

```text
改了什么：模式二视觉自主趋近签收；按 Codex 规划派发纯压测单 S5-05。
涉及文件：AI_COLLAB\DISPATCHES\STAGE_04\S5_05_FAULT_INJECTION.md（新建）、
          AI_COLLAB\ACCEPTANCE\STAGE_04.md（§8）、AI_COLLAB\AI_SYNC.md、
          AI_WORKLOG_WORKBUDDY.md、CHANGELOG.md、README.md
          （S5-04 主工程新建 approach.h/.c + comm_protocol/session/main/uvprojx 最小增量，
            上位机 TOOL\hmi 三文件增量；hex 101,346B @12-29 11:54:57，15 个手动 .c）
是否动 CubeMX：否（.ioc 零改；uvprojx +5 行注册 approach.c）
备注：S5-05 纯压测不改任何代码/参数/护栏，暴露真 bug 只回报证据链；空旷地面人工监护。
```

### 11:30 — S5-03 ✅ 通过 + 派发 S5-04（模式二视觉自主趋近）

```text
改了什么：车端 OLED 双页精简签收；按 Codex §五 派发模式二视觉自主趋近（安全关键）。
涉及文件：AI_COLLAB\DISPATCHES\STAGE_04\S5_04_VISUAL_APPROACH.md（新建）、
          AI_COLLAB\ACCEPTANCE\STAGE_04.md（§7）、AI_COLLAB\AI_SYNC.md、
          AI_WORKLOG_WORKBUDDY.md、CHANGELOG.md、README.md
          （S5-03 主工程仅 main.c +120/-69，hex 94,551B @12-29 11:16:52）
是否动 CubeMX：否（.ioc/uvprojx 零改；S5-04 预计新增 approach.c → 15 个手动 .c）
备注：S5-04 内建方案 A 强制退出链，参数由实车标定(硬护栏 vx≤0.2m/s、|omega|≤0.5rad/s)；
      空旷地面+人工监护；故障注入专项压测留 S5-05。
```

### 11:15 — S5-02B ✅ 通过（L4 门禁全闭环）+ 派发 S5-03（OLED 双页精简）

```text
改了什么：编译期禁用 F05 P_INH 修复上方向收敛，S5-02 门禁补完；按 Codex 规划派 S5-03。
涉及文件：AI_COLLAB\DISPATCHES\STAGE_04\S5_03_OLED_SIMPLIFY.md（新建）、
          AI_COLLAB\ACCEPTANCE\STAGE_04.md（§6）、AI_COLLAB\AI_SYNC.md、
          AI_WORKLOG_WORKBUDDY.md、CHANGELOG.md、README.md
          （主工程代码仅 follow.h +1 / follow.c 2 处条件，hex 94,887B @12-29 11:03:16）
是否动 CubeMX：否（.ioc 与 uvprojx 零改，14 个手动 .c 不变）
备注：L5 已修复；L6 强背光、L7 手感优化留后续独立单；S5-03 仅允许改 main.c。
```

### 11:00 — S5-02 有条件通过 + 派发 S5-02B（P_INH 时序失配修复）

```text
改了什么：S5-02 纯实测主门禁通过，但上方向因 P_INH 在 38~39fps 下过敏感未收敛；
          WorkBuddy 裁决 Conditional Pass，派极小程序单禁用 P_INH 并复测上方向。
涉及文件：AI_COLLAB\DISPATCHES\STAGE_04\S5_02B_PINH_FIX.md（新建）、
          AI_COLLAB\ACCEPTANCE\STAGE_04.md（§5 实测与有条件通过裁决）、
          AI_COLLAB\AI_SYNC.md、AI_WORKLOG_WORKBUDDY.md、CHANGELOG.md、README.md
是否动 CubeMX：否（S5-02 零改动实证；S5-02B 仅 follow.h/.c 共 3~5 行，预计不动 .ioc）
备注：★ 严禁把 FOLLOW_PITCH_UP_STREAK_MAX 直接改 0（follow.c:374 首帧恒真误触发）；
      采用 FOLLOW_PITCH_INHIBIT_EN=0 编译期禁用并保留代码便于回滚。
      L6 强背光识别不到、L7 中心慢摆/限幅/提速登记后续单。
```

### 10:30 — S5-01 核心交付签收 + 派发 S5-02（L4 静态补测）

```text
改了什么：MaixCAM Pro NPU YOLO 自训练模型部署并通过核心验收；WorkBuddy 收口并派
          S5-02 纯实测单补齐 L4 量化实证。
涉及文件：AI_COLLAB\ACCEPTANCE\STAGE_04.md（新建）、
          AI_COLLAB\DISPATCHES\STAGE_04\S5_02_L4_STATIC_VERIFY.md（新建）、
          AI_COLLAB\AI_SYNC.md、AI_WORKLOG_WORKBUDDY.md、CHANGELOG.md、README.md
          （MaixCAM 侧新建 TOOL\maixcam_yolo_uart.py 与 TOOL\yolo_model\v2_320\，由反重力执行）
是否动 CubeMX：否（breathing\ diff 为空、hex 仍 12-28 15:21:45、旧色块脚本零改）
备注：12V 脱 ST-Link TIMOUT 根因 = MaixCAM GND 脱落；MaixPy v4.12.5 排障必留。
      S5-02 未过不得进 S5-03/OLED 与 S5-04/模式二；人类后续优化需求（Yaw 限幅、
      巡航速度）待 S5-02 后再评估。
```

## 2026-12-28

### 16:00 — 人类批准阶段 5 + 派发 S5-01（YOLO 视觉前端）

```text
改了什么：阶段 5 启动，按 PLAN_STAGE_05.md 拆 S5-01（P0）并登记文件锁；
          MaixCAM Pro NPU YOLO 替换纯 LAB 色块，12B 帧与 STM32 通信层零改动。
涉及文件：AI_COLLAB\DISPATCHES\STAGE_04\S5_01_YOLO_FRONTEND.md（新建，含 §9 提示词）、
          AI_COLLAB\AI_SYNC.md、AI_WORKLOG_WORKBUDDY.md、CHANGELOG.md、README.md
是否动 CubeMX：否（STM32 源码/.ioc/hex 零改动红线；仅 MaixCAM 侧 TOOL 新建脚本与模型）
备注：W1 阻塞项 = 竖屏 90° 坐标映射必须与旧脚本一致；旧 v5.3-F05 脚本零动作回滚基线。
      S5-01 门禁全过后派 S5-02（L4 第一道实车门禁）。
```

### 15:57 — Codex 阶段 5 正式规划定稿收口（待人类批准）

```text
改了什么：Codex 出阶段 4 末总览与阶段 5 正式规划；WorkBuddy 核对归档，未派实现单。
涉及文件：breath\AI_COLLAB\PLAN_STAGE_05.md（新增 413 行）、
          breathing\docs\PROJECT_OVERVIEW.md（更新 305 行）；
          本目录 AI_SYNC.md、AI_WORKLOG_WORKBUDDY.md、CHANGELOG.md、README.md
是否动 CubeMX：否（源码/.ioc/hex 零改动）
备注：P0 YOLO / P1 OLED 精简 / P2 视觉自主趋近；S5-01~06 顺序，
      L4 静态补测为 YOLO 切换后第一道实车门禁；阶段 5 待人类明确批准启动。
```

### 15:45 — F05 v2 交付，阶段 4 带已知限制正式收口

```text
改了什么：F05 v2 交付并按「Closed with Known Limitations」结束阶段 4；不再开排查单。
          登记已知限制 L1~L4 移交阶段 5；新建 BRIEF_FOR_CODEX_STAGE_05.md 移交速览卡。
涉及文件：AI_COLLAB\AI_SYNC.md、AI_COLLAB\ACCEPTANCE\STAGE_03.md（§10）、
          AI_COLLAB\AI_WORKLOG_WORKBUDDY.md、AI_COLLAB\CHANGELOG.md、
          AI_COLLAB\README.md、AI_COLLAB\BRIEF_FOR_CODEX_STAGE_05.md（新建）
          （主工程本单改动仅 TOOL/maixcam_blob_uart_v5_f04.py、follow.h/.c、main.c，
            由反重力执行，详见 F05 v2 回传）
是否动 CubeMX：否（.ioc 零触碰，14 个手动 .c 不变，hex 12-28 15:21:45）
备注：Pitch 抬头软件侧未能压制；L1 强 EMI 错帧 E 偏高接受现状；L3/L4 转阶段 5 换 YOLO 后统一复测。
      阶段 5 三项需求：YOLO 升级(12B 帧不变) / OLED 精简 / 视觉自主趋近。
```

## 2026-12-26

### 17:42 — F05 收窄为 v2（硬件不再排查，软件侧轻量收口）

```text
改了什么：人类裁定硬件到此为止；原 F05 v1 的硬件分槽/外部上拉/DIR1 排查作废，
          原地改写为 F05 v2（纯软件侧轻量收口 + 静态补测），定死一轮退出条件。
涉及文件：AI_COLLAB\DISPATCHES\STAGE_03\F05_EMI_PITCH_CLEANUP.md（覆盖为 v2）、
          AI_SYNC.md、AI_WORKLOG_WORKBUDDY.md
是否动 CubeMX：否
备注：L1 强 EMI 错帧 E 偏高登记已知限制接受现状；L2 Pitch 抬头仅软件侧最后一轮尝试，
      压不住即登记已知限制；F05 交付即阶段 4 收口，转 Codex 阶段末总览与阶段 5 规划。
```

### 17:38 — F04 有条件收口 + 派发 F05（遗留清零）

```text
改了什么：F04 正式融合 Step 3（双轴视觉跟随 + 满载联合回归）按「有条件收口 Conditional Pass」
          登记；派发 F05 短平快清零单（强 EMI 错帧 + Pitch 偶发抬头 + 静态补测）。
涉及文件：主工程新增 follow.h/.c、TOOL/maixcam_blob_uart_v5_f04.py，
          comm_session.h/.c(方案 A +10 行)、main.c、Keil 工程配置；
          沙盒 AI_COLLAB\DISPATCHES\STAGE_03\F05_EMI_PITCH_CLEANUP.md（新建）、
          AI_SYNC.md、ACCEPTANCE\STAGE_03.md、AI_WORKLOG_WORKBUDDY.md
是否动 CubeMX：否
备注：★ 方案 A 实证 +10 行（.h +1 / .c +9，volatile、COMM_ACTION_STOP 不清零、Init 清零），
      零改底盘算法/协议/26B 遥测；14 个手动 .c、0 Error/0 Warning；
      遗留 L1 错帧 E 偏高 / L2 Pitch 偶发抬头 / L3 静态补测缺失 → 不进阶段 5；
      ★ PITCH_ARRIVE_ERR_CNT 保持 20 cnt 不动，待 F05 清零后单独评估。
```

### 15:42 — F03 签收（Step 2 通过）+ 派发 F04（Step 3 融合收官）

```text
改了什么：F03 正式融合 Step 2（视觉链路 + B1 统一分发 + 强 EMI 验证）八项门禁全过并签收；
          派发 F04（Step 3 双轴视觉跟随 + 全车满载联合回归，融合收官单）。
涉及文件：主工程新增 dma.h/.c、vision.h/.c，修改 comm_uart.c(仅回调 6 行)、main.c 及
          CubeMX/Keil 生成文件；沙盒 AI_COLLAB\DISPATCHES\STAGE_03\F04_FUSION_STEP3.md（新建）、
          AI_SYNC.md、ACCEPTANCE\STAGE_03.md、AI_WORKLOG_WORKBUDDY.md
是否动 CubeMX：是（人类点选 USART3 PC10/PC11 + DMA1_Stream1_CH4 + IDLE 优先级 4）；F04 预计不动
备注：★ B1 唯一回调 comm_uart.c:218（USART1→原逻辑 / USART3→Vision_OnUartError）；
      四条视觉加固与 P1 全阶梯 1/2/3/4/5 实证；13 个手动 .c；
      强 EMI 下 USART3 ~30fps 无死锁；底盘/HC-12/400ms 零回归。
```

## 2026-12-25

### 13:10 — F02 签收（Step 1 通过）+ 派发 F03（Step 2）

```text
改了什么：F02 正式融合 Step 1（底盘+云台双轴）9 项门禁全过并签收；派发 F03（Step 2 视觉链路）。
涉及文件：主工程 breathing 新增 gimbal.h/.c，修改 oled.h/.c、main.c 及 CubeMX/Keil 生成文件
          （反重力/人类 F02 实现）；沙盒 AI_COLLAB\DISPATCHES\STAGE_03\F03_FUSION_STEP2.md（新建）、
          AI_SYNC.md、ACCEPTANCE\STAGE_03.md、AI_WORKLOG_WORKBUDDY.md
是否动 CubeMX：是（人类点选：6 GPIO + TIM6/7/8 + EXTI0/1、I2C1=400kHz、SysTick=3、StackSize=0x800）
备注：★ 现场闭环 PC6/PC7 接反（实测 LOST 锁死有效）与云台机械朝向 180° 对正车头 +
      Yaw ±90° 全线束扫角零干涉；底盘 11 个 .c 零触碰、P1 优先级实证、底盘零回归；
      F03 将新增 USART3/DMA/IDLE(4)、vision.h/.c 四条加固与 B1 统一回调分发。
```

## 2026-12-24

### 15:42 — 人类批准正式融合 + 派发 F02（Step 1）

```text
改了什么：人类明确批准启动正式融合（15:41），WorkBuddy 按 Codex PLAN_STAGE_04.md 拆 F02；
          登记文件锁，Step 0 门禁列为动手前人类确认项。
涉及文件：AI_COLLAB\DISPATCHES\STAGE_03\F02_FUSION_STEP1.md（新建，含 §9 提示词）、
          AI_COLLAB\AI_SYNC.md、AI_WORKLOG_WORKBUDDY.md
是否动 CubeMX：待人类按 F02 变更单执行（模型不改 .ioc）
备注：Step 1 只做底盘+云台双轴（不接视觉）：6 GPIO + TIM6/7/8 + EXTI0/1、
      I2C1=400kHz / StackSize=0x800 / P1 优先级、移植 gimbal.h/.c、
      OLED_RefreshPage 分页 + 双页 UI + 阻塞门控；禁止提前塞视觉/跟随/激光。
      主工程 breathing 由 F02 起改为允许改动，但禁改底盘 11 个 .c 与 I2C2/IMU。
```

### 15:20 — Codex 阶段 4 正式规划定稿收口

```text
改了什么：Codex 接 MiMo 完成阶段 4 总览与正式融合规划，B1/B2/B3 及附带决策全部拍板；
          WorkBuddy 核对归档，正式融合仍未启动。
涉及文件：breath\AI_COLLAB\PLAN_STAGE_04.md（404 行，Codex 产出）、
          breathing\docs\PROJECT_OVERVIEW.md（289 行，Codex 更新，分工表改「反重力」）；
          沙盒 AI_COLLAB\AI_SYNC.md、AI_WORKLOG_WORKBUDDY.md
是否动 CubeMX：否
备注：B1 统一错误回调分发 / B2 I2C1 400kHz + OLED_RefreshPage 分页 + 门控 /
      B3 采纳 P1；StackSize 0x400→0x800；OLED 双页切换；HC-12 云台命令本轮不新增；
      不做实体发射机构，激光指示后续独立小任务（上电默认关，CMD_STOP/目标丢失/超时均关）。
      ★ 主工程 breathing 零改动，等人类明确批准 + H1~H6 后再派 F02/F03/F04。
```

### 14:55 — F01 验收通过（融合前清点完成，条件就绪）

```text
改了什么：F01 融合前清点与冲突核对完成，产出 FUSION_PRECHECK.md；新建 STAGE_03 验收记录。
涉及文件：AI_COLLAB\FUSION_PRECHECK.md（新建，33KB）、ACCEPTANCE\STAGE_03.md（新建）、
          AI_COLLAB\AI_SYNC.md、AI_WORKLOG_WORKBUDDY.md
是否动 CubeMX：否
备注：硬件引脚/外设/DMA/时钟 100% 零冲突；4 项阻塞 B1(HAL_UART_ErrorCallback 重定义)、
      B2(OLED 90ms)、B3(SysTick-IMU 优先级)、B4(硬件整改+供电实测)。
      ★ 正式融合未启动，主工程 breathing 零改动，沙盒源码零改动。
```

### 10:30 — G03B 验收通过（沙盒阶段 4 全闭环）+ 派发 F01

```text
改了什么：G03B（TIM6/7 异步脉冲 + 变速平滑）实车验收通过；派发 F01（融合前清点与冲突核对）。
涉及文件：gimbal_bench.ioc / Core/Inc/tim.h / Core/Src/tim.c / stm32f4xx_it.c/.h
          （用户 CubeMX 增量启用 TIM6/7，优先级 1）；Core/Inc/gimbal.h、Core/Src/gimbal.c、
          Core/Src/main.c（反重力实现）；实测记录.md §7/§8；
          AI_COLLAB\AI_SYNC.md、ACCEPTANCE\STAGE_01.md、AI_WORKLOG_WORKBUDDY.md、
          DISPATCHES\STAGE_03\F01_FUSION_AUDIT.md（新建）
是否动 CubeMX：是（用户亲手点 TIM6/TIM7 + NVIC 优先级 1）；F01 不动 CubeMX
备注：★ 同向在线流式续帧 + 帧同步错峰刷 OLED（消微顿挫）；★ 真机验证 GIMBAL_LOST 锁死有效；
      ★ 融合风险：主工程 OLED 90ms 刷新 vs 视觉 30fps / 脉冲流式续帧；
      ★ 沙盒阶段 4 全部闭环（G01~G05+G03B），正式融合须人类批准 + Codex 总览。
```

### 09:50 — G05 验收通过 + 派发 G03B + 取消发射机构

```text
改了什么：G05（双轴视觉色块跟随闭环）实车验收通过；派发 G03B（TIM6/7 中断发脉冲 + 变速平滑）；
          用户决定不做实体发射机构，原 G06 开火互锁取消。
涉及文件：Core/Inc/follow.h、Core/Src/follow.c（新建）、Core/Src/main.c、Core/Src/vision.c
          （补清 CR1.PEIE）；实测记录.md §7/§8；
          AI_COLLAB\AI_SYNC.md、ACCEPTANCE\STAGE_02.md、AI_WORKLOG_WORKBUDDY.md、
          DISPATCHES\STAGE_01\G03B_TIM_PULSE.md（新建）
是否动 CubeMX：否（G05 未动；G03B 预计由用户增量启用 TIM6/TIM7）
备注：★ 竖屏 90° 装机（FOLLOW_MOUNT_VERTICAL=1）；★ 视觉第 4 条加固：成对清零 CR3.EIE + CR1.PEIE
      根治电机 EMI 导致的 USART3 中断死锁；★ G03B 优先级定为 1（低于 SysTick 0、高于 EXTI 2），
      安全参数零回归；激光指示（1 GPIO）后续可选、先跳过。
```

## 2026-12-23

### 21:40 — G04 验收通过 + 派发 G05

```text
改了什么：G04（视觉 MaixCAM 链路 + 色块坐标上屏）实车验收通过；派发 G05（双轴视觉跟随闭环）。
涉及文件：gimbal_bench.ioc / Core/Src/usart.c/.h / dma.c/.h / stm32f4xx_it.c/.h
          （用户 CubeMX 增量配置）；maixcam_blob_uart.py、Core/Inc/vision.h、Core/Src/vision.c
          （新建）、Core/Src/main.c（反重力实现）；实测记录.md §7；
          AI_COLLAB\AI_SYNC.md、ACCEPTANCE\STAGE_02.md（新建）、AI_WORKLOG_WORKBUDDY.md、
          DISPATCHES\STAGE_02\G05_VISION_FOLLOW.md（新建）
是否动 CubeMX：是（用户亲手点 USART3 PC10/PC11 + DMA1_Stream1_CH4 + IDLE 优先级 3）
备注：★ 视觉链路三条硬件加固必保留（PC11 内部上拉 + USART_CR3_ONEBIT + 清 EIE，
      根治 HSI 容差 + 无上拉导致的 NE/FE 错帧与周期性 TIMEOUT）；
      G05 只做跟随不接开火，先装机+方向标定，不改 gimbal.c/.h。
```

### 17:10 — G03 验收通过 + 派发 G04

```text
改了什么：G03（Pitch 轴驱动 + EXTI 反馈 + 机械限位钳位 + 双轴共存）实车验收通过；
          派发 G04（视觉 MaixCAM 链路打通 + 色块坐标上屏），并定死 12 字节视觉帧格式。
涉及文件：gimbal_bench.ioc / Core/Src/gpio.c / Core/Inc/main.h / Core/Src/stm32f4xx_it.c/.h
          （用户 CubeMX 增量配置生成）；Core/Inc/gimbal.h、Core/Src/gimbal.c、Core/Src/main.c
          （反重力实现）；实测记录.md §3/§4/§5/§6/§8（反重力/用户更新）；
          AI_COLLAB\AI_SYNC.md、ACCEPTANCE\STAGE_01.md、AI_WORKLOG_WORKBUDDY.md、
          DISPATCHES\STAGE_02\G04_VISION_LINK.md（新建，STAGE_02 目录新建）
是否动 CubeMX：是（G03 用户亲手点 PB0/PB1 EXTI0/1 + PC0/PC1/PC2；G04 预计配 USART3+DMA）
备注：★ Pitch 编码器 VCC=3.3V（PB0/PB1 为 TTa 非 5V 容忍，纠正 G03 提示词中 5V 的错误）；
      ★ 机械行程实测 228.7°（非原估 270°），软件钳位 ±100°；
      ★ 视觉帧格式定死 12B 二进制帧，G04 不做跟随（留 G05），G03B 平滑待排。
```

### 16:35 — G02 验收通过 + 派发 G03

```text
改了什么：G02（Yaw 单轴位置闭环）实车验收通过；派发 G03（Pitch 轴驱动 + 反馈 + 钳位）。
          修正实测记录 §3 的 Pitch 通道归属（第 2 路 → 第 1 路）、§4 补视角说明。
涉及文件：Core/Inc/gimbal.h、Core/Src/gimbal.c、Core/Src/main.c（反重力实现，用户烧录验证）；
          实测记录.md §3/§4/§8（反重力/用户更新）；
          AI_COLLAB\AI_SYNC.md、ACCEPTANCE\STAGE_01.md、AI_WORKLOG_WORKBUDDY.md、
          DISPATCHES\STAGE_01\G03_PITCH_AXIS.md（新建）
是否动 CubeMX：否（G02 未动；G03 预计由用户配 PB0/PB1 EXTI0/1 双边沿 + NVIC）
备注：★ 通道纠正 Yaw=D36A 第 2 路、Pitch=第 1 路；★ Pitch 编码器严格沿用 V2 §10 的
      PB0/PB1 → EXTI0/1 双边沿软件正交解码（与主工程融合零冲突，PA0/PA1/TIM2/TIM5 被底盘占用禁用）；
      期间用户更换了新 STM32F407VET6 核心板，全链路验证完好。
```

## 2026-12-05

### 21:10 — G01 验收通过 + 派发 G02

```text
改了什么：G01（真编码器接线与读数验证）回传核对通过、验收归档；派发 G02（Yaw 单轴位置闭环）。
涉及文件：AI_COLLAB\AI_SYNC.md、ACCEPTANCE\STAGE_01.md、AI_WORKLOG_WORKBUDDY.md、
          DISPATCHES\STAGE_01\G02_YAW_CLOSED_LOOP.md（新建）
是否动 CubeMX：否
备注：G01 零代码改动，仅用户填了实测记录.md §1/§4/§6；G02 预计改 gimbal.h/.c、main.c。
```

### 20:39 — 编码器读数符号修正

```text
改了什么：TIM8 编码器 16 位计数绕回，反转时读数跳 65535 而非负数。
          读数由 (int32_t)__HAL_TIM_GET_COUNTER(&htim8) 改为
          (int16_t)(uint16_t)__HAL_TIM_GET_COUNTER(&htim8)；
          显示格式符 %ld 改为 %d。
涉及文件：Core/Src/main.c（while 循环内两行）
是否动 CubeMX：否
备注：用户实测反馈触发；根因是 16 位寄存器强转 32 位不改变符号解释。
```

### 20:47 — 建立协作文档体系 + 派单 G01

```text
改了什么：新建 AI_COLLAB\ 目录体系（README/AI_SYNC/AI_WORKLOG/CHANGELOG/
          DISPATCHES/ACCEPTANCE）；写派单 G01《真编码器接线与读数验证》
          （含 §11 可复制提示词）。
涉及文件：AI_COLLAB\ 下全部新建文件
是否动 CubeMX：否
备注：参考主工程 breath\AI_COLLAB 的组织方式；方案权威文档不复制，仍指主工程。
```

---

## 更早（沙盒建立阶段，补记）

```text
- CubeMX 最小工程建立，168MHz；PA0/PA1 翻转验证 GPIO
- STEP1=PA2/DIR1=PA3/EN1=PA4 配 User Label；EN 高电平使能验证通过
- gimbal.c/h 骨架：Gimbal_Init() + Gimbal_Step(uint32_t steps)
- 3200 脉冲/圈标定（MS1/2/3 全 OFF = 1/16 细分）
- TIM8 编码器模式配置（PC6/PC7，四倍频，DIV1，Filter=4），手碰验证计数变化
- OLED 接入（I2C1 PB6/PB7），显示 YAW CNT 调试
- Gimbal_Step(800) 注释（消除上电 OLED 8 秒黑屏）
以上细节见 Keil 工程根 README.md 与 实测记录.md。
```
