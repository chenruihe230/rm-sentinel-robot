# RM 哨兵机器人总工程总览

## 1. 项目目标

最终系统包括：

1. 四轮底盘
2. 二维云台与视觉跟随
3. 发射安全接口（不制作实体发射机构）
4. 树莓派 5 + 激光雷达自主导航

项目根目录：

`D:\stm32\stm32f4\breath`

主工程：

`D:\stm32\stm32f4\breath\breathing`

云台/视觉沙盒工程：

`D:\stm32\stm32f4\gimbal_bench\gimbal_bench`

正式协作与规划入口：

```text
AI_COLLAB\README.md
AI_COLLAB\AI_SYNC.md
AI_COLLAB\PLAN_STAGE_02.md
AI_COLLAB\PLAN_STAGE_04.md
AI_COLLAB\ACCEPTANCE\STAGE_01.md
AI_COLLAB\ACCEPTANCE\STAGE_02.md
AI_COLLAB\ACCEPTANCE\STAGE_03.md
```

当前状态：

```text
阶段 1/2/3：完成并收官
阶段 4 沙盒：G01～G05 + G03B 全部实车验收通过
F01 融合前清点：完成，Conditional Go
正式融合：未启动，待人类批准放开主工程零改动铁律
```

## 2. 总体架构

```text
摄像头 / MaixCAM / 激光雷达 / GPS（远期）
              ↓
上位机 / Raspberry Pi 5
  视觉、展示、导航、任务决策
              ↓
HC-12 / UART / 后续高速链路
              ↓
STM32F407 主工程 breathing
  四轮 PID、运动学、IMU、云台、视觉、安全
              ↓
电机 / 编码器 / IMU / 云台 / MaixCAM
```

职责边界：

- 主工程 `breathing` 负责整车实时控制和安全。
- 云台板内控制器负责步进位置闭环，F407 不直接控制步进脉冲 PID。
- 反重力带用户实现；WorkBuddy 派单和收口；Codex 做阶段末规划与正式文档。
- 正式融合未获人类批准前，任何模型不得改 `breathing` 源码或 `.ioc`。

## 3. 主工程当前硬件与标定

### 3.1 底盘

| 电机 | PWM | IN1 | IN2 | 编码器 | 轮位 |
|---|---|---|---|---|---|
| M1 | PE9 / TIM1_CH1 | PE0 | PE1 | TIM3 / PA6 / PA7 | 左前 |
| M2 | PE11 / TIM1_CH2 | PE2 | PE3 | TIM4 / PD12 / PD13 | 右前 |
| M3 | PE13 / TIM1_CH3 | PE4 | PE5 | TIM5 / PA0 / PA1 | 左后 |
| M4 | PE14 / TIM1_CH4 | PE6 | PE7 | TIM2 / PA5 / PB3 | 右后 |

```text
轮径 WHEEL_DIAMETER_M = 0.066404f
编码器分辨率 = 1320 计数/圈
等效轮距 = 0.3703f
几何轮距约 0.20 m
motorGain[] = 全 1.0
wheelScale[] = 全 1.015f
```

### 3.2 IMU、OLED 与通信

```text
IMU：维特 10 轴裸机，I2C2 PB10/PB11，400 kHz，地址 0x50，6 轴模式，IMU yaw 为主
OLED：I2C1 PB6/PB7，当前 100 kHz
HC-12：CH002、9600 8N1、FU3、P8
USART1：PA9=TX、PA10=RX
通信超时：400 ms
```

### 3.3 云台/视觉沙盒已验证硬件

```text
Yaw：TIM8 PC6/PC7 硬件编码器，D36A 第 2 路
Pitch：PB0/PB1 EXTI0/1 软件四倍频，D36A 第 1 路
STEP/DIR/EN：PA2/PA3/PA4、PC0/PC1/PC2
视觉：MaixCAM，USART3 PC10/PC11，DMA1_Stream1_CH4
```

硬约束：

```text
Pitch 编码器 PB0/PB1 必须使用 3.3V
Yaw 编码器 PC6/PC7 按沙盒已验证 5V 共地配置
MaixCAM 独立 5V 供电
D36A 与步进电机独立动力供电
```

## 4. 控制与通信基线

```text
底盘 PID：1 ms
KP=0.4 / KI=2.5 / KD=0
PID 输出：-100～+100
目标轮速：±250 RPM
硬件极速：约 330 RPM
速度低通：LPF 0.20
零计数保护：20 ms
坐标系：+X 前 / +Y 左 / +Z 逆时针
上电默认停车
```

HC-12 基础通信：

```text
半双工：电脑请求 → STM32 响应
定长帧：AA55 | TYPE | SEQ | DATA | CRC8 | 0D0A
CRC8：poly 0x07 / init 0x00
CMD_STOP 最高优先级
400 ms 无有效帧 → Chassis_ForceStop()
有线遥测：约 19.9 Hz
无线遥测：约 5.6～7.1 Hz，属 HC-12 物理限制
```

