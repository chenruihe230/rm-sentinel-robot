#include "gimbal.h"
#include "tim.h"

/* S6-04 W3-Step2：单步收敛至已验证双轴不丢步边界（限幅固定 ±60.0° 不变，gimbal.h 与 Pitch 安全常量零改动）
 *   回退基线：GIMBAL_PULSE_ARR_FOLLOW = 11U（417 步/秒）
 *   W3-Step1：10U（455 步/秒，+9.1%，11:53:24 编译 0 Error/0 Warning，实车丝滑通过）
 *   W3-Step2：9U （500 步/秒，+20.0%，严格 == GIMBAL_PULSE_ARR_CRUISE=9U 不突破不丢步边界）
 */
#define GIMBAL_FOLLOW_ARR_ACTIVE  9U

/* ===================== G03B 异步脉冲通道定义（TIM6=Yaw, TIM7=Pitch） ===================== */
typedef enum
{
  PULSE_PHASE_IDLE   = 0,
  PULSE_PHASE_ACCEL  = 1,
  PULSE_PHASE_CRUISE = 2,
  PULSE_PHASE_DECEL  = 3
} Gimbal_PulsePhase_t;

typedef struct
{
  TIM_HandleTypeDef  *htim;
  GPIO_TypeDef       *step_port;
  uint16_t            step_pin;
  GPIO_TypeDef       *dir_port;
  uint16_t            dir_pin;

  volatile uint8_t    busy;            /* 1=定时中断正在发本批脉冲，0=空闲 */
  volatile uint8_t    batch_done;      /* ISR 发完本批置 1，主循环 Update 消费并清 0 */
  volatile uint8_t    step_level;      /* 当前 STEP 引脚电平 (0=低, 1=高) */
  volatile uint8_t    dir;             /* 本批方向电平 (0/1) */
  volatile uint32_t   half_remain;     /* 剩余半周期计数 (= 本批步数 * 2) */
  volatile uint32_t   steps_total;     /* 本批总步数 */
  volatile uint32_t   steps_done;      /* 本批已完成完整脉冲数 */
  volatile uint32_t   rem_after_batch; /* 本批之外预计同向剩余步数（供无缝梯形减速判断） */
  volatile uint16_t   curr_arr;        /* 当前半周期 ARR */
  volatile uint16_t   target_arr;      /* 巡航目标 ARR (>= GIMBAL_PULSE_ARR_MIN_HARD) */
  volatile uint8_t    phase;           /* 梯形加减速阶段：IDLE/ACCEL/CRUISE/DECEL */

  uint8_t             last_dir;        /* 上一批方向（用于同向无缝接续速度） */
  uint8_t             has_last_dir;    /* 是否已有有效上一批方向 */
  volatile uint32_t   last_done_ms;    /* 上一批完成的 SysTick 时刻（ISR 内精确记录） */
} Gimbal_PulseChan_t;

static Gimbal_PulseChan_t s_yaw_pulse;
static Gimbal_PulseChan_t s_pitch_pulse;

/* ===================== Yaw 闭环内部状态（G02/G03B 已验证） ===================== */
static int16_t        s_yaw_zero       = 0;
static float          s_target_deg     = 0.0f;
static int32_t        s_expect_rel_cnt = 0;
static int32_t        s_curr_rel_cnt   = 0;
static int32_t        s_err_cnt        = 0;
static int32_t        s_yaw_cmd_cnt    = 0;
static uint32_t       s_steps_sent     = 0;
static uint32_t       s_step_budget    = 0;
static Gimbal_State_t s_yaw_state      = GIMBAL_OK;

/* ===================== Pitch 软件正交解码内部状态 (PB0=A, PB1=B, VCC=3.3V) ===================== */
static volatile int32_t s_pitch_raw_cnt = 0;
static volatile uint8_t s_pitch_prev_ab = 0;

/* 标准 4 倍频正交查表：(prev_ab << 2) | curr_ab，天然抗单边毛刺 */
static const int8_t s_qdec_lut[16] =
{
   0, -1, +1,  0,
  +1,  0,  0, -1,
  -1,  0,  0, +1,
   0, +1, -1,  0
};

/* ===================== Pitch 闭环内部状态（G03/G03B 已验证） ===================== */
static int32_t        s_pitch_zero       = 0;          /* 上电水平中位基准计数 */
static float          s_pitch_target_deg = 0.0f;       /* 钳位后的相对中位目标角 (deg) */
static int32_t        s_pitch_expect_cnt = 0;          /* 钳位后的相对中位期望计数 */
static int32_t        s_pitch_curr_cnt   = 0;          /* 当前相对中位计数 */
static int32_t        s_pitch_err_cnt    = 0;          /* 当前偏差：expect - curr */
static int32_t        s_pitch_cmd_cnt    = 0;          /* 上次下发目标时的编码器计数（防流式跟随掩盖丢步） */
static uint32_t       s_pitch_steps_sent = 0;          /* 本次目标已发脉冲数 */
static uint32_t       s_pitch_budget     = 0;          /* 本次目标脉冲预算上限 (<= 1800) */
static Gimbal_State_t s_pitch_state      = GIMBAL_OK;  /* 当前状态 */

/* ===================== 内部辅助函数 ===================== */

/* 读取 16 位有符号 TIM8 计数值（严禁改回无符号强转） */
static int16_t Yaw_ReadRawCnt(void)
{
  return (int16_t)(uint16_t)__HAL_TIM_GET_COUNTER(&htim8);
}

