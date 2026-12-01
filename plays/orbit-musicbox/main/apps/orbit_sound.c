/* SPDX-License-Identifier: Apache-2.0 */
#include "orbit_sound.h"

#include <math.h>
#include <stdatomic.h>
#include <string.h>

#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "sugarat_audio.h"

#define RATE SUGARAT_AUDIO_SAMPLE_RATE
#define TABLE_SIZE 256
#define VOICE_COUNT 20
#define NOTE_QUEUE_LENGTH 48
#define ATTACK_SAMPLES 24
#define MASTER_SCALE 14200.0f

#define COMB1_LEN 461
#define COMB2_LEN 587
#define COMB3_LEN 733
#define AP_LEN 191

typedef struct {
    uint8_t midi;
    orbit_timbre_t timbre;
    float gain;
    uint16_t delay_samples;
    unsigned generation;
} note_t;

typedef struct {
    float body_sec;
    float bright_sec;
    float sparkle_sec;
    float partial2_gain;
    float partial2_ratio;
    float partial3_gain;
    float partial3_ratio;
    float detune_ratio;
    float detune_mix;
    float pluck_gain;
    float pluck_decay;
} instrument_t;

typedef struct {
    uint32_t phase;
    uint32_t inc;
    uint32_t phase_det;
    uint32_t inc_det;
    uint32_t phase2;
    uint32_t inc2;
    uint32_t phase3;
    uint32_t inc3;
    float body_level;
    float body_decay;
    float bright_level;
    float bright_decay;
    float sparkle_level;
    float sparkle_decay;
    float detune_mix;
    float pluck_level;
    float pluck_decay;
    float pluck_lp;
    uint16_t delay;
    uint8_t attack;
    uint8_t active;
} voice_t;

static const instrument_t s_instruments[] = {
    [ORBIT_TIMBRE_BRASS] = {
        .body_sec = 0.54f, .bright_sec = 0.11f, .sparkle_sec = 0.032f,
        .partial2_gain = 0.34f, .partial2_ratio = 2.0016f,
        .partial3_gain = 0.24f, .partial3_ratio = 4.018f,
        .detune_ratio = 1.0013f, .detune_mix = 0.14f,
        .pluck_gain = 0.22f, .pluck_decay = 0.935f,
    },
    [ORBIT_TIMBRE_CELESTA] = {
        .body_sec = 0.68f, .bright_sec = 0.18f, .sparkle_sec = 0.055f,
        .partial2_gain = 0.25f, .partial2_ratio = 3.0012f,
        .partial3_gain = 0.22f, .partial3_ratio = 5.015f,
        .detune_ratio = 1.0021f, .detune_mix = 0.22f,
        .pluck_gain = 0.11f, .pluck_decay = 0.920f,
    },
    [ORBIT_TIMBRE_KALIMBA] = {
        .body_sec = 0.40f, .bright_sec = 0.068f, .sparkle_sec = 0.018f,
        .partial2_gain = 0.24f, .partial2_ratio = 2.760f,
        .partial3_gain = 0.16f, .partial3_ratio = 5.404f,
        .detune_ratio = 1.0000f, .detune_mix = 0.00f,
        .pluck_gain = 0.30f, .pluck_decay = 0.915f,
    },
    [ORBIT_TIMBRE_VELVET] = {
        .body_sec = 0.64f, .bright_sec = 0.14f, .sparkle_sec = 0.036f,
        .partial2_gain = 0.18f, .partial2_ratio = 2.0005f,
        .partial3_gain = 0.07f, .partial3_ratio = 3.000f,
        .detune_ratio = 1.0025f, .detune_mix = 0.28f,
        .pluck_gain = 0.06f, .pluck_decay = 0.900f,
    },
};

static QueueHandle_t s_queue;
static StaticQueue_t s_queue_control;
static uint8_t s_queue_storage[NOTE_QUEUE_LENGTH * sizeof(note_t)];
static float s_sine[TABLE_SIZE + 1];
static float s_freq[128];
static voice_t s_voices[VOICE_COUNT];
static float s_mix_buf[512];

