# 阶段 7 阶段末总览验收与阶段 8 正式规划

> 编制：Codex 接 MiMo
> 日期：2026-12-30
> 状态：阶段 7 主线与附单全部收口，阶段 8 已规划，待人类批准启动
> 红线：阶段 8 未获人类批准前，不派实现单、不改代码或 `.ioc`。

## 一、阶段 7 总览验收

### 1.1 冻结基线确认

最终冻结基线确认如下：

```text
15 个手动 .c
breathing.hex：103,932 bytes
breathing.axf：1,109,012 bytes
hex 时间：2026-12-30 21:13:39
SHA256 前缀：0B36901C858C1C41
Keil：0 Error / 0 Warning
.ioc：零改
```

能力基线：

```text
.ioc、P1 优先级 TIM6/7=1、EXTI0/1=2、SysTick=3、USART3/DMA=4、USART1=5
底盘 1ms PID、IMU/I2C2、里程计、HC-12 400ms 超时
方案 A 双停最高优先级
12B 视觉帧与四条加固
旧 0x01～0x05 / 0x10 26B 遥测不变
0x30 CMD_VISUAL_APPROACH / 0x31 TELEMETRY_APPROACH
0x32 CMD_GIMBAL_MANUAL（手动看路，只走 HC-12）
YOLO v4 model_340099，v3/v2 可回退
WiFi FPV 仅观察链
OLED 双页约 3ms + 门控
模式二 0.25/0.65 候选护栏，0.20/0.50 可回退
9/9 故障统一安全退出
上电默认 GIMBAL_ONLY
```

### 1.2 阶段 7 验收结论

```text
S7-00 基线冻结：通过
S7-01 L8 无手静置重训：通过，v4 model_340099
S7-02 FPV 独立链路：通过
S7-03 YOLO/FPV/视觉串口共存与强 EMI：通过
S7-04 HMI 融合 0x30/0x31：通过
S7-05 全车联合回归：通过，Codex 11/11 全过
S7-06 手动云台看路 0x32：通过，4/4
```

结论：

```text
阶段 7 主线与附单全部收口
零遗留阻塞项
零未授权改动
```

`stage-07-final` 冻结备份由人类在启动阶段 8 前完成。

## 二、冻结基线红线

阶段 8 不得推翻：

```text
15 个手动 .c
1ms PID、IMU、里程计、HC-12 和 400ms 超时
方案 A 双停最高优先级
12B 视觉帧和四条加固
旧命令和旧 26B 遥测
P1 中断优先级
云台安全常量与编码器方向
approach 9/9 故障退出
上电默认 GIMBAL_ONLY
L1/L2 不变
现行 0.25/0.65 候选护栏及 0.20/0.50 回退路径
```

明确不做：

```text
不做实体发射机构
无未批准激光实现
不在阶段 8 顺手放宽模式二硬护栏
不重写底盘 PID、云台内部位置控制和现有安全链
```

激光指示器继续作为独立小任务。

## 三、阶段 8 目标

阶段 8 定义为：

```text
树莓派 5 激光雷达自主导航
```

完成：

```text
激光雷达接入
SLAM 建图
定位
路径规划
动态避障
目标点导航
STM32 执行底盘速度
现有云台、视觉、FPV 与安全链无回归
```

## 四、职责边界

### 4.1 Raspberry Pi 5 负责

```text
激光雷达驱动和点云处理
SLAM 建图
定位
地图与坐标系
全局路径规划
局部避障
目标点导航
任务状态机
导航速度目标生成
```

树莓派输出：

```text
vx
omega
导航启停
目标点
导航状态
```

树莓派不得直接操作：

```text
电机 PWM
云台步进脉冲
发射或激光
急停锁存
STM32 安全标志
```

### 4.2 STM32 负责

```text
1ms 四轮 PID
差速运动学
编码器与 IMU 里程计
云台和视觉控制
HC-12 遥控与遥测
模式二视觉趋近
导航速度目标执行
命令超时、急停和 9/9 故障退出
```

STM32 独立执行：

```text
Chassis_ForceStop()
Gimbal_SafeHoldCurrent()
Approach_ExecuteSafetyExit()
```

树莓派、WiFi 和上位机均不得成为上述安全判定的必要环节。

### 4.3 通信链路职责

```text
USART1 + HC-12：
  人工遥控、0x30/0x31/0x32、CMD_STOP、遥测

USART3 + DMA：
  MaixCAM YOLO 12B 视觉帧

WiFi：
  MaixCAM FPV 图像观察，只传视频

新增 UART5：
  Raspberry Pi 5 ↔ STM32 导航目标与状态
```

硬规则：

```text
WiFi 不承载实时控制或安全链
上位机不进入底层 PID 内环
方案 A 和 9/9 故障退出继续由 STM32 独立完成
树莓派断链时必须由 STM32 自己停车
```

## 五、新增树莓派导航链路

### 5.1 推荐接口

建议新增独立有线 UART5：

```text
PC12 → UART5_TX
PD2  → UART5_RX
115200 8N1
无流控
3.3V TTL
与 Raspberry Pi GND 共地
```

原因：

