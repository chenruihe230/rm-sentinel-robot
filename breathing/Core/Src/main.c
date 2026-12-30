/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file           : main.c
  * @brief          : Main program body
  ******************************************************************************
  * @attention
  *
  * Copyright (c) 2026 STMicroelectronics.
  * All rights reserved.
  *
  * This software is licensed under terms that can be found in the LICENSE file
  * in the root directory of this software component.
  * If no LICENSE file comes with this software, it is provided AS-IS.
  *
  ******************************************************************************
  */
/* USER CODE END Header */
/* Includes ------------------------------------------------------------------*/
#include "main.h"
#include "dma.h"
#include "i2c.h"
#include "tim.h"
#include "usart.h"
#include "gpio.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */
#include "oled.h"
#include "motor.h"
#include "control.h"
#include "comm_uart.h"
#include "comm_session.h"
#include "gimbal.h"
#include "vision.h"
#include "follow.h"
#include "approach.h"
#include <stdio.h>
/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */

/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */
/* S5-03 OLED 精简双页（页面 0=通信与安全，页面 1=视觉与云台；分页刷新 ~3ms + 阻塞门控不变） */
#define OLED_AUTO_SWITCH_MS      3000U
#define OLED_REDRAW_IDLE_MS      100U
#define OLED_REDRAW_MOVING_MS    150U
#define OLED_PAGE_FALLBACK_MS    35U
/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */

/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/

/* USER CODE BEGIN PV */
volatile int16_t  yaw_cnt         = 0;                 /* TIM8 Yaw 16 位有符号计数（严禁改无符号强转） */
volatile uint8_t  oledAutoSwitch  = 1U;                /* 1=每 3s 自动在页面0(通信安全)/页面1(视觉云台)轮换；0=锁定当前页 */
volatile uint8_t  oledCurrentPage = OLED_PAGE_CHASSIS; /* 0=页面0(通信与安全)，1=页面1(视觉与云台)（沿用 oled.h 枚举值） */

/* F03 视觉与安全停位观测入口（不开启任何跟随闭环） */
volatile uint16_t vision_fps      = 0U;
volatile uint32_t vision_err      = 0U;
volatile uint32_t vision_uart_err = 0U;
volatile uint8_t  vision_state    = 0U;
volatile uint8_t  gimbalSafeStopReq = 0U;

static char s_oled_buf[32];
/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
/* USER CODE BEGIN PFP */

/* USER CODE END PFP */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */
static void FormatDeg1(char *out, float deg)
{
  int32_t val10;
  char    sign;

  if (deg >= 0.0f)
  {
    sign  = '+';
    val10 = (int32_t)(deg * 10.0f + 0.5f);
  }
  else
  {
    sign  = '-';
    val10 = (int32_t)(-deg * 10.0f + 0.5f);
  }
  sprintf(out, "%c%ld.%ld", sign, (long)(val10 / 10), (long)(val10 % 10));
}

static const char *GimbalStateShort(Gimbal_State_t st)
{
  if (st == GIMBAL_OK)
  {
    return "OK";
  }
  if (st == GIMBAL_MOVING)
  {
    return "MOV";
  }
  return "LOST";
}

typedef enum
{
  OLED_DISP_MODE_MANUAL   = 0,
  OLED_DISP_MODE_FOLLOW   = 1,
  OLED_DISP_MODE_APPROACH = 2  /* S5-04 模式二视觉自主趋近预留，本单不开放切换 */
} Oled_DisplayMode_t;

static const char *Usart1StateShort(void)
{
  if (commTimedOutFlag != 0U)
  {
    return "TIMEOUT";
  }
  if (commLinkActive != 0U)
  {
    return "OK";
  }
  return "IDLE";
}

static const char *VisionStateShort(const Vision_Data_t *vd)
{
  if ((vd->valid == 0U) || (vd->state == VISION_STATE_TIMEOUT))
  {
    return "TIMOUT";
  }
  if ((vd->state == VISION_STATE_OK) && (vd->target_found != 0U))
  {
    return "OK";
  }
  return "NO_TGT";
}

