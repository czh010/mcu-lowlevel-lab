/*
 * lcd1602.h - LCD1602 四线模式驱动
 */
#ifndef LCD1602_H
#define LCD1602_H

#include <stdint.h>

#define LCD_LINE1 0x00
#define LCD_LINE2 0x40

void lcd_init(void);
void lcd_clear(void);
void lcd_set_cursor(uint8_t addr);
void lcd_putc(char c);
void lcd_puts(const char *s);

/* 在指定行打印定长字符串，不足补空格（避免旧字符残留） */
void lcd_puts_at(uint8_t line_addr, const char *s, uint8_t width);

#endif /* LCD1602_H */
