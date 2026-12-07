/** @file test_datetime_model.c @brief Optional date/time, range and minute step without OS. */
#include <tactik/core/tkui_datetime_model.h>
#include <stdio.h>
#include <string.h>
#include <limits.h>

/** @brief The number of violations independent of NDEBUG. */
static int failures;

/**
 * @brief Logs the violation regardless of the assembly mode.
 * @param valid Nonzero on success.
 * @param line The number of the source line to check.
 * @return No return value. Increments failures if the assertion fails.
 */
static void check(int valid, int line)
{
    if (!valid)
    {
        fprintf(stderr, "Datetime model: %d\n", line);
        ++failures;
    }
}

/** @brief Calculates the expression exactly once. */
#define CHECK(value) check(!!(value), __LINE__)

/**
 * @brief Checks for no value, date limitation, and alias boundaries without changing the view.
 * @return Returns nothing; invalid operations save both state records.
 */
static void date_cases(void)
{
    tkui_widget_state widget;
    tkui_calendar_state previous;
    tkui_datetime_state previous_value;
    tkui_date date = { 2024, 2, 29 }, minimum = { 2024, 3, 10 }, maximum = { 2025, 1, 5 };
    tkui_widget_state_init(&widget, NULL, NULL, TKUI_DATE_PICKER, 1);
    CHECK(!widget.datetime.has_value);
    CHECK(tkui_core_datetime_set_date(&widget.calendar, &widget.datetime, &date));
    CHECK(widget.datetime.has_value && widget.calendar.date.day == 29);
    CHECK(widget.calendar.year == 1 && widget.calendar.month == 1);
    CHECK(tkui_core_datetime_set_date(&widget.calendar, &widget.datetime, NULL));
    CHECK(!widget.datetime.has_value && widget.calendar.date.day == 29);
    CHECK(tkui_core_datetime_set_range(&widget.calendar, &minimum, &maximum));
    CHECK(widget.calendar.date.month == 3 && widget.calendar.date.day == 10);
    CHECK(!widget.datetime.has_value && widget.calendar.year == 1);
    CHECK(tkui_core_datetime_set_date(&widget.calendar, &widget.datetime, &date));
    CHECK(widget.datetime.has_value && widget.calendar.date.day == 10);
    CHECK(
        tkui_core_datetime_set_date(&widget.calendar, &widget.datetime, &widget.calendar.maximum));
    CHECK(widget.calendar.date.year == 2025 && widget.calendar.date.day == 5);
    CHECK(tkui_core_datetime_set_range(
        &widget.calendar, &widget.calendar.maximum, &widget.calendar.maximum));
    CHECK(widget.calendar.minimum.year == 2025 && widget.calendar.maximum.year == 2025);
    previous = widget.calendar;
    previous_value = widget.datetime;
    date.year = INT_MIN;
    CHECK(!tkui_core_datetime_set_date(&widget.calendar, &widget.datetime, &date));
    CHECK(!tkui_core_datetime_set_range(&widget.calendar, &maximum, &minimum));
    CHECK(!tkui_core_datetime_set_range(&widget.calendar, &date, NULL));
    CHECK(!tkui_core_datetime_set_date(NULL, &widget.datetime, &minimum));
    CHECK(!tkui_core_datetime_set_date(&widget.calendar, NULL, &minimum));
    CHECK(!tkui_core_datetime_set_range(NULL, NULL, NULL));
    CHECK(!memcmp(&previous, &widget.calendar, sizeof(previous)));
    CHECK(!memcmp(&previous_value, &widget.datetime, sizeof(previous_value)));
    CHECK(tkui_core_datetime_set_range(&widget.calendar, NULL, NULL));
    CHECK(widget.calendar.minimum.year == 1 && widget.calendar.maximum.year == 9999);
}

/**
 * @brief Checks all hours/minutes and steps 1..59, empty value, aliases and invalid arguments.
 * @return Returns nothing; rounds always down, without changing the time or format.
 */
