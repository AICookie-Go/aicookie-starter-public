# 参与贡献

感谢参与 AICookie 创作者仓库。本仓库既接受**玩法**贡献，也接受**通用经验**与**基线改进**。

## 贡献类型

| 类型 | 放哪 | 说明 |
|---|---|---|
| 玩法档案 | `docs/reference/<你>/<玩法名>/` | 已公开发布的玩法，用 `plays-archive` 技能 |
| 经验笔记 | `docs/reference/<你>/<经验名>.md` | 通用踩坑经验，用 `experience-pr` 技能 |
| 基线改进 | 对应目录 + PR | BSP、构建、文档、工具改进 |

## 流程

1. 从与上游对齐的基线开 `feature/*` 分支（见 `../fork-guide.md`）。
2. 只改与本次贡献相关的内容，不夹带无关改动。
3. 跑 `./tools/validate.sh --static` 本地门禁。
4. 提交，PR 描述写清：这是什么、对谁有用、怎么验证。
5. 普通玩法与文档 PR **不要**改 `docs/CHANGELOG.md`。

## 约定

- 提交信息与文档格式见 [`doc-conventions.md`](../docs/contribution/doc-conventions.md) 与 [`commit-and-pr.md`](../docs/contribution/commit-and-pr.md)。
- 保留他人已有改动，开工先 `git status --short --branch`。
- 不提交凭据、密钥、个人数据或未脱敏日志。

## 交付报告格式

涉及固件的贡献，PR 里必须分别报告：

```text
Build: PASS / FAIL / NOT RUN
Host tests: PASS / FAIL / NOT RUN
Device tests: PASS / FAIL / NOT RUN
Unverified: 仍需板卡、仪器或用户确认的事项
```
