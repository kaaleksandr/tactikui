/** @file tkui_sdl_app_number.c @brief Properties and validation of the public SDL NumberBox. */
#include "tkui_sdl_app_number_internal.h"
#include <tactik/core/tkui_number_edit.h>
#include <tactik/core/tkui_number_text.h>
#ifdef TACTIK_SDL_APP_TEXT
#include "tkui_sdl_app_edit_internal.h"
#include <tactik/core/tkui_number_layout.h>
#include <tactik/core/tkui_number_visual.h>
#endif
#include <string.h>
#include <tactik/tkui_utf8.h>

/**
 * @brief Tests the flow, lifetime, and type of the numeric field.
 * @param widget Borrowed handle or NULL.
 * @return OK or ARGUMENT/THREAD/PLATFORM; other types remain unchanged.
 */
static tkui_status number_check(const tkui_widget *widget)
{
    tkui_status status = tkui_sdl_app_widget_check((tkui_widget *)widget);
    if (status != TKUI_OK)
    {
        return status;
    }
    return tkui_sdl_app_remember(
        widget->state.app, widget->state.kind == TKUI_NUMBER_BOX ? TKUI_OK : TKUI_ERROR_ARGUMENT);
}

#ifdef TACTIK_SDL_APP_TEXT
/**
 * @brief Reconcils the successfully saved model with the controller and window layout.
 * @param widget Live NumberBox under SDK guard, not NULL; value already published.
 * @return OK or view/layout error; model remains agreed to number for re-training.
 */
static tkui_status number_refresh(tkui_widget *widget)
{
    tkui_window *window = (tkui_window *)tkui_core_tree_root(&tkui_sdl_app_tree, widget);
    tkui_status status = tkui_sdl_edit_control_refresh(widget->edit->control);
    if (status == TKUI_OK)
    {
        status = tkui_sdl_app_layout_window(window);
    }
    tkui_sdl_canvas_invalidate(window->canvas, NULL);
    return status;
}
#endif

/**
 * @brief Performs a numeric operation under SDK/lifetime guard, then if necessary CHANGE.
 * @param widget Verified live NumberBox UI thread, not NULL.
 * @param operation 0=set, 1=range, 2=validation, 3=commit.
 * @param first A value, minimum, or validation mode; ignored for commit.
 * @param second Maximum for range; otherwise ignored.
 * @param notify A non-zero value allows CHANGE only for commit.
 * @return OK or error; a clean/reentrant commit does not update the controller.
 */
static tkui_status number_apply(
    tkui_widget *widget, int operation, double first, double second, int notify)
{
#ifdef TACTIK_SDL_APP_TEXT
    tkui_app *app = widget->state.app;
    tkui_status status;
    tkui_sdl_app_sdk_guard guard;
    int changed = 0;
    int writing =
        operation != 3 || (widget->state.number.edit_dirty && !widget->state.number.submitting);
    if (!writing)
    {
        return tkui_sdl_app_remember(app, TKUI_OK);
    }
    tkui_sdl_app_dispatch_begin(app);
    guard = tkui_sdl_app_sdk_enter(app);
    if (operation == 0)
    {
        status = tkui_core_number_edit_set(&widget->state.number, widget->edit->model, first);
    }
    else if (operation == 1)
    {
        status =
            tkui_core_number_edit_range(&widget->state.number, widget->edit->model, first, second);
    }
    else if (operation == 2)
    {
        status = tkui_core_number_edit_validation(
            &widget->state.number, widget->edit->model, (tkui_number_validation_mode)(int)first);
    }
    else
    {
        status = tkui_core_number_edit_commit(&widget->state.number, widget->edit->model, &changed);
    }
    if (status == TKUI_OK &&
        (operation == 0 || operation == 3 ||
         widget->state.number.validation_mode == TKUI_NUMBER_VALIDATION_OVERWRITE))
    {
        status = number_refresh(widget);
    }
    tkui_sdl_app_sdk_leave(app, guard);
    if (notify && changed)
    {
        widget->state.number.submitting = 1;
        tkui_sdl_app_value_event(widget, TKUI_CHANGE, 0);
        widget->state.number.submitting = 0;
    }
    return tkui_sdl_app_dispatch_end(app, status);
#else
    (void)operation;
    (void)first;
    (void)second;
    (void)notify;
    return tkui_sdl_app_remember(widget->state.app, TKUI_ERROR_UNSUPPORTED);
#endif
}