/* 四舍五入浮点转 int32_t */
static int32_t RoundToI32(float val)
{
  if (val >= 0.0f)
  {
    return (int32_t)(val + 0.5f);
  }
  return (int32_t)(val - 0.5f);
}

/* 刷新 Yaw 当前相对计数与误差 */
static void Yaw_RefreshFeedback(void)
{
  int16_t raw_cnt = Yaw_ReadRawCnt();
  s_curr_rel_cnt  = (int32_t)(int16_t)(raw_cnt - s_yaw_zero);
  s_err_cnt       = s_expect_rel_cnt - s_curr_rel_cnt;
}

/* 刷新 Pitch 当前相对中位计数与误差 */
static void Pitch_RefreshFeedback(void)
{
  int32_t raw_cnt  = s_pitch_raw_cnt;
  s_pitch_curr_cnt = raw_cnt - s_pitch_zero;
  s_pitch_err_cnt  = s_pitch_expect_cnt - s_pitch_curr_cnt;
}

/* ===================== G03B TIM6/TIM7 异步脉冲引擎 ===================== */

static void Gimbal_PulseChan_Init(Gimbal_PulseChan_t *ch,
                                  TIM_HandleTypeDef  *htim,
                                  GPIO_TypeDef       *step_port,
                                  uint16_t            step_pin,
                                  GPIO_TypeDef       *dir_port,
                                  uint16_t            dir_pin)
{
  ch->htim            = htim;
  ch->step_port       = step_port;
  ch->step_pin        = step_pin;
  ch->dir_port        = dir_port;
  ch->dir_pin         = dir_pin;
  ch->busy            = 0U;
  ch->batch_done      = 0U;
  ch->step_level      = 0U;
  ch->dir             = 0U;
  ch->half_remain     = 0U;
  ch->steps_total     = 0U;
  ch->steps_done      = 0U;
  ch->rem_after_batch = 0U;
  ch->curr_arr        = GIMBAL_PULSE_ARR_START;
  ch->target_arr      = GIMBAL_PULSE_ARR_CRUISE;
  ch->phase           = (uint8_t)PULSE_PHASE_IDLE;
  ch->last_dir        = 0U;
  ch->has_last_dir    = 0U;
  ch->last_done_ms    = 0U;

  HAL_TIM_Base_Stop_IT(ch->htim);
  __HAL_TIM_CLEAR_FLAG(ch->htim, TIM_FLAG_UPDATE);
  HAL_GPIO_WritePin(ch->step_port, ch->step_pin, GPIO_PIN_RESET);
}

/* 停止通道脉冲输出，拉低 STEP，重置起步速度，返回本批已完成的脉冲数 */
static uint32_t Gimbal_PulseChan_Stop(Gimbal_PulseChan_t *ch)
{
  uint32_t done;

  HAL_TIM_Base_Stop_IT(ch->htim);
  __HAL_TIM_CLEAR_FLAG(ch->htim, TIM_FLAG_UPDATE);
  HAL_GPIO_WritePin(ch->step_port, ch->step_pin, GPIO_PIN_RESET);

  done                = ch->steps_done;
  ch->step_level      = 0U;
  ch->half_remain     = 0U;
  ch->steps_total     = 0U;
  ch->steps_done      = 0U;
  ch->rem_after_batch = 0U;
  ch->busy            = 0U;
  ch->batch_done      = 0U;
  ch->phase           = (uint8_t)PULSE_PHASE_IDLE;
  ch->curr_arr        = GIMBAL_PULSE_ARR_START;
  ch->has_last_dir    = 0U;

  return done;
}

/* 装载本批脉冲并启动定时器（主循环调用，完全非阻塞，无 HAL_Delay） */
static void Gimbal_PulseChan_Start(Gimbal_PulseChan_t *ch,
                                   uint8_t             dir,
                                   uint32_t            steps,
                                   uint32_t            rem_after_batch,
                                   uint16_t            target_arr)
{
  uint32_t now_ms;
  uint16_t start_arr;

  if (steps == 0U)
  {
    return;
  }

  /* 速度硬上限保护：ARR 不得低于 GIMBAL_PULSE_ARR_MIN_HARD (确保 <= 800 步/秒) */
  if (target_arr < GIMBAL_PULSE_ARR_MIN_HARD)
  {
    target_arr = GIMBAL_PULSE_ARR_MIN_HARD;
  }
  if (target_arr > GIMBAL_PULSE_ARR_START)
  {
    target_arr = GIMBAL_PULSE_ARR_START;
  }

  /* 先确保定时器停止，避免装载过程中误进 ISR */
  HAL_TIM_Base_Stop_IT(ch->htim);

  /* 设置方向与初始 STEP=0（首半周期至少 0.6~5ms 后才发第一个上升沿，远超 ATD5984 200ns DIR 建立时间） */
  HAL_GPIO_WritePin(ch->dir_port, ch->dir_pin, dir ? GPIO_PIN_SET : GPIO_PIN_RESET);
  HAL_GPIO_WritePin(ch->step_port, ch->step_pin, GPIO_PIN_RESET);

  /* 同向连续衔接判定：与上一批同向且间隔 <=15ms 时继承当前 ARR，消除批间顿挫；否则软启动 */
  now_ms = HAL_GetTick();
  if ((ch->has_last_dir != 0U) &&
      (ch->last_dir == dir) &&
      ((now_ms - ch->last_done_ms) <= GIMBAL_PULSE_CONT_MS))
  {
    start_arr = ch->curr_arr;
    if (start_arr < target_arr)
    {
      start_arr = target_arr;
    }
    if (start_arr > GIMBAL_PULSE_ARR_START)
    {
      start_arr = GIMBAL_PULSE_ARR_START;
    }
  }
  else
  {
    start_arr = GIMBAL_PULSE_ARR_START;
  }

  ch->dir             = dir;
  ch->last_dir        = dir;
  ch->has_last_dir    = 1U;
  ch->step_level      = 0U;
  ch->steps_total     = steps;
  ch->steps_done      = 0U;
  ch->half_remain     = steps * 2U;
  ch->rem_after_batch = rem_after_batch;
  ch->target_arr      = target_arr;
  ch->curr_arr        = start_arr;
  ch->phase           = (start_arr > target_arr) ? (uint8_t)PULSE_PHASE_ACCEL : (uint8_t)PULSE_PHASE_CRUISE;
  ch->batch_done      = 0U;
  ch->busy            = 1U;

  /* 立即装载 PSC/ARR 到影子寄存器并清 UIF，防止启动瞬间立即误进 ISR */
  __HAL_TIM_SET_PRESCALER(ch->htim, GIMBAL_PULSE_PSC);
  __HAL_TIM_SET_AUTORELOAD(ch->htim, start_arr);
  __HAL_TIM_SET_COUNTER(ch->htim, 0U);
  ch->htim->Instance->EGR = TIM_EGR_UG;
  __HAL_TIM_CLEAR_FLAG(ch->htim, TIM_FLAG_UPDATE);

  HAL_TIM_Base_Start_IT(ch->htim);
}

