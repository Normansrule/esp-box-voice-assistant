/*
 * buddy_power_logic.h — When to dim the screen. Pure logic, no hardware.
 *
 * SPDX-License-Identifier: Unlicense OR CC0-1.0
 *
 * The backlight is the one big power draw the buddy can cut without going
 * deaf: the wake word and the microphone keep running, so it still hears
 * "Hi E.S.P." on a dimmed screen. The screen is never switched fully off,
 * because a black box on a desk looks broken; the lowest step still shows
 * the face and the glance clock.
 *
 *   Off       never dims.
 *   Normal    after 2 min idle, down to a third of the chosen brightness;
 *             after 10 min, down to the floor (10 %).
 *   Saver     the same two steps after 30 s and 3 min.
 *
 * A latched low battery moves Normal to Saver. Off stays off: somebody chose
 * it on purpose. Anything that counts as activity (a touch, the wake word,
 * a gesture, somebody walking up, the buddy talking) restores the chosen
 * brightness at once; dimming fades down in steps so it does not look like
 * a glitch.
 *
 * tests/test_desk_buddy.c drives this with made-up idle times.
 */

#pragma once

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    BUDDY_DIM_OFF = 0,
    BUDDY_DIM_NORMAL,
    BUDDY_DIM_SAVER,
    BUDDY_DIM_PROFILE_COUNT,
} buddy_dim_profile_t;

/** Lowest backlight the buddy will ever choose (hw_display clamps here too). */
#define BUDDY_DIM_FLOOR_PCT          10

#define BUDDY_DIM_NORMAL_STEP1_MS    (2u * 60u * 1000u)
#define BUDDY_DIM_NORMAL_STEP2_MS    (10u * 60u * 1000u)
#define BUDDY_DIM_SAVER_STEP1_MS     (30u * 1000u)
#define BUDDY_DIM_SAVER_STEP2_MS     (3u * 60u * 1000u)

/** Fastest a fade may go down, per tick (one tick is about a second). */
#define BUDDY_DIM_FADE_STEP_PCT      10

/**
 * @brief The profile actually in force once the battery has had its say.
 */
buddy_dim_profile_t buddy_dim_effective_profile(buddy_dim_profile_t chosen, bool battery_low);

/**
 * @brief The brightness the screen should be heading for.
 *
 * @param chosen       The profile picked in Settings (out-of-range = Normal).
 * @param user_pct     Brightness picked in Settings, 10-100.
 * @param idle_ms      Time since the last activity.
 * @param battery_low  The latched low-battery flag (cell present).
 * @return 10-100.
 */
uint8_t buddy_dim_target_pct(buddy_dim_profile_t chosen, uint8_t user_pct,
                             uint32_t idle_ms, bool battery_low);

/**
 * @brief One tick of movement from the current brightness towards target:
 *        up at once, down by at most BUDDY_DIM_FADE_STEP_PCT.
 */
uint8_t buddy_dim_step_pct(uint8_t current_pct, uint8_t target_pct);

#ifdef __cplusplus
}
#endif
