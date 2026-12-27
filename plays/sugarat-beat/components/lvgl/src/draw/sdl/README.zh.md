# 基于 SDL_Renderer 的绘制函数

[English](README.md) | 中文

LVGL 使用 CPU 绘图。支持 GPU 的平台可以把绘制操作交给 GPU，以提高性能。

此实现通过 SDL_Renderer 执行多数位图混合与绘制操作，使用 DirectX 或 OpenGL 等硬件加速接口。

使用 OpenGL 或 OpenGL ES 等其他接口实现加速绘图时，也可以参考此实现。

## 注意事项

`lv_draw_arc` 和 `lv_draw_line` 的加速实现不完整，因此未启用；线条和圆弧仍会显著影响绘制性能。

此实现仍有优化空间，也可以考虑 OpenGL 等功能更完整的接口。

## 文件声明

### `lv_draw_sdl_stack_blur.c`

包含修改自 [android-stackblur](https://github.com/kikoso/android-stackblur) 的代码。
采用 Apache License 2.0。

### `lv_draw_sdl_lru.c`/`lv_draw_sdl_lru.h`

包含修改自 [C-LRU-Cache](https://github.com/willcannings/C-LRU-Cache) 的代码。上游未声明许可。
