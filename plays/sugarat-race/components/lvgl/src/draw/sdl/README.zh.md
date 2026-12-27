# LVGL SDL绘制后端

[English](README.md) | 中文

该可选LVGL后端使用SDL_Renderer实现位图绘制和混合。徽章固件使用ESP-IDF显示驱动，SDL后端作为随附LVGL源码的一部分保留。

圆弧和直线加速尚不完整，这些操作回退到CPU绘制。

堆栈模糊源码包含经修改的[android-stackblur](https://github.com/kikoso/android-stackblur)代码，按Apache-2.0分发。LRU源码包含经修改的[C-LRU-Cache](https://github.com/willcannings/C-LRU-Cache)代码，上游README未声明许可。保留源码中的声明。
