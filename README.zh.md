---
description: "使用独立的硬件资料、源码模板、UI 主题和 Agent Skill 开发 Sugarat 圆形徽章固件。"
---

<div align="center">

<img src="media/readme/title.svg" width="100%" alt="Sugarat 像素标题画面：20 个像素角色在夜空下行走">

# Sugarat 硬件开发资源包

[English](README.md) | 中文

<a href="boards/sugarat-esp32s3-round.json"><img src="https://img.shields.io/badge/ESP32--S3-360%C3%97360_%E5%9C%86%E5%B1%8F-6FE3C1?style=for-the-badge&labelColor=14121F" alt="ESP32-S3 360×360 圆屏"></a> <a href="references/environment.md"><img src="https://img.shields.io/badge/ESP--IDF-5.5.4-FFD24A?style=for-the-badge&labelColor=14121F" alt="ESP-IDF 5.5.4"></a> <a href="references/components.md"><img src="https://img.shields.io/badge/LVGL-8.3.11-FF6FA3?style=for-the-badge&labelColor=14121F" alt="LVGL 8.3.11"></a> <a href="SKILL.md"><img src="https://img.shields.io/badge/Agent-Skill_%E5%B0%B1%E7%BB%AA-6FA8FF?style=for-the-badge&labelColor=14121F" alt="Agent Skill 就绪"></a> <a href="LICENSE"><img src="https://img.shields.io/badge/license-MIT-AA87FF?style=for-the-badge&labelColor=14121F" alt="MIT 许可"></a>

</div>

## 摘要

用你常用的 Agent 为 Sugarat ESP32-S3 360×360 圆形徽章开发。可以先找社区玩法、做同款、从基础模板原创，或者直接优化已有固件的续航。技能库收录 22 个玩法和 11 组可选组件。

<table align="center">
<tr>
<td align="center" width="25%"><img src="media/readme/gallery-watch.gif" width="180" alt="Watch 主题示例画面"><br><b>Watch 主题</b><br><sub>22 个示例画面</sub></td>
<td align="center" width="25%"><img src="media/readme/gallery-game.gif" width="180" alt="Game 主题示例画面"><br><b>Game 主题</b><br><sub>28 个示例画面</sub></td>
<td align="center" width="25%"><img src="media/readme/radio-cat-dj.gif" width="180" alt="Sugarat Radio 猫咪 DJ 皮肤"><br><b>Sugarat Radio</b><br><sub>完整玩法源码</sub></td>
<td align="center" width="25%"><img src="media/readme/radio-vinyl-pixel.gif" width="180" alt="Sugarat Radio 像素唱片皮肤"><br><b>13 套电台皮肤</b><br><sub>左右滑动切换</sub></td>
</tr>
</table>

## 目录

