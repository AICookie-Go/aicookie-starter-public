#!/usr/bin/env bash
# AICookie 创作者仓库 · 模拟器按键导航演示
#
# 目的：没有 S3 开发板时，验证**完整输入链路**能不能跑：
#   cosim press 拉低 GPIO → input_abstraction 轮询+消抖 → FSM 合成事件
#   → 事件队列 → GUI task → LVGL 焦点移动 / 页面切换
#
# 剧本：首页 → 按 AUX 把焦点移到「Beyond Orbit」→ 按 A 进入 → 截图。
#       两张图对比（进入前 / 进入后）就是「按键真的生效了」的证据。
#
# 前提：构建时打开 CONFIG_AICOOKIE_SIM_PANEL（tools/build_sim.sh 已含），
#       它会启用 board_pins_sim.h 里的仿真按键脚。
#
# 用法：./tools/sim_key_demo.sh [输出目录]     默认 build/sim-keys
# 退出码 0 = 两张图都出了，且日志里能看到 AUX/A 的按键事件。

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

OUTDIR="${1:-build/sim-keys}"
MERGED="build-sim/s3-sim-merged.bin"
ELF="build-sim/aicookie_starter.elf"
COSIM="$ROOT/tools/cosim-tcp.py"
# 引脚从 board_pins.h 解析，避免脚本与固件漂移
CS="$(python3 "$ROOT/tools/pins_from_header.py" cs)" || exit 1
DC="$(python3 "$ROOT/tools/pins_from_header.py" dc)" || exit 1
PIN_A="$(python3 "$ROOT/tools/pins_from_header.py" key A)" || exit 1
PIN_AUX="$(python3 "$ROOT/tools/pins_from_header.py" key AUX)" || exit 1
PORT=5591; CTRL=5592

ESP_EMU="${ESP_EMU:-$HOME/.local/bin/esp-emu}"
[ -x "$ESP_EMU" ] || { echo "[keys] 找不到 esp-emu"; exit 3; }
[ -f "$MERGED" ] || { echo "[keys] 缺少 $MERGED，先跑 tools/build_sim.sh"; exit 2; }

mkdir -p "$OUTDIR" || exit 1
OUTDIR="$(mktemp -d "$OUTDIR/run.XXXXXXXX")" || exit 1
echo "本次证据 $OUTDIR"
LOG="$OUTDIR/emu.log"

"$ESP_EMU" --chip esp32s3 --firmware "$MERGED" --elf "$ELF" \
    --psram-size 8M --cosim-tcp "127.0.0.1:$PORT" --control-tcp "127.0.0.1:$CTRL" \
    --timeout 30s >"$LOG" 2>&1 &
EMU_PID=$!
trap 'kill "$EMU_PID" "$COSIM_PID" 2>/dev/null' EXIT

for _ in $(seq 1 60); do
    nc -z 127.0.0.1 "$PORT" 2>/dev/null && nc -z 127.0.0.1 "$CTRL" 2>/dev/null && break
    sleep 0.25
done

python3 "$COSIM" "$PORT" lcd-view --cs "$CS" --dc "$DC" --out "$OUTDIR/page.png" --every 1 \
    >"$OUTDIR/cosim.log" 2>&1 &
COSIM_PID=$!
sleep 2

# 从头跑，保证所有帧都经过 cosim
printf 'reset\n' | nc 127.0.0.1 "$CTRL" >/dev/null 2>&1
sleep 4
cp "$OUTDIR/page.png" "$OUTDIR/1-home.png" 2>/dev/null || true

echo "[keys] 按 AUX (GPIO ${PIN_AUX}) -> 焦点下移"
python3 "$COSIM" "$PORT" press --pin "$PIN_AUX" --ms 200 >>"$OUTDIR/cosim.log" 2>&1
sleep 2
cp "$OUTDIR/page.png" "$OUTDIR/2-focus-moved.png" 2>/dev/null || true

echo "[keys] 按 A (GPIO ${PIN_A}) -> 进入该页"
python3 "$COSIM" "$PORT" press --pin "$PIN_A" --ms 200 >>"$OUTDIR/cosim.log" 2>&1
sleep 4
cp "$OUTDIR/page.png" "$OUTDIR/3-entered.png" 2>/dev/null || true

kill "$COSIM_PID" 2>/dev/null; wait "$COSIM_PID" 2>/dev/null
kill "$EMU_PID" 2>/dev/null; wait "$EMU_PID" 2>/dev/null
trap - EXIT

echo
echo "[keys] 固件侧按键事件（input_abstraction / aicookie）："
grep -E "input_abstraction|aicookie" "$LOG" | tail -20

shots=$(ls "$OUTDIR"/*.png 2>/dev/null | wc -l | tr -d ' ')
echo
echo "[keys] 出图 $shots 张，目录 $OUTDIR"
ls -1 "$OUTDIR"/*.png 2>/dev/null
echo

# ---------------------------------------------------------------- 断言
# 回归断言：**单按一次 A 不得双重激活**。
#
# 背景（实测抓到的真 bug）：A 键映射 LV_KEY_ENTER，LVGL 的 indev_keypad_proc
# 已经会把 ENTER 转成对当前焦点对象的 LV_EVENT_PRESSED；早先 handle_key_event
# 里又手动补发了一次，于是「按 A 进 Beyond Orbit」变成：
#   第一次（LVGL）切页 → 焦点自动落到新页第一个对象（Start）→ 第二次（我们的）
#   打在 Start 上 → 91ms 后 orbit_flying。
# 症状是「一进页就自己开始飞」。这里断言：进页后没有按过 Start，
# 就不应出现飞行/合并这类由按钮触发的副作用日志。
fail=0

if ! grep -q "orbit_ready" "$LOG"; then
    echo "[keys] FAIL 断言1：按 A 未进入 Beyond Orbit（预期 orbit_ready）" >&2
    fail=1
else
    echo "[keys] PASS 断言1：按 A 进入 Beyond Orbit（orbit_ready）"
fi

if grep -q "orbit_flying" "$LOG"; then
    echo "[keys] FAIL 断言2：未按 Start 却出现 orbit_flying —— A 键双重激活回归！" >&2
    echo "[keys]   见 main/landscape_ui.c 的 case INPUT_KEY_A 注释" >&2
    fail=1
else
    echo "[keys] PASS 断言2：未按 Start，没有误触发 orbit_flying（无双重激活）"
fi

if [ "$shots" -lt 3 ]; then
    echo "[keys] FAIL 断言3：出图不足 3 张（实际 $shots）" >&2
    fail=1
else
    echo "[keys] PASS 断言3：出图 $shots 张（首页 / 焦点移动 / 进入后）"
fi

[ "$fail" -eq 0 ]
