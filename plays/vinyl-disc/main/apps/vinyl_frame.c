#include "../sugarat_platform.h"
/* SPDX-License-Identifier: Apache-2.0 */
#include "vinyl_frame.h"

#include <math.h>
#include <stddef.h>
#include <string.h>
#include "esp_attr.h"
#include "esp_heap_caps.h"
#include "miniz.h"
#include "sdgoods_lcd.h"
#include "vinyl_packed.h"

#define SCREEN 360
#define DISC 280
#define RING_PIXELS (SCREEN * SCREEN)
#define DISC_PIXELS (DISC * DISC)
#define SHIFT 15
#define FIXED_ONE (1 << SHIFT)
#define TILE 4
#define TILE_MASK (TILE - 1)

extern const uint8_t vinyl_art[] asm("_binary_vinyl_tiled_deflate_bin_start");
static const uint32_t art_offsets[] = VINYL_PACKED_ART_OFFSETS;

typedef struct {
    int outer, inner;
} span_t;

typedef struct {
    int cosine, sine;
    int center;
} rotation_t;

typedef struct {
    int x[SCREEN];
    int y[SCREEN];
} texture_offsets_t;

static uint16_t *frame, *ring, *disc;
static tinfl_decompressor *inflater;
static bool textures_ready;
static uint16_t spindle_color, spindle_outline;
static span_t spans[SCREEN];
static texture_offsets_t ring_offsets, disc_offsets;

static void init_offsets(texture_offsets_t *offsets, int size)
{
    for (int i = 0; i < size; ++i) {
        offsets->x[i] = (i & ~TILE_MASK) * TILE + (i & TILE_MASK);
        offsets->y[i] = (i & ~TILE_MASK) * size + (i & TILE_MASK) * TILE;
    }
}

static bool load_texture(uint16_t *target, size_t pixels, unsigned stream)
{
    size_t input = art_offsets[stream + 1] - art_offsets[stream];
    const size_t bytes = pixels * sizeof(*target);
    size_t output = bytes;
    tinfl_init(inflater);
    tinfl_status status = tinfl_decompress(inflater, vinyl_art + art_offsets[stream], &input,
                                          (uint8_t *)target, (uint8_t *)target, &output,
                                          TINFL_FLAG_PARSE_ZLIB_HEADER | TINFL_FLAG_USING_NON_WRAPPING_OUTPUT_BUF);
    return status == TINFL_STATUS_DONE && output == bytes && input == art_offsets[stream + 1] - art_offsets[stream];
}

bool vinyl_frame_select(unsigned album, uint32_t color)
{
    if (!frame || album >= VINYL_PACKED_ALBUM_COUNT) return false;
    textures_ready = load_texture(ring, RING_PIXELS, album * 2u) &&
                     load_texture(disc, DISC_PIXELS, album * 2u + 1u);
    spindle_color = lv_color_hex(color).full;
    return textures_ready;
}

static int circle_left(float radius, float row, int size)
{
    if (fabsf(row) >= radius) return size / 2;
    return (int)ceilf((size - 1) * .5f - sqrtf(radius * radius - row * row));
}

