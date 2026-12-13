/*
 * key.h - 按键扫描：状态机 + 消抖 + 长按/连发
 *
 * 调用约定：key_scan() 必须每 10ms 调用一次（由主循环按 g_tick_ms 控制节拍），
 *           内部所有时间常数都以"10ms 为单位"表达。
 */
#ifndef KEY_H
#define KEY_H

#include <stdint.h>

typedef enum {
    KEY_ID_NONE = 0,
    KEY_ID_UP,
    KEY_ID_DOWN,
    KEY_ID_OK,
    KEY_ID_MAX
} key_id_t;

typedef enum {
    KEY_EV_NONE = 0,
    KEY_EV_SHORT,   /* 按下并释放（短按） */
    KEY_EV_REPEAT,  /* 长按后每 100ms 连发一次 */
    KEY_EV_LONG     /* 长按满 800ms 的首次事件 */
} key_event_t;

typedef struct {
    key_id_t   id;
    key_event_t ev;
} key_msg_t;

void key_init(void);

/* 返回本周期产生的按键事件；无事件时 ev == KEY_EV_NONE */
key_msg_t key_scan(void);

#endif /* KEY_H */
