#include <algorithm>
#include <cmath>
#include <cstdarg>
#include <cstring>
#include "badge_platform.hpp"
#include "esp_timer.h"
#include "lvgl.h"

extern "C" {
#include "sdgoods_app_shell.h"
#include "sdgoods_cc.h"
#include "sdgoods_lvgl.h"
#include "sugarat_frame.h"
#include "ui_helloapp.h"
#include "pet_family_nvs.h"
#include "pet_radio.h"
}

#define SDGOODS_PORT 1
#define BADGE_PARALLEL(count, fn, arg) sugarat_frame_parallel((count), (fn), (arg))
#define malloc badge_malloc
#define calloc badge_calloc
#include "../upstream/tools/emulator/emu.cpp"
#undef calloc
#undef malloc
#include "badge_phone.hpp"
#include "badge_hatch.hpp"
#include "badge_touch.hpp"

static constexpr int64_t STATS_WINDOW_US = 10000000;

static lv_obj_t *screen;
static lv_obj_t *frame_image;
static lv_img_dsc_t image;
static uint16_t *display_pixels;
// True while the panel shows a streamed frame newer than display_pixels.
static bool display_stale;
static uint32_t screen_children;
static sugarat_frame_stream_t *stream;
static sugarat_frame_pacer_t pacer;
static sugarat_frame_stats_t stats;
static int64_t emu_us_sum;
static uint32_t previous_frame;
static bool paused;
static bool has_press;
static int held;
// Start and latest point of the current finger; on non-game screens it is classified when it lifts.
static bool touch_tracking;
static TouchPoint touch_start, touch_last;
static uint32_t radio_window_start;
static bool radio_window_active;
static unsigned phase;
static uint32_t radio_cycle;
static uint32_t next_battery_read;
static UiMode phone_mode = UI_MENU;
static bool phone_failed;

static void copy_display_rows(uint16_t *target, const uint16_t *source, size_t pixels)
{
    if (LV_COLOR_16_SWAP) {
        for (size_t index = 0; index < pixels; ++index)
            target[index] = __builtin_bswap16(source[index]);
    } else {
        memcpy(target, source, pixels * sizeof(uint16_t));
    }
}

static void render_frame()
{
    copy_display_rows(display_pixels, emu_fb(), W * H);
    display_stale = false;
    lv_obj_invalidate(frame_image);
}

static void fill_strip(uint16_t *pixels, int x1, int y, int x2, int rows, void *arg)
{
    const uint16_t *source = static_cast<const uint16_t *>(arg);
    const int width = x2 - x1;
    for (int row = 0; row < rows; ++row)
        copy_display_rows(pixels + row * width, source + (y + row) * W + x1, width);
}

// The panel may be written directly only while nothing LVGL draws covers the frame.
static bool can_stream()
{
    return stream && lv_obj_get_child_cnt(screen) == screen_children &&
        sugarat_frame_lvgl_layers_clear() && !sdgoods_cc_is_open();
}

static bool present_frame()
{
    if (!can_stream()) return false;
    const esp_err_t result = sugarat_frame_stream_send(stream, 0, 0, W, H, fill_strip,
        const_cast<uint16_t *>(emu_fb()));
    if (result != ESP_OK) {
        ESP_LOGE("threejs_badge", "Panel stream failed: %s", esp_err_to_name(result));
        return false;
    }
    display_stale = true;
    return true;
}

// LVGL redraws the image after overlays close or for screenshots; bring it up to date first.
static void image_draw_event(lv_event_t *)
{
    if (!display_stale) return;
    copy_display_rows(display_pixels, emu_fb(), W * H);
    display_stale = false;
}

static TouchPoint touch_point()
{
    lv_point_t point;
    sdgoods_touch_get_point(&point);
    return {point.x, point.y};
}

static void touch_event(lv_event_t *event)
{
    switch (lv_event_get_code(event)) {
    case LV_EVENT_PRESSED: {
        const TouchPoint point = touch_point();
        if (point.y < 50 || paused) return;
        if (touch_immediate()) {
            has_press = true;
            held = touch_game_press(point, millis());
        } else {
            touch_tracking = true;
        }
        touch_start = touch_last = point;
        break;
    }
    case LV_EVENT_PRESSING:
        if (touch_tracking || has_press) touch_last = touch_point();
        break;
    case LV_EVENT_RELEASED:
    case LV_EVENT_PRESS_LOST:
        if (has_press && !paused) touch_game_release(touch_last, millis());
        has_press = false;
        if (touch_tracking && !paused) touch_gesture(touch_start, touch_last);
        touch_tracking = false;
        break;
    default:
        break;
    }
}