/* 同向流式续帧（供 30fps 视觉连续下发目标时在线补充脉冲，不断流、不停车重起）
 * 采用 PRIMASK 保存/恢复临界区（与主工程 comm_uart.c/chassis.c 保持一致规范）
 */
static uint32_t Gimbal_PulseChan_ExtendInFlight(Gimbal_PulseChan_t *ch,
                                                uint32_t            need_steps,
                                                uint32_t            max_batch_steps,
                                                uint16_t            target_arr)
{
  uint32_t batch;
  uint32_t rem_after;
  uint32_t prev_done = 0U;
  uint32_t primask;

  if (need_steps == 0U)
  {
    return 0U;
  }

  if (target_arr < GIMBAL_PULSE_ARR_MIN_HARD)
  {
    target_arr = GIMBAL_PULSE_ARR_MIN_HARD;
  }
  if (target_arr > GIMBAL_PULSE_ARR_START)
  {
    target_arr = GIMBAL_PULSE_ARR_START;
  }

  batch     = (need_steps > max_batch_steps) ? max_batch_steps : need_steps;
  rem_after = (need_steps > batch) ? (need_steps - batch) : 0U;

  primask = __get_PRIMASK();
  __disable_irq();
  if (ch->busy != 0U)
  {
    prev_done           = ch->steps_done;
    ch->steps_done      = 0U;
    ch->steps_total     = batch;
    /* 保持高低电平奇偶不变：step_level==1 时当前上升沿已发出，补 1 个下降沿 + (batch-1) 个完整脉冲，必以低电平结束 */
    ch->half_remain     = (batch * 2U) - (uint32_t)ch->step_level;
    ch->rem_after_batch = rem_after;
    ch->target_arr      = target_arr;
  }
  if (primask == 0U)
  {
    __enable_irq();
  }

  return prev_done;
}

