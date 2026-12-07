/** @file test_calendar_model.c @brief Range boundaries, periods and projections of Calendar cells. */
#include <tactik/core/tkui_calendar_model.h>
#include <tactik/core/tkui_date.h>
#include <limits.h>
#include <stdio.h>
#include <string.h>

/** @brief The number of violations independent of NDEBUG. */
static int failures;

/**
 * @brief Logs the violation with the source line number.
 * @param valid Nonzero on success.
 * @param line Source line number of the check.
 * @return No return value. Increments failures if the assertion fails.
 */
static void check(int valid, int line)
{
    if (!valid)
    {
        fprintf(stderr, "Calendar model: %d\n", line);
        ++failures;
    }
}

/** @brief Calculates the check expression once, including in Release. */
#define CHECK(value) check(!!(value), __LINE__)

/**
 * @brief Creates a date for individual fields without dependence on the transformation being checked.
 * @param year Year, including incorrect values for negative checks.
 * @param month A month with the same contract.
 * @param day Day with the same contract.
 * @return Date by value; no resources allocated.
 */
static tkui_date date_value(int year, int month, int day)
{
    tkui_date date = { year, month, day };
    return date;
}

/**
 * @brief Gets the model from the current common initializer without OS resources.
 * @return Independent model with full range 0001..9999 and valid display month.
 */
static tkui_calendar_state fixture(void)
{
    tkui_widget_state widget;
    tkui_widget_state_init(&widget, NULL, NULL, TKUI_CALENDAR, 1);
    return widget.calendar;
}

/**
 * @brief Checks single-point and partial monthly/annual ranges without changing the state.
 * @return Returns nothing; each period is available if there is at least one allowed date.
 */
static void range_cases(void)
{
    tkui_calendar_state state = fixture();
    tkui_calendar_state previous;
    int mode;
    state.year = 2024;
    state.month = 2;
    state.minimum = date_value(2024, 2, 29);
    state.maximum = state.minimum;
    CHECK(tkui_core_calendar_selectable(&state, state.minimum));
    CHECK(!tkui_core_calendar_selectable(&state, date_value(2024, 2, 28)));
    CHECK(!tkui_core_calendar_selectable(&state, date_value(2024, 3, 1)));
    CHECK(tkui_core_calendar_month_available(&state, 2024, 2));
    CHECK(!tkui_core_calendar_month_available(&state, 2024, 1));
    CHECK(!tkui_core_calendar_month_available(&state, 2024, 3));
    CHECK(tkui_core_calendar_year_available(&state, 2024));
    CHECK(!tkui_core_calendar_year_available(&state, 2023));
    CHECK(!tkui_core_calendar_year_available(&state, 2025));
    for (mode = TKUI_CALENDAR_DAYS; mode <= TKUI_CALENDAR_YEARS; ++mode)
    {
        state.view = (tkui_calendar_view)mode;
        previous = state;
        CHECK(tkui_core_calendar_can_browse(&state, 0));
        CHECK(!tkui_core_calendar_can_browse(&state, -1));
        CHECK(!tkui_core_calendar_can_browse(&state, 1));
        CHECK(!tkui_core_calendar_can_browse(&state, INT_MIN));
        CHECK(!tkui_core_calendar_can_browse(&state, INT_MAX));
        CHECK(!memcmp(&state, &previous, sizeof(state)));
    }
    state.minimum = date_value(2023, 12, 31);
    state.maximum = date_value(2024, 1, 1);
    CHECK(tkui_core_calendar_month_available(&state, 2023, 12));
    CHECK(tkui_core_calendar_month_available(&state, 2024, 1));
    CHECK(!tkui_core_calendar_month_available(&state, 2024, 2));
    CHECK(tkui_core_calendar_year_available(&state, 2023));
    CHECK(tkui_core_calendar_year_available(&state, 2024));
}

/**
 * @brief Checks all beginnings of months and all seven possible first days of the week.
 * @return Returns nothing; the boundaries 0001/9999 and the divisor 2024 additionally check 42 cells.
 */
