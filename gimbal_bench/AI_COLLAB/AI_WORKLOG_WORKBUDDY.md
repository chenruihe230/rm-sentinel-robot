# WorkBuddy 工作流水（云台沙盒）

> 我的判断、待办、交接记录。不记实测数据（那在 `实测记录.md`），不记代码改动流水（那在 `CHANGELOG.md`）。
> 维护：WorkBuddy ｜ 追加式

---

## 2026-12-05

### 20:47 — 派单体系落地

- 用户要求：派单做 md 记录，参考小车工程 `breath\AI_COLLAB` 的做法。
- 已在沙盒建 `AI_COLLAB\` 完整体系：README（索引）、AI_SYNC（状态板）、AI_WORKLOG（本文件）、CHANGELOG、DISPATCHES\STAGE_01\、ACCEPTANCE\。
- 派单 G01《真编码器接线与读数验证》已写全文，含 §11 可复制提示词（给反重力整段粘）。
- 边界：方案权威文档仍指主工程 AI_COLLAB，本目录只放协作过程文档，不复制副本。
- 分工已切换（用户 20:41 裁定）：反重力直接带写代码，我转派单+规划+指挥。已同步 MEMORY.md 与今日工作日志。

### 20:39 — 编码器读数符号修正

- 用户反馈："反转跳到 65535，应该用有符号整数"。
- 我第一次误判为 `Gimbal_Step(uint32_t)` 的问题，给出 `int32_t` 方案 —— **错**。
- 用户澄清后定位真因：**TIM8 CNT 是 16 位寄存器**，`(int32_t)` 强转把 65535 当正数，不会变 -1；必须先 `(uint16_t)` 再 `(int16_t)`。
- 用户说"你给改一下"，已落地改 `main.c` 两行：读数强转 + `%ld`→`%d`。
- 教训：涉及寄存器位宽，先确认硬件位宽再谈符号；16 位计数绕回是这类问题的典型坑。

### 21:10 — G01 收口 + 派发 G02

```text
- 反重力回传 G01：VCC=5V、端子顺序 GND/Z/PWM/B/A/VCC、A→PC6/B→PC7、
  顺转增/逆转显示负数、~4002 计数/圈可复现、零代码改动。
- 我核对回传 vs 实测记录.md §1/§4/§6：一致，G01 五项验收全过 → 验收通过。
- 已更新：AI_SYNC（§2 状态/§5 待办/§6 广播/§7 易错点）、ACCEPTANCE/STAGE_01（填实测+勾验收）、
  CHANGELOG。
- 收口时发现：DIR1(PA3) 电平↔转向映射仍空白 —— G01 禁止发脉冲故未测，不算漏项，
  但 G02 闭环方向依赖它 → 已列为 G02 W1 第一前置必测项。
- G02《Yaw 单轴位置闭环》派单已写（DISPATCHES/STAGE_01/G02_YAW_CLOSED_LOOP.md），
  含 §11 可复制提示词。定死的关键点：DIR 映射先测、编码器 4000 计数≠步进 3200 脉冲（1:1.25）、
  目标限幅 ±90°、最大步数 1600、丢步检测禁无限补发、上电不动。
```

### 12-23 16:35 — G02 收口 + 派发 G03

```text
- 反重力回传 G02：DIR 映射明确（DIR=0 逆时针 cnt 增 +1001 / DIR=1 顺时针 -1001@800脉冲）、
  1.25125 cnt/step 吻合理论 1.25、+45°→+44.9°(ERR+1)/-45°→-44.7°(ERR-3)、上电不动、
  安全参数齐全、禁改文件零触碰。我核对 gimbal.h/.c、main.c、实测记录.md：一致 → G02 验收通过。
- ★ 收口抓到两个文档不一致并修正：
  ① 实测记录 §3 开头已改 Yaw=D36A 第 2 路，但下面仍写"Pitch 轴（第 2 路）"→ 改为第 1 路
     （ST1/DIR1/EN1），否则 G03 接 Pitch 会接错通道；
  ② §4 G01"手转顺时针 cnt 增"与 W1"俯视 DIR=0 逆时针 cnt 增"表面矛盾 → 标注视角不同（看电机尾轴
     vs 云台正上方俯视），同一物理方向，闭环以 W1 映射为准。
- ★ 裁决撤回（16:40，用户纠正）：我一度裁决 Pitch 编码器改用 TIM2 PA0/PA1 硬件编码器，
  理由是"沙盒 TIM1~5 全空闲" —— **错**。用户指出引脚方案必须与主工程融合零冲突。
  核对 breathing.ioc：PA0/PA1=M3_1/M3_2=TIM5_CH1/CH2(Locked=true, 底盘编码器)，
  PA5/PB3=TIM2_CH1/CH2(M4 底盘编码器)，全被占；V2 §10 的 PB0/PB1/PC0/PC1/PC2/PC6/PC7/
  PC10/PC11/PA2/PA3/PA4 才是在主工程 ioc 中核对过的空闲脚。
  已全量撤回改回 V2 §10：Pitch 编码器 PB0/PB1 → EXTI0/1 双边沿软件正交解码（4 倍频 4000 计数/圈），
  G03 派单、AI_SYNC、CHANGELOG 同步修正。
- ★ 教训：沙盒板物理空闲 ≠ 融合不冲突；任何引脚/外设变更先核 breathing.ioc 与 V2 §10 资源总账。
- G03《Pitch 轴驱动 + 反馈 + 钳位》派单已写，含 §11 可复制提示词。
  定死：Pitch 接 D36A 第 1 路、上电目标=中位不是 0°、EN 不切防重力下坠、机械限位硬钳位留 5° 余量、
  双轴非阻塞共存。G02 遗留的轻微卡顿单列 G03B（TIM6 中断发脉冲），不塞进 G03。
```

### 12-23 17:10 — G03 收口 + 派发 G04

```text
- 反重力回传 G03：PB0/PB1 EXTI0/1 双边沿 4 倍频软件正交解码、3.3V 供电、
  机械总行程实测 228.7°（-114.8°~+113.9°，非原估 270°）、钳位 ±100° 留 >=13.9° 余量、
  +30°/-30° 偏差 0.1°~0.2°、越界 +200° 钳位不顶挡块、双轴共存 Yaw +45° 偏差 0.5°。
  核对 gimbal.h/.c、main.c、实测记录.md 一致 → G03 验收通过。
- ★ 认账：我在 G03 提示词 W1 写了「Pitch 编码器 VCC→5V」，是错的。
  PB0/PB1 为 TTa 非 5V 容忍（上限 3.6V），反重力查手册改用 3.3V 避免烧板，
  已写入 AI_SYNC §6 广播 + §7 易错点 + 验收记录，融合主工程时也必须 3.3V 或电平转换。
  教训：涉及 GPIO 电压先查数据手册引脚容忍类型，不能把 Yaw 的 PC6/PC7 5V tolerant 套到 Pitch 的 PB0/PB1。
