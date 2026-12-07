/** @file test_datetime_time_fields.c @brief Reversible projection of working time lists without OS. */
#include <tactik/core/tkui_datetime_fields.h>
#include <stdio.h>
#include <string.h>
#include <limits.h>

/** @brief The number of violations independent of NDEBUG. */
static int failures;

/**
 * @brief Logs the violation with a line number.
 * @param valid A non-zero value indicates a successful verification.
 * @param line A positive test line number.
 * @return Returns nothing; if broken increases failures.
 */
static void check(int valid, int line)
{
    if (!valid)
    {
        fprintf(stderr, "Datetime time fields: %d\n", line);
        ++failures;
    }
}

/** @brief Tests the expression with one-time computation. */
#define CHECK(value) check(!!(value), __LINE__)

/**
 * @brief Retrieves all 1440 times for 59 steps and both formats with reverse assembly.
 * @return Returns nothing; checks list boundaries, AM/PM, alias, and no model record.
 */
static void round_trip_cases(void)
{
    tkui_widget_state widget;
    tkui_datetime_state saved;
    tkui_datetime_time_range hours, minutes, periods;
    tkui_time time, result;
    int format, step, hour, minute;
    tkui_widget_state_init(&widget, NULL, NULL, TKUI_TIME_PICKER, 1);
    for (format = 0; format < 2; ++format)
    {
        widget.datetime.clock = format ? TKUI_CLOCK_12_HOUR : TKUI_CLOCK_24_HOUR;
        for (step = 1; step <= 59; ++step)
        {
            widget.datetime.minute_increment = step;
            saved = widget.datetime;
            for (hour = 0; hour < 24; ++hour)
            {
                for (minute = 0; minute < 60; ++minute)
                {
                    time = (tkui_time){ hour, minute };
                    CHECK(tkui_core_datetime_time_field_range(
                        &widget.datetime, time, TKUI_DATETIME_HOUR, &hours));
                    CHECK(tkui_core_datetime_time_field_range(
                        &widget.datetime, time, TKUI_DATETIME_MINUTE, &minutes));
                    CHECK(tkui_core_datetime_time_field_range(
                        &widget.datetime, time, TKUI_DATETIME_PERIOD, &periods));
                    CHECK(hours.first == (format ? 1 : 0) && hours.last == (format ? 12 : 23));
                    CHECK(hours.step == 1 && hours.selected >= hours.first &&
                          hours.selected <= hours.last);
                    CHECK(minutes.first == 0 && minutes.last == 59 && minutes.step == step);
                    CHECK(minutes.selected == minute / step * step);
                    CHECK(periods.first == 0 && periods.last == 1 && periods.step == 1);
                    CHECK(periods.selected == hour / 12);
                    CHECK(tkui_core_datetime_time_fields_compose(&widget.datetime,
                                                                 hours.selected,
                                                                 minutes.selected,
                                                                 periods.selected,
                                                                 &result));
                    CHECK(result.hour == hour && result.minute == minute / step * step);
                }
            }
            CHECK(!memcmp(&saved, &widget.datetime, sizeof(saved)));
        }
    }
    CHECK(tkui_core_datetime_time_fields_compose(&widget.datetime, 12, 0, 0, &result));
    CHECK(result.hour == 0 && result.minute == 0);
    CHECK(
        tkui_core_datetime_time_fields_compose(&widget.datetime, 12, 0, 1, &widget.datetime.time));
    CHECK(widget.datetime.time.hour == 12 && !widget.datetime.has_value);
    widget.datetime.clock = TKUI_CLOCK_24_HOUR;
    CHECK(tkui_core_datetime_time_fields_compose(&widget.datetime, 23, 0, INT_MIN, &result));
    CHECK(result.hour == 23);
}

/**
 * @brief Tests for failed writes with incorrect settings, values, indexes, and NULL.
 * @return Returns nothing; INT_MIN/INT_MAX fails to reach division and time arithmetic.
 */