/* Lightweight wooden music-box resonator (3 LP-damped combs + 1 allpass). */
static float s_comb1[COMB1_LEN];
static float s_comb2[COMB2_LEN];
static float s_comb3[COMB3_LEN];
static float s_ap[AP_LEN];
static float s_comb1_lp, s_comb2_lp, s_comb3_lp;
static size_t s_comb1_idx, s_comb2_idx, s_comb3_idx, s_ap_idx;
static bool s_reverb_live;
static uint32_t s_rng = 0x13579BDFu;

static atomic_uint s_generation;
static atomic_uint s_dropped_notes;
static atomic_uint s_stolen_voices;
static atomic_uint s_clipped_mix_operations;
static atomic_uint s_mixed_peak;
static atomic_uint s_worst_render_us;
static atomic_uint s_slow_blocks;

static inline float sine_at(uint32_t phase)
{
    const uint32_t idx = phase >> 24;
    const float frac = (float)((phase >> 8) & 0xFFFFu) * (1.0f / 65536.0f);
    return s_sine[idx] + (s_sine[idx + 1] - s_sine[idx]) * frac;
}

static inline float next_noise(void)
{
    uint32_t x = s_rng;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    s_rng = x;
    return (float)((int32_t)(x >> 8) - 0x800000) * (1.0f / 8388608.0f);
}

static inline float nyquist_rolloff(float freq_hz)
{
    const float start_hz = RATE * 0.36f; /* 5760 Hz */
    const float stop_hz = RATE * 0.47f;  /* 7520 Hz */
    if (freq_hz <= start_hz) {
        return 1.0f;
    }
    if (freq_hz >= stop_hz) {
        return 0.0f;
    }
    return (stop_hz - freq_hz) / (stop_hz - start_hz);
}

static inline uint32_t hz_to_inc(float hz)
{
    if (hz <= 0.0f || hz >= RATE * 0.49f) {
        return 0u;
    }
    return (uint32_t)(hz * (4294967296.0 / RATE));
}

static inline float soft_limit(float x)
{
    const float ax = fabsf(x);
    if (ax <= 0.78f) {
        return x;
    }
    const float over = ax - 0.78f;
    const float shaped = 0.78f + 0.22f * (over / (over + 0.22f));
    return x < 0.0f ? -shaped : shaped;
}

static void reset_reverb(void)
{
    memset(s_comb1, 0, sizeof(s_comb1));
    memset(s_comb2, 0, sizeof(s_comb2));
    memset(s_comb3, 0, sizeof(s_comb3));
    memset(s_ap, 0, sizeof(s_ap));
    s_comb1_lp = s_comb2_lp = s_comb3_lp = 0.0f;
    s_comb1_idx = s_comb2_idx = s_comb3_idx = s_ap_idx = 0;
    s_reverb_live = false;
}

static void add_voice(const note_t *note)
{
    voice_t *quietest = &s_voices[0];
    for (int i = 0; i < VOICE_COUNT; i++) {
        voice_t *voice = &s_voices[i];
        if (!voice->active) {
            quietest = voice;
            break;
        }
        if (voice->body_level < quietest->body_level) {
            quietest = voice;
        }
    }
    if (quietest->active && quietest->body_level >= 0.002f) {
        atomic_fetch_add_explicit(&s_stolen_voices, 1, memory_order_relaxed);
    }

    const size_t timbre_idx = (size_t)note->timbre < (sizeof(s_instruments) / sizeof(s_instruments[0]))
                                  ? (size_t)note->timbre
                                  : 0u;
    const instrument_t *inst = &s_instruments[timbre_idx];
    const float f0 = s_freq[note->midi & 0x7Fu];
    /* Longer tines (lower pitch) sustain more naturally than short high tines. */
    const float pitch_scale = fminf(1.38f, fmaxf(0.68f, exp2f((72.0f - (float)note->midi) / 30.0f)));
    const float body_sec = inst->body_sec * pitch_scale;
    const float bright_sec = inst->bright_sec * sqrtf(pitch_scale);
    const float sparkle_sec = inst->sparkle_sec * sqrtf(pitch_scale);

    const float f2 = f0 * inst->partial2_ratio;
    const float f3 = f0 * inst->partial3_ratio;
    const float g2 = inst->partial2_gain * nyquist_rolloff(f2);
    const float g3 = inst->partial3_gain * nyquist_rolloff(f3);
    const float det_mix = inst->detune_mix * nyquist_rolloff(f0 * inst->detune_ratio);
    const float base_norm = 1.0f / (1.0f + det_mix);

    *quietest = (voice_t){
        .phase = 0,
        .inc = hz_to_inc(f0),
        .phase_det = (uint32_t)(s_rng & 0x1FFFFFFFu), /* mild random phase offset avoids comb null on attack */
        .inc_det = det_mix > 0.0f ? hz_to_inc(f0 * inst->detune_ratio) : 0u,
        .phase2 = 0,
        .inc2 = g2 > 0.0f ? hz_to_inc(f2) : 0u,
        .phase3 = 0,
        .inc3 = g3 > 0.0f ? hz_to_inc(f3) : 0u,
        .body_level = note->gain * base_norm,
        .body_decay = expf(-1.0f / (body_sec * RATE)),
        .bright_level = note->gain * g2,
        .bright_decay = expf(-1.0f / (bright_sec * RATE)),
        .sparkle_level = note->gain * g3,
        .sparkle_decay = expf(-1.0f / (sparkle_sec * RATE)),
        .detune_mix = det_mix,
        .pluck_level = note->gain * inst->pluck_gain,
        .pluck_decay = inst->pluck_decay,
        .pluck_lp = 0.0f,
        .delay = note->delay_samples,
        .attack = 0,
        .active = 1,
    };
}