- G04《视觉 MaixCAM 链路打通 + 色块坐标上屏》派单已写（DISPATCHES/STAGE_02/G04_VISION_LINK.md），
  含 §11 自包含提示词。★ 我拍板定死 12 字节定长二进制帧（0xAA55 + len + type + cx/cy/area + XOR + 0x0D），
  之前 VISION_MAIXCAM_INTERFACE §4 只是建议；范围定死为「链路+上屏，不做跟随」，跟随留 G05、
  开火留 G06，建议 G05 前先做 G03B（TIM6/7 中断平滑）。
```

### 12-23 21:40 — G04 收口 + 派发 G05

```text
- 反重力回传 G04：12B 帧链路打通、30fps、NO_TGT/TIMEOUT 正常、双轴无回归、0 Error 0 Warning。
  核对 vision.h/.c、maixcam_blob_uart.py、实测记录.md §7 一致 → G04 验收通过。
- ★ 现场排障经验（融合主工程必须保留）：HSI 168MHz 对 115200 有容差 + PC11 无上拉 →
  NE/FE 错帧、HAL 强杀 DMA 致周期性 TIMEOUT；Vision_StartRxDma() 补三条硬件加固根治：
  PC11 内部上拉 + USART_CR3_ONEBIT + 清 EIE。已写入 AI_SYNC §2/§6/§7 与 STAGE_02 验收。
- G05《双轴视觉色块跟随闭环》派单已写（DISPATCHES/STAGE_02/G05_VISION_FOLLOW.md），
  含 §11 自包含提示词。★ 定死：W1 先装机+方向标定（相机朝向决定符号，不许猜）；
  映射初值 10px 死区 / 0.25°/px / 跟随限幅 ±60° / 3°每帧限速；
  NO_TGT/TIMEOUT 立即停跟随保持当前位（不回中位、不乱转）；不接开火（G06）；不改 gimbal.c/.h。
- 规划：若 G05 顿挫影响跟随精度，先插 G03B（TIM6/7 中断发脉冲）再复测。
```

### 12-24 09:50 — G05 收口 + 派发 G03B + 发射机构取消

```text
- 反重力回传 G05：竖屏 90° 装机（FOLLOW_MOUNT_VERTICAL=1，dx=cy-120/dy=cx-160，
  YAW_SIGN=-1/PITCH_SIGN=+1）、KP=0.22、2.5°/帧限速、目标追踪跑通、NO_TGT/TIMEOUT 锁停当前位。
  核对 follow.h/.c、vision.c、实测记录.md §7/§8 一致 → G05 验收通过。
- ★ 底层发现归档（融合必留）：HAL_UARTEx_ReceiveToIdle_DMA 默认置 CR1.PEIE，
  此前只清 CR3.EIE 不够，电机 EMI 触发 FE/NE 时 HAL_UART_IRQHandler 进错误分支且
  ErrorCode==0 提前 return、未清 IDLE 标志 → 100% USART3 中断死锁；
  成对清零 CR3.EIE + CR1.PEIE 根治（现为第 4 条视觉加固），另串口短整线双绞远离 12V 电机线。
- ★ 用户决策：不做实体发射机构 → 原 G06 开火互锁取消；激光指示（1 GPIO）后续可选、先跳过。
- G03B《TIM6/TIM7 定时中断发脉冲 + 变速平滑》派单已写（DISPATCHES/STAGE_01/G03B_TIM_PULSE.md），
  含 §11 自包含提示词。★ 优先级裁决 = 1（不是用户/反重力建议的 0）：
  SysTick=0 保 1ms HAL 时基/融合后 1ms PID，TIM6/7=1 高于 EXTI=2 保脉冲节拍，USART3 IDLE=3 最低；
  同级 0 会与 SysTick 互阻。PSC=8400-1(10kHz)、梯形变速、保守上限 400~500 步/秒起测，
  安全参数零回归，端到端总延迟待 G03B 后补测。
```

### 12-24 10:30 — G03B 收口（沙盒阶段 4 全闭环）+ 派发 F01

```text
- 反重力回传 G03B：TIM6/7 异步脉冲 + 5 步梯形变速，双轴并行、跟随丝滑度用户确认「ok很好了」；
  Yaw +45°→+44.5°(0.5°)、越界钳位 +90°/+100°、30fps 无回归、NO_TGT/TIMEOUT 锁停、上电不动。
  核对 gimbal.h/.c、main.c、tim.c、实测记录.md §7/§8 一致 → G03B 验收通过。
- ★ 两项实车排查出的关键优化（融合必带走）：同向在线流式续帧（消 10Hz 启停顿挫）+
  帧同步错峰刷 OLED（SSD1306 刷新 ~23.6ms，仅在视觉帧间空窗刷，避免抽干脉冲缓冲）；
  另 Gimbal_IsSafeForBlockingIO() 门控长阻塞 I/O。
- ★ 真机意外验证 GIMBAL_LOST 保护：Pitch 编码器杜邦线松脱 → PS:LOST 锁死不补发、EN2 保持未下坠。
- ★ 融合风险识别：主工程 OLED I2C1 刷新约 90ms（惯性导航阶段实测），远大于沙盒 23.6ms，
  融合时必须专项评估并保留门控/错峰机制；硬件需换 Pitch 编码器加长线+扎带。
- F01《主工程融合前清点与冲突核对》派单已写（DISPATCHES/STAGE_03/F01_FUSION_AUDIT.md），
  只读/文档单，唯一产出 FUSION_PRECHECK.md，不碰主工程与任何源码；含 §9 可复制提示词。
- 正式融合须人类批准 + Codex 阶段末总览（正式文档归 Codex 接 MiMo）。
```

### 12-24 14:55 — F01 收口（融合前清点完成，条件就绪）

```text
- 反重力回传 F01：产出 AI_COLLAB\FUSION_PRECHECK.md（33KB），我核对主工程与沙盒源码
  自 10:30 起零改动，红线守住。
- 结论「条件就绪 Conditional Go」：12 新增 GPIO / TIM6-8 / EXTI0-1 / USART3 /
  DMA1_Stream1_CH4 / 时钟树 100% 零冲突；但源码实查挖出 4 项阻塞：
  B1 HAL_UART_ErrorCallback 重定义（comm_uart.c:218 vs vision.c:270，L6200E）；
  B2 主工程 I2C1=100kHz→OLED ~90ms 抽干脉冲缓冲（推荐 400kHz + 分页刷新 ~3ms + 保留门控）；
  B3 主工程 SysTick=15 且每 10ms 同步轮询 IMU 400μs~2ms，不能硬套 SysTick=0
     （推荐 P1：TIM6/7=1 > EXTI=2 > SysTick=3 > USART3=4 > USART1=5）；
  B4 硬件整改 H1~H6 + 满载 12V 供电实测。
- 已新建 ACCEPTANCE\STAGE_03.md，同步板 §1/§2/§5/§6/§7 全面更新。
- ★ 正式融合未启动：等人类拍板放开主工程铁律 + 硬件整改 + Codex 阶段末总览定夺 B1/B2/B3。
- 教训归档：融合前清点必须读主工程源码（不能只看 .ioc），否则 B1 回调重定义与 B3 SysTick-IMU
  阻塞会到链接/实车阶段才爆。
