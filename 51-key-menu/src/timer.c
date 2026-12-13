/*
 * timer.c - Timer0 模式 1（16 位）产生 1ms 节拍
 *
 * 11.0592MHz / 12 = 921.6kHz 机器周期，1ms 需 922 个机器周期
 * 初值 = 65536 - 922 = 64614 = 0xFC66
 */
#include "mcu.h"
#include "timer.h"

volatile uint32_t g_tick_ms = 0;

void timer0_init_1ms(void)
{
    TMOD &= 0xF0;        /* 保留 Timer1 配置 */
    TMOD |= 0x01;        /* Timer0：模式 1，16 位定时 */
    TH0 = 0xFC;
    TL0 = 0x66;
    ET0 = 1;             /* 允许 Timer0 中断 */
    EA  = 1;
    TR0 = 1;
}

void timer0_isr(void) MCU_ISR(1)
{
    /* 重装初值会有几个周期的抖动，对 10ms 级按键扫描无影响 */
    TH0 = 0xFC;
    TL0 = 0x66;
    g_tick_ms++;
}
