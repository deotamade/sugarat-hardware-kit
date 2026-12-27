#include "../sugarat_platform.h"
#pragma once

#include <cerrno>
#include <sys/time.h>
#include <unistd.h>
#include "esp_http_server.h"
#include "esp_netif.h"
#include "lwip/sockets.h"

extern "C" {
#include "sdgoods_app_sdk.h"
}

struct PhoneMessage {
    int socket;
    httpd_ws_type_t type;
    size_t size;
    uint8_t *payload;
};

static httpd_handle_t phone_http;
static httpd_handle_t phone_ws;
static esp_netif_t *phone_netif;
static int phone_dns = -1;
static QueueHandle_t phone_queue;
static bool phone_setup;
static bool phone_connected;
static int upload_socket = -1;
static size_t photo_received;
static uint8_t *photo_upload;
static char photo_path[160];
static char temp_photo_path[160];
static char backup_photo_path[160];
static constexpr size_t photo_size = W * H * sizeof(uint16_t);

#include "draw_page.h"
#include "setup_page.h"

static bool photo_paths()
{
    if (photo_path[0]) return true;
    char directory[128];
    if (sugarat_bsp_appdata_begin("threejs_badge", directory, sizeof(directory)) != ESP_OK) return false;
    snprintf(photo_path, sizeof(photo_path), "%s/photo.565", directory);
    snprintf(temp_photo_path, sizeof(temp_photo_path), "%s/photo.tmp", directory);
    snprintf(backup_photo_path, sizeof(backup_photo_path), "%s/photo.bak", directory);
    return true;
}

static void photo_load()
{
    if (!photo_paths()) return;
    FILE *source = fopen(photo_path, "rb");
    if (!source && errno == ENOENT) source = fopen(backup_photo_path, "rb");
    if (!source) return;
    if (!g_myPhoto) g_myPhoto = static_cast<uint16_t *>(badge_malloc(photo_size));
    g_hasPhoto = g_myPhoto && fread(g_myPhoto, 1, photo_size, source) == photo_size;
    fclose(source);
}

static bool remove_photo_file(const char *path)
{
    return remove(path) == 0 || errno == ENOENT;
}

static bool photo_save()
{
    if (!photo_paths()) return false;
    sugarat_bsp_touch_flash_window(2000);
    FILE *target = fopen(temp_photo_path, "wb");
    bool saved = target && fwrite(photo_upload, 1, photo_size, target) == photo_size &&
        fflush(target) == 0 && fsync(fileno(target)) == 0;
    if (target && fclose(target) != 0) saved = false;
    if (saved && access(photo_path, F_OK) == 0)
        saved = remove_photo_file(backup_photo_path) && rename(photo_path, backup_photo_path) == 0;
    if (saved) saved = rename(temp_photo_path, photo_path) == 0;
    if (saved) remove_photo_file(backup_photo_path);
    if (!saved) remove(temp_photo_path);
    sugarat_bsp_touch_flash_window_end();
    if (saved) {
        free(g_myPhoto);
        g_myPhoto = reinterpret_cast<uint16_t *>(photo_upload);
        g_hasPhoto = true;
        photo_upload = nullptr;
    }
    return saved;
}

static esp_err_t page_request(httpd_req_t *request)
{
    httpd_resp_set_type(request, "text/html; charset=utf-8");
    httpd_resp_set_hdr(request, "Content-Encoding", "gzip");
    return phone_setup
        ? httpd_resp_send(request, reinterpret_cast<const char *>(SETUP_PAGE_GZ), SETUP_PAGE_LEN)
        : httpd_resp_send(request, reinterpret_cast<const char *>(DRAW_PAGE_GZ), DRAW_PAGE_LEN);
}

