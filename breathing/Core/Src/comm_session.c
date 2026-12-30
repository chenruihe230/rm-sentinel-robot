#include "comm_session.h"
#include "comm_actions.h"
#include "comm_uart.h"
#include "comm_protocol.h"
#include "chassis.h"
#include "control.h"
#include "imu.h"
#include "approach.h"
#include "follow.h"
#include "gimbal.h"
#include "main.h"

/* Watch 可观测通信状态变量 */
uint16_t commDropCount = 0U;
uint16_t commTimeoutCount = 0U;
uint8_t  commLastSeq = 0U;
uint8_t  commLinkActive = 0U;
uint8_t  commTimedOutFlag = 0U;
volatile uint8_t commEmergencyStopFlag = 0U;

static uint8_t  s_has_seq = 0U;
static uint8_t  s_cached_tlm_payload[COMM_LEN_TELEMETRY];
static uint8_t  s_has_cached_tlm = 0U;

static int16_t Comm_RoundClampI16(float val)
{
    if ((val - val) != 0.0f)
    {
        return 0;
    }

    if (val >= 32767.0f)
    {
        return 32767;
    }
    if (val <= -32768.0f)
    {
        return -32768;
    }

    return (val >= 0.0f) ? (int16_t)(val + 0.5f) : (int16_t)(val - 0.5f);
}

static int8_t Comm_ClampPwmI8(int16_t pwm_pct)
{
    if (pwm_pct > 100)
    {
        return 100;
    }
    if (pwm_pct < -100)
    {
        return -100;
    }
    return (int8_t)pwm_pct;
}

static void Comm_BuildLiveTelemetryPayload(uint8_t *out_payload)
{
    Comm_Telemetry_t tlm;
    float odom_deg = chassisYaw * (180.0f / COMM_PI);
    float imu_deg  = (IMU_IsAvailable() != 0U) ? (IMU_GetYaw() * (180.0f / COMM_PI)) : 0.0f;

    for (uint32_t i = 0U; i < MOTOR_COUNT; i++)
    {
        tlm.rpm[i] = Comm_RoundClampI16(Control_GetSpeedRpm(i));
        tlm.pwm[i] = Comm_ClampPwmI8(Control_GetOutputPercent(i));
    }

    tlm.x_mm            = Comm_RoundClampI16(chassisX * COMM_POS_MM_PER_M);
    tlm.y_mm            = Comm_RoundClampI16(chassisY * COMM_POS_MM_PER_M);
    tlm.odom_yaw_001deg = Comm_RoundClampI16(odom_deg * 100.0f);
    tlm.imu_yaw_001deg  = Comm_RoundClampI16(imu_deg * 100.0f);

    tlm.status = (uint8_t)(((IMU_IsAvailable() != 0U) ? 0x01U : 0x00U) |
                           ((commTimedOutFlag != 0U) ? 0x02U : 0x00U) |
                           ((chassisHeadingMode != 0U) ? 0x04U : 0x00U) |
                           ((chassisCmdRejected != 0U) ? 0x08U : 0x00U) |
                           ((commActionState == COMM_ACT_STATE_RUNNING) ? 0x10U : 0x00U) |
                           ((commActionState == COMM_ACT_STATE_DONE) ? 0x20U : 0x00U) |
                           ((commActionState == COMM_ACT_STATE_TIMEOUT) ? 0x40U : 0x00U));
    tlm.fusion_mode   = chassisYawFusionMode;
    tlm.drop_count    = commDropCount;
    tlm.timeout_count = commTimeoutCount;

    (void)Comm_PackTelemetry(out_payload, &tlm);
}

static void Comm_BuildApproachTelemetryPayload(uint8_t *out_payload)
{
    const Approach_Info_t *ai = Approach_GetInfo();
    Comm_TelemetryApproach_t atlm;

    atlm.mode             = (uint8_t)ai->mode;
    atlm.state            = (uint8_t)ai->state;
    atlm.fault            = (uint8_t)ai->fault;
    atlm.flags            = ai->flags;
    atlm.yaw_err_001deg   = Comm_RoundClampI16(ai->yaw_err_deg * 100.0f);
    atlm.target_area      = ai->target_area;
    atlm.vx_cmd_mmps      = Comm_RoundClampI16(ai->vx_cmd_mps * COMM_VEL_MMPS_PER_MPS);
    atlm.omega_cmd_mradps = Comm_RoundClampI16(ai->omega_cmd_rads * COMM_OMEGA_MRADPS_PER_RADS);

    (void)Comm_PackTelemetryApproach(out_payload, &atlm);
}

