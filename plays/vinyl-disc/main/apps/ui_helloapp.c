#include "../sugarat_platform.h"
/* Copyright (c) 2026 SDGOODS. SPDX-License-Identifier: Apache-2.0 */
#include "ui_helloapp.h"

#include <math.h>
#include <stdatomic.h>
#include <stdint.h>
#include <stdlib.h>

#include "esp_log.h"
#include "esp_timer.h"
#include "lvgl.h"
#include "sugarat_device.h"
#include "sugarat_audio.h"
#include "vinyl_albums.h"
#include "vinyl_audio_asset.h"
#include "vinyl_frame.h"
#include "vinyl_packed.h"

#define CENTER 180
#define TAU 6.283185307f
#define MOTOR_SPEED (TAU * .38f)
#define FRAME_US 33333
#define AUDIO_ONE 4096
#define AUDIO_NORMAL INT32_MAX
#define AUDIO_GAIN_STEP 64

_Static_assert(VINYL_MAX_SAMPLES <= (INT32_MAX - 3 * AUDIO_ONE) / AUDIO_ONE,
               "The PCM loop and maximum scratch advance must fit the signed cursor");

_Static_assert(VINYL_ALBUM_COUNT == VINYL_PACKED_ALBUM_COUNT, "Album assets must cover each record");

static const char *TAG = "vinyl_disc";
static lv_obj_t *screen, *spindle, *play_mark, *title;
static bool frame_available;
static unsigned album;
static bool playing, dragging, has_angle, frame_dirty, frame_moving;
static lv_point_t origin, previous;
static unsigned tap_time, motion_time, title_time;
static int64_t last_frame_us, next_frame_us;
static int64_t profile_start_us, profile_work_us, profile_max_us;
static unsigned profile_frames, profile_direct_frames;
static float angle, ring_angle, velocity, last_angle, path_length;
static atomic_int audio_speed;
static atomic_uint audio_album;

static bool audio_render(int16_t *samples, size_t count, void *arg)
{
    (void)arg;
    static int32_t cursor, speed, gain;
    static unsigned current_album;
    const unsigned requested_album = atomic_load_explicit(&audio_album, memory_order_relaxed);
    if (current_album != requested_album) {
        current_album = requested_album;
        cursor = 0;
    }
    const int target = atomic_load_explicit(&audio_speed, memory_order_relaxed);
    const bool normal = target == AUDIO_NORMAL;
    const unsigned track_samples = vinyl_loops[current_album].count;
    const int32_t audio_length = (int32_t)track_samples * AUDIO_ONE;
    const unsigned track_start = vinyl_loops[current_album].offset;
    for (size_t i = 0; i < count; ++i) {
        if (normal) {
            speed = AUDIO_ONE;
        } else {
            const int difference = target - speed;
            speed += difference / 48 + (difference > 0) - (difference < 0);
        }
        if (speed == 0) {
            samples[i] = 0;
            gain = 0;
            continue;
        }
        const unsigned offset = cursor / AUDIO_ONE;
        const unsigned next = offset + 1 < track_samples ? offset + 1 : 0;
        const int mix = cursor % AUDIO_ONE;
        const int first = vinyl_audio_sample(track_start + offset);
        const int signal = mix ? first + (vinyl_audio_sample(track_start + next) - first) * mix / AUDIO_ONE : first;
        const int magnitude = speed < 0 ? -speed : speed;
        const int wanted_gain = magnitude < AUDIO_ONE / 4 ? magnitude * 4 : AUDIO_ONE;
        const int change = wanted_gain - gain;
        gain += change > AUDIO_GAIN_STEP ? AUDIO_GAIN_STEP : change < -AUDIO_GAIN_STEP ? -AUDIO_GAIN_STEP : change;
        samples[i] = (int16_t)(signal * gain / AUDIO_ONE);
        cursor += speed;
        if (cursor >= audio_length) cursor -= audio_length;
        if (cursor < 0) cursor += audio_length;
    }
    return speed != 0 || target != 0;
}

static void update_audio(float rotation_speed)
{
    const float rate = fmaxf(-2.7f, fminf(2.7f, rotation_speed / MOTOR_SPEED));
    atomic_store_explicit(&audio_speed, (int)(rate * AUDIO_ONE), memory_order_relaxed);
}

