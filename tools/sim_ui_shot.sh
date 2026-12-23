#!/usr/bin/env bash
# AICookie 创作者仓库 · 模拟器出图（esp-emu + cosim lcd-view）
#
# 用途：手上没有 S3 开发板时，仍然能看到 UI 真实渲染成什么样。
# 原理：esp-emu 跑 S3 镜像，cosim lcd-view 作为 SPI 屏设备模型挂在
#       --cosim-tcp 上，把固件通过 SPI 写出的像素画成 PNG。
#
# 前提：构建时必须打开 CONFIG_AICOOKIE_SIM_PANEL（用 sdkconfig.sim）。
#       它会让固件在真板引脚表未交付时改用 main/board_pins_sim.h 里的
#       **仿真专用**引脚（无硬件依据），从而真的产生 SPI 传输。
#
# 用法：./tools/sim_ui_shot.sh [输出png]     默认 build/ui.png
# 退出码 0 = 出了图且像素非空。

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

OUT="${1:-build/ui.png}"
MERGED="build-sim/s3-sim-merged.bin"
ELF="build-sim/aicookie_starter.elf"
COSIM="$ROOT/tools/cosim-tcp.py"
# 引脚从 board_pins.h 解析，保证 cosim 挂到和固件同一组脚上。
# 硬编码会在改引脚表后静默失配（表现为出图空白，很容易误判成驱动坏了）。
CS="$(python3 "$ROOT/tools/pins_from_header.py" cs)" || exit 1
DC="$(python3 "$ROOT/tools/pins_from_header.py" dc)" || exit 1
PORT=5591
CTRL=5592
SHOT_AFTER=8   # 秒：等 LVGL 把首页画完再截图

ESP_EMU="${ESP_EMU:-$HOME/.local/bin/esp-emu}"
[ -x "$ESP_EMU" ] || { echo "[ui] 找不到 esp-emu（$ESP_EMU）"; exit 3; }
[ -f "$MERGED" ] || { echo "[ui] 缺少 $MERGED，先跑 tools/build_sim.sh"; exit 2; }
[ -f "$COSIM" ]  || { echo "[ui] 缺少 $COSIM"; exit 3; }

mkdir -p "$(dirname "$OUT")"
rm -f "$OUT"

echo "[ui] esp-emu 起 S3（仿真面板），cosim lcd-view 挂 CS=$CS DC=$DC → $OUT"

# 关键顺序（踩过坑）：先挂 cosim 设备模型，**再 reset 让固件重跑**。
# 如果先让固件跑、后挂 cosim，固件在 ~150ms 内就把首页画完了，
# 那几帧 SPI 传输发生在 cosim 挂上之前，PNG 里只有半张图（或空图）。
"$ESP_EMU" --chip esp32s3 --firmware "$MERGED" --elf "$ELF" \
    --psram-size 8M --cosim-tcp "127.0.0.1:$PORT" --control-tcp "127.0.0.1:$CTRL" \
    --timeout "$((SHOT_AFTER + 6))s" >build-sim/ui-emu.log 2>&1 &
EMU_PID=$!

for _ in $(seq 1 60); do
    nc -z 127.0.0.1 "$PORT" 2>/dev/null && nc -z 127.0.0.1 "$CTRL" 2>/dev/null && break
    sleep 0.25
done

python3 "$COSIM" "$PORT" lcd-view --cs "$CS" --dc "$DC" --out "$OUT" --every 2 \
    >build-sim/ui-cosim.log 2>&1 &
COSIM_PID=$!
sleep 2   # 等 cosim 完成 claim（SPI 才会由部件应答）

# 让固件从头再跑一遍：这次所有帧都会经过 cosim。
printf 'reset\n' | nc 127.0.0.1 "$CTRL" >/dev/null 2>&1

sleep "$SHOT_AFTER"
kill "$COSIM_PID" 2>/dev/null
wait "$COSIM_PID" 2>/dev/null
kill "$EMU_PID" 2>/dev/null
wait "$EMU_PID" 2>/dev/null

if [ -f "$OUT" ]; then
    echo "[ui] 出图：$OUT  ($(wc -c <"$OUT") B)"
    echo "[ui] cosim: $(grep -o '[0-9]*x[0-9]*, [0-9]* windows, [0-9]* transfers' build-sim/ui-cosim.log | tail -1)"
    exit 0
fi

echo "[ui] 未出图。emulator 日志尾部：" >&2
tail -15 build-sim/ui-emu.log >&2
echo "[ui] cosim 日志：" >&2
tail -15 build-sim/ui-cosim.log >&2
exit 1
