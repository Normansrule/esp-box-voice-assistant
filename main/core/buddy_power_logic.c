/*
 * buddy_power_logic.c — When to dim the screen. See buddy_power_logic.h.
 *
 * SPDX-License-Identifier: Unlicense OR CC0-1.0
 */

#include "buddy_power_logic.h"

static uint8_t clamp_pct(unsigned pct)
{
    if (pct < BUDDY_DIM_FLOOR_PCT) {
        return BUDDY_DIM_FLOOR_PCT;
    }
    if (pct > 100) {
        return 100;
    }
    return (uint8_t)pct;
}

buddy_dim_profile_t buddy_dim_effective_profile(buddy_dim_profile_t chosen, bool battery_low)
{
    if ((unsigned)chosen >= BUDDY_DIM_PROFILE_COUNT) {
        chosen = BUDDY_DIM_NORMAL;
    }
    if (battery_low && chosen == BUDDY_DIM_NORMAL) {
        return BUDDY_DIM_SAVER;
    }
    return chosen;
}

uint8_t buddy_dim_target_pct(buddy_dim_profile_t chosen, uint8_t user_pct,
                             uint32_t idle_ms, bool battery_low)
{
    const uint8_t full = clamp_pct(user_pct);
    const buddy_dim_profile_t profile = buddy_dim_effective_profile(chosen, battery_low);

    uint32_t step1_ms, step2_ms;
    switch (profile) {
    case BUDDY_DIM_SAVER:
        step1_ms = BUDDY_DIM_SAVER_STEP1_MS;
        step2_ms = BUDDY_DIM_SAVER_STEP2_MS;
        break;
    case BUDDY_DIM_NORMAL:
        step1_ms = BUDDY_DIM_NORMAL_STEP1_MS;
        step2_ms = BUDDY_DIM_NORMAL_STEP2_MS;
        break;
    case BUDDY_DIM_OFF:
    default:
        return full;
    }

    if (idle_ms >= step2_ms) {
        return BUDDY_DIM_FLOOR_PCT;
    }
    if (idle_ms >= step1_ms) {
        /* A third, rounded to the nearest whole percent, never brighter than full. */
        const uint8_t third = clamp_pct(((unsigned)full + 1u) / 3u);
        return (third < full) ? third : full;
    }
    return full;
}

uint8_t buddy_dim_step_pct(uint8_t current_pct, uint8_t target_pct)
{
    const uint8_t current = clamp_pct(current_pct);
    const uint8_t target = clamp_pct(target_pct);

    if (target >= current) {
        return target;                         /* waking up is instant */
    }
    if (current - target <= BUDDY_DIM_FADE_STEP_PCT) {
        return target;
    }
    return (uint8_t)(current - BUDDY_DIM_FADE_STEP_PCT);
}
