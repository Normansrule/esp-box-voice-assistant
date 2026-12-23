/*
 * ui_readings_logic.c — Text for the Live readings page. See the header.
 *
 * SPDX-License-Identifier: Unlicense OR CC0-1.0
 */

#include "ui_readings_logic.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

static const char *const s_labels[UI_READING_COUNT] = {
    [UI_READING_UPTIME]       = "Up for",
    [UI_READING_RESET]        = "Last reset",
    [UI_READING_INTERNAL_RAM] = "Internal RAM",
    [UI_READING_PSRAM]        = "PSRAM",
    [UI_READING_WIFI]         = "Wi-Fi",
    [UI_READING_VOICE]        = "Heard",
    [UI_READING_AUDIO]        = "Audio faults",
    [UI_READING_MIC]          = "Mic level",
    [UI_READING_MOTION_CHIP]  = "Motion chip",
    [UI_READING_ACCEL]        = "Accel (g)",
    [UI_READING_GYRO]         = "Gyro (deg/s)",
    [UI_READING_BATTERY]      = "Battery",
    [UI_READING_BACKLIGHT]    = "Backlight",
};

const char *ui_readings_label(ui_reading_row_t row)
{
    if ((unsigned)row >= UI_READING_COUNT) {
        return "";
    }
    return s_labels[row];
}

void ui_readings_format_bytes(uint32_t bytes, char *out, size_t len)
{
    if (out == NULL || len == 0) {
        return;
    }
    if (bytes < 1024u) {
        snprintf(out, len, "%u B", (unsigned)bytes);
    } else if (bytes < 1024u * 1024u) {
        /* Tenths, rounded, without floating point. */
        const unsigned tenths = (unsigned)(((uint64_t)bytes * 10u + 512u) / 1024u);
        if (tenths >= 10240u) {
            snprintf(out, len, "1.0 MB");
        } else {
            snprintf(out, len, "%u.%u KB", tenths / 10u, tenths % 10u);
        }
    } else {
        const unsigned tenths = (unsigned)(((uint64_t)bytes * 10u + 524288u) / 1048576u);
        snprintf(out, len, "%u.%u MB", tenths / 10u, tenths % 10u);
    }
}

void ui_readings_format_duration(uint64_t s, char *out, size_t len)
{
    if (out == NULL || len == 0) {
        return;
    }
    if (s < 60u) {
        snprintf(out, len, "%u s", (unsigned)s);
    } else if (s < 3600u) {
        snprintf(out, len, "%u min %02u s", (unsigned)(s / 60u), (unsigned)(s % 60u));
    } else if (s < 86400u) {
        snprintf(out, len, "%u h %02u min", (unsigned)(s / 3600u), (unsigned)((s % 3600u) / 60u));
    } else {
        snprintf(out, len, "%llu d %02u h", (unsigned long long)(s / 86400u),
                 (unsigned)((s % 86400u) / 3600u));
    }
}

static bool unknown(char *out, size_t len, const char *why)
{
    if (why != NULL && why[0] != '\0') {
        snprintf(out, len, UI_READINGS_UNKNOWN " (%s)", why);
    } else {
        snprintf(out, len, UI_READINGS_UNKNOWN);
    }
    return false;
}

static bool finite3(const float v[3])
{
    return isfinite(v[0]) && isfinite(v[1]) && isfinite(v[2]);
}

static bool imu_absent(const char *name)
{
    return name == NULL || name[0] == '\0' || strcmp(name, "absent") == 0;
}

