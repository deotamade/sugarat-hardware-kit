#pragma once

// Touch input for the original three-button interface. Games keep press-and-hold buttons on the
// left, middle and right thirds of the screen, and a quick left-to-right swipe leaves them. Every
// other screen acts when the finger lifts: a tap on a drawn item selects it, left to right goes
// back, and other swipes scroll or page. Include after the emulator and hatch_back().

enum : uint8_t { TOUCH_PREVIOUS = 1, TOUCH_NEXT = 2, TOUCH_SELECT = 4 };

/** Screen coordinates of a touch. */
struct TouchPoint {
    int x, y;
};

static constexpr int TOUCH_SWIPE_PX = 40;
// Row pitch of uiDrawList() and uiDrawSetMenu().
static constexpr int TOUCH_ROW_PX = 34;
static constexpr int TOUCH_LIST_TOP = 96;
static constexpr int TOUCH_LIST_BOTTOM = 330;
static constexpr int TOUCH_SETMENU_TOP = 81;
static constexpr int TOUCH_PIN_BOX_Y = 150, TOUCH_PIN_BOX_W = 42, TOUCH_PIN_BOX_H = 56, TOUCH_PIN_GAP = 9;
static constexpr int TOUCH_SCHED_ARROW_Y = 320, TOUCH_SCHED_ARROW_REACH = 32;

static constexpr uint32_t TOUCH_GAME_QUIT_MS = 2000;
// A game swipe must be this quick, so that sliding a held finger in Pong keeps playing.
static constexpr uint32_t TOUCH_GAME_SWIPE_MS = 500;
static constexpr int TOUCH_GAME_SWIPE_PX = 80;
// Queue entry: a frame with no buttons, after which touch_frame_done() leaves the game.
static constexpr uint8_t TOUCH_EXIT_GAME = 0x80;

static uint8_t touch_queue[8];
static int touch_queued;
// Start of a middle-third hold in Snake or Pong; 0 when none is pending.
static uint32_t touch_quit_hold_ms;
// Where and when the current game-screen touch started.
static TouchPoint touch_game_start;
static uint32_t touch_game_start_ms;
static bool touch_exit_after_frame;

/** True while the screen is a game, whose buttons follow the finger while it is down. */
static bool touch_immediate()
{
    return uiMode >= UI_SNAKE && uiMode <= UI_PET;
}

/** Returns the button of the third of the screen that contains x. */
static int touch_zone(int x)
{
    return x < W / 3 ? TOUCH_PREVIOUS : x >= W * 2 / 3 ? TOUCH_NEXT : TOUCH_SELECT;
}

// One frame down and one frame up, so emu_frame() sees a press edge and a short release.
static void touch_press(uint8_t button)
{
    if (touch_queued + 2 > (int)sizeof(touch_queue)) return;
    touch_queue[touch_queued++] = button;
    touch_queue[touch_queued++] = 0;
}

/** Discards queued presses and holds, for example when the application pauses. */
static void touch_reset()
{
    touch_queued = 0;
    touch_quit_hold_ms = 0;
    touch_exit_after_frame = false;
}

/**
 * Returns the buttons for a finger that went down on a game screen. Snake and Pong quit on a
 * middle press, so while a round runs the middle third waits for a two-second hold instead.
 * @param point Where the finger went down.
 * @param now_ms Current time in milliseconds.
 * @returns Buttons to hold until the finger lifts.
 */
static int touch_game_press(TouchPoint point, uint32_t now_ms)
{
    touch_game_start = point;
    touch_game_start_ms = now_ms;
    const int button = touch_zone(point.x);
    const int game = uiMode - UI_SNAKE;
    if (button != TOUCH_SELECT || gameCenterIsAction(game) || gameIsOver(game)) return button;
    touch_quit_hold_ms = now_ms ? now_ms : 1;
    return 0;
}

/**
 * Ends a game-screen touch; a quick left-to-right swipe leaves the game for its list.
 * @param end Where the finger lifted.
 * @param now_ms Current time in milliseconds.
 */
