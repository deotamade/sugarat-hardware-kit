/** Star Drop simulation. All input coordinates are physical 360 px screen pixels. */
#pragma once
#include <stdint.h>
#include <stdbool.h>
#include "sound.h"

enum { WIDTH=10, HEIGHT=16, TYPES=9, SIDE=180 };
typedef enum { READY, PLAY, PAUSED, OVER, EXIT_FAILED, EXIT_ARMED } Phase;
typedef enum { DOWN, MOVE, UP, CANCEL } Touch;
typedef struct {
    bool held, sliding, fast, moved;
    int x, y, anchor, age;
} Gesture;
typedef struct {
    uint8_t board[HEIGHT][WIDTH], bag[TYPES];
    int remaining, type, next, x, y, gravity, grounded, chain;
    uint16_t mask;
    unsigned score, lines;
    uint32_t seed;
    Phase phase;
    Sound sound;
    Gesture finger;
    bool dirty;
} Game;

void game_init(Game *g, uint32_t seed);
void game_pause(Game *g);
void game_key(Game *g);
void game_tick(Game *g, int ms);
void game_touch(Game *g, Touch event, int x, int y);
int landing(const Game *g);
unsigned level(const Game *g);
uint16_t shape(int type);
int color(int type);
/** Write the complete 180-square logical frame in RGB888 packed in 32-bit words. */
void render(const Game *g, uint32_t pixels[SIDE*SIDE]);
