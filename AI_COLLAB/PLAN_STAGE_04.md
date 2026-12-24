# 阶段 4 阶段末总览与正式融合规划

> 编制：Codex 接 MiMo
> 日期：2026-12-24
> 状态：沙盒阶段 4 全闭环，F01 融合前清点完成，Conditional Go
> 红线：正式融合未启动；人类明确批准前，主工程 `breathing` 代码和 `.ioc` 保持零改动。

## 一、阶段 4 总览

### 1.1 沙盒已完成能力

独立工程：

`D:\stm32\stm32f4\gimbal_bench\gimbal_bench`

硬件：第二块 STM32F407VET6、D36A 双路步进驱动、编码器、MaixCAM。

已实车验收：

```text
Yaw：TIM8 PC6/PC7 硬件编码器，±90°，1600 步，精度 ≤0.5°
Pitch：PB0/PB1 EXTI0/1 双边沿软件四倍频，机械行程约 228.7°，软件钳位 ±100°
脉冲：TIM6/TIM7 异步中断、梯形变速、在线流式续帧、帧同步 OLED
视觉：USART3 PC10/PC11、115200、DMA1_Stream1_CH4 Circular、IDLE、约 30fps
跟随：MaixCAM 竖屏 90°，KP=0.22
安全：20 cnt 到位、100 cnt GIMBAL_LOST、EN 常高、NO_TGT/TIMEOUT 锁停
```

阶段 G01～G05 + G03B 全部通过；F01 清点结论为「条件就绪 Conditional Go」。

### 1.2 资源结论

```text
新增 12 个 GPIO、TIM6/7/8、EXTI0/1、USART3、DMA1_Stream1_CH4
时钟树 168 MHz / APB1 42 MHz / TIM 84 MHz
与主工程现有资源 100% 零冲突
融合后平均 CPU 负载约 9.2%～10.5%
主要风险是单次阻塞尖峰，而不是平均 CPU 占用
```

### 1.3 正式融合状态

```text
主工程 breathing：零改动
沙盒 gimbal_bench：全部验收完成
融合前清点：完成
正式融合：待人类批准
```

## 二、架构决策

### B1：UART 错误回调

**采纳：按 USART 实例统一分发。**

融合工程只允许存在一个：

```c
HAL_UART_ErrorCallback(UART_HandleTypeDef *huart)
```

内部按实例分发：

```text
USART1 → CommUart_OnError()
USART3 → Vision_OnUartError()
```

约束：

```text
comm_uart.c 和 vision.c 不再各自定义 HAL_UART_ErrorCallback
USART1 错误只处理 HC-12 通信状态
USART3 错误只处理视觉 DMA/IDLE/串口状态
错误回调不得阻塞等待
```

验收：

```text
链接无 L6200E 重复定义错误
分别注入 USART1/USART3 错误时不会互相影响
错误清除后通信可恢复
```

### B2：OLED 刷新策略

**采纳组合方案：I2C1 400 kHz + 分页刷新 + 云台阻塞门控。**

```text
1. 主工程 I2C1 从 100 kHz 提升到 400 kHz
2. oled.c 新增 OLED_RefreshPage(page)，一次只刷一页 128B
3. 保留 OLED_Refresh() 兼容接口
4. 保留 Gimbal_IsSafeForBlockingIO()
5. 视觉帧空窗内每次最多刷一页
6. 不允许主循环再次执行 90ms 全屏阻塞刷新
```

共享 UI 采用切页，不强行把两套信息挤在一屏：

```text
OLED_PAGE_CHASSIS：四轮 RPM、PWM、x/y/yaw、通信状态
OLED_PAGE_GIMBAL：Yaw/Pitch、视觉 CX/CY、FPS、NO_TGT/TIMEOUT
```

第一版可定时自动切页，人工切页命令留后续任务。

回退策略：

```text
若 OLED 排线无法稳定支持 400 kHz，则退回 100 kHz
仍使用分页刷新，单页约 11.8 ms，不得恢复 90ms 全屏刷新
```

### B3：中断优先级

**采纳 P1，否决现阶段使用 P2。**

采用：

