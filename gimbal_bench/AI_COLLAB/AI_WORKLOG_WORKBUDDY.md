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

### 待办 / 交接

```text
- 等人类：硬件整改 H1~H6 + 备份 breathing 基线 + 拍板是否启动正式融合
- 等 Codex：阶段 4 总览与正式融合规划（定夺 B1/B2/B3、OLED 共享 UI、StackSize=0x800）
- 融合启动后：Step 1 底盘+双轴 → Step 2 视觉链路 → Step 3 跟随联合回归
- 不做实体发射机构；激光指示（1 GPIO）后续可选
- 每次派单都要附可复制提示词（用户长期偏好，不要问）
```
