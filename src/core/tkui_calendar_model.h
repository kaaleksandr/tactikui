/** @file tkui_calendar_model.h @brief Projection of dates and availability of Calendar periods without OS. */
#ifndef TACTIK_CORE_CALENDAR_MODEL_H
#define TACTIK_CORE_CALENDAR_MODEL_H
#include "tkui_widget_state.h"
#ifdef __cplusplus
extern "C"
{
#endif

/**
 * @brief Checks for the existence of a date and an inclusive Calendar range.
 * @param state Borrowing model with existing minimum<=maximum, not NULL.
 * @param date Validated fields; any int values are allowed.
 * @return Unit for allowed date, zero for NULL/invalid date/range.
 */
int tkui_core_calendar_selectable(const tkui_calendar_state *state, tkui_date date);

/**
 * @brief Checks for at least one allowed day per month.
 * @param state Borrowing model with inclusive range, not NULL.
 * @param year Year 1..9999; incorrect values are rejected.
 * @param month Month 1..12; incorrect values are rejected.
 * @return Unit for crossing month, otherwise zero, including invalid range/NULL.
 */
int tkui_core_calendar_month_available(const tkui_calendar_state *state, int year, int month);

/**
 * @brief Checks for at least one allowed day per year.
 * @param state Borrowing model with inclusive range, not NULL.
 * @param year Year 1..9999; incorrect values are rejected.
 * @return Unit for leap year, otherwise zero, including invalid range/NULL.
 */
int tkui_core_calendar_year_available(const tkui_calendar_state *state, int year);

/**
 * @brief Projects the month/year selection cell to the first day of the period.
 * @param state Borrowed model with year 1..9999 and view MONTHS/YEARS, not NULL.
 * @param index Cell number 0..11; adjacent years outside the range 1..9999 are rejected.
 * @param result Required output; saved on failure, minimum/maximum range does not filter.
 * @return Unit when writing date, otherwise zero, including NULL/invalid view/year/index.
 */
int tkui_core_calendar_picker_item(const tkui_calendar_state *state, int index, tkui_date *result);

/**
 * @brief Checks the intersection of the month/year selector cell with the allowed range.
 * @param state Borrowed model with year 1..9999, view MONTHS/YEARS and range, not NULL.
 * @param index Cell number 0..11; other values are not available.
 * @return Unit for available cell, otherwise zero, including invalid model/NULL.
 */
int tkui_core_calendar_picker_selectable(const tkui_calendar_state *state, int index);

/**
 * @brief Normalizes picker_index to the nearest available cell with the lower index priority.
 * @param state Changeable model MONTHS/YEARS with inclusive range, not NULL.
 * @return One if an available index is selected; zero if no targets/model is incorrect.
 *     Negative source index is searched from zero, too large from eleven.
 */
int tkui_core_calendar_normalize_picker(tkui_calendar_state *state);

/**
 * @brief Calculates the ordinal day of the first cell in the six-week grid.
 * @param state Borrowed model with displayed year 1..9999 and month 1..12, not NULL.
 * @param first_weekday First day of the week 0=Monday..6=Sunday, already allowed by the adapter.
 * @param result Mandatory output of the business day; may be negative until 01.01.0001.
 * @return 1 on success, otherwise zero with result saved, including NULL/invalid fields.
 */
int tkui_core_calendar_grid_first(const tkui_calendar_state *state, int first_weekday, int *result);

/**
 * @brief Projects the days cell to an existing date without filtering the custom range.
 * @param state Borrowed model with displayed year/month, not NULL.
 * @param first_weekday First day of week 0..6, already resolved by the adapter.
 * @param index Day number 0..41; other values are rejected.
 * @param result Required exit; saved if fields/indexes are incorrect or exit beyond 0001..9999.
 * @return One if writing a date, otherwise zero, including NULL.
 */
int tkui_core_calendar_cell_date(const tkui_calendar_state *state,
                                 int first_weekday,
                                 int index,
                                 tkui_date *result);

/**
 * @brief Checks the page count: month/year/decade according to view.
 * @param state Borrowed model with valid year, month, view, and range, not NULL.
 * @param pages A number of characters for pages, including INT_MIN/INT_MAX; zero checks the current page.
 * @return One if target page intersects with range, otherwise zero. Does not change selected
 *     date, display period, focus, and gestures; no memory is allocated.
 */
int tkui_core_calendar_can_browse(const tkui_calendar_state *state, int pages);

/**
 * @brief Moves the displayed period without changing the selected date and gestures.
 * @param state A modifiable model with valid year/month/view and range, not NULL.
 * @param pages Number of characters in pages, including INT_MIN/INT_MAX; zero is allowed.
 * @return One if transition is allowed, otherwise zero without change; no memory is allocated.
 *     In MONTHS/YEARS the month is limited by the range, the focus index is normalized.
 */
int tkui_core_calendar_browse(tkui_calendar_state *state, int pages);

/**
 * @brief Initializes the period focus by the displayed month/year.
 * @param state A changeable model MONTHS/YEARS with a range, not NULL.
 * @return One when focus is available; zero no change when wrong model/blank page.
 */
int tkui_core_calendar_initialize_picker(tkui_calendar_state *state);

/**
 * @brief Changes the level of Calendar, clearing the wheel balance and setting the period focus.
 * @param state A valid model with an available display month, not NULL.
 * @param view DAYS/MONTHS/YEARS level; other values are ignored.
 * @return 1 on success, including the previous view; zero on incorrect fields. Repeating the
 *     previous view preserves wheel/index; the selected date and gestures are not changed.
 */
int tkui_core_calendar_set_view(tkui_calendar_state *state, tkui_calendar_view view);

/**
 * @brief Confirms the available month/year and moves one level down without selecting a date.
 * @param state A changeable MONTHS/YEARS model with a valid display month, not NULL.
 * @param index Number of the confirmed cell 0..11.
 * @return One on success; zero without change on inaccessible cell/invalid fields. Reset wheel;
 *     on YEARS->MONTHS initializes month focus.
 */
int tkui_core_calendar_choose_period(tkui_calendar_state *state, int index);

/**
 * @brief Accepts a valid date and displays its month at the day level.
 * @param state A modifiable model with a valid range, not NULL.
 * @param date An existing date within the range; other values are rejected.
 * @return One on success, zero on failure; period index becomes month-1. Wheel, gestures and
 *     events remain unchanged; memory is not allocated.
 */
int tkui_core_calendar_set_date(tkui_calendar_state *state, tkui_date date);

/**
 * @brief Displays the allowed month at the day level, keeping the selected date.
 * @param state A modifiable model with a valid range, not NULL.
 * @param year Year 1..9999; other values are rejected.
 * @param month Month 1..12 containing at least one valid date.
 * @return One on success, zero on failure; period index becomes month-1. Wheel, gestures and
 *     events remain unchanged; memory is not allocated.
 */
int tkui_core_calendar_set_displayed_month(tkui_calendar_state *state, int year, int month);

/**
 * @brief Changes the inclusion range, narrows the selection, and preserves the acceptable view.
 * @param state Changed valid Calendar model, not NULL.
 * @param minimum Borrowing the existing lower limit or NULL for 01.01.0001.
 * @param maximum Borrowed existing upper limit or NULL for 31.12.9999.
 * @return One on success, zero without change on incorrect fields/border order/NULL state.
 *     Borders can be specified in state. Unavailable view is moved to the selected date; period
 *     focus is normalized, wheel/gestures/events are not changed, memory is not allocated.
 */
int tkui_core_calendar_set_range(tkui_calendar_state *state,
                                 const tkui_date *minimum,
                                 const tkui_date *maximum);
#ifdef __cplusplus
}
#endif
#endif
