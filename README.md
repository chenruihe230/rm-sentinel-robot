# RM 哨兵机器人

基于 **STM32F407VET6 + MaixCAM + Raspberry Pi 5** 的 RM 哨兵机器人工程，包含四轮差速底盘、二维云台、视觉跟随、无线遥测和后续自主导航。

## 当前进度

```text
阶段 0：总体设计冻结                  完成
阶段 1：四轮独立速度 PID              完成
阶段 2：运动学、里程计与 IMU           完成
阶段 3：底盘补测与基础通信             完成
阶段 4：云台/视觉正式融合              完成，带已知限制
阶段 5：YOLO、OLED 精简、视觉趋近     完成并收口
阶段 6：部署与稳健性优化               完成并收口
阶段 7：视觉稳健性、FPV 与手动看路     完成并收口
阶段 8：树莓派激光雷达导航             已规划，待批准
阶段 9：整机任务整合                  未开始
```

## 系统架构

```text
MaixCAM / 激光雷达 / GPS（远期）
              ↓
上位机 / Raspberry Pi 5
  视觉、展示、导航、任务决策
              ↓
HC-12 / UART / 后续高速链路
              ↓
STM32F407
  四轮 PID、运动学、IMU、云台、视觉、安全
              ↓
电机 / 编码器 / IMU / 云台 / MaixCAM
```

## 工程目录

```text
breathing/          STM32 CubeMX、HAL、Keil 工程
AI_COLLAB/          多 AI 协作、派单、规划和验收记录
TOOL/               Python 上位机、通信工具和 FPV HMI
gimbal_bench/       云台/视觉独立沙盒备份
```

## 重要文档

- [总工程总览](breathing/docs/PROJECT_OVERVIEW.md)
- [完整阶段规划](breathing/docs/PROJECT_STAGES.md)
- [阶段 1 任务单](breathing/docs/TASK_STAGE_01_PID.md)
- [协作文档索引](AI_COLLAB/README.md)
- [多 AI 当前状态](AI_COLLAB/AI_SYNC.md)
- [阶段 2 规划](AI_COLLAB/PLAN_STAGE_02.md)
- [阶段 4 正式融合规划](AI_COLLAB/PLAN_STAGE_04.md)
- [阶段 5 正式规划](AI_COLLAB/PLAN_STAGE_05.md)
- [阶段 6 正式规划](AI_COLLAB/PLAN_STAGE_06.md)
- [阶段 7 正式规划](AI_COLLAB/PLAN_STAGE_07.md)
- [阶段 8 树莓派导航规划](AI_COLLAB/PLAN_STAGE_08.md)
- [阶段 1 验收](AI_COLLAB/ACCEPTANCE/STAGE_01.md)
- [阶段 2 验收](AI_COLLAB/ACCEPTANCE/STAGE_02.md)
- [阶段 3 验收](AI_COLLAB/ACCEPTANCE/STAGE_03.md)

## 云台/视觉沙盒备份

- [云台/视觉独立沙盒工程](gimbal_bench/README.md)
- [云台硬件与实测记录](gimbal_bench/实测记录.md)
- [云台工程 CubeMX 配置](gimbal_bench/gimbal_bench.ioc)

## 当前基线

```text
MCU：STM32F407VET6
底盘：四轮独立驱动 skid-steer
轮径：0.066404 m
等效轮距：0.3703 m
编码器：1320 计数/圈
PID：1 ms，KP=0.4 / KI=2.5 / KD=0
目标轮速：±250 RPM
硬件极速：约 330 RPM
HC-12：CH002、9600 8N1、400 ms 超时
IMU：维特 10 轴，I2C2
视觉：MaixCAM，USART3 DMA，12B 帧协议
云台：双轴异步步进闭环
OLED：I2C1 400kHz，分页刷新
```

## Git 标签

```text
stage-01：四轮独立速度 PID
stage-02：运动学、里程计、IMU 与航向闭环
stage-03：HC-12 通信、遥测工具与展示层
stage-04-plan：阶段 4 融合规划与云台备份
stage-04：云台/视觉正式融合完成
stage-05：YOLO、OLED 精简与视觉自主趋近完成
stage-05-plan：阶段 5 正式规划
stage-06：部署与稳健性优化完成
stage-07：视觉稳健性、FPV 与手动看路完成
stage-08-plan：阶段 8 树莓派导航规划
```

## 安全原则

```text
硬件急停优先级最高
上电默认停车
通信超时必须停车并让云台进入安全状态
PID 输出和积分必须限幅
NO_TGT / TIMEOUT / GIMBAL_LOST 必须安全锁停
不做实体发射机构
```