/* 极短 TIM6/TIM7 更新中断核心：只做翻转 STEP + 递减半周期 + 梯形改 ARR，不读编码器/不刷屏/无延时 */
static void Gimbal_PulseChan_ISR(Gimbal_PulseChan_t *ch)
{
  uint32_t total_rem_steps;
  uint16_t decel_steps;
  uint16_t arr;
  uint16_t delta;

  if (ch->busy == 0U)
  {
    HAL_TIM_Base_Stop_IT(ch->htim);
    HAL_GPIO_WritePin(ch->step_port, ch->step_pin, GPIO_PIN_RESET);
    return;
  }

  if (ch->half_remain == 0U)
  {
    HAL_TIM_Base_Stop_IT(ch->htim);
    HAL_GPIO_WritePin(ch->step_port, ch->step_pin, GPIO_PIN_RESET);
    ch->step_level   = 0U;
    ch->last_done_ms = HAL_GetTick();
    ch->busy         = 0U;
    ch->phase        = (uint8_t)PULSE_PHASE_IDLE;
    ch->batch_done   = 1U;
    return;
  }

  if (ch->step_level == 0U)
  {
    /* 前半周期：拉高 STEP（ATD5984 上升沿触发 1 步），保持当前 ARR 保证 50% 对称占空比 */
    HAL_GPIO_WritePin(ch->step_port, ch->step_pin, GPIO_PIN_SET);
    ch->step_level = 1U;
    ch->half_remain--;
  }
  else
  {
    /* 后半周期：拉低 STEP，完成 1 个完整脉冲 */
    HAL_GPIO_WritePin(ch->step_port, ch->step_pin, GPIO_PIN_RESET);
    ch->step_level = 0U;
    ch->half_remain--;
    ch->steps_done++;

    if (ch->half_remain == 0U)
    {
      /* 本批所有完整脉冲已发完：立即停定时器、记实际停机时刻、清 busy、置批完成标志 */
      HAL_TIM_Base_Stop_IT(ch->htim);
      ch->last_done_ms = HAL_GetTick();
      ch->busy         = 0U;
      ch->phase        = (uint8_t)PULSE_PHASE_IDLE;
      ch->batch_done   = 1U;
      return;
    }

    /* 5 步快速平顺梯形曲线（约 29ms 起停）：
     *   - 30fps 视觉续帧（每 33ms 续 ~22 步 @417步/秒）期间剩余步数保持 >7 > decel_steps(5)，全程零减速波动匀速滑行
     *   - 真正临近终点（剩余 <=5 步）时柔和降回 ARR_START=49 稳停
     */
    arr             = ch->curr_arr;
    total_rem_steps = (ch->half_remain >> 1) + ch->rem_after_batch;
    decel_steps     = (uint16_t)((GIMBAL_PULSE_ARR_START - arr) / 7U);

    if ((decel_steps > 0U) && (total_rem_steps <= (uint32_t)decel_steps))
    {
      /* 收尾减速段：5 步从 417/500 步/秒平滑降至 100 步/秒 */
      ch->phase = (uint8_t)PULSE_PHASE_DECEL;
      if (arr < 18U)
      {
        delta = 4U;
      }
      else if (arr < 32U)
      {
        delta = 7U;
      }
      else
      {
        delta = 16U;
      }
      if ((uint32_t)arr + (uint32_t)delta >= (uint32_t)GIMBAL_PULSE_ARR_START)
      {
        arr = GIMBAL_PULSE_ARR_START;
      }
      else
      {
        arr = (uint16_t)(arr + delta);
      }
    }
    else if (arr > ch->target_arr)
    {
      /* 起步加速段：5 步从 100 步/秒平滑升至巡航速度 (100->132->192->250->357->417/500 Hz) */
      ch->phase = (uint8_t)PULSE_PHASE_ACCEL;
      if (arr > 32U)
      {
        delta = 12U;
      }
      else if (arr > 18U)
      {
        delta = 6U;
      }
      else
      {
        delta = 3U;
      }
      if (arr <= (uint16_t)(ch->target_arr + delta))
      {
        arr = ch->target_arr;
      }
      else
      {
        arr = (uint16_t)(arr - delta);
      }
    }
    else if (arr < ch->target_arr)
    {
      /* 目标巡航降档时平滑过渡 */
      ch->phase = (uint8_t)PULSE_PHASE_CRUISE;
      arr       = ch->target_arr;
    }
    else
    {
      /* 匀速巡航段 */
      ch->phase = (uint8_t)PULSE_PHASE_CRUISE;
    }

    if (arr != ch->curr_arr)
    {
      ch->curr_arr = arr;
      __HAL_TIM_SET_AUTORELOAD(ch->htim, arr);
    }
  }
}

/* HAL 定时器更新回调：TIM6 驱动 Yaw，TIM7 驱动 Pitch（主工程未定义该回调，零冲突） */
void HAL_TIM_PeriodElapsedCallback(TIM_HandleTypeDef *htim)
{
  if (htim->Instance == TIM6)
  {
    Gimbal_PulseChan_ISR(&s_yaw_pulse);
  }
  else if (htim->Instance == TIM7)
  {
    Gimbal_PulseChan_ISR(&s_pitch_pulse);
  }
}

/* ===================== 底层驱动函数 ===================== */
void Gimbal_Init(void)
{
  HAL_GPIO_WritePin(EN1_GPIO_Port, EN1_Pin, GPIO_PIN_SET); /* Yaw(D36A 第2路) 使能 */
  HAL_GPIO_WritePin(EN2_GPIO_Port, EN2_Pin, GPIO_PIN_SET); /* Pitch(D36A 第1路) 使能，保持力矩防重力下坠 */

  /* 绑定并复位 TIM6(Yaw) / TIM7(Pitch) 异步脉冲通道，确保上电静默不发脉冲 */
  Gimbal_PulseChan_Init(&s_yaw_pulse,   &htim6, STEP1_GPIO_Port, STEP1_Pin, DIR1_GPIO_Port, DIR1_Pin);
  Gimbal_PulseChan_Init(&s_pitch_pulse, &htim7, STEP2_GPIO_Port, STEP2_Pin, DIR2_GPIO_Port, DIR2_Pin);
}

void Gimbal_Step(uint32_t steps)
{
  uint32_t x;

  for (x = 0; x < steps; x++)
  {
    HAL_GPIO_WritePin(STEP1_GPIO_Port, STEP1_Pin, GPIO_PIN_SET);
    HAL_Delay(5);
    HAL_GPIO_WritePin(STEP1_GPIO_Port, STEP1_Pin, GPIO_PIN_RESET);
    HAL_Delay(5);
  }
}

void Gimbal_StepDir(uint8_t dir, uint32_t steps)
{
  uint32_t x;

  if (steps == 0U)
  {
    return;
  }

  HAL_GPIO_WritePin(DIR1_GPIO_Port, DIR1_Pin, dir ? GPIO_PIN_SET : GPIO_PIN_RESET);
  HAL_Delay(1); /* DIR 建立时间 */

  for (x = 0; x < steps; x++)
  {
    HAL_GPIO_WritePin(STEP1_GPIO_Port, STEP1_Pin, GPIO_PIN_SET);
    HAL_Delay(2);
    HAL_GPIO_WritePin(STEP1_GPIO_Port, STEP1_Pin, GPIO_PIN_RESET);
    HAL_Delay(2);
  }
}

