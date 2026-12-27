#include "../sugarat_platform.h"
#pragma once

enum class HatchPage { Menu, Pair, Family };
static HatchPage hatch_page = HatchPage::Menu;
static pet_family_t hatch_family;
static pet_model_t hatch_model;
static pet_family_store_t hatch_store;
static pet_family_nvs_t hatch_nvs;
static pet_social_t hatch_social;
static pet_radio_t hatch_radio;
static bool hatch_radio_open;
static unsigned hatch_option;
static unsigned hatch_browse;
static uint32_t hatch_dirty_ms;
static uint32_t hatch_reveal_until;
static const char *hatch_notice;

static AvatarDef hatch_avatar(const pet_profile_t &profile)
{
    const auto kind = pet_profile_kind(&profile);
    return AvatarDef{
        nullptr, nullptr,
        static_cast<int16_t>(((kind * 4 + profile.traits[PET_COLOR] % 4) * 3 +
                              profile.traits[PET_BODY] % 3) * 5),
        0.74f + 0.1f * (profile.traits[PET_PATTERN] % 5),
        static_cast<uint8_t>((profile.traits[PET_EYES] + profile.traits[PET_MOUTH]) % 9),
        static_cast<uint8_t>(profile.traits[PET_PATTERN] % 3)
    };
}

static void hatch_apply_avatar()
{
    const auto &profile = hatch_family.members[hatch_family.active].profile;
    if (profile.generation == 1) {
        g_buddyCustom = prefs.getUShort("bcust", qrName[0] ? 0 : 1) != 0;
        g_buddyCustomDef.hue = prefs.getUShort("bhue", 0) % 360;
        g_buddyCustomDef.sat = prefs.getUShort("bsat", 100) / 100.0f;
        g_buddyCustomDef.face = prefs.getUShort("bface", 0) % 9;
        g_buddyCustomDef.extra = 0;
    } else {
        g_buddyCustom = true;
        g_buddyCustomDef = hatch_avatar(profile);
    }
    irDirtyMask = 0xFFFFFFFFu;
    g_ballDirty = true;
}

static bool hatch_save(void *)
{
    sugarat_bsp_touch_flash_window(2000);
    const bool saved = pet_family_store_save(&hatch_store, &hatch_family);
    sugarat_bsp_touch_flash_window_end();
    if (saved) hatch_dirty_ms = 0;
    else hatch_notice = hatch_store.notice ? hatch_store.notice : "Save unconfirmed; restart";
    return saved;
}

static void hatch_load()
{
    pet_species_register();
    pet_model_init(&hatch_model, 0);
    char directory[192];
    if (sugarat_bsp_appdata_begin("threejs_badge", directory, sizeof(directory)) == ESP_OK) {
        pet_family_store_open(&hatch_store, directory, &hatch_family);
    } else {
        pet_family_nvs_open(&hatch_nvs, &hatch_store, &hatch_family);
    }
    if (hatch_store.loaded) {
        pet_family_restore(&hatch_family, &hatch_model);
        hatch_apply_avatar();
    }
    if (!hatch_store.writable)
        hatch_notice = hatch_store.notice ? hatch_store.notice : "Family storage unavailable";
}

static bool hatch_send(void *, const uint8_t mac[6], const uint8_t *data, size_t bytes)
{
    return pet_radio_send(&hatch_radio, mac, data, bytes);
}

static void hatch_close_pair()
{
    if (!hatch_radio_open) return;
    pet_social_close(&hatch_social);
    pet_radio_close(&hatch_radio);
    hatch_radio_open = false;
}