```

### 12-24 15:02 — 出 Codex 决策速览卡

```text
- 用户确认硬件 H1~H6 都可整好，要求整理「跟 Codex 说啥」。
- 已产出 AI_COLLAB\BRIEF_FOR_CODEX_STAGE_04.md（照小车工程 BRIEF_FOR_CODEX.md 的一页速览卡格式）：
  一句话现状 + 硬事实 + 要 Codex 拍板的 B1/B2/B3 三项架构决策（附 StackSize/OLED UI/HC-12 命令）、
  交付物清单、4 步融合顺序、H1~H6 整改摘要、细节指针、红线。
- 分工重申：Codex 接 MiMo 出阶段 4 总览与正式融合规划（正式文档归 Codex）；
  人类拍板放开主工程铁律；WorkBuddy 拆融合派单收口；反重力按单落地。
```

### 12-24 15:20 — Codex 阶段 4 规划定稿收口

```text
- 用户转达 Codex 阶段末总览与正式融合规划已完成，我核对两份正式文件：
  breath\AI_COLLAB\PLAN_STAGE_04.md（404 行，15:13）与 breathing\docs\PROJECT_OVERVIEW.md
  （289 行，15:13），分工表已统一「反重力」，无 Argon 残留。
- 拍板结果全部归档进 AI_SYNC §1/§2/§5/§6：
  B1 按 USART1/USART3 统一分发；B2 I2C1 400kHz + OLED_RefreshPage 分页 + 阻塞门控；
  B3 采纳 P1（否决现阶段 P2）；StackSize 0x400→0x800；OLED 底盘页/云台视觉页切换；
  HC-12 云台模式命令本轮不新增；不做实体发射机构；激光指示后续独立小任务
  （上电默认关，CMD_STOP/目标丢失/通信超时均须关）。
- ★ 正式融合仍未启动，主工程 breathing 零改动；不擅自派 F02/F03/F04，
  严格等人类明确批准 + H1~H6 硬件整改后再拆单。
```

### 12-24 15:42 — 人类批准启动正式融合 + 派发 F02

```text
- 人类明确批准（15:41）→ 正式融合 Step 1 启动，按 Codex PLAN_STAGE_04.md §五拆 F02。
- 派单 F02《正式融合 Step 1：底盘 + 云台双轴（不接视觉）》已写
  （DISPATCHES/STAGE_03/F02_FUSION_STEP1.md，含 §9 自包含可复制提示词）。
- 严控范围：只做 6 GPIO + TIM6/7/8 + EXTI0/1、I2C1=400kHz、StackSize=0x800、
  P1 优先级、移植 gimbal.h/.c、OLED_RefreshPage 分页 + 双页 UI、门控机制；
  不新增 USART3/DMA/IDLE，不移植 vision/follow/MaixPy，不动 B1（F03 做），
  不写激光/发射机构/HC-12 云台模式命令。
- Step 0 门禁列为动手前人类逐项确认项（H1~H6、breathing 基线 Git 标签+整包备份可恢复、
  供电共地、CubeMX 变更单）。
- 文件锁已登记：反重力持 gimbal.h/.c、oled.h/.c、main.c；人类持 .ioc 与 CubeMX 生成文件。
- 同步板 §1/§2/§4/§5/§6 全面更新。
```

### 12-25 13:10 — F02 签收（Step 1 通过）+ 派发 F03

```text
- 反重力回传 F02：Step 0 门禁全过、Step 1 九项门禁全过。git status 核对禁改底盘 11 个 .c
  零触碰；motor.c 仅 F02 前已有 2 行中文注释（git diff 实证）；i2c.c 仅改 100000→400000 一行；
  P1 优先级 1/2/3/5 代码实证；12 个手动 .c 齐备；0 Error/0 Warning。
- ★ 现场闭环两处硬件问题：① 合车 PC6/PC7 接反 → 实测触发 GIMBAL_LOST 锁死验证有效，
  对调后双轴到位；② 云台机械朝向朝车尾 + Yaw 线束偏置 → 人类机械旋转底座 180° 对正车头，
  带全线束 Yaw ±90° 扫角零干涉。两者均已写入 STAGE_03 验收。
- F02 新增 Gimbal_SafeHoldCurrent() 联动 400ms 断链锁停云台（EN 保持高），
  B2 落地 OLED_RefreshPage 分页 ~3ms + 双页轮换 + 门控，ExtendInFlight 临界区升级 PRIMASK。
- 已签收 F02 并按 Codex Step 2 派发 F03（DISPATCHES/STAGE_03/F03_FUSION_STEP2.md，
  含 §10 提示词）：USART3 PC10/PC11 + DMA1_Stream1_CH4 + IDLE(4)、移植 vision.h/.c 四条加固、
  B1 统一 HAL_UART_ErrorCallback 分发、云台静止、强 EMI 验证；指针 13 个手动 .c。
- 文件锁已更新：反重力持 vision.h/.c、comm_uart.c(仅回调)、main.c；人类持 .ioc。
```

### 12-26 15:42 — F03 签收（Step 2 通过）+ 派发 F04（融合收官单）

```text
- 反重力回传 F03：Step 2 八项门禁全过。核对实证：全工程 HAL_UART_ErrorCallback 仅 1 处
  (comm_uart.c:218)，git diff 确认仅加 6 行分发、USART1 分支原样；P1 全阶梯 1/2/3/4/5 对上；
  13 个手动 .c 齐备；0 Error/0 Warning；禁改底盘 11 个 .c、gimbal/oled 零触碰。
- ★ 强 EMI 实测通过：底盘四轮转动 + D36A 12V 保持 + MaixCAM 30fps + HC-12 在线，
  USART3 维持 ~30fps 无死锁、无高频 TIMOUT；NO_TGT/TIMOUT 正常；底盘与 HC-12/400ms 零回归。
- 已签收 F03 并按 Codex Step 3 派发 F04（DISPATCHES/STAGE_03/F04_FUSION_STEP3.md，
  含 §8 提示词）：移植 follow.h/.c、开启 Follow_Update、帧同步错峰 + OLED 分页、
  静态/底盘运动中/全车满载三类回归。★ 融合独有安全联动：急停(CMD_STOP)与 400ms 超时
  须同时作用于底盘与云台，Follow_Update 不得绕过 Gimbal_SafeHoldCurrent 强行续跟。
- 顺手补录强 EMI 瞬间 F/E/U；评估 F02 遗留 Pitch 阶跃死区余量并回报（不改安全参数）。
- 文件锁已更新：反重力持 follow.h/.c、main.c；本单预计无需改 .ioc。
```

### 12-26 15:50 — F04 方案 A 精准豁免裁决

```text
- 反重力实查发现 F04 内部冲突：门禁 #6 要求 CMD_STOP 急停同时作用于底盘与云台，
  但禁改 comm_*.c 且 comm_session.h 仅公开 commTimedOutFlag；comm_session.c:86 CMD_STOP
  只调 Comm_Action_Abort()+Chassis_ForceStop() 后 return，link.py 随后每 ~170ms 发 CMD_POLL
  心跳，无公开变量可区分 CMD_STOP 与松手停车 CMD_VEL(0,0)。我核对源码实证属实。
