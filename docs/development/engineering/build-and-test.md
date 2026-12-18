# 构建与测试（Build and Test）

> 统一门禁。**编译通过不等于硬件验证通过。**

## 一、三条命令

```bash
./tools/validate.sh --static    # 仓库规则 + 主机测试 + 玩法规范检查
./tools/validate.sh --firmware  # 固件构建 + 合并镜像校验 + 应用包大小校验
./tools/validate.sh             # 完整门禁
```

- `--static`：静态检查（仓库规则、主机逻辑测试、玩法规范检查：体积、中文缺字、禁用接口）。
- `--firmware`：ESP-IDF 构建、合并镜像校验、按板型配置校验应用包大小。
- 完整门禁需要已激活的 ESP-IDF 环境。

## 二、交付格式

```text
Build: PASS / FAIL / NOT RUN
Host tests: PASS / FAIL / NOT RUN
Device tests: PASS / FAIL / NOT RUN
Unverified: 仍需板卡、仪器或用户确认的事项
```

**不把「编译通过」说成「能用」。** 真机结果单独记录。

## 三、合并镜像

- 交付固件须为**已校验、可从 `0x0` 烧录的合并镜像**。
- 保留匹配的构建与调试产物（ELF/MAP）。
- 合并烧录**可能重置已存数据**，不代表获得全片擦除授权；回读原固件不是前置条件。
