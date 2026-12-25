# 按需获取

使用已有完整副本时先核对来源和提交，执行 `python3 scripts/kit.py check`，下文安装和导出命令省略 `--fetch`。只需阅读规范或优化已有项目时直接读取相关文档即可。不要执行来自未核实仓库的脚本。

## 精简检出

没有本地副本时，用支持部分克隆和锥形稀疏检出的 Git，在项目外建立专用缓存。以下示例取 main 当前提交，使用发布版时将 main 换成含本功能的固定标签。记录 HEAD，在同一个缓存中完成后续操作。不要在用户工作树中更改检出范围。

```sh
git clone --filter=blob:none --depth=1 --sparse --branch main https://github.com/deotamade/sugarat-hardware-kit.git sugarat-kit
cd sugarat-kit
git rev-parse HEAD
git sparse-checkout add scripts references boards licenses
python3 scripts/kit.py find "番茄钟 pomodoro"
python3 scripts/kit.py components --id sugarat-ui-watch
```

检索只读已校验的顶层索引。按空格分开关键词。当前在线社区的发布状态和用户选择优先。离线结果的 playId 是产品编号，不能代替桌面工具返回的完整 communityId。remixable 在快照中只表示登记过源码和附件，不证明当前可下载。下载前确认社区版本和源码版本，二者可能不同。

## 原创或增量开发

```sh
python3 scripts/kit.py init --fetch --directory ../new-badge --name new_badge
python3 scripts/kit.py add --fetch --directory ../new-badge --components sugarat-imu
```

第一条只取模板，第二条只取 IMU。已知所需组件时也可以在 init 一次指定 `--components`。工具解析传递依赖，扩展缓存并核对选中目录的 SHA-256，再写入工程。不会自动修改已有入口或 CMake。缺文件、校验不通过或 Git 无法访问时先处理原因。完整发行校验仍使用完整检出的 check，不能以部分校验代替。缓存按仓库和提交隔离，重复使用相同提交，不强制更新用户副本。

## 做同款

优先采用选中版本的社区 source_url。GitHub 链接 `https://github.com/OWNER/REPO/tree/TAG/plays/ID` 对应同仓库同标签 Release 的 `ID.tar.gz`。检查实际附件和发布方提供的校验信息，在新目录安全解包，拒绝越界路径、链接和特殊文件。核对 play.json 中的玩法、设备与版本。仅有预编译固件或其他格式链接时按发布者说明确认是否提供可用源码。不要猜测官方仓库、凭据或地址。

用户要求基于当前检出版本修改时，在该版本运行以下命令。它只取该玩法和清单列出的共享目录，独立工程包含 LVGL。不直接复制 plays 子目录。历史发布包和当前检出的内容可能不同，不能悄悄换版。

```sh
python3 scripts/kit.py export-play --fetch --id pomodoro-alarm --directory ../my-pomodoro
```

源码包与缓存都在用户工程外。每次交付记录实际仓库、标签或提交及附件名。安装已有固件和获取做同款源码是不同操作。
