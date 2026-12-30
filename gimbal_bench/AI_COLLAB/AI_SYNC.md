# AI_SYNC — 云台沙盒状态同步板

> 所有 AI 共用的第一入口。WorkBuddy 维护 §2/§4/§6/§7；其他模型只读并回传。
> 最后更新：2026-12-30 10:20 ｜ 维护：WorkBuddy

---

## 0. 本文件规则

```text
1. §2 状态快照、§4 文件锁、§6 广播、§7 待确认 —— 仅 WorkBuddy 写
2. 任何模型动手前先看 §4 文件锁，确认目标文件无人占用
3. 回传结论写 §6 广播？不 —— 广播是 WorkBuddy 发的；模型回传给 WorkBuddy，由 WorkBuddy 整理
4. 实车结论只认用户实测，模型推算不得写进 §2
```

## 1. 一句话现状

```text
**沙盒阶段 4 核心功能 G01~G05 + G03B 全部实车验收通过**；**F01 ✅ 融合前清点完成**；
**Codex 阶段 4 正式融合规划 ✅ 已定稿**（`breath\AI_COLLAB\PLAN_STAGE_04.md`）；
**F02 ✅ Step 1 底盘 + 云台双轴融合验收通过（12-25，9 项门禁全过）**；
**F03 ✅ Step 2 验收通过（12-26）**；**F04 🟡 有条件通过（Conditional Pass，12-26）**；
**F05 v2 ✅ 交付并按「带已知限制正式收口（Closed with Known Limitations）」结束阶段 4（12-28）**。
主工程 `breathing` 已完整交付「四轮底盘 + 双轴异步闭环云台 + USART3 DMA 视觉链路 +
B1/B2/P1 + 方案 A 急停/超时双停联动 + 双轴视觉跟随」（14 个手动 .c，最新 hex 12-28 15:21:45）。
**Codex 阶段 5 正式规划 ✅ 已定稿**（`breath\AI_COLLAB\PLAN_STAGE_05.md` + `PROJECT_OVERVIEW.md` 已更新）；
**人类 ✅ 已明确批准启动阶段 5（12-28 15:58）**；**S5-01 ✅ 核心交付签收（12-29）**；
**S5-01~S5-06 全部通过，阶段 5 ✅ 实现正式收口（Codex §八 10/10 全过，零遗留阻塞、零未授权改动）**。
当前无派单、无文件锁；移交 **Codex 接 MiMo 做阶段 5 阶段末总览与阶段 6 规划**（速览卡 `BRIEF_FOR_CODEX_STAGE_06.md`）。
★ 不再开任何排查单；L1~L4 已知限制清单移交阶段 5（L3/L4 在 YOLO 切换后一次性处理）。
不做实体发射机构；激光指示（1 GPIO）后续独立小任务（上电默认关，CMD_STOP/目标丢失/通信超时均须关）。
```

## 2. 状态快照（WorkBuddy 维护）