static void Comm_ExecuteCommand(const Comm_Frame_t *rx, uint8_t is_dup, uint8_t was_timed_out)
{
    uint8_t is_pure_poll;

    if (rx->type == COMM_TYPE_CMD_STOP)
    {
        /* 重复序号下 CMD_STOP 仍必须执行，安全优先（方案 A + 退出趋近并强制双停） */
        commEmergencyStopFlag = 1U;
        Approach_OnEmergencyStop();
        Comm_Action_Abort();
        Chassis_ForceStop();
        return;
    }

    if (is_dup != 0U)
    {
        /* 非 CMD_STOP 的重复帧不重复改写控制状态 */
        return;
    }

    /* ★ 单一司机规则：除纯查询 CMD_POLL、0x30(QUERY) 与纯云台看路 0x32 外，任何底盘新指令到达先统一 Abort 当前动作 */
    is_pure_poll = ((rx->type == COMM_TYPE_CMD_POLL) ||
                    (rx->type == COMM_TYPE_CMD_GIMBAL_MANUAL) ||
                    ((rx->type == COMM_TYPE_CMD_VISUAL_APPROACH) &&
                     (rx->data_len == COMM_LEN_CMD_VISUAL_APPROACH) &&
                     (rx->data[0] == COMM_APPROACH_OP_QUERY))) ? 1U : 0U;
    if (is_pure_poll == 0U)
    {
        Comm_Action_Abort();
    }

    switch (rx->type)
    {
        case COMM_TYPE_CMD_POLL:
            break;

        case COMM_TYPE_CMD_VEL:
        {
            Comm_CmdVel_t cmd_vel;
            if (Comm_UnpackCmdVel(rx->data, rx->data_len, &cmd_vel) != 0U)
            {
                float vx_mps;
                float omega_rads;
                if (Approach_IsActive() != 0U)
                {
                    /* Codex §5.6：趋近中收到人工速度接管，立即执行双停并退出趋近 */
                    Approach_OnManualTakeover();
                    break;
                }
                vx_mps = (float)cmd_vel.vx_mmps / COMM_VEL_MMPS_PER_MPS;
                omega_rads = (float)cmd_vel.omega_mradps / COMM_OMEGA_MRADPS_PER_RADS;
                commEmergencyStopFlag = 0U;
                Approach_NotifyManualCommand();
                Chassis_SetVelocity(vx_mps, omega_rads);
            }
            break;
        }

        case COMM_TYPE_CMD_MODE:
        {
            Comm_CmdMode_t cmd_mode;
            if (Comm_UnpackCmdMode(rx->data, rx->data_len, &cmd_mode) != 0U)
            {
                if (Approach_IsActive() != 0U)
                {
                    Approach_OnManualTakeover();
                    break;
                }
                /* S3-02 约定：CMD_MODE 只写 chassisYawFusionMode(0/1)，绝不碰 chassisHeadingMode */
                commEmergencyStopFlag = 0U;
                Approach_NotifyManualCommand();
                chassisYawFusionMode = (cmd_mode.fusion_mode != 0U) ? 1U : 0U;
            }
            break;
        }

        case COMM_TYPE_CMD_ACTION:
        {
            Comm_CmdAction_t cmd_act;
            if (Comm_UnpackCmdAction(rx->data, rx->data_len, &cmd_act) != 0U)
            {
                if (Approach_IsActive() != 0U)
                {
                    Approach_OnManualTakeover();
                    break;
                }
                if (cmd_act.action_id != COMM_ACTION_STOP)
                {
                    commEmergencyStopFlag = 0U;
                    Approach_NotifyManualCommand();
                }
                Comm_Action_Start(cmd_act.action_id, cmd_act.param);
            }
            break;
        }

        case COMM_TYPE_CMD_VISUAL_APPROACH:
        {
            Comm_CmdApproach_t cmd_appr;
            if (Comm_UnpackCmdApproach(rx->data, rx->data_len, &cmd_appr) != 0U)
            {
                if (cmd_appr.op == COMM_APPROACH_OP_EXIT)
                {
                    commEmergencyStopFlag = 0U;
                    Approach_RequestExit();
                }
                else if (cmd_appr.op == COMM_APPROACH_OP_ENTER)
                {
                    Follow_ExitManualLook();
                    commEmergencyStopFlag = 0U;
                    (void)Approach_RequestEnter();
                }
                /* COMM_APPROACH_OP_QUERY(2)：仅回传 0x31 遥测，不改模式、不自动重进 */
            }
            break;
        }

        case COMM_TYPE_CMD_GIMBAL_MANUAL:
        {
            Comm_CmdGimbalManual_t cmd_gim;
            if (Comm_UnpackCmdGimbalManual(rx->data, rx->data_len, &cmd_gim) != 0U)
            {
                /*
                 * S7-06 硬安全优先：
                 *   1. 急停 / 400ms超时 / 模式二安全锁存 / 模式二运行中 / 任一轴GIMBAL_LOST 一律拒收；
                 *   2. 绝不清除 commEmergencyStopFlag（方案 A 仅由底盘恢复指令清除）。
                 */
                if ((commEmergencyStopFlag != 0U) ||
                    (commTimedOutFlag != 0U) ||
                    (was_timed_out != 0U) ||
                    (Approach_IsSafetyLatched() != 0U) ||
                    (Approach_IsActive() != 0U) ||
                    (Gimbal_Yaw_GetState() == GIMBAL_LOST) ||
                    (Gimbal_Pitch_GetState() == GIMBAL_LOST))
                {
                    break;
                }
                if (cmd_gim.op <= COMM_GIMBAL_MANUAL_OP_ABS)
                {
                    (void)Follow_SetManualTarget(cmd_gim.op,
                                                 (float)cmd_gim.yaw_01deg * 0.1f,
                                                 (float)cmd_gim.pitch_01deg * 0.1f);
                }
            }
            break;
        }

        default:
            break;
    }
}

