/*
 * buddy_alarm_logic.h — When the alarm should ring. Pure logic, host-tested.
 *
 * SPDX-License-Identifier: Unlicense OR CC0-1.0
 *
 * One alarm: a time of day and which days it repeats on. "Once" is no days
 * at all: it rings at the next matching minute and then switches itself off.
 *
 * Rings only with a clock that has been set over Wi-Fi: a box that booted
 * offline thinks it is 1970, and an alarm guessed from that would be wrong
 * with total confidence. The caller checks that and passes in local time.
 *
 * Ringing: a chime, then the buddy says the time with its existing offline
 * clips, repeated every BUDDY_ALARM_RING_EVERY_S seconds up to
 * BUDDY_ALARM_MAX_RINGS times, until a tap or the wake word stops it.
 */

#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Day bits, tm_wday order: bit 0 Sunday ... bit 6 Saturday. */
#define BUDDY_ALARM_DAY(wday)   ((uint8_t)(1u << (unsigned)(wday)))
#define BUDDY_ALARM_ONCE        0x00
#define BUDDY_ALARM_EVERY_DAY   0x7F
#define BUDDY_ALARM_WEEKDAYS    0x3E    /* Mon-Fri */
#define BUDDY_ALARM_WEEKENDS    0x41    /* Sat, Sun */

#define BUDDY_ALARM_RING_EVERY_S  30
#define BUDDY_ALARM_MAX_RINGS     6     /* about three minutes, then give up quietly */

typedef struct {
    bool    enabled;
    uint8_t hour;      /*!< 0-23 */
    uint8_t minute;    /*!< 0-59 */
    uint8_t days;      /*!< BUDDY_ALARM_DAY bits; 0 = once */
} buddy_alarm_t;

/** Local time, as far as the alarm cares. */
typedef struct {
    int wday;          /*!< 0 Sunday ... 6 Saturday */
    int hour;          /*!< 0-23 */
    int minute;        /*!< 0-59 */
    int yday;          /*!< 0-365, so "already rang this minute" survives midnight */
} buddy_alarm_now_t;

/** @brief Values in range? (hour < 24, minute < 60, days < 0x80) */
bool buddy_alarm_is_valid(const buddy_alarm_t *alarm);

/**
 * @brief Does the alarm go off at this minute?
 *
 * @param last_fired_stamp  In/out: the minute it last went off, as
 *                          yday*1440 + hour*60 + minute, or -1. Stops one
 *                          minute ringing twice when the check runs often.
 */
bool buddy_alarm_due(const buddy_alarm_t *alarm, const buddy_alarm_now_t *now,
                     int32_t *last_fired_stamp);

/**
 * @brief Minutes from now until it next goes off (0 = this minute), or -1
 *        when it is off or invalid. Looks at most 7 days ahead.
 */
int32_t buddy_alarm_minutes_until(const buddy_alarm_t *alarm, const buddy_alarm_now_t *now);

/**
 * @brief Read "7:30", "07:30 weekdays", "18:05 daily", "6:45 once" or
 *        "9:00 weekends" (24-hour clock) into @p alarm, switched on.
 *        "off" / "on" only change enabled. On failure @p alarm is untouched.
 */
bool buddy_alarm_parse(const char *text, buddy_alarm_t *alarm);

/** @brief "Once", "Every day", "Weekdays", "Weekends", or e.g. "Mon Wed Fri". */
void buddy_alarm_describe_days(uint8_t days, char *out, size_t len);

/** @brief "in 7 h 05 min", "in 12 min", "now", or "off". */
void buddy_alarm_describe_wait(int32_t minutes, char *out, size_t len);

#ifdef __cplusplus
}
#endif
