---
name: sugarat-hardware-kit
description: 为 Sugarat ESP32-S3 圆屏徽章查找社区玩法、开发像素应用、编译、模拟、安装和发布，支持任务中心浏览、自动领取、续做、固件提交和审核查询。
---

# Sugarat 开发流程

涉及任务中心、接单、续做或交付任务时，先按[任务中心](references/task-center.md)执行。普通领取先列出候选，明确自动领取才代选一个。以任务详情为需求，跳过社区搜索，复用下方工程、开发、编译和模拟流程，完成后回到任务中心提交。任务提交与社区发布分开处理。

1. 桌面端先读所选设备和 firmware 指南。已有工程只改相关代码。明确原创或已选玩法时跳过搜索。其余新需求先用 `hardware_find_plays` 查询一次中英文功能关键词，外部 Agent 可用 `python3 scripts/kit.py find "关键词"`，无需登录。有匹配时最多给三项，让用户选体验原作、有源码的做同款或原创。无匹配或不可用就直接原创。
2. 做同款只用选定版本的 `hardware_get_play_source` 或[单个源码附件](references/resources.md)，没有源码就说明。原创在桌面端读取并安装产品模板，外部按需用 `kit.py init --fetch`。保留已有文件，复用 SDK。只读应用入口，下一步直接编辑。先实现核心交互再编译，具体缺什么再查什么。
3. 默认采用[速查](references/quick-start.md)的程序化像素风。按用户需求独立设计题材、调色板和轮廓，不照搬示例。避免空屏小字。工具突出主读数和状态，游戏包含场景层次、主体和动作反馈。空闲停刷，暂停取消输入，退出释放定时器。按需查[组件](references/components.md)、[网络](references/development.md)、[省电](references/power.md)。
4. 桌面端复用就绪环境，按构建工具要求检查并编译。除非只要求构建或已选其他去向，成功后运行模拟器：桌面用 `hardware_simulate_firmware` 运行该 buildId，外部用 `python3 scripts/simulate.py start 工程目录` 在浏览器打开并[操作截图](references/simulator.md)。启动最多查三次状态，未就绪就交付 BIN 并说明。用点击、长按、滑动测试正式构建，不为测试改固件。分开报告可见画面和日志证据。不要查模拟器实现。
5. 真机测试按[部署](references/deployment.md)选择方式。默认预览启动器 Apps 槽位，授权后安装并保留启动器。仅在用户明确要求徽章只运行这一个应用时单独烧录，这会移除启动器和已装应用。Apps 安装失败时停止，不自动改用单独烧录。用户要求发布才读[发布](references/publish-play.md)，桌面用 `hardware_prepare_publish` 准备卡片，外部用 `scripts/publish.py` 预览，确认后上传，需要时自动打开浏览器登录。构建、模拟、写入和真机验收分别报告。
