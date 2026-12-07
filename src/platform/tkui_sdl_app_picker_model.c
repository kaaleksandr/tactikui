/** @file tkui_sdl_app_picker_model.c @brief Atomic values and settings of public SDL pickers. */
#include "tkui_sdl_app_picker_internal.h"
#include <tactik/tkui_utf8.h>
#include <tactik/tkui_unicode.h>
#include <tactik/core/tkui_datetime_model.h>
#include <string.h>
#ifdef TACTIK_SDL_APP_TEXT
#include "tkui_sdl_app_text_internal.h"
#include <tactik/core/tkui_events.h>
#endif

/**
 * @brief Checks the handle, stream, and required field type before accessing resources.
 * @param widget Borrowed handle or NULL; ownership does not change.
 * @param kind The required type or TKUI_KIND_INVALID for any picker.
 * @return OK or error; minimal backend without text returns UNSUPPORTED.
 */
static tkui_status datetime_validate(const tkui_widget *widget, tkui_widget_kind kind)
{
    tkui_status status = tkui_sdl_app_widget_check((tkui_widget *)widget);
    int picker;
    if (status != TKUI_OK)
    {
        return status;
    }
    picker = widget->state.kind == TKUI_DATE_PICKER ||
             widget->state.kind == TKUI_CALENDAR_DATE_PICKER ||
             widget->state.kind == TKUI_TIME_PICKER;
    if (!picker || (kind != TKUI_KIND_INVALID && widget->state.kind != kind))
    {
        return tkui_sdl_app_remember(widget->state.app, TKUI_ERROR_ARGUMENT);
    }
#ifdef TACTIK_SDL_APP_TEXT
    return tkui_sdl_app_remember(widget->state.app, TKUI_OK);
#else
    return tkui_sdl_app_remember(widget->state.app, TKUI_ERROR_UNSUPPORTED);
#endif
}

/**
 * @brief Checks the date field, rejecting the time only selector.
 * @param widget The date field is TKUI_DATE_PICKER or TKUI_CALENDAR_DATE_PICKER; NULL is considered an error.
 * @return TKUI_OK if successful; otherwise the reason code for failure.
 */
static tkui_status datetime_validate_date(const tkui_widget *widget)
{
    tkui_status status = datetime_validate(widget, TKUI_KIND_INVALID);
    if (status == TKUI_OK && widget->state.kind == TKUI_TIME_PICKER)
    {
        return tkui_sdl_app_remember(widget->state.app, TKUI_ERROR_ARGUMENT);
    }
    return status;
}

/**
 * @brief Publishes a verified copy of the model along with frames and mixed window geometry.
 * @param node A live checked UI thread field, not NULL.
 * @param calendar Borrowed full date/range model, not NULL; is being copied.
 * @param datetime Borrowing optional value and format, not NULL; copied.
 * @return OK or error with model, frames and geometry saved on failure; no CHANGE.
 */
static tkui_status picker_commit(tkui_widget *node,
                                 const tkui_calendar_state *calendar,
                                 const tkui_datetime_state *datetime)
{
#ifdef TACTIK_SDL_APP_TEXT
    tkui_app *app = node->state.app;
    tkui_window *window = (tkui_window *)tkui_core_tree_root(&tkui_sdl_app_tree, node);
    tkui_calendar_state previous_calendar = node->state.calendar;
    tkui_datetime_state previous_datetime = node->state.datetime;
    tkui_sdl_app_sdk_guard guard;
    tkui_status status;
    if (!memcmp(calendar, &previous_calendar, sizeof(*calendar)) &&
        !memcmp(datetime, &previous_datetime, sizeof(*datetime)))
    {
        return tkui_sdl_app_remember(app, TKUI_OK);
    }
    tkui_sdl_app_dispatch_begin(app);
    guard = tkui_sdl_app_sdk_enter(app);
    node->state.calendar = *calendar;
    node->state.datetime = *datetime;
    status = tkui_sdl_app_picker_publish(node);
    if (status != TKUI_OK)
    {
        node->state.calendar = previous_calendar;
        node->state.datetime = previous_datetime;
    }
    else
    {
        ++node->picker->input_serial;
        status = tkui_sdl_app_picker_popup_cancel_branch(node);
        tkui_sdl_canvas_invalidate(window->canvas, NULL);
        if (status == TKUI_OK)
        {
            status = tkui_sdl_app_refresh_input(window);
        }
    }
    tkui_sdl_app_sdk_leave(app, guard);
    return tkui_sdl_app_dispatch_end(app, status);
#else
    (void)calendar;
    (void)datetime;
    return tkui_sdl_app_remember(node->state.app, TKUI_ERROR_UNSUPPORTED);
#endif
}