- 拍板方案 A 放行（与 F03 comm_uart.c 6 行豁免同级）：仅 comm_session.h/.c 新增只读标志
  commEmergencyStopFlag（约 6~8 行：CMD_STOP 置 1、非 CMD_POLL 新指令统一入口清 0、CMD_POLL
  心跳期间保持 1、未连 HC-12 为 0），零改底盘算法/HC-12 协议/26B 遥测。
  Follow_Update 由 commTimedOutFlag || commEmergencyStopFlag 统一门控，OLED 显示 ESTOP。
- F04 派单 §0/§3/§5/§6/§8 与同步板广播已同步修订。方案 B 会致门禁 #6 缺半条，不采纳。
```

### 12-26 17:38 — F04 有条件收口 + 派发 F05（遗留清零）

```text
- 反重力回传 F04：git diff 实证方案 A 豁免 +10 行（.h +1 / .c +9）且比批复更严谨
  （volatile / CMD_ACTION_STOP 不清零 / Init 清零）；14 个手动 .c；禁改文件零触碰；
  边走边识别、CMD_STOP/400ms 双停联动、12V 满载稳定；强 EMI F=26~30 未死锁。
- 但三项遗留未清零：L1 错帧 E 偏高（只动云台 999 / 地上跑 102；PC10↔IO12 插着 F:0/E:551）、
  L2 Pitch 偶发抬头抽搐（疑 PC1→D36A DIR1 接触偶松或线束/上方误框）、
  L3 静态 NO_TGT/TIMOUT/四方向收敛读数未补录（门禁 #3 缺实测）。
- ★ 裁决「有条件收口 Conditional Pass」：不宣布阶段 4 全绿、不进阶段 5；
  派 F05 短平快清零单（硬件单向串口+分槽+PC11 外部 2.2k~4.7kΩ 上拉、DIR1/编码器复查、
  Pitch 抬头先证据后代码、静态与强 EMI 补测）。
- ★ Pitch 死区裁决：PITCH_ARRIVE_ERR_CNT 保持 20 cnt 不动，避免与 L2 硬件排查混淆归因，
  清零后再单独评估定点紧死区 vs 跟随外环滞回。
- 已更新同步板、STAGE_03 验收（F04 有条件通过）、CHANGELOG、索引；文件锁转 F05。
```

### 12-28 15:45 — F05 v2 交付，阶段 4 带已知限制正式收口

```text
- 核对实证：git status 禁改红线全守住；零硬件动作；改动仅 4 文件
  （maixcam_blob_uart_v5_f04.py v5.3-F05、follow.h/.c、main.c）；
  PITCH_ARRIVE_ERR_CNT=20、vision.c 四条加固、P1 优先级 1/2/3/4/5 全未动；
  14 个手动 .c、hex 95,247B @12-28 15:21:45 晚于源码。
- Pitch 抬头软件侧未能压制（上机视觉链路一直 TIMOUT + LAB 色块光照敏感），
  人类裁定不再在色块方案上排查，按 F05 v2 一轮退出条件收口，不开第二轮单。
- 静态四方向/NO_TGT/TIMOUT/LOST 补测顺延至阶段 5 换 YOLO 后一次性验收。
- 登记已知限制 L1~L4 移交阶段 5；新建 BRIEF_FOR_CODEX_STAGE_05.md 一页速览卡，
  附人类三项阶段 5 需求：YOLO 升级(12B 帧不变) / OLED 精简 / 视觉自主趋近。
- 同步板、STAGE_03 验收、CHANGELOG、索引、文件锁（释放）全更新。
```

### 12-28 15:57 — Codex 阶段 5 正式规划定稿收口

```text
- 核对两份正式文件：breath\AI_COLLAB\PLAN_STAGE_05.md（413 行，15:49）与
  breathing\docs\PROJECT_OVERVIEW.md（305 行，15:50）；分工表统一「反重力」，
  明确「阶段 5 未获人类批准前，不派实现单、不改源码」；源码/.ioc/hex 零改动。
- 规划要点：P0 YOLO / P1 OLED 精简 / P2 模式二视觉自主趋近；
  S5-01 YOLO → S5-02 L4 静态补测(YOLO 后第一道实车门禁，未过不得进 OLED 与模式二)
  → S5-03 OLED 精简 → S5-04 模式二 → S5-05 安全联动与故障注入 → S5-06 全车联合回归；
  模式二经 Chassis_SetVelocity(vx,omega) 走现有 1ms 差速运动学，方案 A 急停/超时仍最高优先级。
- 已更新同步板 §1/§2/§5/§6、索引权威文档指针；未派 S5-01，等人类明确批准启动阶段 5。
```

### 12-28 16:00 — 人类批准阶段 5 + 派发 S5-01（YOLO 视觉前端）

```text
- 人类 15:58 明确批准启动阶段 5；按 PLAN_STAGE_05.md §四/§九 拆 S5-01（P0）。
- 新建 DISPATCHES\STAGE_04\S5_01_YOLO_FRONTEND.md（含 §9 自包含可复制提示词）：
  MaixCAM Pro NPU YOLO 替换纯 LAB 色块；★ 12B 帧完全不变、STM32 vision.c/通信层零改动，
  旧 maixcam_blob_uart_v5_f04.py 零改作回滚基线；新建 TOOL\maixcam_yolo_uart.py + 模型。
  W1 阻塞项：竖屏 90° 下 YOLO 输出 cx/cy/area 必须与旧脚本物理画面坐标一致
  （不交换 x/y、不旋转、不归一化；area 为 uint16 像素面积，无目标发 0）。
- 登记文件锁（反重力持 TOOL 新建脚本/模型，人类持阶段 4 基线备份与模型来源确认）；
  同步板 §1/§2/§4/§5/§6 与索引、CHANGELOG 全更新。
```

### 12-29 10:30 — S5-01 核心交付签收 + 派发 S5-02（L4 静态补测）

```text
- 核对实证：git diff --stat -- breathing/ 为空、hex 仍 95,247B @12-28 15:21:45、
  旧色块脚本 8,270B @12-28 15:18:59 零改；新脚本 maixcam_yolo_uart.py 11,067B，
  pack_blob_frame 逐字沿用、320×240 物理坐标不交换/不旋转/不归一化、
  rm_default_comm_listener + pinmap A16 + NPU 前开串口排障到位。
- 裁决：S5-01 核心交付签收；定量光照/NO_TGT/TIMEOUT 读数按 Codex 规划并入 S5-02
  一次性补测，不重复开单；新建 ACCEPTANCE\STAGE_04.md 归档 W1 四方向对比与实测数据。
- 人类后续优化需求登记（不塞进 S5-02）：Yaw 跟随限幅 60° 可放宽、ARR_FOLLOW=11(47°/s) 略慢、
  OLED 精简待 S5-03。
