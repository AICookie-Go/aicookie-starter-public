#!/usr/bin/env bash
# AICookie 创作者仓库 · **模拟器专用**构建
#
# 与 tools/build_all.sh 的区别（很重要）：
#   - build_all.sh  → build/        sdkconfig.s3    真板配置，**交付产物**
#   - build_sim.sh  → build-sim/    sdkconfig.sim   打开 CONFIG_AICOOKIE_SIM_PANEL，
#                                                  用仿真专用引脚，**只给 esp-emu 出图**
# 两条路径的产物目录和 sdkconfig 都分开，模拟器配置绝不会混进交付固件。
#
# 用法：./tools/build_sim.sh
# 退出码 0 = 编译通过且 ELF 架构为 Xtensa。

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

IDF_S3="${IDF_PATH:-${AICOOKIE_IDF_PATH:-$HOME/esp/esp-idf-v6.0.1}}"
PY_S3="${IDF_PYTHON_ENV_PATH:-${AICOOKIE_PY_ENV:-$HOME/.espressif-v6.0.1/python_env/idf6.0_py3.10_env}}"
ROM_S3="${ESP_ROM_ELF_DIR:-${AICOOKIE_ROM_ELF_DIR:-$HOME/.espressif-v6.0.1/tools/esp-rom-elfs/20241011}}"
if [ -n "${AICOOKIE_XTENSA_BIN:-}" ]; then
    XTENSA_S3="$AICOOKIE_XTENSA_BIN"
elif _gcc="$(command -v xtensa-esp32s3-elf-gcc 2>/dev/null)"; then
    XTENSA_S3="$(dirname "$_gcc")"
else
    XTENSA_S3="$HOME/.espressif-v6.0.1/tools/xtensa-esp-elf/esp-15.2.0_20251204/xtensa-esp-elf/bin"
fi

for p in "$IDF_S3" "$PY_S3/bin/python" "$ROM_S3"; do
    [ -e "$p" ] || { echo "[sim-build] 缺少路径: $p" >&2; exit 1; }
done
[ -x "$XTENSA_S3/xtensa-esp32s3-elf-gcc" ] || { echo "[sim-build] 缺 xtensa 编译器" >&2; exit 1; }

export IDF_PATH="$IDF_S3" IDF_PYTHON_ENV_PATH="$PY_S3" ESP_IDF_VERSION=6.0.1
export ESP_ROM_ELF_DIR="$ROM_S3"
export PATH="$XTENSA_S3:$PY_S3/bin:/opt/homebrew/bin:$PATH"

# 仿真开关走 SDKCONFIG_DEFAULTS 追加一份 .defaults（IDF 官方机制：多个 defaults
# 按顺序合并，后面的覆盖前面的）。
#
# 踩过的坑：早先是想「生成 sdkconfig.sim 再 -D SDKCONFIG 指过去」，但 -D SDKCONFIG
# 指向的文件是 **输出** sdkconfig，idf.py 会用它重新生成整个文件，追加进去的
# `CONFIG_AICOOKIE_SIM_PANEL=y` 直接被丢掉，结果是 `# ... is not set`，
# 仿真引脚根本没启用（表现：cosim 挂上了但一次 SPI 传输都没有，出不了图）。
SIM_DEFAULTS="$ROOT/sdkconfig.sim.defaults"
{
    echo "# —— 模拟器专用（tools/build_sim.sh 生成，勿手改）——"
    echo "# 打开仿真面板引脚：真板引脚表未交付时用 board_pins_sim.h，仅供 esp-emu 出图。"
    echo "CONFIG_AICOOKIE_SIM_PANEL=y"
    echo "# 关掉 BLE 配网：esp-emu 没有射频，NimBLE 起不来会拖垮模拟器门禁。"
    echo "CONFIG_AICOOKIE_BLE_PROV=n"
} >"$SIM_DEFAULTS"

echo "===== ESP32-S3 / 模拟器构建（仿真面板）====="
SDKCONFIG_DEFAULTS="$ROOT/sdkconfig.defaults;$SIM_DEFAULTS" \
"$PY_S3/bin/python" "$IDF_PATH/tools/idf.py" \
    -B build-sim -D SDKCONFIG="$ROOT/sdkconfig.sim" set-target esp32s3 build || exit 1

info="$(file build-sim/aicookie_starter.elf)"
echo "[sim-build] ${info#*: }"
echo "$info" | grep -qi Xtensa || { echo "[sim-build] ELF 架构不含 Xtensa，疑似编错目标" >&2; exit 1; }

SDKCONFIG_DEFAULTS="$ROOT/sdkconfig.defaults;$SIM_DEFAULTS" \
"$PY_S3/bin/python" "$IDF_PATH/tools/idf.py" \
    -B build-sim -D SDKCONFIG="$ROOT/sdkconfig.sim" merge-bin -o "$ROOT/build-sim/s3-sim-merged.bin" || exit 1
[ -f "$ROOT/build-sim/s3-sim-merged.bin" ] || { echo "[sim-build] 合并镜像未生成" >&2; exit 1; }

echo "模拟器固件就绪：build-sim/s3-sim-merged.bin"
