# 维护 Sugarat Hardware Kit

更新模板、组件或文档后运行 `python3 scripts/update_checksums.py`，检查清单差异。完整检出运行 `python3 scripts/kit.py check` 和 `python3 -m unittest discover -s scripts`。模拟器文件与桌面端运行时保持一致。使用空目录验证精简检出、应用构建与启动器退出。桌面模板与 scripts/starter 保持一致。面向用户的发布流程见[社区发布](publish-play.md)。
