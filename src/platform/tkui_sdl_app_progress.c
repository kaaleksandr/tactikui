/** @file tkui_sdl_app_progress.c @brief Public numeric properties of SDL ProgressBar/Spinner/Slider. */
#include "tkui_sdl_app_internal.h"
#ifdef TACTIK_SDL_APP_TEXT
#include "tkui_sdl_app_progress_internal.h"
#include "tkui_sdl_app_slider_internal.h"
#endif

/**
 * @brief Checks the flow, lifetime and type of ProgressBar/Spinner/Slider before reading the common numeric properties.
 * @param widget Borrowed UI thread handle or NULL for failure check.
 * @return OK or ARGUMENT/THREAD; error is saved in the available app.
 */
static tkui_status progress_check(const tkui_widget *widget)
{
    tkui_status status = tkui_sdl_app_widget_check((tkui_widget *)widget);
    if (status == TKUI_OK && widget->state.kind != TKUI_PROGRESS_BAR &&
        widget->state.kind != TKUI_PROGRESS_SPINNER && widget->state.kind != TKUI_SLIDER)
    {
        status = tkui_sdl_app_remember(widget->state.app, TKUI_ERROR_ARGUMENT);
    }
    return status;
}

/**
 * @brief Limits mode/caption properties to the desired type of indicator after general verification.
 * @param widget Borrowed UI thread handle or NULL for failure check.
 * @param kind Expected TKUI_PROGRESS_BAR or TKUI_PROGRESS_SPINNER.
 * @return OK or ARGUMENT/THREAD; error is saved in the app when it is available.
 */
static tkui_status progress_kind(const tkui_widget *widget, tkui_widget_kind kind)
{
    tkui_status status = progress_check(widget);
    if (status == TKUI_OK && widget->state.kind != kind)
    {
        status = tkui_sdl_app_remember(widget->state.app, TKUI_ERROR_ARGUMENT);
    }
    return status;
}

/**
 * @brief Silently changes properties after setting the caption/layout or rolls them back on failure.
 * @param widget Verified live ProgressBar/ProgressSpinner UI thread; not NULL.
 * @param minimum The lower inclusive limit of an arbitrary int range.
 * @param maximum Upper inclusive limit; not less than minimum.
 * @param value A value that is limited by the nearest inclusive boundary.
 * @param mode Tested determinate/indeterminate mode.
 * @param show_text For a strip, zero hides the caption, non-zero shows it; for a ring, 0.
 * @return OK or error with previous properties/finished drawing on failure; CHANGE is missing.
 */
static tkui_status progress_set(tkui_widget *widget,
                                int minimum,
                                int maximum,
                                int value,
                                tkui_progress_mode mode,
                                int show_text)
{
#ifdef TACTIK_SDL_APP_TEXT
    tkui_app *app = widget->state.app;
    tkui_progress_state previous = widget->state.progress;
    int previous_minimum = widget->state.minimum;
    int previous_maximum = widget->state.maximum;
    int previous_value = widget->state.value;
    tkui_sdl_app_sdk_guard guard;
    tkui_status status;
    if (value < minimum)
    {
        value = minimum;
    }
    if (value > maximum)
    {
        value = maximum;
    }
    show_text = show_text != 0;
    if (previous_minimum == minimum && previous_maximum == maximum && previous_value == value &&
        previous.mode == mode && previous.show_text == show_text)
    {
        return tkui_sdl_app_remember(app, TKUI_OK);
    }
    tkui_sdl_app_dispatch_begin(app);
    guard = tkui_sdl_app_sdk_enter(app);
    widget->state.minimum = minimum;
    widget->state.maximum = maximum;
    widget->state.value = value;
    widget->state.progress.mode = mode;
    widget->state.progress.show_text = show_text;
    if (widget->state.kind == TKUI_PROGRESS_SPINNER)
    {
        /* The ring does not contain a caption and changes geometry directly at the next draw without allocations. */
        tkui_window *window = (tkui_window *)tkui_core_tree_root(&tkui_sdl_app_tree, widget);
        tkui_sdl_app_progress_frame(widget, tkui_sdl_ticks(), NULL, 0);
        tkui_sdl_canvas_invalidate(window->canvas, &widget->state.layout_bounds);
        status = TKUI_OK;
    }
    else
    {
        status = tkui_sdl_app_progress_publish(widget, previous.show_text != show_text);
    }
    if (status != TKUI_OK)
    {
        widget->state.minimum = previous_minimum;
        widget->state.maximum = previous_maximum;
        widget->state.value = previous_value;
        widget->state.progress = previous;
    }
    tkui_sdl_app_sdk_leave(app, guard);
    return tkui_sdl_app_dispatch_end(app, status);
#else
    (void)minimum;
    (void)maximum;
    (void)value;
    (void)mode;
    (void)show_text;
    return tkui_sdl_app_remember(widget->state.app, TKUI_ERROR_UNSUPPORTED);
#endif
}