void Gimbal_Pitch_StepDir(uint8_t dir, uint32_t steps)
{
  uint32_t x;

  if (steps == 0U)
  {
    return;
  }

  HAL_GPIO_WritePin(DIR2_GPIO_Port, DIR2_Pin, dir ? GPIO_PIN_SET : GPIO_PIN_RESET);
  HAL_Delay(1); /* DIR 建立时间 */

  for (x = 0; x < steps; x++)
  {
    HAL_GPIO_WritePin(STEP2_GPIO_Port, STEP2_Pin, GPIO_PIN_SET);
    HAL_Delay(2);
    HAL_GPIO_WritePin(STEP2_GPIO_Port, STEP2_Pin, GPIO_PIN_RESET);
    HAL_Delay(2);
  }
}

/* ===================== Pitch EXTI 软件 4 倍频正交解码 ===================== */
void Gimbal_Pitch_EncInit(void)
{
  s_pitch_prev_ab = (uint8_t)(GPIOB->IDR & 0x03U);
  s_pitch_raw_cnt = 0;
}

int32_t Gimbal_Pitch_GetRawCnt(void)
{
  return s_pitch_raw_cnt;
}

/* 主工程未启用任何其他 EXTI，回调归属唯一、零冲突 */
void HAL_GPIO_EXTI_Callback(uint16_t GPIO_Pin)
{
  uint8_t curr_ab;
  uint8_t idx;

  if ((GPIO_Pin == GPIO_PIN_0) || (GPIO_Pin == GPIO_PIN_1))
  {
    curr_ab = (uint8_t)(GPIOB->IDR & 0x03U);
    idx     = (uint8_t)((s_pitch_prev_ab << 2) | curr_ab);
    s_pitch_raw_cnt -= (int32_t)s_qdec_lut[idx]; /* 方向校正：抬头为正(cnt 增) */
    s_pitch_prev_ab = curr_ab;
  }
}

/* ===================== Yaw 位置闭环函数（TIM6 异步非阻塞） ===================== */
void Gimbal_Yaw_ZeroInit(void)
{
  (void)Gimbal_PulseChan_Stop(&s_yaw_pulse);
  s_yaw_zero       = Yaw_ReadRawCnt();
  s_target_deg     = 0.0f;
  s_expect_rel_cnt = 0;
  s_curr_rel_cnt   = 0;
  s_err_cnt        = 0;
  s_yaw_cmd_cnt    = 0;
  s_steps_sent     = 0;
  s_step_budget    = 0;
  s_yaw_state      = GIMBAL_OK;
}

void Gimbal_Yaw_SetTargetDeg(float deg)
{
  int32_t  err_abs;
  uint32_t expect_steps;
  uint32_t prev_done;
  uint32_t allow_steps;
  uint16_t tgt_arr;
  uint8_t  new_dir;

  if (s_yaw_state == GIMBAL_LOST)
  {
    return;
  }

  if (deg > YAW_TARGET_MAX_DEG)
  {
    deg = YAW_TARGET_MAX_DEG;
  }
  else if (deg < -YAW_TARGET_MAX_DEG)
  {
    deg = -YAW_TARGET_MAX_DEG;
  }

  s_target_deg     = deg;
  s_expect_rel_cnt = RoundToI32(s_target_deg / YAW_DEG_PER_CNT);

  Yaw_RefreshFeedback();
  err_abs = (s_err_cnt >= 0) ? s_err_cnt : -s_err_cnt;

  if (err_abs <= YAW_ARRIVE_ERR_CNT)
  {
    /* 已在死区内或收到锁停指令：若正在发脉冲则立即停止 */
    if (s_yaw_pulse.busy != 0U)
    {
      (void)Gimbal_PulseChan_Stop(&s_yaw_pulse);
    }
    s_steps_sent  = 0U;
    s_step_budget = 0U;
    s_yaw_state   = GIMBAL_OK;
  }
  else
  {
    new_dir      = (s_err_cnt > 0) ? YAW_DIR_CNT_INC : YAW_DIR_CNT_DEC;
    expect_steps = (uint32_t)((float)err_abs / YAW_CNT_PER_STEP + 0.5f);
    if (expect_steps == 0U)
    {
      expect_steps = 1U;
    }
    tgt_arr = (expect_steps <= 30U) ? GIMBAL_FOLLOW_ARR_ACTIVE : GIMBAL_PULSE_ARR_CRUISE;

    /* 若正在向相反方向发脉冲，立即停掉旧批以便下一拍立刻反向软启动 */
    if ((s_yaw_pulse.busy != 0U) && (s_yaw_pulse.dir != new_dir))
    {
      (void)Gimbal_PulseChan_Stop(&s_yaw_pulse);
    }

    if (s_yaw_pulse.busy != 0U)
    {
      /* 同向正在运行：在线无缝续帧，不断流、不停车重起 */
      if (s_curr_rel_cnt != s_yaw_cmd_cnt)
      {
        s_steps_sent  = 0U;
        s_yaw_cmd_cnt = s_curr_rel_cnt;
      }
      s_step_budget = expect_steps + YAW_BUDGET_EXTRA_STEPS;
      if (s_step_budget > YAW_MAX_STEPS_LIMIT)
      {
        s_step_budget = YAW_MAX_STEPS_LIMIT;
      }

      if (s_steps_sent >= s_step_budget)
      {
        (void)Gimbal_PulseChan_Stop(&s_yaw_pulse);
        s_yaw_state = GIMBAL_LOST;
        return;
      }

      allow_steps = s_step_budget - s_steps_sent;
      if (allow_steps > expect_steps)
      {
        allow_steps = expect_steps;
      }
      prev_done = Gimbal_PulseChan_ExtendInFlight(&s_yaw_pulse, allow_steps, YAW_BATCH_STEPS, tgt_arr);
      if (s_curr_rel_cnt == s_yaw_cmd_cnt)
      {
        s_steps_sent += prev_done;
      }
    }
    else
    {
      s_steps_sent  = 0U;
      s_yaw_cmd_cnt = s_curr_rel_cnt;
      s_step_budget = expect_steps + YAW_BUDGET_EXTRA_STEPS;
      if (s_step_budget > YAW_MAX_STEPS_LIMIT)
      {
        s_step_budget = YAW_MAX_STEPS_LIMIT;
      }
    }

    s_yaw_state = GIMBAL_MOVING;
  }
}