/**
 * @brief Confirms the input from the router without re-checking the public busy.
 * @param widget Verified live NumberBox under external dispatch guard, not NULL.
 * @param notify Allows numeric CHANGE after writing.
 * @return OK or error; does not trigger events for individual text edits.
 */
tkui_status tkui_sdl_app_number_commit(tkui_widget *widget, int notify)
{
    return number_apply(widget, 3, 0, 0, notify);
}

#ifdef TACTIK_SDL_APP_TEXT
/**
 * @brief Confirms the input and applies one step from the keyboard or wheel.
 * @param widget A live NumberBox under an external dispatch guard, not NULL.
 * @param direction 1 increases, -1 decreases.
 * @param large A non-zero value selects a large step.
 * @return OK or write/view error; callbacks can destroy the field or change its policies.
 */
tkui_status tkui_sdl_app_number_step(tkui_widget *widget, int direction, int large)
{
    tkui_status status;
    double previous, value;
    int start, length;
    const char *preedit =
        tkui_sdl_edit_preedit(tkui_sdl_edit_control_editor(widget->edit->control), &start, &length);
    if (*preedit)
    {
        /* Pointer/popup commands, like keys, do not confirm incomplete IME input. */
        return TKUI_OK;
    }
    if (tkui_edit_model_is_read_only(widget->edit->model) ||
        !tkui_core_tree_enabled(&tkui_sdl_app_tree, widget))
    {
        return TKUI_OK;
    }
    status = tkui_sdl_app_number_commit(widget, 1);
    if (status != TKUI_OK || widget->state.dead ||
        tkui_edit_model_is_read_only(widget->edit->model) ||
        !tkui_core_tree_enabled(&tkui_sdl_app_tree, widget))
    {
        return status;
    }
    if (!tkui_core_number_can_step(&widget->state.number, direction))
    {
        return TKUI_OK;
    }
    previous = widget->state.number.value;
    value = tkui_core_number_step_value(&widget->state.number, direction, large);
    status = number_apply(widget, 0, value, 0, 0);
    if (status == TKUI_OK)
    {
        /* After the step, the next text edit replaces the number with an integer. */
        status = tkui_edit_model_select(
            widget->edit->model, 0, strlen(tkui_edit_model_text(widget->edit->model)));
    }
    if (!tkui_core_number_same(previous, widget->state.number.value))
    {
        tkui_sdl_app_value_event(widget, TKUI_CHANGE, 0);
    }
    return status;
}

/**
 * @brief It holds 28 DIP-wide buttons with common native/SDL geometry.
 * @param widget A live NumberBox with placed bounds, not NULL.
 * @param down Required output of decrease, not NULL.
 * @param up Required separate output of increase, not NULL.
 * @return Returns nothing; hidden buttons have empty areas.
 */
void tkui_sdl_app_number_parts(tkui_widget *widget, tkui_core_rect *down, tkui_core_rect *up)
{
    tkui_window *window = (tkui_window *)tkui_core_tree_root(&tkui_sdl_app_tree, widget);
    tkui_core_number_buttons(&widget->state.layout_bounds,
                             widget->state.number.spin_placement,
                             tkui_sdl_app_px(window, 28),
                             0,
                             down,
                             up);
}

