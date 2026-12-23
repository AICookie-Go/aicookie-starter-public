# 构建与测试（Build and Test）

> 本页说明公开 Starter 的门禁。**编译通过不等于硬件验证通过。** 正式 M1 玩法的工程和镜像要求见 [M1 工作坊创作指南](../m1-workshop.md)。

## 一、三条命令

```bash
./tools/validate.sh --static    # 仓库规则 + 主机测试 + 玩法规范检查
./tools/validate.sh --firmware  # 固件构建 + 合并镜像校验 + 应用包大小校验
./tools/validate.sh             # 完整门禁
```

- `--static`：静态检查（仓库规则、主机逻辑测试、规范文件、链接及引脚机械检查；不含完整字形和接口审计）。
- `--firmware`：ESP-IDF 构建、合并镜像校验、按板型配置校验应用包大小。
- 完整门禁需要已激活的 ESP-IDF 环境。单独运行 `./tools/validate.sh --simulate` 检查 S3 仿真。缺少模拟器时报告 NOT RUN。

## 二、交付格式

```text
Build: PASS / FAIL / NOT RUN
Host tests: PASS / FAIL / NOT RUN
Device tests: PASS / FAIL / NOT RUN
Unverified: 仍需板卡、仪器或用户确认的事项
```

**不把「编译通过」说成「能用」。** 真机结果单独记录。

## 三、合并镜像

- 公开 Starter 的合并镜像只用于本工程的构建校验与相容的模拟测试，不能当作正式 M1 玩法上传包、安装包或系统恢复包。正式玩法使用配套 SDK 生成的 app-only 镜像，由 Launcher 安装。
- 保留匹配的构建与调试产物（ELF/MAP）。
- USB 恢复是独立的维护操作，仅使用经工作人员确认适配的官方系统或恢复包，并须事先获得同意。
