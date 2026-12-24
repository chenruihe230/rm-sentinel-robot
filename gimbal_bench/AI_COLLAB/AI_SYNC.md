# AI_SYNC — 云台沙盒状态同步板

> 所有 AI 共用的第一入口。WorkBuddy 维护 §2/§4/§6/§7；其他模型只读并回传。
> 最后更新：2026-12-24 14:55 ｜ 维护：WorkBuddy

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
**沙盒阶段 4 核心功能 G01~G05 + G03B 全部实车验收通过**；**F01 ✅ 融合前清点完成**：
硬件引脚/外设/DMA/时钟 100% 零冲突，结论「条件就绪 Conditional Go」，卡在 4 项阻塞项 B1~B4。
当前等待：人类硬件整改 H1~H6 + Codex 接 MiMo 拍板 B1/B2/B3 并出正式融合规划；**未启动正式融合**。
用户已决定不做实体发射机构，激光指示（1 GPIO）后续可选、先跳过。
主工程 breathing 全程零改动。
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
| 当前状态 | **F01 ✅ 完成，等待人类整改 + Codex 拍板；未启动正式融合** | WorkBuddy |
| 主工程 | breathing 零改动 | 约束 |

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
| — | — | 当前无锁 |

> 当前无锁。F01 已完成，正式融合未启动。

## 5. 待办清单

```text
G01~G05 + G03B                    ✅ 全部完成（沙盒阶段 4 核心功能闭环）
F01 主工程融合前清点与冲突核对    ✅ 完成（12-24 14:49，产出 FUSION_PRECHECK.md）
────────────────────────────────────────────────────────
★ 正式融合前置（阻塞，未开干）：
  B1 拆 HAL_UART_ErrorCallback 重定义        ← Codex 规划定夺
  B2 OLED 90ms 方案（推荐 400kHz + 分页刷新）← Codex/人类拍板
  B3 中断优先级 P1/P2（SysTick-IMU 冲突）    ← Codex/人类拍板
  B4 硬件整改 H1~H6 + 满载 12V 供电实测      ← 人类执行
  StackSize 0x400 → 0x800、备份 breathing 基线
→ Step 1 底盘+云台双轴 → Step 2 视觉链路 → Step 3 跟随联合回归
~~G06 开火互锁~~                  ⛔ 取消（用户 12-24 决定不做实体发射机构）
可选后续：激光指示（单独 1 GPIO，先跳过）
```

## 6. 广播（WorkBuddy → 所有 AI）

```text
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
```

---

**细节指针**：派单全文 → `DISPATCHES\STAGE_01\`；实测数据 → Keil 工程根 `实测记录.md`；方案 → 主工程 AI_COLLAB 有效文档。