/**
 * @brief Sets or clears a date without the TKUI_CHANGE event.
 * @param widget The date field is TKUI_DATE_PICKER or TKUI_CALENDAR_DATE_PICKER; NULL is considered an error.
 * @param date Borrowed existing date with year 1–9999; NULL clears the value.
 * @return OK or argument/prepare error; failure saves model and frame, CHANGE is not created.
 */
tkui_status tkui_date_picker_set_date(tkui_widget *widget, const tkui_date *date)
{
    tkui_status status = datetime_validate_date(widget);
    if (status != TKUI_OK)
    {
        return status;
    }
    tkui_calendar_state calendar = widget->state.calendar;
    tkui_datetime_state datetime = widget->state.datetime;
    if (!tkui_core_datetime_set_date(&calendar, &datetime, date))
    {
        return tkui_sdl_app_remember(widget->state.app, TKUI_ERROR_ARGUMENT);
    }
    return picker_commit(widget, &calendar, &datetime);
}

/**
 * @brief Reads the date and the value sign, saving the output in case of error.
 * @param widget The date field is TKUI_DATE_PICKER or TKUI_CALENDAR_DATE_PICKER; NULL is considered an error.
 * @param date Mandatory result address; null structure if no date.
 * @param has_date Mandatory attribute address: 1 if date is present, 0 for empty value.
 * @return TKUI_OK if successful; otherwise the reason code for failure.
 */
tkui_status tkui_date_picker_get_date(const tkui_widget *widget, tkui_date *date, int *has_date)
{
    tkui_status status = datetime_validate_date(widget);
    tkui_date empty = { 0, 0, 0 };
    if (status != TKUI_OK)
    {
        return status;
    }
    if (!date || !has_date)
    {
        return tkui_sdl_app_remember(widget->state.app, TKUI_ERROR_ARGUMENT);
    }
    *date = widget->state.datetime.has_value ? widget->state.calendar.date : empty;
    *has_date = widget->state.datetime.has_value;
    return tkui_sdl_app_remember(widget->state.app, TKUI_OK);
}

/**
 * @brief Changes the range to the current date without events.
 * @param widget The date field is TKUI_DATE_PICKER or TKUI_CALENDAR_DATE_PICKER; NULL is considered an error.
 * @param minimum Borrowing lower date inclusive; NULL selects 01.01.0001.
 * @param maximum Borrowing upper date inclusive, not below minimum; NULL — 31.12.9999.
 * @return OK or argument/prepare error; failure saves model and frame, CHANGE is not created.
 */
tkui_status tkui_date_picker_set_range(tkui_widget *widget,
                                       const tkui_date *minimum,
                                       const tkui_date *maximum)
{
    tkui_status status = datetime_validate_date(widget);
    if (status != TKUI_OK)
    {
        return status;
    }
    tkui_calendar_state calendar = widget->state.calendar;
    tkui_datetime_state datetime = widget->state.datetime;
    if (!tkui_core_datetime_set_range(&calendar, minimum, maximum))
    {
        return tkui_sdl_app_remember(widget->state.app, TKUI_ERROR_ARGUMENT);
    }
    return picker_commit(widget, &calendar, &datetime);
}

/**
 * @brief Reads the inclusive boundaries of the allowed date range.
 * @param widget The date field is TKUI_DATE_PICKER or TKUI_CALENDAR_DATE_PICKER; NULL is considered an error.
 * @param minimum Required address for copying the lower inclusive limit.
 * @param maximum The required address for the copy of the upper inclusive boundary.
 * @return TKUI_OK if successful; otherwise the reason code for failure.
 */
tkui_status tkui_date_picker_get_range(const tkui_widget *widget,
                                       tkui_date *minimum,
                                       tkui_date *maximum)
{
    tkui_status status = datetime_validate_date(widget);
    if (status != TKUI_OK)
    {
        return status;
    }
    if (!minimum || !maximum)
    {
        return tkui_sdl_app_remember(widget->state.app, TKUI_ERROR_ARGUMENT);
    }
    *minimum = widget->state.calendar.minimum;
    *maximum = widget->state.calendar.maximum;
    return tkui_sdl_app_remember(widget->state.app, TKUI_OK);
}

/**
 * @brief Sets the start of the week in the calendar pane.
 * @param widget A live field for the date or time of the current thread; NULL is considered an error.
 * @param day 0 for Monday, 6 for Sunday; -1 selects the start of the week from the locale.
 * @return OK or argument/prepare error; failure saves model and frame, CHANGE is not created.
 */
