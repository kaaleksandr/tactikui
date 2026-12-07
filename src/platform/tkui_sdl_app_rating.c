/** @file tkui_sdl_app_rating.c @brief Properties, caption, rendering and input of SDL RatingControl. */
#include "tkui_sdl_app_rating_internal.h"
#ifdef TACTIK_SDL_APP_TEXT
#include "tkui_sdl_app_button_internal.h"
#include "tkui_sdl_app_text_internal.h"
#include <tactik/core/tkui_hit.h>
#include <tactik/core/tkui_layout.h>
#include <tactik/core/tkui_raster_star.h>
#include <tactik/core/tkui_theme.h>
#endif

/**
 * @brief Checks the flow, lifetime and view before reading the evaluation.
 * @param node Borrowed handle of UI thread or NULL.
 * @return OK or error; base SDL without text returns UNSUPPORTED.
 */
static tkui_status rating_check(const tkui_widget *node)
{
    tkui_status status = tkui_sdl_app_widget_check((tkui_widget *)node);
    if (status != TKUI_OK)
    {
        return status;
    }
    if (node->state.kind != TKUI_RATING_CONTROL)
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
 * @brief Changes one group of settings without CHANGE and rolls back the state when layout fails.
 * @param node Borrowed RatingControl or NULL.
 * @param property 0 — value, 1 — placeholder, 2 — maximum, 3 — spacing, 4 — read_only, 5 — clear.
 * @param value The number to be checked; integer properties are checked before being converted to int.
 * @return OK or error; failure saves the drawing and the current capture.
 */
static tkui_status rating_set(tkui_widget *node, int property, double value)
{
    tkui_status status = rating_check(node);
    if (status != TKUI_OK)
    {
        return status;
    }
    if ((property < 2 && !tkui_core_rating_value_valid(value, node->rating.maximum)) ||
        (property == 2 && !(value >= 1 && value <= 100)) ||
        (property == 3 && !(value >= 0 && value <= 100)))
    {
        return tkui_sdl_app_remember(node->state.app, TKUI_ERROR_ARGUMENT);
    }
#ifdef TACTIK_SDL_APP_TEXT
    {
        tkui_app *app = node->state.app;
        tkui_window *window = (tkui_window *)tkui_core_tree_root(&tkui_sdl_app_tree, node);
        tkui_rating_state previous = node->rating;
        tkui_sdl_app_sdk_guard guard;
        tkui_sdl_app_dispatch_begin(app);
        guard = tkui_sdl_app_sdk_enter(app);
        switch (property)
        {
            case 0:
                node->rating.value = value;
                break;
            case 1:
                node->rating.placeholder = value;
                break;
            case 2:
                node->rating.maximum = (int)value;
                if (node->rating.value > value)
                {
                    node->rating.value = value;
                }
                if (node->rating.placeholder > value)
                {
                    node->rating.placeholder = value;
                }
                break;
            case 3:
                node->rating.spacing = (int)value;
                break;
            case 4:
                node->rating.read_only = value != 0;
                break;
            default:
                node->rating.clear_enabled = value != 0;
                break;
        }
        if (property == 2 || property == 3)
        {
            if (window->state.update_depth)
            {
                window->state.layout_pending = 1;
            }
            else
            {
                status = tkui_sdl_app_text_relayout_atomic(window);
            }
        }
        if (status != TKUI_OK)
        {
            node->rating = previous;
        }
        else
        {
            if (property >= 2 && property <= 4)
            {
                node->rating.preview = -1;
                node->state.hover = node->state.pressed = 0;
                tkui_sdl_input_cancel_press(&window->input, node->state.id);
                tkui_sdl_app_motion_update(node, (uint32_t)tkui_sdl_ticks());
            }
            tkui_sdl_canvas_invalidate(window->canvas, NULL);
        }
        tkui_sdl_app_sdk_leave(app, guard);
        return tkui_sdl_app_dispatch_end(app, status);
    }
#else
    return status;
#endif
}

/**
 * @brief Silently sets the exact estimate with fractional fill.
 * @param node Live RatingControl UI thread or NULL.
 * @param value -1 or final score in (0, maximum].
 * @return OK or argument/stream error; the previous value is retained on failure.
 */
tkui_status tkui_rating_control_set_value(tkui_widget *node, double value)
{
    return rating_set(node, 0, value);
}

/**
 * @brief Reads the exact estimate without rounding.
 * @param node Live RatingControl UI thread or NULL.
 * @return Evaluation either -1 if no value/error.
 */
double tkui_rating_control_get_value(const tkui_widget *node)
{
    return rating_check(node) == TKUI_OK ? node->rating.value : -1;
}

/**
 * @brief Silently sets an average rating, visible only in the absence of your own.
 * @param node Live RatingControl UI thread or NULL.
 * @param value -1 hides the fill, otherwise the final score is (0, maximum].
 * @return OK or error; the filler does not affect the user value.
 */
tkui_status tkui_rating_control_set_placeholder_value(tkui_widget *node, double value)
{
    return rating_set(node, 1, value);
}

/**
 * @brief Returns the average score of the filler.
 * @param node Live RatingControl UI thread or NULL.
 * @return Rating either -1 if absent/error.
 */
double tkui_rating_control_get_placeholder_value(const tkui_widget *node)
{
    return rating_check(node) == TKUI_OK ? node->rating.placeholder : -1;
}

/**
 * @brief Silently changes the number of stars with rating and fill limit.
 * @param node Live RatingControl UI thread or NULL.
 * @param maximum Number of stars 1..100.
 * @return OK or error with previous state and drawing.
 */
tkui_status tkui_rating_control_set_max_rating(tkui_widget *node, int maximum)
{
    return rating_set(node, 2, maximum);
}

/**
 * @brief Returns the number of stars.
 * @param node Live RatingControl UI thread or NULL.
 * @return Number 1..100 or zero in case of error.
 */
int tkui_rating_control_get_max_rating(const tkui_widget *node)
{
    return rating_check(node) == TKUI_OK ? node->rating.maximum : 0;
}

/**
 * @brief Changes the distance between stars, atomically preparing the caption and layout.
 * @param node Live RatingControl UI thread or NULL.
 * @param spacing Distance 0..100 DIP.
 * @return OK or error with previous properties and geometry.
 */
tkui_status tkui_rating_control_set_spacing(tkui_widget *node, int spacing)
{
    return rating_set(node, 3, spacing);
}

/**
 * @brief Returns the distance between stars.
 * @param node Live RatingControl UI thread or NULL.
 * @return Distance 0..100 DIP or zero in case of error.
 */
int tkui_rating_control_get_spacing(const tkui_widget *node)
{
    return rating_check(node) == TKUI_OK ? node->rating.spacing : 0;
}

/**
 * @brief Prevents user changes while preserving software settings.
 * @param node Live RatingControl UI thread or NULL.
 * @param read_only A non-zero value enables read mode.
 * @return OK or error; successful change cancels pointer/key gesture.
 */
tkui_status tkui_rating_control_set_read_only(tkui_widget *node, int read_only)
{
    return rating_set(node, 4, !!read_only);
}

/**
 * @brief Reads read-only mode.
 * @param node Live RatingControl UI thread or NULL.
 * @return 1 in read mode, otherwise 0 including error.
 */
int tkui_rating_control_get_read_only(const tkui_widget *node)
{
    return rating_check(node) == TKUI_OK ? node->rating.read_only : 0;
}

/**
 * @brief Allows user reset of the evaluation without restricting software -1.
 * @param node Live RatingControl UI thread or NULL.
 * @param enabled A non-zero value includes a reset.
 * @return OK or error; no user events are sent.
 */
tkui_status tkui_rating_control_set_clear_enabled(tkui_widget *node, int enabled)
{
    return rating_set(node, 5, !!enabled);
}

/**
 * @brief Reads the user reset permission.
 * @param node Live RatingControl UI thread or NULL.
 * @return 1 if reset is allowed, otherwise 0 including error.
 */
int tkui_rating_control_get_clear_enabled(const tkui_widget *node)
{
    return rating_check(node) == TKUI_OK ? node->rating.clear_enabled : 0;
}

#ifdef TACTIK_SDL_APP_TEXT
/**
 * @brief Measures stars at the actual height of the caption with DPI.
 * @param node A live RatingControl with a caption resource, not NULL.
 * @param width Available width either -1; for single row ignored.
 * @param vertical Zero for width, one for height.
 * @param extent Required output size without padding.
 * @param context Borrowed caption resource, not NULL.
 * @return OK or text error; output is saved if error.
 */
tkui_status tkui_sdl_app_rating_measure(
    const tkui_widget *node, int width, int vertical, int *extent, void *context)
{
    tkui_sdl_app_button *button = (tkui_sdl_app_button *)context;
    tkui_caption_view *view = button->pending_view ? button->pending_view : button->view;
    tkui_window *window = (tkui_window *)tkui_core_tree_root(&tkui_sdl_app_tree, node);
    int text_width, height, size = tkui_sdl_app_px(window, 24);
    tkui_status status = tkui_caption_view_measure(view, &text_width, &height);
    (void)width;
    if (status != TKUI_OK)
    {
        return status;
    }
    if (size < height)
    {
        size = height;
    }
    *extent = vertical
                  ? size
                  : node->rating.maximum * size +
                        (node->rating.maximum - 1) * tkui_sdl_app_px(window, node->rating.spacing);
    *extent = tkui_layout_extent_add(*extent, tkui_sdl_app_px(window, 6));
    if (!vertical && *tkui_label_model_text(button->model))
    {
        *extent = tkui_layout_extent_add(
            *extent, tkui_layout_extent_add(text_width, tkui_sdl_app_px(window, 8)));
    }
    return TKUI_OK;
}

/**
 * @brief Prepares the physical geometry and caption along with the current or pending font.
 * @param window A live window with a valid scale, not NULL.
 * @param node The placed RatingControl, not NULL.
 * @return OK or error; committed geometry does not change with pending resources.
 */
tkui_status tkui_sdl_app_rating_prepare(tkui_window *window, tkui_widget *node)
{
    tkui_sdl_app_button *button = node->button;
    tkui_caption_view *view = button->pending_view ? button->pending_view : button->view;
    tkui_rating_layout_input input = { 0 };
    tkui_rating_placement placement;
    int width, height;
    tkui_status status = tkui_caption_view_measure(view, &width, &height);
    if (status != TKUI_OK)
    {
        return status;
    }
    input.bounds = node->state.layout_bounds;
    input.item_size = tkui_sdl_app_px(window, 24);
    if (input.item_size < height)
    {
        input.item_size = height;
    }
    input.padding = tkui_sdl_app_px(window,
                                    node->state.style.override_mask & TKUI_STYLE_PADDING
                                        ? node->state.style.padding
                                        : node->state.layout.padding);
    input.maximum = node->rating.maximum;
    input.spacing = tkui_sdl_app_px(window, node->rating.spacing);
    input.focus_margin = tkui_sdl_app_px(window, 3);
    input.caption_gap = tkui_sdl_app_px(window, 8);
    status = tkui_core_rating_layout(&input, &placement);
    if (status == TKUI_OK)
    {
        status = tkui_caption_view_prepare(
            view, &placement.caption, 0, 0, (tkui_text_alignment)node->state.text_align);
    }
    if (status == TKUI_OK)
    {
        if (button->pending_view)
        {
            button->pending_rating_layout = placement;
        }
        else
        {
            button->rating_layout = placement;
        }
    }
    return status;
}

/**
 * @brief Calculates the star number by the pointer snapshot window.
 * @param node The placed RatingControl, not NULL.
 * @param window A live window with a confirmed pixel density, not NULL.
 * @param event Borrowed snapshot pointer, not NULL.
 * @return Number 1..maximum or -1 if missed/wrong coordinates.
 */
static int rating_hit(tkui_widget *node, tkui_window *window, const tkui_sdl_event *event)
{
    int32_t x, y;
    if (!tkui_core_point_to_pixels(event->x,
                                   event->y,
                                   window->size.width,
                                   window->size.height,
                                   window->size.pixel_width,
                                   window->size.pixel_height,
                                   &x,
                                   &y))
    {
        return -1;
    }
    return tkui_core_rating_hit(
        &node->button->rating_layout, &node->state.layout_bounds, node->rating.maximum, x, y);
}

/**
 * @brief Publishes the user rating before CHANGE.
 * @param node A live held RatingControl, not NULL.
 * @param window A live canvas, not NULL.
 * @param value The integer value -1 or 1..maximum obtained by the shared kernel.
 * @return Nothing is returned; the callback may change properties or remove the tree.
 */
static void rating_change(tkui_widget *node, tkui_window *window, double value)
{
    node->rating.preview = -1;
    if (node->rating.value != value)
    {
        node->rating.value = value;
        tkui_sdl_canvas_invalidate(window->canvas, &node->state.layout_bounds);
        tkui_sdl_app_value_event(node, TKUI_CHANGE, (int)value);
    }
}

/**
 * @brief Handles commands and preview, leaving capture and pointer activation to the common router.
 * @param node A held RatingControl, not NULL.
 * @param notice Notification to the router.
 * @param event Borrowed snapshot or NULL outside EVENT.
 * @param window Live input window, not NULL.
 * @return 1 for a processed key, otherwise 0; CHANGE can delete the tree.
 */
int tkui_sdl_app_rating_notify(tkui_widget *node,
                               tkui_sdl_input_notice notice,
                               const tkui_sdl_event *event,
                               tkui_window *window)
{
    int handled = 0;
    int editable = !node->rating.read_only && tkui_core_tree_enabled(&tkui_sdl_app_tree, node) &&
                   tkui_core_tree_visible(&tkui_sdl_app_tree, node, NULL, NULL);
    if (!editable || notice == TKUI_SDL_INPUT_FOCUS_LOST ||
        (notice == TKUI_SDL_INPUT_REDRAW && !node->state.hover && !node->state.pressed))
    {
        node->rating.preview = -1;
        if (notice == TKUI_SDL_INPUT_FOCUS_LOST)
        {
            /* Router already removed capture/key_owner. Repeated undo changed the revision and suppressed the
             * FOCUS_GAINED of the next field, leaving its controller inactive. */
            node->state.pressed = 0;
        }
    }
    if (editable && event && notice == TKUI_SDL_INPUT_ACTIVATE)
    {
        int hit = rating_hit(node, window, event);
        if (hit > 0)
        {
            rating_change(
                node, window, node->rating.clear_enabled && node->rating.value == hit ? -1 : hit);
        }
    }
    else if (editable && event && notice == TKUI_SDL_INPUT_EVENT)
    {
        if (event->type == TKUI_SDL_EVENT_POINTER_MOVE ||
            event->type == TKUI_SDL_EVENT_POINTER_DOWN)
        {
            node->rating.preview = rating_hit(node, window, event);
        }
        else if (event->type == TKUI_SDL_EVENT_KEY_DOWN)
        {
            tkui_rating_command command;
            handled = 1;
            switch (event->key)
            {
                case TKUI_SDL_KEY_LEFT:
                case TKUI_SDL_KEY_DOWN:
                    command = TKUI_RATING_PREVIOUS;
                    break;
                case TKUI_SDL_KEY_RIGHT:
                case TKUI_SDL_KEY_UP:
                    command = TKUI_RATING_NEXT;
                    break;
                case TKUI_SDL_KEY_HOME:
                    command = TKUI_RATING_FIRST;
                    break;
                case TKUI_SDL_KEY_END:
                    command = TKUI_RATING_LAST;
                    break;
                case TKUI_SDL_KEY_DELETE:
                case TKUI_SDL_KEY_BACKSPACE:
                    command = TKUI_RATING_CLEAR;
                    break;
                case TKUI_SDL_KEY_ENTER:
                case ' ':
                    if (event->repeat)
                    {
                        return 1;
                    }
                    node->state.pressed = 1;
                    command = TKUI_RATING_TOGGLE;
                    break;
                default:
                    handled = 0;
                    command = TKUI_RATING_TOGGLE;
                    break;
            }
            if (handled)
            {
                rating_change(node, window, tkui_core_rating_command_value(&node->rating, command));
            }
        }
        else if (event->type == TKUI_SDL_EVENT_KEY_UP)
        {
            node->state.pressed = 0;
        }
    }
    if (!node->state.dead)
    {
        tkui_sdl_app_motion_update(node, (uint32_t)tkui_sdl_ticks());
        tkui_sdl_canvas_invalidate(window->canvas, &node->state.layout_bounds);
    }
    return handled;
}

/**
 * @brief Draws stars with common sample and caption with common caption renderer.
 * @param surface Framebuffer with clip ancestors and dirty, not NULL.
 * @param window Live frame window, not NULL.
 * @param node The placed RatingControl, not NULL.
 * @param background Actual RGB surface used to resolve the focus glow.
 * @param now Monotonic milliseconds modulo 2^32.
 * @return SDL_OK or PLATFORM on renderer error; callbacks are not available.
 */
tkui_sdl_status tkui_sdl_app_rating_draw(tkui_raster_surface *surface,
                                         tkui_window *window,
                                         tkui_widget *node,
                                         tkui_color background,
                                         uint32_t now)
{
    tkui_app *app = node->state.app;
    const tkui_theme *theme = &app->state.effective_theme;
    const tkui_rating_placement *placement = &node->button->rating_layout;
    int enabled = tkui_core_tree_enabled(&tkui_sdl_app_tree, node);
    int preview = enabled && !node->rating.read_only && node->rating.preview > 0;
    double value = preview                  ? node->rating.preview
                   : node->rating.value > 0 ? node->rating.value
                                            : node->rating.placeholder;
    tkui_color text = enabled ? theme->text : theme->muted;
    tkui_color fill = theme->muted;
    tkui_color border = enabled ? theme->control_border : theme->muted;
    unsigned mask = app->state.high_contrast ? 0 : node->state.style.override_mask;
    int index, stroke = tkui_sdl_app_px(window, 1);
    tkui_core_rect star = placement->stars;
    if (enabled)
    {
        if (preview || node->rating.value > 0)
        {
            fill = theme->accent;
            if (!node->rating.read_only)
            {
                fill = tkui_core_color_mix(
                    fill,
                    theme->hover,
                    (unsigned)tkui_motion_sample(&node->state.hover_motion, now));
                fill = tkui_core_color_mix(
                    fill,
                    theme->pressed,
                    (unsigned)tkui_motion_sample(&node->state.press_motion, now));
            }
        }
        fill = tkui_core_contrast_color(theme, app->state.high_contrast, fill, background, 3.0);
        border = tkui_core_contrast_color(theme, app->state.high_contrast, border, background, 3.0);
        text = tkui_core_contrast_color(theme, app->state.high_contrast, text, background, 4.5);
        if (mask & TKUI_STYLE_TEXT)
        {
            text = fill = node->state.style.text;
        }
    }
    if (mask & TKUI_STYLE_BORDER)
    {
        border = node->state.style.border;
    }
    if (!tkui_raster_box(surface, &node->state.layout_bounds, background, background, 0))
    {
        return TKUI_SDL_PLATFORM;
    }
    star.right = star.left + placement->item_size;
    star.bottom = star.top + placement->item_size;
    for (index = 0; placement->item_size > 0 && index < node->rating.maximum &&
                    star.left < node->state.layout_bounds.right;
         ++index)
    {
        double fraction = value - index;
        fraction = fraction < 0 ? 0 : fraction > 1 ? 1 : fraction;
        if (!tkui_raster_star(surface, &star, stroke > 0 ? stroke : 1, fraction, fill, border))
        {
            return TKUI_SDL_PLATFORM;
        }
        star.left += placement->item_size + placement->spacing;
        star.right += placement->item_size + placement->spacing;
    }
    if (tkui_caption_view_draw(node->button->view, surface, text) != TKUI_OK)
    {
        return TKUI_SDL_PLATFORM;
    }
    if (enabled && window->input.keyboard_active && window->input.focused == node->state.id)
    {
        int radius = tkui_sdl_app_px(
            window, mask & TKUI_STYLE_RADIUS ? node->state.style.radius : theme->radius);
        if (placement->focus.right > placement->focus.left &&
            placement->focus.bottom > placement->focus.top &&
            !tkui_raster_focus(surface,
                               &placement->focus,
                               radius,
                               window->size.display_scale,
                               theme,
                               background,
                               app->state.high_contrast))
        {
            return TKUI_SDL_PLATFORM;
        }
    }
    return TKUI_SDL_OK;
}
#endif
