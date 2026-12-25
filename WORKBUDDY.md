# AI Cookie · 一句话试玩

1. 解压后，在 WorkBuddy 打开能看到 workbuddy.py 的文件夹。
2. 说出你的创意，例如「做个迷你温室，左右选花盆，A 浇水，每盆开花后出现彩虹，B 重开」。允许 WorkBuddy 在这个文件夹创建和运行你自己的程序。
3. 等待自动打开掌机页面。键盘方向键和 A、B 对应机身按钮。继续告诉 WorkBuddy 想改哪里。关闭试玩时可以让它停止自己启动的服务。

首次需要 Python 3.9+、C 编译器和现代浏览器。macOS 可使用 Xcode 命令行工具，Linux 可使用 GCC，Windows 可使用 Python 和 MinGW-w64 GCC。WorkBuddy 模型服务需要网络。已有源码在本机编译和试玩，无需连接 GitHub 或设备。

离线检查可在此目录运行 python3 workbuddy.py examples/original/glow.c。Windows 将 python3 换成 py -3。看到九宫格后用方向键移动，A 翻灯，B 重开。也可以将 glow.c 换成 ink.c 或 falling_star.c。若提示端口占用，可在命令末尾加 --port 0。若已有页面连到同一个预览服务，重新启动时加 --no-open 复用原页面。预览运行可信本地 C 代码，没有沙箱，请勿运行陌生来源的代码。

此包只用于电脑试玩。正式 M1 固件另需对应 SDK，不可直接把电脑程序烧录到掌机。
