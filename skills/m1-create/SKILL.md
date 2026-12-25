---
name: m1-create
description: 用户用自然语言描述原创 M1 玩法时，通过编写独立 C 源码实现交互、规则、画面和反馈。
---

适用范围为电脑源码试玩。无需加载其他活动技能。描述清晰时直接实现，保留用户的规则和视觉创意，若超出能力要说明。只编写可信的独立 C 文件，不操作硬件、网络、文件、系统命令或后台线程。不要改示例来冒充新玩法。

一次读取 tools/m1_play/open/play.h 和本文件。创建 ideas/ 下的新 .c 文件，包含 #include "play.h"，实现 play_init 和 play_tick。320×240，原点在左上，rect 填充矩形，text 绘制 12×16 ASCII，tone 播放短音。play_init 后自动整屏刷新。play_tick 的 ms 是启动后毫秒，held 是持续按住，pressed 是刚按下的位掩码。用时间差和累积位移，避免逐帧取整。不要阻塞回调。变化后用 present 提交包含新旧位置的区域。

审查代码后直接执行 python3 workbuddy.py ideas/文件名.c --launch（Windows 用 py -3）。启动器检查编译器、编译、打开浏览器并等待 FIRST_FRAME，首次不加 --no-open。不重复编译或另开浏览器。若遇到错误，查看输出并修复。报告地址、按键和未验证项。首帧仅说明画面已绘制，不能据此声称通关测试通过。用户未要求上机时结束于试玩。
