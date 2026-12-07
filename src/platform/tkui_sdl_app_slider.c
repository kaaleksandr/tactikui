/** @file tkui_sdl_app_slider.c @brief Public properties and the SDL Slider atomic model. */
#include "tkui_sdl_app_internal.h"
#include <tactik/tkui_unicode.h>
#include <string.h>
#ifdef TACTIK_SDL_APP_TEXT
#include "tkui_sdl_app_slider_internal.h"
#endif

/**
 * @brief Checks the flow, lifetime, and slider type before accessing the general model.
 * @param widget Borrowed UI thread handle or NULL for failure.
 * @return OK or ARGUMENT/THREAD; the cause is saved in the available app.
 */
static tkui_status slider_check(const tkui_widget *widget)
{
    tkui_status status = tkui_sdl_app_widget_check((tkui_widget *)widget);
    if (status == TKUI_OK && widget->state.kind != TKUI_SLIDER)
    {
        status = tkui_sdl_app_remember(widget->state.app, TKUI_ERROR_ARGUMENT);
    }
    return status == TKUI_OK ? tkui_sdl_app_remember(widget->state.app, TKUI_OK) : status;
}

/**
 * @brief Publishes candidate properties without events, restoring the previous ones on failure.
 * @param widget Verified live slider UI thread; not NULL.
 * @param next Borrowing snapshot of properties; ticks are passed shallowly without changing ownership.
 * @param relayout A non-zero value requires atomic substitution of font/caption/layout.
 * @return OK or error; the caller controls the ownership of the candidate ticks after return.
 */
static tkui_status slider_change(tkui_widget *widget, const tkui_slider_state *next, int relayout)
{
#ifdef TACTIK_SDL_APP_TEXT
    tkui_app *app = widget->state.app;
    tkui_slider_state previous = widget->state.slider;
    tkui_sdl_app_sdk_guard guard;
    tkui_status status = TKUI_OK;
    tkui_window *window = (tkui_window *)tkui_core_tree_root(&tkui_sdl_app_tree, widget);
    tkui_sdl_app_dispatch_begin(app);
    guard = tkui_sdl_app_sdk_enter(app);
    widget->state.slider = *next;
    if (relayout)
    {
        status = tkui_sdl_app_slider_publish(widget);
        if (status != TKUI_OK)
        {
            widget->state.slider = previous;
        }
    }
    else
    {
        tkui_sdl_canvas_invalidate(window->canvas, &widget->state.layout_bounds);
    }
    tkui_sdl_app_sdk_leave(app, guard);
    return tkui_sdl_app_dispatch_end(app, status);
#else
    (void)next;
    (void)relayout;
    return tkui_sdl_app_remember(widget->state.app, TKUI_ERROR_UNSUPPORTED);
#endif
}

#ifdef TACTIK_SDL_APP_TEXT
/**
 * @brief Silently limits the numeric properties and the preposition to the new range.
 * @param node Verified live slider UI thread; not NULL.
 * @param minimum Lower inclusion limit int
 * @param maximum Upper inclusive limit int, not less than minimum.
 * @param value An arbitrary int value, limited by a range.
 * @param range_only A non-zero value preserves/limits drag preview even at the previous limits;
 * zero corresponds to set_value and resets preview to the accepted value.
 * @return OK or error with previous properties/drawing; CHANGE is not sent.
 */
tkui_status tkui_sdl_app_slider_set_numeric(
    tkui_widget *node, int minimum, int maximum, int value, int range_only)
{
    tkui_app *app = node->state.app;
    tkui_sdl_app_sdk_guard guard;
    int previous_minimum = node->state.minimum, previous_maximum = node->state.maximum;
    int previous_value = node->state.value, previous_position = node->state.slider.position;
    int range_changed = minimum != previous_minimum || maximum != previous_maximum;
    tkui_status status = TKUI_OK;
    tkui_window *window = (tkui_window *)tkui_core_tree_root(&tkui_sdl_app_tree, node);
    value = value < minimum ? minimum : value > maximum ? maximum : value;
    tkui_sdl_app_dispatch_begin(app);
    guard = tkui_sdl_app_sdk_enter(app);
    node->state.minimum = minimum;
    node->state.maximum = maximum;
    node->state.value = value;
    node->state.slider.position = range_only && node->state.slider.dragging
                                      ? (previous_position < minimum   ? minimum
                                         : previous_position > maximum ? maximum
                                                                       : previous_position)
                                      : value;
    if (range_changed)
    {
        status = tkui_sdl_app_slider_publish(node);
    }
    if (status != TKUI_OK)
    {
        node->state.minimum = previous_minimum;
        node->state.maximum = previous_maximum;
        node->state.value = previous_value;
        node->state.slider.position = previous_position;
    }
    else
    {
        tkui_sdl_canvas_invalidate(window->canvas, &node->state.layout_bounds);
    }
    tkui_sdl_app_sdk_leave(app, guard);
    return tkui_sdl_app_dispatch_end(app, status);
}
#endif