static bool render(int16_t *samples, size_t count, void *user_data)
{
    (void)user_data;
    const int64_t started_us = esp_timer_get_time();
    static unsigned playing_generation;
    const unsigned generation = atomic_load(&s_generation);
    if (playing_generation != generation) {
        for (int v = 0; v < VOICE_COUNT; v++) {
            if (!s_voices[v].active) {
                continue;
            }
            if (s_voices[v].delay || !s_voices[v].attack) {
                s_voices[v].active = 0;
                s_voices[v].body_level = 0.0f;
            } else {
                s_voices[v].body_decay = 0.968f;
                s_voices[v].bright_decay = 0.940f;
                s_voices[v].sparkle_decay = 0.900f;
                s_voices[v].pluck_level = 0.0f;
            }
        }
        playing_generation = generation;
    }

    note_t note;
    for (int i = 0; i < NOTE_QUEUE_LENGTH && xQueuePeek(s_queue, &note, 0) == pdTRUE; i++) {
        if (note.generation != generation && note.generation == atomic_load(&s_generation)) {
            break; /* A newer set of notes will start in the next block. */
        }
        if (xQueueReceive(s_queue, &note, 0) == pdTRUE && note.generation == generation) {
            add_voice(&note);
        }
    }

    const size_t n = count <= (sizeof(s_mix_buf) / sizeof(s_mix_buf[0]))
                         ? count
                         : (sizeof(s_mix_buf) / sizeof(s_mix_buf[0]));
    memset(s_mix_buf, 0, n * sizeof(float));

    bool voices_active = false;
    for (int v = 0; v < VOICE_COUNT; v++) {
        voice_t *voice = &s_voices[v];
        if (!voice->active) {
            continue;
        }
        if (voice->body_level < 0.0008f && voice->bright_level < 0.0008f &&
            voice->sparkle_level < 0.0008f && voice->pluck_level < 0.001f) {
            voice->active = 0;
            voice->body_level = 0.0f;
            continue;
        }
        if (voice->delay >= n) {
            voice->delay -= (uint16_t)n;
            voices_active = true;
            continue;
        }

        const uint32_t inc = voice->inc;
        const uint32_t inc_det = voice->inc_det;
        const uint32_t inc2 = voice->inc2;
        const uint32_t inc3 = voice->inc3;
        const float det_mix = voice->detune_mix;
        const float b_dec = voice->body_decay;
        const float br_dec = voice->bright_decay;
        const float sp_dec = voice->sparkle_decay;
        const float pl_dec = voice->pluck_decay;

        uint32_t ph = voice->phase;
        uint32_t ph_det = voice->phase_det;
        uint32_t ph2 = voice->phase2;
        uint32_t ph3 = voice->phase3;
        float b_lvl = voice->body_level;
        float br_lvl = voice->bright_level;
        float sp_lvl = voice->sparkle_level;
        float pl_lvl = voice->pluck_level;
        float pl_lp = voice->pluck_lp;
        uint8_t atk = voice->attack;

        for (size_t i = voice->delay; i < n; i++) {
            const float env_atk = atk < ATTACK_SAMPLES ? (float)atk * (1.0f / ATTACK_SAMPLES) : 1.0f;
            float sig = sine_at(ph);
            if (inc_det) {
                sig += det_mix * sine_at(ph_det);
                ph_det += inc_det;
            }
            float sample = sig * b_lvl;
            if (inc2 && br_lvl > 0.0004f) {
                sample += sine_at(ph2) * br_lvl;
                ph2 += inc2;
                br_lvl *= br_dec;
            }
            if (inc3 && sp_lvl > 0.0004f) {
                sample += sine_at(ph3) * sp_lvl;
                ph3 += inc3;
                sp_lvl *= sp_dec;
            }
            if (pl_lvl > 0.0008f) {
                const float raw = next_noise();
                /* Mild high-pass accent for metallic tine-pluck crisping without low thump. */
                pl_lp += 0.35f * (raw - pl_lp);
                sample += (raw - pl_lp) * pl_lvl;
                pl_lvl *= pl_dec;
            }
            s_mix_buf[i] += sample * env_atk;
            ph += inc;
            b_lvl *= b_dec;
            if (atk < ATTACK_SAMPLES) {
                atk++;
            }
        }

        voice->phase = ph;
        voice->phase_det = ph_det;
        voice->phase2 = ph2;
        voice->phase3 = ph3;
        voice->body_level = b_lvl;
        voice->bright_level = br_lvl;
        voice->sparkle_level = sp_lvl;
        voice->pluck_level = pl_lvl;
        voice->pluck_lp = pl_lp;
        voice->attack = atk;
        voice->delay = 0;
        voices_active = true;
    }

    if (!voices_active && !s_reverb_live) {
        memset(samples, 0, count * sizeof(*samples));
        return false;
    }

    unsigned clipped = 0;
    unsigned peak = 0;
    float block_peak_f = 0.0f;

    /* Run wooden box micro-reverb and gentle soft limiter. */
    for (size_t i = 0; i < n; i++) {
        const float dry = s_mix_buf[i];

        const float y1 = s_comb1[s_comb1_idx];
        s_comb1_lp = 0.45f * y1 + 0.55f * s_comb1_lp;
        s_comb1[s_comb1_idx] = dry + s_comb1_lp * 0.40f;
        if (++s_comb1_idx >= COMB1_LEN) {
            s_comb1_idx = 0;
        }

        const float y2 = s_comb2[s_comb2_idx];
        s_comb2_lp = 0.45f * y2 + 0.55f * s_comb2_lp;
        s_comb2[s_comb2_idx] = dry + s_comb2_lp * 0.38f;
        if (++s_comb2_idx >= COMB2_LEN) {
            s_comb2_idx = 0;
        }

        const float y3 = s_comb3[s_comb3_idx];
        s_comb3_lp = 0.42f * y3 + 0.58f * s_comb3_lp;
        s_comb3[s_comb3_idx] = dry + s_comb3_lp * 0.36f;
        if (++s_comb3_idx >= COMB3_LEN) {
            s_comb3_idx = 0;
        }

        const float comb_sum = (y1 + y2 + y3) * 0.3333f;
        const float ap_buf = s_ap[s_ap_idx];
        const float ap_out = -0.45f * comb_sum + ap_buf;
        s_ap[s_ap_idx] = comb_sum + 0.45f * ap_out;
        if (++s_ap_idx >= AP_LEN) {
            s_ap_idx = 0;
        }

        const float combined = dry + 0.24f * ap_out;
        const float norm = combined * (MASTER_SCALE / 32767.0f);
        const float limited = soft_limit(norm);
        const float mag_f = fabsf(limited);
        if (mag_f > block_peak_f) {
            block_peak_f = mag_f;
        }

        const int mixed = (int)lrintf(limited * 32767.0f);
        const int saturated = mixed > INT16_MAX ? INT16_MAX : mixed < INT16_MIN ? INT16_MIN : mixed;
        const unsigned magnitude = (unsigned)(mixed < 0 ? -mixed : mixed);
        if (magnitude > peak) {
            peak = magnitude;
        }
        clipped += (mixed != saturated);
        samples[i] = (int16_t)saturated;
    }

    if (n < count) {
        memset(&samples[n], 0, (count - n) * sizeof(*samples));
    }

    if (voices_active) {
        s_reverb_live = true;
    } else if (block_peak_f < 0.00025f) {
        reset_reverb();
    }

    if (clipped) {
        atomic_fetch_add_explicit(&s_clipped_mix_operations, clipped, memory_order_relaxed);
    }
    if (peak > atomic_load_explicit(&s_mixed_peak, memory_order_relaxed)) {
        atomic_store_explicit(&s_mixed_peak, peak, memory_order_relaxed);
    }
    const unsigned elapsed_us = (unsigned)(esp_timer_get_time() - started_us);
    if (elapsed_us > atomic_load_explicit(&s_worst_render_us, memory_order_relaxed)) {
        atomic_store_explicit(&s_worst_render_us, elapsed_us, memory_order_relaxed);
    }
    if (elapsed_us > count * 1000000u / RATE) {
        atomic_fetch_add_explicit(&s_slow_blocks, 1, memory_order_relaxed);
    }
    return voices_active || s_reverb_live;
}

