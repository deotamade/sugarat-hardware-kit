/* Sugarat ESP32-S3 Round Badge startup. */
#include "driver/gpio.h"
#include "esp_check.h"
#include "esp_log.h"
#include "apps_registry.h"
#include "sugarat_platform.h"
#include "build_version.h"

void app_main(void)
{
    ESP_LOGI("Sugarat", "Round Badge %s", BUILD_VERSION_STR);
    esp_log_level_set("gpio", ESP_LOG_WARN);
    esp_log_level_set("i2c", ESP_LOG_ERROR);
    const gpio_config_t latch = {
        .pin_bit_mask = 1ULL << BOARD_BAT_CONTROL_GPIO,
        .mode = GPIO_MODE_OUTPUT,
    };
    ESP_ERROR_CHECK(gpio_config(&latch));
    ESP_ERROR_CHECK(gpio_set_level(BOARD_BAT_CONTROL_GPIO, BOARD_BAT_CONTROL_LATCH_LEVEL));
    sugarat_lcd_init_panel();
    sugarat_lcd_apply_vendor_madctl();
    sugarat_key_init();
    sdg_i18n_init();
    /* Reserve the display DMA buffers before audio starts. */
    sugarat_lvgl_init();
    ESP_ERROR_CHECK(sugarat_touch_init());
    ESP_ERROR_CHECK(sugarat_hw_info_init());
    ESP_ERROR_CHECK(sugarat_board_audio_init());
    apps_register();
    sugarat_ui_home_create_show();
    lv_refr_now(NULL);
    sugarat_lcd_set_backlight(60);
    sugarat_app_shell_init();
    sugarat_lvgl_loop();
}
