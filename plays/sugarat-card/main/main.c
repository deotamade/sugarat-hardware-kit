#include "sugarat_platform.h"
/* Copyright (c) 2026 Deotaland. SPDX-License-Identifier: Apache-2.0 */
/** Initialize the Sugarat BSP and enter the social card in standalone or launcher mode. */
#include "driver/gpio.h"
#include "esp_app_desc.h"
#include "esp_log.h"
#include "sdgoods_board.h"
#include "sdgoods_cc.h"
#include "apps_registry.h"

void app_main(void)
{
    ESP_LOGI("sugarat_card", "Sugarat Social Card %s", esp_app_get_description()->version);
    gpio_config_t power = {.pin_bit_mask = 1ULL << BOARD_BAT_CONTROL_GPIO, .mode = GPIO_MODE_OUTPUT};
    ESP_ERROR_CHECK(gpio_config(&power));
    ESP_ERROR_CHECK(gpio_set_level(BOARD_BAT_CONTROL_GPIO, BOARD_BAT_CONTROL_LATCH_LEVEL));
    sugarat_bsp_lcd_init_panel();
    sugarat_bsp_lcd_apply_vendor_madctl();
    sugarat_bsp_key_init();
    sdg_i18n_init();
    sugarat_bsp_lvgl_init();
    ESP_ERROR_CHECK(sugarat_bsp_touch_init());
    ESP_ERROR_CHECK(sugarat_bsp_hw_info_init());
    ESP_ERROR_CHECK(sugarat_bsp_audio_init());
    sugarat_bsp_app_shell_init();
    apps_register();
    sugarat_bsp_ui_home_create_show();
    lv_refr_now(NULL);
    sugarat_bsp_lcd_set_backlight(sugarat_bsp_cc_brightness_get());
    sugarat_bsp_lvgl_loop();
}
