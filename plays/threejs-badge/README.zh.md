---
description: "构建并验证适配 SDGoods 的 threejs.paris 徽章。"
---

# SDGoods 版 threejs.paris 徽章

[English](README.md) | 中文

应用使用原版 360×360 绘制、Conf Buddy 头像、Watch 动画以及 Snake、Pong、Sphere Run、Roundtris。Meet 包含原版二维码、日程、偶遇记录和排行榜；More 通过徽章热点打开原版手机 Setup 和 Draw 网页。[上游版本与声明](upstream.json)记录引入的代码与素材，内嵌字体保留原归属。本版用于内部真机测试。

## 触摸与安装

点主页气泡、列表行或 Settings 行即可直接打开；列表上下滑动滚动，点列表上方或下方区域移动三行。除 Conf Buddy 和 Watch 动画外，任何页面从左往右滑都返回上一级；在头像选择页返回不保存，Rotate 和 Proximity 保留当前显示的值。Watch 动画左右滑动切换动画。Schedule、Leaderboard、Hatch、头像选择等其他翻页画面从右往左滑或向上滑到下一页，向下滑回上一页，Schedule 底部箭头也可点按翻页。其余画面和 PIN 数字仍用左、中、右三分区对应原版上一项、确认、下一项；点当前 PIN 数字框可加一。游戏保留按住三分区的操作：Pong 按住侧区持续移动，Sphere Run 和 Roundtris 点按中央触发动作，按住中央两秒或从左往右快速滑动退出游戏；一局结束后点右侧再来一局，点中间离开。从屏幕顶部下滑打开 SDGoods 控制中心，关机和返回启动器由控制中心处理。Settings > App install 不写入 Flash。

使用 ESP-IDF 5.5.4 运行 `idf.py build`。确认设备实际布局与插槽余量后，只通过 SDGoods 应用安装流程安装 `build/threejs_badge.bin`。已有启动器的设备不要运行构建生成的整机烧录命令。此应用不改平台分区表，也不使用现有 Sugarat 口袋伙伴存档。

## 偶遇与孵蛋

先通过 More > Setup 给两台设备设置不同名字，再让两台都显示 Conf Buddy。手机加入徽章热点后如未自动打开设置页，请访问 `http://192.168.4.1`。镜像不内置原版的个人照片样例，用户照片需要设备提供应用数据文件系统。

Conf Buddy 在信道 1 发送原版 ESP-NOW 身份和游戏成绩。进入 Conf Buddy 立即开启三秒无线窗口，后续在每 12 秒周期中抽取一个窗口，避免两台固定错开。偶遇触发原版表情并写入历史；收到的成绩即使没触发表情也能更新排行榜。

Meet > Hatch 是新增玩法。两台都进入 Pair nearby、选对方并核对六位码，完成三种互动后双方都选 Make an egg。进入 Family 并让蛋页保持前台 30 分钟，准备好时点中央孵化。保存途中断连时，再次与相同伙伴碰面完成同步。原版固件只与原版偶遇广播互通，该广播不请求或发放联动蛋。

## 验证

用 `cmake -S tests -B build-host -DBADGE_UPSTREAM_DIR=/path/to/firmware-badge` 配置主机测试，再运行 `cmake --build build-host` 和 `ctest --test-dir build-host --output-on-failure`。像素对照需要将上游检出到 [upstream.json](upstream.json) 固定的提交。测试包含九张画面对照、家族记录、模拟双端恢复和紧凑 NVS，不验证真实屏幕、触摸、手机 Wi-Fi 或 ESP-NOW 无线。

没有浮层盖住应用时，每帧按固定 16.7 ms 节拍从模拟器画布分条经内部 RAM 直接送屏；球体放大和纹理混合在两个核上并行。Conf Buddy 在真机上实测稳定 30 fps（每帧约 28 ms）。串口日志每 10 秒输出 `fps`、帧耗时、模拟器耗时和送屏耗时；修改绘制后在真机上对照这些日志。
