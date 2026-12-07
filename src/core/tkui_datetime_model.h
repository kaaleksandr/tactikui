/** @file tkui_datetime_model.h @brief Optional DatePicker/TimePicker values without OS. */
#ifndef TACTIK_CORE_DATETIME_MODEL_H
#define TACTIK_CORE_DATETIME_MODEL_H
#include "tkui_widget_state.h"
#ifdef __cplusplus
extern "C"
{
#endif

/**
 * @brief Limits the existing date to the inclusive range of the field.
 * @param calendar Borrowing model with existing ordered boundaries, not NULL.
 * @param date Existing date 0001..9999 without time/time zone.
 * @return The base date or nearest limit; no model changes, no memory allocated.
 */
tkui_date tkui_core_datetime_clamp_date(const tkui_calendar_state *calendar, tkui_date date);

/**
 * @brief Sets or clears the date without changing the displayed period and gestures.
 * @param calendar A modifiable model with a valid range, not NULL.
 * @param state The variable attribute is optional, not NULL.
 * @param date Borrowing date 0001..9999 or NULL for clearing; alias calendar.date is acceptable.
 * @return One on success, zero on failure. Date is limited to a range; NULL clears has_value,
 *     keeping the previous date. Resources and events are not created.
 */
int tkui_core_datetime_set_date(tkui_calendar_state *calendar,
                                tkui_datetime_state *state,
                                const tkui_date *date);

/**
 * @brief Changes the range and limits it to the stored date, including the empty field.
 * @param calendar A modifiable model with an existing saved date, not NULL.
 * @param minimum Borrowing date is either NULL for 01.01.0001; calendar field aliases are allowed.
 * @param maximum Borrowing date is not less than minimum or NULL for 31.12.9999; alias is acceptable.
 * @return One on success, zero without writing on failure; period/gestures are retained. Memory
 *     is not allocated, optional values and events are not changed.
 */
int tkui_core_datetime_set_range(tkui_calendar_state *calendar,
                                 const tkui_date *minimum,
                                 const tkui_date *maximum);

/**
 * @brief Sets or clears the local time, rounding minutes down to the current step.
 * @param state Changeable model with minute_increment 1..59, not NULL.
 * @param time Borrowing time hour=0..23/minute=0..59 or NULL; alias state.time is allowed.
 * @return 1 on success, zero without writing on failure. NULL clears has_value, saving time;
 *     memory, system clock, and events are not used.
 */
int tkui_core_datetime_set_time(tkui_datetime_state *state, const tkui_time *time);

/**
 * @brief Changes the increment of minutes and rounds down the saved time, including the empty field.
 * @param state A modifiable model with a valid saved time, not NULL.
 * @param increment Step in minutes 1..59; divisible by 60 is not required.
 * @return One on success, zero without writing on failure; has_value and clock format are preserved.
 */
int tkui_core_datetime_set_minute_increment(tkui_datetime_state *state, int increment);
/**
 * @brief Prepares independent working values for popup without changing the committed model.
 * @param calendar Borrowing date and allowed range, not NULL.
 * @param state Borrowing time and minute step 1..59, not NULL.
 * @param today The local date of the clock adapter; used only for an empty field.
 * @param now The local time of the clock adapter; used only for an empty field.
 * @param date Required output of working date; alias calendar.date allowed.
 * @param time Required workout time; alias state.time allowed.
 * @return One on success, zero without writing on false arguments. Date is limited to range,
 *     minutes are rounded down; memory, system clock and events are not used. For individual
 *     outputs the pattern is preserved, popup cancellation does not require a rollback of the
 *     value.
 */
int tkui_core_datetime_begin(const tkui_calendar_state *calendar,
                             const tkui_datetime_state *state,
                             tkui_date today,
                             tkui_time now,
                             tkui_date *date,
                             tkui_time *time);

/**
 * @brief Accepts or clears the picker value and determines the need for CHANGE.
 * @param calendar A modifiable date model with a valid range, not NULL.
 * @param state The model is optional and time-variable, not NULL.
 * @param kind DATE_PICKER, CALENDAR_DATE_PICKER or TIME_PICKER.
 * @param date Existing date if date field is validated; otherwise ignored, NULL allowed. Alias
 *     calendar.date allowed; value is limited by range.
 * @param time Local time if TIME_PICKER is confirmed; otherwise ignored, NULL allowed. Alias
 *     state.time allowed; minutes rounded down by step 1..59.
 * @param has_value A non-zero value confirms the selection, a zero clears, keeping the previous date/time.
 * @param changed Mandatory output 0/1, not intersecting with models: whether the value has changed.
 * @return One on success, zero on failure. Calendar period, settings, and gestures are
 *     preserved; resources and events are not created. The adapter publishes the frame before
 *     events are delivered.
 */
int tkui_core_datetime_accept(tkui_calendar_state *calendar,
                              tkui_datetime_state *state,
                              tkui_widget_kind kind,
                              const tkui_date *date,
                              const tkui_time *time,
                              int has_value,
                              int *changed);

#ifdef __cplusplus
}
#endif
#endif
