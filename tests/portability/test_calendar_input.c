/** @file test_calendar_input.c @brief Calendar keyboard, ranges and result independence. */
#include <tactik/core/tkui_calendar_input.h>
#include <limits.h>
#include <stdio.h>
#include <string.h>
#include <float.h>
#include <math.h>

/** @brief A bug counter that also works in Release. */
static int failures;

/**
 * @brief Logs the violation with a line number.
 * @param valid Nonzero on success.
 * @param line Source line number.
 * @return No return value. Increments failures if the assertion fails.
 */
static void check(int valid, int line)
{
    if (!valid)
    {
        fprintf(stderr, "Calendar input: %d\n", line);
        ++failures;
    }
}

/** @brief Calculates the expression once independent of NDEBUG. */
#define CHECK(value) check(!!(value), __LINE__)

/**
 * @brief Creates an independent date for the expected results.
 * @param year Year or incorrect value for negative checks.
 * @param month A month with the same contract.
 * @param day Day with the same contract.
 * @return Date by value without resources.
 */
static tkui_date date_value(int year, int month, int day)
{
    tkui_date date = { year, month, day };
    return date;
}

/**
 * @brief Creates a model with the selected leap day and separately displayed month.
 * @return Full range model, no borrowed resources.
 */
static tkui_calendar_state fixture(void)
{
    tkui_widget_state widget;
    tkui_widget_state_init(&widget, NULL, NULL, TKUI_CALENDAR, 1);
    widget.calendar.date = date_value(2024, 2, 29);
    widget.calendar.year = 2025;
    widget.calendar.month = 4;
    return widget.calendar;
}

/**
 * @brief Checks the key and compares the date while controlling the model invariance.
 * @param state Borrowed valid model of days, not NULL.
 * @param key A semantic date picker command.
 * @param control Ctrl status.
 * @param shift Shift state.
 * @param expected The expected selected date.
 * @return Returns nothing; action must be DATE, the source model is saved byte by byte.
 */
static void expect_date(const tkui_calendar_state *state,
                        tkui_calendar_key_command key,
                        int control,
                        int shift,
                        tkui_date expected)
{
    tkui_calendar_state previous = *state;
    tkui_calendar_key_result result;
    CHECK(tkui_core_calendar_key(state, key, control, shift, date_value(2026, 11, 22), &result));
    CHECK(result.action == TKUI_CALENDAR_ACTION_DATE);
    CHECK(result.date.year == expected.year && result.date.month == expected.month &&
          result.date.day == expected.day);
    CHECK(!memcmp(state, &previous, sizeof(previous)));
}

/**
 * @brief Checks the day commands, leap shift, separate view, and both date boundaries.
 * @return Returns nothing; Home/End takes the displayed month, Page/arrows takes the accepted date.
 */
static void day_cases(void)
{
    tkui_calendar_state state = fixture();
    tkui_calendar_key_result result;
    expect_date(&state, TKUI_CALENDAR_KEY_LEFT, 0, 0, date_value(2024, 2, 28));
    expect_date(&state, TKUI_CALENDAR_KEY_RIGHT, 0, 0, date_value(2024, 3, 1));
    expect_date(&state, TKUI_CALENDAR_KEY_UP, 0, 0, date_value(2024, 2, 22));
    expect_date(&state, TKUI_CALENDAR_KEY_DOWN, 0, 0, date_value(2024, 3, 7));
    expect_date(&state, TKUI_CALENDAR_KEY_HOME, 0, 0, date_value(2025, 4, 1));
    expect_date(&state, TKUI_CALENDAR_KEY_END, 0, 0, date_value(2025, 4, 30));
    expect_date(&state, TKUI_CALENDAR_KEY_HOME, 1, 0, date_value(2026, 11, 22));
    expect_date(&state, TKUI_CALENDAR_KEY_PAGE_UP, 0, 0, date_value(2024, 1, 29));
    expect_date(&state, TKUI_CALENDAR_KEY_PAGE_DOWN, 0, 0, date_value(2024, 3, 29));
    expect_date(&state, TKUI_CALENDAR_KEY_PAGE_UP, 1, 0, date_value(2023, 2, 28));
    expect_date(&state, TKUI_CALENDAR_KEY_PAGE_DOWN, 0, 1, date_value(2025, 2, 28));
    CHECK(tkui_core_calendar_key(
        &state, TKUI_CALENDAR_KEY_ENTER, 0, 0, date_value(0, 0, 0), &result));
    CHECK(result.action == TKUI_CALENDAR_ACTION_ACTIVATE && result.date.day == 29);
    state.minimum = date_value(2024, 2, 29);
    state.maximum = state.minimum;
    state.year = 2024;
    state.month = 2;
    expect_date(&state, TKUI_CALENDAR_KEY_LEFT, 0, 0, state.minimum);
    expect_date(&state, TKUI_CALENDAR_KEY_HOME, 1, 0, state.maximum);
    expect_date(&state, TKUI_CALENDAR_KEY_END, 0, 0, state.maximum);
    state = fixture();
    state.date = date_value(1, 1, 1);
    expect_date(&state, TKUI_CALENDAR_KEY_UP, 0, 0, state.date);
    expect_date(&state, TKUI_CALENDAR_KEY_PAGE_UP, 1, 1, state.date);
    state.date = date_value(9999, 12, 31);
    expect_date(&state, TKUI_CALENDAR_KEY_DOWN, 0, 0, state.date);
    expect_date(&state, TKUI_CALENDAR_KEY_PAGE_DOWN, 1, 1, state.date);
}