| 项 | 当前值 | 来源 |
|---|---|---|
| 工程 | `D:\stm32\stm32f4\gimbal_bench\gimbal_bench`，第二块 F407VET6（**12-23 期间用户换了新核心板，全链路已验证完好**），168MHz | 用户 |
| 驱动 | D36A（ATD5984×2），12V 独立供电 + 共地；两路共用拨码 | 实测 |
| 细分 | MS1/2/3 全 OFF = 1/16 = 3200 脉冲/圈 = 0.1125°/脉冲 | 实测 |
| EN | 高电平使能（板级 MOS 反相） | 官方例程 + 实测 |
| ★ 通道对应 | **Yaw 实接 D36A 第 2 路（ST2/DIR2/EN2）；Pitch 实接第 1 路（ST1/DIR1/EN1）** | 12-23 G02 实车确认 |
| Yaw F407 侧 | `STEP1=PA2 / DIR1=PA3 / EN1=PA4`（宏名不变，物理接到 D36A 第 2 路） | 实测 |
| Yaw 编码器 | TIM8 PC6/PC7，四倍频，DIV1，Filter=4；A→PC6/B→PC7/VCC=5V/GND 共地，Z/PWM 悬空 | 12-05 G01 |
| 编码器分辨率 | 手转 ~4002 计数/圈，0.09°/计数；实测 1.25125 cnt/step ≈ 理论 1.25 | 实测 |
| Yaw DIR 映射 | 俯视：DIR=0 → 逆时针(cnt 增，+1001@800脉冲)；DIR=1 → 顺时针(cnt 减，-1001) | 12-23 G02 W1 |
| Yaw 闭环 | `gimbal.h/.c` 已实现非阻塞单批闭环（25 步/批，±90° 限幅，1600 步硬上限，20 cnt 到位，100 cnt 丢步锁死）；上电目标 0° 不动 | 12-23 G02 |
| 实车精度 | +45.0° → +44.9°(ERR +1 cnt)；-45.0° → -44.7°(ERR -3 cnt)；偏差 0.1°~0.3° | 12-23 G02 W5 |
| OLED | I2C1 PB6(SCL)/PB7(SDA) 400kHz，双轴同屏显示 TARGET/CURR/ERR/STATE | 实测 |
| Pitch F407 侧 | STEP2=PC0 / DIR2=PC1 / EN2=PC2 → D36A 第 1 路（EN2 保持使能防重力下坠） | 12-23 G03 |
| Pitch 编码器 | PB0/PB1 → EXTI0/1 双边沿软件正交解码（查表法，4 倍频 4000 计数/圈）；**★ VCC=3.3V**（PB0/PB1 是 TTa 非 5V 容忍，上限 3.6V）；NVIC EXTI0/1 抢占优先级 2，SysTick 0 | 12-23 G03 实测 |
| Pitch DIR 映射 | 摄像头朝前校正后：DIR2=1 抬头(cnt 增)，DIR2=0 低头(cnt 减)；100 脉冲往返 ±126 cnt 对称 | 12-23 G03 W1 |
| Pitch 机械限位 | 相对水平中位：下限 -114.8°(-1275 cnt) ~ 上限 +113.9°(+1265 cnt)，总行程 **228.7°**（非原估 270°） | 12-23 G03 W1 |
| Pitch 闭环与安全 | 软件钳位 ±100.0°(±1111 cnt，留 ≥13.9° 余量)；中位 0° 上电不动；1800 步硬上限；20 cnt 到位；100 cnt 丢步锁死 | 12-23 G03 |
| 双轴实车精度 | Pitch +30°→+29.8°(0.2°)、-30°→-30.1°(0.1°)、越界 +200° 钳位 +100° 未顶挡块；同时 Yaw +45°→+44.5°(0.5°) 双轴共存正常 | 12-23 G03 W5 |
| 视觉链路 | USART3 PC10/PC11 @115200 + DMA1_Stream1_CH4 Circular + IDLE(优先级3)；12B 帧 `AA55 0C 01 cx cy area XOR 0D`；320×240 红色色块，约 30fps；`vision.h/.c` + `maixcam_blob_uart.py` | 12-23 G04 实测 |
| ★ 视觉硬件加固 | `Vision_StartRxDma()` 三条必保留：**PC11 内部上拉** + **USART_CR3_ONEBIT 单点采样** + **清 EIE 禁错误中断强杀 DMA**（HSI 容差 + 无上拉曾致 NE/FE 错帧、周期性 TIMEOUT）；融合主工程同样保留 | 12-23 G04 实测 |
| 视觉状态 | `VISION_STATE_OK / NO_TGT / TIMEOUT`（>500ms 无合法帧）；五重帧校验 + 256B 环形缓冲滑窗重同步 | 12-23 G04 |
| 视觉跟随 | `follow.h/.c`：★ **竖屏 90° 安装**（`FOLLOW_MOUNT_VERTICAL=1`，dx=cy-120、dy=cx-160，YAW_SIGN=-1 / PITCH_SIGN=+1）；KP=0.22 deg/px、死区 10px、±60° 限幅、2.5°/帧限速、增量式无积分过冲；NO_TGT/TIMEOUT 锁停当前位、LOST 不补发 | 12-24 G05 实测 |
| ★ 视觉防死锁（第 4 条加固） | `vision.c` 必须**成对清零 CR3.EIE 与 CR1.PEIE**：`HAL_UARTEx_ReceiveToIdle_DMA` 默认置 PEIE，仅清 EIE 时电机 EMI 触发 FE/NE 会使 `HAL_UART_IRQHandler` 进错误分支且 `ErrorCode==0` 提前 return、不清 IDLE 标志 → 100% USART3 中断死锁；另串口用短整线+双绞远离 12V 电机线 | 12-24 G05 实测 |
| ★ 异步脉冲引擎（G03B） | TIM6(Yaw, PA2/PA3) / TIM7(Pitch, PC0/PC1) 中断发脉冲，84MHz/PSC=8399→10kHz；ARR_START=49(100步/s)、ARR_FOLLOW=11(417步/s, 30fps 流式巡航)、ARR_CRUISE=9(500步/s)、ARR_MIN_HARD=6(≤714步/s)；5 步梯形变速；同向在线流式续帧 + 帧同步错峰刷 OLED；`Gimbal_IsSafeForBlockingIO()` | 12-24 G03B 实测 |
| 中断优先级总账 | SysTick=0 > TIM6/7=1 > EXTI0/1=2 > USART3 IDLE / DMA1_Stream1=3 | 12-24 G03B 实证 |
| ★ 融合前清点（F01） | `AI_COLLAB\FUSION_PRECHECK.md`：硬件零冲突（12  GPIO / TIM6-8 / EXTI0-1 / USART3 / DMA1_Stream1_CH4 / 时钟树 100% 一致）；**B1** `HAL_UART_ErrorCallback` 重复定义（`comm_uart.c:218` vs `vision.c:270`，L6200E）；**B2** 主工程 I2C1=100kHz → OLED ~90ms 会抽干脉冲缓冲（推荐升 400kHz + `OLED_RefreshPage` 分页 ~3ms + 保留门控）；**B3** 主工程 `SysTick=15` 且每 10ms 同步轮询 IMU 400μs~2ms，与 `SysTick=0` 冲突（推荐 P1：TIM6/7=1 > EXTI=2 > SysTick=3 > USART3=4 > USART1=5）；**B4** 硬件整改与满载供电实测 | 12-24 F01 实测 |
| ★ Codex 正式规划（15:13 定稿） | `D:\stm32\stm32f4\breath\AI_COLLAB\PLAN_STAGE_04.md`（404 行）+ `PROJECT_OVERVIEW.md` 已更新。拍板：**B1** `HAL_UART_ErrorCallback` 按 USART1/USART3 统一分发；**B2** `I2C1` 升 400kHz + `OLED_RefreshPage` 分页 + 阻塞门控；**B3** 采纳 P1（`TIM6/7=1 > EXTI=2 > SysTick=3 > USART3/DMA=4 > USART1=5`，否决现阶段 P2）；`StackSize 0x400→0x800`；OLED 底盘页/云台视觉页切换；HC-12 云台模式命令本轮不新增；不做实体发射机构，激光后续独立小任务 | Codex 接 MiMo |
| ★ F02 融合成果（12-25） | 主工程 `breathing` 已融合双轴：6 GPIO + TIM6/7/8 + EXTI0/1、I2C1=400kHz、StackSize=0x800、P1 优先级实证（TIM6/7=1 > EXTI0/1=2 > SysTick=3 > USART1=5）、移植 gimbal.h/.c、`OLED_RefreshPage` 分页 ~3ms + 双页轮换 + 门控、`Gimbal_SafeHoldCurrent()` 联动 400ms 断链；12 个手动 .c；0 Error/0 Warning；底盘 1ms PID/IMU/里程计/HC-12 零回归；**现场闭环 PC6/PC7 接反与云台机械朝向 180°，Yaw ±90° 全线束扫角零干涉** | F02 实测 |
| ★ F03 融合成果（12-26） | USART3 PC10/PC11 + DMA1_Stream1_CH4 + IDLE(4)；13 个手动 .c；0 Error/0 Warning；B1 唯一回调 `comm_uart.c:218`（USART1→原逻辑 / USART3→`Vision_OnUartError`）；四条视觉加固实证；P1 全阶梯 1/2/3/4/5 实证；**强 EMI（底盘四轮转动 + D36A 保持 + MaixCAM 30fps + HC-12 在线）下 ~30fps 无死锁、无高频 TIMOUT**；NO_TGT/TIMOUT 正常；底盘与 HC-12/400ms 零回归 | F03 实测 |
| ★ F04 融合成果（12-26） | 方案 A 精准豁免 +10 行（`comm_session.h +1 / .c +9`，`volatile`、CMD_ACTION_STOP 不清零、Init 清零）；`follow.h/.c` 升级 PD 软着陆(KP=0.16/KD=0.08)、3.3°(~29步/72ms)抗丢帧缓冲、±12/18px 滞回、抗单帧跳变 75px；`Follow_SetSafetyHold()` 由 `commTimedOutFlag \|\| commEmergencyStopFlag` 门控，上升沿 `Gimbal_SafeHoldCurrent()`；14 个手动 .c；边走边识别、双停联动、12V 满载稳定；新建 `TOOL/maixcam_blob_uart_v5_f04.py` (v5.2-F04) | F04 实测 |
| ★ F04 有条件收口遗留 | **L1** 强 EMI 错帧 E 偏高（只动云台 E:999 / 地上跑 E:102，F=26~30 未死锁；PC10↔IO12 插着时 F:0/E:551）；**L2** Pitch 偶发抬头抽搐（疑 PC1→D36A DIR1 接触偶松或线束/上方误框）；**L3** 静态 NO_TGT/TIMOUT/四方向收敛未补录。→ 派 F05 清零 | WorkBuddy 裁决 |
| ★ F05 v2 成果（12-28） | 零硬件动作；`TOOL/maixcam_blob_uart_v5_f04.py` v5.3-F05（`TOP_MARGIN_PX=28`、`MIN_FILL_RATIO=0.48`，12B 帧不变）；`follow.h/.c` 新增 Pitch 连续 12 帧(~400ms)单调抬头但 dy 降幅<4px 抑制 + `pitch_inhibited` 只读状态，主参数零改；`main.c` 顶行 F05 / `F05 P_INH`；14 个手动 .c，hex 95,247B / axf 1,077,808B @12-28 15:21:45（晚于源码） | F05 回传 + 实证 |
| ★ Codex 阶段 5 正式规划（15:49 定稿） | `D:\stm32\stm32f4\breath\AI_COLLAB\PLAN_STAGE_05.md`（413 行）+ `PROJECT_OVERVIEW.md` 已更新。优先级 **P0 YOLO / P1 OLED 精简 / P2 模式二视觉自主趋近**；六单顺序 **S5-01 YOLO → S5-02 L4 静态补测（YOLO 后第一道实车门禁，未过不得进 OLED 改版与模式二）→ S5-03 OLED 精简 → S5-04 模式二 → S5-05 安全联动与故障注入 → S5-06 全车联合回归**；模式二链 `Yaw 偏角→omega / 目标面积→vx → Chassis_SetVelocity(vx,omega) → 1ms 差速运动学 → 四轮 PID`（禁直接 PWM、不让 HC-12 进趋近内环、首版禁倒车/低速/对准后前进/面积滞回/限速限加速度）；模式 MANUAL/GIMBAL_ONLY/VISUAL_APPROACH，建议 `0x30 CMD_VISUAL_APPROACH` + `0x31 TELEMETRY_VISUAL_APPROACH`；任一 CMD_STOP / 400ms 超时 / 视觉 TIMEOUT / 持续 NO_TGT / GIMBAL_LOST / IMU 不可用 / 云台底盘故障 / 人工接管 → `Chassis_ForceStop()` + `Gimbal_SafeHoldCurrent()` + 退出趋近（方案 A 最高优先级）；OLED 沿用 `OLED_RefreshPage` ~3ms + `Gimbal_IsSafeForBlockingIO()` 双页精简，车端不显四轮 RPM/PWM/速度 | Codex 接 MiMo |
| ★ S5-01 成果（12-29 签收） | MaixCAM-Pro / maixpy-v4.12.5，MaixHub 自训练 YOLOv5s 320×320 INT8（red「2027」牌，val_acc=1.000，`TOOL\yolo_model\v2_320\model_339564.mud/.cvimodel`）；新建 `TOOL\maixcam_yolo_uart.py`（11,067B），旧色块脚本与 `breathing\` 源码/.ioc/hex **零改动实证**（diff 为空、hex 仍 95,247B @12-28 15:21:45）；W1 四方向同帧坐标与旧脚本一致、12B 帧 4 组字节 100% 一致；MaixPy 排障 `rm_default_comm_listener()`+`pinmap A16=UART0_TX`+NPU 前开串口；12V 脱 ST-Link TIMOUT 根因 = MaixCAM GND 脱落，复接后消除；推理 6~20ms、TX 29~30fps ↔ OLED E:0 U:0；人类反馈「不 timeout/挺丝滑/视觉跟云台差不多」 | S5-01 实测 + 核对 |
| ★ S5-02 实测（12-29 ✅ 通过） | 右/左/下收敛精准（残余 -2,+1 / +3,0 / -18,+16 px，F38~39 E0 U0）；NO_TGT 实拍锁停秒跟；GIMBAL_LOST 按规则沿用 F02/F03/G03B 基线；方案 A CMD_STOP/400ms 双停与底盘满载零回归；30s 抬头未复现；上方向初测因 P_INH 误拦未收敛（残余 +21,+82 / +15,+57 px），已由 S5-02B 补完（见下一行）；强背光识别不到（L6）；中心 Yaw 轻微慢摆（L7） | S5-02 实测 + 核对 |
| ★ S5-02B 成果（12-29 ✅） | `follow.h` +1（`FOLLOW_PITCH_INHIBIT_EN=0`）、`follow.c` 2 处条件前置开关，原 `STREAK_MAX=12U` 与回滚代码保留；hex 94,887B @12-29 11:03:16；上方向 F05 HOLD（无 P_INH）、Y -3.2/-2.6、P +27.6/+27.5、CX149/CY111 → 残余 (-9,-11)px 进 ±12px 核心死区，F40 E0 U0；三方向/NO_TGT/TIMOUT/方案 A 双停/30s 抬头零回归 → **L4 第一道实车门禁全闭环** | S5-02B 实测 + 核对 |
| ★ S5-03 成果（12-29 ✅） | `main.c` +120/-69 行：删 `OLED_DrawChassisPage()`，新增 `OLED_DrawCommSafePage()`（页0）并重写 `OLED_DrawVisionGimbalPage()`（页1），`OLED_DISP_MODE_APPROACH` 仅显示预留；沿用 `OLED_RefreshPage`~3ms + `Gimbal_IsSafeForBlockingIO()` + 3s 轮换；新 hex 94,551B @11:16:52；实拍两页清晰、F39 E0 U3U:0、车端无速度、上位机 RPM/PWM/里程计零回归、方案 A 与 NO_TGT/TIMOUT/30s 抬头零回归 | S5-03 实测 + 核对 |
| ★ S5-04 成果（12-29 ✅） | 新建 `approach.h/.c`（15 个手动 .c），hex 101,346B @11:54:57；唯一底盘入口 `Chassis_SetVelocity`，硬护栏 vx≤0.20m/s、\|omega\|≤0.50rad/s、vx≥0；两轮实车标定定型（YawSign+1、KpYaw1.35、Omega0.50/0.14、Dead·Wake3.5°·5.5°、Align·Lose18°·24°、VxCruise·Crawl0.20·0.11、Area6000/11000/8800、Slew0.80/3.00、NO_TGT_EXIT_MS8000）；`0x30 CMD_VISUAL_APPROACH`(0/1/2) + `0x31 TELEMETRY_APPROACH`(12B) 只增不改旧 26B 遥测；9 项强制双停链逐条实证（CMD_STOP/400ms/NO_TGT>8s/TIMEOUT/人工接管，LOST 按规则沿用基线 + 代码检查）；方案 A/1ms PID/HC-12/OLED/YOLO 零回归 | S5-04 实测 + 核对 |
| ★ S5-05 成果（12-30 ✅） | 零代码改动实证（hex 仍 101,346B @11:54:57、git diff 与 S5-04 交付态一致）；9/9 故障全路径收口 `Approach_ExecuteSafetyExit()`（锁存 fault + `Chassis_ForceStop` + `Gimbal_SafeHoldCurrent` + 退出趋近，0x31 fault=1~9）；硬护栏双重钳位、4Hz 0x30=2 纯查询无副作用、`Approach_IsSafetyLatched()` 联动 `Follow_SetSafetyHold()`、上电默认 GIMBAL_ONLY；人类综合签收「都没问题」；★ 未逐条抄录注入瞬间 vx/omega/area 与双停耗时 → 并入 S5-06 补录关键 3 项 | S5-05 审计 + 综合签收 |
| ★ S5-06 成果与阶段 5 收口（12-30 ✅） | Codex §八 **10/10 全过**；最终 hex 101,346B / axf 1,101,892B @12-29 11:54:57 与 S5-04 逐字节一致，15 个手动 .c，git diff 与 S5-04 交付态完全一致，源码无激光/发射机构；全车满载联合（四轮+D36A 保持+MaixCAM+HC-12）人类确认「都没问题」；S5-05 三项故障定量快照按零编造原则如实标注沿用 S5-04 实测+S5-05 审计+综合签收（WorkBuddy 审定接受）；新建 `BRIEF_FOR_CODEX_STAGE_06.md` 移交 Codex | S5-06 实测 + 核对 |
| 当前状态 | **阶段 5 ✅ 实现正式收口；无派单、无文件锁，移交 Codex 阶段末总览与阶段 6 规划** | WorkBuddy |
| 主工程 | breathing 已完成阶段 4 融合（F02~F05），阶段 5 规划归 Codex | 现状 |

## 3. 协作流程

```text
用户提任务/现象
 → WorkBuddy：核对现状、拆任务、定验收、出派单（含可复制提示词）、登记文件锁
 → 反重力：按派单带用户写代码/出指南（限文件范围）
 → 用户：亲手接线/CubeMX、编译、下载、实车验证、放行
 → WorkBuddy 收口：核对回传、更新同步板/流水/CHANGELOG、整理验收
 → 阶段完成：更新 ACCEPTANCE，规划下一阶段
