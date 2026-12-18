/*
 * input_lvgl.h — LVGL keypad 输入设备适配
 *
 * 触摸 indev 由原有的 esp_lv_adapter 负责，本模块只新增一个 keypad indev，
 * 两者共存。焦点导航依赖 lv_group：需要键盘操作的控件必须加进 group。
 */
#pragma once

#include "esp_err.h"
#include "lvgl.h"

#ifdef __cplusplus
extern "C" {
#endif

/** 注册 keypad indev 并接管原始按键边沿。幂等，可重复调用。 */
esp_err_t input_lvgl_init(void);

/** 取得 keypad indev（NULL 表示未初始化）。 */
lv_indev_t *input_lvgl_get_indev(void);

/**
 * 创建焦点组并绑定到 keypad indev。
 * 一个界面一个 group；切页时调用 input_lvgl_bind_group() 换绑。
 */
lv_group_t *input_lvgl_create_group(void);

/** 把已有 group 绑定到 keypad indev。 */
esp_err_t input_lvgl_bind_group(lv_group_t *group);

/** 把控件加入当前 group（默认 group 不存在时自动创建并绑定）。 */
esp_err_t input_lvgl_add_obj(lv_obj_t *obj);

/** 指定焦点对象。触摸点击某个控件后调用它，可让触摸与按键焦点保持一致。 */
esp_err_t input_lvgl_focus_obj(lv_obj_t *obj);

/** 默认 LVGL key 映射：A=ENTER, B=ESC, AUX=HOME, 方向键=对应方向。 */
uint32_t input_lvgl_map_key(int key);

/**
 * 在 parent 上创建三个"虚拟按键"（A/B/AUX），点击时注入逻辑按键。
 * 用途：当前硬件没有物理键时，用触摸屏验证整套 keypad 导航链路。
 * 返回创建的容器对象（NULL 表示失败）。
 */
lv_obj_t *input_lvgl_create_touch_keys(lv_obj_t *parent,
                                       int width_px, int height_px);

#ifdef __cplusplus
}
#endif