static void time_cases(void)
{
    tkui_widget_state widget;
    tkui_datetime_state previous;
    tkui_time time;
    int hour, minute, increment;
    tkui_widget_state_init(&widget, NULL, NULL, TKUI_TIME_PICKER, 1);
    for (increment = 1; increment <= 59; ++increment)
    {
        CHECK(tkui_core_datetime_set_minute_increment(&widget.datetime, increment));
        for (hour = 0; hour < 24; ++hour)
        {
            for (minute = 0; minute < 60; ++minute)
            {
                time.hour = hour;
                time.minute = minute;
                CHECK(tkui_core_datetime_set_time(&widget.datetime, &time));
                CHECK(widget.datetime.has_value && widget.datetime.time.hour == hour);
                CHECK(widget.datetime.time.minute == minute / increment * increment);
            }
        }
    }
    CHECK(tkui_core_datetime_set_minute_increment(&widget.datetime, 1));
    widget.datetime.time.minute = 58;
    CHECK(tkui_core_datetime_set_time(&widget.datetime, &widget.datetime.time));
    CHECK(widget.datetime.time.minute == 58);
    CHECK(tkui_core_datetime_set_time(&widget.datetime, NULL));
    CHECK(!widget.datetime.has_value && widget.datetime.time.minute == 58);
    CHECK(tkui_core_datetime_set_minute_increment(&widget.datetime, 7));
    CHECK(!widget.datetime.has_value && widget.datetime.time.minute == 56);
    previous = widget.datetime;
    time.hour = 24;
    time.minute = 0;
    CHECK(!tkui_core_datetime_set_time(&widget.datetime, &time));
    time.hour = 0;
    time.minute = INT_MAX;
    CHECK(!tkui_core_datetime_set_time(&widget.datetime, &time));
    CHECK(!tkui_core_datetime_set_minute_increment(&widget.datetime, 0));
    CHECK(!tkui_core_datetime_set_minute_increment(&widget.datetime, 60));
    CHECK(!tkui_core_datetime_set_time(NULL, NULL));
    CHECK(!tkui_core_datetime_set_minute_increment(NULL, 1));
    CHECK(!memcmp(&previous, &widget.datetime, sizeof(previous)));
    widget.datetime.minute_increment = 0;
    previous = widget.datetime;
    time.minute = 30;
    CHECK(!tkui_core_datetime_set_time(&widget.datetime, &time));
    CHECK(!memcmp(&previous, &widget.datetime, sizeof(previous)));
}

/**
 * @brief Checks the start of the working selection, model invariance, clamp and alias outputs.
 * @return Returns nothing; covers empty/non-empty picker and all steps minutes.
 */
static void begin_cases(void)
{
    tkui_widget_state widget;
    tkui_calendar_state calendar;
    tkui_datetime_state state;
    tkui_date today = { 2024, 2, 29 }, date = { 17, 3, 4 };
    tkui_time now = { 23, 59 }, time = { 7, 8 };
    int increment;
    tkui_widget_state_init(&widget, NULL, NULL, TKUI_DATE_PICKER, 1);
    widget.calendar.minimum = (tkui_date){ 2024, 3, 1 };
    widget.calendar.maximum = (tkui_date){ 2025, 4, 30 };
    widget.calendar.date = (tkui_date){ 2024, 8, 12 };
    widget.datetime.time = (tkui_time){ 12, 53 };
    for (increment = 1; increment <= 59; ++increment)
    {
        widget.datetime.minute_increment = increment;
        calendar = widget.calendar;
        state = widget.datetime;
        CHECK(
            tkui_core_datetime_begin(&widget.calendar, &widget.datetime, today, now, &date, &time));
        CHECK(date.year == 2024 && date.month == 3 && date.day == 1);
        CHECK(time.hour == 23 && time.minute == 59 / increment * increment);
        CHECK(!memcmp(&calendar, &widget.calendar, sizeof(calendar)));
        CHECK(!memcmp(&state, &widget.datetime, sizeof(state)));
        widget.datetime.has_value = 1;
        CHECK(tkui_core_datetime_begin(&widget.calendar,
                                       &widget.datetime,
                                       (tkui_date){ 0, 0, 0 },
                                       (tkui_time){ -1, -1 },
                                       &date,
                                       &time));
        CHECK(date.month == 8 && date.day == 12);
        CHECK(time.hour == 12 && time.minute == 53 / increment * increment);
        widget.datetime.has_value = 0;
    }
    calendar = widget.calendar;
    state = widget.datetime;
    date = (tkui_date){ 17, 3, 4 };
    time = (tkui_time){ 7, 8 };
    CHECK(!tkui_core_datetime_begin(NULL, &state, today, now, &date, &time));
    CHECK(!tkui_core_datetime_begin(&calendar, NULL, today, now, &date, &time));
    CHECK(!tkui_core_datetime_begin(&calendar, &state, today, now, NULL, &time));
    CHECK(!tkui_core_datetime_begin(&calendar, &state, today, now, &date, NULL));
    CHECK(!tkui_core_datetime_begin(
        &calendar, &state, (tkui_date){ 2023, 2, 29 }, now, &date, &time));
    CHECK(!tkui_core_datetime_begin(&calendar, &state, today, (tkui_time){ 24, 0 }, &date, &time));
    state.minute_increment = 0;
    CHECK(!tkui_core_datetime_begin(&calendar, &state, today, now, &date, &time));
    CHECK(date.year == 17 && date.month == 3 && date.day == 4 && time.hour == 7 &&
          time.minute == 8);
    CHECK(tkui_core_datetime_begin(&widget.calendar,
                                   &widget.datetime,
                                   (tkui_date){ 2030, 1, 1 },
                                   now,
                                   &widget.calendar.date,
                                   &widget.datetime.time));
    CHECK(widget.calendar.date.year == 2025 && widget.calendar.date.month == 4 &&
          widget.calendar.date.day == 30 && !widget.datetime.has_value);
}

/**
 * @brief Checks for confirmation/clearance of all types, changed, rounding and atomic errors.
 * @return Returns nothing; matching selection and repeating cleanup do not require CHANGE.
 */
