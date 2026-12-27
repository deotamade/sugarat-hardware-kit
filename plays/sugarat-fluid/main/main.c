#include "sugarat_platform.h"
/* Copyright (c) 2026 Deotaland. SPDX-License-Identifier: Apache-2.0 */
/** Sugarat BSP initialization and direct Magic Bottle entry in standalone or launcher slots. */
#include "driver/gpio.h"
#include "esp_log.h"
#include "sdgoods_board.h"
#include "apps_registry.h"
#include "sdgoods_cc.h"
#include "lvgl.h"

void app_main(void)
{
    ESP_LOGI("sugarat_fluid", "Sugarat Magic Bottle 0.2.2; Sugarat BSP, FluidBox MIT");
    esp_log_level_set("gpio", ESP_LOG_WARN);
    esp_log_level_set("i2c", ESP_LOG_ERROR);
    gpio_config_t power = {
        .pin_bit_mask = 1ULL << BOARD_BAT_CONTROL_GPIO,
        .mode = GPIO_MODE_OUTPUT,
        .pull_up_en = GPIO_PULLUP_DISABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE,
    };
    ESP_ERROR_CHECK(gpio_config(&power));
    ESP_ERROR_CHECK(gpio_set_level(BOARD_BAT_CONTROL_GPIO, BOARD_BAT_CONTROL_LATCH_LEVEL));
    sugarat_bsp_lcd_init_panel();
    sugarat_bsp_lcd_apply_vendor_madctl();
    sugarat_bsp_key_init();
    sdg_i18n_init();
    sugarat_bsp_lvgl_init();
    ESP_ERROR_CHECK(sugarat_bsp_touch_init());
    ESP_ERROR_CHECK(sugarat_bsp_hw_info_init());
    sugarat_bsp_app_shell_init();
    apps_register();
    sugarat_bsp_ui_home_create_show();
    lv_refr_now(NULL);
    sugarat_bsp_lcd_set_backlight(sugarat_bsp_cc_brightness_get());
    sugarat_bsp_lvgl_loop();
}
