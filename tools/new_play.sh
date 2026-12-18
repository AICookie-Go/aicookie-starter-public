#!/usr/bin/env bash
# 新建一个玩法：把模板复制成 main/plays/<名字>.c，并把构建入口切过去。
#
#   ./tools/new_play.sh my-game     # 新建
#   ./tools/new_play.sh --reset     # 切回仓库自带的演示玩法
#   ./tools/new_play.sh --list      # 看已有哪些玩法
#
# 只改 main/CMakeLists.txt 的一行（AICOOKIE_PLAY_SRC），不删任何文件。
set -uo pipefail

# 剥掉 WorkBuddy 沙箱注入（独立 session 里 broker 已关闭，Python/sed 读文件会报错）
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

CMAKE_FILE="main/CMakeLists.txt"
DEMO_SRC="landscape_ui.c"
TPL="templates/minimal-play/play_main.c"

set_play_src() {
    # macOS 与 GNU 的 sed -i 语法不同，用临时文件绕开
    sed "s|^set(AICOOKIE_PLAY_SRC .*|set(AICOOKIE_PLAY_SRC \"$1\")|" "$CMAKE_FILE" >"$CMAKE_FILE.tmp"
    mv "$CMAKE_FILE.tmp" "$CMAKE_FILE"
}

case "${1:-}" in
--reset)
    set_play_src "$DEMO_SRC"
    echo "已切回演示玩法：main/$DEMO_SRC"
    echo "重新构建：./tools/build_all.sh"
    exit 0
    ;;
--list)
    echo "演示玩法（默认）：main/$DEMO_SRC"
    if [ -d main/plays ]; then
        for f in main/plays/*.c; do
            [ -e "$f" ] || continue
            echo "自建玩法：$f"
        done
    else
        echo "（还没有自建玩法）"
    fi
    echo "当前入口：$(grep '^set(AICOOKIE_PLAY_SRC' "$CMAKE_FILE")"
    exit 0
    ;;
""|-h|--help)
    sed -n '2,9p' "$0" | sed 's|^# \{0,1\}||'
    exit 0
    ;;
esac

NAME="$1"
if ! printf '%s' "$NAME" | grep -Eq '^[a-z][a-z0-9-]{1,23}$'; then
    echo "名字不合法：$NAME" >&2
    echo "规则：小写字母开头，只含小写字母/数字/连字符，2–24 字符。例如 tomato-clock" >&2
    exit 1
fi

[ -f "$TPL" ] || { echo "缺模板：$TPL" >&2; exit 1; }

mkdir -p main/plays
OUT="main/plays/$NAME.c"
if [ -e "$OUT" ]; then
    echo "已存在：$OUT（不覆盖。要改直接编辑它，或换一个名字）" >&2
    exit 1
fi

sed "s|^#define PLAY_NAME \"minimal\"|#define PLAY_NAME \"$NAME\"|" "$TPL" >"$OUT"
set_play_src "plays/$NAME.c"

echo "已创建：$OUT"
echo "已切换入口：main/CMakeLists.txt → plays/$NAME.c"
echo
echo "下一步："
echo "  1) 编辑 $OUT 里标了「改这里」的两段（on_key / build_ui）"
echo "  2) 编译并验证：./tools/build_all.sh && ./tools/validate.sh"
echo "  3) 没有真板时先看画面：./tools/build_sim.sh && ./tools/sim_ui_shot.sh build/ui.png"
echo "  4) 有真板再烧：idf.py -B build -p /dev/cu.usbmodem* flash monitor"
echo
echo "切回演示玩法：./tools/new_play.sh --reset"
