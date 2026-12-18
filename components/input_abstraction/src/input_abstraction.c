/*
 * input_abstraction.c — GPIO 轮询 + 消抖 + FSM + 事件总线
 *
 * 用定时轮询而不是 GPIO ISR：按键速度慢，5ms 轮询足够；好处是天然抗毛刺、
 * 不在中断上下文做复杂逻辑、跨芯片（C3/S3/C5）移植只需改 gpio 配置。
 */
#include "input_abstraction.h"
#include "input_fsm.h"

#include <string.h>
#include "esp_log.h"
#include "esp_timer.h"
#include "driver/gpio.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"

static const char *TAG = "input_abstraction";

typedef struct {
    int      gpio;
    bool     active_low;
    bool     enabled;
    bool     stable_level;   /**< 消抖后的逻辑电平：true = 按下 */
    uint16_t debounce_cnt;
} key_hw_t;

typedef struct {
    bool             initialized;
    input_config_t   cfg;
    input_fsm_t      fsm;
    key_hw_t         hw[INPUT_KEY_MAX];
    esp_timer_handle_t timer;
    QueueHandle_t    evt_q;
    TaskHandle_t     task;
    input_event_cb_t listener;
    void            *listener_ctx;
    input_raw_hook_t raw_hook;
    uint16_t         debounce_threshold;
} input_ctx_t;

static input_ctx_t g;

static uint32_t now_ms(void)
{
    return (uint32_t)(esp_timer_get_time() / 1000ULL);
}

input_config_t input_config_default(void)
{
    input_config_t c;
    memset(&c, 0, sizeof(c));

    for (int i = 0; i < INPUT_KEY_MAX; ++i) {
        c.keys[i].gpio = -1;
        c.keys[i].active_low = true;
    }

#ifdef CONFIG_INPUT_KEY_A_GPIO
    c.keys[INPUT_KEY_A].gpio       = CONFIG_INPUT_KEY_A_GPIO;
    c.keys[INPUT_KEY_A].active_low = CONFIG_INPUT_KEY_A_ACTIVE_LOW;
    c.keys[INPUT_KEY_B].gpio       = CONFIG_INPUT_KEY_B_GPIO;
    c.keys[INPUT_KEY_B].active_low = CONFIG_INPUT_KEY_B_ACTIVE_LOW;
    c.keys[INPUT_KEY_AUX].gpio     = CONFIG_INPUT_KEY_AUX_GPIO;
    c.keys[INPUT_KEY_AUX].active_low = CONFIG_INPUT_KEY_AUX_ACTIVE_LOW;
#if defined(CONFIG_INPUT_KEY_AUX2_GPIO) && CONFIG_INPUT_KEY_AUX2_GPIO >= 0
    c.keys[INPUT_KEY_AUX2].gpio    = CONFIG_INPUT_KEY_AUX2_GPIO;
    c.keys[INPUT_KEY_AUX2].active_low = CONFIG_INPUT_KEY_AUX2_ACTIVE_LOW;
#endif
#endif

    c.poll_period_ms      = 5;
    c.debounce_ms         = 20;
    c.long_press_ms       = 600;
    c.repeat_delay_ms     = 400;
    c.repeat_interval_ms  = 120;
    c.double_click_ms     = 300;

#ifdef CONFIG_INPUT_ABSTRACTION_POLL_MS
    c.poll_period_ms      = CONFIG_INPUT_ABSTRACTION_POLL_MS;
    c.debounce_ms         = CONFIG_INPUT_ABSTRACTION_DEBOUNCE_MS;
    c.long_press_ms       = CONFIG_INPUT_ABSTRACTION_LONG_PRESS_MS;
    c.double_click_ms     = CONFIG_INPUT_ABSTRACTION_DOUBLE_CLICK_MS;
#endif
#ifdef CONFIG_INPUT_ABSTRACTION_CLICK_WAIT_DOUBLE
    c.click_mode = INPUT_CLICK_WAIT_DOUBLE;
#else
    c.click_mode = INPUT_CLICK_IMMEDIATE;
#endif
#ifdef CONFIG_INPUT_ABSTRACTION_LOG_EVENTS
    c.log_events = true;
#endif

    c.task_priority   = 3;
    c.event_queue_len = 32;
    return c;
}

