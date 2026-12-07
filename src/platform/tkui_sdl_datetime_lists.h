/** @file tkui_sdl_datetime_lists.h @brief Independent UTF-8 lists of SDL pickers working parts. */
#ifndef TACTIK_SDL_DATETIME_LISTS_H
#define TACTIK_SDL_DATETIME_LISTS_H
#include "tkui_calendar_locale.h"
#include <tactik/core/tkui_combo_model.h>
#include <tactik/core/tkui_datetime_fields.h>

#ifdef __cplusplus
extern "C"
{
#endif

/** @brief Inputs are borrowed only until create returns; working values are passed by copies. */
typedef struct tkui_sdl_datetime_lists_options
{
    const tkui_calendar_state *calendar;
    const tkui_datetime_state *datetime;
    tkui_widget_kind kind;
    tkui_date date;
    tkui_time time;
    const char *locale;
} tkui_sdl_datetime_lists_options;

/**
 * @brief A snapshot of all three lists, including hidden, no-window and callbacks.
 * @note For date field=YEAR/MONTH/DAY, for time HOUR/MINUTE/PERIOD. order[0..count) contains
 * only the visible parts in the locale order or hours/minutes/period. selected[field] — index;
 * the value of the item is first[field] + index * step[field]. User data is always NULL.
 * date/time does not change the confirmed caller model.
 */
typedef struct tkui_sdl_datetime_lists
{
    tkui_combo_model fields[3];
    tkui_calendar_locale *locale;
    tkui_date date;
    tkui_time time;
    tkui_widget_kind kind;
    int order[3], count;
    int selected[3], first[3], step[3];
} tkui_sdl_datetime_lists;

/**
 * @brief Copies the locale and the permissible lists of parts of the independent working value.
 * @param options Borrowing inputs, not NULL; calendar/datetime required. kind — DATE_PICKER or
 *     TIME_PICKER. For date, date must be in the range, date_fields — a valid non-empty mask.
 *     For time, hour=0..23, minute=0..59, clock — 12/24 hours, minute_increment=1..59; minutes
 *     are rounded down by step. locale — UTF-8 name up to 127 bytes or NULL/empty for system
 *     locale. Committed calendar.date/datetime.time are not read; caller retains ownership.
 * @param result Mandatory ownership output, not NULL; reset on error. Should not intersect with
 *     options; successful snapshot is released through destroy.
 * @return OK or ARGUMENT/MEMORY/locale error; partial resources are released, input models,
 *     strings, global locale, and events are not changed.
 */
tkui_status tkui_sdl_datetime_lists_create(const tkui_sdl_datetime_lists_options *options,
                                           tkui_sdl_datetime_lists **result);

/**
 * @brief Releases the own captions of three lists, a snapshot of the locale, and a record.
 * @param lists The ownership to be passed or NULL for a missing effect.
 * @return Returns nothing; the source model and caller strings are not affected.
 */
void tkui_sdl_datetime_lists_destroy(tkui_sdl_datetime_lists *lists);

#ifdef __cplusplus
}
#endif
#endif
