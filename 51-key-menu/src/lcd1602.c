/*
 * lcd1602.c - 4 位数据线模式（只占用 P0 高 4 位）
 *
 * 时序要点：EN 高电平脉宽 > 450ns，指令执行 37us~1.52ms 不等。
 * 这里用软件循环延时，按 11.0592MHz / 12T 估算，单次循环约 1us。
 */
#include "mcu.h"
#include "lcd1602.h"

static void lcd_delay(uint8_t loops)
{
    volatile uint8_t i;
    while (loops--) {
        for (i = 0; i < 8; i++) {
            /* 空循环，靠指令周期凑延时 */
        }
    }
}

static void lcd_pulse_en(void)
{
    LCD_EN = 1;
    lcd_delay(2);
    LCD_EN = 0;
    lcd_delay(2);
}

/* 低 4 位数据搬到 P0 高 4 位后打入 */
static void lcd_write_nibble(uint8_t nibble)
{
    LCD_DATA_PORT = (uint8_t)((LCD_DATA_PORT & 0x0F) | ((nibble & 0x0F) << 4));
    lcd_pulse_en();
}

static void lcd_write(uint8_t value, uint8_t is_data)
{
    LCD_RS = is_data ? 1 : 0;
    LCD_RW = 0;
    lcd_write_nibble((uint8_t)(value >> 4));
    lcd_write_nibble((uint8_t)(value & 0x0F));
    lcd_delay(3);   /* 等待控制器忙完，替代读忙标志（RW 已接地用法） */
}

void lcd_init(void)
{
    LCD_RS = 0;
    LCD_RW = 0;
    lcd_delay(20);          /* 上电等待 >15ms */

    /* 8 位模式下连发三次 0x3，再切 4 位模式是标准唤醒序列 */
    lcd_write_nibble(0x03); lcd_delay(5);
    lcd_write_nibble(0x03); lcd_delay(5);
    lcd_write_nibble(0x03); lcd_delay(5);
    lcd_write_nibble(0x02); /* 进入 4 位模式 */

    lcd_write(0x28, 0);     /* 4 位、2 行、5x8 点阵 */
    lcd_write(0x0C, 0);     /* 开显示、关光标 */
    lcd_write(0x06, 0);     /* 写入后地址自动 +1 */
    lcd_clear();
}

void lcd_clear(void)
{
    lcd_write(0x01, 0);
    lcd_delay(30);          /* 清屏指令耗时最长，约 1.52ms */
}

void lcd_set_cursor(uint8_t addr)
{
    lcd_write((uint8_t)(0x80 | addr), 0);
}

void lcd_putc(char c)
{
    lcd_write((uint8_t)c, 1);
}

void lcd_puts(const char *s)
{
    while (*s) {
        lcd_putc(*s++);
    }
}

void lcd_puts_at(uint8_t line_addr, const char *s, uint8_t width)
{
    uint8_t i = 0;
    lcd_set_cursor(line_addr);
    while (i < width) {
        if (*s) {
            lcd_putc(*s++);
        } else {
            lcd_putc(' ');
        }
        i++;
    }
}
