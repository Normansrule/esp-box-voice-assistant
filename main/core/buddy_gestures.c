/*
 * buddy_gestures.c — Shake and pick-up detection from accelerometer samples.
 *
 * SPDX-License-Identifier: Unlicense OR CC0-1.0
 *
 * See buddy_gestures.h. Moved out of hw_imu.c so the false-shake fixes
 * (scale check, hysteresis, refractory pause) are covered by host tests.
 */

#include <math.h>
#include <stddef.h>
#include <string.h>

#include "buddy_gestures.h"

void buddy_gestures_reset(buddy_gesture_state_t *state)
{
    if (state != NULL) {
        memset(state, 0, sizeof(*state));
    }
}

static bool feed_shake(buddy_gesture_state_t *s, const buddy_gesture_config_t *c,
                       const float a[3], int64_t now_ms)
{
    const float magnitude = sqrtf(a[0] * a[0] + a[1] * a[1] + a[2] * a[2]);
    const float jolt = fabsf(magnitude - 1.0f);
    const bool now_above = s->above ? (jolt > c->shake_g * 0.5f) : (jolt > c->shake_g);
    bool fired = false;

    if (now_above && !s->above && now_ms > s->refractory_until_ms) {
        /* Forget peaks that fell out of the window, then add this one. */
        uint8_t kept = 0;
        for (uint8_t i = 0; i < s->peak_count; i++) {
            if (now_ms - s->peaks_ms[i] <= (int64_t)c->shake_window_ms) {
                s->peaks_ms[kept++] = s->peaks_ms[i];
            }
        }
        s->peak_count = kept;
        if (s->peak_count < BUDDY_GESTURE_MAX_PEAKS) {
            s->peaks_ms[s->peak_count++] = now_ms;
        }

        uint8_t needed = c->shake_peaks;
        if (needed < 1) {
            needed = 1;
        } else if (needed > BUDDY_GESTURE_MAX_PEAKS) {
            needed = BUDDY_GESTURE_MAX_PEAKS;
        }
        if (s->peak_count >= needed) {
            s->peak_count = 0;
            s->refractory_until_ms = now_ms + (int64_t)c->shake_refractory_ms;
            fired = true;
        }
    }
    s->above = now_above;
    return fired;
}

static buddy_gesture_t feed_lean(buddy_gesture_state_t *s, const buddy_gesture_config_t *c,
                                 float lean_deg)
{
    if (!s->lifted) {
        s->lean_samples = (lean_deg > c->pickup_deg) ? (uint16_t)(s->lean_samples + 1) : 0;
        if (s->lean_samples >= c->pickup_hold_samples) {
            s->lifted = true;
            s->lean_samples = 0;
            return BUDDY_GESTURE_PICKED_UP;
        }
    } else {
        s->lean_samples = (lean_deg < c->pickup_deg / 2.0f) ? (uint16_t)(s->lean_samples + 1) : 0;
        if (s->lean_samples >= c->setdown_hold_samples) {
            s->lifted = false;
            s->lean_samples = 0;
            return BUDDY_GESTURE_SET_DOWN;
        }
    }
    return BUDDY_GESTURE_NONE;
}

uint32_t buddy_gestures_feed(buddy_gesture_state_t *state,
                             const buddy_gesture_config_t *config,
                             const float accel_g[3], float lean_deg, int64_t now_ms)
{
    if (state == NULL || config == NULL || accel_g == NULL) {
        return 0;
    }
    if (isnan(accel_g[0]) || isnan(accel_g[1]) || isnan(accel_g[2]) || isnan(lean_deg)) {
        return 0;   /* a bad read is not a gesture */
    }

    uint32_t fired = 0;
    if (feed_shake(state, config, accel_g, now_ms)) {
        fired |= BUDDY_GESTURE_BIT(BUDDY_GESTURE_SHAKE);
    }
    const buddy_gesture_t lean = feed_lean(state, config, lean_deg);
    if (lean != BUDDY_GESTURE_NONE) {
        fired |= BUDDY_GESTURE_BIT(lean);
    }
    return fired;
}

bool buddy_gestures_rest_scale_ok(float rest_g)
{
    return rest_g >= 0.85f && rest_g <= 1.15f;
}

const char *buddy_gesture_name(buddy_gesture_t gesture)
{
    switch (gesture) {
    case BUDDY_GESTURE_SHAKE:     return "shake";
    case BUDDY_GESTURE_PICKED_UP: return "picked_up";
    case BUDDY_GESTURE_SET_DOWN:  return "set_down";
    default:                      return "none";
    }
}
