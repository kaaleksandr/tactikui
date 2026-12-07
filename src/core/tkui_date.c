/** @file tkui_date.c @brief Gregorian dates 0001..9999 without system resources. */
#include "tkui_date.h"
#include <stdint.h>

int tkui_core_date_days_in_month(int year, int month)
{
    static const unsigned char lengths[12] = { 31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31 };
    if (year < 1 || year > 9999 || month < 1 || month > 12)
    {
        return 0;
    }
    if (month == 2 && year % 4 == 0 && (year % 100 != 0 || year % 400 == 0))
    {
        return 29;
    }
    return lengths[month - 1];
}

int tkui_core_date_valid(tkui_date date)
{
    return date.year >= 1 && date.year <= 9999 && date.month >= 1 && date.month <= 12 &&
           date.day >= 1 && date.day <= tkui_core_date_days_in_month(date.year, date.month);
}

int tkui_core_date_ordinal(tkui_date date)
{
    int year, ordinal, month;
    if (!tkui_core_date_valid(date))
    {
        return 0;
    }
    year = date.year - 1;
    ordinal = year * 365 + year / 4 - year / 100 + year / 400 + date.day;
    for (month = 1; month < date.month; ++month)
    {
        ordinal += tkui_core_date_days_in_month(date.year, month);
    }
    return ordinal;
}

tkui_date tkui_core_date_from_ordinal(int ordinal)
{
    tkui_date date = { 0, 0, 0 };
    int low = 1, high = 9999;
    if (ordinal < 1 || ordinal > TKUI_CORE_DATE_LAST_ORDINAL)
    {
        return date;
    }
    date.month = 1;
    date.day = 1;
    /* Last year beginning on or after the specified date; amounts are int. */
    while (low < high)
    {
        int middle = (low + high + 1) / 2;
        date.year = middle;
        if (tkui_core_date_ordinal(date) <= ordinal)
        {
            low = middle;
        }
        else
        {
            high = middle - 1;
        }
    }
    date.year = low;
    date.day = ordinal - tkui_core_date_ordinal(date) + 1;
    while (date.day > tkui_core_date_days_in_month(date.year, date.month))
    {
        date.day -= tkui_core_date_days_in_month(date.year, date.month);
        ++date.month;
    }
    return date;
}

int tkui_core_date_compare(tkui_date left, tkui_date right)
{
    if (left.year != right.year)
    {
        return left.year < right.year ? -1 : 1;
    }
    if (left.month != right.month)
    {
        return left.month < right.month ? -1 : 1;
    }
    return left.day < right.day ? -1 : left.day > right.day ? 1 : 0;
}

tkui_date tkui_core_date_shift_months(tkui_date date, int months)
{
    int64_t index;
    int days;
    if (!tkui_core_date_valid(date))
    {
        tkui_date empty = { 0, 0, 0 };
        return empty;
    }
    /* Even INT_MIN/INT_MAX offset is folded in the wide type until saturation. */
    index = (int64_t)(date.year - 1) * 12 + date.month - 1 + months;
    if (index < 0)
    {
        index = 0;
    }
    if (index > 119987)
    {
        index = 119987;
    }
    date.year = (int)(index / 12) + 1;
    date.month = (int)(index % 12) + 1;
    days = tkui_core_date_days_in_month(date.year, date.month);
    if (date.day > days)
    {
        date.day = days;
    }
    return date;
}
