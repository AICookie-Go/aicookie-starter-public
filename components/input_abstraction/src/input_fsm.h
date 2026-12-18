/*
 * input_fsm.h — 纯逻辑按键状态机（无 ESP-IDF / LVGL 依赖）
 *
 * 这一层刻意做成可在 PC 上单测的纯 C：外部喂入"稳定后的电平 + 毫秒时间戳"，
 * 它输出语义事件。这样双击/长按/连发的行为可以脱离硬件验证。
 */
#pragma once

#include "input_types.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    uint16_t          debounce_ms;       /**< 参考值，实际消抖在驱动层做 */
    uint16_t          long_press_ms;     /**< 默认 600 */
    uint16_t          repeat_delay_ms;   /**< 首次连发等待，默认 400（从长按点起算） */
    uint16_t          repeat_interval_ms;/**< 连发间隔，默认 120 */
    uint16_t          double_click_ms;   /**< 双击窗口，默认 300 */
    input_click_mode_t click_mode;       /**< 默认 INPUT_CLICK_IMMEDIATE */
} input_fsm_config_t;

typedef enum {
    INPUT_FSM_PHASE_IDLE = 0,
    INPUT_FSM_PHASE_PRESSED,
    INPUT_FSM_PHASE_LONG_HELD,
} input_fsm_phase_t;

typedef struct {
    input_fsm_phase_t phase;
    bool     level;          /**< 上一次喂入的逻辑电平 */
    uint32_t press_ms;       /**< 按下时刻 */
    uint32_t release_ms;     /**< 抬起时刻（WAIT_DOUBLE 用） */
    uint32_t last_click_ms;  /**< 上次短按时刻（双击判定用） */
    uint32_t last_repeat_ms; /**< 上次连发时刻 */
    uint16_t repeat_count;
    bool     long_fired;
    bool     pending_click;  /**< WAIT_DOUBLE 下等待判定 */
    bool     second_press;   /**< WAIT_DOUBLE：窗口内的第二次按下 */
    bool     seen_once;      /**< 是否已经喂过电平 */
} input_key_fsm_t;

typedef struct {
    input_fsm_config_t cfg;
    input_key_fsm_t    keys[INPUT_KEY_MAX];
    uint32_t           now_ms;
} input_fsm_t;

/** 取一组保守默认值，调用者可只改需要的字段。 */
input_fsm_config_t input_fsm_default_config(void);

/** 初始化/复位整个状态机。 */
void input_fsm_init(input_fsm_t *fsm, const input_fsm_config_t *cfg);

/** 设置当前单调时钟（毫秒）。先设时间再 feed/tick。 */
void input_fsm_set_time(input_fsm_t *fsm, uint32_t now_ms);

/**
 * 显式设置上电初值，不产生事件。
 * 驱动层在初始化时用它把"当前已按住的键"记为基准，避免上电误报。
 */
void input_fsm_set_level(input_fsm_t *fsm, input_key_t key, bool level);

/**
 * 喂入某个按键的稳定电平。
 * 只在电平"变化"时调用即可（内部也会忽略重复电平）。
 */
void input_fsm_feed(input_fsm_t *fsm, input_key_t key, bool level,
                    input_event_cb_t cb, void *ctx);

/**
 * 周期调用（与 feed 用同一时钟），驱动长按 / 连发 / 延迟 CLICK。
 * 建议周期 5~20ms。
 */
void input_fsm_tick(input_fsm_t *fsm, input_event_cb_t cb, void *ctx);

#ifdef __cplusplus
}
#endif