- [交给其他 Agent](#give-this-kit-to-an-agent)
- [本地使用源码](#use-the-sources-locally)
- [架构](#architecture)
- [组件](#components)
- [像素角色](#pixel-characters)
- [UI 主题](#ui-themes)
- [玩法源码](#source-plays)
- [资源和验证](#resources-and-verification)
- [发布](#publishing)

<img src="media/readme/stage-start.svg" width="100%" alt="第 01 关：开始">

<a id="give-this-kit-to-an-agent"></a>
## 交给其他 Agent

复制 [COPY_TO_AGENT.txt](COPY_TO_AGENT.txt) 并补充需求。Agent 读取同一提交的 [AGENTS.md](AGENTS.md) 和 [SKILL.md](SKILL.md)。新玩法先查社区。已有项目、明确原创或已选玩法时直接开发。例如“帮这个固件降低待机耗电，不能漏掉闹钟提醒”。详见[省电优化](references/power.md)。

可用 `python3 scripts/kit.py prompt --repo <repository-url> --ref <release-tag-or-commit> --task <application-request>` 为实际发布地址生成一句话。此命令只生成文字，不发布仓库，也不检查访问权限；产品的复制按钮可以直接复制其输出。

<a id="use-the-sources-locally"></a>
## 本地使用源码

使用 Python 3.9 或以上版本。按[按需获取指南](references/resources.md)建立独立的精简检出。以下示例先查社区，再在用户选择原创后初始化工程。

```sh
python3 scripts/kit.py find "番茄钟 pomodoro"
python3 scripts/kit.py components --id sugarat-ui-watch
python3 scripts/kit.py init --fetch --directory ../my-badge --name my_badge
```

这里仅获取基础模板。需要运动检测时运行 `python3 scripts/kit.py add --fetch --directory ../my-badge --components sugarat-imu`，再接入应用代码。完整离线副本先执行 `python3 scripts/kit.py check`，后续省略 `--fetch`。已有工程和自定义文件会保留。

编译前阅读 [开发说明](references/development.md) 和 [环境说明](references/environment.md)。辅助脚本不会安装 SDK、打开串口、烧录或创建私有备份。设备操作遵循 [部署说明](references/deployment.md) 和用户授权。

<img src="media/readme/stage-map.svg" width="100%" alt="第 02 关：世界地图">

<a id="architecture"></a>
## 架构

一次开发请求依次经过资源包的四个部分。入口文档告诉 Agent 先读什么、哪些操作需要授权。辅助脚本校验文件并复制源码。源码资源包含固件底座、组件、板卡资料和玩法。用户自己的工程由 Agent 接入应用、用 ESP-IDF 编译，并只在用户批准后写入设备。

```text
sugarat-hardware-kit/
├── COPY_TO_AGENT.txt      one-sentence Agent handoff
├── AGENTS.md, SKILL.md    Agent entry rules and workflow
├── references/            resources, power, hardware, environment, development, deployment, components, publishing
├── scripts/kit.py         find, check, export-play, components, init, add, plays, play-prompt, prompt
├── assets/
│   ├── templates/         ESP-IDF firmware foundation archive and its manifest
│   ├── starters/          Watch and Game application entry files
│   └── components/        11 source component bundles
├── boards/                board record, pins, partitions, sdkconfig defaults
├── plays/                 complete source plays, indexed by plays.json
├── media/readme/          README images
├── resources.lock.json    versions, dependencies, upstream verification limits
└── checksums.sha256       SHA-256 inventory of distributed files
```

<img src="media/readme/stage-shop.svg" width="100%" alt="第 03 关：道具商店">

<a id="components"></a>
## 组件

只选择所需功能，`init` 和 `add` 自动解析依赖。可直接使用 LVGL 自定义界面，或选用一种主题。接口和集成约束见[组件目录](references/components.md)。

<table>
<tr>
<td align="center" width="25%"><a href="assets/components/sugarat-ui-watch/components/sugarat_watch/README.zh.md"><img src="media/readme/item-sugarat-ui-watch.png" width="104" alt=""></a><br><b><code>sugarat-ui-watch</code></b><br><sub>Watch 风格 UI、中文字体和图标</sub></td>
<td align="center" width="25%"><a href="assets/components/sugarat-ui-game/components/sugarat_game/README.zh.md"><img src="media/readme/item-sugarat-ui-game.png" width="104" alt=""></a><br><b><code>sugarat-ui-game</code></b><br><sub>Game 像素风格 UI 和 RPG 控件</sub></td>
<td align="center" width="25%"><a href="assets/components/sugarat-pixel-characters/components/sugarat_pixel/README.zh.md"><img src="media/readme/item-sugarat-pixel-characters.png" width="104" alt=""></a><br><b><code>sugarat-pixel-characters</code></b><br><sub>20 个动画像素角色</sub></td>
<td align="center" width="25%"><a href="assets/components/sugarat-wifi-ui/components/sugarat_wifi_ui/README.zh.md"><img src="media/readme/item-sugarat-wifi-ui.png" width="104" alt=""></a><br><b><code>sugarat-wifi-ui</code></b><br><sub>启动器风格的圆屏 Wi-Fi 配网页面</sub></td>
</tr>
<tr>
<td align="center"><a href="assets/components/wifi-provisioning/components/sugarat_wifi/README.zh.md"><img src="media/readme/item-wifi-provisioning.png" width="104" alt=""></a><br><b><code>wifi-provisioning</code></b><br><sub>与启动器共享的 Wi-Fi 连接和热点配网</sub></td>
<td align="center"><a href="assets/components/sugarat-audio/components/sugarat_audio/README.zh.md"><img src="media/readme/item-sugarat-audio.png" width="104" alt=""></a><br><b><code>sugarat-audio</code></b><br><sub>麦克风、扬声器、PCM 和语音流</sub></td>
<td align="center"><a href="assets/components/sugarat-imu/components/sugarat_imu/README.zh.md"><img src="media/readme/item-sugarat-imu.png" width="104" alt=""></a><br><b><code>sugarat-imu</code></b><br><sub>QMI8658 运动传感器</sub></td>
</tr>
<tr>
<td align="center"><a href="assets/components/sugarat-battery/components/sugarat_battery/README.zh.md"><img src="media/readme/item-sugarat-battery.png" width="104" alt=""></a><br><b><code>sugarat-battery</code></b><br><sub>电池电压和估算电量</sub></td>
<td align="center"><a href="assets/components/sugarat-frame-stream/components/sugarat_frame/README.zh.md"><img src="media/readme/item-sugarat-frame-stream.png" width="104" alt=""></a><br><b><code>sugarat-frame-stream</code></b><br><sub>连续动画帧调度和面板直传</sub></td>
<td align="center"><a href="assets/components/https-client/components/sugarat_https/README.zh.md"><img src="media/readme/item-https-client.png" width="104" alt=""></a><br><b><code>https-client</code></b><br><sub>受限 HTTPS 请求与退避</sub></td>
<td align="center"><a href="assets/components/deotaland-agent-link/components/sugarat_agent_link/README.zh.md"><img src="media/readme/item-deotaland-agent-link.png" width="104" alt=""></a><br><b><code>deotaland-agent-link</code></b><br><sub>Deotaland 激活和实时语音；需用户产品配置</sub></td>
</tr>
</table>

<img src="media/readme/stage-heroes.svg" width="100%" alt="第 04 关：选择角色">

<a id="pixel-characters"></a>
## 像素角色

`sugarat-pixel-characters` 提供三大类 20 个角色：人物 5 个、动物 8 个、精灵 7 个。每个角色是 32×32 的 4 位像素图，有 8 种表情和一帧眨眼，由 `sp_avatar()` 按 1–10 倍放大并保持像素边缘清晰。Watch 和 Game 主题会把它作为依赖安装，用于吉祥物、陪伴角色、游戏主角和对话头像。

<p align="center"><img src="media/readme/character-select.gif" width="100%" alt="角色选择画面，依次展示 20 个角色及其表情"></p>

<p align="center"><img src="media/readme/pixel-roster.png" width="100%" alt="三大类像素角色库"></p>

<details>
<summary><b>每个角色的 8 种表情和眨眼帧</b></summary>
<br>
<img src="media/readme/pixel-moods.png" width="100%" alt="每个角色的 8 种表情和眨眼帧">
</details>

<img src="media/readme/stage-skins.svg" width="100%" alt="第 05 关：皮肤画廊">

<a id="ui-themes"></a>
## UI 主题

Watch 和 Game 主题的函数名、枚举、图标名和参数顺序相同，把 `sw_` 或 `sg_` 前缀互换即可切换画面风格。Watch 是 watchOS 风格，文字抗锯齿；Game 使用斜面像素框、1 位像素中文字体，以及对话框、背包、成就等 RPG 控件。每个主题都附带只用公开 API 构建的示例画廊，可复制最接近的画面作为应用起点。图片使用英文示例文字；随包的画廊示例使用中文字符串。

<table>
<tr>
<td align="center" width="50%"><img src="media/readme/gallery-watch.gif" width="240" alt="Watch 主题画廊"><br><b>Watch</b> · <code>sugarat_watch</code> · 22 个画面</td>
<td align="center" width="50%"><img src="media/readme/gallery-game.gif" width="240" alt="Game 主题画廊"><br><b>Game</b> · <code>sugarat_game</code> · 28 个画面</td>
</tr>
</table>

<details>
<summary><b>完整 Watch 和 Game 画廊（标注组件函数名）</b></summary>
<br>
<img src="media/readme/sheet-watch.png" width="100%" alt="Watch 主题画廊总览">
<img src="media/readme/sheet-game.png" width="100%" alt="Game 主题画廊总览">
</details>

<img src="media/readme/stage-quests.svg" width="100%" alt="第 06 关：任务板">

<a id="source-plays"></a>
## 玩法源码

玩法源码是可独立导出、修改的完整应用。Sugarat Radio 是一款网络电台：首次启动进入 Wi-Fi 配网，提供美国电台目录、16 个城市/州区域、睡眠定时，以及左右滑动切换的 13 套皮肤。下方图片为其皮肤和页面的主机端渲染。

<table>
<tr>
<td align="center"><img src="media/readme/radio-cat-dj.gif" width="170" alt="猫咪 DJ 皮肤"><br><sub>cat-dj</sub></td>
<td align="center"><img src="media/readme/radio-pixel-host.gif" width="170" alt="像素主播皮肤"><br><sub>pixel-host</sub></td>
<td align="center"><img src="media/readme/radio-vinyl-pixel.gif" width="170" alt="像素唱片皮肤"><br><sub>vinyl-pixel</sub></td>
<td align="center"><img src="media/readme/radio-rainy-shop.gif" width="170" alt="雨夜小店皮肤"><br><sub>rainy-shop</sub></td>
</tr>
<tr>
<td align="center"><img src="media/readme/radio-space-signal.gif" width="170" alt="太空信号皮肤"><br><sub>space-signal</sub></td>
<td align="center"><img src="media/readme/radio-garden-capybara.gif" width="170" alt="花园水豚皮肤"><br><sub>garden-capybara</sub></td>
<td align="center"><img src="media/readme/radio-seaside-sunset.gif" width="170" alt="海边日落皮肤"><br><sub>seaside-sunset</sub></td>
<td align="center"><img src="media/readme/radio-vinyl-night.gif" width="170" alt="夜色唱片皮肤"><br><sub>vinyl-night</sub></td>
</tr>
</table>

<p align="center"><img src="media/readme/radio-overview.png" width="100%" alt="Sugarat Radio 页面：Wi-Fi 配网、首页、设置、区域选择、猫咪 DJ 皮肤和错误状态"></p>

| 结果 | Sugarat Radio 0.1.1 |
| --- | --- |
| 桌面预览 | 通过 |
| 固件编译（ESP-IDF 5.5.4） | 通过 |
| 设备写入字节验证 | 通过 |
| 启动观察 | 通过 |
| 完整真机验收 | 尚未记录 |

[plays.json](plays.json) 列出稳定 ID、源码版本和社区发布链接。完整检出可用 `python3 scripts/kit.py export-play --id sugarat-radio --directory ../radio` 导出包含共享依赖的工程。

### 社区玩法源码

以所选社区版本的源码链接和附件为准。不同玩法的标签可以不同，历史附件与当前源码可能有差异。需要当前检出版本时参见[按需导出](references/resources.md)。

部分玩法使用 shared/components/ 或 assets/components/ 中的共享组件。导出会补齐依赖，并排除仅在仓库内使用的 kit-components.cmake。

| ID | 社区玩法 | 源码版本 | 社区版本 | 附件 |
| --- | --- | --- | --- | --- |
| `lz-3d` | lz Real-Time 3D Character | 1.0.0 | 1.0.0 | [lz-3d.tar.gz](https://github.com/deotamade/sugarat-hardware-kit/releases/download/v0.3.5/lz-3d.tar.gz) |
| `orbit-musicbox` | Orbit Music Box | 1.1.0 | 1.1.0 | [orbit-musicbox.tar.gz](https://github.com/deotamade/sugarat-hardware-kit/releases/download/v0.3.14/orbit-musicbox.tar.gz) |
| `pomodoro-alarm` | Pomodoro Alarm | 1.1.0 | 1.1.0 | [pomodoro-alarm.tar.gz](https://github.com/deotamade/sugarat-hardware-kit/releases/download/v0.3.5/pomodoro-alarm.tar.gz) |
| `squad-talk` | Squad Talk | 0.2.0 | 0.2.0 | [squad-talk.tar.gz](https://github.com/deotamade/sugarat-hardware-kit/releases/download/v0.3.10/squad-talk.tar.gz) |
| `sugarat-armor` | Armor Fly | 0.1.13 | 0.1.13 | [sugarat-armor.tar.gz](https://github.com/deotamade/sugarat-hardware-kit/releases/download/v0.3.14/sugarat-armor.tar.gz) |
| `sugarat-beat` | Sugarat Beat | 0.1.3 | 0.1.3 | [sugarat-beat.tar.gz](https://github.com/deotamade/sugarat-hardware-kit/releases/download/v0.3.5/sugarat-beat.tar.gz) |
| `sugarat-bird` | Pocket Bird | 0.1.0 | 0.1.0 | [sugarat-bird.tar.gz](https://github.com/deotamade/sugarat-hardware-kit/releases/download/v0.3.5/sugarat-bird.tar.gz) |
| `sugarat-card` | Sugarat Social Card | 0.1.8 | 0.1.8 | [sugarat-card.tar.gz](https://github.com/deotamade/sugarat-hardware-kit/releases/download/v0.3.19/sugarat-card.tar.gz) |
| `sugarat-cover` | Sugarat Cover | 0.2.3 | 0.2.3 | [sugarat-cover.tar.gz](https://github.com/deotamade/sugarat-hardware-kit/releases/download/v0.3.14/sugarat-cover.tar.gz) |
| `sugarat-fluid` | Magic Bottle | 0.2.1 | 0.2.1 | [sugarat-fluid.tar.gz](https://github.com/deotamade/sugarat-hardware-kit/releases/download/v0.3.5/sugarat-fluid.tar.gz) |
| `sugarat-hamster` | Hamster Wheel | 1.0.0 | 1.0.0 | [sugarat-hamster.tar.gz](https://github.com/deotamade/sugarat-hardware-kit/releases/download/v0.3.6/sugarat-hamster.tar.gz) |
| `sugarat-helm` | Open Water | 1.4.1 | 1.4.1 | [sugarat-helm.tar.gz](https://github.com/deotamade/sugarat-hardware-kit/releases/download/v0.3.14/sugarat-helm.tar.gz) |
| `sugarat-lunch` | Lunch Shuffle | 0.1.6 | 0.1.6 | [sugarat-lunch.tar.gz](https://github.com/deotamade/sugarat-hardware-kit/releases/download/v0.3.5/sugarat-lunch.tar.gz) |
| `sugarat-pet` | Pocket Companion | 0.2.2 | 0.1.0 | [sugarat-pet.tar.gz](https://github.com/deotamade/sugarat-hardware-kit/releases/download/v0.3.5/sugarat-pet.tar.gz) |
| `sugarat-race` | Round Race | 0.2.1 | 0.2.1 | [sugarat-race.tar.gz](https://github.com/deotamade/sugarat-hardware-kit/releases/download/v0.3.14/sugarat-race.tar.gz) |
| `sugarat-radio` | Sugarat Radio | 0.1.3 | 0.1.2 | [sugarat-radio.tar.gz](https://github.com/deotamade/sugarat-hardware-kit/releases/download/v0.3.17/sugarat-radio.tar.gz) |
| `sugarat-recorder` | Sugarat Voice Recorder | 0.1.4 | 0.1.4 | [sugarat-recorder.tar.gz](https://github.com/deotamade/sugarat-hardware-kit/releases/download/v0.3.5/sugarat-recorder.tar.gz) |
| `sugarat-star-drop` | Star Drop | 0.1.1 | 0.1.1 | [sugarat-star-drop.tar.gz](https://github.com/deotamade/sugarat-hardware-kit/releases/download/v0.3.18/sugarat-star-drop.tar.gz) |
| `sugarat-wolf` | Wolf Companion | 1.1.0 | 1.1.0 | [sugarat-wolf.tar.gz](https://github.com/deotamade/sugarat-hardware-kit/releases/download/v0.3.7/sugarat-wolf.tar.gz) |
| `sugarat-zodiac` | Zodiac Ring | 0.1.1 | 0.1.1 | [sugarat-zodiac.tar.gz](https://github.com/deotamade/sugarat-hardware-kit/releases/download/v0.3.11/sugarat-zodiac.tar.gz) |
| `threejs-badge` | threejs.paris Conf Buddy | 0.1.0 | 0.1.0 | [threejs-badge.tar.gz](https://github.com/deotamade/sugarat-hardware-kit/releases/download/v0.3.14/threejs-badge.tar.gz) |
| `vinyl-disc` | Vinyl Disc | 1.0.6 | 1.0.6 | [vinyl-disc.tar.gz](https://github.com/deotamade/sugarat-hardware-kit/releases/download/v0.3.14/vinyl-disc.tar.gz) |

修改玩法前分别核对源码版本与社区版本。

<img src="media/readme/stage-save.svg" width="100%" alt="第 07 关：存档点">

<a id="resources-and-verification"></a>
## 资源和验证

[resources.lock.json](resources.lock.json) 记录版本、依赖、集成方法和上游验证范围。[checksums.sha256](checksums.sha256) 覆盖分发文件。原始模板压缩包及逐文件清单完整保留。[硬件资料](references/hardware.md) 说明文档参数；[组件目录](references/components.md) 指向包内源码和示例。[NOTICE.md](NOTICE.md) 说明许可归属。

编译、写入字节验证、启动和真机验收分别记录。历史验收只属于记录中的应用和设备，每次新集成都需要验证。本包不包含预编译固件、设备备份、凭据、完整 SDK 或 Sugarat 原生预览运行时。本地验证结果和其余平台检查范围见 [VALIDATION.md](VALIDATION.md)。

<img src="media/readme/stage-guild.svg" width="100%" alt="第 08 关：公会大厅">

<a id="publishing"></a>
## 发布

发布前请按[发布说明](references/publishing.md)验证。[历史版本](https://github.com/deotamade/sugarat-hardware-kit/releases)保留原文件。把完成的作品发布到玩法社区时，按[作品发布规范](references/publish-play.md)操作，支持桌面端确认卡片与外部 Agent 的 `scripts/publish.py`。

## 开发备注

无。
