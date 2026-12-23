/*
 * play_main.c — 最小可运行玩法（模板）
 *
 * 这是「新建玩法」的起点：一屏、一个计数、A 加一、B 清零、AUX 换底色。
 *
 * 不初始化 NVS / Wi-Fi / BLE：玩法固件由 Launcher 装进槽位运行，
 * 配网和云端任务都归 Launcher，玩法重复初始化只会抢资源、拖慢启动。
 *
 * 只改标了「改这里」的两段（on_key / build_ui）。其余是启动骨架，照抄别动。
 */
#include "lvgl.h"
#include "board_port.h"
#include "board_pins.h"
#if CONFIG_AICOOKIE_SIM_PANEL
#include "board_pins_sim.h"   /* 仅供模拟器出图，没有硬件依据 */
#endif
#include "input_abstraction.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"
#include "esp_log.h"
#include "counter_core.h"

#ifndef PLAY_NAME
#define PLAY_NAME "review-counter"
#endif

static const char *TAG = "play";

static QueueHandle_t s_key_queue;
static lv_obj_t *s_count_label;
static lv_obj_t *s_hint_label;
static counter_state_t s_state;

static void render_count(void)
{
    char buf[16];
    snprintf(buf, sizeof(buf), "%d", s_state.count);
    lv_label_set_text(s_count_label, buf);
}

/* ===== 改这里 ①：按键行为 =====
 * 只处理 PRESS。按住会重复发 REPEAT，抬起会发 RELEASE/CLICK，
 * 用 PRESS 才不会一次按键改两次数。 */
static void on_key(const input_event_data_t *evt, void *ctx)
{
    (void)ctx;
    if (evt->event != INPUT_EVT_PRESS) return;

    switch (evt->key) {
    case INPUT_KEY_A:
        counter_press(&s_state, COUNTER_A);
        render_count();
        break;
    case INPUT_KEY_B:
        counter_press(&s_state, COUNTER_B);
        render_count();
        break;
    case INPUT_KEY_AUX:
        /* 换底色：证明辅助键也接进来了 */
        counter_press(&s_state, COUNTER_AUX);
        lv_obj_set_style_bg_color(lv_scr_act(), lv_color_hex(s_state.color ? 0xEDEBE2 : 0xF5F4EE), 0);
        break;
    default:
        break;
    }
    ESP_LOGI(TAG, "key=%s count=%d color=%d", input_key_name(evt->key), s_state.count, s_state.color);
}

/* ===== 改这里 ②：页面长什么样 =====
 * 字体用 LVGL 内置 ASCII，避免中文字库缺字。要中文见
 * docs/development/engineering/coding-conventions.md。 */
static void build_ui(void)
{
    lv_obj_t *scr = lv_scr_act();
    lv_obj_set_style_bg_color(scr, lv_color_hex(0xF5F4EE), 0);
    lv_obj_set_style_bg_opa(scr, LV_OPA_COVER, 0);

    lv_obj_t *kicker = lv_label_create(scr);
    lv_label_set_text(kicker, "PLAY // " PLAY_NAME);
    lv_obj_set_style_text_color(kicker, lv_color_hex(0x626059), 0);
    lv_obj_align(kicker, LV_ALIGN_TOP_LEFT, 16, 12);

    s_count_label = lv_label_create(scr);
    lv_label_set_text(s_count_label, "0");
    /* 28 号字已在 sdkconfig 默认启用；要更大改 CONFIG_LV_FONT_MONTSERRAT_48 */
    lv_obj_set_style_text_font(s_count_label, &lv_font_montserrat_28, 0);
    lv_obj_set_style_text_color(s_count_label, lv_color_hex(0x141413), 0);
    lv_obj_align(s_count_label, LV_ALIGN_CENTER, 0, -10);

    s_hint_label = lv_label_create(scr);
    lv_label_set_text_fmt(s_hint_label, "A +%d    B reset    AUX color", COUNTER_INCREMENT);
    lv_obj_set_style_text_color(s_hint_label, lv_color_hex(0xE85418), 0);
    lv_obj_align(s_hint_label, LV_ALIGN_BOTTOM_MID, 0, -14);
}

/* 输入回调跑在输入任务里，LVGL 不是线程安全的：只投队列，不碰界面 */
static void key_listener(const input_event_data_t *evt, void *ctx)
{
    (void)ctx;
    if (s_key_queue) xQueueSend(s_key_queue, evt, 0);
}

/* ===== 启动骨架：照抄，一般不用改 ===== */
void app_main(void)
{
    board_port_init();

    s_key_queue = xQueueCreate(32, sizeof(input_event_data_t));
    if (!s_key_queue) {
        ESP_LOGE(TAG, "key queue 创建失败");
        return;
    }

    input_config_t cfg = input_config_default();
    cfg.keys[INPUT_KEY_A].gpio      = BOARD_KEY_A;
    cfg.keys[INPUT_KEY_B].gpio      = BOARD_KEY_B;
    cfg.keys[INPUT_KEY_AUX].gpio    = BOARD_KEY_AUX1;
    cfg.keys[INPUT_KEY_AUX2].gpio   = BOARD_KEY_AUX2;
    cfg.keys[INPUT_KEY_UP].gpio     = BOARD_KEY_UP;
    cfg.keys[INPUT_KEY_DOWN].gpio   = BOARD_KEY_DOWN;
    cfg.keys[INPUT_KEY_LEFT].gpio   = BOARD_KEY_LEFT;
    cfg.keys[INPUT_KEY_RIGHT].gpio  = BOARD_KEY_RIGHT;

#if CONFIG_AICOOKIE_SIM_PANEL
    /* 没有真板时用仿真引脚，让模拟器能驱动按键 */
    if (!BOARD_PINS_READY) {
        cfg.keys[INPUT_KEY_A].gpio     = BOARD_SIM_KEY_A;
        cfg.keys[INPUT_KEY_B].gpio     = BOARD_SIM_KEY_B;
        cfg.keys[INPUT_KEY_AUX].gpio   = BOARD_SIM_KEY_AUX;
        cfg.keys[INPUT_KEY_UP].gpio    = BOARD_SIM_KEY_UP;
        cfg.keys[INPUT_KEY_DOWN].gpio  = BOARD_SIM_KEY_DOWN;
        cfg.keys[INPUT_KEY_LEFT].gpio  = BOARD_SIM_KEY_LEFT;
        cfg.keys[INPUT_KEY_RIGHT].gpio = BOARD_SIM_KEY_RIGHT;
        cfg.keys[INPUT_KEY_AUX2].gpio  = -1;
        cfg.log_events = true;
    }
#endif
    ESP_ERROR_CHECK(input_init(&cfg));
    input_set_listener(key_listener, NULL);

    build_ui();
    ESP_LOGI(TAG, "boot: play=%s display=%s", PLAY_NAME,
             board_port_display_ready() ? "ready" : "not-ready");

    input_event_data_t evt;
    for (;;) {
        while (xQueueReceive(s_key_queue, &evt, 0) == pdTRUE) {
            on_key(&evt, NULL);
        }
        lv_timer_handler();
        vTaskDelay(pdMS_TO_TICKS(10));
    }
}
