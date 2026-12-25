---
description: "Develop Sugarat round-badge firmware with standalone hardware records, source templates, UI themes and an Agent skill."
---

<div align="center">

<img src="media/readme/title.svg" width="100%" alt="Sugarat title screen with 20 pixel characters walking under a night sky">

# Sugarat Hardware Kit

English | [中文](README.zh.md)

<a href="boards/sugarat-esp32s3-round.json"><img src="https://img.shields.io/badge/ESP32--S3-360%C3%97360_round-6FE3C1?style=for-the-badge&labelColor=14121F" alt="ESP32-S3 360×360 round"></a> <a href="references/environment.md"><img src="https://img.shields.io/badge/ESP--IDF-5.5.4-FFD24A?style=for-the-badge&labelColor=14121F" alt="ESP-IDF 5.5.4"></a> <a href="references/components.md"><img src="https://img.shields.io/badge/LVGL-8.3.11-FF6FA3?style=for-the-badge&labelColor=14121F" alt="LVGL 8.3.11"></a> <a href="SKILL.md"><img src="https://img.shields.io/badge/Agent-skill_ready-6FA8FF?style=for-the-badge&labelColor=14121F" alt="Agent skill ready"></a> <a href="LICENSE"><img src="https://img.shields.io/badge/license-MIT-AA87FF?style=for-the-badge&labelColor=14121F" alt="MIT license"></a>

</div>

## Summary

Develop for the Sugarat ESP32-S3 360×360 round badge with your preferred Agent. Search the community, remix one published play, start with a minimal ESP-IDF foundation or improve battery life in your own firmware. The kit lists 22 source plays and 11 optional components.

<table align="center">
<tr>
<td align="center" width="25%"><img src="media/readme/gallery-watch.gif" width="180" alt="Watch theme gallery screens"><br><b>Watch theme</b><br><sub>22 gallery screens</sub></td>
<td align="center" width="25%"><img src="media/readme/gallery-game.gif" width="180" alt="Game theme gallery screens"><br><b>Game theme</b><br><sub>28 gallery screens</sub></td>
<td align="center" width="25%"><img src="media/readme/radio-cat-dj.gif" width="180" alt="Sugarat Radio cat DJ skin"><br><b>Sugarat Radio</b><br><sub>complete source play</sub></td>
<td align="center" width="25%"><img src="media/readme/radio-vinyl-pixel.gif" width="180" alt="Sugarat Radio vinyl pixel skin"><br><b>13 radio skins</b><br><sub>swipe to switch</sub></td>
</tr>
</table>

## Contents

