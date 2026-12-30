# AI_SYNC — 云台沙盒状态同步板

> 所有 AI 共用的第一入口。WorkBuddy 维护 §2/§4/§6/§7；其他模型只读并回传。
> 最后更新：2026-12-30 21:32 ｜ 维护：WorkBuddy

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
**S5-01~S5-06 全部通过，阶段 5 ✅ 实现正式收口；Codex 阶段 6 规划 ✅ 已定稿**
（`breath\AI_COLLAB\PLAN_STAGE_06.md`）；**人类 ✅ 已明确批准启动阶段 6（12-30 10:33）**。
**S6-00~S6-07 ✅ 全部通过，阶段 6 正式收口**；跟随 PD=0.10/0.22、Yaw 限幅 ±60°、Pitch 限幅 ±45°（人类指令收紧）、`GIMBAL_FOLLOW_ARR_ACTIVE=9U`(500步/s)，模式二转向死区 6.0°/9.0°，现行硬护栏 0.25/0.65（默认 0.20/0.50 一键回退）。
**S6-06 W1 论证 ✅ + W2 单独批准 ✅ + W3 候选版全过 ✅**；★ 人类 16:14 二次确认采用
`APPROACH_GUARDRAIL_CANDIDATE_EN=1`（vx≤0.25m/s、|omega|≤0.65rad/s、禁倒车、斜率不变），
默认 0.20/0.50 版完整保留在 `#else` + 独立 hex/zip/Git 标签 `s6-05-default-guardrail` 一键回退。
**S6-07 ✅ 通过（Codex §七 11/11 全过，阶段 6 实现正式收口）**；
**Codex 阶段 7 正式规划 ✅ 已定稿**（`breath\AI_COLLAB\PLAN_STAGE_07.md` + `PROJECT_OVERVIEW.md` 已更新）。
**人类 ✅ 已明确批准启动阶段 7（12-30 16:35）**，按 `PLAN_STAGE_07.md` 拆出 S7-00~S7-05 共 6 单，严格串行。
**S7-00 ✅、S7-01 ✅ 通过**；★ 车端视觉运行态升级为 v4 `model_340099` +
`maixcam_yolo_uart_v4.py`（v3/v2 一键回退），先 L8 后 FPV 原则保持。
**阶段 7 全部收口（主线 S7-00~S7-05 11/11 + 附单 S7-06 4/4 全过，人类 21:25 实车签收）**；
当前**无派单、无文件锁**，最终 hex 103,932B @12-30 21:13:39；
待人类执行 `stage-07-final` 冻结备份后移交 **Codex 阶段末总览与阶段 8（树莓派导航）规划**
（速览卡 `BRIEF_FOR_CODEX_STAGE_08.md`）；阶段 8 未启动。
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
| 视觉跟随（G05 沙盒历史） | `follow.h/.c`：★ **竖屏 90° 安装**（`FOLLOW_MOUNT_VERTICAL=1`，dx=cy-120、dy=cx-160，YAW_SIGN=-1 / PITCH_SIGN=+1）；G05 原 KP=0.22、死区 10px、±60° 限幅、2.5°/帧限速；★ 主工程现行参数见下方 S6-03 行 | 12-24 G05 实测 |
| ★ 视觉跟随现行参数（S6-04 后） | `follow.h` PD KP=**0.10f** / KD=**0.22f**（S6-03 原 0.16/0.08，回退基线）；`FOLLOW_MAX_YAW_DEG=60.0f` 裁定不外扩（低于模式二 75° 硬保护留 15° 裕度）；`FOLLOW_MAX_PITCH_DEG=**45.0f**`（S6-04 人类指令收紧，回退 60.0f）；死区 12/18px、MAX_STEP_DEG=3.3、`FOLLOW_PITCH_INHIBIT_EN=0`；`gimbal.c GIMBAL_FOLLOW_ARR_ACTIVE=9U`(500步/s，基线 `gimbal.h ARR_FOLLOW=11U` 保留回退，严格 == ARR_CRUISE=9U 边界)；`PITCH_ARRIVE_ERR_CNT=20` 未动 | 12-30 S6-03/04 实测 |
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
| ★ 阶段 6 规划与批准 | `breath\AI_COLLAB\PLAN_STAGE_06.md`（414 行，阶段 5 总览验收 10/10 + 阶段 6 目标/顺序 S6-00~07/分批门禁/§七总表）；**人类明确批准启动（12-30 10:33）**；红线：L1/L2 不改、12B 帧/旧命令/15 手动 .c/方案 A 与 9/9 故障退出不回退、上电默认 GIMBAL_ONLY、不做实体发射机构、激光不混入、硬护栏默认不放宽 | Codex / 人类 |
| ★ 阶段 6 拆单（12-30 10:40） | `DISPATCHES\STAGE_05\S6_00~S6_07` 共 8 单全部落盘（各含可复制提示词），严格串行：S6-00 基线备份 → S6-01 MaixCAM 既有自启确认(不新增开发) → S6-02 L6 逆光重训 → S6-03 L7 慢摆治理(先稳定，不同时改限幅与速度) → S6-04 限幅/速度分步(一次一因素) → S6-05 模式二死区 3.5/5.5→6/9(不改硬护栏) → S6-06 硬护栏安全论证与候选(默认不放宽，须人类单独批准) → S6-07 全车联合回归 | WorkBuddy |
| ★ S6-00 成果（12-30 ✅） | `D:\stm32\stm32f4\backups\stage-05-final_2026-12-30.zip` 39,064,102B（241 文件、CRC 0 损坏、人类确认可恢复）；附注标签 `stage-05-final`(8f11ff46)；git status 空；15 手动 .c、hex 101,346B / axf 1,101,892B @11:54:57、L1/L2 与硬护栏现状核对通过；零改动 → 放行 S6-01 | S6-00 实测 + 核对 |
| ★ 视觉运行态（S7-01 后，现行） | 车端运行 MaixHub Task 340099 `TOOL\yolo_model\v4\model_340099.mud/.cvimodel` + `TOOL\yolo_model\v4\maixcam_yolo_uart_v4.py`（仅切模型路径，12B 帧与三条排障逐字沿用）；无手静置 120 张三路分离、未见 test 18 组、val_acc=0.909/loss=0.433；v3 `model_340040` 与 v2 `model_339564` 完整保留秒级一键回退；台账 `TOOL\yolo_model\MODEL_LEDGER.md` | S7-01 实测 |
| 视觉历史（S6-02） | v3 `model_340040` 逆光独立验证集 10%→100%，推理 22.9ms；现已作为回退基线完整保留 | S6-02 实测 |
| ★ S6-02 成果（12-30 ✅） | 补拍逆光 50 张（40 训练 / 10 独立验证），合并 ~240 张重训 YOLOv5s 320×320 INT8；独立逆光检出率 1/10→10/10（+90%）、推理 22.5→22.9ms 持平；正常光照与 NO_TGT/TIMEOUT 人类综合确认无回退（未逐帧抄录 F/E/U，按一致口径接受、不编造）；旧模型/旧脚本/hex 零改动实证；放行 S6-03 | S6-02 实测 + 核对 |
| ★ S6-01 成果（12-30 ✅） | 零改动实证（git status 空、hex 101,346B @11:54:57、YOLO 脚本 11,067B）；`TOOL\app.yaml` 既有脱机自启应用 `red_2027` v1.1.1；MaixPy 三条排障与 12B 帧在册；人类综合确认既有自启/模型加载/串口恢复/无持续 TIMOUT，沿用阶段 5 脱机基线 F38~40 E0 U0；★ 未逐次抄录 10 行冷启动 F/E/U，按 S5-05/S5-06 一致口径接受、不编造；TIMEOUT 双停与手动回退可用 | S6-01 实测 + 核对 |
| ★ S6-03 成果（12-30 ✅） | W1 改前视频逐帧定性：Y 1~7°/P 1~10° 中心极限环（40fps+60ms 滞后下领跑过激、阻尼偏弱）；`follow.h +9/-4` 调 KP 0.16→0.10、KD 0.08→0.22（回退基线明确），死区 12/18、限幅 60°、ARR_FOLLOW=11、Pitch 死区 20 全未动；新 hex 101,346B @11:40:51、0 Error/0 Warning；人类综合签收「ok妥了完毕」（改后极值未抄录，按一致口径不编造） | S6-03 实测 + 核对 |
| ★ S6-04 成果（12-30 ✅） | W1 裁定 Yaw ±60° 不外扩；W3 `gimbal.c GIMBAL_FOLLOW_ARR_ACTIVE` 11U→10U→9U（417→500 步/s，严格 == ARR_CRUISE=9U 不丢步边界），`gimbal.h ARR_FOLLOW=11U` 保留回退；人类指令收紧 `FOLLOW_MAX_PITCH_DEG` 60°→45°（更保守，回退 60°），gimbal.h 全部 Pitch 安全常量零改；hex 101,211B @11:58:27、0 Error/0 Warning；人类「非常丝滑」综合签收 | S6-04 实测 + 核对 |
| ★ S6-05 成果（12-30 ✅） | `approach.h:40-41` 两行：YawDead 3.5°→6.0°、YawWake 5.5°→9.0°（Wake>Dead，均<Align18°，回退 3.5/5.5）；hex 101,211B @12:06:15、0 Error/0 Warning；空旷地面人类综合签收微调改善、大偏角正确、无打滑、NO_TGT/TIMEOUT/CMD_STOP/400ms/GIMBAL_ONLY 全有效（未抄录计数，按一致口径不编造）；硬护栏 0.20/0.50/禁倒车与 9/9 故障链零改 | S6-05 实测 + 核对 |
| ★ S6-06 W1+W2 成果（12-30 ✅） | 论证文档 `breath\AI_COLLAB\S6_06_GUARDRAIL_SAFETY_CASE.md`（9,609B @15:58）；9 项论证完整（制动 1.3~3.1cm 保守≤6cm、400ms 窗口 ~13cm 保守≤17cm、低摩擦/斜坡禁区、目标突丢 20ms+150ms 停转、9/9 退出链），零编造声明「制动距离尚未贴尺实测，W3 须复核」；5 条强制安全条件在册；★ W2 人类 15:59 单独批准「直接提速就行」针对 0.25/0.65 候选第一步；W1 零源码/护栏改动，hex 仍 101,211B @12:06:15 | 论证 + 人类批准 |
| ★ S6-06 W3 成果（12-30 ✅） | 默认 0.20/0.50 版独立备份：`backups\s6-05-default-020-050\breathing_s6_05_default_020_050.hex`（101,211B @12:06:15，SHA256 f69d658f…2392fd）+ `s6-05-default-020-050_2026-12-30.zip`（283,055B CRC0）+ Git 标签 `s6-05-default-guardrail`(811fd69c)；唯一源码改动 `approach.h` 新增编译期宏 `APPROACH_GUARDRAIL_CANDIDATE_EN=1`（候选 0.25/0.65，#else 默认 0.20/0.50；OMEGA_MAX/VX_CRUISE 绑定硬护栏），禁倒车、Slew 0.80/3.00、9/9 退出、方案 A 零改；hex 101,240B / axf 1,101,956B @16:05:35；AREA_STOP 实测约 20+cm 稳停未碰目标；CMD_STOP/400ms 仅定性「滑的肯定不多」（未加卷尺，按一致口径接受、不编造）；9/9 审计 + 满载 12V/D36A/MaixCAM 无故障；★ 人类 16:14 二次确认采用候选版进 S6-07 | W3 回传 + 实证 |
| ★ S6-07 成果与阶段 6 收口（12-30 ✅） | Codex §七 **11/11 全过**；零代码改动实证（git diff 仅 S6-03/04/05/06 已签收的 follow.h/gimbal.c/approach.h，另 TOOL/dist zip 时间戳）；15 个手动 .c，最终 hex 101,240B / axf 1,101,956B @12-30 16:05:35，0 Error/0 Warning；全车联合满载（1ms PID+IMU+里程计+HC-12+OLED 双页+YOLO v3+云台 9U+模式二 0.25/0.65）与 9/9 安全复测人类 16:22 综合签收「都通过」；无激光/发射机构；新建 `BRIEF_FOR_CODEX_STAGE_07.md` 移交 Codex；L8 与 WiFi FPV 融合需求登记移交 | S6-07 实测 + 核对 |
| ★ Codex 阶段 7 正式规划（12-30 16:30 定稿） | `breath\AI_COLLAB\PLAN_STAGE_07.md`（425 行）+ `PROJECT_OVERVIEW.md` 已更新。优先级 **P0 L8 无手静置红牌数据与 YOLO 重训 / P1 WiFi FPV 与 YOLO·视觉串口共存验证 / P1 FPV HMI 融合 0x30·0x31 / P2 CMD_STOP·400ms 卷尺量化（仅正式安全报告时）**；顺序 **S7-00 基线冻结与批准 → S7-01 L8 重训 → S7-02 FPV 独立链路/带宽/延迟 → S7-03 FPV·YOLO·视觉串口共存与 EMI → S7-04 HMI 融合模式二 → S7-05 全车联合回归**；三链隔离 HC-12/USART1(0x30/0x31/CMD_STOP/遥测) + USART3/DMA(YOLO 12B) + WiFi(仅 MJPEG)；MaixCAM 高优 YOLO+12B、后台 MJPEG/HTTP；初始 640×360 / 15fps / 单客户端 / 单槽最新帧 / 延迟 ≤300ms；视频断流不直控执行器，模式二中视频丢失 >1s 建议 HMI 发 0x30=0 退出趋近，STM32 安全链独立工作 | Codex 接 MiMo |
| ★ 阶段 7 拆单（12-30 16:36） | `DISPATCHES\STAGE_06\S7_00~S7_05` 共 6 单全部落盘（各含可复制提示词），严格串行：S7-00 基线冻结与批准 → S7-01 L8 无手静置重训(P0) → S7-02 FPV 独立链路/带宽/延迟 → S7-03 FPV/YOLO/视觉串口共存与 EMI → S7-04 HMI 融合 0x30/0x31 → S7-05 全车联合回归 | WorkBuddy |
| ★ S7-00 成果（12-30 ✅） | 归档 `backups\stage-06-final_2026-12-30.zip`（36,715,514B，255 文件，CRC0）+ 附注标签 `stage-06-final`(2c640107)，`git diff stage-06-final` 为空（本单零改动）；15 手动 .c、hex 101,240B / axf 1,101,956B @16:05:35（SHA256 3b1d3853647dae08）、v3/v2 模型与默认 0.20/0.50 护栏回退均在册；W4 前置（无手红牌/局域网 PC+MaixCAM/天线远离动力线/强 EMI 与监护）人类确认就绪 | S7-00 回传 + 核对 |
| ★ S7-01 成果（12-30 ✅） | L8 无手静置 120 张三路分离（train 90 合并原 ~240 张共 ~330 / val 12 / 未见 test 18 组）；v4 `model_340099`（TOOL\yolo_model\v4\，YOLOv5s 320×320 INT8，val_acc=0.909/loss=0.433 优于 v3 0.508）+ `maixcam_yolo_uart_v4.py`（12B 帧与三条排障逐字沿用）；人类实车签收「非常好使收单」；未跑 eval_compare_s7_01.py 离线逐张对比（不编造，按一致口径接受，脚本备查）；STM32/旧 v3·v2/FPV 零改 | S7-01 回传 + 核对 |
| ★ S7-02 成果（12-30 ✅） | 新增纯观察链 `TOOL\hmi_fpv\maixcam_yolo_uart_fpv.py`（高优 v4+12B 三条排障 / 后台 MJPEG+HTTP :8080，MAX_CLIENTS=1 单槽最新帧、无客户端零编码、串口优先四级降级）+ `bench_fpv_s7_02.py`；真 WiFi 640×360 MJPEG 中位 15.87fps（10s 均值 14.67fps，已调 FPV_TARGET_FPS_L0=20.0 待 S7-03 复核 ≥15）、3.66Mbps、延迟 ≤145.1ms、重连 150.3ms、拉流 uart_fps=29.7、无客户端 enc_delta=0；三链隔离（仅只读 GET，无 POST，control_over_wifi=false）；STM32/旧脚本/模型零改 | S7-02 实测 + 核对 |
| ★ S7-03 成果（12-30 ✅） | ★ 必复核项闭环：FPV 10s 均值 **15.55fps**（157 帧/10s，≥15）、dt_P50=65.6ms/P95=94.5ms、BW=3.44Mbps、延迟 ≤150.1ms；有客户端 uart_fps=31.2/yolo_inf=7ms/L0、重连 144.9ms、无客户端 enc_delta=0；串口优先四级降级阈值 25/22/18 代码实证且真机触发过 level=1；W2/W3/W5 人类综合签收（云台与强 EMI WiFi 开关、400ms 零回归、布线供电正常）；STM32/控制链零改 | S7-03 实测 + 核对 |
| ★ S7-04/05 成果与阶段 7 主线收口（12-30 ✅） | S7-04 `TOOL\hmi_fpv` 双线程融合 0x30/0x31 + F1/F2 + fault=1~9 + FPV 四角 HUD + 视频丢失 >1s 监督发 0x30=0；S7-05 Codex §九 **11/11 全过**，人类 18:14「整车都通过了，可以阶段收官了」；阶段 7 全程 STM32 源码/.ioc/hex 零改（hex 101,240B @12-30 16:05:35），仅 `TOOL\hmi_fpv` 四文件更新，v4 视觉/FPV/v3·v2 回退/0.25·0.65 与 0.20·0.50 护栏/方案 A 与 9/9 全保留 | S7-04/05 实测 + 核对 |
| ★ S7-06 附单已派（12-30 18:20） | `DISPATCHES\STAGE_06\S7_06_GIMBAL_MANUAL_LOOK.md`：键盘手动控制云台看路（I/J/K/L 或方向键 + 一键回中 + 手动/跟随切换）；★ 走 HC-12 新增 0x32(5B) 绝不走 WiFi；软限幅 Yaw±60°/Pitch±45°；急停/400ms/锁存/LOST 期间 0x32 拒收且不清除 commEmergencyStopFlag；0x30=1 自动退出手动；维持 15 手动 .c | WorkBuddy |
| ★ S7-06 成果与阶段 7 全部收口（12-30 ✅） | HC-12 新增 0x32 CMD_GIMBAL_MANUAL(5B: op+yaw/pitch 0.1°/LSB) 绝不走 WiFi；车端 comm_protocol.h/.c、comm_session.c(仅 0x32 分支，急停/400ms/锁存/模式二/LOST 一律拒收且不清 commEmergencyStopFlag)、follow.h/.c(FOLLOW_STATE_MANUAL_LOOK + PRIMASK 信箱 + ±60°/±45° 软限幅)、main.c(G:MAN)；上位机 TOOL\hmi_fpv 四文件(I/J/K/L 与方向键 + C 回中 + F3 切换 + HUD 控制源)；15 手动 .c、.ioc 零改；hex 103,932B / axf 1,109,012B @21:13:39；自动化测试 + 人类 21:25「ok全部好使！」；新建 BRIEF_FOR_CODEX_STAGE_08.md | S7-06 实测 + 核对 |
| 当前状态 | **阶段 7 ✅ 全部收口（主线 11/11 + 附单 4/4）；无派单、无文件锁，待人类 stage-07-final 备份后移交 Codex 阶段 8 规划** | WorkBuddy |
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
| — | — | 当前无锁（阶段 7 全部收口，阶段 8 待 Codex 规划与人类批准） |