static void suspend_app()
{
    paused = true;
    held = 0;
    has_press = false;
    radio_window_active = false;
    socialStop();
    phone_stop();
    hatch_suspend();
    touch_tracking = false;
    touch_reset();
    phone_mode = UI_MENU;
    sdgoods_lvgl_fast_loop(false);
}

static void resume_app()
{
    if (!frame_image) return;
    paused = false;
    previous_frame = (uint32_t)(esp_timer_get_time() / 1000);
    sugarat_frame_pacer_reset(&pacer);
    sdgoods_lvgl_fast_loop(true);
}

static void update_social(uint32_t now)
{
    badge_clock_ms.store(now, std::memory_order_relaxed);
    socialRssiNear = UI_PROX_LEVELS[proxLevel];
    socialProbeOnly = uiMode == UI_PROX;
    const bool eligible = socialProbeOnly ||
        (emu_idle_on() && qrName[0] && emuNowMs - bootT0 >= 4000);
    if (eligible && !radio_window_active) {
        phase = 0;
        radio_window_start = now;
        radio_cycle = 0;
        radio_window_active = true;
    } else if (!eligible) {
        radio_window_active = false;
    }
    const uint32_t window = now - radio_window_start;
    const uint32_t cycle = window / SOCIAL_DUTY_PERIOD;
    if (eligible && cycle != radio_cycle) {
        radio_cycle = cycle;
        phase = esp_random() % (SOCIAL_DUTY_PERIOD / SOCIAL_DUTY_ON);
    }
    const bool listen = eligible && (socialProbeOnly ||
        window % SOCIAL_DUTY_PERIOD / SOCIAL_DUTY_ON == phase);
    if (listen && !socialOn) {
        static uint32_t last_attempt;
        if (now - last_attempt >= 500) {
            last_attempt = now;
            socialStart();
        }
    } else if (!listen) {
        socialStop();
    }
    if (socialOn) socialLoop(now);
}

static void update_phone()
{
    if (uiMode != phone_mode) {
        phone_stop();
        phone_mode = uiMode;
        phone_failed = (uiMode == UI_DRAW || uiMode == UI_SETUP) && !phone_start(uiMode == UI_SETUP);
    }
    phone_poll();
    if (uiMode == UI_DRAW && !phone_connected) drawDrawWait();
    if (phone_failed) {
        canvas->fillScreen(RGB565_BLACK);
        canvas->setTextColor(RGB565_WHITE);
        canvas->setTextSize(2);
        canvas->setCursor(84, 140);
        canvas->print("Wi-Fi unavailable");
        canvas->setCursor(90, 185);
        canvas->print("Tap center to exit");
    }
}

static void update_battery_and_clock(uint32_t now)
{
    if (now < next_battery_read) return;
    next_battery_read = now + 10000;
    float volts = 0;
    batPct = sdgoods_cc_bat_read(&volts);
    if (batPct >= 0) {
        batMvRaw = (uint32_t)(volts * 1000);
        if (!blogN || now - blogT0 >= (uint32_t)blogN * blogIvlMs)
            blogPush((uint8_t)batPct, (uint16_t)batMvRaw, now);
    }
    const time_t seconds = time(nullptr);
    tm local{};
    if (gmtime_r(&seconds, &local)) {
        const int day = local.tm_year == 126 && local.tm_mon == 8 &&
            local.tm_mday >= 10 && local.tm_mday <= 11 ? local.tm_mday - 9 : 0;
        emu_set_now(day, day ? local.tm_hour * 60 + local.tm_min : -1);
    }
}