/**
 * @brief Splits the text area and spin gesture, leaving the capture to the common router.
 * @param widget A live NumberBox under the dispatch guard, not NULL.
 * @param notice Notification of the common router.
 * @param event Borrowed event with coordinates in SDL units or NULL outside the event.
 * @param consumed Mandatory output of the router absorption flag, not NULL.
 * @return 1 skips the button gesture editor; 0 saves text input/finish.
 */
int tkui_sdl_app_number_pointer(tkui_widget *widget,
                                tkui_sdl_input_notice notice,
                                const tkui_sdl_event *event,
                                int *consumed)
{
    tkui_window *window = (tkui_window *)tkui_core_tree_root(&tkui_sdl_app_tree, widget);
    tkui_number_state *number = &widget->state.number;
    int skip = 0;
    *consumed = 0;
    if (notice == TKUI_SDL_INPUT_ACTIVATE && number->pressed_part >= 0)
    {
        int direction = number->pressed_part ? 1 : -1;
        number->pressed_part = -1;
        window->input_status = number->spin_placement == TKUI_NUMBER_SPIN_COMPACT
                                   ? tkui_sdl_app_number_popup_open(widget)
                                   : tkui_sdl_app_number_step(widget, direction, 0);
        return 1;
    }
    if (notice == TKUI_SDL_INPUT_EVENT && event &&
        (event->type == TKUI_SDL_EVENT_POINTER_MOVE || event->type == TKUI_SDL_EVENT_POINTER_DOWN ||
         event->type == TKUI_SDL_EVENT_POINTER_UP))
    {
        int part = tkui_sdl_app_edit_button_at(widget, window, event->x, event->y);
        number->hover_part = part;
        if (event->type == TKUI_SDL_EVENT_POINTER_DOWN && event->button == TKUI_SDL_BUTTON_LEFT)
        {
            number->pressed_part = part;
        }
        skip = number->pressed_part >= 0 || (part >= 0 && window->input.captured == 0);
        if (number->pressed_part >= 0 && window->input.captured == widget->state.id)
        {
            widget->state.pressed = part == number->pressed_part;
            if (event->type == TKUI_SDL_EVENT_POINTER_UP && part != number->pressed_part)
            {
                *consumed = 1;
            }
        }
    }
    if (notice == TKUI_SDL_INPUT_REDRAW)
    {
        if (!widget->state.hover)
        {
            number->hover_part = -1;
        }
        if (!widget->state.pressed && window->input.captured != widget->state.id &&
            !(event && event->type == TKUI_SDL_EVENT_POINTER_UP &&
              number->hover_part == number->pressed_part))
        {
            number->pressed_part = -1;
        }
    }
    tkui_sdl_app_motion_update(widget, (uint32_t)tkui_sdl_ticks());
    tkui_sdl_canvas_invalidate(window->canvas, &widget->state.layout_bounds);
    return skip;
}

/**
 * @brief Draws each spin button with independent hover/press transitions.
 * @param widget A live NumberBox with editor resources, not NULL.
 * @param surface A borrowed framebuffer from a clip component, not NULL.
 * @param now Monotonic milliseconds modulo 2^32.
 * @return OK or PLATFORM; palette and geometry are the same as the native renderer.
 */
