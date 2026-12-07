/** @file tkui_date.h @brief General Gregorian arithmetic Calendar and date fields. */
#ifndef TACTIK_CORE_DATE_H
#define TACTIK_CORE_DATE_H
#include "tactik/tui.h"
#ifdef __cplusplus
extern "C"
{
#endif

/** @brief The last inclusive ordinal day of the supported range 1..9999 years. */
enum
{
    TKUI_CORE_DATE_LAST_ORDINAL = 3652059
};

/**
 * @brief Returns the length of a month in the Gregorian calendar, including leap years.
 * @param year Year 1..9999; values outside the range are rejected.
 * @param month Month 1..12; values outside the range are rejected.
 * @return Number of days between 28 and 31 or zero if year/month is incorrect.
 */
int tkui_core_date_days_in_month(int year, int month);

/**
 * @brief Checks for the existence of a Gregorian date without referring to the OS or locale.
 * @param date Year, month and day; all int values are allowed for validation.
 * @return Unit for an existing date with year 1..9999, otherwise zero.
 */
int tkui_core_date_valid(tkui_date date);

/**
 * @brief Converts the date to a sequential day number starting at 01/01/0001.
 * @param date Gregorian date; invalid values are rejected.
 * @return The serial number 1..TKUI_CORE_DATE_LAST_ORDINAL or zero if the date is not valid.
 */
int tkui_core_date_ordinal(tkui_date date);

/**
 * @brief Returns the date by the serial number of the day without time zones and DST.
 * @param ordinal Day 1..TKUI_CORE_DATE_LAST_ORDINAL; other values are rejected.
 * @return Existing date or all null fields if the day number is incorrect.
 */
tkui_date tkui_core_date_from_ordinal(int ordinal);

/**
 * @brief Lexicographically compares year, month and day without arithmetic overflow.
 * @param left Left date; int fields can be arbitrary, no existence check.
 * @param right Right date with the same contract fields.
 * @return -1, 0 or 1 if left is less than, equal to or greater than right.
 */
int tkui_core_date_compare(tkui_date left, tkui_date right);

/**
 * @brief Moves the date by an integer number of months with a year and day restriction.
 * @param date An existing date with the year 1..9999; invalid values are rejected.
 * @param months Significant number of months, including INT_MIN/INT_MAX; no ownership of resources.
 * @return Date shifted; month limited to January 0001/December 9999, day to end of month. If
 *     the source date is incorrect, returns all null fields. No memory is allocated.
 */
tkui_date tkui_core_date_shift_months(tkui_date date, int months);

#ifdef __cplusplus
}
#endif
#endif
