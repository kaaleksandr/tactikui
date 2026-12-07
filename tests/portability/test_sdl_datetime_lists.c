/** @file test_sdl_datetime_lists.c @brief Work list pickers, UTF-8, hidden fields and OOM. */
#include "../../src/platform/tkui_sdl_datetime_lists.h"
#include "../tkui_test_hooks.h"
#include <tactik/tkui_unicode.h>
#include <limits.h>
#include <stdio.h>
#include <string.h>

/** @brief The number of violations independent of NDEBUG. */
static int failures;

/**
 * @brief Logs a contract violation with a line number.
 * @param valid A non-zero value indicates a successful test.
 * @param line The line number of the test source.
 * @return No return value. Increments failures if the assertion fails.
 */
static void check(int valid, int line)
{
    if (!valid)
    {
        fprintf(stderr, "Datetime lists: %d\n", line);
        ++failures;
    }
}

/** @brief Checks the expression exactly once, including Release. */
#define CHECK(value) check(!!(value), __LINE__)

/**
 * @brief Prepares reproducible working values and a short range of years.
 * @param widget Required output of the general model with date and time settings.
 * @param kind DATE_PICKER or TIME_PICKER for the snapshot being created.
 * @param name Borrowed the set locale name or NULL for system.
 * @return Parameters borrow widget/name before returning create; working date/time is copied.
 */
static tkui_sdl_datetime_lists_options options(tkui_widget_state *widget,
                                               tkui_widget_kind kind,
                                               const char *name)
{
    tkui_sdl_datetime_lists_options config = { 0 };
    tkui_widget_state_init(widget, NULL, NULL, kind, 1);
    widget->calendar.minimum = (tkui_date){ 2023, 1, 1 };
    widget->calendar.maximum = (tkui_date){ 2025, 12, 31 };
    widget->datetime.clock = TKUI_CLOCK_12_HOUR;
    widget->datetime.minute_increment = 15;
    config.calendar = &widget->calendar;
    config.datetime = &widget->datetime;
    config.kind = kind;
    config.date = (tkui_date){ 2024, 2, 29 };
    config.time = (tkui_time){ 23, 47 };
    config.locale = name;
    return config;
}

/**
 * @brief Checks for indexes, UTF-8 captions and the absence of user data in all lists.
 * @param lists A live snapshot of three non-empty lists, not NULL.
 * @return Returns nothing; hidden fields are checked on the same basis as visible ones.
 */
static void check_models(const tkui_sdl_datetime_lists *lists)
{
    int field;
    CHECK(lists->count >= 1 && lists->count <= 3);
    for (field = 0; field < 3; ++field)
    {
        const tkui_combo_model *model = &lists->fields[field];
        int index;
        CHECK(model->count > 0 && lists->step[field] >= 1);
        CHECK(lists->selected[field] >= 0 && lists->selected[field] < model->count);
        for (index = 0; index < model->count; ++index)
        {
            CHECK(model->items[index].text && *model->items[index].text);
            CHECK(tkui_utf8_validate(model->items[index].text));
            CHECK(!model->items[index].data);
        }
    }
}

/**
 * @brief Checks all masks, locale order, and inclusive dependent date ranges.
 * @param name Borrowed available locale, not NULL.
 * @return Returns nothing; the working selection does not confirm the input model.
 */