bool vinyl_frame_create(void)
{
    uint16_t *pixels = heap_caps_malloc((2 * RING_PIXELS + DISC_PIXELS) * sizeof(*pixels),
                                       MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    if (!pixels) return false;
    inflater = heap_caps_calloc(1, sizeof(*inflater), MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    if (!inflater) {
        heap_caps_free(pixels);
        return false;
    }
    frame = pixels;
    ring = frame + RING_PIXELS;
    disc = ring + RING_PIXELS;
    init_offsets(&ring_offsets, SCREEN);
    init_offsets(&disc_offsets, DISC);
    const uint16_t background = lv_color_hex(0x0d0c11).full;
    spindle_outline = lv_color_hex(0x18131b).full;
    for (int y = 0; y < SCREEN; ++y) {
        const float dy = y - (SCREEN - 1) * .5f;
        spans[y] = (span_t){ .outer = circle_left(179.35f, dy, SCREEN), .inner = circle_left(137.5f, dy, SCREEN) };
        for (int x = 0; x < SCREEN; ++x) frame[y * SCREEN + x] = background;
    }
    return true;
}

static rotation_t make_rotation(float angle, int width)
{
    return (rotation_t) {
        .cosine = (int)lroundf(cosf(angle) * FIXED_ONE),
        .sine = (int)lroundf(sinf(angle) * FIXED_ONE),
        .center = width * (FIXED_ONE / 2),
    };
}

static void IRAM_ATTR paint_span(uint16_t *target, const uint16_t *texture, const texture_offsets_t *offsets,
                                rotation_t rotation, int y, int start, int end)
{
    const int row = 2 * y - (SCREEN - 1);
    const int column = 2 * start - (SCREEN - 1);
    int u = rotation.center + (column * rotation.cosine + row * rotation.sine) / 2;
    int v = rotation.center + (row * rotation.cosine - column * rotation.sine) / 2;
    for (int x = start; x < end; ++x) {
        target[x] = texture[offsets->y[v >> SHIFT] + offsets->x[u >> SHIFT]];
        u += rotation.cosine;
        v -= rotation.sine;
    }
}

static void draw_spindle(void)
{
    const int center = SCREEN / 2;
    for (int y = -22; y < 22; ++y) {
        uint16_t *row = frame + (y + center) * SCREEN + center;
        for (int x = -22; x < 22; ++x) {
            const int distance = (2 * x + 1) * (2 * x + 1) + (2 * y + 1) * (2 * y + 1);
            if (distance < 44 * 44) row[x] = distance < 40 * 40 ? spindle_color : spindle_outline;
        }
    }
}

void vinyl_frame_draw(float disc_angle, float ring_angle)
{
    if (!textures_ready) return;
    const rotation_t outer = make_rotation(ring_angle, SCREEN);
    const rotation_t inner = make_rotation(disc_angle, DISC);
    for (int y = 0; y < SCREEN; ++y) {
        const span_t span = spans[y];
        uint16_t *row = frame + y * SCREEN;
        if (span.inner < SCREEN / 2) {
            paint_span(row, ring, &ring_offsets, outer, y, span.outer, span.inner);
            paint_span(row, disc, &disc_offsets, inner, y, span.inner, SCREEN - span.inner);
            paint_span(row, ring, &ring_offsets, outer, y, SCREEN - span.inner, SCREEN - span.outer);
        } else {
            paint_span(row, ring, &ring_offsets, outer, y, span.outer, SCREEN - span.outer);
        }
    }
    draw_spindle();
}

void vinyl_frame_blit(lv_draw_ctx_t *context)
{
    /* The active screen and BSP framebuffer are both opaque RGB565. */
    const lv_area_t display = {0, 0, SCREEN - 1, SCREEN - 1};
    const lv_area_t *buffer = context->buf_area;
    lv_area_t clip;
    if (!frame || !_lv_area_intersect(&clip, context->clip_area, &display)) return;
    const int width = lv_area_get_width(&clip);
    const int rows = lv_area_get_height(&clip);
    const int stride = lv_area_get_width(buffer);
    uint16_t *target = (uint16_t *)context->buf + (clip.y1 - buffer->y1) * stride + clip.x1 - buffer->x1;
    const uint16_t *source = frame + clip.y1 * SCREEN + clip.x1;
    if (width == SCREEN && stride == SCREEN) {
        memcpy(target, source, (size_t)rows * SCREEN * sizeof(*source));
        return;
    }
    for (int y = 0; y < rows; ++y) {
        memcpy(target, source, (size_t)width * sizeof(*source));
        target += stride;
        source += SCREEN;
    }
}

bool vinyl_frame_present(void)
{
    return frame && sugarat_bsp_lcd_draw_bitmap_safe(0, 0, SCREEN, SCREEN, frame) == ESP_OK;
}
