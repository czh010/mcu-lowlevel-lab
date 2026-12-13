/*
 * board.h - 板级引脚定义（与原理图一一对应，改板只改这里）
 */
#ifndef BOARD_H
#define BOARD_H

#include "stm32f1xx_hal.h"

/* 板载 LED：PC13，低电平点亮 */
#define LED_GPIO_PORT   GPIOC
#define LED_GPIO_CLK_EN __HAL_RCC_GPIOC_CLK_ENABLE()
#define LED_PIN         GPIO_PIN_13

#define LED_ON()        HAL_GPIO_WritePin(LED_GPIO_PORT, LED_PIN, GPIO_PIN_RESET)
#define LED_OFF()       HAL_GPIO_WritePin(LED_GPIO_PORT, LED_PIN, GPIO_PIN_SET)
#define LED_TOGGLE()    HAL_GPIO_TogglePin(LED_GPIO_PORT, LED_PIN)

/* USART1：PA9=TX PA10=RX，接 USB-TTL 调试 */
#define UART_INSTANCE   USART1
#define UART_BAUDRATE   115200U

#endif /* BOARD_H */
