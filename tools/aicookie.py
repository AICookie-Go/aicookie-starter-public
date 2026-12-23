#!/usr/bin/env python3
"""Cross-platform entry point for the public practice project."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import shutil
import subprocess
import sys
import time

ROOT = Path(__file__).resolve().parents[1]
CONFIG = json.loads((ROOT / "project.json").read_text())
VERSION = CONFIG["esp_idf"]


def clean_env():
    env = os.environ.copy()
    for key in ("PYTHONPATH", "PYTHONHOME", "SDKCONFIG_DEFAULTS"):
        env.pop(key, None)
    return env


def idf_env():
    env = clean_env()
    home = Path.home()
    idf = Path(env.get("IDF_PATH") or env.get("AICOOKIE_IDF_PATH") or home / "esp" / f"esp-idf-v{VERSION}")
    if not (idf / "tools/idf.py").is_file():
        raise ValueError(f"未找到 ESP-IDF {VERSION}。见环境准备指南。")
    tools = Path(env.get("IDF_TOOLS_PATH") or (home / f".espressif-v{VERSION}" if (home / f".espressif-v{VERSION}").exists() else home / ".espressif"))
    env.update(IDF_PATH=str(idf), IDF_TOOLS_PATH=str(tools))
    venv = env.get("IDF_PYTHON_ENV_PATH") or env.get("AICOOKIE_PY_ENV")
    if not venv:
        candidates = sorted((tools / "python_env").glob("idf6.0_py*_env"))
        if len(candidates) != 1:
            raise ValueError("请选择已安装的 IDF Python 环境并激活。")
        venv = str(candidates[0])
    python = Path(venv) / ("Scripts/python.exe" if os.name == "nt" else "bin/python")
    if not python.is_file():
        raise ValueError("IDF Python 环境不存在，请激活已有安装。")
    env["IDF_PYTHON_ENV_PATH"] = str(venv)
    result = subprocess.run([str(python), str(idf / "tools/idf_tools.py"), "export", "--format", "key-value"],
                            env=env, capture_output=True, text=True, check=True)
    for line in result.stdout.splitlines():
        key, sep, value = line.partition("=")
        if sep:
            env[key] = value.replace("${PATH}", env.get("PATH", "")).replace("$PATH", env.get("PATH", "")).replace("%PATH%", env.get("PATH", ""))
    version = subprocess.check_output([str(python), str(idf / "tools/idf.py"), "--version"], env=env, text=True, stderr=subprocess.STDOUT)
    if not re.search(r"ESP-IDF v" + re.escape(VERSION) + r"(?:-dirty)?(?:\s|$)", version):
        raise ValueError(f"需要 {VERSION}，当前 {version.strip()}")
    if not shutil.which("xtensa-esp32s3-elf-gcc", path=env.get("PATH")):
        raise ValueError("缺少 ESP32-S3 交叉编译器")
    return python, idf, env


def doctor():
    try:
        _, _, env = idf_env()
        status = "PASS"
        detail = env["IDF_PATH"]
    except (ValueError, OSError, subprocess.SubprocessError) as exc:
        status, detail = "NOT RUN", str(exc)
    emulator = os.environ.get("ESP_EMU") or shutil.which("esp-emu") or str(Path.home() / ".local/bin/esp-emu")
    return {"python": sys.version.split()[0], "browser_preview": "AVAILABLE" if all((ROOT / "preview" / name).is_file() for name in ("index.html", "counter.wasm", "version.json")) else "NOT RUN",
            "host_c_compiler": bool(shutil.which("cc") or shutil.which("clang") or shutil.which("gcc")),
            "practice_build": status, "idf": detail, "expected_idf": VERSION,
            "s3_simulator": "AVAILABLE" if Path(emulator).is_file() else "NOT RUN",
            "m1_install": "NOT RUN", "project_kind": CONFIG["kind"]}


def run(args, env=None):
    subprocess.run(list(map(str, args)), cwd=ROOT, env=env, check=True)


def build(sim=False):
    python, idf, env = idf_env()
    build_dir = ROOT / ("build-sim" if sim else "build")
    sdkconfig = ROOT / ("sdkconfig.sim" if sim else "sdkconfig.s3")
    defaults = [ROOT / "sdkconfig.defaults"]
    if sim:
        extra = ROOT / "sdkconfig.sim.defaults"
        extra.write_text("CONFIG_AICOOKIE_SIM_PANEL=y\nCONFIG_AICOOKIE_BLE_PROV=n\n")
        defaults.append(extra)
    env["SDKCONFIG_DEFAULTS"] = ";".join(map(str, defaults))
    env["IDF_TARGET"] = CONFIG["target"]
    configuration = hashlib.sha256(b"".join(p.read_bytes() for p in defaults) + str(idf).encode() + VERSION.encode()).hexdigest()
    marker = build_dir / "aicookie-config"
    if build_dir.exists() and (not marker.exists() or marker.read_text() != configuration):
        raise ValueError(f"{build_dir.name} 的 SDK/默认配置不同或缺少记录。请将旧目录与 {sdkconfig.name} 改名保存后重试。")
    base = [python, idf / "tools/idf.py", "-B", build_dir, "-D", f"SDKCONFIG={sdkconfig}", "-D", "IDF_TARGET=esp32s3"]
    # IDF will configure a new directory automatically. Reuse it on subsequent edits.
    build_dir.mkdir(exist_ok=True)
    marker.write_text(configuration)
    start = time.monotonic()
    run(base + ["build"], env)
    elf = (build_dir / "aicookie_starter.elf").read_bytes()[:52]
    if elf[:7] != b"\x7fELF\x01\x01\x01" or int.from_bytes(elf[18:20], "little") != 94:
        raise ValueError("ELF 架构不是 Xtensa")
    run(base + ["merge-bin", "-o", build_dir / ("s3-sim-merged.bin" if sim else "s3-merged.bin")], env)
    run([sys.executable, ROOT / "tools/verify_firmware.py", build_dir])
    print(f"练习构建完成，耗时 {time.monotonic() - start:.2f}s。正式 M1 安装：NOT RUN。")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    commands = parser.add_subparsers(dest="command", required=True)
    for name in ("doctor", "build", "simulate", "test", "preview", "verify"):
        cmd = commands.add_parser(name)
        if name == "build":
            cmd.add_argument("--sim", action="store_true")
        if name == "verify":
            cmd.add_argument("directory", nargs="?", default="build")
        if name == "preview":
            cmd.add_argument("--port", type=int, default=8765)
    init = commands.add_parser("init")
    init.add_argument("name")
    select = commands.add_parser("select")
    select.add_argument("name")
    args = parser.parse_args()
    try:
        if args.command == "doctor":
            print(json.dumps(doctor(), ensure_ascii=False, indent=2))
        elif args.command == "build":
            build(args.sim)
        elif args.command == "verify":
            run([sys.executable, ROOT / "tools/verify_firmware.py", args.directory])
        elif args.command in ("init", "select"):
            run([sys.executable, ROOT / "tools/new_play.py", *([] if args.command == "init" else ["--select"]), args.name])
        elif args.command == "preview":
            run([sys.executable, ROOT / "tools/preview_server.py", "--port", args.port])
        elif args.command == "test":
            run([sys.executable, "-m", "unittest", "discover", "-s", "tests", "-p", "test_*.py"])
        elif args.command == "simulate":
            build(True)
            from new_play import entry
            source = entry()[1][2]
            if source == "plays/review-counter.c":
                run([sys.executable, ROOT / "tools/sim_counter_test.py"])
            else:
                script = "sim_key_demo.sh" if source == "landscape_ui.c" else "sim_press_demo.sh"
                run(["bash", ROOT / "tools" / script])
    except (OSError, ValueError, subprocess.SubprocessError) as exc:
        print(f"FAIL: {exc}", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
