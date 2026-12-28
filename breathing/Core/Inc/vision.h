#ifndef __VISION_H
#define __VISION_H

#include "main.h"

/* ===================== 视觉协议常量（G04 定死，与 MaixPy 完全一致） ===================== */
#define VISION_FRAME_HEADER0    0xAAU
#define VISION_FRAME_HEADER1    0x55U
#define VISION_FRAME_LEN        12U     /* 12 字节定长二进制帧 */
#define VISION_FRAME_TYPE_BLOB  0x01U   /* 0x01 = 色块坐标帧 */
#define VISION_FRAME_TAIL       0x0DU
#define VISION_TIMEOUT_MS       500U    /* >500ms 无合法帧 -> vision_valid = 0 (TIMEOUT) */
#define VISION_DMA_BUF_SIZE     256U    /* Circular DMA 环形接收缓冲（可缓存 21 帧防溢出） */

/* ===================== 视觉链路状态 ===================== */
typedef enum
{
  VISION_STATE_TIMEOUT = 0,  /* >500ms 无合法帧，断链/停发 (valid = 0) */
  VISION_STATE_NO_TGT  = 1,  /* 链路正常，但收到无目标标志帧 area == 0 (valid = 1, target_found = 0) */
  VISION_STATE_OK      = 2   /* 链路正常且检测到色块 area > 0 (valid = 1, target_found = 1) */
} Vision_State_t;

/* ===================== 视觉解析数据结构体 ===================== */
typedef struct
{
  uint16_t       cx;            /* 目标中心 X (0~319) */
  uint16_t       cy;            /* 目标中心 Y (0~239) */
  uint16_t       area;          /* 目标面积 (0=无目标) */
  uint32_t       frame_cnt;     /* 累计合法帧数 */
  uint32_t       err_cnt;       /* 累计错帧/校验失败数 */
  uint32_t       uart_err_cnt;  /* 硬件 UART 错误回调次数 (ORE/FE/NE/PE) */
  uint32_t       chk_err_cnt;   /* 找到帧头但校验失败次数 */
  uint32_t       sync_err_cnt;  /* 失步滑窗次数 */
  uint8_t        last_bad[4];   /* 最近一次异常时的前 4 个原始字节(诊断用) */
  uint16_t       fps;           /* 实测每秒合法帧率 */
  uint8_t        valid;         /* 1=500ms 内有合法帧，0=超时 (供 F04 跟随安全使用) */
  uint8_t        target_found;  /* 1=valid 且 area > 0，0=无目标或超时 */
  Vision_State_t state;         /* 当前链路状态 */
} Vision_Data_t;

/* ===================== 外部接口 ===================== */
void Vision_Init(void);                                /* 启动 USART3 IDLE + Circular DMA 接收 */
void Vision_Update(void);                              /* 主循环调用：从环形缓冲拷贝帧、校验解析、统计帧率与超时 */
const Vision_Data_t *Vision_GetData(void);             /* 获取最新视觉解析数据只读指针 */
uint8_t Vision_IsValid(void);                          /* 链路是否有效 (1=有效，0=超时) */
void Vision_OnUartError(UART_HandleTypeDef *huart);    /* B1 统一 UART 错误分发入口（由 comm_uart.c 调用） */

#endif
