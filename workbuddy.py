"""Offline M1 source preview. Only run reviewed, trusted native code."""
import argparse
import errno
import hashlib
import json
import http.client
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
        if self.path == "/ready":
            return self.reply(f"{self.server.instance} {self.server.painted}".encode())
        if self.path == "/instance":
            return self.reply(self.server.instance.encode())
        if self.path not in FILES:
            return self.send_error(404)
        self.reply(*self.server.assets[self.path])

    def do_POST(self):
        if (self.path not in ("/tick", "/painted") or self.headers.get("Origin") != self.server.origin
                or self.headers.get("X-Preview") != "1"):
            return self.send_error(403)
        if self.path == "/painted":
            if (self.headers.get("X-Instance") != self.server.instance or
                    self.headers.get("X-Page") not in self.server.games):
                return self.send_error(409)
            if not self.server.painted:
                self.server.painted = int(time.time()*1000)
                print("FIRST_FRAME", self.server.painted, flush=True)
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


def save_source(path, data):
    """Store a complete source atomically. Never replace a different work."""
    if not data.strip() or len(data) > 1024*1024 or b"\0" in data:
        raise ValueError("源码为空、过大或含 NUL")
    data.decode("utf-8")
    path.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.NamedTemporaryFile(dir=path.parent, delete=False) as temp:
        temp.write(data)
    try:
        try:
            os.link(temp.name, path)
        except FileExistsError:
            if path.is_symlink() or path.read_bytes() != data:
                raise ValueError("已有不同源码，已保留，请检查后另存或修改")
    finally:
        Path(temp.name).unlink()


def compile_play(cmd, folder):
    for attempt in range(2):
        try:
            subprocess.run(cmd, check=True, cwd=folder, timeout=15)
            return
        except subprocess.TimeoutExpired:
            if attempt:
                raise SystemExit("编译两次超时，原始源码已保留")
            print("编译超时，自动重试一次", flush=True)


def fingerprint(source):
    digest = hashlib.sha256(str(source.resolve()).encode())
    for path in (source, Path(__file__), ROOT / "open/play.h", HOST / "driver.c",
                 HOST / "preview.js", HOST / "index.html", HOST / "m1-front.png"):
        digest.update(hashlib.sha256(path.read_bytes()).digest())
    return digest.hexdigest()


def resume(checkpoint, signature, port):
    try:
        state = json.loads(checkpoint.read_text())
        if state["signature"] != signature or (port and state["port"] != port):
            return False
        number = int(state["port"])
        if not 1 <= number <= 65535:
            return False
        conn = http.client.HTTPConnection("127.0.0.1", number, timeout=1)
        try:
            conn.request("GET", "/ready")
            response = conn.getresponse()
            if response.status != 200:
                return False
            instance, stamp = response.read(100).decode().split()
        finally:
            conn.close()
        if instance != state["instance"]:
            return False
        print(f"http://127.0.0.1:{number}/", flush=True)
        if stamp.isdigit():
            print("RESUMED FIRST_FRAME", stamp, flush=True)
        else:
            print("预览已在运行，尚未确认首帧，不重复打开", flush=True)
        return True
    except (OSError, http.client.HTTPException, KeyError, TypeError, ValueError):
        return False


def launch(args):
    """Detach only this preview, keep its diagnostics, and report actual paint."""
    started = time.monotonic()
    checkpoint = args.source.with_suffix(".preview.json")
    signature = fingerprint(args.source)
    if resume(checkpoint, signature, args.port):
        return
    cmd = [sys.executable, "-u", str(Path(__file__).resolve()), str(args.source.resolve())]
    cmd.extend(["--record", signature])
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