> 当前锁：**无**。S7-00~S7-06 全部交付签收；阶段 8 须经 Codex 规划、人类批准后再派单登记。
> 人类待办：`stage-07-final` 冻结备份（当前 hex 103,932B @21:13:39）。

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
★ 阶段 5 ✅ 实现正式收口；Codex 阶段 6 规划 ✅ 定稿；人类批准 ✅（12-30 10:33）
────────────────────────────────────────────────────────
S6-00 基线冻结与批准           ✅ 通过（12-30，备份 39MB CRC0 损坏、标签 stage-05-final、工作区干净）
S6-01 MaixCAM 既有自启确认回归  ✅ 通过（既有 red_2027 自启 + 阶段 5 基线 + 综合确认，零改动）
S6-02 L6 逆光数据+YOLO 重训     ✅ 通过（逆光 10%→100%，推理 22.9ms，旧模型可回退，零改）
S6-03 L7 中心 Yaw 慢摆治理      ✅ 通过（KP→0.10/KD→0.22，限幅与 ARR_FOLLOW 未动）
S6-04 Yaw 限幅/速度分步优化     ✅ 通过（Yaw 维持 ±60°、ARR_ACTIVE=9U、Pitch 软限 45°，全可回退）
S6-05 模式二死区优化            ✅ 通过（6.0°/9.0°，Wake>Dead，硬护栏零改）
S6-06 硬护栏安全论证与候选版本   ✅ 通过（W1/W2/W3 全过，人类 16:14 二次确认采用 0.25/0.65 候选；默认 0.20/0.50 一键回退）
S6-07 全车联合回归与阶段 6 验收  ✅ 通过（12-30，Codex §七 11/11 全过）
★ 阶段 6 ✅ 实现正式收口；Codex 阶段 7 规划 ✅ 已定稿（PLAN_STAGE_07.md：P0 L8 / P1 FPV 共存与 HMI / P2 卷尺）
★ 人类批准 ✅（12-30 16:35）→ 阶段 7 启动
S7-00 基线冻结与批准           ✅ 通过（12-30，归档 36.7MB CRC0 + 标签 stage-06-final，零改动）
S7-01 L8 无手静置数据与重训(P0) ✅ 通过（v4 model_340099，18 组未见集，人类实车签收）
S7-02 FPV 独立链路/带宽/延迟    ✅ 通过（中位 15.87fps、延迟 ≤145.1ms、三链隔离；均值 14.67fps 待 S7-03 复核）
S7-03 FPV/YOLO/视觉串口共存+EMI ✅ 通过（★ FPV 10s 均值 15.55fps，串口 31.2fps，降级验证）
S7-04 HMI 融合模式二 0x30/0x31  ✅ 通过（双线程 + 视频丢失 >1s 监督 0x30=0）
S7-05 全车联合回归与阶段 7 验收 ✅ 通过（12-30，Codex §九 11/11 全过）
★ 阶段 7 主线 ✅ 实现正式收口（STM32 全程零改动）
S7-06 附单：键盘手动控制云台看路 ✅ 通过（12-30，HC-12 0x32，4/4 全过，hex 103,932B）
★ 阶段 7（主线 + 附单）✅ 全部收口；待人类 stage-07-final 备份 → Codex 阶段末总览与阶段 8 规划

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
[2026-12-30 21:32] ★ S7-06 ✅ 通过（4/4），阶段 7 主线 + 附单全部收口：
                   HC-12 0x32(5B, 0.1°/LSB) 绝不走 WiFi；急停/400ms/锁存/模式二/LOST
                   一律拒收且不清 commEmergencyStopFlag；软限幅 ±60°/±45°；
                   I/J/K/L 与方向键 + C 回中 + F3 切换 + HUD 控制源；15 手动 .c、.ioc 零改；
                   hex 103,932B / axf 1,109,012B @21:13:39；人类 21:25「ok全部好使！」。
                   ★ 无派单、无锁；待人类 stage-07-final 冻结备份后移交 Codex 阶段 8
                   （树莓派导航）规划，速览卡 BRIEF_FOR_CODEX_STAGE_08.md。
                   ★ 备注：PROJECT_OVERVIEW.md 仍停留「阶段 7 已规划待批准」，须 Codex 更新；
                   0x32 字段 _01deg 实际 0.1°/LSB（两端一致，仅命名歧义）。

