/*
 * input_abstraction.h — 物理按键抽象层公共 API
 *
 * 分层：
 *   GPIO 轮询/消抖  ->  纯逻辑 FSM  ->  事件总线  ->  用户回调 / LVGL keypad
 *
 * 关键约定：
 *   1. 所有 GPIO 默认 -1（禁用）。板上到底接哪个脚必须由硬件定案后
 *      通过 menuconfig 或 input_config_t 显式给出，组件不猜引脚。
 *   2. 用户回调运行在 input 任务上下文，**不要在里面直接调 LVGL**；
 *      用 lv_msg / 队列把动作交给 GUI task（示例工程演示了这个模式）。
 *   3. 没有物理键也能用：input_inject_key() 让触摸虚拟键走完全相同的链路。
 */
#pragma once

#include "esp_err.h"
#include "input_types.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    struct {
        int  gpio;       /**< GPIO 号；-1 = 该键未接/禁用 */
        bool active_low; /**< true = 低电平表示按下（最常见） */
    } keys[INPUT_KEY_MAX];

    uint16_t poll_period_ms;      /**< 轮询周期，默认 5 */
    uint16_t debounce_ms;         /**< 消抖时间，默认 20 */
    uint16_t long_press_ms;       /**< 长按阈值，默认 600 */
    uint16_t repeat_delay_ms;     /**< 首次连发等待，默认 400 */
    uint16_t repeat_interval_ms;  /**< 连发间隔，默认 120 */
    uint16_t double_click_ms;     /**< 双击窗口，默认 300 */
    input_click_mode_t click_mode;/**< 默认 IMMEDIATE */

    uint8_t  task_priority;       /**< 默认 3 */
    uint16_t event_queue_len;     /**< 默认 32 */
    bool     log_events;          /**< 调试时打印事件，默认 false */
} input_config_t;

/** 用 Kconfig 里的值填充一份默认配置（GPIO 默认全 -1）。 */
input_config_t input_config_default(void);

/** 初始化。cfg == NULL 时使用 input_config_default()。 */
esp_err_t input_init(const input_config_t *cfg);

/** 反初始化：停 timer、删任务、释放队列、复位 GPIO。 */
esp_err_t input_deinit(void);

/** 注册唯一的用户监听者（后注册的覆盖先注册的）。cb == NULL 可注销。 */
esp_err_t input_set_listener(input_event_cb_t cb, void *ctx);

/**
 * 注入一次按键电平变化（触摸虚拟键 / 单元测试 / 远程调试用）。
 * 走的是和物理 GPIO 完全相同的 FSM 与事件总线。
 */
esp_err_t input_inject_key(input_key_t key, bool pressed);

/** 查询某个键当前稳定电平（已消抖）。未启用的键恒返回 false。 */
bool input_is_key_pressed(input_key_t key);

/** 仅供 LVGL 适配层使用：订阅原始 PRESS/RELEASE 边沿。 */
typedef void (*input_raw_hook_t)(input_key_t key, bool pressed);
esp_err_t input_set_raw_hook(input_raw_hook_t hook);

#ifdef __cplusplus
}
#endif
