# 本地验证范围

## 社区检索与按需安装

本地 Git 稀疏检出测试覆盖只读索引搜索、空白模板、按需添加主题和传递依赖、单玩法独立导出及校验失败时拒绝写入。番茄闹钟将计时逻辑和英文文案保留在应用内，移除旧案例包后从独立导出目录用 ESP-IDF 5.5.4 编译通过，应用镜像 1460736 字节。没有测量设备电流或续航。

## 基础模板修订版 2

2026-12-25，macOS arm64 上用 `scripts/kit.py init` 创建空白项目 v3_probe，ESP-IDF 5.5.4 构建通过，应用镜像 722288 字节。`python3 tools/check_build.py build v3_probe 1.0.0` 通过镜像、链接、32 位 Flash 映射和退出模拟检查。未烧录，未验证真机启动、返回或数据保留。

## 玩法退出模拟

在可信检出中运行 `python3 -B scripts/check_play_exits.py`。脚本按 plays.json 逐个导出独立工程，用模板内的主机 C 测试编译各工程实际包含的启动器退出函数。2026-12-25 的 22 个工程均通过 V3 A/B、旧版 factory、独立运行和异常布局模拟。模拟未覆盖应用侧按键绑定、有效 Flash 映射、完整固件编译或设备行为。发布前逐个检查构建与真机结果，历史 Release 附件不随源码更新。

## 22 个社区玩法高地址 Flash 配置验证

2026-12-25，macOS arm64，ESP-IDF 5.5.4、Python 3.11。按 plays.json 的 22 个 ID，在 `plays/<id>/sdkconfig.defaults` 各追加 `CONFIG_IDF_EXPERIMENTAL_FEATURES=y` 和 `CONFIG_BOOTLOADER_CACHE_32BIT_ADDR_QUAD_FLASH=y`。仓库内各玩法没有预置 `sdkconfig` 覆盖默认值。`sugarat-radio/version.txt` 由 0.1.2 更正为 0.1.3，与 `play.json`、`CMakeLists.txt` 和本地参考一致；该工程的实际项目版本取自 `version.txt`。产品 ID、应用逻辑、素材、版本和许可证保持原样。

`python3 scripts/kit.py check` 校验 3323 个文件通过；`python3 -B -m unittest discover -s scripts -p 'test_*.py'` 14 项通过；`python3 -B scripts/check_play_exits.py` 的 22 个工程退出模拟通过。先用 `python3 scripts/kit.py init` 创建基准工程，再逐个用 `python3 scripts/kit.py export-play` 导出到仓库外全新目录执行 `idf.py build`，并用基准工程的 `tools/check_build.py` 核对项目名、版本、生效的 `config/sdkconfig.h`、镜像头、镜像版本与项目名、`sc_boot`/`SDGOODS_LAUNCHER` 字符串、链接来源与退出模拟。22 项构建和检查均为 PASS：V3 A/B、旧 factory、独立运行和异常布局模拟通过，`v3_managed_app`、`sdgoods_return_to_launcher`、`sdgoods_device_is_managed_app`、`sdgoods_cc_open`、`sdgoods_ui_power_short`、`sdgoods_multi_app_exit_to_launcher` 均已链接。

对照本地 `firmware-plays/stage1`：15 个同名工程存在，7 个（lz-3d、orbit-musicbox、pomodoro-alarm、sugarat-hamster、sugarat-helm、sugarat-wolf、vinyl-disc）本地未找到。本地 sugarat-card 与 sugarat-star-drop 的实际配置仍未启用两项宏，本仓库按 V3 要求补齐；sugarat-recorder 对照本地 `tools/prepare.py` 的同两项配置追加逻辑，直接写入本仓库的 `sdkconfig.defaults`；sugarat-armor 保持共享组件构建，未引入本地构建期下载和 staging 脚本；sugarat-star-drop 的独立启动器三文件与共享启动器一致。自定义退出路径（card/pet 的返回启动器包装、star-drop 的长按退出与短按控制中心、radio 的禁用短按钩子）与本地参考一致，未发现阻塞性冲突。