tkui_status tkui_calendar_date_picker_set_first_day_of_week(tkui_widget *widget, int day)
{
    tkui_status status = datetime_validate(widget, TKUI_CALENDAR_DATE_PICKER);
    if (status != TKUI_OK)
    {
        return status;
    }
    tkui_calendar_state calendar = widget->state.calendar;
    tkui_datetime_state datetime = widget->state.datetime;
    if (day < -1 || day > 6)
    {
        return tkui_sdl_app_remember(widget->state.app, TKUI_ERROR_ARGUMENT);
    }
    calendar.first_day = day;
    return picker_commit(widget, &calendar, &datetime);
}

/**
 * @brief Reads the beginning of the week in the calendar pane.
 * @param widget A live field for the date or time of the current thread; NULL is considered an error.
 * @return Starting day of the week 0-6; -1 for system locale or error.
 */
int tkui_calendar_date_picker_get_first_day_of_week(const tkui_widget *widget)
{
    if (datetime_validate(widget, TKUI_CALENDAR_DATE_PICKER) != TKUI_OK)
    {
        return -1;
    }
    tkui_sdl_app_remember(widget->state.app, TKUI_OK);
    return widget->state.calendar.first_day;
}

/**
 * @brief Changes the visibility of the link to today's date.
 * @param widget A live field for the date or time of the current thread; NULL is considered an error.
 * @param visible Zero hides the today reference, non-zero shows it.
 * @return OK or argument/prepare error; failure saves model and frame, CHANGE is not created.
 */
tkui_status tkui_calendar_date_picker_set_today_visible(tkui_widget *widget, int visible)
{
    tkui_status status = datetime_validate(widget, TKUI_CALENDAR_DATE_PICKER);
    if (status != TKUI_OK)
    {
        return status;
    }
    tkui_calendar_state calendar = widget->state.calendar;
    tkui_datetime_state datetime = widget->state.datetime;
    calendar.today_visible = !!visible;
    return picker_commit(widget, &calendar, &datetime);
}

/**
 * @brief Reads the visibility of the link to today's date.
 * @param widget A live field for the date or time of the current thread; NULL is considered an error.
 * @return 1 if the link is visible today; 0 if it is hidden or error.
 */
int tkui_calendar_date_picker_get_today_visible(const tkui_widget *widget)
{
    if (datetime_validate(widget, TKUI_CALENDAR_DATE_PICKER) != TKUI_OK)
    {
        return 0;
    }
    tkui_sdl_app_remember(widget->state.app, TKUI_OK);
    return widget->state.calendar.today_visible;
}

/**
 * @brief Specifies a non-empty set of date fields to display and select.
 * @param widget The TKUI_DATE_PICKER field of the current thread; NULL is considered an error.
 * @param fields Non-empty combination of TKUI_DATE_FIELD_DAY, MONTH and YEAR; unknown bits are not allowed.
 * @return OK or argument/prepare error; failure saves model and frame, CHANGE is not created.
 */
tkui_status tkui_date_picker_set_fields(tkui_widget *widget, unsigned fields)
{
    tkui_status status = datetime_validate(widget, TKUI_DATE_PICKER);
    if (status != TKUI_OK)
    {
        return status;
    }
    tkui_calendar_state calendar = widget->state.calendar;
    tkui_datetime_state datetime = widget->state.datetime;
    if (!fields || (fields & ~(unsigned)TKUI_DATE_FIELD_ALL))
    {
        return tkui_sdl_app_remember(widget->state.app, TKUI_ERROR_ARGUMENT);
    }
    datetime.date_fields = fields;
    return picker_commit(widget, &calendar, &datetime);
}

/**
 * @brief Reads the set of displayed date parts.
 * @param widget A live field for the date or time of the current thread; NULL is considered an error.
 * @return The bits of the visible fields TKUI_DATE_FIELD_*; 0 on error.
 */
unsigned tkui_date_picker_get_fields(const tkui_widget *widget)
{
    if (datetime_validate(widget, TKUI_DATE_PICKER) != TKUI_OK)
    {
        return 0;
    }
    tkui_sdl_app_remember(widget->state.app, TKUI_OK);
    return widget->state.datetime.date_fields;
}

/**
 * @brief Sets or clears the time, rounding minutes down to the nearest step.
 * @param widget A live field for the date or time of the current thread; NULL is considered an error.
 * @param time Borrowing time: hours 0–23, minutes 0–59; NULL clears the value.
 * @return OK or argument/prepare error; failure saves model and frame, CHANGE is not created.
 */
tkui_status tkui_time_picker_set_time(tkui_widget *widget, const tkui_time *time)
{
    tkui_status status = datetime_validate(widget, TKUI_TIME_PICKER);
    if (status != TKUI_OK)
    {
        return status;
    }
    tkui_calendar_state calendar = widget->state.calendar;
    tkui_datetime_state datetime = widget->state.datetime;
    if (!tkui_core_datetime_set_time(&datetime, time))
    {
        return tkui_sdl_app_remember(widget->state.app, TKUI_ERROR_ARGUMENT);
    }
    return picker_commit(widget, &calendar, &datetime);
}