tkui_status tkui_sdl_app_number_draw(tkui_widget *widget,
                                     tkui_raster_surface *surface,
                                     uint32_t now)
{
    tkui_window *window = (tkui_window *)tkui_core_tree_root(&tkui_sdl_app_tree, widget);
    tkui_app *app = widget->state.app;
    const tkui_theme *theme = &app->state.effective_theme;
    tkui_number_appearance appearance = { theme,
                                          &widget->state.style,
                                          tkui_core_tree_enabled(&tkui_sdl_app_tree, widget),
                                          app->state.high_contrast,
                                          widget->state.validation.invalid };
    tkui_number_colors field = tkui_core_number_colors(&appearance);
    tkui_number_button_metrics metrics = { tkui_sdl_app_px(window, 2),
                                           tkui_sdl_app_px(window,
                                                           widget->state.style.override_mask &
                                                                   TKUI_STYLE_RADIUS
                                                               ? widget->state.style.radius
                                                               : theme->radius),
                                           tkui_sdl_app_px(window, 10),
                                           tkui_sdl_app_px(window, 1) };
    tkui_core_rect parts[2];
    int part;
    if (metrics.thickness < 1)
    {
        metrics.thickness = 1;
    }
    tkui_sdl_app_number_parts(widget, &parts[0], &parts[1]);
    for (part = 0; part < 2; ++part)
    {
        int available = !tkui_edit_model_is_read_only(widget->edit->model) &&
                        (widget->state.number.spin_placement == TKUI_NUMBER_SPIN_COMPACT ||
                         tkui_core_number_can_step(&widget->state.number, part ? 1 : -1));
        tkui_number_colors colors = tkui_core_number_button_colors(
            &appearance,
            field.fill,
            available,
            tkui_motion_sample(&widget->state.button_hover_motion[part], now),
            tkui_motion_sample(&widget->state.button_press_motion[part], now));
        if (!tkui_core_number_draw_button(surface,
                                          &parts[part],
                                          &colors,
                                          &metrics,
                                          part ? 1 : -1,
                                          widget->state.number.spin_placement ==
                                              TKUI_NUMBER_SPIN_COMPACT))
        {
            return TKUI_ERROR_PLATFORM;
        }
    }
    return TKUI_OK;
}
#endif

/**
 * @brief Confirms dirty input and applies a numeric keypad or wheel command.
 * @param widget A live NumberBox under an external dispatch guard, not NULL.
 * @param event Borrowing event; KEY_DOWN and WHEEL can be absorbed.
 * @param handled Required output of the absorption flag, not NULL.
 * @return OK or write error; after callback rechecks availability and lifetime.
 */
tkui_status tkui_sdl_app_number_input(tkui_widget *widget,
                                      const tkui_sdl_event *event,
                                      int *handled)
{
    *handled = 0;
#ifdef TACTIK_SDL_APP_TEXT
    {
        tkui_status status;
        int start, length, direction, large;
        const char *preedit;
        if (event->type != TKUI_SDL_EVENT_KEY_DOWN && event->type != TKUI_SDL_EVENT_WHEEL)
        {
            return TKUI_OK;
        }
        preedit = tkui_sdl_edit_preedit(
            tkui_sdl_edit_control_editor(widget->edit->control), &start, &length);
        if (*preedit)
        {
            /* The candidate selection and canceling keys remain in the IME. */
            return TKUI_OK;
        }
        if (event->type == TKUI_SDL_EVENT_WHEEL)
        {
            tkui_window *window = (tkui_window *)tkui_core_tree_root(&tkui_sdl_app_tree, widget);
            int steps;
            if (window->input.focused != widget->state.id ||
                tkui_edit_model_is_read_only(widget->edit->model) ||
                !tkui_core_tree_enabled(&tkui_sdl_app_tree, widget))
            {
                return TKUI_OK;
            }
            *handled = 1;
            steps = tkui_core_number_wheel(&widget->state.number, (double)event->delta_y * 120.0);
            while (steps)
            {
                direction = steps > 0 ? 1 : -1;
                steps -= direction;
                status = tkui_sdl_app_number_step(widget, direction, 0);
                if (status != TKUI_OK || widget->state.dead)
                {
                    return status;
                }
                if (window->input.focused != widget->state.id)
                {
                    /* CHANGE could pass the focus: the remaining steps no longer belong to the field. */
                    break;
                }
            }
            return TKUI_OK;
        }
        if (event->key == TKUI_SDL_KEY_ESCAPE && widget->state.number.edit_dirty)
        {
            *handled = 1;
            status = number_apply(widget, 0, widget->state.number.value, 0, 0);
            if (status == TKUI_OK)
            {
                widget->state.edit.pending = 0;
            }
            return status;
        }
        if (event->key != TKUI_SDL_KEY_UP && event->key != TKUI_SDL_KEY_DOWN &&
            event->key != TKUI_SDL_KEY_PAGE_UP && event->key != TKUI_SDL_KEY_PAGE_DOWN)
        {
            return TKUI_OK;
        }
        *handled = 1;
        direction = event->key == TKUI_SDL_KEY_UP || event->key == TKUI_SDL_KEY_PAGE_UP ? 1 : -1;
        large = event->key == TKUI_SDL_KEY_PAGE_UP || event->key == TKUI_SDL_KEY_PAGE_DOWN;
        return tkui_sdl_app_number_step(widget, direction, large);
    }
#else
    (void)widget;
    (void)event;
    return TKUI_OK;
#endif
}

