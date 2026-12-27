# 扩展组件

[English](README.md) | 中文

此目录包含 LVGL 的可选扩展组件。
这里对组件完整性和灵活性的要求较宽松，适合贡献新组件。

可以在这里分享由现有控件组合的复杂控件、增加特定事件和样式或动画的控件，以及适合作为 LVGL 插件的新功能。

## 如何贡献
- 为新内容创建 [Pull request](https://docs.lvgl.io/8.0/CONTRIBUTING.html#pull-request)
- 遵循 LVGL [编码风格](https://github.com/lvgl/lvgl/blob/master/docs/CODING_STYLE.md)
- 配对添加设置和读取函数
- 更新 [lv_conf_template.h](https://github.com/lvgl/lvgl/blob/master/lv_conf_template.h)
- 更新[文档](https://github.com/lvgl/lvgl/tree/master/docs)
- 添加[示例](https://github.com/lvgl/lvgl/tree/master/examples)
- 更新[变更日志](https://github.com/lvgl/lvgl/tree/master/docs/CHANGELOG.md)
- 在下方[贡献者](#contributors)中添加自己。

## 想法
以下是可供参考的方向，也欢迎贡献其他想法。
- 新的[日历标题栏](https://github.com/lvgl/lvgl/tree/master/src/extra/widgets/calendar)
- 带 RGB 或 HSV 滑条的颜色选择器
- 带刻度和标签的横向或纵向标尺
- 新的[列表项类型](https://github.com/lvgl/lvgl/tree/master/src/extra/widgets/list)
- [加载动画](https://www.google.com/search?q=preloader&sxsrf=ALeKk01ddA4YB0WEgLLN1bZNSm8YER7pkg:1623080551559&source=lnms&tbm=isch&sa=X&ved=2ahUKEwiwoN6d7oXxAhVuw4sKHVedBB4Q_AUoAXoECAEQAw&biw=952&bih=940)
- 能添加内容容器的下拉列表
- 九宫格按钮：类似 [lv_imgbtn](https://docs.lvgl.io/8.0/widgets/extra/imgbtn.html)，使用九张图表示四角、四边和中心

<a id="contributors"></a>
## 贡献者
- lv_animimg: @ZhaoQiang-b45475
- lv_span: @guoweilkd
- lv_menu: @HX2003