esp_err_t orbit_sound_start(void)
{
    const float tau = 6.28318530718f;
    for (int i = 0; i < TABLE_SIZE; i++) {
        s_sine[i] = sinf(tau * (float)i / (float)TABLE_SIZE);
    }
    s_sine[TABLE_SIZE] = s_sine[0];
    for (int i = 0; i < 128; i++) {
        s_freq[i] = 440.0f * exp2f(((float)i - 69.0f) / 12.0f);
    }
    reset_reverb();
    s_queue = xQueueCreateStatic(NOTE_QUEUE_LENGTH, sizeof(note_t), s_queue_storage, &s_queue_control);
    sugarat_audio_config_t config = sugarat_audio_default_config();
    config.record_max_ms = 1000;
    config.tx_dma_blocks = 6;
    config.realtime_playback = true;
    esp_err_t err = sugarat_audio_init(&config);
    if (err == ESP_OK) {
        const sugarat_audio_stream_config_t stream = {
            .render = render, .playback_only = true,
        };
        err = sugarat_audio_stream_start(&stream);
    }
    if (err != ESP_OK) {
        s_queue = NULL;
    }
    return err;
}

void orbit_sound_note(uint8_t midi, orbit_timbre_t timbre, float gain, uint16_t delay_ms)
{
    if (s_queue) {
        const note_t note = { midi, timbre, gain, (uint16_t)(delay_ms * (RATE / 1000u)),
                              atomic_load(&s_generation) };
        if (xQueueSend(s_queue, &note, 0) != pdTRUE) {
            atomic_fetch_add_explicit(&s_dropped_notes, 1, memory_order_relaxed);
        }
    }
}

void orbit_sound_clear(void)
{
    atomic_fetch_add(&s_generation, 1);
}

void orbit_sound_report(void)
{
    static unsigned previous[6];
    const unsigned current[] = {
        atomic_load_explicit(&s_dropped_notes, memory_order_relaxed),
        atomic_load_explicit(&s_stolen_voices, memory_order_relaxed),
        atomic_load_explicit(&s_clipped_mix_operations, memory_order_relaxed),
        atomic_load_explicit(&s_mixed_peak, memory_order_relaxed),
        atomic_load_explicit(&s_slow_blocks, memory_order_relaxed),
        atomic_load_explicit(&s_worst_render_us, memory_order_relaxed),
    };
    if (memcmp(previous, current, sizeof(current)) != 0) {
        ESP_LOGI("orbit_sound", "note drops=%u, voice steals=%u, saturated mix operations=%u, peak=%u, slow blocks=%u, worst render=%u us",
                 current[0], current[1], current[2], current[3], current[4], current[5]);
        memcpy(previous, current, sizeof(current));
    }
}
