/** @file test_date_core.c @brief Full date range and safe end arguments. */
#include <tactik/core/tkui_date.h>
#include <limits.h>
#include <stdio.h>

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
        fprintf(stderr, "core Gregorian date: %d\n", line);
        ++failures;
    }
}

/** @brief Calculates the check exactly once, including in Release. */
#define CHECK(value) check(!!(value), __LINE__)

/**
 * @brief Compares date fields independently of the comparator being checked.
 * @param actual Date to be checked by value.
 * @param year Expected year, including zero for error.
 * @param month Expected month.
 * @param day The expected day.
 * @return One if all three fields are equal, otherwise zero.
 */
static int equals(tkui_date actual, int year, int month, int day)
{
    return actual.year == year && actual.month == month && actual.day == day;
}

/**
 * @brief Counts all 3652059 days by an independent sequential calendar counter.
 * @return Returns nothing; checks leap centuries, both conversions and date order.
 */
static void exhaustive_days(void)
{
    static const int lengths[12] = { 31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31 };
    tkui_date previous = { 0, 0, 0 };
    int year, month, day, ordinal = 0;
    for (year = 1; year <= 9999; ++year)
    {
        int leap = year % 100 == 0 ? year % 400 == 0 : year % 4 == 0;
        for (month = 1; month <= 12; ++month)
        {
            int days = lengths[month - 1] + (month == 2 && leap);
            CHECK(tkui_core_date_days_in_month(year, month) == days);
            for (day = 1; day <= days; ++day)
            {
                tkui_date date = { year, month, day };
                ++ordinal;
                CHECK(tkui_core_date_valid(date));
                CHECK(tkui_core_date_ordinal(date) == ordinal);
                CHECK(equals(tkui_core_date_from_ordinal(ordinal), year, month, day));
                CHECK(tkui_core_date_compare(previous, date) == -1);
                CHECK(tkui_core_date_compare(date, previous) == 1);
                CHECK(tkui_core_date_compare(date, date) == 0);
                previous = date;
            }
            {
                tkui_date invalid = { year, month, days + 1 };
                CHECK(!tkui_core_date_valid(invalid) && !tkui_core_date_ordinal(invalid));
            }
        }
    }
    CHECK(ordinal == TKUI_CORE_DATE_LAST_ORDINAL);
    CHECK(equals(previous, 9999, 12, 31));
}

/**
 * @brief Checks for invalid fields and safe comparator for the entire int range.
 * @return Returns nothing; incorrect dates return zero results without overflow.
 */
static void boundary_cases(void)
{
    static const tkui_date invalid[] = { { 0, 1, 1 },
                                         { -1, 1, 1 },
                                         { 10000, 1, 1 },
                                         { INT_MIN, INT_MIN, INT_MIN },
                                         { INT_MAX, INT_MAX, INT_MAX },
                                         { 2000, 0, 1 },
                                         { 2000, 13, 1 },
                                         { 2000, INT_MIN, 1 },
                                         { 2000, INT_MAX, 1 },
                                         { 2000, 1, 0 },
                                         { 2000, 1, INT_MIN },
                                         { 2000, 1, INT_MAX },
                                         { 1900, 2, 29 },
                                         { 2100, 2, 29 },
                                         { 2024, 4, 31 } };
    static const int ordinals[] = { INT_MIN, -1, 0, TKUI_CORE_DATE_LAST_ORDINAL + 1, INT_MAX };
    tkui_date left = { INT_MIN, INT_MAX, INT_MAX };
    tkui_date right = { INT_MAX, INT_MIN, INT_MIN };
    size_t index;
    for (index = 0; index < sizeof(invalid) / sizeof(*invalid); ++index)
    {
        CHECK(!tkui_core_date_valid(invalid[index]));
        CHECK(!tkui_core_date_ordinal(invalid[index]));
        CHECK(equals(tkui_core_date_shift_months(invalid[index], 1), 0, 0, 0));
    }
    for (index = 0; index < sizeof(ordinals) / sizeof(*ordinals); ++index)
    {
        CHECK(equals(tkui_core_date_from_ordinal(ordinals[index]), 0, 0, 0));
    }
    CHECK(!tkui_core_date_days_in_month(0, 2));
    CHECK(!tkui_core_date_days_in_month(INT_MIN, 2));
    CHECK(!tkui_core_date_days_in_month(INT_MAX, 2));
    CHECK(!tkui_core_date_days_in_month(2024, INT_MIN));
    CHECK(!tkui_core_date_days_in_month(2024, INT_MAX));
    CHECK(tkui_core_date_days_in_month(2000, 2) == 29);
    CHECK(tkui_core_date_days_in_month(2400, 2) == 29);
    CHECK(tkui_core_date_compare(left, right) == -1);
    CHECK(tkui_core_date_compare(right, left) == 1);
    left.year = right.year;
    CHECK(tkui_core_date_compare(left, right) == 1);
    left.month = right.month;
    CHECK(tkui_core_date_compare(left, right) == 1);
    left.day = right.day;
    CHECK(tkui_core_date_compare(left, right) == 0);
}

/**
 * @brief Checks the end of the month, elevation transitions and saturation of extreme shifts.
 * @return Returns nothing; the zero shift preserves the end of each month of the range.
 */
static void month_cases(void)
{
    tkui_date date = { 2024, 1, 31 };
    int year, month;
    CHECK(equals(tkui_core_date_shift_months(date, 1), 2024, 2, 29));
    CHECK(equals(tkui_core_date_shift_months(date, -1), 2023, 12, 31));
    CHECK(equals(tkui_core_date_shift_months(date, INT_MIN), 1, 1, 31));
    CHECK(equals(tkui_core_date_shift_months(date, INT_MAX), 9999, 12, 31));
    date.year = 2023;
    CHECK(equals(tkui_core_date_shift_months(date, 1), 2023, 2, 28));
    date.year = 2024;
    date.month = 2;
    date.day = 29;
    CHECK(equals(tkui_core_date_shift_months(date, 12), 2025, 2, 28));
    CHECK(equals(tkui_core_date_shift_months(date, -12), 2023, 2, 28));
    date.year = 1;
    date.month = 1;
    date.day = 31;
    CHECK(equals(tkui_core_date_shift_months(date, -1), 1, 1, 31));
    date.year = 9999;
    date.month = 12;
    CHECK(equals(tkui_core_date_shift_months(date, 1), 9999, 12, 31));
    for (year = 1; year <= 9999; ++year)
    {
        for (month = 1; month <= 12; ++month)
        {
            date.year = year;
            date.month = month;
            date.day = tkui_core_date_days_in_month(year, month);
            CHECK(equals(tkui_core_date_shift_months(date, 0), year, month, date.day));
        }
    }
}

/**
 * @brief Runs portable calendar checks without display, locale, and system clock.
 * @return Zero if all checks are successful, one if there is a violation.
 */
int main(void)
{
    exhaustive_days();
    boundary_cases();
    month_cases();
    return failures ? 1 : 0;
}
