"""Offline M1 source preview. Only run reviewed, trusted native code."""
import argparse
import errno
import sys
import time
import os
import uuid
from collections import OrderedDict
import shutil
import subprocess
import tempfile
import webbrowser
from http.server import BaseHTTPRequestHandler, HTTPServer
from pathlib import Path

ROOT = Path(__file__).resolve().parent / "tools/m1_play"
HOST = ROOT / "host"
FILES = {"/": ("index.html", "text/html; charset=utf-8"),
         "/preview.js": ("preview.js", "text/javascript"),
         "/m1-front.png": ("m1-front.png", "image/png")}


class Preview(BaseHTTPRequestHandler):
    def setup(self):
        super().setup()
        self.connection.settimeout(3)

    def log_message(self, *args):
        pass

    def reply(self, data, mime="text/plain"):
        self.send_response(200)
        self.send_header("Content-Type", mime)
        self.send_header("Cache-Control", "no-store")
        self.send_header("Content-Length", str(len(data)))
        self.send_header("X-Frame-Options", "DENY")
        self.end_headers()
        self.wfile.write(data)

    def do_GET(self):
        if self.path == "/instance":
            return self.reply(self.server.instance.encode())
        if self.path not in FILES:
            return self.send_error(404)
        name, mime = FILES[self.path]
        self.reply((HOST / name).read_bytes(), mime)

    def do_POST(self):
        if (self.path not in ("/tick", "/painted") or self.headers.get("Origin") != self.server.origin
                or self.headers.get("X-Preview") != "1"):
            return self.send_error(403)
        if self.path == "/painted":
            if (self.headers.get("X-Instance") != self.server.instance or
                    self.headers.get("X-Page") not in self.server.games):
                return self.send_error(409)
            if not self.server.painted:
                self.server.painted = True
                print("FIRST_FRAME", int(time.time()*1000), flush=True)
            return self.reply(b"ok")
        try:
            size = int(self.headers["Content-Length"])
            if not 0 < size <= 40:
                raise ValueError
            ms, held, pressed, reset = map(int, self.rfile.read(size).split())
            if not (0 <= ms < 2**32 and 0 <= held <= 255 and
                    0 <= pressed <= 255 and reset in (0, 1)):
                raise ValueError
        except (TypeError, ValueError):
            return self.send_error(400)
        # Each page owns a separate C state and incremental framebuffer.
        if self.headers.get("X-Instance") != self.server.instance:
            return self.send_error(409)
        key = self.headers.get("X-Page", "")
        if not key.isascii() or not 1 <= len(key) <= 48:
            return self.send_error(400)
        games = self.server.games
        if reset:
            if key in games:
                stop(games.pop(key))
            if len(games) >= 4:
                stop(games.popitem(last=False)[1])
            games[key] = self.server.prefetched or start_play(self.server.exe)
            self.server.prefetched = None
        if key not in games:
            return self.send_error(410)
        games.move_to_end(key)
        proc = games[key]
        if proc.poll() is not None:
            return self.send_error(500)
        proc.stdin.write(f"{ms} {held} {pressed} {reset}\n".encode())
        proc.stdin.flush()
        output = bytearray()
        while len(output) < 4*1024*1024:
            line = proc.stdout.readline(1024)
            if line == b".\n":
                return self.reply(output)
            if not line:
                break
            output.extend(line)
        proc.kill()
        self.send_error(500)


def start_play(exe):
    return subprocess.Popen([str(exe)], cwd=exe.parent, stdin=subprocess.PIPE,
                            stdout=subprocess.PIPE)


def stop(proc):
    if proc.poll() is None:
        proc.kill()
    proc.wait()
    proc.stdin.close()
    proc.stdout.close()


def launch(args):
    """Detach only this preview, keep its diagnostics, and report actual paint."""
    started = time.monotonic()
    cmd = [sys.executable, "-u", str(Path(__file__).resolve()), str(args.source.resolve())]
    if args.port is not None:
        cmd.extend(["--port", str(args.port)])
    if args.no_open:
        cmd.append("--no-open")
    options = ({"creationflags": subprocess.CREATE_NEW_PROCESS_GROUP | subprocess.DETACHED_PROCESS}
               if os.name == "nt" else {"start_new_session": True})
    with tempfile.NamedTemporaryFile(prefix="cookie-", suffix=".log", delete=False) as log:
        proc = subprocess.Popen(cmd, stdout=log, stderr=subprocess.STDOUT,
                                stdin=subprocess.DEVNULL, **options)
    print(f"PID {proc.pid} LOG {log.name}", flush=True)
    while True:
        content = Path(log.name).read_text(errors="replace")
        if proc.poll() is not None:
            raise SystemExit(Path(log.name).read_text(errors="replace") or "预览意外退出")
        if any(line.startswith("FIRST_FRAME ") for line in content.splitlines()):
            print(content.strip(), flush=True)
            print(f"Launch to paint: {time.monotonic()-started:.2f}s")
            return
        if time.monotonic() - started > 45:
            raise SystemExit(content + "未收到首帧确认，先检查浏览器和日志。服务仍运行，不要重复启动。")
        time.sleep(0.1)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("source", type=Path)
    parser.add_argument("--port", type=int)
    parser.add_argument("--launch", action="store_true", help="后台启动并等待浏览器首帧")
    parser.add_argument("--no-open", action="store_true")
    args = parser.parse_args()
    cc = shutil.which(os.getenv("CC", "cc")) or shutil.which("clang") or shutil.which("gcc")
    if not cc or not args.source.is_file() or args.source.suffix != ".c":
        parser.error("需要本机 C 编译器和可信的 .c 文件，见 WORKBUDDY.md")
    if args.launch:
        return launch(args)
    with tempfile.TemporaryDirectory() as tmp:
        exe = Path(tmp) / ("play.exe" if os.name == "nt" else "play")
        subprocess.run([cc, "-std=c11", "-O2", "-I", str(ROOT / "open"),
                        str(HOST / "driver.c"), str(args.source.resolve()),
                        "-o", str(exe), "-lm"], check=True, cwd=tmp)
        try:
            port = 56997 if args.port is None else args.port
            server = HTTPServer(("127.0.0.1", port), Preview)
        except OSError as exc:
            if args.port is not None or args.no_open or exc.errno != errno.EADDRINUSE:
                parser.error(f"预览端口不可用，检查原进程或指定 --port 0 ({exc})")
            server = HTTPServer(("127.0.0.1", 0), Preview)
        with server:
            server.painted = False
            server.instance = uuid.uuid4().hex
            server.games = OrderedDict()
            server.exe = exe
            # Start the trusted binary while the browser is loading its assets.
            # The driver waits for input before invoking play_init.
            server.prefetched = start_play(exe)
            server.origin = f"http://127.0.0.1:{server.server_port}"
            try:
                print(server.origin + "/", flush=True)
                if not args.no_open:
                    if not webbrowser.open(server.origin + "/"):
                        print("浏览器启动失败，请检查默认浏览器", flush=True)
                server.serve_forever()
            except KeyboardInterrupt:
                pass
            finally:
                if server.prefetched is not None:
                    stop(server.prefetched)
                for game in server.games.values():
                    stop(game)


if __name__ == "__main__":
    main()
