/** @file test_datetime_text.c @brief UTF-8 captions of date and time parts with locale data. */
#include <tactik/core/tkui_datetime_text.h>
#include <tactik/tkui_unicode.h>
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
        fprintf(stderr, "Datetime text: %d\n", line);
        ++failures;
    }
}

/** @brief Tests the expression with one-time computation. */
#define CHECK(value) check(!!(value), __LINE__)

/**
 * @brief Checks all part masks and orders with ready independent samples.
 * @return Returns nothing; also checks the numeric date, names, years 0001/9999, and buffers.
 */
static void date_cases(void)
{
    static const char *expected[3][7] = {
        { "29", "Февраль", "Февраль 29", "2024", "29/2024", "Февраль 2024", "02/29/2024" },
        { "29", "Февраль", "29 Февраль", "2024", "29/2024", "Февраль 2024", "29/02/2024" },
        { "29", "Февраль", "Февраль 29", "2024", "2024/29", "2024 Февраль", "2024/02/29" }
    };
    tkui_date date = { 2024, 2, 29 };
    char buffer[512], saved[512];
    unsigned fields;
    int order;
    size_t needed;
    for (order = 0; order < 3; ++order)
    {
        for (fields = 1; fields <= TKUI_DATE_FIELD_ALL; ++fields)
        {
            needed = tkui_core_datetime_date_text(
                date, fields, (tkui_datetime_date_order)order, "/", "Февраль", NULL, 0);
            CHECK(needed == strlen(expected[order][fields - 1]) + 1);
            memset(buffer, 0x5a, sizeof(buffer));
            memcpy(saved, buffer, sizeof(buffer));
            CHECK(tkui_core_datetime_date_text(date,
                                               fields,
                                               (tkui_datetime_date_order)order,
                                               "/",
                                               "Февраль",
                                               buffer,
                                               needed - 1) == needed);
            CHECK(!memcmp(buffer, saved, sizeof(buffer)));
            CHECK(tkui_core_datetime_date_text(date,
                                               fields,
                                               (tkui_datetime_date_order)order,
                                               "/",
                                               "Февраль",
                                               buffer,
                                               needed) == needed);
            CHECK(!strcmp(buffer, expected[order][fields - 1]) && tkui_utf8_validate(buffer));
        }
    }
    date = (tkui_date){ 1, 1, 1 };
    CHECK(tkui_core_datetime_date_text(
              date, TKUI_DATE_FIELD_ALL, TKUI_DATETIME_YMD, " — ", NULL, buffer, sizeof(buffer)) >
          1);
    CHECK(!strcmp(buffer, "0001 — 01 — 01"));
    date = (tkui_date){ 9999, 12, 31 };
    CHECK(tkui_core_datetime_date_text(
              date, TKUI_DATE_FIELD_ALL, TKUI_DATETIME_DMY, "", "\xff", buffer, sizeof(buffer)) ==
          9);
    CHECK(!strcmp(buffer, "31129999"));
    CHECK(tkui_core_datetime_date_text(
              date, TKUI_DATE_FIELD_MONTH, TKUI_DATETIME_DMY, "/", NULL, buffer, sizeof(buffer)) ==
          3);
    CHECK(!strcmp(buffer, "12"));
}

/**
 * @brief Checks every minute of the day in both formats and Unicode period symbols.
 * @return Returns nothing; short buffers are preserved and no UTF-8 strings are truncated.
 */
static void time_cases(void)
{
    char buffer[288], expected[288], saved[288];
    tkui_time time;
    size_t needed;
    int hour, minute, format;
    for (format = 0; format < 2; ++format)
    {
        tkui_clock_format clock = format ? TKUI_CLOCK_12_HOUR : TKUI_CLOCK_24_HOUR;
        for (hour = 0; hour < 24; ++hour)
        {
            for (minute = 0; minute < 60; ++minute)
            {
                time = (tkui_time){ hour, minute };
                if (format)
                {
                    snprintf(expected,
                             sizeof(expected),
                             "%d:%02d %s",
                             hour % 12 ? hour % 12 : 12,
                             minute,
                             hour < 12 ? "AM" : "PM");
                }
                else
                {
                    snprintf(expected, sizeof(expected), "%02d:%02d", hour, minute);
                }
                needed = tkui_core_datetime_time_text(time, clock, NULL, NULL, 0);
                CHECK(needed == strlen(expected) + 1);
                memset(buffer, 0x5a, sizeof(buffer));
                memcpy(saved, buffer, sizeof(buffer));
                CHECK(tkui_core_datetime_time_text(time, clock, NULL, buffer, needed - 1) ==
                      needed);
                CHECK(!memcmp(buffer, saved, sizeof(buffer)));
                CHECK(tkui_core_datetime_time_text(time, clock, NULL, buffer, needed) == needed);
                CHECK(!strcmp(buffer, expected));
            }
        }
    }
    time = (tkui_time){ 0, 5 };
    CHECK(tkui_core_datetime_time_text(time, TKUI_CLOCK_12_HOUR, "ночи", buffer, sizeof(buffer)) >
          1);
    CHECK(!strcmp(buffer, "12:05 ночи") && tkui_utf8_validate(buffer));
    CHECK(tkui_core_datetime_time_text(time, TKUI_CLOCK_12_HOUR, "", buffer, sizeof(buffer)) == 6);
    CHECK(!strcmp(buffer, "12:05"));
    CHECK(tkui_core_datetime_time_text(time, TKUI_CLOCK_24_HOUR, "\xff", buffer, sizeof(buffer)) ==
          6);
    CHECK(!strcmp(buffer, "00:05"));
}

