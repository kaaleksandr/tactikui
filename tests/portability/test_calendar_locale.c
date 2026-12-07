/** @file test_calendar_locale.c @brief System names, caption format, and locale invariance. */
#include "../../src/platform/tkui_calendar_locale.h"
#include "../tkui_test_hooks.h"
#include <tactik/tkui_unicode.h>
#include <locale.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/** @brief The number of errors independent of NDEBUG. */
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
        fprintf(stderr, "Calendar locale: %d\n", line);
        ++failures;
    }
}

/** @brief Calculates the check expression once, including Release. */
#define CHECK(value) check(!!(value), __LINE__)

/**
 * @brief Checks all names, UTF-8, days of the week, and three-level format.
 * @param name Borrowed locale, not NULL; C.UTF-8/en-US/ru-RU.
 * @return Returns nothing; localized getters/formatting do not allocate memory.
 */
static void text_cases(const char *name)
{
    tkui_calendar_locale *locale = NULL;
    tkui_widget_state widget;
    tkui_date today = { 2024, 2, 29 };
    char buffer[512], previous[512], expected[512];
    size_t needed;
    int index;
    CHECK(tkui_calendar_locale_create(name, &locale) == TKUI_OK);
    if (!locale)
    {
        return;
    }
    tkui_test_fail_allocations_after(0);
    for (index = 1; index <= 12; ++index)
    {
        const char *full = tkui_calendar_locale_month(locale, index, 0);
        const char *shortened = tkui_calendar_locale_month(locale, index, 1);
        CHECK(full && *full && tkui_utf8_validate(full));
        CHECK(shortened && *shortened && tkui_utf8_validate(shortened));
    }
    for (index = 0; index < 7; ++index)
    {
        const char *day = tkui_calendar_locale_weekday(locale, index);
        CHECK(day && *day && tkui_utf8_validate(day));
    }
    CHECK(tkui_calendar_locale_first_weekday(locale) >= 0 &&
          tkui_calendar_locale_first_weekday(locale) <= 6);
    tkui_widget_state_init(&widget, NULL, NULL, TKUI_CALENDAR, 1);
    widget.calendar.year = 2024;
    widget.calendar.month = 2;
    needed = tkui_calendar_locale_title(locale, &widget.calendar, NULL, 0);
    CHECK(needed > 1 && needed <= sizeof(buffer));
    memset(buffer, 0x5a, sizeof(buffer));
    memcpy(previous, buffer, sizeof(buffer));
    CHECK(tkui_calendar_locale_title(locale, &widget.calendar, buffer, needed - 1) == needed);
    CHECK(!memcmp(buffer, previous, sizeof(buffer)));
    CHECK(tkui_calendar_locale_title(locale, &widget.calendar, buffer, needed) == needed);
    snprintf(expected, sizeof(expected), "%s 2024", tkui_calendar_locale_month(locale, 2, 0));
    CHECK(!strcmp(buffer, expected) && tkui_utf8_validate(buffer));
    widget.calendar.view = TKUI_CALENDAR_MONTHS;
    CHECK(tkui_calendar_locale_title(locale, &widget.calendar, buffer, sizeof(buffer)) == 5);
    CHECK(!strcmp(buffer, "2024"));
    widget.calendar.view = TKUI_CALENDAR_YEARS;
    widget.calendar.year = 1;
    CHECK(tkui_calendar_locale_title(locale, &widget.calendar, buffer, sizeof(buffer)) > 1);
    CHECK(!strcmp(buffer, "1 – 9"));
    widget.calendar.year = 9999;
    CHECK(tkui_calendar_locale_title(locale, &widget.calendar, buffer, sizeof(buffer)) > 1);
    CHECK(!strcmp(buffer, "9990 – 9999"));
    needed = tkui_calendar_locale_today(locale, today, NULL, 0);
    memset(buffer, 0x5a, sizeof(buffer));
    memcpy(previous, buffer, sizeof(buffer));
    CHECK(tkui_calendar_locale_today(locale, today, buffer, needed - 1) == needed);
    CHECK(!memcmp(buffer, previous, sizeof(buffer)));
    CHECK(tkui_calendar_locale_today(locale, today, buffer, sizeof(buffer)) == needed);
    CHECK(tkui_utf8_validate(buffer));
    if (!strncmp(name, "en", 2))
    {
        CHECK(tkui_calendar_locale_first_weekday(locale) == 6);
        CHECK(!strcmp(buffer, "Today: 29 Feb 2024"));
        CHECK(!strcmp(tkui_calendar_locale_month(locale, 2, 0), "February"));
    }
    if (!strncmp(name, "ru", 2))
    {
        CHECK(tkui_calendar_locale_first_weekday(locale) == 0);
        CHECK(!strncmp(buffer, "Сегодня: ", strlen("Сегодня: ")));
    }
    memcpy(previous, buffer, sizeof(buffer));
    today.day = 30;
    CHECK(!tkui_calendar_locale_today(locale, today, buffer, sizeof(buffer)));
    CHECK(!tkui_calendar_locale_title(NULL, &widget.calendar, buffer, sizeof(buffer)));
    CHECK(!tkui_calendar_locale_title(locale, NULL, buffer, sizeof(buffer)));
    widget.calendar.month = 0;
    CHECK(!tkui_calendar_locale_title(locale, &widget.calendar, buffer, sizeof(buffer)));
    CHECK(!memcmp(buffer, previous, sizeof(buffer)));
    CHECK(!tkui_calendar_locale_month(locale, 0, 0));
    CHECK(!tkui_calendar_locale_month(locale, 13, 0));
    CHECK(!tkui_calendar_locale_month(NULL, 1, 0));
    CHECK(!tkui_calendar_locale_weekday(locale, -1));
    CHECK(!tkui_calendar_locale_weekday(locale, 7));
    CHECK(!tkui_calendar_locale_weekday(NULL, 0));
    tkui_test_reset_allocations();
    tkui_calendar_locale_destroy(locale);
}

