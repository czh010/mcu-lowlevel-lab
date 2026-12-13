/*
 * key.c - 三键扫描状态机
 *
 * 状态迁移（每个 10ms 节拍推进一次）：
 *
 *   IDLE --(读到低电平)--> DEBOUNCE --(连续 CONF_TICKS 次低)--> PRESSED
 *   DEBOUNCE --(中途变高)--> IDLE                      (毛刺，直接丢弃)
 *   PRESSED --(累计 LONG_TICKS)--> 发 LONG --> REPEAT
 *   REPEAT  --(每 REPEAT_TICKS)--> 发 REPEAT
 *   PRESSED/REPEAT --(读到高电平)--> RELEASE --(连续 CONF_TICKS 次高)--> IDLE
 *   RELEASE --(中途又变低)--> PRESSED                   (抖动，恢复按下态)
 *
 * 为什么用"计数确认"而不是 delay 消抖：delay 会阻塞主循环，导致 LCD 刷新
 * 与串口收包一起被拖慢；计数法把消抖摊到多个 10ms 节拍里，主循环始终非阻塞。
 */
#include "mcu.h"
#include "key.h"

#define TICKS_PER_10MS   1     /* 调用周期即 10ms */
#define CONF_TICKS       3     /* 30ms 稳定确认 */
#define LONG_TICKS       80    /* 800ms 判定长按 */
#define REPEAT_TICKS     10    /* 长按后 100ms 连发 */

typedef enum {
    KS_IDLE = 0,
    KS_DEBOUNCE,
    KS_PRESSED,
    KS_REPEAT,
    KS_RELEASE
} key_state_t;

typedef struct {
    key_state_t state;
    uint16_t    counter;   /* 消抖计数 / 长按计数 */
    uint16_t    repeat_cnt;
} key_ctx_t;

static key_ctx_t s_keys[KEY_ID_MAX];

static uint8_t key_read_mask(void)
{
    /* 低电平按下，这里统一转成"1 表示按下" */
    return (uint8_t)(~KEY_PORT) & (KEY_UP_MASK | KEY_DOWN_MASK | KEY_OK_MASK);
}

static uint8_t key_mask_of(key_id_t id)
{
    switch (id) {
    case KEY_ID_UP:   return KEY_UP_MASK;
    case KEY_ID_DOWN: return KEY_DOWN_MASK;
    case KEY_ID_OK:   return KEY_OK_MASK;
    default:          return 0;
    }
}

void key_init(void)
{
    uint8_t i;
    for (i = 0; i < KEY_ID_MAX; i++) {
        s_keys[i].state = KS_IDLE;
        s_keys[i].counter = 0;
        s_keys[i].repeat_cnt = 0;
    }
}

/* 单键状态机：返回本拍产生的事件 */
static key_event_t key_step(key_ctx_t *k, uint8_t pressed)
{
    switch (k->state) {
    case KS_IDLE:
        if (pressed) {
            k->state = KS_DEBOUNCE;
            k->counter = 1;
        }
        break;

    case KS_DEBOUNCE:
        if (pressed) {
            if (++k->counter >= CONF_TICKS) {
                k->state = KS_PRESSED;
                k->counter = 0;
                k->repeat_cnt = 0;
            }
        } else {
            k->state = KS_IDLE;   /* 毛刺，丢弃 */
            k->counter = 0;
        }
        break;

    case KS_PRESSED:
        if (!pressed) {
            k->state = KS_RELEASE;
            k->counter = 1;
            return KEY_EV_SHORT;
        }
        if (++k->counter >= LONG_TICKS) {
            k->state = KS_REPEAT;
            k->counter = 0;
            return KEY_EV_LONG;
        }
        break;

    case KS_REPEAT:
        if (!pressed) {
            k->state = KS_RELEASE;
            k->counter = 1;
            break;
        }
        if (++k->repeat_cnt >= REPEAT_TICKS) {
            k->repeat_cnt = 0;
            return KEY_EV_REPEAT;
        }
        break;

    case KS_RELEASE:
        if (pressed) {
            k->state = KS_PRESSED;  /* 释放抖动，回到按下态继续计时 */
            k->counter = 0;
        } else if (++k->counter >= CONF_TICKS) {
            k->state = KS_IDLE;
            k->counter = 0;
        }
        break;

    default:
        k->state = KS_IDLE;
        break;
    }
    return KEY_EV_NONE;
}

key_msg_t key_scan(void)
{
    static const key_id_t order[3] = {KEY_ID_UP, KEY_ID_DOWN, KEY_ID_OK};
    key_msg_t msg = {KEY_ID_NONE, KEY_EV_NONE};
    const uint8_t mask = key_read_mask();
    uint8_t i;

    for (i = 0; i < 3; i++) {
        key_id_t id = order[i];
        key_event_t ev = key_step(&s_keys[id], (mask & key_mask_of(id)) ? 1 : 0);
        if (ev != KEY_EV_NONE && msg.ev == KEY_EV_NONE) {
            msg.id = id;
            msg.ev = ev;
        }
    }
    (void)TICKS_PER_10MS;
    return msg;
}
