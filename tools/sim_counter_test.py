#!/usr/bin/env python3
"""Run deterministic S3 counter tests with screenshots and state receipts."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import shutil
import socket
import subprocess
import sys
import tempfile
import time

ROOT = Path(__file__).resolve().parents[1]


def pin(*args):
    return subprocess.check_output([sys.executable, ROOT / "tools/pins_from_header.py", *args], text=True).strip()


def free_port():
    with socket.socket() as sock:
        sock.bind(("127.0.0.1", 0))
        return sock.getsockname()[1]


def wait_for(predicate, timeout=8):
    deadline = time.monotonic() + timeout
    while time.monotonic() < deadline:
        if predicate():
            return
        time.sleep(0.1)
    raise RuntimeError("等待模拟器状态超时")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--output", type=Path, default=ROOT / "build/sim-counter")
    args = parser.parse_args()
    args.output.mkdir(parents=True, exist_ok=True)
    evidence = Path(tempfile.mkdtemp(prefix="run.", dir=args.output))
    emulator = os.environ.get("ESP_EMU") or shutil.which("esp-emu") or str(Path.home() / ".local/bin/esp-emu")
    if not Path(emulator).is_file():
        parser.exit(3, "Simulator: NOT RUN\n")
    image, elf = ROOT / "build-sim/s3-sim-merged.bin", ROOT / "build-sim/aicookie_starter.elf"
    if not image.exists() or not elf.exists():
        parser.exit(1, "先运行 S3 模拟构建\n")
    port, control = free_port(), free_port()
    while port == control:
        control = free_port()
    log = evidence / "emu.log"
    page = evidence / "page.png"

    def connect(p):
        try:
            with socket.create_connection(("127.0.0.1", p), timeout=.2):
                return True
        except OSError:
            return False

    def lines():
        return re.findall(r"play: key=(\w+) count=(\d+) color=(\d+)", log.read_text(errors="replace"))

    def receipt(key, count, color, ms):
        prior = len(lines())
        previous = page.read_bytes()
        subprocess.run([sys.executable, ROOT / "tools/cosim-tcp.py", str(port), "press",
                        "--pin", pin("key", key), "--ms", str(ms)], check=True,
                       stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        wait_for(lambda: len(lines()) > prior)
        time.sleep(.6)
        received = lines()[prior:]
        if received != [(key, str(count), str(color))]:
            raise ValueError(f"按键回执不匹配: {received}")
        current = page.read_bytes()
        if key in ("A", "B", "AUX") and current == previous:
            raise ValueError(f"{key} 状态变化缺少显示证据")
        shutil.copy2(page, evidence / f"{prior + 1:02d}-{key}.png")
        return received[0]

    increment = int(re.search(r"#define COUNTER_INCREMENT (\d+)", (ROOT / "plays/counter/counter_core.h").read_text())[1])
    profile = pin("profile")
    results = []
    with log.open("wb") as emu_log, (evidence / "cosim.log").open("wb") as cosim_log:
        emu = subprocess.Popen([emulator, "--chip", "esp32s3", "--firmware", str(image), "--elf", str(elf),
                                "--psram-size", "8M", "--cosim-tcp", f"127.0.0.1:{port}",
                                "--control-tcp", f"127.0.0.1:{control}", "--timeout", "60s"],
                               stdout=emu_log, stderr=subprocess.STDOUT)
        display = None
        try:
            wait_for(lambda: connect(port) and connect(control))
            display = subprocess.Popen([sys.executable, ROOT / "tools/cosim-tcp.py", str(port), "lcd-view",
                                        "--cs", pin("cs"), "--dc", pin("dc"), "--out", str(page), "--every", "1"],
                                       stdout=cosim_log, stderr=subprocess.STDOUT)
            time.sleep(1.5)
            with socket.create_connection(("127.0.0.1", control)) as sock:
                sock.sendall(b"reset\n")
            wait_for(lambda: page.exists() and page.stat().st_size > 100 and "boot: play=" in log.read_text(errors="replace"))
            time.sleep(1)
            if lines():
                raise ValueError("无输入期间出现按键回执")
            if f"profile={profile}" not in log.read_text(errors="replace"):
                raise ValueError("实际固件 profile 与注入工具不一致")
            shutil.copy2(page, evidence / "00-baseline.png")
            results.append(receipt("A", increment, 0, 200))
            results.append(receipt("A", increment * 2, 0, 900))
            results.append(receipt("AUX", increment * 2, 1, 200))
            results.append(receipt("B", 0, 1, 200))
            report = {"status": "PASS", "profile": profile, "no_input": "PASS", "events": results,
                      "app_sha256": hashlib.sha256((ROOT / "build-sim/aicookie_starter.bin").read_bytes()).hexdigest()}
            (evidence / "report.json").write_text(json.dumps(report, indent=2))
            print(json.dumps(report), evidence)
        finally:
            for process in (display, emu):
                if process is not None:
                    process.terminate()
                    try:
                        process.wait(timeout=2)
                    except subprocess.TimeoutExpired:
                        process.kill()
                        process.wait()


if __name__ == "__main__":
    main()
