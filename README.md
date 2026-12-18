# AICookie 创作者仓库（aicookie-starter）

> **把它推上掌机，玩起来。** 简单开放，人人可造。
>
> 本仓库是 AICookie 掌机的**创作者基线**：一个可编译上机的最小固件 + 官方模板 + 一套玩法规范，让创作者（含用 AI 创作的人）能把一个想法变成能推上掌机的玩法。

## 这是什么

一个 **ESP32-S3** 固件工程。fork 之后**直接编译就能上机**——不需要从零搭环境、不需要猜硬件接口。

```
components/input_abstraction/   按键输入抽象层（A/B/AUX → LVGL keypad，FSM + 消抖 + 事件总线）
main/                           LVGL 横屏 UI 示例（320×240）
tests/                          主机可跑的逻辑测试（不需要硬件）
docs/                           产品、开发、平台、贡献规范
skills/                         AI 辅助开发的必需技能（play-*）
tools/                          门禁脚本（仓库规则 / 主机测试 / 固件构建校验）
```

> [!IMPORTANT]
> **真机是 ESP32-S3**（带 PSRAM，外挂 16 MB Flash，屏幕 320×240 横屏 SPI），音频为 ES8311 类 Codec + ≥2 W 功放。
> 硬件规格以上游权威页《硬件与底层驱动》为准，本仓库转写在 `docs/hardware-design/specifications.md`。
> 任何组件改动都要过 `./tools/build_all.sh`——它会校验 ELF 架构（S3 = Xtensa），防止编错目标却报成功。

## 找到你的起点

| 我想要…… | 从这里开始 |
|---|---|
| 让 AI 帮我开发自定义玩法 | `AGENTS.md` · `docs/development/ai-guide.md` · `skills/README.md` |
| 了解玩法规范（能做什么/不能做什么/怎么上架） | `docs/platform/玩法规范.md` |
| 准备环境、编译固件 | `docs/development/engineering/environment-setup.md` · `build-and-test.md` |
| 了解硬件、参与贡献 | `docs/hardware-design/specifications.md` · `docs/contribution/README.md` |
| **新建一个玩法（空骨架起步）** | `templates/minimal-play/README.md` · `./tools/new_play.sh` |
| 用 fork 做自己的玩法 | `docs/fork-guide.md` |

> [!IMPORTANT]
> 本仓库的 `main` 是**最小可运行的硬件测试基线**，不是成品玩法。
> 二次开发必须**重新设计 UI**，禁止沿用测试菜单与页面；模板接口与非 UI 逻辑仍可复用。

## 快速上手

```bash
# 1. 取代码
git clone https://github.com/AICookie-Go/aicookie-starter-public.git
cd aicookie-starter-public

# 2. 环境：ESP-IDF 6.0.x（S3 目标）
#    已装过的直接 source，脚本读 IDF_PATH / IDF_PYTHON_ENV_PATH，不用改任何路径：
source "$IDF_PATH/export.sh"
#    没装过：docs/development/engineering/environment-setup.md

# 3. 最快验证（不需要硬件）
./tools/validate.sh --static

# 4. 编译固件（自动校验 ELF 架构为 Xtensa）
./tools/build_all.sh

# 5. 没有板也能看画面、验按键
./tools/build_sim.sh
./tools/sim_ui_shot.sh build/ui.png      # 出 PNG
./tools/sim_press_demo.sh                # 按 A，断言画面变化

# 6. 有板再烧（需要设备 + 明确授权）
idf.py -B build -p /dev/tty.usbmodem* flash monitor
```

> 先激活本机 ESP-IDF 6.0.1 环境，再运行脚本；
> 想显式指定可用 `AICOOKIE_IDF_PATH` / `AICOOKIE_PY_ENV` / `AICOOKIE_ROM_ELF_DIR` / `AICOOKIE_XTENSA_BIN`。

## 做一个新玩法

```bash
./tools/new_play.sh my-game     # 生成 main/plays/my-game.c，并把构建入口切过去
# 改里面标了「改这里」的两段：on_key() / build_ui()
./tools/build_all.sh
```

模板说明（改哪、三个必须知道的点、加东西去哪看）：
[`templates/minimal-play/README.md`](templates/minimal-play/README.md)。

## 交付格式

每次交付必须分别报告（**不要把构建成功描述成硬件验收**）：

```text
Build: PASS / FAIL / NOT RUN
Host tests: PASS / FAIL / NOT RUN
Device tests: PASS / FAIL / NOT RUN
Unverified: 仍需板卡、仪器或用户确认的事项
```

## 许可

见 `LICENSE`。
