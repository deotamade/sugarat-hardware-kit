# Sugarat 开发入口

先阅读同一提交的 [SKILL.md](SKILL.md)。适用设备为 Sugarat ESP32-S3 360×360 圆形徽章。先检查现有工程和用户已作的选择。新玩法先查社区，做同款只取选定版本，原创只取基础模板和必要依赖。已有工程直接增量修改。每次新建、做同款或修改固件时，默认按[省电指南](references/power.md)检查相关代码，直接消除不影响功能的无效耗电并验证恢复行为，无需用户另提要求。仅优化续航时不初始化工程。

通过 GitHub 使用时将分支解析为具体提交，在同一提交读取资料和脚本，按 [按需获取](references/resources.md) 复用本地缓存。无需安装 Sugarat 或下载全库。以 [硬件记录](boards/sugarat-esp32s3-round.json) 和 [版本清单](resources.lock.json) 核对硬件和工具链，不从芯片名推断接线。

复用已有授权。设备重启、备份和写入需有对应授权。分别报告编译、预览、写入校验、真机功能和功耗实测。发布作品到社区时按 [发布规范](references/publish-play.md) 整理表单并等待用户确认：桌面端用聊天卡片，外部 Agent 用 `scripts/publish.py`；提交公开需平台审核。
