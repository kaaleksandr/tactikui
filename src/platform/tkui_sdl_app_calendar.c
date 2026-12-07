/** @file tkui_sdl_app_calendar.c @brief SDL Calendar images, locale and atomic layout. */
#include "tkui_sdl_app_calendar_internal.h"
#include <tactik/tkui_utf8.h>
#include <tactik/tkui_unicode.h>
#include <tactik/core/tkui_calendar_model.h>
#include <string.h>
#include <float.h>
#ifdef TACTIK_SDL_APP_TEXT
#include "tkui_sdl_app_text_internal.h"
#include <tactik/core/tkui_calendar_input.h>
#include <tactik/core/tkui_events.h>
#include <tactik/core/tkui_hit.h>
#include <tactik/core/tkui_date.h>
#include <SDL3/SDL.h>

/**
 * @brief Reads the current local date via the built-in SDL clock API.
 * @param result Mandatory date output without time/zone; saved on error.
 * @return OK or PLATFORM/FORMAT if the clock is not available or the year is outside 0001..9999.
 */
static tkui_status calendar_today(tkui_date *result)
{
    SDL_Time ticks;
    SDL_DateTime time;
    tkui_date date;
    if (!SDL_GetCurrentTime(&ticks) || !SDL_TimeToDateTime(ticks, &time, true))
    {
        return TKUI_ERROR_PLATFORM;
    }
    date.year = time.year;
    date.month = time.month;
    date.day = time.day;
    if (!tkui_core_date_valid(date))
    {
        return TKUI_ERROR_FORMAT;
    }
    *result = date;
    return TKUI_OK;
}

/**
 * @brief Builds an independent frame of the current general model with the locale allowed and explicit layout.
 * @param node Live Calendar with resources, not NULL.
 * @param theme Borrowed effective theme, not NULL.
 * @param style Borrowed valid style, not NULL.
 * @param scale The window scale is checked (0.512)].
 * @param high_contrast A non-zero value selects system colors.
 * @param result Required output pointer. Receives an owned object on success or NULL on error.
 * @return OK or clock/locale/memory/font/text error; previous frame remains unchanged.
 */
static tkui_status calendar_snapshot(tkui_widget *node,
                                     const tkui_theme *theme,
                                     const tkui_style *style,
                                     float scale,
                                     int high_contrast,
                                     tkui_sdl_calendar_view **result)
{
    tkui_sdl_calendar_options options = { 0 };
    tkui_sdl_calendar_labels labels = { 0 };
    char title[512], today[512];
    const char *path = SDL_GetEnvironmentVariable(SDL_GetEnvironment(), "TACTIK_SDL_FONT");
    tkui_status status = calendar_today(&options.today);
    int index;
    *result = NULL;
    if (status != TKUI_OK)
    {
        return status;
    }
    if (!tkui_calendar_locale_title(
            node->calendar->locale, &node->state.calendar, title, sizeof(title)) ||
        !tkui_calendar_locale_today(node->calendar->locale, options.today, today, sizeof(today)))
    {
        return TKUI_ERROR_FORMAT;
    }
    labels.title = title;
    labels.today = today;
    for (index = 0; index < 7; ++index)
    {
        labels.weekdays[index] = tkui_calendar_locale_weekday(node->calendar->locale, index);
    }
    for (index = 0; index < 12; ++index)
    {
        labels.months[index] = tkui_calendar_locale_month(node->calendar->locale, index + 1, 1);
    }
    options.theme = theme;
    options.style = style;
    options.state = &node->state.calendar;
    options.labels = &labels;
    options.scale = scale;
    options.high_contrast = high_contrast;
    options.enabled = tkui_core_tree_enabled(&tkui_sdl_app_tree, node);
    options.alignment = (tkui_text_alignment)node->state.text_align;
    options.first_weekday = node->state.calendar.first_day >= 0
                                ? node->state.calendar.first_day
                                : tkui_calendar_locale_first_weekday(node->calendar->locale);
    options.path = path && *path ? path : NULL;
    options.bounds.right = 280;
    options.bounds.bottom = 320;
    if (node->state.layout_placed)
    {
        options.bounds = node->state.layout_bounds;
    }
    status = tkui_sdl_calendar_view_create(&options, result);
    if (status == TKUI_OK)
    {
        tkui_sdl_calendar_view_copy_motion(*result, node->calendar->view);
    }
    return status;
}

void tkui_sdl_app_calendar_destroy(tkui_sdl_app_calendar *resource)
{
    if (resource)
    {
        tkui_sdl_calendar_view_destroy(resource->view);
        tkui_sdl_calendar_view_destroy(resource->pending);
        tkui_calendar_locale_destroy(resource->locale);
        tkui_free(resource->locale_name);
        tkui_free(resource);
    }
}

