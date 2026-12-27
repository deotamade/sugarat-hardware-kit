#include "../sugarat_platform.h"
/* SPDX-License-Identifier: Apache-2.0 */
#include "ui_orbit.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "esp_log.h"
#include "esp_random.h"
#include "esp_system.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include "lvgl.h"
#include "nvs.h"
#include "orbit_motion.h"
#include "orbit_songs.h"
#include "orbit_sound.h"
#include "sugarat_device.h"
#include "sugarat_imu.h"

#define CX 180
#define CY 183
#define DISC_R 87
#define DISC_MARGIN 9
#define HUB_R 20
#define HUB_TAP_R 38
#define PIN_MIN_R 34
#define PIN_MAX_R 81
#define CRANK_SLOP 12
#define CONTROL_SLOP 26
#define CONTROL_TAP_MS 850
#define SWIPE_DISTANCE 58
#define SWIPE_BAND 43
#define SWIPE_DRIFT 24
#define DUST_TOP 274
#define DUST_WIDTH 128
#define DUST_HEIGHT 30
#define DUST_HIT_PADDING 10
#define ARROW_OFFSET 110
#define ARROW_HIT_HALF_W 34
#define ARROW_HIT_HALF_H 40
#define STAR_LIMIT 16
#define DUST_LIMIT 36
#define SAVE_VERSION 1
#define CUSTOM_COLOR 0x9bf5e1

typedef struct {
    uint8_t step, midi;
} planted_star_t;

typedef struct {
    uint8_t count;
    planted_star_t stars[STAR_LIMIT];
} constellation_t;

typedef struct {
    uint8_t version, sign;
    constellation_t custom[ORBIT_SONG_COUNT];
} orbit_save_t;

typedef struct {
    orbit_save_t data;
    unsigned revision;
} save_request_t;

typedef struct {
    float x, y, vx, vy, life;
    uint8_t color, radius;
} particle_t;

typedef enum {
    CONTROL_NONE,
    CONTROL_PLAY,
    CONTROL_PREVIOUS,
    CONTROL_NEXT,
} orbit_control_t;

static const char *TAG = "orbit";
static lv_obj_t *s_screen, *s_disc, *s_title, *s_subtitle;
static lv_obj_t *s_dust_button, *s_prev_arrow, *s_next_arrow;
static orbit_save_t s_save = { .version = SAVE_VERSION };
static unsigned s_save_revision;
static unsigned s_saved_revision;
static QueueHandle_t s_save_queue;
static SemaphoreHandle_t s_save_lock;
static StaticSemaphore_t s_save_lock_storage;
static orbit_motion_t s_motion = { .direction = 1 };
static orbit_motion_t s_display_motion;
static SemaphoreHandle_t s_clock_lock;
static StaticSemaphore_t s_clock_lock_storage;
static TaskHandle_t s_clock_task;
static bool s_auto_held, s_playback_paused, s_display_playing;
static particle_t s_particles[DUST_LIMIT];
static unsigned s_particle_cursor;
static float s_unit_x[ORBIT_STEPS], s_unit_y[ORBIT_STEPS];
static bool s_paused, s_dragging, s_cranking, s_has_angle, s_dusting;
static bool s_swipe_path;
static orbit_control_t s_pressed_control;
static bool s_dust_streamed;
static bool s_display_flash_active;
static uint32_t s_frame_tick, s_press_tick, s_touch_tick, s_dust_tick, s_wind_tick, s_shakes;
static int64_t s_flash_us, s_display_flash_us;
static uint8_t s_flash_step, s_display_flash_step;
static lv_point_t s_touch_origin;
static float s_touch_angle;

static const orbit_song_t *song(void)
{
    return &orbit_songs[s_save.sign];
}

static void lock_clock(void)
{
    if (s_clock_lock) {
        xSemaphoreTake(s_clock_lock, portMAX_DELAY);
    }
}

static void unlock_clock(void)
{
    if (s_clock_lock) {
        xSemaphoreGive(s_clock_lock);
    }
}

static bool motion_active(void)
{
    return s_motion.velocity != 0.0f || s_motion.spring != 0.0f;
}

static void wake_clock(void)
{
    if (s_clock_task) {
        xTaskNotifyGive(s_clock_task);
    }
}

static void invalidate_disc(void)
{
    lock_clock();
    s_display_motion = s_motion;
    s_display_playing = !s_playback_paused && motion_active();
    s_display_flash_us = s_flash_us;
    s_display_flash_step = s_flash_step;
    unlock_clock();
    s_display_flash_active = s_display_flash_us && esp_timer_get_time() - s_display_flash_us < 150000;
    lv_obj_invalidate(s_disc);
}