Gimbal_State_t Gimbal_Yaw_Update(void)
{
  int32_t  err_abs;
  uint32_t need_steps;
  uint32_t remain_budget;
  uint32_t batch;
  uint32_t rem_after;
  uint16_t tgt_arr;
  uint8_t  dir;

  /* 1. 消费上一批中断完成标志并记账（last_done_ms 已在 ISR 结束瞬间精确记录） */
  if (s_yaw_pulse.batch_done != 0U)
  {
    s_steps_sent           += s_yaw_pulse.steps_done;
    s_yaw_pulse.steps_done  = 0U;
    s_yaw_pulse.batch_done  = 0U;
  }

  /* 2. 刷新编码器反馈（保持 OLED 与上层角度实时） */
  Yaw_RefreshFeedback();

  /* 3. 丢步锁死保护 */
  if (s_yaw_state == GIMBAL_LOST)
  {
    if (s_yaw_pulse.busy != 0U)
    {
      (void)Gimbal_PulseChan_Stop(&s_yaw_pulse);
    }
    return GIMBAL_LOST;
  }

  /* 4. TIM6 正在异步发本批脉冲：直接返回 MOVING，绝不阻塞主循环 */
  if (s_yaw_pulse.busy != 0U)
  {
    return GIMBAL_MOVING;
  }

  if (s_yaw_state != GIMBAL_MOVING)
  {
    return s_yaw_state;
  }

  /* 5. 通道空闲：判到位与丢步预算 */
  err_abs = (s_err_cnt >= 0) ? s_err_cnt : -s_err_cnt;

  if (err_abs <= YAW_ARRIVE_ERR_CNT)
  {
    s_yaw_state = GIMBAL_OK;
    return GIMBAL_OK;
  }

  if (s_steps_sent >= s_step_budget)
  {
    s_yaw_state = (err_abs > YAW_LOST_ERR_CNT) ? GIMBAL_LOST : GIMBAL_OK;
    return s_yaw_state;
  }

  /* 6. 计算本批步数与批后剩余步数，装载 TIM6 并立即返回 */
  need_steps = (uint32_t)((float)err_abs / YAW_CNT_PER_STEP + 0.5f);
  if (need_steps == 0U)
  {
    need_steps = 1U;
  }
  tgt_arr = (need_steps <= 30U) ? GIMBAL_FOLLOW_ARR_ACTIVE : GIMBAL_PULSE_ARR_CRUISE;

  remain_budget = s_step_budget - s_steps_sent;
  if (need_steps > remain_budget)
  {
    need_steps = remain_budget;
  }

  batch = need_steps;
  if (batch > YAW_BATCH_STEPS)
  {
    batch = YAW_BATCH_STEPS;
  }
  rem_after = (need_steps > batch) ? (need_steps - batch) : 0U;

  dir = (s_err_cnt > 0) ? YAW_DIR_CNT_INC : YAW_DIR_CNT_DEC;
  Gimbal_PulseChan_Start(&s_yaw_pulse, dir, batch, rem_after, tgt_arr);

  return GIMBAL_MOVING;
}

float Gimbal_Yaw_GetTargetDeg(void)
{
  return s_target_deg;
}

float Gimbal_Yaw_GetCurrDeg(void)
{
  return (float)s_curr_rel_cnt * YAW_DEG_PER_CNT;
}

int32_t Gimbal_Yaw_GetErrCnt(void)
{
  return s_err_cnt;
}

Gimbal_State_t Gimbal_Yaw_GetState(void)
{
  return s_yaw_state;
}

/* ===================== Pitch 位置闭环函数（TIM7 异步非阻塞 + 机械限位安全钳位） ===================== */
void Gimbal_Pitch_ZeroInit(void)
{
  (void)Gimbal_PulseChan_Stop(&s_pitch_pulse);
  Gimbal_Pitch_EncInit();
  s_pitch_zero       = s_pitch_raw_cnt; /* 上电水平中位作为基准 */
  s_pitch_target_deg = PITCH_CENTER_DEG;
  s_pitch_expect_cnt = 0;
  s_pitch_curr_cnt   = 0;
  s_pitch_err_cnt    = 0;
  s_pitch_cmd_cnt    = 0;
  s_pitch_steps_sent = 0;
  s_pitch_budget     = 0;
  s_pitch_state      = GIMBAL_OK;       /* 上电默认停中位，不发脉冲，EN2 保持使能 */
}

