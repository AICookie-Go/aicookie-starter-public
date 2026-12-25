"""Build a reproducible, allowlisted WorkBuddy download."""
import hashlib
import zipfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
FILES = (
    "distribution/AGENTS.md", "WORKBUDDY.md", "LICENSE", "workbuddy.py",
    "skills/m1-create/SKILL.md", "tools/m1_play/open/play.h",
    "tools/m1_play/host/driver.c", "tools/m1_play/host/index.html",
    "tools/m1_play/host/preview.js", "tools/m1_play/host/m1-front.png",
    "examples/original/glow.c", "examples/original/ink.c",
    "examples/original/falling_star.c",
)


def build(folder):
    folder.mkdir(exist_ok=True, parents=True)
    target = folder / "AICookie-WorkBuddy.zip"
    with zipfile.ZipFile(target, "w") as archive:
        for name in FILES:
            path = ROOT / name
            if path.resolve() != path or not path.is_file():
                raise ValueError(name)
            entry = zipfile.ZipInfo("AICookie/" + name.removeprefix("distribution/"))
            entry.external_attr = 0o100644 << 16
            archive.writestr(entry, path.read_bytes())
    digest = hashlib.sha256(target.read_bytes()).hexdigest()
    target.with_suffix(".zip.sha256").write_text(f"{digest}  {target.name}\n")
    return target


if __name__ == "__main__":
    print(build(ROOT / "dist"))