/**
 * @brief Assigns UTF-8 input and tacitly confirms it according to the NumberBox policy.
 * @param widget Verified live NumberBox, not NULL.
 * @param text Copyable UTF-8 with zero up to 4096 bytes, not NULL.
 * @return OK or error; the numeric state changes only after successful normalization.
 */
tkui_status tkui_sdl_app_number_text(tkui_widget *widget, const char *text)
{
#ifdef TACTIK_SDL_APP_TEXT
    tkui_status status;
    if (strlen(text) > TKUI_NUMBER_TEXT_LIMIT)
    {
        return tkui_sdl_app_remember(widget->state.app, TKUI_ERROR_ARGUMENT);
    }
    status = tkui_edit_model_set(widget->edit->model, text);
    if (status != TKUI_OK)
    {
        return tkui_sdl_app_remember(widget->state.app, status);
    }
    widget->state.number.edit_dirty = 1;
    return tkui_sdl_app_number_commit(widget, 0);
#else
    (void)text;
    return tkui_sdl_app_remember(widget->state.app, TKUI_ERROR_UNSUPPORTED);
#endif
}

/**
 * @brief Assigns a confirmed number without a CHANGE event.
 * @param widget Live NumberBox UI thread, not NULL.
 * @param value A finite number or NaN; OVERWRITE limits the range.
 * @return OK or check/model/view/layout error.
 */
tkui_status tkui_number_box_set_value(tkui_widget *widget, double value)
{
    tkui_status status = number_check(widget);
    return status == TKUI_OK ? number_apply(widget, 0, value, 0, 0) : status;
}

/**
 * @brief Clears the number and editor without CHANGE.
 * @param widget Live NumberBox UI thread, not NULL.
 * @return OK or check/write error.
 */
tkui_status tkui_number_box_clear(tkui_widget *widget)
{
    return tkui_number_box_set_value(widget, tkui_core_number_empty());
}

/**
 * @brief Confirms the current text and notifies of the number change.
 * @param widget Live NumberBox UI thread, not NULL.
 * @return OK or error; incorrect input is handled by the OVERWRITE/DISABLED policy.
 */
tkui_status tkui_number_box_commit(tkui_widget *widget)
{
    tkui_status status = number_check(widget);
    return status == TKUI_OK ? tkui_sdl_app_number_commit(widget, 1) : status;
}

/**
 * @brief Specifies a range and if OVERWRITE is used, it will silently limit the value.
 * @param widget Live NumberBox UI thread, not NULL.
 * @param minimum Final lower inclusion limit.
 * @param maximum Final upper inclusive limit, not less than minimum.
 * @return OK or error; failure to write model saves range and number.
 */
tkui_status tkui_number_box_set_range(tkui_widget *widget, double minimum, double maximum)
{
    tkui_status status = number_check(widget);
    return status == TKUI_OK ? number_apply(widget, 1, minimum, maximum, 0) : status;
}

/**
 * @brief Changes the verification mode; OVERWRITE silently normalizes the number.
 * @param widget Live NumberBox UI thread, not NULL.
 * @param mode OVERWRITE or DISABLED.
 * @return OK or check/write error.
 */
