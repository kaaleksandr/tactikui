/** @file tkui_datetime_fields.h @brief Permitted values for date/time working lists without OS. */
#ifndef TACTIK_CORE_DATETIME_FIELDS_H
#define TACTIK_CORE_DATETIME_FIELDS_H
#include "tkui_widget_state.h"
#ifdef __cplusplus
extern "C"
{
#endif

/** @brief Persistent indexes of date lists; the order of display is determined by the locale adapter. */
typedef enum tkui_datetime_date_field
{
    TKUI_DATETIME_YEAR = 0,
    TKUI_DATETIME_MONTH = 1,
    TKUI_DATETIME_DAY = 2
} tkui_datetime_date_field;

/** @brief Inclusive list boundaries and selected value, no rows or resources. */
typedef struct tkui_datetime_field_range
{
    int first, last, selected;
} tkui_datetime_field_range;

/**
 * @brief Projects a working date into a valid list of years, months, or days.
 * @param calendar Borrowed model with acceptable inclusion range, not NULL.
 * @param date Existing working date within the range; confirmed date is not read.
 * @param field Year, month or day from tkui_datetime_date_field.
 * @param result A mandatory output that does not intersect with calendar.
 * @return One on success, zero without writing on incorrect arguments. The model is not
 *     changed, memory is not allocated, locale and system clock are not read.
 */
int tkui_core_datetime_date_field_range(const tkui_calendar_state *calendar,
                                        tkui_date date,
                                        tkui_datetime_date_field field,
                                        tkui_datetime_field_range *result);

/**
 * @brief Changes one part of a working date, limiting the dependent parts to a range.
 * @param calendar Borrowed model with acceptable inclusion range, not NULL.
 * @param date An existing working date within the range.
 * @param field Year, month or day from tkui_datetime_date_field.
 * @param value The value within the current acceptable list of the specified part.
 * @param result Required date output; alias calendar.date allowed.
 * @return One on success, zero on incorrect arguments. Day is reduced to the length of the new
 *     month, then date is limited to the range; no events and no memory.
 */
int tkui_core_datetime_date_field_select(const tkui_calendar_state *calendar,
                                         tkui_date date,
                                         tkui_datetime_date_field field,
                                         int value,
                                         tkui_date *result);

/** @brief Permanent time list indexes; period hidden in 24-hour format. */
typedef enum tkui_datetime_time_field
{
    TKUI_DATETIME_HOUR = 0,
    TKUI_DATETIME_MINUTE = 1,
    TKUI_DATETIME_PERIOD = 2
} tkui_datetime_time_field;

/** @brief The list values first + index * step; last are inclusive, but do not have to be in the list. */
typedef struct tkui_datetime_time_range
{
    int first, last, selected, step;
} tkui_datetime_time_range;

/**
 * @brief Projects working time to a list of hours, minutes or AM/PM.
 * @param state Borrowing model with minute step 1..59 and 12/24 hour format, not NULL.
 * @param time Working time hour=0..23/minute=0..59; minutes rounded down by step.
 * @param field Hours, minutes or period from tkui_datetime_time_field.
 * @param result A mandatory output that does not intersect with state.
 * @return One on success, zero without writing on false arguments. Period 0=AM/1=PM is also
 *     available for the hidden 24-hour list; has_value and stored time are not read. Memory,
 *     events, locale and system clock are not used.
 */
int tkui_core_datetime_time_field_range(const tkui_datetime_state *state,
                                        tkui_time time,
                                        tkui_datetime_time_field field,
                                        tkui_datetime_time_range *result);

/**
 * @brief Collects working time from selected list values without confirming the field.
 * @param state Borrowing model with minute step 1..59 and 12/24 hour format, not NULL.
 * @param hour Clock 1..12 for 12-hour format or 0..23 for 24-hour format.
 * @param minute Minutes 0..59, multiples of the current step; other values are ignored.
 * @param period Period 0=AM/1=PM; in 24-hour format ignored.
 * @param result Required local time output; alias state.time is allowed.
 * @return One on success, zero without writing on incorrect arguments. Midnight 12 AM becomes
 *     00, noon 12 PM — 12; has_value is unchanged, events and memory are not.
 */
int tkui_core_datetime_time_fields_compose(
    const tkui_datetime_state *state, int hour, int minute, int period, tkui_time *result);
#ifdef __cplusplus
}
#endif
#endif