tkui_status tkui_sdl_app_calendar_stage(tkui_widget *node,
                                        const tkui_theme *theme,
                                        float scale,
                                        int high_contrast)
{
    tkui_sdl_calendar_view *candidate = NULL;
    tkui_status status;
    if (!node->calendar)
    {
        tkui_date today;
        node->calendar = (tkui_sdl_app_calendar *)tkui_alloc(sizeof(*node->calendar));
        if (!node->calendar)
        {
            return TKUI_ERROR_MEMORY;
        }
        status = tkui_calendar_locale_create(NULL, &node->calendar->locale);
        if (status == TKUI_OK)
        {
            status = calendar_today(&today);
        }
        if (status != TKUI_OK)
        {
            return status;
        }
        node->state.calendar.date = today;
        node->state.calendar.year = today.year;
        node->state.calendar.month = today.month;
        node->state.calendar.picker_index = today.month - 1;
    }
    status = calendar_snapshot(node, theme, &node->state.style, scale, high_contrast, &candidate);
    if (status == TKUI_OK)
    {
        tkui_sdl_app_calendar *resource = node->calendar;
        tkui_sdl_calendar_view_destroy(resource->pending);
        resource->pending = candidate;
        resource->theme = *theme;
        resource->style = node->state.style;
        resource->scale = scale;
        resource->high_contrast = high_contrast;
        resource->staged = 1;
    }
    return status;
}

tkui_status tkui_sdl_app_calendar_prepare(tkui_window *window, tkui_widget *node)
{
    tkui_sdl_app_calendar *resource = node->calendar;
    tkui_sdl_calendar_view *candidate = NULL;
    tkui_status status = calendar_snapshot(
        node,
        resource->staged ? &resource->theme : &node->state.app->state.effective_theme,
        resource->staged ? &resource->style : &node->state.style,
        resource->staged ? resource->scale : window->size.display_scale,
        resource->staged ? resource->high_contrast : node->state.app->state.high_contrast,
        &candidate);
    if (status == TKUI_OK)
    {
        tkui_sdl_calendar_view **target = resource->staged ? &resource->pending : &resource->view;
        tkui_sdl_calendar_view_destroy(*target);
        *target = candidate;
    }
    return status;
}

void tkui_sdl_app_calendar_finish(tkui_widget *node, int commit)
{
    tkui_sdl_app_calendar *resource = node->calendar;
    if (resource)
    {
        if (commit && resource->pending)
        {
            tkui_sdl_calendar_view_destroy(resource->view);
            resource->view = resource->pending;
        }
        else
        {
            tkui_sdl_calendar_view_destroy(resource->pending);
        }
        resource->pending = NULL;
        resource->staged = 0;
    }
}

tkui_status tkui_sdl_app_calendar_measure(
    const tkui_widget *node, int width, int vertical, int *extent, void *context)
{
    tkui_calendar_layout layout;
    int natural_width, height;
    const tkui_sdl_app_calendar *resource = node->calendar;
    tkui_status status = tkui_sdl_calendar_view_metrics(
        resource->staged ? resource->pending : resource->view, &layout, &natural_width, &height);
    (void)width;
    (void)context;
    if (status == TKUI_OK)
    {
        int value = vertical ? height : natural_width;
        *extent = value > TKUI_LAYOUT_MAX_EXTENT ? TKUI_LAYOUT_MAX_EXTENT : value;
    }
    return status;
}

tkui_status tkui_sdl_app_calendar_publish(tkui_widget *node)
{
    tkui_app *app = node->state.app;
    tkui_window *window = (tkui_window *)tkui_core_tree_root(&tkui_sdl_app_tree, node);
    tkui_status status;
    if (!window->state.update_depth)
    {
        return tkui_sdl_app_text_relayout_atomic(window);
    }
    status = tkui_sdl_app_calendar_stage(
        node, &app->state.effective_theme, window->size.display_scale, app->state.high_contrast);
    tkui_sdl_app_calendar_finish(node, status == TKUI_OK);
    if (status == TKUI_OK)
    {
        window->state.layout_pending = 1;
    }
    return status;
}

/**
 * @brief Removes the gesture and its Calendar capture, keeping the current visual shares.
 * @param node The held Calendar UI thread with resources is not NULL.
 * @return Returns nothing; updates the input generation, no memory is allocated.
 */
static void calendar_release(tkui_widget *node)
{
    tkui_window *window = (tkui_window *)tkui_core_tree_root(&tkui_sdl_app_tree, node);
    ++node->calendar->input_serial;
    node->state.calendar.pressed = TKUI_CORE_CALENDAR_NONE;
    node->state.calendar.pressed_visual = TKUI_CORE_CALENDAR_NONE;
    node->state.pressed = 0;
    if (window->input.key_owner == node->state.id)
    {
        window->input.key_owner = 0;
        window->input.held_key = 0;
    }
    if (window->input.captured == node->state.id)
    {
        int native_capture = window->input.native_capture;
        tkui_sdl_app_sdk_guard guard = tkui_sdl_app_sdk_enter(node->state.app);
        window->input.captured = 0;
        window->input.native_capture = 0;
        if (native_capture)
        {
            tkui_sdl_window_capture_pointer(window->native, 0);
        }
        tkui_sdl_app_sdk_leave(node->state.app, guard);
    }
}

void tkui_sdl_app_calendar_cancel(tkui_widget *node)
{
    calendar_release(node);
    node->state.calendar.hover = TKUI_CORE_CALENDAR_NONE;
    node->state.calendar.hover_visual = TKUI_CORE_CALENDAR_NONE;
    node->calendar->motion_active = 0;
    tkui_sdl_calendar_view_motion(node->calendar->view, -1, -1, 0, 0, 0);
}

