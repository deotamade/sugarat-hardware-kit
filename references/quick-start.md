# Sugarat 圆屏速查

ESP-IDF 5.5.4 · LVGL 8.3.11。编辑 `main/apps/ui_helloapp.c`，保留 start、poll、加载屏幕后绑定的 Sugarat shell 和退出回调。用 `sugarat_platform.h`，不要重新初始化驱动。新工程包含 `sugarat_pixel.h`。已有工程没有该头文件时沿用其接口。

在全屏对象的 `LV_EVENT_DRAW_MAIN` 回调里绘制。120×120 逻辑格自动放大 3 倍，关键内容放在中心半径 50 格内。颜色是应用自选的 0xRRGGBB。先画远景与地面，再画主体的阶梯轮廓、受光面、暗面和小高光，最后画状态。限制近似色。直接用代码、点阵字符串和色块，不加载外部图片。

- `sg_block(e,x,y,w,h,rgb)`。精灵用 `sg_sprite(e,x,y,w,h,cells,palette)`，传入长度 w×h 的字符数组和 uint32_t 数组。点号透明，A 对应首色。用等宽行并检查长度。
- `sg_panel(e,x,y,w,h,style)`，style 为 `sg_surface_t {outline,face,shadow,shine}`。按下时下沉一格，松开后更新主状态。
- `sg_number(e,cx,cy,value,scale,ink)`，补零用 `sg_digits(e,cx,cy,value,min_digits,scale,ink)`。5×7 字形，整数倍率，避免缩放标签。分段条用 `sg_meter(e,x,y,w,h,lit,count,on,off)`。
- 触摸使用 360×360 物理坐标，除以 3 对齐画面。热区至少 48×48 物理像素。处理 PRESSED、RELEASED、PRESS_LOST。顶部 50 像素下滑和底部 50 像素上滑归系统，用于打开和关闭控制中心，这两处不放主要热区。状态改变后使变化区域失效，动画用经过时间，静止停表。
- 侧键短按由系统处理：从启动器打开的应用会返回启动器，单独运行时进入深度睡眠，两种情况都会结束应用。倒计时等长任务要在界面和测试说明里写明。
- 头文件只提供数字字形。像素风英文用同样的 5×7 点阵自行绘制，只加用到的字母。