static void update_transport_audio(void)
{
    if (dragging) {
        update_audio(velocity);
    } else {
        atomic_store_explicit(&audio_speed, playing ? AUDIO_NORMAL : 0, memory_order_relaxed);
    }
}

void vinyl_audio_start(void)
{
    sugarat_audio_config_t config = sugarat_audio_default_config();
    config.record_max_ms = 1000;
    config.tx_dma_blocks = 6;
    config.realtime_playback = true;
    esp_err_t error = sugarat_audio_init(&config);
    if (error == ESP_OK) {
        const sugarat_audio_stream_config_t stream = { .render = audio_render, .playback_only = true };
        error = sugarat_audio_stream_start(&stream);
    }
    if (error != ESP_OK) ESP_LOGE(TAG, "Audio unavailable: %s", esp_err_to_name(error));
    else ESP_LOGI(TAG, "Vinyl ADPCM stream ready at %u Hz", SUGARAT_AUDIO_SAMPLE_RATE);
}

static float wrap_angle(float value)
{
    if (value >= TAU) return value - TAU;
    if (value < 0.0f) return value + TAU;
    return value;
}

static void rotate_disc(float change)
{
    angle = wrap_angle(angle + change);
    ring_angle = wrap_angle(ring_angle + change * .42f);
    frame_dirty = true;
}

static void pick_record(int direction)
{
    const unsigned next = (album + VINYL_ALBUM_COUNT + direction) % VINYL_ALBUM_COUNT;
    if (frame_available && !vinyl_frame_select(next, vinyl_colors[next])) {
        ESP_LOGE(TAG, "Unable to decode record %u", next + 1);
        return;
    }
    album = next;
    atomic_store_explicit(&audio_album, album, memory_order_relaxed);
    frame_dirty = true;
    lv_obj_set_style_bg_color(spindle, lv_color_hex(vinyl_colors[album]), 0);
    if (direction) {
        lv_label_set_text(title, vinyl_titles[album]);
        lv_obj_clear_flag(title, LV_OBJ_FLAG_HIDDEN);
        title_time = lv_tick_get();
        ESP_LOGI(TAG, "Disc %u: %s", album + 1, vinyl_titles[album]);
    }
}

static void pause_disc(void)
{
    playing = false;
    dragging = false;
    velocity = 0.0f;
    update_audio(0.0f);
    sugarat_bsp_lvgl_fast_loop(false);
}

static void resume_disc(void)
{
    last_frame_us = esp_timer_get_time();
    next_frame_us = last_frame_us;
}

static void touch(lv_event_t *event)
{
    const lv_event_code_t code = lv_event_get_code(event);
    if (code == LV_EVENT_PRESS_LOST) {
        dragging = false;
        update_transport_audio();
        return;
    }
    lv_indev_t *indev = lv_indev_get_act();
    if (!indev) return;
    lv_point_t point;
    lv_indev_get_point(indev, &point);
    const unsigned now = lv_tick_get();
    const float x = point.x - CENTER, y = point.y - CENTER;
    const bool valid_angle = x * x + y * y >= 16.0f * 16.0f;

    if (code == LV_EVENT_PRESSED) {
        dragging = true;
        has_angle = valid_angle;
        last_angle = valid_angle ? atan2f(y, x) : 0.0f;
        path_length = 0;
        origin = previous = point;
        tap_time = motion_time = now;
        velocity = 0;
        update_audio(0.0f);
        sugarat_bsp_lvgl_fast_loop(true);
        return;
    }
    if (!dragging) return;
    if (code == LV_EVENT_PRESSING) {
        path_length += hypotf(point.x - previous.x, point.y - previous.y);
        previous = point;
        if (!valid_angle) {
            has_angle = false;
            return;
        }
        const float next = atan2f(y, x);
        if (has_angle) {
            float change = next - last_angle;
            if (change > TAU / 2) change -= TAU;
            if (change < -TAU / 2) change += TAU;
            if (fabsf(change) > .004f) {
                const float dt = fmaxf(.012f, (now - motion_time) * .001f);
                rotate_disc(change);
                velocity = fmaxf(-MOTOR_SPEED * 2.7f, fminf(MOTOR_SPEED * 2.7f, change / dt));
                update_audio(velocity);
                motion_time = now;
            }
        }
        has_angle = true;
        last_angle = next;
        return;
    }
    if (code == LV_EVENT_RELEASED) {
        dragging = false;
        const int dx = point.x - origin.x, dy = point.y - origin.y;
        if (abs(dx) > 55 && abs(dx) > abs(dy) * 1.45f && now - tap_time < 380) {
            pick_record(dx < 0 ? 1 : -1);
        } else if (path_length < 12 && now - tap_time < 300) {
            playing = !playing;
            profile_frames = 0;
            profile_direct_frames = 0;
            profile_start_us = profile_work_us = profile_max_us = 0;
            ESP_LOGI(TAG, "%s", playing ? "Spin" : "Brake");
        }
        update_transport_audio();
    }
}

