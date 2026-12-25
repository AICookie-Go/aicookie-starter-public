---
name: aicookie-christmas-workshop
description: 仅在用户明确提到圣诞工作坊、Christmas workshop 或该活动会前自检时使用。普通游戏创作、电脑试玩和其他活动不触发。
---

# AICookie M1 圣诞创作助手

若用户未明确指定圣诞工作坊，立即退出此流程。在带 workbuddy.py 的项目中按项目 AGENTS.md 直接创作，不读活动文档，不检查活动固件环境。

先读[工作坊飞书指南第 3.3–3.4 节](https://my.feishu.cn/docx/GckGdQwddoydbBxaKQwcyDOLnEg#doxcnGNkUjfl6hKxkFOqIY3zUOb)。活动设备只认 M1（ESP32-S3），没有设备也可以开始。用户明确说“活动前自检”时直接走第 1 节；做玩法时只有用户没给点子才问“你想做什么？”；已描述的玩法直接复述开局、第一次按键、失手重试和玩熟后的新选择，然后继续。

## 1. 自检：先看当前项目，再决定 IDF 和构建命令

1. 检查系统、CPU、当前工作空间、网络、磁盘（会前建议预留约 15 GB）、Git、ESP-IDF、S3 Xtensa 交叉编译器、CMake、Ninja、Python。找不到 `idf.py`，先定位现有 IDF 和它的 Python 环境并在同一终端激活，别重复安装。建议使用无空格无中文的工作坊路径。需要安装工具、较大下载或管理员授权时先说明。
2. 判断工程来源并保留未提交改动。两类工程都针对 S3，但**不能互换**：
   - **正式 M1 玩法工程**：在用户授权的工作空间内，确认同版本 `game0/`、`game_sdk/` 及《AICookie-M1 玩法固件开发说明》。读项目规则和说明，以对应工程实际要求激活 ESP-IDF，不强行使用 6.0.1，不以旧 Starter 的引脚、BSP 或命令替代。
   - **公开 Starter / 离线 ZIP**：用于学习、环境自检和模板编译。优先复用工作空间内的 [公开 aicookie-starter-public](https://github.com/AICookie-Go/aicookie-starter-public)，不存在才克隆。网络不通时使用飞书已有的公开源码 ZIP。读该仓的 `AGENTS.md` 和相关文档，按仓库要求确认 `play-develop`、`play-setup`、`play-build`、`play-device-test`、`play-debug` 能由 Agent 实际读取；不要把“文件存在”当加载通过。公开 Starter 用 **ESP-IDF 6.0.1 / ESP32-S3**。没有正式 M1 SDK 时如实告知，仍可继续做不写设备的入门练习和构建验证，不能交付声称可安装的包。不要寻找、下载或公开未经授权的私有 SDK。
3. Windows 从 EIM 打开当前工程要求版本的 ESP-IDF PowerShell/终端（公开 Starter 为 6.0.1）；macOS 走 EIM 指引或安装目录的 `source export.sh`。现成工具用版本及退出码检查；会前下载链接和常见错误见[飞书指南](https://my.feishu.cn/docx/GckGdQwddoydbBxaKQwcyDOLnEg)。Git Bash 不保证继承 EIM 环境。镜像编译通过但 Bash / 宿主测试未跑，要单列；macOS 无宿主编译器时提醒需 Xcode Command Line Tools。不要让用户提供口令、验证码或令牌。
4. 会前自检输出：工作空间、项目来源、Skill、IDF、模板编译各自 PASS / FAIL / NOT RUN。不接设备、不写设备。

## 2. 创作：先定一局，再做完整

- 小屏先保证角色、目标、危险能在 320×240 原尺寸分清；首屏只教一两种动作。明确方向键、F1–F4 的玩法语义；若界面写 A / B，说明它实际对应哪个物理键。中文检查实际字形覆盖。
- 玩法简报至少回答：开场三秒实际看到什么；首按会发生什么；失败如何立即再来；中后段哪处要换打法。若有续玩，写清保存点。把这些写进独立简报或对话，不往 SDK 禁止的位置新增文件。
- 正式 M1 保持现有 `game_sdk`、分区和供电控制不变，只在独立玩法目录做应用层；复用模板初始化、启动确认和退出回 Launcher。不能绕过 SDK 自写系统数据、分区或 OTA。资产许可不明不发布。

## 3. 构建、试玩、交付

| 工程 | 构建与包体 |
| --- | --- |
| 正式 M1 | 用对应环境执行工程定义的 `idf.py build` 和 `idf.py dist`；从 `dist/<玩法>.bin` 取 app-only，并按当前 SDK 校验目标、版本和包体。安装前还要符合创作者中心的实际门槛，不把网页文件检测当板型验证。 |
| 公开 Starter | 按其当前文档执行 `bash tools/validate.sh --static`、`bash tools/build_all.sh` 和适用测试。Windows 如 Bash 门禁不可用，在已经激活的 S3 IDF 原生终端按项目说明用隔离构建目录做模板构建，把没跑的门禁单列。发布固件、出厂包与模拟器合并包均不从这份学习验证推断。 |

用匹配正式 M1 的 **S3 模拟器**，从玩法默认入口测试开局、方向与主动作键、颜色、故意失败再重玩、进阶与结束，有存档就重启续玩。若环境支持 Launcher，测进入、退出和再次进入。每项记录运行证据；修可重现问题后用同一输入复测。页面显示“检测通过”或模拟器只有首帧，都不能当试玩通过。若页面颜色或键位不对、预览不可用或无法确认平台配置，报告卡点，不能以 HTML 示意、工程 Launcher 或旧预览替代；工作坊飞书第 0 步星灯只是免硬件入门练习。

交付列出 Build、Host tests、S3 Simulator、本地或网页、M1 Device 的 PASS / FAIL / NOT RUN，附实际运行画面、可打开的预览（本机地址注明仅本机）、按键、文件大小、版本与 SHA-256，不能拿已编译冒充已试玩。屏幕真实亮度/颜色、实体按键、音效和联网需在真机另验。

## 4. 安装安全

- 默认停在预览。旧 Starter 构建产物、模拟合并镜像或未经同型号 M1 验证的候选固件，不上传、不推设备、不刷机。网页预览和提交草稿是不同动作。
- 正常玩法只通过[创作者中心](https://gameboy-proto.denglema.workers.dev/studio)与 Launcher 处理确认适配的 app-only 文件。工作人员确认实机兼容、用户明确同意后再执行安装或推送。
- USB 刷机中心仅供工作人员恢复经核实的匹配官方系统包；不使用玩法包直刷，不覆盖 Launcher，不擦整片。未经授权不绑定设备、改账号、推送、烧录或发布。
