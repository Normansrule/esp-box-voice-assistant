/*
 * buddy_alarm.h — One alarm at a time of day. See buddy_alarm_logic.h.
 *
 * SPDX-License-Identifier: Unlicense OR CC0-1.0
 *
 * Set in Settings > Alarm or with the `alarm` console command. Saved in NVS
 * (keys alarm_on, alarm_h, alarm_m, alarm_d), so it survives a restart.
 * Needs a clock set over Wi-Fi; without one it never rings.
 */

#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "esp_err.h"
#include "buddy_alarm_logic.h"

#ifdef __cplusplus
extern "C" {
#endif

/** Called on the esp_timer task for each ring: post a job, do not block. */
typedef void (*buddy_alarm_ring_cb_t)(void);

/** @brief Load the saved alarm and start checking the clock. */
esp_err_t buddy_alarm_start(buddy_alarm_ring_cb_t ring);

buddy_alarm_t buddy_alarm_get(void);

/** @brief Replace and save the alarm. Invalid values are refused. */
esp_err_t buddy_alarm_set(const buddy_alarm_t *alarm);

/** @brief Minutes until it next rings, or -1 (off, or the clock is not set). */
int32_t buddy_alarm_minutes_until_next(void);

bool buddy_alarm_is_ringing(void);

/** @brief Stop ringing (a tap, the wake word). Harmless when quiet. */
void buddy_alarm_stop(void);

/** @brief Ring now, as a test. Stops the same way. */
void buddy_alarm_ring_now(void);

/**
 * @brief Tell the alarm how long the touchscreen has been idle (LVGL's own
 *        count). Any touch after ringing started stops it, wherever it
 *        landed: settings, the glance page or the face.
 */
void buddy_alarm_note_touch_idle(uint32_t inactive_ms);

#ifdef __cplusplus
}
#endif
