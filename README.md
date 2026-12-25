# AICookie 创作者仓库（aicookie-starter）

[下载 WorkBuddy 试玩包](https://github.com/AICookie-Go/aicookie-starter-public/releases/latest/download/AICookie-WorkBuddy.zip) · [使用说明](WORKBUDDY.md)

> **先做出一局能玩的，再上掌机。**
>
> 这是 AICookie 掌机的**公开创作 Starter**：提供最小固件工程、玩法模板和验证脚本。参加工作坊请先读 [AICookie M1 创作指南](docs/development/m1-workshop.md)，里面有直接复制给 WorkBuddy 或 Codex 的指令。

## 这是什么

一个 **ESP32-S3** 固件练习工程。可做环境自检、模板编译与模拟验证。它不是正式 M1 玩法 SDK：旧引脚、分区和生成的固件不得用于正式 M1 上传或烧录。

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
| 第一次用 AI 做 M1 玩法 | [M1 创作指南与可复制提示词](docs/development/m1-workshop.md) |
| 让 AI 帮我开发 Starter 练习 | `AGENTS.md` · `docs/development/ai-guide.md` · `skills/README.md` |
| 了解玩法规范（能做什么/不能做什么/怎么上架） | `docs/platform/玩法规范.md` |
| 准备环境、编译固件 | `docs/development/engineering/environment-setup.md` · `build-and-test.md` |
| 了解硬件、参与贡献 | `docs/hardware-design/specifications.md` · `docs/contribution/README.md` |
| **新建一个玩法（空骨架起步）** | `templates/minimal-play/README.md` · `./tools/new_play.sh` |
| 用 fork 做自己的玩法 | `docs/fork-guide.md` |

> [!IMPORTANT]
> 本仓库的 `main` 是**最小可运行的硬件测试基线**，不是成品玩法。
> 二次开发必须**重新设计 UI**，禁止沿用测试菜单与页面；模板接口与非 UI 逻辑仍可复用。

## 快速上手

第一次试玩只需要 Python 和浏览器。预置计数器运行实际 WebAssembly 玩法逻辑。

```bash
python3 tools/aicookie.py doctor
python3 tools/aicookie.py preview
```

访问终端显示的本地地址。修改计数规则见 `plays/counter/counter_core.h`。更多玩法的预览适配需逐项实现。要修改 C 并实时生成 Wasm，可选安装 WASI SDK 35（独立于 ESP-IDF）。

```bash
# 1. 取代码
git clone https://github.com/AICookie-Go/aicookie-starter-public.git
cd aicookie-starter-public

# 2. 环境：ESP-IDF 6.0.1（S3 目标）
#    已装过的直接 source，脚本读 IDF_PATH / IDF_PYTHON_ENV_PATH，不用改任何路径：
# 若尚未激活，按独立环境教程激活已有 6.0.1
#    没装过：docs/development/engineering/environment-setup.md

# 3. 最快验证（不需要硬件）
./tools/validate.sh --static

# 4. 编译固件（自动校验 ELF 架构为 Xtensa）
./tools/build_all.sh

# 5. 没有板也能看画面、验按键
./tools/build_sim.sh
./tools/sim_ui_shot.sh build/ui.png      # 出 PNG
./tools/sim_press_demo.sh                # 按 A，验证固件事件与画面

```

> 先激活本机 ESP-IDF 6.0.1 环境，再运行脚本；
> 可通过已激活环境的 IDF_PATH、IDF_TOOLS_PATH 和 IDF_PYTHON_ENV_PATH 指定已有安装。

工作坊：做到能编译、能模拟验证即可。正式 M1 安装按配套 SDK 和 [M1 创作指南](docs/development/m1-workshop.md) 走 Launcher 玩法安装流程，不使用这里的固件。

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
