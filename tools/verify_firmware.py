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
import json
import os
import sys

# factory 分区大小，与 partitions.csv 保持一致
FACTORY_SIZE = 0x800000  # 8 MB
PLAY_SIZE_LIMIT = 5 * 1024 * 1024 // 2  # 2.5 MiB


def human(n):
    return f'{n/1024:.1f} KB' if n < 1024 * 1024 else f'{n/1024/1024:.2f} MB'


def main():
    if len(sys.argv) < 2:
        print('用法: verify_firmware.py <build_dir>')
        return 2
    build = sys.argv[1]
    ok = True

    # Use the build's project metadata, or the known Starter output.
    project_name = 'aicookie_starter'
    description = os.path.join(build, 'project_description.json')
    if os.path.isfile(description):
        try:
            with open(description, encoding='utf-8') as metadata:
                project_name = json.load(metadata)['project_name']
        except (OSError, ValueError, KeyError, TypeError):
            print('  [P0] 无法读取构建项目名称')
            return 1
    if not isinstance(project_name, str) or os.path.basename(project_name) != project_name:
        print('  [P0] 无效项目名称')
        return 1
    app = os.path.join(build, project_name + '.bin')
    if not os.path.isfile(app):
        print(f'  [P0] 未找到应用镜像（{app}）')
        return 1

    size = os.path.getsize(app)
    print(f'  应用镜像: {os.path.basename(app)}  {human(size)}')
    if size > FACTORY_SIZE:
        print(f'  [P0] 应用超过 factory 分区上限 {human(FACTORY_SIZE)}')
        ok = False
    else:
        print(f'  PASS 包体在分区上限内（{size/FACTORY_SIZE*100:.1f}%）')

    if size > PLAY_SIZE_LIMIT:
        print(f'  [P0] app-only 玩法超过云推上限 {human(PLAY_SIZE_LIMIT)}')
        ok = False
    else:
        print(f'  PASS app-only 玩法包体在云推上限内（{human(PLAY_SIZE_LIMIT)}）')

    merged_names = ('s3-merged.bin', 'merged-binary.bin', 's3-sim-merged.bin')
    for name in merged_names:
        merged = os.path.join(build, name)
        if os.path.isfile(merged):
            print(f'  PASS 合并镜像存在: {name} ({human(os.path.getsize(merged))})')
            break
    else:
        print('  INFO 未生成可选合并镜像（云推不需要）')

    return 0 if ok else 1


if __name__ == '__main__':
    sys.exit(main())
