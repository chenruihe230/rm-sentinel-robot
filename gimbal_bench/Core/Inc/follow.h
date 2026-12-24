#ifndef __FOLLOW_H
#define __FOLLOW_H

#include "main.h"

/* ===================== 图像中心与死区 ===================== */
#define FOLLOW_IMG_CENTER_X     160      /* 320x240 画面水平中心 X */
#define FOLLOW_IMG_CENTER_Y     120      /* 320x240 画面垂直中心 Y */
#define FOLLOW_DEADZONE_PX      10       /* |dx|<=10 且 |dy|<=10 进死区不下发新目标，防中心抖动 */

/* ===================== W1 实车装机方向标定（竖屏 90° 安装） ===================== */
/* 实测装机姿态：MaixCAM Pro 竖屏固定，镜头朝前
 *   - 物体往右移 -> cy 增加（故水平偏差 dx = cy - 120，右为正；Yaw 需顺时针减角 -> SIGN = -1.0f）
 *   - 物体往上移 -> cx 增加（故垂直偏差 dy = cx - 160，上为正；Pitch 需抬头增角 -> SIGN = +1.0f）
 * 若以后改回横屏安装，将 FOLLOW_MOUNT_VERTICAL 改为 0 并重标方向符号即可。
 */
#define FOLLOW_MOUNT_VERTICAL   1
#define FOLLOW_YAW_SIGN         (-1.0f)
#define FOLLOW_PITCH_SIGN       (1.0f)

/* ===================== W2/W3 跟随增益与保守安全边界 ===================== */
#define FOLLOW_KP_YAW           0.22f    /* Yaw 比例增益 (deg/px，11px*0.22=2.42 deg > 1.8 deg 驱动死区且不超调) */
#define FOLLOW_KP_PITCH         0.22f    /* Pitch 比例增益 (deg/px) */
#define FOLLOW_MAX_YAW_DEG      60.0f    /* 跟随层 Yaw 限幅 ±60 deg（比驱动层 ±90 deg 更保守） */
#define FOLLOW_MAX_PITCH_DEG    60.0f    /* 跟随层 Pitch 限幅 ±60 deg（比驱动层 ±100 deg 更保守） */
#define FOLLOW_MAX_STEP_DEG     2.5f     /* 每帧最大目标角步长 2.5 deg (22 步 <= 25 步单批上限，单拍发完防阻塞) */

/* ===================== 跟随状态机 ===================== */
typedef enum
{
  FOLLOW_STATE_TIMEOUT = 0,  /* 视觉断链超时 (>500ms)，保持当前位不动 */
  FOLLOW_STATE_NO_TGT  = 1,  /* 视觉链路正常但无目标 (area==0)，保持当前位不动 */
  FOLLOW_STATE_HOLD    = 2,  /* 目标已收敛在 ±10px 中心死区内，稳住不动 */
  FOLLOW_STATE_FOLLOW  = 3   /* 目标偏出死区，双轴正在收敛跟随 */
} Follow_State_t;

/* ===================== 跟随只读状态快照（供 OLED 显示与验收） ===================== */
typedef struct
{
  int16_t        dx;         /* cx - 160 (右为正) */
  int16_t        dy;         /* 120 - cy (按协议定义，当前装机上移 cy 增 -> dy 为负) */
  Follow_State_t state;      /* TIMEOUT / NO_TGT / HOLD / FOLLOW */
} Follow_Info_t;

/* ===================== 外部接口 ===================== */
void Follow_Init(void);
void Follow_Update(void);                   /* 主循环调用：仅按新视觉帧算目标、限幅限速、保护 LOST */
const Follow_Info_t *Follow_GetInfo(void);

#endif
