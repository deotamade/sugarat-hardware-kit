# LVGL SDL renderer

English | [中文](README.zh.md)

This optional LVGL backend implements bitmap drawing and blending with SDL_Renderer. The badge firmware uses its ESP-IDF display driver; the SDL backend is retained as part of the bundled LVGL sources.

Arc and line acceleration are incomplete. The source falls back to CPU drawing for those operations.

The stack blur source contains modified code from [android-stackblur](https://github.com/kikoso/android-stackblur), distributed under Apache-2.0. The LRU source contains modified code from [C-LRU-Cache](https://github.com/willcannings/C-LRU-Cache); its upstream README declares no license. Preserve the source notices.
