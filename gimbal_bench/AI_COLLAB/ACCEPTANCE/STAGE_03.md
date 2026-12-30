# 阶段 3 验收记录 — 融合前清点与阶段 4 正式融合收口

> 对应派单：F01（融合前清点）、F02（Step 1 双轴）、F03（Step 2 视觉）、F04（Step 3 跟随）、F05 v2（软件侧轻量收口）
> 整理：WorkBuddy ｜ 实测/源码核对由反重力完成 ｜ 状态：**✅ 阶段 4 带已知限制正式收口（Closed with Known Limitations，12-28）**

---

## 1. 阶段目标

在动主工程 `breathing` 任何代码之前，逐项核对资源冲突、评估 OLED 90ms 风险、整理移植与硬件整改清单，产出《融合前核对清单》。

## 2. 派单对照表

| 单 | 任务 | 状态 | 备注 |
|---|---|---|---|
| F01 | 主工程融合前清点与冲突核对 | ✅ 通过 | 12-24 14:49 回传，唯一产出 `FUSION_PRECHECK.md` |
| F02 | 正式融合 Step 1：底盘 + 云台双轴 | ✅ 通过 | 12-25 回传，9 项门禁全过，人类实车签收 |
| F03 | 正式融合 Step 2：视觉链路 + 强 EMI 验证 | ✅ 通过 | 12-26 回传，8 项门禁全过，人类实车签收 |
| F04 | 正式融合 Step 3：双轴视觉跟随 + 满载回归 | 🟡 有条件通过 | 12-26 回传，主功能全通，3 项遗留待 F05 清零 |
| F05 v2 | 阶段 4 软件侧轻量收口 + 静态补测 | ✅ 交付收口 | 12-28 回传，零硬件动作；抬头软件侧未能压制，按一轮退出条件带已知限制收口 |

## 3. 核对结果摘要

```text
★ 资源总账（基于 breathing.ioc 与 gimbal_bench.ioc 实查）：
  12 个新增 GPIO（PA2/3/4、PC0/1/2、PC6/7、PB0/1、PC10/11）→ 全部空闲，零冲突
  新增外设 TIM6/7/8、EXTI0/1、USART3 → 主工程均未启用，零冲突
  DMA1_Stream1_CH4 → 主工程当前完全未启用；融合须保证 MX_DMA_Init 在 MX_USART3 之前
  时钟树 → 两工程 100% 一致（HSI→PLL 168MHz / APB1=42MHz / APB1 Timers=84MHz）
  ★ 主工程 28 个已占脚（TIM1 PWM / TIM2~5 编码器 / I2C2 IMU / USART1）严禁触动

★ 4 项阻塞项：
  B1 🔴 HAL_UART_ErrorCallback 重复定义（L6200E）
     breathing\Core\Src\comm_uart.c:218 vs gimbal_bench\Core\Src\vision.c:270
     → 拆为按 USART1/USART3 统一分发入口
  B2 🔴 主工程 OLED ~90ms（I2C1=100kHz）会抽干 TIM6/7 流式续帧缓冲、拖垮 30fps 视觉
     → 推荐组合：I2C1 升 400kHz（~23.6ms）+ oled.c 追加 OLED_RefreshPage 分页（~3ms）
       + 保留 Gimbal_IsSafeForBlockingIO() 与帧同步调度；不推荐 I2C DMA 或纯降频门控
  B3 🔴 中断优先级：主工程 SysTick=15 且每 10ms 同步轮询 IMU 400μs~2ms（最坏 2000μs），
     若硬设 SysTick=0 会抖动 TIM6/7 脉冲 40%
     → 推荐 P1：TIM6/7=1 > EXTI0/1=2 > SysTick=3 > USART3/DMA=4 > USART1=5
       （所有外设 ISR <5μs、不死等 HAL_GetTick，对 1ms PID 抖动 <0.6%）
     → P2：坚持 SysTick=0 须先将 IMU_Update10ms 移出 SysTick
  B4 🟠 硬件整改 H1~H6 与满载 12V 供电实测未完成

★ CPU 负载评估：TIM1/TIM2~5/TIM8 纯硬件 0%；TIM6/7 ~0.60%、EXTI0/1 ~0.09%、
  USART3 IDLE ~0.01%、USART1 ~0.48%、SysTick(含 10ms IMU) ~8.0% → 总平均 ~9.2%~10.5%
  风险不在平均负载而在 OLED 90ms 与 SysTick-IMU 两处单次阻塞尖峰。
★ 建议 StackSize 0x400 → 0x800；合并后手动 .c 共 14 个（原 11 + 新 3）。
```