static void touch_game_release(TouchPoint end, uint32_t now_ms)
{
    touch_quit_hold_ms = 0;
    const int dx = end.x - touch_game_start.x, dy = end.y - touch_game_start.y;
    if (!touch_immediate() || now_ms - touch_game_start_ms > TOUCH_GAME_SWIPE_MS ||
        dx < TOUCH_GAME_SWIPE_PX || abs(dy) * 2 > dx)
        return;
    // The release frame runs inside the game, so a middle press ends there instead of
    // reaching the list as a tap.
    touch_queued = 0;
    touch_queue[touch_queued++] = TOUCH_EXIT_GAME;
}

/**
 * Queues the quit press once a Snake or Pong middle hold reaches two seconds.
 * @param now_ms Current time in milliseconds.
 */
static void touch_game_tick(uint32_t now_ms)
{
    if (!touch_quit_hold_ms || now_ms - touch_quit_hold_ms < TOUCH_GAME_QUIT_MS) return;
    touch_quit_hold_ms = 0;
    if (touch_immediate()) touch_press(TOUCH_SELECT);
}

/**
 * Returns the button mask for the next emu_frame() call.
 * @param held Buttons held by a finger on a game screen.
 * @returns The next queued press or release frame, otherwise held.
 */
static int touch_take_input(int held)
{
    if (!touch_queued) return held;
    int input = touch_queue[0];
    memmove(touch_queue, touch_queue + 1, --touch_queued);
    if (input == TOUCH_EXIT_GAME) {
        touch_exit_after_frame = true;
        input = 0;
    }
    return input;
}

/** Call after each emu_frame(); completes a swipe out of a game. */
static void touch_frame_done()
{
    if (!touch_exit_after_frame) return;
    touch_exit_after_frame = false;
    if (touch_immediate()) uiMode = UI_MENU; // the state change of the emulator's own quit
}

// Sub-pages leave with the Select press of the original firmware, which also saves Rotate and
// Proximity as they are shown.
static void touch_back()
{
    switch (uiMode) {
    case UI_MENU:
        menuSel = uiListCount(menuCat) - 1;
        touch_press(TOUCH_SELECT);
        break;
    case UI_SETMENU:
        setMenuSel = SETMENU_N - 1;
        touch_press(TOUCH_SELECT);
        break;
    case UI_HOME: // the same state change as Watch > Conf Buddy
        slot = 0;
        slotStartMs = millis();
        uiMode = UI_ANIM;
        break;
    case UI_PIN: // Select would enter the digit
        pinErrorUntil = 0;
        uiMode = UI_MENU;
        break;
    case UI_SET: // Select would save the previewed avatar, which renames the badge
        g_faceForce = -1;
        g_avatarFaceIdx = g_avatarIdx;
        free(setSpr);
        setSpr = nullptr;
        setShown = -1;
        uiMode = UI_SETMENU;
        break;
    case UI_HATCH:
        hatch_back();
        break;
    case UI_SCHED:
    case UI_ROT:
    case UI_DRAW:
    case UI_FLASH:
    case UI_SETUP:
    case UI_QR:
    case UI_MET:
    case UI_LB:
    case UI_PROX:
    case UI_VCAL:
    case UI_BLOG:
        touch_press(TOUCH_SELECT);
        break;
    default:
        break;
    }
}

static void touch_list_tap(TouchPoint point)
{
    const int count = uiListCount(menuCat);
    if (point.y < TOUCH_LIST_TOP) {
        menuSel = max(menuSel - 3, 0);
        return;
    }
    if (point.y >= TOUCH_LIST_BOTTOM) {
        menuSel = min(menuSel + 3, count - 1);
        return;
    }
    // uiDrawList() scrolls so that the first visible row is menuSel - 2, clamped; row i fills the
    // band from 96 + 34 i - scroll, around its pill.
    const int first = constrain(menuSel - 2, 0, max(count - UI_LIST_VISIBLE, 0));
    const int row = (point.y - TOUCH_LIST_TOP + first * TOUCH_ROW_PX) / TOUCH_ROW_PX;
    if (row >= count) return;
    menuSel = row;
    touch_press(TOUCH_SELECT);
}

static void touch_home_tap(TouchPoint point)
{
    for (int index = 0; index < UI_NCATS; ++index) {
        const float dx = point.x - uiBub[index].x, dy = point.y - uiBub[index].y;
        const float reach = uiBub[index].r + 8;
        if (dx * dx + dy * dy > reach * reach) continue;
        uiHomeFocus = index;
        touch_press(TOUCH_SELECT);
        return;
    }
}