static esp_err_t ws_request(httpd_req_t *request)
{
    const bool connected = request->method == HTTP_GET;
    httpd_ws_frame_t frame{};
    if (!connected && (httpd_ws_recv_frame(request, &frame, 0) != ESP_OK ||
                       !frame.final || frame.fragmented || frame.len > 8192 ||
                       (frame.type != HTTPD_WS_TYPE_TEXT && frame.type != HTTPD_WS_TYPE_BINARY))) {
        return ESP_FAIL;
    }
    if (frame.type == HTTPD_WS_TYPE_TEXT && frame.len > 384) return ESP_FAIL;
    auto *message = static_cast<PhoneMessage *>(badge_malloc(sizeof(PhoneMessage) + frame.len + 1));
    if (!message) return ESP_ERR_NO_MEM;
    message->socket = httpd_req_to_sockfd(request);
    message->type = connected ? HTTPD_WS_TYPE_CONTINUE : frame.type;
    message->size = frame.len;
    message->payload = reinterpret_cast<uint8_t *>(message + 1);
    frame.payload = message->payload;
    if (frame.len && httpd_ws_recv_frame(request, &frame, frame.len) != ESP_OK) {
        free(message);
        return ESP_FAIL;
    }
    message->payload[frame.len] = 0;
    if (xQueueSend(phone_queue, &message, 0) != pdTRUE) {
        free(message);
        if (connected || phone_setup) return ESP_FAIL;
    }
    return ESP_OK;
}

static void phone_stop()
{
    if (phone_ws) { httpd_stop(phone_ws); phone_ws = nullptr; }
    if (phone_http) { httpd_stop(phone_http); phone_http = nullptr; }
    if (phone_dns != -1) { close(phone_dns); phone_dns = -1; }
    if (phone_netif) {
        badge_wifi_stop();
        esp_netif_destroy_default_wifi(phone_netif);
        phone_netif = nullptr;
    }
    if (phone_queue) {
        PhoneMessage *message;
        while (xQueueReceive(phone_queue, &message, 0) == pdTRUE) free(message);
        vQueueDelete(phone_queue);
        phone_queue = nullptr;
    }
    phone_connected = false;
    emu_setup_conn(0);
    free(photo_upload);
    photo_upload = nullptr;
    upload_socket = -1;
}

static void dns_start()
{
    phone_dns = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (phone_dns < 0) return;
    sockaddr_in address{};
    address.sin_family = AF_INET;
    address.sin_port = htons(53);
    address.sin_addr.s_addr = inet_addr("192.168.4.1");
    if (bind(phone_dns, reinterpret_cast<const sockaddr *>(&address), sizeof(address)) != 0) {
        close(phone_dns);
        phone_dns = -1;
    }
}

static void dns_poll()
{
    if (phone_dns < 0) return;
    for (int attempt = 0; attempt < 4; ++attempt) {
        uint8_t data[528];
        sockaddr_in source{};
        socklen_t length = sizeof(source);
        const int size = recvfrom(phone_dns, data, 512, MSG_DONTWAIT, reinterpret_cast<sockaddr *>(&source), &length);
        if (size < 0) return;
        if (size < 17 || (data[2] & 0xf8) || data[4] != 0 || data[5] != 1) continue;
        int end = 12;
        while (end < size && data[end] && data[end] <= 63) end += data[end] + 1;
        if (end + 5 > size || end > 267 || data[end]) continue;
        const bool ipv4 = data[end + 1] == 0 && (data[end + 2] == 1 || data[end + 2] == 255) &&
            data[end + 3] == 0 && data[end + 4] == 1;
        data[2] = 0x84;
        data[3] = 0;
        data[6] = 0;
        data[7] = ipv4 ? 1 : 0;
        memset(data + 8, 0, 4);
        end += 5;
        if (ipv4) {
            const uint8_t answer[] = {0xc0, 12, 0, 1, 0, 1, 0, 0, 0, 30, 0, 4, 192, 168, 4, 1};
            memcpy(data + end, answer, sizeof(answer));
            end += sizeof(answer);
        }
        sendto(phone_dns, data, end, MSG_DONTWAIT, reinterpret_cast<const sockaddr *>(&source), length);
    }
}

