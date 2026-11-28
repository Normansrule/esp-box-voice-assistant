/*
 * hw_battery.c — Measuring the dock's 18650 cell through IO10.
 *
 * SPDX-License-Identifier: Unlicense OR CC0-1.0
 *
 * STATUS: voltage sense VERIFIED ON DEVICE 2026-11-01 (BATT pin 1022 mV ->
 * 4.10 V with a cell fitted). Smoothing and the latched low flag
 * (buddy_battery_logic.c) are VERIFIED IN TEST only. See hw_battery.h.
 */

#include <string.h>

#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"

#include "esp_adc/adc_cali.h"
#include "esp_adc/adc_cali_scheme.h"
#include "esp_adc/adc_oneshot.h"
#include "esp_log.h"
#include "esp_timer.h"

#include "buddy_battery_logic.h"
#include "buddy_config.h"
#include "hw_battery.h"
#include "hw_sensors.h"

static const char *TAG = "hw_battery";

/* IO10 is ADC1 channel 9 on the ESP32-S3. */
#define BATTERY_ADC_UNIT        ADC_UNIT_1
#define BATTERY_ADC_CHANNEL     ADC_CHANNEL_9

/*
 * The pin sees at most 4.2 V / 4.01 = 1.05 V, so the 2.5 dB range
 * (about 0 to 1.25 V on the S3) keeps the most resolution.
 */
#define BATTERY_ADC_ATTEN       ADC_ATTEN_DB_2_5

/* R15 = 301k over R16 = 100k: battery = pin x 401 / 100. */
#define DIVIDER_NUMERATOR       401
#define DIVIDER_DENOMINATOR     100

#define SAMPLES_PER_READING     64

static adc_oneshot_unit_handle_t s_adc;
static adc_cali_handle_t         s_cali;
static SemaphoreHandle_t         s_lock;

/*
 * One filter for the one battery. Readers on any task share it under s_lock,
 * and the average advances by the time since the previous reading, so how
 * often a screen asks does not change the answer.
 */
static buddy_battery_filter_t s_filter;
static int64_t                s_last_read_us;

uint8_t hw_battery_estimate_percent(uint16_t battery_mv)
{
    return buddy_battery_percent_from_mv(battery_mv);
}

esp_err_t hw_battery_init(void)
{
    if (s_adc != NULL) {
        return ESP_OK;
    }

    const adc_oneshot_unit_init_cfg_t unit_cfg = { .unit_id = BATTERY_ADC_UNIT };
    esp_err_t err = adc_oneshot_new_unit(&unit_cfg, &s_adc);
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "ADC1 unavailable: %s", esp_err_to_name(err));
        return err;
    }

    const adc_oneshot_chan_cfg_t chan_cfg = {
        .atten = BATTERY_ADC_ATTEN,
        .bitwidth = ADC_BITWIDTH_DEFAULT,
    };
    err = adc_oneshot_config_channel(s_adc, BATTERY_ADC_CHANNEL, &chan_cfg);
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "IO10 channel setup failed: %s", esp_err_to_name(err));
        return err;
    }

    const adc_cali_curve_fitting_config_t cali_cfg = {
        .unit_id = BATTERY_ADC_UNIT,
        .chan = BATTERY_ADC_CHANNEL,
        .atten = BATTERY_ADC_ATTEN,
        .bitwidth = ADC_BITWIDTH_DEFAULT,
    };
    if (adc_cali_create_scheme_curve_fitting(&cali_cfg, &s_cali) != ESP_OK) {
        s_cali = NULL;
        ESP_LOGW(TAG, "No eFuse ADC calibration; voltages will be less accurate");
    }

    s_lock = xSemaphoreCreateMutex();
    ESP_LOGI(TAG, "Battery sense on IO10 (ADC1 ch9), divider x%d.%02d%s",
             DIVIDER_NUMERATOR / DIVIDER_DENOMINATOR, DIVIDER_NUMERATOR % DIVIDER_DENOMINATOR,
             hw_sensors_is_dock_present() ? "" : " - no sensor dock, readings will be ignored");
    return ESP_OK;
}

hw_battery_reading_t hw_battery_read(void)
{
    hw_battery_reading_t reading = { 0 };

    if (s_adc == NULL || !hw_sensors_is_dock_present()) {
        return reading;
    }
    if (s_lock != NULL && xSemaphoreTake(s_lock, pdMS_TO_TICKS(50)) != pdTRUE) {
        return reading;
    }

    int32_t sum_mv = 0;
    int good = 0;
    for (int i = 0; i < SAMPLES_PER_READING; i++) {
        int raw = 0;
        if (adc_oneshot_read(s_adc, BATTERY_ADC_CHANNEL, &raw) != ESP_OK) {
            continue;
        }
        int mv = 0;
        if (s_cali != NULL) {
            adc_cali_raw_to_voltage(s_cali, raw, &mv);
        } else {
            mv = (raw * 1250) / 4095;   /* nominal full scale of the 2.5 dB range */
        }
        sum_mv += mv;
        good++;
    }

    if (good > 0) {
        reading.available = true;
        reading.pin_mv = (uint16_t)(sum_mv / good);
        reading.raw_battery_mv =
            (uint16_t)(((uint32_t)reading.pin_mv * DIVIDER_NUMERATOR) / DIVIDER_DENOMINATOR);

        const int64_t now_us = esp_timer_get_time();
        const int64_t elapsed_us = (s_last_read_us == 0) ? 0 : (now_us - s_last_read_us);
        s_last_read_us = now_us;
        const uint32_t elapsed_ms = (elapsed_us <= 0) ? 0
                                  : (elapsed_us > 3600LL * 1000000LL) ? 3600u * 1000u
                                  : (uint32_t)(elapsed_us / 1000);

        buddy_battery_state_t state;
        buddy_battery_filter_update(&s_filter, reading.raw_battery_mv, elapsed_ms,
                                    BUDDY_BATTERY_PRESENT_MV, BUDDY_BATTERY_LOW_MV, &state);
        reading.cell_detected = state.cell_detected;
        if (state.cell_detected) {
            reading.battery_mv = state.smoothed_mv;
            reading.percent_est = state.percent_est;
            reading.low = state.low;
        }
    }

    if (s_lock != NULL) {
        xSemaphoreGive(s_lock);
    }
    return reading;
}
