#!/usr/bin/env python3
"""Build the shared counter against an authorized, external M1 SDK template."""
import argparse
import csv
import hashlib
import json
from pathlib import Path
import shutil
import subprocess
import sys

from aicookie import ROOT, CONFIG, idf_env
from verify_firmware import verify_app

# The explicit SDK profile matches its four equal user slots on the device.
EXPECTED = {
    "factory": ("app", "factory", 0x20000, 0x300000),
    "assets": ("data", "fat", 0x320000, 0x100000),
    **{f"game_{i}": ("app", f"ota_{i}", 0x420000 + 0x2F0000 * i, 0x2F0000) for i in range(4)}
}


def validate_partitions(path):
    entries = {}
    for row in csv.reader(line for line in path.read_text().splitlines() if line.strip() and not line.lstrip().startswith("#")):
        name, kind, subtype, offset, size, *_ = [cell.strip() for cell in row]
        entries[name] = (kind, subtype, int(offset, 0), int(size, 0))
    if any(entries.get(name) != value for name, value in EXPECTED.items()):
        raise ValueError("M1 SDK 分区布局不匹配四槽版本")


def sha_files(paths):
    digest = hashlib.sha256()
    for path in sorted(paths):
        digest.update(path.name.encode())
        digest.update(path.read_bytes())
    return digest.hexdigest()


def prepare(sdk, output):
    validate_partitions(sdk / "partitions.csv")
    template = sdk / "game0/main/game0_main.c"
    original = template.read_text()
    start = original.index("static void game0_run(void)")
    end = original.index("void app_main(void)", start)
    # Keep the SDK-provided startup and exit path; replace only the template gameplay.
    header = original[:original.index("#define EXIT_HOLD_MS")]
    lifecycle = original[end:]
    profile_call = "game_profile_init();"
    if lifecycle.count(profile_call) != 1:
        raise ValueError("SDK 生命周期模板与受测版本不匹配")
    lifecycle = lifecycle.replace(profile_call, "/* Stateless counter: no shared profile initialization. */")
    lifecycle = lifecycle.replace('ESP_LOGE(TAG, "帧缓冲分配失败，玩法降级为无显示");',
                                  'ESP_LOGE(TAG, "display init failed");\n        launcher_boot_exit_to_launcher();\n        return;')
    output.mkdir(parents=True)
    shutil.copytree(sdk / "game_sdk", output / "game_sdk", ignore=shutil.ignore_patterns("build*", "managed_components", "sdkconfig", ".git"))
    shutil.copytree(sdk / "game0", output / "game0", ignore=shutil.ignore_patterns("build*", "managed_components", "sdkconfig", ".git"))
    shutil.copy2(sdk / "partitions.csv", output / "partitions.csv")
    source = ROOT / "plays/counter"
    shutil.copy2(source / "counter_core.h", output / "game0/main/counter_core.h")
    (output / "game0/main/game0_main.c").write_text(header + (source / "m1_counter_adapter.inc").read_text() + "\n" + lifecycle)
    cmake = output / "game0/CMakeLists.txt"
    text = cmake.read_text()
    if text.count("project(game0)") != 1:
        raise ValueError("SDK project 模板不匹配")
    cmake.write_text(text.replace("project(game0)", "project(review_counter)") +
                     '\ntarget_link_options(${CMAKE_PROJECT_NAME}.elf PRIVATE "-Wl,--wrap=game_profile_commit")\n')
    return sha_files(list((sdk / "game_sdk").glob("*.c")) + list((sdk / "game_sdk").glob("*.h")) + [template, sdk / "partitions.csv"])


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--sdk", type=Path, required=True, help="授权的 game0/game_sdk/partitions.csv 目录")
    parser.add_argument("--output", type=Path, required=True, help="不存在的本地输出目录")
    args = parser.parse_args()
    try:
        sdk, output = args.sdk.resolve(), args.output.resolve()
        if output.exists():
            raise ValueError("请选择不存在的输出目录，保留已有成果")
        sdk_sha = prepare(sdk, output)
        python, idf, env = idf_env()
        subprocess.run([str(python), str(idf / "tools/idf.py"), "-B", "build", "-D", "IDF_TARGET=esp32s3", "build"],
                       cwd=output / "game0", env=env, check=True)
        app = output / "game0/build/review_counter.bin"
        data = app.read_bytes()
        digest = verify_app(data, CONFIG["m1_profile"]["app_limit_bytes"])
        report = {"status": "PASS", "kind": "m1-counter-candidate", "sdk_sha256": sdk_sha,
                  "source_sha256": sha_files(list((ROOT / "plays/counter").glob("*"))),
                  "esp_idf": CONFIG["esp_idf"], "profile": CONFIG["m1_profile"],
                  "bytes": len(data), "sha256": digest, "app": str(app),
                  "installation": "NOT RUN", "delivery": "Launcher private installation"}
        (output / "m1-report.json").write_text(json.dumps(report, ensure_ascii=False, indent=2) + "\n")
        print(json.dumps(report, ensure_ascii=False))
    except (ValueError, OSError, subprocess.SubprocessError) as exc:
        parser.exit(1, f"M1 构建失败：{exc}\n")


if __name__ == "__main__":
    main()
