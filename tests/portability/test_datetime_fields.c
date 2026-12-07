/** @file test_datetime_fields.c @brief Working lists of dates, leap years and partial ranges. */
#include <tactik/core/tkui_datetime_fields.h>
#include <tactik/core/tkui_date.h>
#include <stdio.h>
#include <string.h>
#include <limits.h>

/** @brief The number of errors independent of NDEBUG. */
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
        fprintf(stderr, "Datetime fields: %d\n", line);
        ++failures;
    }
}

/** @brief Tests the expression with one-time computation. */
#define CHECK(value) check(!!(value), __LINE__)

/**
 * @brief Checks the lengths of all months and the change of leap year without changing the base date.
 * @return Returns nothing; selects years 0001..9999.
 */
static void full_range_cases(void)
{
    tkui_widget_state widget;
    tkui_calendar_state saved;
    tkui_datetime_field_range range;
    tkui_date date = { 1, 1, 1 }, selected;
    int year, month;
    tkui_widget_state_init(&widget, NULL, NULL, TKUI_DATE_PICKER, 1);
    saved = widget.calendar;
    for (year = 1; year <= 9999; ++year)
    {
        for (month = 1; month <= 12; ++month)
        {
            date.year = year;
            date.month = month;
            date.day = tkui_core_date_days_in_month(year, month);
            CHECK(tkui_core_datetime_date_field_range(
                &widget.calendar, date, TKUI_DATETIME_DAY, &range));
            CHECK(range.first == 1 && range.last == date.day && range.selected == date.day);
            CHECK(tkui_core_datetime_date_field_select(
                &widget.calendar, date, TKUI_DATETIME_MONTH, 2, &selected));
            CHECK(selected.year == year && selected.month == 2);
            CHECK(selected.day == (date.day < tkui_core_date_days_in_month(year, 2)
                                       ? date.day
                                       : tkui_core_date_days_in_month(year, 2)));
        }
    }
    date.year = 2024;
    date.month = 2;
    date.day = 29;
    CHECK(tkui_core_datetime_date_field_select(
        &widget.calendar, date, TKUI_DATETIME_YEAR, 2023, &selected));
    CHECK(selected.year == 2023 && selected.month == 2 && selected.day == 28);
    CHECK(!memcmp(&saved, &widget.calendar, sizeof(saved)));
    CHECK(!widget.datetime.has_value);
}

/**
 * @brief Checks the dependent list boundaries and date constraint when changing year/month.
 * @return Returns nothing; also checks the single-point range and alias of the result.
 */
static void partial_range_cases(void)
{
    tkui_widget_state widget;
    tkui_datetime_field_range range;
    tkui_date date = { 2024, 8, 31 }, selected;
    int field;
    tkui_widget_state_init(&widget, NULL, NULL, TKUI_DATE_PICKER, 1);
    widget.calendar.minimum = (tkui_date){ 2023, 10, 15 };
    widget.calendar.maximum = (tkui_date){ 2025, 3, 5 };
    CHECK(tkui_core_datetime_date_field_range(&widget.calendar, date, TKUI_DATETIME_YEAR, &range));
    CHECK(range.first == 2023 && range.last == 2025 && range.selected == 2024);
    CHECK(tkui_core_datetime_date_field_select(
        &widget.calendar, date, TKUI_DATETIME_YEAR, 2023, &selected));
    CHECK(selected.year == 2023 && selected.month == 10 && selected.day == 15);
    CHECK(tkui_core_datetime_date_field_range(
        &widget.calendar, selected, TKUI_DATETIME_MONTH, &range));
    CHECK(range.first == 10 && range.last == 12 && range.selected == 10);
    CHECK(
        tkui_core_datetime_date_field_range(&widget.calendar, selected, TKUI_DATETIME_DAY, &range));
    CHECK(range.first == 15 && range.last == 31 && range.selected == 15);
    CHECK(tkui_core_datetime_date_field_select(
        &widget.calendar, date, TKUI_DATETIME_YEAR, 2025, &selected));
    CHECK(selected.year == 2025 && selected.month == 3 && selected.day == 5);
    CHECK(tkui_core_datetime_date_field_range(
        &widget.calendar, selected, TKUI_DATETIME_MONTH, &range));
    CHECK(range.first == 1 && range.last == 3 && range.selected == 3);
    date = (tkui_date){ 2025, 1, 31 };
    CHECK(tkui_core_datetime_date_field_select(
        &widget.calendar, date, TKUI_DATETIME_MONTH, 3, &selected));
    CHECK(selected.month == 3 && selected.day == 5);
    CHECK(tkui_core_datetime_date_field_select(
        &widget.calendar, date, TKUI_DATETIME_MONTH, 2, &widget.calendar.date));
    CHECK(widget.calendar.date.month == 2 && widget.calendar.date.day == 28);
    widget.calendar.minimum = selected;
    widget.calendar.maximum = selected;
    for (field = 0; field < 3; ++field)
    {
        CHECK(tkui_core_datetime_date_field_range(
            &widget.calendar, selected, (tkui_datetime_date_field)field, &range));
        CHECK(range.first == range.last && range.selected == range.first);
    }
}