static const char *ModeBannerShort(Oled_DisplayMode_t mode)
{
  if (mode == OLED_DISP_MODE_APPROACH)
  {
    return "APPROACH";
  }
  if (mode == OLED_DISP_MODE_FOLLOW)
  {
    return "FOLLOW";
  }
  return "MANUAL";
}

static const char *SafeBannerShort(void)
{
  if (commEmergencyStopFlag != 0U)
  {
    return "STOP";
  }
  if ((commTimedOutFlag != 0U) || (Approach_IsSafetyLatched() != 0U))
  {
    return "HOLD";
  }
  return "OK";
}

static const char *GimbalSummaryShort(void)
{
  if ((Gimbal_Yaw_GetState() == GIMBAL_LOST) ||
      (Gimbal_Pitch_GetState() == GIMBAL_LOST))
  {
    return "LOST";
  }
  if (Follow_GetInfo()->pitch_inhibited != 0U)
  {
    return "INHIBIT";
  }
  if (Follow_IsManualLook() != 0U)
  {
    return "MAN";
  }
  return "OK";
}

/* S5-03 页面 0：通信与安全（仅写显存 OLED_GRAM <0.2ms；不再显示四轮 RPM/PWM/里程计） */
static void OLED_DrawCommSafePage(void)
{
  const Vision_Data_t *vd = Vision_GetData();
  const Follow_Info_t *fi = Follow_GetInfo();
  Oled_DisplayMode_t mode;
  unsigned long u1_err;
  unsigned long vis_err;
  unsigned long vis_uerr;

  u1_err   = (Comm_Uart_GetRxErrorCount() > 999UL) ? 999UL : (unsigned long)Comm_Uart_GetRxErrorCount();
  vis_err  = (vd->err_cnt > 999UL) ? 999UL : (unsigned long)vd->err_cnt;
  vis_uerr = (vd->uart_err_cnt > 99UL) ? 99UL : (unsigned long)vd->uart_err_cnt;

  if (Approach_IsActive() != 0U)
  {
    mode = OLED_DISP_MODE_APPROACH;
  }
  else if ((commEmergencyStopFlag == 0U) &&
           (commTimedOutFlag == 0U) &&
           (Approach_IsSafetyLatched() == 0U) &&
           ((fi->state == FOLLOW_STATE_FOLLOW) || (fi->state == FOLLOW_STATE_HOLD)))
  {
    mode = OLED_DISP_MODE_FOLLOW;
  }
  else
  {
    mode = OLED_DISP_MODE_MANUAL;
  }

  OLED_Clear();

  OLED_ShowString(0, 0, "P0 COMM & SAFE  S5-03", OLED_SIZE_8, OLED_MODE_NORMAL);

  sprintf(s_oled_buf, "U1:%-7s E:%3lu",
          Usart1StateShort(),
          u1_err);
  OLED_ShowString(0, 13, s_oled_buf, OLED_SIZE_8, OLED_MODE_NORMAL);

  sprintf(s_oled_buf, "VIS:%-6s F:%2u E:%3lu",
          VisionStateShort(vd),
          (unsigned int)((vd->fps > 99U) ? 99U : vd->fps),
          vis_err);
  OLED_ShowString(0, 26, s_oled_buf, OLED_SIZE_8, OLED_MODE_NORMAL);

  sprintf(s_oled_buf, "MODE:%s", ModeBannerShort(mode));
  OLED_ShowString(0, 39, s_oled_buf, OLED_SIZE_8, OLED_MODE_NORMAL);

  sprintf(s_oled_buf, "SAFE:%-4s U3U:%2lu",
          SafeBannerShort(),
          vis_uerr);
  OLED_ShowString(0, 52, s_oled_buf, OLED_SIZE_8, OLED_MODE_NORMAL);
}