## 4. 验收标准核对

- [x] 资源总账逐项核对完成，零硬件冲突
- [x] OLED 90ms 风险定量评估（90ms > 33.3ms 视觉帧、> 52~61ms 缓冲寿命）并给推荐方案
- [x] 待移植 5 项清单 + 10 条必留机制逐项确认
- [x] 硬件整改清单 H1~H6、4 步融合顺序与阻塞项 B1~B4 明确
- [x] `FUSION_PRECHECK.md` 已产出；零代码改动，主工程与沙盒源码零触碰

## 5. 移交与下一步

```text
人类（用户）：
  - 拍板是否放开主工程 breathing 零改动铁律、何时启动正式融合
  - 执行 H1~H6 硬件整改（★ Pitch 编码器换加长线+扎带；PB0/PB1 严格 3.3V；
    视觉串口短整线双绞远离 12V 电机线；MaixCAM 独立供电共地；满载 12V 压降实测；星型共地）
  - 备份 breathing 基线整包
Codex 接 MiMo：
  - ✅ 已完成（12-24 15:13）：`breath\AI_COLLAB\PLAN_STAGE_04.md` + `PROJECT_OVERVIEW.md`
    定夺 B1 统一分发 / B2 I2C1 400kHz + OLED_RefreshPage 分页 + 门控 / B3 采纳 P1 /
    StackSize 0x400→0x800 / OLED 双页切换 / HC-12 云台命令本轮不新增 /
    不做实体发射机构，激光后续独立小任务
WorkBuddy：按批准后的规划拆 F02/F03/F04 派单、收口
反重力：按单带队落地

★ 正式融合顺序：Step 0 前置冻结 → Step 1 底盘+云台双轴 → Step 2 视觉链路 → Step 3 跟随联合回归
```

## 6. F02 实测数据（用户确认）

