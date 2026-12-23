idf_component_register(SRCS "main.c" "game.c" "render.c" "sound.c" "speaker.c"
    INCLUDE_DIRS "."
    REQUIRES sdgoods_board sdgoods_launcher lvgl driver esp_timer esp_psram esp_hw_support freertos esp_driver_i2s)