[2026-12-30 18:22] ★ S7-05 ✅ 通过，阶段 7 主线正式收口（Codex §九 11/11 全过）：
                   人类 18:14「整车都通过了，可以阶段收官了」；阶段 7 全程 STM32 源码/.ioc/hex
                   零改（101,240B @16:05:35），仅 TOOL\hmi_fpv 四文件更新；
                   v4 视觉、FPV 15.55fps、三链隔离、0x30/0x31、方案 A/9/9、0.25·0.65 与
                   0.20·0.50 回退全保留。★ 人类同步申请阶段 7 附单 S7-06（键盘手动云台看路），
                   已按严格边界拆单（HC-12 0x32 绝不走 WiFi，软限幅 ±60°/±45°，15 手动 .c）。
                   Codex 阶段末总览与阶段 8（树莓派导航）在 S7-06 之后。

[2026-12-30 17:58] ★ S7-03 ✅ 通过 → 放行 S7-04（HMI 融合模式二 0x30/0x31）：
                   ★ S7-02 必复核项闭环：FPV 10s 均值 15.55fps（157 帧/10s）、延迟 ≤150.1ms、
                   带宽 3.44Mbps、uart_fps=31.2、重连 144.9ms、无客户端 enc_delta=0；
                   四级降级阈值 25/22/18 代码实证 + 真机触发 level=1；
                   W2/W3/W5 人类综合签收（强 EMI WiFi 开关/400ms/布线供电正常）；
                   STM32/控制链零改。★ 文件头注释残留旧 28/25/20（非阻塞，代码已对齐）。
                   ★ 视频丢失 >1s 由 HMI 发 0x30=0 属上位机监督，不得替代 STM32 安全链。

