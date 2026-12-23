#!/usr/bin/env python3
"""
pins_from_header.py — 从 main/board_pins.h 解析引脚，供模拟器脚本使用。

为什么要它：`sim_ui_shot.sh` / `sim_key_demo.sh` 要用 cosim 的 `--cs/--dc` 和
`press --pin N` 指到和固件**同一组**引脚上。如果脚本里硬编码引脚，一旦
board_pins.h 改了，脚本就会「挂到一个不存在的 CS 上」，表现为出图空白或按键
没反应——查半天以为是驱动坏了。所以统一从这里解析。

用法：
    python3 tools/pins_from_header.py cs          # 屏 CS
    python3 tools/pins_from_header.py dc          # 屏 DC
    python3 tools/pins_from_header.py key A       # A 键 GPIO
    python3 tools/pins_from_header.py key UP      # 方向键
    python3 tools/pins_from_header.py all         # 全部，key=value 形式
"""
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
HEADER = ROOT / "main" / "board_pins.h"

# 逻辑键名 -> board_pins.h 里的宏名
KEY_MAP = {
    "A": "BOARD_KEY_A",
    "B": "BOARD_KEY_B",
    "UP": "BOARD_KEY_UP",
    "DOWN": "BOARD_KEY_DOWN",
    "LEFT": "BOARD_KEY_LEFT",
    "RIGHT": "BOARD_KEY_RIGHT",
    "SIDE1": "BOARD_KEY_SIDE1",
    "SIDE2": "BOARD_KEY_SIDE2",
    "POWER": "BOARD_KEY_POWER",
    "AUX": "BOARD_KEY_AUX1",
    "AUX2": "BOARD_KEY_AUX2",
}


def parse(text: str) -> dict[str, int]:
    out: dict[str, int] = {}
    for line in text.splitlines():
        m = re.match(r"\s*#define\s+(\w+)\s+(-?\d+)\s*(?:/\*.*)?$", line)
        if m:
            out[m.group(1)] = int(m.group(2))
    return out


def main() -> int:
    if not HEADER.exists():
        print(f"找不到 {HEADER}", file=sys.stderr)
        return 1
    d = parse(HEADER.read_text(encoding="utf-8"))
    config = ROOT / "sdkconfig.sim"
    if not config.is_file() or "CONFIG_AICOOKIE_SIM_PANEL=y" not in config.read_text():
        print("缺少已构建的仿真配置 sdkconfig.sim", file=sys.stderr)
        return 1
    profile = "starter-draft" if d.get("BOARD_PINS_READY") == 1 else "simulation-fallback"
    if profile == "simulation-fallback":
        sim = parse((ROOT / "main/board_pins_sim.h").read_text(encoding="utf-8"))
        for key, value in sim.items():
            d[key.replace("BOARD_SIM_", "BOARD_")] = value
        d["BOARD_KEY_AUX1"] = sim["BOARD_SIM_KEY_AUX"]
        d["BOARD_KEY_AUX2"] = -1

    def get(name: str) -> int:
        if name not in d:
            print(f"board_pins.h 里没有 {name}", file=sys.stderr)
            sys.exit(1)
        return d[name]

    args = sys.argv[1:]
    if not args:
        print(__doc__)
        return 2

    what = args[0]
    if what == "profile":
        print(profile)
    elif what == "cs":
        print(get("BOARD_LCD_CS"))
    elif what == "dc":
        print(get("BOARD_LCD_DC"))
    elif what == "key":
        if len(args) < 2:
            print("用法: pins_from_header.py key <A|B|UP|DOWN|LEFT|RIGHT|SIDE1|SIDE2|POWER|AUX|AUX2>",
                  file=sys.stderr)
            return 2
        name = KEY_MAP.get(args[1].upper())
        if not name:
            print(f"未知键名 {args[1]}", file=sys.stderr)
            return 2
        print(get(name))
    elif what == "all":
        for k, v in sorted(d.items()):
            if k.startswith("BOARD_") and v >= 0:
                print(f"{k}={v}")
    else:
        print(f"未知参数 {what}", file=sys.stderr)
        return 2
    return 0


if __name__ == "__main__":
    sys.exit(main())
