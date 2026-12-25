import signal
import subprocess
import sys
import unittest
from pathlib import Path
from urllib.error import HTTPError
from urllib.request import Request, urlopen

ROOT = Path(__file__).resolve().parents[2]


class HostTest(unittest.TestCase):
    def test_preview(self):
        for name in ("ink", "glow"):
            cmd = [sys.executable, "workbuddy.py", f"examples/original/{name}.c", "--no-open"]
            with subprocess.Popen(cmd + ["--port", "0"], stdout=subprocess.PIPE, cwd=ROOT) as proc:
                try:
                    url = proc.stdout.readline().decode().strip()
                    self.assertTrue(url.startswith("http://127.0.0.1:"))
                    busy = subprocess.run(cmd + ["--port", url.split(":")[-1].strip("/")],
                                          cwd=ROOT, capture_output=True, timeout=10)
                    self.assertNotEqual(busy.returncode, 0)
                    for asset in ("", "preview.js", "m1-front.png"):
                        with urlopen(url + asset, timeout=3) as response:
                            self.assertGreater(len(response.read()), 500)
                    with self.assertRaises(HTTPError) as denied:
                        urlopen(Request(url+"tick", b"0 0 0 1"), timeout=3)
                    self.assertEqual(denied.exception.code, 403)

                    with urlopen(url+"instance", timeout=3) as r:
                        instance = r.read().decode()

                    def tick(key=0, reset=0, page="first", version=instance):
                        req = Request(url+"tick", f"10 {key} {key} {reset}".encode(),
                                      {"Origin": url.rstrip("/"), "X-Preview": "1",
                                       "X-Page": page, "X-Instance": version})
                        with urlopen(req, timeout=3) as response:
                            return response.read()
                    with self.assertRaises(HTTPError) as stale:
                        tick(reset=1, version="previous")
                    self.assertEqual(stale.exception.code, 409)
                    first = tick(reset=1)
                    self.assertIn(name.upper().encode(), first)
                    self.assertIn(b"p ", tick(1))
                    if name == "glow":
                        tick(reset=1, page="other")
                        for key in [4,16,1,8,8,32,32]:
                            tick(key)
                        self.assertIn(b"YOU WIN!", tick(1))
                    self.assertIn(name.upper().encode(), tick(2))
                finally:
                    proc.send_signal(signal.SIGINT)
                    proc.wait(timeout=4)

    def test_falling_star_high_refresh(self):
        import tempfile
        import shutil
        with tempfile.TemporaryDirectory() as folder:
            exe = Path(folder) / "play"
            base = ROOT / "tools/m1_play"
            subprocess.run([shutil.which("cc") or "gcc", "-std=c11", "-I", str(base/"open"),
                            str(base/"host/driver.c"), str(ROOT/"examples/original/falling_star.c"),
                            "-o", str(exe)], check=True)
            frames = ["0 0 0 1"] + [f"{t} 0 0 0" for t in range(8, 15000, 8)]
            frames.append("15000 1 1 0")
            data = subprocess.check_output([str(exe)], input=("\n".join(frames)+"\n").encode(), timeout=15)
            self.assertIn(b"3/3", data)
            self.assertIn(b"GAME OVER", data)
            self.assertIn(b"0/3", data.split(b"GAME OVER")[-1])

    def test_launch_waits_for_matching_paint(self):
        import os
        import time
        cmd = [sys.executable, "workbuddy.py", "examples/original/ink.c",
               "--port", "0", "--no-open", "--launch"]
        with subprocess.Popen(cmd, stdout=subprocess.PIPE, cwd=ROOT, text=True) as launcher:
            header = launcher.stdout.readline().strip().split(" ", 3)
            self.assertEqual(header[0], "PID")
            pid, log = int(header[1]), Path(header[3])
            try:
                for _ in range(100):
                    url = log.read_text().strip()
                    if url.startswith("http://"):
                        break
                    time.sleep(.1)
                with urlopen(url+"instance", timeout=3) as response:
                    version = response.read().decode()
                headers = {"Origin": url.rstrip("/"), "X-Preview": "1",
                           "X-Page": "fixture", "X-Instance": version}
                with self.assertRaises(HTTPError):
                    urlopen(Request(url+"painted", b"", headers), timeout=3)
                with urlopen(Request(url+"tick", b"0 0 0 1", headers), timeout=3) as frame:
                    self.assertIn(b"INK", frame.read())
                self.assertIsNone(launcher.poll())
                with urlopen(Request(url+"painted", b"", headers), timeout=3) as paint:
                    self.assertEqual(paint.read(), b"ok")
                result = launcher.communicate(timeout=3)[0]
                self.assertIn("FIRST_FRAME ", result)
                self.assertEqual(launcher.returncode, 0)
            finally:
                os.kill(pid, signal.SIGINT)
                log.unlink(missing_ok=True)
