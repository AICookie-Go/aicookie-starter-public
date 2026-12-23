# AICookie 独立环境配置教程

首次浏览器试玩只需要 Python 3.9+ 和浏览器，运行 `python3 tools/aicookie.py preview`。准备 S3 练习固件时才使用 ESP-IDF。环境安装可独立完成，项目无需重复下载。

## 自检与版本

- 统一 ESP-IDF **6.0.1**、ESP32-S3 和 LVGL 8.4.0。版本事实集中在仓库根目录 `project.json`，CI 固定对应镜像。
- Mac/Linux 使用 `python3 tools/aicookie.py doctor`。Windows PowerShell 使用 `py -3 tools/aicookie.py doctor`，先在乐鑫 ESP-IDF 安装器对应终端激活已有环境。
- 自检分别报告浏览器、主机编译器、S3 工具链、模拟器和 M1 正式安装。缺少 S3 环境不影响浏览器试玩。
- 已有正确的激活环境直接复用；其他版本保留。若缺少工具，按 [Espressif 安装指南](https://docs.espressif.com/projects/esp-idf/en/v6.0.1/esp32s3/get-started/index.html) 安装 6.0.1。
- 仅缺少环境时下载，使用官方安装器或指定版本源码及对应依赖，避免改全局 PATH。
- 修改 C 后浏览器热更新可选使用 [WASI SDK 35](https://github.com/WebAssembly/wasi-sdk/releases/tag/wasi-sdk-35)，解压后设置 WASI_SDK_PATH。预置 Wasm 试玩无需安装。

## 国内网络

下载前先尝试当前网络和已有缓存。如果官方 GitHub 下载困难，使用乐鑫官方 Gitee 镜像或官方 ESP-IDF 下载页，确认版本与子模块一致。工具归档下载可在当前终端使用 `IDF_GITHUB_ASSETS=dl.espressif.cn/github_assets`；PyPI 可选 `PIP_INDEX_URL=https://pypi.tuna.tsinghua.edu.cn/simple`。网络失败时保留已经下载的缓存，检查具体失败项再重试。镜像的可用性随网络变化，使用前检测。避免改写全局 Git URL。

## 构建

使用 `python3 tools/aicookie.py build` 或兼容的 `tools/build_all.sh`。首次构建自动配置 S3，日常修改复用目录。SDK 或默认配置变化时工具要求保留旧目录并重新配置。仿真使用单独的 build-sim 和 sdkconfig.sim。

正式 M1 应用由匹配 SDK 和 Launcher 负责，公开练习环境不包含正式硬件适配。
