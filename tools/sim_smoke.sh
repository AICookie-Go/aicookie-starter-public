#!/usr/bin/env bash
# AICookie 创作者仓库 · S3 固件模拟器冒烟（esp-emu）
#
# 为什么需要它：真机是 ESP32-S3，但手上没有 S3 开发板。esp-emu 支持 esp32s3
# 指令级仿真（真 ROM → 真 bootloader → 真镜像），所以「没有板子」不等于
# 「不能验证固件能跑」。这个脚本把 S3 合并镜像丢进 esp-emu 跑一遍，作为
# 回归门禁。
#
# 边界（务必清楚）：esp-emu 不建模射频、电气特性、精确时序，也不建模板上
# 第二颗 MCU。所以它验的是「逻辑对不对」，不是「物理行不行」：
#   ✅ 可验：启动链、bootloader 分支、内存/PSRAM 初始化、LVGL 对象树与渲染
#           调用、按键事件管线、任务调度、panic 与回溯
#   ❌ 不可验：帧率、亮度色彩、射频/天线、功耗续航、真实屏幕与按键手感、
#            引脚表正确性（引脚表未交付，这里全走降级路径）
#
# 用法：./tools/sim_smoke.sh [超时秒数]     默认 20
# 退出码 0 = 启动到 boot 完成标记且无 panic。

set -uo pipefail

unset PYTHONPATH PYTHONHOME
unset SANDBOX_CENTER_IPC_ADDRESS SANDBOX_CENTER_UID SANDBOX_IPC_TRACE_SESSION
unset CODEBUDDY_SANDBOX_BROKER_CAPABILITY CODEBUDDY_SANDBOX_BROKER_TIMEOUT_MS
unset NODE_OPTIONS
_clean_path=""; _ifs="$IFS"; IFS=':'
for d in $PATH; do
    case "$d" in *sandbox-center-runtime-kit*) continue ;; esac
    _clean_path="${_clean_path:+$_clean_path:}$d"
done
IFS="$_ifs"; export PATH="$_clean_path"

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$ROOT"

TIMEOUT="${1:-20}"
MERGED="build/s3-merged.bin"
ELF="build/aicookie_starter.elf"
LOG="build/sim-smoke.log"

# 启动完成的判据：固件在 app_main 末尾打印的 boot 行。
if grep -qE '^[[:space:]]*set\(AICOOKIE_PLAY_SRC "landscape_ui.c"\)' main/CMakeLists.txt; then
    BOOT_MARKER="aicookie: volume="
else
    BOOT_MARKER="boot: play="
fi

BOOT_MARKER="${AICOOKIE_BOOT_MARKER:-$BOOT_MARKER}"
ESP_EMU="${ESP_EMU:-$(command -v esp-emu || true)}"
if [ -z "$ESP_EMU" ] && [ -x "$HOME/.local/bin/esp-emu" ]; then
    ESP_EMU="$HOME/.local/bin/esp-emu"
fi
if [ -z "${ESP_EMU:-}" ] || [ ! -x "$ESP_EMU" ]; then
    echo "[sim] 找不到 esp-emu，跳过模拟器冒烟。"
    echo "[sim] 安装：curl -fsSL https://raw.githubusercontent.com/espressif/esp-emulator/main/install.sh | sh"
    exit 3   # 3 = 未运行（环境缺件），不是失败
fi

if [ ! -f "$MERGED" ]; then
    echo "[sim] 缺少 $MERGED，先跑 tools/build_all.sh 并生成合并镜像。" >&2
    exit 2
fi

echo "[sim] esp-emu: $("$ESP_EMU" --version 2>/dev/null | head -1 || echo unknown)"
echo "[sim] chip=esp32s3  psram=8M  timeout=${TIMEOUT}s"

"$ESP_EMU" \
    --chip esp32s3 \
    --firmware "$MERGED" \
    --elf "$ELF" \
    --psram-size 8M \
    --timeout "${TIMEOUT}s" \
    --exit-on "$BOOT_MARKER" \
    >"$LOG" 2>&1
rc=$?

# 注意：grep -c 无匹配时仍会打印 0 并返回 1，所以**不要**写 `|| echo 0`，
# 否则命令替换会拿到 "0\n0"，后面的 [ ] 直接报 integer expression expected。
panics=$(grep -c "Firmware abort\|CPU fault\|Guru Meditation\|LoadProhibited\|StoreProhibited" "$LOG" 2>/dev/null)
reached=$(grep -Fc "$BOOT_MARKER" "$LOG" 2>/dev/null)
panics=${panics:-0}
reached=${reached:-0}

echo "[sim] esp-emu 退出码=$rc  启动标记命中=$reached  panic 计数=$panics  日志=$LOG"

if [ "$panics" -ne 0 ]; then
    echo "[sim] 失败：固件在模拟器中崩溃。回溯：" >&2
    sed -n '/Backtrace/,$p' "$LOG" | head -20 >&2
    exit 1
fi

if [ "$reached" -eq 0 ]; then
    echo "[sim] 失败：未到达启动完成标记 '$BOOT_MARKER'（超时或提前退出）。" >&2
    tail -20 "$LOG" >&2
    exit 1
fi

if [ "$rc" -ne 0 ]; then
    echo "[sim] 失败：退出码 $rc（非 0），虽已命中启动标记。" >&2
    exit 1
fi

echo "[sim] PASS：S3 固件在 esp-emu 中启动完成且无 panic。"
exit 0
