#include "../sugarat_platform.h"
/* SPDX-License-Identifier: Apache-2.0 */
#include "ui_helloapp.h"

#include <math.h>
#include <stdint.h>

#include "esp_log.h"
#include "helm_ble.h"
#include "sugarat_device.h"
#include "sugarat_imu.h"
#include "sugarat_watch.h"

enum { WHEEL_SIZE = 320, CONTROL_PERIOD_MS = 33, SAMPLE_TIMEOUT_MS = 220 };
static const float FULL_LOCK_DEG = 35;
static const float DEAD_ZONE_DEG = 4;
static const float THROTTLE_DEAD_ZONE_DEG = 5;
static const float FULL_THROTTLE_DEG = 25;
static const char *const TAG = "sugarat_helm";

extern const uint8_t wheel_data[] asm("_binary_helm_wheel_bin_start");
static const lv_img_dsc_t WHEEL = {
    .header = {.w = WHEEL_SIZE, .h = WHEEL_SIZE, .cf = LV_IMG_CF_TRUE_COLOR_ALPHA},
    .data_size = WHEEL_SIZE * WHEEL_SIZE * LV_IMG_PX_SIZE_ALPHA_BYTE,
    .data = wheel_data,
};

static lv_obj_t *s_screen;
static lv_obj_t *s_wheel;
static lv_obj_t *s_gear;
static lv_obj_t *s_link;
static lv_obj_t *s_start_page;
static lv_obj_t *s_start_status;
static lv_obj_t *s_start_hint;
static unsigned s_displayed_start_state;
static bool s_paused;
static bool s_pose_initialized;
static bool s_last_subscribed;
static bool s_start_requested;
static bool s_sensor_started;
static bool s_ble_started;
static bool s_start_attempted;
static int s_knob_angle;
static uint32_t s_last_samples;
static uint32_t s_last_sample_tick;
static float s_filtered_pitch;
static float s_filtered_angle;
static char s_displayed_gear;

static float clampf(float value, float low, float high)
{
    return fminf(high, fmaxf(low, value));
}

static float angle_delta(float angle, float zero)
{
    return remainderf(angle - zero, 360);
}

static void pause_helm(void)
{
    s_paused = true;
    helm_ble_send(false, false, true, 0, 0, 0, 0);
}

static void resume_helm(void)
{
    s_paused = false;
}

static bool read_steering(float *steer)
{
    sugarat_imu_state_t imu = {0};
    sugarat_imu_get_state(&imu);
    if (imu.samples != s_last_samples) {
        s_last_samples = imu.samples;
        s_last_sample_tick = lv_tick_get();
    }
    const float projection = hypotf(imu.accel_g.x, imu.accel_g.y);
    if (!s_last_samples || lv_tick_elaps(s_last_sample_tick) >= SAMPLE_TIMEOUT_MS) {
        s_pose_initialized = false;
        return false;
    }

    /* The board axes are X right, Y up and Z out of the screen.
     * Project gravity into the screen for steering and use Z for fore/aft tilt. */
    const float degrees = -atan2f(imu.accel_g.x, imu.accel_g.y) * (180.0f / 3.14159265f);
    const float pitch = atan2f(imu.accel_g.z, projection) * (180.0f / 3.14159265f);
    if (!s_pose_initialized) {
        s_filtered_angle = projection >= 0.30f ? degrees : 0;
        s_filtered_pitch = pitch;
        s_pose_initialized = true;
    } else {
        /* Gravity gives no reliable screen rotation near horizontal. */
        if (projection >= 0.30f) {
            const float dt = CONTROL_PERIOD_MS / 1000.0f;
            const float predicted = s_filtered_angle - imu.gyro_dps.z * dt;
            s_filtered_angle = angle_delta(predicted + 0.24f * angle_delta(degrees, predicted), 0);
            const float pitch_rate =
                (imu.gyro_dps.y * imu.accel_g.x - imu.gyro_dps.x * imu.accel_g.y) / projection;
            s_filtered_pitch += pitch_rate * dt;
        }
        s_filtered_pitch += 0.24f * (pitch - s_filtered_pitch);
    }
    const float angle = clampf(s_filtered_angle, -FULL_LOCK_DEG, FULL_LOCK_DEG);
    /* One-degree display steps avoid repainting the wheel for sensor noise. */
    const int display_angle = (int)roundf(angle);
    if (s_knob_angle != display_angle) {
        s_knob_angle = display_angle;
        lv_img_set_angle(s_wheel, display_angle * 10);
    }
    *steer = copysignf(fmaxf(0, fabsf(angle) - DEAD_ZONE_DEG) / (FULL_LOCK_DEG - DEAD_ZONE_DEG), angle);
    return true;
}