```text
Step 0 门禁：H1~H6 全完成（含提前布好视觉线束与竖屏支架）；Git 标签
  stage-01/02/03/04-plan 在册 + 旧 breathing 整包压缩备份；人类批准 12-24 15:41；B1/B2/B3 已拍板。

CubeMX（人类点选）：新增 6 GPIO、TIM6/7(PSC=8399/ARR=49/Preload ENABLE)、
  TIM8(PC6/PC7 AF3 Encoder TI12 四倍频 DIV1 Filter=4)、EXTI0/1(PB0/PB1 双边沿 Pull-up, 3.3V)；
  I2C1 100→400kHz（I2C2 未动）；SysTick=3；StackSize 0x400→0x800。
  时钟树 168MHz/APB1=42MHz/TIM=84MHz 与 28 个底盘占脚零触动；USART3/DMA 未启用。

P1 优先级代码实证：TIM6/7=1(tim.c:558,573) > EXTI0/1=2(gpio.c:102,105) >
  SysTick=3(stm32f4xx_hal_conf.h:151) > USART1=5(usart.c:84) ✓

B2 落地：oled.h/.c 追加 OLED_RefreshPage(page)（1页128B ~3ms @400kHz），
  主循环禁全屏刷屏，每 3s 底盘页(原4行 M1~M4 RPM/% 不变)/云台页轮换，
  Gimbal_IsSafeForBlockingIO() 门控 + 35ms 兜底；gimbal.c 保留沙盒全部机制，
  ExtendInFlight 临界区升级 PRIMASK 保存/恢复；新增 Gimbal_SafeHoldCurrent()
  联动 commTimedOutFlag 上升沿（400ms 断链锁停云台、EN 保持高）。

改动范围（git status 实证）：新增 gimbal.h/.c；修改 CubeMX/Keil 生成文件 +
  oled.h/.c、main.c；禁改的 pid/control/encoder/chassis/imu/comm_*.c/usart.c 零触碰；
  motor.c 仅 F02 前已有的人类 2 行中文注释（git diff 核实）；12 个手动 .c 齐备；
  0 Error / 0 Warning。

实车验收：
  上电四轮与双轴不动、Pitch 不下坠（EN 常高）✓
  OLED 400kHz 无花屏无卡顿，双页切换正常、底盘页与融合前一致 ✓
  ★ 首测 +45°/+30° 因合车 PC6/PC7 接反，实证 GIMBAL_LOST 锁死有效
    （Yaw C:-68.7°/YE:+1263/YS:LOST 立即锁死，Pitch 仍正常）；对调后双轴并行丝滑到位 ✓
  越界 +150°/+200° → 钳位 Yaw +90°/Pitch +100°，未顶挡块 ✓
  ★ 机械朝向整改：初期镜头朝车尾且 Yaw 线束偏置(-180°~+90°)，人类机械旋转底座 180°
    对正车头；带全线束 Yaw 0→+90→0→-90→0 扫角，±90° 零干涉「非常完美」✓
  底盘零回归（TOOL/hmi + COM3 HC-12 实车）：WASD 1ms PID、里程计、IMU 航向、
    HC-12 链路及 >400ms 断链停车全正常，底盘运动云台不误动、不掉电复位 ✓
```

### F02 验收门禁核对（9 项）

- [x] Keil 0 Error / 0 Warning；12 个手动 .c 全部在册
- [x] 底盘零回归：1ms PID、IMU、里程计、HC-12、400ms 断链停车
- [x] 上电双轴不误动、Pitch 不下坠
- [x] Yaw ±45°、Pitch 中位 ±30° 到位（调正相序后双轴并行）
- [x] 双轴并行无卡顿（异步脉冲 + 流式续帧 + OLED 分页错峰）
- [x] 越界钳位、GIMBAL_LOST 锁死、安全停位有效（真机验证）
- [x] OLED 双页切换正常，无长阻塞刷屏
- [x] P1 中断优先级代码实证
- [x] 禁改文件零触碰，未提前塞入视觉/跟随/激光

## 7. 结论

```text
F01 ✅ 通过（条件就绪）；Codex 正式规划 ✅ 已定稿（12-24 15:13）
人类批准 ✅（12-24 15:41）+ H1~H6 完成 + 基线备份可恢复
F02 ✅ 通过并签收（12-25，9 项门禁全过，机械朝向与线束扫角现场闭环）
F03 ✅ 通过并签收（12-26，8 项门禁全过，强 EMI 下 ~30fps 稳定）
F04 🟡 有条件通过（Conditional Pass，12-26 17:35）：主功能链路全通，3 项遗留待 F05 清零
下一阶段：F05 遗留清零（强 EMI 错帧 + Pitch 偶发抬头 + 静态补测），清零后才正式收官并转阶段 5
```

## 8. F03 实测数据（用户确认）