static void touch_pin_tap(TouchPoint point)
{
    const int left = CX - (UI_PIN_LEN * TOUCH_PIN_BOX_W + (UI_PIN_LEN - 1) * TOUCH_PIN_GAP) / 2 +
        pinPos * (TOUCH_PIN_BOX_W + TOUCH_PIN_GAP);
    const bool on_box = point.x >= left - 8 && point.x < left + TOUCH_PIN_BOX_W + 8 &&
        point.y >= TOUCH_PIN_BOX_Y - 12 && point.y < TOUCH_PIN_BOX_Y + TOUCH_PIN_BOX_H + 12;
    touch_press(on_box ? TOUCH_NEXT : touch_zone(point.x));
}

static void touch_tap(TouchPoint point)
{
    switch (uiMode) {
    case UI_HOME:
        touch_home_tap(point);
        break;
    case UI_MENU:
        touch_list_tap(point);
        break;
    case UI_SETMENU:
        if (point.y >= TOUCH_SETMENU_TOP) {
            const int row = (point.y - TOUCH_SETMENU_TOP) / TOUCH_ROW_PX;
            if (row < SETMENU_N) {
                setMenuSel = row;
                touch_press(TOUCH_SELECT);
            }
        }
        break;
    case UI_SCHED: // the arrows sit in the middle third, where a tap otherwise goes back
        if (abs(point.y - TOUCH_SCHED_ARROW_Y) <= TOUCH_SCHED_ARROW_REACH &&
            abs(point.x - CX) <= 20 + TOUCH_SCHED_ARROW_REACH)
            touch_press(point.x < CX ? TOUCH_PREVIOUS : TOUCH_NEXT);
        else
            touch_press(touch_zone(point.x));
        break;
    case UI_PIN:
        touch_pin_tap(point);
        break;
    default:
        touch_press(touch_zone(point.x));
        break;
    }
}

// Left to right goes back everywhere except Conf Buddy and the Watch animations, which page.
static void touch_swipe_sideways(bool rightward)
{
    switch (uiMode) {
    case UI_ANIM:
        touch_press(rightward ? TOUCH_PREVIOUS : TOUCH_NEXT);
        break;
    default:
        if (rightward) touch_back();
        else if (uiMode != UI_HOME && uiMode != UI_MENU && uiMode != UI_SETMENU) touch_press(TOUCH_NEXT);
        break;
    }
}

static void touch_swipe_vertical(int dy)
{
    const int rows = max(1, (abs(dy) + TOUCH_ROW_PX / 2) / TOUCH_ROW_PX);
    const int step = dy < 0 ? rows : -rows; // a finger moving up reveals later rows
    switch (uiMode) {
    case UI_MENU:
        menuSel = constrain(menuSel + step, 0, uiListCount(menuCat) - 1);
        break;
    case UI_SETMENU:
        setMenuSel = constrain(setMenuSel + step, 0, SETMENU_N - 1);
        break;
    case UI_MET:
        for (int index = 0; index < min(rows, 4); ++index)
            touch_press(dy < 0 ? TOUCH_NEXT : TOUCH_PREVIOUS);
        break;
    case UI_PIN: // paged screens, where left to right is taken by Back
    case UI_SCHED:
    case UI_SET:
    case UI_LB:
    case UI_HATCH:
    case UI_ROT:
    case UI_PROX:
    case UI_VCAL:
        touch_press(dy < 0 ? TOUCH_NEXT : TOUCH_PREVIOUS);
        break;
    default:
        break;
    }
}

/**
 * Queues the presses for a finished touch on a non-game screen.
 * @param start Where the finger went down.
 * @param end Where the finger lifted.
 */
static void touch_gesture(TouchPoint start, TouchPoint end)
{
    const int dx = end.x - start.x, dy = end.y - start.y;
    if (abs(dx) >= TOUCH_SWIPE_PX && abs(dx) > abs(dy))
        touch_swipe_sideways(dx > 0);
    else if (abs(dy) >= TOUCH_SWIPE_PX)
        touch_swipe_vertical(dy);
    else
        touch_tap(start);
}
