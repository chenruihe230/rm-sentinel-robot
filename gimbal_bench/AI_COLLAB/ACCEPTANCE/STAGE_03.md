# 阶段 3 验收记录 — 融合前清点完成

> 对应派单：F01（主工程融合前清点与冲突核对，只读/文档单）
> 整理：WorkBuddy ｜ 实测/源码核对由反重力完成 ｜ 状态：**✅ F01 通过（2026-12-24 14:49）**
> 结论：**条件就绪 Conditional Go —— 硬件零冲突，但 4 项阻塞待决，正式融合未启动**

---

## 1. 阶段目标

在动主工程 `breathing` 任何代码之前，逐项核对资源冲突、评估 OLED 90ms 风险、整理移植与硬件整改清单，产出《融合前核对清单》。

## 2. 派单对照表

| 单 | 任务 | 状态 | 备注 |
|---|---|---|---|
| F01 | 主工程融合前清点与冲突核对 | ✅ 通过 | 12-24 14:49 回传，唯一产出 `FUSION_PRECHECK.md` |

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
  - 出阶段 4 阶段末总览与正式融合规划，定夺 B1/B2/B3、OLED 共享 UI、StackSize=0x800
WorkBuddy：按批准后的规划拆融合派单、收口
反重力：按单带队落地

★ 正式融合顺序：Step 0 前置冻结 → Step 1 底盘+云台双轴 → Step 2 视觉链路 → Step 3 跟随联合回归
```

## 6. 结论

```text
F01 验收通过：是（条件就绪 Conditional Go）
正式融合：未启动（待人类批准 + 硬件整改 + Codex 拍板 B1/B2/B3）
产出：AI_COLLAB\FUSION_PRECHECK.md
```

---

**细节指针**：派单全文 → `..\DISPATCHES\STAGE_03\F01_FUSION_AUDIT.md`；清点全文 → `..\FUSION_PRECHECK.md`。