void Gimbal_Pitch_SetTargetDeg(float deg)
{
  int32_t  target_cnt;
  int32_t  err_abs;
  uint32_t expect_steps;
  uint32_t prev_done;
  uint32_t allow_steps;
  uint16_t tgt_arr;
  uint8_t  new_dir;

  if (s_pitch_state == GIMBAL_LOST)
  {
    return;
  }

  /* 1. 角度与计数双重安全钳位到 [PITCH_MIN_CNT, PITCH_MAX_CNT]，绝不越过机械限位 */
  if (deg > PITCH_MAX_DEG)
  {
    deg = PITCH_MAX_DEG;
  }
  else if (deg < PITCH_MIN_DEG)
  {
    deg = PITCH_MIN_DEG;
  }

  target_cnt = RoundToI32(deg / PITCH_DEG_PER_CNT);
  if (target_cnt > PITCH_MAX_CNT)
  {
    target_cnt = PITCH_MAX_CNT;
  }
  else if (target_cnt < PITCH_MIN_CNT)
  {
    target_cnt = PITCH_MIN_CNT;
  }

  s_pitch_expect_cnt = target_cnt;
  s_pitch_target_deg = (float)target_cnt * PITCH_DEG_PER_CNT;

  /* 2. 读取当前反馈并计算本次脉冲预算（硬上限 <= 1800） */
  Pitch_RefreshFeedback();
  err_abs = (s_pitch_err_cnt >= 0) ? s_pitch_err_cnt : -s_pitch_err_cnt;

  if (err_abs <= PITCH_ARRIVE_ERR_CNT)
  {
    if (s_pitch_pulse.busy != 0U)
    {
      (void)Gimbal_PulseChan_Stop(&s_pitch_pulse);
    }
    s_pitch_steps_sent = 0U;
    s_pitch_budget     = 0U;
    s_pitch_state      = GIMBAL_OK;
  }
  else
  {
    new_dir      = (s_pitch_err_cnt > 0) ? PITCH_DIR_CNT_INC : PITCH_DIR_CNT_DEC;
    expect_steps = (uint32_t)((float)err_abs / PITCH_CNT_PER_STEP + 0.5f);
    if (expect_steps == 0U)
    {
      expect_steps = 1U;
    }
    tgt_arr = (expect_steps <= 30U) ? GIMBAL_FOLLOW_ARR_ACTIVE : GIMBAL_PULSE_ARR_CRUISE;

    if ((s_pitch_pulse.busy != 0U) && (s_pitch_pulse.dir != new_dir))
    {
      (void)Gimbal_PulseChan_Stop(&s_pitch_pulse);
    }

    if (s_pitch_pulse.busy != 0U)
    {
      /* 同向正在运行：在线无缝续帧，不断流、不停车重起 */
      if (s_pitch_curr_cnt != s_pitch_cmd_cnt)
      {
        s_pitch_steps_sent = 0U;
        s_pitch_cmd_cnt    = s_pitch_curr_cnt;
      }
      s_pitch_budget = expect_steps + PITCH_BUDGET_EXTRA_STEPS;
      if (s_pitch_budget > PITCH_MAX_STEPS_LIMIT)
      {
        s_pitch_budget = PITCH_MAX_STEPS_LIMIT;
      }

      if (s_pitch_steps_sent >= s_pitch_budget)
      {
        (void)Gimbal_PulseChan_Stop(&s_pitch_pulse);
        s_pitch_state = GIMBAL_LOST;
        return;
      }

      allow_steps = s_pitch_budget - s_pitch_steps_sent;
      if (allow_steps > expect_steps)
      {
        allow_steps = expect_steps;
      }
      prev_done = Gimbal_PulseChan_ExtendInFlight(&s_pitch_pulse, allow_steps, PITCH_BATCH_STEPS, tgt_arr);
      if (s_pitch_curr_cnt == s_pitch_cmd_cnt)
      {
        s_pitch_steps_sent += prev_done;
      }
    }
    else
    {
      s_pitch_steps_sent = 0U;
      s_pitch_cmd_cnt    = s_pitch_curr_cnt;
      s_pitch_budget     = expect_steps + PITCH_BUDGET_EXTRA_STEPS;
      if (s_pitch_budget > PITCH_MAX_STEPS_LIMIT)
      {
        s_pitch_budget = PITCH_MAX_STEPS_LIMIT;
      }
    }

    s_pitch_state = GIMBAL_MOVING;
  }
}

