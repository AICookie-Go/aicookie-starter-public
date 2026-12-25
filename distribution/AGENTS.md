# AI Cookie 一句话原创试玩
用户已给创意时，直接按以下完整接口创作，跳过活动技能、外部文档、样例扫描、另装工具和硬件操作。只读本目录。不要用示例改名。若上次同一任务已保存源码，先核对规则，再用 --launch 续跑。

首轮做完整、简洁、可交互的作品，全部模式都要有。中文直接写 UTF-8 字符串，已有系统字体，禁止为试玩另做点阵字库。不要生成临时模板。一次工具调用写入并启动，勿拆成多个模型回合。仅运行自己审查过的纯玩法代码，不访问系统、文件、网络或外设。macOS/Linux 在本目录执行如下命令，替换文件名和源码正文。

```sh
python3 workbuddy.py ideas/作品名.c --save --launch <<'PLAY'
#include "play.h"
/* 在此写完整玩法 */
PLAY
```

Windows 先保存 UTF-8 源文件再用 py -3 workbuddy.py ideas/作品名.c --launch。若文件已存在，先检查，不能覆盖其他作品。编译失败只修复出错部分，重跑时去掉 --save。启动器确认 FIRST_FRAME 后即报告地址和按键。不要另开标签、不要手动刷新、不要重复生成。

标准 C11，play.h 已定义 WIDTH=320 HEIGHT=240 和 RGB(r,g,b)。必须实现 void play_init(void) 绘制初始画面，void play_tick(uint32_t ms,unsigned held,unsigned pressed) 每帧更新。ms 为毫秒，held 持续、pressed 新按下，按位与 KEY_UP、KEY_DOWN、KEY_LEFT、KEY_RIGHT、KEY_A、KEY_B、KEY_MENU、KEY_HOME。禁止阻塞。rect(x,y,w,h,color) 填充矩形，text(x,y,"中文",fg,bg) 单行高16，汉字宽16、ASCII宽12，tone(hz) 短音，click_sound() 机械短响。更新后 present(0,0,320,240)。可用 math.h 并自定义状态和规则。只在确有需要时再查 tools/m1_play/open/play.h。

掌机美术要求：用 4–6 个协调色、清晰剪影和统一左上光源，画出占屏过半的原创主物件，暗部投影、亮边和按键回弹要看得见。用小图形指示状态，底部最多一行按键提示，四周留 8px。避免满屏文字、面板堆叠和粗方块拼图。内置抗锯齿填充圆角矩形 pill(x,y,w,h,圆角半径,color)、实心圆 disc(中心x,中心y,半径,color)、圆头线 stroke(x1,y1,x2,y2,线宽,color)。优先调用这些函数，勿重复实现。用紧凑的通用绘制函数减少生成量，建议源码控制在 4500 字节左右。

掌机画面按 8px 网格安排，先定背景、阴影、主体、高光四档明度，再选一种强调色。背景低对比，主体轮廓完整，固定区域显示模式和按键。按下立即响应，短暂停留后回弹。切换模式沿用同一构图。提示不超过 18 个汉字，勿盖住主体。用 pressed 做切换、held 做持续动作。只用已声明的函数，使用 abs/rand 时包含 stdlib.h。
