# AI Cookie 原创试玩

收到普通创意直接做电脑试玩。跳过活动 Skill、固件配置、仓库下载和硬件操作。一次读取 skills/m1-create/SKILL.md 和 tools/m1_play/open/play.h，直接在 ideas/ 新建独立 C 源码，不扫描其他项目或示例。保留用户的规则，自行决定非关键细节。

检查源码可信且只包含玩法逻辑后，直接运行 python3 workbuddy.py ideas/文件名.c --launch。启动器完成环境检查、编译、自动打开和首帧确认。不要手工打开第二页或把打印 URL 当作成功。遇错自行修复，看到 FIRST_FRAME 后立即告知玩法和按键。