tkui_status tkui_sdl_app_calendar_set_appearance(tkui_widget *node,
                                                 const tkui_style *style,
                                                 tkui_text_align alignment)
{
    tkui_app *app = node->state.app;
    tkui_window *window = (tkui_window *)tkui_core_tree_root(&tkui_sdl_app_tree, node);
    tkui_style previous_style = node->state.style;
    tkui_text_align previous_alignment = node->state.text_align;
    tkui_status status;
    tkui_sdl_app_sdk_guard guard;
    tkui_sdl_app_dispatch_begin(app);
    guard = tkui_sdl_app_sdk_enter(app);
    if (style)
    {
        node->state.style = *style;
    }
    else
    {
        node->state.text_align = alignment;
    }
    status = tkui_sdl_app_calendar_publish(node);
    if (status != TKUI_OK)
    {
        node->state.style = previous_style;
        node->state.text_align = previous_alignment;
    }
    else
    {
        tkui_sdl_canvas_invalidate(window->canvas, NULL);
        status = tkui_sdl_app_refresh_input(window);
    }
    tkui_sdl_app_sdk_leave(app, guard);
    return tkui_sdl_app_dispatch_end(app, status);
}
#endif

/**
 * @brief Checks the liveliness, UI thread, Calendar view and text backend.
 * @param node Borrowed handle or NULL.
 * @return OK or error; without text returns UNSUPPORTED before reading resources.
 */
static tkui_status calendar_check(const tkui_widget *node)
{
    tkui_status status = tkui_sdl_app_widget_check((tkui_widget *)node);
    if (status != TKUI_OK)
    {
        return status;
    }
    if (node->state.kind != TKUI_CALENDAR)
    {
        return tkui_sdl_app_remember(node->state.app, TKUI_ERROR_ARGUMENT);
    }
#ifdef TACTIK_SDL_APP_TEXT
    return tkui_sdl_app_remember(node->state.app, TKUI_OK);
#else
    return tkui_sdl_app_remember(node->state.app, TKUI_ERROR_UNSUPPORTED);
#endif
}

/**
 * @brief Publishes the prepared model along with the frame and geometry of the mixed window.
 * @param node Checked Calendar UI thread, not NULL.
 * @param candidate Borrowed tested model; copied, not NULL.
 * @param preserve_motion A non-zero value preserves the percentages for the user date pick.
 * @return OK or error with the previous model, gestures and frames saved; no CHANGE.
 */
static tkui_status calendar_commit_state(tkui_widget *node,
                                         const tkui_calendar_state *candidate,
                                         int preserve_motion)
{
#ifdef TACTIK_SDL_APP_TEXT
    tkui_app *app = node->state.app;
    tkui_window *window = (tkui_window *)tkui_core_tree_root(&tkui_sdl_app_tree, node);
    tkui_calendar_state previous = node->state.calendar;
    tkui_sdl_app_sdk_guard guard;
    tkui_status status;
    if (!memcmp(&previous, candidate, sizeof(previous)))
    {
        return tkui_sdl_app_remember(app, TKUI_OK);
    }
    tkui_sdl_app_dispatch_begin(app);
    guard = tkui_sdl_app_sdk_enter(app);
    node->state.calendar = *candidate;
    status = tkui_sdl_app_calendar_publish(node);
    if (status != TKUI_OK)
    {
        node->state.calendar = previous;
    }
    else
    {
        if (previous.view != candidate->view)
        {
            node->calendar->wheel_y = 0;
        }
        if (preserve_motion)
        {
            calendar_release(node);
        }
        else
        {
            tkui_sdl_app_calendar_cancel(node);
        }
        tkui_sdl_canvas_invalidate(window->canvas, NULL);
        status = tkui_sdl_app_refresh_input(window);
    }
    tkui_sdl_app_sdk_leave(app, guard);
    return tkui_sdl_app_dispatch_end(app, status);
#else
    (void)candidate;
    (void)preserve_motion;
    return tkui_sdl_app_remember(node->state.app, TKUI_ERROR_UNSUPPORTED);
#endif
}

/**
 * @brief Publishes a software change to the model and undoes the previous user gesture.
 * @param node Verified live Calendar UI thread, not NULL.
 * @param candidate Borrowed validated model, not NULL; copied before return.
 * @return OK or error of preparation with model/frames saved; no selection events.
 */
static tkui_status calendar_commit(tkui_widget *node, const tkui_calendar_state *candidate)
{
    return calendar_commit_state(node, candidate, 0);
}

/**
 * @brief Selects a date and displays its month without the event of the selection.
 * @param widget Live Calendar UI thread; NULL is rejected.
 * @param date Existing date 0001..9999 within inclusive range.
 * @return OK or argument/prepare error with the previous state retained.
 */
tkui_status tkui_calendar_set_date(tkui_widget *widget, tkui_date date)
{
    tkui_calendar_state candidate;
    tkui_status status = calendar_check(widget);
    if (status != TKUI_OK)
    {
        return status;
    }
    candidate = widget->state.calendar;
    if (!tkui_core_calendar_set_date(&candidate, date))
    {
        return tkui_sdl_app_remember(widget->state.app, TKUI_ERROR_ARGUMENT);
    }
    return calendar_commit(widget, &candidate);
}

