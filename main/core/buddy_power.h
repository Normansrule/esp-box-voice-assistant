/*
 * buddy_power.h — Auto-dim: lower the backlight when nobody is using the box.
 *
 * SPDX-License-Identifier: Unlicense OR CC0-1.0
 *
 * The decisions live in buddy_power_logic.c (host-tested). This file wires
 * them to the hardware: LVGL's own "time since last touch", plus activity
 * reported from other tasks (wake word, gestures, radar arrivals), the
 * speaker, and the latched low-battery flag.
 */

#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "esp_err.h"
#include "buddy_power_logic.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Start the one-second check. Call once, after the face exists.
 *        Reads the saved profile (Settings > Face > Auto-dim).
 */
esp_err_t buddy_power_start(void);

/** @brief Something happened: restore full brightness. Any task, any time. */
void buddy_power_note_activity(void);

/** @brief Tell auto-dim about the latched low-battery flag. Any task. */
void buddy_power_set_battery_low(bool low);

/** @brief Change and save the profile. Restores full brightness. */
void buddy_power_set_profile(buddy_dim_profile_t profile);

buddy_dim_profile_t buddy_power_get_profile(void);

/** @brief The backlight auto-dim last set, 10-100. */
uint8_t buddy_power_current_pct(void);

#ifdef __cplusplus
}
#endif
