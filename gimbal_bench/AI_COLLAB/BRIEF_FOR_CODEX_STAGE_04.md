# Codex 决策速览卡 — 阶段 4 云台/视觉融合规划（一页读完）

> 给 Codex 接 MiMo 的**必读文件**。阶段 4 末总览与正式融合规划看这张卡即可，细节按需跳读末尾指针。
> 更新：2026-12-24 15:02 ｜ 状态：**沙盒阶段 4 全闭环（G01~G05 + G03B ✅），F01 融合前清点 ✅ 完成（条件就绪 Conditional Go）**；**正式融合未启动**，主工程 `breathing` 全程零改动
> 维护：WorkBuddy ｜ 人类已确认硬件整改 H1~H6 均可整好

## 一句话

沙盒二维云台 + 视觉跟随已全部实车跑通（双轴闭环、TIM6/7 异步丝滑驱动、MaixCAM 30fps 色块跟随）。融合前清点确认**硬件引脚/外设/DMA/时钟 100% 零冲突**，但源码实查暴露 4 项阻塞（B1 回调重定义、B2 OLED 90ms、B3 SysTick-IMU 优先级、B4 硬件整改），其中 **B1/B2/B3 须你在正式融合规划中拍板**。请出阶段 4 总览与正式融合规划（正式文档归你维护）。

## 硬事实（已确认，不用再问）

```text
分工：反重力 = 带用户写代码出效果；WorkBuddy = 派单+规划+指挥+收口；
      Codex 接 MiMo = 阶段末总览与正式融合规划（正式文档归你）；
      人类 = 拍板/接线/CubeMX/编译下载/实车签收。★ 称呼统一「反重力」，不写 Argon。
实物：D36A 双路纯 STEP/DIR/EN 驱动（无 C12H，7B 串口帧方案作废）；
      Yaw = D36A 第 2 路，Pitch = 第 1 路；MS1/2/3 全 OFF = 1/16 = 3200 脉冲/圈。
沙盒成果（G01~G05 + G03B 全实车通过）：
  Yaw  = TIM8 PC6/PC7 硬件编码器(5V tolerant)，±90°/1600 步，精度 ≤0.5°
  Pitch= PB0/PB1 EXTI0/1 双边沿软件 4 倍频(★ VCC=3.3V，TTa 非 5V 容忍)，
         实测机械行程 228.7°(-114.8°~+113.9°)，软件钳位 ±100°
  脉冲 = TIM6(Yaw)/TIM7(Pitch) 异步中断 + 5 步梯形变速 + 同向在线流式续帧 +
         帧同步错峰刷 OLED + Gimbal_IsSafeForBlockingIO()
  视觉 = USART3 PC10/PC11 @115200 + DMA1_Stream1_CH4 Circular + IDLE(3)，
         12B 帧 AA55 0C 01 cx cy area XOR 0D，~30fps，>500ms TIMEOUT
  跟随 = follow.h/.c，MaixCAM 竖屏 90°(FOLLOW_MOUNT_VERTICAL=1)，KP=0.22
  安全 = 20 cnt 到位 / 100 cnt GIMBAL_LOST 锁死(真机验证有效) / EN 常高防 Pitch 下坠 /
         NO_TGT/TIMEOUT 锁停当前位
★ 不做的：不做实体发射机构；激光指示（1 GPIO）后续可选、先跳过。
硬件清点：12 新增 GPIO + TIM6/7/8 + EXTI0/1 + USART3 + DMA1_Stream1_CH4 +
          时钟树(HSI→PLL 168MHz/APB1=42MHz/TIM=84MHz) → 与主工程 100% 零冲突
CPU 负载：融合后总平均 ~9.2%~10.5%（余量近 90%）；风险在单次阻塞尖峰而非平均负载
```

## 你要拍板的 3 项架构决策（B1~B3）