- 已派 S5-02（DISPATCHES\STAGE_04\S5_02_L4_STATIC_VERIFY.md）：纯实测单 W1~W8，
  GIMBAL_LOST 不强求拆线（不愿动线则如实标注沿用基线）；同步板/索引/CHANGELOG 全更新。
```

### 12-29 11:00 — S5-02 有条件通过 + 派发 S5-02B（P_INH 时序失配修复）

```text
- 核对实证：git diff --stat -- breathing/ 为空、hex 95,247B @12-28 15:21:45、
  YOLO 与旧色块脚本零改；纯实测单红线守住。
- 门禁裁决：右/左/下收敛精准（残余 -2,+1 / +3,0 / -18,+16 px，F38~39 E0 U0）、
  NO_TGT/方案 A 双停/底盘满载零回归、30s 抬头未复现、GIMBAL_LOST 按 W4 沿用基线；
  但上方向残余 +21,+82 / +15,+57 px（收敛失败），根因 = FOLLOW_PITCH_UP_STREAK_MAX=12U
  在 YOLO 38~39fps 下仅 ~0.31s 误拦正常上抬。
- 裁决 Conditional Pass，不放行 S5-03；派 S5-02B（follow.h 新增 FOLLOW_PITCH_INHIBIT_EN=0 +
  follow.c 两处条件加开关，3~5 行；严禁把 STREAK_MAX 改 0 会首帧恒真误触发）+ 上方向复测。
- 已知项登记：L5 P_INH 时序失配(S5-02B 修)、L6 强背光识别不到(后续补拍 ~40 张逆光图重训)、
  L7 中心慢摆/Yaw 限幅 60°/ARR_FOLLOW=11 提速(后续手感单)。
- 已更新 ACCEPTANCE/STAGE_04.md §5、同步板、索引、CHANGELOG、文件锁。
```

### 12-29 11:15 — S5-02B ✅ 通过，S5-02 门禁闭环 + 派发 S5-03

```text
- 核对实证：git diff 仅 follow.h +1 / follow.c 2 处条件前置 FOLLOW_PITCH_INHIBIT_EN=0，
  uvoptx 为 Keil 自动 IDE 状态，uvprojx 零改；新 hex 94,887B @12-29 11:03:16。
- 上方向 F05 HOLD（无 P_INH），Y -3.2/-2.6、P +27.6/+27.5、CX149/CY111 →
  残余 (-9,-11)px 进 ±12px 核心死区（远优于 ±18px 门禁），F40 E0 U0；
  三方向/NO_TGT/TIMOUT/方案 A 双停/30s 抬头零回归 → L4 第一道实车门禁全闭环，L5 修复。
- 派 S5-03（DISPATCHES\STAGE_04\S5_03_OLED_SIMPLIFY.md）：严格按 PLAN_STAGE_05 §四/§六，
  车端 OLED 双页精简（页0 通信与安全、页1 视觉与云台），删 RPM/PWM/里程计显示留给上位机；
  沿用 OLED_RefreshPage ~3ms + Gimbal_IsSafeForBlockingIO + 3s 轮换；APPROACH 仅显示预留；
  仅允许改 main.c。
- 已更新 ACCEPTANCE/STAGE_04.md §6、同步板、索引、CHANGELOG、文件锁。
```

### 12-29 11:30 — S5-03 ✅ 通过 + 派发 S5-04（模式二视觉自主趋近）

```text
- 核对实证：git status 仅 main.c(+120/-69)、已签收 follow.h/.c、Keil 自动 uvoptx；
  新 hex 94,551B @12-29 11:16:52；页0 通信与安全、页1 视觉与云台，3s 轮换清晰，
  F39 E0 U3U:0，车端无 RPM/PWM/里程计，上位机 TOOL\hmi 完整零回归，方案 A/NO_TGT/TIMOUT/30s 抬头零回归。
- 派 S5-04（DISPATCHES\STAGE_04\S5_04_VISUAL_APPROACH.md）：按 Codex §五，
  新建 approach.h/.c(15 手动 .c)，Chassis_SetVelocity 唯一入口，禁直接 PWM/禁倒车/
  低速/面积滞回/实车标定(硬护栏 vx≤0.2m/s、|omega|≤0.5rad/s)；
  0x30 CMD_VISUAL_APPROACH + 0x31 TELEMETRY_VISUAL_APPROACH 只增不改旧 26B 遥测；
  ★ 内建安全强制退出链(Chassis_ForceStop + Gimbal_SafeHoldCurrent + 退出趋近 + 0x31 上报)，
  方案 A 最高优先级；要求空旷地面+人工监护；故障注入专项压测留 S5-05。
- 已更新 ACCEPTANCE/STAGE_04.md §7、同步板、索引、CHANGELOG、文件锁。
```

### 12-29 12:10 — S5-04 ✅ 通过 + 派发 S5-05（安全联动与故障注入专项）

```text
- 核对实证：approach.h/.c 新建、uvprojx +5 → 15 个手动 .c，hex 101,346B @11:54:57；
  硬护栏 vx≤0.20/|omega|≤0.50/vx≥0、Chassis_ForceStop + Gimbal_SafeHoldCurrent 在代码里，
  0x30/0x31 只增不改旧 26B 遥测，B1 回调与底盘/云台/视觉内核零改。
- 两轮实车标定参数表、左右转向与 9 项强制双停链逐条实证齐全；人类后续意愿
  （护栏 0.20/0.50 体感偏慢、死区 3.5°/5.5° 微调较频）登记待 S5-05 后再评估。
- 派 S5-05（DISPATCHES\STAGE_04\S5_05_FAULT_INJECTION.md）：纯压测单，
  W1 单故障 9 项注入 + W2 组合边界 + W3 恢复语义与安全锁存 + W4 零回归；
  ★ 暴露真 bug 只回报证据链由 WorkBuddy 裁决，严禁擅自改代码调参/放宽护栏。
- 已更新 ACCEPTANCE/STAGE_04.md §8、同步板、索引、CHANGELOG、文件锁。
```

### 12-30 10:10 — S5-05 ✅ 通过 + 派发 S5-06（阶段 5 收官单）

```text
- 零改动实证：hex 101,346B @11:54:57、approach.h/.c、main.c、YOLO 脚本全未变，
  git diff --stat 与 S5-04 交付态完全一致；15 个手动 .c 与硬护栏未触碰。
- 裁决：✅ 签收（9/9 故障全路径代码审计 + 0x31 fault=1~9 映射 + S5-04 关键 5 项实车实证 +
  人类综合签收「都没问题」）；未逐条抄录的注入瞬间 vx/omega/area 与双停耗时不另开压测单，
  列为 S5-06 全车联合回归的定快照补录项（CMD_STOP / 400ms / 持续 NO_TGT>8s 三选）。
- 派 S5-06（DISPATCHES\STAGE_04\S5_06_FINAL_REGRESSION.md）：纯实测收官单，
  按 Codex §八 10 条总表逐项验收 + 关键故障定量补录（或如实标注沿用）；零代码改动，
  完成后阶段 5 实现收口转 Codex 阶段末总览与后续规划。
