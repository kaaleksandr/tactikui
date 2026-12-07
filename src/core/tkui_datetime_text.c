/** @file tkui_datetime_text.c @brief UTF-8 formatting of date/time with locale adapter data. */
#include "tkui_datetime_text.h"
#include "tkui_date.h"
#include <tactik/tkui_unicode.h>
#include <stdio.h>
#include <string.h>

/**
 * @brief Checks a restricted UTF-8 borrowed string before formatting.
 * @param text A non-empty pointer to a string; NULL is rejected, an empty string is allowed.
 * @param maximum The maximum number of non-zero bytes.
 * @return One for a valid limited string; otherwise zero, no memory is allocated.
 */
static int datetime_text_valid(const char *text, size_t maximum)
{
    size_t length = 0;
    if (!text)
    {
        return 0;
    }
    while (length <= maximum && text[length])
    {
        ++length;
    }
    return length <= maximum && tkui_utf8_validate(text);
}

/**
 * @brief Copy the complete prepared text without UTF-8 truncation.
 * @param text Borrowing a valid UTF-8 string, not NULL.
 * @param buffer Non-intersecting output or NULL for size request.
 * @param capacity The buffer capacity in bytes with zero; NULL is ignored.
 * @return Required capacity with zero; short buffer is retained.
 */
static size_t datetime_text_copy(const char *text, char *buffer, size_t capacity)
{
    size_t required = strlen(text) + 1;
    if (buffer && capacity >= required)
    {
        memcpy(buffer, text, required);
    }
    return required;
}

size_t tkui_core_datetime_date_text(tkui_date date,
                                    unsigned fields,
                                    tkui_datetime_date_order order,
                                    const char *separator,
                                    const char *month_name,
                                    char *buffer,
                                    size_t capacity)
{
    static const int orders[3][3] = { { 1, 0, 2 }, { 0, 1, 2 }, { 2, 1, 0 } };
    char day[3], month[3], year[5], text[512];
    const char *parts[3];
    size_t position = 0;
    int index;
    if (!tkui_core_date_valid(date) || !fields || (fields & ~(unsigned)TKUI_DATE_FIELD_ALL) ||
        order < TKUI_DATETIME_MDY || order > TKUI_DATETIME_YMD ||
        !datetime_text_valid(separator, 63))
    {
        return 0;
    }
    snprintf(day, sizeof(day), "%02d", date.day);
    snprintf(month, sizeof(month), "%02d", date.month);
    snprintf(year, sizeof(year), "%04d", date.year);
    parts[0] = day;
    parts[1] = month;
    parts[2] = year;
    if (fields != TKUI_DATE_FIELD_ALL && (fields & TKUI_DATE_FIELD_MONTH) && month_name)
    {
        if (!datetime_text_valid(month_name, 255))
        {
            return 0;
        }
        parts[1] = month_name;
        separator = " ";
    }
    text[0] = 0;
    /* Each part is added once; the line limits guarantee the capacity of text. */
    for (index = 0; index < 3; ++index)
    {
        int part = orders[order][index];
        size_t length;
        if (!(fields & (1u << part)))
        {
            continue;
        }
        if (position)
        {
            length = strlen(separator);
            memcpy(text + position, separator, length);
            position += length;
        }
        length = strlen(parts[part]);
        memcpy(text + position, parts[part], length);
        position += length;
    }
    text[position] = 0;
    return datetime_text_copy(text, buffer, capacity);
}

size_t tkui_core_datetime_time_text(
    tkui_time time, tkui_clock_format format, const char *period, char *buffer, size_t capacity)
{
    char text[288];
    if (time.hour < 0 || time.hour > 23 || time.minute < 0 || time.minute > 59 ||
        (format != TKUI_CLOCK_12_HOUR && format != TKUI_CLOCK_24_HOUR))
    {
        return 0;
    }
    if (format == TKUI_CLOCK_24_HOUR)
    {
        snprintf(text, sizeof(text), "%02d:%02d", time.hour, time.minute);
    }
    else
    {
        int hour = time.hour % 12;
        if (!period)
        {
            period = time.hour < 12 ? "AM" : "PM";
        }
        if (!datetime_text_valid(period, 255))
        {
            return 0;
        }
        snprintf(text,
                 sizeof(text),
                 "%d:%02d%s%s",
                 hour ? hour : 12,
                 time.minute,
                 *period ? " " : "",
                 period);
    }
    return datetime_text_copy(text, buffer, capacity);
}
