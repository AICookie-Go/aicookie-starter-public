import hashlib
import importlib.util
import json
from pathlib import Path
import shutil
import struct
import subprocess
import sys
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools"))
from verify_firmware import verify_app


def image():
    header = bytearray(24)
    header[0], header[1], header[23] = 0xE9, 1, 1
    struct.pack_into("<H", header, 12, 9)
    payload = bytearray(200)
    struct.pack_into("<I", payload, 0, 0xABCD5432)
    data = header + struct.pack("<II", 0x3C000020, len(payload)) + payload
    checksum = 0xEF
    for byte in payload:
        checksum ^= byte
    data += bytes(15 - len(data) % 16) + bytes([checksum])
    return bytes(data) + hashlib.sha256(data).digest()


class FirmwareTests(unittest.TestCase):
    def test_valid_and_invalid(self):
        valid = image()
        self.assertEqual(verify_app(valid), hashlib.sha256(valid).hexdigest())
        wrong_chip = bytearray(valid)
        wrong_chip[12] = 0
        for bad in (b"", b"\xe9", bytes(2621440), valid[:-1], bytes(wrong_chip), valid[:-1] + b"T"):
            with self.subTest(length=len(bad)):
                with self.assertRaises(ValueError):
                    verify_app(bad)


class PlayTests(unittest.TestCase):
    def test_create_select_preserve_and_indent(self):
        with tempfile.TemporaryDirectory(prefix="aicookie test ") as temp:
            target = Path(temp)
            for name in ("tools", "main", "templates"):
                (target / name).mkdir()
            shutil.copy(ROOT / "tools/new_play.py", target / "tools/new_play.py")
            shutil.copytree(ROOT / "templates/minimal-play", target / "templates/minimal-play")
            (target / "main/landscape_ui.c").write_text("")
            cmake = target / "main/CMakeLists.txt"
            cmake.write_text('  set(AICOOKIE_PLAY_SRC "landscape_ui.c")\n')
            cmd = [sys.executable, target / "tools/new_play.py"]
            subprocess.run(cmd + ["first-game"], check=True, capture_output=True)
            first = target / "main/plays/first-game.c"
            first.write_text("original author content")
            self.assertNotEqual(subprocess.run(cmd + ["first-game"], capture_output=True).returncode, 0)
            self.assertEqual(first.read_text(), "original author content")
            subprocess.run(cmd + ["second-game"], check=True, capture_output=True)
            subprocess.run(cmd + ["--select", "first-game"], check=True, capture_output=True)
            self.assertIn('"plays/first-game.c"', cmake.read_text())
            subprocess.run(cmd + ["--reset"], check=True, capture_output=True)
            self.assertIn('"landscape_ui.c"', cmake.read_text())


if __name__ == "__main__":
    unittest.main()
