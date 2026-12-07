/** @file tkui_calendar_input.h @brief Semantic keyboard commands for Calendar without the OS. */
#ifndef TACTIK_CORE_CALENDAR_INPUT_H
#define TACTIK_CORE_CALENDAR_INPUT_H
#include "tkui_calendar_model.h"
#include "tkui_calendar_layout.h"
#ifdef __cplusplus
extern "C"
{
#endif

/** @brief General purpose codes; non-negative values indicate cells at the current level. */
enum
{
    TKUI_CORE_CALENDAR_NONE = -1,
    TKUI_CORE_CALENDAR_PREVIOUS = -2,
    TKUI_CORE_CALENDAR_NEXT = -3,
    TKUI_CORE_CALENDAR_TODAY = -4,
    TKUI_CORE_CALENDAR_HEADER = -5
};

/**
 * @brief Finds the available Calendar part with the same geometry as the renderer.
 * @param state Borrowed valid Calendar model, not NULL.
 * @param layout The borrowed result of the general layout for the corresponding state, not NULL.
 * @param first_weekday The first day of the week allowed by the adapter 0=Monday..6=Sunday.
 * @param today The local date of the adapter; an incorrect date makes the Today button unavailable.
 * @param x Horizontal physical coordinate; any int value is allowed.
 * @param y Vertical physical coordinate; any int value is allowed.
 * @return Day/period index or negative service code; NONE for inaccessible area, NULL/invalid
 *     model. Right/bottom edges are excluded; memory and events are not created. The general
 *     availability of the component and ancestors is checked by the adapter before the call.
 */
int tkui_core_calendar_hit(const tkui_calendar_state *state,
                           const tkui_calendar_layout *layout,
                           int first_weekday,
                           tkui_date today,
                           int x,
                           int y);

/** @brief Adapter commands; ENTER enables Enter/Space, other keys are not passed. */
typedef enum tkui_calendar_key_command
{
    TKUI_CALENDAR_KEY_LEFT,
    TKUI_CALENDAR_KEY_RIGHT,
    TKUI_CALENDAR_KEY_UP,
    TKUI_CALENDAR_KEY_DOWN,
    TKUI_CALENDAR_KEY_HOME,
    TKUI_CALENDAR_KEY_END,
    TKUI_CALENDAR_KEY_PAGE_UP,
    TKUI_CALENDAR_KEY_PAGE_DOWN,
    TKUI_CALENDAR_KEY_ENTER,
    TKUI_CALENDAR_KEY_ESCAPE
} tkui_calendar_key_command;

/** @brief The command effect; NONE means the command processed without changing state. */
typedef enum tkui_calendar_key_action
{
    TKUI_CALENDAR_ACTION_NONE,
    TKUI_CALENDAR_ACTION_DATE,
    TKUI_CALENDAR_ACTION_ACTIVATE,
    TKUI_CALENDAR_ACTION_VIEW,
    TKUI_CALENDAR_ACTION_BROWSE,
    TKUI_CALENDAR_ACTION_FOCUS,
    TKUI_CALENDAR_ACTION_PERIOD
} tkui_calendar_key_action;

/** @brief Independent result; date is required for DATE/ACTIVATE, value for other actions. */
typedef struct tkui_calendar_key_result
{
    tkui_calendar_key_action action;
    tkui_date date;
    int value; /**< VIEW: level; BROWSE: number of pages; FOCUS/PERIOD: index 0..11. */
} tkui_calendar_key_result;

/**
 * @brief Schedules the keyboard action on a single model, without changing the state and events.
 * @param state Borrowed model with valid date/year/month/view and range, not NULL.
 * @param key Semantic command; other values are rejected.
 * @param control A non-zero value means Ctrl is pressed.
 * @param shift A non-zero value means Shift is pressed; only affects Page Up/Down days.
 * @param today Local date of the clock adapter; validity is required only for Ctrl+Home days.
 * @param result Mandatory exit; saved on failure, does not contain pointers.
 * @return Unit for processed command, zero for Escape in days/invalid model/parameters. DATE is
 *     limited to a range, PERIOD does not change the accepted date. Memory is not allocated.
 */
int tkui_core_calendar_key(const tkui_calendar_state *state,
                           tkui_calendar_key_command key,
                           int control,
                           int shift,
                           tkui_date today,
                           tkui_calendar_key_result *result);

/**
 * @brief Schedules a fractional scroll with a limit on available pages without changing the model.
 * @param state Borrowing valid model, not NULL.
 * @param remainder The previous fractional balance in pages, strictly between -1 and 1.
 * @param delta SDL vertical steps: positive value scrolls back; finite, non-zero.
 * @param pages A required output of the available number of characters, not NULL.
 * @param next_remainder Mandatory output of the balance; reset when reaching the edge, not NULL.
 * @return One on success, zero on incorrect arguments with outputs retained. Memory is not
 *     allocated; the adapter publishes the balance only after successful frame preparation.
 */
int tkui_core_calendar_wheel(const tkui_calendar_state *state,
                             double remainder,
                             double delta,
                             int *pages,
                             double *next_remainder);
#ifdef __cplusplus
}
#endif
#endif