static bool scale_contains(const uint8_t *scale, uint8_t note)
{
    for (int i = 0; i < ORBIT_SCALE_LEN; i++) {
        if (scale[i] == note) {
            return true;
        }
    }
    return false;
}

static void write_save(const save_request_t *request)
{
    xSemaphoreTake(s_save_lock, portMAX_DELAY);
    if (request->revision > s_saved_revision) {
        nvs_handle_t handle;
        esp_err_t err = nvs_open("orbit", NVS_READWRITE, &handle);
        if (err == ESP_OK) {
            err = nvs_set_blob(handle, "stars", &request->data, sizeof(request->data));
            if (err == ESP_OK) {
                err = nvs_commit(handle);
            }
            nvs_close(handle);
        }
        if (err == ESP_OK) {
            s_saved_revision = request->revision;
        } else {
            ESP_LOGW(TAG, "save failed: %s", esp_err_to_name(err));
        }
    }
    xSemaphoreGive(s_save_lock);
}

static void save_task(void *arg)
{
    (void)arg;
    save_request_t pending;
    for (;;) {
        xQueueReceive(s_save_queue, &pending, portMAX_DELAY);
        while (xQueueReceive(s_save_queue, &pending, pdMS_TO_TICKS(250)) == pdTRUE) {
            /* Save the latest selection after a series of swipes. */
        }
        write_save(&pending);
    }
}

static void flush_stars_on_restart(void)
{
    lock_clock();
    const save_request_t pending = { .data = s_save, .revision = s_save_revision };
    unlock_clock();
    write_save(&pending);
}

static void load_stars(void)
{
    nvs_handle_t handle;
    if (nvs_open("orbit", NVS_READONLY, &handle) == ESP_OK) {
        orbit_save_t stored;
        size_t size = sizeof(stored);
        if (nvs_get_blob(handle, "stars", &stored, &size) == ESP_OK &&
            size == sizeof(stored) && stored.version == SAVE_VERSION && stored.sign < ORBIT_SONG_COUNT) {
            s_save.sign = stored.sign;
            for (int i = 0; i < ORBIT_SONG_COUNT; i++) {
                const constellation_t *from = &stored.custom[i];
                constellation_t *to = &s_save.custom[i];
                for (int j = 0; j < from->count && j < STAR_LIMIT; j++) {
                    const planted_star_t star = from->stars[j];
                    if (star.step < ORBIT_STEPS && scale_contains(orbit_songs[i].custom_scale, star.midi)) {
                        to->stars[to->count++] = star;
                    }
                }
            }
        }
        nvs_close(handle);
    }
    s_save_lock = xSemaphoreCreateMutexStatic(&s_save_lock_storage);
    const esp_err_t err = esp_register_shutdown_handler(flush_stars_on_restart);
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "restart save hook unavailable: %s", esp_err_to_name(err));
    }
    s_save_queue = xQueueCreate(1, sizeof(save_request_t));
    if (!s_save_queue || xTaskCreate(save_task, "orbit_save", 3072, NULL, 3, NULL) != pdPASS) {
        ESP_LOGW(TAG, "star storage task unavailable");
        if (s_save_queue) {
            vQueueDelete(s_save_queue);
            s_save_queue = NULL;
        }
    }
}

static float pin_radius(uint8_t midi)
{
    const uint8_t *scale = song()->custom_scale;
    const float low = scale[0] - 14;
    const float high = scale[ORBIT_SCALE_LEN - 1] + 9;
    const float part = fminf(1.0f, fmaxf(0.0f, (midi - low) / (high - low)));
    return PIN_MIN_R + part * (PIN_MAX_R - PIN_MIN_R);
}

static void pin_position(uint8_t step, uint8_t midi, float cos_angle, float sin_angle, float *x, float *y)
{
    const float radius = pin_radius(midi);
    *x = CX + radius * (cos_angle * s_unit_x[step] + sin_angle * s_unit_y[step]);
    *y = CY + radius * (sin_angle * s_unit_x[step] - cos_angle * s_unit_y[step]);
}

static void trigger_step(uint8_t step, uint16_t delay_ms)
{
    const orbit_song_t *active = song();
    const constellation_t *custom = &s_save.custom[s_save.sign];
    const float accent = (step % 16 == 0) ? 1.08f :
                         (step % 8 == 0)  ? 1.02f :
                         (step % 4 == 0)  ? 0.97f : 0.90f;
    bool played = false;
    for (int i = 0; i < active->note_count; i++) {
        const orbit_note_t *note = &active->notes[i];
        if (note->step == step) {
            const float base = note->role ? 0.68f : 0.36f;
            orbit_sound_note(note->midi, active->timbre, base * accent, delay_ms);
            played = true;
        }
    }
    for (int i = 0; i < custom->count; i++) {
        if (custom->stars[i].step == step) {
            orbit_sound_note(custom->stars[i].midi, active->timbre, 0.47f * accent, delay_ms);
            played = true;
        }
    }
    if (played) {
        s_flash_step = step;
        s_flash_us = esp_timer_get_time();
    }
}