static void invalid_cases(void)
{
    tkui_widget_state widget;
    tkui_datetime_time_range range = { 11, 22, 33, 44 }, saved = range;
    tkui_time time = { 12, 30 }, result = { 7, 8 }, previous = result;
    int extremes[] = { INT_MIN, -1, 24, INT_MAX };
    size_t index;
    tkui_widget_state_init(&widget, NULL, NULL, TKUI_TIME_PICKER, 1);
    widget.datetime.clock = TKUI_CLOCK_24_HOUR;
    for (index = 0; index < sizeof(extremes) / sizeof(extremes[0]); ++index)
    {
        time.hour = extremes[index];
        CHECK(!tkui_core_datetime_time_field_range(
            &widget.datetime, time, TKUI_DATETIME_HOUR, &range));
        CHECK(!tkui_core_datetime_time_fields_compose(
            &widget.datetime, extremes[index], 0, 0, &result));
    }
    time = (tkui_time){ 12, 60 };
    CHECK(
        !tkui_core_datetime_time_field_range(&widget.datetime, time, TKUI_DATETIME_MINUTE, &range));
    time.minute = INT_MIN;
    CHECK(
        !tkui_core_datetime_time_field_range(&widget.datetime, time, TKUI_DATETIME_MINUTE, &range));
    time.minute = 30;
    CHECK(!tkui_core_datetime_time_field_range(NULL, time, TKUI_DATETIME_HOUR, &range));
    CHECK(!tkui_core_datetime_time_field_range(&widget.datetime, time, TKUI_DATETIME_HOUR, NULL));
    CHECK(!tkui_core_datetime_time_field_range(
        &widget.datetime, time, (tkui_datetime_time_field)99, &range));
    CHECK(!tkui_core_datetime_time_fields_compose(NULL, 12, 0, 0, &result));
    CHECK(!tkui_core_datetime_time_fields_compose(&widget.datetime, 12, 0, 0, NULL));
    CHECK(!tkui_core_datetime_time_fields_compose(&widget.datetime, 12, INT_MAX, 0, &result));
    CHECK(!tkui_core_datetime_time_fields_compose(&widget.datetime, 12, -1, 0, &result));
    widget.datetime.clock = TKUI_CLOCK_12_HOUR;
    CHECK(!tkui_core_datetime_time_fields_compose(&widget.datetime, 0, 0, 0, &result));
    CHECK(!tkui_core_datetime_time_fields_compose(&widget.datetime, 13, 0, 0, &result));
    CHECK(!tkui_core_datetime_time_fields_compose(&widget.datetime, 12, 0, INT_MAX, &result));
    CHECK(!tkui_core_datetime_time_fields_compose(&widget.datetime, 12, 0, -1, &result));
    widget.datetime.minute_increment = 7;
    CHECK(!tkui_core_datetime_time_fields_compose(&widget.datetime, 12, 59, 0, &result));
    widget.datetime.minute_increment = 0;
    CHECK(!tkui_core_datetime_time_fields_compose(&widget.datetime, 12, 0, 0, &result));
    CHECK(!tkui_core_datetime_time_field_range(&widget.datetime, time, TKUI_DATETIME_HOUR, &range));
    widget.datetime.minute_increment = INT_MIN;
    CHECK(!tkui_core_datetime_time_fields_compose(&widget.datetime, 12, 0, 0, &result));
    widget.datetime.minute_increment = 60;
    CHECK(
        !tkui_core_datetime_time_field_range(&widget.datetime, time, TKUI_DATETIME_MINUTE, &range));
    widget.datetime.minute_increment = 1;
    widget.datetime.clock = (tkui_clock_format)99;
    CHECK(!tkui_core_datetime_time_fields_compose(&widget.datetime, 12, 0, 0, &result));
    CHECK(
        !tkui_core_datetime_time_field_range(&widget.datetime, time, TKUI_DATETIME_PERIOD, &range));
    CHECK(!memcmp(&saved, &range, sizeof(saved)));
    CHECK(!memcmp(&previous, &result, sizeof(previous)));
}

/**
 * @brief Runs headless checks of working time lists and their reverse conversion.
 * @return Zero for success, one for contract breach.
 */
int main(void)
{
    round_trip_cases();
    invalid_cases();
    return failures ? 1 : 0;
}
