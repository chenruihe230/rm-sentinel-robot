#include "follow.h"
#include "gimbal.h"
#include "vision.h"

/* ===================== 内部状态 ===================== */
static Follow_Info_t s_follow_info      = {0, 0, FOLLOW_STATE_TIMEOUT, 0};
static uint32_t      s_last_frame_cnt   = 0;
static uint8_t       s_was_tracking     = 0;
static uint8_t       s_safety_hold      = 0;

/* 双轴独立滞回与滤波状态（STM32 侧平滑 + 微分阻尼 + 抗单帧误框突跳） */
static uint8_t       s_filt_valid       = 0;
static float         s_filt_dx          = 0.0f;
static float         s_filt_dy          = 0.0f;
static float         s_prev_dx          = 0.0f;
static float         s_prev_dy          = 0.0f;
static uint8_t       s_glitch_cnt       = 0;
static uint8_t       s_yaw_holding      = 1;
static uint8_t       s_pitch_holding    = 1;
static uint8_t       s_yaw_wake_cnt     = 0;
static uint8_t       s_pitch_wake_cnt   = 0;

/* F05 轻量合理性抑制：连续多帧单调抬头但视觉 dy 未向中心收敛（反而维持或增大）时暂停继续抬头 */
#define FOLLOW_PITCH_UP_STREAK_MAX  12U    /* 连续 12 帧 (~400ms) 单调抬头无收敛即暂停抬头 */
#define FOLLOW_PITCH_UP_CONV_PX     4.0f   /* 判定有效收敛的最小 dy 下降量 (px) */
static uint8_t       s_pitch_up_streak  = 0;
static float         s_pitch_up_ref_dy  = 0.0f;
static uint8_t       s_pitch_inhibited  = 0;

/* S7-06 键盘手动云台看路状态（PRIMASK 临界区跨 SysTick/主循环无锁提交，Gimbal_* 仅在主循环调用） */
static volatile uint8_t s_manual_mode        = 0U;   /* 0=上电默认 YOLO 自动跟随，1=手动看路暂停视觉计算 */
static volatile uint8_t s_manual_need_init   = 0U;   /* 1=首次 op=1 需用当前云台角初始化手动基准 */
static volatile uint8_t s_manual_req_exit    = 0U;   /* 1=挂起退出手动看路请求 */
static volatile uint8_t s_manual_req_abs     = 0U;   /* 1=挂起绝对角度/回中请求 */
static volatile uint8_t s_manual_req_delta   = 0U;   /* 1=挂起相对增角微调请求 */
static volatile float   s_manual_abs_yaw     = 0.0f;
static volatile float   s_manual_abs_pitch   = 0.0f;
static volatile float   s_manual_delta_yaw   = 0.0f;
static volatile float   s_manual_delta_pitch = 0.0f;
static float            s_manual_target_yaw  = 0.0f; /* 主循环维护的当前手动目标角 (钳位 ±60°) */
static float            s_manual_target_pitch = 0.0f;/* 主循环维护的当前手动目标角 (钳位 ±45°) */

/* 内部辅助：浮点限幅与绝对值 */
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

static float Follow_AbsF(float val)
{
  return (val >= 0.0f) ? val : -val;
}

/* 复位追踪滤波器与滞回状态 */
static void Follow_ResetFilters(void)
{
  s_filt_valid                  = 0U;
  s_filt_dx                     = 0.0f;
  s_filt_dy                     = 0.0f;
  s_prev_dx                     = 0.0f;
  s_prev_dy                     = 0.0f;
  s_glitch_cnt                  = 0U;
  s_yaw_holding                 = 1U;
  s_pitch_holding               = 1U;
  s_yaw_wake_cnt                = 0U;
  s_pitch_wake_cnt              = 0U;
  s_pitch_up_streak             = 0U;
  s_pitch_up_ref_dy             = 0.0f;
  s_pitch_inhibited             = 0U;
  s_follow_info.pitch_inhibited = 0U;
}

