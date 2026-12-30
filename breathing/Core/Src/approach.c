#include "approach.h"
#include "chassis.h"
#include "control.h"
#include "imu.h"
#include "gimbal.h"
#include "vision.h"
#include "follow.h"
#include "comm_session.h"
#include "main.h"

#define APPROACH_DEG_TO_RAD  (3.14159265f / 180.0f)

/* ===================== Watch 在线标定参数（初始为实测依据之保守安全值） ===================== */
float    approachYawSign     = APPROACH_DEFAULT_YAW_SIGN;
float    approachKpYaw       = APPROACH_DEFAULT_KP_YAW;
float    approachOmegaMax    = APPROACH_DEFAULT_OMEGA_MAX;
float    approachOmegaMin    = APPROACH_DEFAULT_OMEGA_MIN;
float    approachYawDeadDeg  = APPROACH_DEFAULT_YAW_DEAD_DEG;
float    approachYawWakeDeg  = APPROACH_DEFAULT_YAW_WAKE_DEG;
float    approachYawAlignDeg = APPROACH_DEFAULT_YAW_ALIGN_DEG;
float    approachYawLoseDeg  = APPROACH_DEFAULT_YAW_LOSE_DEG;
float    approachVxCruise    = APPROACH_DEFAULT_VX_CRUISE;
float    approachVxCrawl     = APPROACH_DEFAULT_VX_CRAWL;
uint16_t approachAreaSlow    = APPROACH_DEFAULT_AREA_SLOW;
uint16_t approachAreaStop    = APPROACH_DEFAULT_AREA_STOP;
uint16_t approachAreaResume  = APPROACH_DEFAULT_AREA_RESUME;
float    approachSlewVx      = APPROACH_DEFAULT_SLEW_VX;
float    approachSlewOmega   = APPROACH_DEFAULT_SLEW_OMEGA;

/* ===================== 内部运行状态 ===================== */
static Approach_Info_t s_info;
static uint32_t        s_last_ctrl_ms   = 0U;
static uint32_t        s_no_tgt_since   = 0U;
static uint8_t         s_no_tgt_timing  = 0U;
static uint8_t         s_yaw_in_dead    = 1U;
static uint8_t         s_yaw_aligned    = 0U;
static uint8_t         s_area_arrived   = 0U;
static uint8_t         s_safety_latched = 0U;

static float Approach_AbsF(float v)
{
  return (v >= 0.0f) ? v : -v;
}

static float Approach_ClampF(float v, float lo, float hi)
{
  if (v < lo)
  {
    return lo;
  }
  if (v > hi)
  {
    return hi;
  }
  return v;
}

static float Approach_SlewF(float curr, float target, float max_step)
{
  float diff = target - curr;
  if (diff > max_step)
  {
    return curr + max_step;
  }
  if (diff < -max_step)
  {
    return curr - max_step;
  }
  return target;
}

static uint8_t Approach_IsGimbalHealthy(void)
{
  if ((Gimbal_Yaw_GetState() == GIMBAL_LOST) ||
      (Gimbal_Pitch_GetState() == GIMBAL_LOST))
  {
    return 0U;
  }
  return 1U;
}

static uint8_t Approach_IsChassisHealthy(void)
{
  if ((chassisCmdRejected != 0U) ||
      (controlCalibrationMode != 0U) ||
      (chassisTrackWidthM <= 0.0f))
  {
    return 0U;
  }
  return 1U;
}

static void Approach_RefreshTelemetrySnapshot(void)
{
  const Vision_Data_t *vd = Vision_GetData();
  float yaw_deg           = Gimbal_Yaw_GetCurrDeg();
  uint8_t tgt_ok          = ((vd->valid != 0U) &&
                             (vd->state == VISION_STATE_OK) &&
                             (vd->target_found != 0U) &&
                             (vd->area > 0U)) ? 1U : 0U;
  uint8_t imu_ok          = (IMU_IsAvailable() != 0U) ? 1U : 0U;
  uint8_t gim_ok          = Approach_IsGimbalHealthy();
  uint8_t safe_hold       = ((s_safety_latched != 0U) ||
                             (commEmergencyStopFlag != 0U) ||
                             (commTimedOutFlag != 0U)) ? 1U : 0U;

  s_info.yaw_err_deg = yaw_deg;
  s_info.yaw_err_rad = yaw_deg * APPROACH_DEG_TO_RAD;
  s_info.target_area = vd->area;
  s_info.flags       = (uint8_t)(((s_yaw_aligned != 0U) ? APPR_FLAG_YAW_ALIGNED : 0U) |
                                 ((tgt_ok != 0U) ? APPR_FLAG_TARGET_VALID : 0U) |
                                 ((imu_ok != 0U) ? APPR_FLAG_IMU_OK : 0U) |
                                 ((gim_ok != 0U) ? APPR_FLAG_GIMBAL_OK : 0U) |
                                 ((safe_hold != 0U) ? APPR_FLAG_SAFETY_HOLD : 0U));
}

