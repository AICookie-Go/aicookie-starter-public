#!/usr/bin/env python3
"""AICookie 创作者仓库 · 仓库规则检查。

用法：
    python3 tools/check_repo.py links   # 检查 Markdown 内部相对链接是否存在
    python3 tools/check_repo.py tree    # 打印仓库结构摘要
退出码：0 = 通过；1 = 有失效链接。
"""
import os
import re
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))

# Markdown 相对链接/图片：[text](path) 或 ![alt](path)
LINK_RE = re.compile(r'!?\[[^\]]*\]\(([^)]+)\)')
CODE_PATH_RE = re.compile(r'`((?:tools|main|templates|docs|skills|plays)/[^ `<>{}*]+\.(?:sh|py|c|h|md|json|yml))`')
SKIP_DIRS = {'.git', 'build', 'managed_components', 'node_modules', '__pycache__'}


def iter_md():
    for base, dirs, files in os.walk(ROOT):
        dirs[:] = [d for d in dirs if d not in SKIP_DIRS and not d.startswith('build-')]
        for f in files:
            if f.endswith('.md'):
                yield os.path.join(base, f)


def check_links():
    bad = 0
    for path in iter_md():
        rel_dir = os.path.dirname(path)
        try:
            text = open(path, encoding='utf-8').read()
        except Exception as e:
            print(f'  读取失败 {path}: {e}')
            bad += 1
            continue
        for m in LINK_RE.finditer(text):
            target = m.group(1).strip()
            # 跳过外链、锚点、绝对路径
            if target.startswith(('http://', 'https://', 'mailto:', '#', '/')):
                continue
            target = target.split('#')[0].strip()
            if not target:
                continue
            resolved = os.path.normpath(os.path.join(rel_dir, target))
            if not os.path.exists(resolved):
                print(f'  [失效] {os.path.relpath(path, ROOT)} -> {target}')
                bad += 1
        for match in CODE_PATH_RE.finditer(text):
            target = match.group(1)
            if not os.path.exists(os.path.join(ROOT, target)) and not os.path.exists(os.path.join(rel_dir, target)):
                print(f'  [失效代码路径] {os.path.relpath(path, ROOT)} -> {target}')
                bad += 1
    if bad == 0:
        print('  所有内部链接有效')
    return 1 if bad else 0


def print_tree():
    for base, dirs, files in os.walk(ROOT):
        dirs[:] = sorted(d for d in dirs if d not in SKIP_DIRS and not d.startswith('build-'))
        level = os.path.relpath(base, ROOT).count(os.sep)
        if base != ROOT:
            print('  ' * level + os.path.basename(base) + '/')
        for f in sorted(files):
            print('  ' * (level + 1) + f)
    return 0


if __name__ == '__main__':
    cmd = sys.argv[1] if len(sys.argv) > 1 else 'links'
    if cmd == 'links':
        sys.exit(check_links())
    elif cmd == 'tree':
        sys.exit(print_tree())
    else:
        print(f'未知命令: {cmd}')
        sys.exit(2)