/**
 * @brief Sets the indicator's inclusion limits and silently limits the current value.
 * @param widget Live ProgressBar/ProgressSpinner/Slider UI thread; not NULL.
 * @param minimum The lower inclusion limit, including INT_MIN.
 * @param maximum Upper inclusion limit, including INT_MAX; not less than minimum.
 * @return OK or ARGUMENT/THREAD/resource error; failure saves range/value/picture.
 */
tkui_status tkui_set_range(tkui_widget *widget, int minimum, int maximum)
{
    tkui_status status = progress_check(widget);
    if (status != TKUI_OK)
    {
        return status;
    }
    if (minimum > maximum)
    {
        return tkui_sdl_app_remember(widget->state.app, TKUI_ERROR_ARGUMENT);
    }
#ifdef TACTIK_SDL_APP_TEXT
    if (widget->state.kind == TKUI_SLIDER)
    {
        return tkui_sdl_app_slider_set_numeric(widget, minimum, maximum, widget->state.value, 1);
    }
#endif
    return progress_set(widget,
                        minimum,
                        maximum,
                        widget->state.value,
                        widget->state.progress.mode,
                        widget->state.progress.show_text);
}

/**
 * @brief Reads the lower limit from the single general state of the indicator.
 * @param widget Live ProgressBar/ProgressSpinner/Slider UI thread or NULL.
 * @return Lower limit of inclusion or 0 in case of error; the cause is stored in the app.
 */
int tkui_get_minimum(const tkui_widget *widget)
{
    if (progress_check(widget) != TKUI_OK)
    {
        return 0;
    }
    tkui_sdl_app_remember(widget->state.app, TKUI_OK);
    return widget->state.minimum;
}

/**
 * @brief Reads the upper limit from the single general state of the indicator.
 * @param widget Live ProgressBar/ProgressSpinner/Slider UI thread or NULL.
 * @return Upper limit of inclusion or 0 in case of error; the cause is saved in the app.
 */
int tkui_get_maximum(const tkui_widget *widget)
{
    if (progress_check(widget) != TKUI_OK)
    {
        return 0;
    }
    tkui_sdl_app_remember(widget->state.app, TKUI_OK);
    return widget->state.maximum;
}

/**
 * @brief Sets a range-limited numeric value for the indicator.
 * @param widget Live ProgressBar/ProgressSpinner/Slider UI thread; not NULL.
 * @param value An arbitrary int value, limited by the current inclusion boundaries.
 * @return Returns nothing; the error is saved in the app, the old value/picture remains in OOM.
 */
void tkui_set_value(tkui_widget *widget, int value)
{
    if (progress_check(widget) != TKUI_OK)
    {
        return;
    }
#ifdef TACTIK_SDL_APP_TEXT
    if (widget->state.kind == TKUI_SLIDER)
    {
        tkui_sdl_app_slider_set_numeric(
            widget, widget->state.minimum, widget->state.maximum, value, 0);
        return;
    }
#endif
    progress_set(widget,
                 widget->state.minimum,
                 widget->state.maximum,
                 value,
                 widget->state.progress.mode,
                 widget->state.progress.show_text);
}

/**
 * @brief Reads the accepted numeric value regardless of the standby mode.
 * @param widget Live ProgressBar/ProgressSpinner/Slider UI thread or NULL.
 * @return Current value within range or 0 in case of error; the cause is stored in the app.
 */
int tkui_get_value(const tkui_widget *widget)
{
    if (progress_check(widget) != TKUI_OK)
    {
        return 0;
    }
    tkui_sdl_app_remember(widget->state.app, TKUI_OK);
    return widget->state.value;
}

/**
 * @brief Switches numeric progress and waiting without changing the accepted value.
 * @param widget Live ProgressBar UI thread; not NULL.
 * @param mode TKUI_PROGRESS_DETERMINATE or TKUI_PROGRESS_INDETERMINATE.
 * @return OK or ARGUMENT/THREAD/resource error; failure preserves mode, caption and phase.
 */
tkui_status tkui_progress_bar_set_mode(tkui_widget *widget, tkui_progress_mode mode)
{
    tkui_status status = progress_kind(widget, TKUI_PROGRESS_BAR);
    if (status != TKUI_OK)
    {
        return status;
    }
    if (mode != TKUI_PROGRESS_DETERMINATE && mode != TKUI_PROGRESS_INDETERMINATE)
    {
        return tkui_sdl_app_remember(widget->state.app, TKUI_ERROR_ARGUMENT);
    }
    return progress_set(widget,
                        widget->state.minimum,
                        widget->state.maximum,
                        widget->state.value,
                        mode,
                        widget->state.progress.show_text);
}

/**
 * @brief Reads the requested mode regardless of the resolution of the Windows/HC animation.
 * @param widget Live ProgressBar UI thread or NULL.
 * @return Requested mode or DETERMINATE when error; the cause is saved in the app.
 */
