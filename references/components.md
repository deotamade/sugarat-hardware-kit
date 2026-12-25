# 组件目录

在资源包根目录运行 `python3 scripts/kit.py components` 查看目录，使用 `components --id <id>` 读取一个组件的完整集成说明和历史验证范围。安装使用 `init --components ...` 或 `add --components ...`；依赖自动加入，应用入口需要显式接入。

| 组件 ID | 用途 | 源码与接口说明 | 依赖 |
| --- | --- | --- | --- |
| `wifi-provisioning` | 与启动器共享网络的 Wi-Fi 扫描、连接、保存和热点配网 | [sugarat_wifi](../assets/components/wifi-provisioning/components/sugarat_wifi/README.md) | 无 |
| `sugarat-wifi-ui` | 启动器风格的圆屏英文 Wi-Fi 配网页面 | [sugarat_wifi_ui](../assets/components/sugarat-wifi-ui/components/sugarat_wifi_ui/README.md) | `wifi-provisioning` |
| `sugarat-imu` | QMI8658 运动传感器 | [sugarat_imu](../assets/components/sugarat-imu/components/sugarat_imu/README.md) | 无 |
| `sugarat-battery` | 电池电压和估算电量 | [sugarat_battery](../assets/components/sugarat-battery/components/sugarat_battery/README.md) | 无 |
| `sugarat-audio` | 麦克风、扬声器、PCM 和语音流 | [sugarat_audio](../assets/components/sugarat-audio/components/sugarat_audio/README.md) | 无 |
| `sugarat-frame-stream` | 连续动画帧调度和面板直传 | [sugarat_frame](../assets/components/sugarat-frame-stream/components/sugarat_frame/README.md) | 无 |
| `sugarat-ui-watch` | Watch 风格 UI、中文字体和图标 | [sugarat_watch](../assets/components/sugarat-ui-watch/components/sugarat_watch/README.md) | `sugarat-pixel-characters` |
| `sugarat-ui-game` | Game 像素风格 UI 和 RPG 控件 | [sugarat_game](../assets/components/sugarat-ui-game/components/sugarat_game/README.md) | `sugarat-pixel-characters` |
| `sugarat-pixel-characters` | 20 个动画像素角色 | [sugarat_pixel](../assets/components/sugarat-pixel-characters/components/sugarat_pixel/README.md) | 无 |
| `https-client` | 受限 HTTPS 请求与退避 | [sugarat_https](../assets/components/https-client/components/sugarat_https/README.md) | 无 |
| `deotaland-agent-link` | Deotaland 激活和实时语音；需用户产品配置 | [sugarat_agent_link](../assets/components/deotaland-agent-link/components/sugarat_agent_link/README.md) | `https-client`, `sugarat-audio` |

## 集成约束

需要联网的玩法必须使用 `wifi-provisioning`；它在创建时自动连接启动器保存在共享 NVS 命名空间 `sugarat_wifi` 的网络，启动恢复期间不显示配网界面。不得自行初始化 `esp_wifi`、另写配网或直接读写该共享命名空间；用 ESP-NOW/热点自行管理 Wi-Fi 的玩法不创建该组件。

每个组件保留中英文 README、公开头文件、源码、示例和随附许可。界面组件需要 LVGL 线程；外设组件的任务回调不能直接修改 LVGL。音频组件替代模板原有音频初始化，不能让两者同时占有 I²S。所有者释放和回调时机以对应 README 为准。

Watch 和 Game 是可选主题，不能混装。可直接用模板内的 LVGL 自定义界面。

Agent Link 还需要用户配置实际产品 ID、注册芯片类型和账号接入；资源包不含凭据或云端权限。

组件元数据保留上游的历史构建、预览和实物验证范围。它们不代表本资源包已执行这些设备测试；本次验证见 [VALIDATION.md](../VALIDATION.md)。每个新应用仍需自行编译和真机验收。