tkui_status tkui_number_box_set_validation_mode(tkui_widget *widget,
                                                tkui_number_validation_mode mode)
{
    tkui_status status = number_check(widget);
    return status == TKUI_OK ? number_apply(widget, 2, (double)mode, 0, 0) : status;
}

/**
 * @brief Reads the value property of the SDL NumberBox single number model.
 * @param widget Borrowed live NumberBox UI thread, not NULL.
 * @return Current property; tkui_core_number_empty() on check failure.
 */
double tkui_number_box_get_value(const tkui_widget *widget)
{
    return number_check(widget) == TKUI_OK ? widget->state.number.value : tkui_core_number_empty();
}

/**
 * @brief Reads the minimum property of the SDL NumberBox single number model.
 * @param widget Borrowed live NumberBox UI thread, not NULL.
 * @return Current property; 0 if validation fails.
 */
double tkui_number_box_get_minimum(const tkui_widget *widget)
{
    return number_check(widget) == TKUI_OK ? widget->state.number.minimum : 0;
}

/**
 * @brief Reads the maximum property of the SDL NumberBox single number model.
 * @param widget Borrowed live NumberBox UI thread, not NULL.
 * @return Current property; 0 if validation fails.
 */
double tkui_number_box_get_maximum(const tkui_widget *widget)
{
    return number_check(widget) == TKUI_OK ? widget->state.number.maximum : 0;
}

/**
 * @brief Reads the small_change property of the SDL NumberBox single-number model.
 * @param widget Borrowed live NumberBox UI thread, not NULL.
 * @return Current property; 0 if validation fails.
 */
double tkui_number_box_get_small_change(const tkui_widget *widget)
{
    return number_check(widget) == TKUI_OK ? widget->state.number.small_change : 0;
}

/**
 * @brief Reads the large_change property of the SDL NumberBox single-number model.
 * @param widget Borrowed live NumberBox UI thread, not NULL.
 * @return Current property; 0 if validation fails.
 */
double tkui_number_box_get_large_change(const tkui_widget *widget)
{
    return number_check(widget) == TKUI_OK ? widget->state.number.large_change : 0;
}

/**
 * @brief Reads the accepts_expression property of the SDL NumberBox single number model.
 * @param widget Borrowed live NumberBox UI thread, not NULL.
 * @return Current property; 0 if validation fails.
 */
int tkui_number_box_get_accepts_expression(const tkui_widget *widget)
{
    return number_check(widget) == TKUI_OK ? widget->state.number.accepts_expression : 0;
}

/**
 * @brief Reads the validation_mode property of the SDL NumberBox single number model.
 * @param widget Borrowed live NumberBox UI thread, not NULL.
 * @return Current property; TKUI_NUMBER_VALIDATION_OVERWRITE when validation fails.
 */
tkui_number_validation_mode tkui_number_box_get_validation_mode(const tkui_widget *widget)
{
    return number_check(widget) == TKUI_OK ? widget->state.number.validation_mode
                                           : TKUI_NUMBER_VALIDATION_OVERWRITE;
}

/**
 * @brief Reads the spin_button_placement property of the SDL NumberBox single-number model.
 * @param widget Borrowed live NumberBox UI thread, not NULL.
 * @return Current property; TKUI_NUMBER_SPIN_HIDDEN when verification fails.
 */
tkui_number_spin_button_placement tkui_number_box_get_spin_button_placement(
    const tkui_widget *widget)
{
    return number_check(widget) == TKUI_OK ? widget->state.number.spin_placement
                                           : TKUI_NUMBER_SPIN_HIDDEN;
}

/**
 * @brief Assigns a positive finite small_change without changing the number and events.
 * @param widget Live NumberBox UI thread, not NULL.
 * @param change Positive end value of step.
 * @return OK or check/ARGUMENT error; error saves step.
 */