static void frame_timer(lv_timer_t *)
{
    if (paused || lv_scr_act() != screen) return;
    const int64_t start = esp_timer_get_time();
    if (!sugarat_frame_pacer_due(&pacer, start)) return;
    const uint32_t now = (uint32_t)(start / 1000);
    const uint32_t elapsed = now - previous_frame;
    previous_frame = now;
    update_battery_and_clock(millis());
    touch_game_tick(millis());
    emu_frame(elapsed, touch_take_input(held));
    touch_frame_done();
    if (!has_press) held = 0;
    update_social(millis());
    update_phone();
    hatch_tick(std::min<uint32_t>(elapsed, 100));
    const int64_t rendered = esp_timer_get_time();
    const bool direct = present_frame();
    if (!direct) render_frame();
    const int64_t done = esp_timer_get_time();
    emu_us_sum += rendered - start;
    sugarat_frame_stats_record(&stats, start, done, true, direct);
    sugarat_frame_pacer_finish(&pacer, done, true);
    sugarat_frame_summary_t summary;
    if (sugarat_frame_stats_window(&stats, done, STATS_WINDOW_US, &summary)) {
        const uint32_t frames = summary.frames ? summary.frames : 1;
        ESP_LOGI("threejs_badge", "fps=%.1f avg=%lldus max=%lldus gap_max=%lldus emu_avg=%lldus "
            "panel_avg=%lldus direct=%u/%u internal_free=%u",
            summary.fps, summary.avg_us, summary.max_us, summary.gap_max_us, emu_us_sum / frames,
            stream ? sugarat_frame_stream_take_send_us(stream) / frames : 0LL,
            (unsigned)summary.direct_frames, (unsigned)summary.frames,
            (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL));
        emu_us_sum = 0;
    }
}

void ui_helloapp_start(void)
{
    if (screen) {
        lv_scr_load(screen);
        resume_app();
        return;
    }
    screen = lv_obj_create(nullptr);
    lv_obj_clear_flag(screen, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(screen, lv_color_black(), LV_PART_MAIN);
    lv_scr_load(screen);
    sdgoods_app_shell_set_pause_cb(suspend_app);
    sdgoods_app_shell_set_resume_cb(resume_app);
    sdgoods_app_shell_set_exit_cb(suspend_app);

    theCanvas.fb = static_cast<uint16_t *>(badge_calloc(W * H, sizeof(uint16_t)));
    display_pixels = static_cast<uint16_t *>(badge_calloc(W * H, sizeof(uint16_t)));
    if (!theCanvas.fb || !display_pixels) {
        lv_obj_t *label = lv_label_create(screen);
        lv_label_set_text(label, "Display memory unavailable");
        lv_obj_set_style_text_color(label, lv_color_white(), LV_PART_MAIN);
        lv_obj_center(label);
        sdgoods_app_shell_bind(screen);
        return;
    }
    frame_image = lv_img_create(screen);
    image.header.cf = LV_IMG_CF_TRUE_COLOR;
    image.header.w = W;
    image.header.h = H;
    image.data_size = W * H * sizeof(uint16_t);
    image.data = reinterpret_cast<const uint8_t *>(display_pixels);
    lv_img_set_src(frame_image, &image);
    lv_obj_clear_flag(frame_image, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(frame_image, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_EVENT_BUBBLE);
    lv_obj_add_event_cb(frame_image, touch_event, LV_EVENT_ALL, nullptr);
    lv_obj_add_event_cb(frame_image, image_draw_event, LV_EVENT_DRAW_MAIN_BEGIN, nullptr);
    sdgoods_app_shell_bind(screen);
    screen_children = lv_obj_get_child_cnt(screen);
    const sugarat_frame_stream_config_t config = sugarat_frame_stream_default_config();
    const esp_err_t stream_result = sugarat_frame_stream_create(&config, &stream);
    if (stream_result != ESP_OK)
        ESP_LOGW("threejs_badge", "Panel stream unavailable (%s); frames go through LVGL",
            esp_err_to_name(stream_result));
    sugarat_frame_pacer_init(&pacer, SUGARAT_FRAME_SLOT_60HZ_US);
    // Without the helper, sugarat_frame_parallel() renders every job on this core.
    sugarat_frame_workers_config_t workers = sugarat_frame_workers_default_config();
    workers.stack_bytes = 6144; // irUpscaleRows keeps two filtered rows (2160 bytes) on the stack
    const esp_err_t workers_result = sugarat_frame_workers_start(&workers);
    if (workers_result != ESP_OK)
        ESP_LOGW("threejs_badge", "Render helper unavailable: %s", esp_err_to_name(workers_result));
    const esp_err_t netif = esp_netif_init();
    const esp_err_t events = esp_event_loop_create_default();
    if ((netif != ESP_OK && netif != ESP_ERR_INVALID_STATE) ||
        (events != ESP_OK && events != ESP_ERR_INVALID_STATE))
        ESP_LOGE("threejs_badge", "Network platform initialization failed");
    emu_init();
    photo_load();
    hatch_load();
    emu_frame(0, 0);
    render_frame();
    lv_timer_create(frame_timer, 1, nullptr);
    resume_app();
}