tkui_progress_mode tkui_progress_bar_get_mode(const tkui_widget *widget)
{
    if (progress_kind(widget, TKUI_PROGRESS_BAR) != TKUI_OK)
    {
        return TKUI_PROGRESS_DETERMINATE;
    }
    tkui_sdl_app_remember(widget->state.app, TKUI_OK);
    return widget->state.progress.mode;
}

/**
 * @brief Displays the user/auto caption and takes into account the actual font height.
 * @param widget Live ProgressBar UI thread; not NULL.
 * @param show_text Zero hides the caption, any non-zero value shows.
 * @return OK or error; with OOM the previous properties and geometry of the neighbors are retained.
 */
tkui_status tkui_progress_bar_set_show_text(tkui_widget *widget, int show_text)
{
    tkui_status status = progress_kind(widget, TKUI_PROGRESS_BAR);
    if (status != TKUI_OK)
    {
        return status;
    }
    return progress_set(widget,
                        widget->state.minimum,
                        widget->state.maximum,
                        widget->state.value,
                        widget->state.progress.mode,
                        show_text);
}

/**
 * @brief Reads the visibility of the caption without preparing text and allocations.
 * @param widget Live ProgressBar UI thread or NULL.
 * @return 1 for visible caption, otherwise 0 including error; the reason is saved in the app.
 */
int tkui_progress_bar_get_show_text(const tkui_widget *widget)
{
    if (progress_kind(widget, TKUI_PROGRESS_BAR) != TKUI_OK)
    {
        return 0;
    }
    tkui_sdl_app_remember(widget->state.app, TKUI_OK);
    return widget->state.progress.show_text;
}

/**
 * @brief Switches the circular scale between numerical progress and expectation without CHANGE.
 * @param widget Live ProgressSpinner UI thread; not NULL.
 * @param mode DETERMINATE or INDETERMINATE; other values are ignored.
 * @return OK or ARGUMENT/THREAD; numerical progress is preserved, SDK timers are not created.
 */
tkui_status tkui_progress_spinner_set_mode(tkui_widget *widget, tkui_progress_mode mode)
{
    tkui_status status = progress_kind(widget, TKUI_PROGRESS_SPINNER);
    if (status != TKUI_OK)
    {
        return status;
    }
    if (mode != TKUI_PROGRESS_DETERMINATE && mode != TKUI_PROGRESS_INDETERMINATE)
    {
        return tkui_sdl_app_remember(widget->state.app, TKUI_ERROR_ARGUMENT);
    }
    return progress_set(
        widget, widget->state.minimum, widget->state.maximum, widget->state.value, mode, 0);
}

/**
 * @brief Reads the round scale mode regardless of the temporary stop of the movement.
 * @param widget Live ProgressSpinner UI thread or NULL for failure testing.
 * @return Requested mode; DETERMINATE when error, the cause is saved in the app.
 */
tkui_progress_mode tkui_progress_spinner_get_mode(const tkui_widget *widget)
{
    if (progress_kind(widget, TKUI_PROGRESS_SPINNER) != TKUI_OK)
    {
        return TKUI_PROGRESS_DETERMINATE;
    }
    tkui_sdl_app_remember(widget->state.app, TKUI_OK);
    return widget->state.progress.mode;
}

/**
 * @brief Changes the requested ring thickness without measuring text or allocating memory.
 * @param widget Live ProgressSpinner UI thread; not NULL.
 * @param width Thickness 0..16000 DIP, zero selects automatic thickness by diameter.
 * @return OK or ARGUMENT/THREAD; too thick line is restricted on draw.
 */
tkui_status tkui_progress_spinner_set_stroke_width(tkui_widget *widget, int width)
{
    tkui_status status = progress_kind(widget, TKUI_PROGRESS_SPINNER);
    if (status != TKUI_OK)
    {
        return status;
    }
    if (width < 0 || width > 16000)
    {
        return tkui_sdl_app_remember(widget->state.app, TKUI_ERROR_ARGUMENT);
    }
    widget->state.progress.stroke_width = width;
    {
        tkui_window *window = (tkui_window *)tkui_core_tree_root(&tkui_sdl_app_tree, widget);
        tkui_sdl_canvas_invalidate(window->canvas, &widget->state.layout_bounds);
    }
    return tkui_sdl_app_remember(widget->state.app, TKUI_OK);
}

/**
 * @brief Reads the specified thickness of the circular scale, keeping the value of automatic as zero.
 * @param widget Live ProgressSpinner UI thread or NULL for failure testing.
 * @return Requested thickness in DIP or 0 in case of error; the reason is saved in the app.
 */
int tkui_progress_spinner_get_stroke_width(const tkui_widget *widget)
{
    if (progress_kind(widget, TKUI_PROGRESS_SPINNER) != TKUI_OK)
    {
        return 0;
    }
    tkui_sdl_app_remember(widget->state.app, TKUI_OK);
    return widget->state.progress.stroke_width;
}