/**
 * @brief Reads the selected date regardless of the displayed period.
 * @param widget Live Calendar UI thread; NULL is rejected.
 * @param date Mandatory output date, saved in case of error.
 * @return OK or error of handle/stream/argument/backend.
 */
tkui_status tkui_calendar_get_date(const tkui_widget *widget, tkui_date *date)
{
    tkui_status status = calendar_check(widget);
    if (status != TKUI_OK)
    {
        return status;
    }
    if (!date)
    {
        return tkui_sdl_app_remember(widget->state.app, TKUI_ERROR_ARGUMENT);
    }
    *date = widget->state.calendar.date;
    return TKUI_OK;
}

/**
 * @brief Changes the range and narrows the selection without events.
 * @param widget Live Calendar UI thread; NULL is rejected.
 * @param minimum Borrowing bottom date is either NULL for 01.01.0001; model alias is acceptable.
 * @param maximum Borrowing upper date is either NULL for 31.12.9999; model alias is acceptable.
 * @return OK or error with saving model, frames and geometry when training fails.
 */
tkui_status tkui_calendar_set_range(tkui_widget *widget,
                                    const tkui_date *minimum,
                                    const tkui_date *maximum)
{
    tkui_calendar_state candidate;
    tkui_status status = calendar_check(widget);
    if (status != TKUI_OK)
    {
        return status;
    }
    candidate = widget->state.calendar;
    if (!tkui_core_calendar_set_range(&candidate, minimum, maximum))
    {
        return tkui_sdl_app_remember(widget->state.app, TKUI_ERROR_ARGUMENT);
    }
    return calendar_commit(widget, &candidate);
}

/**
 * @brief Reads the inclusive boundaries of the range.
 * @param widget Live Calendar UI thread; NULL is rejected.
 * @param minimum Output of lower date or NULL if only maximum is needed.
 * @param maximum The upper date output or NULL if you only need the minimum.
 * @return OK or no write error; both NULL outputs are rejected.
 */
tkui_status tkui_calendar_get_range(const tkui_widget *widget,
                                    tkui_date *minimum,
                                    tkui_date *maximum)
{
    tkui_status status = calendar_check(widget);
    if (status != TKUI_OK)
    {
        return status;
    }
    if (!minimum && !maximum)
    {
        return tkui_sdl_app_remember(widget->state.app, TKUI_ERROR_ARGUMENT);
    }
    if (minimum)
    {
        *minimum = widget->state.calendar.minimum;
    }
    if (maximum)
    {
        *maximum = widget->state.calendar.maximum;
    }
    return TKUI_OK;
}

/**
 * @brief Displays the month at the day level, keeping the selected date.
 * @param widget Live Calendar UI thread; NULL is rejected.
 * @param year Year 1..9999.
 * @param month Month 1..12, crossing range.
 * @return OK or error without state change when preparation fails.
 */
tkui_status tkui_calendar_set_displayed_month(tkui_widget *widget, int year, int month)
{
    tkui_calendar_state candidate;
    tkui_status status = calendar_check(widget);
    if (status != TKUI_OK)
    {
        return status;
    }
    candidate = widget->state.calendar;
    if (!tkui_core_calendar_set_displayed_month(&candidate, year, month))
    {
        return tkui_sdl_app_remember(widget->state.app, TKUI_ERROR_ARGUMENT);
    }
    return calendar_commit(widget, &candidate);
}

/**
 * @brief Reads the displayed month separately from the selected date.
 * @param widget Live Calendar UI thread; NULL is rejected.
 * @param month Required exit; day=1 on success, saved on failure.
 * @return OK or error of handle/stream/argument/backend.
 */
tkui_status tkui_calendar_get_displayed_month(const tkui_widget *widget, tkui_date *month)
{
    tkui_status status = calendar_check(widget);
    if (status != TKUI_OK)
    {
        return status;
    }
    if (!month)
    {
        return tkui_sdl_app_remember(widget->state.app, TKUI_ERROR_ARGUMENT);
    }
    month->year = widget->state.calendar.year;
    month->month = widget->state.calendar.month;
    month->day = 1;
    return TKUI_OK;
}

/**
 * @brief Changes the level and normalizes the focus of the eventless period.
 * @param widget Live Calendar UI thread; NULL is rejected.
 * @param view DAYS, MONTHS or YEARS.
 * @return OK or error without changing the previous state when the preparation fails.
 */
tkui_status tkui_calendar_set_view(tkui_widget *widget, tkui_calendar_view view)
{
    tkui_calendar_state candidate;
    tkui_status status = calendar_check(widget);
    if (status != TKUI_OK)
    {
        return status;
    }
    candidate = widget->state.calendar;
    if (!tkui_core_calendar_set_view(&candidate, view))
    {
        return tkui_sdl_app_remember(widget->state.app, TKUI_ERROR_ARGUMENT);
    }
    return calendar_commit(widget, &candidate);
}

/**
 * @brief Returns the current level of Calendar.
 * @param widget Live Calendar UI thread; NULL is rejected.
 * @return DAYS/MONTHS/YEARS; DAYS in case of error, the reason is written in the app.
 */
