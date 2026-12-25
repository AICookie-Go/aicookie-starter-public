# AICookie 创作者仓库 · AI Agent 必读入口

> 本文件是本仓库**唯一强制入口**。任何 AI 辅助开发都先读这里，再按下方**任务路由表**只加载当前任务需要的文档——**不要默认通读所有 README**。

> **正式 AICookie M1 使用须知：** 本公开 Starter（ESP-IDF 6.0.1）用于学习、模板编译和模拟练习。不要上传或烧录本仓产物到正式 M1。正式玩法需从官方 M1 的 `game0` / `game_sdk` 开始，以其配套说明为准。工作坊任务先读 [M1 创作与验证指南](docs/development/m1-workshop.md)。

## 一句话试玩

用户希望原创玩法或电脑预览时，优先按 distribution/AGENTS.md 和 WORKBUDDY.md 执行。此路径不需要固件技能、安装工具链或 USB。

## 一、必需 AI 技能

以下五个技能是本仓库 AI 辅助开发的必需项：

`play-develop`、`play-setup`、`play-build`、`play-device-test`、`play-debug`

维护源在 `skills/`。开发前直接读取本仓库技能文件，已安装的技能可复用。首次无需额外安装 Skill。**五个都可用 ≠ 每个任务都加载五个**——只加载匹配的技能。烧录、Git 写入、发布各自的授权要求仍然单独成立。

发布后还有两个**按需**技能：`plays-archive`（归档玩法到 `docs/reference/`）、`experience-pr`（把踩坑经验提 PR 回上游）。

## 二、项目与安全基线

- 目标：**ESP32-S3**（带 PSRAM），**外挂 16 MB Flash**，屏幕 **320×240 横屏 SPI**，按键 **11 键**（开关机 1、四向 4、A 1、B 1、辅助 2、侧键 2），音频为 ES8311 类 Codec + ≥2 W 功放。板型细节以 `docs/hardware-design/specifications.md` 为准；该页提供当前公开硬件规格。
- **真机是 S3。** 唯一交付目标是 S3，用 **ESP-IDF 6.0.1**（6.0.1 自带 `xtensa-esp32s3-elf` 工具链）。任何组件改动都要过 `./tools/build_all.sh`，它会校验 ELF 架构（S3 = Xtensa），防止编错目标却报成功。
- **上游权威页优先**：`docs/hardware-design/specifications.md` 提供当前公开硬件规格。与上游冲突时以上游为准；上游未定义的硬件细节**先问作者，不要猜**。
- 分区表保持最小：NVS + PHY + 一个 factory 应用。派生玩法可自行改布局，但**必须验证结果表**；不要把产品专属分区变成强制模板契约。
- 玩法核心只通过**官方模板/SDK** 与硬件打交道，不直接操作寄存器、不按固定地址读写闪存。
- **保留作者已有改动**：开工先 `git status --short --branch`，绝不覆盖或清理无关文件。
- 烧录新固件**不要求**先备份设备原有固件；但合并烧录可能重置已存数据，且不代表获得全片擦除授权。见 `docs/development/engineering/firmware-layout.md`。
- **硬件事实优先级**：产品规格 / 实测 > 板型配置头文件 > BSP 头文件与实现 > 硬件指南 > README 与示例。缺少定义的硬件细节**先问作者，不要猜**。
- 派生玩法**必须自行重新设计 UI**：禁止沿用官方示例的菜单、页面或界面外壳；改名、换色、加一个功能页都不算重新设计。模板接口与非 UI 逻辑可复用。
- 按键回调必须非阻塞；音频、存储、联网等慢操作放工作任务。
- 玩法退出前，先停掉所有可能访问 UI 的任务/定时器/回调，再销毁页面。
- 中文字体：默认 Montserrat 无中文字形，UTF-8 与编译通过都**不能**证明能显示。上中文前按字体检查清单验证字形覆盖与真机渲染。
- **不得提交**凭据、设备二维码密钥、私钥、个人数据或未脱敏日志。
- 每个维护中的 Markdown 文档：默认 `.md` 用中文即可（一期不强制双语）；如需双语，配 `.zh_CN.md` 并保持双向链接。

