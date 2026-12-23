/*
 * board_port.c — 板级端口实现（ESP32-S3 + 320×240 横屏 SPI）
 *
 * 设计要点：
 *   - 引脚全部来自 board_pins.h，本文件不含任何硬编码引脚。
 *   - 引脚表未交付（BOARD_PINS_READY == 0）时**不注册面板**，只初始化 LVGL，
 *     这样固件仍能编译、烧录、跑按键逻辑；串口会明确打印降级原因，
 *     避免"屏幕黑 = 驱动写错"的误判。
 *   - 产品无触摸：不注册 pointer indev。
 */
#include "board_port.h"
#include "board_pins.h"
#include "board_pins_sim.h"

#include "esp_lcd_panel_io.h"
#include "esp_lcd_panel_ops.h"
#include "esp_lcd_panel_vendor.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

static const char *TAG = "board_port";

enum { LCD_ROWS = 40 };
enum { LCD_SPI_HZ = 40 * 1000 * 1000 };

static esp_lcd_panel_handle_t panel;
static lv_disp_drv_t display_driver;
static lv_disp_draw_buf_t draw_buffer;
static DMA_ATTR lv_color_t pixels_a[SCREEN_WIDTH * LCD_ROWS];
static DMA_ATTR lv_color_t pixels_b[SCREEN_WIDTH * LCD_ROWS];
static void *fallback_buf; /* 降级路径的堆缓冲（无真面板时用） */
static bool display_ready;

static void tick(void *context)
{
    (void)context;
    lv_tick_inc(5);
}

static bool flush_done(esp_lcd_panel_io_handle_t io, esp_lcd_panel_io_event_data_t *event, void *context)
{
    (void)io;
    (void)event;
    lv_disp_flush_ready(context);
    return false;
}

static void flush(lv_disp_drv_t *driver, const lv_area_t *area, lv_color_t *data)
{
    if (!panel) {
        /* 降级路径：没有面板就把这一帧丢掉，但必须回调 ready，
         * 否则 LVGL 会一直等这块缓冲，刷新流水线卡死。 */
        lv_disp_flush_ready(driver);
        return;
    }
    esp_lcd_panel_draw_bitmap(panel, area->x1, area->y1, area->x2 + 1, area->y2 + 1, data);
}

/*
 * 引脚来源，优先级：
 *   1) 真板引脚表（BOARD_PINS_READY=1）—— 唯一有硬件依据的来源；
 *   2) 仿真引脚（CONFIG_AICOOKIE_SIM_PANEL=1 且真表未交付）—— 仅供 esp-emu
 *      + cosim lcd-view 出图，没有任何硬件依据，见 board_pins_sim.h。
 * 两者都不满足时不初始化面板，只注册丢弃式 display（逻辑可跑，屏幕不亮）。
 */
typedef struct {
    int sclk, mosi, cs, dc, rst, bl;
    int spi_hz;
} lcd_pins_t;

static bool resolve_lcd_pins(lcd_pins_t *out)
{
    if (BOARD_PINS_READY &&
        BOARD_LCD_SCLK != BOARD_PIN_UNASSIGNED &&
        BOARD_LCD_MOSI != BOARD_PIN_UNASSIGNED &&
        BOARD_LCD_CS   != BOARD_PIN_UNASSIGNED &&
        BOARD_LCD_DC   != BOARD_PIN_UNASSIGNED) {
        out->sclk = BOARD_LCD_SCLK;
        out->mosi = BOARD_LCD_MOSI;
        out->cs   = BOARD_LCD_CS;
        out->dc   = BOARD_LCD_DC;
        out->rst  = BOARD_LCD_RST;
        out->bl   = BOARD_LCD_BL;
        out->spi_hz = LCD_SPI_HZ;
        return true;
    }

#if CONFIG_AICOOKIE_SIM_PANEL
    out->sclk = BOARD_SIM_LCD_SCLK;
    out->mosi = BOARD_SIM_LCD_MOSI;
    out->cs   = BOARD_SIM_LCD_CS;
    out->dc   = BOARD_SIM_LCD_DC;
    out->rst  = BOARD_SIM_LCD_RST;
    out->bl   = BOARD_SIM_LCD_BL;
    out->spi_hz = BOARD_SIM_LCD_SPI_HZ;
    ESP_LOGW(TAG, "使用**仿真专用**面板引脚（无硬件依据，仅供 esp-emu 出图）："
                  "SCLK=%d MOSI=%d CS=%d DC=%d RST=%d",
             out->sclk, out->mosi, out->cs, out->dc, out->rst);
    return true;
#else
    (void)out;
    return false;
#endif
}