[2026-12-30 17:52] ★ S7-02 ✅ 通过 → 放行 S7-03（FPV/YOLO/视觉串口共存与强 EMI）：
                   真 WiFi 640×360 MJPEG 中位 15.87fps / 带宽 3.66Mbps / 延迟 ≤145.1ms /
                   重连 150.3ms / 无客户端 enc_delta=0 / 拉流 uart_fps=29.7；
                   三链隔离（只读 GET，无 POST，control_over_wifi=false）；STM32 零改。
                   ★ 10s 均值 14.67fps 略低于 15，已调 FPV_TARGET_FPS_L0=20.0，
                   列为 S7-03 必复核项（均值 ≥15fps），不另开补丁单。

[2026-12-30 17:15] ★ S7-01 ✅ 通过 → 放行 S7-02（FPV 独立链路、带宽与延迟验证）：
                   v4 model_340099（120 张无手静置三路分离，未见 test 18 组，
                   val_acc=0.909/loss=0.433）+ v4 脚本逐字沿用 12B 帧与三条排障；
                   人类实车签收「非常好使收单」；未跑 5 秒离线逐张对比（按一致口径接受、
                   不编造，脚本备查）；STM32/旧 v3·v2/FPV 零改。
                   ★ 车端视觉运行态升级为 v4；先 L8 后 FPV，本单仅云台静止下验证 FPV 观察链。