bool ui_readings_format(const ui_readings_input_t *in, ui_reading_row_t row,
                        char *out, size_t len)
{
    if (out == NULL || len == 0) {
        return false;
    }
    out[0] = '\0';
    if (in == NULL || (unsigned)row >= UI_READING_COUNT) {
        return unknown(out, len, NULL);
    }

    char a[16], b[16];

    switch (row) {
    case UI_READING_UPTIME:
        ui_readings_format_duration(in->uptime_s, out, len);
        return true;

    case UI_READING_RESET:
        if (in->reset_reason == NULL || in->reset_reason[0] == '\0' ||
            strcmp(in->reset_reason, "unknown") == 0) {
            return unknown(out, len, NULL);
        }
        snprintf(out, len, "%s", in->reset_reason);
        return true;

    case UI_READING_INTERNAL_RAM:
        if (!in->heap_known) {
            return unknown(out, len, NULL);
        }
        ui_readings_format_bytes(in->internal_free, a, sizeof(a));
        ui_readings_format_bytes(in->internal_min_free, b, sizeof(b));
        snprintf(out, len, "%s free, low %s", a, b);
        return true;

    case UI_READING_PSRAM:
        if (!in->heap_known) {
            return unknown(out, len, NULL);
        }
        if (in->psram_total == 0) {
            return unknown(out, len, "none found");
        }
        ui_readings_format_bytes(in->psram_free, a, sizeof(a));
        ui_readings_format_bytes(in->psram_total, b, sizeof(b));
        snprintf(out, len, "%s free of %s", a, b);
        return true;

    case UI_READING_WIFI:
        if (in->wifi_state == NULL || in->wifi_state[0] == '\0') {
            return unknown(out, len, NULL);
        }
        if (in->ip != NULL && in->ip[0] != '\0') {
            snprintf(out, len, "%s, %s", in->wifi_state, in->ip);
        } else {
            snprintf(out, len, "%s", in->wifi_state);
        }
        return true;

    case UI_READING_VOICE:
        if (!in->voice_running) {
            return unknown(out, len, "speech not running");
        }
        snprintf(out, len, "%lu wake, %lu cmd, %lu miss",
                 (unsigned long)in->wake_words, (unsigned long)in->commands,
                 (unsigned long)in->timeouts);
        return true;

    case UI_READING_AUDIO:
        if (!in->voice_running) {
            return unknown(out, len, "speech not running");
        }
        snprintf(out, len, "%lu no-frame, %lu lost events",
                 (unsigned long)in->fetch_failures, (unsigned long)in->dropped_events);
        return true;

    case UI_READING_MIC:
        if (in->mic_muted) {
            snprintf(out, len, "muted (switch)");
            return true;
        }
        if (!in->voice_running) {
            return unknown(out, len, "speech not running");
        }
        snprintf(out, len, "%u%% of full scale",
                 (unsigned)(((uint32_t)(in->mic_peak > 32767 ? 32767 : in->mic_peak) * 100u + 16383u) / 32767u));
        return true;

    case UI_READING_MOTION_CHIP:
        if (imu_absent(in->imu_name)) {
            return unknown(out, len, "no chip answered");
        }
        snprintf(out, len, "%s", in->imu_name);
        return strcmp(in->imu_name, "unknown") != 0;

    case UI_READING_ACCEL:
    case UI_READING_GYRO: {
        if (imu_absent(in->imu_name)) {
            return unknown(out, len, "no chip");
        }
        const float *v = (row == UI_READING_ACCEL) ? in->accel_g : in->gyro_dps;
        if (!in->imu_valid || !finite3(v)) {
            return unknown(out, len, "no sample yet");
        }
        if (row == UI_READING_ACCEL) {
            snprintf(out, len, "%+.2f %+.2f %+.2f", (double)v[0], (double)v[1], (double)v[2]);
        } else {
            snprintf(out, len, "%+.0f %+.0f %+.0f", (double)v[0], (double)v[1], (double)v[2]);
        }
        return true;
    }

    case UI_READING_BATTERY:
        if (!in->battery_available) {
            return unknown(out, len, "needs sensor dock");
        }
        if (!in->cell_detected) {
            snprintf(out, len, "no cell (reads %u.%02u V)",
                     (unsigned)(in->battery_raw_mv / 1000u),
                     (unsigned)((in->battery_raw_mv % 1000u) / 10u));
            return true;
        }
        snprintf(out, len, "%u.%02u V, ~%u%% est%s",
                 (unsigned)(in->battery_mv / 1000u), (unsigned)((in->battery_mv % 1000u) / 10u),
                 (unsigned)in->battery_pct_est, in->battery_low ? ", LOW" : "");
        return true;

    case UI_READING_BACKLIGHT:
        if (in->backlight_pct == 0) {
            return unknown(out, len, NULL);
        }
        if (in->brightness_pct != 0 && in->backlight_pct < in->brightness_pct) {
            snprintf(out, len, "%u%% (dimmed from %u%%)",
                     (unsigned)in->backlight_pct, (unsigned)in->brightness_pct);
        } else {
            snprintf(out, len, "%u%%", (unsigned)in->backlight_pct);
        }
        return true;

    default:
        return unknown(out, len, NULL);
    }
}
