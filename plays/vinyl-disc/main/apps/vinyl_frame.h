/* SPDX-License-Identifier: Apache-2.0 */
#pragma once

#include <stdbool.h>
#include <stdint.h>
#include "lvgl.h"

bool vinyl_frame_create(void);
bool vinyl_frame_select(unsigned album, uint32_t color);
void vinyl_frame_draw(float disc_angle, float ring_angle);
void vinyl_frame_blit(lv_draw_ctx_t *context);
bool vinyl_frame_present(void);
