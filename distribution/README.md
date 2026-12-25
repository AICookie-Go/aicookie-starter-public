# 试玩包发布

公开仓库 main 上的试玩工具、示例、技能或打包文件更新时，WorkBuddy download 会测试、生成允许清单内的 ZIP 与 SHA-256，发布 GitHub Release。私有仓库不作为发布源。把需要对外发布的改动审核后合入此仓。只分发 AICookie-WorkBuddy.zip，不要转发工作目录。

国内镜像使用腾讯云 COS。管理员为专用桶的 workbuddy/ 前缀配置公开下载和仅限该前缀的写权限。在本仓 Actions 设置中填写 Variables COS_REGION 和 COS_BUCKET（含 APPID），Secrets COS_SECRET_ID 和 COS_SECRET_KEY。最后设置 COS_BUCKET 以启用镜像，未设置时该任务显示跳过。不要将凭据写入仓库、日志或聊天。打开 Actions 的 WorkBuddy download，选择 main 手动运行一次。先验证版本路径可匿名下载且内容一致，再同步 workbuddy/latest/AICookie-WorkBuddy.zip 与同名 .sha256。国内地址以 china 任务回读成功后输出的 HTTPS 链接为准。
