idf_component_register(
    SRCS "main.c" "armor_ble.c" "ui_helloapp.c"
    EMBED_FILES "pairing.idx"
    INCLUDE_DIRS "."
    REQUIRES bt driver esp_timer lvgl sdgoods_board sdgoods_launcher sugarat_imu sugarat_watch)