| 玩法 ID | 版本 | 项目名 | 镜像字节 | SHA-256 | 本地参考版本 |
|---|---|---|---|---|---|
| lz-3d | 1.0.0 | lz_3d | 2885232 | `78353a61ec20d37e57af880a1ac889af66c9de5b727af33ca7e4d911a7ca64a7` | 未找到 |
| orbit-musicbox | 1.1.0 | orbit_musicbox | 787504 | `0bcd88daddfe82bd6220107cd2c4ab343764476f0da224dd339618f89098c250` | 未找到 |
| pomodoro-alarm | 1.1.0 | pomodoro_alarm | 1460736 | `b77bf793daab35e3af90fc9895e14758a4db7c55bd74e4f9a167aa9f24780e64` | 未找到 |
| squad-talk | 0.2.0 | squad_talk | 1285296 | `303b7b8b3e8cae21cc722898d3a1a8b64f0d2dd3bd3fda2e1ef707a77d01a0b6` | 0.2.1 |
| sugarat-armor | 0.1.13 | sugarat_armor | 1705360 | `6f4508ef29fbd00f3b48c4c1c3561a11051654f1ad48ea59768e90d96db50e34` | 0.1.14 |
| sugarat-beat | 0.1.3 | sugarat_beat | 1961296 | `32b880b9f17bfad216473d1bce15756597a0f70017aada5aca1e9d9cd3e11133` | 0.1.4 |
| sugarat-bird | 0.1.0 | sugarat_bird | 882464 | `58ca8a10920bdd26135a4187280a528280f1252793fa0730c9fedd087276a17b` | 0.1.1 |
| sugarat-card | 0.1.8 | sugarat_card | 2610384 | `5f19a7d155e811bd4ecba867d5f50554106e56a3edb3ab91153ce50123e17eae` | 0.1.8 |
| sugarat-cover | 0.2.3 | sugarat_cover | 2091104 | `561e99f9e31779fb068ddea21a50492b48d80a8673bf331b815a44f467080a06` | 0.2.5 |
| sugarat-fluid | 0.2.1 | sugarat_fluid | 1918608 | `b6076d2b189057892de7c7f8a363be1ac72635aa06c07225dfa32761c38a0626` | 0.2.2 |
| sugarat-hamster | 1.0.0 | sugarat_hamster | 1386272 | `814bc58537d2c14bc4a72304b51f43d25e4213ace4d7f60bb90ab61db12a0d37` | 未找到 |
| sugarat-helm | 1.4.1 | sugarat_helm | 2011040 | `f9635e5de89534f7a7801072387f40fac8d24ae875322861e8e804e6b670059a` | 未找到 |
| sugarat-lunch | 0.1.6 | sugarat_lunch | 1758656 | `39dba961e0564da2fc0935431340220b4a4098198a7cf22eb03d63162c0ac751` | 0.1.7 |
| sugarat-pet | 0.2.2 | sugarat_pet | 2919648 | `8264d8ee477a16681256ef22e63b3e9620d7aed64e62bdf0b83c7def795867b7` | 0.2.3 |
| sugarat-race | 0.2.1 | sugarat_race | 1859104 | `23379c712f99e945356fc9461f726744d95d12896f75cfb40be1994400cecb61` | 0.2.2 |
| sugarat-radio | 0.1.3 | sugarat_radio | 3219568 | `b5ec7d81dddc4a913fadf46d84b5529ca145aa83e3f0d54314f5b7ec869e5bf5` | 0.1.3 |
| sugarat-recorder | 0.1.4 | sugarat_recorder | 975008 | `9f19d2f53e1148b459688a0ea1fe474b094e7f06cad896080a1a3f9ecd4f6d5d` | 0.1.7 |
| sugarat-star-drop | 0.1.1 | sugarat_star_drop | 730320 | `7f510c46de68939b08adf56cc4a60ab5ed79e497b28a4a7d939bfadb15ad5d6e` | 0.1.1 |
| sugarat-wolf | 1.1.0 | sugarat_wolf | 5545824 | `95119dbbe4aa4ea57f87385d407c0c1ebbe8c712eb935b40a21f39d783fb6590` | 未找到 |
| sugarat-zodiac | 0.1.1 | sugarat_zodiac | 1111776 | `63d52899649010f784cd9764c5ff0b743cf99fa5cb7a9af0921e041efc44918a` | 0.1.2 |
| threejs-badge | 0.1.0 | threejs_badge | 2114080 | `8bbe40660e1520480b6b3f71bc558198278130101e900dc4fc06e36e50b42a2c` | 0.1.1 |
| vinyl-disc | 1.0.6 | vinyl_disc | 2056048 | `2abf627f92ef7d433d69afcf0762373e39fd13e40d32cf9a2e5e4ac0dd4d68c2` | 未找到 |