```text
CubeMX（人类点选）：USART3 PC10(TX)/PC11(RX) AF7 @115200 8N1；
  DMA1_Stream1_CH4 请求 USART3_RX，Circular、Peripheral→Memory、Memory 自增、Byte/Byte、LOW、
  关 FIFO；main.c 实证 MX_DMA_Init()(L204) 严格排在 MX_USART3_UART_Init()(L216) 之前。
  NVIC USART3_IRQn=4,0 / DMA1_Stream1_IRQn=4,0；原有 1/2/3/5 与时钟树、28 底盘占脚零触动。

★ B1 统一错误回调（git diff 实证）：
  全工程 Core/Src/*.c 仅 1 处 HAL_UART_ErrorCallback（comm_uart.c:218），仅在该函数内加 6 行：
    USART1 → 原 s_rx_error_count++ / 清 ORE / 重挂 HAL_UART_Receive_IT（完全保留）
    USART3 → Vision_OnUartError(huart)（vision.c:273，ISR 内仅清 ORE/FE/NE/PE + 计错 +
             置 s_uart_need_rst=1，主循环安全 Abort 后重启 DMA）

四条硬件加固代码实证（vision.c Vision_StartRxDma()）：
  PC11 内部上拉(:26 GPIOC->PUPDR) / USART_CR3_ONEBIT(:29) / 清 CR3.EIE(:50) / 清 CR1.PEIE(:51)
帧解析：256B Circular DMA + NDTR 写指针，先拷贝连续 12B 再校验 0xAA55/0x0C/0x01/尾 0x0D/XOR，
  失步滑窗重同步；area==0→NO_TGT；>500ms→TIMEOUT(valid=0)；RxEventCallback 极简。

P1 全阶梯实证：TIM6/7=1(tim.c:558,573) > EXTI0/1=2(gpio.c:102,105) >
  SysTick=3(hal_conf.h:151) > USART3/DMA1_Stream1=4(usart.c:161/dma.c:47) > USART1=5(usart.c:115)

实车验收（人类确认全部通过）：
  静态：OLED 双页轮换清晰，红块移动 CX/CY 实时跟随、F≈30；遮挡 NO_TGT；
        停发/断联 >500ms TIMOUT，恢复后自动恢复 OK
  ★ 强 EMI（底盘四轮转动 + D36A 12V 保持 + MaixCAM 30fps + HC-12 在线）：
        底盘电机转动/启停期间 USART3 维持 ~30fps，无死锁、无高频 TIMOUT
        （人类整体签收「都通过了」，瞬间 F/E/U 数值未逐项抄录，F04 顺手补录）
  回归：HC-12 遥控、1ms PID、里程计、IMU 航向、>400ms 断链自动停车
        （C:TO + Gimbal_SafeHoldCurrent() 联动）全零回归；云台 0° 静止不误动、
        Pitch 不下坠、整机无掉电复位
  13 个手动 .c 齐备；hex 时间戳 2026/12/26 15:25:28；0 Error / 0 Warning
```

### F03 验收门禁核对（8 项）

- [x] Keil 0 Error / 0 Warning；13 个手动 .c 在册（12 + vision.c）
- [x] OLED 显示 CX/CY/FPS≈30；NO_TGT 与 >500ms TIMEOUT 有效
- [x] 强 EMI 下 USART3 保持约 30fps，无死锁、无高频 TIMEOUT
- [x] 四条视觉加固代码实证
- [x] B1 唯一回调定义 + USART1/USART3 分支实证
- [x] HC-12 遥控与 >400ms 断链停车无回归；底盘 1ms PID/IMU/里程计零回归
- [x] 云台固定目标角静止不动、Pitch 不下坠；P1 优先级 1/2/3/4/5 实证
- [x] 禁改文件零触碰；未提前塞入跟随/激光

## 9. F04 实测数据（用户确认）