static void Approach_ResetInnerLoop(void)
{
  s_no_tgt_timing       = 0U;
  s_no_tgt_since        = 0U;
  s_yaw_in_dead         = 1U;
  s_yaw_aligned         = 0U;
  s_area_arrived        = 0U;
  s_info.vx_cmd_mps     = 0.0f;
  s_info.omega_cmd_rads = 0.0f;
}

/* 统一强制安全退出动作（Codex §5.6 硬规则：严禁只清 vx/omega，必须调 ForceStop + SafeHoldCurrent） */
static void Approach_ExecuteSafetyExit(Approach_Mode_t next_mode,
                                       Approach_Fault_t fault_reason,
                                       uint8_t latch_gimbal_hold)
{
  Approach_ResetInnerLoop();
  s_info.mode  = next_mode;
  s_info.state = (fault_reason == APPR_FAULT_NONE) ? APPR_STATE_IDLE : APPR_STATE_FAULT_EXIT;
  s_info.fault = fault_reason;
  if (latch_gimbal_hold != 0U)
  {
    s_safety_latched = 1U;
  }

  Chassis_ForceStop();
  Gimbal_SafeHoldCurrent();
  Approach_RefreshTelemetrySnapshot();
}

/* 检查当前是否满足模式二运行安全前提，返回 APPR_FAULT_NONE 表示全部健康 */
static Approach_Fault_t Approach_CheckPreconditions(uint8_t is_entry_check, uint32_t now_ms)
{
  const Vision_Data_t *vd = Vision_GetData();
  float abs_yaw_deg       = Approach_AbsF(Gimbal_Yaw_GetCurrDeg());

  /* 1. 方案 A 最高优先级：急停与 HC-12 400ms 链路在线检查 */
  if (commEmergencyStopFlag != 0U)
  {
    return APPR_FAULT_CMD_STOP;
  }
  if ((commLinkActive == 0U) || (commTimedOutFlag != 0U))
  {
    return APPR_FAULT_COMM_TIMEOUT;
  }

  /* 2. 云台、IMU、底盘健康检查 */
  if (Approach_IsGimbalHealthy() == 0U)
  {
    return APPR_FAULT_GIMBAL_LOST;
  }
  if (IMU_IsAvailable() == 0U)
  {
    return APPR_FAULT_IMU_UNAVAIL;
  }
  if (Approach_IsChassisHealthy() == 0U)
  {
    return APPR_FAULT_CHASSIS_FAULT;
  }

  /* 3. 视觉超时与目标有效检查 */
  if ((vd->valid == 0U) || (vd->state == VISION_STATE_TIMEOUT))
  {
    return APPR_FAULT_VISION_TIMEOUT;
  }

  if ((vd->state != VISION_STATE_OK) || (vd->target_found == 0U) || (vd->area == 0U))
  {
    if (is_entry_check != 0U)
    {
      /* 允许人工点击进入时视觉链路在线但红牌尚未举到镜头前：原地零速待命，3.5s 内亮出目标即开追 */
      return APPR_FAULT_NONE;
    }
    if (s_no_tgt_timing == 0U)
    {
      s_no_tgt_timing = 1U;
      s_no_tgt_since  = now_ms;
    }
    else if ((uint32_t)(now_ms - s_no_tgt_since) >= APPROACH_NO_TGT_EXIT_MS)
    {
      return APPR_FAULT_NO_TGT;
    }
  }
  else
  {
    s_no_tgt_timing = 0U;

    /* 4. 角度与面积越界检查 */
    if ((vd->area < APPROACH_MIN_VALID_AREA) || (vd->area > APPROACH_MAX_VALID_AREA))
    {
      return APPR_FAULT_OUT_OF_RANGE;
    }
  }

  if (abs_yaw_deg > APPROACH_MAX_VALID_YAW_DEG)
  {
    return APPR_FAULT_OUT_OF_RANGE;
  }

  return APPR_FAULT_NONE;
}