```

## 4. 文件锁（动手前登记，同一文件同一时间只能一个模型改）

| 文件 | 占用者 | 状态 |
|---|---|---|
| — | — | 当前无锁（阶段 5 已正式收口，阶段 6 待 Codex 规划） |

> 当前锁：**无**。阶段 5 全部派单已交付签收；阶段 6 须经 Codex 规划、人类批准后再派单登记。

## 5. 待办清单

```text
G01~G05 + G03B                    ✅ 全部完成（沙盒阶段 4 核心功能闭环）
F01 主工程融合前清点与冲突核对    ✅ 完成（12-24 14:49，产出 FUSION_PRECHECK.md）
────────────────────────────────────────────────────────
★ B1/B2/B3 + StackSize + OLED UI + HC-12 命令  ✅ Codex 已拍板（PLAN_STAGE_04.md）
★ 人类批准 ✅（12-24 15:41）→ 正式融合启动
F02 Step 1 底盘+云台双轴(不接视觉)  ✅ 完成（12-25 签收，9 项门禁全过）
F03 Step 2 视觉链路(云台静止,强 EMI) ✅ 完成（12-26 签收，8 项门禁全过）
F04 Step 3 双轴视觉跟随+全车满载回归 ✅ 有条件通过（Conditional Pass，12-26）
F05 v2 软件侧轻量收口 + 静态补测 ✅ 完成（12-28 交付，即收口，不开第二轮）
★ 阶段 4 融合正式收口：Closed with Known Limitations（带已知限制正式收口）
★ Codex 阶段 5 正式规划 ✅ 已定稿（PLAN_STAGE_05.md：P0 YOLO / P1 OLED / P2 趋近，S5-01~06）
★ 人类批准 ✅（12-28 15:58）→ 阶段 5 启动
S5-01 YOLO 视觉前端(P0)    ✅ 核心交付签收（12-29，定量补测并入 S5-02）
S5-02 L4 静态补测          ✅ 通过（12-29，YOLO 后第一道实车门禁全闭环）
S5-02B P_INH 禁用+上方向复测 ✅ 通过（残余 -9,-11 px 进 ±12px 核心死区）
S5-03 OLED 精简(P1)        ✅ 通过（12-29，双页清晰 F39 E0 U0、上位机遥测零回归）
S5-04 模式二视觉自主趋近(P2)✅ 通过（12-29，两轮标定 + 9 项强制双停链实证）
S5-05 安全联动与故障注入   ✅ 通过（12-30，9/9 全路径审计 + 人类综合签收）
S5-06 全车联合回归与阶段 5 验收 ✅ 通过（12-30，Codex §八 10/10 全过）
★ 阶段 5 ✅ 实现正式收口 → 移交 Codex 阶段末总览与阶段 6 规划

