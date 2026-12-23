---
name: play-build
description: 运行 AICookie 玩法的统一验证门禁，产出已校验的合并固件及匹配的 ELF/MAP。不烧录。
---

# 构建与验证玩法固件

## 命令

```bash
./tools/validate.sh --static    # 仓库规则 + 主机测试 + 玩法规范检查
./tools/validate.sh --firmware  # 固件构建 + 合并镜像校验 + 应用包大小校验
./tools/validate.sh             # 完整门禁
```

## 产出

- 已校验的练习应用与合并镜像，用于仿真，不可安装至正式 M1。
- 匹配的 **ELF/MAP** 调试产物。
- 练习 factory 容量 8 MiB；正式 M1 四槽模板应用上限 2,400,000 字节，需匹配正式 SDK。

## 交付格式

```text
Build: PASS / FAIL / NOT RUN
Host tests: PASS / FAIL / NOT RUN
Device tests: NOT RUN（本技能不烧录）
Unverified: 需真机确认的事项
```

## 边界

- **编译通过 ≠ 硬件验证通过**：`Device tests` 由 `play-device-test` 单独报告。
- 构建**不授权烧录**。
- 完整门禁需要已激活的 ESP-IDF 环境。
