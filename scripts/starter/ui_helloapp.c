/* Sugarat Round Badge · LVGL 8 · keep content inside x,y = 60…299. */
#include "ui_helloapp.h"
#include "sugarat_platform.h"
#include "sugarat_pixel.h"

/* Replace the greeting with a full-screen LV_EVENT_DRAW_MAIN callback.
 * 120x120 cells. Define colors and subject for this request.
 * sg_block(e,x,y,w,h,rgb), sg_sprite(e,x,y,w,h,cells,palette)
 *   cells: char array of w*h letters A..Z, dot skips. palette: uint32_t array.
 * sg_panel(e,x,y,w,h,style) with sg_surface_t {outline,face,shadow,shine}
 * sg_number(e,cx,cy,value,scale,ink), sg_digits(e,cx,cy,value,min_digits,scale,ink)
 * sg_meter(e,x,y,w,h,lit,count,on,off). Input coordinates are physical pixels.
 */

LV_FONT_DECLARE(si_yuan_black_icon_16);
static lv_obj_t *screen;

static void release_play(void)
{
    /* Sugarat owns the screen. Release application timers and state here. */
    screen = NULL;
}

void ui_helloapp_start(void)
{
    if (screen != NULL) {
        lv_scr_load(screen);
        return;
    }
    screen = lv_obj_create(NULL);
    lv_obj_clear_flag(screen, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(screen, lv_color_hex(0x131621), 0);
    lv_obj_t *title = lv_label_create(screen);
    lv_obj_set_width(title, 240);
    lv_obj_set_style_text_align(title, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_style_text_font(title, &si_yuan_black_icon_16, 0);
    lv_obj_set_style_text_color(title, lv_color_white(), 0);
    lv_label_set_text(title, "Hello SUGARAT_TEMPLATE!");
    lv_obj_center(title);
    lv_scr_load(screen);
    sugarat_app_shell_bind(screen);
    sugarat_app_shell_set_exit_cb(release_play);
}

void ui_helloapp_poll(void)
{
    /* Prefer LVGL events. Keep this idle when nothing changes. */
}
