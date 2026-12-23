# 没有 S3 开发板时怎么验：esp-emu 模拟器

> 状态：2026-12-07 落地并实测通过。本机已装 esp-emu 1.4.0。

## 为什么有这份文档

交付目标是 **ESP32-S3**，但手上一块 S3 开发板都没有。这不是「只能等硬件」——
乐鑫官方的 [esp-emulator](https://github.com/espressif/esp-emulator)（`esp-emu`）支持
`esp32s3` 的**指令级仿真**：跑的是真 mask ROM → 真二级 bootloader → 真固件镜像，
不修改固件一行代码。所以「启动对不对、逻辑对不对」这类问题，在拿到样板前就能验。

## 能验什么、不能验什么（务必分清）

| 维度 | 模拟器 | 说明 |
|---|---|---|
| 启动链（ROM → bootloader → app） | ✅ 可验 | 真 ROM、真 bootloader |
| 内存 / PSRAM 初始化 | ✅ 可验 | `--psram-size 8M` 对应上游的 8 MB PSRAM |
| 分区表、镜像头、flash 尺寸 | ✅ 可验 | 尺寸由镜像头决定（`CONFIG_ESPTOOLPY_FLASHSIZE`） |
| LVGL 对象树、布局、渲染调用 | ✅ 可验 | 配 cosim `lcd-view` 可把画面画成 PNG |
| 按键事件链路 | ✅ 可验 | 配 cosim `press` 注入 GPIO 电平 |
| panic / 回溯 / GDB 断点 | ✅ 可验 | 带 `--elf` 出符号化回溯 |
| **帧率、亮度、色彩** | ❌ 不可验 | 仿真不建模电气与时序精度 |
| **射频 / 天线 / Wi-Fi 真实连接** | ❌ 不可验 | 不建模 RF 物理层 |
| **功耗、续航、电池** | ❌ 不可验 | 无电气模型 |
| **引脚表正确性** | ❌ 不可验 | 引脚表未交付，模拟器只能验逻辑 |
| **屏幕与按键的真实手感** | ❌ 不可验 | 必须真板 |

一句话：**模拟器解决「逻辑对不对」，真板解决「物理行不行」。**

## 三条命令

```sh
# 1. 真板目标构建（交付产物，走降级显示路径）
./tools/build_all.sh

# 2. 模拟器冒烟：证明固件能启动、无 panic
./tools/sim_smoke.sh 20

# 3. 模拟器出图：把 UI 真的渲染成 PNG
./tools/build_sim.sh
./tools/sim_ui_shot.sh build/ui.png

# 4. 按键导航 + 回归断言（无双重激活）
./tools/sim_key_demo.sh
```

产物：

| 文件 | 内容 |
|---|---|
| `build/s3-merged.bin` | 普通练习合并镜像（用于模拟和启动检查） |
| `build-sim/s3-sim-merged.bin` | **仅模拟器**用（打开仿真引脚，见下） |
| `build/ui.png` | UI 渲染结果 |
| `build/sim-keys/{1-home,2-focus-moved,3-entered}.png` | 按键导航三步截图 |

## 仿真引脚：为什么需要、以及它为什么不会污染真板

公开引脚是草案。当前 BOARD_PINS_READY=1 时使用 starter-draft 配置；模拟器工具通过生成的 sdkconfig.sim 和头文件解析实际引脚。
但**不出图就验不了 UI**。所以加了一条**只在模拟器下生效**的通道：

- 引脚值在 `main/board_pins_sim.h`，文件头写明「**没有任何硬件依据**」；
- 生效条件是两个都满足：构建打开 `CONFIG_AICOOKIE_SIM_PANEL`（`tools/build_sim.sh` 负责）
  **且** `BOARD_PINS_READY == 0`；
- 真板引脚表一旦交付，`board_port.c` 的 `resolve_lcd_pins()` 优先走真表，仿真表自动失效；
- 仿真构建用**独立的** `build-sim/` 目录与 `sdkconfig.sim`，与交付产物完全隔离。
  实测交付固件的 `build/sdkconfig` 里**不含** `CONFIG_AICOOKIE_SIM_PANEL`。

⚠️ **不要**把 `board_pins_sim.h` 里的值抄进 `board_pins.h`。那是仿真用的假引脚。

## 实测抓到的两个真 bug（都已修 + 已固化为回归断言）

这两个 bug 在没有模拟器时**根本发现不了**——它们都不是编译错误。

### bug 1：降级路径把 LVGL 用崩了

`board_port.c` 的降级分支原本「不注册面板」，但同时也没给 LVGL 注册 display。
结果是固件一启动就崩，两处：

1. 注册了 display 却不给 `draw_buf` → LVGL 刷新时解引用 NULL，
   `LoadProhibited / excvaddr=0x18`，崩在 `lv_refr.c: refr_invalid_areas`；
2. 干脆不注册 display → `lv_obj_create` 崩在 `lv_obj_pos.c: lv_obj_mark_layout_as_dirty`，
   因为 LVGL 建对象时就要向 display 取几何。

**正确做法**：始终注册 display；没有真面板时用一块堆缓冲 + 丢弃式 flush
（`flush()` 里 `!panel` 就直接 `lv_disp_flush_ready()`）。
UI 逻辑照常跑，只是不渲染。

### bug 2：A 键双重激活，「一进页就自己开始飞」

A 键映射 `LV_KEY_ENTER`。LVGL 的 `indev_keypad_proc`（`lv_indev.c`）**已经会**把
ENTER 转成对「当前焦点对象」的 `LV_EVENT_PRESSED`；而 `handle_key_event` 里又手动
`lv_event_send(focused, LV_EVENT_PRESSED, NULL)` 补了一次。于是：

```
按一次 A
  ├─ 第一次（LVGL）：切页到 Beyond Orbit
  ├─ 焦点自动落到新页第一个对象 = Start 按钮
  └─ 第二次（我们的）：打在 Start 上 → toggle_flight() → 91ms 后 orbit_flying
```

埋点 dump 的事件序列（`key=10` 就是 `LV_KEY_ENTER`）：

```
I (5449) PROBE: obj=0x…60c0 code=13 key=10   ← PRESSED（LVGL 发的，切页）
I (5455) aicookie: orbit_ready
I (5526) PROBE: obj=0x…73d8 code=8  key=0    ← CLICKED（A 抬起）
I (5556) PROBE: handle_key CLICK key=0 focused=0x…73d8
I (5626) PROBE: toggle_flight CALLED          ← 我们的第二次激活，打错对象
```

**修法**：`case INPUT_KEY_A` 里什么都不做，交给 LVGL。代码里有注释防止改回去。

## 门禁里挂在哪

`./tools/validate.sh` 的固件段现在有三步：

```
== 固件门禁 ==          build_all.sh + verify_firmware.py
== 模拟器冒烟 ==        sim_smoke.sh      —— 启动完成且无 panic
== 模拟器交互门禁 ==    build_sim.sh + sim_key_demo.sh —— 含无双重激活断言
```

本机没装 esp-emu 时，冒烟降级为 **P1 提示**（不是失败），不会挡住没有模拟器的环境。

## 装 esp-emu

```sh
curl -fsSL https://raw.githubusercontent.com/espressif/esp-emulator/main/install.sh | sh
# 默认装到 ~/.local/bin/esp-emu；--bin-dir 可改，--version X.Y.Z 可钉版本
```

本机实测版本 **1.4.0**（aarch64-apple-darwin）。升级：`esp-emu update`。