/**
 * @brief Checks the focus of the partial grid, line steps, level changes and separate period confirmation.
 * @return Returns nothing; inaccessible targets return NONE without changing the model.
 */
static void picker_cases(void)
{
    tkui_calendar_state state = fixture(), previous;
    tkui_calendar_key_result result;
    tkui_date today = date_value(0, 0, 0);
    state.year = 2024;
    state.month = 6;
    state.minimum = date_value(2024, 5, 10);
    state.maximum = date_value(2024, 8, 20);
    state.date = state.minimum;
    CHECK(tkui_core_calendar_set_view(&state, TKUI_CALENDAR_MONTHS));
    previous = state;
    CHECK(tkui_core_calendar_key(&state, TKUI_CALENDAR_KEY_LEFT, 0, 0, today, &result));
    CHECK(result.action == TKUI_CALENDAR_ACTION_FOCUS && result.value == 4);
    CHECK(tkui_core_calendar_key(&state, TKUI_CALENDAR_KEY_RIGHT, 0, 0, today, &result));
    CHECK(result.action == TKUI_CALENDAR_ACTION_FOCUS && result.value == 6);
    CHECK(tkui_core_calendar_key(&state, TKUI_CALENDAR_KEY_UP, 0, 0, today, &result));
    CHECK(result.action == TKUI_CALENDAR_ACTION_NONE);
    CHECK(tkui_core_calendar_key(&state, TKUI_CALENDAR_KEY_HOME, 0, 0, today, &result));
    CHECK(result.action == TKUI_CALENDAR_ACTION_FOCUS && result.value == 4);
    CHECK(tkui_core_calendar_key(&state, TKUI_CALENDAR_KEY_END, 0, 0, today, &result));
    CHECK(result.action == TKUI_CALENDAR_ACTION_FOCUS && result.value == 7);
    CHECK(tkui_core_calendar_key(&state, TKUI_CALENDAR_KEY_PAGE_UP, 1, 1, today, &result));
    CHECK(result.action == TKUI_CALENDAR_ACTION_BROWSE && result.value == -1);
    CHECK(tkui_core_calendar_key(&state, TKUI_CALENDAR_KEY_PAGE_DOWN, 0, 0, today, &result));
    CHECK(result.action == TKUI_CALENDAR_ACTION_BROWSE && result.value == 1);
    CHECK(tkui_core_calendar_key(&state, TKUI_CALENDAR_KEY_ENTER, 0, 0, today, &result));
    CHECK(result.action == TKUI_CALENDAR_ACTION_PERIOD && result.value == 5);
    CHECK(tkui_core_calendar_key(&state, TKUI_CALENDAR_KEY_ESCAPE, 0, 0, today, &result));
    CHECK(result.action == TKUI_CALENDAR_ACTION_VIEW && result.value == TKUI_CALENDAR_DAYS);
    CHECK(tkui_core_calendar_key(&state, TKUI_CALENDAR_KEY_UP, 1, 0, today, &result));
    CHECK(result.action == TKUI_CALENDAR_ACTION_VIEW && result.value == TKUI_CALENDAR_YEARS);
    CHECK(!memcmp(&state, &previous, sizeof(state)));
    state.view = TKUI_CALENDAR_YEARS;
    CHECK(tkui_core_calendar_key(&state, TKUI_CALENDAR_KEY_UP, 1, 0, today, &result));
    CHECK(result.action == TKUI_CALENDAR_ACTION_NONE);
    state.view = TKUI_CALENDAR_DAYS;
    CHECK(tkui_core_calendar_key(&state, TKUI_CALENDAR_KEY_DOWN, 1, 0, today, &result));
    CHECK(result.action == TKUI_CALENDAR_ACTION_NONE);
    state.view = TKUI_CALENDAR_MONTHS;
    state.picker_index = INT_MAX;
    CHECK(tkui_core_calendar_key(&state, TKUI_CALENDAR_KEY_RIGHT, 0, 0, today, &result));
    CHECK(result.action == TKUI_CALENDAR_ACTION_NONE);
    state.picker_index = INT_MIN;
    CHECK(tkui_core_calendar_key(&state, TKUI_CALENDAR_KEY_LEFT, 0, 0, today, &result));
    CHECK(result.action == TKUI_CALENDAR_ACTION_NONE);
}