/**
 * @brief Tests for failure without writing output for invalid data, ranges, and NULL.
 * @return Returns nothing; also checks INT_MIN/INT_MAX before date arithmetic.
 */
static void invalid_cases(void)
{
    tkui_widget_state widget;
    tkui_datetime_field_range range = { 11, 22, 33 }, saved = range;
    tkui_date date = { 2024, 2, 29 }, result = { 7, 8, 9 }, previous = result;
    int values[] = { INT_MIN, -1, 0, 10000, INT_MAX };
    size_t index;
    tkui_widget_state_init(&widget, NULL, NULL, TKUI_DATE_PICKER, 1);
    for (index = 0; index < sizeof(values) / sizeof(values[0]); ++index)
    {
        CHECK(!tkui_core_datetime_date_field_select(
            &widget.calendar, date, TKUI_DATETIME_YEAR, values[index], &result));
    }
    CHECK(!tkui_core_datetime_date_field_select(
        &widget.calendar, date, (tkui_datetime_date_field)99, 1, &result));
    CHECK(!tkui_core_datetime_date_field_select(NULL, date, TKUI_DATETIME_DAY, 1, &result));
    CHECK(
        !tkui_core_datetime_date_field_select(&widget.calendar, date, TKUI_DATETIME_DAY, 1, NULL));
    CHECK(!tkui_core_datetime_date_field_range(NULL, date, TKUI_DATETIME_DAY, &range));
    CHECK(!tkui_core_datetime_date_field_range(
        &widget.calendar, date, (tkui_datetime_date_field)-1, &range));
    CHECK(!tkui_core_datetime_date_field_range(&widget.calendar, date, TKUI_DATETIME_DAY, NULL));
    date.day = 30;
    CHECK(!tkui_core_datetime_date_field_range(&widget.calendar, date, TKUI_DATETIME_DAY, &range));
    CHECK(!tkui_core_datetime_date_field_select(
        &widget.calendar, date, TKUI_DATETIME_MONTH, 3, &result));
    date = (tkui_date){ 2024, 2, 29 };
    widget.calendar.minimum = (tkui_date){ 2025, 1, 1 };
    CHECK(!tkui_core_datetime_date_field_range(&widget.calendar, date, TKUI_DATETIME_DAY, &range));
    widget.calendar.minimum.year = INT_MAX;
    CHECK(!tkui_core_datetime_date_field_select(
        &widget.calendar, date, TKUI_DATETIME_MONTH, 3, &result));
    CHECK(!memcmp(&saved, &range, sizeof(saved)));
    CHECK(!memcmp(&previous, &result, sizeof(previous)));
}

/**
 * @brief Runs headless working date checks independently of the window backend.
 * @return Zero for success, one for contract breach.
 */
int main(void)
{
    full_range_cases();
    partial_range_cases();
    invalid_cases();
    return failures ? 1 : 0;
}
