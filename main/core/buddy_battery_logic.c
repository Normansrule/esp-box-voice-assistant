/*
 * buddy_battery_logic.c — Turning raw battery voltages into a steady reading.
 *
 * SPDX-License-Identifier: Unlicense OR CC0-1.0
 *
 * See buddy_battery_logic.h. Integer maths only.
 */

#include <stddef.h>
#include <string.h>

#include "buddy_battery_logic.h"

/*
 * Resting open-circuit voltage against remaining charge for a typical
 * Li-ion 18650 cell.
 */
static const struct { uint16_t mv; uint8_t percent; } s_curve[] = {
    { 4200, 100 }, { 4100, 90 }, { 4000, 80 }, { 3920, 70 }, { 3850, 60 },
    { 3790, 50 },  { 3750, 40 }, { 3710, 30 }, { 3670, 20 }, { 3610, 10 },
    { 3500, 5 },   { 3300, 0 },
};

uint8_t buddy_battery_percent_from_mv(uint16_t battery_mv)
{
    const size_t n = sizeof(s_curve) / sizeof(s_curve[0]);
    if (battery_mv >= s_curve[0].mv) {
        return 100;
    }
    if (battery_mv <= s_curve[n - 1].mv) {
        return 0;
    }
    for (size_t i = 1; i < n; i++) {
        if (battery_mv >= s_curve[i].mv) {
            const int span_mv = s_curve[i - 1].mv - s_curve[i].mv;
            const int span_pc = s_curve[i - 1].percent - s_curve[i].percent;
            return (uint8_t)(s_curve[i].percent + ((battery_mv - s_curve[i].mv) * span_pc) / span_mv);
        }
    }
    return 0;
}

void buddy_battery_filter_reset(buddy_battery_filter_t *filter)
{
    if (filter != NULL) {
        memset(filter, 0, sizeof(*filter));
    }
}

static void restart(buddy_battery_filter_t *f, uint16_t raw_mv, uint16_t low_mv)
{
    f->primed = true;
    f->avg_mv_x16 = (uint32_t)raw_mv * 16u;
    f->low = raw_mv < low_mv;
    f->shown_percent = buddy_battery_percent_from_mv(raw_mv);
}

void buddy_battery_filter_update(buddy_battery_filter_t *filter, uint16_t raw_mv,
                                 uint32_t elapsed_ms, uint16_t present_mv,
                                 uint16_t low_mv, buddy_battery_state_t *out)
{
    buddy_battery_state_t result = { 0 };

    if (filter == NULL) {
        if (out != NULL) {
            *out = result;
        }
        return;
    }

    if (raw_mv < present_mv) {
        /* Empty holder or dock off: say nothing, and start fresh next time. */
        buddy_battery_filter_reset(filter);
        if (out != NULL) {
            *out = result;
        }
        return;
    }

    result.cell_detected = true;

    const uint32_t avg_mv = (filter->avg_mv_x16 + 8u) / 16u;
    const uint32_t step = (raw_mv > avg_mv) ? (raw_mv - avg_mv) : (avg_mv - raw_mv);

    if (!filter->primed || step > BUDDY_BATTERY_RESTART_STEP_MV) {
        restart(filter, raw_mv, low_mv);
        result.restarted = true;
    } else {
        /*
         * Exponential average with weight dt / (dt + tau): calls can come at
         * any rate from any screen, and the result depends on elapsed time
         * rather than on how often somebody happened to look.
         */
        const uint64_t dt = elapsed_ms;
        const uint64_t denom = dt + BUDDY_BATTERY_SMOOTH_TAU_MS;
        const int64_t target = (int64_t)raw_mv * 16;
        const int64_t current = (int64_t)filter->avg_mv_x16;
        const int64_t delta = target - current;
        int64_t moved = (delta * (int64_t)dt) / (int64_t)denom;
        if (moved == 0 && delta != 0 && dt > 0) {
            moved = (delta > 0) ? 1 : -1;   /* never stall a fixed-point step short */
        }
        filter->avg_mv_x16 = (uint32_t)(current + moved);

        const uint32_t smoothed = (filter->avg_mv_x16 + 8u) / 16u;

        /* Low latches below low_mv and clears only well above it. */
        if (!filter->low && smoothed < low_mv) {
            filter->low = true;
        } else if (filter->low && smoothed > (uint32_t)low_mv + BUDDY_BATTERY_LOW_RECOVER_MV) {
            filter->low = false;
        }

        const uint8_t estimate = buddy_battery_percent_from_mv((uint16_t)smoothed);
        const unsigned diff = (estimate > filter->shown_percent)
                                  ? (unsigned)(estimate - filter->shown_percent)
                                  : (unsigned)(filter->shown_percent - estimate);
        if (diff >= BUDDY_BATTERY_PERCENT_STEP || estimate == 0 || estimate == 100) {
            filter->shown_percent = estimate;
        }
    }

    result.smoothed_mv = (uint16_t)((filter->avg_mv_x16 + 8u) / 16u);
    result.percent_est = filter->shown_percent;
    result.low = filter->low;
    if (out != NULL) {
        *out = result;
    }
}