```text
TIM6 / TIM7       优先级 1
EXTI0 / EXTI1     优先级 2
SysTick           优先级 3
USART3 / DMA      优先级 4
USART1            优先级 5
```

原则：

```text
云台步进脉冲中断优先级最高
编码器边沿中断高于 SysTick
SysTick 不得抢占脉冲中断
视觉和 HC-12 中断低于云台实时中断
所有中断回调必须短小、无阻塞、无 HAL_GetTick 死等
```

P2 仅在 P1 实测失败时启用，前提是先把 `IMU_Update10ms` 移出 SysTick。当前不进行这项重构。

### 附带决策

#### StackSize

```text
StackSize：0x400 → 0x800
```

Heap 暂不调整。融合后检查实际栈水位和中断嵌套。

#### OLED UI

```text
采用两套页面切换
阶段 4 融合第一版自动切页
不新增复杂 GUI
```

#### HC-12 云台模式命令

**本轮融合不同步新增。**

原因：

```text
HC-12 无线链路只有约 5.6～7.1 Hz
不适合承担云台实时控制
融合期间新增模式命令会扩大协议和回归范围
```

本轮只保证：

```text
CMD_STOP 同时让底盘和云台进入安全状态
400 ms 超时同时触发底盘强制停车和云台安全停位
云台实时控制由 F407 本地完成
```

云台模式命令在融合全部验收后另立小任务，不阻塞本次融合。

## 三、CubeMX 正式变更单

本变更单仅在人类批准正式融合后执行，由人类在 CubeMX 中操作，模型不得直接改 `.ioc`。

### 3.1 新增 GPIO

```text
PA2  STEP1 / Yaw 脉冲
PA3  DIR1  / Yaw 方向
PA4  EN1   / Yaw 使能

PC0  STEP2 / Pitch 脉冲
PC1  DIR2  / Pitch 方向
PC2  EN2   / Pitch 使能
```

### 3.2 编码器和外部中断

```text
TIM8 CH1/CH2：PC6/PC7，Yaw 硬件编码器
EXTI0/PB0：Pitch 编码器 A，Rising + Falling，Pull-up
EXTI1/PB1：Pitch 编码器 B，Rising + Falling，Pull-up
```

硬约束：

```text
PB0/PB1 必须使用 3.3V，严禁接入 5V
PC6/PC7 按沙盒已验证配置，Yaw 编码器 VCC=5V 共地
```

### 3.3 定时器和串口

```text
TIM6：Yaw 步进调度中断
TIM7：Pitch 步进调度中断
USART3：PC10=TX、PC11=RX，115200 8N1
DMA1_Stream1_CH4：USART3_RX，Circular
USART3：IDLE 中断
```

### 3.4 现有外设调整

```text
I2C1：100 kHz → 400 kHz
StackSize：0x400 → 0x800
时钟树：保持 168 MHz / APB1 42 MHz / TIM 84 MHz
```

### 3.5 重生成后检查

CubeMX 重生成可能重写 `.uvprojx`，必须重新 Add 当时工程内所有手动 `.c`：

```text
pid.c
control.c
encoder.c
motor.c
oled.c
chassis.c
imu.c
comm_protocol.c
comm_uart.c
comm_session.c
comm_actions.c
```

之后按融合步骤新增：

```text
gimbal.c
vision.c
follow.c
```

每个步骤完成后确认文件数量和编译结果，不得等到最终一起排查。

## 四、融合必须保留的十条机制

1. D36A 物理通道：Yaw 第 2 路、Pitch 第 1 路，禁止接线和 User Label 互换。
2. Pitch 编码器 PB0/PB1 双边沿软件四倍频，严格 3.3V。
3. Yaw 编码器 PC6/PC7 使用 TIM8 和 16 位有符号强转。
4. 视觉 USART3 四条加固：PC11 上拉、ONEBIT、成对清 EIE/PEIE。
5. 视觉串口短整线双绞，远离底盘和 D36A 动力线。
6. 同向在线流式续帧和帧同步错峰刷新。
7. `Gimbal_IsSafeForBlockingIO()` 门控。
8. MaixCAM 竖屏 90° 安装映射，改变安装方向必须重标定。
9. Yaw/Pitch 角度、到位、LOST、EN 常高和 NO_TGT/TIMEOUT 安全参数零回归。
10. 视觉 12B 帧 `AA 55 0C 01 cx cy area XOR 0D` 与 500 ms TIMEOUT 锁死不变。

