#ifndef __FOLLOW_H
#define __FOLLOW_H

#include "main.h"

/* ===================== 图像中心与滞回死区（柔顺软着陆 + 停稳不抖） ===================== */
#define FOLLOW_IMG_CENTER_X     160      /* 320x240 画面水平中心 X */
#define FOLLOW_IMG_CENTER_Y     120      /* 320x240 画面垂直中心 Y */
#define FOLLOW_DEADZONE_PX      12       /* 进入死区软着陆阈值：|err| <= 12px 进 HOLD，不急刹靠 5 步减速自然停稳 */
#define FOLLOW_DEADZONE_OUT_PX  18       /* 离开死区重启阈值：HOLD 后须连续 2 帧 |err| > 18px 才再启动 */

/* ===================== W1 实车装机方向标定（竖屏 90° 安装） ===================== */
/* 实测装机姿态：MaixCAM Pro 竖屏固定，镜头朝小车正前方
 *   - 物体往右移 -> cy 增加（水平偏差 dx = cy - 120，右为正；Yaw 需顺时针减角 -> SIGN = -1.0f）
 *   - 物体往上移 -> cx 增加（垂直偏差 dy = cx - 160，上为正；Pitch 需抬头增角 -> SIGN = +1.0f）
 */
#define FOLLOW_MOUNT_VERTICAL   1
#define FOLLOW_YAW_SIGN         (-1.0f)
#define FOLLOW_PITCH_SIGN       (1.0f)

/* ===================== F04 丝滑 PD + 抗断流 + 防毛刺控制参数 ===================== */
/* 设计依据（严格匹配 gimbal.c 底层参数，不改动 gimbal.c/.h）：
 *   1. FOLLOW_MAX_STEP_DEG = 3.3f -> 约 29~30 步（恰好 <= gimbal.c 的 30 步阈值，稳定锁在
 *      ARR_FOLLOW=417 步/秒不切档），单帧缓冲寿命约 72ms > 2 个 33ms 视觉周期，偶发丢 1 帧也不断流！
 *   2. KP=0.16 + KD=0.08 速度阻尼：高速逼近中心时提前收短目标余量，让 TIM6/7 自动走完 5 步梯形
 *      软减速停稳，彻底消除硬急刹带来的支架回弹抖动与过冲震荡。
 *   3. MIN_DRIVE_DEG = 1.95f（> 驱动层 20 cnt = 1.80 deg 死区）：避免下发 <1.8 deg 触发硬刹。
 */
/* S6-03 W2-Step1 中心慢摆治理（单变量：PD 比例增益与微分阻尼，回退基线 KP=0.16f / KD=0.08f）：
 *   40fps(25ms) + ~60ms 视觉滞后下，原 KP=0.16/KD=0.08 在 ±19px 唤醒即下发 3.04° 领跑余量且阻尼不足，
 *   进 ±12px 死区后滑行冲穿对侧 ±18px 形成极限环（实测 Y:1~7°、P:1~10°）。
 *   降 KP=0.10 + 提 KD=0.22：大偏差(>=33px)仍顶满 3.3° 不降速，小偏差/逼近中心时提前收油软着陆。
 */
#define FOLLOW_KP_YAW           0.10f    /* Yaw 比例增益 (deg/px)，S6-03 W2-Step1（原 0.16f） */
#define FOLLOW_KP_PITCH         0.10f    /* Pitch 比例增益 (deg/px)，S6-03 W2-Step1（原 0.16f） */
#define FOLLOW_KD_YAW           0.22f    /* Yaw 微分阻尼 (deg/(px/frame))，S6-03 W2-Step1（原 0.08f） */
#define FOLLOW_KD_PITCH         0.22f    /* Pitch 微分阻尼 (deg/(px/frame))，S6-03 W2-Step1（原 0.08f） */
#define FOLLOW_MIN_DRIVE_DEG    1.95f    /* 有效续流最小角（>1.80 deg 驱动死区，低于此值顺其自然软减速） */
#define FOLLOW_MAX_STEP_DEG     3.3f     /* 单帧最大领跑角（~29 步 ≈ 72ms 抗丢帧不断流，仍温和防猛甩） */
#define FOLLOW_MAX_YAW_DEG      60.0f    /* 跟随层 Yaw 保守限幅 ±60 deg（驱动层 ±90 deg 兜底） */
#define FOLLOW_MAX_PITCH_DEG    45.0f    /* 跟随层 Pitch 保守限幅 ±45 deg（S6-04 人类指令收紧，原 60.0f；驱动层 ±100 deg 兜底不变） */
#define FOLLOW_GLITCH_JUMP_PX   75.0f    /* STM32 侧抗单帧跳变门槛：单帧突跳 >75px 需连续 2 帧确认 */
#define FOLLOW_PITCH_INHIBIT_EN 0        /* S5-02B：YOLO 下 38fps 时序失配且 L3 未复现，编译期禁用 F05 抬头抑制（保留代码便于回滚） */

/* ===================== 跟随状态机 ===================== */
typedef enum
{
  FOLLOW_STATE_TIMEOUT   = 0,  /* 视觉断链超时 (>500ms)，立即锁停当前位 */
  FOLLOW_STATE_NO_TGT    = 1,  /* 视觉链路正常但无目标 (area==0)，立即锁停当前位 */
  FOLLOW_STATE_HOLD      = 2,  /* 双轴均已收敛在中心滞回死区内，软着陆停稳 */
  FOLLOW_STATE_FOLLOW      = 3,  /* 目标偏出死区，双轴正在丝滑追踪 */
  FOLLOW_STATE_SAFE_HOLD   = 4,  /* 融合安全锁停：CMD_STOP 急停或 >400ms HC-12 超时，禁止续跟 */
  FOLLOW_STATE_MANUAL_LOOK = 5   /* S7-06 键盘手动云台看路：暂停 YOLO 目标计算，保留底层闭环与 LOST 保护 */
} Follow_State_t;

/* ===================== 跟随只读状态快照（供 OLED 显示与验收） ===================== */
typedef struct
{
  int16_t        dx;              /* 水平像素偏差（右为正） */
  int16_t        dy;              /* 垂直像素偏差（上为正） */
  Follow_State_t state;           /* TIMEOUT / NO_TGT / HOLD / FOLLOW / SAFE_HOLD */
  uint8_t        pitch_inhibited; /* F05 轻量合理性抑制：1=连续抬头但画面未收敛，已暂停继续抬头 */
} Follow_Info_t;

/* ===================== 外部接口 ===================== */
void Follow_Init(void);
void Follow_SetSafetyHold(uint8_t hold);   /* F04 融合安全门控：1=急停/超时立即锁停禁止续跟，0=解除 */
void Follow_Update(void);                  /* 主循环调用：抗跳变滤波 + PD 软着陆 + 滞回防抖 + 保护 LOST */
const Follow_Info_t *Follow_GetInfo(void);

/* S7-06 键盘手动云台看路接口（ISR-safe 提交，主循环统一钳位 ±60°/±45° 后下发 Gimbal） */
uint8_t Follow_SetManualTarget(uint8_t op, float yaw_deg, float pitch_deg); /* op: 0=切回自动, 1=相对增角, 2=绝对角度 */
void    Follow_ExitManualLook(void);                                        /* 退出手动看路并恢复 YOLO 自动跟随 */
uint8_t Follow_IsManualLook(void);                                          /* 1=当前处于手动看路模式，0=自动跟随 */

#endif
