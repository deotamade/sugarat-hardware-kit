/* SPDX-License-Identifier: Apache-2.0 */
#pragma once
#include <stdint.h>

#define ORBIT_SONG_COUNT 12
#define ORBIT_STEPS 64
#define ORBIT_MAX_NOTES 64
#define ORBIT_MAX_CONST_PTS 10
#define ORBIT_MAX_CONST_EDGES 10
#define ORBIT_SCALE_LEN 8

typedef enum {
    ORBIT_TIMBRE_BRASS = 0,
    ORBIT_TIMBRE_CELESTA,
    ORBIT_TIMBRE_KALIMBA,
    ORBIT_TIMBRE_VELVET,
} orbit_timbre_t;

typedef struct {
    uint8_t step;
    uint8_t midi;
    uint8_t role; /* 0 = harmony, 1 = melody */
} orbit_note_t;

typedef struct {
    int8_t x; /* -100..100 */
    int8_t y; /* -100..100 */
} orbit_pt_t;

typedef struct {
    uint8_t a;
    uint8_t b;
} orbit_edge_t;

typedef struct {
    const char *name;
    const char *piece;
    const char *element;
    orbit_timbre_t timbre;
    float base_rev_per_sec;
    uint32_t sky_bg;
    uint32_t ring_color;
    uint32_t accent_color;
    uint32_t star_color;
    uint32_t harmony_color;
    uint32_t dust_colors[3];
    uint8_t pt_count;
    orbit_pt_t pts[ORBIT_MAX_CONST_PTS];
    uint8_t edge_count;
    orbit_edge_t edges[ORBIT_MAX_CONST_EDGES];
    uint8_t stardust_scale[ORBIT_SCALE_LEN];
    uint8_t custom_scale[ORBIT_SCALE_LEN];
    uint8_t note_count;
    orbit_note_t notes[ORBIT_MAX_NOTES];
} orbit_song_t;

extern const orbit_song_t orbit_songs[ORBIT_SONG_COUNT];
