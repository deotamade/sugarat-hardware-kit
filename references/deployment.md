# 设备部署与验收

仅在用户要求设备操作后使用此页。普通源码开发和编译不需要连接、检查或重启设备。本地安装工具支持已确认启动的 Sugarat 启动器（V3，以及启动器位于 factory 的旧版 1.1.x）和通过兼容性检查的单个应用构建。

| 方式 | 适用情况 | 对徽章的影响 |
| --- | --- | --- |
| [装到启动器的 Apps](#将本地应用装到启动器的-apps)（默认） | 徽章装有启动器 | 新增一个应用，保留启动器、其他应用和数据 |
| [单独烧录](#单独烧录) | 用户明确要求只运行这一个应用，或徽章没有启动器 | 替换启动器和分区表，已装应用和数据不再可用 |

同一份构建可用于两种方式，不需要改代码。用户没有说明时用第一种。

## 写入前

明确选择目标串口；有多个设备时让用户指明，不猜第一个端口。打开串口或检查芯片可能触发重启，操作前说明并取得相应授权；会话中已有的授权继续有效。

读取当前设备的芯片、Flash 容量和身份，核对 Sugarat ESP32-S3 32 MiB 参考。记录实际分区表及启动选择。仅独立烧录时比较工程 `platform/partitions.csv` 和本次 `build/flasher_args.json`、`build/flash_args`。这些构建文件需要先成功编译才存在。参考参数和文档不能代替设备读数；不一致时停止写入。

先保存完整、私有且可校验的 Flash 备份，记录设备身份、容量、日期和摘要；仅当用户明确跳过备份时省略。备份可能包含账号、网络和应用数据，不能上传到公开仓库。恢复需要同一设备匹配和单独的覆盖授权，步骤见[单独烧录](#单独烧录)。

## 将本地应用装到启动器的 Apps

不需要先发布。复用已取得的同一设备和操作授权。预览需要重启授权，安装需要写入授权和已确认的备份策略。先在模拟器中完成基本操作检查。若同项目旧版本将被替换，告知版本并核实授权。不要询问用户选哪个空槽。

- 桌面 Agent 先读取 deployment，检查串口占用。调用 `hardware_flash_firmware`，给出 `deviceId`、`buildId`、`launcherAction=preview` 和 `confirmed=true`。核对预览后使用相同设备和构建、`launcherAction=install`、`confirmed=true` 和原样的 `planId`。不得设置 `replaceLauncher`。
- 外部 Agent 按下面的步骤操作，需要 Node.js 22.19+。

**1. 编译并检查。** 在固件工程根目录执行，也就是含 `CMakeLists.txt` 和 `main/` 的目录；桌面端创建的工程通常是其中的 `firmware/`。先激活 ESP-IDF 5.5.4。`PROJECT` 是 `CMakeLists.txt` 里 `project(...)` 的名称，`VERSION` 是 `version.txt` 的内容。

```sh
idf.py build
python3 tools/check_build.py build PROJECT VERSION
```

编译结束时会提示运行 `idf.py flash`，**不要执行**：它会替换徽章的启动器和分区表。保留 `build` 目录，后续步骤需要其中的映射文件和配置。

**2. 检测槽位并安装。** 以下命令不需要激活 ESP-IDF，工具会自动查找带 esptool 的 Python，找不到时用 `--python` 指定。

```sh
BIN=build/PROJECT.bin
node "$KIT/scripts/apps.mjs" --list-ports
node "$KIT/scripts/apps.mjs" --bin "$BIN"
node "$KIT/scripts/apps.mjs" --bin "$BIN" --port "$PORT" --allow-reset
node "$KIT/scripts/apps.mjs" --bin "$BIN" --port "$PORT" --allow-reset --accept-plan "$PLAN_ID"
```

| 命令 | 作用 | 徽章 |
| --- | --- | --- |
| `--list-ports` | `badges` 是徽章串口，填入 `PORT`；为空时请用户连接数据线并开机 | 不访问 |
| 仅 `--bin` | 离线核对构建，成功为 `build_checked` | 不访问 |
| 加 `--port --allow-reset` | 预览，成功为 `launcher_preview`，返回 `slot`、`slotBytes`、`freeBytes`、`installed`、`replaced`、`planId` | 重启，只读 |
| 再加 `--accept-plan` | 得到授权后安装，成功为 `launcher_installed` 且 `write` 为 `verified` | 重启，写入 |

安装结果中，`after` 是安装后的应用列表和剩余空间，`preview` 是安装前的状态。`after` 已能说明结果，不需要再预览。安装后再预览同一个应用时，会给出新槽位并把刚装的版本列入 `replaced`，这是重新安装的方案，不代表安装失败，不要接受它。

安装时会重新读取芯片、分区和恢复记录。设备、布局或固件变动时重新预览。缺少构建文件时从源码重建，不能用裸 BIN 猜地址。旧工具没有预览入口时停止写入，不能降级为单应用烧录。

工具在应用槽位（V3 为 ota_2 至 ota_15，旧版为 ota_0 至 ota_15）之间分配新的连续空间，先写并校验应用和保留区，再依次写入恢复记录和分区表。只释放同项目旧槽，保留启动器 A/B、启动选择、其他应用、NVS 和 appdata。appdata 容量不代表应用可用空间。失败时停止，报告写入状态。成功后从 Apps 打开、退出、重进并核对数据。

更新同一个应用时，新旧两份会短暂并存，需要足够放下新版本的连续空间。

`launcher_blocked` 表示没有写入。把 `message` 告诉用户，按 `nextAction` 处理，不改用其他烧录方式：

| `reason` | 含义与处理 |
| --- | --- |
| `esptool_missing` | 没找到带 esptool 的 Python，尚未访问徽章。激活 ESP-IDF，或用 `--python` 指定后重试 |
| `badge_unreachable` | 无法连接徽章。检查数据线、开机状态、端口、串口占用和沙箱的串口权限 |
| `badge_mismatch` | 该端口不是 32 MiB 的 ESP32-S3，请用户确认端口 |
| `no_launcher` | 徽章没有受支持的启动器。请用户选择先用 Sugarat 桌面端或官网安装启动器，或明确选择单独烧录 |
| `launcher_not_ready` | 启动器还没完成开机确认、恢复记录不一致，或引导程序过旧。进入主页后重新预览一次；提示需要 Full flash 时等待无效，先备份再用桌面端或官网完整安装 |
| `no_space` | 没有足够的连续空间或空槽。列出 `installed`、`requiredBytes` 和 `freeBytes`，请用户在启动器里删除不用的应用后重新预览 |

## 单独烧录

先向用户说明：启动器、已装应用、Wi-Fi 和账号等数据都会从徽章上移除，之后开机直接进入这个应用，侧键短按进入深度睡眠。取得对该设备整机覆盖的明确授权后，在已激活 ESP-IDF 的终端中于工程根目录执行：

```sh
python3 tools/check_build.py build PROJECT VERSION
python -m esptool --chip esp32s3 -p "$PORT" flash_id
python -m esptool --chip esp32s3 -p "$PORT" -b 460800 read_flash 0 0x2000000 "$BACKUP"
idf.py -p "$PORT" erase-flash
idf.py -p "$PORT" flash
```

1. `flash_id` 会重启设备。确认芯片为 ESP32-S3、Flash 为 32MB、MAC 是用户指定的徽章，不符时停止。
2. `$BACKUP` 使用工程和仓库以外的新文件。核对大小为 33554432 字节并记录 SHA-256 和 MAC。备份失败时停止，仅当用户明确放弃备份时跳过。
3. 从启动器改为单独烧录，或更换为另一个应用时执行 `erase-flash`，避免旧布局的数据被误读。更新已单独烧录的同一个应用时跳过这一步，以保留数据。
4. `idf.py flash` 按本次构建写入引导程序 `0x0`、分区表 `0x8000`、应用 `0x10000` 和启动记录 `0xff1000`，每段完成后显示 `Hash of data verified`。缺少任一段校验时按写入不完整处理。

恢复原来的启动器和数据时，再次取得覆盖授权，只对 MAC 相同的徽章执行：

```sh
python -m esptool --chip esp32s3 -p "$PORT" -b 460800 write_flash --flash_size keep 0 "$BACKUP"
```

没有备份时，用 Sugarat 桌面端或官网重新安装启动器，之前的应用和数据无法找回。

## 识别多应用启动器

先核对当前分区布局。SayCraft V3 使用两份 6 MiB 的启动器分区（ota_0 和 ota_1）及 sc_boot，没有 factory 分区。通过启动器安装社区应用镜像，保留 A/B 选择和回滚记录。不得将独立工程的烧录参数用于 V3。无法确认布局时停止写入。

在启动器设备上写入完整工程会替换启动器和分区表，已安装应用的入口全部失效；工程本身不写 appdata 分区。已确认的启动器设备按上面的应用区流程处理本地应用，无法识别的布局停止写入。只同意“烧录”不等于同意替换启动器。

## 选择写入范围

标准 `idf.py flash` 可能写启动器、分区表和应用；应用更新使用 `idf.py app-flash` 的前提是实际分区布局、应用偏移和启动选择都已匹配。不要把模板 factory 的 `0x10000` 当通用地址，也不要直接覆盖设备原有分区表。以构建生成参数和实际设备布局制定具体方案，再向用户说明哪些区域和数据会被替换。

获得重启和目标固件覆盖授权后，使用匹配 ESP-IDF 版本执行已确定的写入方案，并检查工具返回的写入与校验结果。授权“开发应用”不等于授权清空 Flash。保留应用数据；不启用挂载失败自动格式化，不用擦除 NVS 修复所有错误。

写入中断、端口断开或验证失败意味着设备内容可能不完整。停止重复写入，报告未知状态、保留日志，先恢复可检查的连接并确定恢复方案。本包的设备步骤需在用户实际硬件上执行；资源包验证不包含串口访问或烧录。

## 分别报告结果

| 阶段 | 需要的证据 |
| --- | --- |
| 编译 | 本工程构建退出码、目标、固件产物和摘要 |
| 写入与字节校验 | 设备身份、写入区域、工具输出及校验结果 |
| 启动 | 当前固件版本、启动日志、无复位循环 |
| 显示与输入 | 屏幕可见、中文字符、触摸、滑动、实体按键及控制中心 |
| 功能 | 按需求验证联网、音频、IMU、电池、计时等真实行为 |
| 电源与数据 | 睡眠、唤醒、关机以及更新后的数据保留 |
| 启动器安装 | 本地或社区应用在启动器设备上安装、打开、经 Exit 返回、再次打开，且应用数据保留；单独烧录通过不代表启动器兼容 |

桌面预览不能建立电气、无线、音频、电池或物理电源行为。串口声明屏幕就绪也不能代替用户看到正确画面。没有测试的项目明确写“未验证”。
