# 阶段 4 阶段末总览与阶段 5 正式规划

> 编制：Codex 接 MiMo
> 日期：2026-12-28
> 状态：阶段 4 带已知限制正式收口；阶段 5 已规划，待人类批准启动
> 红线：阶段 5 未获人类批准前，不派实现单、不改源码。

## 一、阶段 4 总览

### 1.1 正式交付能力

主工程：

`D:\stm32\stm32f4\breath\breathing`

最终交付态：

```text
14 个手动 .c
最新 hex：2026-12-28 15:21:45
Keil：0 Error / 0 Warning
```

已融合能力：

```text
四轮差速底盘与 1ms PID
双轴异步闭环云台
USART3 DMA 视觉链路
12B 视觉帧：AA55 0C 01 cx cy area XOR 0D
B1：唯一 HAL_UART_ErrorCallback
B2：I2C1 400kHz + OLED_RefreshPage + 门控
B3：P1 中断优先级
方案 A：CMD_STOP/400ms 同时锁停底盘与云台
双轴视觉跟随
F05 Pitch 抬头抑制逻辑
```

### 1.2 已知限制

```text
L1：强 EMI 下串口错帧 E 偏高，接受现状，不再做硬件排查
L2：PITCH_ARRIVE_ERR_CNT=20 cnt 保持不变
L3：纯 LAB 光照敏感，Pitch 抬头问题转 YOLO 方案统一复测
L4：静态四方向、NO_TGT/TIMOUT、GIMBAL_LOST 专项补测顺延
```

收口结论：

```text
阶段 4：Closed with Known Limitations
阶段 5：已规划，待人类批准启动
```

## 二、冻结基线

阶段 5 不得推翻：

```text
底盘 1ms PID、里程计、IMU、HC-12 和 400ms 超时
14 个手动 .c 和 P1 中断优先级
USART3 DMA 四条视觉加固
12B 视觉帧协议
B1 唯一错误回调
B2 分页 OLED 和阻塞门控
方案 A 双停联动
Gimbal_SafeHoldCurrent() 与 GIMBAL_LOST 安全逻辑
Yaw/Pitch 编码器方向、范围和安全常量
```

明确不做：

```text
不做实体发射机构
不重写底盘 PID 或云台内部位置控制
不修改 L1/L2 已接受硬件和安全参数
不在阶段 5 直接进入激光雷达导航
```

## 三、阶段 5 目标

阶段 5 完成三项：

```text
1. MaixCAM Pro NPU YOLO 目标检测，替换纯 LAB 色块
2. OLED 精简双页，只显示串口/视觉/云台关键状态
3. 模式二「视觉自主趋近」：底盘根据云台 Yaw 偏角和目标面积靠近目标
```

阶段 5 主线：

```text
YOLO 前端
→ L4 静态补测
→ OLED 精简
→ 视觉自主趋近
→ 联合回归
```

## 四、优先级和门禁

### S5-01：YOLO 视觉前端（P0）

```text
MaixCAM Pro NPU 运行 YOLO 目标检测
输出 cx、cy、area 和目标有效状态
保持 12B 串口帧完全不变
STM32 vision.c 和通信层零改动
```

门禁：

```text
不同光照下检测稳定
cx/cy/area 与图像一致
约 30fps
NO_TGT 和 >500ms TIMEOUT 有效
STM32 视觉解析、跟随和安全逻辑零回归
```

### S5-02：L4 静态补测（第一道实车门禁）

**裁决：L4 必须作为 YOLO 切换完成后的第一道实车门禁。**

它不是阻止开始 YOLO 开发的前置条件，而是 YOLO 接入后的第一项验收内容。

必须补测：

```text
Yaw/Pitch 静态四方向收敛残差和时间
NO_TGT 专项
>500ms TIMEOUT 专项
GIMBAL_LOST 专项
视觉目标丢失后的安全锁停
```

门禁：

```text
四方向读数完整
NO_TGT/TIMOUT 数值和状态可观察
GIMBAL_LOST 能锁死并保持安全
YOLO 下 Pitch 异常抬头不复现或有明确记录
现有双轴跟随和安全逻辑不回退
```

未通过不得进入 OLED 改版和模式二。

### S5-03：OLED 精简（P1）

```text
车端 OLED 不再常显四轮 RPM/PWM/里程计速度
底盘遥测保留在电脑上位机
OLED 只显示串口、视觉、云台和安全关键状态
沿用 OLED_RefreshPage，单页约 3ms
沿用 Gimbal_IsSafeForBlockingIO() 门控
```

门禁：

```text
30fps 视觉帧率不下降
TIM6/TIM7 步进续帧无抽干
OLED 不再显示底盘速度
串口/视觉/云台状态清晰可读
电脑上位机仍能读取完整底盘遥测
```

### S5-04：模式二视觉自主趋近（P2）

必须在 S5-01、S5-02、S5-03 全部通过后才能开放实车趋近。

### S5-05：联合回归和签收

```text
底盘 + 云台 + YOLO + OLED + 模式二联合回归
急停、400ms 超时、目标丢失、GIMBAL_LOST 全项复测
14 个手动 .c 和最终 hex 在册
```

## 五、模式二：视觉自主趋近架构

### 5.1 输入信号

使用现有数据，不修改 12B 帧：

```text
gimbalYawRad：云台相对底盘前方的 Yaw 偏角
targetArea：视觉目标面积
targetValid：目标有效状态
visionTimeout：视觉超时状态
imuAvailable：IMU 状态
gimbalHealthy：云台健康状态
```

### 5.2 底盘控制链