- [Give this kit to an Agent](#give-this-kit-to-an-agent)
- [Use the sources locally](#use-the-sources-locally)
- [Architecture](#architecture)
- [Components](#components)
- [Pixel characters](#pixel-characters)
- [UI themes](#ui-themes)
- [Source plays](#source-plays)
- [Resources and verification](#resources-and-verification)
- [Publishing](#publishing)

<img src="media/readme/stage-start.svg" width="100%" alt="Stage 01: Start">

<a id="give-this-kit-to-an-agent"></a>
## Give this kit to an Agent

Send [COPY_TO_AGENT.txt](COPY_TO_AGENT.txt) with your request. The Agent reads [AGENTS.md](AGENTS.md) and [SKILL.md](SKILL.md) at one commit. New play requests start with a community search. Existing projects, explicit originals and chosen plays skip recommendations. For example, ask “Reduce standby drain in this firmware without interrupting the alarm.” See [power optimization](references/power.md).

Generate the sentence for an actual publication destination with `python3 scripts/kit.py prompt --repo <repository-url> --ref <release-tag-or-commit> --task <application-request>`. This command formats text; it does not publish or check repository access. The output can be copied by a product clipboard action.

<a id="use-the-sources-locally"></a>
## Use the sources locally

Use Python 3.9+. For [on-demand downloads](references/resources.md), use a dedicated sparse checkout. Example for an original project after choosing to start from scratch:

```sh
python3 scripts/kit.py find "番茄钟 pomodoro"
python3 scripts/kit.py components --id sugarat-ui-watch
python3 scripts/kit.py init --fetch --directory ../my-badge --name my_badge
```

Only the template is needed here. To add motion sensing, run `python3 scripts/kit.py add --fetch --directory ../my-badge --components sugarat-imu`. Wire it into the application explicitly. For a complete offline checkout, run `python3 scripts/kit.py check` and omit `--fetch`. Existing projects and customized files are preserved.

Read [development](references/development.md) and [environment](references/environment.md) before compiling. The helper never installs SDKs, opens a port, flashes, or creates a private backup. Device work follows [deployment](references/deployment.md) and the user's authorization.

<img src="media/readme/stage-map.svg" width="100%" alt="Stage 02: World map">

<a id="architecture"></a>
## Architecture

A request passes through four parts of the kit. Entry documents tell the Agent what to read and what needs authorization. The helper verifies files and copies sources. Source resources hold the firmware foundation, components, board records and plays. The user's own project is where the Agent wires the application, builds it with ESP-IDF and, only after approval, writes it to the device.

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

<img src="media/readme/stage-shop.svg" width="100%" alt="Stage 03: Item shop">

<a id="components"></a>
## Components

Choose only the features you need. `init` and `add` resolve dependencies. Use custom LVGL screens or one of the two optional themes. See the [component catalog](references/components.md) for interfaces and integration constraints.

<table>
<tr>
<td align="center" width="25%"><a href="assets/components/sugarat-ui-watch/components/sugarat_watch/README.md"><img src="media/readme/item-sugarat-ui-watch.png" width="104" alt=""></a><br><b><code>sugarat-ui-watch</code></b><br><sub>Watch-style UI, Chinese fonts and icons</sub></td>
<td align="center" width="25%"><a href="assets/components/sugarat-ui-game/components/sugarat_game/README.md"><img src="media/readme/item-sugarat-ui-game.png" width="104" alt=""></a><br><b><code>sugarat-ui-game</code></b><br><sub>Game pixel UI and RPG controls</sub></td>
<td align="center" width="25%"><a href="assets/components/sugarat-pixel-characters/components/sugarat_pixel/README.md"><img src="media/readme/item-sugarat-pixel-characters.png" width="104" alt=""></a><br><b><code>sugarat-pixel-characters</code></b><br><sub>20 animated pixel characters</sub></td>
<td align="center" width="25%"><a href="assets/components/sugarat-wifi-ui/components/sugarat_wifi_ui/README.md"><img src="media/readme/item-sugarat-wifi-ui.png" width="104" alt=""></a><br><b><code>sugarat-wifi-ui</code></b><br><sub>Launcher-style round-screen Wi-Fi setup</sub></td>
</tr>
<tr>
<td align="center"><a href="assets/components/wifi-provisioning/components/sugarat_wifi/README.md"><img src="media/readme/item-wifi-provisioning.png" width="104" alt=""></a><br><b><code>wifi-provisioning</code></b><br><sub>Wi-Fi shared with the launcher, plus hotspot setup</sub></td>
<td align="center"><a href="assets/components/sugarat-audio/components/sugarat_audio/README.md"><img src="media/readme/item-sugarat-audio.png" width="104" alt=""></a><br><b><code>sugarat-audio</code></b><br><sub>Microphone, speaker, PCM and voice streams</sub></td>
<td align="center"><a href="assets/components/sugarat-imu/components/sugarat_imu/README.md"><img src="media/readme/item-sugarat-imu.png" width="104" alt=""></a><br><b><code>sugarat-imu</code></b><br><sub>QMI8658 motion sensor</sub></td>
</tr>
<tr>
<td align="center"><a href="assets/components/sugarat-battery/components/sugarat_battery/README.md"><img src="media/readme/item-sugarat-battery.png" width="104" alt=""></a><br><b><code>sugarat-battery</code></b><br><sub>Battery voltage and estimated level</sub></td>
<td align="center"><a href="assets/components/sugarat-frame-stream/components/sugarat_frame/README.md"><img src="media/readme/item-sugarat-frame-stream.png" width="104" alt=""></a><br><b><code>sugarat-frame-stream</code></b><br><sub>Animation frame scheduling and direct panel writes</sub></td>
<td align="center"><a href="assets/components/https-client/components/sugarat_https/README.md"><img src="media/readme/item-https-client.png" width="104" alt=""></a><br><b><code>https-client</code></b><br><sub>Bounded HTTPS requests with backoff</sub></td>
<td align="center"><a href="assets/components/deotaland-agent-link/components/sugarat_agent_link/README.md"><img src="media/readme/item-deotaland-agent-link.png" width="104" alt=""></a><br><b><code>deotaland-agent-link</code></b><br><sub>Deotaland activation and realtime voice; needs product configuration</sub></td>
</tr>
</table>

<img src="media/readme/stage-heroes.svg" width="100%" alt="Stage 04: Hero select">

<a id="pixel-characters"></a>
## Pixel characters

`sugarat-pixel-characters` draws 20 characters in three families: 5 people, 8 animals and 7 fantasy characters. Each is a 32×32 4-bit sprite with 8 moods and a blink frame, scaled 1–10× with crisp edges by `sp_avatar()`. The Watch and Game themes install it as a dependency for mascots, companions, heroes and dialog portraits.

<p align="center"><img src="media/readme/character-select.gif" width="100%" alt="Character select screen cycling through all 20 characters and their moods"></p>

<p align="center"><img src="media/readme/pixel-roster.png" width="100%" alt="Pixel character roster in three families"></p>

<details>
<summary><b>All 8 moods and the blink frame for every character</b></summary>
<br>
<img src="media/readme/pixel-moods.png" width="100%" alt="Every character in 8 moods plus blink">
</details>

<img src="media/readme/stage-skins.svg" width="100%" alt="Stage 05: Skin gallery">

<a id="ui-themes"></a>
## UI themes

The Watch and Game themes share function names, enums, icon names and argument order, so a screen switches style by renaming its `sw_` or `sg_` prefix. Watch has a watchOS look with anti-aliased text; Game uses beveled pixel boxes, 1-bit pixel Chinese text and RPG components such as dialogs, inventory and achievements. Each theme ships a gallery example built only from its public API; copy the closest screen as an application starting point. The images use English sample text; the shipped gallery examples use Chinese strings.

<table>
<tr>
<td align="center" width="50%"><img src="media/readme/gallery-watch.gif" width="240" alt="Watch theme gallery"><br><b>Watch</b> · <code>sugarat_watch</code> · 22 screens</td>
<td align="center" width="50%"><img src="media/readme/gallery-game.gif" width="240" alt="Game theme gallery"><br><b>Game</b> · <code>sugarat_game</code> · 28 screens</td>
</tr>
</table>

<details>
<summary><b>Full Watch and Game galleries, labeled by component function</b></summary>
<br>
<img src="media/readme/sheet-watch.png" width="100%" alt="Watch theme gallery sheet">
<img src="media/readme/sheet-game.png" width="100%" alt="Game theme gallery sheet">
</details>

<img src="media/readme/stage-quests.svg" width="100%" alt="Stage 06: Quest board">

<a id="source-plays"></a>
## Source plays

A source play is a complete application you can export and modify. Sugarat Radio is an Internet radio: Wi-Fi setup on first start, US station directory, 16 regional markets, sleep timer, and 13 skins switched by swiping left or right. The images below are host renders of its skins and pages.

<table>
<tr>
<td align="center"><img src="media/readme/radio-cat-dj.gif" width="170" alt="Cat DJ skin"><br><sub>cat-dj</sub></td>
<td align="center"><img src="media/readme/radio-pixel-host.gif" width="170" alt="Pixel host skin"><br><sub>pixel-host</sub></td>
<td align="center"><img src="media/readme/radio-vinyl-pixel.gif" width="170" alt="Vinyl pixel skin"><br><sub>vinyl-pixel</sub></td>
<td align="center"><img src="media/readme/radio-rainy-shop.gif" width="170" alt="Rainy shop skin"><br><sub>rainy-shop</sub></td>
</tr>
<tr>
<td align="center"><img src="media/readme/radio-space-signal.gif" width="170" alt="Space signal skin"><br><sub>space-signal</sub></td>
<td align="center"><img src="media/readme/radio-garden-capybara.gif" width="170" alt="Garden capybara skin"><br><sub>garden-capybara</sub></td>
<td align="center"><img src="media/readme/radio-seaside-sunset.gif" width="170" alt="Seaside sunset skin"><br><sub>seaside-sunset</sub></td>
<td align="center"><img src="media/readme/radio-vinyl-night.gif" width="170" alt="Vinyl night skin"><br><sub>vinyl-night</sub></td>
</tr>
</table>

<p align="center"><img src="media/readme/radio-overview.png" width="100%" alt="Sugarat Radio pages: Wi-Fi setup, home, settings, region picker, cat DJ skin and an error state"></p>

| Result | Sugarat Radio 0.1.1 |
| --- | --- |
| Desktop preview | Passed |
| Firmware build (ESP-IDF 5.5.4) | Passed |
| Written bytes verified on a device | Passed |
| Startup observed | Passed |
| Full device acceptance | Not yet recorded |

[plays.json](plays.json) lists stable IDs, source versions and community release links. For a complete checkout, use `python3 scripts/kit.py export-play --id sugarat-radio --directory ../radio` to include shared dependencies.

### Community play sources

Use the selected community version’s source URL and attachment. Tags differ between plays. A published archive can differ from the working tree. For the checked-out source instead, see [on-demand export](references/resources.md).

Some plays use shared components from `shared/components/` or `assets/components/`. Export resolves them and omits the repository-only kit-components.cmake.

| ID | Community play | Source version | Community version | Attachment |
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

Check the source and community versions separately before modifying a play.

<img src="media/readme/stage-save.svg" width="100%" alt="Stage 07: Save point">

<a id="resources-and-verification"></a>
## Resources and verification

[resources.lock.json](resources.lock.json) records versions, dependencies, integration notes and upstream verification limits. [checksums.sha256](checksums.sha256) covers distributed files. The original template archive and its per-source manifest remain intact. [Hardware records](references/hardware.md) describe documented specifications; [components](references/components.md) routes to included sources and examples. [NOTICE.md](NOTICE.md) identifies license owners.

Compilation, written-byte verification, startup and physical acceptance are separate results. Historical acceptance belongs to the recorded application and device; every new integration needs its own checks. This kit includes no prebuilt firmware, device backups, credentials, full SDK, or Sugarat native-preview runtime. Local validation results and remaining platform checks are recorded in [VALIDATION.md](VALIDATION.md).

<img src="media/readme/stage-guild.svg" width="100%" alt="Stage 08: Guild hall">

<a id="publishing"></a>
## Publishing

See [publishing](references/publishing.md) for release verification. Existing [releases](https://github.com/deotamade/sugarat-hardware-kit/releases) keep their original files. To publish a finished play from the desktop Agent or another Agent with a Sugarat account, follow [publish-play](references/publish-play.md).

## Dev Note

None.
