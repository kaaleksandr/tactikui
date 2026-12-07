/** @file tkui_datetime_model.c @brief Net operations of values and ranges of date/time fields. */
#include "tkui_datetime_model.h"
#include "tkui_calendar_model.h"
#include "tkui_date.h"

tkui_date tkui_core_datetime_clamp_date(const tkui_calendar_state *calendar, tkui_date date)
{
    if (tkui_core_date_compare(date, calendar->minimum) < 0)
    {
        return calendar->minimum;
    }
    if (tkui_core_date_compare(date, calendar->maximum) > 0)
    {
        return calendar->maximum;
    }
    return date;
}

int tkui_core_datetime_set_date(tkui_calendar_state *calendar,
                                tkui_datetime_state *state,
                                const tkui_date *date)
{
    if (!calendar || !state || !tkui_core_calendar_selectable(calendar, calendar->minimum) ||
        (date && !tkui_core_date_valid(*date)))
    {
        return 0;
    }
    if (date)
    {
        calendar->date = tkui_core_datetime_clamp_date(calendar, *date);
    }
    state->has_value = date != NULL;
    return 1;
}

int tkui_core_datetime_set_range(tkui_calendar_state *calendar,
                                 const tkui_date *minimum,
                                 const tkui_date *maximum)
{
    tkui_date lower = { 1, 1, 1 }, upper = { 9999, 12, 31 };
    if (!calendar || !tkui_core_date_valid(calendar->date))
    {
        return 0;
    }
    /* First, copy both borders: they can point inside the model being modified. */
    if (minimum)
    {
        lower = *minimum;
    }
    if (maximum)
    {
        upper = *maximum;
    }
    if (!tkui_core_date_valid(lower) || !tkui_core_date_valid(upper) ||
        tkui_core_date_compare(lower, upper) > 0)
    {
        return 0;
    }
    calendar->minimum = lower;
    calendar->maximum = upper;
    calendar->date = tkui_core_datetime_clamp_date(calendar, calendar->date);
    return 1;
}

/**
 * @brief Checks the local time without reading the system clock and locale.
 * @param time Borrowing time, not NULL.
 * @return Unit for hours 0..23 and minutes 0..59, otherwise zero.
 */
static int datetime_time_valid(const tkui_time *time)
{
    return time->hour >= 0 && time->hour <= 23 && time->minute >= 0 && time->minute <= 59;
}

int tkui_core_datetime_set_time(tkui_datetime_state *state, const tkui_time *time)
{
    tkui_time value;
    if (!state || state->minute_increment < 1 || state->minute_increment > 59 ||
        (time && !datetime_time_valid(time)))
    {
        return 0;
    }
    if (time)
    {
        value = *time;
        value.minute -= value.minute % state->minute_increment;
        state->time = value;
    }
    state->has_value = time != NULL;
    return 1;
}

int tkui_core_datetime_set_minute_increment(tkui_datetime_state *state, int increment)
{
    if (!state || increment < 1 || increment > 59 || !datetime_time_valid(&state->time))
    {
        return 0;
    }
    state->minute_increment = increment;
    state->time.minute -= state->time.minute % increment;
    return 1;
}

int tkui_core_datetime_begin(const tkui_calendar_state *calendar,
                             const tkui_datetime_state *state,
                             tkui_date today,
                             tkui_time now,
                             tkui_date *date,
                             tkui_time *time)
{
    tkui_date working_date;
    tkui_time working_time;
    if (!calendar || !state || !date || !time || state->minute_increment < 1 ||
        state->minute_increment > 59 || !tkui_core_calendar_selectable(calendar, calendar->minimum))
    {
        return 0;
    }
    working_date = state->has_value ? calendar->date : today;
    working_time = state->has_value ? state->time : now;
    if (!tkui_core_date_valid(working_date) || !datetime_time_valid(&working_time))
    {
        return 0;
    }
    /* Both working copies are ready for writing: outputs can point inside the source models. */
    working_date = tkui_core_datetime_clamp_date(calendar, working_date);
    working_time.minute -= working_time.minute % state->minute_increment;
    *date = working_date;
    *time = working_time;
    return 1;
}

int tkui_core_datetime_accept(tkui_calendar_state *calendar,
                              tkui_datetime_state *state,
                              tkui_widget_kind kind,
                              const tkui_date *date,
                              const tkui_time *time,
                              int has_value,
                              int *changed)
{
    tkui_calendar_state candidate_calendar;
    tkui_datetime_state candidate_state;
    int different;
    if (!calendar || !state || !changed ||
        (kind != TKUI_DATE_PICKER && kind != TKUI_CALENDAR_DATE_PICKER && kind != TKUI_TIME_PICKER))
    {
        return 0;
    }
    candidate_calendar = *calendar;
    candidate_state = *state;
    if (has_value && ((kind == TKUI_TIME_PICKER && !time) || (kind != TKUI_TIME_PICKER && !date)))
    {
        return 0;
    }
    if (kind == TKUI_TIME_PICKER)
    {
        if (!tkui_core_datetime_set_time(&candidate_state, has_value ? time : NULL))
        {
            return 0;
        }
    }
    else if (!tkui_core_datetime_set_date(
                 &candidate_calendar, &candidate_state, has_value ? date : NULL))
    {
        return 0;
    }
    different = !!state->has_value != candidate_state.has_value;
    if (has_value)
    {
        different |= kind == TKUI_TIME_PICKER
                         ? candidate_state.time.hour != state->time.hour ||
                               candidate_state.time.minute != state->time.minute
                         : tkui_core_date_compare(candidate_calendar.date, calendar->date) != 0;
    }
    /* Publish both models only after checking all inputs, including the alias of the selected value. */
    *calendar = candidate_calendar;
    *state = candidate_state;
    *changed = different;
    return 1;
}