static void grid_cases(void)
{
    tkui_calendar_state state = fixture();
    int year, month, weekday;
    for (year = 1; year <= 9999; ++year)
    {
        state.year = year;
        for (month = 1; month <= 12; ++month)
        {
            int ordinal = tkui_core_date_ordinal(date_value(year, month, 1));
            state.month = month;
            for (weekday = 0; weekday < 7; ++weekday)
            {
                int first = 0;
                CHECK(tkui_core_calendar_grid_first(&state, weekday, &first));
                CHECK(first <= ordinal && ordinal < first + 7);
                CHECK((first + 6) % 7 == weekday);
                if (year == 1 || year == 9999 || year == 2024)
                {
                    int index;
                    for (index = 0; index < 42; ++index)
                    {
                        tkui_date date = date_value(2001, 1, 1);
                        int expected = first + index;
                        int valid = tkui_core_calendar_cell_date(&state, weekday, index, &date);
                        if (expected >= 1 && expected <= TKUI_CORE_DATE_LAST_ORDINAL)
                        {
                            CHECK(valid && tkui_core_date_ordinal(date) == expected);
                        }
                        else
                        {
                            CHECK(!valid && date.year == 2001 && date.month == 1 && date.day == 1);
                        }
                    }
                }
            }
        }
    }
}

/**
 * @brief Checks for adjacent years, index normalization, and unavailable display period.
 * @return Returns nothing; if no targets are given, the source index is retained.
 */
static void picker_cases(void)
{
    tkui_calendar_state state = fixture();
    tkui_date date = date_value(2001, 1, 1);
    int index;
    state.year = 2024;
    state.view = TKUI_CALENDAR_MONTHS;
    state.minimum = date_value(2024, 3, 15);
    state.maximum = date_value(2024, 5, 3);
    for (index = 0; index < 12; ++index)
    {
        CHECK(tkui_core_calendar_picker_item(&state, index, &date));
        CHECK(date.year == 2024 && date.month == index + 1 && date.day == 1);
        CHECK(tkui_core_calendar_picker_selectable(&state, index) == (index >= 2 && index <= 4));
    }
    state.picker_index = INT_MIN;
    CHECK(tkui_core_calendar_normalize_picker(&state) && state.picker_index == 2);
    state.picker_index = INT_MAX;
    CHECK(tkui_core_calendar_normalize_picker(&state) && state.picker_index == 4);
    state.picker_index = 3;
    CHECK(tkui_core_calendar_normalize_picker(&state) && state.picker_index == 3);
    state.year = 2025;
    state.picker_index = INT_MIN;
    CHECK(!tkui_core_calendar_normalize_picker(&state) && state.picker_index == INT_MIN);
    state = fixture();
    state.view = TKUI_CALENDAR_YEARS;
    CHECK(!tkui_core_calendar_picker_item(&state, 0, &date));
    CHECK(!tkui_core_calendar_picker_item(&state, 1, &date));
    CHECK(tkui_core_calendar_picker_item(&state, 2, &date) && date.year == 1);
    state.picker_index = INT_MIN;
    CHECK(tkui_core_calendar_normalize_picker(&state) && state.picker_index == 2);
    state.year = 9999;
    state.minimum = date_value(9999, 1, 1);
    state.picker_index = INT_MAX;
    CHECK(tkui_core_calendar_normalize_picker(&state) && state.picker_index == 10);
    CHECK(!tkui_core_calendar_picker_item(&state, 11, &date));
    state.year = 2024;
    state.minimum = date_value(1, 1, 1);
    CHECK(tkui_core_calendar_picker_item(&state, 0, &date) && date.year == 2019);
    CHECK(tkui_core_calendar_picker_item(&state, 11, &date) && date.year == 2030);
}

/**
 * @brief Checks for end pages and incorrect patterns/outputs without overflow or writing the result.
 * @return Returns nothing; invalid ranges do not allow selection and browse.
 */