/**
 * @brief Checks the system layout of pickers captions and the saving of short buffers.
 * @param name Borrowed locale set, not NULL.
 * @return Returns nothing; getters and formatters work when new TUI allocations fail.
 */
static void picker_text_cases(const char *name)
{
    tkui_calendar_locale *locale = NULL;
    tkui_date date = { 2024, 2, 29 };
    tkui_time time = { 12, 5 };
    char buffer[512], previous[512];
    size_t needed;
    CHECK(tkui_calendar_locale_create(name, &locale) == TKUI_OK);
    if (!locale)
    {
        return;
    }
    tkui_test_fail_allocations_after(0);
    CHECK(tkui_calendar_locale_date_order(locale) >= TKUI_DATETIME_MDY &&
          tkui_calendar_locale_date_order(locale) <= TKUI_DATETIME_YMD);
    needed = tkui_calendar_locale_date_text(locale, date, TKUI_DATE_FIELD_ALL, NULL, 0);
    CHECK(needed > 1 && needed <= sizeof(buffer));
    memset(buffer, 0x5a, sizeof(buffer));
    memcpy(previous, buffer, sizeof(buffer));
    CHECK(tkui_calendar_locale_date_text(locale, date, TKUI_DATE_FIELD_ALL, buffer, needed - 1) ==
          needed);
    CHECK(!memcmp(buffer, previous, sizeof(buffer)));
    CHECK(tkui_calendar_locale_date_text(locale, date, TKUI_DATE_FIELD_ALL, buffer, needed) ==
          needed);
    CHECK(tkui_utf8_validate(buffer));
    if (!strncmp(name, "en-US", 5) || !strncmp(name, "en_US", 5) || !strcmp(name, "C") ||
        !strcmp(name, "C.UTF-8"))
    {
        CHECK(tkui_calendar_locale_date_order(locale) == TKUI_DATETIME_MDY);
        CHECK(!strcmp(buffer, "02/29/2024"));
        CHECK(!strcmp(tkui_calendar_locale_period(locale, 0), "AM"));
        CHECK(!strcmp(tkui_calendar_locale_period(locale, 1), "PM"));
    }
    if (!strncmp(name, "ru", 2))
    {
        CHECK(tkui_calendar_locale_date_order(locale) == TKUI_DATETIME_DMY);
        CHECK(!strcmp(buffer, "29.02.2024"));
    }
    if (!strncmp(name, "ja", 2))
    {
        CHECK(tkui_calendar_locale_date_order(locale) == TKUI_DATETIME_YMD);
        CHECK(!strcmp(buffer, "2024/02/29"));
    }
    CHECK(tkui_calendar_locale_date_text(
              locale, date, TKUI_DATE_FIELD_MONTH, buffer, sizeof(buffer)) > 1);
    CHECK(!strcmp(buffer, tkui_calendar_locale_month(locale, 2, 0)));
    needed = tkui_calendar_locale_time_text(locale, time, TKUI_CLOCK_12_HOUR, NULL, 0);
    CHECK(needed > 1 && needed <= sizeof(buffer));
    memset(buffer, 0x5a, sizeof(buffer));
    memcpy(previous, buffer, sizeof(buffer));
    CHECK(tkui_calendar_locale_time_text(locale, time, TKUI_CLOCK_12_HOUR, buffer, needed - 1) ==
          needed);
    CHECK(!memcmp(buffer, previous, sizeof(buffer)));
    CHECK(tkui_calendar_locale_time_text(locale, time, TKUI_CLOCK_12_HOUR, buffer, needed) ==
          needed);
    CHECK(!strncmp(buffer, "12:05 ", 6) && tkui_utf8_validate(buffer));
    CHECK(!strcmp(buffer + 6, tkui_calendar_locale_period(locale, 1)));
    time.hour = 0;
    CHECK(tkui_calendar_locale_time_text(locale, time, TKUI_CLOCK_12_HOUR, buffer, sizeof(buffer)) >
          1);
    CHECK(!strncmp(buffer, "12:05 ", 6));
    CHECK(!strcmp(buffer + 6, tkui_calendar_locale_period(locale, 0)));
    CHECK(tkui_calendar_locale_time_text(
              locale, time, TKUI_CLOCK_24_HOUR, buffer, sizeof(buffer)) == 6);
    CHECK(!strcmp(buffer, "00:05"));
    memcpy(previous, buffer, sizeof(buffer));
    CHECK(!tkui_calendar_locale_date_text(NULL, date, TKUI_DATE_FIELD_ALL, buffer, sizeof(buffer)));
    CHECK(!tkui_calendar_locale_date_text(locale, date, 0, buffer, sizeof(buffer)));
    date.day = 30;
    CHECK(
        !tkui_calendar_locale_date_text(locale, date, TKUI_DATE_FIELD_ALL, buffer, sizeof(buffer)));
    CHECK(!tkui_calendar_locale_time_text(NULL, time, TKUI_CLOCK_24_HOUR, buffer, sizeof(buffer)));
    CHECK(!tkui_calendar_locale_time_text(
        locale, time, (tkui_clock_format)99, buffer, sizeof(buffer)));
    time.hour = -1;
    CHECK(
        !tkui_calendar_locale_time_text(locale, time, TKUI_CLOCK_12_HOUR, buffer, sizeof(buffer)));
    time.hour = 24;
    CHECK(
        !tkui_calendar_locale_time_text(locale, time, TKUI_CLOCK_12_HOUR, buffer, sizeof(buffer)));
    time.hour = 12;
    time.minute = 60;
    CHECK(
        !tkui_calendar_locale_time_text(locale, time, TKUI_CLOCK_12_HOUR, buffer, sizeof(buffer)));
    CHECK(!memcmp(buffer, previous, sizeof(buffer)));
    CHECK(!tkui_calendar_locale_period(locale, -1));
    CHECK(!tkui_calendar_locale_period(locale, 2));
    CHECK(!tkui_calendar_locale_period(NULL, 0));
    CHECK(tkui_calendar_locale_date_order(NULL) == TKUI_DATETIME_MDY);
    tkui_test_reset_allocations();
    tkui_calendar_locale_destroy(locale);
}

