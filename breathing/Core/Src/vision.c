#include "vision.h"
#include "usart.h"

/* ===================== 环形 DMA 接收缓冲与中断共享标志 ===================== */
static uint8_t           s_dma_buf[VISION_DMA_BUF_SIZE];
static volatile uint16_t s_dma_write_pos = 0;  /* IDLE/DMA 回调记录的写位置 */
static volatile uint8_t  s_rx_ready      = 0;  /* IDLE/DMA 回调置 1，主循环清 0 */
static volatile uint8_t  s_uart_need_rst = 0;  /* UART 错误回调置 1，主循环安全重启 DMA */
static uint16_t          s_dma_read_pos  = 0;  /* 仅由主循环 Vision_Update 维护 */

/* ===================== 解析结果与帧率/超时统计 ===================== */
static Vision_Data_t     s_vision_data   = {0};
static uint32_t          s_last_valid_ms = 0;
static uint32_t          s_fps_tick_ms   = 0;
static uint32_t          s_fps_frames    = 0;

/* 内部辅助：清错误标志并启动/重启 USART3 IDLE + Circular DMA 接收（保留全部 4 条硬件加固） */
static void Vision_StartRxDma(void)
{
  s_dma_write_pos = 0;
  s_dma_read_pos  = 0;
  s_rx_ready      = 0;
  s_uart_need_rst = 0;

  /* 加固 1：给 PC11(USART3_RX) 使能内部上拉，防止接触抖动产生 0x00 假起始位 */
  GPIOC->PUPDR = (GPIOC->PUPDR & ~(3UL << (11U * 2U))) | (1UL << (11U * 2U));

  /* 加固 2：开启 ONEBIT 单点采样：放宽 HSI 时钟对 115200 波特率容差并消除 NE 噪声误报 */
  SET_BIT(huart3.Instance->CR3, USART_CR3_ONEBIT);

  /* 显式清除可能残留的硬件串口错误与 IDLE 标志 */
  __HAL_UART_CLEAR_OREFLAG(&huart3);
  __HAL_UART_CLEAR_FEFLAG(&huart3);
  __HAL_UART_CLEAR_NEFLAG(&huart3);
  __HAL_UART_CLEAR_PEFLAG(&huart3);
  __HAL_UART_CLEAR_IDLEFLAG(&huart3);

  HAL_UARTEx_ReceiveToIdle_DMA(&huart3, s_dma_buf, VISION_DMA_BUF_SIZE);
  if (huart3.hdmarx != NULL)
  {
    __HAL_DMA_DISABLE_IT(huart3.hdmarx, DMA_IT_HT);
  }

  /* 加固 3 & 4：必须成对关闭 CR3.EIE 与 CR1.PEIE！
   * 原因（stm32f4xx_hal_uart.c 源码核实）：HAL_UARTEx_ReceiveToIdle_DMA 默认置位 PEIE；
   * 若仅清 EIE 而不清 PEIE，底盘/步进电机 EMI 触发 FE/NE/ORE 时 HAL_UART_IRQHandler 会进入错误分支
   * 因 ErrorCode==0 直接提前 return，导致 IDLE 标志永远未清而触发 100% 中断重入死锁！
   * 成对清零后，IDLE 分支中的 __HAL_UART_CLEAR_IDLEFLAG(读SR+读DR) 会自动一并清除错误标志。
   */
  CLEAR_BIT(huart3.Instance->CR3, USART_CR3_EIE);
  CLEAR_BIT(huart3.Instance->CR1, USART_CR1_PEIE);
}