static bool phone_start(bool setup)
{
    socialStop();
    if (!badge_wifi_init(WIFI_MODE_AP)) return false;
    phone_netif = esp_netif_create_default_wifi_ap();
    if (!phone_netif) { badge_wifi_stop(); return false; }
    esp_netif_dns_info_t dns{};
    dns.ip.type = ESP_IPADDR_TYPE_V4;
    dns.ip.u_addr.ip4.addr = inet_addr("192.168.4.1");
    esp_netif_set_dns_info(phone_netif, ESP_NETIF_DNS_MAIN, &dns);
    phone_setup = setup;
    phone_queue = xQueueCreate(12, sizeof(PhoneMessage *));
    wifi_config_t wifi{};
    snprintf(reinterpret_cast<char *>(wifi.ap.ssid), sizeof(wifi.ap.ssid), "%s", badgeSsid());
    memcpy(wifi.ap.password, "threejs2026", sizeof("threejs2026"));
    wifi.ap.channel = 1;
    wifi.ap.max_connection = 3;
    wifi.ap.authmode = WIFI_AUTH_WPA2_PSK;
    if (!phone_queue || esp_wifi_set_config(WIFI_IF_AP, &wifi) != ESP_OK ||
        esp_wifi_start() != ESP_OK) {
        phone_stop();
        return false;
    }
    dns_start();
    httpd_config_t pages = HTTPD_DEFAULT_CONFIG();
    pages.uri_match_fn = httpd_uri_match_wildcard;
    pages.recv_wait_timeout = 2;
    pages.send_wait_timeout = 2;
    httpd_config_t sockets = pages;
    sockets.server_port = 81;
    sockets.ctrl_port++;
    httpd_uri_t page{};
    page.uri = "/*";
    page.method = HTTP_GET;
    page.handler = page_request;
    httpd_uri_t websocket{};
    websocket.uri = "/";
    websocket.method = HTTP_GET;
    websocket.handler = ws_request;
    websocket.is_websocket = true;
    if (httpd_start(&phone_http, &pages) != ESP_OK ||
        httpd_register_uri_handler(phone_http, &page) != ESP_OK ||
        httpd_start(&phone_ws, &sockets) != ESP_OK ||
        httpd_register_uri_handler(phone_ws, &websocket) != ESP_OK) {
        phone_stop();
        return false;
    }
    return true;
}

static void phone_reply(int socket, const char *text)
{
    httpd_ws_frame_t reply{};
    reply.type = HTTPD_WS_TYPE_TEXT;
    reply.payload = reinterpret_cast<uint8_t *>(const_cast<char *>(text));
    reply.len = strlen(text);
    httpd_ws_send_data(phone_ws, socket, &reply);
}

static void photo_abort()
{
    free(photo_upload);
    photo_upload = nullptr;
    upload_socket = -1;
}

