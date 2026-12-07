/** @file tkui_calendar_input.c @brief General keyboard navigation of Calendar days and periods. */
#include "tkui_calendar_input.h"
#include "tkui_date.h"
#include <float.h>

int tkui_core_calendar_wheel(const tkui_calendar_state *state,
                             double remainder,
                             double delta,
                             int *pages,
                             double *next_remainder)
{
    double total;
    int steps, count, direction, lower = 0, upper;
    if (!pages || !next_remainder || remainder != remainder || remainder <= -1 || remainder >= 1 ||
        !delta || delta != delta || delta > DBL_MAX || delta < -DBL_MAX ||
        !tkui_core_calendar_can_browse(state, 0))
    {
        return 0;
    }
    total = remainder - delta;
    /* Even the full range 0001..9999 contains less than 120000 monthly pages. */
    if (total > 120000)
    {
        total = 120000;
    }
    if (total < -120000)
    {
        total = -120000;
    }
    steps = (int)total;
    direction = steps < 0 ? -1 : 1;
    count = steps < 0 ? -steps : steps;
    upper = count;
    /* The binary search reaches the limit in a limited number of checks even with FLT_MAX. */
    while (lower < upper)
    {
        int middle = lower + (upper - lower + 1) / 2;
        if (tkui_core_calendar_can_browse(state, middle * direction))
        {
            lower = middle;
        }
        else
        {
            upper = middle - 1;
        }
    }
    *pages = lower * direction;
    *next_remainder = lower < count ? 0 : total - steps;
    return 1;
}

/**
 * @brief Checks the semi-open borders of the rectangle without subtracting coordinates.
 * @param rect Borrowed rectangle, not NULL; empty/inverted areas are not available.
 * @param x Horizontal physical coordinate.
 * @param y Vertical physical coordinate.
 * @return One within the range, otherwise zero; extreme int values are safe.
 */
static int calendar_contains(const tkui_core_rect *rect, int x, int y)
{
    return x >= rect->left && x < rect->right && y >= rect->top && y < rect->bottom;
}

int tkui_core_calendar_hit(const tkui_calendar_state *state,
                           const tkui_calendar_layout *layout,
                           int first_weekday,
                           tkui_date today,
                           int x,
                           int y)
{
    const tkui_core_rect *grid;
    int picker, count, index;
    if (!state || !layout || first_weekday < 0 || first_weekday > 6 ||
        state->view < TKUI_CALENDAR_DAYS || state->view > TKUI_CALENDAR_YEARS ||
        !tkui_core_calendar_month_available(state, state->year, state->month) ||
        !calendar_contains(&layout->bounds, x, y))
    {
        return TKUI_CORE_CALENDAR_NONE;
    }
    if (calendar_contains(&layout->previous, x, y) && tkui_core_calendar_can_browse(state, -1))
    {
        return TKUI_CORE_CALENDAR_PREVIOUS;
    }
    if (calendar_contains(&layout->next, x, y) && tkui_core_calendar_can_browse(state, 1))
    {
        return TKUI_CORE_CALENDAR_NEXT;
    }
    if (state->view != TKUI_CALENDAR_YEARS && calendar_contains(&layout->title, x, y))
    {
        return TKUI_CORE_CALENDAR_HEADER;
    }
    if (state->today_visible && calendar_contains(&layout->today, x, y) &&
        tkui_core_calendar_selectable(state, today))
    {
        return TKUI_CORE_CALENDAR_TODAY;
    }
    picker = state->view != TKUI_CALENDAR_DAYS;
    grid = picker ? &layout->picker : &layout->grid;
    count = picker ? 12 : 42;
    if (!calendar_contains(grid, x, y))
    {
        return TKUI_CORE_CALENDAR_NONE;
    }
    for (index = 0; index < count; ++index)
    {
        tkui_core_rect cell;
        tkui_date date;
        if (!tkui_core_calendar_cell_rect(grid, picker, index, &cell) ||
            !calendar_contains(&cell, x, y))
        {
            continue;
        }
        if (picker ? tkui_core_calendar_picker_selectable(state, index)
                   : (tkui_core_calendar_cell_date(state, first_weekday, index, &date) &&
                      tkui_core_calendar_selectable(state, date)))
        {
            return index;
        }
        break;
    }
    return TKUI_CORE_CALENDAR_NONE;
}

/**
 * @brief Finds the focus of the month/year with skipping the inaccessible cells in the direction of the command.
 * @param state Borrowed valid model MONTHS/YEARS, not NULL.
 * @param key The LEFT..END command; for the rest, returns NONE.
 * @param result Required initialized output with action NONE, not NULL.
 * @return Returns nothing; only FOCUS/value if an available target is found.
 */
static void calendar_picker_focus(const tkui_calendar_state *state,
                                  tkui_calendar_key_command key,
                                  tkui_calendar_key_result *result)
{
    int index = state->picker_index;
    int delta;
    switch (key)
    {
        case TKUI_CALENDAR_KEY_LEFT:
            delta = -1;
            break;
        case TKUI_CALENDAR_KEY_RIGHT:
            delta = 1;
            break;
        case TKUI_CALENDAR_KEY_UP:
            delta = -3;
            break;
        case TKUI_CALENDAR_KEY_DOWN:
            delta = 3;
            break;
        case TKUI_CALENDAR_KEY_HOME:
            index = -1;
            delta = 1;
            break;
        case TKUI_CALENDAR_KEY_END:
            index = 12;
            delta = -1;
            break;
        default:
            return;
    }
    /* An invalid model index is not involved in the addition, except for an int overflow. */
    if (index < -1 || index > 12)
    {
        return;
    }
    index += delta;
    while (index >= 0 && index < 12 && !tkui_core_calendar_picker_selectable(state, index))
    {
        index += delta;
    }
    if (index >= 0 && index < 12 && tkui_core_calendar_picker_selectable(state, index))
    {
        result->action = TKUI_CALENDAR_ACTION_FOCUS;
        result->value = index;
    }
}