/**
 * @brief Changes both positive keyboard steps without re-processing the text.
 * @param widget Live Slider UI thread; not NULL.
 * @param single_step The positive step of the arrows in units of value.
 * @param page_step The positive Page step in units of value.
 * @return OK or ARGUMENT/THREAD; no events, wrong steps are retained.
 */
tkui_status tkui_slider_set_steps(tkui_widget *widget, int single_step, int page_step)
{
    tkui_status status = slider_check(widget);
    if (status != TKUI_OK)
    {
        return status;
    }
    if (single_step <= 0 || page_step <= 0)
    {
        return tkui_sdl_app_remember(widget->state.app, TKUI_ERROR_ARGUMENT);
    }
    widget->state.slider.single_step = single_step;
    widget->state.slider.page_step = page_step;
    return tkui_sdl_app_remember(widget->state.app, TKUI_OK);
}

/**
 * @brief Atomically replaces the UTF-8 model and all derivative captions/slider sizes.
 * @param widget Live Slider UI thread; not NULL.
 * @param items Borrowing strictly incremental interpolations, count of elements; NULL when
 * count=0. Signatures are strictly UTF-8, NULL is normalized to empty; current string aliases
 * allowed.
 * @param count Non-negative number of elements; models and captions are copied.
 * @return OK or ARGUMENT/MEMORY/FORMAT/THREAD/error font/layout; failure saves the entire drawing.
 */
tkui_status tkui_slider_set_ticks_utf8(tkui_widget *widget,
                                       const tkui_slider_tick_utf8 *items,
                                       int count)
{
    tkui_slider_state next;
    tkui_slider_model previous;
    tkui_status status = slider_check(widget);
    if (status != TKUI_OK)
    {
        return status;
    }
    next = widget->state.slider;
    previous = next.ticks;
    memset(&next.ticks, 0, sizeof(next.ticks));
    status = tkui_core_slider_model_set_ticks(&next.ticks, items, count);
    if (status != TKUI_OK)
    {
        return tkui_sdl_app_remember(widget->state.app, status);
    }
    next.ticks.revision = previous.revision + 1;
    if (!next.ticks.revision)
    {
        next.ticks.revision = 1;
    }
    status = slider_change(widget, &next, 1);
    if (status == TKUI_OK)
    {
        tkui_core_slider_model_dispose(&previous);
    }
    else
    {
        tkui_core_slider_model_dispose(&next.ticks);
    }
    return status;
}

/**
 * @brief Strictly converts classic captions and publishes a single UTF-8 model Slider.
 * @param widget Live Slider UI thread; not NULL.
 * @param ticks Borrowing strictly incremental interpolations, NULL at count=0; strings wchar_t.
 * NULL caption means empty; invalid UTF-16/UTF-32 is rejected without model change.
 * @param count The non-negative number of items to copy.
 * @return OK or check/memory/font/layout error; temporary UTF-8 strings are released.
 */
tkui_status tkui_slider_set_ticks(tkui_widget *widget, const tkui_slider_tick *ticks, int count)
{
    tkui_slider_tick_utf8 *converted = NULL;
    tkui_status status = slider_check(widget);
    tkui_app *app;
    int index;
    if (status != TKUI_OK)
    {
        return status;
    }
    app = widget->state.app;
    if (count < 0 || (count && !ticks) || (size_t)count > SIZE_MAX / sizeof(*converted))
    {
        return tkui_sdl_app_remember(app, TKUI_ERROR_ARGUMENT);
    }
    for (index = 1; index < count; ++index)
    {
        if (ticks[index - 1].value >= ticks[index].value)
        {
            return tkui_sdl_app_remember(app, TKUI_ERROR_ARGUMENT);
        }
    }
    if (count)
    {
        converted = (tkui_slider_tick_utf8 *)tkui_alloc((size_t)count * sizeof(*converted));
        if (!converted)
        {
            return tkui_sdl_app_remember(app, TKUI_ERROR_MEMORY);
        }
    }
    for (index = 0; index < count && status == TKUI_OK; ++index)
    {
        converted[index].value = ticks[index].value;
        if (ticks[index].label)
        {
            size_t bytes = tkui_wide_to_utf8(ticks[index].label, NULL, 0);
            char *text;
            if (!bytes)
            {
                status = TKUI_ERROR_ARGUMENT;
                break;
            }
            text = (char *)tkui_alloc(bytes);
            if (!text)
            {
                status = TKUI_ERROR_MEMORY;
                break;
            }
            tkui_wide_to_utf8(ticks[index].label, text, bytes);
            converted[index].label = text;
        }
    }
    if (status == TKUI_OK)
    {
        status = tkui_slider_set_ticks_utf8(widget, converted, count);
    }
    for (index = 0; index < count; ++index)
    {
        tkui_free((void *)converted[index].label);
    }
    tkui_free(converted);
    return tkui_sdl_app_remember(app, status);
}