static void draw_play_mark(lv_event_t *event)
{
    lv_obj_t *object = lv_event_get_target(event);
    lv_area_t area;
    lv_obj_get_coords(object, &area);
    const lv_point_t points[] = {{area.x1 + 5, area.y1 + 4}, {area.x1 + 16, area.y1 + 11},
                                 {area.x1 + 5, area.y1 + 18}};
    lv_draw_rect_dsc_t style;
    lv_draw_rect_dsc_init(&style);
    style.bg_color = lv_color_hex(0x231624);
    style.bg_opa = LV_OPA_COVER;
    lv_draw_polygon(lv_event_get_draw_ctx(event), &style, points, 3);
}

static void draw_background(lv_event_t *event)
{
    vinyl_frame_blit(lv_event_get_draw_ctx(event));
}

static bool has_visible_children(lv_obj_t *parent)
{
    const uint32_t count = lv_obj_get_child_cnt(parent);
    for (uint32_t i = 0; i < count; ++i) {
        if (!lv_obj_has_flag(lv_obj_get_child(parent, i), LV_OBJ_FLAG_HIDDEN)) return true;
    }
    return false;
}

static bool can_present_directly(void)
{
    return lv_obj_has_flag(play_mark, LV_OBJ_FLAG_HIDDEN) &&
           lv_obj_has_flag(title, LV_OBJ_FLAG_HIDDEN) &&
           !sugarat_bsp_cc_is_open() &&
           !has_visible_children(lv_layer_top()) && !has_visible_children(lv_layer_sys());
}