- 已更新 ACCEPTANCE/STAGE_04.md §9、同步板、索引、CHANGELOG、文件锁。
```

### 12-30 10:20 — S5-06 ✅ 通过，阶段 5 实现正式收口

```text
- 核对实证：hex 101,346B / axf 1,101,892B @12-29 11:54:57 与 S5-04/S5-05 逐字节一致，
  git diff --stat 与 S5-04 交付态完全一致；15 个手动 .c 齐备；源码无激光/发射机构。
- Codex §八 10/10 全过；全车满载联合人类确认「都没问题」；S5-05 三项故障定量快照
  按零编造原则如实标注沿用（S5-04 逐条实测 + S5-05 全路径审计 + 综合签收），WorkBuddy 审定接受。
- 阶段 5 实现正式收口，无派单无锁；新建 BRIEF_FOR_CODEX_STAGE_06.md 移交 Codex
  阶段末总览与阶段 6 规划（L1/L2/L6/L7 + 模式二护栏/死区调优 + MaixCAM 开机自启脱机部署）。
- 已更新 ACCEPTANCE/STAGE_04.md §10、同步板、索引、CHANGELOG、两个 README。
```

### 12-30 10:40 — 阶段 6 批准启动，拆出 S6-00~S6-07 共 8 单

```text
- 依据 Codex PLAN_STAGE_06.md（414 行，阶段 5 总览 10/10 + 阶段 6 门禁）+ 人类 10:33
  明确批准，拆出 DISPATCHES\STAGE_05\S6_00~S6_07 共 8 单，各含可复制提示词。
- 严格串行门禁：S6-00 基线备份（当前唯一可执行）→ S6-01 MaixCAM 既有自启确认(不新增开发)
  → S6-02 L6 逆光重训 → S6-03 L7 慢摆治理(先稳定) → S6-04 限幅/速度分步(一次一因素)
  → S6-05 死区 3.5°/5.5°→6°/9° → S6-06 硬护栏安全论证+候选(默认不放宽，须人类单独批准)
  → S6-07 全车联合回归。
- 文件锁：人类持 S6-00 备份锁，其余单门禁未过不得占用。
- 红线：L1/L2 不改、12B 帧/旧命令/15 手动 .c/方案 A 与 9/9 故障退出不回退、
  上电默认 GIMBAL_ONLY、不做实体发射机构、激光不混入阶段 6。
```

### 12-30 10:45 — S6-00 ✅ 通过，放行 S6-01

```text
- 核对实证：归档 D:\stm32\stm32f4\backups\stage-05-final_2026-12-30.zip（39,064,102B、
  241 文件、CRC 0 损坏）；附注标签 stage-05-final(8f11ff46)；git status 空；
  15 手动 .c、hex 101,346B / axf 1,101,892B @11:54:57、L1/L2/硬护栏现状全通过。
- 新建 ACCEPTANCE\STAGE_05.md 归档 S6-00 签收；放行 S6-01（MaixCAM 既有自启确认与回归，
  零源码改动，不新增自启开发）；文件锁转 S6-01 实测记录。
```

### 12-30 10:52 — S6-01 ✅ 通过，放行 S6-02

```text
- 核对实证：git status 空、hex 101,346B @11:54:57、maixcam_yolo_uart.py 11,067B；
  TOOL\app.yaml 既有 red_2027 v1.1.1 脱机自启应用；三条排障与 12B 帧在册。
- 口径裁决：与 S5-05/S5-06 一致，认可「既有脱机自启 + 阶段 5 基线实证 F38~40 E0 U0 +
  人类综合确认」，未逐次抄录 10 行冷启动 F/E/U 不代填、不要求补录；TIMEOUT 双停与手动回退可用。
- 放行 S6-02（L6 逆光补拍 ~40 张 + YOLO 重训）；文件锁转 TOOL 新数据集/新模型/台账，
  旧 model_339564.*、YOLO 脚本、STM32 全部冻结；同步板/索引/CHANGELOG/README 更新。
```

### 12-30 11:30 — S6-02 ✅ 通过，放行 S6-03

```text
- 核对实证：新数据集/新模型 TOOL\yolo_model\v3\(Task 340040) 与 MODEL_LEDGER.md 在册；
  旧 model_339564、旧 maixcam_yolo_uart.py(git diff --exit-code 与 HEAD 一致)、
  hex 101,346B @11:54:57 零改；v3 脚本逐字沿用 12B 帧与三条排障。
- 独立逆光验证集（10 张未见图）：1/10→10/10(+90%)，推理 22.5→22.9ms 持平；
  正常光照/NO_TGT/TIMEOUT 人类综合签收（未逐帧抄录 F/E/U，按一致口径接受、不编造）。
  ★ 车端运行态切换为 v3(model_340040 + maixcam_yolo_uart_v3.py)，v2 一键回退保留。
- 放行 S6-03（L7 中心 Yaw 慢摆治理）：文件锁 follow.h/.c，固定 Yaw 限幅与 ARR_FOLLOW；
  同步板/ACCEPTANCE/STAGE_05.md §5/索引/流水/CHANGELOG/README 更新。
```

### 12-30 11:48 — S6-03 ✅ 通过，放行 S6-04

```text
- 核对实证：git diff 仅 follow.h +9/-4（KP 0.16→0.10、KD 0.08→0.22，Yaw/Pitch 成对）；
  死区 12/18、限幅 60°、ARR_FOLLOW=11、PITCH_ARRIVE_ERR_CNT=20 全未动；
  新 hex 101,346B @11:40:51、0 Error/0 Warning、15 手动 .c。
- 口径：W1 改前视频逐帧证据确凿（Y 1~7°/P 1~10° 极限环）；W3 改后人类综合签收
  「ok妥了完毕」，未抄录改后极值与四方向表，按一致口径接受不编造。
- L8 新登记：v3 model_340040 对「红牌无手单独静置桌面」易漏检（训练样本几乎全手持），
  移交后续评估是否补拍无手静置样本重训，不混入 S6-04~07。
- 放行 S6-04（Yaw 限幅/速度分步优化）：W1 零代码余量验证 → 仅扩限幅 → 仅提 ARR_FOLLOW
  （≤9 已验证边界），一次一因素、每步独立编译实车可回退。
```

### 12-30 12:05 — S6-04 ✅ 通过，放行 S6-05

```text
- 核对实证：git diff 仅 follow.h(S6-03 PD + 人类指令 FOLLOW_MAX_PITCH_DEG 60°→45°)
  与 gimbal.c(GIMBAL_FOLLOW_ARR_ACTIVE 11U→10U→9U，替换 4 处引用)；
  gimbal.h(ARR_FOLLOW=11U/ARR_CRUISE=9U/ARR_MIN_HARD=6U/PITCH_ARRIVE_ERR_CNT=20) 零改；
  新 hex 101,211B @11:58:27、0 Error/0 Warning、15 手动 .c。
- W1 裁定 Yaw ±60° 不外扩（距模式二 75° 硬保护留 15° 裕度）；W3 分步 417→455→500 步/s，
  严格 == ARR_CRUISE=9U 不丢步边界；人类综合签收「非常丝滑」。