void Approach_Init(void)
{
  s_info.mode           = APPROACH_MODE_GIMBAL_ONLY;
  s_info.state          = APPR_STATE_IDLE;
  s_info.fault          = APPR_FAULT_NONE;
  s_info.flags          = 0U;
  s_info.yaw_err_deg    = 0.0f;
  s_info.yaw_err_rad    = 0.0f;
  s_info.target_area    = 0U;
  s_info.vx_cmd_mps     = 0.0f;
  s_info.omega_cmd_rads = 0.0f;

  s_last_ctrl_ms        = HAL_GetTick();
  s_safety_latched      = 0U;
  Approach_ResetInnerLoop();
}

uint8_t Approach_RequestEnter(void)
{
  uint32_t now_ms = HAL_GetTick();
  Approach_Fault_t fault;

  /* 人工显式请求进入：先解除旧故障锁存，再做全量安全准入检查 */
  s_safety_latched = 0U;
  s_no_tgt_timing  = 0U;
  chassisCmdRejected = 0U;

  fault = Approach_CheckPreconditions(1U, now_ms);
  if (fault != APPR_FAULT_NONE)
  {
    Approach_ExecuteSafetyExit(APPROACH_MODE_GIMBAL_ONLY, fault, 1U);
    return 0U;
  }

  Approach_ResetInnerLoop();
  s_info.mode    = APPROACH_MODE_VISUAL_APPROACH;
  s_info.state   = APPR_STATE_ALIGNING;
  s_info.fault   = APPR_FAULT_NONE;
  s_last_ctrl_ms = now_ms;

  /* 进入瞬间先置零速，待下一控制节拍平滑斜率起步 */
  Chassis_SetVelocity(0.0f, 0.0f);
  Approach_RefreshTelemetrySnapshot();
  return 1U;
}

void Approach_RequestExit(void)
{
  /* 人工主动发送 0x30=0 退出趋近：立即强制双停后退回 GIMBAL_ONLY（解除锁存允许后续正常云台跟随） */
  s_safety_latched = 0U;
  Approach_ExecuteSafetyExit(APPROACH_MODE_GIMBAL_ONLY, APPR_FAULT_NONE, 0U);
}

void Approach_OnEmergencyStop(void)
{
  if ((s_info.mode == APPROACH_MODE_VISUAL_APPROACH) || (s_safety_latched == 0U))
  {
    Approach_ExecuteSafetyExit(APPROACH_MODE_GIMBAL_ONLY, APPR_FAULT_CMD_STOP, 1U);
  }
}

void Approach_OnCommTimeout(void)
{
  if (s_info.mode == APPROACH_MODE_VISUAL_APPROACH)
  {
    Approach_ExecuteSafetyExit(APPROACH_MODE_GIMBAL_ONLY, APPR_FAULT_COMM_TIMEOUT, 1U);
  }
}

void Approach_OnManualTakeover(void)
{
  if (s_info.mode == APPROACH_MODE_VISUAL_APPROACH)
  {
    /* Codex §5.6：人工接管触发立即强制双停并退出趋近，上报 MANUAL_TAKEOVER */
    Approach_ExecuteSafetyExit(APPROACH_MODE_MANUAL, APPR_FAULT_MANUAL_TAKEOVER, 1U);
  }
}

void Approach_NotifyManualCommand(void)
{
  /* 非趋近态下收到人工有效控制指令：解除趋近故障锁存并标记 MANUAL 模式 */
  if (s_info.mode != APPROACH_MODE_VISUAL_APPROACH)
  {
    s_safety_latched = 0U;
    s_info.mode      = APPROACH_MODE_MANUAL;
    if (s_info.state == APPR_STATE_FAULT_EXIT)
    {
      s_info.state = APPR_STATE_IDLE;
    }
  }
}