tkui_calendar_view tkui_calendar_get_view(const tkui_widget *widget)
{
    if (calendar_check(widget) != TKUI_OK)
    {
        return TKUI_CALENDAR_DAYS;
    }
    return widget->state.calendar.view;
}

/**
 * @brief Changes the start of the week, while retaining the date and the displayed period.
 * @param widget Live Calendar UI thread; NULL is rejected.
 * @param day -1 for locale, 0=Monday..6=Sunday.
 * @return OK or error with rebound when failure of preparation.
 */
tkui_status tkui_calendar_set_first_day_of_week(tkui_widget *widget, int day)
{
    tkui_calendar_state candidate;
    tkui_status status = calendar_check(widget);
    if (status != TKUI_OK)
    {
        return status;
    }
    if (day < -1 || day > 6)
    {
        return tkui_sdl_app_remember(widget->state.app, TKUI_ERROR_ARGUMENT);
    }
    candidate = widget->state.calendar;
    candidate.first_day = day;
    return calendar_commit(widget, &candidate);
}

/**
 * @brief Reads the week start configuration.
 * @param widget Live Calendar UI thread; NULL is rejected.
 * @return 0..6 or -1 for locale/error; the reason is written to the app.
 */
int tkui_calendar_get_first_day_of_week(const tkui_widget *widget)
{
    if (calendar_check(widget) != TKUI_OK)
    {
        return -1;
    }
    return widget->state.calendar.first_day;
}

/**
 * @brief Changes the visibility of the Today transition and the overall geometry of the window.
 * @param widget Live Calendar UI thread; NULL is rejected.
 * @param visible Zero hides, other values show.
 * @return OK or error with rebound when failure of preparation.
 */
tkui_status tkui_calendar_set_today_visible(tkui_widget *widget, int visible)
{
    tkui_calendar_state candidate;
    tkui_status status = calendar_check(widget);
    if (status != TKUI_OK)
    {
        return status;
    }
    candidate = widget->state.calendar;
    candidate.today_visible = !!visible;
    return calendar_commit(widget, &candidate);
}

/**
 * @brief Reads the visibility of the transition to today.
 * @param widget Live Calendar UI thread; NULL is rejected.
 * @return One for visibility, zero for hidden/error.
 */
int tkui_calendar_get_today_visible(const tkui_widget *widget)
{
    if (calendar_check(widget) != TKUI_OK)
    {
        return 0;
    }
    return widget->state.calendar.today_visible;
}

/**
 * @brief Atomically replaces the locale and independent frames of the mixed window.
 * @param widget Live Calendar UI thread; NULL is rejected.
 * @param locale The copyable strict UTF-8 name of the installed locale; NULL selects the system locale.
 * @return OK or error saving previous locale/model/frames; no selection events.
 */
