# Sugarat 开发入口

先阅读同一提交的 [SKILL.md](SKILL.md)。适用设备为 Sugarat ESP32-S3 360×360 圆形徽章。先检查现有工程和用户已作的选择。新玩法先查社区，做同款只取选定版本，原创只取基础模板和必要依赖。已有工程直接增量修改。优化续航时先读 [省电指南](references/power.md)，不初始化新工程。

通过 GitHub 使用时将分支解析为具体提交，在同一提交读取资料和脚本，按 [按需获取](references/resources.md) 复用本地缓存。无需安装 Sugarat 或下载全库。以 [硬件记录](boards/sugarat-esp32s3-round.json) 和 [版本清单](resources.lock.json) 核对硬件和工具链，不从芯片名推断接线。

复用已有授权。设备重启、备份和写入需有对应授权。分别报告编译、预览、写入校验、真机功能和功耗实测。