/* S5-03 页面 1：视觉与云台（仅写显存 OLED_GRAM <0.2ms；当前/目标角、area、CX/CY、中心偏差、云台状态） */
static void OLED_DrawVisionGimbalPage(void)
{
  const Vision_Data_t *vd = Vision_GetData();
  const Follow_Info_t *fi = Follow_GetInfo();
  char yc[10], yt[10], pc[10], pt[10];

  FormatDeg1(yc, Gimbal_Yaw_GetCurrDeg());
  FormatDeg1(yt, Gimbal_Yaw_GetTargetDeg());
  FormatDeg1(pc, Gimbal_Pitch_GetCurrDeg());
  FormatDeg1(pt, Gimbal_Pitch_GetTargetDeg());

  OLED_Clear();

  sprintf(s_oled_buf, "P1 G:%-7s F:%2u C/T",
          GimbalSummaryShort(),
          (unsigned int)((vd->fps > 99U) ? 99U : vd->fps));
  OLED_ShowString(0, 0, s_oled_buf, OLED_SIZE_8, OLED_MODE_NORMAL);

  sprintf(s_oled_buf, "Y:%s/%s %s",
          yc, yt, GimbalStateShort(Gimbal_Yaw_GetState()));
  OLED_ShowString(0, 13, s_oled_buf, OLED_SIZE_8, OLED_MODE_NORMAL);

  sprintf(s_oled_buf, "P:%s/%s %s",
          pc, pt, GimbalStateShort(Gimbal_Pitch_GetState()));
  OLED_ShowString(0, 26, s_oled_buf, OLED_SIZE_8, OLED_MODE_NORMAL);

  sprintf(s_oled_buf, "CX:%3u CY:%3u A:%5u",
          (unsigned int)vd->cx,
          (unsigned int)vd->cy,
          (unsigned int)vd->area);
  OLED_ShowString(0, 39, s_oled_buf, OLED_SIZE_8, OLED_MODE_NORMAL);

  sprintf(s_oled_buf, "DX:%+4d DY:%+4d",
          (int)fi->dx,
          (int)fi->dy);
  OLED_ShowString(0, 52, s_oled_buf, OLED_SIZE_8, OLED_MODE_NORMAL);
}
/* USER CODE END 0 */

/**
  * @brief  The application entry point.
  * @retval int
  */
