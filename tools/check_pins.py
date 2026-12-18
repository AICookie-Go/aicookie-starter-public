#!/usr/bin/env python3
"""
check_pins.py — 引脚表机械校验（ESP32-S3）

为什么需要它：esp-emu 是按**芯片**建模的，它不知道你用的是「八线 PSRAM 的
R8 模组」——GPIO33–37 在真模组上被 PSRAM 物理占用，模拟器照样让你把外设挂上去，
一路跑绿，真板一焊就 bootloop。所以这类**模组级约束**必须靠规则机械校验，
不能靠仿真。

校验项：
  1. 所有已分配引脚必须在合法范围（0–48）
  2. 不得占用 S3 不存在的引脚：22 / 23 / 24 / 25
  3. 不得占用外挂 Flash：26–32（SPI0/1）
  4. 不得占用八线 PSRAM：33–37（R8 模组）
  5. 不得占用原生 USB：19 / 20（上游 3.3）
  6. strapping：45 / 46 / 3 不得分配；0 只允许给侧键1
  7. 同一 GPIO 不得被两条信号重复占用
  8. 电池电压 / NTC 必须落在 ADC1 通道（GPIO1–10）
  9. 引脚表必须填全（不允许残留 BOARD_PIN_UNASSIGNED）

用法：python3 tools/check_pins.py [main/board_pins.h]
退出码：0 = 全部通过；1 = 有错误
"""
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
HEADER = Path(sys.argv[1]) if len(sys.argv) > 1 else ROOT / "main" / "board_pins.h"

# ---- S3 硬约束（来自 soc_caps.h / 模组数据手册，见 board_pins.h 注释）----
NO_SUCH_GPIO = {22, 23, 24, 25}          # 芯片没有
FLASH_PINS = set(range(26, 33))          # 26–32 外挂 Flash（SPI0/1）
PSRAM_OCTAL_PINS = {33, 34, 35, 36, 37}  # 八线 PSRAM（R8）
USB_PINS = {19, 20}                      # 原生 USB
STRAP_NEVER = {3, 45, 46}                # 不接按键、不接会改变上电电平的外设
STRAP_ONLY_SIDE1 = {0}                   # GPIO0 只给侧键1
ADC1_PINS = set(range(1, 11))            # ADC1_CH0..CH9 → GPIO1..10
VALID_MAX = 48

# ---- 必须是 GPIO 的信号（值不能是 -1）----
REQUIRED_GPIO = [
    "BOARD_LCD_SCLK", "BOARD_LCD_MOSI", "BOARD_LCD_CS",
    "BOARD_LCD_DC", "BOARD_LCD_RST", "BOARD_LCD_BL",
    "BOARD_I2S_MCLK", "BOARD_I2S_BCLK", "BOARD_I2S_WS",
    "BOARD_I2S_DOUT", "BOARD_I2S_DIN",
    "BOARD_I2C_SCL", "BOARD_I2C_SDA", "BOARD_PA_EN",
    "BOARD_KEY_SIDE1", "BOARD_KEY_SIDE2", "BOARD_KEY_POWER",
    "BOARD_KEY_UP", "BOARD_KEY_DOWN", "BOARD_KEY_LEFT",
    "BOARD_KEY_RIGHT", "BOARD_KEY_A", "BOARD_KEY_B",
    "BOARD_KEY_AUX1", "BOARD_KEY_AUX2",
    "BOARD_BAT_ADC", "BOARD_TF_CS", "BOARD_LED_USB",
]

# ---- 必须落在 ADC1 的信号 ----
ADC_SIGNALS = ["BOARD_BAT_ADC"]

errors: list[str] = []
warnings: list[str] = []


def parse_defines(text: str) -> dict[str, str]:
    """抓 `#define NAME value` 形式的引脚定义（值取到行尾注释前）。"""
    out: dict[str, str] = {}
    for line in text.splitlines():
        m = re.match(r"\s*#define\s+(\w+)\s+(.+?)\s*(?:/\*.*)?$", line)
        if not m:
            continue
        name, val = m.group(1), m.group(2).strip()
        out[name] = val
    return out