/**
 * @brief Reads the time and sign of value, saving the outputs in case of error.
 * @param widget A live field for the date or time of the current thread; NULL is considered an error.
 * @param time A required result address; {0, 0} for an empty value.
 * @param has_time Mandatory attribute address: 1 if time is available, 0 for empty value.
 * @return TKUI_OK if successful; otherwise the reason code for failure.
 */
tkui_status tkui_time_picker_get_time(const tkui_widget *widget, tkui_time *time, int *has_time)
{
    tkui_status status = datetime_validate(widget, TKUI_TIME_PICKER);
    tkui_time empty = { 0, 0 };
    if (status != TKUI_OK)
    {
        return status;
    }
    if (!time || !has_time)
    {
        return tkui_sdl_app_remember(widget->state.app, TKUI_ERROR_ARGUMENT);
    }
    *time = widget->state.datetime.has_value ? widget->state.datetime.time : empty;
    *has_time = widget->state.datetime.has_value;
    return tkui_sdl_app_remember(widget->state.app, TKUI_OK);
}

/**
 * @brief Switches between the 12-hour and 24-hour formats.
 * @param widget A live field for the date or time of the current thread; NULL is considered an error.
 * @param format TKUI_CLOCK_12_HOUR or TKUI_CLOCK_24_HOUR.
 * @return OK or argument/prepare error; failure saves model and frame, CHANGE is not created.
 */
tkui_status tkui_time_picker_set_clock_format(tkui_widget *widget, tkui_clock_format format)
{
    tkui_status status = datetime_validate(widget, TKUI_TIME_PICKER);
    if (status != TKUI_OK)
    {
        return status;
    }
    tkui_calendar_state calendar = widget->state.calendar;
    tkui_datetime_state datetime = widget->state.datetime;
    if (format != TKUI_CLOCK_12_HOUR && format != TKUI_CLOCK_24_HOUR)
    {
        return tkui_sdl_app_remember(widget->state.app, TKUI_ERROR_ARGUMENT);
    }
    datetime.clock = format;
    return picker_commit(widget, &calendar, &datetime);
}

/**
 * @brief Reads the configured clock format.
 * @param widget A live field for the date or time of the current thread; NULL is considered an error.
 * @return Clock format; TKUI_CLOCK_12_HOUR on error.
 */
tkui_clock_format tkui_time_picker_get_clock_format(const tkui_widget *widget)
{
    if (datetime_validate(widget, TKUI_TIME_PICKER) != TKUI_OK)
    {
        return TKUI_CLOCK_12_HOUR;
    }
    tkui_sdl_app_remember(widget->state.app, TKUI_OK);
    return widget->state.datetime.clock;
}

/**
 * @brief Assigns a minute step and rounds the current time down.
 * @param widget A live field for the date or time of the current thread; NULL is considered an error.
 * @param increment Minute increment from 1 to 59 inclusive; current value rounded down.
 * @return OK or argument/prepare error; failure saves model and frame, CHANGE is not created.
 */
tkui_status tkui_time_picker_set_minute_increment(tkui_widget *widget, int increment)
{
    tkui_status status = datetime_validate(widget, TKUI_TIME_PICKER);
    if (status != TKUI_OK)
    {
        return status;
    }
    tkui_calendar_state calendar = widget->state.calendar;
    tkui_datetime_state datetime = widget->state.datetime;
    if (!tkui_core_datetime_set_minute_increment(&datetime, increment))
    {
        return tkui_sdl_app_remember(widget->state.app, TKUI_ERROR_ARGUMENT);
    }
    return picker_commit(widget, &calendar, &datetime);
}

/**
 * @brief Reads the minute list step.
 * @param widget A live field for the date or time of the current thread; NULL is considered an error.
 * @return Minute step 1–59; 0 on error.
 */
int tkui_time_picker_get_minute_increment(const tkui_widget *widget)
{
    if (datetime_validate(widget, TKUI_TIME_PICKER) != TKUI_OK)
    {
        return 0;
    }
    tkui_sdl_app_remember(widget->state.app, TKUI_OK);
    return widget->state.datetime.minute_increment;
}

/**
 * @brief Atomically replaces the locale and independent frames of the mixed window.
 * @param widget Live UI thread date field; NULL is rejected.
 * @param locale The copyable strict UTF-8 name of the installed locale; NULL selects the system locale.
 * @return OK or error saving previous locale/model/frames; no selection events.
 */
