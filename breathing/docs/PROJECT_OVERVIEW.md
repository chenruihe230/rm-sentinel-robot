# RM 哨兵机器人总工程总览

## 1. 项目目标

最终系统包括：

1. 四轮差速底盘
2. 二维云台与视觉跟随
3. 激光瞄准指示（独立小任务）
4. 激光雷达自主导航与整机任务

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
AI_COLLAB\PLAN_STAGE_05.md
AI_COLLAB\PLAN_STAGE_06.md
AI_COLLAB\ACCEPTANCE\STAGE_01.md
AI_COLLAB\ACCEPTANCE\STAGE_02.md
AI_COLLAB\ACCEPTANCE\STAGE_03.md
```

当前状态：

```text
阶段 1/2/3：完成并收官
阶段 4：正式融合完成，Closed with Known Limitations
阶段 5：YOLO、OLED 精简、视觉自主趋近，完成并正式收口
阶段 6：部署与稳健性优化，已获人类批准启动
```

## 2. 总体架构

```text
MaixCAM / 激光雷达 / GPS（远期）
              ↓
上位机 / Raspberry Pi 5
  视觉、展示、导航、任务决策
              ↓
HC-12 / UART / 后续高速链路
              ↓
STM32F407 主工程 breathing
  四轮 PID、运动学、IMU、云台、视觉、趋近、安全
              ↓
电机 / 编码器 / IMU / 云台 / MaixCAM
```

职责边界：

- 主工程 `breathing` 负责整车实时控制和安全。
- 云台板内控制器负责步进位置闭环，F407 不重写云台位置 PID。
- 反重力带用户实现；WorkBuddy 派单和收口；Codex 做阶段末规划与正式文档。
- 人类负责批准启动、硬件、接线、CubeMX、编译下载和实车签收。
- 阶段 6 已获人类批准启动，必须按 `AI_COLLAB\PLAN_STAGE_06.md` 门禁逐步实施。

## 3. 主工程硬件与标定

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
OLED：I2C1 PB6/PB7，400 kHz，双页精简，约 3ms 分页刷新
HC-12：CH002、9600 8N1、FU3、P8
USART1：PA9=TX、PA10=RX
通信超时：400 ms
```

### 3.3 云台与视觉

```text
Yaw：D36A 第 2 路，TIM8 PC6/PC7 硬件编码器
Pitch：D36A 第 1 路，PB0/PB1 EXTI0/1 软件四倍频
STEP/DIR/EN：PA2/PA3/PA4、PC0/PC1/PC2
视觉：MaixCAM Pro，USART3 PC10/PC11，DMA1_Stream1_CH4
视觉帧：12B，AA55 0C 01 cx cy area XOR 0D
```

硬约束：

```text
Pitch 编码器 PB0/PB1 必须使用 3.3V
Yaw 编码器 PC6/PC7 按已验证 5V 共地配置
MaixCAM 独立供电
D36A 与步进电机独立动力供电
```

## 4. 控制、视觉与安全基线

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

云台、视觉与趋近：

```text
TIM6/TIM7 异步步进和流式续帧
P1：TIM6/7=1、EXTI0/1=2、SysTick=3、USART3/DMA=4、USART1=5
I2C1 400kHz + OLED_RefreshPage + 门控
Gimbal_IsSafeForBlockingIO()
MaixCAM Pro NPU YOLO red 模型
双轴视觉跟随
approach.h/.c 视觉自主趋近
唯一底盘入口 Chassis_SetVelocity()
```

模式二硬护栏：

```text
0 ≤ vx ≤ 0.20 m/s
|omega| ≤ 0.50 rad/s
禁止倒车
上电默认 GIMBAL_ONLY
仅人工 0x30=1 进入 VISUAL_APPROACH
```

安全边界：

```text
方案 A：CMD_STOP/400ms 双停最高优先级
NO_TGT 8s 退出趋近
视觉 TIMEOUT 退出趋近
GIMBAL_LOST 锁死
9/9 故障统一进入 Approach_ExecuteSafetyExit()
Chassis_ForceStop() + Gimbal_SafeHoldCurrent() + 不自动重进
```