```text
云台 Yaw 偏角
    ↓
转向 omega 目标

视觉目标面积
    ↓
纵向 vx 目标
    ↓
Chassis_SetVelocity(vx, omega)
    ↓
现有 1ms 差速运动学
    ↓
现有四轮 PID
    ↓
四路 PWM
```

禁止：

```text
直接修改 PWM
绕过 Chassis_SetVelocity()
绕过四轮 PID
在 HC-12 无线链路内运行趋近闭环
```

### 5.3 转向控制

```text
yawError = gimbalYawRad
omega = clamp(K_yaw × yawError, ±OMEGA_MAX)
```

要求：

```text
小角度死区
左右方向实车标定
低速上限
斜率限制
面积无效时停止转向
```

### 5.4 趋近控制

只在目标有效、云台健康且 Yaw 对准后允许前进：

```text
yawAligned = abs(yawError) < YAW_ALIGN_THRESHOLD

area < AREA_APPROACH_THRESHOLD：
  缓慢前进

AREA_APPROACH_THRESHOLD ≤ area < AREA_STOP_THRESHOLD：
  减速靠近

area ≥ AREA_STOP_THRESHOLD：
  vx = 0，进入到位保持
```

第一版规则：

```text
禁止倒车
禁止高速接近
必须使用面积滞回
必须限制 vx 和加速度
必须要求无遮挡、空旷地面和人工监护
```

具体 K、阈值和速度上限由实车标定，不得在规划中拍脑袋写死。

### 5.5 模式和命令

```text
MODE_MANUAL：人工/上位机控制
MODE_GIMBAL_ONLY：云台跟随，底盘不自动靠近
MODE_VISUAL_APPROACH：视觉自主趋近
```

建议新增独立命令：

```text
0x30 CMD_VISUAL_APPROACH
  0=退出趋近
  1=进入趋近

0x31 TELEMETRY_VISUAL_APPROACH
  mode、yawError、area、vxCmd、omegaCmd、状态、故障原因
```

命令只在人工明确发送时启用，上电默认退出趋近。

### 5.6 安全边界

任何一项触发，立即退出趋近并强制停车：

```text
CMD_STOP
HC-12 400ms 通信超时
视觉 TIMEOUT
持续 NO_TGT
GIMBAL_LOST
IMU 不可用
云台或底盘故障
目标角度/面积越界
人工接管
```

安全动作统一为：

```text
Chassis_ForceStop()
Gimbal_SafeHoldCurrent()
退出 MODE_VISUAL_APPROACH
```

禁止只清 vx/omega，必须复用阶段 3/4 的强制停车和安全保持函数。

### 5.7 与现有系统的关系

```text
1ms PID：保持不变，继续执行 chassis 的 vx/omega 目标
HC-12：只负责模式命令和遥测，不进入趋近内环
CMD_STOP：同时退出趋近并锁停底盘与云台
400ms 超时：同时退出趋近并锁停底盘与云台
方案 A：作为模式二的最高优先级安全边界
云台跟随：继续工作，底盘转向负责减小云台 Yaw 偏角
```

## 六、OLED 精简双页 UI

沿用：

```text
OLED_RefreshPage
单页约 3ms
Gimbal_IsSafeForBlockingIO()
3s 自动双页轮换
```

### 页面 0：通信与安全

```text
USART1：OK / TIMEOUT / E计数
VISION：OK / NO_TGT / TIMOUT / FPS
MODE：MANUAL / FOLLOW / APPROACH
SAFE：STOP / HOLD / OK
```

### 页面 1：视觉与云台

```text
Yaw 当前/目标
Pitch 当前/目标
目标 area
CX / CY 或中心偏差
GIMBAL：OK / LOST / INHIBIT
```

车端 OLED 不再显示：

```text
四轮 RPM
四路 PWM
x/y/yaw 里程计
```

这些内容改由 Python 上位机显示。

## 七、派单拆分建议

```text
S5-01：MaixCAM Pro NPU YOLO 与 12B 帧兼容
S5-02：L4 静态四方向、NO_TGT、TIMOUT、GIMBAL_LOST 补测
S5-03：OLED 双页精简和上位机遥测调整
S5-04：模式二状态机、转向和面积趋近控制
S5-05：模式二安全联动和故障注入测试
S5-06：全车联合回归与阶段 5 验收
```

实现细则由 WorkBuddy 出派单，反重力带用户落地，Codex 阶段末验收。

## 八、阶段 5 验收总表

```text
Keil 0 Error / 0 Warning
14 个手动 .c 在册
12B 视觉帧和 STM32 通信层零改动
YOLO 在测试光照下稳定检测
L4 四项补测全部有记录
OLED 双页单页刷新约 3ms，不影响视觉和云台
模式二只能由人工命令启动
目标丢失、视觉超时、云台丢失、IMU 异常、CMD_STOP、400ms 均能退出趋近并双停
底盘 1ms PID、HC-12、云台安全逻辑无回归
无实体发射机构，无未批准的激光实现
```

## 九、启动前置条件

```text
1. 人类明确批准启动阶段 5
2. 备份阶段 4 最终基线和 12-28 15:21:45 hex
3. 确认 MaixCAM Pro 型号、固件和 YOLO 模型来源
4. 确认 YOLO 输出的 cx/cy/area 映射与现有 12B 帧一致
5. 确认模式二空旷测试区域、人工监护和硬件急停
6. 冻结 L1/L2 与全部安全常量
```

当前状态：

```text
阶段 4：Closed with Known Limitations
阶段 5：已规划，待人类批准启动
```
