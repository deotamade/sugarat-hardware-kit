# 本地验证范围

## 社区检索与按需安装

本地 Git 稀疏检出测试覆盖只读索引搜索、空白模板、按需添加主题和传递依赖、单玩法独立导出及校验失败时拒绝写入。番茄闹钟将计时逻辑和英文文案保留在应用内，移除旧案例包后从独立导出目录用 ESP-IDF 5.5.4 编译通过，应用镜像 1460736 字节。没有测量设备电流或续航。

## 基础模板修订版 2

2026-12-25，macOS arm64 上用 `scripts/kit.py init` 创建空白项目 v3_probe，ESP-IDF 5.5.4 构建通过，应用镜像 722288 字节。`python3 tools/check_build.py build v3_probe 1.0.0` 通过镜像、链接、32 位 Flash 映射和退出模拟检查。未烧录，未验证真机启动、返回或数据保留。

## 玩法退出模拟

在可信检出中运行 `python3 -B scripts/check_play_exits.py`。脚本按 plays.json 逐个导出独立工程，用模板内的主机 C 测试编译各工程实际包含的启动器退出函数。2026-12-25 的 22 个工程均通过 V3 A/B、旧版 factory、独立运行和异常布局模拟。模拟未覆盖应用侧按键绑定、有效 Flash 映射、完整固件编译或设备行为。发布前逐个检查构建与真机结果，历史 Release 附件不随源码更新。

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