【已知限制清单 L1~L4（移交阶段 5，不再开排查单）】
L1 强 EMI 错帧 E 偏高（只动云台 E:999 / 地上跑 E:102，F=26~30、U=0、无死锁）→ 硬件到此为止，接受现状
L2 PITCH_ARRIVE_ERR_CNT=20 cnt(1.8°) 保持不变，单次大角度阶跃存在 0.8°~1.2° 死区余量
L3 纯 LAB 红色块对光照/色温敏感；Pitch 偶发抬头在色块方案下未确凿归因、软件侧未能压制
   → 阶段 5 换装 MaixCAM Pro NPU YOLO 目标检测后统一复测（12B 帧协议不变）
L4 静态四方向收敛残差/时间、NO_TGT / TIMOUT 专项读数顺延至阶段 5 视觉切换后一次性验收

不做实体发射机构；激光指示后续独立小任务
  （上电默认关，CMD_STOP / 目标丢失 / 通信超时均须关）
~~G06 开火互锁~~                  ⛔ 取消（用户 12-24 决定不做实体发射机构）
可选后续：激光指示（单独 1 GPIO，先跳过）
```

## 6. 广播（WorkBuddy → 所有 AI）

```text
[2026-12-30 10:20] ★ 阶段 5 ✅ 实现正式收口（S5-01~S5-06 全部通过，Codex §八 10/10 全过）：
                   最终 hex 101,346B / axf 1,101,892B @12-29 11:54:57（与 S5-04 逐字节一致），
                   15 个手动 .c，git diff 与 S5-04 交付态一致，无激光/发射机构，零未授权改动；
                   全车满载联合人类确认「都没问题」；S5-05 三项定量快照按零编造原则如实标注
                   沿用 S5-04 逐条实测 + S5-05 全路径审计 + 综合签收，WorkBuddy 审定接受。
                   ★ 当前无派单、无文件锁；新建 BRIEF_FOR_CODEX_STAGE_06.md 移交 Codex 做
                   阶段 5 阶段末总览与阶段 6 规划（含 L1/L2/L6/L7、模式二护栏/死区调优、
                   MaixCAM 开机自启脱机部署意愿；任何放宽硬护栏须先经安全论证）。