static void boundary_cases(void)
{
    tkui_calendar_state state = fixture();
    tkui_date date = date_value(2001, 1, 1), previous = date;
    int first = 123;
    CHECK(!tkui_core_calendar_can_browse(&state, -1));
    CHECK(tkui_core_calendar_can_browse(&state, 119987));
    CHECK(!tkui_core_calendar_can_browse(&state, 119988));
    state.year = 9999;
    state.month = 12;
    CHECK(tkui_core_calendar_can_browse(&state, -119987));
    CHECK(!tkui_core_calendar_can_browse(&state, -119988));
    state.view = TKUI_CALENDAR_MONTHS;
    CHECK(tkui_core_calendar_can_browse(&state, -9998));
    CHECK(!tkui_core_calendar_can_browse(&state, -9999));
    state.view = TKUI_CALENDAR_YEARS;
    CHECK(tkui_core_calendar_can_browse(&state, -999));
    CHECK(!tkui_core_calendar_can_browse(&state, -1000));
    CHECK(!tkui_core_calendar_grid_first(NULL, 0, &first));
    CHECK(!tkui_core_calendar_grid_first(&state, -1, &first));
    CHECK(!tkui_core_calendar_grid_first(&state, 7, &first));
    CHECK(!tkui_core_calendar_grid_first(&state, 0, NULL));
    CHECK(first == 123);
    CHECK(!tkui_core_calendar_cell_date(&state, 0, -1, &date));
    CHECK(!tkui_core_calendar_cell_date(&state, 0, 42, &date));
    CHECK(!tkui_core_calendar_cell_date(&state, 0, 0, NULL));
    CHECK(!tkui_core_calendar_picker_item(&state, -1, &date));
    CHECK(!tkui_core_calendar_picker_item(&state, 12, &date));
    CHECK(!tkui_core_calendar_picker_item(NULL, 0, &date));
    CHECK(!tkui_core_calendar_picker_item(&state, 0, NULL));
    CHECK(!memcmp(&date, &previous, sizeof(date)));
    CHECK(!tkui_core_calendar_selectable(NULL, date));
    CHECK(!tkui_core_calendar_month_available(NULL, 2024, 1));
    CHECK(!tkui_core_calendar_month_available(&state, INT_MAX, INT_MIN));
    CHECK(!tkui_core_calendar_year_available(&state, INT_MAX));
    CHECK(!tkui_core_calendar_year_available(NULL, 2024));
    CHECK(!tkui_core_calendar_normalize_picker(NULL));
    CHECK(!tkui_core_calendar_can_browse(NULL, 0));
    state.minimum = state.maximum;
    state.maximum = date_value(1, 1, 1);
    CHECK(!tkui_core_calendar_selectable(&state, date));
    CHECK(!tkui_core_calendar_can_browse(&state, 0));
    state = fixture();
    state.year = INT_MAX;
    CHECK(!tkui_core_calendar_grid_first(&state, 0, &first) && first == 123);
    CHECK(!tkui_core_calendar_picker_item(&state, 0, &date));
    CHECK(!tkui_core_calendar_can_browse(&state, INT_MIN));
}

/**
 * @brief Checks for level transitions, decade edges and retention of accepted date/gestures.
 * @return Returns nothing; unavailable transitions preserve the model entirely.
 */
static void transition_cases(void)
{
    tkui_calendar_state state = fixture(), previous;
    int year, view, direction;
    state.date = date_value(2024, 2, 29);
    state.year = 2024;
    state.month = 2;
    state.wheel = 37;
    state.hover = 17;
    state.pressed = 19;
    CHECK(tkui_core_calendar_set_view(&state, TKUI_CALENDAR_MONTHS));
    CHECK(state.picker_index == 1 && state.wheel == 0);
    state.wheel = 37;
    CHECK(tkui_core_calendar_set_view(&state, TKUI_CALENDAR_MONTHS) && state.wheel == 37);
    CHECK(tkui_core_calendar_choose_period(&state, 11));
    CHECK(state.view == TKUI_CALENDAR_DAYS && state.year == 2024 && state.month == 12);
    CHECK(state.date.month == 2 && state.date.day == 29 && state.wheel == 0);
    CHECK(state.hover == 17 && state.pressed == 19);
    CHECK(tkui_core_calendar_set_view(&state, TKUI_CALENDAR_YEARS));
    CHECK(state.picker_index == 5);
    CHECK(tkui_core_calendar_choose_period(&state, 0));
    CHECK(state.year == 2019 && state.month == 12 && state.view == TKUI_CALENDAR_MONTHS);
    CHECK(state.picker_index == 11);
    state.minimum = date_value(2023, 5, 12);
    state.maximum = date_value(2025, 8, 3);
    state.year = 2024;
    state.month = 2;
    state.view = TKUI_CALENDAR_YEARS;
    CHECK(tkui_core_calendar_choose_period(&state, 4));
    CHECK(state.year == 2023 && state.month == 5 && state.picker_index == 4);
    previous = state;
    CHECK(!tkui_core_calendar_choose_period(&state, 0));
    CHECK(!memcmp(&state, &previous, sizeof(state)));
    CHECK(tkui_core_calendar_browse(&state, 2));
    CHECK(state.year == 2025 && state.month == 5);
    previous = state;
    CHECK(!tkui_core_calendar_browse(&state, INT_MAX));
    CHECK(!tkui_core_calendar_browse(&state, INT_MIN));
    CHECK(!tkui_core_calendar_choose_period(&state, 12));
    CHECK(!tkui_core_calendar_set_view(&state, (tkui_calendar_view)-1));
    CHECK(!memcmp(&state, &previous, sizeof(state)));
    CHECK(!tkui_core_calendar_browse(NULL, 0));
    CHECK(!tkui_core_calendar_choose_period(NULL, 0));
    CHECK(!tkui_core_calendar_initialize_picker(NULL));
    CHECK(!tkui_core_calendar_set_view(NULL, TKUI_CALENDAR_DAYS));

    /* Each year is checked on both adjacent pages of all three levels. */
    for (year = 1; year <= 9999; ++year)
    {
        for (view = TKUI_CALENDAR_DAYS; view <= TKUI_CALENDAR_YEARS; ++view)
        {
            for (direction = -1; direction <= 1; direction += 2)
            {
                int allowed, target;
                state = fixture();
                state.year = year;
                state.month = direction < 0 ? 1 : 12;
                state.view = (tkui_calendar_view)view;
                state.date = date_value(2000, 2, 29);
                state.wheel = 99;
                state.hover = 17;
                state.pressed = 19;
                previous = state;
                allowed = tkui_core_calendar_can_browse(&state, direction);
                CHECK(tkui_core_calendar_browse(&state, direction) == allowed);
                if (!allowed)
                {
                    CHECK(!memcmp(&state, &previous, sizeof(state)));
                    continue;
                }
                target = year + direction * (view == TKUI_CALENDAR_YEARS ? 10 : 1);
                if (target < 1)
                {
                    target = 1;
                }
                if (target > 9999)
                {
                    target = 9999;
                }
                CHECK(state.year == target);
                CHECK(state.month ==
                      (view == TKUI_CALENDAR_DAYS ? (direction < 0 ? 12 : 1) : previous.month));
                CHECK(tkui_core_calendar_month_available(&state, state.year, state.month));
                CHECK(!memcmp(&state.date, &previous.date, sizeof(state.date)));
                CHECK(state.wheel == 99 && state.hover == 17 && state.pressed == 19);
                if (view != TKUI_CALENDAR_DAYS)
                {
                    CHECK(tkui_core_calendar_picker_selectable(&state, state.picker_index));
                }
            }
        }
    }
}

