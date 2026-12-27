# Sugarat · 玩法源码维护

[开发技能与组件](https://github.com/deotamade/sugarat-hardware-kit/tree/main) · [源码索引](plays.json)

本分支保存 22 个玩法的维护源码与共享依赖。常规原创开发不需要此分支。社区做同款优先使用用户选定版本的独立 Release 源码包。维护版可能领先或落后于线上版本，不得自动替换用户选定的版本。

## 单独导出维护版

在工程外新建精简检出，指定一个玩法 ID。脚本只展开该目录及 play.json 列出的依赖。输出目录须不存在。

```sh
git clone --branch play-sources --single-branch --filter=blob:none --depth=1 --sparse https://github.com/deotamade/sugarat-hardware-kit.git sugarat-sources
cd sugarat-sources
git sparse-checkout add scripts
python3 scripts/export.py sugarat-bird --directory ../bird
```

## 版本索引

下表的附件来自迁移时的社区索引。以实际社区条目和压缩包内清单核对版本。请保留每个工程与组件中的 LICENSE、NOTICE 及第三方声明，根目录许可仅适用于辅助脚本和说明。

| 玩法 | 维护源码 | 社区记录 | 源码附件 |
| --- | --- | --- | --- |
| [lz-3d](plays/lz-3d) | 1.0.0 | 1.0.0 | [单个源码包](https://github.com/deotamade/sugarat-hardware-kit/releases/download/v0.3.5/lz-3d.tar.gz) |
| [orbit-musicbox](plays/orbit-musicbox) | 1.1.0 | 1.1.0 | [单个源码包](https://github.com/deotamade/sugarat-hardware-kit/releases/download/v0.3.14/orbit-musicbox.tar.gz) |
| [pomodoro-alarm](plays/pomodoro-alarm) | 1.1.0 | 1.1.0 | [单个源码包](https://github.com/deotamade/sugarat-hardware-kit/releases/download/v0.3.5/pomodoro-alarm.tar.gz) |
| [squad-talk](plays/squad-talk) | 0.2.0 | 0.2.0 | [单个源码包](https://github.com/deotamade/sugarat-hardware-kit/releases/download/v0.3.10/squad-talk.tar.gz) |
| [sugarat-armor](plays/sugarat-armor) | 0.1.13 | 0.1.13 | [单个源码包](https://github.com/deotamade/sugarat-hardware-kit/releases/download/v0.3.14/sugarat-armor.tar.gz) |
| [sugarat-beat](plays/sugarat-beat) | 0.1.3 | 0.1.3 | [单个源码包](https://github.com/deotamade/sugarat-hardware-kit/releases/download/v0.3.5/sugarat-beat.tar.gz) |
| [sugarat-bird](plays/sugarat-bird) | 0.1.0 | 0.1.0 | [单个源码包](https://github.com/deotamade/sugarat-hardware-kit/releases/download/v0.3.5/sugarat-bird.tar.gz) |
| [sugarat-card](plays/sugarat-card) | 0.1.8 | 0.1.8 | [单个源码包](https://github.com/deotamade/sugarat-hardware-kit/releases/download/v0.3.19/sugarat-card.tar.gz) |
| [sugarat-cover](plays/sugarat-cover) | 0.2.3 | 0.2.3 | [单个源码包](https://github.com/deotamade/sugarat-hardware-kit/releases/download/v0.3.14/sugarat-cover.tar.gz) |
| [sugarat-fluid](plays/sugarat-fluid) | 0.2.1 | 0.2.1 | [单个源码包](https://github.com/deotamade/sugarat-hardware-kit/releases/download/v0.3.5/sugarat-fluid.tar.gz) |
| [sugarat-hamster](plays/sugarat-hamster) | 1.0.0 | 1.0.0 | [单个源码包](https://github.com/deotamade/sugarat-hardware-kit/releases/download/v0.3.6/sugarat-hamster.tar.gz) |
| [sugarat-helm](plays/sugarat-helm) | 1.4.1 | 1.4.1 | [单个源码包](https://github.com/deotamade/sugarat-hardware-kit/releases/download/v0.3.14/sugarat-helm.tar.gz) |
| [sugarat-lunch](plays/sugarat-lunch) | 0.1.6 | 0.1.6 | [单个源码包](https://github.com/deotamade/sugarat-hardware-kit/releases/download/v0.3.5/sugarat-lunch.tar.gz) |
| [sugarat-pet](plays/sugarat-pet) | 0.2.2 | 0.1.0 | [单个源码包](https://github.com/deotamade/sugarat-hardware-kit/releases/download/v0.3.5/sugarat-pet.tar.gz) |
| [sugarat-race](plays/sugarat-race) | 0.2.1 | 0.2.1 | [单个源码包](https://github.com/deotamade/sugarat-hardware-kit/releases/download/v0.3.14/sugarat-race.tar.gz) |
| [sugarat-radio](plays/sugarat-radio) | 0.1.3 | 0.1.2 | [单个源码包](https://github.com/deotamade/sugarat-hardware-kit/releases/download/v0.3.17/sugarat-radio.tar.gz) |
| [sugarat-recorder](plays/sugarat-recorder) | 0.1.4 | 0.1.4 | [单个源码包](https://github.com/deotamade/sugarat-hardware-kit/releases/download/v0.3.5/sugarat-recorder.tar.gz) |
| [sugarat-star-drop](plays/sugarat-star-drop) | 0.1.1 | 0.1.1 | [单个源码包](https://github.com/deotamade/sugarat-hardware-kit/releases/download/v0.3.18/sugarat-star-drop.tar.gz) |
| [sugarat-wolf](plays/sugarat-wolf) | 1.1.0 | 1.1.0 | [单个源码包](https://github.com/deotamade/sugarat-hardware-kit/releases/download/v0.3.7/sugarat-wolf.tar.gz) |
| [sugarat-zodiac](plays/sugarat-zodiac) | 0.1.1 | 0.1.1 | [单个源码包](https://github.com/deotamade/sugarat-hardware-kit/releases/download/v0.3.11/sugarat-zodiac.tar.gz) |
| [threejs-badge](plays/threejs-badge) | 0.1.0 | 0.1.0 | [单个源码包](https://github.com/deotamade/sugarat-hardware-kit/releases/download/v0.3.14/threejs-badge.tar.gz) |
| [vinyl-disc](plays/vinyl-disc) | 1.0.6 | 1.0.6 | [单个源码包](https://github.com/deotamade/sugarat-hardware-kit/releases/download/v0.3.14/vinyl-disc.tar.gz) |
