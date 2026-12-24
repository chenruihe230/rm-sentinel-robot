#ifndef __GIMBAL_H
#define __GIMBAL_H

#include "main.h"

/* ===================== Yaw 物理与换算常量（G01/G02 实测确认，严禁改动） ===================== */
#define YAW_STEPS_PER_REV       3200.0f  /* 步进 1/16 细分：3200 脉冲/圈 = 0.1125 deg/step */
#define YAW_ENC_CNT_PER_REV     4000.0f  /* TIM8 四倍频编码器：~4000 计数/圈 = 0.09 deg/cnt */
#define YAW_DEG_PER_CNT         0.09f    /* 360.0f / 4000.0f */
#define YAW_CNT_PER_STEP        1.25f    /* 4000.0f / 3200.0f：1 脉冲约对应 1.25 编码器计数 */

/* G02 W1 实测 DIR1(PA3) 映射：DIR=0 -> 逆时针(cnt 增)，DIR=1 -> 顺时针(cnt 减) */
#define YAW_DIR_CNT_INC         0U
#define YAW_DIR_CNT_DEC         1U

/* ===================== Yaw 闭环与安全参数（G02 已验证，G03B 零回归保持） ===================== */
#define YAW_TARGET_MAX_DEG      90.0f    /* 目标角限幅：±90.0 deg */
#define YAW_ARRIVE_ERR_CNT      20       /* 到位死区阈值：|err| <= 20 cnt (约 1.8 deg) */
#define YAW_LOST_ERR_CNT        100      /* 丢步判定阈值：发完预算后 |err| > 100 cnt (约 9.0 deg) -> LOST */
#define YAW_BATCH_STEPS         80U      /* 异步每批最多 80 脉冲 (@500步/秒约 160ms，与旧 25 步阻塞周期相当且防频繁切批撞 I2C) */
#define YAW_MAX_STEPS_LIMIT     1600U    /* 单次指令硬上限 <= 1600 脉冲 (半圈)，防跑飞 */
#define YAW_BUDGET_EXTRA_STEPS  120U     /* 脉冲预算余量（受 1600 硬上限钳位） */

/* ===================== Pitch 物理与换算常量（G03 W1 实测确认，严禁改动） ===================== */
#define PITCH_STEPS_PER_REV       3200.0f  /* 步进 1/16 细分：3200 脉冲/圈 = 0.1125 deg/step */
#define PITCH_ENC_CNT_PER_REV     4000.0f  /* EXTI PB0/PB1 双边沿 4 倍频：100 脉冲 -> 126 cnt，4000 cnt/圈成立 */
#define PITCH_DEG_PER_CNT         0.09f    /* 360.0f / 4000.0f */
#define PITCH_CNT_PER_STEP        1.25f    /* 4000.0f / 3200.0f：1 脉冲约对应 1.25 编码器计数 */

/* G03 实车方向校正（以摄像头朝前视角为准，抬头为正）：
 * 编码器软件解码已取反，故：DIR2=1 -> 抬头(cnt 增)，DIR2=0 -> 低头(cnt 减)
 */
#define PITCH_DIR_CNT_INC         1U
#define PITCH_DIR_CNT_DEC         0U

/* ===================== Pitch 机械限位钳位与安全参数（G03 W1/W3，G03B 零回归保持） ===================== */
/* 方向校正后实测机械限位（相对水平中位 0）：下限(低头) -1275 cnt (-114.8 deg) ~ 上限(抬头) +1265 cnt (+113.9 deg)
 * 安全钳位：[-1111 cnt, +1111 cnt] = [-100.0 deg, +100.0 deg]（距上下机械挡块各留 >=13.9 deg 余量）
 */
#define PITCH_CENTER_DEG          0.0f     /* 默认安全中位（相对上电摆好的水平中位 pitch_zero，非机械端） */
#define PITCH_MIN_CNT             (-1111)  /* 软件安全下限计数 (约 -100.0 deg，距下挡块留 13.9 deg) */
#define PITCH_MAX_CNT             (1111)   /* 软件安全上限计数 (约 +100.0 deg，距上挡块留 14.8 deg) */
#define PITCH_MIN_DEG             (-100.0f)
#define PITCH_MAX_DEG             (100.0f)
#define PITCH_ARRIVE_ERR_CNT      20       /* 到位死区阈值：|err| <= 20 cnt (约 1.8 deg) */
#define PITCH_LOST_ERR_CNT        100      /* 丢步判定阈值：发完预算后 |err| > 100 cnt -> LOST 锁死 */
#define PITCH_BATCH_STEPS         80U      /* 异步每批最多 80 脉冲（运行中 busy 期间仍每轮主循环实时查边界保护） */
#define PITCH_MAX_STEPS_LIMIT     1800U    /* 单次硬上限 <= 1800 脉冲（覆盖 -100~+100 全安全行程 1778 步并防跑飞） */
#define PITCH_BUDGET_EXTRA_STEPS  120U     /* 脉冲预算余量（受 1800 硬上限钳位） */

