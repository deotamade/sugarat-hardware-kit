#include "../sugarat_platform.h"
#pragma once

#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <string>
#include "esp_event.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_now.h"
#include "esp_random.h"
#include "esp_wifi.h"
#include "nvs.h"

extern "C" {
#include "sdgoods_input.h"
#include "sdgoods_nvs.h"
}

class String : public std::string {
public:
    using std::string::string;
    String(std::string value) : std::string(std::move(value)) {}
    explicit String(uint16_t value) : std::string(std::to_string(value)) {}
    int indexOf(char value, int start) const {
        const auto position = find(value, start);
        return position == npos ? -1 : static_cast<int>(position);
    }
    String substring(int start, int end) const { return substr(start, end - start); }
    long toInt() const { return std::strtol(c_str(), nullptr, 10); }
};

class Preferences {
    nvs_handle_t handle = 0;
    void finish(esp_err_t result) {
        if (result == ESP_OK) result = nvs_commit(handle);
        sugarat_bsp_touch_flash_window_end();
        if (result != ESP_OK) ESP_LOGE("threejs_store", "%s", esp_err_to_name(result));
    }
public:
    void begin() {
        sugarat_bsp_nvs_ensure();
        const auto result = nvs_open("threejs_badge", NVS_READWRITE, &handle);
        if (result != ESP_OK) ESP_LOGE("threejs_store", "%s", esp_err_to_name(result));
    }
    uint16_t getUShort(const char *key, uint16_t value) {
        if (handle) nvs_get_u16(handle, key, &value);
        return value;
    }
    void putUShort(const char *key, uint16_t value) {
        if (!handle || getUShort(key, value ^ 1) == value) return;
        sugarat_bsp_touch_flash_window(250);
        finish(nvs_set_u16(handle, key, value));
    }
    void readString(const char *key, char *target, size_t capacity) {
        if (handle) nvs_get_str(handle, key, target, &capacity);
    }
    String getString(const char *key, const char *fallback) {
        size_t length = 0;
        if (!handle || nvs_get_str(handle, key, nullptr, &length) != ESP_OK || length > 4096) return fallback;
        String value(length, '\0');
        if (nvs_get_str(handle, key, value.data(), &length) != ESP_OK) return fallback;
        value.resize(length - 1);
        return value;
    }
    void putString(const char *key, const String &value) {
        if (!handle || getString(key, "") == value) return;
        sugarat_bsp_touch_flash_window(250);
        finish(nvs_set_str(handle, key, value.c_str()));
    }
};

static struct {
    void println(const char *message) { ESP_LOGI("threejs_radio", "%s", message); }
    template<class... Args> void printf(const char *format, Args... args) {
        std::printf(format, args...);
    }
} Serial0;

static std::atomic<uint32_t> badge_clock_ms{0};
static bool badge_wifi_owned = false;

static void badge_wifi_stop()
{
    if (!badge_wifi_owned) return;
    esp_wifi_stop();
    esp_wifi_deinit();
    badge_wifi_owned = false;
}

static bool badge_wifi_init(wifi_mode_t mode)
{
    wifi_mode_t active;
    if (esp_wifi_get_mode(&active) != ESP_ERR_WIFI_NOT_INIT) return false;
    wifi_init_config_t config = WIFI_INIT_CONFIG_DEFAULT();
    if (esp_wifi_init(&config) != ESP_OK) return false;
    badge_wifi_owned = true;
    if (esp_wifi_set_storage(WIFI_STORAGE_RAM) == ESP_OK &&
        esp_wifi_set_mode(mode) == ESP_OK) return true;
    badge_wifi_stop();
    return false;
}

static bool badge_station_start(uint8_t channel)
{
    if (!badge_wifi_init(WIFI_MODE_STA)) return false;
    if (esp_wifi_start() == ESP_OK &&
        esp_wifi_set_channel(channel, WIFI_SECOND_CHAN_NONE) == ESP_OK &&
        esp_wifi_set_max_tx_power(34) == ESP_OK &&
        esp_wifi_set_ps(WIFI_PS_NONE) == ESP_OK) return true;
    badge_wifi_stop();
    return false;
}

static void *badge_malloc(size_t bytes) { return heap_caps_malloc(bytes, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT); }
static void *badge_calloc(size_t count, size_t size) { return heap_caps_calloc(count, size, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT); }