- 人类明确指令收紧 Pitch 软限幅 60°→45°（更保守、回退 60°）已透明报备，WorkBuddy 认可为
  人类授权变更；安全零回归经人类综合确认（未逐向抄录像素，不编造）。
- 放行 S6-05（模式二死区优化）：仅 approachYawDead/YawWake 一组（候选 6°/9°，Wake>Dead），
  硬护栏 0.20/0.50/禁倒车与 9/9 故障退出禁改。
```

### 12-30 15:52 — S6-05 ✅ 通过，放行 S6-06（仅 W1 安全论证）

```text
- 核对实证：git diff 仅 approach.h:40-41 两行（YawDead 3.5→6.0、YawWake 5.5→9.0，
  Wake>Dead、<Align18°，回退 3.5/5.5）；硬护栏 0.20/0.50/禁倒车、approach.c 与 9/9
  故障退出、S6-03/04 成果、gimbal.h(L2=20) 全零改；hex 101,211B @12:06:15。
- 人类空旷地面综合签收「ok都非常好使啊，但是感觉速度还是有点慢」；微调改善、
  大偏角正确、无打滑、安全项全有效（未抄录计数，按一致口径不编造）。
- ★ 口径裁定：人类「希望进入 S6-06 做硬护栏放宽安全论证与候选评估」是评估意愿，
  ≠ 放宽硬护栏的人类单独批准。仅放行 W1 9 项安全论证（零代码改动）；
  候选 ≤0.25/0.65 仅为待论证上限，须论证完成 + 人类单独批准后才允许 W3 建候选版本。
- 已更新 ACCEPTANCE/STAGE_05.md §8、同步板、索引/流水/CHANGELOG/README。
```

### 12-30 16:05 — S6-06 W1✅+W2✅，放行 W3（独立可回退 0.25/0.65 候选）

```text
- 核对实证：论证文档位于主工程 breath\AI_COLLAB\S6_06_GUARDRAIL_SAFETY_CASE.md(9,609B)，
  9 项论证完整、5 条强制安全条件在册、零编造声明「制动距离尚未贴尺实测，W3 须复核」；
  W1 零源码/护栏改动，硬护栏仍 0.20/0.50、hex 101,211B @12:06:15。
- W2 人类 15:59 针对 0.25/0.65 候选第一步明确单独批准「直接提速就行」→ 满足 Codex W2 门槛。
- 放行 W3 硬边界：先备份默认 0.20/0.50 hex + Git 标签；编译期宏开关建独立候选版
  (≤0.25/0.65、禁倒车、Slew 0.80/3.00 不变)；★ 贴尺实测停止距离(不得用估算替代)、
  9/9 故障路径全复测、满载 12V/D36A/MaixCAM 稳定；任一不过一键回退默认版进 S6-07；
  W3 全过且人类二次确认后 S6-07 才可采用候选版。
```

### 16:20 — S6-06 W3 ✅ 通过，放行 S6-07（0.25/0.65 候选版）

```text
- 核对实证：默认 0.20/0.50 版独立 hex（101,211B @12:06:15，SHA256 f69d658f…2392fd）+
  zip（283,055B CRC0）+ Git 标签 s6-05-default-guardrail(811fd69c) 完整一键回退；
  approach.h 仅新增编译期宏 APPROACH_GUARDRAIL_CANDIDATE_EN=1（0.25/0.65，#else 0.20/0.50），
  禁倒车/Slew 0.80·3.00/9/9 退出/方案 A 零改；hex 101,240B @16:05:35，0 Error/0 Warning。
- AREA_STOP 实测约 20+cm 稳停未碰目标；CMD_STOP/400ms 仅定性「滑的肯定不多」，
  按 S5-05/S6-01 一致口径接受、不编造厘米数（论证保守上界 6cm/17cm）。
- 9/9 审计 + 满载 12V/D36A/MaixCAM 无故障；人类 16:14 二次确认采用 0.25/0.65 候选版进 S6-07。
- ★ 口径裁决：不要求补抄两项卷尺厘米数，不回退默认版；若后续需正式安全报告再单独安排量化。
```

### 16:25 — S6-07 ✅ 通过，阶段 6 实现正式收口

```text
- 核对实证：git diff 仅 S6-03~06 已签收的 follow.h/gimbal.c/approach.h（另 TOOL/dist zip 时间戳）；
  15 个手动 .c，最终 hex 101,240B / axf 1,101,956B @12-30 16:05:35，0 Error/0 Warning；
  源码检索无 laser/发射机构/开火；APPROACH_GUARDRAIL_CANDIDATE_EN=1(0.25/0.65)，
  L2 PITCH_ARRIVE_ERR_CNT=20 不变，默认 0.20/0.50 备份与标签完整。
- Codex §七 11/11 全过；全车联合满载与 9/9 安全复测人类 16:22 综合签收「都通过」
  （未逐项抄录 OLED/上位机数值，按零编造原则如实标注、不代填）。
- 新建 BRIEF_FOR_CODEX_STAGE_07.md，移交 Codex 阶段末总览与阶段 7 规划；
  L8（无手静置漏检）、阶段 7 WiFi FPV 融合需求与 CMD_STOP/400ms 卷尺量化备选一并移交。
```

### 16:35 — Codex 阶段 7 正式规划定稿收口（待人类批准）

```text
- 核对两份正式文件：breath\AI_COLLAB\PLAN_STAGE_07.md（425 行），
  breathing\docs\PROJECT_OVERVIEW.md（309 行，阶段 6 完成 / 阶段 7 已规划，分工表统一「反重力」）；
  源码/.ioc/hex/实现派单零改动。
- 优先级：P0 L8 无手静置红牌数据与 YOLO 重训；P1 WiFi FPV 与 YOLO/视觉串口共存验证、
  P1 FPV HMI 融合 0x30/0x31；P2 CMD_STOP/400ms 卷尺量化（仅正式安全报告时）。
- 顺序：S7-00 基线冻结与批准 → S7-01 L8 重训 → S7-02 FPV 独立链路/带宽/延迟 →
  S7-03 FPV/YOLO/视觉串口共存与 EMI → S7-04 HMI 融合模式二 → S7-05 全车联合回归。
- 三链隔离：HC-12/USART1(0x30/0x31/CMD_STOP/遥测)、USART3/DMA(YOLO 12B)、WiFi(仅 MJPEG)；
  MaixCAM 高优 YOLO+12B、后台 MJPEG/HTTP；640×360 / 15fps / 单客户端 / 单槽最新帧 / ≤300ms；
  视频断流不直控执行器，模式二中视频丢失 >1s 建议 HMI 发 0x30=0 退趋近，STM32 安全链独立。
```

### 16:38 — 人类批准阶段 7，拆出 S7-00~S7-05 共 6 单

```text
- 人类 16:35 明确批准启动阶段 7，依据 breath\AI_COLLAB\PLAN_STAGE_07.md 按 S7-00~S7-05
  严格串行拆 6 张派单（DISPATCHES\STAGE_06\，各含可复制提示词），新建 ACCEPTANCE\STAGE_06.md。
