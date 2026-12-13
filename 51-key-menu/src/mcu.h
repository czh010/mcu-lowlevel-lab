/*
 * mcu.h - 8051 编译器适配层
 *
 * 同一份源码需要同时支持 SDCC（Linux/CI 编译验证）与 Keil C51（板级调试），
 * 两者头文件名与部分关键字不同，这里做最小隔离。
 */
#ifndef MCU_H
#define MCU_H

#ifdef __SDCC
#include <8051.h>
#define MCU_ISR(n) __interrupt(n)
#else
#include <reg52.h>
#define MCU_ISR(n) interrupt n
#endif

/* P3 上三个独立按键，低电平有效（内部上拉） */
#define KEY_PORT      P3
#define KEY_UP_MASK   0x04   /* P3.2 */
#define KEY_DOWN_MASK 0x08   /* P3.3 */
#define KEY_OK_MASK   0x10   /* P3.4 */

/* LCD1602 接口：P0 数据口，P2.0=RS P2.1=RW P2.2=EN（4 位模式只用高 4 位） */
#define LCD_DATA_PORT P0
#define LCD_RS        P2_0
#define LCD_RW        P2_1
#define LCD_EN        P2_2

#endif /* MCU_H */