[2026-12-30 10:10] ★ S5-05 ✅ 通过（纯压测零代码改动）：hex 仍 101,346B @11:54:57、
                   git diff 与 S5-04 交付态一致；9/9 故障全路径收口
                   Approach_ExecuteSafetyExit()（0x31 fault=1~9 + Chassis_ForceStop +
                   Gimbal_SafeHoldCurrent + 退出趋近 + s_safety_latched 联动 Follow_SetSafetyHold），
                   硬护栏双重钳位、4Hz 0x30=2 纯查询无副作用；人类综合签收「都没问题」；
                   ★ 未逐条抄录注入瞬间 vx/omega/area 与双停耗时 → 并入 S5-06 补录关键 3 项，
                   不另开压测单。已派 S5-06（全车联合回归与阶段 5 验收，Codex §八 10 条总表，
                   纯实测收官单，完成后转 Codex 阶段末总览与后续规划）。
[2026-12-29 12:10] ★ S5-04 ✅ 通过（模式二视觉自主趋近，安全关键单）：
                   新建 approach.h/.c → 15 个手动 .c，hex 101,346B @11:54:57；
                   唯一底盘入口 Chassis_SetVelocity，硬护栏 vx≤0.20m/s、|omega|≤0.50rad/s、
                   vx≥0；两轮实车标定定型（KpYaw1.35、Omega0.50/0.14、Dead·Wake3.5°·5.5°、
                   Align·Lose18°·24°、VxCruise·Crawl0.20·0.11、Area6000/11000/8800、
                   Slew0.80/3.00、NO_TGT_EXIT_MS8000）；0x30(0/1/2)+0x31(12B) 只增不改旧 26B 遥测；
                   9 项强制双停链逐条实证，方案 A/1ms PID/HC-12/OLED/YOLO 零回归。
                   人类后续意愿（护栏提速、死区放宽）待 S5-05 压测通过后再评估。
                   ★ 已派 S5-05（纯压测单：W1 单故障 9 项 + W2 组合边界 + W3 恢复锁存 + W4
                   零回归；暴露真 bug 只回报证据链由 WorkBuddy 裁决，严禁擅自改代码/参数）。
[2026-12-29 11:30] ★ S5-03 ✅ 通过（OLED 双页精简）：main.c +120/-69，删车端 RPM/PWM/里程计，
                   页0 通信与安全 / 页1 视觉与云台，沿用 OLED_RefreshPage ~3ms + 门控 + 3s 轮换，
                   hex 94,551B @11:16:52；实拍两页清晰、F39 E0 U3U:0、上位机 RPM/PWM/里程计
                   零回归、NO_TGT/TIMOUT/方案 A 双停/30s 抬头零回归。
                   ★ S5-04 已派（模式二视觉自主趋近，安全关键）：新建 approach.h/.c(15 个手动 .c)，
                   Chassis_SetVelocity 唯一入口，禁直接 PWM/禁倒车/低速/面积滞回/实车标定
                   (硬护栏 vx≤0.2m/s、|omega|≤0.5rad/s)；0x30/0x31 只增不改旧协议；
                   ★ 内建安全强制退出链(Chassis_ForceStop + Gimbal_SafeHoldCurrent + 退出趋近 +
                   0x31 上报)，方案 A 最高优先级；须空旷地面+人工监护。
                   S5-05 才做故障注入专项压测，但保护逻辑不得留到 S5-05 再补。
[2026-12-29 11:15] ★ S5-02B ✅ 通过，S5-02（L4 第一道实车门禁）全闭环 → 派发 S5-03：
                   follow.h +1 / follow.c 2 处编译期禁用 P_INH（STREAK_MAX=12U 原样保留），
                   hex 94,887B @12-29 11:03:16；上方向 F05 HOLD 残余 (-9,-11)px 进 ±12px
                   核心死区，P +27.6/+27.5、F40/E0/U0；四方向收敛、三方向回归、
                   NO_TGT/TIMOUT/方案 A 双停/30s 抬头零回归。L5 已修复。
                   ★ S5-03 已派（仅 main.c OLED 双页精简，严格按 PLAN_STAGE_05 §六）：
                   页0 通信与安全 / 页1 视觉与云台，车端删 RPM/PWM/里程计（上位机已有），
                   沿用 OLED_RefreshPage ~3ms + Gimbal_IsSafeForBlockingIO + 3s 轮换；
                   APPROACH 仅显示预留不实现模式二。L6 强背光、L7 手感优化留后续单。
[2026-12-29 11:00] ★ S5-02 🟡 有条件通过（Conditional Pass）+ 派发 S5-02B：
                   右/左/下静态收敛精准（-2,+1 / +3,0 / -18,+16 px，F38~39/E0/U0），
                   NO_TGT/方案 A 双停/底盘满载零回归，30s 抬头未复现，GIMBAL_LOST 按规则
                   沿用阶段 4 实证；但上方向因 F05 FOLLOW_PITCH_UP_STREAK_MAX=12U 在 YOLO
                   38~39fps 下仅 ~0.31s，误拦正常上抬触发 P_INH（残余 +21,+82 / +15,+57 px）
                   → 收敛门禁未过，不放行 S5-03。
                   ★ 拍板：编译期禁用 P_INH（follow.h 新增 FOLLOW_PITCH_INHIBIT_EN=0 +
                   follow.c 两处条件加开关，共 3~5 行）；严禁把 STREAK_MAX 直接改 0
                   （follow.c:374 首帧恒真误触发）。复测上方向进 ±18px 滞回即补完门禁。
                   已知项登记：L5 P_INH 时序失配(S5-02B 修)、L6 强背光识别不到(后续补拍
                   ~40 张逆光图重训)、L7 中心慢摆/Yaw 限幅 60°/ARR_FOLLOW=11 提速(后续手感单)。
