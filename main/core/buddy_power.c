/*
 * buddy_power.c — Auto-dim runtime. See buddy_power.h.
 *
 * SPDX-License-Identifier: Unlicense OR CC0-1.0
 *
 * Runs as an LVGL timer, so it already holds the display lock and may read
 * lv_disp_get_inactive_time() safely. Other tasks only write two volatile
 * words, never LVGL.
 */

#include "buddy_power.h"

#include "esp_log.h"
#include "esp_timer.h"
#include "lvgl.h"

#include "buddy_alarm.h"
#include "buddy_settings.h"
#include "hw_display.h"
#include "hw_speaker.h"
#include "voice_wakeword.h"

static const char *TAG = "power";

#define POWER_TICK_MS   1000

static volatile int64_t  s_last_activity_us;
static volatile bool     s_battery_low;
static volatile uint8_t  s_profile = BUDDY_DIM_NORMAL;
static uint8_t           s_current_pct;    /* only touched on the LVGL task */
static uint8_t           s_logged_target;  /* last target written to the log */

void buddy_power_note_activity(void)
{
    s_last_activity_us = esp_timer_get_time();
}

void buddy_power_set_battery_low(bool low)
{
    s_battery_low = low;
}

buddy_dim_profile_t buddy_power_get_profile(void)
{
    return (buddy_dim_profile_t)s_profile;
}

uint8_t buddy_power_current_pct(void)
{
    return s_current_pct;
}

void buddy_power_set_profile(buddy_dim_profile_t profile)
{
    if ((unsigned)profile >= BUDDY_DIM_PROFILE_COUNT) {
        return;
    }
    s_profile = (uint8_t)profile;
    buddy_settings_set_pref(BUDDY_PREF_DIM, (uint8_t)profile);
    buddy_power_note_activity();
}

static void power_tick_cb(lv_timer_t *timer)
{
    (void)timer;

    /*
     * Talking or listening is activity even with no hands on the screen:
     * a caption nobody can read on a dimmed face would defeat the point.
     */
    if (hw_speaker_is_playing() || voice_wakeword_is_listening()) {
        buddy_power_note_activity();
    }

    const uint32_t since_touch_ms = lv_disp_get_inactive_time(NULL);

    /* This tick already reads LVGL's touch idle time, so it is the one place
     * that can tell the alarm about a tap anywhere on the screen. */
    buddy_alarm_note_touch_idle(since_touch_ms);
    const int64_t since_other_us = esp_timer_get_time() - s_last_activity_us;
    const uint32_t since_other_ms = (since_other_us <= 0) ? 0u
                                  : (since_other_us / 1000 > UINT32_MAX) ? UINT32_MAX
                                  : (uint32_t)(since_other_us / 1000);
    const uint32_t idle_ms = (since_touch_ms < since_other_ms) ? since_touch_ms : since_other_ms;

    const uint8_t user_pct = buddy_settings_get()->screen_brightness;
    const uint8_t target = buddy_dim_target_pct((buddy_dim_profile_t)s_profile, user_pct,
                                                idle_ms, s_battery_low);

    /*
     * Settings, the console or a voice command may have set the backlight
     * directly, so s_current_pct can be stale. Those always come with
     * activity, which makes the target the user's own value: go straight
     * there rather than "fading" from a number the panel no longer shows.
     */
    const uint8_t next = (target == user_pct) ? target
                                              : buddy_dim_step_pct(s_current_pct, target);
    if (next != s_current_pct) {
        hw_display_set_brightness(next);
        s_current_pct = next;
    }

    if (target != s_logged_target) {
        ESP_LOGI(TAG, "Backlight -> %u%% (idle %lu s, profile %u%s)",
                 (unsigned)target, (unsigned long)(idle_ms / 1000), (unsigned)s_profile,
                 s_battery_low ? ", battery low" : "");
        s_logged_target = target;
    }
}

esp_err_t buddy_power_start(void)
{
    s_profile = buddy_settings_get_pref(BUDDY_PREF_DIM, BUDDY_DIM_NORMAL,
                                        BUDDY_DIM_PROFILE_COUNT);
    s_current_pct = buddy_settings_get()->screen_brightness;
    s_logged_target = s_current_pct;
    buddy_power_note_activity();

    if (!hw_display_lock(1000)) {
        return ESP_ERR_TIMEOUT;
    }
    lv_timer_t *timer = lv_timer_create(power_tick_cb, POWER_TICK_MS, NULL);
    hw_display_unlock();

    if (timer == NULL) {
        ESP_LOGW(TAG, "No auto-dim timer: the screen stays at full brightness");
        return ESP_ERR_NO_MEM;
    }
    ESP_LOGI(TAG, "Auto-dim profile %u", (unsigned)s_profile);
    return ESP_OK;
}