tkui_status tkui_date_picker_set_locale_utf8(tkui_widget *widget, const char *locale)
{
    tkui_status status = datetime_validate_date(widget);
    if (status != TKUI_OK)
    {
        return status;
    }
#ifdef TACTIK_SDL_APP_TEXT
    {
        tkui_app *app = widget->state.app;
        tkui_window *window = (tkui_window *)tkui_core_tree_root(&tkui_sdl_app_tree, widget);
        tkui_sdl_app_picker *resource = widget->picker;
        tkui_calendar_locale *candidate = NULL, *previous = resource->locale;
        char *name = NULL, *previous_name = resource->locale_name;
        tkui_sdl_app_sdk_guard guard;
        if (locale && !tkui_utf8_validate(locale))
        {
            return tkui_sdl_app_remember(app, TKUI_ERROR_ARGUMENT);
        }
        tkui_sdl_app_dispatch_begin(app);
        guard = tkui_sdl_app_sdk_enter(app);
        status = tkui_calendar_locale_create(locale, &candidate);
        if (status == TKUI_OK && locale)
        {
            size_t bytes = strlen(locale) + 1;
            name = (char *)tkui_alloc(bytes);
            if (!name)
            {
                status = TKUI_ERROR_MEMORY;
            }
            else
            {
                memcpy(name, locale, bytes);
            }
        }
        if (status == TKUI_OK)
        {
            resource->locale = candidate;
            resource->locale_name = name;
            status = tkui_sdl_app_picker_publish(widget);
            if (status != TKUI_OK)
            {
                resource->locale = previous;
                resource->locale_name = previous_name;
            }
            else
            {
                candidate = previous;
                name = previous_name;
                ++resource->input_serial;
                status = tkui_sdl_app_picker_popup_cancel_branch(widget);
                tkui_sdl_canvas_invalidate(window->canvas, NULL);
                if (status == TKUI_OK)
                {
                    status = tkui_sdl_app_refresh_input(window);
                }
            }
        }
        tkui_calendar_locale_destroy(candidate);
        tkui_free(name);
        tkui_sdl_app_sdk_leave(app, guard);
        return tkui_sdl_app_dispatch_end(app, status);
    }
#else
    (void)locale;
    return status;
#endif
}

/**
 * @brief Returns the name of the explicitly selected locale or an empty system configuration string.
 * @param widget Live UI thread date field; NULL is rejected.
 * @param buffer Caller exit without alias resources; NULL requests size.
 * @param capacity Capacity in bytes with zero; short buffer is retained.
 * @return Required bytes with zero or zero in case of handle/stream/backend error.
 */
size_t tkui_date_picker_get_locale_utf8(const tkui_widget *widget, char *buffer, size_t capacity)
{
    if (datetime_validate_date(widget) != TKUI_OK)
    {
        return 0;
    }
#ifdef TACTIK_SDL_APP_TEXT
    {
        const char *name = widget->picker->locale_name ? widget->picker->locale_name : "";
        size_t bytes = strlen(name) + 1;
        if (buffer && capacity >= bytes)
        {
            memcpy(buffer, name, bytes);
        }
        return bytes;
    }
#else
    (void)buffer;
    (void)capacity;
    return 0;
#endif
}

/**
 * @brief Converts the classic locale name to a single UTF-8 path.
 * @param widget Live UI thread date field; NULL is rejected.
 * @param locale The copyable platform wchar_t text; NULL selects the system locale.
 * @return OK or conversion/preparation error; previous resources are retained on failure.
 */
tkui_status tkui_date_picker_set_locale(tkui_widget *widget, const wchar_t *locale)
{
    tkui_status status = datetime_validate_date(widget);
    char *name;
    size_t bytes;
    if (status != TKUI_OK)
    {
        return status;
    }
    if (!locale)
    {
        return tkui_date_picker_set_locale_utf8(widget, NULL);
    }
    bytes = tkui_wide_to_utf8(locale, NULL, 0);
    if (!bytes)
    {
        return tkui_sdl_app_remember(widget->state.app, TKUI_ERROR_ARGUMENT);
    }
    name = (char *)tkui_alloc(bytes);
    if (!name)
    {
        return tkui_sdl_app_remember(widget->state.app, TKUI_ERROR_MEMORY);
    }
    tkui_wide_to_utf8(locale, name, bytes);
    status = tkui_date_picker_set_locale_utf8(widget, name);
    tkui_free(name);
    return status;
}

/**
 * @brief Reads the locale name into the platform wchar_t without partial writing.
 * @param widget Live UI thread date field; NULL is rejected.
 * @param buffer Caller exit without alias resources; NULL requests size.
 * @param capacity Capacity in wchar_t with zero; short buffer is retained.
 * @return Required capacity with zero or zero in case of handle/stream/backend error.
 */