static void hatch_open_pair()
{
    if (!hatch_store.writable) return;
    hatch_notice = nullptr;
    socialStop();
    if (!pet_radio_open(&hatch_radio)) {
        hatch_notice = hatch_radio.notice;
        return;
    }
    hatch_radio_open = true;
    if (!hatch_family.count) {
        pet_id_t identity{};
        if (!pet_random_bytes(identity.bytes, sizeof(identity.bytes)) || pet_id_empty(identity)) {
            hatch_notice = "Could not create a Buddy identity";
            hatch_close_pair();
            return;
        }
        hatch_model.pet.age_ms = 900000;
        hatch_model.pet.energy = 100;
        pet_family_init(&hatch_family, &hatch_model, identity);
        auto &profile = hatch_family.members[0].profile;
        const auto &avatar = g_buddyCustom ? g_buddyCustomDef : AVATARS[g_avatarIdx];
        const int hue = (avatar.hue % 360 + 360) % 360;
        profile.blood[0] = profile.blood[1] = hue / 120;
        profile.traits[PET_COLOR] = (hue % 120) / 15;
        profile.traits[PET_BODY] = identity.bytes[0] % 3;
        profile.traits[PET_EYES] = avatar.face % 8;
        profile.traits[PET_MOUTH] = avatar.face == 8 ? 1 : 0;
        profile.traits[PET_PATTERN] = identity.bytes[1] % 3;
        if (!hatch_save(nullptr)) { hatch_close_pair(); return; }
    }
    if (!pet_social_open(&hatch_social, &hatch_family, hatch_send, hatch_save, nullptr, millis())) {
        hatch_notice = hatch_social.notice;
        hatch_close_pair();
    }
}

static void hatch_suspend()
{
    hatch_close_pair();
    if (hatch_page == HatchPage::Pair) hatch_page = HatchPage::Menu;
    if (hatch_dirty_ms && hatch_store.writable) hatch_save(nullptr);
}

static void hatch_tick(uint32_t elapsed)
{
    if (!hatch_family.count || !hatch_store.writable) return;
    if (uiMode == UI_HATCH && hatch_page == HatchPage::Family &&
        hatch_family.has_egg && hatch_browse == hatch_family.count &&
        hatch_family.pending.phase == PET_TX_NONE && hatch_family.egg_ms < PET_EGG_TIME_MS) {
        hatch_family.tending_egg = true;
        pet_family_tick(&hatch_family, elapsed);
        hatch_dirty_ms += elapsed;
    } else if (emu_idle_on()) {
        auto &member = hatch_family.members[hatch_family.active];
        const bool changed = member.profile.age_ms < 900000 || member.breed_rest_ms;
        if (member.profile.age_ms < 900000)
            member.profile.age_ms = std::min<uint32_t>(member.profile.age_ms + elapsed, 900000);
        hatch_model.pet.age_ms = member.profile.age_ms;
        hatch_family.tending_egg = false;
        pet_family_tick(&hatch_family, elapsed);
        if (changed) hatch_dirty_ms += elapsed;
    }
    if (hatch_dirty_ms >= 60000) hatch_save(nullptr);
}

static void hatch_text(const char *text, int y, uint16_t color = RGB565_WHITE)
{
    mdPrint(CX - mdTextW(text) / 2, y, text, color);
}

static void hatch_footer(const char *text)
{
    canvas->setTextColor(rgb565(155, 155, 155));
    canvas->setTextSize(1);
    canvas->setCursor(CX - strlen(text) * 3, 310);
    canvas->print(text);
}

static void hatch_title(const char *text)
{
    canvas->fillScreen(RGB565_BLACK);
    mtPrint(CX - mtTextW(text) / 2, 44, text, UI_PASTELS[UIC_MEET]);
}

static unsigned hatch_move(unsigned value, unsigned count, bool previous, bool next)
{
    return (value + count + next - previous) % count;
}

