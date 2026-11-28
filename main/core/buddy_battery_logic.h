/*
 * buddy_battery_logic.h — Turning raw battery voltages into a steady reading.
 *
 * SPDX-License-Identifier: Unlicense OR CC0-1.0
 *
 * Pure logic, no hardware: host-tested in tests/test_desk_buddy.c.
 *
 * hw_battery.c measures the dock's 18650 cell through a resistor divider. One
 * measurement is honest but jumpy: the cell's voltage dips while the speaker
 * draws current and recovers when it stops, so a raw reading taken mid-sentence
 * can read tens of millivolts low. Shown directly, the "~%" wobbles and the
 * low-battery warning can fire on a dip and clear a moment later.
 *
 * This module keeps a time-based moving average of the voltage and a latched
 * "low" flag with a recovery band. It never makes up a number: with no cell
 * detected it reports nothing, and it restarts from the raw value whenever a
 * cell appears or the voltage jumps by more than a dip could explain (a cell
 * swapped for a charged one).
 */

#pragma once

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/** Time constant of the moving average. A speaker dip lasts seconds; this is
 *  long enough to ride over one and short enough to follow a real discharge. */
#define BUDDY_BATTERY_SMOOTH_TAU_MS     30000u

/** A step this big between the average and a fresh reading is not a dip: the
 *  cell was changed (or charged off-board). Start again from the new value. */
#define BUDDY_BATTERY_RESTART_STEP_MV   400u

/** Once "low" has latched, the average must climb this far above
 *  BUDDY_BATTERY_LOW_MV before the flag clears (and the warning re-arms). */
#define BUDDY_BATTERY_LOW_RECOVER_MV    150u

/** The shown percentage moves only when the estimate has moved this far,
 *  so a reading hovering on a boundary does not flicker 41-42-41. */
#define BUDDY_BATTERY_PERCENT_STEP      2u

typedef struct {
    bool     primed;        /*!< false until the first reading with a cell   */
    uint32_t avg_mv_x16;    /*!< moving average, 1/16 mV fixed point         */
    bool     low;           /*!< latched low flag                            */
    uint8_t  shown_percent; /*!< last percentage handed out                  */
} buddy_battery_filter_t;

typedef struct {
    bool     cell_detected; /*!< raw reading high enough to be a cell        */
    uint16_t smoothed_mv;   /*!< moving average; 0 without a cell            */
    uint8_t  percent_est;   /*!< ESTIMATE from smoothed_mv; 0 without a cell */
    bool     low;           /*!< latched low flag; false without a cell      */
    bool     restarted;     /*!< this reading (re)started the average        */
} buddy_battery_state_t;

/**
 * @brief Resting-voltage estimate of the remaining charge, 0..100.
 *
 * A typical Li-ion 18650 curve; real cells differ by a few percent, which is
 * why the number on screen carries a "~".
 */
uint8_t buddy_battery_percent_from_mv(uint16_t battery_mv);

/** @brief Forget everything (no cell seen yet). */
void buddy_battery_filter_reset(buddy_battery_filter_t *filter);

/**
 * @brief Feed one raw reading.
 *
 * @param filter      State kept between calls (one per battery).
 * @param raw_mv      Battery voltage from this measurement.
 * @param elapsed_ms  Time since the previous call. 0 is fine (no averaging
 *                    weight); very large values simply trust the new reading.
 * @param present_mv  Below this no cell is counted as present.
 * @param low_mv      Below this (averaged) the battery is low.
 * @param out         Receives the steady reading.
 */
void buddy_battery_filter_update(buddy_battery_filter_t *filter, uint16_t raw_mv,
                                 uint32_t elapsed_ms, uint16_t present_mv,
                                 uint16_t low_mv, buddy_battery_state_t *out);

#ifdef __cplusplus
}
#endif
