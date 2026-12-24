# 阶段 2 验收记录 — 视觉链路与跟随就绪

> 对应派单：G04（视觉链路 + 色块上屏）、G05（双轴视觉色块跟随闭环）
> 整理：WorkBuddy ｜ 实测数据由用户确认 ｜ 状态：**✅ G04 通过（12-23）、G05 通过（12-24）**

---

## 1. 阶段目标

1. G04：打通 MaixCAM Pro → STM32 色块坐标链路，OLED 上屏显示坐标/面积/帧率/状态，不动云台。
2. G05：双轴视觉色块跟随闭环，目标追踪并使视觉失效时安全锁停。

## 2. 派单对照表

| 单 | 任务 | 状态 | 备注 |
|---|---|---|---|
| G04 | 视觉 MaixCAM 链路 + 色块坐标上屏 | ✅ 通过 | 12-23 21:38 回传 |
| G05 | 双轴视觉色块跟随闭环 | ✅ 通过 | 12-24 09:43 回传，核心验收达标 |

## 3. 实测数据（用户确认）

```text
CubeMX 增量配置（用户亲手点，融合零冲突）：
  PC10=USART3_TX / PC11=USART3_RX（避开主工程 I2C2 占用的 PB10/PB11）
  USART3 Asynchronous @115200 8N1；USART3_RX → DMA1_Stream1_CH4 Circular、Peripheral→Memory、Byte
  NVIC：USART3_IRQn 与 DMA1_Stream1_IRQn 抢占优先级 3（低于 EXTI0/1 的 2、SysTick 的 0）
  接线：MaixCAM IO13→PC11、IO12←PC10、GND 共地、独立供电、3.3V TTL 直连

MaixPy 脚本：maixcam_blob_uart.py
  320×240，/dev/ttyS0 @115200，约 30fps（~33ms），12B 帧与 G04 定死协议严格一致
  无目标发 cx=0,cy=0,area=0（area==0 区分 NO_TGT 与 >500ms TIMEOUT）
  红色色块阈值 [[22,65,32,65,2,35]] + 面积/填充度/长宽比/连续性/抗跳变/自适应平滑

STM32 侧：vision.h / vision.c（已 Add Keil）
  256B Circular DMA 缓冲 + 硬件 NDTR 读指针；匹配 0xAA55 后先逐字节拷贝出 12B 再校验
  五重校验：长度=12、类型=0x01、帧尾=0x0D、XOR([0..9])，不符丢弃并滑窗重同步
  ISR 极简：HAL_UARTEx_RxEventCallback / HAL_UART_ErrorCallback 仅置标志/计错即退出
  超时：>500ms 无合法帧 → VISION_STATE_TIMEOUT / valid=0

★ 现场排障与硬件级加固（融合主工程须保留）：
  初测 HSI 168MHz 对 115200 容差 + PC11 无上拉 → NE/FE 错帧、帧头前 0x00 毛刺、
  HAL 强杀 DMA 致周期性卡 2~3s TIMEOUT（诊断 U:210 / X:0 / S:6）。
  Vision_StartRxDma() 补齐三条后根治：
    ① PC11 内部上拉（GPIOC->PUPDR 防毛刺跌落假起始位）
    ② USART_CR3_ONEBIT 单点采样（放宽波特率容差、消 NE 误报）
    ③ 清 USART_CR3_EIE（禁错误中断强杀 DMA，主循环清 ORE + 五重校验兜底）

实车验收：
  稳态帧率约 30fps（周期性 TIMEOUT 与大量硬件错帧彻底消除）
  色块移动 → OLED CX/CY/A 实时跟随正常
  遮挡/无目标 → NO_TGT；停发脚本 >500ms → TIMEOUT；恢复发帧 → 自动恢复 OK
  双轴回归：全程 Yaw=0° / Pitch=中位不动、Pitch 不下坠、OLED 底部 YS:OK PS:OK
```

## 4. 验收标准核对

- [x] Keil 0 Error / 0 Warning，下载运行稳定
- [x] MaixPy 按定死 12B 帧发送，STM32 五重校验全检
- [x] 色块移动 → cx/cy/area 实时跟随，帧率 ~30fps
- [x] 停发 >500ms → TIMEOUT / valid=0；错帧丢弃不污染数据
- [x] 双轴闭环无回归：上电不动、Pitch 不下坠、双轴状态 OK
- [x] 禁改文件零触碰；gimbal.c/.h、TIM8/EXTI0/1、Pitch 3.3V、16 位强转均未动
- [x] 未写跟随闭环与开火逻辑

## 5. G05 实测数据（用户确认）