/**
 * @brief Checks the index before reading the common model's unchangeable string.
 * @param widget Borrowed Slider UI thread or NULL.
 * @param index Index 0..count-1; invalid index is rejected before accessing the array.
 * @return Borrowed UTF-8 string before model replacement or NULL on error.
 */
static const char *slider_label(const tkui_widget *widget, int index)
{
    if (slider_check(widget) != TKUI_OK)
    {
        return NULL;
    }
    if (index < 0 || index >= widget->state.slider.ticks.count)
    {
        tkui_sdl_app_remember(widget->state.app, TKUI_ERROR_ARGUMENT);
        return NULL;
    }
    return widget->state.slider.ticks.ticks[index].label;
}

/**
 * @brief Copy the source UTF-8 caption without allocations and temporary UTF-16.
 * @param widget Borrowed Slider UI thread or NULL.
 * @param index Index 0..count-1.
 * @param buffer Borrowing output or NULL for capacity request.
 * @param capacity The buffer capacity in bytes with zero; the small buffer is not changed.
 * @return Required bytes with zero or 0 if check failed; successful read saves OK.
 */
size_t tkui_slider_get_tick_label_utf8(const tkui_widget *widget,
                                       int index,
                                       char *buffer,
                                       size_t capacity)
{
    const char *label = slider_label(widget, index);
    size_t required;
    if (!label)
    {
        return 0;
    }
    required = strlen(label) + 1;
    if (buffer && capacity >= required)
    {
        memcpy(buffer, label, required);
    }
    tkui_sdl_app_remember(widget->state.app, TKUI_OK);
    return required;
}

/**
 * @brief Copy the UTF-8 caption to the platform wchar_t without allocating memory.
 * @param widget Borrowed Slider UI thread or NULL.
 * @param index Index 0..count-1.
 * @param buffer Borrowing output or NULL for capacity request.
 * @param capacity Capacity in wchar_t with zero; small buffer is not changed.
 * @return Required wchar_t with zero or 0 on error; UTF-16 on Windows, UTF-32 on Linux.
 */
size_t tkui_slider_get_tick_label(const tkui_widget *widget,
                                  int index,
                                  wchar_t *buffer,
                                  size_t capacity)
{
    const char *label = slider_label(widget, index);
    size_t required;
    if (!label)
    {
        return 0;
    }
    required = tkui_utf8_to_wide(label, buffer, capacity);
    tkui_sdl_app_remember(widget->state.app, required ? TKUI_OK : TKUI_ERROR_ARGUMENT);
    return required;
}

/**
 * @brief Reads the value of a user hitch without accessing the derived font caches.
 * @param widget Borrowed Slider UI thread or NULL.
 * @param index Index 0..count-1.
 * @return A numeric value of the stop or 0 in case of error, the reason is stored in the app.
 */
int tkui_slider_get_tick_value(const tkui_widget *widget, int index)
{
    return slider_label(widget, index) ? widget->state.slider.ticks.ticks[index].value : 0;
}

/**
 * @brief Reads the requested Slider single_step property from the general state without allocations.
 * @param widget Borrowed Slider UI thread or NULL for failure.
 * @return Value single_step; 0 when check fails, the cause is saved in the app.
 */
int tkui_slider_get_single_step(const tkui_widget *widget)
{
    return slider_check(widget) == TKUI_OK ? widget->state.slider.single_step : 0;
}

/**
 * @brief Reads the requested Slider page_step property from the general state without allocations.
 * @param widget Borrowed Slider UI thread or NULL for failure.
 * @return The value of page_step; 0 when the check fails, the reason is saved in the app.
 */
int tkui_slider_get_page_step(const tkui_widget *widget)
{
    return slider_check(widget) == TKUI_OK ? widget->state.slider.page_step : 0;
}

/**
 * @brief Reads the requested Slider tracking property from the general state without allocations.
 * @param widget Borrowed Slider UI thread or NULL for failure.
 * @return Value tracking; 0 if check failed, the reason is saved in the app.
 */