/* 内部辅助：校验并解析已拷贝出的连续 12 字节帧，返回 1=合法，0=非法 */
static uint8_t Vision_ParseFrame(const uint8_t frame[VISION_FRAME_LEN])
{
  uint8_t  xor_chk = 0;
  uint8_t  i;
  uint16_t cx;
  uint16_t cy;
  uint16_t area;

  if ((frame[0] != VISION_FRAME_HEADER0) ||
      (frame[1] != VISION_FRAME_HEADER1) ||
      (frame[2] != VISION_FRAME_LEN)     ||
      (frame[3] != VISION_FRAME_TYPE_BLOB) ||
      (frame[11] != VISION_FRAME_TAIL))
  {
    return 0U;
  }

  for (i = 0; i < 10U; i++)
  {
    xor_chk ^= frame[i];
  }
  if (xor_chk != frame[10])
  {
    return 0U;
  }

  /* Little-Endian 解包 cx / cy / area */
  cx   = (uint16_t)((uint16_t)frame[4] | ((uint16_t)frame[5] << 8));
  cy   = (uint16_t)((uint16_t)frame[6] | ((uint16_t)frame[7] << 8));
  area = (uint16_t)((uint16_t)frame[8] | ((uint16_t)frame[9] << 8));

  s_vision_data.cx        = cx;
  s_vision_data.cy        = cy;
  s_vision_data.area      = area;
  s_vision_data.frame_cnt++;
  s_fps_frames++;
  s_last_valid_ms         = HAL_GetTick();
  s_vision_data.valid     = 1U;

  if (area > 0U)
  {
    s_vision_data.target_found = 1U;
    s_vision_data.state        = VISION_STATE_OK;
  }
  else
  {
    s_vision_data.target_found = 0U;
    s_vision_data.state        = VISION_STATE_NO_TGT;
  }

  return 1U;
}

/* ===================== 外部接口实现 ===================== */
void Vision_Init(void)
{
  s_vision_data.cx           = 0;
  s_vision_data.cy           = 0;
  s_vision_data.area         = 0;
  s_vision_data.frame_cnt    = 0;
  s_vision_data.err_cnt      = 0;
  s_vision_data.uart_err_cnt = 0;
  s_vision_data.chk_err_cnt  = 0;
  s_vision_data.sync_err_cnt = 0;
  s_vision_data.last_bad[0]  = 0;
  s_vision_data.last_bad[1]  = 0;
  s_vision_data.last_bad[2]  = 0;
  s_vision_data.last_bad[3]  = 0;
  s_vision_data.fps          = 0;
  s_vision_data.valid        = 0;
  s_vision_data.target_found = 0;
  s_vision_data.state        = VISION_STATE_TIMEOUT;

  s_last_valid_ms = 0;
  s_fps_tick_ms   = HAL_GetTick();
  s_fps_frames    = 0;

  Vision_StartRxDma();
}

