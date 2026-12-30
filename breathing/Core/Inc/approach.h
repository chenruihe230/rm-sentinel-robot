#ifndef __APPROACH_H
#define __APPROACH_H

#ifdef __cplusplus
extern "C" {
#endif

/*
 * 阶段 5（S5-04）模式二「视觉自主趋近」状态机、转向/面积控制与内建强制安全退出链
 *
 * 硬红线（Codex PLAN_STAGE_05.md §五）：
 *   1. 唯一底盘入口：Chassis_SetVelocity(vx, omega) -> 1ms 差速运动学 -> 四轮 PID；
 *      严禁直接改写 PWM、严禁绕过四轮 PID、严禁让 HC-12 进入趋近控制内环。
 *   2. 首版硬安全护栏：0.0f <= vx <= 0.20f m/s（严格禁止倒车），|omega| <= 0.50f rad/s。
 *   3. 强制安全退出链（任一触发立即执行）：
 *      Chassis_ForceStop() + Gimbal_SafeHoldCurrent() + 退出 MODE_VISUAL_APPROACH + 锁存故障码；
 *      安全锁停期间 Follow_Update() 同步禁止续跟，方案 A（CMD_STOP / 400ms）保持最高优先级。
 *   4. 上电默认 APPROACH_MODE_GIMBAL_ONLY（不趋近），退出后绝不自动重进，仅人工 0x30=1 可启用。
 */

#include <stdint.h>

/* ===================== 硬安全上限护栏（不可超越，支持编译期一键切换默认/候选版） ===================== */
/* S6-06 W3 编译期候选开关（默认 0.20/0.50 完整保留在 #else 与备份 s6-05-default-guardrail 中）：
 *   0 = 默认冻结硬护栏（0 <= vx <= 0.20 m/s, |omega| <= 0.50 rad/s，严格禁倒车）
 *   1 = 人类单独批准的第一步候选版（0 <= vx <= 0.25 m/s, |omega| <= 0.65 rad/s，严格禁倒车，斜率不变）
 *   一键回退：将本宏改为 0 重编，或直接烧录 backups\s6-05-default-020-050\breathing_s6_05_default_020_050.hex
 */
#ifndef APPROACH_GUARDRAIL_CANDIDATE_EN
#define APPROACH_GUARDRAIL_CANDIDATE_EN 1
#endif

#if (APPROACH_GUARDRAIL_CANDIDATE_EN != 0)
#define APPROACH_HARD_MAX_VX_MPS        0.25f   /* S6-06 W3 候选第一步纵向线速度硬上限 (m/s)，严格 vx >= 0 禁倒车 */
#define APPROACH_HARD_MAX_OMEGA_RADS    0.65f   /* S6-06 W3 候选第一步转向角速度硬上限 (rad/s) */
#else
#define APPROACH_HARD_MAX_VX_MPS        0.20f   /* 首版默认纵向线速度硬上限 (m/s)，严格 vx >= 0 禁倒车 */
#define APPROACH_HARD_MAX_OMEGA_RADS    0.50f   /* 首版默认转向角速度硬上限 (rad/s) */
#endif
#define APPROACH_CTRL_PERIOD_MS         20U     /* 车端本地趋近控制周期 20ms (50Hz) */

/* ===================== 实车空旷地面标定参数（Watch 可在线微调，受硬上限护栏约束） ===================== */
/* 实车标定依据（12-29 空旷地面两轮实测）：
 *   1. 首轮保守值 (vx=0.14, omega=0.38, Kp=0.75, slew_vx=0.30, area=3500/6500) 验证转向符号 +1 正确，
 *      但地面轮阻下响应与速度偏慢、停车偏远；
 *   2. 二轮按 S5-04 硬护栏上限调优：vx 提至 0.20 m/s、omega 提至 0.50 rad/s、Kp=1.35、最小转向保底
 *      0.14 rad/s 克服地面摩擦、加速度斜率提至 0.80 m/s^2 / 3.00 rad/s^2 提升响应，面积阈值上调至
 *      6000/11000（滞回 8800）拉近安全停车距离约 25%。
 */
#define APPROACH_DEFAULT_YAW_SIGN       (1.0f)  /* +1: 实车标定确认——云台左偏(+deg)->底盘左转(+omega) */
#define APPROACH_DEFAULT_KP_YAW         1.35f   /* 转向比例增益 (rad/s per rad) */
#define APPROACH_DEFAULT_OMEGA_MAX      APPROACH_HARD_MAX_OMEGA_RADS /* 转向角速度工作上限（跟随当前硬护栏：默认 0.50 / 候选 0.65 rad/s） */
#define APPROACH_DEFAULT_OMEGA_MIN      0.14f   /* 克服地面轮阻最小有效转向角速度 (rad/s) */
#define APPROACH_DEFAULT_YAW_DEAD_DEG   6.0f    /* 转向进入死区阈值 (deg)，S6-05 优化（原 3.5f，严格 Wake > Dead） */
#define APPROACH_DEFAULT_YAW_WAKE_DEG   9.0f    /* 转向离开死区滞回阈值 (deg)，S6-05 优化（原 5.5f，减少轻微晃动微调） */
#define APPROACH_DEFAULT_YAW_ALIGN_DEG  18.0f   /* 允许前进的最大 Yaw 未对准角 (deg)，未对准 vx=0 */
#define APPROACH_DEFAULT_YAW_LOSE_DEG   24.0f   /* 前进中退回纯转向对准的滞回角 (deg) */

#define APPROACH_DEFAULT_VX_CRUISE      APPROACH_HARD_MAX_VX_MPS     /* 远距趋近巡航速度（跟随当前硬护栏：默认 0.20 / 候选 0.25 m/s，严禁倒车） */
#define APPROACH_DEFAULT_VX_CRAWL       0.11f   /* 近距减速蠕行速度下限 (m/s) */
#define APPROACH_DEFAULT_AREA_SLOW      6000U   /* AREA_APPROACH_THRESHOLD：进入减速靠近区 (px^2) */
#define APPROACH_DEFAULT_AREA_STOP      11000U  /* AREA_STOP_THRESHOLD：到位停车保持阈值 (px^2) */
#define APPROACH_DEFAULT_AREA_RESUME    8800U   /* 到位保持后的面积滞回恢复阈值 (< AREA_STOP) */

#define APPROACH_DEFAULT_SLEW_VX        0.80f   /* 纵向线加速度斜率上限 (m/s^2，约 0.25s 顺滑起速) */
#define APPROACH_DEFAULT_SLEW_OMEGA     3.00f   /* 转向角加速度斜率上限 (rad/s^2，约 0.16s 响应) */

/* 故障判定边界 */
#define APPROACH_NO_TGT_EXIT_MS         8000U   /* 持续 NO_TGT 超过 8s 强制安全退出（8s 内底盘原地零速等待，亮出目标即无缝续跟） */
#define APPROACH_MAX_VALID_YAW_DEG      75.0f   /* 目标偏角越界保护上限 (deg，跟随层限 ±60°) */
#define APPROACH_MIN_VALID_AREA         100U    /* 有效目标最小像素面积 */
#define APPROACH_MAX_VALID_AREA         45000U  /* 目标过近/贴脸面积越界保护上限 (320x240=76800) */

/* ===================== 模式、子状态与故障原因定义（对齐 0x31 遥测） ===================== */
typedef enum
{
  APPROACH_MODE_MANUAL          = 0,  /* 人工/上位机接管控制 */
  APPROACH_MODE_GIMBAL_ONLY     = 1,  /* 上电默认：仅云台视觉跟随，底盘不自动靠近 */
  APPROACH_MODE_VISUAL_APPROACH = 2   /* 模式二：视觉自主趋近激活 */
} Approach_Mode_t;

typedef enum
{
  APPR_STATE_IDLE       = 0,  /* 未处于趋近模式 */
  APPR_STATE_ALIGNING   = 1,  /* 正在原地转向减小云台 Yaw 偏角 (vx = 0) */
  APPR_STATE_CRUISE     = 2,  /* Yaw 已对准且 area < AREA_SLOW，缓慢前进 */
  APPR_STATE_SLOWDOWN   = 3,  /* Yaw 已对准且 AREA_SLOW <= area < AREA_STOP，减速靠近 */
  APPR_STATE_HOLD_POS   = 4,  /* area >= AREA_STOP（含滞回），vx = 0 到位保持 */
  APPR_STATE_FAULT_EXIT = 5   /* 因安全条件触发已强制双停并退出趋近 */
} Approach_State_t;

typedef enum
{
  APPR_FAULT_NONE            = 0,
  APPR_FAULT_CMD_STOP        = 1,  /* CMD_STOP 人工急停 */
  APPR_FAULT_COMM_TIMEOUT    = 2,  /* HC-12 >400ms 通信超时或未连接 */
  APPR_FAULT_VISION_TIMEOUT  = 3,  /* 视觉 >500ms TIMEOUT */
  APPR_FAULT_NO_TGT          = 4,  /* 持续 NO_TGT 目标丢失 */
  APPR_FAULT_GIMBAL_LOST     = 5,  /* 云台 GIMBAL_LOST 丢步锁死 */
  APPR_FAULT_IMU_UNAVAIL     = 6,  /* IMU 离线不可用 */
  APPR_FAULT_CHASSIS_FAULT   = 7,  /* 底盘指令被拒 / 标定模式 / 轮距异常 */
  APPR_FAULT_OUT_OF_RANGE    = 8,  /* 云台角度或目标面积越界 */
  APPR_FAULT_MANUAL_TAKEOVER = 9   /* 人工发送速度/动作/模式指令接管 */
} Approach_Fault_t;

/* 状态标志位掩码（0x31 flags 字段） */
#define APPR_FLAG_YAW_ALIGNED   0x01U
#define APPR_FLAG_TARGET_VALID  0x02U
#define APPR_FLAG_IMU_OK        0x04U
#define APPR_FLAG_GIMBAL_OK     0x08U
#define APPR_FLAG_SAFETY_HOLD   0x10U

typedef struct
{
  Approach_Mode_t  mode;
  Approach_State_t state;
  Approach_Fault_t fault;
  uint8_t          flags;
  float            yaw_err_deg;
  float            yaw_err_rad;
  uint16_t         target_area;
  float            vx_cmd_mps;
  float            omega_cmd_rads;
} Approach_Info_t;

/* ===================== Watch 在线实车标定参数（外部可见） ===================== */
extern float    approachYawSign;
extern float    approachKpYaw;
extern float    approachOmegaMax;
extern float    approachOmegaMin;
extern float    approachYawDeadDeg;
extern float    approachYawWakeDeg;
extern float    approachYawAlignDeg;
extern float    approachYawLoseDeg;
extern float    approachVxCruise;
extern float    approachVxCrawl;
extern uint16_t approachAreaSlow;
extern uint16_t approachAreaStop;
extern uint16_t approachAreaResume;
extern float    approachSlewVx;
extern float    approachSlewOmega;

/* ===================== 外部接口 ===================== */
void Approach_Init(void);
void Approach_Update(void);

/* 人工 0x30 命令入口：1=请求进入趋近，0=请求退出趋近 */
uint8_t Approach_RequestEnter(void);
void    Approach_RequestExit(void);

/* 外部安全/接管事件钩子（均执行 Chassis_ForceStop + Gimbal_SafeHoldCurrent + 退趋近） */
void Approach_OnEmergencyStop(void);
void Approach_OnCommTimeout(void);
void Approach_OnManualTakeover(void);
void Approach_NotifyManualCommand(void);

/* 只读状态查询（供 main.c 安全联动、OLED 显示与 0x31 遥测打包调用） */
Approach_Mode_t        Approach_GetMode(void);
uint8_t                Approach_IsActive(void);
uint8_t                Approach_IsSafetyLatched(void);
const Approach_Info_t *Approach_GetInfo(void);

#ifdef __cplusplus
}
#endif

#endif /* __APPROACH_H */