## 5. 阶段交付状态

### 阶段 1：四轮独立速度 PID（完成）

```text
四轮独立 PID
100 RPM 稳态 96～104
200 RPM 可稳定跟踪
阶段验收上限 200 RPM
硬件极速约 330 RPM
```

### 阶段 2：运动学、里程计与 IMU（完成）

```text
skid-steer：vx + omega
四轮目标 RPM 解算
整车 x / y / yaw
IMU yaw 融合
直行保持
定点转向约 ±0.7°
等效轮距和 wheelScale 标定
```

### 阶段 3：底盘补测、HC-12 通信与展示层（完成）

```text
HC-12 配对和主从轮询
Python 遥测工具
固定帧、CRC8、序号和丢帧统计
400 ms 超时停车
五项补测
S3-DEMO v1/v2/v3 独立展示层
```

### 阶段 4：二维云台与视觉（沙盒完成，融合待批准）

沙盒已验证：

```text
Yaw ±90°，精度 ≤0.5°
Pitch 机械行程约 228.7°，软件钳位 ±100°
TIM6/TIM7 异步步进和流式续帧
MaixCAM 约 30fps
双轴视觉跟随
到位、LOST、NO_TGT、TIMEOUT 安全机制
```

正式融合状态：

```text
F01：资源零冲突，Conditional Go
正式规划：AI_COLLAB\PLAN_STAGE_04.md
主工程：零改动
正式融合：待人类批准
```

## 6. 正式融合架构决策

详见 `AI_COLLAB\PLAN_STAGE_04.md`，当前已确定：

```text
B1：HAL_UART_ErrorCallback 按 USART1/USART3 统一分发
B2：I2C1 升 400kHz + OLED_RefreshPage 分页 + 阻塞门控
B3：采用 P1 优先级，TIM6/7=1、EXTI0/1=2、SysTick=3、USART3/DMA=4、USART1=5
StackSize：0x400 → 0x800
OLED UI：底盘页与云台/视觉页切换
HC-12 云台模式命令：本轮融合不同步新增
```

正式融合顺序：

```text
Step 0：H1～H6、基线备份、人类批准
Step 1：底盘 + 云台双轴，不接视觉
Step 2：视觉链路，云台静止，强 EMI 下验证
Step 3：双轴跟随和全车满载联合回归
```

## 7. 工程结论与遗留

1. HC-12 半双工必须主从轮询，低波特率换远距离，当前选择 9600。
2. 超时阈值必须匹配链路 RTT，无线 RTT 为 122～180 ms，因此采用 400 ms。
3. IMU 融合解决 skid-steer 旋转打滑，360° 偏差约 +0.18°。
4. 等效轮距 0.3703 m 与几何轮距差异显著，运动学必须使用实测等效值。
5. 无线遥测 5.6～7.1 Hz 是 HC-12 物理限制，不作为缺陷。
6. S3-DEMO v3 停止误差为 Mock 仿真，不得写成实车结论。
7. `chassis.c` 中 200 ms 注释已过时，实际为 400 ms，后续触及文件时修正。
8. 单轮 1 m M1/M3 的 2.01% 按压线记录，严格验收时再精测。

## 8. 后续阶段

### 阶段 4：云台与视觉正式融合（待人类批准）

按 `AI_COLLAB\PLAN_STAGE_04.md` 的 Step 0～Step 3 执行。

### 阶段 5：视觉任务增强

在融合稳定后，按实际需求增加目标检测、目标切换和任务策略。

### 阶段 6：发射安全接口

不做实体发射机构；仅保留未来独立互锁接口。激光指示 GPIO 后续可选。

### 阶段 7：激光雷达和自主导航

```text
雷达采集
SLAM
定位
避障
路径规划
GPS/RTK：室外全局定位需求出现后接入
```

### 阶段 8：整机任务整合

```text
自主导航
目标发现
云台瞄准
任务状态机
人工接管
```

## 9. AI 分工

| AI | 角色 | 使用范围 |
|---|---|---|
| 反重力 | 带用户开发 | 按派单带用户写代码、出效果、排障、整理实测 |
| WorkBuddy | 派单与收口 | 规划拆分、派单、指挥、文件锁、验收收口 |
| Codex 接 MiMo | 阶段末规划 | 阶段末总览、架构决策、正式融合规划、正式文档 |
| Chat 网页模型 | 资料与解读 | 资料搜集、数据手册、代码和算法解读 |
| 人类用户 | 最终责任人 | 批准启动、硬件整改、CubeMX、编译下载、实车签收 |

## 10. 协作红线

```text
正式融合未获人类批准前，主工程 breathing 零改动
任何模型不得直接修改 breathing 源码或 .ioc
同一文件同一时间只能有一个模型修改
每个开发任务必须限定文件范围
实车测试由人类签收，仿真数据不得替代实车结论
硬件急停优先级最高
通信超时 400 ms 必须强制停车
云台 NO_TGT/TIMEOUT/LOST 必须进入安全状态
不做实体发射机构
```
