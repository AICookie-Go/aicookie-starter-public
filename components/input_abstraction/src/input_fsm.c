/*
 * input_fsm.c — 按键状态机实现
 *
 * 时间全部由外部传入的 uint32_t now_ms 驱动，不读任何系统时钟，
 * 因此单元测试可以用虚构时间精确覆盖长按 / 双击 / 连发边界。
 */
#include "input_fsm.h"

#include <string.h>

static void emit(input_event_cb_t cb, void *ctx, input_key_t key,
                 input_event_t evt, uint32_t duration_ms, uint16_t repeat_count,
                 uint32_t now_ms)
{
    if (!cb) {
        return;
    }
    input_event_data_t e = {
        .key          = key,
        .event        = evt,
        .duration_ms  = duration_ms,
        .repeat_count = repeat_count,
        .timestamp_ms = now_ms,
    };
    cb(&e, ctx);
}

input_fsm_config_t input_fsm_default_config(void)
{
    input_fsm_config_t c;
    c.debounce_ms        = 20;
    c.long_press_ms      = 600;
    c.repeat_delay_ms    = 400;
    c.repeat_interval_ms = 120;
    c.double_click_ms    = 300;
    c.click_mode         = INPUT_CLICK_IMMEDIATE;
    return c;
}

void input_fsm_init(input_fsm_t *fsm, const input_fsm_config_t *cfg)
{
    if (!fsm) {
        return;
    }
    memset(fsm, 0, sizeof(*fsm));
    fsm->cfg = cfg ? *cfg : input_fsm_default_config();
}

void input_fsm_set_time(input_fsm_t *fsm, uint32_t now_ms)
{
    if (fsm) {
        fsm->now_ms = now_ms;
    }
}

void input_fsm_set_level(input_fsm_t *fsm, input_key_t key, bool level)
{
    if (!fsm || key < 0 || key >= INPUT_KEY_MAX) {
        return;
    }
    input_key_fsm_t *s = &fsm->keys[key];
    s->seen_once = true;
    s->level = level;
    s->phase = INPUT_FSM_PHASE_IDLE;
}

static uint32_t elapsed(uint32_t now, uint32_t then)
{
    /* uint32 自然回绕安全 */
    return (uint32_t)(now - then);
}

void input_fsm_feed(input_fsm_t *fsm, input_key_t key, bool level,
                    input_event_cb_t cb, void *ctx)
{
    if (!fsm || key < 0 || key >= INPUT_KEY_MAX) {
        return;
    }
    input_key_fsm_t *s = &fsm->keys[key];

    if (level == s->level) {
        return;
    }
    s->level = level;
    uint32_t now = fsm->now_ms;

    if (level) {
        /* ---- 按下沿 ---- */
        /* WAIT_DOUBLE：窗口内的第二次按下，取消待发的 CLICK，标记双击 */
        if (fsm->cfg.click_mode == INPUT_CLICK_WAIT_DOUBLE && s->pending_click) {
            s->second_press = true;
        }
        s->phase          = INPUT_FSM_PHASE_PRESSED;
        s->press_ms       = now;
        s->last_repeat_ms = now;
        s->repeat_count   = 0;
        s->long_fired     = false;
        s->pending_click  = false;
        emit(cb, ctx, key, INPUT_EVT_PRESS, 0, 0, now);
    } else {
        /* ---- 抬起沿 ---- */
        if (s->phase == INPUT_FSM_PHASE_IDLE) {
            return;
        }
        uint32_t duration = elapsed(now, s->press_ms);
        s->phase = INPUT_FSM_PHASE_IDLE;
        emit(cb, ctx, key, INPUT_EVT_RELEASE, duration, s->repeat_count, now);

        if (!s->long_fired) {
            if (fsm->cfg.click_mode == INPUT_CLICK_WAIT_DOUBLE) {
                if (s->second_press) {
                    s->second_press = false;
                    s->last_click_ms = 0;
                    emit(cb, ctx, key, INPUT_EVT_DOUBLE_CLICK, duration, 0, now);
                } else {
                    s->pending_click = true;
                    s->release_ms = now;
                }
            } else {
                /* 立即 CLICK；双击在抬起时附加判定 */
                bool is_double = (s->last_click_ms != 0 &&
                                  elapsed(now, s->last_click_ms) <=
                                      fsm->cfg.double_click_ms);
                if (is_double) {
                    emit(cb, ctx, key, INPUT_EVT_DOUBLE_CLICK, duration, 0, now);
                    s->last_click_ms = 0;  /* 消费，防止三击再算一次双击 */
                } else {
                    emit(cb, ctx, key, INPUT_EVT_CLICK, duration, 0, now);
                    s->last_click_ms = now;
                }
            }
        }
    }
}

void input_fsm_tick(input_fsm_t *fsm, input_event_cb_t cb, void *ctx)
{
    if (!fsm) {
        return;
    }
    uint32_t now = fsm->now_ms;

    for (int i = 0; i < INPUT_KEY_MAX; ++i) {
        input_key_fsm_t *s = &fsm->keys[i];

        /* 延迟 CLICK 模式：窗口到了还没等到第二次按下 => 发 CLICK */
        if (s->pending_click &&
            elapsed(now, s->release_ms) >= fsm->cfg.double_click_ms) {
            s->pending_click = false;
            emit(cb, ctx, (input_key_t)i, INPUT_EVT_CLICK, 0, 0, now);
            s->last_click_ms = 0;
        }

        if (s->phase == INPUT_FSM_PHASE_PRESSED) {
            uint32_t held = elapsed(now, s->press_ms);
            if (held >= fsm->cfg.long_press_ms) {
                s->phase = INPUT_FSM_PHASE_LONG_HELD;
                s->long_fired = true;
                s->last_repeat_ms = now;
                emit(cb, ctx, (input_key_t)i, INPUT_EVT_LONG_PRESS, held, 0, now);
            }
        } else if (s->phase == INPUT_FSM_PHASE_LONG_HELD) {
            /* 首次连发等待 repeat_delay_ms（从长按点起算），之后按 interval */
            uint32_t since = elapsed(now, s->last_repeat_ms);
            uint32_t need = (s->repeat_count == 0)
                                ? fsm->cfg.repeat_delay_ms
                                : fsm->cfg.repeat_interval_ms;
            if (need > 0 && since >= need) {
                s->last_repeat_ms = now;
                s->repeat_count++;
                emit(cb, ctx, (input_key_t)i, INPUT_EVT_REPEAT,
                     elapsed(now, s->press_ms), s->repeat_count, now);
            }
        }
    }
}
