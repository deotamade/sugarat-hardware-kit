#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#define SDGOODS_PORT
#define SDGOODS_HOST_PREVIEW
struct Preferences {
    void begin() {}
    uint16_t getUShort(const char *, uint16_t fallback) { return fallback; }
    void putUShort(const char *, uint16_t) {}
    void readString(const char *key, char *value, size_t size) {
        if (strcmp(key, "bname") == 0) snprintf(value, size, "Demo");
    }
};
static void socialMetLoad() {}
static void lbLoad() {}
static float socialNearestRssi() { return -100; }
static uint32_t esp_random() { return 0; }
static void sdgoods_cc_open() {}
#include "../main/upstream/tools/emulator/emu.cpp"
static void hatch_frame(uint32_t, bool, bool, bool) {}
static int hatch_backs;
static void hatch_back()
{
    ++hatch_backs;
    uiMode = UI_MENU;
}
#include "../main/apps/badge_touch.hpp"

static void advance(int frames)
{
    for (int index = 0; index < frames; ++index) {
        emu_frame(50, touch_take_input(0));
        touch_frame_done();
    }
}

static void tap(int x, int y)
{
    touch_gesture({x, y}, {x, y});
    advance(4);
}

static void swipe(int dx, int dy)
{
    touch_gesture({180, 200}, {180 + dx, 200 + dy});
    advance(4);
}

// Text top of list row index, as drawn by uiDrawList() once its scroll settles.
static int list_row_y(int index)
{
    const int count = uiListCount(menuCat);
    const int first = constrain(menuSel - 2, 0, max(count - UI_LIST_VISIBLE, 0));
    return 105 + index * TOUCH_ROW_PX - first * TOUCH_ROW_PX + 8;
}

static void tap_bubble(int category)
{
    tap((int)uiBub[category].x, (int)uiBub[category].y);
}

