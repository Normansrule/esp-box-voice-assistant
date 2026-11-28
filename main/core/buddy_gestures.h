/*
 * buddy_gestures.h — Shake and pick-up detection from accelerometer samples.
 *
 * SPDX-License-Identifier: Unlicense OR CC0-1.0
 *
 * Pure logic, no hardware: hw_imu.c feeds it one sample at a time, and
 * tests/test_desk_buddy.c feeds it made-up motion to check it.
 *
 *   shake      `shake_peaks` jolts above `shake_g` inside `shake_window_ms`,
 *              then a refractory pause so one shake is one event. A jolt only
 *              counts once the reading has dropped back below half the
 *              threshold (hysteresis), so noise sitting on the threshold is
 *              one bump, not a burst of them.
 *   picked up  a lean beyond `pickup_deg` held for `pickup_hold_samples`;
 *              "set down" when it stays within half that for
 *              `setdown_hold_samples`.
 *
 * These are heuristics for a desk toy's reactions, not fall detection.
 */

#pragma once

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    BUDDY_GESTURE_NONE = 0,
    BUDDY_GESTURE_SHAKE,
    BUDDY_GESTURE_PICKED_UP,
    BUDDY_GESTURE_SET_DOWN,
} buddy_gesture_t;

#define BUDDY_GESTURE_MAX_PEAKS 8
#define BUDDY_GESTURE_BIT(g)    (1u << (unsigned)(g))

typedef struct {
    float    shake_g;               /*!< jolt threshold, | |a| - 1 g |        */
    uint8_t  shake_peaks;           /*!< jolts needed (1..BUDDY_GESTURE_MAX_PEAKS) */
    uint32_t shake_window_ms;       /*!< ...inside this window                */
    uint32_t shake_refractory_ms;   /*!< quiet time after a shake             */
    float    pickup_deg;            /*!< lean that counts as "lifted"         */
    uint16_t pickup_hold_samples;   /*!< consecutive samples beyond it        */
    uint16_t setdown_hold_samples;  /*!< consecutive samples within half      */
} buddy_gesture_config_t;

typedef struct {
    int64_t  peaks_ms[BUDDY_GESTURE_MAX_PEAKS];
    uint8_t  peak_count;
    bool     above;
    int64_t  refractory_until_ms;
    bool     lifted;
    uint16_t lean_samples;
} buddy_gesture_state_t;

/** @brief Forget all history (after re-zeroing, for instance). */
void buddy_gestures_reset(buddy_gesture_state_t *state);

/**
 * @brief Feed one sample; returns the gestures it completes.
 *
 * @return A bit mask, BUDDY_GESTURE_BIT(g) for each gesture g completed by
 *         this sample (usually none, rarely a shake and a lean change at once).
 *
 * @param accel_g  Acceleration in g (x, y, z).
 * @param lean_deg Lean away from the resting pose, degrees (>= 0).
 * @param now_ms   Monotonic time of the sample.
 */
uint32_t buddy_gestures_feed(buddy_gesture_state_t *state,
                             const buddy_gesture_config_t *config,
                             const float accel_g[3], float lean_deg, int64_t now_ms);

/**
 * @brief Whether an averaged at-rest magnitude looks like 1 g.
 *
 * At rest the only acceleration is gravity. A reading far from 1 g means the
 * scale is wrong (the icm42670 1.0.0 driver bug read 1.96 g) and every
 * threshold here will misfire.
 */
bool buddy_gestures_rest_scale_ok(float rest_g);

/** @brief Short lowercase name for logs ("shake", "picked_up", ...). */
const char *buddy_gesture_name(buddy_gesture_t gesture);

#ifdef __cplusplus
}
#endif
