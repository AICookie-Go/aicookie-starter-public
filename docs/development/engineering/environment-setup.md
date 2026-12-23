# AI Cookie 创作者环境配置指南

- 适用范围　ESP32-S3 玩法开发与本地固件构建
- 推荐版本　ESP-IDF 6.0.1
- 文档日期　2026-12-23

## 什么时候需要配置

准备在电脑上编译 S3 固件时需要 ESP-IDF。只阅读玩法规范或修改文案时，可以先不安装。当前本地 S3 模拟预览涉及构建时，也需要可用的构建环境。免安装 ESP-IDF 的通用试玩流程尚未验证。

本指南独立于玩法仓库和账号服务。环境配置不需要连接掌机，也不会烧录、上传或发布作品。

## 开始前先检查

在终端执行以下命令。找不到命令时先检查电脑是否已有 ESP-IDF 安装或专用终端。

```sh
idf.py --version
idf.py --list-targets
xtensa-esp32s3-elf-gcc --version
```

| 检查结果 | 下一步 |
| --- | --- |
| 已有 6.0.1，目标列表含 `esp32s3`，编译器可用 | 直接复用，进入「验证项目」 |
| 已有其他 6.0.x | 先激活并验证项目兼容性，验证通过即可复用 |
| 已安装但当前终端找不到命令 | 打开已有 IDF 终端或激活安装，再检查一次 |
| 只有其他版本，或确实没有可用的 S3 工具链 | 按下节安装 6.0.1，保留其他版本 |

不要仅因 `idf.py` 不在 PATH 中就重新下载。其他版本项目的安装、Python 环境和全局配置均应保留。

## 缺少环境时安装

使用乐鑫官方安装说明，选择 ESP-IDF 6.0.1 和 ESP32-S3 工具链。若已有可复用的源码、工具或下载缓存，先按官方安装器的方式选择已有内容。

| 系统 | 操作入口 |
| --- | --- |
| macOS | [乐鑫 macOS 安装指南](https://docs.espressif.com/projects/esp-idf/en/v6.0.1/esp32s3/get-started/macos-setup.html) |
| Windows | [乐鑫 Windows 安装指南](https://docs.espressif.com/projects/esp-idf/en/v6.0.1/esp32s3/get-started/windows-setup.html) |
| Linux | [乐鑫 Linux 安装指南](https://docs.espressif.com/projects/esp-idf/en/v6.0.1/esp32s3/get-started/linux-setup.html) |

按照系统指南完成依赖安装。需要离线安装时使用乐鑫官方提供的离线方式。下载失败先检查网络和官方线路，保留已完成的下载，避免重复获取。不要关闭证书校验。

## 中国大陆网络与镜像

已有可用环境时跳过本节。仅在需要下载或官方线路访问缓慢时，为本次安装选择国内线路。各下载环节使用不同配置。

| 下载内容 | 国内线路 |
| --- | --- |
| ESP-IDF 源码及子模块 | 乐鑫 Git 镜像 `https://git.espressif.com.cn/espressif/esp-idf.git` |
| 编译器等工具归档 | 乐鑫 `dl.espressif.cn/github_assets` |
| 托管组件下载 | 乐鑫 `https://components-file.espressif.cn` |
| Python 包 | 可选清华 PyPI 镜像 `https://mirrors.tuna.tsinghua.edu.cn/pypi/web/simple`，由清华大学运营 |

### 临时配置当前终端

macOS 或 Linux 使用以下命令。仅在当前终端生效，随后按官方安装指南安装。

```sh
export IDF_GITHUB_ASSETS="dl.espressif.cn/github_assets"
export IDF_COMPONENT_STORAGE_URL="https://components-file.espressif.cn"
export PIP_INDEX_URL="https://mirrors.tuna.tsinghua.edu.cn/pypi/web/simple"
```

Windows PowerShell 使用以下命令。

```powershell
$env:IDF_GITHUB_ASSETS = "dl.espressif.cn/github_assets"
$env:IDF_COMPONENT_STORAGE_URL = "https://components-file.espressif.cn"
$env:PIP_INDEX_URL = "https://mirrors.tuna.tsinghua.edu.cn/pypi/web/simple"
```

`IDF_GITHUB_ASSETS` 只影响工具归档下载，不改变 Git 仓库地址。`IDF_COMPONENT_STORAGE_URL` 选择组件存储下载地址，组件索引仍可能访问默认服务。PyPI 镜像可按需省略。关闭终端后临时设置失效，若此前已有自定义值，请恢复原值。

### 需要获取 ESP-IDF 源码时

优先使用已安装的 6.0.1 或官方安装器提供的镜像选项。采用 Git 手动安装且本机没有可复用源码时，可从乐鑫镜像获取指定版本及子模块。

```sh
git clone --branch v6.0.1 --recursive https://git.espressif.com.cn/espressif/esp-idf.git esp-idf-v6.0.1
```

在选定目录继续按乐鑫对应系统的安装指南安装 S3 工具链并激活。镜像不可用时保留已有文件，检查网络后改用官方国际线路。不要为本项目修改全局 Git 或 pip 配置。

镜像配置参考[乐鑫工具镜像说明](https://docs.espressif.com/projects/esp-idf/zh_CN/v6.0.1/esp32/api-guides/tools/idf-tools.html)、[乐鑫安装器说明](https://docs.espressif.com/projects/idf-im-ui/en/latest/headless_usage.html)和[组件管理器说明](https://docs.espressif.com/projects/idf-component-manager/en/latest/use/how_to_configuration.html)。

## 激活并确认

1. Windows 打开安装器提供的 ESP-IDF 6.0.1 终端。若项目使用 Bash 脚本，还需在兼容的 Bash 环境中运行，Windows 原生兼容性需单独验证。
2. macOS 和 Linux 在终端进入实际安装的 ESP-IDF 目录，执行 `source ./export.sh`。每个新终端都需要重新激活。
3. 在同一终端重新执行前面的三条检查命令。确认版本、S3 目标和编译器均可用。若 Python 虚拟环境报错，先核对所选 Python 与已有 IDF 环境是否匹配。

## 验证项目

在已激活环境的仓库根目录执行

```sh
./tools/validate.sh --static
./tools/build_all.sh
```

第一步检查仓库规则和主机测试，第二步编译并核对 S3 产物。两步成功后再按模拟器说明启动预览并检查画面和按键。模拟器工具另行准备。真机安装需单独授权和验证。

## 使用 AI 助手时

让助手先检查本机已有的 ESP-IDF、S3 编译器和 Python 环境。发现可用版本就激活并复用，缺失时说明需要安装的内容和位置，按当前系统的授权要求继续。不要覆盖其他版本，不修改全局配置，不自行烧录。

完成后请助手分别报告环境版本、静态检查、固件构建、模拟器和真机状态。未执行的项目标为未验证。

## 常见问题

- 找不到 `idf.py`　先打开已有 IDF 终端或重新执行对应安装的 `export.sh`。
- 找不到 S3 编译器　确认安装时选择了 ESP32-S3，再检查终端是否激活正确版本。
- 版本正确但编译失败　先检查报错中的 Python 依赖、项目依赖和板型配置。环境版本正确无法保证项目构建成功。
- 安装权限或网络受限　保留错误摘要，按系统要求授权或选择官方离线方式。分享日志前移除令牌、密码和个人路径。