/**
 * @brief Checks for explicit name errors, memory failure, and system locale without changing the process.
 * @param name Borrowed locale set, not NULL.
 * @return Returns nothing; all partial resources are released.
 */
static void ownership_cases(const char *name)
{
    tkui_calendar_locale *locale = NULL;
    char long_name[129];
    size_t baseline = tkui_test_live_allocations();
    tkui_test_fail_allocations_after(0);
    CHECK(tkui_calendar_locale_create(name, &locale) == TKUI_ERROR_MEMORY && !locale);
    tkui_test_reset_allocations();
    CHECK(tkui_calendar_locale_create("no-such___INVALID", &locale) == TKUI_ERROR_ARGUMENT &&
          !locale);
    CHECK(tkui_calendar_locale_create("\xff", &locale) == TKUI_ERROR_ARGUMENT && !locale);
    memset(long_name, 'a', sizeof(long_name));
    long_name[128] = 0;
    CHECK(tkui_calendar_locale_create(long_name, &locale) == TKUI_ERROR_ARGUMENT && !locale);
    CHECK(tkui_calendar_locale_create(name, NULL) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_test_live_allocations() == baseline);
    CHECK(tkui_calendar_locale_create(NULL, &locale) == TKUI_OK);
    tkui_calendar_locale_destroy(locale);
    CHECK(tkui_test_live_allocations() == baseline);
    CHECK(tkui_calendar_locale_create("", &locale) == TKUI_OK);
    tkui_calendar_locale_destroy(locale);
    CHECK(tkui_test_live_allocations() == baseline);
    tkui_calendar_locale_destroy(NULL);
}

/**
 * @brief Checks Calendar names and caption pickers without changing the global locale CRT.
 * @param argc The program name and optional locale name for additional execution.
 * @param argv Borrowing CRT arguments, not NULL.
 * @return Zero for success, one for violations, 2 for failed launch.
 */
int main(int argc, char **argv)
{
#ifdef _WIN32
    const char *name = "en-US";
#else
    const char *name = "C.UTF-8";
#endif
    const char *current = setlocale(LC_TIME, NULL);
    char *previous;
    size_t baseline = tkui_test_live_allocations();
    if (argc > 2 || !current)
    {
        return 2;
    }
    previous = (char *)malloc(strlen(current) + 1);
    if (!previous)
    {
        return 2;
    }
    memcpy(previous, current, strlen(current) + 1);
    if (argc == 2)
    {
        name = argv[1];
    }
    text_cases(name);
    picker_text_cases(name);
    ownership_cases(name);
#ifdef _WIN32
    text_cases("ru-RU");
    picker_text_cases("ru-RU");
    picker_text_cases("ja-JP");
#endif
    CHECK(!strcmp(previous, setlocale(LC_TIME, NULL)));
    free(previous);
    CHECK(tkui_test_live_allocations() == baseline);
    return failures ? 1 : 0;
}
