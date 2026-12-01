/* SPDX-License-Identifier: Apache-2.0 */
#include "vinyl_audio_asset.h"
#include "vinyl_packed.h"

#define BLOCK_SAMPLES VINYL_PACKED_BLOCK_SAMPLES
#define BLOCK_BYTES (4 + BLOCK_SAMPLES / 2)

extern const uint8_t vinyl_adpcm[] asm("_binary_vinyl_ima_adpcm_bin_start");

static const int8_t index_changes[] = {-1, -1, -1, -1, 2, 4, 6, 8};
static const int16_t steps[] = {
    7, 8, 9, 10, 11, 12, 13, 14, 16, 17, 19, 21, 23, 25, 28, 31, 34, 37, 41, 45,
    50, 55, 60, 66, 73, 80, 88, 97, 107, 118, 130, 143, 157, 173, 190, 209, 230,
    253, 279, 307, 337, 371, 408, 449, 494, 544, 598, 658, 724, 796, 876, 963, 1060,
    1166, 1282, 1411, 1552, 1707, 1878, 2066, 2272, 2499, 2749, 3024, 3327, 3660,
    4026, 4428, 4871, 5358, 5894, 6484, 7132, 7845, 8630, 9493, 10442, 11487,
    12635, 13899, 15289, 16818, 18500, 20350, 22385, 24623, 27086, 29794, 32767,
};

typedef struct {
    uint32_t block_tag;
    int16_t samples[BLOCK_SAMPLES];
} decoded_block_t;

static decoded_block_t cache[2];
static unsigned recent;

static int clamp(int value, int low, int high)
{
    return value < low ? low : value > high ? high : value;
}

static void decode_block(decoded_block_t *out, uint32_t block)
{
    const uint8_t *bytes = vinyl_adpcm + block * BLOCK_BYTES;
    int predictor = bytes[0] | (bytes[1] << 8);
    if (predictor >= 32768) predictor -= 65536;
    int index = clamp(bytes[2], 0, 88);
    out->samples[0] = (int16_t)predictor;

    for (unsigned i = 0; i + 1 < BLOCK_SAMPLES; ++i) {
        const unsigned code = (bytes[4 + i / 2] >> (4 * (i & 1))) & 15u;
        const int step = steps[index];
        int change = step >> 3;
        if (code & 4u) change += step;
        if (code & 2u) change += step >> 1;
        if (code & 1u) change += step >> 2;
        predictor = clamp(predictor + ((code & 8u) ? -change : change), -32768, 32767);
        index = clamp(index + index_changes[code & 7u], 0, 88);
        out->samples[i + 1] = (int16_t)predictor;
    }
    out->block_tag = block + 1;
}

int16_t vinyl_audio_sample(uint32_t sample)
{
    if (sample >= VINYL_PACKED_AUDIO_SAMPLES) return 0;
    const uint32_t block = sample / BLOCK_SAMPLES;
    if (cache[recent].block_tag != block + 1) {
        recent ^= 1u;
        if (cache[recent].block_tag != block + 1) decode_block(&cache[recent], block);
    }
    return cache[recent].samples[sample % BLOCK_SAMPLES];
}
