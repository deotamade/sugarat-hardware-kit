/* SPDX-License-Identifier: Apache-2.0 */
#pragma once

#include <stdint.h>

#define ORBIT_TAU 6.28318530718f

typedef struct {
    float step;
    float velocity; /* radians per second, clockwise positive */
    float spring;
    int direction;
} orbit_motion_t;

typedef void (*orbit_step_cb_t)(uint8_t step, uint16_t delay_ms);

void orbit_motion_crank(orbit_motion_t *motion, float radians, float seconds, orbit_step_cb_t on_step);
void orbit_motion_coast(orbit_motion_t *motion, float base_speed, float seconds, orbit_step_cb_t on_step);
uint8_t orbit_step_wrap(int step);
