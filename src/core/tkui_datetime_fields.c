/** @file tkui_datetime_fields.c @brief Projecting working lists of date and time without OS. */
#include "tkui_datetime_fields.h"
#include "tkui_calendar_model.h"
#include "tkui_datetime_model.h"
#include "tkui_date.h"

int tkui_core_datetime_date_field_range(const tkui_calendar_state *calendar,
                                        tkui_date date,
                                        tkui_datetime_date_field field,
                                        tkui_datetime_field_range *result)
{
    tkui_datetime_field_range range;
    if (!result || !tkui_core_calendar_selectable(calendar, date))
    {
        return 0;
    }
    if (field == TKUI_DATETIME_YEAR)
    {
        range.first = calendar->minimum.year;
        range.last = calendar->maximum.year;
        range.selected = date.year;
    }
    else if (field == TKUI_DATETIME_MONTH)
    {
        range.first = date.year == calendar->minimum.year ? calendar->minimum.month : 1;
        range.last = date.year == calendar->maximum.year ? calendar->maximum.month : 12;
        range.selected = date.month;
    }
    else if (field == TKUI_DATETIME_DAY)
    {
        range.first = date.year == calendar->minimum.year && date.month == calendar->minimum.month
                          ? calendar->minimum.day
                          : 1;
        range.last = date.year == calendar->maximum.year && date.month == calendar->maximum.month
                         ? calendar->maximum.day
                         : tkui_core_date_days_in_month(date.year, date.month);
        range.selected = date.day;
    }
    else
    {
        return 0;
    }
    *result = range;
    return 1;
}

/**
 * @brief Checks the settings of the time lists without reading has_value and the saved time.
 * @param state Borrowed model or NULL.
 * @return Unit for step 1..59 and one of the two clock formats; otherwise zero.
 */
static int datetime_time_settings_valid(const tkui_datetime_state *state)
{
    return state && state->minute_increment >= 1 && state->minute_increment <= 59 &&
           (state->clock == TKUI_CLOCK_12_HOUR || state->clock == TKUI_CLOCK_24_HOUR);
}

int tkui_core_datetime_time_field_range(const tkui_datetime_state *state,
                                        tkui_time time,
                                        tkui_datetime_time_field field,
                                        tkui_datetime_time_range *result)
{
    tkui_datetime_time_range range;
    if (!result || !datetime_time_settings_valid(state) || time.hour < 0 || time.hour > 23 ||
        time.minute < 0 || time.minute > 59)
    {
        return 0;
    }
    range.step = 1;
    if (field == TKUI_DATETIME_HOUR)
    {
        range.first = state->clock == TKUI_CLOCK_12_HOUR ? 1 : 0;
        range.last = range.first ? 12 : 23;
        range.selected = time.hour;
        if (range.first)
        {
            range.selected = time.hour % 12;
            if (!range.selected)
            {
                range.selected = 12;
            }
        }
    }
    else if (field == TKUI_DATETIME_MINUTE)
    {
        range.first = 0;
        range.last = 59;
        range.step = state->minute_increment;
        range.selected = time.minute - time.minute % range.step;
    }
    else if (field == TKUI_DATETIME_PERIOD)
    {
        range.first = 0;
        range.last = 1;
        range.selected = time.hour / 12;
    }
    else
    {
        return 0;
    }
    *result = range;
    return 1;
}

int tkui_core_datetime_time_fields_compose(
    const tkui_datetime_state *state, int hour, int minute, int period, tkui_time *result)
{
    tkui_time time;
    if (!result || !datetime_time_settings_valid(state) || minute < 0 || minute > 59 ||
        minute % state->minute_increment)
    {
        return 0;
    }
    if (state->clock == TKUI_CLOCK_12_HOUR)
    {
        if (hour < 1 || hour > 12 || period < 0 || period > 1)
        {
            return 0;
        }
        /* Both half-days include 12, but midnight is stored as the zero hour. */
        time.hour = hour % 12 + period * 12;
    }
    else
    {
        if (hour < 0 || hour > 23)
        {
            return 0;
        }
        time.hour = hour;
    }
    time.minute = minute;
    *result = time;
    return 1;
}

int tkui_core_datetime_date_field_select(const tkui_calendar_state *calendar,
                                         tkui_date date,
                                         tkui_datetime_date_field field,
                                         int value,
                                         tkui_date *result)
{
    tkui_datetime_field_range range;
    int days;
    if (!result || !tkui_core_datetime_date_field_range(calendar, date, field, &range) ||
        value < range.first || value > range.last)
    {
        return 0;
    }
    if (field == TKUI_DATETIME_YEAR)
    {
        date.year = value;
    }
    else if (field == TKUI_DATETIME_MONTH)
    {
        date.month = value;
    }
    else
    {
        date.day = value;
    }
    /* Changing the senior part first corrects 29/30/31, then takes into account partial years. */
    days = tkui_core_date_days_in_month(date.year, date.month);
    if (date.day > days)
    {
        date.day = days;
    }
    *result = tkui_core_datetime_clamp_date(calendar, date);
    return 1;
}