/* ===================== G03B TIM6/TIM7 异步脉冲与梯形加减速参数 ===================== */
/* APB1 定时器时钟 = 84MHz，PSC = 8400 - 1 = 8399 -> 计数频率 10kHz (0.1ms/tick)
 * 半周期中断翻转 STEP 引脚，1 完整脉冲 = 2 个半周期 -> 步频 f_step = 5000 / (ARR + 1) (steps/s)
 *   ARR = 49 -> 100 步/秒（软起/软停，高转矩防丢步）
 *   ARR = 10 -> 455 步/秒（首版保守巡航上限，位于 400~500 步/秒区间）
 *   ARR =  9 -> 500 步/秒（实测不丢步后可提速）
 *   ARR =  6 -> 714 步/秒（硬下限，确保 <= 800 步/秒）
 */
#define GIMBAL_PULSE_PSC          8399U    /* 84MHz / 8400 = 10kHz (0.1ms/tick) */
#define GIMBAL_PULSE_ARR_START    49U      /* 起停低速：100 步/秒 (半周期 5.0ms) */
#define GIMBAL_PULSE_ARR_FOLLOW   11U      /* 30fps 视觉流式追踪巡航：417 步/秒 (2.4ms/步，与 33ms 帧周期匹配不断流) */
#define GIMBAL_PULSE_ARR_CRUISE   9U       /* 大角度阶跃匀速上限：500 步/秒 (半周期 1.0ms) */
#define GIMBAL_PULSE_ARR_MIN_HARD 6U       /* 速度硬上限钳位：ARR >= 6 (<= 714 步/秒 < 800 步/秒) */
#define GIMBAL_PULSE_CONT_MS      15U      /* 同向批间衔接窗口 (<=15ms 继承当前速度) */

/* ===================== 云台闭环状态（Yaw / Pitch 共用） ===================== */
typedef enum
{
  GIMBAL_OK     = 0,  /* 已到位停稳 */
  GIMBAL_MOVING = 1,  /* 正在异步发脉冲逼近目标 */
  GIMBAL_LOST   = 2   /* 丢步保护：禁止继续发脉冲（保持 EN 使能防下坠） */
} Gimbal_State_t;

/* ===================== 底层驱动接口 ===================== */
void Gimbal_Init(void);                                 /* 使能 Yaw(EN1) + Pitch(EN2) 并初始化 TIM6/TIM7 脉冲通道 */
void Gimbal_Step(uint32_t steps);                       /* 兼容旧接口（闭环不再使用） */
void Gimbal_StepDir(uint8_t dir, uint32_t steps);       /* 兼容旧接口（闭环不再使用） */
void Gimbal_Pitch_StepDir(uint8_t dir, uint32_t steps); /* 兼容旧接口（闭环不再使用） */

/* ===================== G02/G03B Yaw 位置闭环接口（签名保持不变） ===================== */
void Gimbal_Yaw_ZeroInit(void);
void Gimbal_Yaw_SetTargetDeg(float deg);
Gimbal_State_t Gimbal_Yaw_Update(void);                 /* 非阻塞：TIM6 发脉冲期间直接返回 MOVING */
float Gimbal_Yaw_GetTargetDeg(void);
float Gimbal_Yaw_GetCurrDeg(void);
int32_t Gimbal_Yaw_GetErrCnt(void);
Gimbal_State_t Gimbal_Yaw_GetState(void);

/* ===================== G03/G03B Pitch 编码器与位置闭环接口（签名保持不变） ===================== */
void Gimbal_Pitch_EncInit(void);                        /* 初始化 PB0/PB1 软件 4 倍频正交解码 */
int32_t Gimbal_Pitch_GetRawCnt(void);                   /* 读取 Pitch 软件解码原始累计计数 */
void Gimbal_Pitch_ZeroInit(void);                       /* 以上电水平中位为 pitch_zero，默认停中位不动 */
void Gimbal_Pitch_SetTargetDeg(float deg);              /* 设置相对中位目标角（自动钳位到 [-100, +100] deg） */
Gimbal_State_t Gimbal_Pitch_Update(void);               /* 非阻塞：TIM7 发脉冲期间直接返回 MOVING */
float Gimbal_Pitch_GetTargetDeg(void);                  /* 获取钳位后的目标角 (deg) */
float Gimbal_Pitch_GetCurrDeg(void);                    /* 获取当前相对中位角度 (deg) */
int32_t Gimbal_Pitch_GetErrCnt(void);                   /* 获取当前偏差 err = expect_cnt - curr_cnt (cnt) */
Gimbal_State_t Gimbal_Pitch_GetState(void);             /* 获取 Pitch 闭环状态 */

/* ===================== G03B 阻塞外设避让查询（防 OLED 23ms I2C 刷屏撞上批尾） ===================== */
uint8_t Gimbal_IsSafeForBlockingIO(void);               /* 1=当前远离两轴批尾(>30ms)或两轴静止，可安全刷 OLED */

#endif
