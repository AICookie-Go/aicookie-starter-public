"""Create or select a practice source without overwriting author files."""
import argparse
import os
from pathlib import Path
import re
import tempfile

ROOT = Path(__file__).resolve().parents[1]
CMAKE = ROOT / "main/CMakeLists.txt"
PLAYS = ROOT / "main/plays"
PATTERN = re.compile(r'^([ \t]*)set\(AICOOKIE_PLAY_SRC\s+"([^"]+)"\s*\)[ \t]*$', re.M)


def entry():
    text = CMAKE.read_text()
    matches = list(PATTERN.finditer(text))
    if len(matches) != 1:
        raise ValueError("CMake 入口需要且只能有一条 AICOOKIE_PLAY_SRC")
    return text, matches[0]


def select(source):
    text, match = entry()
    if not (ROOT / "main" / source).is_file():
        raise ValueError(f"入口不存在: {source}")
    updated = text[:match.start()] + match[1] + f'set(AICOOKIE_PLAY_SRC "{source}")' + text[match.end():]
    with tempfile.NamedTemporaryFile(mode="w", dir=CMAKE.parent, delete=False) as temp:
        temp.write(updated)
        alternate = Path(temp.name)
    try:
        if list(PATTERN.finditer(alternate.read_text()))[0][2] != source:
            raise ValueError("入口验证失败")
        os.chmod(alternate, CMAKE.stat().st_mode & 0o777)
        os.replace(alternate, CMAKE)
    finally:
        alternate.unlink(missing_ok=True)
    print(f"当前练习入口 {source}")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("name", nargs="?")
    group = parser.add_mutually_exclusive_group()
    group.add_argument("--select", metavar="NAME")
    group.add_argument("--reset", action="store_true")
    group.add_argument("--list", action="store_true")
    args = parser.parse_args()
    try:
        if args.list:
            print("当前入口", entry()[1][2])
            for path in sorted(PLAYS.glob("*.c")):
                print(path.stem)
            return
        if args.reset:
            select("landscape_ui.c")
            return
        name = args.select or args.name
        if not name or not re.fullmatch(r"[a-z][a-z0-9-]{1,23}", name):
            parser.error("玩法名须为 2–24 位小写字母、数字或连字符，以字母开头")
        entry()
        destination = PLAYS / f"{name}.c"
        if not args.select:
            PLAYS.mkdir(exist_ok=True)
            source = (ROOT / "templates/minimal-play/play_main.c").read_text().replace('#define PLAY_NAME "minimal"', f'#define PLAY_NAME "{name}"')
            with destination.open("x", encoding="utf-8") as stream:
                stream.write(source)
        select(f"plays/{name}.c")
        print("下一步：修改玩法并运行 python3 tools/aicookie.py build；预览用 preview 或 simulate。练习产物禁止安装到正式 M1。")
    except (OSError, ValueError) as exc:
        parser.exit(1, f"操作失败：{exc}\n")


if __name__ == "__main__":
    main()