static void show_start_state(bool steering_ready, bool subscribed)
{
    enum { WAIT_LINK = 1, WAIT_SENSOR, READY, SAILING, ERROR };
    const unsigned state = !s_sensor_started || !s_ble_started ? ERROR
        : !subscribed ? WAIT_LINK : !steering_ready ? WAIT_SENSOR
        : s_start_requested ? SAILING : READY;
    if (state == s_displayed_start_state) return;
    s_displayed_start_state = state;

    if (state == SAILING) {
        lv_obj_add_flag(s_start_page, LV_OBJ_FLAG_HIDDEN);
        return;
    }
    static const char *const status[] = {
        [WAIT_LINK] = "Waiting for Bluetooth", [WAIT_SENSOR] = "Waiting for motion data",
        [READY] = "Ready to sail", [ERROR] = "Could not start",
    };
    static const char *const hint[] = {
        [WAIT_LINK] = "Use this badge as a controller.\nOn your computer, open\nOpen Water in Play Community.\nSelect Connect Controller.", [WAIT_SENSOR] = "Keep the game open.",
        [READY] = "Tilt forward to accelerate.\nTilt back to reverse.", [ERROR] = "Restart the badge.",
    };
    lv_label_set_text_static(s_start_status, status[state]);
    lv_label_set_text_static(s_start_hint, hint[state]);
    lv_obj_clear_flag(s_start_page, LV_OBJ_FLAG_HIDDEN);
}

static void update_controls(lv_timer_t *timer)
{
    float steer = 0;
    const bool subscribed = helm_ble_subscribed();
    if (subscribed != s_last_subscribed) {
        s_start_requested = false;
        s_last_subscribed = subscribed;
    }
    const bool pose_ready = s_sensor_started && read_steering(&steer);
    const bool steering_ready = subscribed && pose_ready && !s_paused;
    float throttle = 0;
    if (steering_ready) {
        const float amount = clampf((fabsf(s_filtered_pitch) - THROTTLE_DEAD_ZONE_DEG)
            / (FULL_THROTTLE_DEG - THROTTLE_DEAD_ZONE_DEG), 0, 1);
        throttle = s_filtered_pitch < 0 ? -0.45f * amount : amount;
        if (amount > 0) s_start_requested = true;
    }
    helm_ble_send(steering_ready, s_start_requested, s_paused, steer, throttle,
        clampf(s_filtered_angle, -90, 90), clampf(s_filtered_pitch, -90, 90));

    show_start_state(steering_ready, subscribed);

    const char gear = throttle > 0 ? 'F' : throttle < 0 ? 'R' : 'N';
    if (gear != s_displayed_gear) {
        s_displayed_gear = gear;
        lv_label_set_text_fmt(s_gear, "%c", gear);
    }

    const uint32_t color = steering_ready ? 0x43e8e7
        : subscribed ? 0xe4a94c : 0x56758b;
    lv_color_t status = lv_color_hex(color);
    if (lv_obj_get_style_bg_color(s_link, 0).full != status.full) {
        lv_obj_set_style_bg_color(s_link, status, 0);
    }
}

