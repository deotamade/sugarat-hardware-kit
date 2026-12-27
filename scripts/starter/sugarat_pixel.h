/* Sugarat Pixel v1. LVGL 8 draw callbacks on a 120 x 120 logical grid. */
#pragma once
#include "lvgl.h"

/* The application selects all colors from its scene palette. */
typedef struct {
    uint32_t outline, face, shadow, shine;
} sg_surface_t;

/* Coordinates are relative to the full-screen event target. */
static inline void sg_block(lv_event_t *e, int x, int y, int w, int h, uint32_t rgb)
{
    if (w <= 0 || h <= 0) return;
    lv_draw_ctx_t *ctx = lv_event_get_draw_ctx(e);
    lv_area_t area = {3*x, 3*y, 3*(x+w)-1, 3*(y+h)-1};
    if (!_lv_area_is_on(&area, ctx->clip_area)) return;
    lv_draw_rect_dsc_t fill;
    lv_draw_rect_dsc_init(&fill);
    fill.bg_color = lv_color_hex(rgb);
    fill.bg_opa = LV_OPA_COVER;
    lv_draw_rect(ctx, &fill, &area);
}

/* Row-major w*h cells. A indexes palette[0], B indexes palette[1], . skips. */
static inline bool sg_sprite_n(lv_event_t *e, int x, int y, int w, int h,
                             const char *cells, size_t length, const uint32_t *palette, size_t colors)
{
    if (w < 1 || h < 1 || w > 120 || h > 120 || length != (size_t)(w*h)) return false;
    const lv_area_t *clip = lv_event_get_draw_ctx(e)->clip_area;
    for (int row = 0; row < h; row++, cells += w) {
        if (3*(y+row)+2 < clip->y1 || 3*(y+row) > clip->y2) continue;
        for (int i = 0, j; i < w; i = j) {
            for (j = i+1; j < w && cells[j] == cells[i]; ++j) {}
            if (cells[i] == '.') continue;
            unsigned index = (unsigned)(cells[i] - 'A');
            if (index >= colors) return false;
            sg_block(e, x+i, y+row, j-i, 1, palette[index]);
        }
    }
    return true;
}

/* Pass a string literal or char array and a uint32_t palette array. */
#define sg_sprite(e,x,y,w,h,cells,palette) \
    sg_sprite_n(e,x,y,w,h,cells,sizeof(cells)-1,palette,sizeof(palette)/sizeof((palette)[0]))

/* Stepped panel with a two-cell lower lip. Minimum size 10 x 9. */
static inline void sg_panel(lv_event_t *e, int x, int y, int w, int h, sg_surface_t style)
{
    if (w < 10 || h < 9) return;
    sg_block(e,x+3,y,w-6,h,style.outline);
    sg_block(e,x+1,y+1,w-2,h-2,style.outline);
    sg_block(e,x,y+3,w,h-6,style.outline);
    sg_block(e,x+3,y+1,w-6,h-2,style.shadow);
    sg_block(e,x+2,y+2,w-4,h-4,style.shadow);
    sg_block(e,x+3,y+1,w-6,h-4,style.face);
    sg_block(e,x+2,y+2,w-4,h-6,style.face);
    sg_block(e,x+1,y+3,w-2,h-8,style.face);
    sg_block(e,x+4,y+1,w-8,1,style.shine);
}

/* Center a complete uint32_t at (cx,cy). Use scale 1 for ten digits. */
static inline void sg_digits(lv_event_t *e, int cx, int cy, uint32_t n, int min_digits, int scale, uint32_t ink)
{
    static const uint8_t glyph[10][7] = {
        {14,17,19,21,25,17,14}, {4,12,4,4,4,4,14}, {14,17,1,2,4,8,31},
        {30,1,1,14,1,1,30}, {2,6,10,18,31,2,2}, {31,16,16,30,1,1,30},
        {14,16,16,30,17,17,14}, {31,1,2,4,8,8,8}, {14,17,17,14,17,17,14},
        {14,17,17,15,1,1,14}
    };
    uint8_t digits[10];
    int count = 0;
    do { digits[count++] = n % 10; n /= 10; } while (n);
    while (count < min_digits && count < 10) digits[count++] = 0;
    int x = cx - (6*count-1)*scale/2;
    while (count) {
        const uint8_t *rows = glyph[digits[--count]];
        for (int y = 0; y < 7; ++y)
            for (int i = 0; i < 5; ++i)
                if (rows[y] & (16 >> i)) sg_block(e,x+i*scale,cy-7*scale/2+y*scale,scale,scale,ink);
        x += 6*scale;
    }
}

/* Fixed integer scaling keeps the glyphs on the grid. */
static inline void sg_number(lv_event_t *e, int cx, int cy, uint32_t n, int scale, uint32_t ink)
{
    sg_digits(e, cx, cy, n, 1, scale, ink);
}

/* Each cell has a one-unit gap. The last segment ends at x+w. */
static inline void sg_meter(lv_event_t *e, int x, int y, int w, int h,
                            int lit, int count, uint32_t on, uint32_t off)
{
    if (count < 1 || count > 60 || w < count*2-1) return;
    for (int i = 0; i < count; ++i) {
        int left = i*(w+1)/count;
        int right = (i+1)*(w+1)/count;
        sg_block(e, x+left, y, right-left-1, h, i < lit ? on : off);
    }
}