/* FSM 输出：一路进用户事件队列，一路给原始边沿订阅者（LVGL 适配层）。 */
static void on_fsm_event(const input_event_data_t *e, void *ctx)
{
    (void)ctx;

    if (g.cfg.log_events) {
        ESP_LOGD(TAG, "%-12s %-12s dur=%lu ms rep=%u @%lu",
                 input_key_name(e->key), input_event_name(e->event),
                 (unsigned long)e->duration_ms, e->repeat_count,
                 (unsigned long)e->timestamp_ms);
    }

    if (g.evt_q) {
        xQueueSend(g.evt_q, e, 0);
    }
    if (g.raw_hook &&
        (e->event == INPUT_EVT_PRESS || e->event == INPUT_EVT_RELEASE)) {
        g.raw_hook(e->key, e->event == INPUT_EVT_PRESS);
    }
}

/* 用户回调在此任务上下文执行 —— 不要在回调里直接操作 LVGL。 */
static void input_task(void *arg)
{
    (void)arg;
    input_event_data_t e;
    while (xQueueReceive(g.evt_q, &e, portMAX_DELAY) == pdTRUE) {
        if (g.listener) {
            g.listener(&e, g.listener_ctx);
        }
    }
    vTaskDelete(NULL);
}

static bool read_key_level(const key_hw_t *hw)
{
    if (!hw->enabled) {
        return false;
    }
    int raw = gpio_get_level(hw->gpio);
    return hw->active_low ? (raw == 0) : (raw != 0);
}

static void poll_cb(void *arg)
{
    (void)arg;
    if (!g.initialized) {
        return;
    }

    input_fsm_set_time(&g.fsm, now_ms());

    for (int i = 0; i < INPUT_KEY_MAX; ++i) {
        key_hw_t *hw = &g.hw[i];
        if (!hw->enabled) {
            continue;
        }
        bool level = read_key_level(hw);
        if (level == hw->stable_level) {
            hw->debounce_cnt = 0;
            continue;
        }
        /* 连续 N 次读数一致才认为电平真的变了 */
        if (++hw->debounce_cnt >= g.debounce_threshold) {
            hw->stable_level = level;
            hw->debounce_cnt = 0;
            input_fsm_feed(&g.fsm, (input_key_t)i, level, on_fsm_event, NULL);
        }
    }
    input_fsm_tick(&g.fsm, on_fsm_event, NULL);
}

