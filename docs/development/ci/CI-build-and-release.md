# CI 流程

本仓库的持续集成由 `.github/workflows/` 下的 workflow 驱动。

## Workflow 一览

| Workflow | 触发 | 做什么 |
|---|---|---|
| `static-checks.yml` | push / PR | 跑 `tools/validate.sh --static`：仓库规则、主机测试、玩法规范检查 |
| `build-firmware.yml` | push / PR | 装 ESP-IDF，编译 `esp32s3` 固件，跑合并镜像校验与包体校验 |
| `sync-main.yml` | 定时 / 手动 | fork 与上游 `main` 同步（fork 后需手动启用） |

## 本地复现 CI

```bash
./tools/validate.sh --static     # 对应 static-checks
./tools/validate.sh --firmware   # 对应 build-firmware（需 ESP-IDF 环境）
./tools/validate.sh              # 全部
```

## 门禁原则

- **P0 失败阻断合并**：语法错误、构建失败、主机测试失败。
- **P1 警告不阻断但需说明**：包体接近上限、文档链接失效。
- **不要把构建成功当成硬件验收**——CI 只跑编译与主机测试，真机验收必须人工在设备上完成（见 `docs/development/release/交付与验收.md`）。

## 合并前检查

1. CI 全绿。
2. 交付格式已填写（Build / Host tests / Device tests / Unverified 四项）。
3. PR 描述说明了用户可见行为、兼容性与发布影响。
4. 普通玩法与文档 PR **不改** `docs/CHANGELOG.md`。