def main() -> int:
    if not HEADER.exists():
        print(f"[pins] 找不到 {HEADER}", file=sys.stderr)
        return 1
    text = HEADER.read_text(encoding="utf-8")
    defines = parse_defines(text)

    # 引脚表是否声称已就绪
    ready_raw = defines.get("BOARD_PINS_READY", "0")
    ready = ready_raw.strip() == "1"
    print(f"[pins] 校验 {HEADER.relative_to(ROOT)}  BOARD_PINS_READY={ready_raw}")

    unassigned = defines.get("BOARD_PIN_UNASSIGNED", "(-1)")

    def gpio_of(name: str):
        if name not in defines:
            errors.append(f"缺少定义 {name}")
            return None
        raw = defines[name].strip()
        if raw == unassigned or raw == "-1":
            return None
        try:
            return int(raw, 0)
        except ValueError:
            errors.append(f"{name} 的值无法解析为整数：{raw!r}")
            return None

    used: dict[int, list[str]] = {}

    # 1/9. 必须填全
    for name in REQUIRED_GPIO:
        v = gpio_of(name)
        if v is None:
            if ready:
                errors.append(f"{name} 仍是未分配（BOARD_PINS_READY=1 时不允许）")
            else:
                warnings.append(f"{name} 未分配（BOARD_PINS_READY=0，允许）")
            continue
        used.setdefault(v, []).append(name)

    # 逐条约束
    for gpio, names in sorted(used.items()):
        label = "、".join(names)
        if not (0 <= gpio <= VALID_MAX):
            errors.append(f"GPIO{gpio} 越界（合法 0–{VALID_MAX}）：{label}")
        if gpio in NO_SUCH_GPIO:
            errors.append(f"GPIO{gpio} 在 ESP32-S3 上不存在：{label}")
        if gpio in FLASH_PINS:
            errors.append(f"GPIO{gpio} 被外挂 Flash 占用（26–32）：{label}")
        if gpio in PSRAM_OCTAL_PINS:
            errors.append(f"GPIO{gpio} 被八线 PSRAM 占用（33–37，R8 模组）：{label}")
        if gpio in USB_PINS:
            errors.append(f"GPIO{gpio} 是原生 USB（19/20），不得接外设：{label}")
        if gpio in STRAP_NEVER:
            errors.append(f"GPIO{gpio} 是 strapping 且上游禁止分配（3/45/46）：{label}")
        if gpio in STRAP_ONLY_SIDE1 and names != ["BOARD_KEY_SIDE1"]:
            errors.append(f"GPIO{gpio} 只允许给侧键1（上游 3.3），实际：{label}")

    # 7. 重复占用
    for gpio, names in sorted(used.items()):
        if len(names) > 1:
            errors.append(f"GPIO{gpio} 被 {len(names)} 条信号重复占用：{'、'.join(names)}")

    # 8. ADC 信号必须落在 ADC1
    for name in ADC_SIGNALS:
        v = gpio_of(name)
        if v is None:
            continue
        if v not in ADC1_PINS:
            errors.append(f"{name}=GPIO{v} 不在 ADC1 通道（GPIO1–10）")

    # 侧键1 必须就是 GPIO0（上游 3.3）
    side1 = gpio_of("BOARD_KEY_SIDE1")
    if side1 is not None and side1 != 0:
        errors.append(f"侧键1 必须是 GPIO0（上游 3.3），实际 GPIO{side1}")

    # ---- 汇总 ----
    print(f"[pins] 已分配 GPIO {len(used)} 个："
          + " ".join(f"{g}" for g in sorted(used)))
    for w in warnings:
        print(f"[pins]   WARN  {w}")
    if errors:
        for e in errors:
            print(f"[pins]   FAIL  {e}")
        print(f"[pins] 结果：{len(errors)} 项不通过")
        return 1
    print("[pins] 结果：全部通过（无重复、无保留脚冲突、ADC 通道正确）")
    return 0


if __name__ == "__main__":
    sys.exit(main())