Gimbal_State_t Gimbal_Pitch_Update(void)
{
  int32_t  err_abs;
  uint32_t need_steps;
  uint32_t remain_budget;
  uint32_t batch;
  uint32_t rem_after;
  uint16_t tgt_arr;
  uint8_t  dir;

  /* 1. 消费上一批中断完成标志并记账（last_done_ms 已在 ISR 结束瞬间精确记录） */
  if (s_pitch_pulse.batch_done != 0U)
  {
    s_pitch_steps_sent        += s_pitch_pulse.steps_done;
    s_pitch_pulse.steps_done   = 0U;
    s_pitch_pulse.batch_done   = 0U;
  }

  /* 2. 刷新 Pitch 当前反馈 */
  Pitch_RefreshFeedback();

  /* 3. 丢步保护：锁死不再发脉冲，但保持 EN2 高电平防重力下坠 */
  if (s_pitch_state == GIMBAL_LOST)
  {
    if (s_pitch_pulse.busy != 0U)
    {
      (void)Gimbal_PulseChan_Stop(&s_pitch_pulse);
    }
    return GIMBAL_LOST;
  }

  /* 4. TIM7 正在异步发脉冲期间：实时复核安全边界，正常则直接返回 MOVING */
  if (s_pitch_pulse.busy != 0U)
  {
    if (((s_pitch_curr_cnt >= PITCH_MAX_CNT) && (s_pitch_pulse.dir == PITCH_DIR_CNT_INC)) ||
        ((s_pitch_curr_cnt <= PITCH_MIN_CNT) && (s_pitch_pulse.dir == PITCH_DIR_CNT_DEC)))
    {
      s_pitch_steps_sent += Gimbal_PulseChan_Stop(&s_pitch_pulse);
      s_pitch_state       = GIMBAL_OK;
      return GIMBAL_OK;
    }
    return GIMBAL_MOVING;
  }

  if (s_pitch_state != GIMBAL_MOVING)
  {
    return s_pitch_state;
  }

  /* 5. 通道空闲：到位判定 */
  err_abs = (s_pitch_err_cnt >= 0) ? s_pitch_err_cnt : -s_pitch_err_cnt;

  if (err_abs <= PITCH_ARRIVE_ERR_CNT)
  {
    s_pitch_state = GIMBAL_OK;
    return GIMBAL_OK;
  }

  /* 6. 运行中实时边界保护：若已到安全边界且仍向越界方向走，立刻停发 */
  if (((s_pitch_curr_cnt >= PITCH_MAX_CNT) && (s_pitch_err_cnt > 0)) ||
      ((s_pitch_curr_cnt <= PITCH_MIN_CNT) && (s_pitch_err_cnt < 0)))
  {
    s_pitch_state = GIMBAL_OK;
    return GIMBAL_OK;
  }

  /* 7. 预算耗尽检测（丢步保护） */
  if (s_pitch_steps_sent >= s_pitch_budget)
  {
    s_pitch_state = (err_abs > PITCH_LOST_ERR_CNT) ? GIMBAL_LOST : GIMBAL_OK;
    return s_pitch_state;
  }

  /* 8. 换算所需步数并装载 TIM7 异步发小批，立即返回 */
  need_steps = (uint32_t)((float)err_abs / PITCH_CNT_PER_STEP + 0.5f);
  if (need_steps == 0U)
  {
    need_steps = 1U;
  }
  tgt_arr = (need_steps <= 30U) ? GIMBAL_FOLLOW_ARR_ACTIVE : GIMBAL_PULSE_ARR_CRUISE;

  remain_budget = s_pitch_budget - s_pitch_steps_sent;
  if (need_steps > remain_budget)
  {
    need_steps = remain_budget;
  }

  batch = need_steps;
  if (batch > PITCH_BATCH_STEPS)
  {
    batch = PITCH_BATCH_STEPS;
  }
  rem_after = (need_steps > batch) ? (need_steps - batch) : 0U;

  /* 方向映射（已校正）：DIR2=1 抬头(cnt 增)，DIR2=0 低头(cnt 减) */
  dir = (s_pitch_err_cnt > 0) ? PITCH_DIR_CNT_INC : PITCH_DIR_CNT_DEC;
  Gimbal_PulseChan_Start(&s_pitch_pulse, dir, batch, rem_after, tgt_arr);

  return GIMBAL_MOVING;
}

float Gimbal_Pitch_GetTargetDeg(void)
{
  return s_pitch_target_deg;
}

float Gimbal_Pitch_GetCurrDeg(void)
{
  return (float)s_pitch_curr_cnt * PITCH_DEG_PER_CNT;
}

int32_t Gimbal_Pitch_GetErrCnt(void)
{
  return s_pitch_err_cnt;
}

Gimbal_State_t Gimbal_Pitch_GetState(void)
{
  return s_pitch_state;
}

/* 急停/400ms 断链安全停位：立即停发双轴脉冲并锁停当前角，EN1/EN2 保持高电平，不强行解锁 LOST */
void Gimbal_SafeHoldCurrent(void)
{
  Yaw_RefreshFeedback();
  Pitch_RefreshFeedback();

  if (s_yaw_state != GIMBAL_LOST)
  {
    (void)Gimbal_PulseChan_Stop(&s_yaw_pulse);
    s_expect_rel_cnt = s_curr_rel_cnt;
    s_target_deg     = (float)s_curr_rel_cnt * YAW_DEG_PER_CNT;
    s_err_cnt        = 0;
    s_steps_sent     = 0U;
    s_step_budget    = 0U;
    s_yaw_state      = GIMBAL_OK;
  }

  if (s_pitch_state != GIMBAL_LOST)
  {
    (void)Gimbal_PulseChan_Stop(&s_pitch_pulse);
    s_pitch_expect_cnt = s_pitch_curr_cnt;
    s_pitch_target_deg = (float)s_pitch_curr_cnt * PITCH_DEG_PER_CNT;
    s_pitch_err_cnt    = 0;
    s_pitch_steps_sent = 0U;
    s_pitch_budget     = 0U;
    s_pitch_state      = GIMBAL_OK;
  }
}

/* 查询单通道是否远离批尾：静止返回 1，运行中仅当剩余时间 >30ms (300 ticks @0.1ms) 返回 1 */
static uint8_t Gimbal_PulseChan_SafeForIO(const Gimbal_PulseChan_t *ch, Gimbal_State_t st)
{
  uint32_t rem_ticks;

  if (ch->busy == 0U)
  {
    /* 若主循环即将启下一批 (MOVING) 则暂缓刷屏，等启完批再刷；已停稳 (OK/LOST) 可直接刷 */
    return (st == GIMBAL_MOVING) ? 0U : 1U;
  }

  rem_ticks = ch->half_remain * ((uint32_t)ch->curr_arr + 1U);
  return (rem_ticks > 300U) ? 1U : 0U;
}

uint8_t Gimbal_IsSafeForBlockingIO(void)
{
  if (Gimbal_PulseChan_SafeForIO(&s_yaw_pulse, s_yaw_state) == 0U)
  {
    return 0U;
  }
  if (Gimbal_PulseChan_SafeForIO(&s_pitch_pulse, s_pitch_state) == 0U)
  {
    return 0U;
  }
  return 1U;
}