/* 返回是否真的初始化了面板。 */
static bool init_display(void)
{
    /* 必须初始化：-Werror=maybe-uninitialized 会把「未赋值就读」当错误
     * （resolve_lcd_pins 在 CONFIG_AICOOKIE_SIM_PANEL=n 时直接返回 false，
     *  编译器认为 out 从未被写）。 */
    lcd_pins_t pins = {0};
    if (!resolve_lcd_pins(&pins)) {
        ESP_LOGW(TAG, "引脚表未交付（BOARD_PINS_READY=0），跳过面板初始化；"
                      "固件仍可运行按键逻辑，屏幕不会亮。");
        return false;
    }

    const spi_bus_config_t bus_config = {
        .sclk_io_num = pins.sclk,
        .mosi_io_num = pins.mosi,
        .miso_io_num = -1,
        .quadwp_io_num = -1,
        .quadhd_io_num = -1,
        .max_transfer_sz = sizeof(pixels_a),
    };
    ESP_ERROR_CHECK(spi_bus_initialize(SPI2_HOST, &bus_config, SPI_DMA_CH_AUTO));

    const esp_lcd_panel_io_spi_config_t io_config = {
        .cs_gpio_num = pins.cs,
        .dc_gpio_num = pins.dc,
        .pclk_hz = pins.spi_hz,
        .lcd_cmd_bits = 8,
        .lcd_param_bits = 8,
        .trans_queue_depth = 2,
        .on_color_trans_done = flush_done,
        .user_ctx = &display_driver,
    };
    esp_lcd_panel_io_handle_t io;
    ESP_ERROR_CHECK(esp_lcd_new_panel_io_spi(SPI2_HOST, &io_config, &io));

    const esp_lcd_panel_dev_config_t panel_config = {
        .reset_gpio_num = pins.rst,
        .rgb_ele_order = LCD_RGB_ELEMENT_ORDER_RGB,
        .bits_per_pixel = 16,
    };
    /* 控制器型号待样板确认；暂按 ST7789 类 SPI 面板处理，确认后按实际型号替换。 */
    ESP_ERROR_CHECK(esp_lcd_new_panel_st7789(io, &panel_config, &panel));
    ESP_ERROR_CHECK(esp_lcd_panel_reset(panel));
    ESP_ERROR_CHECK(esp_lcd_panel_init(panel));
    ESP_ERROR_CHECK(esp_lcd_panel_swap_xy(panel, true));
    ESP_ERROR_CHECK(esp_lcd_panel_mirror(panel, true, false));
    ESP_ERROR_CHECK(esp_lcd_panel_disp_on_off(panel, true));

    lv_disp_draw_buf_init(&draw_buffer, pixels_a, pixels_b, SCREEN_WIDTH * LCD_ROWS);
    display_ready = true;
    return true;
}

void board_port_init(void)
{
    ESP_LOGI(TAG, "profile=%s (practice only)", BOARD_PINS_READY ? "starter-draft" : "simulation-fallback");
    lv_init();
    const bool real_panel = init_display();

    /* 降级路径（引脚表未交付）也**必须注册 display**。
     * 两条实测踩过的坑，勿改回：
     *   1) 注册了 display 却不给 draw_buf → LVGL 刷新时解引用 NULL，
     *      LoadProhibited / excvaddr=0x18，崩在 lv_refr.c:refr_invalid_areas。
     *   2) 干脆不注册 display → lv_obj_create 时崩在 lv_obj_pos.c:
     *      lv_obj_mark_layout_as_dirty，因为 LVGL 建对象时就要向 display 取几何。
     * 所以正确做法是：始终注册 display；没有真面板时用一个堆缓冲 + 丢弃式 flush，
     * UI 逻辑（对象树、group 焦点、按键分发）照常跑，只是不渲染。 */
    if (real_panel) {
        /* init_display() 已用静态双缓冲初始化 draw_buffer */
    } else {
        fallback_buf = heap_caps_malloc(SCREEN_WIDTH * LCD_ROWS * sizeof(lv_color_t),
                                        MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
        if (!fallback_buf) {
            ESP_LOGE(TAG, "降级显示缓冲分配失败（%u B），无法初始化 LVGL",
                     (unsigned)(SCREEN_WIDTH * LCD_ROWS * sizeof(lv_color_t)));
            return;
        }
        lv_disp_draw_buf_init(&draw_buffer, fallback_buf, NULL, SCREEN_WIDTH * LCD_ROWS);
        ESP_LOGW(TAG, "显示未就绪：等引脚表与面板型号确认后，只需改 board_pins.h 并置 BOARD_PINS_READY=1");
        ESP_LOGW(TAG, "已注册丢弃式 display（%dx%d，%u B 缓冲）：UI 与按键逻辑可跑，屏幕不会亮。",
                 SCREEN_WIDTH, SCREEN_HEIGHT,
                 (unsigned)(SCREEN_WIDTH * LCD_ROWS * sizeof(lv_color_t)));
    }

    lv_disp_drv_init(&display_driver);
    display_driver.hor_res = SCREEN_WIDTH;
    display_driver.ver_res = SCREEN_HEIGHT;
    display_driver.flush_cb = flush;
    display_driver.draw_buf = &draw_buffer;
    lv_disp_drv_register(&display_driver);

    const esp_timer_create_args_t timer_args = {.callback = tick, .name = "lvgl_tick"};
    esp_timer_handle_t timer;
    ESP_ERROR_CHECK(esp_timer_create(&timer_args, &timer));
    ESP_ERROR_CHECK(esp_timer_start_periodic(timer, 5000));
}

bool board_port_display_ready(void)
{
    return display_ready;
}