int main(void)
{

  /* USER CODE BEGIN 1 */
  uint32_t last_redraw_ms   = 0U;
  uint32_t last_page_tx_ms  = 0U;
  uint32_t last_switch_ms   = 0U;
  uint8_t  oled_tx_page     = 8U;   /* 0..7=正在分页发送第几页，8=本帧已完成 */
  uint8_t  prev_page_sel    = OLED_PAGE_CHASSIS;
  uint8_t  was_moving       = 0U;
  /* USER CODE END 1 */

  /* MCU Configuration--------------------------------------------------------*/

  /* Reset of all peripherals, Initializes the Flash interface and the Systick. */
  HAL_Init();

  /* USER CODE BEGIN Init */

  /* USER CODE END Init */

  /* Configure the system clock */
  SystemClock_Config();

  /* USER CODE BEGIN SysInit */

  /* USER CODE END SysInit */

  /* Initialize all configured peripherals */
  MX_GPIO_Init();
  MX_DMA_Init();
  MX_TIM1_Init();
  MX_TIM3_Init();
  MX_I2C1_Init();
  MX_TIM2_Init();
  MX_TIM4_Init();
  MX_TIM5_Init();
  MX_I2C2_Init();
  MX_USART1_UART_Init();
  MX_TIM6_Init();
  MX_TIM7_Init();
  MX_TIM8_Init();
  MX_USART3_UART_Init();
  /* USER CODE BEGIN 2 */
  /* 1. 底盘控制由 SysTick(优先级 3) 的 Control_Update() 每 1ms 驱动，保持原初始化流程不变 */
  Control_Init();

  /* 2. 云台双轴初始化：EN1/EN2 常高防 Pitch 下坠，启动 TIM8 编码器，上电 0°/水平中位静止不动 */
  Gimbal_Init();
  HAL_TIM_Encoder_Start(&htim8, TIM_CHANNEL_ALL);
  Gimbal_Yaw_ZeroInit();
  Gimbal_Pitch_ZeroInit();

  /* 3. 视觉链路、双轴视觉跟随与模式二视觉自主趋近初始化（上电默认不趋近） */
  Vision_Init();
  Follow_Init();
  Approach_Init();

  /* 4. 初始化 OLED（主循环内禁用全屏 OLED_Refresh，统一改用 ~3ms 分页刷新 OLED_RefreshPage） */
  OLED_Init();
  last_redraw_ms  = HAL_GetTick();
  last_page_tx_ms = last_redraw_ms;
  last_switch_ms  = last_redraw_ms;
  prev_page_sel   = oledCurrentPage;
  /* USER CODE END 2 */

  /* Infinite loop */
  /* USER CODE BEGIN WHILE */
  while (1)
  {
    /* USER CODE END WHILE */

    /* USER CODE BEGIN 3 */
    uint32_t now_ms    = HAL_GetTick();
    uint32_t prev_fcnt = Vision_GetData()->frame_cnt;
    uint8_t  got_frame;
    uint8_t  safety_hold;
    uint8_t  is_moving;
    const Vision_Data_t *vd;

    /* 1. 刷新 TIM8 16 位有符号计数观测值（严禁改回无符号强转） */
    yaw_cnt = (int16_t)(uint16_t)__HAL_TIM_GET_COUNTER(&htim8);

    /* 2. 视觉非阻塞解析与状态更新 */
    Vision_Update();
    vd              = Vision_GetData();
    got_frame       = (vd->frame_cnt != prev_fcnt) ? 1U : 0U;
    vision_fps      = vd->fps;
    vision_err      = vd->err_cnt;
    vision_uart_err = vd->uart_err_cnt;
    vision_state    = (uint8_t)vd->state;

    /* 3. 模式二趋近更新与安全退出链（先于 Follow_Update 执行，故障锁停期间同步禁止 Follow 续跟） */
    if (gimbalSafeStopReq != 0U)
    {
      gimbalSafeStopReq = 0U;
      Gimbal_SafeHoldCurrent();
    }
    Approach_Update();
    safety_hold = ((commTimedOutFlag != 0U) ||
                   (commEmergencyStopFlag != 0U) ||
                   (Approach_IsSafetyLatched() != 0U)) ? 1U : 0U;
    Follow_SetSafetyHold(safety_hold);
    Follow_Update();

    /* 4. 双轴非阻塞闭环更新（TIM6/TIM7 异步并发发脉冲 + 在线流式续帧，EN 常高防 Pitch 下坠） */
    Gimbal_Yaw_Update();
    Gimbal_Pitch_Update();

    is_moving = ((Gimbal_Yaw_GetState() == GIMBAL_MOVING) ||
                 (Gimbal_Pitch_GetState() == GIMBAL_MOVING)) ? 1U : 0U;

    /* 5. B2 双页 UI 自动切页（默认每 3s 切一次；Watch 改 oledAutoSwitch=0 可锁定单页） */
    if ((oledAutoSwitch != 0U) && ((now_ms - last_switch_ms) >= OLED_AUTO_SWITCH_MS))
    {
      last_switch_ms  = now_ms;
      oledCurrentPage = (oledCurrentPage == (uint8_t)OLED_PAGE_CHASSIS)
                          ? (uint8_t)OLED_PAGE_GIMBAL
                          : (uint8_t)OLED_PAGE_CHASSIS;
    }

    /* 6. 帧同步错峰 + 分页显存准备：仅写内存 (<0.2ms)，绝不在主循环调用全屏 OLED_Refresh() */
    if (oled_tx_page >= 8U)
    {
      uint8_t page_changed = (oledCurrentPage != prev_page_sel) ? 1U : 0U;
      uint8_t just_stopped = ((was_moving != 0U) && (is_moving == 0U)) ? 1U : 0U;
      uint8_t need_redraw  = 0U;

      if ((page_changed != 0U) || (just_stopped != 0U))
      {
        need_redraw = 1U;
      }
      else if ((is_moving == 0U) && ((now_ms - last_redraw_ms) >= OLED_REDRAW_IDLE_MS))
      {
        need_redraw = 1U;
      }
      else if ((is_moving != 0U) &&
               ((now_ms - last_redraw_ms) >= OLED_REDRAW_MOVING_MS) &&
               ((got_frame != 0U) || (Gimbal_IsSafeForBlockingIO() != 0U)))
      {
        need_redraw = 1U;
      }

      if (need_redraw != 0U)
      {
        last_redraw_ms = now_ms;
        prev_page_sel  = oledCurrentPage;
        if (oledCurrentPage == (uint8_t)OLED_PAGE_GIMBAL)
        {
          OLED_DrawVisionGimbalPage();
        }
        else
        {
          OLED_DrawCommSafePage();
        }
        oled_tx_page = 0U;
      }
    }

    /* 7. 帧同步分页错峰上屏：每次仅发 1 页 128B (~3ms @400kHz)，绝不抽干 TIM6/7 流式续帧缓冲 */
    if (oled_tx_page < 8U)
    {
      if ((got_frame != 0U) ||
          (Gimbal_IsSafeForBlockingIO() != 0U) ||
          ((now_ms - last_page_tx_ms) >= OLED_PAGE_FALLBACK_MS))
      {
        OLED_RefreshPage(oled_tx_page);
        oled_tx_page++;
        last_page_tx_ms = HAL_GetTick();
      }
    }

    was_moving = is_moving;
  }
  /* USER CODE END 3 */
}

