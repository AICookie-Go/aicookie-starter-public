/*
 * input_lvgl.c — 把逻辑按键注册为 LVGL keypad indev
 *
 * 与原有触摸 indev 并存：触摸走 esp_lv_adapter，按键走这里的第二个 indev，
 * 两者都写同一个 group 的焦点状态，所以混用不会打架。
 *
 * 兼容 LVGL 8.x / 9.x 的 indev read_cb 签名差异。
 */
#include "input_lvgl.h"
#include "input_abstraction.h"
#include "input_types.h"

#include "lvgl.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"

static const char *TAG = "input_lvgl";

/* LVGL 8 -> 9 改名了这几个常量/函数，统一在适配层内吸收 */
#if defined(LVGL_VERSION_MAJOR) && LVGL_VERSION_MAJOR >= 9
#define INPUT_INDEV_PRESSED  LV_INDEV_STATE_PRESSED
#define INPUT_INDEV_RELEASED LV_INDEV_STATE_RELEASED
#define INPUT_BUTTON_CREATE(p) lv_button_create(p)
#else
#define INPUT_INDEV_PRESSED  LV_INDEV_STATE_PR
#define INPUT_INDEV_RELEASED LV_INDEV_STATE_REL
#define INPUT_BUTTON_CREATE(p) lv_btn_create(p)
#endif

typedef struct {
    input_key_t key;
    bool        pressed;
} raw_key_t;

typedef struct {
    bool             inited;
    lv_indev_t *indev;
    lv_group_t *group;
    QueueHandle_t    raw_q;
} lvgl_ctx_t;

static lvgl_ctx_t g;

static void raw_hook(input_key_t key, bool pressed)
{
    if (!g.raw_q) {
        return;
    }
    raw_key_t r = { .key = key, .pressed = pressed };
    xQueueSend(g.raw_q, &r, 0);
}

#if defined(LVGL_VERSION_MAJOR) && LVGL_VERSION_MAJOR >= 9
static void keypad_read(lv_indev_t *indev, lv_indev_data_t *data)
#else
static void keypad_read(lv_indev_drv_t *drv, lv_indev_data_t *data)
#endif
{
#if defined(LVGL_VERSION_MAJOR) && LVGL_VERSION_MAJOR >= 9
    (void)indev;
#else
    (void)drv;
#endif
    data->state = INPUT_INDEV_RELEASED;
    data->key = 0;

    raw_key_t r;
    if (g.raw_q && xQueueReceive(g.raw_q, &r, 0) == pdTRUE) {
        data->key = input_lvgl_map_key(r.key);
        data->state = r.pressed ? INPUT_INDEV_PRESSED : INPUT_INDEV_RELEASED;
    }
}

esp_err_t input_lvgl_init(void)
{
    if (g.inited) {
        return ESP_OK;
    }
    g.raw_q = xQueueCreate(32, sizeof(raw_key_t));
    if (!g.raw_q) {
        return ESP_ERR_NO_MEM;
    }

#if defined(LVGL_VERSION_MAJOR) && LVGL_VERSION_MAJOR >= 9
    g.indev = lv_indev_create();
    if (!g.indev) {
        return ESP_ERR_NO_MEM;
    }
    lv_indev_set_type(g.indev, LV_INDEV_TYPE_KEYPAD);
    lv_indev_set_read_cb(g.indev, keypad_read);
#else
    static lv_indev_drv_t drv;
    lv_indev_drv_init(&drv);
    drv.type = LV_INDEV_TYPE_KEYPAD;
    drv.read_cb = keypad_read;
    g.indev = lv_indev_drv_register(&drv);
    if (!g.indev) {
        return ESP_ERR_NO_MEM;
    }
#endif

    esp_err_t err = input_set_raw_hook(raw_hook);
    if (err != ESP_OK) {
        return err;
    }
    g.inited = true;
    ESP_LOGI(TAG, "keypad indev registered");
    return ESP_OK;
}

lv_indev_t *input_lvgl_get_indev(void)
{
    return g.indev;
}

