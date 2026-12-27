#include "sugarat_platform.h"
/* Copyright (c) 2026 Deotaland. SPDX-License-Identifier: Apache-2.0 */
/** Sugarat BSP initialization and direct Star Drop entry in standalone or launcher slots. */
#include "driver/gpio.h"
#include "esp_log.h"
#include "sdgoods_board.h"
#include "sdgoods_hooks.h"
#include "sdgoods_cc.h"
#include "lvgl.h"

#include "game.h"
#include "esp_heap_caps.h"
#include "esp_random.h"
#include "esp_timer.h"
#include "sdgoods_device_mode.h"
#include "sdgoods_input.h"

static void register_game(void);
void app_main(void)
{
    ESP_LOGI("sugarat_star_drop", "Sugarat Star Drop 0.1.1; Sugarat BSP, Apache-2.0");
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
    speaker_start();
    register_game();
    sugarat_bsp_ui_home_create_show();
    lv_refr_now(NULL);
    sugarat_bsp_lcd_set_backlight(sugarat_bsp_cc_brightness_get());
    sugarat_bsp_lvgl_loop();
}

static Game game;
static Phase before_exit;
static lv_obj_t *screen, *canvas;
static uint32_t *logical;
static lv_color_t *panel;
static int64_t previous;

static void refresh(void)
{
    speaker_play(game.sound);
    game.sound=QUIET;
    if (!game.dirty) return;
    render(&game,logical);
    int top=360,bottom=-1;
    for (int y=0;y<SIDE;y++) {
        for (int x=0;x<SIDE;x++) {
            uint32_t rgb=logical[y*SIDE+x];
            lv_color_t c=lv_color_make(rgb>>16,(rgb>>8)&255,rgb&255);
            lv_color_t *p=panel+720*y+2*x;
            if (p->full==c.full) continue;
            p[0]=p[1]=p[360]=p[361]=c;
            if (top>2*y) top=2*y;
            bottom=2*y+1;
        }
    }
    if (bottom>=top) {
        lv_area_t changed={0,top,359,bottom};
        lv_obj_invalidate_area(canvas,&changed);
    }
    game.dirty=false;
}

static bool blocked(void)
{
    return sugarat_bsp_cc_is_open() || sugarat_bsp_app_shell_menu_is_open();
}

static void pause_game(void) { game_pause(&game); }

static bool short_key(void)
{
    if (sugarat_bsp_cc_power_short()) return true;
    if (!screen || blocked()) return false;
    if (game.phase==EXIT_FAILED) game.phase=before_exit;
    if (game.phase!=EXIT_ARMED) game_key(&game);
    previous=esp_timer_get_time();
    return true;
}

static void touch(lv_event_t *e)
{
    if (blocked() || game.phase==EXIT_ARMED) return;
    Touch event;
    switch (lv_event_get_code(e)) {
        case LV_EVENT_PRESSED: event=DOWN; break;
        case LV_EVENT_PRESSING: event=MOVE; break;
        case LV_EVENT_RELEASED: event=UP; break;
        case LV_EVENT_PRESS_LOST: event=CANCEL; break;
        default: return;
    }
    lv_indev_t *input=lv_indev_get_act();
    if (!input) return;
    lv_point_t p;
    lv_indev_get_point(input,&p);
    if (game.phase==EXIT_FAILED && event==DOWN) {
        game.phase=before_exit==PLAY ? PAUSED : before_exit;
        game.dirty=true;
        return;
    }
    game_touch(&game,event,p.x,p.y);
}

static void poll(void)
{
    int64_t now=esp_timer_get_time();
    int64_t elapsed=(now-previous)/1000;
    previous+=elapsed*1000;
    if (!screen || blocked()) {
        if (game.phase==PLAY) pause_game();
        game.sound=QUIET;
        sugarat_bsp_lvgl_fast_loop(false);
        return;
    }
    if (sugarat_bsp_power_key_long_hold()) {
        if (game.phase!=EXIT_ARMED) {
            before_exit=game.phase;
            pause_game();
            game.phase=EXIT_ARMED;
        }
    } else if (game.phase==EXIT_ARMED) {
        if (!sugarat_bsp_device_is_managed_app()) {
            game_init(&game,esp_random());
        } else if (!sugarat_bsp_multi_app_exit_to_launcher()) {
            ESP_LOGE("star_drop","Return to launcher failed");
            game.phase=EXIT_FAILED;
            game.dirty=true;
        }
    } else {
        game_tick(&game,elapsed>250?251:(int)elapsed);
    }
    sugarat_bsp_lvgl_fast_loop(game.phase==PLAY);
    refresh();
}

static void show(void)
{
    if (screen) { lv_scr_load(screen); return; }
    logical=heap_caps_malloc(SIDE*SIDE*sizeof(*logical),MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);
    panel=heap_caps_calloc(360*360,sizeof(*panel),MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);
    ESP_ERROR_CHECK(logical && panel ? ESP_OK : ESP_ERR_NO_MEM);
    screen=lv_obj_create(NULL);
    lv_obj_clear_flag(screen,LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(screen,LV_OBJ_FLAG_CLICKABLE);
    canvas=lv_canvas_create(screen);
    lv_canvas_set_buffer(canvas,panel,360,360,LV_IMG_CF_TRUE_COLOR);
    lv_obj_clear_flag(canvas,LV_OBJ_FLAG_CLICKABLE|LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_event_cb(screen,touch,LV_EVENT_ALL,NULL);
    lv_scr_load(screen);
    sugarat_bsp_app_shell_bind(screen);
    sugarat_bsp_app_shell_set_pause_cb(pause_game);
    game_init(&game,esp_random());
    previous=esp_timer_get_time();
    refresh();
}

static void register_game(void)
{
    static const sdgoods_nav_t nav={.home_create_show=show,.home_show=show,.apps_show=show};
    sugarat_bsp_ui_set_nav(&nav);
    sugarat_bsp_set_power_short_handler(short_key);
    sugarat_bsp_apps_set_poll(poll);
}
