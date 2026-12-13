/*
 * timer.h - Timer0 1ms 系统节拍
 */
#ifndef TIMER_H
#define TIMER_H

#include <stdint.h>

/* 提供 1ms 时基，并使能全局中断；11.0592MHz 晶振 */
void timer0_init_1ms(void);

/* 自增的系统毫秒计数，中断中累加，主循环只读 */
extern volatile uint32_t g_tick_ms;

#endif /* TIMER_H */