[2026-12-29 10:30] ★ S5-01 ✅ 核心交付签收（定量补测并入 S5-02，不重复开单）：
                   MaixCAM-Pro NPU YOLO 自训练 red 模型部署 + W1 四方向 320×240 物理坐标
                   与旧色块同帧对齐 + 12B 帧 4 组字节 100% 一致 + STM32/旧脚本零改动实证
                   （breathing diff 空、hex 12-28 15:21:45 未变）+ 12V 脱 ST-Link TIMOUT 根因
                   = MaixCAM GND 脱落已复接消除；TX 29~30fps ↔ OLED E:0 U:0。
                   ★ MaixPy v4.12.5 排障必留：rm_default_comm_listener() +
                   pinmap.set_pin_function("A16","UART0_TX") + 在 NPU/相机前开 uart.UART。
                   ★ 已派 S5-02（纯实测单，W1~W8 补齐 L4 与多光照/抬头定量），
                   未过不得进 S5-03（OLED 精简）与 S5-04（模式二趋近）。
                   人类后续优化需求登记：Yaw 跟随限幅 60° 可放宽、ARR_FOLLOW=11(47°/s) 略慢，
                   均待 S5-02 通过后再评估，本轮不改任何安全常量。
[2026-12-28 16:00] ★ 人类明确批准启动阶段 5（15:58）→ S5-01 已派发（反重力持锁）：
                   MaixCAM Pro NPU YOLO 替换纯 LAB 色块，★ 12B 帧与 STM32 vision.c/通信层
                   零改动，旧 v5.3-F05 脚本零改作回滚基线；W1 阻塞项 = 竖屏 90° 下 YOLO 输出
                   cx/cy/area 必须与旧脚本物理画面坐标一致（不交换 x/y、不旋转、不归一化）；
                   新建 TOOL\maixcam_yolo_uart.py + 模型文件；门禁全过后派 S5-02（L4 静态补测）。
[2026-12-28 15:57] ★ Codex 阶段 5 正式规划已定稿（breath\AI_COLLAB\PLAN_STAGE_05.md 413 行 +
                   PROJECT_OVERVIEW.md 305 行已更新；未改源码/.ioc/hex）。
                   优先级 P0 YOLO / P1 OLED 精简 / P2 模式二视觉自主趋近；
                   六单顺序 S5-01 YOLO → S5-02 L4 静态补测(YOLO 后第一道实车门禁，未过不得进
                   OLED 改版与模式二) → S5-03 OLED 精简 → S5-04 模式二 → S5-05 安全联动与故障注入
                   → S5-06 全车联合回归。模式二经 Chassis_SetVelocity(vx,omega) 走现有 1ms 差速
                   运动学，禁直接 PWM、不让 HC-12 进趋近内环；方案 A 急停/超时仍最高优先级。
                   ★ 阶段 5 已规划、待人类批准启动；WorkBuddy 未派 S5-01，实现细则经批准后再拆。
[2026-12-28 15:45] ★ 阶段 4 正式收口（Closed with Known Limitations）：F05 v2 交付，
                   git 实证零硬件动作、禁改红线全守住；MaixPy v5.3-F05（TOP_MARGIN_PX=28 /
                   MIN_FILL_RATIO=0.48，12B 帧不变）+ follow.c 抬头抑制（12 帧/~400ms）+ main.c
                   F05 P_INH；14 个手动 .c、hex 95,247B @12-28 15:21:45（晚于源码）。
                   ★ 软件侧 Pitch 抬头未能压制（实车视觉链路一直 TIMOUT + LAB 色块光照敏感），
                   人类裁定不再在色块方案上排查，静态补测顺延至阶段 5 换 YOLO 后一次性做。
                   L1~L4 已知限制清单移交阶段 5，不再开任何排查单；本交接给 Codex 做阶段末总览与
                   阶段 5 规划：① MaixCAM Pro NPU YOLO（保持 12B 帧协议、STM32 通信零改）
                   ② OLED 精简（常显串口/视觉/云台状态，速度等遥测电脑上位机看）
                   ③ 模式二「视觉自主趋近」（基于 Yaw 偏角 + 目标面积控制底盘转向靠近）。
                   称呼统一「反重力」，不写 Argon。
[2026-12-26 17:42] ★ 人类裁定：硬件到此为止，不再排查 L1 错帧（登记已知限制接受现状），
                   L2 Pitch 抬头只给软件侧最后一轮轻量尝试，压不住就拉倒；
                   原 F05 v1 硬件整改/分槽/外部上拉全部作废，改写为 F05 v2（纯软件 + 静态补测）。
                   ★ 一轮退出条件：F05 交付即阶段 4 收口，无论 L2 是否根治都不再开第二轮单，
                   转 Codex 阶段末总览与阶段 5 规划。
[2026-12-26 17:38] ★ F04 有条件收口（Conditional Pass）：主功能链路全打通，方案 A 豁免
                   git diff 实证 +10 行（.h +1 / .c +9，volatile、CMD_ACTION_STOP 不清零、
                   Init 清零）零改底盘算法/协议/26B 遥测；14 个手动 .c；边走边识别、
                   CMD_STOP/400ms 双停联动、12V 满载稳定；强 EMI F=26~30 未死锁。
                   但 L1 错帧 E 偏高(999/102)、L2 Pitch 偶发抬头、L3 静态补测缺失 →
                   不进阶段 5，已派 F05 清零。★ 裁决 PITCH_ARRIVE_ERR_CNT 本单不改，
                   避免与 L2 硬件排查混淆归因，清零后再单独评估定点紧死区。
[2026-12-26 15:50] ★ F04 方案 A 裁决放行：反重力实查发现"禁改 comm_*.c"与门禁 #6
                   "CMD_STOP 急停同时作用于底盘与云台"冲突（comm_session.c:86 CMD_STOP
                   只调 Abort+ForceStop 后 return；link.py 后续每 ~170ms 发 CMD_POLL 心跳，
                   现有公开变量无法区分 CMD_STOP 与松手停车）。
                   批准精准小豁免：仅 comm_session.h/.c 新增只读标志 commEmergencyStopFlag
                   （约 6~8 行，CMD_STOP 置 1、非 CMD_POLL 新指令清 0），零改底盘算法/协议/26B 遥测；
                   Follow_Update 由 commTimedOutFlag || commEmergencyStopFlag 统一门控。
                   F04 派单允许/禁止清单与提示词已同步修订。
[2026-12-26 15:42] ★ F03 ✅ 签收：Step 2 八项门禁全过。B1 唯一回调 comm_uart.c:218
                   （git diff 核实仅加 6 行分发，USART1 分支原样）；四条视觉加固、P1 全阶梯 1/2/3/4/5
                   代码实证；13 个手动 .c、0 Error/0 Warning；强 EMI 工况（底盘四轮转动+D36A
                   保持+MaixCAM 30fps+HC-12 在线）下 USART3 ~30fps 无死锁、无高频 TIMOUT；
                   NO_TGT/TIMOUT 正常、底盘与 HC-12/400ms 零回归。
                   ★ F04 已派（Step 3 跟随 + 全车满载联合回归，融合收官单）；
                   重点：急停/400ms 超时须同时作用于底盘与云台，Follow_Update 不得绕过
                   Gimbal_SafeHoldCurrent 续跟；F04 抄录强 EMI 瞬间 F/E/U 并评估 Pitch 死区余量。
