# CI 上游同步

`sync-main.yml` 让 fork 的 `main` 与上游 `AICookie-Go/aicookie-starter-public:main` 保持同步。

## 为什么需要

fork 之后，上游会继续更新基线（修 bug、加 BSP 能力）。fork 如果不定期同步，会在过期的基线上开发，越往后合并越痛。

## 怎么开

fork 后，GitHub **默认禁用**这个 workflow（出于安全，避免 fork 被上游改动意外影响）。需要 fork 主人手动：

1. 打开 fork 仓库的 Actions 页面。
2. 找到 `sync-main` workflow，点「Enable workflow」。
3. 需要时手动触发一次，或等定时触发。

## 与本地开发的配合

- **开新玩法前**：先 `git fetch upstream`，从 `upstream/main` 开 `feature/*` 分支，不要从 fork 自己的 `main` 开。
- **在 `main` 上直接开发时**：先禁用本 workflow，避免自动合并冲突。

## 冲突了怎么办

同步冲突通常出现在 fork 改了 `main` 上的共享文件（如 `docs/`）。处理原则：

1. 判断这个改动是 fork 专属还是通用。
2. fork 专属的 → 移到 `docs/assets/` 或 `feature/*` 分支。
3. 通用的 → 提 PR 回上游，而不是留在 fork `main` 上跟上游打架。
