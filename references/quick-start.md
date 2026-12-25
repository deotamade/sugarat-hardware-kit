# 圆屏基础模板速查

适用于 ESP-IDF 5.5.4、LVGL 8.3.11 的 HelloApp。已有工程沿用自己的入口和版本。常用接口以本表为准，先按表中入口写入代码；只有缺少所需能力或编译报错时才查对应头文件或单个组件声明，不要遍历 BSP、LVGL 或组件源码来确认表中已有的接口。入口已初始化显示、触摸和定时器，不需要自行初始化驱动或改造 LVGL。

| 任务 | 直接使用 |
| --- | --- |
| 新界面 | 在 `main/apps/ui_helloapp.c` 保留 `ui_helloapp_start()` 和 `ui_helloapp_poll()`。入口已初始化 BSP。仅新增源文件或改变入口时核对 CMake 和注册表。 |
| 建屏 | 在 LVGL 线程创建控件。先 `lv_scr_load(scr)`，再 `sdgoods_app_shell_bind(scr)`，保留控制中心和返回启动器。重要内容放在 x、y 均为 60 到 299 的区域。 |
| 图形和文字 | `lv_obj_create`、`lv_obj_set_pos`、`lv_obj_set_size` 和圆角样式可绘制平台、角色和进度条。复用对象，只更新变化部分。分数用 `lv_label_set_text_fmt`。先核对现有字库，缺少必需字形时才补子集，保留用户语言和许可。 |
| 触摸 | 给目标加 `LV_OBJ_FLAG_CLICKABLE`，用 `lv_obj_add_event_cb` 监听按下、释放和丢失。保留系统手势。 |
| 暂停和退出 | 用 `sdgoods_app_shell_set_pause_cb`、`sdgoods_app_shell_set_resume_cb` 和 `sdgoods_app_shell_set_exit_cb` 注册无参回调。暂停时停表并取消输入，恢复时重设时间基准，退出时删除定时器、清空指针并保留原有清理。 |

## 示例：按住蓄力，松手跳跃

1. 首帧显示角色、目标平台和分数。等待输入时停用动画定时器，按下事件 `LV_EVENT_PRESSED` 保存 `lv_tick_get()` 和蓄力状态。
2. `LV_EVENT_RELEASED` 仅在蓄力中生效。用 `lv_tick_elapsed(start)` 计算持续时间并限制最大距离。收到 `LV_EVENT_PRESS_LOST` 或暂停时取消蓄力。
3. 用一个 `lv_timer_create` 创建的定时器驱动动画。按实际经过时间计算进度 t（0 到 1），水平位移为距离乘 t，向上偏移为 4 × 高度 × t × (1 − t)。落地判定一次，命中则计分并移动目标，失误则允许重试。静止时 `lv_timer_pause`，需要动画时再 `lv_timer_resume`，退出时 `lv_timer_del`。
4. 验证短按和长按、失误重试、蓄力中暂停、恢复及退出重进。记录实际观察到的结果。模拟器不能验证的输入或功耗列为未测。

新增外设、网络或更改启动方式时再读[开发说明](development.md)。遇到待机异常或专项省电需求时读[省电指南](power.md)。
