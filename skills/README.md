# 技能目录（Skills）

> 这些技能把仓库工程规范整理为**有明确边界的 AI 工作流**。开发玩法时从 `play-develop` 开始，单项任务直接使用对应技能。
> 技能引用已有文档和验证门禁，**不再维护另一套规则或构建命令**。

## 目录约定

- 每个 skill 一个子目录，目录名即 skill 名称。
- 每个 skill 目录必须包含 `SKILL.md`，顶部用 YAML frontmatter 标注 `name` 与 `description`，其中 `description` 作为**触发指纹**，说清「何时触发、做什么」。
- 复杂 skill 可在目录下增加 `references/`、`scripts/`、`assets/`，与主文件分开放。
- 文档为纯 markdown，不含二进制内容。

## 如何添加一个 skill

1. 在 `skills/` 下新建以 skill 名命名的目录。
2. 目录内新建 `SKILL.md`，顶部写 `name` + `description` frontmatter。
3. 视需要增加子目录。
4. 在本 `README.md` 索引表中登记。

## 现有技能索引

| 技能 | 功能 |
|---|---|
| [play-develop](play-develop/SKILL.md) | 将需求落实为玩法、测试及已验证交付，按需协调其余核心技能。 |
| [play-setup](play-setup/SKILL.md) | 检查并准备 ESP-IDF 环境，不覆盖其他安装，不假定能访问 USB。 |
| [play-build](play-build/SKILL.md) | 运行统一门禁，保留已校验的合并固件与匹配的 ELF/MAP。 |
| [play-device-test](play-device-test/SKILL.md) | 获得授权后识别目标、刷写指定固件，区分串口日志与实机验收。 |
| [play-debug](play-debug/SKILL.md) | 依据日志和匹配符号，诊断崩溃、内存、中文空白及外设故障。 |

### 工作坊入口（按需）

[圣诞工作坊 WorkBuddy Skill](aicookie-christmas-workshop/SKILL.md) 是公开 Starter 与正式 M1 玩法之间的引导层，不替代上面的五个开发技能。安装 ZIP、操作截图见[工作坊指南](https://my.feishu.cn/docx/GckGdQwddoydbBxaKQwcyDOLnEg#doxcnGz0F69aZ7RhkQfFdgkJ8Od)；本仓只同步文本源。

### 发布后（按需）

| 技能 | 功能 |
|---|---|
| [plays-archive](plays-archive/SKILL.md) | 玩法公开发布后，把作品档案归档到 `docs/reference/<作者>/<玩法名>/`。 |
| [experience-pr](experience-pr/SKILL.md) | 把通用踩坑经验整理成笔记，提 PR 回上游。只放对所有人有用的经验，不放作品专属内容。 |

## 必需准备，由 AI 自行完成

上表五个 `play-*` 技能是**必需项，不是可选建议**。遵循 `AGENTS.md#必需-ai-技能`：AI 在开发前自行检查可用性，缺少时自行安装，**用户无需提供安装方法或命令**。

使用本仓库 `skills/` 中维护的源文件。安装后**验证当前 AI 环境确实能发现/读取技能**，不能仅凭文件已创建就宣称可用。

## 使用示例

```text
使用 $play-develop 开发一个离线中文番茄钟玩法。
使用 $play-setup 检查开发环境，先不要重新安装任何东西。
使用 $play-build 打包当前固件，不烧录。
使用 $play-device-test 测试已校验固件，保留我的设置。
使用 $play-debug 分析这段崩溃日志，先不要改代码。
```

安装技能**不等于**授予 USB、联网、Git 或发布权限。没有设备不阻塞写代码和主机测试；构建不授权烧录，诊断不授权修改。