void Vision_Update(void)
{
  uint32_t now_ms;
  uint16_t wpos;
  uint16_t rpos;
  uint16_t avail;
  uint8_t  frame[VISION_FRAME_LEN];
  uint8_t  i;
  uint8_t  next_b;
  uint8_t  resync_counted = 0U;

  /* 0. 守护 DMA 接收状态：仅当错误回调请求复位或 DMA 意外退出 BUSY_RX 时才安全重启 */
  if ((s_uart_need_rst != 0U) || (huart3.RxState != HAL_UART_STATE_BUSY_RX))
  {
    HAL_UART_AbortReceive(&huart3);
    Vision_StartRxDma();
  }

  /* 1. 主循环处理环形缓冲中新到的数据（支持绕回与多帧连发） */
  if (s_rx_ready != 0U)
  {
    s_rx_ready = 0U;
  }

  if (huart3.hdmarx != NULL)
  {
    wpos = (uint16_t)((VISION_DMA_BUF_SIZE - __HAL_DMA_GET_COUNTER(huart3.hdmarx)) % VISION_DMA_BUF_SIZE);
  }
  else
  {
    wpos = s_dma_write_pos;
  }

  rpos = s_dma_read_pos;
  if (wpos != rpos)
  {
    if (wpos >= rpos)
    {
      avail = (uint16_t)(wpos - rpos);
    }
    else
    {
      avail = (uint16_t)(VISION_DMA_BUF_SIZE - rpos + wpos);
    }

    while (avail >= VISION_FRAME_LEN)
    {
      next_b = s_dma_buf[(uint16_t)((rpos + 1U) % VISION_DMA_BUF_SIZE)];
      if ((s_dma_buf[rpos] == VISION_FRAME_HEADER0) && (next_b == VISION_FRAME_HEADER1))
      {
        /* 先按环形索引拷贝出连续 12 字节再校验解析，彻底解决绕回边界问题 */
        for (i = 0; i < VISION_FRAME_LEN; i++)
        {
          frame[i] = s_dma_buf[(uint16_t)((rpos + i) % VISION_DMA_BUF_SIZE)];
        }

        if (Vision_ParseFrame(frame) != 0U)
        {
          rpos           = (uint16_t)((rpos + VISION_FRAME_LEN) % VISION_DMA_BUF_SIZE);
          avail          = (uint16_t)(avail - VISION_FRAME_LEN);
          resync_counted = 0U;
        }
        else
        {
          /* 帧头命中但长度/类型/尾/XOR 校验失败：计 1 次错帧并滑窗重同步 */
          s_vision_data.err_cnt++;
          s_vision_data.chk_err_cnt++;
          s_vision_data.last_bad[0] = frame[2];
          s_vision_data.last_bad[1] = frame[3];
          s_vision_data.last_bad[2] = frame[10];
          s_vision_data.last_bad[3] = frame[11];
          rpos           = (uint16_t)((rpos + 1U) % VISION_DMA_BUF_SIZE);
          avail          = (uint16_t)(avail - 1U);
          resync_counted = 1U;
        }
      }
      else
      {
        /* 连续垃圾字节段只记 1 次失步错帧，并记录前 4 字节方便诊断 */
        if (resync_counted == 0U)
        {
          s_vision_data.err_cnt++;
          s_vision_data.sync_err_cnt++;
          s_vision_data.last_bad[0] = s_dma_buf[rpos];
          s_vision_data.last_bad[1] = s_dma_buf[(uint16_t)((rpos + 1U) % VISION_DMA_BUF_SIZE)];
          s_vision_data.last_bad[2] = s_dma_buf[(uint16_t)((rpos + 2U) % VISION_DMA_BUF_SIZE)];
          s_vision_data.last_bad[3] = s_dma_buf[(uint16_t)((rpos + 3U) % VISION_DMA_BUF_SIZE)];
          resync_counted = 1U;
        }
        rpos  = (uint16_t)((rpos + 1U) % VISION_DMA_BUF_SIZE);
        avail = (uint16_t)(avail - 1U);
      }
    }

    s_dma_read_pos = rpos;
  }

  /* 2. 超时判定：>500ms 无合法帧 -> vision_valid = 0 (TIMEOUT) */
  now_ms = HAL_GetTick();
  if ((s_vision_data.valid != 0U) && ((now_ms - s_last_valid_ms) > VISION_TIMEOUT_MS))
  {
    s_vision_data.valid        = 0U;
    s_vision_data.target_found = 0U;
    s_vision_data.state        = VISION_STATE_TIMEOUT;
  }

  /* 3. 每 1000ms 更新一次实测 FPS */
  if ((now_ms - s_fps_tick_ms) >= 1000U)
  {
    s_vision_data.fps = (uint16_t)s_fps_frames;
    s_fps_frames      = 0U;
    s_fps_tick_ms     = now_ms;
  }
}

const Vision_Data_t *Vision_GetData(void)
{
  return &s_vision_data;
}

uint8_t Vision_IsValid(void)
{
  return s_vision_data.valid;
}

/* ===================== HAL 中断回调与 B1 统一错误分发处理 ===================== */
/* 主工程无其他外设使用 RxEventCallback，回调归属唯一、零冲突；ISR 严禁解析帧、刷 OLED、控云台 */
void HAL_UARTEx_RxEventCallback(UART_HandleTypeDef *huart, uint16_t Size)
{
  if (huart->Instance == USART3)
  {
    /* 仅记录 DMA 写位置并置帧就绪标志，立即退出 */
    s_dma_write_pos = (uint16_t)(Size % VISION_DMA_BUF_SIZE);
    s_rx_ready      = 1U;
  }
}

/* B1：全工程仅在 comm_uart.c 保留一处 HAL_UART_ErrorCallback，USART3 分支分发至此函数 */
void Vision_OnUartError(UART_HandleTypeDef *huart)
{
  if ((huart != NULL) && (huart->Instance == USART3))
  {
    /* 中断内只清硬件错误标志、计错并置复位 DMA 标志，立即退出；由主循环 Abort 后安全重启 DMA */
    __HAL_UART_CLEAR_OREFLAG(huart);
    __HAL_UART_CLEAR_FEFLAG(huart);
    __HAL_UART_CLEAR_NEFLAG(huart);
    __HAL_UART_CLEAR_PEFLAG(huart);
    s_vision_data.err_cnt++;
    s_vision_data.uart_err_cnt++;
    s_uart_need_rst = 1U;
  }
}
