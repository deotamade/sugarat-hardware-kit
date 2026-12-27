# Sugarat 圆屏开发套件

[English](README.md) · [Agent 入口](AGENTS.md) · [像素接口](references/quick-start.md) · [组件目录](references/components.md)

为 **Sugarat ESP32-S3 圆屏徽章** 开发工具和游戏。360 × 360 圆屏使用 120 × 120 逻辑网格，每格放大 3 倍。根据每个玩法的功能选择题材、配色和交互方式。

<p align="center">
  <img src="media/clock.png" width="240" alt="咖啡杯、专注倒计时和分段进度条">
  &nbsp;&nbsp;
  <img src="media/game.png" width="240" alt="飞越群山的火箭与像素计分牌">
</p>

上图仅展示设计效果。固件用代码绘制精灵、数字、进度条和面板，无需加载示意图。

## 从一句话开始

在 Sugarat 桌面端新建玩法，说出你想做的功能和操作方式。使用其他编程助手时，把[开发提示](COPY_TO_AGENT.txt)和需求一起发给它。未指定来源时先查社区，明确原创时直接开发，选择同款后只取该版本的源码附件。

## 开发原创玩法

使用 ESP-IDF 5.5.4 和模板内的 LVGL 8.3.11。先按[获取说明](references/resources.md)精简检出，再运行以下命令。

```sh
python3 scripts/kit.py init --fetch --directory ../badge --name badge
cd ../badge
idf.py build
```

在 `main/apps/ui_helloapp.c` 实现交互。新工程自带[像素组件](scripts/starter/sugarat_pixel.h)，联网、运动感应和音频按需添加。

## 测试和分享

先用 Sugarat 模拟器确认首帧和实际操作反馈。其他编程助手可运行 `python3 scripts/simulate.py start ../badge`，在[浏览器模拟器](references/simulator.md)中点击、滑动和截图。真机测试时[预览 V3 启动器 Apps 安装计划](references/deployment.md)，经确认后安装。也可以[单独烧录](references/deployment.md#单独烧录)，让徽章只运行这一个应用。要[发布到社区](references/publish-play.md)时另行预览并确认。

[硬件](references/hardware.md) · [省电](references/power.md) · [验证](VALIDATION.md) · [许可](NOTICE.md)