static bool advance_clock(float dt)
{
    lock_clock();
    const bool enabled = !s_paused && !s_auto_held && !s_playback_paused;
    if (enabled && motion_active() && dt > 0.0f) {
        orbit_motion_coast(&s_motion, song()->base_rev_per_sec * ORBIT_TAU, dt, trigger_step);
    }
    const bool running = enabled && motion_active();
    unlock_clock();
    return running;
}

static void playback_clock(void *arg)
{
    (void)arg;
    TickType_t wake = xTaskGetTickCount();
    int64_t previous = esp_timer_get_time();
    for (;;) {
        const int64_t now = esp_timer_get_time();
        if (!advance_clock(fminf(0.08f, (now - previous) * 0.000001f))) {
            ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
            wake = xTaskGetTickCount();
            previous = esp_timer_get_time();
            continue;
        }
        previous = now;
        if (xTaskDelayUntil(&wake, 1) == pdFALSE) {
            wake = xTaskGetTickCount();
        }
    }
}

static void circle(lv_draw_ctx_t *ctx, int x, int y, int radius, uint32_t color, lv_opa_t opacity, int border)
{
    lv_draw_rect_dsc_t dsc;
    lv_draw_rect_dsc_init(&dsc);
    dsc.radius = LV_RADIUS_CIRCLE;
    dsc.bg_color = dsc.border_color = lv_color_hex(color);
    dsc.bg_opa = border ? LV_OPA_TRANSP : opacity;
    dsc.border_opa = opacity;
    dsc.border_width = border;
    const lv_area_t area = {x - radius, y - radius, x + radius, y + radius};
    lv_draw_rect(ctx, &dsc, &area);
}

static void line(lv_draw_ctx_t *ctx, int x0, int y0, int x1, int y1, uint32_t color, lv_opa_t opacity, int width)
{
    lv_draw_line_dsc_t dsc;
    lv_draw_line_dsc_init(&dsc);
    dsc.color = lv_color_hex(color);
    dsc.opa = opacity;
    dsc.width = width;
    const lv_point_t a = {x0, y0};
    const lv_point_t b = {x1, y1};
    lv_draw_line(ctx, &dsc, &a, &b);
}

static void draw_dust(lv_draw_ctx_t *ctx, const orbit_song_t *active)
{
    for (int i = 0; i < DUST_LIMIT; i++) {
        const particle_t *p = &s_particles[i];
        if (p->life > 0) {
            circle(ctx, p->x, p->y, p->radius, active->dust_colors[p->color],
                   (lv_opa_t)(240 * fminf(1.0f, p->life)), 0);
        }
    }
}

static void draw_play_icon(lv_draw_ctx_t *ctx)
{
    line(ctx, CX - 3, CY - 4, CX + 5, CY, 0x18121f, LV_OPA_COVER, 2);
    line(ctx, CX + 5, CY, CX - 3, CY + 4, 0x18121f, LV_OPA_COVER, 2);
    line(ctx, CX - 3, CY + 4, CX - 3, CY - 4, 0x18121f, LV_OPA_COVER, 2);
}

