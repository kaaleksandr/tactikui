/** @file tkui_calendar_model.c @brief Locale-independent Calendar date projections. */
#include "tkui_calendar_model.h"
#include "tkui_date.h"
#include <stdint.h>

/**
 * @brief Checks the inclusion range before period comparisons.
 * @param state Borrowed model or NULL.
 * @return Unit for existing ordered boundaries 0001..9999, otherwise zero.
 */
static int calendar_range_valid(const tkui_calendar_state *state)
{
    return state && tkui_core_date_valid(state->minimum) && tkui_core_date_valid(state->maximum) &&
           tkui_core_date_compare(state->minimum, state->maximum) <= 0;
}

int tkui_core_calendar_selectable(const tkui_calendar_state *state, tkui_date date)
{
    return calendar_range_valid(state) && tkui_core_date_valid(date) &&
           tkui_core_date_compare(date, state->minimum) >= 0 &&
           tkui_core_date_compare(date, state->maximum) <= 0;
}

int tkui_core_calendar_month_available(const tkui_calendar_state *state, int year, int month)
{
    tkui_date first = { year, month, 1 };
    tkui_date last = first;
    if (!calendar_range_valid(state) || !tkui_core_date_valid(first))
    {
        return 0;
    }
    last.day = tkui_core_date_days_in_month(year, month);
    return tkui_core_date_compare(last, state->minimum) >= 0 &&
           tkui_core_date_compare(first, state->maximum) <= 0;
}

int tkui_core_calendar_year_available(const tkui_calendar_state *state, int year)
{
    return calendar_range_valid(state) && year >= 1 && year <= 9999 &&
           year >= state->minimum.year && year <= state->maximum.year;
}

int tkui_core_calendar_picker_item(const tkui_calendar_state *state, int index, tkui_date *result)
{
    tkui_date date;
    if (!state || !result || index < 0 || index >= 12 || state->year < 1 || state->year > 9999 ||
        (state->view != TKUI_CALENDAR_MONTHS && state->view != TKUI_CALENDAR_YEARS))
    {
        return 0;
    }
    date.day = 1;
    date.month = 1;
    if (state->view == TKUI_CALENDAR_MONTHS)
    {
        date.year = state->year;
        date.month = index + 1;
    }
    else
    {
        date.year = state->year / 10 * 10 - 1 + index;
    }
    if (date.year < 1 || date.year > 9999)
    {
        return 0;
    }
    *result = date;
    return 1;
}

int tkui_core_calendar_picker_selectable(const tkui_calendar_state *state, int index)
{
    tkui_date date;
    if (!tkui_core_calendar_picker_item(state, index, &date))
    {
        return 0;
    }
    return state->view == TKUI_CALENDAR_MONTHS
               ? tkui_core_calendar_month_available(state, date.year, date.month)
               : tkui_core_calendar_year_available(state, date.year);
}

int tkui_core_calendar_normalize_picker(tkui_calendar_state *state)
{
    int distance, index;
    if (!state)
    {
        return 0;
    }
    index = state->picker_index;
    if (index < 0)
    {
        index = 0;
    }
    if (index > 11)
    {
        index = 11;
    }
    for (distance = 0; distance < 12; ++distance)
    {
        if (tkui_core_calendar_picker_selectable(state, index - distance))
        {
            state->picker_index = index - distance;
            return 1;
        }
        if (tkui_core_calendar_picker_selectable(state, index + distance))
        {
            state->picker_index = index + distance;
            return 1;
        }
    }
    return 0;
}

int tkui_core_calendar_grid_first(const tkui_calendar_state *state, int first_weekday, int *result)
{
    tkui_date date;
    int ordinal;
    if (!state || !result || first_weekday < 0 || first_weekday > 6)
    {
        return 0;
    }
    date.year = state->year;
    date.month = state->month;
    date.day = 1;
    ordinal = tkui_core_date_ordinal(date);
    if (!ordinal)
    {
        return 0;
    }
    *result = ordinal - ((ordinal - 1) % 7 - first_weekday + 7) % 7;
    return 1;
}

int tkui_core_calendar_cell_date(const tkui_calendar_state *state,
                                 int first_weekday,
                                 int index,
                                 tkui_date *result)
{
    tkui_date date;
    int first;
    if (!result || index < 0 || index >= 42 ||
        !tkui_core_calendar_grid_first(state, first_weekday, &first))
    {
        return 0;
    }
    /* The maximum ordinal day plus 41 is still placed in int. */
    date = tkui_core_date_from_ordinal(first + index);
    if (!date.year)
    {
        return 0;
    }
    *result = date;
    return 1;
}

int tkui_core_calendar_can_browse(const tkui_calendar_state *state, int pages)
{
    int64_t index;
    if (!calendar_range_valid(state) || state->year < 1 || state->year > 9999 || state->month < 1 ||
        state->month > 12 || state->view < TKUI_CALENDAR_DAYS || state->view > TKUI_CALENDAR_YEARS)
    {
        return 0;
    }
    if (state->view == TKUI_CALENDAR_MONTHS)
    {
        index = (int64_t)state->year + pages;
        return index >= 1 && index <= 9999 && tkui_core_calendar_year_available(state, (int)index);
    }
    if (state->view == TKUI_CALENDAR_YEARS)
    {
        int64_t first = state->year / 10 * 10 + (int64_t)pages * 10;
        int64_t last = first + 9;
        return first <= 9999 && last >= 1 && last >= state->minimum.year &&
               first <= state->maximum.year;
    }
    index = (int64_t)(state->year - 1) * 12 + state->month - 1 + pages;
    return index >= 0 && index < 119988 &&
           tkui_core_calendar_month_available(state, (int)(index / 12) + 1, (int)(index % 12) + 1);
}

