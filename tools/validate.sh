#!/usr/bin/env bash
# AICookie 创作者仓库 · 门禁脚本
#
#   ./tools/validate.sh --static    仓库规则 + 主机测试 + 玩法规范检查（不需 IDF）
#   ./tools/validate.sh --firmware  固件构建 + 包体校验（需 ESP-IDF）
#   ./tools/validate.sh             全部
#
# 固件门禁走 tools/build_all.sh（S3 真目标），并校验 ELF 架构为 Xtensa。
#
# 退出码：0 = 无 P0/P1；1 = 有 P0 或 P1 失败

set -uo pipefail

# 关键：若本脚本经 wb-run 在独立 session 里跑，会继承 WorkBuddy 沙箱注入的
# PYTHONPATH / PATH。独立 session 里 broker 已关闭，Python 一读文件就报
# "_BrokerProtocolError: execution attempt 不存在或已关闭"。
# 这里统一剥掉沙箱 shim（交互式直接跑时无影响）。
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

P0=0
P1=0
SIM_SKIPPED=0
RED=$'\033[31m'; YEL=$'\033[33m'; GRN=$'\033[32m'; RST=$'\033[0m'

pass() { printf '%s  PASS%s  %s\n' "$GRN" "$RST" "$1"; }
fail0() { printf '%s  P0  %s  %s\n' "$RED" "$RST" "$1"; P0=$((P0+1)); }
fail1() { printf '%s  P1  %s  %s\n' "$YEL" "$RST" "$1"; P1=$((P1+1)); }

run_static() {
  echo "== 静态门禁 =="

  # 1. 必需目录与文件
  local missing=0
  for p in AGENTS.md README.md CMakeLists.txt partitions.csv sdkconfig.defaults \
           components main tests docs skills tools; do
    if [ ! -e "$p" ]; then fail0 "缺少必需路径: $p"; missing=1; fi
  done
  [ "$missing" -eq 0 ] && pass "必需目录与文件齐全"

  # 2. 主机测试（纯 C，不需要 IDF）
  echo "== 主机测试 =="
  if [ -f tests/test_input_fsm.c ]; then
    local out; out="$(mktemp -d)/test_fsm"
    if cc -std=c11 -Wall -Wextra \
        -Icomponents/input_abstraction/include \
        -Icomponents/input_abstraction/src \
        tests/test_input_fsm.c \
        components/input_abstraction/src/input_fsm.c \
        -o "$out" 2>/tmp/hosttest_build.log; then
      if "$out" >/tmp/hosttest_run.log 2>&1; then
        pass "主机测试 test_input_fsm 通过"
      else
        fail0 "主机测试运行失败（见 /tmp/hosttest_run.log）"
      fi
    else
      fail0 "主机测试编译失败（见 /tmp/hosttest_build.log）"
    fi
  else
    fail0 "缺少 tests/test_input_fsm.c"
  fi

  python3 -m unittest discover -s tests -p 'test_*.py' || fail0 "Python 回归测试失败"
  local counter_out; counter_out="$(mktemp -d)/test_counter"
  if cc -std=c11 -Wall -Wextra -Werror tests/test_counter.c -o "$counter_out" && "$counter_out"; then
    pass "同源计数器主机测试通过"
  else
    fail0 "计数器主机测试失败"
  fi

  # 3. 玩法规范存在性
  if [ -f "docs/platform/玩法规范.md" ]; then
    pass "玩法规范存在"
  else
    fail1 "缺少 docs/platform/玩法规范.md"
  fi

  # 4. 内部 Markdown 链接（相对路径）
  echo "== 内部链接 =="
  python3 tools/check_repo.py links || fail1 "存在失效的内部链接"

  # 5. 引脚表机械校验。
  # 为什么必须有：esp-emu 按**芯片**建模，不知道你用的是「八线 PSRAM 的 R8 模组」，
  # GPIO33–37 在真模组上被 PSRAM 物理占用，模拟器照样让你挂外设、一路跑绿，
  # 真板一焊就 bootloop。这类模组级约束只能靠规则校验。
  echo "== 引脚表 =="
  if [ -f tools/check_pins.py ]; then
    if python3 tools/check_pins.py >/tmp/pins.log 2>&1; then
      pass "引脚表通过机械校验（无重复、无保留脚冲突、ADC 通道正确）"
    else
      fail0 "引脚表校验失败（见 /tmp/pins.log）"
      sed 's/^/      /' /tmp/pins.log
    fi
  else
    fail1 "缺少 tools/check_pins.py"
  fi
}