[2026-12-25 13:10] ★ F02 ✅ 签收：Step 0/1 全部门禁通过，主工程已融合双轴（12 个手动 .c、
                   0 Error/0 Warning、底盘零回归、P1 实证、OLED 分页双页、400ms 断链联动云台
                   安全停位）。现场闭环两处硬件问题：① PC6/PC7 接反（实测触发 LOST 锁死验证有效，
                   对调后双轴到位）；② 云台机械朝向朝车尾+线束偏置 → 机械旋转 180° 对正车头，
                   Yaw ±90° 带全线束扫角零干涉。
                   ★ F03 已派（Step 2 视觉链路 + B1 统一分发，云台静止），待强 EMI 验证。
[2026-12-24 15:42] ★ 人类明确批准启动正式融合（15:41）→ F02 已派发（Step 1 底盘+云台双轴，
                   不接视觉）；文件锁已登记（反重力持 gimbal/oled/main，人类持 .ioc）。
                   Step 0 门禁须人类逐项确认（H1~H6、基线备份可恢复、供电共地、CubeMX 变更单）。
                   严格按 Codex 规划：I2C1=400kHz / StackSize=0x800 / P1 优先级 /
                   OLED_RefreshPage 分页 + 双页 UI；不提前塞视觉/跟随/激光。
[2026-12-24 15:20] ★ Codex 阶段 4 总览与正式融合规划已定稿：breath\AI_COLLAB\PLAN_STAGE_04.md
                   (404 行) + PROJECT_OVERVIEW.md 已更新（分工表已改「反重力」）。
                   拍板：B1 按 USART1/USART3 统一分发；B2 I2C1 400kHz + OLED_RefreshPage 分页 +
                   阻塞门控；B3 采纳 P1（否决现阶段 P2）；StackSize 0x400→0x800；OLED 双页切换；
                   HC-12 云台模式命令本轮不新增；不做实体发射机构；激光后续独立小任务
                   （上电默认关，CMD_STOP/目标丢失/通信超时均须关）。
                   ★ 正式融合仍未启动，等人类明确批准 + H1~H6，批准后派 F02/F03/F04。
[2026-12-24 14:55] F01 ✅ 完成（产出 FUSION_PRECHECK.md，主工程/沙盒源码零改动）：
                   硬件 100% 零冲突，结论「条件就绪 Conditional Go」；4 项阻塞：
                   B1 HAL_UART_ErrorCallback 重定义（comm_uart.c:218 vs vision.c:270，L6200E）、
                   B2 主工程 I2C1=100kHz→OLED ~90ms 抽干脉冲缓冲（推荐 400kHz + 分页刷新）、
                   B3 主工程 SysTick=15 且 10ms 同步轮询 IMU 400μs~2ms，与 SysTick=0 冲突
                   （推荐 P1：TIM6/7=1 > EXTI=2 > SysTick=3 > USART3=4 > USART1=5）、
                   B4 硬件整改 H1~H6 + 满载供电实测。★ 正式融合未启动，等人类整改 + Codex 拍板。
[2026-12-24 10:30] ★ 沙盒阶段 4 全部闭环（G01~G05 + G03B）。G03B 验收通过：
                   TIM6/7 异步脉冲 + 5 步梯形变速，双轴并行、跟随丝滑度用户确认「ok很好了」；
                   Yaw +45°→+44.5°(0.5°)、越界钳位 +90°/+100°、视觉 30fps 无回归、
                   NO_TGT/TIMEOUT 锁停、上电不动。真机意外验证 GIMBAL_LOST 锁死有效
                   （Pitch 编码器杜邦线松脱 → PS:LOST 锁停不补发、EN2 保持未下坠）。
                   ★ 两项关键优化必须随融合带走：同向在线流式续帧（消 10Hz 启停顿挫）+
                   帧同步错峰刷 OLED（SSD1306 全屏刷新 ~23.6ms，仅在视觉帧间空窗刷，
                   避免 I2C 阻塞抽干脉冲缓冲）。
                   ★ 融合硬件提醒：Pitch 编码器线束余量偏紧需换加长线+扎带；PB0/PB1 必须 3.3V。
[2026-12-24 10:30] F01 已派：融合前清点与冲突核对（只读/文档单，不碰主工程代码）。
[2026-12-24 09:50] ★ 用户决策：不做实体发射机构，原 G06 开火互锁取消；激光指示（1 GPIO）后续可选、先跳过。
[2026-12-24 09:50] G05 验收通过：竖屏 90° 安装适配（FOLLOW_MOUNT_VERTICAL=1）、KP=0.22、
                   NO_TGT/TIMEOUT 锁停当前位、目标追踪跑通。★ 第 4 条视觉加固：
                   必须成对清零 CR3.EIE 与 CR1.PEIE（HAL_UARTEx_ReceiveToIdle_DMA 默认置 PEIE，
                   仅清 EIE 会因电机 EMI 触发 HAL_UART_IRQHandler 错误分支提前 return 不清 IDLE 标志
                   → 100% USART3 中断死锁）；串口短整线+双绞远离 12V 电机线。
[2026-12-24 09:50] G03B 已派：TIM6(Yaw)/TIM7(Pitch) 异步发脉冲 + 梯形变速，
                   优先级裁决 = 1（低于 SysTick 0、高于 EXTI 2、高于 USART3 IDLE 3），
                   替代主循环 HAL_Delay(2) 阻塞发脉冲；安全参数零回归；端到端延迟待 G03B 后实测。
[2026-12-23 21:40] G04 验收通过：12B 定长帧、30fps、NO_TGT/TIMEOUT 正常、双轴无回归、
                   0 Error 0 Warning。★ 现场排障经验（融合必保留）：HSI 168MHz 对 115200 有容差
                   且 PC11 无上拉 → NE/FE 错帧 + HAL 强杀 DMA 致周期性 TIMEOUT；
                   在 Vision_StartRxDma() 补 PC11 内部上拉 + USART_CR3_ONEBIT + 清 EIE 后根治。
[2026-12-23 21:40] G05 已派：MaixCAM 正立装 Pitch 支架 + 预留线束余量；W1 先做方向标定
                   （相机朝向决定符号，不许猜）；跟随层 ±60° 限幅+3°/帧限速+10px 死区；
                   NO_TGT/TIMEOUT 立即停跟随保持当前位（不回中位）；不接开火。