/**
  * @brief System Clock Configuration
  * @retval None
  */
void SystemClock_Config(void)
{
  RCC_OscInitTypeDef RCC_OscInitStruct = {0};
  RCC_ClkInitTypeDef RCC_ClkInitStruct = {0};

  /** Configure the main internal regulator output voltage
  */
  __HAL_RCC_PWR_CLK_ENABLE();
  __HAL_PWR_VOLTAGESCALING_CONFIG(PWR_REGULATOR_VOLTAGE_SCALE1);

  /** Initializes the RCC Oscillators according to the specified parameters
  * in the RCC_OscInitTypeDef structure.
  */
  RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_HSI;
  RCC_OscInitStruct.HSIState = RCC_HSI_ON;
  RCC_OscInitStruct.HSICalibrationValue = RCC_HSICALIBRATION_DEFAULT;
  RCC_OscInitStruct.PLL.PLLState = RCC_PLL_ON;
  RCC_OscInitStruct.PLL.PLLSource = RCC_PLLSOURCE_HSI;
  RCC_OscInitStruct.PLL.PLLM = 8;
  RCC_OscInitStruct.PLL.PLLN = 168;
  RCC_OscInitStruct.PLL.PLLP = RCC_PLLP_DIV2;
  RCC_OscInitStruct.PLL.PLLQ = 4;
  if (HAL_RCC_OscConfig(&RCC_OscInitStruct) != HAL_OK)
  {
    Error_Handler();
  }

  /** Initializes the CPU, AHB and APB buses clocks
  */
  RCC_ClkInitStruct.ClockType = RCC_CLOCKTYPE_HCLK|RCC_CLOCKTYPE_SYSCLK
                              |RCC_CLOCKTYPE_PCLK1|RCC_CLOCKTYPE_PCLK2;
  RCC_ClkInitStruct.SYSCLKSource = RCC_SYSCLKSOURCE_PLLCLK;
  RCC_ClkInitStruct.AHBCLKDivider = RCC_SYSCLK_DIV1;
  RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV4;
  RCC_ClkInitStruct.APB2CLKDivider = RCC_HCLK_DIV2;

  if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_5) != HAL_OK)
  {
    Error_Handler();
  }
}

/* USER CODE BEGIN 4 */

/* USER CODE END 4 */

/**
  * @brief  This function is executed in case of error occurrence.
  * @retval None
  */
void Error_Handler(void)
{
  /* USER CODE BEGIN Error_Handler_Debug */
  /* User can add his own implementation to report the HAL error return state */
  __disable_irq();
  while (1)
  {
  }
  /* USER CODE END Error_Handler_Debug */
}

#ifdef  USE_FULL_ASSERT
/**
  * @brief  Reports the name of the source file and the source line number
  *         where the assert_param error has occurred.
  * @param  file: pointer to the source file name
  * @param  line: assert_param error line source number
  * @retval None
  */
void assert_failed(uint8_t *file, uint8_t *line)
{
  /* USER CODE BEGIN 6 */
  /* User can add his own implementation to report the file name and line number,
     ex: printf("Wrong parameters value: file %s on line %d\r\n", file, line) */
  /* USER CODE END 6 */
}
#endif /* USE_FULL_ASSERT */