[2026-12-30 16:44] ★ S7-00 ✅ 通过 → 放行 S7-01（L8 无手静置数据与 YOLO 重训，P0）：
                   归档 36,715,514B CRC0 + 标签 stage-06-final(2c640107)，git diff 标签为空；
                   15 手动 .c、hex 101,240B @16:05:35、v3/v2 模型与 0.20/0.50 默认护栏回退均在册；
                   W4 前置就绪。★ 先 L8 后 FPV，本单不碰 WiFi/FPV 与 STM32。

[2026-12-30 16:38] ★ 人类明确批准启动阶段 7（16:35）→ 拆出 S7-00~S7-05 共 6 单
                   （DISPATCHES\STAGE_06\），当前唯一可执行 S7-00（基线冻结与备份），
                   人类持备份锁；★ 核心原则：先 L8 后 FPV，WiFi 只传图像不进实时控制链。

[2026-12-30 16:35] ★ Codex 阶段 7 正式规划已定稿（breath\AI_COLLAB\PLAN_STAGE_07.md 425 行 +
                   PROJECT_OVERVIEW.md 309 行），源码/.ioc/hex/实现派单零改动：
                   P0 L8 无手静置数据+YOLO 重训 → P1 FPV 共存验证与 HMI 0x30/0x31 融合 →
                   P2 CMD_STOP/400ms 卷尺量化；S7-00~S7-05 严格串行；
                   三链隔离（HC-12 控制 / USART3 YOLO 12B / WiFi 仅 MJPEG）。
                   ★ 阶段 7 未获人类批准前不派 S7-00、不改代码。

