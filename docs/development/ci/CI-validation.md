# CI 静态检查

`static-checks.yml` 对应本地的 `tools/validate.sh --static`，不需要 ESP-IDF 环境，是最快的门禁。

## 检查项

| 项 | 说明 | 失败级别 |
|---|---|---|
| 仓库规则 | 必需目录与文件存在（AGENTS.md / components / main / tests / docs / skills / tools） | P0 |
| 主机测试 | 编译并运行 `tests/test_input_fsm.c`（纯 C，不需要 IDF） | P0 |
| 玩法规范检查 | `docs/platform/玩法规范.md` 存在且章节完整 | P1 |
| 内部链接 | 文档里的相对链接目标存在 | P1 |

## 本地跑

```bash
./tools/validate.sh --static
```

退出码：0 = 无 P0/P1；1 = 有 P0 或 P1 失败。

## 为什么主机测试要进 CI

输入 FSM 是纯逻辑（不依赖 IDF/LVGL），能在 PC 上秒级验证。这类"可在主机跑的确定性逻辑"必须覆盖测试——固件烧上去才发现状态机错，排查成本高得多。