```text
USART1 已被 HC-12 使用
USART3 已被 MaixCAM 视觉使用
WiFi 只适合视频观察，不作为导航控制链
UART5 与现有 UART 无引脚冲突
```

启用 UART5 属于 CubeMX 架构变更，必须由人类操作；重生成后逐个重新 Add 全部手动 `.c`。

### 5.2 导航协议

独立链路建议使用定长小帧和 CRC8：

```text
0x40 CMD_NAV_VEL
  vx：int16，mm/s
  omega：int16，mrad/s
  DATA=4B

0x41 CMD_NAV_STOP
  DATA=0B

0x42 NAV_TELEMETRY
  chassis x/y/yaw
  chassis vx/omega
  imuAvailable
  navEnabled
  fault
  seq/drop
```

要求：

```text
序号
CRC8
定长帧
无浮点字符串
导航目标限速
```

### 5.3 导航超时

```text
NAV_CMD_TIMEOUT_MS = 400
```

400 ms 内未收到有效导航命令时：

```text
STM32 独立执行 Chassis_ForceStop()
Gimbal_SafeHoldCurrent()
退出 NAVIGATION 模式
```

不得等待树莓派或上位机确认。

### 5.4 模式互斥

底盘控制者只能有一个：

```text
人工遥控
视觉自主趋近
树莓派导航
```

规则：

```text
导航与视觉趋近互斥
导航与人工遥控互斥
人工接管可立即退出导航或趋近
CMD_STOP 同时退出全部自动模式
树莓派不得清除急停或安全锁存
故障恢复后不得自动重新进入导航
```

建议优先级：

```text
硬件急停 / CMD_STOP / 通信超时
> 人工接管
> 故障退出
> 树莓派导航或视觉趋近
```

## 六、ROS 2 与坐标框架

推荐树莓派使用 ROS 2：

```text
激光雷达驱动
slam_toolbox 或等价 SLAM
Nav2 或等价导航栈
串口桥接节点
```

坐标关系：

```text
map
 ↓
odom
 ↓
base_link
```

要求：

```text
STM32 提供 odom → base_link 的里程计数据
树莓派 SLAM/定位提供 map → odom
雷达 frame 固定安装并标定
车体前方 +X、左方 +Y、逆时针 +Z
```

版本、雷达型号和 ROS 发行版在 S8-01 前由人类确认。

## 七、分批门禁

### S8-00：基线冻结和批准

```text
人类明确批准启动阶段 8
完成 stage-07-final 冻结备份
备份 103,932B hex、源码、TOOL 和模型
确认现有安全常量不变
确认激光雷达型号、接口和安装方式
```

### S8-01：树莓派导航链路和安全边界

```text
启用 UART5，人类操作 CubeMX
实现 0x40/0x41/0x42 独立导航协议
实现 400ms 导航命令超时
实现模式互斥和人工接管
实现树莓派无法清除 STM32 安全锁存
使用 PC 模拟器先验证断链停车
```

### S8-02：树莓派与雷达接入

```text
树莓派系统和 ROS 2 环境
雷达驱动和点云
雷达安装坐标标定
STM32 odom 接入
TF 链路完整
```

### S8-03：建图与定位

```text
受控区域建图
地图保存
重定位
定位连续性
里程计漂移观察
```

### S8-04：自主导航与避障

```text
目标点导航
路径规划
动态障碍减速/停车
导航失联停车
人工接管
```

### S8-05：整机联合回归

```text
导航 + 云台 + YOLO + FPV + HC-12
导航与视觉趋近互斥
WiFi FPV 断线不影响安全停车
强 EMI 下雷达、视觉、HC-12 无回归
方案 A 和 9/9 故障退出由 STM32 独立执行
```

## 八、派单拆分建议

```text
S8-00：基线冻结、雷达选型和阶段 8 批准
S8-01：UART5 导航协议、超时、模式互斥
S8-02：树莓派、雷达驱动和 TF
S8-03：SLAM 建图与定位
S8-04：路径规划、避障和目标点导航
S8-05：全车联合回归与阶段 8 验收
```

实现细则由 WorkBuddy 出派单，反重力带用户实现，Codex 阶段末验收。

## 九、阶段 8 验收总表

```text
Keil 0 Error / 0 Warning
15 个手动 .c 在册
103,932B 基线和回退路径可追溯
树莓派与 STM32/HC-12/USART3/WiFi 职责边界清晰
WiFi 不进入实时控制和安全链
方案 A 与 9/9 退出由 STM32 独立执行
UART5 导航协议和 400ms 超时有效
人工接管和模式互斥有效
雷达建图、定位和目标点导航可复现
动态避障有效
底盘、云台、视觉、FPV 和 HC-12 无回归
无实体发射机构，无未批准激光实现
```

## 十、启动前置条件

```text
1. 人类明确批准启动阶段 8
2. 完成 stage-07-final 冻结备份
3. 确认激光雷达型号、接口、供电和安装
4. 确认树莓派 5 系统、供电和固定方式
5. 确认 UART5 PC12/PD2 接线和 3.3V 电平
6. 确认导航测试区域、人工监护和硬件急停
7. 确认阶段 7 全部基线可回退
```

当前状态：

```text
阶段 7：完成并正式收口
阶段 8：已规划，待人类批准启动
```
