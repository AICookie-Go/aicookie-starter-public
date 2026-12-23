# 环境准备（Environment Setup）

> 目标：ESP-IDF 环境就绪，能正常构建 AICookie 玩法固件。**不覆盖其他安装，不假定能访问 USB。**

## 一、目标平台与所需 IDF

| 目标 | 芯片 | IDF 版本 | 用途 |
|---|---|---|---|
| **S3（真目标）** | **ESP32-S3**（带 PSRAM，外挂 16 MB Flash） | **6.0.x** | 公开 Starter 模板编译与验证；不是正式 M1 安装包 |

> **真机是 S3。** 硬件规格见 `docs/hardware-design/specifications.md`（转写自上游权威页《硬件与底层驱动》）。
>
> IDF 6.0.1 自带统一 `xtensa-esp-elf` 工具链（含 `xtensa-esp32s3-elf-*`，本机为 16.1.0），
> 不需要单独安装 target 专属的交叉编译器。

## 二、检查顺序

1. 确认 IDF 6.x 已装且能 `idf.py --list-targets` 列出 `esp32s3`。
2. 确认 xtensa 工具链（`xtensa-esp32s3-elf-gcc`）与 ROM ELF 就位。
3. 缺什么装什么，**保留已有环境与其他版本**。
4. 验证：能跑通一次 `./tools/build_all.sh`（ELF 架构校验为 Xtensa）。

## 三、本机路径常量

全部集中在 `tools/build_all.sh` 顶部，**换机器只改那几行**：

```bash
IDF_S3=$HOME/esp/esp-idf-v6.0.1
PY_S3=$HOME/.espressif-v5.5.1/python_env/idf6.0_py3.14_env
ROM_S3=$HOME/.espressif/tools/esp-rom-elfs/20260528
XTENSA_S3=$HOME/.espressif/tools/xtensa-esp-elf/esp-16.1.0_20260609/xtensa-esp-elf/bin
```

## 四、常见缺项

| 现象 | 处置 |
|---|---|
| `idf.py` 找不到 | 激活对应 IDF 环境；或直接用 `build_all.sh`（它自己设 PATH） |
| `virtual environment ... not found` | export.sh 按当前 `python3` 版本推导 venv 名，与实际不符。**显式指定** `IDF_PYTHON_ENV_PATH=<实际 venv 路径>`，不要盲目重装 |
| 组件报 `driver/gpio.h` not in requirements | 组件 CMakeLists 的 `REQUIRES` 要写具体驱动组件（如 `esp_driver_gpio`），不能写聚合名 `driver` |
| 编错目标却报成功 | `build_all.sh` 会校验 ELF 架构（S3 = Xtensa），架构不符直接失败 |
| USB 访问受限 | 说明限制，指导作者在本机烧录，不声称设备未连接 |

> 环境准备**不授权烧录**。烧录需单独的明确同意。

## 五、经 wb-run 跑长编译（本机约定）

长编译走 `wb-run`，脱离客户端会话生命周期，避免退出时被 task reaper 杀掉：

```bash
~/bin/wb-run s3-build "cd <repo> && bash tools/build_all.sh"
~/bin/wb-tail s3-build
```

注意：`wb-run` 的独立 session 会继承 WorkBuddy 沙箱注入的 `PYTHONPATH`（含 `sitecustomize.py` shim），
broker 关闭后 Python 一 import 就报 `_BrokerProtocolError`。`build_all.sh` 已在开头统一 `unset` 这些变量。