[2026-12-30 16:25] ★ S6-07 ✅ 通过，阶段 6 实现正式收口（Codex §七 11/11 全过）：
                   零代码改动，git diff 仅 S6-03~06 已签收的 follow.h/gimbal.c/approach.h；
                   15 手动 .c，最终 hex 101,240B / axf 1,101,956B @12-30 16:05:35；
                   现行 0.25/0.65 候选硬护栏（默认 0.20/0.50 一键回退）；
                   全车联合满载 + 9/9 安全复测人类 16:22 综合签收「都通过」，无激光/发射机构。
                   ★ 无派单、无文件锁；新建 BRIEF_FOR_CODEX_STAGE_07.md 移交 Codex
                   阶段末总览与阶段 7 规划（附 L8 无手静置漏检 + WiFi FPV 融合新需求）。

[2026-12-30 16:20] ★ S6-06 W3 ✅ 通过 → 放行 S6-07（全车联合回归与阶段 6 验收，收官单）：
                   默认 0.20/0.50 hex(101,211B @12:06:15, SHA256 f69d658f…)+zip(283,055B CRC0)
                   + Git 标签 s6-05-default-guardrail(811fd69c) 独立备份可一键回退；
                   approach.h 新增编译期宏 APPROACH_GUARDRAIL_CANDIDATE_EN=1（0.25/0.65，#else 0.20/0.50），
                   hex 101,240B / axf 1,101,956B @16:05:35，0 Error/0 Warning，15 手动 .c；
                   AREA_STOP 实测约 20+cm 稳停未碰目标；CMD_STOP/400ms 定性「滑的肯定不多」
                   （未加卷尺，按 S5-05/S6-01 一致口径接受、不编造；论证保守上界 6cm/17cm）；
                   9/9 审计 + 满载 12V/D36A/MaixCAM 无故障；人类 16:14 二次确认采用候选版进 S6-07。
                   ★ S6-07 纯实测零改动，按 Codex §七 11 条总表逐项验收，不得顺手调参。