## 五、四步融合顺序

### Step 0：前置冻结与批准

责任：人类、Codex。

```text
1. 人类完成 H1～H6 硬件整改
2. 备份 breathing 可工作基线：Git 标签 + 整包压缩归档
3. 人类明确批准放开主工程零改动铁律
4. 确认 B1/B2/B3 和附带决策
5. CubeMX 变更单进入执行状态
```

门禁：

```text
H1～H6 全项签字
基线可恢复
人类批准记录存在
未满足则不得修改 breathing
```

### Step 1：底盘 + 云台双轴，不接视觉

责任：人类做 CubeMX，WorkBuddy 派单，反重力带用户实现。

```text
1. 新增 6 GPIO、TIM6/7/8、EXTI0/1
2. I2C1=400 kHz、StackSize=0x800
3. 设置 P1 中断优先级
4. 移植 gimbal.h/.c
5. 接入 OLED 分页刷新和切页 UI
6. 暂不加入 vision.c/follow.c
```

门禁：

```text
Keil 0 Error / 0 Warning
底盘 1ms PID、IMU、里程计、HC-12 和 400ms 超时零回归
上电双轴不误动，Pitch 不下坠
Yaw ±45°、Pitch ±30° 精度 ≤0.5°
双轴并行无卡顿
越界、LOST 和安全停位有效
```

### Step 2：视觉链路，云台保持静止

```text
1. 新增 USART3、DMA1_Stream1_CH4、IDLE
2. 移植 vision.h/.c
3. 落地 B1 统一错误回调分发
4. 云台固定目标角，不开启视觉跟随
5. 在底盘电机转动的强 EMI 工况下测试
```

门禁：

```text
Keil 0 Error / 0 Warning
OLED 可显示 CX/CY/FPS≈30
NO_TGT 和 >500ms TIMEOUT 有效
强 EMI 下 USART3 保持约 30fps，无死锁、无高频 TIMEOUT
HC-12 遥控和断链停车无回归
```

### Step 3：双轴视觉跟随与全车满载回归

```text
1. 移植 follow.h/.c
2. 开启 Follow_Update()
3. 使用帧同步错峰和 OLED 分页
4. 测试静态跟随、底盘运动中跟随、全车满载
```

门禁：

```text
视觉跟随无明显 10Hz 顿挫
30fps 稳定
NO_TGT/TIMEOUT/GIMBAL_LOST 全部有效
Pitch 不顶机械挡块
底盘移动、转向时云台跟随不干扰 1ms PID 和 HC-12
急停和 400ms 超时同时作用于底盘与云台
12V 满载不复位、MaixCAM 不掉电、D36A 不过热
```

任一步不通过，不得进入下一步；必须先回退或修复，不允许叠加新功能掩盖问题。

## 六、权责分工

| 事项 | 责任 |
|---|---|
| 是否启动正式融合、放开主工程零改动铁律 | 人类 |
| H1～H6、功耗测量、CubeMX、编译下载、实车签收 | 人类 |
| 阶段末总览、B1/B2/B3、正式融合规划 | Codex 接 MiMo |
| 按批准规划拆 F02/F03/F04 派单、文件锁、收口 | WorkBuddy |
| 带用户实现、排障、整理实测 | 反重力 |

称呼统一使用「反重力」。

## 七、范围外事项

```text
不做实体发射机构
激光指示 GPIO 后续可选，本轮跳过
不重写底盘控制算法
不重构 HC-12 协议
不在 F407 重做云台内部位置 PID
不把演示级双击地图当成高精度导航
```

## 八、启动前 Go/No-Go

只有全部满足才允许正式融合：

```text
人类明确批准
H1～H6 完成
breathing 基线有可恢复备份
B1/B2/B3 和附带决策确认
USART3/MaixCAM/云台供电和共地检查完成
CubeMX 变更单确认
```

当前结论：

```text
沙盒阶段 4：完成
融合前条件：Conditional Go
正式融合：未启动，待人类批准
```

