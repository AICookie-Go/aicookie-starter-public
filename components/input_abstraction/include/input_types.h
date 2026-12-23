/*
 * input_types.h — 逻辑按键与事件类型定义
 *
 * 设计原则：硬件无关。GPIO 层、触摸模拟层、测试注入层都只产出这里定义的
 * 逻辑按键与电平，上层（FSM / LVGL）不依赖任何具体芯片或引脚。
 */
#pragma once

#include <stdint.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * 逻辑按键。
 *
 * 板上有 11 个键，但只分两类，**玩法只看得到第一类**：
 *   玩法输入（8）：A / B / AUX1 / AUX2 / 上 / 下 / 左 / 右
 *   系统键（3）  ：侧键 1（GPIO0，兼 BOOT）、侧键 2（音量减 / 进配网）、电源键
 * 系统键不进本枚举，否则玩法会误占音量键、开机键。归属见
 * docs/hardware-design/按键映射表.md。
 *
 * 值稳定，不要重排 —— LVGL key 映射按此表。
 */
typedef enum {
    INPUT_KEY_NONE  = -1,
    INPUT_KEY_A     = 0,   /**< 主键 A：确认 / 主操作 */
    INPUT_KEY_B     = 1,   /**< 主键 B：返回 / 取消 */
    INPUT_KEY_AUX   = 2,   /**< 辅助键 1：模式切换 / 菜单 */
    INPUT_KEY_UP    = 3,   /**< 上 */
    INPUT_KEY_DOWN  = 4,   /**< 下 */
    INPUT_KEY_LEFT  = 5,   /**< 左 */
    INPUT_KEY_RIGHT = 6,   /**< 右 */
    INPUT_KEY_AUX2  = 7,   /**< 辅助键 2：次要动作 / 切换 */
    INPUT_KEY_MAX   = 8,
} input_key_t;

static inline bool input_key_is_direction(input_key_t key)
{
    return key >= INPUT_KEY_UP && key <= INPUT_KEY_RIGHT;
}

/** 按键语义事件。PRESS/RELEASE 是原始电平边沿，其余由 FSM 合成。 */
typedef enum {
    INPUT_EVT_PRESS        = 0,  /**< 按下瞬间（通常送给 LVGL） */
    INPUT_EVT_RELEASE      = 1,  /**< 抬起瞬间（通常送给 LVGL） */
    INPUT_EVT_CLICK        = 2,  /**< 短按完成 */
    INPUT_EVT_DOUBLE_CLICK = 3,  /**< 双击完成 */
    INPUT_EVT_LONG_PRESS   = 4,  /**< 达到长按阈值，只发一次 */
    INPUT_EVT_REPEAT       = 5,  /**< 长按后的连发 */
} input_event_t;

/**
 * CLICK 的发出时机。
 *
 * - IMMEDIATE：抬起即发 CLICK，零延迟；双击会额外发 DOUBLE_CLICK，
 *   适用于游戏/高频操作。
 * - WAIT_DOUBLE：抬起后等 double_click_ms 再决定发 CLICK 还是
 *   DOUBLE_CLICK，适用于菜单确认（避免双击=确认两次）。
 */
typedef enum {
    INPUT_CLICK_IMMEDIATE = 0,
    INPUT_CLICK_WAIT_DOUBLE = 1,
} input_click_mode_t;

typedef struct {
    input_key_t   key;
    input_event_t event;
    uint32_t      duration_ms;   /**< 对 RELEASE/CLICK：本次按住时长 */
    uint16_t      repeat_count;  /**< 对 REPEAT：第几次连发（从 1 开始） */
    uint32_t      timestamp_ms;  /**< 事件发生时刻（组件单调时钟） */
} input_event_data_t;

typedef void (*input_event_cb_t)(const input_event_data_t *evt, void *ctx);

static inline const char *input_key_name(input_key_t key)
{
    switch (key) {
    case INPUT_KEY_A:     return "A";
    case INPUT_KEY_B:     return "B";
    case INPUT_KEY_AUX:   return "AUX";
    case INPUT_KEY_UP:    return "UP";
    case INPUT_KEY_DOWN:  return "DOWN";
    case INPUT_KEY_LEFT:  return "LEFT";
    case INPUT_KEY_RIGHT: return "RIGHT";
    case INPUT_KEY_AUX2:  return "AUX2";
    default:              return "NONE";
    }
}

static inline const char *input_event_name(input_event_t evt)
{
    switch (evt) {
    case INPUT_EVT_PRESS:        return "PRESS";
    case INPUT_EVT_RELEASE:      return "RELEASE";
    case INPUT_EVT_CLICK:        return "CLICK";
    case INPUT_EVT_DOUBLE_CLICK: return "DOUBLE_CLICK";
    case INPUT_EVT_LONG_PRESS:   return "LONG_PRESS";
    case INPUT_EVT_REPEAT:       return "REPEAT";
    default:                     return "UNKNOWN";
    }
}

#ifdef __cplusplus
}
#endif