static void hatch_pair_frame(bool previous, bool next, bool select)
{
    hatch_title("PAIR");
    if (hatch_radio_open) {
        pet_social_tick(&hatch_social, millis());
        pet_radio_poll(&hatch_radio, &hatch_social);
    }
    const auto state = hatch_radio_open ? hatch_social.state : PET_SOCIAL_FAULT;
    char status[64]{};
    if (state == PET_SOCIAL_SEARCH) {
        unsigned fresh[PET_NEARBY_MAX];
        unsigned count = 0;
        for (unsigned index = 0; index < hatch_social.nearby_count; ++index)
            if (millis() - hatch_social.nearby[index].seen_ms <= 5000)
                fresh[count++] = index;
        hatch_option = hatch_move(hatch_option % (count + 1), count + 1, previous, next);
        if (hatch_option < count) {
            const auto &candidate = hatch_social.nearby[fresh[hatch_option]];
            snprintf(status, sizeof(status), "Buddy %02X%02X", candidate.mac[4], candidate.mac[5]);
            hatch_text(status, 138);
            hatch_text("Choose on both devices", 185, UI_PASTELS[UIC_MEET]);
            if (select && pet_social_select(&hatch_social, fresh[hatch_option])) hatch_option = 0;
        } else {
            hatch_text(count ? "Back" : "Looking for Buddies...", 138);
            if (select) { hatch_close_pair(); hatch_page = HatchPage::Menu; hatch_option = 0; }
        }
        uint8_t local_mac[6];
        if (esp_wifi_get_mac(WIFI_IF_STA, local_mac) == ESP_OK) {
            snprintf(status, sizeof(status), "You are %02X%02X", local_mac[4], local_mac[5]);
            hatch_text(status, 240);
        }
        hatch_footer("Center: select   Sides: browse");
        return;
    }
    if (state == PET_SOCIAL_VERIFY) {
        hatch_option = hatch_move(hatch_option % 2, 2, previous, next);
        snprintf(status, sizeof(status), "%06lu", (unsigned long)(hatch_social.code % 1000000));
        mtPrint(CX - mtTextW(status) / 2, 112, status, RGB565_WHITE);
        hatch_text("Match the other screen", 166, UI_PASTELS[UIC_MEET]);
        hatch_text(hatch_option ? "Cancel" : hatch_social.confirmed ? "Waiting for confirmation" : "Confirm", 224);
        if (select) {
            if (hatch_option) { hatch_close_pair(); hatch_page = HatchPage::Menu; hatch_option = 0; }
            else pet_social_confirm(&hatch_social);
        }
    } else if (state == PET_SOCIAL_LINKED) {
        const char *const items[] = {"Say hello", "Send a heart", "Play together", "Make an egg", "Back"};
        hatch_option = hatch_move(hatch_option % 5, 5, previous, next);
        const auto *peer = pet_family_friend(&hatch_family, &hatch_social.peer, false);
        const unsigned marks = peer ? __builtin_popcount(peer->interactions) : 0;
        snprintf(status, sizeof(status), "Friendship %u / 3", marks);
        hatch_text(status, 110, UI_PASTELS[UIC_MEET]);
        hatch_text(items[hatch_option], 162);
        if (select) {
            if (hatch_option < 3) pet_social_interact(&hatch_social, hatch_option);
            else if (hatch_option == 3) pet_social_breed(&hatch_social);
            else { hatch_close_pair(); hatch_page = HatchPage::Menu; hatch_option = 0; }
        }
        if (hatch_family.has_egg && hatch_family.pending.phase == PET_TX_NONE)
            hatch_text("Egg delivered: open Family", 224);
        else if (hatch_family.pending.phase != PET_TX_NONE)
            hatch_text("Saving both eggs...", 224);
        else if (hatch_social.wants_egg)
            hatch_text("Both players must agree", 224);
        else if (hatch_social.notice && strncmp(hatch_social.notice, "Need", 4) == 0)
            hatch_text("Need adults, activities & room", 224);
    } else {
        hatch_text(state == PET_SOCIAL_KEY ? "Waiting for the other badge" :
                   (hatch_notice ? hatch_notice : "Pairing stopped"), 135);
        hatch_text("Back", 220, UI_PASTELS[UIC_MEET]);
        if (select) { hatch_close_pair(); hatch_page = HatchPage::Menu; hatch_option = 0; }
    }
    hatch_footer("Center: select   Sides: browse");
}

static void hatch_draw_egg()
{
    const int offset = (int)(4 * sinf(millis() / 160.0f));
    const uint16_t shell = UI_PASTELS[UIC_PLAY];
    for (int row = -50; row <= 47; ++row) {
        const float unit = row / 51.0f;
        const int width = (int)((36 + row * 0.16f) * sqrtf(1 - unit * unit));
        canvas->fillRect(CX + offset - width, 157 + row, 2 * width + 1, 1, shell);
    }
    canvas->fillCircle(CX + offset - 9, 138, 6, UI_PASTELS[UIC_MEET]);
    canvas->fillCircle(CX + offset + 11, 165, 8, UI_PASTELS[UIC_MEET]);
    canvas->fillCircle(CX + offset - 12, 180, 5, UI_PASTELS[UIC_MEET]);
}