static void date_cases(const char *name)
{
    static const int orders[3][3] = { { 1, 2, 0 }, { 2, 1, 0 }, { 0, 1, 2 } };
    static const unsigned masks[3] = { TKUI_DATE_FIELD_YEAR,
                                       TKUI_DATE_FIELD_MONTH,
                                       TKUI_DATE_FIELD_DAY };
    tkui_widget_state widget;
    tkui_sdl_datetime_lists_options config = options(&widget, TKUI_DATE_PICKER, name);
    tkui_sdl_datetime_lists *lists = NULL;
    tkui_widget_state saved;
    unsigned mask;
    for (mask = 1; mask <= TKUI_DATE_FIELD_ALL; ++mask)
    {
        int index, visible = 0;
        tkui_datetime_date_order order;
        widget.datetime.date_fields = mask;
        saved = widget;
        CHECK(tkui_sdl_datetime_lists_create(&config, &lists) == TKUI_OK);
        if (!lists)
        {
            continue;
        }
        check_models(lists);
        order = tkui_calendar_locale_date_order(lists->locale);
        for (index = 0; index < 3; ++index)
        {
            int field = orders[order][index];
            if (mask & masks[field])
            {
                CHECK(lists->order[visible++] == field);
            }
        }
        CHECK(lists->count == visible);
        CHECK(lists->fields[0].count == 3 && lists->selected[0] == 1);
        CHECK(lists->fields[1].count == 12 && lists->selected[1] == 1);
        CHECK(lists->fields[2].count == 29 && lists->selected[2] == 28);
        CHECK(!strcmp(lists->fields[0].items[1].text, "2024"));
        CHECK(!strcmp(lists->fields[2].items[0].text, "01"));
        CHECK(!strcmp(lists->fields[1].items[1].text,
                      tkui_calendar_locale_month(lists->locale, 2, 0)));
        CHECK(!memcmp(&saved, &widget, sizeof(saved)));
        tkui_sdl_datetime_lists_destroy(lists);
    }
    widget.datetime.date_fields = TKUI_DATE_FIELD_ALL;
    widget.calendar.minimum = (tkui_date){ 2024, 2, 20 };
    widget.calendar.maximum = (tkui_date){ 2024, 3, 10 };
    CHECK(tkui_sdl_datetime_lists_create(&config, &lists) == TKUI_OK);
    if (lists)
    {
        CHECK(lists->fields[0].count == 1 && lists->first[0] == 2024);
        CHECK(lists->fields[1].count == 2 && lists->first[1] == 2);
        CHECK(lists->fields[2].count == 10 && lists->first[2] == 20);
        CHECK(lists->selected[2] == 9);
        tkui_sdl_datetime_lists_destroy(lists);
    }
    CHECK(tkui_core_datetime_date_field_select(
        &widget.calendar, config.date, TKUI_DATETIME_MONTH, 3, &config.date));
    CHECK(config.date.month == 3 && config.date.day == 10);
    CHECK(tkui_sdl_datetime_lists_create(&config, &lists) == TKUI_OK);
    if (lists)
    {
        CHECK(lists->fields[2].count == 10 && lists->first[2] == 1);
        CHECK(lists->selected[2] == 9);
        tkui_sdl_datetime_lists_destroy(lists);
    }
    /* The extreme range requires all years, including captions with leading zeros. */
    widget.calendar.minimum = (tkui_date){ 1, 1, 1 };
    widget.calendar.maximum = (tkui_date){ 9999, 12, 31 };
    config.date = widget.calendar.maximum;
    CHECK(tkui_sdl_datetime_lists_create(&config, &lists) == TKUI_OK);
    if (lists)
    {
        check_models(lists);
        CHECK(lists->fields[0].count == 9999 && lists->selected[0] == 9998);
        CHECK(!strcmp(lists->fields[0].items[0].text, "0001"));
        CHECK(!strcmp(lists->fields[0].items[9998].text, "9999"));
        tkui_sdl_datetime_lists_destroy(lists);
    }
}

/**
 * @brief Checks all minute steps, both time formats, and independent period notations.
 * @param name Borrowed available locale, not NULL.
 * @return Returns nothing; midnight, noon, and last hour preserve local semantics.
 */
static void time_cases(const char *name)
{
    tkui_widget_state widget;
    tkui_sdl_datetime_lists_options config = options(&widget, TKUI_TIME_PICKER, name);
    int clock, increment, hour;
    for (clock = TKUI_CLOCK_12_HOUR; clock <= TKUI_CLOCK_24_HOUR; ++clock)
    {
        widget.datetime.clock = (tkui_clock_format)clock;
        for (increment = 1; increment <= 59; ++increment)
        {
            widget.datetime.minute_increment = increment;
            for (hour = 0; hour <= 23; hour += hour == 0 ? 12 : 11)
            {
                tkui_sdl_datetime_lists *lists = NULL;
                int selected_hour;
                config.time = (tkui_time){ hour, 59 };
                CHECK(tkui_sdl_datetime_lists_create(&config, &lists) == TKUI_OK);
                if (!lists)
                {
                    continue;
                }
                check_models(lists);
                selected_hour = lists->first[0] + lists->selected[0] * lists->step[0];
                CHECK(lists->fields[1].count == 59 / increment + 1);
                CHECK(lists->selected[1] == 59 / increment && lists->step[1] == increment);
                CHECK(lists->time.minute == 59 - 59 % increment);
                CHECK(lists->selected[2] == hour / 12 && lists->fields[2].count == 2);
                CHECK(!strcmp(lists->fields[2].items[hour / 12].text,
                              tkui_calendar_locale_period(lists->locale, hour / 12)));
                CHECK(lists->fields[0].count == (clock == TKUI_CLOCK_12_HOUR ? 12 : 24));
                CHECK(selected_hour ==
                      (clock == TKUI_CLOCK_12_HOUR ? (hour % 12 ? hour % 12 : 12) : hour));
                CHECK(lists->count == (clock == TKUI_CLOCK_12_HOUR ? 3 : 2));
                CHECK(lists->order[0] == 0 && lists->order[1] == 1);
                CHECK(!strcmp(lists->fields[1].items[0].text, "00"));
                tkui_sdl_datetime_lists_destroy(lists);
            }
        }
    }
}