| # | 问题 | 实证 | 推荐方案 |
|---|---|---|---|
| **B1** | 🔴 `HAL_UART_ErrorCallback` 重复定义（L6200E 链接必报） | `breathing\Core\Src\comm_uart.c:218` vs `gimbal_bench\Core\Src\vision.c:270` | 拆为按 `USART1`→`comm_uart`、`USART3`→`Vision_OnUartError` 统一分发 |
| **B2** | 🔴 主工程 OLED ~90ms 抽干脉冲续帧缓冲、拖垮 30fps 跟随 | 主工程 `I2C1=100kHz`（`i2c.c:42`）vs 沙盒 `400kHz`；90ms > 33.3ms 视觉帧、> 52~61ms 缓冲寿命 | `I2C1` 升 `400kHz`（全屏 ~23.6ms）+ `oled.c` 追加 `OLED_RefreshPage` 分页（~3ms）+ 保留 `Gimbal_IsSafeForBlockingIO()` 与帧同步调度；不推荐 I2C DMA 改造或纯降频门控 |
| **B3** | 🔴 中断优先级与 `SysTick` 内含 400μs~2ms IMU 同步轮询冲突 | 主工程 `SysTick=15`（`breathing.ioc:74`），`SysTick_Handler`→`chassis.c:438`→`imu.c:210` 每 10ms 轮询 I2C2；硬设 `SysTick=0` 会每 10ms 抖动 TIM6/7 脉冲 40% | **P1（推荐）**：`TIM6/7=1 > EXTI0/1=2 > SysTick=3 > USART3/DMA=4 > USART1=5`（所有外设 ISR <5μs、不死等 `HAL_GetTick`，对 1ms PID 抖动 <0.6%）；**P2**：坚持 `SysTick=0` 须先移出 `IMU_Update10ms` |

**附带一并定夺**：`StackSize` 从 `0x400` 扩至 `0x800`；主工程与沙盒两套 OLED 页面合并/切页 UI；是否同步引入 HC-12 云台模式命令。

## 你要交付的东西

1. **阶段 4 阶段末总览与正式融合规划**（正式文档归你维护，路径按主工程约定 `breathing\docs\` / `AI_COLLAB\PLAN_STAGE_04.md`）
2. 定夺 B1/B2/B3 + 附带 3 项，明确 CubeMX 变更单与分步验收门禁
3. 明确权责：人类拍板放开主工程铁律 + 硬件整改/CubeMX/实车签收；WorkBuddy 按批准后的规划拆融合派单收口；反重力按单带队落地
4. 更新 `PROJECT_OVERVIEW.md` 阶段状态与分工表（当前分工表仍是旧的 Argon4 表述，须改为「反重力」）

## 融合顺序（已建议，待你确认或修订）

```text
Step 0：人类完成 H1~H6 硬件整改 + 备份 breathing 基线 + Codex 拍板 B1/B2/B3
Step 1：底盘 + 云台双轴融合（不接视觉）→ 底盘 1ms PID/IMU/HC-12 零回归 + 云台定角 ≤0.5°
Step 2：接入视觉链路（云台静止）→ 强 EMI（底盘电机转）下 30fps 无死锁、HC-12 无回归
Step 3：接入双轴视觉跟随 + 全车满载联合回归
```

## 人类硬件整改（已承诺可整好）

H1 Pitch 编码器换加长线+扎带防拉脱（曾拉松触发 PS:LOST）；H2 `PB0/PB1` 严格 3.3V 物理标记防与 Yaw 5V 插混；H3 视觉串口短整线双绞远离 12V 电机线；H4 MaixCAM 独立 5V 供电共地+全行程线束余量；H5 查明 D36A `CUR1/2/3` 档位并实测整机满载 12V 压降/总电流；H6 全车星型共地（GND 间 <0.5Ω）。

## 细节指针（按需跳读，别全文通读）

```text
★ 融合前清点全文（核心输入，33KB）：
  D:\stm32\stm32f4\gimbal_bench\gimbal_bench\AI_COLLAB\FUSION_PRECHECK.md
沙盒状态同步板：  ...\gimbal_bench\AI_COLLAB\AI_SYNC.md
验收记录：        ...\AI_COLLAB\ACCEPTANCE\STAGE_01.md(G01~G03B)、STAGE_02.md(G04/G05)、STAGE_03.md(F01)
第一手实测数据：  ...\gimbal_bench\实测记录.md
派单与提示词：    ...\AI_COLLAB\DISPATCHES\STAGE_01|02|03\
权威引脚/视觉方案：D:\stm32\stm32f4\breath\AI_COLLAB\GIMBAL_PIN_PLAN_V2.md(§10)、
                  VISION_MAIXCAM_INTERFACE.md(§8/§9)
主工程现状：      D:\stm32\stm32f4\breath\AI_COLLAB\README.md、AI_SYNC.md
```

---

**红线**：正式融合未启动，主工程 `breathing` 至今零改动；你出规划并经人类拍板前，任何模型不得改主工程代码或 `.ioc`。