/**
 * @brief Limits the month to the range boundaries after changing the displayed year.
 * @param state A changeable valid model with a year within the range, not NULL.
 * @return Returns nothing; the selected date is not changed.
 */
static void calendar_clamp_month(tkui_calendar_state *state)
{
    if (state->year == state->minimum.year && state->month < state->minimum.month)
    {
        state->month = state->minimum.month;
    }
    if (state->year == state->maximum.year && state->month > state->maximum.month)
    {
        state->month = state->maximum.month;
    }
}

int tkui_core_calendar_browse(tkui_calendar_state *state, int pages)
{
    int64_t index;
    if (!tkui_core_calendar_can_browse(state, pages))
    {
        return 0;
    }
    if (state->view == TKUI_CALENDAR_DAYS)
    {
        index = (int64_t)(state->year - 1) * 12 + state->month - 1 + pages;
        state->year = (int)(index / 12) + 1;
        state->month = (int)(index % 12) + 1;
    }
    else
    {
        /* can_browse checks the decade, but the cursor itself can go beyond the edge of the range. */
        index = state->year + (int64_t)pages * (state->view == TKUI_CALENDAR_YEARS ? 10 : 1);
        if (index < state->minimum.year)
        {
            index = state->minimum.year;
        }
        if (index > state->maximum.year)
        {
            index = state->maximum.year;
        }
        state->year = (int)index;
        calendar_clamp_month(state);
        tkui_core_calendar_normalize_picker(state);
    }
    return 1;
}

int tkui_core_calendar_initialize_picker(tkui_calendar_state *state)
{
    tkui_calendar_state next;
    if (!calendar_range_valid(state) || state->year < 1 || state->year > 9999 || state->month < 1 ||
        state->month > 12 ||
        (state->view != TKUI_CALENDAR_MONTHS && state->view != TKUI_CALENDAR_YEARS))
    {
        return 0;
    }
    next = *state;
    next.picker_index = next.view == TKUI_CALENDAR_MONTHS ? next.month - 1 : next.year % 10 + 1;
    if (!tkui_core_calendar_normalize_picker(&next))
    {
        return 0;
    }
    *state = next;
    return 1;
}

int tkui_core_calendar_set_view(tkui_calendar_state *state, tkui_calendar_view view)
{
    tkui_calendar_state next;
    if (!state || view < TKUI_CALENDAR_DAYS || view > TKUI_CALENDAR_YEARS ||
        state->view < TKUI_CALENDAR_DAYS || state->view > TKUI_CALENDAR_YEARS ||
        !tkui_core_calendar_month_available(state, state->year, state->month))
    {
        return 0;
    }
    if (state->view == view)
    {
        return 1;
    }
    next = *state;
    next.view = view;
    next.wheel = 0;
    if (view != TKUI_CALENDAR_DAYS && !tkui_core_calendar_initialize_picker(&next))
    {
        return 0;
    }
    *state = next;
    return 1;
}

int tkui_core_calendar_choose_period(tkui_calendar_state *state, int index)
{
    tkui_calendar_state next;
    tkui_date item;
    if (!state || state->month < 1 || state->month > 12 ||
        !tkui_core_calendar_picker_selectable(state, index) ||
        !tkui_core_calendar_picker_item(state, index, &item))
    {
        return 0;
    }
    next = *state;
    next.year = item.year;
    if (next.view == TKUI_CALENDAR_MONTHS)
    {
        next.month = item.month;
    }
    else
    {
        calendar_clamp_month(&next);
    }
    if (!tkui_core_calendar_set_view(&next, (tkui_calendar_view)(next.view - 1)))
    {
        return 0;
    }
    *state = next;
    return 1;
}

int tkui_core_calendar_set_date(tkui_calendar_state *state, tkui_date date)
{
    if (!tkui_core_calendar_selectable(state, date))
    {
        return 0;
    }
    state->date = date;
    state->year = date.year;
    state->month = date.month;
    state->view = TKUI_CALENDAR_DAYS;
    state->picker_index = date.month - 1;
    return 1;
}

int tkui_core_calendar_set_displayed_month(tkui_calendar_state *state, int year, int month)
{
    if (!tkui_core_calendar_month_available(state, year, month))
    {
        return 0;
    }
    state->year = year;
    state->month = month;
    state->view = TKUI_CALENDAR_DAYS;
    state->picker_index = month - 1;
    return 1;
}

int tkui_core_calendar_set_range(tkui_calendar_state *state,
                                 const tkui_date *minimum,
                                 const tkui_date *maximum)
{
    tkui_calendar_state next;
    tkui_date lower = { 1, 1, 1 }, upper = { 9999, 12, 31 };
    int period_changed = 0;
    if (!state || !tkui_core_date_valid(state->date) || state->year < 1 || state->year > 9999 ||
        state->month < 1 || state->month > 12 || state->view < TKUI_CALENDAR_DAYS ||
        state->view > TKUI_CALENDAR_YEARS)
    {
        return 0;
    }
    /* Copies of both borders are prepared before changing the state, including the aliases of its fields. */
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
    next = *state;
    next.minimum = lower;
    next.maximum = upper;
    if (tkui_core_date_compare(next.date, lower) < 0)
    {
        next.date = lower;
    }
    if (tkui_core_date_compare(next.date, upper) > 0)
    {
        next.date = upper;
    }
    if (!tkui_core_calendar_month_available(&next, next.year, next.month))
    {
        next.year = next.date.year;
        next.month = next.date.month;
        period_changed = 1;
    }
    if (next.view != TKUI_CALENDAR_DAYS)
    {
        if (period_changed)
        {
            tkui_core_calendar_initialize_picker(&next);
        }
        else
        {
            tkui_core_calendar_normalize_picker(&next);
        }
    }
    *state = next;
    return 1;
}