tkui_status tkui_number_box_set_small_change(tkui_widget *widget, double change)
{
    tkui_status status = number_check(widget);
    if (status != TKUI_OK)
    {
        return status;
    }
    if (!tkui_core_number_finite(change) || change <= 0)
    {
        return tkui_sdl_app_remember(widget->state.app, TKUI_ERROR_ARGUMENT);
    }
    widget->state.number.small_change = change;
    return tkui_sdl_app_remember(widget->state.app, TKUI_OK);
}

/**
 * @brief Assigns a positive finite large_change without changing the number and events.
 * @param widget Live NumberBox UI thread, not NULL.
 * @param change Positive end value of step.
 * @return OK or check/ARGUMENT error; error saves step.
 */
tkui_status tkui_number_box_set_large_change(tkui_widget *widget, double change)
{
    tkui_status status = number_check(widget);
    if (status != TKUI_OK)
    {
        return status;
    }
    if (!tkui_core_number_finite(change) || change <= 0)
    {
        return tkui_sdl_app_remember(widget->state.app, TKUI_ERROR_ARGUMENT);
    }
    widget->state.number.large_change = change;
    return tkui_sdl_app_remember(widget->state.app, TKUI_OK);
}

/**
 * @brief Solves arithmetic expressions without immediate confirmation of dirty input.
 * @param widget Live NumberBox UI thread, not NULL.
 * @param accepts A non-zero value allows expressions.
 * @return OK or check error.
 */
tkui_status tkui_number_box_set_accepts_expression(tkui_widget *widget, int accepts)
{
    tkui_status status = number_check(widget);
    if (status == TKUI_OK)
    {
        widget->state.number.accepts_expression = accepts != 0;
    }
    return status;
}

/**
 * @brief Sets the supported positioning of the number field buttons.
 * @param widget Live NumberBox UI thread, not NULL.
 * @param placement HIDDEN, INLINE or COMPACT.
 * @return OK or transaction fails; rejects retains the previous placement.
 */
tkui_status tkui_number_box_set_spin_button_placement(tkui_widget *widget,
                                                      tkui_number_spin_button_placement placement)
{
    tkui_status status = number_check(widget);
    if (status != TKUI_OK)
    {
        return status;
    }
    if (placement != TKUI_NUMBER_SPIN_HIDDEN && placement != TKUI_NUMBER_SPIN_INLINE &&
        placement != TKUI_NUMBER_SPIN_COMPACT)
    {
        return tkui_sdl_app_remember(widget->state.app, TKUI_ERROR_ARGUMENT);
    }
#ifdef TACTIK_SDL_APP_TEXT
    {
        tkui_app *app = widget->state.app;
        tkui_window *window = (tkui_window *)tkui_core_tree_root(&tkui_sdl_app_tree, widget);
        tkui_number_spin_button_placement previous = widget->state.number.spin_placement;
        tkui_sdl_app_sdk_guard guard;
        if (previous == placement)
        {
            return TKUI_OK;
        }
        tkui_sdl_app_dispatch_begin(app);
        guard = tkui_sdl_app_sdk_enter(app);
        widget->state.number.spin_placement = placement;
        if (window->state.update_depth)
        {
            window->state.layout_pending = 1;
            status = TKUI_OK;
        }
        else
        {
            status = tkui_sdl_app_text_relayout_atomic(window);
        }
        if (status != TKUI_OK)
        {
            widget->state.number.spin_placement = previous;
        }
        else
        {
            status = tkui_sdl_app_number_popup_cancel_branch(widget);
            widget->state.number.hover_part = widget->state.number.pressed_part = -1;
            tkui_sdl_app_motion_reset(widget);
            tkui_sdl_canvas_invalidate(window->canvas, NULL);
        }
        tkui_sdl_app_sdk_leave(app, guard);
        return tkui_sdl_app_dispatch_end(app, status);
    }
#else
    return tkui_sdl_app_remember(widget->state.app, TKUI_ERROR_UNSUPPORTED);
#endif
}