def start_client():
    """Opt-in first-token deadlines for a cold launch of WorkBuddy on macOS."""
    app = Path("/Applications/WorkBuddy.app/Contents/MacOS/Electron")
    if sys.platform != "darwin" or not app.is_file():
        raise SystemExit("此启动方式仅适用于 macOS 标准路径下的 WorkBuddy")
    if subprocess.run(["pgrep", "-f", "^" + str(app) + "( |$)"],
                      stdout=subprocess.DEVNULL).returncode != 1:
        raise SystemExit("已有 WorkBuddy 实例或无法确认状态，未修改进程。")
    env = dict(os.environ, CODEBUDDY_FIRST_TOKEN_TIMEOUT_MS="30000",
               CODEBUDDY_RECOVERY_FIRST_TOKEN_TIMEOUT_MS="20000",
               CODEBUDDY_MAX_RETRIES="1")
    subprocess.Popen([str(app)], env=env, start_new_session=True,
                     stdin=subprocess.DEVNULL, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    print("已请求启动 WorkBuddy，超时设置仅适用于继承这些变量的进程")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("source", type=Path, nargs="?")
    parser.add_argument("--start-client", action="store_true", help="实验性 macOS 冷启动超时配置")
    parser.add_argument("--port", type=int)
    parser.add_argument("--launch", action="store_true", help="后台启动并等待浏览器首帧")
    parser.add_argument("--no-open", action="store_true")
    parser.add_argument("--save", action="store_true", help="从标准输入保存 UTF-8 源码，保留已有作品")
    parser.add_argument("--record", help=argparse.SUPPRESS)
    args = parser.parse_args()
    if args.start_client:
        if len(sys.argv) != 2:
            parser.error("--start-client 仅用于独立启动客户端")
        return start_client()
    if args.source is None:
        parser.error("需要指定玩法源码")
    if args.save:
        if args.source.suffix != ".c":
            parser.error("源码需要 .c 后缀")
        try:
            save_source(args.source, sys.stdin.buffer.read(1024*1024+1))
        except ValueError as exc:
            parser.error(str(exc))
    cc = shutil.which(os.getenv("CC", "cc")) or shutil.which("clang") or shutil.which("gcc")
    if not cc or not args.source.is_file() or args.source.suffix != ".c":
        parser.error("需要本机 C 编译器和可信的 .c 文件，见 WORKBUDDY.md")
    if args.launch:
        return launch(args)
    with tempfile.TemporaryDirectory() as tmp:
        exe = Path(tmp) / ("play.exe" if os.name == "nt" else "play")
        compile_play([cc, "-std=c11", "-O1", "-I", str(ROOT / "open"),
                        str(HOST / "driver.c"), str(args.source.resolve()),
                        "-o", str(exe), "-lm"], tmp)
        try:
            port = 56997 if args.port is None else args.port
            server = HTTPServer(("127.0.0.1", port), Preview)
        except OSError as exc:
            if args.port is not None or args.no_open or exc.errno != errno.EADDRINUSE:
                parser.error(f"预览端口不可用，检查原进程或指定 --port 0 ({exc})")
            server = HTTPServer(("127.0.0.1", 0), Preview)
        with server:
            # WorkBuddy may retire the task's file access after the first paint.
            # Serve the exact assets paired with this build for its full lifetime.
            server.assets = {url: ((HOST / name).read_bytes(), mime)
                             for url, (name, mime) in FILES.items()}
            server.painted = False
            server.instance = uuid.uuid4().hex
            server.games = OrderedDict()
            server.exe = exe
            # Start the trusted binary while the browser is loading its assets.
            # The driver waits for input before invoking play_init.
            server.prefetched = start_play(exe)
            server.origin = f"http://127.0.0.1:{server.server_port}"
            try:
                if args.record:
                    record = dict(signature=args.record, instance=server.instance,
                                  port=server.server_port, pid=os.getpid())
                    target = args.source.with_suffix(".preview.json")
                    with tempfile.NamedTemporaryFile("w", dir=target.parent, delete=False) as temp:
                        json.dump(record, temp)
                    os.replace(temp.name, target)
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
