/*
 * board_port.h — 板级端口（显示 + LVGL 运行时）
 *
 * 与旧的 display_port 的区别：
 *   - 真机是 ESP32-S3，**产品无触摸**（上游《硬件与底层驱动》第 1 节未列触摸），
 *     所以这里不注册任何 pointer indev；输入全部来自物理按键（input_abstraction）。
 *   - 引脚从 board_pins.h 读，引脚表未交付时走降级路径（无显示，逻辑仍可跑）。
 */
#pragma once

#include "lvgl.h"

enum { SCREEN_WIDTH = 320, SCREEN_HEIGHT = 240 };

/* 初始化 LVGL 与显示。引脚未配置时只初始化 LVGL，不注册真实面板。 */
void board_port_init(void);

/* 显示是否真的初始化成功（引脚表到位且面板就绪）。 */
bool board_port_display_ready(void);
