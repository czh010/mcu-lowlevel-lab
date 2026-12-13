/*
 * usart.h - 串口 + DMA 收发的应用接口
 *
 * 帧格式（小端）：
 *   0xAA 0x55 | LEN(2B) | PAYLOAD(LEN) | CRC8
 *   CRC8 采用 Dallas/Maxim 多项式 0x31，初值 0x00
 */
#ifndef USART_H
#define USART_H

#include <stdint.h>
#include "stm32f1xx_hal.h"

extern UART_HandleTypeDef huart1;
extern DMA_HandleTypeDef hdma_usart1_rx;
extern DMA_HandleTypeDef hdma_usart1_tx;

void     MX_USART1_UART_Init(void);
void     usart_start_rx(void);
uint16_t usart_available(void);
uint16_t usart_read(uint8_t *buf, uint16_t len);
HAL_StatusTypeDef usart_send_frame(const uint8_t *payload, uint16_t len);

/* 主循环调用：从环形队列解析完整帧，解析到一帧就回调 app_on_frame() */
void     usart_poll_parse(void);

/* 由应用层实现：收到一帧合法数据时被调用（已在中断上下文中，勿做阻塞操作） */
void app_on_frame(const uint8_t *payload, uint16_t len);

/* 统计：帧错误 / CRC 错误，便于现场判断链路质量 */
typedef struct {
    uint32_t rx_frames;
    uint32_t crc_errors;
    uint32_t len_errors;
    uint32_t overflows;
} usart_stats_t;

const usart_stats_t *usart_get_stats(void);

#endif /* USART_H */
