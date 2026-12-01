/* SPDX-License-Identifier: Apache-2.0 */
#include "orbit_motion.h"

#include <math.h>

#include "orbit_songs.h"

uint8_t orbit_step_wrap(int step)
{
    return (uint8_t)((step % ORBIT_STEPS + ORBIT_STEPS) % ORBIT_STEPS);
}

static void turn(orbit_motion_t *motion, float radians, float seconds, orbit_step_cb_t on_step)
{
    const float previous = motion->step;
    const float distance = radians * (ORBIT_STEPS / ORBIT_TAU);
    const float next = previous + distance;
    if (next == previous) {
        return;
    }
    const int direction = next > previous ? 1 : -1;
    const int first = direction > 0 ? (int)floorf(previous) + 1 : (int)ceilf(previous) - 1;
    const float ms_per_step = 1000.0f * seconds / fabsf(distance);
    /* Start the first crossing immediately and preserve spacing within this sample. */
    for (int step = first; direction * (next - step) >= 0; step += direction) {
        const uint16_t delay_ms = (uint16_t)roundf(direction * (step - first) * ms_per_step);
        on_step(orbit_step_wrap(step), delay_ms);
    }
    motion->step = next - ORBIT_STEPS * floorf(next / ORBIT_STEPS);
}

void orbit_motion_crank(orbit_motion_t *motion, float radians, float seconds, orbit_step_cb_t on_step)
{
    motion->direction = radians < 0 ? -1 : 1;
    motion->velocity = fmaxf(-5.0f, fminf(5.0f, radians / fmaxf(seconds, 0.012f)));
    const float wind = radians / (ORBIT_TAU * (radians > 0 ? 2.2f : 4.5f));
    motion->spring = fmaxf(0.0f, fminf(1.0f, motion->spring + wind));
    turn(motion, radians, fminf(0.08f, fmaxf(seconds, 0.0f)), on_step);
}

void orbit_motion_coast(orbit_motion_t *motion, float base_speed, float seconds, orbit_step_cb_t on_step)
{
    if (motion->spring > 0.0f) {
        const float tension = 0.32f + 0.68f * fminf(1.0f, motion->spring / 0.18f);
        const float target = (float)motion->direction * base_speed * tension;
        motion->velocity += (target - motion->velocity) * fminf(1.0f, seconds * 6.0f);
        motion->spring = fmaxf(0.0f, motion->spring - seconds / 28.0f);
    } else {
        motion->velocity *= expf(-2.8134f * seconds);
        if (fabsf(motion->velocity) < 0.005f) {
            motion->velocity = 0.0f;
        }
    }
    turn(motion, motion->velocity * seconds, seconds, on_step);
}