static void draw_disc(lv_event_t *event)
{
    lv_draw_ctx_t *ctx = lv_event_get_draw_ctx(event);
    const orbit_song_t *active = song();
    const constellation_t *custom = &s_save.custom[s_save.sign];
    const float angle = s_display_motion.step * (ORBIT_TAU / ORBIT_STEPS);
    const float ca = cosf(angle), sa = sinf(angle);
    const bool flash = s_display_flash_active;
    circle(ctx, CX, CY, DISC_R, 0x080e1b, LV_OPA_70, 0);
    circle(ctx, CX, CY, DISC_R, active->ring_color, LV_OPA_COVER, 2);
    circle(ctx, CX, CY, DISC_R - 5, active->ring_color, LV_OPA_50, 1);
    circle(ctx, CX, CY, 57, active->ring_color, LV_OPA_30, 1);
    circle(ctx, CX, CY, 32, active->ring_color, LV_OPA_40, 1);

    for (int i = 0; i < ORBIT_STEPS; i += 2) {
        const float x = ca * s_unit_x[i] - sa * s_unit_y[i];
        const float y = sa * s_unit_x[i] + ca * s_unit_y[i];
        const int inner = DISC_R - (i % 8 == 0 ? 7 : 4);
        line(ctx, CX + inner * x, CY + inner * y, CX + (DISC_R - 2) * x, CY + (DISC_R - 2) * y,
             active->accent_color, i % 8 == 0 ? LV_OPA_80 : LV_OPA_40, 1);
    }

    lv_point_t points[ORBIT_MAX_CONST_PTS];
    for (int i = 0; i < active->pt_count; i++) {
        const orbit_pt_t *pt = &active->pts[i];
        points[i].x = CX + 0.98f * (pt->x * ca - pt->y * sa);
        points[i].y = CY + 0.98f * (pt->x * sa + pt->y * ca);
    }
    for (int i = 0; i < active->edge_count; i++) {
        const lv_point_t a = points[active->edges[i].a];
        const lv_point_t b = points[active->edges[i].b];
        line(ctx, a.x, a.y, b.x, b.y, active->harmony_color, LV_OPA_50, 1);
    }
    for (int i = 0; i < active->pt_count; i++) {
        circle(ctx, points[i].x, points[i].y, 3, active->star_color, LV_OPA_30, 0);
        circle(ctx, points[i].x, points[i].y, 1, active->star_color, LV_OPA_COVER, 0);
    }
    for (int i = 0; i < active->note_count; i++) {
        const orbit_note_t *note = &active->notes[i];
        float x, y;
        pin_position(note->step, note->midi, ca, sa, &x, &y);
        const bool struck = flash && note->step == s_display_flash_step;
        circle(ctx, x, y, struck ? 3 : 1, note->role ? active->accent_color : active->harmony_color,
               struck ? LV_OPA_COVER : note->role ? LV_OPA_70 : LV_OPA_40, 0);
    }
    for (int i = 0; i < custom->count; i++) {
        const planted_star_t *star = &custom->stars[i];
        float x, y;
        pin_position(star->step, star->midi, ca, sa, &x, &y);
        circle(ctx, x, y, 5, CUSTOM_COLOR, LV_OPA_50, 1);
        circle(ctx, x, y, flash && star->step == s_display_flash_step ? 3 : 2, CUSTOM_COLOR, LV_OPA_COVER, 0);
    }

    draw_dust(ctx, active);
    line(ctx, CX + DISC_R - 7, CY, CX + DISC_R + 8, CY, active->accent_color, LV_OPA_COVER, 2);
    circle(ctx, CX, CY, HUB_R + 7, active->ring_color, LV_OPA_70, 1);
    for (int i = 0; i < 16; i++) {
        const int point = (i * 4 + 48) % ORBIT_STEPS;
        circle(ctx, CX + 25 * s_unit_x[point], CY + 25 * s_unit_y[point], 1, active->accent_color,
               i < (int)ceilf(s_display_motion.spring * 16) ? LV_OPA_COVER : LV_OPA_20, 0);
    }
    circle(ctx, CX, CY, HUB_R + (s_pressed_control == CONTROL_PLAY ? 3 : 0),
           active->accent_color, LV_OPA_COVER, 0);
    circle(ctx, CX, CY, HUB_R - 4, active->sky_bg, LV_OPA_COVER, 1);
    if (s_display_playing) {
        line(ctx, CX - 3, CY - 4, CX - 3, CY + 4, 0x18121f, LV_OPA_COVER, 2);
        line(ctx, CX + 3, CY - 4, CX + 3, CY + 4, 0x18121f, LV_OPA_COVER, 2);
    } else {
        draw_play_icon(ctx);
    }
}

static void scatter(float x, float y, int count, bool wind)
{
    for (int i = 0; i < count; i++) {
        const uint32_t random = esp_random();
        const unsigned angle = random % ORBIT_STEPS;
        const float speed = 22 + ((random >> 6) % 51);
        particle_t *p = &s_particles[s_particle_cursor++ % DUST_LIMIT];
        *p = (particle_t){
            .x = x, .y = y,
            .vx = s_unit_x[angle] * speed + (wind ? 36 : 0),
            .vy = s_unit_y[angle] * speed - 12,
            .life = 0.45f + 0.012f * ((random >> 13) % 51),
            .color = (random >> 19) % 3, .radius = 1 + ((random >> 21) & 1),
        };
    }
}

static void nudge(float amount)
{
    lock_clock();
    if (!s_dragging && !s_playback_paused) {
        const float target = song()->base_rev_per_sec * ORBIT_TAU * 0.55f;
        s_motion.spring = fminf(1.0f, s_motion.spring + amount);
        s_motion.velocity = s_motion.direction * fmaxf(fabsf(s_motion.velocity), target);
    }
    unlock_clock();
    wake_clock();
}

