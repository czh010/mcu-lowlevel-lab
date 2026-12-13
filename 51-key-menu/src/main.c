/*
 * main.c - 51 单片机按键 + 多级菜单验证程序
 *
 * 硬件：STC89C52 / AT89S52 @ 11.0592MHz
 *       P3.2/P3.3/P3.4  三键（上/下/确认，低有效）
 *       P0 高 4 位 + P2.0~P2.2  LCD1602（4 位模式）
 *       P1.0  LED（低电平点亮）
 *
 * 结构：主循环做"节拍调度"，10ms 扫键、菜单参数控制 LED 闪烁周期，
 *       所有耗时操作都不在中断里做。
 */
#include "mcu.h"
#include "timer.h"
#include "key.h"
#include "menu.h"
#include "lcd1602.h"

#define LED P1_0

/* 可调参数：由菜单直接修改，主循环读取 */
static int16_t s_blink_ms = 500;
static int16_t s_report_s  = 5;

static void on_display_enter(void)
{
    lcd_clear();
}

static void on_about_enter(void)
{
    lcd_puts_at(0x00, "51 menu demo    ", 16);
    lcd_puts_at(0x40, "czh010  v1.0    ", 16);
}

/* 叶子节点表：可调参数直接指向全局变量 */
static menu_node_t s_display_items[] = {
    /* label        children count on_enter  value        min  max  step */
    { "Blink(ms)",  0,       0,    0,        &s_blink_ms,  100, 2000, 100 },
    { "Report(s)",  0,       0,    0,        &s_report_s,  1,   60,   1   },
};

static menu_node_t s_root_items[] = {
    { "Display",  s_display_items, 2, on_display_enter, 0, 0,   0,    0 },
    { "About",    0,               0, on_about_enter,   0, 0,   0,    0 },
};

void main(void)
{
    uint32_t last_key_ms = 0;
    uint32_t last_led_ms = 0;
    uint8_t  led_on = 0;

    timer0_init_1ms();
    lcd_init();
    key_init();
    menu_init(s_root_items, (uint8_t)(sizeof(s_root_items) / sizeof(s_root_items[0])));

    for (;;) {
        const uint32_t now = g_tick_ms;

        /* 10ms 固定节拍扫键：与按键消抖的时间常数强绑定，不能随负载变化 */
        if ((uint32_t)(now - last_key_ms) >= 10) {
            last_key_ms = now;
            menu_handle_key(key_scan());
        }

        /* LED 闪烁周期由菜单参数决定，长按连发可快速调整 */
        if ((uint32_t)(now - last_led_ms) >= (uint32_t)s_blink_ms) {
            last_led_ms = now;
            led_on = (uint8_t)!led_on;
            LED = led_on ? 0 : 1;
        }
    }
}
