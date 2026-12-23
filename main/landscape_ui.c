/*
 * landscape_ui.c — 320×240 横屏 LVGL 基线 UI（ESP32-S3）
 *
 * 这是一个**可上机的最小 UI 基线**，用来验证：屏幕能亮、按键能走通、
 * 焦点导航可用。它不是成品玩法；二次开发必须重新设计 UI。
 *
 * 输入来自 input_abstraction（物理按键），不再有触摸/模拟按键。
 * 按键事件回调跑在 input 任务里，**不直接调 LVGL**，而是投递到队列，
 * 由 GUI 任务消费 —— 这是嵌入式里最容易踩的坑。
 */
#include "board_port.h"
#include "board_pins.h"
#include "board_pins_sim.h"

#include "esp_chip_info.h"
#include "esp_log.h"
#include "esp_random.h"
#include "esp_system.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/queue.h"

#include "input_abstraction.h"
#include "input_lvgl.h"
#include "aic_wifi_prov.h"
#include "nvs_flash.h"
#if CONFIG_AICOOKIE_BLE_PROV
#include "aic_ble_gatt.h"
#endif

#include <stdint.h>
#include <stdio.h>
#include <string.h>

#define BG      0x151a22
#define PANEL   0x222b36
#define FIELD   0x10151d
#define INK     0xf3f6ee
#define MUTED   0xb4c1d0
#define ACCENT  0xd5ec87

typedef enum {
    HOME, MERGE, ORBIT, DIAGNOSTICS,
} page_t;

static page_t active_page;
static lv_group_t *button_group;
static lv_obj_t *home_cards[DIAGNOSTICS + 1];
static lv_obj_t *lock_screen;

/* 按键事件从 input 任务投递到 GUI 任务 */
static QueueHandle_t key_queue;
static int volume = 50;
static lv_timer_t *volume_timer;
static lv_obj_t *volume_banner;
static lv_obj_t *volume_label;
static lv_timer_t *flight_timer;
static lv_obj_t *ship;
static lv_obj_t *flight_time;
static lv_obj_t *flight_button_text;
static bool flying;
static unsigned flight_seconds;
static lv_obj_t *tiles[4][4];
static lv_obj_t *score_label;
static uint16_t board[4][4];
static unsigned score;

static void show_page(page_t page);

