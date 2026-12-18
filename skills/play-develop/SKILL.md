---
name: play-develop
description: 根据作者需求实现或扩展 AICookie 玩法，组织实现、验证及真机测试交接。不用于纯咨询、仅日志诊断或发布。
---

# 开发 AICookie 玩法

本流程用于实现请求，**不代表获得另起项目的授权**。作者明确选择优先于本技能的默认做法。用 `git rev-parse --show-toplevel` 确定目标工作区；下列路径均相对于该工作区。先读 `AGENTS.md` 和 `docs/development/ai-guide.md`，再按任务路由阅读所需文档。首先执行 `git status --short --branch`。

## 把需求变成可工作的增量

1. 明确需要的行为与验收方式：按需覆盖页面、按键操作、持久化数据、联网/音频及失败状态。只追问会实质影响实现的问题，说明合理默认值。**不得**给离线需求擅自添加 Wi-Fi、云服务、新接线或付费依赖；**不能**猜测缺失硬件事实。
2. 已有玩法沿用其目标分支。新玩法从 `main` 建立 `feature/*`，保留未提交工作。**不得**为获得干净起点而切走、暂存、重置或覆盖他人修改。未经授权不得提交、推送或发布。
3. 查看相关示例玩法与 `docs/reference/README.md`。仅提取所需模式，不照搬整个示例及旧配置。遵循 **UI 强制重新设计规则**：二次开发玩法必须有自己的页面和交互，禁止使用示例测试菜单、页面或界面外壳；改名、换色不算重新设计。可复用模板/BSP API 和独立逻辑。
4. 实现最小完整行为，为纯逻辑添加测试。玩法状态和任务放在应用层，复用模板/BSP。执行现有锁、回调、退出清理、RAM 与可配置分区规则；仅在需求涉及时阅读中文字体或 Wi-Fi 配网指南。
5. 修改中运行针对性测试，交付前运行完整仓库门禁。修复本次修改引入的失败，不屏蔽检查。环境阻碍应附证据和可执行下一步。

## 按需使用专项流程

| 场景 | 技能 | 后备入口 |
|---|---|---|
| 工具链缺失或异常 | `play-setup` | `docs/development/engineering/environment-setup.md` |
| 验证与打包固件 | `play-build` | `docs/development/engineering/build-and-test.md` |
| 作者同意真机测试 | `play-device-test` | `docs/development/ai-guide.md` 的真机交接流程 |
| 运行故障或崩溃 | `play-debug` | `docs/hardware-design/AI_HARDWARE_DEVELOPMENT_GUIDE.md` 排障内容 |

## 交接与继续开发

报告已实现行为、实际验证、未验证项和下一步。说明重新设计的页面和按键交互，检查启动与导航不再进入示例测试 UI，才能宣布玩法完成。分别报告 `Build`、`Host tests`、`Device tests` 和 `Unverified`。

每轮完整实现固件需求后，按 `docs/development/ai-guide.md` **主动邀请真机测试**。编译完成或 USB 已连接**不代表**获得烧录授权。剩余工作需要新授权时，停下来等待作者决定，不自动转入发布。

纯文档工作不需要给设备烧录无关固件。