/**
 * @brief Checks the input string limit and fails without writing if the parameters are incorrect.
 * @return Returns nothing; end dates/times are rejected before indexing and arithmetic.
 */
static void invalid_cases(void)
{
    tkui_date date = { 2024, 2, 29 };
    tkui_time time = { 12, 30 };
    char buffer[512], saved[512], long_text[257];
    memset(buffer, 0x5a, sizeof(buffer));
    memcpy(saved, buffer, sizeof(buffer));
    memset(long_text, 'x', sizeof(long_text));
    long_text[256] = 0;
    CHECK(!tkui_core_datetime_date_text(
        date, 0, TKUI_DATETIME_MDY, "/", NULL, buffer, sizeof(buffer)));
    CHECK(!tkui_core_datetime_date_text(
        date, UINT_MAX, TKUI_DATETIME_MDY, "/", NULL, buffer, sizeof(buffer)));
    CHECK(!tkui_core_datetime_date_text(
        date, 7, (tkui_datetime_date_order)-1, "/", NULL, buffer, sizeof(buffer)));
    CHECK(!tkui_core_datetime_date_text(
        date, 7, (tkui_datetime_date_order)99, "/", NULL, buffer, sizeof(buffer)));
    CHECK(!tkui_core_datetime_date_text(
        date, 7, TKUI_DATETIME_MDY, NULL, NULL, buffer, sizeof(buffer)));
    CHECK(!tkui_core_datetime_date_text(
        date, 7, TKUI_DATETIME_MDY, "\xff", NULL, buffer, sizeof(buffer)));
    CHECK(!tkui_core_datetime_date_text(
        date, 7, TKUI_DATETIME_MDY, long_text, NULL, buffer, sizeof(buffer)));
    CHECK(!tkui_core_datetime_date_text(
        date, TKUI_DATE_FIELD_MONTH, TKUI_DATETIME_MDY, "/", long_text, buffer, sizeof(buffer)));
    CHECK(!tkui_core_datetime_date_text(
        date, TKUI_DATE_FIELD_MONTH, TKUI_DATETIME_MDY, "/", "\xff", buffer, sizeof(buffer)));
    date.year = INT_MAX;
    CHECK(!tkui_core_datetime_date_text(
        date, 7, TKUI_DATETIME_MDY, "/", NULL, buffer, sizeof(buffer)));
    date = (tkui_date){ 2023, 2, 29 };
    CHECK(!tkui_core_datetime_date_text(
        date, 7, TKUI_DATETIME_MDY, "/", NULL, buffer, sizeof(buffer)));
    CHECK(!tkui_core_datetime_time_text(time, (tkui_clock_format)99, NULL, buffer, sizeof(buffer)));
    CHECK(
        !tkui_core_datetime_time_text(time, TKUI_CLOCK_12_HOUR, long_text, buffer, sizeof(buffer)));
    CHECK(!tkui_core_datetime_time_text(time, TKUI_CLOCK_12_HOUR, "\xff", buffer, sizeof(buffer)));
    time.hour = INT_MIN;
    CHECK(!tkui_core_datetime_time_text(time, TKUI_CLOCK_24_HOUR, NULL, buffer, sizeof(buffer)));
    time = (tkui_time){ 23, INT_MAX };
    CHECK(!tkui_core_datetime_time_text(time, TKUI_CLOCK_12_HOUR, NULL, buffer, sizeof(buffer)));
    CHECK(!memcmp(buffer, saved, sizeof(buffer)));
}

/**
 * @brief Runs OS-independent UTF-8 date/time caption checks.
 * @return Zero for success, one for contract breach.
 */
int main(void)
{
    date_cases();
    time_cases();
    invalid_cases();
    return failures ? 1 : 0;
}