size_t tkui_date_picker_get_locale(const tkui_widget *widget, wchar_t *buffer, size_t capacity)
{
    if (datetime_validate_date(widget) != TKUI_OK)
    {
        return 0;
    }
#ifdef TACTIK_SDL_APP_TEXT
    return tkui_utf8_to_wide(
        widget->picker->locale_name ? widget->picker->locale_name : "", buffer, capacity);
#else
    (void)buffer;
    (void)capacity;
    return 0;
#endif
}

/**
 * @brief Opens a working date/time popup or cancels uncommitted changes without events.
 * @param widget Live UI thread picker; NULL is rejected.
 * @param open Zero closes, non-zero value opens the available shown picker.
 * @return OK or error; failure to initiate retains the previous work panel and the accepted value.
 */
tkui_status tkui_picker_set_open(tkui_widget *widget, int open)
{
    tkui_status status = datetime_validate(widget, TKUI_KIND_INVALID);
    if (status != TKUI_OK)
    {
        return status;
    }
#ifdef TACTIK_SDL_APP_TEXT
    tkui_app *app = widget->state.app;
    tkui_sdl_app_dispatch_begin(app);
    status = open ? tkui_sdl_app_picker_popup_open(widget)
                  : tkui_sdl_app_picker_popup_cancel_branch(widget);
    return tkui_sdl_app_dispatch_end(app, status);
#else
    (void)open;
    return status;
#endif
}

/**
 * @brief Checks for the existence of a calendar or list pane of the current picker.
 * @param widget Live UI thread picker; NULL is rejected.
 * @return One for open field, zero for closed field or handle/backend error.
 */
int tkui_picker_get_open(const tkui_widget *widget)
{
    if (datetime_validate(widget, TKUI_KIND_INVALID) != TKUI_OK)
    {
        return 0;
    }
#ifdef TACTIK_SDL_APP_TEXT
    return widget->state.app->picker_active == widget &&
           (widget->state.app->picker_popup != NULL ||
            widget->state.app->picker_list_popup != NULL);
#else
    return 0;
#endif
}

#ifdef TACTIK_SDL_APP_TEXT
/**
 * @brief Reads the actual tooltip of a closed empty field without allocations.
 * @param widget A valid live resource field, not NULL.
 * @return Borrowing UTF-8 string before the hint is changed or the field is destroyed; not NULL.
 */
static const char *picker_placeholder(const tkui_widget *widget)
{
    if (widget->picker->placeholder)
    {
        return widget->picker->placeholder;
    }
    return widget->state.kind == TKUI_TIME_PICKER ? "Select a time" : "Select a date";
}
#endif

/**
 * @brief Atomically copies the UTF-8 hint and updates the mixed layout without CHANGE.
 * @param widget Live UI thread picker, not NULL.
 * @param text The UTF-8 string to be copied is up to 65536 bytes; NULL restores the native.
 * @return OK or argument/format/memory error; failure saves string, frames and geometry.
 */
tkui_status tkui_picker_set_placeholder_utf8(tkui_widget *widget, const char *text)
{
    tkui_status status = datetime_validate(widget, TKUI_KIND_INVALID);
    if (status != TKUI_OK)
    {
        return status;
    }
#ifdef TACTIK_SDL_APP_TEXT
    {
        tkui_app *app = widget->state.app;
        tkui_window *window = (tkui_window *)tkui_core_tree_root(&tkui_sdl_app_tree, widget);
        char *copy = NULL, *previous = widget->picker->placeholder;
        tkui_sdl_app_sdk_guard guard;
        if (text && !tkui_utf8_validate(text))
        {
            return tkui_sdl_app_remember(app, TKUI_ERROR_ARGUMENT);
        }
        if ((!text && !previous) || (text && previous && !strcmp(text, previous)))
        {
            return TKUI_OK;
        }
        if (text)
        {
            size_t bytes = strlen(text) + 1;
            if (bytes > 65537)
            {
                return tkui_sdl_app_remember(app, TKUI_ERROR_FORMAT);
            }
            copy = (char *)tkui_alloc(bytes);
            if (!copy)
            {
                return tkui_sdl_app_remember(app, TKUI_ERROR_MEMORY);
            }
            memcpy(copy, text, bytes);
        }
        tkui_sdl_app_dispatch_begin(app);
        guard = tkui_sdl_app_sdk_enter(app);
        widget->picker->placeholder = copy;
        status = tkui_sdl_app_picker_publish(widget);
        if (status != TKUI_OK)
        {
            widget->picker->placeholder = previous;
        }
        else
        {
            copy = previous;
            tkui_sdl_canvas_invalidate(window->canvas, NULL);
            status = tkui_sdl_app_refresh_input(window);
        }
        tkui_free(copy);
        tkui_sdl_app_sdk_leave(app, guard);
        return tkui_sdl_app_dispatch_end(app, status);
    }
#else
    (void)text;
    return status;
#endif
}

