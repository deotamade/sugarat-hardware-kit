/* SPDX-License-Identifier: Apache-2.0 */
#pragma once

#include <stdint.h>

#include "esp_err.h"
#include "orbit_songs.h"

esp_err_t orbit_sound_start(void);
void orbit_sound_note(uint8_t midi, orbit_timbre_t timbre, float gain, uint16_t delay_ms);
void orbit_sound_clear(void);
void orbit_sound_report(void);