```text
★ 方案 A 精准豁免（git diff 实证 +10 行）：
  comm_session.h +1（extern volatile uint8_t commEmergencyStopFlag;）
  comm_session.c +9（定义、CMD_STOP(is_dup 之前)置 1、CMD_VEL/CMD_MODE/非 COMM_ACTION_STOP
  的 CMD_ACTION 清 0、Comm_Session_Init 清 0）；零改底盘算法/HC-12 协议/26B 遥测；
  比批复更严谨：volatile + CMD_ACTION_STOP 不清零 + Init 清零。

急停/超时双联动：main.c 每轮 safety_hold = (commTimedOutFlag || commEmergencyStopFlag) →
  Follow_SetSafetyHold()；上升沿立即 Gimbal_SafeHoldCurrent()（停 TIM6/7、EN 常高、不解锁 LOST）；
  锁停期间 Follow_Update() 直接返回 FOLLOW_STATE_SAFE_HOLD（OLED 显示 ESTOP / COMMTO），
  绝不绕过强行续跟；恢复后重置滤波器并丢弃锁停期间旧帧，按限速平滑续跟不猛甩。
  帧同步错峰分页 OLED：主循环零全屏刷屏，仅 got_frame 或 Gimbal_IsSafeForBlockingIO 放行时
  单页 OLED_RefreshPage(~3ms)。

follow.h/.c 实车迭代升级：PD 软着陆（KP=0.16 / KD=0.08）、
  3.3°(~29 步 ≈72ms)抗丢帧流式缓冲、±12/±18px 滞回死区、抗单帧跳变 75px；
  竖屏 90° 映射与 ±60°/NO_TGT/TIMEOUT/LOST 保护保留。
  ★ PITCH_ARRIVE_ERR_CNT 保持 20 cnt(1.8°) 未动（WorkBuddy 裁决：待 L2 清零后再评估）。
  新建 TOOL/maixcam_blob_uart_v5_f04.py (v5.2-F04)：12B 帧不变，
  实测红块 LAB(40,60,45)/手指 LAB(45,20,12) → 阈值 [[18,85,42,127,22,85]]、AREA=650/PIXELS=450。

实车验收：
  底盘/满载零回归：车辆行进、WASD 边走边识别、1ms PID、HC-12、IMU、里程计全正常；
  空格急停(CMD_STOP)与 400ms 断链同时锁停底盘与云台；12V 满载不复位、MaixCAM 不掉电、
    D36A 不过热（人类确认「确定」）
  强 EMI F/E/U 抄录：初测 PC10↔IO12 插着 F:0/E:551/U:0；拔掉改单向 IO13→PC11+GND 后
    只动云台 F:30/E:999(上限)/U:0；地上跑车 F:26/E:102/U:0；静态调试 E:254/U:0
  14 个手动 .c 齐备（13 + follow.c）；hex 2026/12/26 17:23:58；编译通过并烧录
```

### F04 门禁核对与有条件收口理由

- [x] 1 Keil 0 Error/0 Warning；14 个手动 .c 在册
- [x] 5 底盘移动/转向跟随不干扰 1ms PID 与 HC-12
- [x] 6 CMD_STOP 急停与 400ms 超时同时作用于底盘与云台（方案 A 实证）
- [x] 7 12V 满载不复位、MaixCAM 不掉电、D36A 不过热
- [x] 8 静态/运动中/满载三类场景实车跑通（边走边识别）
- [ ] 2 30fps 稳定但强 EMI 错帧 E 偏高（L1：999/102）→ 待 F05
- [ ] 3 静态 NO_TGT/TIMOUT 单项复测与四方向收敛读数未补录（L3）→ 待 F05
- [ ] 4 Pitch 偶发抬头抽搐未清零（L2）→ 待 F05
- [x] 禁改文件零触碰、安全常量未改、未写激光/发射机构

**裁决：Conditional Pass（有条件收口）** —— 不进阶段 5，先派 F05 清零 L1/L2/L3。

## 10. F05 v2 实测数据与阶段 4 最终收口（2026-12-28）

