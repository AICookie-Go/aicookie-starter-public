# 按键输入抽象层

把 A/B/AUX/方向键等物理按键变成 LVGL 能用的 keypad 输入。

真机是 **ESP32-S3**，**产品没有触摸**（上游《硬件与底层驱动》第 1 节未列触摸），按键是唯一输入。所以这一层同时保留**代码注入**接口（`input_inject_key()`）：在没有硬件时就能把整套焦点导航逻辑跑通，等引脚表到位后直接填 GPIO 即可，不用改上层代码。

## 目录

```
components/input_abstraction/
├── include/
│   ├── input_types.h          # 逻辑按键/事件类型（硬件无关）
│   ├── input_abstraction.h    # 初始化、监听、注入
│   └── input_lvgl.h           # keypad indev、group、触摸虚拟键
├── src/
│   ├── input_fsm.c/.h         # 纯逻辑状态机，可在 PC 单测
│   ├── input_abstraction.c    # GPIO 轮询 + 消抖 + 事件总线
│   └── input_lvgl.c           # LVGL 8/9 适配
├── test/test_input_fsm.c      # 6 组 PC 自测
├── CMakeLists.txt
├── Kconfig
└── idf_component.yml
```

## 数据流

```
GPIO (5ms 轮询 + 20ms 消抖)  ─┐
触摸虚拟键 / 代码注入         ─┼→ FSM → 事件总线 ─┬→ 用户回调（input 任务）
                              ┘                   └→ LVGL keypad indev
```

- 物理按键和虚拟键走**同一条**链路，上层分不出区别。
- LVGL 只拿 `PRESS` / `RELEASE`，自己管长按；语义事件（CLICK / DOUBLE / LONG / REPEAT）给应用层。

## 快速验证

### 1. PC 上跑状态机测试（不需要硬件）

```bash
cd components/input_abstraction
cc -std=c11 -Wall -Wextra -Iinclude -Isrc \
   test/test_input_fsm.c src/input_fsm.c -o /tmp/test_fsm
/tmp/test_fsm
```

覆盖：短按、长按+连发、IMMEDIATE 双击、WAIT_DOUBLE 双击、WAIT_DOUBLE 单击补发、上电按住不误触。**6 组全过**才继续。

### 2. 编译固件

真机是 **ESP32-S3**，用 IDF 6.0.x。本仓库用 `tools/build_all.sh` 编译并校验 ELF 架构：

```bash
./tools/build_all.sh        # 编译 S3（真目标），自动校验 ELF 架构为 Xtensa
```

单独手动编时：

```bash
idf.py -B build set-target esp32s3 build   # 真目标
```

示例默认不开 LVGL、不接 GPIO，烧录后串口会自动演示短按/双击/长按并打印事件：

```
I (1234) keypad_demo: ===== 1. 短按 A =====
I (1234) input_abstraction: A            PRESS        dur=0    ms rep=0 @1234
I (1314) input_abstraction: A            RELEASE      dur=80   ms rep=0 @1314
I (1314) input_abstraction: A            CLICK        dur=80   ms rep=0 @1314
```

## 接入到你的工程

### 第一步：填 GPIO

```bash
idf.py menuconfig
# Component config → Input abstraction layer
#   Key A GPIO / Key B GPIO / Aux key GPIO
```

**默认全是 `-1`（禁用）**。引脚表由硬件给出（上游第 4 节要求「按全部配置出一版引脚表」），**本仓库不自行定义引脚**。定案后填进去，组件会自动配上拉、消抖。低电平按下（接 GND）是最常见接法，默认已按这个配。

也可以代码里覆盖：

```c
input_config_t cfg = input_config_default();
cfg.keys[INPUT_KEY_A].gpio   = 4;
cfg.keys[INPUT_KEY_B].gpio   = 5;
cfg.keys[INPUT_KEY_AUX].gpio = 6;
input_init(&cfg);
```

### 第二步：监听事件

```c
static void on_key(const input_event_data_t *e, void *ctx)
{
    if (e->key == INPUT_KEY_A && e->event == INPUT_EVT_CLICK) {
        // 确认
    } else if (e->key == INPUT_KEY_B && e->event == INPUT_EVT_CLICK) {
        // 返回
    } else if (e->event == INPUT_EVT_LONG_PRESS) {
        // 长按：进设置 / 语音唤醒
    }
}

input_set_listener(on_key, NULL);
```

⚠️ 回调跑在 `input_evt` 任务里，**不要直接调 LVGL**。要改界面就往 GUI 任务发消息（`lv_msg_send` / 队列 / `esp_event`）。这是嵌入式里最常见的踩坑点。

### 第三步：接 LVGL（有屏幕时）

```c
#include "input_lvgl.h"

input_lvgl_init();                    // 注册 keypad indev，不动触摸 indev
lv_group_t *g = input_lvgl_create_group();

// 菜单里的按钮加进 group，才有焦点
lv_group_add_obj(g, btn_start);
lv_group_add_obj(g, btn_settings);
lv_group_focus_obj(btn_start);

// 触摸点击某控件后同步焦点，混用不打架
lv_obj_add_event_cb(obj, on_touch_focus, LV_EVENT_CLICKED, NULL);
// on_touch_focus 里：input_lvgl_focus_obj(obj);
```

A/B/AUX 默认映射 `LV_KEY_ENTER` / `LV_KEY_ESC` / `LV_KEY_HOME`，方向键映射到对应方向。

### 没有物理键时：触摸虚拟键

```c
input_lvgl_create_touch_keys(lv_scr_act(), 240, 56);
```

在屏幕底部放 A / B / AUX 三个按钮，点击时调用 `input_inject_key()`。用来在真机到货前验证导航逻辑。这些虚拟按钮**不会**被加进焦点组，不会干扰按键循环。

## 事件说明

| 事件 | 何时发 | 典型用途 |
|---|---|---|
| `PRESS` / `RELEASE` | 电平边沿 | 给 LVGL，游戏实时输入 |
| `CLICK` | 短按抬起 | 菜单确认、返回 |
| `DOUBLE_CLICK` | 双击窗口内第二次抬起 | 快捷操作 |
| `LONG_PRESS` | 超过 600ms，只发一次 | 进设置、语音唤醒 |
| `REPEAT` | 长按后每 120ms | 列表滚动、音量调节 |

`CLICK` 有两种时机（menuconfig 可切）：

- **Immediate**：抬起即发，零延迟，游戏手感好；双击会额外发 `DOUBLE_CLICK`。
- **Wait double**：等 300ms 双击窗口过了再决定，双击不会变成"确认两次"；适合菜单。

## 移植

- **芯片**：C3 / S3 / C5 都能用。只依赖 `driver/gpio` + `esp_timer` + FreeRTOS，没有芯片特定代码。本仓库交付目标是 **ESP32-S3**，引脚表到位前不要猜引脚。
- **LVGL**：代码对 8.x / 9.x 的 indev read_cb 签名和常量名做了兼容；当前依赖锁在 `^8.4.0`。
- **IDF**：`>=5.4`，在 6.0.1（S3）上实际编译通过。

## 已知边界

1. `input_set_listener()` 只保留一个监听者。需要多路就自己做一个分发回调。
2. 事件队列长度 32，满了会丢事件。极端连发下可调大 `event_queue_len`。
3. 切页面时记得换 group（`input_lvgl_bind_group`），旧控件不移除会继续吃焦点。
4. `input_deinit()` 会 reset 所有已启用 GPIO，别在还有任务用按键时调用。
