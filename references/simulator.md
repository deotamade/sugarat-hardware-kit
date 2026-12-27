# 浏览器模拟器

外部 Agent 用它运行 `idf.py build` 生成的完整构建。桌面端内置 Agent 使用 `hardware_simulate_firmware`。脚本仅需 Python 3.9 和常见浏览器，在 `127.0.0.1` 启动临时服务并自动打开页面，不访问设备和外部网络。精简检出首次运行时会下载约 6 MB 的模拟器文件并核对校验和。

```sh
python3 scripts/simulate.py start ../badge                          # 启动并等待首帧，重新编译后再次运行会复用已打开的页面
python3 scripts/simulate.py tap 180 180 --shot screen.png           # 点击，返回之后的日志和截图
python3 scripts/simulate.py tap 180 180 --ms 1500                   # 长按，最长 5000 毫秒
python3 scripts/simulate.py tap 280 180 --to 80 180 --ms 250        # 滑动
python3 scripts/simulate.py key                                     # 侧键，关机后再按一次唤醒
python3 scripts/simulate.py tilt 30 0                               # 左右、前后倾斜角度
python3 scripts/simulate.py screenshot cover.jpg                    # 300×300 发布封面，用 .png 保存原尺寸截图
python3 scripts/simulate.py status                                  # 状态和串口日志
python3 scripts/simulate.py stop                                    # 结束，闲置十分钟也会自动退出
```

坐标为 0 到 359，按压时长按固件时钟计算。`--wait` 设置操作后多少毫秒再读取结果，默认 600。用户也可以直接在页面上点击、拖动、开声音和查看日志。

- 侧键关机后状态为 `sleeping`，再运行一次 `key` 唤醒。同时测试两个工程时，为每条命令设置不同的 `SUGARAT_SIMULATOR_DIR`。
- `start` 返回 `running` 才表示首帧已显示。`page_closed` 表示页面已关闭或从未打开，此时固件停止、日志不再更新，重新运行 `start`。长时间等待时每次都检查 `status` 字段，不要只看日志。
- `server_failed` 和 `browser_blocked` 通常来自 Agent 沙箱，例如 Codex 默认禁止监听本机端口和打开浏览器。申请在沙箱外运行同一条 `simulate.py` 命令，不要关闭整个沙箱。后台进程被环境清理时，改用可持续运行的终端执行 `serve`，再运行 `start`。
- 能读图片时查看截图并核对画面。不能读图时只报告日志和操作结果，请用户在页面上确认画面。
- 模拟器不提供真实 Wi-Fi、蓝牙和其他徽章。触摸手感、帧率、功耗、启动器安装和退出必须在真机上验收。