[2026-12-30 16:05] ★ S6-06 W1 ✅ + W2 ✅ → 放行 W3（独立可回退 0.25/0.65 候选版）：
                   论证文档 breath\AI_COLLAB\S6_06_GUARDRAIL_SAFETY_CASE.md(9,609B)
                   覆盖 9 项安全论证，零编造声明「制动距离尚未贴尺实测，W3 须复核」；
                   5 条强制安全条件在册。★ W2 人类 15:59 针对 0.25/0.65 候选第一步
                   明确单独批准「直接提速就行」→ 满足 Codex W2 门槛。
                   W3 边界：先备份默认 0.20/0.50 hex(101,211B @12:06:15)+Git 标签可一键回退；
                   编译期宏开关建独立候选版(上限 ≤0.25/0.65、禁倒车、Slew 0.80/3.00 不变)；
                   ★ 贴尺实测停止距离(不得用解析估算替代)、9/9 故障路径全复测、
                   满载 12V/D36A/MaixCAM 稳定；任一不过一键回退默认版进 S6-07；
                   W3 全过且人类二次确认后 S6-07 才可采用候选版。
[2026-12-30 15:52] ★ S6-05 ✅ 通过 → 放行 S6-06【仅 W1 安全论证阶段】：
                   approach.h:40-41 两行 3.5°/5.5°→6.0°/9.0°（Wake>Dead、<Align18°，
                   回退 3.5/5.5）；hex 101,211B @12:06:15、0 Error/0 Warning；
                   空旷地面人类综合签收「ok都非常好使啊，但是感觉速度还是有点慢」，
                   安全项与 9/9 故障链零回归，硬护栏 0.20/0.50/禁倒车零改。
                   ★ 人类表达「希望做硬护栏放宽安全论证与候选评估」= 评估意愿，
                   ≠ S6-06 放宽硬护栏的人类单独批准！
                   W1 只做 9 项安全论证（制动距离 / 急停与 400ms 最大位移 / 打滑与满载电流 /
                   斜坡低摩擦 / 目标突丢 / 人工接管 / GIMBAL_LOST / 持续 NO_TGT / 视觉 TIMEOUT），
                   零代码改动；候选第一步最多论证 0.25/0.65、禁倒车不变（待论证上限非批准值）。
                   只有论证完成 + 人类单独批准后才允许 W3 建立独立候选版本；未批准则保持默认硬护栏。
[2026-12-30 12:05] ★ S6-04 ✅ 通过 → 放行 S6-05（模式二死区优化）：
                   W1 人类裁定 Yaw ±60° 不外扩（距模式二 75° 硬保护留 15° 裕度）；
                   W3 gimbal.c GIMBAL_FOLLOW_ARR_ACTIVE 11U→10U→9U（417→500 步/s，
                   严格 == ARR_CRUISE=9U 不丢步边界），gimbal.h ARR_FOLLOW=11U 保留回退；
                   ★ 人类明确指令收紧 follow.h FOLLOW_MAX_PITCH_DEG 60°→45°（更保守，
                   回退 60°），gimbal.h 全部 Pitch 安全常量零改；WorkBuddy 认可为人类授权。
                   新 hex 101,211B @11:58:27，0 Error/0 Warning；人类「非常丝滑」综合签收。
                   S6-05 仅改 approachYawDead/approachYawWake 一组（候选 6°/9°，Wake>Dead），
                   硬护栏 0.20/0.50/禁倒车与 9/9 故障退出禁改。