- 核心原则写进每单：先 L8 后 FPV、WiFi 只传 MJPEG 不进实时控制链、
  0x30/0x31/CMD_STOP 继续走 HC-12/USART1、YOLO 12B 继续走 USART3/DMA。
- 文件锁：人类持 S7-00 备份锁，S7-01~05 门禁未过不得占用。
```

### 16:44 — S7-00 ✅ 通过，放行 S7-01（L8 无手静置重训，P0）

```text
- 核对实证：backups\stage-06-final_2026-12-30.zip 36,715,514B（255 文件，CRC0）；
  附注标签 stage-06-final(2c640107)，git diff stage-06-final 为空（工作区与标签逐字节一致）；
  15 手动 .c、hex 101,240B / axf 1,101,956B @16:05:35（SHA256 3b1d3853647dae08）；
  v3 model_340040、v2 model_339564、默认 0.20/0.50 护栏备份与标签均在册；W4 前置就绪。
- 放行 S7-01：文件锁转 TOOL\ 下新无手静置数据集/新模型/台账，旧 v3/v2 与 STM32 冻结。
```

### 17:15 — S7-01 ✅ 通过，放行 S7-02（FPV 独立链路、带宽与延迟）

```text
- 核对实证：v4 model_340099（TOOL\yolo_model\v4\，val_acc=0.909/loss=0.433 优于 v3 0.508）
  + maixcam_yolo_uart_v4.py（12B 帧与三条排障逐字沿用）；无手静置 120 张三路分离
  （train 90 合并原 ~240 共 ~330 / val 12 / 未见 test 18 组）；MODEL_LEDGER.md 台账在册；
  git diff stage-06-final 对源码/.ioc/uvprojx 为空，hex 仍 101,240B @16:05:35；v3/v2 秒级回退。
- 口径裁定：认可人类实车综合签收「非常好使收单」+ 18 组未见集完备 + v4 收敛更佳；
  未跑 5 秒离线逐张对比（不编造，脚本备查，非阻塞）。
- ★ 车端视觉运行态升级为 v4；放行 S7-02，文件锁转 TOOL\hmi_fpv\ 与 FPV 推流脚本。
```

### 17:52 — S7-02 ✅ 通过，放行 S7-03（FPV/YOLO/视觉串口共存与 EMI）

```text
- 核对实证：新增 TOOL\hmi_fpv\maixcam_yolo_uart_fpv.py（v4+12B 高优 / 后台 MJPEG+HTTP
  :8080，MAX_CLIENTS=1 单槽最新帧、无客户端零编码、四级串口优先降级）+ bench_fpv_s7_02.py；
  真 WiFi 640×360 中位 15.87fps、3.66Mbps、延迟 ≤145.1ms、重连 150.3ms、拉流 uart_fps=29.7、
  无客户端 enc_delta=0；仅只读 GET 无 POST、control_over_wifi=false；STM32 零 diff。
- 口径裁定：10s 均值 14.67fps 略低 15（差 0.33fps），已调 FPV_TARGET_FPS_L0=20.0，
  ✅ 通过并★ 将「FPV 10s 均值 ≥15fps」列为 S7-03 必复核项，不另开补丁单。
- 放行 S7-03：文件锁转 MaixCAM 侧并发/降级逻辑与共存实测记录。
```

### 17:58 — S7-03 ✅ 通过，放行 S7-04（HMI 融合模式二 0x30/0x31）

```text
- ★ S7-02 必复核项闭环：FPV_TARGET_FPS_L0=20.0/Q45 后 10s 157 帧 = 15.55fps（≥15），
  dt_P50=65.6ms/P95=94.5ms、BW=3.44Mbps、延迟 ≤150.1ms、uart_fps=31.2、L0 未降级、
  重连 144.9ms、无客户端 enc_delta=0、control_over_wifi=False。
- W4 四级降级代码实证（maixcam_yolo_uart_fpv.py:450-489，阈值 25/22/18 对齐 Codex）
  + 真机触发 level=1；W2/W3/W5 人类综合签收（云台运动、强 EMI WiFi 开关、400ms、布线供电）；
  STM32/控制链零 diff。★ 文件头注释仍写旧 28/25/20（仅注释滞后，非阻塞）。
- 放行 S7-04：文件锁转 TOOL\hmi\ 双线程融合与视频丢失策略实测。
```

### 18:22 — S7-05 ✅ 通过、阶段 7 主线正式收口 + 派发附单 S7-06

```text
- 核对实证：阶段 7 全程 STM32 源码/.ioc/hex 相对 stage-06-final 零 diff（hex 101,240B @16:05:35），
  15 手动 .c，仅 TOOL\hmi_fpv 四文件（protocol_ext/link/video_stream/hmi_widget）更新；
  Codex §九 11/11 全过，人类 18:14「整车都通过了，可以阶段收官了」。
- 人类 18:14 同步申请阶段 7 附单 S7-06（键盘手动控制云台看路，在阶段 8 树莓派导航前完成）：
  核查 comm_protocol.h 帧余量（最大载荷 26B、CRC8 Poly0x07）与 comm_session.c 急停清零条件后，
  定死 0x32 CMD_GIMBAL_MANUAL(5B)、软限幅 ±60°/±45°、急停/400ms/锁存/LOST 期间 0x32 拒收
  且不清除 commEmergencyStopFlag、0x30=1 自动退出手动、维持 15 手动 .c，派单落盘。
```

### 21:32 — S7-06 ✅ 通过，阶段 7 主线 + 附单全部收口

```text
- 核对实证：0x32(5B，0.1°/LSB) 仅走 HC-12；comm_session.c 在急停/400ms(含 was_timed_out)/
  锁存/模式二运行/LOST 拒收且不清 commEmergencyStopFlag；follow.c 软限幅 ±60°/±45° +
  PRIMASK 信箱 + 仅暂停视觉目标计算；15 手动 .c、.ioc 零改；hex 103,932B @21:13:39，
  0 Error/0 Warning；自动化测试全过 + 人类 21:25「ok全部好使！」。
- ★ 备注：_01deg 字段名实际 0.1°/LSB（两端一致，命名歧义移交阶段 8）；
  PROJECT_OVERVIEW.md 仍写「阶段 7 已规划待批准」，须 Codex 更新。
- 新建 BRIEF_FOR_CODEX_STAGE_08.md；当前无派单、无锁，待人类 stage-07-final 备份。
```

### 待办 / 交接

```text
- 阶段 7 全部收口，当前无派单、无文件锁；等人类做 stage-07-final 冻结备份后，
  移交 Codex 阶段末总览与阶段 8（树莓派导航）规划，批准后再拆阶段 8 实现单
- ★ 树莓派不得把 WiFi 或上位机放进实时控制/安全链；方案 A 与 9/9 继续由 STM32 独立执行
- 任何进一步放宽模式二硬护栏须重新安全论证并经人类单独批准
- 激光指示（1 GPIO）后续独立小任务（上电默认关，CMD_STOP/目标丢失/通信超时均须关）
- 不做实体发射机构；每次派单都要附可复制提示词（用户长期偏好，不要问）
```