static void burst(void)
{
    const orbit_song_t *active = song();
    const unsigned start = esp_random() % 3u;
    for (int i = 0; i < 6; i++) {
        orbit_sound_note(active->stardust_scale[start + i], ORBIT_TIMBRE_CELESTA, 0.34f, i * 68);
    }
    scatter(CX + 20, CY - 25, 28, false);
    nudge(0.14f);
    invalidate_disc();
}

static void change_sign(int direction);
static void update_theme(void);

static orbit_control_t control_at(lv_point_t point)
{
    const int dx = point.x - CX, dy = point.y - CY;
    if (dx * dx + dy * dy <= HUB_TAP_R * HUB_TAP_R) {
        return CONTROL_PLAY;
    }
    if (abs(dx) > DISC_R && abs(abs(dx) - ARROW_OFFSET) <= ARROW_HIT_HALF_W &&
        abs(dy) <= ARROW_HIT_HALF_H) {
        return dx < 0 ? CONTROL_PREVIOUS : CONTROL_NEXT;
    }
    return CONTROL_NONE;
}

static void show_pressed_control(orbit_control_t control)
{
    if (control == s_pressed_control) {
        return;
    }
    const bool hub_changed = control == CONTROL_PLAY || s_pressed_control == CONTROL_PLAY;
    s_pressed_control = control;
    lv_obj_clear_state(s_prev_arrow, LV_STATE_PRESSED);
    lv_obj_clear_state(s_next_arrow, LV_STATE_PRESSED);
    if (control == CONTROL_PREVIOUS) {
        lv_obj_add_state(s_prev_arrow, LV_STATE_PRESSED);
    } else if (control == CONTROL_NEXT) {
        lv_obj_add_state(s_next_arrow, LV_STATE_PRESSED);
    }
    if (hub_changed) {
        lv_obj_invalidate(s_disc);
    }
}

static void touch_disc(lv_event_t *event)
{
    if (s_paused) {
        return;
    }
    const lv_event_code_t code = lv_event_get_code(event);
    if (code == LV_EVENT_PRESS_LOST) {
        show_pressed_control(CONTROL_NONE);
        lock_clock();
        s_dragging = false;
        s_auto_held = false;
        unlock_clock();
        wake_clock();
        invalidate_disc();
        return;
    }
    lv_indev_t *indev = lv_indev_get_act();
    if (!indev) {
        return;
    }
    lv_point_t p;
    lv_indev_get_point(indev, &p);
    const int dx = p.x - CX, dy = p.y - CY;
    const float radius = hypotf(dx, dy);
    const uint32_t now = lv_tick_get();
    const int moved_x = p.x - s_touch_origin.x, moved_y = p.y - s_touch_origin.y;
    const int travel_sq = moved_x * moved_x + moved_y * moved_y;
    if (code == LV_EVENT_PRESSED) {
        s_swipe_path = abs(dy) <= SWIPE_BAND && abs(dx) >= 12;
        const orbit_control_t control = control_at(p);
        show_pressed_control(control);
        lock_clock();
        s_dragging = radius <= DISC_R + DISC_MARGIN || s_swipe_path || control != CONTROL_NONE;
        s_auto_held = false;
        unlock_clock();
        s_cranking = false;
        s_has_angle = radius > HUB_TAP_R;
        s_touch_angle = atan2f(dy, dx);
        s_touch_origin = p;
        s_press_tick = s_touch_tick = now;
    } else if (code == LV_EVENT_PRESSING && s_dragging) {
        const int crank_slop = s_pressed_control != CONTROL_NONE ? CONTROL_SLOP : CRANK_SLOP;
        if (!s_cranking && travel_sq <= crank_slop * crank_slop) {
            return;
        }
        show_pressed_control(CONTROL_NONE);
        if (s_swipe_path) {
            const bool inward = (s_touch_origin.x < CX) == (moved_x > 0);
            if (inward && abs(moved_y) <= SWIPE_DRIFT && abs(moved_x) >= abs(moved_y)) {
                return;
            }
            s_swipe_path = false;
        }
        if (radius <= HUB_TAP_R || radius > DISC_R + 30) {
            s_has_angle = false;
            return;
        }
        const float angle = atan2f(dy, dx);
        if (s_has_angle) {
            const float delta = remainderf(angle - s_touch_angle, ORBIT_TAU);
            const float min_delta = s_cranking ? 0.003f : 0.08f;
            if (fabsf(delta) >= min_delta && fabsf(delta) < 1.2f) {
                s_cranking = true;
                lock_clock();
                s_auto_held = true;
                s_playback_paused = false;
                orbit_motion_crank(&s_motion, delta, (now - s_touch_tick) / 1000.0f, trigger_step);
                unlock_clock();
                invalidate_disc();
            } else if (!s_cranking && fabsf(delta) < min_delta) {
                return;
            }
        }
        if (!s_has_angle || angle != s_touch_angle) {
            s_touch_angle = angle;
            s_touch_tick = now;
        }
        s_has_angle = true;
    } else if (code == LV_EVENT_RELEASED && s_dragging) {
        const orbit_control_t control = s_pressed_control;
        show_pressed_control(CONTROL_NONE);
        const bool crossed_center = (s_touch_origin.x < CX && p.x >= CX + 5) ||
                                    (s_touch_origin.x > CX && p.x <= CX - 5);
        if (s_swipe_path && !s_cranking && crossed_center && abs(moved_x) >= SWIPE_DISTANCE &&
            abs(moved_y) <= SWIPE_DRIFT && now - s_press_tick <= 750) {
            change_sign(moved_x < 0 ? 1 : -1);
            return;
        }
        if (s_cranking || travel_sq > CONTROL_SLOP * CONTROL_SLOP ||
            now - s_press_tick > CONTROL_TAP_MS) {
            lock_clock();
            if (now - s_touch_tick > 120) {
                s_motion.velocity = 0;
            }
            s_dragging = false;
            s_auto_held = false;
            unlock_clock();
            wake_clock();
            return;
        }
        if (control == CONTROL_PLAY) {
            lock_clock();
            if (s_playback_paused) {
                s_playback_paused = false;
            } else if (motion_active()) {
                s_playback_paused = true;
                orbit_sound_clear();
            }
            if (!s_playback_paused && !motion_active()) {
                s_motion.direction = 1;
                s_motion.spring = 0.72f;
                s_motion.velocity = song()->base_rev_per_sec * ORBIT_TAU;
                const float step = roundf(s_motion.step);
                if (fabsf(step - s_motion.step) < 0.001f) {
                    trigger_step(orbit_step_wrap((int)step), 0);
                }
            }
            unlock_clock();
            invalidate_disc();
        } else if (control == CONTROL_PREVIOUS || control == CONTROL_NEXT) {
            change_sign(control == CONTROL_PREVIOUS ? -1 : 1);
            return;
        }
        lock_clock();
        s_dragging = false;
        s_auto_held = false;
        unlock_clock();
        wake_clock();
    }
}