[2026-12-23 17:10] ★ 硬件保护认账：我在 G03 提示词里写了「Pitch 编码器 VCC→5V」，是错的。
                   PB0/PB1 是 TTa 脚（非 5V 容忍，上限 3.6V）；反重力查手册改用 3.3V 供电并实测
                   稳定零丢计数，避免烧板。融合到主工程时同样必须 3.3V 或电平转换。
[2026-12-23 17:10] G03 验收通过：PB0/PB1 EXTI 双边沿 4 倍频软件正交解码、Pitch 机械总行程实测 228.7°
                   （非原估 270°）、钳位 ±100° 留 ≥13.9° 余量、+30°/-30° 偏差 0.1°~0.2°、
                   越界钳位不顶挡块、双轴共存 Yaw +45° 偏差 0.5°。G04 已派发。
[2026-12-23 16:40] ★ 裁决撤回：Pitch 编码器改回 V2 §10 的 PB0/PB1 → EXTI0/1 双边沿软件解码。
                   原因：引脚方案必须按与主工程融合零冲突核对，breathing.ioc 中 PA0/PA1=TIM5(M3 底盘编码器
                   Locked=true)、PA5/PB3=TIM2(M4)，不可用；G03 派单已全量修正。
[2026-12-23 16:35] ★ 重大通道纠正：Yaw 实接 D36A 第 2 路(ST2/DIR2/EN2)，Pitch 才是第 1 路(ST1/DIR1/EN1)。
                   实测记录 §3 已修正，G03 接 Pitch 时务必接到第 1 路，别按旧记录接第 2 路。
[2026-12-23 16:35] G02 验收通过：DIR 映射明确、1.25125 cnt/step 吻合理论、+45°/-45° 偏差 0.1°~0.3°、
                   上电不动、安全参数齐全、零禁改文件触碰。已归档。
[2026-12-23 16:35] ★ 视角说明：G01"看电机尾轴手转顺时针 cnt 增"与 G02 W1"俯视 DIR=0 逆时针 cnt 增"
                   是同一物理方向的不同视角表述，不矛盾；闭环以 W1 的 DIR 映射为准。
[2026-12-23 16:35] 用户期间更换了新 STM32F407VET6 核心板，新板 + OLED + 编码器 + D36A 全链路已验证完好。
[2026-12-05 21:10] G01 验收通过：VCC=5V、端子顺序 GND/Z/PWM/B/A/VCC、A→PC6/B→PC7、~4002 计数/圈。
```

## 7. 待确认 / 易错点

```text
1. ★ D36A 通道：Yaw=第 2 路，Pitch=第 1 路（别反了）
2. ★ **PB0/PB1 是 TTa 非 5V 容忍（上限 3.6V）** —— Pitch 编码器 VCC 必须 3.3V（已实测通过），
   融合进主工程时同样不能灌 5V；Yaw 的 PC6/PC7 才是 5V tolerant，两者别混
3. ★ 引脚硬约束：所有引脚/外设必须按【与主工程融合零冲突】核对，不能只看沙盒板物理空闲！
   PA0/PA1=TIM5(M3 底盘编码器, Locked)，PA5/PB3=TIM2(M4)，一律禁用；
   融合后资源总账：底盘 TIM1+TIM2~5+I2C1+I2C2+USART1；云台 TIM6/7+TIM8+EXTI0/1+6 GPIO；视觉 USART3
4. Yaw 无机械限位，碰停归零不成立；沙盒人为摆零，正式加原点开关 PC3
5. Pitch 机械总行程实测 **228.7°**（-114.8° ~ +113.9°，非原估 270°）；钳位 ±100° 留 ≥13.9° 余量
6. Yaw 闭环用 (int16_t)(uint16_t) 16 位有符号读数，严禁改回无符号强转
7. 双轴主循环分批(25步)与 I2C OLED 刷屏交替导致轻微顿挫，后续 G03B 切 TIM6/7 定时中断发脉冲
8. 编码器 4000 计数/圈 ≠ 步进 3200 脉冲/圈，1 脉冲≈1.25 计数，换算必须代入验算
9. 中断优先级现状：SysTick=0 > EXTI0/1=2 > USART3 IDLE / DMA1_Stream1 = 3
10. ★ 视觉链路四条硬件加固（PC11 上拉 + ONEBIT + 清 CR3.EIE + 清 CR1.PEIE）融合主工程必须保留；
    主工程若换 HSE 外部晶振串口时钟更准，但四条加固仍建议留着抗干扰；
    串口线用短整线+双绞远离 12V 电机线
11. MaixCAM 当前为**竖屏 90° 安装**（FOLLOW_MOUNT_VERTICAL=1）：物体右移 cy 增→Yaw 减角，
    物体上移 cx 增→Pitch 增角；改回横屏需置 0 并重标符号
12. 视觉端到端总延迟尚未精确实测（G05 受 HAL_Delay 阻塞影响），待 G03B 中断平滑后补测
13. 不做实体发射机构（用户 12-24 决定）；激光指示（1 GPIO）后续可选
14. ★ 主工程 OLED 刷新耗时约 90ms（惯性导航阶段实测），远大于沙盒 SSD1306 的 23.6ms；
    融合时必须评估 OLED 刷新与 30fps 视觉帧 / TIM6-7 脉冲流式续帧的冲突，
    G03B 的 `Gimbal_IsSafeForBlockingIO()` 与帧同步错峰刷屏机制必须保留或等价替代
15. ★ 融合硬件整改：Pitch 编码器杜邦线余量偏紧（曾拉松触发 LOST）→ 换加长线 + 扎带固定；
    PB0/PB1 继续 3.3V；串口短整线双绞远离 12V 电机线；整机满载 12V 压降/电流实测
16. ★ 融合源码硬冲突 B1：主工程 `comm_uart.c:218` 与沙盒 `vision.c:270` 都定义了
    `HAL_UART_ErrorCallback`，直接合并会 L6200E；须拆为按 USART1/USART3 统一分发
17. ★ 融合优先级陷阱 B3：主工程 `SysTick=15`（且每 10ms 同步轮询 IMU 400μs~2ms），
    不能简单套沙盒的 `SysTick=0`；Codex 须在 P1（重排优先级）/ P2（先移出 IMU）间拍板
18. ★ 阶段 4 已收口（12-28）：主工程采用 P1 阶梯 TIM6/7=1 > EXTI0/1=2 > SysTick=3 >
    USART3/DMA=4 > USART1=5，覆盖上面沙盒旧优先级；已知限制 L1~L4 见 §5 与
    `ACCEPTANCE\STAGE_03.md` §10，不再开排查单，阶段 5 一次性复测
```

---

**细节指针**：派单全文 → `DISPATCHES\STAGE_01\`；实测数据 → Keil 工程根 `实测记录.md`；方案 → 主工程 AI_COLLAB 有效文档。