[2026-12-30 11:48] ★ S6-03 ✅ 通过 → 放行 S6-04（Yaw 限幅与跟随速度分步优化）：
                   W1 改前视频逐帧证据确凿（静止捏牌下 Y 1~7°/P 1~10° 极限环，40fps+60ms
                   滞后下领跑过激阻尼偏弱）；follow.h +9/-4 调 KP 0.16→0.10、KD 0.08→0.22，
                   死区 12/18、限幅 60°、ARR_FOLLOW=11、Pitch 死区 20 全未动；
                   新 hex 101,346B @11:40:51、0 Error/0 Warning；人类综合签收（改后极值
                   未抄录，按一致口径不编造）。
                   ★ L8 新登记：v3 model_340040 对「红牌无手单独静置桌面」易漏检
                   （训练样本几乎全手持，学到「手+红牌」伴随特征）→ 移交后续评估是否补拍
                   无手静置样本重训，不混入 S6-04~07。
                   S6-04 严格按 W1 余量验证 → 仅扩限幅 → 仅提 ARR_FOLLOW（≤9 已验证边界），
                   一次只改一个因素、每步独立编译实车可回退。
[2026-12-30 11:30] ★ S6-02 ✅ 通过 → 放行 S6-03（L7 中心 Yaw 慢摆治理）：
                   补拍逆光 50 张(40 训练/10 独立验证)，合并 ~240 张重训 Task 340040
                   (TOOL\yolo_model\v3\)；独立逆光验证集检出率 1/10→10/10(+90%)，
                   推理 22.5→22.9ms 持平；人类实车综合确认正常光照/NO_TGT/TIMEOUT 无回退
                   (未逐帧抄录 F/E/U，按一致口径接受、不编造)；旧 model_339564、旧脚本、
                   hex 101,346B @11:54:57 零改实证；台账 MODEL_LEDGER.md 在册。
                   ★ 车端运行态切换为 v3(model_340040 + maixcam_yolo_uart_v3.py)，
                   v2 完整保留一键回退；S6-03~07 均基于 v3 运行态。
                   S6-03 只允许 follow.h/.c 死区/阻尼/软着陆单变量小步，固定 Yaw 限幅与 ARR_FOLLOW。
[2026-12-30 10:52] ★ S6-01 ✅ 通过 → 放行 S6-02（L6 逆光数据与 YOLO 重训）：
                   零改动（git status 空、hex/YOLO 脚本未变）；TOOL\app.yaml 既有脱机自启
                   red_2027 v1.1.1；MaixPy 三条排障与 12B 帧在册；人类综合确认自启/模型加载/
                   串口恢复/无持续 TIMOUT，沿用阶段 5 脱机基线 F38~40 E0 U0；
                   ★ 未逐次抄录 10 行冷启动 F/E/U，按 S5-05/S5-06 一致口径接受，不编造。
                   S6-02 只允许 TOOL\ 下新数据集/新模型/台账，旧 model_339564.* 完整保留可回退，
                   12B 帧与 STM32 零改，正常光照 F38~40 E0 U0 不回退。
[2026-12-30 10:45] ★ S6-00 ✅ 通过 → 放行 S6-01：备份 D:\stm32\stm32f4\backups\
                   stage-05-final_2026-12-30.zip（39,064,102B/241 文件/CRC 0 损坏）、
                   附注标签 stage-05-final(8f11ff46)、git status 空、15 手动 .c、
                   hex 101,346B/axf 1,101,892B @11:54:57、L1/L2/硬护栏现状全核对通过。
                   ★ S6-01（MaixCAM 既有自启确认与回归）为唯一可执行单：不新增自启开发，
                   只做连续冷启动 10 次、串口恢复、模型加载、FPS、手动回退验证。
[2026-12-30 10:40] ★ 阶段 6 已获人类明确批准（10:33），依据 breath\AI_COLLAB\PLAN_STAGE_06.md
                   拆出 S6-00~S6-07 共 8 单（DISPATCHES\STAGE_05\，各含可复制提示词），
                   严格串行、任何门禁未过不得跳下一步。
                   当前唯一可执行 S6-00（人类备份 15 手动 .c 与 12-29 11:54:57 hex/axf，
                   确认 L1/L2 与硬护栏现状）；文件锁已登记人类持备份锁。
                   ★ 红线：L1/L2 不改、12B 帧/旧命令/15 手动 .c/方案 A 与 9/9 故障退出
                   不回退、上电默认 GIMBAL_ONLY、不做实体发射机构、激光不混入阶段 6；
                   S6-06 硬护栏默认不放宽，候选须安全论证 + 人类单独批准。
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
