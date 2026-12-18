# Fork 工作流

上游仓库把 `main` 保持为 AICookie 官方基线。fork 专属的固件放在 `feature/*` 分支上，这样 fork 可以持续同步上游 `main`，而不会把产品开发混进基线。

## 仓库各目录的角色

```text
docs/                  产品、贡献、开发与设计文档
components/            稳定的板级 API 与硬件实现（input_abstraction 等）
main/                  LVGL 菜单与独立示例页
assets/                可复用的字体、图片、音乐与音效
skills/                可复用的 AI Agent 技能
tests/                 主机可运行逻辑测试
tools/                 门禁脚本
partitions.csv         分区表
sdkconfig.defaults     可复现的 ESP32-S3 默认配置（16 MB Flash）
```

## Fork 规则

- fork 的 `main` 与 `AICookie-Go/aicookie-starter-public:main` 保持同步。
- **开始新玩法前，从与上游对齐的基线开 `feature/*` 分支**：用最新的上游 `main` 作为分叉点（先 fetch upstream，再从 `upstream/main` 开分支），不要从 fork 自己的 `main` 开——fork 的 `main` 可能过期或同步失败。
- fork 的 `main` 上，fork 自有内容仅限一份根 `README.md` 和 `docs/assets/`；固件与其他改动在 `feature/*` 分支开发，通过 PR 合回。
- fork 后需**手动启用 GitHub Actions**——上游同步 workflow 默认被 GitHub 禁用，直到 fork 主人启用。
- 如果必须在 `main` 上直接开发，先禁用 `.github/workflows/sync-main.yml`，避免自动合并冲突。

## 文档与经验的分工

- **fork 专属**（架构笔记、产品设计、fork 专属素材）留在 fork 的 `docs/assets/`，不提回上游。
- **通用、对上游有益**的文档或经验改进（持久事实、可复用接口、构建/发布流程改进）作为 PR 提回上游。
- 玩法档案放在 `docs/reference/<用户名>/<玩法名>/`，发布后的经验笔记放在 `docs/reference/<用户名>/`，两者都归属上游，用 PR 提回。发布后用 `plays-archive` 和 `experience-pr` 技能。

## 语言约定

一期默认 `.md` 用中文；如需双语，配 `.zh_CN.md` 并保持双向切换链接。`README.md` 不受此限，可用任意语言。
