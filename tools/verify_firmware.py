#!/usr/bin/env python3
"""AICookie 创作者仓库 · 固件产物校验。

用法：
    python3 tools/verify_firmware.py <build_dir>
在 ESP-IDF 构建之后检查：
  1. 应用镜像存在
  2. 应用大小在分区上限内
  3. 合并镜像（如已生成）存在
退出码：0 = 通过；1 = 失败。
"""
import os
import sys

# factory 分区大小，与 partitions.csv 保持一致
FACTORY_SIZE = 0x800000  # 8 MB


def human(n):
    return f'{n/1024:.1f} KB' if n < 1024 * 1024 else f'{n/1024/1024:.2f} MB'


def main():
    if len(sys.argv) < 2:
        print('用法: verify_firmware.py <build_dir>')
        return 2
    build = sys.argv[1]
    ok = True

    app = os.path.join(build, 'aicookie_starter.bin')
    if not os.path.exists(app):
        # 兼容其他工程名
        cands = [f for f in os.listdir(build) if f.endswith('.bin') and 'bootloader' not in f and 'partition' not in f] if os.path.isdir(build) else []
        if cands:
            app = os.path.join(build, cands[0])
        else:
            print(f'  [P0] 未找到应用镜像（{build}）')
            return 1

    size = os.path.getsize(app)
    print(f'  应用镜像: {os.path.basename(app)}  {human(size)}')
    if size > FACTORY_SIZE:
        print(f'  [P0] 应用超过 factory 分区上限 {human(FACTORY_SIZE)}')
        ok = False
    else:
        print(f'  PASS 包体在分区上限内（{size/FACTORY_SIZE*100:.1f}%）')

    merged = os.path.join(build, 'merged-binary.bin')
    if os.path.exists(merged):
        print(f'  PASS 合并镜像存在: {human(os.path.getsize(merged))}')
    else:
        print('  [P1] 未找到合并镜像 merged-binary.bin（可选，用 idf.py merge-bin 生成）')

    return 0 if ok else 1


if __name__ == '__main__':
    sys.exit(main())