static void accept_cases(void)
{
    tkui_widget_kind kinds[] = { TKUI_DATE_PICKER, TKUI_CALENDAR_DATE_PICKER, TKUI_TIME_PICKER };
    tkui_widget_state widget;
    tkui_calendar_state calendar;
    tkui_datetime_state state;
    tkui_date date = { 2024, 2, 29 };
    tkui_time time = { 23, 59 };
    int index, changed, minute, increment;
    for (index = 0; index < 3; ++index)
    {
        tkui_widget_state_init(&widget, NULL, NULL, kinds[index], 1);
        widget.calendar.date = (tkui_date){ 2023, 1, 1 };
        widget.datetime.minute_increment = 7;
        CHECK(tkui_core_datetime_accept(
            &widget.calendar, &widget.datetime, kinds[index], &date, &time, 1, &changed));
        CHECK(changed && widget.datetime.has_value);
        CHECK(index == 2 ? widget.datetime.time.minute == 56 : widget.calendar.date.day == 29);
        calendar = widget.calendar;
        state = widget.datetime;
        CHECK(tkui_core_datetime_accept(&widget.calendar,
                                        &widget.datetime,
                                        kinds[index],
                                        &widget.calendar.date,
                                        &widget.datetime.time,
                                        1,
                                        &changed));
        CHECK(!changed);
        changed = -1;
        CHECK(!tkui_core_datetime_accept(
            &widget.calendar, &widget.datetime, kinds[index], NULL, NULL, 1, &changed));
        CHECK(changed == -1 && !memcmp(&calendar, &widget.calendar, sizeof(calendar)) &&
              !memcmp(&state, &widget.datetime, sizeof(state)));
        CHECK(tkui_core_datetime_accept(
            &widget.calendar, &widget.datetime, kinds[index], NULL, NULL, 0, &changed));
        CHECK(changed && !widget.datetime.has_value);
        CHECK(!memcmp(&calendar, &widget.calendar, sizeof(calendar)));
        CHECK(widget.datetime.time.hour == state.time.hour &&
              widget.datetime.time.minute == state.time.minute);
        CHECK(tkui_core_datetime_accept(
            &widget.calendar, &widget.datetime, kinds[index], NULL, NULL, 0, &changed));
        CHECK(!changed);
    }
    for (increment = 1; increment <= 59; ++increment)
    {
        widget.datetime.minute_increment = increment;
        widget.datetime.has_value = 1;
        widget.datetime.time = (tkui_time){ 23, 0 };
        for (minute = 0; minute < 60; ++minute)
        {
            int previous = widget.datetime.time.minute;
            time.minute = minute;
            CHECK(tkui_core_datetime_accept(
                &widget.calendar, &widget.datetime, TKUI_TIME_PICKER, NULL, &time, 1, &changed));
            CHECK(widget.datetime.time.minute == minute / increment * increment);
            CHECK(changed == (previous != minute / increment * increment));
        }
    }
    calendar = widget.calendar;
    state = widget.datetime;
    changed = -1;
    CHECK(!tkui_core_datetime_accept(
        NULL, &widget.datetime, TKUI_DATE_PICKER, &date, NULL, 1, &changed));
    CHECK(!tkui_core_datetime_accept(
        &widget.calendar, NULL, TKUI_DATE_PICKER, &date, NULL, 1, &changed));
    CHECK(!tkui_core_datetime_accept(
        &widget.calendar, &widget.datetime, TKUI_BUTTON, &date, NULL, 1, &changed));
    CHECK(!tkui_core_datetime_accept(
        &widget.calendar, &widget.datetime, TKUI_DATE_PICKER, &date, NULL, 1, NULL));
    date.day = 30;
    CHECK(!tkui_core_datetime_accept(
        &widget.calendar, &widget.datetime, TKUI_DATE_PICKER, &date, NULL, 1, &changed));
    time.hour = -1;
    CHECK(!tkui_core_datetime_accept(
        &widget.calendar, &widget.datetime, TKUI_TIME_PICKER, NULL, &time, 1, &changed));
    CHECK(changed == -1 && !memcmp(&calendar, &widget.calendar, sizeof(calendar)) &&
          !memcmp(&state, &widget.datetime, sizeof(state)));
    widget.calendar.maximum = (tkui_date){ 2024, 1, 31 };
    date = (tkui_date){ 2025, 1, 1 };
    CHECK(tkui_core_datetime_accept(
        &widget.calendar, &widget.datetime, TKUI_DATE_PICKER, &date, NULL, 1, &changed));
    CHECK(widget.calendar.date.year == 2024 && widget.calendar.date.month == 1 &&
          widget.calendar.date.day == 31);
}

/**
 * @brief Runs headless checks without locale, system clock, windows, and dynamic memory.
 * @return Zero for success, one for failure.
 */
int main(void)
{
    date_cases();
    time_cases();
    begin_cases();
    accept_cases();
    return failures ? 1 : 0;
}
