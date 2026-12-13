/*
 * menu.c - 树形菜单导航
 *
 * 导航模型：
 *   - 用"索引栈"记录每一层的焦点，深度即层级；
 *   - 短按 OK：有子节点则入栈，可调参数则进入调节态；
 *   - 长按 OK：出栈返回上一层（根层则无动作）；
 *   - 调节态下 UP/DOWN 修改数值，OK 退出调节。
 */
#include "menu.h"
#include "lcd1602.h"

#define MENU_MAX_DEPTH 4
#define LCD_WIDTH      16

typedef struct {
    const menu_node_t *items;    /* 当前层节点的数组首地址 */
    uint8_t            count;
    uint8_t            focus;
} menu_level_t;

static menu_level_t s_stack[MENU_MAX_DEPTH];
static uint8_t s_depth;          /* 当前层下标，0 为根层 */
static uint8_t s_editing;        /* 1 = 正在调节参数 */

static const menu_node_t *current_items(void) { return s_stack[s_depth].items; }
static uint8_t current_count(void)          { return s_stack[s_depth].count; }
static uint8_t current_focus(void)          { return s_stack[s_depth].focus; }

static void int_to_str(int16_t v, char *buf)
{
    /* 51 上引入 printf 代价较大，这里手写定点整数转字符串（含负号） */
    char tmp[6];
    uint8_t n = 0, i = 0;
    uint8_t neg = 0;

    if (v < 0) {
        neg = 1;
        v = (int16_t)(-v);
    }
    if (v == 0) {
        tmp[n++] = '0';
    }
    while (v > 0 && n < sizeof(tmp)) {
        tmp[n++] = (char)('0' + (v % 10));
        v = (int16_t)(v / 10);
    }
    if (neg) {
        tmp[n++] = '-';
    }
    while (n) {
        buf[i++] = tmp[--n];
    }
    buf[i] = '\0';
}

void menu_render(void)
{
    const menu_node_t *items = current_items();
    const uint8_t count = current_count();
    const uint8_t focus = current_focus();
    const menu_node_t *cur = &items[focus];
    char line[LCD_WIDTH + 1];

    /* 第一行：层标题 + 光标标记 */
    line[0] = s_editing ? '*' : '[';
    {
        uint8_t i = 1;
        const char *p = cur->label;
        while (*p && i < LCD_WIDTH - 3) {
            line[i++] = *p++;
        }
        while (i < LCD_WIDTH - 1) {
            line[i++] = ' ';
        }
        line[LCD_WIDTH - 1] = s_editing ? '*' : ']';
        line[LCD_WIDTH] = '\0';
    }
    lcd_puts_at(0x00, line, LCD_WIDTH);

    /* 第二行：参数值或上下相邻项提示 */
    if (cur->value) {
        int_to_str(*cur->value, line);
        lcd_puts_at(0x40, line, LCD_WIDTH);
    } else {
        uint8_t i = 0;
        if (count > 1) {
            const menu_node_t *prev = &items[(focus + count - 1) % count];
            const char *p = prev->label;
            line[i++] = '<';
            while (*p && i < LCD_WIDTH - 2) {
                line[i++] = *p++;
            }
            while (i < LCD_WIDTH) {
                line[i++] = ' ';
            }
            line[LCD_WIDTH] = '\0';
            lcd_puts_at(0x40, line, LCD_WIDTH);
        } else {
            lcd_puts_at(0x40, "                ", LCD_WIDTH);
        }
    }
}

void menu_init(const menu_node_t *root_children, uint8_t count)
{
    uint8_t i;
    for (i = 0; i < MENU_MAX_DEPTH; i++) {
        s_stack[i].items = root_children;
        s_stack[i].count = 0;
        s_stack[i].focus = 0;
    }
    s_stack[0].items = root_children;
    s_stack[0].count = count;
    s_depth = 0;
    s_editing = 0;
    lcd_clear();
    menu_render();
}

static void move_focus(int8_t dir)
{
    uint8_t count = current_count();
    int8_t  idx;

    if (count == 0) {
        return;
    }
    idx = (int8_t)current_focus() + dir;
    /* 环形滚动：到头回绕，避免用户"卡"在列表两端 */
    if (idx < 0) {
        idx = (int8_t)(count - 1);
    } else if (idx >= (int8_t)count) {
        idx = 0;
    }
    s_stack[s_depth].focus = (uint8_t)idx;
}

static void adjust_value(int8_t dir)
{
    const menu_node_t *cur = &current_items()[current_focus()];
    int16_t next = (int16_t)(*cur->value + dir * cur->step);

    if (next < cur->min) {
        next = cur->min;
    } else if (next > cur->max) {
        next = cur->max;
    }
    *cur->value = next;
}

void menu_handle_key(key_msg_t msg)
{
    const menu_node_t *cur;

    if (msg.ev == KEY_EV_NONE || msg.id == KEY_ID_NONE) {
        return;
    }
    cur = &current_items()[current_focus()];

    /* 调节态：UP/DOWN 改值，OK 退出 */
    if (s_editing) {
        if (msg.ev == KEY_EV_SHORT || msg.ev == KEY_EV_REPEAT) {
            if (msg.id == KEY_ID_UP) {
                adjust_value(+1);
            } else if (msg.id == KEY_ID_DOWN) {
                adjust_value(-1);
            } else if (msg.id == KEY_ID_OK) {
                s_editing = 0;
                if (cur->on_enter) {
                    cur->on_enter();
                }
            }
        }
        menu_render();
        return;
    }

    switch (msg.id) {
    case KEY_ID_UP:
    case KEY_ID_DOWN:
        /* 连发事件同样参与滚动，长按可快速翻列表 */
        move_focus((msg.id == KEY_ID_UP) ? +1 : -1);
        break;

    case KEY_ID_OK:
        if (msg.ev == KEY_EV_LONG) {
            if (s_depth > 0) {
                s_depth--;
            }
        } else if (cur->children && cur->count) {
            if (s_depth + 1 < MENU_MAX_DEPTH) {
                s_depth++;
                s_stack[s_depth].items = cur->children;
                s_stack[s_depth].count = cur->count;
                s_stack[s_depth].focus = 0;
                if (cur->on_enter) {
                    cur->on_enter();
                }
            }
        } else if (cur->value) {
            s_editing = 1;
        } else if (cur->on_enter) {
            cur->on_enter();
        }
        break;

    default:
        break;
    }
    menu_render();
}