/**
 * @brief Checks for date, view, and range changes, including border aliases and no-write failures.
 * @return Returns nothing; selection and preview are independently checked, gestures are preserved.
 */
static void mutation_cases(void)
{
    tkui_calendar_state state = fixture(), previous;
    tkui_date minimum = date_value(2024, 2, 10), maximum = date_value(2024, 3, 5);
    CHECK(tkui_core_calendar_set_date(&state, date_value(2024, 2, 29)));
    state.hover = 17;
    state.pressed = 19;
    state.wheel = 75;
    CHECK(tkui_core_calendar_set_displayed_month(&state, 2025, 12));
    CHECK(state.date.year == 2024 && state.date.day == 29);
    CHECK(state.year == 2025 && state.month == 12 && state.picker_index == 11);
    CHECK(tkui_core_calendar_set_range(&state, &minimum, &maximum));
    CHECK(state.year == 2024 && state.month == 2 && state.date.day == 29);
    CHECK(state.hover == 17 && state.pressed == 19 && state.wheel == 75);
    previous = state;
    CHECK(!tkui_core_calendar_set_date(&state, date_value(2024, 2, 30)));
    CHECK(!tkui_core_calendar_set_date(&state, date_value(2024, 2, 9)));
    CHECK(!tkui_core_calendar_set_displayed_month(&state, INT_MAX, INT_MIN));
    CHECK(!tkui_core_calendar_set_displayed_month(&state, 2024, 4));
    CHECK(!tkui_core_calendar_set_range(&state, &maximum, &minimum));
    CHECK(!memcmp(&state, &previous, sizeof(state)));
    CHECK(tkui_core_calendar_set_view(&state, TKUI_CALENDAR_MONTHS));
    CHECK(tkui_core_calendar_set_displayed_month(&state, 2024, 3));
    CHECK(state.view == TKUI_CALENDAR_DAYS && state.date.month == 2);
    CHECK(tkui_core_calendar_set_range(&state, &state.maximum, &state.maximum));
    CHECK(state.date.month == 3 && state.date.day == 5);
    CHECK(state.minimum.day == 5 && state.maximum.day == 5);
    CHECK(tkui_core_calendar_set_range(&state, NULL, NULL));
    CHECK(state.minimum.year == 1 && state.maximum.year == 9999);
    CHECK(!tkui_core_calendar_set_date(NULL, minimum));
    CHECK(!tkui_core_calendar_set_displayed_month(NULL, 2024, 2));
    CHECK(!tkui_core_calendar_set_range(NULL, NULL, NULL));
}

/**
 * @brief Runs headless checks of projections, transitions and Calendar changes without the OS clock.
 * @return Zero if all checks are successful, one if there is a violation.
 */
int main(void)
{
    range_cases();
    grid_cases();
    picker_cases();
    boundary_cases();
    transition_cases();
    mutation_cases();
    return failures ? 1 : 0;
}