/**
 * @brief Reads the actual UTF-8 tooltip, saving a short buffer.
 * @param widget Live UI thread picker, not NULL.
 * @param buffer Caller output without resource alias or NULL for request size.
 * @param capacity Capacity in bytes with zero; ignored for NULL buffer.
 * @return Required capacity with zero or zero in case of handle/stream/backend error.
 */
size_t tkui_picker_get_placeholder_utf8(const tkui_widget *widget, char *buffer, size_t capacity)
{
    if (datetime_validate(widget, TKUI_KIND_INVALID) != TKUI_OK)
    {
        return 0;
    }
#ifdef TACTIK_SDL_APP_TEXT
    {
        const char *text = picker_placeholder(widget);
        size_t bytes = strlen(text) + 1;
        if (buffer && capacity >= bytes)
        {
            memcpy(buffer, text, bytes);
        }
        return bytes;
    }
#else
    (void)buffer;
    (void)capacity;
    return 0;
#endif
}

/**
 * @brief Converts the classic tooltip to the single UTF-8 path of the closed field.
 * @param widget Live UI thread picker, not NULL.
 * @param text A strict wchar_t string with zero or NULL for built-in; copied.
 * @return OK or conversion/format/memory error without line and frame changes.
 */
tkui_status tkui_picker_set_placeholder(tkui_widget *widget, const wchar_t *text)
{
    tkui_status status = datetime_validate(widget, TKUI_KIND_INVALID);
    size_t bytes;
    char *copy;
    if (status != TKUI_OK)
    {
        return status;
    }
    if (!text)
    {
        return tkui_picker_set_placeholder_utf8(widget, NULL);
    }
    bytes = tkui_wide_to_utf8(text, NULL, 0);
    if (!bytes || bytes > 65537)
    {
        return tkui_sdl_app_remember(widget->state.app,
                                     bytes ? TKUI_ERROR_FORMAT : TKUI_ERROR_ARGUMENT);
    }
    copy = (char *)tkui_alloc(bytes);
    if (!copy)
    {
        return tkui_sdl_app_remember(widget->state.app, TKUI_ERROR_MEMORY);
    }
    tkui_wide_to_utf8(text, copy, bytes);
    status = tkui_picker_set_placeholder_utf8(widget, copy);
    tkui_free(copy);
    return status;
}

/**
 * @brief Reads the actual tooltip into the platform wchar_t without partial writing.
 * @param widget Live UI thread picker, not NULL.
 * @param buffer Caller output without resource alias or NULL for request size.
 * @param capacity Capacity in wchar_t with zero; ignored for NULL buffer.
 * @return Required capacity with zero or zero in case of handle/stream/backend error.
 */
size_t tkui_picker_get_placeholder(const tkui_widget *widget, wchar_t *buffer, size_t capacity)
{
    if (datetime_validate(widget, TKUI_KIND_INVALID) != TKUI_OK)
    {
        return 0;
    }
#ifdef TACTIK_SDL_APP_TEXT
    return tkui_utf8_to_wide(picker_placeholder(widget), buffer, capacity);
#else
    (void)buffer;
    (void)capacity;
    return 0;
#endif
}

#ifdef TACTIK_SDL_APP_TEXT
/**
 * @brief Provides an independent snapshot of the accepted value without memory allocations.
 * @param node Retained field outside SDK guard, not NULL; binding is borrowed before dispatch.
 * @param type CHANGE or ACTIVATE.
 * @param has_value Normalized attribute of the accepted value 0/1.
 * @param date Accepted date or zero date for empty field/TimePicker.
 * @param time The accepted time or zero time for the empty field/date field.
 * @return Returns nothing; the callback may overwrite the value or remove the source.
 */
static void picker_emit_value(
    tkui_widget *node, tkui_event_type type, int has_value, tkui_date date, tkui_time time)
{
    tkui_binding *binding = node->state.binding;
    if (!binding)
    {
        return;
    }
    if (binding->handler_utf8)
    {
        tkui_event_utf8 event = { 0 };
        event.type = type;
        event.source = node;
        event.index = -1;
        event.has_value = has_value;
        event.date = date;
        event.time = time;
        tkui_events_dispatch_utf8(&node->state.app->state.dispatch_depth, binding, &event);
    }
    else if (binding->handler)
    {
        tkui_event event = { 0 };
        event.type = type;
        event.source = node;
        event.index = -1;
        event.has_value = has_value;
        event.date = date;
        event.time = time;
        tkui_events_dispatch(&node->state.app->state.dispatch_depth, binding, &event);
    }
}

