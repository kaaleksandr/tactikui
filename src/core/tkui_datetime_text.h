/** @file tkui_datetime_text.h @brief UTF-8 caption of the selected date and time without reading locale. */
#ifndef TACTIK_CORE_DATETIME_TEXT_H
#define TACTIK_CORE_DATETIME_TEXT_H
#include <tactik/tui.h>
#ifdef __cplusplus
extern "C"
{
#endif

/** @brief The order of date parts allowed by the locale adapter. */
typedef enum tkui_datetime_date_order
{
    TKUI_DATETIME_MDY = 0,
    TKUI_DATETIME_DMY = 1,
    TKUI_DATETIME_YMD = 2
} tkui_datetime_date_order;

/**
 * @brief Formats the selected parts of the date with fixed ASCII digits without system resources.
 * @param date Existing Gregorian date 0001..9999.
 * @param fields A non-empty TKUI_DATE_FIELD_* mask without foreign bits.
 * @param order MDY/DMY/YMD, defined by the locale adapter.
 * @param separator Borrowed UTF-8 separator up to 63 bytes, non-NULL; empty is allowed.
 * @param month_name Borrowing full UTF-8 name of the month up to 255 bytes or NULL. If the date
 *     is incomplete with the month, the name replaces the number and the separator becomes a
 *     space. If the date is complete and there is no month field, the parameter is ignored.
 * @param buffer Non-intersecting UTF-8 or NULL output for size request.
 * @param capacity The buffer capacity in bytes with zero; NULL is ignored.
 * @return Required capacity with zero; zero for invalid arguments. Short buffer is retained.
 *     Day/month is two digits, year is four digits; memory, events, and locale are not used.
 */
size_t tkui_core_datetime_date_text(tkui_date date,
                                    unsigned fields,
                                    tkui_datetime_date_order order,
                                    const char *separator,
                                    const char *month_name,
                                    char *buffer,
                                    size_t capacity);

/**
 * @brief Forms the selected time with colon and the given period notations.
 * @param time Local time hour=0..23/minute=0..59; minute step not applicable.
 * @param format TKUI_CLOCK_12_HOUR or TKUI_CLOCK_24_HOUR.
 * @param period Borrowing UTF-8 representation of the selected AM/PM up to 255 bytes; NULL
 *     selects AM/PM by hour. In 24-hour format this parameter is ignored.
 * @param buffer Non-intersecting UTF-8 or NULL output for size request.
 * @param capacity The buffer capacity in bytes with zero; NULL is ignored.
 * @return Required capacity with zero; zero for invalid arguments. Short buffer is retained. In
 *     12-hour format, clock without leading zero; one space before non-empty period. Memory,
 *     events, locale, and system clock are not used.
 */
size_t tkui_core_datetime_time_text(
    tkui_time time, tkui_clock_format format, const char *period, char *buffer, size_t capacity);
#ifdef __cplusplus
}
#endif
#endif
