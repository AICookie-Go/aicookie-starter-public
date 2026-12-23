#!/usr/bin/env bash
# 模拟器按键验证：按一次 A，看画面有没有变。
#
# 用途：新建玩法后，没有真板也能确认「按键 → 输入层 → 你的处理函数」这条链通了。
#   1. 截一张初始图
#   2. cosim 拉低 A 键对应的 GPIO 200ms
#   3. 再截一张
#   4. 断言：两张图不同 + 日志里出现 key=A
#
# 与 sim_key_demo.sh 的区别：那个验的是仓库自带演示的固定剧本（Beyond Orbit），
# 这个不依赖具体玩法，换任何玩法都能跑。
#
# 用法：./tools/sim_press_demo.sh [输出目录]      默认 build/sim-press
# 退出码 0 = 按键确实改变了画面。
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

OUTDIR="${1:-build/sim-press}"
MERGED="build-sim/s3-sim-merged.bin"
ELF="build-sim/aicookie_starter.elf"
COSIM="$ROOT/tools/cosim-tcp.py"
CS="$(python3 "$ROOT/tools/pins_from_header.py" cs)" || exit 1
DC="$(python3 "$ROOT/tools/pins_from_header.py" dc)" || exit 1
PIN_A="$(python3 "$ROOT/tools/pins_from_header.py" key A)" || exit 1
PORT=5601; CTRL=5602

ESP_EMU="${ESP_EMU:-$HOME/.local/bin/esp-emu}"
[ -x "$ESP_EMU" ] || { echo "[press] 找不到 esp-emu（curl -fsSL https://raw.githubusercontent.com/espressif/esp-emulator/main/install.sh | sh）"; exit 3; }
[ -f "$MERGED" ] || { echo "[press] 缺少 $MERGED，先跑 ./tools/build_sim.sh"; exit 2; }

mkdir -p "$OUTDIR" || exit 1
OUTDIR="$(mktemp -d "$OUTDIR/run.XXXXXXXX")" || exit 1
echo "本次证据 $OUTDIR"
LOG="$OUTDIR/emu.log"

"$ESP_EMU" --chip esp32s3 --firmware "$MERGED" --elf "$ELF" \
    --psram-size 8M --cosim-tcp "127.0.0.1:$PORT" --control-tcp "127.0.0.1:$CTRL" \
    --timeout 40s >"$LOG" 2>&1 &
EMU_PID=$!
COSIM_PID=""
trap 'kill "$EMU_PID" ${COSIM_PID:+"$COSIM_PID"} 2>/dev/null' EXIT

for _ in $(seq 1 60); do
    nc -z 127.0.0.1 "$PORT" 2>/dev/null && nc -z 127.0.0.1 "$CTRL" 2>/dev/null && break
    sleep 0.25
done

python3 "$COSIM" "$PORT" lcd-view --cs "$CS" --dc "$DC" --out "$OUTDIR/page.png" --every 1 \
    >"$OUTDIR/cosim.log" 2>&1 &
COSIM_PID=$!
sleep 2

printf 'reset\n' | nc 127.0.0.1 "$CTRL" >/dev/null 2>&1
sleep 5
cp "$OUTDIR/page.png" "$OUTDIR/1-before.png" 2>/dev/null || { echo "[press] 没出首帧，检查 emu.log"; exit 4; }

echo "[press] 按 A（GPIO ${PIN_A}）200ms"
python3 "$COSIM" "$PORT" press --pin "$PIN_A" --ms 200 >>"$OUTDIR/cosim.log" 2>&1
sleep 3
cp "$OUTDIR/page.png" "$OUTDIR/2-after-a.png" 2>/dev/null || true

kill "$COSIM_PID" 2>/dev/null; wait "$COSIM_PID" 2>/dev/null
kill "$EMU_PID" 2>/dev/null; wait "$EMU_PID" 2>/dev/null
trap - EXIT

echo
fail=0
if [ ! -f "$OUTDIR/2-after-a.png" ]; then
    echo "[press] FAIL 断言0：按键后没有出新图" >&2
    fail=1
else
    echo "[press] PASS 断言0：按键后出了新图"
fi

if [ "$fail" -eq 0 ]; then
    before="$(md5 -q "$OUTDIR/1-before.png" 2>/dev/null || shasum -a 256 "$OUTDIR/1-before.png" | cut -d' ' -f1)"
    after="$(md5 -q "$OUTDIR/2-after-a.png" 2>/dev/null || shasum -a 256 "$OUTDIR/2-after-a.png" | cut -d' ' -f1)"
    if [ "$before" = "$after" ]; then
        echo "[press] FAIL 断言1：按键前后画面完全一样 —— 输入链路没接上" >&2
        echo "[press]   检查：你的 app_main 是否调了 input_init + input_set_listener" >&2
        fail=1
    else
        echo "[press] PASS 断言1：画面已变化（${before} → ${after}）"
    fi
fi

if grep -qE "key ?= ?A|key=A|PRESS.*A" "$LOG"; then
    echo "[press] PASS 断言2：固件日志里有 A 键事件"
else
    echo "[press] FAIL 断言2：日志里没有实际 A 键事件" >&2
    fail=1
fi

echo
echo "[press] 图：$OUTDIR/1-before.png  $OUTDIR/2-after-a.png"
echo "[press] 固件日志尾："
grep -E "play|aicookie|input" "$LOG" | tail -10
[ "$fail" -eq 0 ]