/**
 * @brief Checks the failure and saving of the output buffer for invalid arguments and Escape days.
 * @return Returns nothing; system clock and keyboard status are not read.
 */
static void invalid_cases(void)
{
    tkui_calendar_state state = fixture();
    tkui_calendar_key_result result, previous;
    tkui_date today = date_value(0, 0, 0);
    memset(&result, 0x5a, sizeof(result));
    previous = result;
    CHECK(!tkui_core_calendar_key(NULL, TKUI_CALENDAR_KEY_HOME, 0, 0, today, &result));
    CHECK(!tkui_core_calendar_key(&state, TKUI_CALENDAR_KEY_HOME, 0, 0, today, NULL));
    CHECK(
        !tkui_core_calendar_key(&state, (tkui_calendar_key_command)INT_MAX, 0, 0, today, &result));
    CHECK(!tkui_core_calendar_key(&state, TKUI_CALENDAR_KEY_ESCAPE, 0, 0, today, &result));
    CHECK(!tkui_core_calendar_key(&state, TKUI_CALENDAR_KEY_HOME, 1, 0, today, &result));
    state.date.day = 31;
    CHECK(!tkui_core_calendar_key(&state, TKUI_CALENDAR_KEY_LEFT, 0, 0, today, &result));
    state = fixture();
    state.month = INT_MAX;
    CHECK(!tkui_core_calendar_key(&state, TKUI_CALENDAR_KEY_LEFT, 0, 0, today, &result));
    CHECK(!memcmp(&result, &previous, sizeof(result)));
}

/**
 * @brief Checks the general plane of the wheel on all levels, edges and infinite arguments.
 * @return Returns nothing; the plan preserves the base model and failback outputs.
 */
static void wheel_cases(void)
{
    tkui_calendar_state state = fixture(), previous;
    double remainder = 0;
    int pages = 0, view;
    CHECK(tkui_core_calendar_wheel(&state, 0, -0.25, &pages, &remainder));
    CHECK(pages == 0 && remainder == 0.25);
    CHECK(tkui_core_calendar_wheel(&state, remainder, -0.75, &pages, &remainder));
    CHECK(pages == 1 && remainder == 0);
    for (view = TKUI_CALENDAR_DAYS; view <= TKUI_CALENDAR_YEARS; ++view)
    {
        CHECK(tkui_core_calendar_set_view(&state, (tkui_calendar_view)view));
        previous = state;
        CHECK(tkui_core_calendar_wheel(&state, 0, -FLT_MAX, &pages, &remainder));
        CHECK(pages > 0 && !remainder);
        CHECK(tkui_core_calendar_can_browse(&state, pages));
        CHECK(!tkui_core_calendar_can_browse(&state, pages + 1));
        CHECK(tkui_core_calendar_wheel(&state, 0, FLT_MAX, &pages, &remainder));
        CHECK(pages < 0 && !remainder);
        CHECK(tkui_core_calendar_can_browse(&state, pages));
        CHECK(!tkui_core_calendar_can_browse(&state, pages - 1));
        CHECK(!memcmp(&state, &previous, sizeof(state)));
    }
    pages = 17;
    remainder = 0.5;
    CHECK(!tkui_core_calendar_wheel(NULL, 0, 1, &pages, &remainder));
    CHECK(!tkui_core_calendar_wheel(&state, 0, 1, NULL, &remainder));
    CHECK(!tkui_core_calendar_wheel(&state, 0, 1, &pages, NULL));
    CHECK(!tkui_core_calendar_wheel(&state, NAN, 1, &pages, &remainder));
    CHECK(!tkui_core_calendar_wheel(&state, 1, 1, &pages, &remainder));
    CHECK(!tkui_core_calendar_wheel(&state, -1, 1, &pages, &remainder));
    CHECK(!tkui_core_calendar_wheel(&state, 0, NAN, &pages, &remainder));
    CHECK(!tkui_core_calendar_wheel(&state, 0, INFINITY, &pages, &remainder));
    CHECK(!tkui_core_calendar_wheel(&state, 0, -INFINITY, &pages, &remainder));
    CHECK(!tkui_core_calendar_wheel(&state, 0, 0, &pages, &remainder));
    CHECK(pages == 17 && remainder == 0.5);
    state = fixture();
    CHECK(tkui_core_calendar_set_range(&state, &state.date, &state.date));
    CHECK(tkui_core_calendar_wheel(&state, 0.5, -1, &pages, &remainder));
    CHECK(!pages && !remainder);
}

/**
 * @brief Runs headless testing of common keyboard and wheel schedulers Calendar.
 * @return Zero for all checks successful, one for violations.
 */
int main(void)
{
    day_cases();
    picker_cases();
    invalid_cases();
    wheel_cases();
    return failures ? 1 : 0;
}
