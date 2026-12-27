/* SPDX-License-Identifier: Apache-2.0 */
#pragma once
#include <stdint.h>

/* Used only by the playback task. The sample index is relative to the PCM master. */
int16_t vinyl_audio_sample(uint32_t sample);
