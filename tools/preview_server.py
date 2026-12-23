"""Serve the counter preview and rebuild its shared C core on changes."""
import argparse
import hashlib
from http.server import SimpleHTTPRequestHandler, ThreadingHTTPServer
import json
import os
from pathlib import Path
import subprocess
import tempfile
import threading
import time

ROOT = Path(__file__).resolve().parents[1]
PREVIEW = ROOT / "preview"
SOURCES = [ROOT / "plays/counter/counter_core.h", ROOT / "plays/counter/counter_wasm.c"]


def source_hash():
    return hashlib.sha256(b"".join(path.read_bytes() for path in SOURCES)).hexdigest()


def atomic_write(path, data):
    with tempfile.NamedTemporaryFile(dir=path.parent, delete=False) as handle:
        handle.write(data)
        temporary = Path(handle.name)
    os.chmod(temporary, 0o644)
    os.replace(temporary, path)


def rebuild():
    source = source_hash()
    meta = PREVIEW / "version.json"
    current = json.loads(meta.read_text()) if meta.exists() else {}
    if current.get("source_sha256") == source and (PREVIEW / "counter.wasm").exists() and not current.get("error"):
        return
    sdk = os.environ.get("WASI_SDK_PATH") or str(Path.home() / ".local/share/aicookie/wasi-sdk-35")
    compiler = Path(sdk) / "bin" / ("clang.exe" if os.name == "nt" else "clang")
    if not compiler.exists():
        raise ValueError("修改 C 后需要可选 WASI SDK 35，请配置 WASI_SDK_PATH")
    with tempfile.TemporaryDirectory() as temp:
        wasm = Path(temp) / "counter.wasm"
        subprocess.run([str(compiler), "-O2", "-nostdlib", "-Wl,--no-entry", "-Wl,--export=reset",
                        "-Wl,--export=press", "-Wl,--export=get_count", "-Wl,--export=get_color",
                        str(SOURCES[1]), "-o", str(wasm)], capture_output=True, text=True, check=True)
        data = wasm.read_bytes()
    atomic_write(PREVIEW / "counter.wasm", data)
    atomic_write(meta, (json.dumps({"sha256": hashlib.sha256(data).hexdigest(), "source_sha256": source}) + "\n").encode())


def watch():
    last = None
    while True:
        try:
            current = source_hash()
            if current != last:
                last = current
                try:
                    rebuild()
                except (ValueError, OSError, subprocess.SubprocessError) as exc:
                    meta = PREVIEW / "version.json"
                    previous = json.loads(meta.read_text()) if meta.exists() else {}
                    previous["error"] = (exc.stderr if isinstance(exc, subprocess.CalledProcessError) else str(exc))[:500]
                    atomic_write(meta, (json.dumps(previous, ensure_ascii=False) + "\n").encode())
        except OSError as exc:
            print(exc, flush=True)
        time.sleep(0.2)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--port", type=int, default=8765)
    parser.add_argument("--build-only", action="store_true")
    args = parser.parse_args()
    if args.build_only:
        rebuild()
        return
    threading.Thread(target=watch, daemon=True).start()
    handler = lambda *a, **kw: SimpleHTTPRequestHandler(*a, directory=PREVIEW, **kw)
    server = ThreadingHTTPServer(("127.0.0.1", args.port), handler)
    print(f"浏览器预览 http://127.0.0.1:{args.port}/", flush=True)
    server.serve_forever()


if __name__ == "__main__":
    main()