tkui_status tkui_calendar_set_locale_utf8(tkui_widget *widget, const char *locale)
{
    tkui_status status = calendar_check(widget);
    if (status != TKUI_OK)
    {
        return status;
    }
#ifdef TACTIK_SDL_APP_TEXT
    {
        tkui_app *app = widget->state.app;
        tkui_window *window = (tkui_window *)tkui_core_tree_root(&tkui_sdl_app_tree, widget);
        tkui_sdl_app_calendar *resource = widget->calendar;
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
            status = tkui_sdl_app_calendar_publish(widget);
            if (status != TKUI_OK)
            {
                resource->locale = previous;
                resource->locale_name = previous_name;
            }
            else
            {
                candidate = previous;
                name = previous_name;
                tkui_sdl_app_calendar_cancel(widget);
                tkui_sdl_canvas_invalidate(window->canvas, NULL);
                status = tkui_sdl_app_refresh_input(window);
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
 * @param widget Live Calendar UI thread; NULL is rejected.
 * @param buffer Caller exit without alias resources; NULL requests size.
 * @param capacity Capacity in bytes with zero; short buffer is retained.
 * @return Required bytes with zero or zero in case of handle/stream/backend error.
 */
size_t tkui_calendar_get_locale_utf8(const tkui_widget *widget, char *buffer, size_t capacity)
{
    if (calendar_check(widget) != TKUI_OK)
    {
        return 0;
    }
#ifdef TACTIK_SDL_APP_TEXT
    {
        const char *name = widget->calendar->locale_name ? widget->calendar->locale_name : "";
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
 * @param widget Live Calendar UI thread; NULL is rejected.
 * @param locale The copyable platform wchar_t text; NULL selects the system locale.
 * @return OK or conversion/preparation error; previous resources are retained on failure.
 */
tkui_status tkui_calendar_set_locale(tkui_widget *widget, const wchar_t *locale)
{
    tkui_status status = calendar_check(widget);
    char *name;
    size_t bytes;
    if (status != TKUI_OK)
    {
        return status;
    }
    if (!locale)
    {
        return tkui_calendar_set_locale_utf8(widget, NULL);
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
    status = tkui_calendar_set_locale_utf8(widget, name);
    tkui_free(name);
    return status;
}

/**
 * @brief Reads the locale name into the platform wchar_t without partial writing.
 * @param widget Live Calendar UI thread; NULL is rejected.
 * @param buffer Caller exit without alias resources; NULL requests size.
 * @param capacity Capacity in wchar_t with zero; short buffer is retained.
 * @return Required capacity with zero or zero in case of handle/stream/backend error.
 */
size_t tkui_calendar_get_locale(const tkui_widget *widget, wchar_t *buffer, size_t capacity)
{
    if (calendar_check(widget) != TKUI_OK)
    {
        return 0;
    }
#ifdef TACTIK_SDL_APP_TEXT
    return tkui_utf8_to_wide(
        widget->calendar->locale_name ? widget->calendar->locale_name : "", buffer, capacity);
#else
    (void)buffer;
    (void)capacity;
    return 0;
#endif
}

#ifdef TACTIK_SDL_APP_TEXT
/**
 * @brief Tests the ability to continue after a user callback.
 * @param node The held Calendar, possibly deleted, is not NULL.
 * @return One for a live available visible node and ancestors, otherwise zero.
 */
static int calendar_available(const tkui_widget *node)
{
    return !node->state.dead && tkui_core_tree_enabled(&tkui_sdl_app_tree, node) &&
           tkui_core_tree_visible(&tkui_sdl_app_tree, node, NULL, NULL);
}

/**
 * @brief Returns the date by value without any separations or borrowing of the modified data.
 * @param node The live Calendar held outside the SDK guard, not NULL.
 * @param type CHANGE or ACTIVATE.
 * @param date An independent accepted date of an event.
 * @return The callback returns nothing; it can change the model, binding, or remove the source.
 */
static void calendar_emit(tkui_widget *node, tkui_event_type type, tkui_date date)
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
        event.date = date;
        tkui_events_dispatch_utf8(&node->state.app->state.dispatch_depth, binding, &event);
    }
    else if (binding->handler)
    {
        tkui_event event = { 0 };
        event.type = type;
        event.source = node;
        event.date = date;
        tkui_events_dispatch(&node->state.app->state.dispatch_depth, binding, &event);
    }
}

/**
 * @brief Accepts user choices atomically before events and filters out obsolete activation.
 * @param node The live Calendar held outside the SDK guard, not NULL.
 * @param date A valid date within the range.
 * @param activate A non-zero value additionally requests ACTIVATE after CHANGE.
 * @return OK or preparation error without events; callback can change/delete the source.
 */
static tkui_status calendar_choose(tkui_widget *node, tkui_date date, int activate)
{
    tkui_date previous = node->state.calendar.date;
    tkui_calendar_state candidate = node->state.calendar;
    tkui_status status;
    uint64_t serial;
    if (!tkui_core_calendar_set_date(&candidate, date))
    {
        return TKUI_ERROR_ARGUMENT;
    }
    status = calendar_commit_state(node, &candidate, 1);
    serial = node->calendar->input_serial;
    if (status != TKUI_OK)
    {
        return status;
    }
    if (tkui_core_date_compare(previous, date))
    {
        calendar_emit(node, TKUI_CHANGE, date);
    }
    /* CHANGE can replace the model or close the window without changing the numerical date of the selection. */
    if (activate && calendar_available(node) && serial == node->calendar->input_serial &&
        !tkui_core_date_compare(node->state.calendar.date, date))
    {
        calendar_emit(node, TKUI_ACTIVATE, date);
    }
    return TKUI_OK;
}

/**
 * @brief Apply the general keyboard layout to the independent model candidate.
 * @param node The live Calendar held outside the SDK guard, not NULL.
 * @param event Borrowed KEY_DOWN, not NULL; Alt/Super are not considered navigation.
 * @param window Live window router, not NULL; gets a preparation error.
 * @return The unit for the processed command, otherwise zero; text input is not used.
 */
static int calendar_key(tkui_widget *node, const tkui_sdl_event *event, tkui_window *window)
{
    tkui_calendar_key_command command;
    tkui_calendar_key_result result;
    tkui_calendar_state candidate = node->state.calendar;
    tkui_date today = { 0 };
    if (!tkui_sdl_calendar_command(event->key, &command) ||
        (event->modifiers & (TKUI_SDL_MOD_ALT | TKUI_SDL_MOD_SUPER)))
    {
        return 0;
    }
    if (command == TKUI_CALENDAR_KEY_ENTER && event->repeat)
    {
        return 1;
    }
    if (command == TKUI_CALENDAR_KEY_HOME && (event->modifiers & TKUI_SDL_MOD_CONTROL))
    {
        window->input_status = calendar_today(&today);
        if (window->input_status != TKUI_OK)
        {
            return 1;
        }
    }
    if (!tkui_core_calendar_key(&candidate,
                                command,
                                !!(event->modifiers & TKUI_SDL_MOD_CONTROL),
                                !!(event->modifiers & TKUI_SDL_MOD_SHIFT),
                                today,
                                &result))
    {
        return 0;
    }
    switch (result.action)
    {
        case TKUI_CALENDAR_ACTION_DATE:
        case TKUI_CALENDAR_ACTION_ACTIVATE:
            window->input_status =
                calendar_choose(node, result.date, result.action == TKUI_CALENDAR_ACTION_ACTIVATE);
            return 1;
        case TKUI_CALENDAR_ACTION_VIEW:
            tkui_core_calendar_set_view(&candidate, (tkui_calendar_view)result.value);
            break;
        case TKUI_CALENDAR_ACTION_BROWSE:
            tkui_core_calendar_browse(&candidate, result.value);
            break;
        case TKUI_CALENDAR_ACTION_FOCUS:
            candidate.picker_index = result.value;
            break;
        case TKUI_CALENDAR_ACTION_PERIOD:
            tkui_core_calendar_choose_period(&candidate, result.value);
            break;
        default:
            return 1;
    }
    window->input_status = calendar_commit(node, &candidate);
    return 1;
}

/**
 * @brief Finds the target image by SDL coordinates with the actual pixel density of the window.
 * @param node A retained Calendar with a frame, not NULL.
 * @param window A live geometry owner, not NULL.
 * @param x Horizontal coordinate in SDL units.
 * @param y Vertical coordinate in SDL units.
 * @return Common target code or NONE on conversion error/failure.
 */
static int calendar_hit(tkui_widget *node, tkui_window *window, float x, float y)
{
    int32_t px, py;
    if (!tkui_core_point_to_pixels(x,
                                   y,
                                   window->size.width,
                                   window->size.height,
                                   window->size.pixel_width,
                                   window->size.pixel_height,
                                   &px,
                                   &py))
    {
        return TKUI_CORE_CALENDAR_NONE;
    }
    return tkui_sdl_calendar_view_hit(node->calendar->view, px, py);
}

int tkui_sdl_app_calendar_motion(tkui_widget *node, uint64_t now, uint64_t *deadline, int reset)
{
    tkui_sdl_app_calendar *resource = node->calendar;
    tkui_window *window = (tkui_window *)tkui_core_tree_root(&tkui_sdl_app_tree, node);
    tkui_calendar_state *state = &node->state.calendar;
    int available = calendar_available(node), active;
    /* Router removes the common pressed before REDRAW, so check the own gesture goal. */
    if (!available || reset ||
        (state->pressed != TKUI_CORE_CALENDAR_NONE && window->input.captured != node->state.id))
    {
        calendar_release(node);
        if (!available || reset)
        {
            resource->wheel_y = 0;
        }
    }
    state->hover =
        available && node->state.hover && window->input.pointer_valid
            ? calendar_hit(node, window, window->input.pointer_x, window->input.pointer_y)
            : TKUI_CORE_CALENDAR_NONE;
    state->hover_visual = state->hover;
    state->pressed_visual =
        state->hover == state->pressed ? state->pressed : TKUI_CORE_CALENDAR_NONE;
    active = tkui_sdl_calendar_view_motion(resource->view,
                                           state->hover_visual,
                                           state->pressed_visual,
                                           available,
                                           !reset && node->state.app->state.animate_controls,
                                           (uint32_t)now);
    if (active || resource->motion_active || reset)
    {
        tkui_sdl_canvas_invalidate(window->canvas, &node->state.layout_bounds);
    }
    resource->motion_active = active;
    if (active && deadline)
    {
        uint64_t next = now > UINT64_MAX - 15 ? UINT64_MAX : now + 15;
        if (next < *deadline)
        {
            *deadline = next;
        }
    }
    return active;
}

/**
 * @brief Performs the available snapshot action after the pointer gesture is completed.
 * @param node The live Calendar held outside the SDK guard, not NULL.
 * @param target General arrow/heading/today code or cell index.
 * @return OK or preparation error; an outdated inaccessible target does not change anything.
 */
static tkui_status calendar_activate(tkui_widget *node, int target)
{
    tkui_calendar_state candidate = node->state.calendar;
    tkui_date date;
    if (target == TKUI_CORE_CALENDAR_TODAY)
    {
        tkui_status status = calendar_today(&date);
        if (status != TKUI_OK)
        {
            return status;
        }
        return tkui_core_calendar_selectable(&candidate, date) ? calendar_choose(node, date, 1)
                                                               : TKUI_OK;
    }
    if (target == TKUI_CORE_CALENDAR_PREVIOUS || target == TKUI_CORE_CALENDAR_NEXT)
    {
        if (!tkui_core_calendar_browse(&candidate, target == TKUI_CORE_CALENDAR_PREVIOUS ? -1 : 1))
        {
            return TKUI_OK;
        }
    }
    else if (target == TKUI_CORE_CALENDAR_HEADER)
    {
        if (!tkui_core_calendar_set_view(&candidate, (tkui_calendar_view)(candidate.view + 1)))
        {
            return TKUI_OK;
        }
    }
    else if (candidate.view != TKUI_CALENDAR_DAYS)
    {
        if (!tkui_core_calendar_choose_period(&candidate, target))
        {
            return TKUI_OK;
        }
    }
    else
    {
        int first = candidate.first_day >= 0
                        ? candidate.first_day
                        : tkui_calendar_locale_first_weekday(node->calendar->locale);
        if (!tkui_core_calendar_cell_date(&candidate, first, target, &date) ||
            !tkui_core_calendar_selectable(&candidate, date))
        {
            return TKUI_OK;
        }
        return calendar_choose(node, date, 1);
    }
    return calendar_commit(node, &candidate);
}

/**
 * @brief Starts or ends a left-click gesture with focus callback protection.
 * @param node The live Calendar held outside the SDK guard, not NULL.
 * @param event Borrowed POINTER_DOWN/UP left button, not NULL.
 * @param window Live owner of capture and input_status, not NULL.
 * @return Returns nothing; the selection is only executed when dropped over the target.
 */
static void calendar_pointer(tkui_widget *node, const tkui_sdl_event *event, tkui_window *window)
{
    tkui_app *app = node->state.app;
    if (event->type == TKUI_SDL_EVENT_POINTER_DOWN)
    {
        uint64_t serial;
        tkui_sdl_status status = TKUI_SDL_OK;
        tkui_sdl_app_sdk_guard guard;
        calendar_release(node);
        serial = node->calendar->input_serial;
        guard = tkui_sdl_app_sdk_enter(app);
        if (node->state.focus_policy & TKUI_FOCUS_CLICK)
        {
            status = tkui_sdl_input_focus(&window->input, node->state.id);
        }
        tkui_sdl_app_sdk_leave(app, guard);
        if (status != TKUI_SDL_OK)
        {
            window->input_status = TKUI_ERROR_PLATFORM;
        }
        else if (calendar_available(node) && serial == node->calendar->input_serial &&
                 (!(node->state.focus_policy & TKUI_FOCUS_CLICK) ||
                  window->input.focused == node->state.id) &&
                 (!window->input.captured || window->input.captured == node->state.id))
        {
            int target = calendar_hit(node, window, event->x, event->y);
            if (target != TKUI_CORE_CALENDAR_NONE)
            {
                guard = tkui_sdl_app_sdk_enter(app);
                node->state.calendar.pressed = target;
                node->state.pressed = 1;
                window->input.captured = node->state.id;
                window->input.native_capture =
                    tkui_sdl_window_capture_pointer(window->native, 1) == TKUI_SDL_OK;
                tkui_sdl_app_sdk_leave(app, guard);
            }
        }
    }
    else
    {
        int target = calendar_hit(node, window, event->x, event->y);
        int activate = node->state.pressed && window->input.captured == node->state.id &&
                       target != TKUI_CORE_CALENDAR_NONE && target == node->state.calendar.pressed;
        calendar_release(node);
        if (activate && calendar_available(node))
        {
            window->input_status = calendar_activate(node, target);
        }
    }
}

/**
 * @brief Browse pages by fractional SDL wheel without changing the selected date.
 * @param node The live Calendar held outside the SDK guard, not NULL.
 * @param event Borrowed WHEEL with vertical shift in SDL steps.
 * @param window A live owner of input_status, not NULL.
 * @return Unit for the end of a non-zero vertical wheel, otherwise zero. The general plan
 *     limits the long range transition to a logarithmic number of checks; the preparation error
 *     preserves the model, frame and previous fractional balance.
 */
static int calendar_wheel(tkui_widget *node, const tkui_sdl_event *event, tkui_window *window)
{
    tkui_calendar_state candidate = node->state.calendar;
    double remainder;
    int pages;
    if (!tkui_core_calendar_wheel(
            &candidate, node->calendar->wheel_y, event->delta_y, &pages, &remainder))
    {
        return 0;
    }
    if (pages)
    {
        tkui_core_calendar_browse(&candidate, pages);
        window->input_status = calendar_commit(node, &candidate);
    }
    if (window->input_status == TKUI_OK)
    {
        node->calendar->wheel_y = remainder;
    }
    return 1;
}

int tkui_sdl_app_calendar_notify(tkui_widget *node,
                                 tkui_sdl_input_notice notice,
                                 const tkui_sdl_event *event,
                                 tkui_window *window)
{
    int handled = 0;
    tkui_app *app = node->state.app;
    tkui_sdl_app_sdk_guard previous = tkui_sdl_app_sdk_enter(app), released = { 0, 0 };
    /* The external router keeps the lifetime; the public operations themselves protect the SDK calls. */
    tkui_sdl_app_sdk_leave(app, released);
    if (notice == TKUI_SDL_INPUT_FOCUS_LOST)
    {
        tkui_sdl_app_calendar_cancel(node);
    }
    else if (notice == TKUI_SDL_INPUT_EVENT && event && calendar_available(node))
    {
        if (event->type == TKUI_SDL_EVENT_KEY_DOWN)
        {
            if (event->key == TKUI_SDL_KEY_ESCAPE && node->state.pressed)
            {
                calendar_release(node);
                handled = 1;
            }
            else
            {
                handled = calendar_key(node, event, window);
            }
        }
        else if ((event->type == TKUI_SDL_EVENT_POINTER_DOWN ||
                  event->type == TKUI_SDL_EVENT_POINTER_UP) &&
                 event->button == TKUI_SDL_BUTTON_LEFT)
        {
            calendar_pointer(node, event, window);
            handled = 1;
        }
        else if (event->type == TKUI_SDL_EVENT_WHEEL)
        {
            handled = calendar_wheel(node, event, window);
        }
    }
    if (!node->state.dead)
    {
        tkui_sdl_app_calendar_motion(node, tkui_sdl_ticks(), NULL, 0);
        tkui_sdl_canvas_invalidate(window->canvas, &node->state.layout_bounds);
    }
    tkui_sdl_app_sdk_leave(app, previous);
    return handled;
}
#endif