/**
 * @brief Changes the user editing prohibition without changing the number.
 * @param widget Live NumberBox UI thread, not NULL.
 * @param read_only A non-zero value disables user edits.
 * @return OK or error check/SDK; software setters remain available.
 */
tkui_status tkui_number_box_set_read_only(tkui_widget *widget, int read_only)
{
    tkui_status status = number_check(widget);
    if (status != TKUI_OK)
    {
        return status;
    }
#ifdef TACTIK_SDL_APP_TEXT
    {
        tkui_sdl_app_sdk_guard guard = tkui_sdl_app_sdk_enter(widget->state.app);
        if (read_only)
        {
            status = tkui_sdl_app_number_popup_cancel_branch(widget);
        }
        if (status != TKUI_OK)
        {
            tkui_sdl_app_sdk_leave(widget->state.app, guard);
            return tkui_sdl_app_complete(widget->state.app, status);
        }
        tkui_edit_model_read_only(widget->edit->model, read_only);
        status = number_refresh(widget);
        tkui_sdl_app_sdk_leave(widget->state.app, guard);
    }
    return tkui_sdl_app_complete(widget->state.app, status);
#else
    (void)read_only;
    return tkui_sdl_app_remember(widget->state.app, TKUI_ERROR_UNSUPPORTED);
#endif
}

/**
 * @brief Reads the NumberBox model editing ban.
 * @param widget Live NumberBox UI thread, not NULL.
 * @return 0/1 for current policy; 0 for error.
 */
int tkui_number_box_get_read_only(const tkui_widget *widget)
{
    if (number_check(widget) != TKUI_OK)
    {
        return 0;
    }
#ifdef TACTIK_SDL_APP_TEXT
    return tkui_edit_model_is_read_only(widget->edit->model);
#else
    return 0;
#endif
}

/**
 * @brief Copy the UTF-8 hint regardless of the committed value.
 * @param widget Live NumberBox UI thread, not NULL.
 * @param text The copyable single-line UTF-8 string with zero, not NULL; empty removes the hint.
 * @return OK or error; reject retains the previous hint.
 */
tkui_status tkui_number_box_set_placeholder_utf8(tkui_widget *widget, const char *text)
{
    tkui_status status = number_check(widget);
    if (status != TKUI_OK)
    {
        return status;
    }
#ifdef TACTIK_SDL_APP_TEXT
    {
        tkui_window *window = (tkui_window *)tkui_core_tree_root(&tkui_sdl_app_tree, widget);
        tkui_sdl_app_sdk_guard guard = tkui_sdl_app_sdk_enter(widget->state.app);
        status = tkui_sdl_edit_control_set_placeholder(widget->edit->control, text);
        if (status == TKUI_OK)
        {
            tkui_sdl_canvas_invalidate(window->canvas, NULL);
        }
        tkui_sdl_app_sdk_leave(widget->state.app, guard);
    }
    return tkui_sdl_app_complete(widget->state.app, status);
#else
    (void)text;
    return tkui_sdl_app_remember(widget->state.app, TKUI_ERROR_UNSUPPORTED);
#endif
}

/**
 * @brief Copy UTF-8 tooltip without reading values and without allocations.
 * @param widget Live NumberBox UI thread, not NULL.
 * @param buffer Output of sufficient capacity or NULL for size request.
 * @param capacity Capacity in bytes with zero; small buffer is retained.
 * @return Required bytes with zero, or 0 if error.
 */
size_t tkui_number_box_get_placeholder_utf8(const tkui_widget *widget,
                                            char *buffer,
                                            size_t capacity)
{
    if (number_check(widget) != TKUI_OK)
    {
        return 0;
    }
#ifdef TACTIK_SDL_APP_TEXT
    {
        const char *text = tkui_sdl_edit_control_placeholder(widget->edit->control);
        size_t required = strlen(text) + 1;
        if (buffer && capacity >= required)
        {
            memcpy(buffer, text, required);
        }
        return required;
    }
#else
    (void)buffer;
    (void)capacity;
    return 0;
#endif
}
