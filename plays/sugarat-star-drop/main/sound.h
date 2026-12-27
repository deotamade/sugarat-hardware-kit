/** Short synthesized effects shared by SDL and the badge speaker. */
#pragma once
#include <stdint.h>

typedef enum {
    QUIET, STEP, TURN, LAND, DROP, START, PAUSE, RESUME, CLEAR, CHAIN, FINISH
} Sound;
enum { RATE=16000, BLOCK=160 };
typedef struct { Sound effect; unsigned offset; } Voice;

/** Render up to 10 ms of mono samples. A completed effect becomes QUIET. */
void synth(Voice *voice, int16_t pcm[BLOCK], int volume);
void speaker_start(void);
void speaker_play(Sound sound);