## 三、任务路由表

| 我要做什么 | 先读 |
|---|---|
| **任何代码改动** | `docs/development/ai-guide.md`、相关头文件与邻近实现 |
| 玩法开发流程 / 核心技能准备 | `skills/README.md`；确认五个技能可用，只用匹配的那个 |
| 环境准备 / 缺工具链 | `docs/development/engineering/environment-setup.md` |
| 板型、按键、屏幕、音频、NFC | `docs/hardware-design/specifications.md`、`docs/hardware-design/AI_HARDWARE_DEVELOPMENT_GUIDE.md` |
| 示例玩法 / 菜单 | `docs/reference/README.md`、`main/` 下示例实现 |
| 中文字体 / 缺字 | `docs/development/engineering/coding-conventions.md`（中文字体检查清单） |
| Wi-Fi 配网 / 蓝牙绑定 | `docs/development/engineering/wifi-provisioning.md` |
| 构建、测试、包体、分区 | `docs/development/engineering/build-and-test.md`、`docs/development/engineering/firmware-layout.md` |
| **玩法规范（能做什么/不能做什么/怎么上架）** | `docs/platform/玩法规范.md`、`docs/platform/分层判定表.md` |
| 上传、审核、下发 | `docs/platform/上传审核与下发.md` |
| 交付与真机验收 | `docs/development/release/交付与验收.md` |
| Fork 与分支模型 | `docs/fork-guide.md` |
| CI 流程 | `docs/development/ci/` |
| 文档约定 | `docs/contribution/doc-conventions.md` |
| 提交或 PR | `docs/contribution/commit-and-pr.md` |

> 产品总览与文档索引见 `docs/README.md`。AI 开发的详细工作流（上下文建立、事实来源、应用/BSP 边界、运行时不可破坏规则、素材放置、交付格式）见 `docs/development/ai-guide.md`。

## 四、必需验证与交付

迭代时跑最小相关检查，交付前跑完整门禁：

```bash
./tools/validate.sh --static    # 仓库规则 + 主机测试 + 玩法规范检查
./tools/validate.sh --firmware  # S3 固件构建 + 包体校验
./tools/validate.sh             # 完整门禁
./tools/build_all.sh            # 单独跑固件编译（含 ELF 架构校验）
```

完整门禁需要已激活的 ESP-IDF 环境；`build_all.sh` 自带各目标的 PATH/venv，可复用已经激活的匹配环境。**不要把构建成功描述成硬件验收。** 最终交付必须分别报告：

```text
Build: PASS / FAIL / NOT RUN
Host tests: PASS / FAIL / NOT RUN
Device tests: PASS / FAIL / NOT RUN
Unverified: 仍需板卡、仪器或用户确认的事项
```

工作坊 Starter 任务先交付可用的模拟验证，不引导将 Starter 镜像烧入正式 M1。正式 M1 玩法须以配套工程和 Launcher 安装流程为准；检测到设备不等于获得安装、烧录或发布授权。

提交与推送仅在用户要求或当前工作流明确要求时进行。普通玩法与文档 PR **不要**改 `docs/CHANGELOG.md`；在 PR 描述里说明用户可见行为、兼容性与发布影响。

## 五、文档索引

- 开发指南：`docs/development/README.md`
- AI 技能：`skills/README.md`
- 硬件资料：`docs/hardware-design/README.md`
- 平台规范（玩法规范 / 分层判定表 / 上传审核）：`docs/platform/README.md`
- 参考（经验与档案）：`docs/reference/README.md`
- 协作规范：`docs/contribution/README.md`
- 变更记录：`docs/CHANGELOG.md`