/**
 * @brief Checks ownership of locale and strings after changing all caller inputs.
 * @param name Borrowing available locale name up to 127 bytes, not NULL.
 * @return Returns nothing; the previously obtained image remains readable.
 */
static void ownership_cases(const char *name)
{
    tkui_widget_state widget;
    tkui_sdl_datetime_lists_options config = options(&widget, TKUI_DATE_PICKER, name);
    tkui_sdl_datetime_lists *lists = NULL;
    char copied_name[128];
    snprintf(copied_name, sizeof(copied_name), "%s", name);
    config.locale = copied_name;
    widget.calendar.date = config.date;
    widget.datetime.time = config.time;
    /* Input models can contain the same values as those passed on by working copies. */
    config.date = widget.calendar.date;
    config.time = widget.datetime.time;
    CHECK(tkui_sdl_datetime_lists_create(&config, &lists) == TKUI_OK);
    memset(copied_name, 0x5a, sizeof(copied_name));
    memset(&widget, 0, sizeof(widget));
    memset(&config, 0, sizeof(config));
    if (lists)
    {
        check_models(lists);
        CHECK(lists->date.year == 2024 && lists->date.month == 2 && lists->date.day == 29);
        CHECK(!strcmp(lists->fields[1].items[1].text,
                      tkui_calendar_locale_month(lists->locale, 2, 0)));
        tkui_sdl_datetime_lists_destroy(lists);
    }
}

/**
 * @brief Picks each own failure of creating both types with live block control.
 * @param name Borrowed available locale, not NULL.
 * @return Returns nothing; the old snapshot and inputs remain unchanged with each OOM.
 */
static void allocation_cases(const char *name)
{
    tkui_widget_kind kinds[2] = { TKUI_DATE_PICKER, TKUI_TIME_PICKER };
    int kind;
    for (kind = 0; kind < 2; ++kind)
    {
        tkui_widget_state widget, saved;
        tkui_sdl_datetime_lists_options config = options(&widget, kinds[kind], name);
        tkui_sdl_datetime_lists *previous = NULL;
        size_t baseline, budget;
        int succeeded = 0;
        CHECK(tkui_sdl_datetime_lists_create(&config, &previous) == TKUI_OK);
        if (!previous)
        {
            continue;
        }
        saved = widget;
        baseline = tkui_test_live_allocations();
        for (budget = 0; budget < 512; ++budget)
        {
            tkui_sdl_datetime_lists *candidate = previous;
            tkui_status status;
            tkui_test_fail_allocations_after(budget);
            status = tkui_sdl_datetime_lists_create(&config, &candidate);
            tkui_test_reset_allocations();
            CHECK(!memcmp(&saved, &widget, sizeof(saved)));
            if (status == TKUI_OK)
            {
                CHECK(candidate && candidate != previous);
                tkui_sdl_datetime_lists_destroy(candidate);
                succeeded = 1;
            }
            else
            {
                CHECK(status == TKUI_ERROR_MEMORY && !candidate);
            }
            CHECK(tkui_test_live_allocations() == baseline);
            check_models(previous);
            if (succeeded)
            {
                break;
            }
        }
        CHECK(succeeded);
        tkui_sdl_datetime_lists_destroy(previous);
    }
}

/**
 * @brief Checks for NULL, incorrect types/masks/range, and extreme parts of working values.
 * @param name Borrowed available locale, not NULL.
 * @return Nothing is returned; failure reset the output and leaves no blocks of its own.
 */
