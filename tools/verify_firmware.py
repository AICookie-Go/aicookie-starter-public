#!/usr/bin/env python3
"""Verify ESP32-S3 practice application structure and report its purpose."""
import hashlib
import json
from pathlib import Path
import struct
import sys

ROOT = Path(__file__).resolve().parents[1]
CONFIG = json.loads((ROOT / "project.json").read_text())
MAX_SIZE = CONFIG["practice_factory_bytes"]


def verify_app(data, max_size=MAX_SIZE):
    if not 0xD0 <= len(data) <= max_size or data[0] != 0xE9:
        raise ValueError("无效的 ESP 应用镜像头或长度")
    if struct.unpack_from("<H", data, 12)[0] != 9 or struct.unpack_from("<I", data, 32)[0] != 0xABCD5432:
        raise ValueError("需要 ESP32-S3 app-only 镜像")
    if not 1 <= data[1] <= 16 or data[23] not in (0, 1):
        raise ValueError("镜像分段数或摘要标志无效")
    cursor, checksum = 24, 0xEF
    for _ in range(data[1]):
        if cursor + 8 > len(data):
            raise ValueError("分段头截断")
        _, length = struct.unpack_from("<II", data, cursor)
        cursor += 8
        if not length or length > len(data) - cursor:
            raise ValueError("分段长度无效")
        for byte in data[cursor:cursor + length]:
            checksum ^= byte
        cursor += length
    end = (cursor + 16) & ~15
    expected = end + (32 if data[23] else 0)
    if expected != len(data) or data[end - 1] != checksum:
        raise ValueError("镜像长度或校验和无效")
    if data[23] and hashlib.sha256(data[:end]).digest() != data[end:]:
        raise ValueError("镜像 SHA-256 无效")
    return hashlib.sha256(data).hexdigest()


def main():
    if len(sys.argv) != 2:
        print("用法: verify_firmware.py <build_dir>", file=sys.stderr)
        return 2
    build = Path(sys.argv[1])
    try:
        metadata = build / "project_description.json"
        name = json.loads(metadata.read_text())["project_name"] if metadata.exists() else "aicookie_starter"
        if not isinstance(name, str) or Path(name).name != name or name in ("", ".", ".."):
            raise ValueError("无效项目名称")
        app = build / (name + ".bin")
        if app.stat().st_size > MAX_SIZE:
            raise ValueError("超过练习 factory 分区")
        data = app.read_bytes()
        digest = verify_app(data)
        report = {"status": "PASS", "kind": CONFIG["kind"], "m1_installable": False,
                  "target": CONFIG["target"], "file": app.name, "bytes": len(data), "sha256": digest,
                  "reference_m1_size_ok": len(data) <= CONFIG["m1_reference_app_limit_bytes"]}
        (build / "practice-report.json").write_text(json.dumps(report, ensure_ascii=False, indent=2) + "\n")
        print(json.dumps(report, ensure_ascii=False))
        return 0
    except (OSError, ValueError, KeyError, TypeError) as exc:
        print(f"FAIL: {exc}", file=sys.stderr)
        return 1


if __name__ == "__main__":
    sys.exit(main())