static lv_obj_t *surface(lv_obj_t *parent, int x, int y, int w, int h, uint32_t color, int radius)
{
    lv_obj_t *obj = lv_obj_create(parent);
    lv_obj_remove_style_all(obj);
    lv_obj_clear_flag(obj, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_pos(obj, x, y);
    lv_obj_set_size(obj, w, h);
    lv_obj_set_style_radius(obj, radius, 0);
    lv_obj_set_style_bg_color(obj, lv_color_hex(color), 0);
    lv_obj_set_style_bg_opa(obj, color ? LV_OPA_COVER : LV_OPA_TRANSP, 0);
    return obj;
}

void ui_helloapp_start(void)
{
    if (s_screen) {
        lv_scr_load(s_screen);
        return;
    }
    if (!s_start_attempted) {
        s_start_attempted = true;
        sugarat_imu_config_t config = sugarat_imu_default_config();
        config.step_detection = false;
        esp_err_t err = sugarat_imu_start(&config);
        s_sensor_started = err == ESP_OK;
        if (!s_sensor_started) ESP_LOGE(TAG, "IMU startup failed: %s", esp_err_to_name(err));
        err = helm_ble_start();
        s_ble_started = err == ESP_OK;
        if (!s_ble_started) ESP_LOGE(TAG, "Bluetooth startup failed: %s", esp_err_to_name(err));
    }

    sw_init();
    s_screen = lv_obj_create(NULL);
    lv_obj_clear_flag(s_screen, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(s_screen, lv_color_hex(0x06182c), 0);
    lv_obj_set_style_bg_opa(s_screen, LV_OPA_COVER, 0);

    for (int size = 100; size <= 340; size += 60) {
        lv_obj_t *ring = surface(s_screen, (360 - size) / 2, (360 - size) / 2, size, size, 0, LV_RADIUS_CIRCLE);
        lv_obj_set_style_border_color(ring, lv_color_hex(0x16324b), 0);
        lv_obj_set_style_border_width(ring, 1, 0);
    }

    s_wheel = lv_img_create(s_screen);
    lv_img_set_src(s_wheel, &WHEEL);
    lv_obj_center(s_wheel);
    s_gear = sw_label(s_screen, "N", SW_FONT_TITLE, SW_TONE_TEXT);
    lv_obj_center(s_gear);
    s_displayed_gear = 'N';

    s_link = surface(s_screen, 177, 12, 6, 12, 0x56758b, 3);

    s_start_page = surface(s_screen, 0, 0, 360, 360, 0x06182c, 0);
    lv_obj_add_flag(s_start_page, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_t *heading = sw_label(s_start_page, "Open Water", SW_FONT_TITLE, SW_TONE_TEAL);
    lv_obj_align(heading, LV_ALIGN_TOP_MID, 0, 80);
    s_start_status = sw_label(s_start_page, "", SW_FONT_HEADLINE, SW_TONE_TEXT);
    lv_obj_align(s_start_status, LV_ALIGN_TOP_MID, 0, 127);
    s_start_hint = sw_label(s_start_page, "", SW_FONT_BODY, SW_TONE_TEXT);
    lv_obj_set_width(s_start_hint, 269);
    lv_label_set_long_mode(s_start_hint, LV_LABEL_LONG_WRAP);
    lv_obj_set_style_text_align(s_start_hint, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_align(s_start_hint, LV_ALIGN_TOP_MID, 0, 170);
    show_start_state(false, false);

    lv_scr_load(s_screen);
    sugarat_bsp_app_shell_bind(s_screen);
    sugarat_bsp_app_shell_set_pause_cb(pause_helm);
    sugarat_bsp_app_shell_set_resume_cb(resume_helm);
    lv_timer_create(update_controls, CONTROL_PERIOD_MS, NULL);
}

void ui_helloapp_poll(void)
{
}
