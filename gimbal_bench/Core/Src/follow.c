#include "follow.h"
#include "gimbal.h"
#include "vision.h"

/* ===================== 内部状态 ===================== */
static Follow_Info_t s_follow_info    = {0, 0, FOLLOW_STATE_TIMEOUT};
static uint32_t      s_last_frame_cnt = 0;
static uint8_t       s_was_tracking   = 0;

/* 内部辅助：浮点限幅 */
static float Follow_ClampF(float val, float min_v, float max_v)
{
  if (val > max_v)
  {
    return max_v;
  }
  if (val < min_v)
  {
    return min_v;
  }
  return val;
}

/* 内部辅助：绝对值 */
static int16_t Follow_AbsI16(int16_t v)
{
  return (v >= 0) ? v : (int16_t)(-v);
}

/* 内部辅助：丢失目标/超时时立刻锁停在当前角（不回中位、不乱转、不强行解锁 GIMBAL_LOST） */
static void Follow_StopHoldCurrent(void)
{
  if (s_was_tracking != 0U)
  {
    s_was_tracking = 0U;
    if (Gimbal_Yaw_GetState() != GIMBAL_LOST)
    {
      Gimbal_Yaw_SetTargetDeg(Gimbal_Yaw_GetCurrDeg());
    }
    if (Gimbal_Pitch_GetState() != GIMBAL_LOST)
    {
      Gimbal_Pitch_SetTargetDeg(Gimbal_Pitch_GetCurrDeg());
    }
  }
}

/* ===================== 外部接口实现 ===================== */
void Follow_Init(void)
{
  s_follow_info.dx    = 0;
  s_follow_info.dy    = 0;
  s_follow_info.state = FOLLOW_STATE_TIMEOUT;
  s_last_frame_cnt    = 0;
  s_was_tracking      = 0;
}

void Follow_Update(void)
{
  const Vision_Data_t *v = Vision_GetData();
  int16_t dx;
  int16_t dy;
  float   delta_yaw;
  float   delta_pitch;
  float   target_yaw;
  float   target_pitch;
  uint8_t moved = 0U;

  /* 1. W3 安全红线：断链 TIMEOUT 或无目标 NO_TGT -> 立即停止下发并保持当前位 */
  if ((v->valid == 0U) || (v->state == VISION_STATE_TIMEOUT))
  {
    s_follow_info.dx    = 0;
    s_follow_info.dy    = 0;
    s_follow_info.state = FOLLOW_STATE_TIMEOUT;
    Follow_StopHoldCurrent();
    return;
  }

  if ((v->state != VISION_STATE_OK) || (v->target_found == 0U))
  {
    s_follow_info.dx    = 0;
    s_follow_info.dy    = 0;
    s_follow_info.state = FOLLOW_STATE_NO_TGT;
    Follow_StopHoldCurrent();
    return;
  }

  /* 2. 仅在收到新的一帧合法视觉数据时才重新计算目标角，避免主循环重复下发 */
  if (v->frame_cnt == s_last_frame_cnt)
  {
    return;
  }
  s_last_frame_cnt = v->frame_cnt;

  /* 3. 按 W1 实测装机姿态计算水平偏差 dx(右为正) 与垂直偏差 dy(上为正) */
#if (FOLLOW_MOUNT_VERTICAL != 0)
  /* 竖屏安装：往右 cy 增 -> dx 控 Yaw；往上 cx 增 -> dy 控 Pitch */
  dx = (int16_t)((int32_t)v->cy - (int32_t)FOLLOW_IMG_CENTER_Y);
  dy = (int16_t)((int32_t)v->cx - (int32_t)FOLLOW_IMG_CENTER_X);
#else
  /* 横屏安装：往右 cx 增 -> dx 控 Yaw；往上 cy 减 -> dy 控 Pitch */
  dx = (int16_t)((int32_t)v->cx - (int32_t)FOLLOW_IMG_CENTER_X);
  dy = (int16_t)((int32_t)FOLLOW_IMG_CENTER_Y - (int32_t)v->cy);
#endif
  s_follow_info.dx = dx;
  s_follow_info.dy = dy;

  /* 4. 死区判定：|dx| <= 10 且 |dy| <= 10 -> HOLD 稳住不下发新目标 */
  if ((Follow_AbsI16(dx) <= FOLLOW_DEADZONE_PX) &&
      (Follow_AbsI16(dy) <= FOLLOW_DEADZONE_PX))
  {
    s_follow_info.state = FOLLOW_STATE_HOLD;
    Follow_StopHoldCurrent();
    return;
  }

  /* 5. Yaw 轴增量比例计算 + 限速 ±3°/帧 + 限幅 ±60°（GIMBAL_LOST 时严禁强行补发） */
  if ((Follow_AbsI16(dx) > FOLLOW_DEADZONE_PX) &&
      (Gimbal_Yaw_GetState() != GIMBAL_LOST))
  {
    delta_yaw  = FOLLOW_YAW_SIGN * (float)dx * FOLLOW_KP_YAW;
    delta_yaw  = Follow_ClampF(delta_yaw, -FOLLOW_MAX_STEP_DEG, FOLLOW_MAX_STEP_DEG);
    target_yaw = Follow_ClampF(Gimbal_Yaw_GetCurrDeg() + delta_yaw,
                               -FOLLOW_MAX_YAW_DEG, FOLLOW_MAX_YAW_DEG);
    Gimbal_Yaw_SetTargetDeg(target_yaw);
    moved = 1U;
  }

  /* 6. Pitch 轴增量比例计算 + 限速 ±3°/帧 + 限幅 ±60°（GIMBAL_LOST 时严禁强行补发） */
  if ((Follow_AbsI16(dy) > FOLLOW_DEADZONE_PX) &&
      (Gimbal_Pitch_GetState() != GIMBAL_LOST))
  {
    delta_pitch  = FOLLOW_PITCH_SIGN * (float)dy * FOLLOW_KP_PITCH;
    delta_pitch  = Follow_ClampF(delta_pitch, -FOLLOW_MAX_STEP_DEG, FOLLOW_MAX_STEP_DEG);
    target_pitch = Follow_ClampF(Gimbal_Pitch_GetCurrDeg() + delta_pitch,
                                 -FOLLOW_MAX_PITCH_DEG, FOLLOW_MAX_PITCH_DEG);
    Gimbal_Pitch_SetTargetDeg(target_pitch);
    moved = 1U;
  }

  if (moved != 0U)
  {
    s_was_tracking      = 1U;
    s_follow_info.state = FOLLOW_STATE_FOLLOW;
  }
  else
  {
    s_follow_info.state = FOLLOW_STATE_HOLD;
  }
}

const Follow_Info_t *Follow_GetInfo(void)
{
  return &s_follow_info;
}