static lv_obj_t *surface(lv_obj_t *parent, int x, int y, int w, int h, uint32_t color, int radius)
{
    lv_obj_t *obj = lv_obj_create(parent);
    lv_obj_remove_style_all(obj);
    lv_obj_set_pos(obj, x, y);
    lv_obj_set_size(obj, w, h);
    lv_obj_set_style_bg_color(obj, lv_color_hex(color), 0);
    lv_obj_set_style_bg_opa(obj, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(obj, radius, 0);
    lv_obj_clear_flag(obj, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);
    return obj;
}

static lv_obj_t *label(lv_obj_t *parent, const char *text, const lv_font_t *font,
                       int x, int y, int width, uint32_t color)
{
    lv_obj_t *obj = lv_label_create(parent);
    lv_label_set_text(obj, text);
    lv_obj_set_style_text_font(obj, font, 0);
    lv_obj_set_style_text_color(obj, lv_color_hex(color), 0);
    lv_obj_set_width(obj, width);
    lv_obj_set_pos(obj, x, y);
    return obj;
}

static lv_obj_t *button(lv_obj_t *parent, int x, int y, int w, int h, uint32_t color,
                        lv_event_cb_t handler, void *context)
{
    lv_obj_t *obj = surface(parent, x, y, w, h, color, 8);
    lv_obj_add_flag(obj, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_bg_color(obj, lv_color_hex(0x677842), LV_STATE_PRESSED);
    lv_obj_set_style_outline_width(obj, 2, LV_STATE_FOCUSED);
    lv_obj_set_style_outline_pad(obj, 2, LV_STATE_FOCUSED);
    lv_obj_set_style_outline_color(obj, lv_color_hex(ACCENT), LV_STATE_FOCUSED);
    lv_group_add_obj(button_group, obj);
    /* 用 PRESSED 而非 CLICKED：物理键按下即响应，不等抬起。 */
    lv_obj_add_event_cb(obj, handler, LV_EVENT_PRESSED, context);
    return obj;
}

static void go_to(lv_event_t *event)
{
    show_page((page_t)(intptr_t)lv_event_get_user_data(event));
}

static void center_text(lv_obj_t *obj)
{
    lv_obj_set_style_text_align(obj, LV_TEXT_ALIGN_CENTER, 0);
}

static void home_content(lv_obj_t *screen)
{
    static const struct {
        page_t page;
        const char *title;
        const char *subtitle;
    } cards[] = {
        {MERGE, "2048", "Slide & merge tiles"},
        {ORBIT, "Beyond Orbit", "Flight controls"},
        {DIAGNOSTICS, "Diagnostics", "Chip and display"},
    };
    for (size_t i = 0; i < sizeof(cards) / sizeof(cards[0]); ++i) {
        int x = 12 + (i % 2) * 152;
        int y = 54 + (i / 2) * 89;
        lv_obj_t *card = button(screen, x, y, 144, 80, PANEL, go_to, (void *)(intptr_t)cards[i].page);
        home_cards[cards[i].page] = card;
        surface(card, 12, 12, 22, 3, ACCENT, 1);
        label(card, cards[i].title, &lv_font_montserrat_16, 12, 24, 120, INK);
        label(card, cards[i].subtitle, &lv_font_montserrat_12, 12, 50, 120, MUTED);
    }
}

static void spawn_tile(void)
{
    uint8_t empty[16];
    size_t count = 0;
    for (size_t i = 0; i < 16; ++i) {
        if (!board[i / 4][i % 4]) {
            empty[count++] = i;
        }
    }
    if (count) {
        size_t spot = empty[esp_random() % count];
        board[spot / 4][spot % 4] = 2;
    }
}

static void refresh_tiles(void)
{
    for (int row = 0; row < 4; ++row) {
        for (int col = 0; col < 4; ++col) {
            unsigned value = board[row][col];
            lv_obj_t *cell = tiles[row][col];
            lv_obj_set_style_bg_color(cell, lv_color_hex(value >= 8 ? 0xa9c769 : value ? 0x576c58 : PANEL), 0);
            lv_obj_t *number = lv_obj_get_child(cell, 0);
            if (value) {
                lv_label_set_text_fmt(number, "%u", value);
                lv_obj_set_style_text_color(number, lv_color_hex(value >= 8 ? FIELD : INK), 0);
            } else {
                lv_label_set_text(number, "");
            }
        }
    }
    lv_label_set_text_fmt(score_label, "%u", score);
}

static void new_merge(lv_event_t *event)
{
    (void)event;
    memset(board, 0, sizeof(board));
    score = 0;
    spawn_tile();
    spawn_tile();
    refresh_tiles();
}

static void merge_move(lv_dir_t direction)
{
    bool vertical = direction == LV_DIR_TOP || direction == LV_DIR_BOTTOM;
    bool reverse = direction == LV_DIR_RIGHT || direction == LV_DIR_BOTTOM;
    bool moved = false;
    for (int line = 0; line < 4; ++line) {
        uint16_t *cells[4];
        uint16_t packed[4] = {0};
        uint16_t result[4] = {0};
        int count = 0;
        for (int i = 0; i < 4; ++i) {
            int p = reverse ? 3 - i : i;
            cells[i] = vertical ? &board[p][line] : &board[line][p];
            if (*cells[i]) {
                packed[count++] = *cells[i];
            }
        }
        for (int i = 0, j = 0; i < count; ++i, ++j) {
            result[j] = packed[i];
            if (i + 1 < count && packed[i] == packed[i + 1]) {
                result[j] *= 2;
                score += result[j];
                ++i;
            }
        }
        for (int i = 0; i < 4; ++i) {
            moved |= *cells[i] != result[i];
            *cells[i] = result[i];
        }
    }
    if (moved) {
        spawn_tile();
        refresh_tiles();
        ESP_LOGI("aicookie", "merge_move");
    }
}

static void merge_content(lv_obj_t *screen)
{
    lv_obj_t *grid = surface(screen, 12, 51, 176, 176, FIELD, 8);
    for (int row = 0; row < 4; ++row) {
        for (int col = 0; col < 4; ++col) {
            lv_obj_t *cell = surface(grid, 6 + col * 42, 6 + row * 42, 38, 38, PANEL, 5);
            tiles[row][col] = cell;
            center_text(label(cell, "", &lv_font_montserrat_12, 0, 11, 38, INK));
        }
    }
    lv_obj_t *side = surface(screen, 198, 51, 110, 176, PANEL, 8);
    label(side, "Score", &lv_font_montserrat_12, 12, 12, 86, MUTED);
    score_label = label(side, "", &lv_font_montserrat_28, 12, 29, 86, INK);
    label(side, "Use the D-pad\nto slide.", &lv_font_montserrat_12, 12, 76, 86, MUTED);
    lv_obj_t *again = button(side, 8, 126, 94, 38, ACCENT, new_merge, NULL);
    center_text(label(again, "New game", &lv_font_montserrat_12, 0, 12, 94, FIELD));
    new_merge(NULL);
}

static void flight_tick(lv_timer_t *timer)
{
    (void)timer;
    if (flying) {
        ++flight_seconds;
        lv_label_set_text_fmt(flight_time, "%02u:%02u", flight_seconds / 60, flight_seconds % 60);
    }
}

static void toggle_flight(lv_event_t *event)
{
    (void)event;
    flying = !flying;
    lv_label_set_text(flight_button_text, flying ? "Pause" : flight_seconds ? "Resume" : "Start");
    ESP_LOGI("aicookie", "orbit_%s", flying ? "flying" : "paused");
}

static void orbit_content(lv_obj_t *screen)
{
    lv_obj_t *field = surface(screen, 12, 51, 194, 176, FIELD, 8);
    for (int i = 0; i < 14; ++i) {
        surface(field, 8 + i * 29 % 178, 8 + i * 43 % 156, 2, 2, 0x58667a, 1);
    }
    ship = surface(field, 86, 126, 15, 15, ACCENT, 4);
    surface(ship, 4, 3, 7, 6, 0x435539, 1);

    lv_obj_t *side = surface(screen, 216, 51, 92, 176, PANEL, 8);
    label(side, "Flight time", &lv_font_montserrat_12, 9, 12, 74, MUTED);
    flight_time = label(side, "00:00", &lv_font_montserrat_20, 9, 30, 74, INK);
    label(side, "Steer with the\nD-pad.", &lv_font_montserrat_12, 9, 76, 74, MUTED);
    lv_obj_t *control = button(side, 8, 126, 76, 38, ACCENT, toggle_flight, NULL);
    flight_button_text = label(control, "Start", &lv_font_montserrat_12, 0, 12, 76, FIELD);
    center_text(flight_button_text);
    flight_seconds = 0;
    flying = false;
    lv_timer_reset(flight_timer);
    lv_timer_resume(flight_timer);
}

static void diagnostics_content(lv_obj_t *screen)
{
    esp_chip_info_t chip;
    esp_chip_info(&chip);
    char details[96];
    snprintf(details, sizeof(details), "Rev. %u.%u   /   %u core%s\nFree heap: %lu KiB",
             chip.revision / 100, chip.revision % 100, chip.cores, chip.cores == 1 ? "" : "s",
             (unsigned long)(esp_get_free_heap_size() / 1024));
    lv_obj_t *device = surface(screen, 12, 52, 296, 84, PANEL, 8);
    const char *chip_name = chip.model == CHIP_ESP32S3 ? "ESP32-S3" : "Other ESP32";
    label(device, chip_name, &lv_font_montserrat_16, 12, 12, 272, INK);
    label(device, details, &lv_font_montserrat_12, 12, 39, 272, MUTED);
    lv_obj_t *display = surface(screen, 12, 145, 296, 82, PANEL, 8);
    label(display, "320 x 240   /   Landscape", &lv_font_montserrat_16, 12, 12, 272, INK);
    label(display, board_port_display_ready() ? "Panel: ready" : "Panel: 等引脚表 / 型号确认",
          &lv_font_montserrat_12, 12, 39, 272, MUTED);
}

static void show_page(page_t page)
{
    static const char *const titles[] = {"AI Cookie", "2048", "Beyond Orbit", "Diagnostics"};
    static const char *const markers[] = {"launcher_ready", "merge_ready", "orbit_ready", "diagnostics_ready"};
    static void (*const content[])(lv_obj_t *) = {
        home_content, merge_content, orbit_content, diagnostics_content,
    };
    page_t previous = active_page;
    if (previous == ORBIT) {
        lv_timer_pause(flight_timer);
    }
    active_page = page;
    lv_group_remove_all_objs(button_group);
    lv_obj_t *screen = surface(NULL, 0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, BG, 0);
    label(screen, titles[page], &lv_font_montserrat_24, 12, 12, 224, INK);
    content[page](screen);
    if (page != HOME) {
        lv_obj_t *back = button(screen, 248, 7, 60, 38, PANEL, go_to, (void *)(intptr_t)HOME);
        center_text(label(back, "Home", &lv_font_montserrat_12, 0, 12, 60, INK));
    } else if (previous != HOME) {
        lv_group_focus_obj(home_cards[previous]);
    }
    lv_scr_load_anim(screen, LV_SCR_LOAD_ANIM_NONE, 0, 0, true);
    ESP_LOGI("aicookie", "%s", markers[page]);
}

static void toggle_screen_lock(void)
{
    if (lock_screen) {
        lv_obj_del(lock_screen);
        lock_screen = NULL;
        if (active_page == ORBIT) {
            lv_timer_resume(flight_timer);
        }
        ESP_LOGI("aicookie", "device_unlocked");
        return;
    }
    if (active_page == ORBIT) {
        lv_timer_pause(flight_timer);
    }
    lock_screen = surface(lv_layer_top(), 0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, FIELD, 0);
    lv_obj_add_flag(lock_screen, LV_OBJ_FLAG_CLICKABLE);
    center_text(label(lock_screen, "Locked", &lv_font_montserrat_24, 16, 91, 288, INK));
    center_text(label(lock_screen, "Hold AUX to unlock", &lv_font_montserrat_12, 16, 130, 288, MUTED));
    ESP_LOGI("aicookie", "device_locked");
}

static void move_focus(int dx, int dy)
{
    if (active_page != HOME) {
        if (dx + dy > 0) {
            lv_group_focus_next(button_group);
        } else {
            lv_group_focus_prev(button_group);
        }
        return;
    }
    lv_obj_t *focused = lv_group_get_focused(button_group);
    static const page_t order[] = {MERGE, ORBIT, DIAGNOSTICS};
    for (int i = 0; i < 3; ++i) {
        if (home_cards[order[i]] == focused) {
            int x = i % 2 + dx;
            int y = i / 2 + dy;
            int idx = y * 2 + x;
            if (0 <= x && x < 2 && 0 <= y && y < 2 && idx < 3) {
                lv_group_focus_obj(home_cards[order[idx]]);
            }
            return;
        }
    }
}

static void hide_volume(lv_timer_t *timer)
{
    lv_obj_del(volume_banner);
    volume_banner = NULL;
    lv_timer_pause(timer);
}

/*
 * 音量条 UI（待接入）。
 *
 * 上游《硬件与底层驱动》第 2 节明确「侧键 1 短按 = 音量加，侧键 2 短按 = 音量减」，
 * 但**侧键属于系统层，不是玩法输入**；而且 input_abstraction 当前只暴露 7 个逻辑键
 * （A / B / AUX / 四向），没有侧键枚举。所以本基线固件先把音量条的呈现与超时隐藏
 * 做好，等以下任一条件满足再接上触发：
 *   - 组件扩展出 SIDE1 / SIDE2 逻辑键（产品共 11 键，见 AGENTS.md 待办）；或
 *   - Launcher 系统层接管侧键，通过消息/事件通知应用层调 change_volume()。
 */
__attribute__((unused))
static void change_volume(int change)
{
    volume = LV_CLAMP(0, volume + change, 100);
    if (!volume_banner) {
        volume_banner = surface(lv_layer_top(), 102, 198, 116, 30, PANEL, 8);
        volume_label = label(volume_banner, "", &lv_font_montserrat_12, 0, 7, 116, INK);
        center_text(volume_label);
    }
    lv_obj_move_foreground(volume_banner);
    lv_label_set_text_fmt(volume_label, "Volume %d%%", volume);
    lv_timer_reset(volume_timer);
    lv_timer_resume(volume_timer);
    ESP_LOGI("aicookie", "volume=%d", volume);
}

/*
 * GUI 任务侧：消费 input 任务投递的按键事件。
 * 所有 LVGL 调用都发生在这里，保证线程安全。
 */
static void handle_key_event(const input_event_data_t *event)
{
    if (event->key == INPUT_KEY_AUX && event->event == INPUT_EVT_LONG_PRESS) {
        toggle_screen_lock();
        return;
    }
    if (lock_screen) {
        return;
    }
    if (input_key_is_direction(event->key)) {
        if (event->event == INPUT_EVT_PRESS || event->event == INPUT_EVT_REPEAT) {
            int dx = (event->key == INPUT_KEY_RIGHT) - (event->key == INPUT_KEY_LEFT);
            int dy = (event->key == INPUT_KEY_DOWN) - (event->key == INPUT_KEY_UP);
            if (active_page == MERGE) {
                static const lv_dir_t dirs[] = {LV_DIR_TOP, LV_DIR_BOTTOM, LV_DIR_LEFT, LV_DIR_RIGHT};
                merge_move(dirs[event->key - INPUT_KEY_UP]);
            } else if (active_page == ORBIT && flying) {
                lv_obj_t *field = lv_obj_get_parent(ship);
                lv_obj_set_pos(ship, LV_CLAMP(0, lv_obj_get_x(ship) + dx * 12, lv_obj_get_width(field) - 15),
                               LV_CLAMP(0, lv_obj_get_y(ship) + dy * 12, lv_obj_get_height(field) - 15));
            } else {
                move_focus(dx, dy);
            }
        }
        return;
    }
    if (event->event != INPUT_EVT_CLICK) {
        return;
    }
    switch (event->key) {
    case INPUT_KEY_A:
        /* 这里**故意什么都不做**：A 键映射到 LV_KEY_ENTER，LVGL 的 keypad
         * 处理已经会把 ENTER 转成对「当前焦点对象」的 LV_EVENT_PRESSED
         * （见 lv_indev.c: indev_keypad_proc，在按下沿触发）。
         * 早先这里又手动 lv_event_send(focused, LV_EVENT_PRESSED) 补了一次，
         * 结果是**双重激活**：第一次（LVGL 的）已经切页，第二次（我们的）
         * 打在新页刚自动聚焦的第一个对象上——实测单按一次 A 进 Beyond Orbit，
         * 91ms 后自己就开始飞了（orbit_flying），因为第二次打在了 Start 上。
         * 别再加回来。 */
        break;
    case INPUT_KEY_B:
        if (active_page != HOME) {
            show_page(HOME);
        }
        break;
    case INPUT_KEY_AUX:
        lv_group_focus_next(button_group);
        break;
    default:
        break;
    }
}

/* input 任务侧：只投递，不碰 LVGL。 */
static void on_key(const input_event_data_t *event, void *ctx)
{
    (void)ctx;
    if (key_queue) {
        xQueueSend(key_queue, event, 0);
    }
}

#if CONFIG_AICOOKIE_BLE_PROV
/* BLE 配网回调：真正落到 Wi-Fi 执行层（扫描 / 连接 / 结果回推） */
static void ble_on_scan_request(void *ctx)
{
    (void)ctx;
    ESP_LOGI("aicookie", "BLE: phone requested Wi-Fi scan");
    aic_wifi_prov_request_scan();
}

static void ble_on_config(const aic_wifi_config_t *cfg, void *ctx)
{
    (void)ctx;
    ESP_LOGI("aicookie", "BLE: got config ssid=%s", cfg->ssid);
    aic_wifi_prov_apply(cfg);
}

static void ble_on_bind(const uint8_t *token, size_t len, void *ctx)
{
    (void)ctx;
    ESP_LOGI("aicookie", "BLE: bind token len=%d", len);
    aic_ble_gatt_notify_bind_result(1, AIC_ERR_NONE);
}
#endif /* CONFIG_AICOOKIE_BLE_PROV */

void app_main(void)
{
    /* NVS 存 Wi-Fi 凭据与配网状态；BLE 与 Wi-Fi 都要用 */
    esp_err_t nvs_rc = nvs_flash_init();
    if (nvs_rc == ESP_ERR_NVS_NO_FREE_PAGES ||
        nvs_rc == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        nvs_rc = nvs_flash_init();
    }
    if (nvs_rc == ESP_OK) {
        aic_wifi_prov_init();   /* 先起 Wi-Fi STA，BLE 回调进来就能用 */
#if CONFIG_AICOOKIE_BLE_PROV
        aic_ble_events_t ev = {
            .on_scan_request = ble_on_scan_request,
            .on_config = ble_on_config,
            .on_bind = ble_on_bind,
            .ctx = NULL,
        };
        /* 返回非 OK 只代表配网不可用，不拦启动：UI / 玩法照跑 */
        esp_err_t ble_rc = aic_ble_gatt_init(&ev);
        if (ble_rc != ESP_OK) {
            ESP_LOGW("aicookie", "BLE 配网不可用 (%s)，其余功能正常", esp_err_to_name(ble_rc));
        }
#else
        ESP_LOGW("aicookie", "BLE 配网已在编译期关闭（CONFIG_AICOOKIE_BLE_PROV=n）");
#endif
    } else {
        ESP_LOGW("aicookie", "NVS init failed (0x%x), BLE/Wi-Fi 配置不可用", nvs_rc);
    }

    board_port_init();

    key_queue = xQueueCreate(32, sizeof(input_event_data_t));
    input_config_t cfg = input_config_default();
    cfg.keys[INPUT_KEY_A].gpio   = BOARD_KEY_A;
    cfg.keys[INPUT_KEY_B].gpio   = BOARD_KEY_B;
    cfg.keys[INPUT_KEY_AUX].gpio = BOARD_KEY_AUX1;
    cfg.keys[INPUT_KEY_AUX2].gpio = BOARD_KEY_AUX2;
    cfg.keys[INPUT_KEY_UP].gpio    = BOARD_KEY_UP;
    cfg.keys[INPUT_KEY_DOWN].gpio  = BOARD_KEY_DOWN;
    cfg.keys[INPUT_KEY_LEFT].gpio  = BOARD_KEY_LEFT;
    cfg.keys[INPUT_KEY_RIGHT].gpio = BOARD_KEY_RIGHT;
#if CONFIG_AICOOKIE_SIM_PANEL
    /* 仿真按键：真板引脚表未交付时，用 board_pins_sim.h 的仿真脚，
     * 让 cosim press 能驱动完整按键链路。真表到位后不生效。 */
    if (!BOARD_PINS_READY) {
        cfg.keys[INPUT_KEY_A].gpio     = BOARD_SIM_KEY_A;
        cfg.keys[INPUT_KEY_B].gpio     = BOARD_SIM_KEY_B;
        cfg.keys[INPUT_KEY_AUX].gpio   = BOARD_SIM_KEY_AUX;
        cfg.keys[INPUT_KEY_UP].gpio    = BOARD_SIM_KEY_UP;
        cfg.keys[INPUT_KEY_DOWN].gpio  = BOARD_SIM_KEY_DOWN;
        cfg.keys[INPUT_KEY_LEFT].gpio  = BOARD_SIM_KEY_LEFT;
        cfg.keys[INPUT_KEY_RIGHT].gpio = BOARD_SIM_KEY_RIGHT;
        /* AUX2 没有仿真脚：置 -1 不注册。留着真板 GPIO18 会让模拟器读到
         * 无驱动的悬空脚，可能一直判「按下」。 */
        cfg.keys[INPUT_KEY_AUX2].gpio  = -1;
        cfg.log_events = true;
        ESP_LOGW("aicookie", "使用**仿真专用**按键引脚（无硬件依据）：A=%d B=%d AUX=%d UP=%d DOWN=%d",
                 BOARD_SIM_KEY_A, BOARD_SIM_KEY_B, BOARD_SIM_KEY_AUX,
                 BOARD_SIM_KEY_UP, BOARD_SIM_KEY_DOWN);
    }
#endif
    ESP_ERROR_CHECK(input_init(&cfg));
    input_set_listener(on_key, NULL);

    button_group = lv_group_create();
    input_lvgl_create_group();       /* keypad indev + 焦点组 */
    input_lvgl_bind_group(button_group);

    flight_timer = lv_timer_create(flight_tick, 1000, NULL);
    lv_timer_pause(flight_timer);
    volume_timer = lv_timer_create(hide_volume, 1400, NULL);
    lv_timer_pause(volume_timer);

    show_page(HOME);
    ESP_LOGI("aicookie", "boot: chip=ESP32-S3, display=%s", board_port_display_ready() ? "ready" : "not-ready");
    ESP_LOGI("aicookie", "volume=%d", volume);

    input_event_data_t event;
    for (;;) {
        while (xQueueReceive(key_queue, &event, 0) == pdTRUE) {
            handle_key_event(&event);
        }
        lv_timer_handler();
        vTaskDelay(pdMS_TO_TICKS(10));
    }
}