static void update_theme(void)
{
    const orbit_song_t *active = song();
    char subtitle[44];
    snprintf(subtitle, sizeof(subtitle), "%s / %s", active->name, active->element);
    lv_label_set_text(s_title, active->piece);
    lv_label_set_text(s_subtitle, subtitle);
    lv_obj_set_style_bg_color(s_screen, lv_color_hex(active->sky_bg), 0);
    lv_obj_set_style_text_color(s_title, lv_color_hex(active->star_color), 0);
    lv_obj_set_style_text_color(s_subtitle, lv_color_hex(active->accent_color), 0);
    lv_obj_set_style_text_color(s_prev_arrow, lv_color_hex(active->accent_color), 0);
    lv_obj_set_style_text_color(s_next_arrow, lv_color_hex(active->accent_color), 0);
    lv_obj_set_style_text_color(s_prev_arrow, lv_color_hex(0xffffff), LV_STATE_PRESSED);
    lv_obj_set_style_text_color(s_next_arrow, lv_color_hex(0xffffff), LV_STATE_PRESSED);
    lv_obj_set_style_bg_color(s_prev_arrow, lv_color_hex(active->ring_color), 0);
    lv_obj_set_style_bg_color(s_next_arrow, lv_color_hex(active->ring_color), 0);
    lv_obj_set_style_border_color(s_dust_button, lv_color_hex(active->ring_color), 0);
    lv_obj_set_style_bg_color(s_dust_button, lv_color_hex(active->sky_bg), 0);
    lv_obj_set_style_bg_color(s_dust_button, lv_color_hex(active->ring_color), LV_STATE_PRESSED);
    invalidate_disc();
}

static void change_sign(int direction)
{
    lock_clock();
    const bool playing = !s_playback_paused && motion_active();
    s_save.sign = (s_save.sign + direction + ORBIT_SONG_COUNT) % ORBIT_SONG_COUNT;
    const save_request_t pending = { .data = s_save, .revision = ++s_save_revision };
    s_motion = (orbit_motion_t){ .direction = 1, .spring = playing ? 0.72f : 0.0f,
        .velocity = playing ? song()->base_rev_per_sec * ORBIT_TAU : 0.0f };
    s_dragging = false;
    s_auto_held = false;
    s_flash_us = 0;
    orbit_sound_clear();
    if (playing) {
        trigger_step(0, 0);
    }
    unlock_clock();
    wake_clock();
    memset(s_particles, 0, sizeof(s_particles));
    if (s_save_queue) {
        xQueueOverwrite(s_save_queue, &pending);
    }
    update_theme();
}

