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
#include "gimbal.h"
#include "oled.h"
#include "vision.h"
#include "follow.h"
#include <stdio.h>
/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */

/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */
/* G03B 验收模式开关：
 *   0 = 正常双轴视觉跟随模式（默认交付态，上电无目标时双轴不动）
 *   1 = 定角精度 / 双轴并行 / 越界钳位测试模式（使用下方两行目标角常量）
 */
#define G03B_TEST_MODE       0
#define G03B_TEST_YAW_DEG    0.0f
#define G03B_TEST_PITCH_DEG  0.0f
/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */

/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/

/* USER CODE BEGIN PV */

/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
/* USER CODE BEGIN PFP */

/* USER CODE END PFP */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */
volatile int16_t yaw_cnt = 0;    /* TIM8 编码器计数值（16 位有符号，严禁改回无符号强转） */
char oled_buf[32];               /* OLED 显示缓冲 */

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

static const char *FollowStateStr(Follow_State_t st)
{
  if (st == FOLLOW_STATE_FOLLOW)
  {
    return "FOLLOW";
  }
  if (st == FOLLOW_STATE_HOLD)
  {
    return "HOLD";
  }
  if (st == FOLLOW_STATE_NO_TGT)
  {
    return "NO_TGT";
  }
  return "TIMEOUT";
}

/* G05/G03B 正常视觉跟随模式 OLED 同屏显示（5 行 6x8） */
static void OLED_ShowG05Status(void)
{
  const Vision_Data_t *v = Vision_GetData();
  const Follow_Info_t *f = Follow_GetInfo();
  char yc[10], pc[10];

  FormatDeg1(yc, Gimbal_Yaw_GetCurrDeg());
  FormatDeg1(pc, Gimbal_Pitch_GetCurrDeg());

  OLED_Clear();

  /* 行 1：跟随状态 (FOLLOW/HOLD/NO_TGT/TIMEOUT) + 帧率 */
  sprintf(oled_buf, "F:%-7s FPS:%u", FollowStateStr(f->state), (unsigned)v->fps);
  OLED_ShowString(0, 0, oled_buf, OLED_SIZE_8, OLED_MODE_NORMAL);

  /* 行 2：视觉色块中心坐标 */
  sprintf(oled_buf, "CX:%3u   CY:%3u", (unsigned)v->cx, (unsigned)v->cy);
  OLED_ShowString(0, 13, oled_buf, OLED_SIZE_8, OLED_MODE_NORMAL);

  /* 行 3：相对中心像素误差 (dx, dy) */
  sprintf(oled_buf, "DX:%+4d  DY:%+4d", (int)f->dx, (int)f->dy);
  OLED_ShowString(0, 26, oled_buf, OLED_SIZE_8, OLED_MODE_NORMAL);

  /* 行 4：双轴当前角 */
  sprintf(oled_buf, "Y:%s  P:%s", yc, pc);
  OLED_ShowString(0, 39, oled_buf, OLED_SIZE_8, OLED_MODE_NORMAL);

  /* 行 5：双轴闭环状态 */
  sprintf(oled_buf, "YS:%-4s PS:%-4s",
          GimbalStateShort(Gimbal_Yaw_GetState()),
          GimbalStateShort(Gimbal_Pitch_GetState()));
  OLED_ShowString(0, 52, oled_buf, OLED_SIZE_8, OLED_MODE_NORMAL);

  OLED_Refresh();
}

#if (G03B_TEST_MODE != 0)
/* G03B 定角精度 / 双轴并行测试 OLED 显示（同屏核对双轴目标、实测角、误差、状态与视觉 FPS） */
static void OLED_ShowG03BTest(void)
{
  const Vision_Data_t *v = Vision_GetData();
  char yt[10], yc[10], pt[10], pc[10];

  FormatDeg1(yt, Gimbal_Yaw_GetTargetDeg());
  FormatDeg1(yc, Gimbal_Yaw_GetCurrDeg());
  FormatDeg1(pt, Gimbal_Pitch_GetTargetDeg());
  FormatDeg1(pc, Gimbal_Pitch_GetCurrDeg());

  OLED_Clear();

  sprintf(oled_buf, "G03B TEST FPS:%u", (unsigned)v->fps);
  OLED_ShowString(0, 0, oled_buf, OLED_SIZE_8, OLED_MODE_NORMAL);

  sprintf(oled_buf, "YT:%s C:%s", yt, yc);
  OLED_ShowString(0, 13, oled_buf, OLED_SIZE_8, OLED_MODE_NORMAL);

  sprintf(oled_buf, "YE:%+4ld  YS:%s", (long)Gimbal_Yaw_GetErrCnt(), GimbalStateShort(Gimbal_Yaw_GetState()));
  OLED_ShowString(0, 26, oled_buf, OLED_SIZE_8, OLED_MODE_NORMAL);

  sprintf(oled_buf, "PT:%s C:%s", pt, pc);
  OLED_ShowString(0, 39, oled_buf, OLED_SIZE_8, OLED_MODE_NORMAL);

  sprintf(oled_buf, "PE:%+4ld  PS:%s", (long)Gimbal_Pitch_GetErrCnt(), GimbalStateShort(Gimbal_Pitch_GetState()));
  OLED_ShowString(0, 52, oled_buf, OLED_SIZE_8, OLED_MODE_NORMAL);

  OLED_Refresh();
}
#endif
/* USER CODE END 0 */

