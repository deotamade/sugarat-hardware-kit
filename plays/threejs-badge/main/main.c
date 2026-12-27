#include "sugarat_platform.h"
/* Modified by Sugarat: see SUGARAT_TEMPLATE.md for source changes. */
/*
 * Sugarat round badge · adapted application
 * 应用层示例
 * https://github.com/SDGOODS/SDGOODS-ESP32S3
 *
 * Copyright (c) 2026 深圳希德创新网络有限公司 (SDGOODS)
 * 「谷仓共创计划」与「谷仓 SDGOODS 开放平台」项目、谷仓次元屏（谷仓电子徽章）设备，
 *   以及本基础代码的著作权与相关权利，均归深圳希德创新网络有限公司所有。
 * SPDX-License-Identifier: Apache-2.0
 *
 * 本文件属于应用层，以 Apache-2.0 发布：可自由商用、可闭源分发，
 * 只需保留本声明并携带 NOTICE 文件。详见 LICENSING.md。
 */

#include "driver/gpio.h"
#include "esp_log.h"
#include "sdgoods_board.h"
#include "sdgoods_cc.h"
#include "apps_registry.h"

void app_main(void)
{
    ESP_LOGI("threejs_badge", "Starting threejs.paris on Sugarat");
    esp_log_level_set("gpio", ESP_LOG_WARN);
    esp_log_level_set("i2c", ESP_LOG_ERROR);

    gpio_config_t power = {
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
    sugarat_bsp_app_shell_init();
    apps_register();
    sugarat_bsp_ui_home_create_show();
    lv_refr_now(NULL);
    sugarat_bsp_lcd_set_backlight(sugarat_bsp_cc_brightness_get());
    sugarat_bsp_lvgl_loop();
}