static void on_dust(lv_event_t *event)
{
    switch (lv_event_get_code(event)) {
    case LV_EVENT_PRESSED:
        s_dusting = true;
        s_dust_streamed = false;
        s_dust_tick = lv_tick_get();
        break;
    case LV_EVENT_RELEASED:
    case LV_EVENT_PRESS_LOST:
        s_dusting = false;
        break;
    default:
        break;
    }
}

static void on_dust_tap(void *user_data)
{
    (void)user_data;
    if (!s_dust_streamed) {
        burst();
    }
}

static void pause_orbit(void)
{
    show_pressed_control(CONTROL_NONE);
    lock_clock();
    s_paused = true;
    s_dragging = s_dusting = false;
    s_auto_held = false;
    orbit_sound_clear();
    unlock_clock();
}

static void resume_orbit(void)
{
    sugarat_imu_state_t imu;
    if (sugarat_imu_get_state(&imu)) {
        s_shakes = imu.shake_count;
    }
    lock_clock();
    s_paused = false;
    unlock_clock();
    wake_clock();
    s_frame_tick = lv_tick_get();
}

static void button_hit_test(lv_event_t *event)
{
    lv_hit_test_info_t *hit = lv_event_get_hit_test_info(event);
    const int x = hit->point->x, y = hit->point->y;
    const int dx = x - CX, dy = y - CY;
    hit->res = abs(dx) <= DUST_WIDTH / 2 + DUST_HIT_PADDING &&
               y >= DUST_TOP - DUST_HIT_PADDING && y < DUST_TOP + DUST_HEIGHT + DUST_HIT_PADDING &&
               dx * dx + dy * dy > DISC_R * DISC_R;
}

static lv_obj_t *label(lv_obj_t *parent, const lv_font_t *font)
{
    lv_obj_t *obj = lv_label_create(parent);
    lv_obj_set_style_text_font(obj, font, 0);
    lv_obj_set_style_text_color(obj, lv_color_hex(0xfff1d0), 0);
    return obj;
}

