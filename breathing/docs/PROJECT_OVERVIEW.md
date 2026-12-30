# RM 哨兵机器人总工程总览

## 1. 项目目标

最终系统包括：

1. 四轮差速底盘
2. 二维云台与视觉跟随
3. 激光瞄准指示（独立小任务）
4. WiFi FPV 观察与视觉自主趋近
5. 激光雷达自主导航与整机任务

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
AI_COLLAB\PLAN_STAGE_07.md
AI_COLLAB\ACCEPTANCE\STAGE_01.md
AI_COLLAB\ACCEPTANCE\STAGE_02.md
AI_COLLAB\ACCEPTANCE\STAGE_03.md
```

当前状态：

```text
阶段 1/2/3：完成并收官
阶段 4：正式融合完成，Closed with Known Limitations
阶段 5：YOLO、OLED 精简、视觉自主趋近，完成并收口
阶段 6：部署与稳健性优化，完成并正式收口
阶段 7：视觉目标稳健性与 WiFi FPV 融合，已规划待人类批准启动
```

## 2. 总体架构

```text
MaixCAM / 激光雷达 / GPS（远期）
              ↓
上位机 / Raspberry Pi 5 / WiFi FPV HMI
  视觉观察、展示、导航、任务决策
              ↓
HC-12 / UART / WiFi / 后续高速链路
              ↓
STM32F407 主工程 breathing
  四轮 PID、运动学、IMU、云台、视觉、趋近、安全
              ↓
电机 / 编码器 / IMU / 云台 / MaixCAM
```

职责边界：

- 主工程 `breathing` 负责实时控制和安全。
- 云台板内控制器负责步进位置闭环，F407 不重写云台位置 PID。
- 反重力带用户实现；WorkBuddy 派单和收口；Codex 做阶段末规划与正式文档。
- 人类负责批准启动、硬件、接线、CubeMX、编译下载和实车签收。
- 阶段 7 未获人类批准前，不派实现单、不改代码或 `.ioc`。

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

云台与视觉：

```text
TIM6/TIM7 异步步进和流式续帧
P1：TIM6/7=1、EXTI0/1=2、SysTick=3、USART3/DMA=4、USART1=5
I2C1 400kHz + OLED_RefreshPage + 门控
Gimbal_IsSafeForBlockingIO()
YOLO v3 model_340040 + maixcam_yolo_uart_v3.py
双轴视觉跟随
approach.h/.c 视觉自主趋近
```

云台跟随：

```text
KP_YAW/PITCH=0.10 / KD=0.22
Yaw ±60°
Pitch ±45°
GIMBAL_FOLLOW_ARR_ACTIVE=9U，500 步/s
```

模式二：

```text
死区 6.0°/9.0°
SlewVx=0.80 m/s²、SlewOmega=3.00 rad/s²
现行候选硬护栏：0≤vx≤0.25m/s、|omega|≤0.65rad/s、禁倒车
默认硬护栏：0≤vx≤0.20m/s、|omega|≤0.50rad/s、禁倒车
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

### 阶段 5：YOLO、OLED 精简与视觉自主趋近（完成）

### 阶段 6：部署与稳健性优化（完成并收口）

阶段 6 成果：

```text
MaixCAM 既有脱机自启确认
L6 逆光 10%→100%
L7 中心慢摆治理
Yaw 跟随速度 417→500 步/s
模式二死区 6°/9°
硬护栏经安全论证和人类双重批准启用 0.25/0.65
默认 0.20/0.50 版本和独立标签可一键回退
全车联合回归通过
Codex 验收 11/11 全过
```

最终冻结基线：

```text
15 个手动 .c
breathing.hex：101,240 bytes
breathing.axf：1,101,956 bytes
时间：2026-12-30 16:05:35
Keil：0 Error / 0 Warning
```

护栏回退路径：

```text
APPROACH_GUARDRAIL_CANDIDATE_EN=0 重编
或烧录 backups\s6-05-default-020-050\ 默认 hex
Git 标签：s6-05-default-guardrail
```

### 阶段 7：视觉目标稳健性与 WiFi FPV 融合（已规划，待批准）

详见 `AI_COLLAB\PLAN_STAGE_07.md`：

```text
S7-00：基线冻结和批准
S7-01：L8 无手静置红牌数据与模型重训
S7-02：FPV 独立链路、带宽和延迟
S7-03：FPV/YOLO/视觉串口共存与 EMI
S7-04：HMI 模式二 0x30/0x31 融合
S7-05：全车联合回归
```

## 6. 阶段 7 架构决策

```text
L8 优先于 FPV：先解决无手静置目标漏检
WiFi FPV 是观察链路，不是实时控制链路
0x30/0x31 和 CMD_STOP 继续走 HC-12/USART1
YOLO 12B 帧继续走 USART3/DMA
MaixCAM：YOLO/UART 优先，MJPEG 后台单槽最新帧
FPV 初始目标：640×360、15fps、单客户端、延迟目标≤300ms
视频断流不得直接驱动执行器
视频丢失超过 1s 时，HMI 建议发送 0x30=0 退出趋近，STM32 安全链独立保持
```

## 7. 后续阶段

### 阶段 7：视觉目标稳健性与 WiFi FPV 融合（待批准）

### 激光瞄准指示

```text
独立 GPIO 小任务
上电默认关闭
CMD_STOP / 目标丢失 / 通信超时均关闭
```

不混入阶段 7，不做实体发射机构。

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
阶段 7 未获人类批准前，不派实现单、不改代码或 .ioc
同一文件同一时间只能有一个模型修改
每个开发任务必须限定文件范围
L1/L2 和全部安全常量不得随意修改
任何进一步放宽硬护栏必须重新安全论证并经人类单独批准
12B 视觉帧和旧通信协议不得随意改变
FPV 不得进入实时控制闭环
实车测试由人类签收，仿真数据不得替代实车结论
不做实体发射机构
```
