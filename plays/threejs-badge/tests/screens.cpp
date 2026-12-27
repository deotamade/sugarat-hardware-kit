#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#ifdef BADGE_COMPARE_UPSTREAM
#include BADGE_COMPARE_UPSTREAM
#else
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
#endif

static void advance(int input, int frames)
{
    for (int index = 0; index < frames; ++index) emu_frame(50, input);
}

static void press(int input)
{
    advance(input, 2);
    advance(0, 2);
}

static void snapshot(const char *directory, const char *name)
{
    char path[1024];
    assert(snprintf(path, sizeof(path), "%s/%s.ppm", directory, name) < sizeof(path));
    FILE *file = fopen(path, "wb");
    assert(file);
    fprintf(file, "P6\n360 360\n255\n");
    const auto *pixels = emu_fb();
    unsigned char rgb[W * 3];
    for (int row = 0; row < H; ++row) {
        for (int column = 0; column < W; ++column) {
            const auto pixel = pixels[row * W + column];
            rgb[column * 3] = ((pixel >> 11) & 31) << 3;
            rgb[column * 3 + 1] = ((pixel >> 5) & 63) << 2;
            rgb[column * 3 + 2] = (pixel & 31) << 3;
        }
        assert(fwrite(rgb, sizeof(rgb), 1, file) == 1);
    }
    assert(fclose(file) == 0);
}

int main(int argc, char **argv)
{
    assert(argc == 2);
#ifndef BADGE_COMPARE_UPSTREAM
    theCanvas.fb = static_cast<uint16_t *>(calloc(W * H, sizeof(uint16_t)));
    assert(theCanvas.fb);
#endif
    emu_init();
    batPct = 76;
    advance(0, 30);
    snapshot(argv[1], "boot");
    advance(0, 95);
    assert(emu_idle_on());
    snapshot(argv[1], "buddy");
    emu_social_seen("Demo friend");
    advance(0, 7);
    snapshot(argv[1], "encounter");
    press(4);
    advance(0, 18);
    assert(uiMode == UI_HOME);
    snapshot(argv[1], "home");
    press(4);
    assert(uiMode == UI_MENU && menuCat == UIC_PLAY);
    snapshot(argv[1], "play");
    const char *const games[] = {"snake", "pong", "sphere-run", "roundtris"};
    for (int index = 0; index < 4; ++index) {
        uiMode = UI_MENU;
        menuSel = index;
        press(4);
        assert(uiMode == UI_SNAKE + index);
        advance(index == 1 ? 1 : 0, 9);
        if (index == 2) press(4);
        snapshot(argv[1], games[index]);
    }
    return 0;
}
