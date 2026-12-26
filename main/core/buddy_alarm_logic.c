/*
 * buddy_alarm_logic.c — When the alarm should ring. See the header.
 *
 * SPDX-License-Identifier: Unlicense OR CC0-1.0
 */

#include "buddy_alarm_logic.h"

#include <ctype.h>
#include <stdio.h>
#include <string.h>

#define MINUTES_PER_DAY  1440

bool buddy_alarm_is_valid(const buddy_alarm_t *alarm)
{
    return alarm != NULL && alarm->hour < 24 && alarm->minute < 60 && alarm->days < 0x80;
}

static bool now_is_valid(const buddy_alarm_now_t *now)
{
    return now != NULL && now->wday >= 0 && now->wday < 7 && now->hour >= 0 && now->hour < 24 &&
           now->minute >= 0 && now->minute < 60 && now->yday >= 0 && now->yday < 366;
}

static bool rings_on(const buddy_alarm_t *alarm, int wday)
{
    return alarm->days == BUDDY_ALARM_ONCE || (alarm->days & BUDDY_ALARM_DAY(wday)) != 0;
}

bool buddy_alarm_due(const buddy_alarm_t *alarm, const buddy_alarm_now_t *now,
                     int32_t *last_fired_stamp)
{
    if (!buddy_alarm_is_valid(alarm) || !alarm->enabled || !now_is_valid(now)) {
        return false;
    }
    if (now->hour != alarm->hour || now->minute != alarm->minute || !rings_on(alarm, now->wday)) {
        return false;
    }
    const int32_t stamp = now->yday * MINUTES_PER_DAY + now->hour * 60 + now->minute;
    if (last_fired_stamp != NULL) {
        if (*last_fired_stamp == stamp) {
            return false;
        }
        *last_fired_stamp = stamp;
    }
    return true;
}

int32_t buddy_alarm_minutes_until(const buddy_alarm_t *alarm, const buddy_alarm_now_t *now)
{
    if (!buddy_alarm_is_valid(alarm) || !alarm->enabled || !now_is_valid(now)) {
        return -1;
    }
    const int32_t now_min = now->hour * 60 + now->minute;
    const int32_t at_min = alarm->hour * 60 + alarm->minute;

    for (int day = 0; day <= 7; day++) {
        const int wday = (now->wday + day) % 7;
        const int32_t wait = day * MINUTES_PER_DAY + at_min - now_min;
        if (wait < 0) {
            continue;   /* earlier today: already past */
        }
        if (rings_on(alarm, wday)) {
            return wait;
        }
    }
    return -1;   /* unreachable for a valid alarm, but never loop forever */
}

void buddy_alarm_describe_days(uint8_t days, char *out, size_t len)
{
    if (out == NULL || len == 0) {
        return;
    }
    days &= BUDDY_ALARM_EVERY_DAY;
    if (days == BUDDY_ALARM_ONCE)      { snprintf(out, len, "Once"); return; }
    if (days == BUDDY_ALARM_EVERY_DAY) { snprintf(out, len, "Every day"); return; }
    if (days == BUDDY_ALARM_WEEKDAYS)  { snprintf(out, len, "Weekdays"); return; }
    if (days == BUDDY_ALARM_WEEKENDS)  { snprintf(out, len, "Weekends"); return; }

    static const char *const names[7] = { "Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat" };
    out[0] = '\0';
    size_t used = 0;
    /* Monday first, the way a week reads on a calendar here. */
    for (int i = 1; i <= 7; i++) {
        const int wday = i % 7;
        if ((days & BUDDY_ALARM_DAY(wday)) == 0) {
            continue;
        }
        const int n = snprintf(out + used, len - used, "%s%s", used ? " " : "", names[wday]);
        if (n < 0 || (size_t)n >= len - used) {
            break;
        }
        used += (size_t)n;
    }
}

void buddy_alarm_describe_wait(int32_t minutes, char *out, size_t len)
{
    if (out == NULL || len == 0) {
        return;
    }
    if (minutes < 0) {
        snprintf(out, len, "off");
    } else if (minutes == 0) {
        snprintf(out, len, "now");
    } else if (minutes < 60) {
        snprintf(out, len, "in %ld min", (long)minutes);
    } else if (minutes < MINUTES_PER_DAY) {
        snprintf(out, len, "in %ld h %02ld min", (long)(minutes / 60), (long)(minutes % 60));
    } else {
        snprintf(out, len, "in %ld d %ld h", (long)(minutes / MINUTES_PER_DAY),
                 (long)((minutes % MINUTES_PER_DAY) / 60));
    }
}

static bool word_is(const char *a, const char *b)
{
    while (*a != '\0' && *b != '\0') {
        if (tolower((unsigned char)*a) != tolower((unsigned char)*b)) {
            return false;
        }
        a++;
        b++;
    }
    return *a == '\0' && *b == '\0';
}

bool buddy_alarm_parse(const char *text, buddy_alarm_t *alarm)
{
    if (text == NULL || alarm == NULL) {
        return false;
    }
    while (*text == ' ') {
        text++;
    }

    /* Copy and trim, so the words can be compared whole. */
    char buffer[32];
    size_t n = strlen(text);
    if (n == 0 || n >= sizeof(buffer)) {
        return false;
    }
    memcpy(buffer, text, n + 1);
    while (n > 0 && (buffer[n - 1] == ' ' || buffer[n - 1] == '\r' || buffer[n - 1] == '\n')) {
        buffer[--n] = '\0';
    }

    if (word_is(buffer, "off") || word_is(buffer, "on")) {
        alarm->enabled = word_is(buffer, "on");
        return true;
    }

    unsigned hour = 0, minute = 0;
    int used = 0;
    if (sscanf(buffer, "%2u:%2u%n", &hour, &minute, &used) != 2 || hour > 23 || minute > 59) {
        return false;
    }
    /* Exactly two minute digits: "7:5" is a typo, not 7:05. */
    const char *colon = strchr(buffer, ':');
    if (colon == NULL || (buffer + used) - (colon + 1) != 2) {
        return false;
    }

    const char *rest = buffer + used;
    while (*rest == ' ') {
        rest++;
    }

    uint8_t days;
    if (*rest == '\0' || word_is(rest, "daily") || word_is(rest, "every day")) {
        days = (*rest == '\0') ? alarm->days : BUDDY_ALARM_EVERY_DAY;
        if (*rest == '\0' && days >= 0x80) {
            days = BUDDY_ALARM_EVERY_DAY;
        }
    } else if (word_is(rest, "once")) {
        days = BUDDY_ALARM_ONCE;
    } else if (word_is(rest, "weekdays")) {
        days = BUDDY_ALARM_WEEKDAYS;
    } else if (word_is(rest, "weekends")) {
        days = BUDDY_ALARM_WEEKENDS;
    } else {
        return false;
    }

    alarm->hour = (uint8_t)hour;
    alarm->minute = (uint8_t)minute;
    alarm->days = days;
    alarm->enabled = true;
    return true;
}