void Approach_Update(void)
{
  uint32_t now_ms = HAL_GetTick();
  const Vision_Data_t *vd;
  Approach_Fault_t fault;
  float dt_s;
  float yaw_deg;
  float abs_yaw_deg;
  float yaw_rad;
  float sign_dir;
  float omega_lim;
  float vx_cruise_lim;
  float vx_crawl_lim;
  float target_omega = 0.0f;
  float target_vx    = 0.0f;
  uint16_t area_slow;
  uint16_t area_stop;
  uint16_t area_resume;

  /* 非趋近模式下：仅维护显示模式（空闲且视觉跟随时显示 GIMBAL_ONLY）与遥测快照，绝不干预底盘 */
  if (s_info.mode != APPROACH_MODE_VISUAL_APPROACH)
  {
    if ((s_info.mode == APPROACH_MODE_MANUAL) &&
        (Approach_AbsF(chassisTargetVx) < 1e-4f) &&
        (Approach_AbsF(chassisTargetOmega) < 1e-4f) &&
        (chassisHeadingMode == 0U))
    {
      const Follow_Info_t *fi = Follow_GetInfo();
      if ((fi->state == FOLLOW_STATE_FOLLOW) || (fi->state == FOLLOW_STATE_HOLD))
      {
        s_info.mode = APPROACH_MODE_GIMBAL_ONLY;
      }
    }
    Approach_RefreshTelemetrySnapshot();
    return;
  }

  /* 1. 最高优先级安全退出链：每次主循环均实时检查，不等 20ms 分频 */
  fault = Approach_CheckPreconditions(0U, now_ms);
  if (fault != APPR_FAULT_NONE)
  {
    Approach_ExecuteSafetyExit(APPROACH_MODE_GIMBAL_ONLY, fault, 1U);
    return;
  }

  /* 2. 固定 20ms 控制节拍执行转向与面积趋近速度规划 */
  if ((uint32_t)(now_ms - s_last_ctrl_ms) < APPROACH_CTRL_PERIOD_MS)
  {
    Approach_RefreshTelemetrySnapshot();
    return;
  }
  dt_s = (float)(uint32_t)(now_ms - s_last_ctrl_ms) * 0.001f;
  if (dt_s > 0.10f)
  {
    dt_s = 0.10f;
  }
  s_last_ctrl_ms = now_ms;

  vd          = Vision_GetData();
  yaw_deg     = Gimbal_Yaw_GetCurrDeg();
  abs_yaw_deg = Approach_AbsF(yaw_deg);
  yaw_rad     = yaw_deg * APPROACH_DEG_TO_RAD;

  /* 硬护栏钳位在线可调参数，防止 Watch 误输越界 */
  sign_dir      = (approachYawSign >= 0.0f) ? 1.0f : -1.0f;
  omega_lim     = Approach_ClampF(approachOmegaMax, 0.0f, APPROACH_HARD_MAX_OMEGA_RADS);
  vx_cruise_lim = Approach_ClampF(approachVxCruise, 0.0f, APPROACH_HARD_MAX_VX_MPS);
  vx_crawl_lim  = Approach_ClampF(approachVxCrawl,  0.0f, vx_cruise_lim);

  area_stop   = (approachAreaStop < 200U) ? 200U : approachAreaStop;
  area_slow   = (approachAreaSlow >= area_stop) ? (uint16_t)(area_stop - 100U) : approachAreaSlow;
  area_resume = (approachAreaResume >= area_stop) ? (uint16_t)(area_stop - 200U) : approachAreaResume;

  /* 3. 短暂目标闪烁 (<250ms NO_TGT) / 面积无效时：立即停止转向与前进 */
  if ((vd->state != VISION_STATE_OK) || (vd->target_found == 0U) || (vd->area == 0U))
  {
    target_omega = 0.0f;
    target_vx    = 0.0f;
    s_info.state = APPR_STATE_ALIGNING;
  }
  else
  {
    /* 4. 转向控制（含小角度滞回死区、最小静摩擦保底、低速上限） */
    if (s_yaw_in_dead != 0U)
    {
      if (abs_yaw_deg > approachYawWakeDeg)
      {
        s_yaw_in_dead = 0U;
      }
    }
    else
    {
      if (abs_yaw_deg <= approachYawDeadDeg)
      {
        s_yaw_in_dead = 1U;
      }
    }

    if (s_yaw_in_dead != 0U)
    {
      target_omega = 0.0f;
    }
    else
    {
      float raw_w = sign_dir * approachKpYaw * yaw_rad;
      float mag_w = Approach_AbsF(raw_w);
      if ((mag_w > 0.0f) && (mag_w < approachOmegaMin))
      {
        mag_w = approachOmegaMin;
      }
      mag_w        = Approach_ClampF(mag_w, 0.0f, omega_lim);
      target_omega = (raw_w >= 0.0f) ? mag_w : -mag_w;
    }

    /* 5. 对准门控滞回：仅在 Yaw 对准后才允许前进，未对准 vx 严格为 0 */
    if (s_yaw_aligned == 0U)
    {
      if (abs_yaw_deg < approachYawAlignDeg)
      {
        s_yaw_aligned = 1U;
      }
    }
    else
    {
      if (abs_yaw_deg > approachYawLoseDeg)
      {
        s_yaw_aligned = 0U;
      }
    }

    /* 6. 面积滞回与分段趋近控制（严格 vx >= 0 禁止倒车） */
    if (s_area_arrived != 0U)
    {
      if (vd->area < area_resume)
      {
        s_area_arrived = 0U;
      }
    }
    else
    {
      if (vd->area >= area_stop)
      {
        s_area_arrived = 1U;
      }
    }

    if (s_area_arrived != 0U)
    {
      target_vx    = 0.0f;
      s_info.state = APPR_STATE_HOLD_POS;
    }
    else if (s_yaw_aligned == 0U)
    {
      target_vx    = 0.0f;
      s_info.state = APPR_STATE_ALIGNING;
    }
    else if (vd->area < area_slow)
    {
      target_vx    = vx_cruise_lim;
      s_info.state = APPR_STATE_CRUISE;
    }
    else
    {
      /* AREA_SLOW <= area < AREA_STOP：线性平滑减速靠近 */
      float span  = (float)(uint32_t)(area_stop - area_slow);
      float ratio = (span > 1.0f) ? ((float)(uint32_t)(area_stop - vd->area) / span) : 0.0f;
      ratio        = Approach_ClampF(ratio, 0.0f, 1.0f);
      target_vx    = vx_crawl_lim + (vx_cruise_lim - vx_crawl_lim) * ratio;
      s_info.state = APPR_STATE_SLOWDOWN;
    }
  }

  /* 7. 斜率限制（加减速平滑）+ 最终硬安全护栏兜底（0 <= vx <= 0.20, |omega| <= 0.50） */
  s_info.vx_cmd_mps = Approach_SlewF(s_info.vx_cmd_mps,
                                     target_vx,
                                     Approach_ClampF(approachSlewVx, 0.05f, 2.0f) * dt_s);
  s_info.omega_cmd_rads = Approach_SlewF(s_info.omega_cmd_rads,
                                         target_omega,
                                         Approach_ClampF(approachSlewOmega, 0.10f, 5.0f) * dt_s);

  /* 到位停车或未对准要求 vx=0 时若已极小则干净归零，避免微蠕动 */
  if ((target_vx <= 0.0f) && (s_info.vx_cmd_mps < 0.01f))
  {
    s_info.vx_cmd_mps = 0.0f;
  }
  if ((Approach_AbsF(target_omega) <= 1e-4f) && (Approach_AbsF(s_info.omega_cmd_rads) < 0.015f))
  {
    s_info.omega_cmd_rads = 0.0f;
  }

  s_info.vx_cmd_mps     = Approach_ClampF(s_info.vx_cmd_mps, 0.0f, APPROACH_HARD_MAX_VX_MPS);
  s_info.omega_cmd_rads = Approach_ClampF(s_info.omega_cmd_rads,
                                          -APPROACH_HARD_MAX_OMEGA_RADS,
                                          APPROACH_HARD_MAX_OMEGA_RADS);

  /* 8. 唯一底盘控制入口：走现有 1ms 差速运动学与四轮 PID */
  Chassis_SetVelocity(s_info.vx_cmd_mps, s_info.omega_cmd_rads);
  if (chassisCmdRejected != 0U)
  {
    Approach_ExecuteSafetyExit(APPROACH_MODE_GIMBAL_ONLY, APPR_FAULT_CHASSIS_FAULT, 1U);
    return;
  }

  Approach_RefreshTelemetrySnapshot();
}

Approach_Mode_t Approach_GetMode(void)
{
  return s_info.mode;
}

uint8_t Approach_IsActive(void)
{
  return (s_info.mode == APPROACH_MODE_VISUAL_APPROACH) ? 1U : 0U;
}

uint8_t Approach_IsSafetyLatched(void)
{
  return s_safety_latched;
}

const Approach_Info_t *Approach_GetInfo(void)
{
  return &s_info;
}