旧 Release 附件不会随源码更新；本次修改的 22 个玩法的既有附件仍缺少新配置，更新发布时需重新打包并核对新版本号。未执行烧录或真机验收，控制中心实体按键、返回启动器、外设和功耗表现均待真机确认。

## 早期模板验证记录

验证日期：2026-11-09。运行平台：macOS arm64；固件使用已有的 ESP-IDF 5.5.4、Python 3.12 环境。完整资源包复制到父仓库之外的独立临时目录，再创建两个全新固件工程；编译没有读取父仓库的模板、组件或应用源码。SDK 和工具链仍作为外部环境使用。

## 本资源包

| 检查 | 结果 |
| --- | --- |
| `python3 scripts/kit.py check` | 校验分发文件 SHA-256、模板压缩包及其全部 486 个源码成员 |
| `python3 -B -m unittest discover -s scripts -p 'test_*.py'` | 8 项通过；包含依赖安装、已有文件保留、冲突时不写入、重复安装、主题兼容、符号链接拒绝、资源篡改拒绝和路径越界拒绝 |
| 两个独立 Python 测试进程 | 各使用私有临时目录，均通过，无共享工程或设备访问 |
| Skill 格式 | skill-creator 的 `quick_validate.py` 通过；校验器使用已有环境中的 PyYAML，资源包辅助脚本不依赖它 |
| 相对 Markdown 链接 | 全部 46 个 Markdown 文件的本地链接通过检查 |
| Watch 最小接入示例 | 独立新工程 `idf.py build` 通过；BIN 大小 1,450,704 字节 |
| Game 最小接入示例 | 独立新工程 `idf.py build` 通过；BIN 大小 896,000 字节 |

两次构建分别安装相应主题及 Pixel 依赖，将 `assets/starters` 中的对应入口复制到新工程，并在应用 CMake 加入对应 `REQUIRES`。其余功能组件保留源码和历史验证说明，本次没有逐个重新编译或执行全部组件测试。固件 BIN 没有放入公开资源包。

## 父仓库检查

`pnpm run build:artifacts`、其后的 `pnpm run build:check`、`pnpm run test:docs` 和 `pnpm run doc-sync` 通过。`pnpm run lint` 未通过，报错位于本次资源包目录之外，未修改那些文件。本目录没有新增 TypeScript 运行时代码。

## GitHub 发布验收

2026-11-10：通过不带身份凭据的 GitHub ZIP 下载验证了早期资源快照。该快照的资源校验通过，Watch 主题及 Pixel 依赖可初始化为独立固件工程。

## v0.2.0 玩法源码验证

2026-11-10：独立检出目录的 459 个分发文件校验通过，10 项 Python 测试通过，覆盖按 ID 查询、硬件匹配和玩法源码篡改拒绝。Skill 格式校验通过。`sugarat-radio` 完整源码复制到新工程后，使用外部 ESP-IDF 5.5.4、Python 3.11 和已有的锁定组件缓存重新编译通过，应用镜像为 3,383,936 字节；没有打开设备。玩法内的 VALIDATION.md 保留此前单台设备写入及启动记录，完整真机功能验收仍待完成。

## v0.2.1 启动器兼容说明

2026-11-12：只修改 SKILL.md、references/development.md 和 references/deployment.md，加入只交付一个应用镜像、可在启动器槽位运行、写入前识别启动器以及单独烧录与启动器安装分开验收的要求；模板、组件、玩法源码和脚本没有变化。503 个分发文件校验通过，10 项 Python 测试通过。

## 未执行的验证

未执行串口发现、芯片检测、备份、烧录、字节验证或真机功能验收。未执行 Windows/Linux 的全新环境安装，也未下载完整 SDK。后续版本按 [发布说明](references/publishing.md) 重新验证公开下载及完整性。