## 5. 阶段交付状态

### 阶段 1：四轮独立速度 PID（完成）

### 阶段 2：运动学、里程计与 IMU（完成）

### 阶段 3：底盘补测、HC-12 通信与展示层（完成）

### 阶段 4：云台与视觉正式融合（完成，带已知限制）

### 阶段 5：YOLO、OLED 精简与视觉自主趋近（完成并收口）

阶段 5 已交付：

```text
MaixCAM Pro NPU YOLO red 模型，12B 帧与 STM32 通信层零改
L4 静态四方向、NO_TGT、TIMOUT、GIMBAL_LOST 补测
OLED 通信/安全页与视觉/云台页
approach.h/.c 视觉自主趋近
0x30 CMD_VISUAL_APPROACH / 0x31 TELEMETRY_APPROACH
9/9 故障统一安全退出
全车满载联合回归
Codex 验收 10/10 全过
```

最终冻结基线：

```text
15 个手动 .c：原 14 个 + approach.c
breathing.hex：101,346 bytes
breathing.axf：1,101,892 bytes
时间：2026-12-29 11:54:57
Keil：0 Error / 0 Warning
```

### 阶段 6：部署与稳健性优化（已批准启动）

详见 `AI_COLLAB\PLAN_STAGE_06.md`：

```text
S6-00：基线冻结和批准
S6-01：MaixCAM 现有自启确认与回归
S6-02：L6 强背光数据与模型重训
S6-03：L7 中心 Yaw 慢摆治理
S6-04：Yaw 限幅和跟随速度优化
S6-05：模式二死区优化
S6-06：模式二硬护栏安全论证与候选版本
S6-07：全车联合回归
```

## 6. 阶段 6 决策

优先级：

```text
P0：确认并回归 MaixCAM 现有脱机自启能力
P1：L6 逆光数据与模型重训
P1：L7 中心 Yaw 慢摆治理
P2：Yaw 限幅与跟随速度提升
P2：模式二死区优化
P3：模式二硬护栏放宽，必须单独安全论证
```

执行原则：

```text
先建立可重复部署
再改善感知
再优化跟踪
最后才触碰安全边界
```

硬约束：

```text
L1/L2 保持不变
模式二硬护栏默认不放宽
任何护栏放宽必须先有安全论证和人类单独批准
12B 视觉帧、旧命令、15 个手动 .c 和安全链不得回退
```

## 7. 后续阶段

### 阶段 6：部署与稳健性优化（已批准启动）

按 `AI_COLLAB\PLAN_STAGE_06.md` 执行。

### 激光瞄准指示

```text
独立 GPIO 小任务
上电默认关闭
CMD_STOP / 目标丢失 / 通信超时均关闭
```

不混入阶段 6 调优，不做实体发射机构。

### 激光雷达与自主导航

```text
雷达采集
SLAM
定位
避障
路径规划
GPS/RTK：室外全局定位需求出现后接入
```

### 整机任务整合

```text
自主导航
目标发现
云台瞄准
任务状态机
人工接管
```

## 8. AI 分工

| AI | 角色 | 使用范围 |
|---|---|---|
| 反重力 | 带用户开发 | 按派单带用户写代码、出效果、排障、整理实测 |
| WorkBuddy | 派单与收口 | 规划拆分、派单、指挥、文件锁、验收收口 |
| Codex 接 MiMo | 阶段末规划 | 阶段末总览、架构决策、正式规划、正式文档 |
| Chat 网页模型 | 资料与解读 | 资料搜集、数据手册、代码和算法解读 |
| 人类用户 | 最终责任人 | 批准启动、硬件、CubeMX、编译下载、实车签收 |

## 9. 协作红线

```text
阶段 6 未获人类批准前，不派实现单、不改代码或 .ioc
同一文件同一时间只能有一个模型修改
每个开发任务必须限定文件范围
L1/L2 和全部安全常量不得随意修改
模式二硬护栏未批准不得放宽
12B 视觉帧和旧通信协议不得随意改变
实车测试由人类签收，仿真数据不得替代实车结论
不做实体发射机构
```



