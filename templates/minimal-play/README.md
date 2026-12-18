# 最小玩法模板

> 一个能编译、能跑、按键有反应的玩法骨架。
> 只改两段，其余是启动骨架。

---

## 30 秒上手

```bash
# 1. 生成一个玩法（名字小写，可带连字符）
./tools/new_play.sh tomato-clock

# 2. 打开生成的文件，改标了「改这里」的两段
#    main/plays/tomato-clock.c  →  on_key() / build_ui()

# 3. 编译
./tools/build_all.sh

# 4. 没有真板？先在模拟器里看画面 + 验按键
./tools/build_sim.sh
./tools/sim_ui_shot.sh build/ui.png        # 出图
./tools/sim_press_demo.sh                  # 按下 A，断言画面变化
```

完成后 `main/plays/tomato-clock.c` 就是你的玩法，`main/CMakeLists.txt` 的
`AICOOKIE_PLAY_SRC` 已指向它。

切回仓库自带演示：`./tools/new_play.sh --reset`

---

## 文件里哪能改、哪别动

| 区域 | 能不能改 | 说明 |
|---|---|---|
| `on_key()` | **改这里 ①** | 按键行为。只在 `INPUT_EVT_PRESS` 处理，避免一次按键触发两次 |
| `build_ui()` | **改这里 ②** | 页面长什么样。LVGL 建对象都放这儿 |
| `app_main()` | 一般不动 | 启动骨架：`board_port_init` → 建队列 → 配 8 个按键 → `input_init` → 主循环 |
| `key_listener()` | 不动 | 输入回调在输入任务里跑，只投队列，不碰 LVGL |

---

## 三个必须知道的点

**1. LVGL 不是线程安全的。** 按键回调（`key_listener`）跑在输入任务，**不能**直接调
`lv_label_set_text`。模板里是「回调投队列 → 主循环取出来改界面」，照这个走。

**2. 只在 PRESS 处理。** 按住会发 `REPEAT`，抬手会发 `RELEASE` + `CLICK`。
在 `PRESS` 里改状态，一次按键才只改一次。

**3. 不初始化 NVS / Wi-Fi / BLE。** 玩法固件被 Launcher 装进槽位运行，配网和云端任务
都归 Launcher。重复初始化只会抢资源、拖慢启动，还可能和 Launcher 的 NVS 打架。

---

## 加东西

| 想加 | 去哪看 |
|---|---|
| 第二屏 / 多页面切换 | 参照 `main/landscape_ui.c` 的 `show_page()`：建多个 `lv_obj`，切显隐 |
| 中文界面 | `docs/development/engineering/chinese-font.md`（内置 Montserrat 只有 ASCII） |
| 存档（掉电保留） | 用 NVS 的独立命名空间，不要写入 Launcher 与系统保留的命名空间 |
| 声音 | 参照 `main/preview_audio.c`，ES8311 Codec，引脚见 `main/board_pins.h` |
| 焦点导航（不用手写方向键逻辑） | `input_lvgl_create_group()` + `input_lvgl_bind_group()`，见演示玩法 |
| 回 Launcher | 接口未定（等官方模板 v1 头文件），先别自己拼地址 |

---

## 交付前

```bash
./tools/validate.sh        # 完整门禁：静态 + 主机测试 + 固件 + 模拟器
```

必须 `P0=0 P1=0`。真机验证要单独授权，编译通过**不等于**可以烧录。

---

## 已验证（2026-12-12）

| 项 | 结果 |
|---|---|
| `new_play.sh demo-count` 生成 | ✅ 文件生成、CMake 入口切换 |
| 模拟器编译 | ✅ `build-sim/s3-sim-merged.bin` |
| 模拟器启动 | ✅ `play: boot: play=demo-count display=ready`，无 panic |
| 出图 | ✅ `PLAY // demo-count` / `0` / 按键提示 |
| 按 A | ✅ `play: key=A count=1`，画面从 0 变 1（两张图哈希不同） |
| `--reset` 回演示 | ✅ 默认 `landscape_ui.c` 编译通过 |