void ui_helloapp_start(void)
{
    if (!screen) {
        screen = lv_obj_create(NULL);
        lv_obj_set_style_bg_color(screen, lv_color_hex(0x0d0c11), 0);
        lv_obj_clear_flag(screen, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_add_flag(screen, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_PRESS_LOCK);
        frame_available = vinyl_frame_create();
        if (frame_available) {
            lv_obj_set_style_bg_opa(screen, LV_OPA_TRANSP, 0);
            lv_obj_add_event_cb(screen, draw_background, LV_EVENT_DRAW_MAIN, NULL);
        } else {
            ESP_LOGE(TAG, "Unable to allocate the RGB565 framebuffer");
        }
        spindle = lv_obj_create(screen);
        lv_obj_remove_style_all(spindle);
        lv_obj_clear_flag(spindle, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);
        lv_obj_set_size(spindle, 44, 44);
        lv_obj_set_style_radius(spindle, LV_RADIUS_CIRCLE, 0);
        lv_obj_set_style_border_width(spindle, 2, 0);
        lv_obj_set_style_border_color(spindle, lv_color_hex(0x18131b), 0);
        lv_obj_set_style_bg_opa(spindle, LV_OPA_COVER, 0);
        lv_obj_center(spindle);
        play_mark = lv_obj_create(spindle);
        lv_obj_remove_style_all(play_mark);
        lv_obj_clear_flag(play_mark, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);
        lv_obj_set_size(play_mark, 22, 22);
        lv_obj_center(play_mark);
        lv_obj_add_event_cb(play_mark, draw_play_mark, LV_EVENT_DRAW_MAIN, NULL);

        title = lv_label_create(screen);
        lv_obj_set_style_text_color(title, lv_color_white(), 0);
        lv_obj_set_style_bg_color(title, lv_color_hex(0x18131b), 0);
        lv_obj_set_style_bg_opa(title, LV_OPA_80, 0);
        lv_obj_set_style_pad_hor(title, 12, 0);
        lv_obj_set_style_pad_ver(title, 5, 0);
        lv_obj_set_style_radius(title, 16, 0);
        lv_obj_align(title, LV_ALIGN_BOTTOM_MID, 0, -47);
        lv_obj_add_flag(title, LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_event_cb(screen, touch, LV_EVENT_PRESSED, NULL);
        lv_obj_add_event_cb(screen, touch, LV_EVENT_PRESSING, NULL);
        lv_obj_add_event_cb(screen, touch, LV_EVENT_RELEASED, NULL);
        lv_obj_add_event_cb(screen, touch, LV_EVENT_PRESS_LOST, NULL);
        pick_record(0);
        const int64_t start_us = esp_timer_get_time();
        vinyl_frame_draw(angle, ring_angle);
        frame_dirty = false;
        ESP_LOGI(TAG, "RGB565 composition: %ld us", (long)(esp_timer_get_time() - start_us));
        ESP_LOGI(TAG, "360x360 picture disc ready, %d records", VINYL_ALBUM_COUNT);
        /* This unit times out waiting for TE. Keep animation off that blocking path. */
        sugarat_bsp_lcd_te_enable(false);
    }
    lv_scr_load(screen);
    sugarat_bsp_app_shell_bind(screen);
    sugarat_bsp_app_shell_set_pause_cb(pause_disc);
    sugarat_bsp_app_shell_set_resume_cb(resume_disc);
    resume_disc();
}

void ui_helloapp_poll(void)
{
    if (!screen || lv_scr_act() != screen) return;
    const int64_t now_us = esp_timer_get_time();
    if (now_us < next_frame_us) return;
    const float dt = fminf(.1f, (now_us - last_frame_us) * .000001f);
    last_frame_us = now_us;
    next_frame_us += FRAME_US;
    if (next_frame_us <= now_us) next_frame_us = now_us + FRAME_US;
    const unsigned now = lv_tick_get();
    if (dragging) {
        if (now - motion_time > 85) velocity = 0;
    } else {
        const float target = playing ? MOTOR_SPEED : 0;
        velocity += (target - velocity) * fminf(1, dt * (playing ? 5.5f : 3.4f));
        if (!playing && fabsf(velocity) < .015f) velocity = 0;
        if (velocity != 0) rotate_disc(velocity * dt);
    }
    update_transport_audio();
    sugarat_bsp_lvgl_fast_loop(playing || dragging || velocity != 0);
    if (playing || fabsf(velocity) >= .1f) lv_obj_add_flag(play_mark, LV_OBJ_FLAG_HIDDEN);
    else lv_obj_clear_flag(play_mark, LV_OBJ_FLAG_HIDDEN);
    if (now - title_time > 1500) lv_obj_add_flag(title, LV_OBJ_FLAG_HIDDEN);
    const bool moving = playing || dragging || velocity != 0;
    if ((frame_dirty || frame_moving != moving) && frame_available) {
        const int64_t render_start = esp_timer_get_time();
        vinyl_frame_draw(angle, ring_angle);
        frame_moving = moving;
        frame_dirty = false;
        /* Use the BSP's synchronous DMA staging when the record is the only thing on screen.
           Keep the LVGL path for the spindle mark, track title and system overlays. */
        const bool direct = moving && can_present_directly() && vinyl_frame_present();
        if (!direct) {
            lv_obj_invalidate(screen);
            lv_refr_now(NULL);
        }
        if (playing && !dragging && profile_frames < 30) {
            const int64_t elapsed = esp_timer_get_time() - render_start;
            if (!profile_frames) profile_start_us = render_start;
            profile_work_us += elapsed;
            profile_direct_frames += direct;
            if (elapsed > profile_max_us) profile_max_us = elapsed;
            if (++profile_frames == 30) {
                const int64_t interval = render_start - profile_start_us;
                ESP_LOGI(TAG, "30 frames: %ld.%ld fps, render avg %ld us, max %ld us, direct %u/30",
                         (long)(29000000 / interval), (long)((290000000 / interval) % 10),
                         (long)(profile_work_us / 30), (long)profile_max_us, profile_direct_frames);
            }
        }
    }
}