static void hatch_family_frame(bool previous, bool next, bool select)
{
    hatch_title("FAMILY");
    const unsigned back = hatch_family.count + (unsigned)hatch_family.has_egg;
    hatch_browse = hatch_move(hatch_browse % (back + 1), back + 1, previous, next);
    if (!hatch_store.writable && hatch_notice) hatch_text(hatch_notice, 265);
    if (hatch_browse == back) {
        hatch_text(hatch_family.count ? "Back" : "Pair to start your family", 158);
        if (select) { hatch_page = HatchPage::Menu; hatch_option = 0; }
    } else if (hatch_family.has_egg && hatch_browse == hatch_family.count) {
        hatch_draw_egg();
        if (hatch_family.pending.phase != PET_TX_NONE) {
            hatch_text("Meet the same Buddy to sync", 230);
        } else if (hatch_family.egg_ms >= PET_EGG_TIME_MS) {
            hatch_text("Tap center to hatch", 230);
            if (select && hatch_store.writable && pet_family_hatch(&hatch_family, &hatch_model) &&
                hatch_save(nullptr)) {
                hatch_browse = hatch_family.active;
                hatch_apply_avatar();
                hatch_reveal_until = millis() + 2300;
            }
        } else {
            char progress[48];
            const unsigned seconds = (PET_EGG_TIME_MS - hatch_family.egg_ms + 999u) / 1000u;
            snprintf(progress, sizeof(progress), "Keep warm   %02u:%02u", seconds / 60, seconds % 60);
            hatch_text(progress, 230);
        }
    } else {
        const auto &profile = hatch_family.members[hatch_browse].profile;
        static unsigned shown = UINT32_MAX;
        static uint16_t *sprite;
        static AvatarDef appearance{};
        if (shown != hatch_browse) {
            shown = hatch_browse;
            free(sprite);
            appearance = profile.generation != 1 ? hatch_avatar(profile) :
                prefs.getUShort("bcust", qrName[0] ? 0 : 1) != 0 ? AvatarDef{
                    nullptr, nullptr, static_cast<int16_t>(prefs.getUShort("bhue", 0) % 360),
                    prefs.getUShort("bsat", 100) / 100.0f,
                    static_cast<uint8_t>(prefs.getUShort("bface", 0) % 9), 0
                } : AVATARS[g_avatarIdx];
            sprite = dvdGenSprite(PAL_RAINBOW, PAL_N, appearance.hue, appearance.sat);
        }
        dvdBlit(sprite, CX, 160, 60, 255);
        const auto current_avatar = g_buddyCustomDef;
        const bool custom = g_buddyCustom;
        g_buddyCustom = true;
        g_buddyCustomDef = appearance;
        drawIdleFaceLook(CX, 160, 60, 0, 0, 0, 1.0f);
        g_buddyCustom = custom;
        g_buddyCustomDef = current_avatar;
        hatch_text(millis() < hatch_reveal_until ? "Welcome, little Buddy!" :
                   hatch_browse == hatch_family.active ? "Current Buddy" : "Use this Buddy", 230);
        if (select && hatch_store.writable && pet_family_select(&hatch_family, &hatch_model, hatch_browse) &&
            hatch_save(nullptr)) {
            hatch_apply_avatar();
            hatch_page = HatchPage::Menu;
            hatch_option = 0;
            uiMode = UI_ANIM;
            slot = 0;
        }
    }
    hatch_footer("Center: select   Sides: browse");
}

/** Leaves the current Hatch page the way its Back item does, ending any pairing. */
static void hatch_back()
{
    if (hatch_page == HatchPage::Menu) {
        hatch_suspend();
        uiMode = UI_MENU;
        return;
    }
    hatch_close_pair();
    hatch_page = HatchPage::Menu;
    hatch_option = 0;
}

static void hatch_frame(uint32_t, bool previous, bool next, bool select)
{
    switch (hatch_page) {
    case HatchPage::Pair: hatch_pair_frame(previous, next, select); break;
    case HatchPage::Family: hatch_family_frame(previous, next, select); break;
    case HatchPage::Menu:
        hatch_title("HATCH");
        hatch_option = hatch_move(hatch_option % 3, 3, previous, next);
        hatch_text(hatch_option == 0 ? "Pair nearby" : hatch_option == 1 ? "Family" : "Back", 155);
        if (hatch_notice) hatch_text(hatch_notice, 226);
        hatch_footer("Center: select   Sides: browse");
        if (!select) break;
        if (hatch_option == 0) {
            hatch_page = HatchPage::Pair;
            hatch_open_pair();
            hatch_option = 0;
        } else if (hatch_option == 1) {
            hatch_page = HatchPage::Family;
            hatch_browse = hatch_family.has_egg ? hatch_family.count : hatch_family.active;
        } else {
            hatch_suspend();
            uiMode = UI_MENU;
        }
        break;
    }
}
