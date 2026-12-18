# 参考（Reference）

> 本目录存放 AICookie 开发中**不构成硬性要求**的参考资料：可复用的开发经验与已归档的应用档案。
> 开发新东西时参考它们，**而不是把它们当作强制规则**。参考资料按贡献者组织：`docs/reference/<作者>/` 下，经验条目以平铺文件存放，应用档案以子目录存放。

> 工程规则本身位于 [`../development/`](../development/README.md)；平台规范位于 [`../platform/`](../platform/README.md)；协作规范位于 [`../contribution/`](../contribution/README.md)。

## 贡献者

### 社区示例

**经验条目：**

- [三键输入的语义：只有单击与长按算用户意图](community/three-key-input-semantics.md) —— 长按开关为何被自己的抬起事件关掉、按键时序常量、共享定时器任务里的回调纪律。
- [无 PSRAM 板子的资源包预算](community/asset-pack-budget-without-psram.md) —— 预算按「最大连续空闲块」而非空闲堆算。

**应用档案：**

- [失业模拟器](community/unemployment-simulator/README.md) —— 苦中作乐的一天一天过。

## 新增经验条目

一次发布可沉淀**一条或多条**可复用经验，每条作为独立条目新增，以发布版本（tag 或 commit）作为上下文。

条目是放在 `docs/reference/<作者>/` 下的单个 `.md`，按条目内容概要命名（小写连字符），描述主题而非时间戳。

## 归档应用

玩法发布后，在 `docs/reference/<作者>/<玩法名>/` 下归档，附一份 AI 生成的功能说明（`README.md`）。档案为**纯文本**——封面图仅记录文件名与格式，不存放固件 `.bin`。同一次变更中在本索引登记。