```text
★ W1 装机与方向标定（关键发现：竖屏 90° 安装）：
  MaixCAM Pro 竖屏固定于 Pitch 支架，通 12V 后 Pitch 托持稳固不下坠，串口 ~30fps
  物体右移 → cy 增（dx = cy - 120，右为正；Yaw 需顺时针减角 → FOLLOW_YAW_SIGN = -1.0f）
  物体上移 → cx 增（dy = cx - 160，上为正；Pitch 抬头增角 → FOLLOW_PITCH_SIGN = +1.0f）
  → follow.h 设 FOLLOW_MOUNT_VERTICAL = 1 适配，不改 MaixPy 帧格式、不拆装支架

跟随参数：
  FOLLOW_DEADZONE_PX = 10；FOLLOW_KP_YAW / PITCH = 0.22f deg/px
    （11px×0.22=2.42° > 驱动层 1.80° 死区可可靠启动，减轻中心超调）
  FOLLOW_MAX_STEP_DEG = 2.5f（22 步 <= 驱动层 25 步单批上限，单拍发完防阻塞）
  FOLLOW_MAX_YAW_DEG / PITCH_DEG = 60.0f（比驱动层 ±90°/±100° 更保守，双重钳位兜底）
  增量式 curr_deg + delta（无积分过冲）；仅新视觉帧（frame_cnt 变化）时更新；
  GIMBAL_LOST 严禁调 SetTargetDeg 补发；NO_TGT/TIMEOUT 瞬间锁停当前角不回中位

★ 实车排障与底层发现（融合主工程必留）：
  现象：初测电机一转即频繁卡死 TIMEOUT
  根因①（stm32f4xx_hal_uart.c 源码实锤）：HAL_UARTEx_ReceiveToIdle_DMA 默认使能 CR1.PEIE；
       此前只清 CR3.EIE 未清 CR1.PEIE，电机 EMI 触发 FE/NE 时 HAL_UART_IRQHandler
       进错误分支且 ErrorCode==0 直接提前 return，未执行 __HAL_UART_CLEAR_IDLEFLAG
       → 100% USART3 中断死锁。成对清零 CR3.EIE + CR1.PEIE 后彻底消除。
  根因②（硬件接线）：串口线过长/多段杜邦线串接靠近 12V 电机线 → 干扰与虚接；
       用短整线 + 双绞远离电机线后 TIMEOUT 大幅改善。
  → vision.c 现为四条加固：PC11 上拉 + ONEBIT + 清 CR3.EIE + 清 CR1.PEIE

W4 实车验收：
  四方向收敛与目标追踪：竖屏适配后双轴追踪目标（用户确认达标）
  NO_TGT/TIMEOUT：停下发保持当前位，恢复后自动续跟；Pitch 不顶挡块、不下坠、无猛甩
  双轴与视觉回归：TIM8 16 位强转、Pitch EXTI 双边沿 4 倍频(3.3V)、USART3 DMA+IDLE(30fps) 正常
  端到端总延迟：未用仪器/秒表记录精确 ms（待 G03B 中断平滑后实测）
```

### G05 验收标准核对

- [x] Keil 0 Error，下载运行稳定；禁改文件零触碰
- [x] W1 竖屏方向标定明确，已写入 follow.h 与实测记录
- [x] 双轴目标追踪跑通，NO_TGT/TIMEOUT 锁停当前位、恢复自动续跟
- [x] 跟随限幅 ±60°、2.5°/帧限速、10px 死区、LOST 保护生效，Pitch 不顶挡块
- [x] 双轴与视觉链路无回归，未写开火逻辑

## 6. 遗留与移交

```text
遗留问题：
- ★ 丝滑度瓶颈：主循环 HAL_Delay(2) 阻塞发脉冲（实际每步 ~6ms），双轴轮流发批 + OLED 刷屏，
  用户实车反馈跟随丝滑度仍有很大提升空间 → 用户明确要求优先派发 G03B
- 视觉链路端到端总延迟待 G03B 后实测（理论 35~40ms）
- 用户决策：不做实体发射机构；激光指示（1 GPIO）后续可选、先跳过
- 主工程融合后若切 HSE 晶振串口更准，但四条视觉加固仍建议保留

是否具备开 G03B 的前置条件：是（双轴闭环 + 视觉跟随已稳）
```

## 7. 结论

```text
阶段 2 G04 ✅ / G05 ✅ 验收通过
用户确认：反重力整理回传，用户实车烧录验证（12-23 21:38 / 12-24 09:43）
下一阶段：G03B TIM6/TIM7 定时中断发脉冲 + 变速平滑（已派发，用户要求优先）
```

---

**细节指针**：派单全文 → `..\DISPATCHES\STAGE_02\G04_VISION_LINK.md`、`G05_VISION_FOLLOW.md`、
`..\DISPATCHES\STAGE_01\G03B_TIM_PULSE.md`；原始数据 → Keil 工程根 `实测记录.md` §7/§8。