tkui_status tkui_sdl_app_picker_accept(tkui_widget *node,
                                       const tkui_date *date,
                                       const tkui_time *time,
                                       int has_value)
{
    tkui_app *app = node->state.app;
    tkui_calendar_state calendar = node->state.calendar;
    tkui_datetime_state datetime = node->state.datetime;
    tkui_date accepted_date = { 0, 0, 0 };
    tkui_time accepted_time = { 0, 0 };
    tkui_status status;
    uint64_t serial;
    int changed;
    if (node->state.dead || !tkui_core_tree_enabled(&tkui_sdl_app_tree, node) ||
        !tkui_core_tree_visible(&tkui_sdl_app_tree, node, NULL, NULL) ||
        !tkui_core_datetime_accept(
            &calendar, &datetime, node->state.kind, date, time, has_value, &changed))
    {
        return tkui_sdl_app_remember(app, TKUI_ERROR_ARGUMENT);
    }
    if (datetime.has_value)
    {
        if (node->state.kind == TKUI_TIME_PICKER)
        {
            accepted_time = datetime.time;
        }
        else
        {
            accepted_date = calendar.date;
        }
    }
    tkui_sdl_app_dispatch_begin(app);
    status = picker_commit(node, &calendar, &datetime);
    if (status == TKUI_OK)
    {
        /* Re-accepting also closes the panel until callbacks, even without changing the model. */
        status = tkui_sdl_app_picker_popup_cancel_branch(node);
    }
    if (status == TKUI_OK && !node->state.dead)
    {
        /* Even a re-election concludes the new session and cancels the previous continuation. */
        serial = ++node->picker->input_serial;
        if (changed)
        {
            picker_emit_value(node, TKUI_CHANGE, datetime.has_value, accepted_date, accepted_time);
        }
        if (!node->state.dead && serial == node->picker->input_serial &&
            tkui_core_tree_enabled(&tkui_sdl_app_tree, node) &&
            tkui_core_tree_visible(&tkui_sdl_app_tree, node, NULL, NULL))
        {
            picker_emit_value(
                node, TKUI_ACTIVATE, datetime.has_value, accepted_date, accepted_time);
        }
    }
    return tkui_sdl_app_dispatch_end(app, status);
}

int tkui_sdl_app_picker_notify(tkui_widget *node,
                               tkui_sdl_input_notice notice,
                               const tkui_sdl_event *event,
                               tkui_window *window)
{
    tkui_app *app = node->state.app;
    int handled = 0;
    tkui_sdl_app_sdk_guard previous = tkui_sdl_app_sdk_enter(app), released = { 0, 0 };
    /* Router holds the tree; user callbacks should work outside the SDK guard. */
    tkui_sdl_app_sdk_leave(app, released);
    if (notice == TKUI_SDL_INPUT_FOCUS_LOST && app->picker_active == node)
    {
        window->input_status = tkui_sdl_app_picker_popup_cancel(app);
    }
    if ((node->state.kind == TKUI_DATE_PICKER || node->state.kind == TKUI_CALENDAR_DATE_PICKER ||
         node->state.kind == TKUI_TIME_PICKER) &&
        (notice == TKUI_SDL_INPUT_ACTIVATE ||
         (notice == TKUI_SDL_INPUT_EVENT && event && event->type == TKUI_SDL_EVENT_KEY_DOWN &&
          (event->key == TKUI_SDL_KEY_DOWN || event->key == TKUI_SDL_KEY_F4) && !event->repeat &&
          !(event->modifiers & (TKUI_SDL_MOD_CONTROL | TKUI_SDL_MOD_SUPER)))))
    {
        handled = 1;
        window->input_status = tkui_sdl_app_picker_popup_open(node);
    }
    if (notice == TKUI_SDL_INPUT_EVENT && event && event->type == TKUI_SDL_EVENT_KEY_DOWN &&
        event->key == TKUI_SDL_KEY_DELETE && !node->state.dead &&
        tkui_core_tree_enabled(&tkui_sdl_app_tree, node) &&
        tkui_core_tree_visible(&tkui_sdl_app_tree, node, NULL, NULL))
    {
        handled = 1;
        if (!event->repeat && node->state.datetime.has_value)
        {
            window->input_status = tkui_sdl_app_picker_accept(node, NULL, NULL, 0);
        }
    }
    if (!node->state.dead)
    {
        tkui_sdl_app_picker_motion(node, tkui_sdl_ticks(), NULL, 0);
        tkui_sdl_canvas_invalidate(window->canvas, &node->state.layout_bounds);
    }
    tkui_sdl_app_sdk_leave(app, previous);
    return handled;
}
#endif