static lv_obj_t *arrow(const char *text, int offset)
{
    lv_obj_t *obj = label(s_screen, &lv_font_montserrat_14);
    lv_label_set_text(obj, text);
    lv_obj_set_style_pad_hor(obj, 10, 0);
    lv_obj_set_style_pad_ver(obj, 7, 0);
    lv_obj_set_style_radius(obj, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_opa(obj, LV_OPA_20, 0);
    lv_obj_set_style_bg_opa(obj, LV_OPA_60, LV_STATE_PRESSED);
    lv_obj_align(obj, LV_ALIGN_CENTER, offset, CY - 180);
    return obj;
}

void ui_orbit_start(void)
{
    if (!s_screen) {
        s_clock_lock = xSemaphoreCreateMutexStatic(&s_clock_lock_storage);
        load_stars();
        for (int i = 0; i < ORBIT_STEPS; i++) {
            const float angle = i * (ORBIT_TAU / ORBIT_STEPS);
            s_unit_x[i] = cosf(angle);
            s_unit_y[i] = sinf(angle);
        }
        s_screen = lv_obj_create(NULL);
        lv_obj_remove_style_all(s_screen);
        lv_obj_set_style_bg_opa(s_screen, LV_OPA_COVER, 0);
        lv_obj_clear_flag(s_screen, LV_OBJ_FLAG_SCROLLABLE);
        s_title = label(s_screen, &lv_font_montserrat_14);
        lv_obj_align(s_title, LV_ALIGN_TOP_MID, 0, 60);
        s_subtitle = label(s_screen, &lv_font_montserrat_10);
        lv_obj_align(s_subtitle, LV_ALIGN_TOP_MID, 0, 77);
        s_prev_arrow = arrow("<", -ARROW_OFFSET);
        s_next_arrow = arrow(">", ARROW_OFFSET);

        s_disc = lv_obj_create(s_screen);
        lv_obj_remove_style_all(s_disc);
        lv_obj_set_pos(s_disc, CX - DISC_R - DISC_MARGIN, CY - DISC_R - 3);
        lv_obj_set_size(s_disc, 2 * (DISC_R + DISC_MARGIN) + 1, 2 * DISC_R + 7);
        lv_obj_clear_flag(s_disc, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);
        lv_obj_add_event_cb(s_disc, draw_disc, LV_EVENT_DRAW_MAIN, NULL);
        lv_obj_add_flag(s_screen, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_PRESS_LOCK);
        lv_obj_add_event_cb(s_screen, touch_disc, LV_EVENT_PRESSED, NULL);
        lv_obj_add_event_cb(s_screen, touch_disc, LV_EVENT_PRESSING, NULL);
        lv_obj_add_event_cb(s_screen, touch_disc, LV_EVENT_RELEASED, NULL);
        lv_obj_add_event_cb(s_screen, touch_disc, LV_EVENT_PRESS_LOST, NULL);
        lv_obj_move_background(s_disc);

        s_dust_button = lv_btn_create(s_screen);
        lv_obj_remove_style_all(s_dust_button);
        lv_obj_set_pos(s_dust_button, CX - DUST_WIDTH / 2, DUST_TOP);
        lv_obj_set_size(s_dust_button, DUST_WIDTH, DUST_HEIGHT);
        lv_obj_set_ext_click_area(s_dust_button, DUST_HIT_PADDING);
        lv_obj_add_flag(s_dust_button, LV_OBJ_FLAG_ADV_HITTEST);
        lv_obj_set_style_radius(s_dust_button, 18, 0);
        lv_obj_set_style_border_width(s_dust_button, 1, 0);
        lv_obj_set_style_bg_opa(s_dust_button, LV_OPA_COVER, 0);
        lv_obj_t *dust_text = label(s_dust_button, &lv_font_montserrat_12);
        lv_label_set_text(dust_text, "Dust");
        lv_obj_center(dust_text);
        static sugarat_tap_ctx_t dust_tap;
        lv_obj_add_event_cb(s_dust_button, button_hit_test, LV_EVENT_HIT_TEST, NULL);
        sugarat_bsp_tap_bind(s_dust_button, &dust_tap, on_dust_tap, NULL);
        lv_obj_add_event_cb(s_dust_button, on_dust, LV_EVENT_ALL, NULL);
        update_theme();
        if (s_clock_lock) {
            xTaskCreatePinnedToCore(playback_clock, "orbit_clock", 3072, NULL, 8, &s_clock_task,
                                    CONFIG_FREERTOS_NUMBER_OF_CORES - 1);
        }
        if (!s_clock_task) {
            ESP_LOGW(TAG, "playback clock unavailable; using the display clock");
        }
    }
    lv_scr_load(s_screen);
    sugarat_bsp_app_shell_bind(s_screen);
    sugarat_bsp_app_shell_set_pause_cb(pause_orbit);
    sugarat_bsp_app_shell_set_resume_cb(resume_orbit);
    resume_orbit();
}

void ui_orbit_poll(void)
{
    if (!s_screen || s_paused || lv_scr_act() != s_screen || lv_tick_elaps(s_frame_tick) < 33) {
        return;
    }
    const uint32_t now = lv_tick_get();
    const float dt = fminf(0.08f, (now - s_frame_tick) / 1000.0f);
    s_frame_tick = now;
    static uint32_t audio_report_tick;
    if (now - audio_report_tick >= 10000) {
        audio_report_tick = now;
        orbit_sound_report();
    }
    sugarat_imu_state_t imu;
    if (sugarat_imu_get_state(&imu) && imu.shake_count != s_shakes) {
        s_shakes = imu.shake_count;
        burst();
    }
    const bool wind = s_dusting && now - s_dust_tick >= 300;
    if (wind && now - s_wind_tick >= 170) {
        s_wind_tick = now;
        s_dust_streamed = true;
        const uint32_t random = esp_random();
        orbit_sound_note(song()->stardust_scale[random % ORBIT_SCALE_LEN], ORBIT_TIMBRE_CELESTA, 0.29f, 0);
        scatter(CX - 54, CY + (int)(random % 83) - 41, 8, true);
        nudge(0.025f);
    }

    if (!s_clock_task) {
        advance_clock(dt);
    }
    lock_clock();
    bool redraw = wind || s_motion.step != s_display_motion.step ||
             s_motion.velocity != s_display_motion.velocity || s_motion.spring != s_display_motion.spring ||
             s_flash_us != s_display_flash_us;
    unlock_clock();
    redraw = redraw || (s_display_flash_active && esp_timer_get_time() - s_display_flash_us >= 150000);
    for (int i = 0; i < DUST_LIMIT; i++) {
        particle_t *p = &s_particles[i];
        if (p->life > 0) {
            p->life -= dt;
            p->x += p->vx * dt;
            p->y += p->vy * dt;
            if (fabsf(p->x - CX) > DISC_R + 6 || fabsf(p->y - CY) > DISC_R) {
                p->life = 0;
            }
            redraw = true;
        }
    }
    if (redraw) {
        invalidate_disc();
    }
}