esp_err_t input_lvgl_bind_group(lv_group_t *group)
{
    if (!group) {
        return ESP_ERR_INVALID_ARG;
    }
    esp_err_t err = input_lvgl_init();
    if (err != ESP_OK) {
        return err;
    }
    g.group = group;
    lv_indev_set_group(g.indev, g.group);
    return ESP_OK;
}

lv_group_t *input_lvgl_create_group(void)
{
    if (input_lvgl_init() != ESP_OK) {
        return NULL;
    }
    if (!g.group) {
        g.group = lv_group_create();
        lv_group_set_default(g.group);
        lv_indev_set_group(g.indev, g.group);
    }
    return g.group;
}

esp_err_t input_lvgl_add_obj(lv_obj_t *obj)
{
    if (!obj) {
        return ESP_ERR_INVALID_ARG;
    }
    lv_group_t *grp = input_lvgl_create_group();
    if (!grp) {
        return ESP_ERR_NO_MEM;
    }
    lv_group_add_obj(grp, obj);
    return ESP_OK;
}

esp_err_t input_lvgl_focus_obj(lv_obj_t *obj)
{
    if (!obj) {
        return ESP_ERR_INVALID_ARG;
    }
    lv_group_t *grp = input_lvgl_create_group();
    if (!grp) {
        return ESP_ERR_NO_MEM;
    }
    lv_group_focus_obj(obj);
    return ESP_OK;
}

uint32_t input_lvgl_map_key(int key)
{
    switch ((input_key_t)key) {
    case INPUT_KEY_A:     return LV_KEY_ENTER;
    case INPUT_KEY_B:     return LV_KEY_ESC;
    case INPUT_KEY_AUX:   return LV_KEY_HOME;
    case INPUT_KEY_UP:    return LV_KEY_UP;
    case INPUT_KEY_DOWN:  return LV_KEY_DOWN;
    case INPUT_KEY_LEFT:  return LV_KEY_LEFT;
    case INPUT_KEY_RIGHT: return LV_KEY_RIGHT;
    case INPUT_KEY_AUX2:  return LV_KEY_NEXT;
    default:              return 0;
    }
}

/* ---------------- 触摸虚拟键（无物理硬件时验证导航链路） ---------------- */

static void touch_key_cb(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    input_key_t key = (input_key_t)(intptr_t)lv_event_get_user_data(e);

    if (code == LV_EVENT_PRESSED) {
        input_inject_key(key, true);
    } else if (code == LV_EVENT_RELEASED) {
        input_inject_key(key, false);
    }
}

lv_obj_t *input_lvgl_create_touch_keys(lv_obj_t *parent,
                                              int width_px, int height_px)
{
    if (!parent) {
        return NULL;
    }

    lv_obj_t *bar = lv_obj_create(parent);
    lv_obj_set_size(bar, width_px > 0 ? width_px : lv_pct(100),
                    height_px > 0 ? height_px : 56);
    lv_obj_align(bar, LV_ALIGN_BOTTOM_MID, 0, 0);
    lv_obj_set_flex_flow(bar, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(bar, LV_FLEX_ALIGN_SPACE_EVENLY,
                          LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_clear_flag(bar, LV_OBJ_FLAG_SCROLLABLE);

    static const char *labels[3] = { "A  OK", "B  BACK", "AUX" };
    static const input_key_t keys[3] = { INPUT_KEY_A, INPUT_KEY_B, INPUT_KEY_AUX };
    for (int i = 0; i < 3; ++i) {
        lv_obj_t *btn = INPUT_BUTTON_CREATE(bar);
        lv_obj_set_size(btn, LV_SIZE_CONTENT, 44);
        lv_obj_add_event_cb(btn, touch_key_cb,
                            LV_EVENT_PRESSED | LV_EVENT_RELEASED,
                            (void *)(intptr_t)keys[i]);
        lv_obj_t *label = lv_label_create(btn);
        lv_label_set_text(label, labels[i]);
        /* 故意不 add_obj 到 group：虚拟键不应参与按键焦点循环 */
    }
    return bar;
}