static void invalid_cases(const char *name)
{
    tkui_widget_state widget;
    tkui_sdl_datetime_lists_options config = options(&widget, TKUI_DATE_PICKER, name);
    tkui_sdl_datetime_lists *lists = NULL;
    int values[] = { INT_MIN, -1, 0, 10000, INT_MAX };
    size_t index, baseline = tkui_test_live_allocations();
    CHECK(tkui_sdl_datetime_lists_create(NULL, &lists) == TKUI_ERROR_ARGUMENT && !lists);
    CHECK(tkui_sdl_datetime_lists_create(&config, NULL) == TKUI_ERROR_ARGUMENT);
    config.calendar = NULL;
    CHECK(tkui_sdl_datetime_lists_create(&config, &lists) == TKUI_ERROR_ARGUMENT && !lists);
    config.calendar = &widget.calendar;
    config.datetime = NULL;
    CHECK(tkui_sdl_datetime_lists_create(&config, &lists) == TKUI_ERROR_ARGUMENT && !lists);
    config.datetime = &widget.datetime;
    config.kind = TKUI_CALENDAR_DATE_PICKER;
    CHECK(tkui_sdl_datetime_lists_create(&config, &lists) == TKUI_ERROR_ARGUMENT && !lists);
    config.kind = TKUI_DATE_PICKER;
    widget.datetime.date_fields = 0;
    CHECK(tkui_sdl_datetime_lists_create(&config, &lists) == TKUI_ERROR_ARGUMENT && !lists);
    widget.datetime.date_fields = UINT_MAX;
    CHECK(tkui_sdl_datetime_lists_create(&config, &lists) == TKUI_ERROR_ARGUMENT && !lists);
    widget.datetime.date_fields = TKUI_DATE_FIELD_ALL;
    for (index = 0; index < sizeof(values) / sizeof(values[0]); ++index)
    {
        config.date.year = values[index];
        CHECK(tkui_sdl_datetime_lists_create(&config, &lists) == TKUI_ERROR_ARGUMENT && !lists);
    }
    config.date = (tkui_date){ 2023, 2, 29 };
    CHECK(tkui_sdl_datetime_lists_create(&config, &lists) == TKUI_ERROR_ARGUMENT && !lists);
    config.date = (tkui_date){ 2024, 2, 29 };
    widget.calendar.minimum = (tkui_date){ 2025, 1, 1 };
    CHECK(tkui_sdl_datetime_lists_create(&config, &lists) == TKUI_ERROR_ARGUMENT && !lists);
    config.kind = TKUI_TIME_PICKER;
    for (index = 0; index < sizeof(values) / sizeof(values[0]); ++index)
    {
        widget.datetime.minute_increment = values[index];
        CHECK(tkui_sdl_datetime_lists_create(&config, &lists) == TKUI_ERROR_ARGUMENT && !lists);
    }
    widget.datetime.minute_increment = 1;
    config.time.hour = INT_MAX;
    CHECK(tkui_sdl_datetime_lists_create(&config, &lists) == TKUI_ERROR_ARGUMENT && !lists);
    config.time.hour = 0;
    config.time.minute = INT_MIN;
    CHECK(tkui_sdl_datetime_lists_create(&config, &lists) == TKUI_ERROR_ARGUMENT && !lists);
    config.time.minute = 0;
    widget.datetime.clock = (tkui_clock_format)INT_MAX;
    CHECK(tkui_sdl_datetime_lists_create(&config, &lists) == TKUI_ERROR_ARGUMENT && !lists);
    widget.datetime.clock = TKUI_CLOCK_24_HOUR;
    config.locale = "not-a-supported-locale-name";
    CHECK(tkui_sdl_datetime_lists_create(&config, &lists) != TKUI_OK && !lists);
    config.locale = "\xc0\x80";
    CHECK(tkui_sdl_datetime_lists_create(&config, &lists) != TKUI_OK && !lists);
    {
        char too_long[129];
        memset(too_long, 'a', sizeof(too_long));
        too_long[sizeof(too_long) - 1] = 0;
        config.locale = too_long;
        CHECK(tkui_sdl_datetime_lists_create(&config, &lists) != TKUI_OK && !lists);
    }
    tkui_sdl_datetime_lists_destroy(NULL);
    CHECK(tkui_test_live_allocations() == baseline);
}

/**
 * @brief Runs headless checks of lists without changing the window, font, and global locale.
 * @param argc The number of command line arguments; locale is optional.
 * @param argv Arguments; argv[1] selects the installed locale, the rest are ignored.
 * @return Zero for success, one for contract breach or leakage of own blocks.
 */
int main(int argc, char **argv)
{
#ifdef _WIN32
    const char *name = argc > 1 ? argv[1] : "en-US";
#else
    const char *name = argc > 1 ? argv[1] : "C.UTF-8";
#endif
    size_t baseline = tkui_test_live_allocations();
    date_cases(name);
    time_cases(name);
    ownership_cases(name);
    allocation_cases(name);
    invalid_cases(name);
#ifdef _WIN32
    date_cases("ru-RU");
    date_cases("ja-JP");
#endif
    CHECK(tkui_test_live_allocations() == baseline);
    return failures ? 1 : 0;
}