esp_err_t input_init(const input_config_t *cfg)
{
    if (g.initialized) {
        return ESP_OK;
    }
    memset(&g, 0, sizeof(g));
    g.cfg = cfg ? *cfg : input_config_default();

    input_fsm_config_t fcfg;
    fcfg.debounce_ms        = g.cfg.debounce_ms;
    fcfg.long_press_ms      = g.cfg.long_press_ms;
    fcfg.repeat_delay_ms    = g.cfg.repeat_delay_ms;
    fcfg.repeat_interval_ms = g.cfg.repeat_interval_ms;
    fcfg.double_click_ms    = g.cfg.double_click_ms;
    fcfg.click_mode         = g.cfg.click_mode;
    input_fsm_init(&g.fsm, &fcfg);

    uint16_t period = g.cfg.poll_period_ms ? g.cfg.poll_period_ms : 5;
    g.debounce_threshold = (uint16_t)((g.cfg.debounce_ms + period - 1) / period);
    if (g.debounce_threshold == 0) {
        g.debounce_threshold = 1;
    }

    /* 配置 GPIO，并把上电电平作为初值喂给 FSM，避免上电瞬间误报按下 */
    for (int i = 0; i < INPUT_KEY_MAX; ++i) {
        g.hw[i].gpio       = g.cfg.keys[i].gpio;
        g.hw[i].active_low = g.cfg.keys[i].active_low;
        g.hw[i].enabled    = (g.cfg.keys[i].gpio >= 0);
        if (!g.hw[i].enabled) {
            continue;
        }
        gpio_config_t io = {
            .pin_bit_mask = (1ULL << g.hw[i].gpio),
            .mode = GPIO_MODE_INPUT,
            .pull_up_en = g.hw[i].active_low ? GPIO_PULLUP_ENABLE : GPIO_PULLUP_DISABLE,
            .pull_down_en = g.hw[i].active_low ? GPIO_PULLDOWN_DISABLE : GPIO_PULLDOWN_ENABLE,
            .intr_type = GPIO_INTR_DISABLE,
        };
        esp_err_t err = gpio_config(&io);
        if (err != ESP_OK) {
            ESP_LOGE(TAG, "gpio_config(%d) failed: %s", g.hw[i].gpio,
                     esp_err_to_name(err));
            return err;
        }
        g.hw[i].stable_level = read_key_level(&g.hw[i]);
        input_fsm_set_time(&g.fsm, now_ms());
        input_fsm_set_level(&g.fsm, (input_key_t)i, g.hw[i].stable_level);
    }

    g.evt_q = xQueueCreate(g.cfg.event_queue_len ? g.cfg.event_queue_len : 32,
                           sizeof(input_event_data_t));
    if (!g.evt_q) {
        ESP_LOGE(TAG, "failed to create event queue");
        return ESP_ERR_NO_MEM;
    }

    BaseType_t ok = xTaskCreate(input_task, "input_evt", 2048, NULL,
                                g.cfg.task_priority ? g.cfg.task_priority : 3,
                                &g.task);
    if (ok != pdPASS) {
        vQueueDelete(g.evt_q);
        g.evt_q = NULL;
        return ESP_ERR_NO_MEM;
    }

    esp_timer_create_args_t targs = {
        .callback = poll_cb,
        .arg = NULL,
        .name = "input_poll",
    };
    esp_err_t err = esp_timer_create(&targs, &g.timer);
    if (err != ESP_OK) {
        vTaskDelete(g.task);
        vQueueDelete(g.evt_q);
        g.task = NULL;
        g.evt_q = NULL;
        return err;
    }
    err = esp_timer_start_periodic(g.timer, period * 1000);
    if (err != ESP_OK) {
        esp_timer_delete(g.timer);
        vTaskDelete(g.task);
        vQueueDelete(g.evt_q);
        g.timer = NULL;
        g.task = NULL;
        g.evt_q = NULL;
        return err;
    }

    g.initialized = true;
    int enabled = 0;
    for (int i = 0; i < INPUT_KEY_MAX; ++i) {
        if (g.hw[i].enabled) {
            enabled++;
        }
    }
    ESP_LOGI(TAG, "ready: %d keys enabled, poll=%u ms, debounce=%u ms",
             enabled, period, g.cfg.debounce_ms);
    if (enabled == 0) {
        ESP_LOGW(TAG, "no GPIO keys configured — use input_inject_key() "
                      "or input_lvgl_create_touch_keys()");
    }
    return ESP_OK;
}

esp_err_t input_deinit(void)
{
    if (!g.initialized) {
        return ESP_OK;
    }
    if (g.timer) {
        esp_timer_stop(g.timer);
        esp_timer_delete(g.timer);
        g.timer = NULL;
    }
    g.initialized = false;   /* 先停 poll，再删任务 */
    if (g.task) {
        vTaskDelete(g.task);
        g.task = NULL;
    }
    if (g.evt_q) {
        vQueueDelete(g.evt_q);
        g.evt_q = NULL;
    }
    for (int i = 0; i < INPUT_KEY_MAX; ++i) {
        if (g.hw[i].enabled) {
            gpio_reset_pin(g.hw[i].gpio);
        }
    }
    g.listener = NULL;
    g.listener_ctx = NULL;
    g.raw_hook = NULL;
    return ESP_OK;
}

esp_err_t input_set_listener(input_event_cb_t cb, void *ctx)
{
    g.listener = cb;
    g.listener_ctx = ctx;
    return ESP_OK;
}

esp_err_t input_set_raw_hook(input_raw_hook_t hook)
{
    g.raw_hook = hook;
    return ESP_OK;
}

esp_err_t input_inject_key(input_key_t key, bool pressed)
{
    if (!g.initialized || key < 0 || key >= INPUT_KEY_MAX) {
        return ESP_ERR_INVALID_ARG;
    }
    input_fsm_set_time(&g.fsm, now_ms());
    input_fsm_feed(&g.fsm, key, pressed, on_fsm_event, NULL);
    return ESP_OK;
}

bool input_is_key_pressed(input_key_t key)
{
    if (!g.initialized || key < 0 || key >= INPUT_KEY_MAX) {
        return false;
    }
    return g.hw[key].stable_level;
}