```text
★ 交付态（WorkBuddy 源码与产物实证）：
  零硬件动作；改动仅 4 文件：
    TOOL/maixcam_blob_uart_v5_f04.py → v5.3-F05（TOP_MARGIN_PX=28、MIN_FILL_RATIO=0.48；
      12B 帧协议零改动，PY_SYNTAX_RC=0）
    follow.h/.c → 新增 Pitch 连续 12 帧(~400ms)单调抬头但 dy 降幅 <4px 的轻量抑制，
      pitch_inhibited 只读状态；主参数 FOLLOW_MAX_PITCH_DEG=60 / KP=0.16 /
      MAX_STEP_DEG=3.3 零改，绝不绕过 GIMBAL_LOST 与 Gimbal_SafeHoldCurrent()
    main.c → 顶行 F05、抬头抑制时显示 "F05 P_INH"
  禁改实证：.ioc、TIM1~5、I2C2、P1 优先级 1/2/3/4/5、pid/control/encoder/motor/chassis/
    imu/comm_*.c、gimbal.c/.h（PITCH_ARRIVE_ERR_CNT=20）、oled.c/.h、vision.c/.h 四条加固、
    沙盒 gimbal_bench 全部零触碰；未写阶段 5 / 激光 / HC-12 云台命令
  14 个手动 .c 齐备；breathing.axf 1,077,808B / breathing.hex 95,247B @12-28 15:21:45，
    严格晚于全部源码（follow.c/main.c 12-26 19:26、脚本 12-28 15:18）

★ Pitch 抬头软件侧结论：软件侧未能压制（代码已编入固件，实车未完成压制验证）。
  原因：实车视觉链路一直 TIMOUT，且人类反馈纯 LAB 色块在环境光照变化下识别极不稳定，
  裁定不再在色块方案上排查，阶段 5 换装 MaixCAM Pro NPU YOLO 目标检测。

★ 静态补测：静态四方向收敛残差/时间、NO_TGT/TIMOUT 专项复测及 GIMBAL_LOST 核对顺延至阶段 5
  视觉切换后一次性验收；本单无新增读数。开机 F05 TIMOUT 期间双轴保持安全锁停、无误动。
★ 底盘与满载：本轮未另复测，沿用 F02/F03/F04 已实车签收基线（本单零改底盘/通信/驱动/中断）。
```

### 已知限制清单 L1~L4（移交阶段 5）

```text
L1（已接受，硬件到此为止）：强 EMI 下串口错帧 E 偏高（F04 只动云台 E:999 / 地上跑 E:102，
   F=26~30、U=0、无死锁），接受现状，不再做分槽 / 外部上拉等硬件整改；将来另立独立任务。
L2（已接受，不改安全常量）：PITCH_ARRIVE_ERR_CNT = 20 cnt (1.8°) 保持不变，单次大角度阶跃
   存在 0.8°~1.2° 死区余量。
L3（转阶段 5 替换解决）：纯 LAB 红色块对光照/色温高度敏感；Pitch 偶发抬头在色块方案下
   未确凿归因、软件侧未能压制 → 阶段 5 换装 MaixCAM Pro NPU YOLO 目标检测后统一复测。
L4（转阶段 5 补齐）：静态四方向收敛残差/时间、NO_TGT / TIMOUT 专项实测抄录顺延至阶段 5
   视觉切换后一次性验收。
```

### 阶段 4 最终结论

```text
阶段 4 融合正式收口：✅ Closed with Known Limitations（带已知限制正式收口，12-28）
不再开任何排查单；L1~L4 与阶段 5 三项需求移交 Codex 做阶段末总览与规划：
  ① 视觉前端升级 MaixCAM Pro NPU YOLO（保持 12B 串口协议不变，STM32 通信层零改）
  ② OLED 显示精简（常显串口/视觉/云台关键状态，底盘速度等遥测改电脑上位机）
  ③ 模式二「视觉自主趋近」（基于 Yaw 偏角 + 目标面积控制底盘自动转向靠近）
```

---

**细节指针**：派单全文 → `..\DISPATCHES\STAGE_03\F01~F05_*.md`；清点全文 → `..\FUSION_PRECHECK.md`；阶段 5 移交速览 → `..\BRIEF_FOR_CODEX_STAGE_05.md`。
