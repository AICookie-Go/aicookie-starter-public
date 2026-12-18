/*
 * board_pins_sim.h — **仅用于模拟器**的仿真引脚（不是真板引脚表！）
 *
 * ⚠️ 这个文件里的引脚**没有任何硬件依据**，纯粹是为了在没有 S3 开发板时，
 *    让 esp-emu + cosim lcd-view 能把 UI 渲染成 PNG，从而验证「画面画对了没」。
 *
 * 使用条件（两个都满足才生效）：
 *   1) 构建时打开 CONFIG_AICOOKIE_SIM_PANEL（见 main/Kconfig.projbuild，默认关）；
 *   2) 真板引脚表仍未交付（BOARD_PINS_READY == 0）。
 *
 * 真板引脚表一旦交付：改 board_pins.h 并置 BOARD_PINS_READY=1，
 * 本文件随即失效（pins_assigned() 优先走真表），**不要**把这里的值抄进 board_pins.h。
 *
 * 取值只需满足两件事：不与 S3 的 USB(GPIO19/20)、strapping(GPIO0/3/45/46) 冲突，
 * 且能在 cosim lcd-view 的 --cs/--dc 里对上。改这里必须同步改 tools/sim_smoke.sh。
 */
#pragma once

#include "board_pins.h"

#define BOARD_SIM_LCD_SCLK 12
#define BOARD_SIM_LCD_MOSI 11
#define BOARD_SIM_LCD_CS   10
#define BOARD_SIM_LCD_DC    9
#define BOARD_SIM_LCD_RST  14
#define BOARD_SIM_LCD_BL   13

/* 仿真面板的 SPI 时钟：调低是为了让 cosim 侧稳定跟上，真板用 board_port.c 里的值。 */
#define BOARD_SIM_LCD_SPI_HZ (20 * 1000 * 1000)

/*
 * 仿真按键引脚。同样**没有任何硬件依据**，只是为了能用
 * `cosim-tcp.py PORT press --pin N` 在模拟器里走完
 * GPIO → 消抖 FSM → 事件队列 → LVGL 焦点 的完整链路，
 * 从而在没有真板时验证按键交互。
 *
 * 选取原则：避开 0/3/45/46（strapping）、19/20（USB）、9–14（仿真面板）。
 */
#define BOARD_SIM_KEY_A     4
#define BOARD_SIM_KEY_B     5
#define BOARD_SIM_KEY_AUX   6
#define BOARD_SIM_KEY_UP    7
#define BOARD_SIM_KEY_DOWN  8
#define BOARD_SIM_KEY_LEFT  15
#define BOARD_SIM_KEY_RIGHT 16
