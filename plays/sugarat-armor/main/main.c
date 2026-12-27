#include "sugarat_platform.h"
/* SPDX-License-Identifier: Apache-2.0 */
#include "driver/gpio.h"
#include "sdgoods_board.h"
#include "ui_helloapp.h"

void app_main(void)
{
    const gpio_config_t power = {
        .pin_bit_mask = 1ULL << BOARD_BAT_CONTROL_GPIO,
        .mode = GPIO_MODE_OUTPUT,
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
    ESP_ERROR_CHECK(sugarat_bsp_audio_init());
    static const sdgoods_nav_t navigation = {
        .home_create_show = ui_helloapp_start,
        .home_show = ui_helloapp_start,
        .apps_show = ui_helloapp_start,
    };
    sugarat_bsp_ui_set_nav(&navigation);
    sugarat_bsp_ui_home_create_show();
    lv_refr_now(NULL);
    sugarat_bsp_lcd_set_backlight(60);
    sugarat_bsp_app_shell_init();
    sugarat_bsp_lvgl_loop();
}