int tkui_slider_get_tracking(const tkui_widget *widget)
{
    return slider_check(widget) == TKUI_OK ? widget->state.slider.tracking : 0;
}

/**
 * @brief Reads the requested Slider reversed property from the general state without allocations.
 * @param widget Borrowed Slider UI thread or NULL for failure.
 * @return Value reversed; 0 if check failed, the cause is saved in the app.
 */
int tkui_slider_get_reversed(const tkui_widget *widget)
{
    return slider_check(widget) == TKUI_OK ? widget->state.slider.reversed : 0;
}

/**
 * @brief Reads the requested Slider position property from the general state without allocations.
 * @param widget Borrowed Slider UI thread or NULL for failure.
 * @return Value position; 0 if check fails, the reason is saved in the app.
 */
int tkui_slider_get_position(const tkui_widget *widget)
{
    return slider_check(widget) == TKUI_OK ? widget->state.slider.position : 0;
}

/**
 * @brief Reads the requested Slider dragging property from the general state without allocations.
 * @param widget Borrowed Slider UI thread or NULL for failure.
 * @return Value of dragging; 0 if check failed, the reason is saved in the app.
 */
int tkui_slider_get_dragging(const tkui_widget *widget)
{
    return slider_check(widget) == TKUI_OK ? widget->state.slider.dragging : 0;
}

/**
 * @brief Reads the requested Slider orientation property from the general state without allocations.
 * @param widget Borrowed Slider UI thread or NULL for failure.
 * @return Value orientation; TKUI_HORIZONTAL when check error, the reason is saved in the app.
 */
tkui_orientation tkui_slider_get_orientation(const tkui_widget *widget)
{
    return slider_check(widget) == TKUI_OK ? widget->state.slider.orientation : TKUI_HORIZONTAL;
}

/**
 * @brief Reads the requested Slider tick_placement property from the general state without allocations.
 * @param widget Borrowed Slider UI thread or NULL for failure.
 * @return The value of tick_placement; TKUI_SLIDER_TICKS_NONE when the check fails, the reason is saved in the app.
 */
tkui_slider_tick_placement tkui_slider_get_tick_placement(const tkui_widget *widget)
{
    return slider_check(widget) == TKUI_OK ? widget->state.slider.tick_placement
                                           : TKUI_SLIDER_TICKS_NONE;
}

/**
 * @brief Reads the requested Slider tick_interval property from the general state without allocations.
 * @param widget Borrowed Slider UI thread or NULL for failure.
 * @return The value of tick_interval; 0 when the check fails, the reason is saved in the app.
 */
int tkui_slider_get_tick_interval(const tkui_widget *widget)
{
    return slider_check(widget) == TKUI_OK ? widget->state.slider.tick_interval : 0;
}

/**
 * @brief Reads the requested Slider tick_count property from the general state without allocations.
 * @param widget Borrowed Slider UI thread or NULL for failure.
 * @return Value tick_count; 0 when check failed, the reason is saved in the app.
 */
int tkui_slider_get_tick_count(const tkui_widget *widget)
{
    return slider_check(widget) == TKUI_OK ? widget->state.slider.ticks.count : 0;
}

/**
 * @brief Reads the requested Slider snap_to_ticks property from the general state without allocations.
 * @param widget Borrowed Slider UI thread or NULL for failure.
 * @return The value of snap_to_ticks; 0 when the check fails, the reason is saved in the app.
 */
int tkui_slider_get_snap_to_ticks(const tkui_widget *widget)
{
    return slider_check(widget) == TKUI_OK ? widget->state.slider.snap_to_ticks : 0;
}

/**
 * @brief Silently changes the Slider tracking property with retention of the previous state on failure.
 * @param widget Borrowed live Slider UI thread; not NULL.
 * @param enabled Zero delay the transmission until release, non-zero enable tracking.
 * @return OK or ARGUMENT/THREAD/layout error; CHANGE is not sent.
 */
tkui_status tkui_slider_set_tracking(tkui_widget *widget, int enabled)
{
    tkui_slider_state next;
    tkui_status status = slider_check(widget);
    if (status != TKUI_OK)
    {
        return status;
    }
    if (widget->state.slider.tracking == !!enabled)
    {
        return tkui_sdl_app_remember(widget->state.app, TKUI_OK);
    }
    next = widget->state.slider;
    next.tracking = !!enabled;
    next.position = widget->state.value;
    return slider_change(widget, &next, 0);
}

