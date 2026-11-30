/* Copyright (c) 2026 Deotaland. SPDX-License-Identifier: Apache-2.0 */
/** Shared CJK fallback for the social card's body and title fonts. */
#include "lvgl.h"
#include <string.h>
#ifdef ESP_PLATFORM
#include "esp_heap_caps.h"
#include "miniz.h"
#else
#include <zlib.h>
#endif

#include "sw_font_cjk_data.inc"

enum { BODY_PIXELS = 16, TITLE_PIXELS = 28, METRIC_BYTES = 6, CACHE_SLOTS = 127 };

typedef struct {
    uint16_t codepoint;
    uint16_t advance;
    uint8_t width, height;
    int8_t x, y;
    uint8_t bitmap[CJK_BITMAP_BYTES];
} cjk_glyph_t;

typedef struct {
    cjk_glyph_t glyphs[CACHE_SLOTS];
    uint8_t page[CJK_PAGE_BYTES];
    uint16_t offsets[CJK_PAGE_SIZE];
    unsigned loaded_page;
#ifdef ESP_PLATFORM
    tinfl_decompressor inflater;
#endif
} cjk_workspace_t;

/* LVGL resolves and consumes glyphs on the UI thread. The title bitmap is valid
 * until the next title bitmap lookup. The glyph cache holds text across redraws. */
static uint8_t title_bitmap[CJK_TITLE_BITMAP_BYTES];
static const unsigned body_pixels = BODY_PIXELS;
static const unsigned title_pixels = TITLE_PIXELS;

extern const lv_font_t sw_font_icon_16, sw_font_icon_28;

static cjk_workspace_t *get_workspace(void)
{
#ifdef ESP_PLATFORM
    /* Keep the decoder and cache out of the UI stack and the internal DMA heap.
     * The standalone firmware retains them until it restarts. */
    static cjk_workspace_t *workspace;
    if (!workspace) workspace = heap_caps_calloc(1, sizeof(*workspace), MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    return workspace;
#else
    static cjk_workspace_t workspace;
    return &workspace;
#endif
}

static size_t bitmap_bytes(unsigned width, unsigned height)
{
    return (width * height + 7) / 8;
}

static int scale_metric(int metric, int pixels)
{
    int scaled = metric * pixels;
    return (scaled + (scaled < 0 ? -BODY_PIXELS / 2 : BODY_PIXELS / 2)) / BODY_PIXELS;
}

static bool load_page(cjk_workspace_t *workspace, unsigned index)
{
    if (workspace->loaded_page == index + 1) return true;
    workspace->loaded_page = 0;
    const uint8_t *data = cjk_payload + cjk_page_offsets[index];
    size_t compressed_size = cjk_page_offsets[index + 1] - cjk_page_offsets[index];
    uint8_t *page = workspace->page;
#ifdef ESP_PLATFORM
    size_t size = sizeof(workspace->page);
    tinfl_init(&workspace->inflater);
    if (tinfl_decompress(&workspace->inflater, data, &compressed_size, page, page, &size,
                         TINFL_FLAG_PARSE_ZLIB_HEADER | TINFL_FLAG_USING_NON_WRAPPING_OUTPUT_BUF)
        != TINFL_STATUS_DONE) return false;
#else
    uLongf size = sizeof(workspace->page);
    if (uncompress(page, &size, data, compressed_size) != Z_OK) return false;
#endif
    if (size > sizeof(workspace->page)) return false;
    size_t offset = 0;
    for (unsigned glyph = 0; glyph < CJK_PAGE_SIZE; ++glyph) {
        if (size - offset < METRIC_BYTES) return false;
        const uint8_t *metrics = page + offset;
        size_t bytes = bitmap_bytes(metrics[2], metrics[3]);
        if (bytes > CJK_BITMAP_BYTES || bytes > size - offset - METRIC_BYTES) return false;
        if (bitmap_bytes(scale_metric(metrics[2], TITLE_PIXELS),
                         scale_metric(metrics[3], TITLE_PIXELS)) > CJK_TITLE_BITMAP_BYTES) return false;
        workspace->offsets[glyph] = (uint16_t)offset;
        offset += METRIC_BYTES + bytes;
    }
    if (offset != size) return false;
    workspace->loaded_page = index + 1;
    return true;
}

static const cjk_glyph_t *find_glyph(uint32_t codepoint)
{
    if (codepoint < CJK_FIRST || codepoint >= CJK_END) return NULL;
    cjk_workspace_t *workspace = get_workspace();
    if (!workspace) return NULL;
    cjk_glyph_t *glyph = &workspace->glyphs[codepoint % CACHE_SLOTS];
    if (glyph->codepoint == codepoint) return glyph;
    unsigned index = codepoint - CJK_FIRST;
    if (!load_page(workspace, index / CJK_PAGE_SIZE)) return NULL;
    const uint8_t *record = workspace->page + workspace->offsets[index % CJK_PAGE_SIZE];
    glyph->advance = (uint16_t)(record[0] | (record[1] << 8));
    glyph->width = record[2];
    glyph->height = record[3];
    glyph->x = (int8_t)record[4];
    glyph->y = (int8_t)record[5];
    memcpy(glyph->bitmap, record + METRIC_BYTES, bitmap_bytes(glyph->width, glyph->height));
    glyph->codepoint = (uint16_t)codepoint;
    return glyph;
}

static bool glyph_descriptor(const lv_font_t *font, lv_font_glyph_dsc_t *out,
                             uint32_t codepoint, uint32_t next)
{
    (void)next;
    const cjk_glyph_t *glyph = find_glyph(codepoint);
    if (!glyph) return false;
    unsigned pixels = *(const unsigned *)font->dsc;
    out->adv_w = (glyph->advance * pixels + 128) / 256;
    out->box_w = scale_metric(glyph->width, pixels);
    out->box_h = scale_metric(glyph->height, pixels);
    out->ofs_x = scale_metric(glyph->x, pixels);
    out->ofs_y = scale_metric(glyph->y, pixels);
    out->bpp = 1;
    out->is_placeholder = false;
    return true;
}

static const uint8_t *glyph_bitmap(const lv_font_t *font, uint32_t codepoint)
{
    const cjk_glyph_t *glyph = find_glyph(codepoint);
    if (!glyph) return NULL;
    unsigned pixels = *(const unsigned *)font->dsc;
    if (pixels == BODY_PIXELS) return glyph->bitmap;
    unsigned width = scale_metric(glyph->width, pixels);
    unsigned height = scale_metric(glyph->height, pixels);
    memset(title_bitmap, 0, bitmap_bytes(width, height));
    for (unsigned y = 0; y < height; ++y) {
        unsigned row = (y * glyph->height / height) * glyph->width;
        for (unsigned x = 0; x < width; ++x) {
            unsigned source = row + x * glyph->width / width;
            if (glyph->bitmap[source / 8] & (0x80 >> (source % 8))) {
                unsigned target = y * width + x;
                title_bitmap[target / 8] |= 0x80 >> (target % 8);
            }
        }
    }
    return title_bitmap;
}

const lv_font_t sw_font_cjk_body = {
    .get_glyph_dsc = glyph_descriptor, .get_glyph_bitmap = glyph_bitmap,
    .dsc = &body_pixels, .fallback = &sw_font_icon_16,
};

const lv_font_t sw_font_cjk_title = {
    .get_glyph_dsc = glyph_descriptor, .get_glyph_bitmap = glyph_bitmap,
    .dsc = &title_pixels, .fallback = &sw_font_icon_28,
};
