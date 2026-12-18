#!/usr/bin/env bash
# AICookie 创作者仓库 · 固件编译验证
# ESP32-S3（真目标，IDF 6.0.1，Xtensa）+ 外挂 16 MB Flash
#
# 真机是 S3（见 docs/hardware-design/specifications.md，转写自上游权威页
# 《硬件与底层驱动》）。编译成功 ≠ 产物是对的，所以这里额外校验 ELF 架构，
# 防止"编了个别的 target 还报成功"。
#
# 用法：./tools/build_all.sh [s3|all]   默认 all（当前只有 S3 一个目标）
#   退出码 0 = 编译通过且 ELF 架构正确。

# 不用 -e：函数被放在 `&&` / `||` 左侧时 errexit 会被抑制，
# 结果就是 build 失败却一路走到最后那行 echo，报假成功。
set -uo pipefail

# 关键：若本脚本经 wb-run 在独立 session 里跑，会继承 WorkBuddy 沙箱注入的
# PYTHONPATH / PATH。独立 session 里 broker 已关闭，Python 一 import 就报
# "_BrokerProtocolError: execution attempt 不存在或已关闭"。
# 这里统一剥掉沙箱 shim，保证用干净的 Python 环境（交互式直接跑时无影响）。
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
TARGET="${1:-all}"

# 环境路径：**优先用环境变量**，所以外部先 `source $IDF_PATH/export.sh` 就能直接用，
# 不需要改脚本。只有都没设时才回落到用户目录下的示例路径。
#   IDF_S3   ← $IDF_PATH
#   PY_S3    ← $IDF_PYTHON_ENV_PATH
#   ROM_S3   ← $ESP_ROM_ELF_DIR
#   XTENSA   ← $AICOOKIE_XTENSA_BIN，否则从 PATH 里的 xtensa-esp32s3-elf-gcc 反推
#
# 注意：IDF 6.0.1 对 xtensa 工具链做版本校验，必须是 esp-15.2.0_20251204，
#       不能用别的 .espressif 目录里更高版本的 xtensa（会报 "Tool doesn't match"）。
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

check_env() {
    local label="$1"; shift
    for p in "$@"; do
        if [ ! -e "$p" ]; then
            echo "[$label] 缺少路径: $p" >&2
            return 1
        fi
    done
}

# 每个目标用独立的 sdkconfig 文件，避免 set-target 污染共享的 sdkconfig。
# 注意：-D SDKCONFIG 的值若落在 build/ 里，idf.py 会先创建该目录再跑
# set-target 的 fullclean，此时目录不是 CMake 目录 → 拒绝清理 → 构建失败。
# 所以 config 文件放工程根目录（sdkconfig.s3）。
with_config() {
    local which="$1"; shift
    cd "$ROOT"
    case "$which" in
        s3) export SDKCONFIG_DEFAULTS="sdkconfig.defaults" ;;
    esac
    local rc=0
    "$@" || rc=$?
    unset SDKCONFIG_DEFAULTS
    return "$rc"
}

# 编译成功 ≠ 产物是对的。再验一次 ELF 架构，防止"编了个别的 target 还报成功"。
verify_elf() {
    local elf="$1" expect="$2" label="$3"
    [ -f "$elf" ] || { echo "[$label] 找不到产物 $elf" >&2; return 1; }
    local info
    info="$(file "$elf")"
    echo "[$label] ${info#*: }"
    echo "$info" | grep -qi -- "$expect" || {
        echo "[$label] ELF 架构不含 '$expect'，疑似编错目标" >&2
        return 1
    }
}

build_s3() {
    echo "===== ESP32-S3 / IDF 6.0.1（真目标）====="
    check_env s3 "$IDF_S3" "$PY_S3/bin/python" "$ROM_S3" || return 1
    [ -x "$XTENSA_S3/xtensa-esp32s3-elf-gcc" ] || { echo "[s3] 缺 xtensa-esp32s3 编译器（$XTENSA_S3）" >&2; return 1; }
    export IDF_PATH="$IDF_S3" IDF_PYTHON_ENV_PATH="$PY_S3" ESP_IDF_VERSION=6.0.1
    export ESP_ROM_ELF_DIR="$ROM_S3"
    export PATH="$XTENSA_S3:$PY_S3/bin:/opt/homebrew/bin:$PATH"
    cd "$ROOT"
    with_config s3 "$PY_S3/bin/python" "$IDF_PATH/tools/idf.py" -B build -D SDKCONFIG="$ROOT/sdkconfig.s3" set-target esp32s3 build || return 1
    verify_elf build/aicookie_starter.elf 'Xtensa' s3 || return 1
    # 合并镜像：模拟器冒烟（tools/sim_smoke.sh）要跑的就是它，也是真机一次刷入用的文件。
    with_config s3 "$PY_S3/bin/python" "$IDF_PATH/tools/idf.py" -B build -D SDKCONFIG="$ROOT/sdkconfig.s3" merge-bin -o "$ROOT/build/s3-merged.bin" || return 1
    [ -f "$ROOT/build/s3-merged.bin" ] || { echo "[s3] 合并镜像未生成" >&2; return 1; }
}

case "$TARGET" in
    s3)  build_s3 ;;
    all) build_s3 ;;
    *)   echo "用法: $0 [s3|all]" >&2; exit 2 ;;
esac
rc=$?

if [ "$rc" -eq 0 ]; then
    echo ""
    echo "编译通过。"
else
    echo "编译失败（rc=${rc}），未通过。" >&2
fi
exit "$rc"