int main()
{
    theCanvas.fb = static_cast<uint16_t *>(calloc(W * H, sizeof(uint16_t)));
    assert(theCanvas.fb);
    emu_init();
    advance(125);
    assert(uiMode == UI_ANIM && emu_idle_on());

    // Conf Buddy: the middle opens the home bubbles, a sideways swipe changes the animation.
    swipe(-80, 0);
    assert(uiMode == UI_ANIM && slot == 1);
    swipe(80, 0);
    assert(slot == 0);
    tap(180, 200);
    assert(uiMode == UI_HOME);
    advance(20);

    // Each bubble opens its own list, even the ones on the left and right.
    tap_bubble(UIC_MEET);
    assert(uiMode == UI_MENU && menuCat == UIC_MEET);
    swipe(90, 0);
    assert(uiMode == UI_HOME);
    advance(20);
    tap_bubble(UIC_WATCH);
    assert(uiMode == UI_MENU && menuCat == UIC_WATCH);
    swipe(90, 0);
    advance(20);
    tap_bubble(UIC_PLAY);
    assert(uiMode == UI_MENU && menuCat == UIC_PLAY && menuSel == 0);

    // A tapped row opens that row, not the highlighted one.
    tap(180, list_row_y(1));
    assert(uiMode == UI_PONG);
    uiMode = UI_MENU;
    tap(180, list_row_y(3));
    assert(uiMode == UI_TETRIS);
    uiMode = UI_MENU;

    // In Snake a short middle press keeps playing; a two-second hold quits like the other games.
    tap(180, list_row_y(0));
    assert(uiMode == UI_SNAKE);
    int held = touch_game_press({180, 200}, millis());
    emu_frame(50, touch_take_input(held));
    emu_frame(50, touch_take_input(held));
    touch_game_release({180, 200}, millis());
    advance(2);
    assert(uiMode == UI_SNAKE);
    held = touch_game_press({180, 200}, millis());
    for (int index = 0; index < 20; ++index) {
        touch_game_tick(millis());
        emu_frame(50, touch_take_input(held));
    }
    assert(uiMode == UI_SNAKE);
    for (int index = 0; index < 24; ++index) {
        touch_game_tick(millis());
        emu_frame(50, touch_take_input(held));
    }
    touch_game_release({180, 200}, millis());
    advance(2);
    assert(uiMode == UI_MENU);

    // A quick left-to-right swipe leaves any game; a slow slide of a held finger keeps playing.
    const int swipe_games[] = {0, 1, 2, 3};
    for (int game : swipe_games) {
        tap(180, list_row_y(game));
        assert(uiMode == UI_SNAKE + game);
        const int start_x = game == 2 ? 180 : 60; // Sphere Run: start on the jump button
        held = touch_game_press({start_x, 200}, millis());
        for (int index = 0; index < 4; ++index) emu_frame(50, touch_take_input(held));
        touch_game_release({start_x + 120, 210}, millis());
        advance(6);
        assert(uiMode == UI_MENU && menuCat == UIC_PLAY);
    }
    tap(180, list_row_y(1));
    held = touch_game_press({60, 200}, millis());
    for (int index = 0; index < 14; ++index) emu_frame(50, touch_take_input(held));
    touch_game_release({200, 200}, millis());
    advance(2);
    assert(uiMode == UI_PONG);
    uiMode = UI_MENU;
    advance(2);

    // Long lists scroll with a vertical swipe or the areas above and below the rows.
    swipe(90, 0);
    advance(20);
    tap_bubble(UIC_WATCH);
    swipe(0, -110);
    assert(uiMode == UI_MENU && menuSel == 3);
    tap(180, 340);
    assert(menuSel == 6);
    tap(180, 70);
    assert(menuSel == 3);
    tap(180, list_row_y(5));
    assert(uiMode == UI_ANIM && slot == 5);
    tap(180, 200);
    assert(uiMode == UI_HOME);
    swipe(90, 0);
    assert(uiMode == UI_ANIM && slot == 0);

    // Schedule arrows sit in the middle third but page instead of going back.
    tap(180, 200);
    advance(20);
    tap_bubble(UIC_MEET);
    tap(180, list_row_y(0));
    assert(uiMode == UI_SCHED && schedIdx == 0);
    tap(205, 320);
    assert(uiMode == UI_SCHED && schedIdx == 1);
    tap(155, 320);
    assert(schedIdx == 0);
    tap(180, 200);
    assert(uiMode == UI_MENU);

    // Every Meet page goes back with left to right and pages with the other swipes.
    tap(180, list_row_y(0));
    swipe(-80, 0);
    assert(uiMode == UI_SCHED && schedIdx == 1);
    swipe(0, 80);
    assert(schedIdx == 0);
    swipe(90, 0);
    assert(uiMode == UI_MENU && menuCat == UIC_MEET);
    const UiMode meet_pages[] = {UI_QR, UI_MET, UI_LB};
    for (int row = 1; row <= 3; ++row) {
        tap(180, list_row_y(row));
        assert(uiMode == meet_pages[row - 1]);
        if (uiMode == UI_LB) {
            swipe(0, -80);
            assert(lbGame == 1);
        }
        swipe(90, 0);
        assert(uiMode == UI_MENU && menuCat == UIC_MEET);
    }
    tap(180, list_row_y(4));
    assert(uiMode == UI_HATCH);
    swipe(90, 0);
    assert(uiMode == UI_MENU && hatch_backs == 1);

    // Draw and Setup pages go back the same way.
    swipe(90, 0);
    advance(20);
    tap_bubble(UIC_MORE);
    for (int row = 0; row <= 1; ++row) {
        tap(180, list_row_y(row));
        assert(uiMode == (row ? UI_SETUP : UI_DRAW));
        swipe(90, 0);
        assert(uiMode == UI_MENU && menuCat == UIC_MORE);
    }
    tap(180, list_row_y(3));
    assert(uiMode == UI_PIN);
    swipe(90, 0);
    assert(uiMode == UI_MENU && menuCat == UIC_MORE);

    // Settings PIN: tapping the current digit counts up, the middle confirms it.
    swipe(90, 0);
    advance(20);
    tap_bubble(UIC_MORE);
    tap(180, list_row_y(3));
    assert(uiMode == UI_PIN);
    tap(104, 178);
    tap(104, 178);
    tap(180, 290);
    tap(180, 290);
    swipe(0, -60);
    tap(180, 290);
    tap(180, 290);
    assert(uiMode == UI_SETMENU);

    // Settings pages go back to Settings; the avatar picker leaves the saved avatar alone.
    const int saved_avatar = g_avatarIdx;
    tap(180, 88 + 8);
    assert(uiMode == UI_SET);
    swipe(-80, 0);
    advance(2);
    assert(setSel != saved_avatar && g_faceForce == setSel);
    swipe(90, 0);
    assert(uiMode == UI_SETMENU && g_avatarIdx == saved_avatar && g_faceForce == -1);
    const UiMode setting_pages[] = {UI_SET, UI_PROX, UI_ROT, UI_FLASH, UI_SETMENU, UI_BLOG};
    for (int row = 1; row <= 5; ++row) {
        if (row == 4) continue; // Batt opens the SDGoods control center
        tap(180, 88 + row * TOUCH_ROW_PX + 8);
        assert(uiMode == setting_pages[row]);
        swipe(90, 0);
        assert(uiMode == (row == 3 ? UI_MENU : UI_SETMENU)); // App install returns to the list
        if (uiMode == UI_MENU) uiMode = UI_SETMENU;
    }
    tap(180, 88 + 6 * TOUCH_ROW_PX + 8);
    assert(uiMode == UI_MENU && menuCat == UIC_MORE);
    return 0;
}