/**
 * @brief Calculates the selected date by a command of days with the saturation of Gregorian boundaries.
 * @param state Borrowed valid model of days, not NULL.
 * @param key The LEFT..PAGE_DOWN command.
 * @param control A non-zero value means Ctrl.
 * @param shift A non-zero value means Shift.
 * @param today Local date validated for Ctrl+Home; not used in other cases.
 * @return Existing date limited by the model inclusion range.
 */
static tkui_date calendar_day_target(const tkui_calendar_state *state,
                                     tkui_calendar_key_command key,
                                     int control,
                                     int shift,
                                     tkui_date today)
{
    tkui_date date = state->date;
    int delta = 0;
    switch (key)
    {
        case TKUI_CALENDAR_KEY_LEFT:
            delta = -1;
            break;
        case TKUI_CALENDAR_KEY_RIGHT:
            delta = 1;
            break;
        case TKUI_CALENDAR_KEY_UP:
            delta = -7;
            break;
        case TKUI_CALENDAR_KEY_DOWN:
            delta = 7;
            break;
        case TKUI_CALENDAR_KEY_HOME:
            date = control ? today : (tkui_date){ state->year, state->month, 1 };
            break;
        case TKUI_CALENDAR_KEY_END:
            date.year = state->year;
            date.month = state->month;
            date.day = tkui_core_date_days_in_month(date.year, date.month);
            break;
        case TKUI_CALENDAR_KEY_PAGE_UP:
        case TKUI_CALENDAR_KEY_PAGE_DOWN:
            date = tkui_core_date_shift_months(
                date, (key == TKUI_CALENDAR_KEY_PAGE_UP ? -1 : 1) * (control || shift ? 12 : 1));
            break;
        default:
            break;
    }
    if (delta)
    {
        int ordinal = tkui_core_date_ordinal(date) + delta;
        if (ordinal < 1)
        {
            ordinal = 1;
        }
        if (ordinal > TKUI_CORE_DATE_LAST_ORDINAL)
        {
            ordinal = TKUI_CORE_DATE_LAST_ORDINAL;
        }
        date = tkui_core_date_from_ordinal(ordinal);
    }
    if (tkui_core_date_compare(date, state->minimum) < 0)
    {
        date = state->minimum;
    }
    if (tkui_core_date_compare(date, state->maximum) > 0)
    {
        date = state->maximum;
    }
    return date;
}

int tkui_core_calendar_key(const tkui_calendar_state *state,
                           tkui_calendar_key_command key,
                           int control,
                           int shift,
                           tkui_date today,
                           tkui_calendar_key_result *result)
{
    tkui_calendar_key_result next = { 0 };
    if (!state || !result || key < TKUI_CALENDAR_KEY_LEFT || key > TKUI_CALENDAR_KEY_ESCAPE ||
        state->view < TKUI_CALENDAR_DAYS || state->view > TKUI_CALENDAR_YEARS ||
        !tkui_core_calendar_selectable(state, state->date) ||
        !tkui_core_calendar_month_available(state, state->year, state->month))
    {
        return 0;
    }
    if (control && (key == TKUI_CALENDAR_KEY_UP || key == TKUI_CALENDAR_KEY_DOWN))
    {
        int view = state->view + (key == TKUI_CALENDAR_KEY_UP ? 1 : -1);
        if (view >= TKUI_CALENDAR_DAYS && view <= TKUI_CALENDAR_YEARS)
        {
            next.action = TKUI_CALENDAR_ACTION_VIEW;
            next.value = view;
        }
    }
    else if (state->view != TKUI_CALENDAR_DAYS)
    {
        if (key == TKUI_CALENDAR_KEY_ESCAPE)
        {
            next.action = TKUI_CALENDAR_ACTION_VIEW;
            next.value = state->view - 1;
        }
        else if (key == TKUI_CALENDAR_KEY_PAGE_UP || key == TKUI_CALENDAR_KEY_PAGE_DOWN)
        {
            next.action = TKUI_CALENDAR_ACTION_BROWSE;
            next.value = key == TKUI_CALENDAR_KEY_PAGE_UP ? -1 : 1;
        }
        else if (key == TKUI_CALENDAR_KEY_ENTER)
        {
            if (tkui_core_calendar_picker_selectable(state, state->picker_index))
            {
                next.action = TKUI_CALENDAR_ACTION_PERIOD;
                next.value = state->picker_index;
            }
        }
        else
        {
            calendar_picker_focus(state, key, &next);
        }
    }
    else if (key == TKUI_CALENDAR_KEY_ESCAPE)
    {
        return 0;
    }
    else if (key == TKUI_CALENDAR_KEY_ENTER)
    {
        next.action = TKUI_CALENDAR_ACTION_ACTIVATE;
        next.date = state->date;
    }
    else
    {
        if (key == TKUI_CALENDAR_KEY_HOME && control && !tkui_core_date_valid(today))
        {
            return 0;
        }
        next.action = TKUI_CALENDAR_ACTION_DATE;
        next.date = calendar_day_target(state, key, control, shift, today);
    }
    *result = next;
    return 1;
}
