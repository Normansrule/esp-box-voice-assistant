/*
 * ui_readings_logic.h — Text for the Live readings page. Pure, host-tested.
 *
 * SPDX-License-Identifier: Unlicense OR CC0-1.0
 *
 * The page (Settings > Live readings) shows what the firmware can actually
 * measure right now, refreshed once a second. Anything it cannot measure
 * says UNKNOWN and, where it helps, why — never a made-up zero. All the
 * wording lives here so tests can check it without a screen.
 */

#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define UI_READINGS_UNKNOWN   "UNKNOWN"

typedef enum {
    UI_READING_UPTIME = 0,
    UI_READING_RESET,
    UI_READING_INTERNAL_RAM,
    UI_READING_PSRAM,
    UI_READING_WIFI,
    UI_READING_VOICE,
    UI_READING_AUDIO,
    UI_READING_MIC,
    UI_READING_MOTION_CHIP,
    UI_READING_ACCEL,
    UI_READING_GYRO,
    UI_READING_BATTERY,
    UI_READING_BACKLIGHT,
    UI_READING_COUNT,
} ui_reading_row_t;

/** Everything the page shows, gathered by the caller. Pointers may be NULL. */
typedef struct {
    uint64_t    uptime_s;
    const char *reset_reason;       /*!< NULL = unknown                         */

    bool        heap_known;
    uint32_t    internal_free;      /*!< bytes                                   */
    uint32_t    internal_min_free;  /*!< bytes, lowest since boot                */
    uint32_t    internal_largest;   /*!< bytes, largest free block               */
    uint32_t    psram_total;        /*!< 0 = no PSRAM found                      */
    uint32_t    psram_free;

    const char *wifi_state;         /*!< NULL = unknown                         */
    const char *ip;                 /*!< NULL or "" = no address                 */

    bool        voice_running;      /*!< models loaded, audio tasks up           */
    uint32_t    wake_words, commands, timeouts;
    uint32_t    fetch_failures, dropped_events;

    bool        mic_muted;          /*!< hardware mute switch                    */
    uint16_t    mic_peak;           /*!< 0-32767, live                           */

    const char *imu_name;           /*!< NULL or "absent" = no chip answered     */
    bool        imu_valid;          /*!< a sample has been read                  */
    float       accel_g[3];
    float       gyro_dps[3];

    bool        battery_available;  /*!< dock + ADC present                      */
    bool        cell_detected;
    uint16_t    battery_mv;         /*!< smoothed                                */
    uint16_t    battery_raw_mv;     /*!< this measurement                        */
    uint8_t     battery_pct_est;
    bool        battery_low;

    uint8_t     backlight_pct;      /*!< 0 = unknown                             */
    uint8_t     brightness_pct;     /*!< chosen in Settings                      */
} ui_readings_input_t;

/** @brief The row's label, e.g. "Internal RAM". "" for an unknown row. */
const char *ui_readings_label(ui_reading_row_t row);

/**
 * @brief The row's value as text. Always NUL-terminates when len > 0.
 * @return true when the value is a real reading, false when it is UNKNOWN
 *         (the page greys those out).
 */
bool ui_readings_format(const ui_readings_input_t *in, ui_reading_row_t row,
                        char *out, size_t len);

/** @brief "52.9 KB", "1.2 MB", "812 B". */
void ui_readings_format_bytes(uint32_t bytes, char *out, size_t len);

/** @brief "42 s", "12 min 03 s", "3 h 07 min", "2 d 04 h". */
void ui_readings_format_duration(uint64_t seconds, char *out, size_t len);

#ifdef __cplusplus
}
#endif
