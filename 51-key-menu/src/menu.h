/*
 * menu.h - 多级菜单引擎（数据驱动的树形结构，不含任何 UI 细节）
 *
 * 设计目标：菜单结构用 const 数组描述，增删项不改动导航逻辑；
 *           引擎只产出"当前应显示什么"，渲染交给 lcd1602.c。
 */
#ifndef MENU_H
#define MENU_H

#include <stdint.h>
#include "key.h"

typedef struct menu_node menu_node_t;

struct menu_node {
    const char        *label;      /* 显示文本，最长 14 字符（16 列减 2 列光标） */
    const menu_node_t *children;   /* NULL 表示叶子节点 */
    uint8_t            count;      /* children 数量 */
    void             (*on_enter)(void);  /* 进入或确认时回调 */
    int16_t           *value;      /* 非 NULL 表示可调参数 */
    int16_t            min;
    int16_t            max;
    int16_t            step;
};

void menu_init(const menu_node_t *root_children, uint8_t count);

/* 处理一个按键消息，内部自动刷新显示 */
void menu_handle_key(key_msg_t msg);

/* 强制重绘（参数被外部修改、或从其它界面返回时调用） */
void menu_render(void);

#endif /* MENU_H */