/**
 * @brief Silently changes the Slider snap_to_ticks property with a retention on failure.
 * @param widget Borrowed live Slider UI thread; not NULL.
 * @param enabled A non-zero value allows user input binding.
 * @return OK or ARGUMENT/THREAD/layout error; CHANGE is not sent.
 */
tkui_status tkui_slider_set_snap_to_ticks(tkui_widget *widget, int enabled)
{
    tkui_slider_state next;
    tkui_status status = slider_check(widget);
    if (status != TKUI_OK)
    {
        return status;
    }
    if (widget->state.slider.snap_to_ticks == !!enabled)
    {
        return tkui_sdl_app_remember(widget->state.app, TKUI_OK);
    }
    next = widget->state.slider;
    next.snap_to_ticks = !!enabled;
    return slider_change(widget, &next, 0);
}

/**
 * @brief Silently changes the Slider reversed property with the previous state retained on failure.
 * @param widget Borrowed live Slider UI thread; not NULL.
 * @param reversed A non-zero value returns the scale and arrow steps/Page.
 * @return OK or ARGUMENT/THREAD/layout error; CHANGE is not sent.
 */
tkui_status tkui_slider_set_reversed(tkui_widget *widget, int reversed)
{
    tkui_slider_state next;
    tkui_status status = slider_check(widget);
    if (status != TKUI_OK)
    {
        return status;
    }
    if (widget->state.slider.reversed == !!reversed)
    {
        return tkui_sdl_app_remember(widget->state.app, TKUI_OK);
    }
    next = widget->state.slider;
    next.reversed = !!reversed;
    return slider_change(widget, &next, 1);
}

/**
 * @brief Silently changes the Slider orientation property with retention of the previous state on failure.
 * @param widget Borrowed live Slider UI thread; not NULL.
 * @param orientation TKUI_HORIZONTAL or TKUI_VERTICAL.
 * @return OK or ARGUMENT/THREAD/layout error; CHANGE is not sent.
 */
tkui_status tkui_slider_set_orientation(tkui_widget *widget, tkui_orientation orientation)
{
    tkui_slider_state next;
    tkui_status status = slider_check(widget);
    if (status != TKUI_OK)
    {
        return status;
    }
    if (orientation != TKUI_HORIZONTAL && orientation != TKUI_VERTICAL)
    {
        return tkui_sdl_app_remember(widget->state.app, TKUI_ERROR_ARGUMENT);
    }
    if (widget->state.slider.orientation == orientation)
    {
        return tkui_sdl_app_remember(widget->state.app, TKUI_OK);
    }
    next = widget->state.slider;
    next.orientation = orientation;
    return slider_change(widget, &next, 1);
}

/**
 * @brief Tacitly changes the Slider tick_placement property with retention of the previous state on failure.
 * @param widget Borrowed live Slider UI thread; not NULL.
 * @param placement Parties from NONE to BOTH inclusive.
 * @return OK or ARGUMENT/THREAD/layout error; CHANGE is not sent.
 */
tkui_status tkui_slider_set_tick_placement(tkui_widget *widget,
                                           tkui_slider_tick_placement placement)
{
    tkui_slider_state next;
    tkui_status status = slider_check(widget);
    if (status != TKUI_OK)
    {
        return status;
    }
    if (placement < TKUI_SLIDER_TICKS_NONE || placement > TKUI_SLIDER_TICKS_BOTH)
    {
        return tkui_sdl_app_remember(widget->state.app, TKUI_ERROR_ARGUMENT);
    }
    if (widget->state.slider.tick_placement == placement)
    {
        return tkui_sdl_app_remember(widget->state.app, TKUI_OK);
    }
    next = widget->state.slider;
    next.tick_placement = placement;
    return slider_change(widget, &next, 1);
}

/**
 * @brief Silently changes the Slider tick_interval property with the previous state retained on failure.
 * @param widget Borrowed live Slider UI thread; not NULL.
 * @param interval Non-negative step in units of value; zero disables regular interpolation.
 * @return OK or ARGUMENT/THREAD/layout error; CHANGE is not sent.
 */
tkui_status tkui_slider_set_tick_interval(tkui_widget *widget, int interval)
{
    tkui_slider_state next;
    tkui_status status = slider_check(widget);
    if (status != TKUI_OK)
    {
        return status;
    }
    if (interval < 0)
    {
        return tkui_sdl_app_remember(widget->state.app, TKUI_ERROR_ARGUMENT);
    }
    if (widget->state.slider.tick_interval == interval)
    {
        return tkui_sdl_app_remember(widget->state.app, TKUI_OK);
    }
    next = widget->state.slider;
    next.tick_interval = interval;
    return slider_change(widget, &next, 1);
}