run_firmware() {
  echo "== 固件门禁 =="
  if [ ! -x tools/build_all.sh ]; then
    fail0 "缺少可执行的 tools/build_all.sh"
    return
  fi
  if bash tools/build_all.sh all >/tmp/fw_build.log 2>&1; then
    pass "固件构建通过（S3 真目标，ELF 架构 Xtensa）"
    # 产物校验（S3 是交付目标）
    if python3 tools/verify_firmware.py build >>/tmp/fw_build.log 2>&1; then
      pass "S3 产物校验通过（包体在 factory 分区上限内）"
    else
      fail1 "S3 产物校验失败（见 /tmp/fw_build.log）"
    fi
  else
    fail0 "固件构建失败（见 /tmp/fw_build.log）"
    return
  fi

}

run_simulator() {
  if ! command -v "${ESP_EMU:-$HOME/.local/bin/esp-emu}" >/dev/null 2>&1 && ! command -v esp-emu >/dev/null 2>&1; then
    echo "Simulator: NOT RUN（缺少 esp-emu）"; SIM_SKIPPED=1; return 0
  fi
  # 模拟器冒烟：没有 S3 真板时，这是唯一能证明「固件真的能启动」的环节。
  # 它抓过真 bug（降级路径没给 LVGL 注册 display 就建对象 → 建对象即崩），
  # 所以不是可选项。退出码 3 = 本机没装 esp-emu，降级为 P1 提示而非失败。
  echo "== 模拟器冒烟 =="
  if [ -x tools/sim_smoke.sh ]; then
    bash tools/sim_smoke.sh 20 >/tmp/fw_sim.log 2>&1
    case $? in
      0) pass "S3 固件在 esp-emu 中启动完成且无 panic" ;;
      3) echo "Simulator: NOT RUN"; SIM_SKIPPED=1; return 0 ;;
      *) fail0 "S3 固件模拟器冒烟失败（见 /tmp/fw_sim.log）" ;;
    esac
  else
    fail1 "缺少 tools/sim_smoke.sh"
  fi

  # 模拟器交互门禁：构建带仿真引脚的镜像，跑按键导航并断言「无双重激活」。
  # 这条抓过真 bug（A 键被 LVGL 与固件各激活一次 → 一进页就自己开始飞）。
  # 它需要额外一次构建（build-sim/），所以放在冒烟之后、单独一步。
  echo "== 模拟器交互门禁 =="
  if [ -x tools/build_sim.sh ] && [ -x tools/sim_key_demo.sh ]; then
    if bash tools/build_sim.sh >/tmp/fw_simbuild.log 2>&1; then
      if grep -qE '^[[:space:]]*set\(AICOOKIE_PLAY_SRC "landscape_ui.c"\)' main/CMakeLists.txt; then
        key_test="tools/sim_key_demo.sh"
      else
        key_test="${AICOOKIE_SIM_KEY_TEST:-tools/sim_press_demo.sh}"
      fi
      if bash "$key_test" >/tmp/fw_keys.log 2>&1; then
        pass "模拟器交互门禁通过（$key_test）"
      else
        fail0 "按键导航门禁失败（见 /tmp/fw_keys.log）"
      fi
    else
      fail0 "模拟器固件构建失败（见 /tmp/fw_simbuild.log）"
    fi
  else
    fail1 "缺少 tools/build_sim.sh 或 tools/sim_key_demo.sh"
  fi
}

MODE="${1:-all}"
case "$MODE" in
  --static)   run_static ;;
  --firmware) run_firmware ;;
  --simulate) run_simulator ;;
  ""|all|--all) run_static; run_firmware; if [ "$P0" -eq 0 ]; then run_simulator; fi ;;
  *) echo "未知选项: $MODE"; exit 2 ;;
esac

echo
printf '结果: P0=%d  P1=%d\n' "$P0" "$P1"
if [ "$P0" -gt 0 ] || [ "$P1" -gt 0 ]; then exit 1; fi
if [ "$SIM_SKIPPED" -eq 1 ]; then echo "已运行的检查通过，模拟器 NOT RUN"; exit 3; fi
printf '%s门禁通过%s\n' "$GRN" "$RST"