/* 内部辅助：丢失目标/视觉超时时立即锁停当前角（不回中位、不乱转、不强行解锁 GIMBAL_LOST） */
static void Follow_StopHoldCurrent(void)
{
  Follow_ResetFilters();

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

/* 内部辅助：单轴 PD + 滞回死区 + 软着陆控制
 * 返回值：1=下发了新领跑目标，0=当前处于死区或由阻尼自然软减速着陆
 * 注意：正常进入死区时不调用 SetTargetDeg(curr_deg) 急刹，让 TIM6/7 走完末尾 5 步梯形软减速！
 */
static uint8_t Follow_UpdateAxis(float err_px,
                                 float derr_px,
                                 float sign,
                                 float kp,
                                 float kd,
                                 float max_deg,
                                 uint8_t *holding,
                                 uint8_t *wake_cnt,
                                 Gimbal_State_t state,
                                 float curr_deg,
                                 void (*set_target)(float))
{
  float abs_err = Follow_AbsF(err_px);
  float pd_deg;
  float abs_pd;
  float target;

  /* GIMBAL_LOST 硬保护：严禁强行补发 */
  if (state == GIMBAL_LOST)
  {
    *holding  = 1U;
    *wake_cnt = 0U;
    return 0U;
  }

  /* 1. 滞回死区：已停稳须连续 2 帧偏出 >18px 才唤醒；追随中进入 <=12px 软着陆进 HOLD */
  if (*holding != 0U)
  {
    if (abs_err > (float)FOLLOW_DEADZONE_OUT_PX)
    {
      (*wake_cnt)++;
      if (*wake_cnt >= 2U)
      {
        *holding  = 0U;
        *wake_cnt = 0U;
      }
      else
      {
        return 0U;
      }
    }
    else
    {
      *wake_cnt = 0U;
      return 0U;
    }
  }
  else
  {
    if (abs_err <= (float)FOLLOW_DEADZONE_PX)
    {
      *holding  = 1U;
      *wake_cnt = 0U;
      /* 软着陆关键：此处不急刹，让通道内剩余的最后几步按 5 步梯形自然柔和停稳，无机械震颤 */
      return 0U;
    }
  }

  /* 2. PD 阻尼计算：高速向中心收敛时 derr 与 err 反号，自动提前收短领跑角防过冲 */
  pd_deg = sign * (kp * err_px + kd * derr_px);
  abs_pd = Follow_AbsF(pd_deg);

  /* 若 PD 算出的需求与误差方向相反（正在强烈减速逼近中心）或小于驱动死区 1.95 deg：
   *   - 正在运动时：不续帧也不急刹，顺其自然进入 5 步梯形软减速着陆；
   *   - 已经静止时：补到最小可驱动步长 2.0 deg 确保不卡死在 13~18px 边缘。
   */
  if (((pd_deg * (sign * err_px)) <= 0.0f) || (abs_pd < FOLLOW_MIN_DRIVE_DEG))
  {
    if (state == GIMBAL_MOVING)
    {
      return 0U;
    }
    pd_deg = ((sign * err_px) >= 0.0f) ? 2.0f : -2.0f;
  }

  /* 3. 领跑限速 ±3.3 deg（~29 步 ≈ 72ms 抗丢帧不断流，且锁在 417 步/秒柔顺档）+ 保守限幅 ±60 deg */
  pd_deg = Follow_ClampF(pd_deg, -FOLLOW_MAX_STEP_DEG, FOLLOW_MAX_STEP_DEG);
  target = Follow_ClampF(curr_deg + pd_deg, -max_deg, max_deg);

  /* 若目标已被限幅贴边且与当前角差值 <= 1.8 deg，不再重复触发硬刹 */
  if (Follow_AbsF(target - curr_deg) < FOLLOW_MIN_DRIVE_DEG)
  {
    return 0U;
  }

  set_target(target);
  return 1U;
}

/* ===================== 外部接口实现 ===================== */
void Follow_Init(void)
{
  s_follow_info.dx      = 0;
  s_follow_info.dy      = 0;
  s_follow_info.state   = FOLLOW_STATE_TIMEOUT;
  s_last_frame_cnt      = 0;
  s_was_tracking        = 0;
  s_safety_hold         = 0;
  s_manual_mode         = 0U;
  s_manual_need_init    = 0U;
  s_manual_req_exit     = 0U;
  s_manual_req_abs      = 0U;
  s_manual_req_delta    = 0U;
  s_manual_abs_yaw      = 0.0f;
  s_manual_abs_pitch    = 0.0f;
  s_manual_delta_yaw    = 0.0f;
  s_manual_delta_pitch  = 0.0f;
  s_manual_target_yaw   = 0.0f;
  s_manual_target_pitch = 0.0f;
  Follow_ResetFilters();
}

/* S7-06：丢弃尚未消费的手动看路指令（急停/超时/锁存安全优先时调用） */
static void Follow_DiscardPendingManualCmds(void)
{
  uint32_t primask = __get_PRIMASK();
  __disable_irq();
  s_manual_req_abs     = 0U;
  s_manual_req_delta   = 0U;
  s_manual_delta_yaw   = 0.0f;
  s_manual_delta_pitch = 0.0f;
  if (primask == 0U)
  {
    __enable_irq();
  }
}

/* S7-06：ISR-safe 提交键盘手动云台看路指令（实际 Gimbal_*_SetTargetDeg 仅在主循环执行，零竞态） */
uint8_t Follow_SetManualTarget(uint8_t op, float yaw_deg, float pitch_deg)
{
  uint32_t primask;

  if (((yaw_deg - yaw_deg) != 0.0f) || ((pitch_deg - pitch_deg) != 0.0f))
  {
    return 0U;
  }
  if (s_safety_hold != 0U)
  {
    return 0U;
  }
  if ((Gimbal_Yaw_GetState() == GIMBAL_LOST) ||
      (Gimbal_Pitch_GetState() == GIMBAL_LOST))
  {
    return 0U;
  }

  primask = __get_PRIMASK();
  __disable_irq();
  if (op == 0U)
  {
    /* op=0：退出手动看路，平滑切回 YOLO 视觉自动跟随 */
    s_manual_mode        = 0U;
    s_manual_need_init   = 0U;
    s_manual_req_abs     = 0U;
    s_manual_req_delta   = 0U;
    s_manual_delta_yaw   = 0.0f;
    s_manual_delta_pitch = 0.0f;
    s_manual_req_exit    = 1U;
  }
  else if (op == 1U)
  {
    /* op=1：相对增角微调（以当前手动目标为基准；刚切入时由主循环用当前角初始化并钳位） */
    if (s_manual_mode == 0U)
    {
      s_manual_mode        = 1U;
      s_manual_need_init   = 1U;
      s_manual_delta_yaw   = 0.0f;
      s_manual_delta_pitch = 0.0f;
    }
    s_manual_req_exit    = 0U;
    s_manual_delta_yaw   = Follow_ClampF(s_manual_delta_yaw + yaw_deg,
                                         -(2.0f * FOLLOW_MAX_YAW_DEG),
                                         (2.0f * FOLLOW_MAX_YAW_DEG));
    s_manual_delta_pitch = Follow_ClampF(s_manual_delta_pitch + pitch_deg,
                                         -(2.0f * FOLLOW_MAX_PITCH_DEG),
                                         (2.0f * FOLLOW_MAX_PITCH_DEG));
    s_manual_req_delta   = 1U;
  }
  else if (op == 2U)
  {
    /* op=2：绝对角度 / 一键回中位 (0°,0°)，严格钳位在跟随层软限幅 ±60°/±45° 内 */
    s_manual_mode        = 1U;
    s_manual_need_init   = 0U;
    s_manual_req_exit    = 0U;
    s_manual_req_delta   = 0U;
    s_manual_delta_yaw   = 0.0f;
    s_manual_delta_pitch = 0.0f;
    s_manual_abs_yaw     = Follow_ClampF(yaw_deg,   -FOLLOW_MAX_YAW_DEG,   FOLLOW_MAX_YAW_DEG);
    s_manual_abs_pitch   = Follow_ClampF(pitch_deg, -FOLLOW_MAX_PITCH_DEG, FOLLOW_MAX_PITCH_DEG);
    s_manual_req_abs     = 1U;
  }
  else
  {
    if (primask == 0U)
    {
      __enable_irq();
    }
    return 0U;
  }
  if (primask == 0U)
  {
    __enable_irq();
  }
  return 1U;
}

void Follow_ExitManualLook(void)
{
  uint32_t primask = __get_PRIMASK();
  __disable_irq();
  if (s_manual_mode != 0U)
  {
    s_manual_mode        = 0U;
    s_manual_need_init   = 0U;
    s_manual_req_abs     = 0U;
    s_manual_req_delta   = 0U;
    s_manual_delta_yaw   = 0.0f;
    s_manual_delta_pitch = 0.0f;
    s_manual_req_exit    = 1U;
  }
  if (primask == 0U)
  {
    __enable_irq();
  }
}

uint8_t Follow_IsManualLook(void)
{
  return s_manual_mode;
}

/* F04 融合独有安全联动：CMD_STOP 急停或 400ms HC-12 超时 -> 立即锁停云台，绝不绕过 SafeHoldCurrent 续跟 */
void Follow_SetSafetyHold(uint8_t hold)
{
  uint8_t req = (hold != 0U) ? 1U : 0U;

  if (req != 0U)
  {
    Follow_DiscardPendingManualCmds();
    if (s_safety_hold == 0U)
    {
      s_safety_hold       = 1U;
      s_was_tracking      = 0U;
      Follow_ResetFilters();
      s_last_frame_cnt    = Vision_GetData()->frame_cnt;
      s_follow_info.dx    = 0;
      s_follow_info.dy    = 0;
      s_follow_info.state = FOLLOW_STATE_SAFE_HOLD;
      Gimbal_SafeHoldCurrent();
    }
  }
  else
  {
    if (s_safety_hold != 0U)
    {
      /* 恢复遥控解除急停/超时：重置滤波并对齐当前帧号，等下一帧新视觉平滑续跟，绝不猛甩 */
      s_safety_hold    = 0U;
      s_was_tracking   = 0U;
      if (s_manual_mode != 0U)
      {
        s_manual_need_init = 1U;
      }
      Follow_ResetFilters();
      s_last_frame_cnt = Vision_GetData()->frame_cnt;
    }
  }
}

void Follow_Update(void)
{
  const Vision_Data_t *v = Vision_GetData();
  float   raw_dx;
  float   raw_dy;
  float   jump_x;
  float   jump_y;
  float   alpha;
  float   ddx;
  float   ddy;
  uint8_t moved_y;
  uint8_t moved_p;
  uint8_t manual_mode;
  uint8_t req_exit;
  uint8_t req_abs;
  uint8_t req_delta;
  uint8_t need_init;
  float   abs_yaw;
  float   abs_pitch;
  float   delta_yaw;
  float   delta_pitch;
  uint32_t primask;

  /* 0. 融合最高优先级安全红线：急停(CMD_STOP) 或 400ms 超时期间禁止下发任何新目标 */
  if (s_safety_hold != 0U)
  {
    Follow_DiscardPendingManualCmds();
    s_last_frame_cnt    = v->frame_cnt;
    s_follow_info.dx    = 0;
    s_follow_info.dy    = 0;
    s_follow_info.state = FOLLOW_STATE_SAFE_HOLD;
    return;
  }

  /* 0.5 S7-06 键盘手动云台看路消费（原子取出挂起指令，仅在主循环单线程下发 Gimbal，软限幅 ±60°/±45°） */
  primask = __get_PRIMASK();
  __disable_irq();
  manual_mode          = s_manual_mode;
  req_exit             = s_manual_req_exit;
  req_abs              = s_manual_req_abs;
  req_delta            = s_manual_req_delta;
  need_init            = s_manual_need_init;
  abs_yaw              = s_manual_abs_yaw;
  abs_pitch            = s_manual_abs_pitch;
  delta_yaw            = s_manual_delta_yaw;
  delta_pitch          = s_manual_delta_pitch;
  s_manual_req_exit    = 0U;
  s_manual_req_abs     = 0U;
  s_manual_req_delta   = 0U;
  s_manual_delta_yaw   = 0.0f;
  s_manual_delta_pitch = 0.0f;
  if ((req_abs != 0U) || (req_delta != 0U))
  {
    s_manual_need_init = 0U;
  }
  if (primask == 0U)
  {
    __enable_irq();
  }

  if (req_exit != 0U)
  {
    /* 从手动看路切回 YOLO 自动跟随：重置滤波器并对齐当前帧号，平滑续跟绝不猛甩 */
    s_was_tracking   = 0U;
    Follow_ResetFilters();
    s_last_frame_cnt = v->frame_cnt;
  }

  if (manual_mode != 0U)
  {
    s_last_frame_cnt    = v->frame_cnt;
    s_was_tracking      = 0U;
    s_follow_info.dx    = 0;
    s_follow_info.dy    = 0;
    s_follow_info.state = FOLLOW_STATE_MANUAL_LOOK;

    /* 任一轴 GIMBAL_LOST 时严禁解锁或下发新目标 */
    if ((Gimbal_Yaw_GetState() == GIMBAL_LOST) ||
        (Gimbal_Pitch_GetState() == GIMBAL_LOST))
    {
      return;
    }

    if (req_abs != 0U)
    {
      s_manual_target_yaw   = Follow_ClampF(abs_yaw,   -FOLLOW_MAX_YAW_DEG,   FOLLOW_MAX_YAW_DEG);
      s_manual_target_pitch = Follow_ClampF(abs_pitch, -FOLLOW_MAX_PITCH_DEG, FOLLOW_MAX_PITCH_DEG);
      Gimbal_Yaw_SetTargetDeg(s_manual_target_yaw);
      Gimbal_Pitch_SetTargetDeg(s_manual_target_pitch);
    }
    else if (req_delta != 0U)
    {
      if (need_init != 0U)
      {
        s_manual_target_yaw   = Follow_ClampF(Gimbal_Yaw_GetCurrDeg(),   -FOLLOW_MAX_YAW_DEG,   FOLLOW_MAX_YAW_DEG);
        s_manual_target_pitch = Follow_ClampF(Gimbal_Pitch_GetCurrDeg(), -FOLLOW_MAX_PITCH_DEG, FOLLOW_MAX_PITCH_DEG);
      }
      s_manual_target_yaw   = Follow_ClampF(s_manual_target_yaw   + delta_yaw,   -FOLLOW_MAX_YAW_DEG,   FOLLOW_MAX_YAW_DEG);
      s_manual_target_pitch = Follow_ClampF(s_manual_target_pitch + delta_pitch, -FOLLOW_MAX_PITCH_DEG, FOLLOW_MAX_PITCH_DEG);
      Gimbal_Yaw_SetTargetDeg(s_manual_target_yaw);
      Gimbal_Pitch_SetTargetDeg(s_manual_target_pitch);
    }
    return;
  }

  /* 1. 视觉安全红线：断链 TIMEOUT 或无目标 NO_TGT -> 立即急停锁住当前角（不回中位） */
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

  /* 2. 仅在收到新的一帧合法视觉数据时才更新，避免主循环重复下发 */
  if (v->frame_cnt == s_last_frame_cnt)
  {
    return;
  }
  s_last_frame_cnt = v->frame_cnt;

  /* 3. 按实测装机姿态计算原始像素偏差 dx(右为正) / dy(上为正) */
#if (FOLLOW_MOUNT_VERTICAL != 0)
  raw_dx = (float)((int32_t)v->cy - (int32_t)FOLLOW_IMG_CENTER_Y);
  raw_dy = (float)((int32_t)v->cx - (int32_t)FOLLOW_IMG_CENTER_X);
#else
  raw_dx = (float)((int32_t)v->cx - (int32_t)FOLLOW_IMG_CENTER_X);
  raw_dy = (float)((int32_t)FOLLOW_IMG_CENTER_Y - (int32_t)v->cy);
#endif

  /* 4. STM32 侧抗单帧误跳 + 自适应一阶低通滤波（滤除视觉毛刺、保留快移跟手度） */
  if (s_filt_valid == 0U)
  {
    s_filt_dx    = raw_dx;
    s_filt_dy    = raw_dy;
    s_prev_dx    = raw_dx;
    s_prev_dy    = raw_dy;
    s_filt_valid = 1U;
    s_glitch_cnt = 0U;
  }
  else
  {
    jump_x = Follow_AbsF(raw_dx - s_filt_dx);
    jump_y = Follow_AbsF(raw_dy - s_filt_dy);

    if ((jump_x > FOLLOW_GLITCH_JUMP_PX) || (jump_y > FOLLOW_GLITCH_JUMP_PX))
    {
      s_glitch_cnt++;
      if (s_glitch_cnt < 2U)
      {
        /* 单帧突发大跳变（如偶发误框到背景）：忽略这一帧，绝不跟着抽搐 */
        return;
      }
      /* 连续 2 帧确认真目标已大幅移动：快速接管新位置 */
      s_filt_dx    = raw_dx;
      s_filt_dy    = raw_dy;
      s_prev_dx    = raw_dx;
      s_prev_dy    = raw_dy;
      s_glitch_cnt = 0U;
    }
    else
    {
      s_glitch_cnt = 0U;
      s_prev_dx    = s_filt_dx;
      s_prev_dy    = s_filt_dy;
      alpha        = ((jump_x >= 12.0f) || (jump_y >= 12.0f)) ? 0.85f : 0.45f;
      s_filt_dx    = alpha * raw_dx + (1.0f - alpha) * s_filt_dx;
      s_filt_dy    = alpha * raw_dy + (1.0f - alpha) * s_filt_dy;
    }
  }

  ddx = s_filt_dx - s_prev_dx;
  ddy = s_filt_dy - s_prev_dy;

  s_follow_info.dx = (int16_t)s_filt_dx;
  s_follow_info.dy = (int16_t)s_filt_dy;

  /* 5. 双轴独立 PD + 软着陆 + 滞回更新（含 F05 Pitch 连续抬头不收敛轻量合理性抑制） */
  moved_y = Follow_UpdateAxis(s_filt_dx, ddx,
                              FOLLOW_YAW_SIGN, FOLLOW_KP_YAW, FOLLOW_KD_YAW, FOLLOW_MAX_YAW_DEG,
                              &s_yaw_holding, &s_yaw_wake_cnt,
                              Gimbal_Yaw_GetState(), Gimbal_Yaw_GetCurrDeg(),
                              Gimbal_Yaw_SetTargetDeg);

  /* 目标回到中心及下方（dy <= 0）时自动解除抬头抑制 */
  if (s_filt_dy <= 0.0f)
  {
    s_pitch_up_streak = 0U;
    s_pitch_inhibited = 0U;
  }

  if ((FOLLOW_PITCH_INHIBIT_EN != 0) && (s_pitch_inhibited != 0U) && (s_filt_dy > 0.0f))
  {
    /* 已触发抬头抑制且仍要求抬头：暂停下发抬头增量，保持当前角 HOLD */
    moved_p         = 0U;
    s_pitch_holding = 1U;
  }
  else
  {
    moved_p = Follow_UpdateAxis(s_filt_dy, ddy,
                                FOLLOW_PITCH_SIGN, FOLLOW_KP_PITCH, FOLLOW_KD_PITCH, FOLLOW_MAX_PITCH_DEG,
                                &s_pitch_holding, &s_pitch_wake_cnt,
                                Gimbal_Pitch_GetState(), Gimbal_Pitch_GetCurrDeg(),
                                Gimbal_Pitch_SetTargetDeg);

    /* 仅监控连续单调抬头（dy > 0 且实际下发了抬头目标）是否带来画面收敛 */
    if ((FOLLOW_PITCH_INHIBIT_EN != 0) && (moved_p != 0U) && (s_filt_dy > 0.0f))
    {
      if (s_pitch_up_streak == 0U)
      {
        s_pitch_up_ref_dy = s_filt_dy;
        s_pitch_up_streak = 1U;
      }
      else if (s_filt_dy < (s_pitch_up_ref_dy - FOLLOW_PITCH_UP_CONV_PX))
      {
        /* 视觉误差确实在向中心收敛：刷新基准并清零异常计数 */
        s_pitch_up_ref_dy = s_filt_dy;
        s_pitch_up_streak = 1U;
      }
      else
      {
        s_pitch_up_streak++;
        if (s_pitch_up_streak >= FOLLOW_PITCH_UP_STREAK_MAX)
        {
          /* 连续 12 帧 (~400ms) 单调抬头但画面未收敛：置轻量抑制并锁停 Pitch 当前角 */
          s_pitch_inhibited = 1U;
          s_pitch_holding   = 1U;
          moved_p           = 0U;
          if (Gimbal_Pitch_GetState() != GIMBAL_LOST)
          {
            Gimbal_Pitch_SetTargetDeg(Gimbal_Pitch_GetCurrDeg());
          }
        }
      }
    }
    else
    {
      s_pitch_up_streak = 0U;
    }
  }

  s_follow_info.pitch_inhibited = s_pitch_inhibited;

  if ((moved_y != 0U) || (moved_p != 0U))
  {
    s_was_tracking      = 1U;
    s_follow_info.state = FOLLOW_STATE_FOLLOW;
  }
  else if ((s_yaw_holding != 0U) && (s_pitch_holding != 0U))
  {
    s_was_tracking      = 0U;
    s_follow_info.state = FOLLOW_STATE_HOLD;
  }
  else
  {
    /* 正在靠 PD 阻尼与 5 步梯形自然软减速着陆中 */
    s_was_tracking      = 1U;
    s_follow_info.state = FOLLOW_STATE_FOLLOW;
  }
}

const Follow_Info_t *Follow_GetInfo(void)
{
  return &s_follow_info;
}
