# Sugarat 开发入口

适用设备为 Sugarat ESP32-S3 360×360 圆形徽章。将 GitHub 分支解析到具体提交，阅读同一提交的 [SKILL.md](SKILL.md)，已有相同内容时直接复用。内置和外部 Agent 共用该流程。检查已有工程与用户选择，保留用户修改。简单需求先读同一提交的[入口与 API 速查](references/quick-start.md)，直接实现核心交互，按实际问题查阅专题；不要预先遍历 BSP、组件、模拟器或桌面端源码。

按[资源指南](references/resources.md)复用本地缓存，按需获取同一提交的文件，无需安装 Sugarat 或下载全库。以[硬件记录](boards/sugarat-esp32s3-round.json)和[版本清单](resources.lock.json)核对硬件和工具链，不从芯片名推断接线。

复用已有授权。设备重启、备份和写入需有对应授权。分别报告编译、预览、写入校验、真机功能和功耗实测。发布到社区须经用户确认。