static void apply_setup(PhoneMessage &message)
{
    const int socket = message.socket;
    if (message.type == HTTPD_WS_TYPE_BINARY) {
        if (!photo_upload || socket != upload_socket) return;
        if (message.size == 0 || message.size > photo_size - photo_received) {
            photo_abort();
            phone_reply(socket, "PERR");
            return;
        }
        memcpy(photo_upload + photo_received, message.payload, message.size);
        photo_received += message.size;
        if (photo_received < photo_size) {
            phone_reply(socket, "PACK");
        } else {
            const bool saved = photo_save();
            photo_abort();
            phone_reply(socket, saved ? "POK" : "PERR");
        }
        return;
    }
    if (!message.size) return;
    char *value = reinterpret_cast<char *>(message.payload + 1);
    for (size_t index = 0; index + 1 < message.size; ++index)
        if ((unsigned char)value[index] < 32 || value[index] == '"' || value[index] == '\\')
            value[index] = ' ';
    switch (message.payload[0]) {
    case 'N': emu_setup_name(value); prefs.putString("bname", qrName); break;
    case 'C': emu_setup_company(value); prefs.putString("bcomp", qrCompany); break;
    case 'M': emu_setup_msg(value); prefs.putString("bmsg", qrMsg); break;
    case 'U': emu_setup_url(value); prefs.putString("qrurl", qrUrl); break;
    case 'B': emu_setup_building(); break;
    case 'S':
        if (value[0] >= '0' && value[0] <= '3') emu_setup_step(value[0] - '0');
        break;
    case 'P':
        if (photo_upload && socket != upload_socket) {
            phone_reply(socket, "PERR");
            break;
        }
        photo_abort();
        if (strcmp(value, "259200") == 0 && photo_paths())
            photo_upload = static_cast<uint8_t *>(badge_malloc(photo_size));
        if (photo_upload) {
            upload_socket = socket;
            photo_received = 0;
        }
        phone_reply(socket, photo_upload ? "PACK" : "PERR");
        break;
    case 'X':
        if (g_hasPhoto && photo_paths()) {
            sugarat_bsp_touch_flash_window(250);
            const bool deleted = remove_photo_file(backup_photo_path) && remove_photo_file(photo_path);
            sugarat_bsp_touch_flash_window_end();
            if (!deleted) { phone_reply(socket, "PERR"); break; }
        }
        g_hasPhoto = false;
        phone_reply(socket, "XOK");
        break;
    case 'A': {
        int hue, sat, face;
        if (sscanf(value, "%6d,%6d,%6d", &hue, &sat, &face) != 3) break;
        emu_setup_buddy(hue, sat, face, 1);
        prefs.putUShort("bcust", 1);
        prefs.putUShort("bhue", g_buddyCustomDef.hue);
        prefs.putUShort("bsat", constrain(sat, 20, 150));
        prefs.putUShort("bface", g_buddyCustomDef.face);
        break;
    }
    case 'R':
        emu_setup_buddy(0, 100, 0, 0);
        prefs.putUShort("bcust", 0);
        break;
    default:
        break;
    }
}

static void apply_drawing(const PhoneMessage &message)
{
    if (message.type == HTTPD_WS_TYPE_TEXT && message.size > 1 && message.payload[0] == 'T') {
        char *end;
        const auto seconds = strtoll(reinterpret_cast<const char *>(message.payload + 1), &end, 10);
        if (!*end && seconds >= 1735689600 && seconds < 4102444800) {
            const timeval clock{static_cast<time_t>(seconds), 0};
            settimeofday(&clock, nullptr);
        }
        return;
    }
    if (message.type != HTTPD_WS_TYPE_BINARY) return;
    if (message.size == 1 && message.payload[0] == 1) emu_draw_clear();
    if (message.size % 12 != 0 || message.size > 768) return;
    for (size_t offset = 0; offset < message.size; offset += 12) {
        int16_t points[4];
        uint16_t color;
        memcpy(points, message.payload + offset, sizeof(points));
        memcpy(&color, message.payload + offset + 8, sizeof(color));
        for (auto &point : points) point = constrain(point, 0, W - 1);
        emu_draw_seg(points[0], points[1], points[2], points[3], color,
                     message.payload[offset + 10], message.payload[offset + 11]);
    }
}

static void phone_poll()
{
    if (!phone_queue) return;
    dns_poll();
    if (upload_socket != -1 && httpd_ws_get_fd_info(phone_ws, upload_socket) != HTTPD_WS_CLIENT_WEBSOCKET)
        photo_abort();
    PhoneMessage *message;
    for (int count = 0; count < 4 && xQueueReceive(phone_queue, &message, 0) == pdTRUE; ++count) {
        if (message->type == HTTPD_WS_TYPE_CONTINUE) {
            phone_connected = true;
            if (phone_setup) {
                emu_setup_conn(1);
                char state[400];
                snprintf(state, sizeof(state), "J%s", emu_setup_json());
                phone_reply(message->socket, state);
            } else if (!drawNPts) {
                emu_draw_clear();
            }
        } else if (phone_setup) {
            apply_setup(*message);
        } else {
            apply_drawing(*message);
        }
        free(message);
    }
}