void Comm_Session_Init(void)
{
    commDropCount = 0U;
    commTimeoutCount = 0U;
    commLastSeq = 0U;
    commLinkActive = 0U;
    commTimedOutFlag = 0U;
    commEmergencyStopFlag = 0U;
    s_has_seq = 0U;
    s_has_cached_tlm = 0U;

    Comm_Action_Init();
    Comm_Uart_Init();
}

void Comm_Session_Update1ms(void)
{
    Comm_Frame_t rx;
    uint32_t frame_tick = 0U;
    uint32_t now_tick = 0U;
    uint32_t last_tick = 0U;

    Comm_Uart_EnsureRxArmed();

    /* 1. 取走中断里已校验通过的待处理帧并执行 */
    if (Comm_Uart_PopFrame(&rx, &frame_tick) != 0U)
    {
        uint8_t is_dup = 0U;
        uint8_t was_timed_out = commTimedOutFlag;

        commLinkActive = 1U;
        commTimedOutFlag = 0U;

        if (s_has_seq == 0U)
        {
            s_has_seq = 1U;
            commLastSeq = rx.seq;
        }
        else
        {
            uint8_t delta = (uint8_t)(rx.seq - commLastSeq);
            if (delta == 0U)
            {
                is_dup = 1U;
            }
            else
            {
                if (delta > 1U)
                {
                    uint16_t missed = (uint16_t)(delta - 1U);
                    if ((uint32_t)commDropCount + (uint32_t)missed > 65535U)
                    {
                        commDropCount = 65535U;
                    }
                    else
                    {
                        commDropCount = (uint16_t)(commDropCount + missed);
                    }
                }
                commLastSeq = rx.seq;
            }
        }

        Comm_ExecuteCommand(&rx, is_dup, was_timed_out);

        /*
         * 半双工主从应答：
         *   - 0x30 CMD_VISUAL_APPROACH -> 回传 0x31 TELEMETRY_APPROACH (12B)；
         *   - 0x01~0x05 旧命令         -> 原样回传 0x10 TELEMETRY (26B，100% 零回归)。
         */
        uint8_t tx_frame[COMM_FRAME_MAX_LEN];
        uint32_t tx_len;
        if (rx.type == COMM_TYPE_CMD_VISUAL_APPROACH)
        {
            uint8_t appr_payload[COMM_LEN_TELEMETRY_APPROACH];
            Comm_BuildApproachTelemetryPayload(appr_payload);
            tx_len = Comm_BuildFrame(tx_frame,
                                     COMM_TYPE_TELEMETRY_APPROACH,
                                     rx.seq,
                                     appr_payload,
                                     COMM_LEN_TELEMETRY_APPROACH);
        }
        else
        {
            if ((is_dup == 0U) || (rx.type == COMM_TYPE_CMD_STOP) || (s_has_cached_tlm == 0U))
            {
                Comm_BuildLiveTelemetryPayload(s_cached_tlm_payload);
                s_has_cached_tlm = 1U;
            }
            tx_len = Comm_BuildFrame(tx_frame,
                                     COMM_TYPE_TELEMETRY,
                                     rx.seq,
                                     s_cached_tlm_payload,
                                     COMM_LEN_TELEMETRY);
        }
        if (tx_len > 0U)
        {
            (void)Comm_Uart_SendFrame(tx_frame, tx_len);
        }
    }

    /*
     * 2. 400 ms 超时强制停车检查（仅对 HAL_GetTick 做关中断原子快照与数值比较，绝不忙等）
     */
    if (commLinkActive != 0U)
    {
        uint32_t primask = __get_PRIMASK();
        __disable_irq();
        now_tick = HAL_GetTick();
        last_tick = Comm_Uart_GetLastFrameTick();
        if (primask == 0U)
        {
            __enable_irq();
        }

        if ((uint32_t)(now_tick - last_tick) > COMM_SESSION_TIMEOUT_MS)
        {
            if (commTimedOutFlag == 0U)
            {
                commTimedOutFlag = 1U;
                if (commTimeoutCount < 65535U)
                {
                    commTimeoutCount++;
                }
                Approach_OnCommTimeout();
                Chassis_ForceStop();
            }
        }
    }
}