/**
  * @brief  The application entry point.
  * @retval int
  */
int main(void)
{

  /* USER CODE BEGIN 1 */
  uint32_t last_oled_ms = 0;
  uint8_t  was_moving   = 0;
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
  MX_TIM8_Init();
  MX_I2C1_Init();
  MX_USART3_UART_Init();
  MX_TIM6_Init();
  MX_TIM7_Init();
  /* USER CODE BEGIN 2 */
  Gimbal_Init();
  HAL_TIM_Encoder_Start(&htim8, TIM_CHANNEL_ALL);
  OLED_Init();

  /* 上电双轴保持 0 / 水平中位不动（EN1/EN2 使能防重力下坠） */
  Gimbal_Yaw_ZeroInit();
  Gimbal_Pitch_ZeroInit();

  /* 启动视觉接收与双轴跟随模块 */
  Vision_Init();
  Follow_Init();

#if (G03B_TEST_MODE != 0)
  Gimbal_Yaw_SetTargetDeg(G03B_TEST_YAW_DEG);
  Gimbal_Pitch_SetTargetDeg(G03B_TEST_PITCH_DEG);
  OLED_ShowG03BTest();
#else
  OLED_ShowG05Status();
#endif
  /* USER CODE END 2 */

  /* Infinite loop */
  /* USER CODE BEGIN WHILE */
  while (1)
  {
    /* USER CODE END WHILE */

    /* USER CODE BEGIN 3 */
    {
      uint32_t prev_fcnt = Vision_GetData()->frame_cnt;
      uint8_t  got_frame;
      uint8_t  is_moving;
      uint32_t elapsed;
      uint8_t  need_oled = 0U;

      yaw_cnt = (int16_t)(uint16_t)__HAL_TIM_GET_COUNTER(&htim8);

      /* TIM6/TIM7 异步非阻塞：Vision/Follow/两轴 Update 全程非阻塞轮询 */
      Vision_Update();
      got_frame = (Vision_GetData()->frame_cnt != prev_fcnt) ? 1U : 0U;
#if (G03B_TEST_MODE == 0)
      Follow_Update();
#endif
      Gimbal_Yaw_Update();
      Gimbal_Pitch_Update();

      /* 帧同步错峰刷 OLED：
       *   - 停稳瞬间立刻刷；静止时 100ms 刷新
       *   - 视觉跟随时仅在刚收完新帧并完成脉冲续流后的 33ms 帧间空窗内刷新（23.6ms I2C 零漏帧、零断流）
       */
      is_moving = ((Gimbal_Yaw_GetState() == GIMBAL_MOVING) ||
                   (Gimbal_Pitch_GetState() == GIMBAL_MOVING)) ? 1U : 0U;
      elapsed   = HAL_GetTick() - last_oled_ms;

      if ((was_moving != 0U) && (is_moving == 0U))
      {
        need_oled = 1U;
      }
      else if ((is_moving == 0U) && (elapsed >= 100U))
      {
        need_oled = 1U;
      }
      else if ((is_moving != 0U) && (elapsed >= 200U) &&
               ((got_frame != 0U) || (Gimbal_IsSafeForBlockingIO() != 0U)))
      {
        need_oled = 1U;
      }

      if (need_oled != 0U)
      {
        last_oled_ms = HAL_GetTick();
#if (G03B_TEST_MODE != 0)
        OLED_ShowG03BTest();
#else
        OLED_ShowG05Status();
#endif
      }
      was_moving = is_moving;
    }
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
