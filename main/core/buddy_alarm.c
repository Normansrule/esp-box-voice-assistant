/*
 * buddy_alarm.c — One alarm at a time of day. See buddy_alarm.h.
 *
 * SPDX-License-Identifier: Unlicense OR CC0-1.0
 *
 * A 2 s esp_timer checks the clock and paces the rings. The ring itself is
 * the caller's job (voice_assistant posts it to its worker task), because a
 * chime and spoken words block for seconds and must never run here.
 */

#include "buddy_alarm.h"

#include <time.h>

#include "esp_log.h"
#include "esp_timer.h"

#include "buddy_settings.h"
#include "net_time.h"

static const char *TAG = "alarm";

#define CHECK_PERIOD_US   (2 * 1000 * 1000)

static buddy_alarm_t          s_alarm;
static buddy_alarm_ring_cb_t  s_ring;
static esp_timer_handle_t     s_check_timer;
static int32_t                s_last_fired_stamp = -1;

static volatile uint8_t  s_rings_left;      /* > 0 while ringing */
static volatile int64_t  s_ring_started_us;
static volatile int64_t  s_next_ring_us;

static bool local_now(buddy_alarm_now_t *now)
{
    if (!net_time_is_synchronised()) {
        return false;
    }
    const time_t t = time(NULL);
    struct tm local;
    if (localtime_r(&t, &local) == NULL) {
        return false;
    }
    now->wday   = local.tm_wday;
    now->hour   = local.tm_hour;
    now->minute = local.tm_min;
    now->yday   = local.tm_yday;
    return true;
}

static void save(void)
{
    buddy_settings_set_pref(BUDDY_PREF_ALARM_ON, s_alarm.enabled ? 1 : 0);
    buddy_settings_set_pref(BUDDY_PREF_ALARM_HOUR, s_alarm.hour);
    buddy_settings_set_pref(BUDDY_PREF_ALARM_MINUTE, s_alarm.minute);
    buddy_settings_set_pref(BUDDY_PREF_ALARM_DAYS, s_alarm.days);
}

static void start_ringing(const char *why)
{
    const int64_t now_us = esp_timer_get_time();
    s_ring_started_us = now_us;
    s_next_ring_us = now_us;            /* first ring on this very check */
    s_rings_left = BUDDY_ALARM_MAX_RINGS;
    ESP_LOGI(TAG, "Ringing (%s)", why);
}

static void check_cb(void *argument)
{
    (void)argument;

    buddy_alarm_now_t now;
    if (local_now(&now) && buddy_alarm_due(&s_alarm, &now, &s_last_fired_stamp)) {
        if (s_alarm.days == BUDDY_ALARM_ONCE) {
            s_alarm.enabled = false;    /* a one-off alarm switches itself off */
            save();
        }
        start_ringing("time");
    }

    if (s_rings_left > 0 && esp_timer_get_time() >= s_next_ring_us) {
        s_rings_left--;
        s_next_ring_us = esp_timer_get_time() + (int64_t)BUDDY_ALARM_RING_EVERY_S * 1000000;
        if (s_ring != NULL) {
            s_ring();
        }
        if (s_rings_left == 0) {
            ESP_LOGI(TAG, "Gave up ringing: nobody answered");
        }
    }
}

esp_err_t buddy_alarm_start(buddy_alarm_ring_cb_t ring)
{
    s_ring = ring;
    s_alarm.enabled = buddy_settings_get_pref(BUDDY_PREF_ALARM_ON, 0, 2) != 0;
    s_alarm.hour    = buddy_settings_get_pref(BUDDY_PREF_ALARM_HOUR, 7, 24);
    s_alarm.minute  = buddy_settings_get_pref(BUDDY_PREF_ALARM_MINUTE, 0, 60);
    s_alarm.days    = buddy_settings_get_pref(BUDDY_PREF_ALARM_DAYS, BUDDY_ALARM_WEEKDAYS, 0x80);

    const esp_timer_create_args_t args = {
        .callback = check_cb,
        .name     = "alarm",
    };
    esp_err_t err = esp_timer_create(&args, &s_check_timer);
    if (err == ESP_OK) {
        err = esp_timer_start_periodic(s_check_timer, CHECK_PERIOD_US);
    }
    ESP_LOGI(TAG, "Alarm %s %02u:%02u days 0x%02x%s", s_alarm.enabled ? "on" : "off",
             (unsigned)s_alarm.hour, (unsigned)s_alarm.minute, (unsigned)s_alarm.days,
             net_time_is_synchronised() ? "" : " (waiting for the clock)");
    return err;
}

buddy_alarm_t buddy_alarm_get(void)
{
    return s_alarm;
}

esp_err_t buddy_alarm_set(const buddy_alarm_t *alarm)
{
    if (!buddy_alarm_is_valid(alarm)) {
        return ESP_ERR_INVALID_ARG;
    }
    s_alarm = *alarm;
    /* A new time this very minute should still ring. */
    s_last_fired_stamp = -1;
    save();
    ESP_LOGI(TAG, "Set: %s %02u:%02u days 0x%02x", alarm->enabled ? "on" : "off",
             (unsigned)alarm->hour, (unsigned)alarm->minute, (unsigned)alarm->days);
    return ESP_OK;
}

int32_t buddy_alarm_minutes_until_next(void)
{
    buddy_alarm_now_t now;
    if (!local_now(&now)) {
        return -1;
    }
    return buddy_alarm_minutes_until(&s_alarm, &now);
}

bool buddy_alarm_is_ringing(void)
{
    return s_rings_left > 0;
}

void buddy_alarm_stop(void)
{
    if (s_rings_left > 0) {
        s_rings_left = 0;
        ESP_LOGI(TAG, "Stopped");
    }
}

void buddy_alarm_ring_now(void)
{
    start_ringing("test");
}

void buddy_alarm_note_touch_idle(uint32_t inactive_ms)
{
    if (s_rings_left == 0) {
        return;
    }
    const int64_t ringing_ms = (esp_timer_get_time() - s_ring_started_us) / 1000;
    if ((int64_t)inactive_ms < ringing_ms) {
        buddy_alarm_stop();     /* touched after it started */
    }
}
