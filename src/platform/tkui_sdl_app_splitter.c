/** @file tkui_sdl_app_splitter.c @brief Public properties and geometry of SDL Splitter. */
#include "tkui_sdl_app_splitter_internal.h"
#ifdef TACTIK_SDL_APP_TEXT
#include "tkui_sdl_app_text_internal.h"
#include <tactik/core/tkui_hit.h>
#include <tactik/core/tkui_theme.h>
#include <tactik/core/tkui_raster_marks.h>
#endif

/**
 * @brief Checks the stream, lifetime and Splitter view before accessing the state.
 * @param node Borrowed handle or NULL.
 * @return OK or argument/stream error; without text returns UNSUPPORTED.
 */
static tkui_status splitter_check(const tkui_widget *node)
{
    tkui_status status = tkui_sdl_app_widget_check((tkui_widget *)node);
    if (status != TKUI_OK)
    {
        return status;
    }
    if (node->state.kind != TKUI_SPLITTER)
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
 * @brief Adapts the tree and DIP to the common physical geometry of the Splitter.
 * @param node Live Splitter, not NULL; tree and state are read-only.
 * @param window A live window with a positive scale, not NULL.
 * @param result Mandatory exit, saved in case of error.
 * @param children Optional array of two outputs, does not hold possession.
 * @return OK or error parameters; no allocations and no custom callbacks.
 */
tkui_status tkui_sdl_app_splitter_metrics(const tkui_widget *node,
                                          const tkui_window *window,
                                          tkui_splitter_layout *result,
                                          tkui_widget **children)
{
    tkui_splitter_layout_input input = { 0 };
    tkui_widget *child;
    int index = 0;
    input.bounds = node->state.layout_bounds;
    input.orientation = node->splitter.orientation;
    input.padding = tkui_sdl_app_px(window,
                                    node->state.style.override_mask & TKUI_STYLE_PADDING
                                        ? node->state.style.padding
                                        : node->state.layout.padding);
    input.thickness = tkui_sdl_app_px(window, node->splitter.thickness);
    input.position = node->splitter.position == TKUI_AUTO
                         ? TKUI_AUTO
                         : tkui_sdl_app_px(window, node->splitter.position);
    if (children)
    {
        children[0] = children[1] = NULL;
    }
    for (child = node->state.first_child; child && index < 2; child = child->state.next)
    {
        int minimum;
        if (child->state.dead || child->state.kind == TKUI_MENU_FLYOUT)
        {
            continue;
        }
        if (children)
        {
            children[index] = child;
        }
        if (child->state.visible)
        {
            input.visible_mask |= 1u << index;
        }
        minimum = input.orientation == TKUI_VERTICAL ? child->state.layout.min_height
                                                     : child->state.layout.min_width;
        if (minimum < node->splitter.min_sizes[index])
        {
            minimum = node->splitter.min_sizes[index];
        }
        input.minimum[index] = tkui_sdl_app_px(window, minimum);
        ++index;
    }
    return tkui_core_splitter_layout(&input, result);
}

/**
 * @brief Converts physical length to DIP without calling the OS.
 * @param window A live window with a positive scale, not NULL.
 * @param pixels Non-negative physical length.
 * @param rounding -1 rounds down, 0 rounds to the nearest, 1 rounds up.
 * @return DIP 0..32767; saturation preserves the public API limit.
 */
static int splitter_dip(const tkui_window *window, int pixels, int rounding)
{
    double dip = (double)pixels / window->size.display_scale;
    int result;
    if (dip >= 32767)
    {
        return 32767;
    }
    if (!(dip > 0))
    {
        return 0;
    }
    result = (int)(rounding == 0 ? dip + 0.5 : dip);
    if (rounding > 0 && (double)result < dip)
    {
        ++result;
    }
    return result;
}

#ifdef TACTIK_SDL_APP_TEXT
/**
 * @brief Reads the actual position without public verification inside the SDK guard.
 * @param node Live held Splitter, not NULL.
 * @param window Live window scale, not NULL.
 * @return The length of the first panel is 0..32767 DIP or zero if the geometry is incorrect.
 */
static int splitter_actual(const tkui_widget *node, const tkui_window *window)
{
    tkui_splitter_layout layout;
    return tkui_sdl_app_splitter_metrics(node, window, &layout, NULL) == TKUI_OK
               ? splitter_dip(window, layout.position, 0)
               : 0;
}
#endif

/**
 * @brief Returns the actual length of the first panel in the DIP after geometry constraints.
 * @param node Live UI thread Splitter or NULL.
 * @return DIP 0..32767 or zero on error; no panels give zero.
 */
int tkui_splitter_get_actual_position(const tkui_widget *node)
{
    tkui_window *window;
    tkui_splitter_layout layout;
    tkui_status status = splitter_check(node);
    if (status != TKUI_OK)
    {
        return 0;
    }
    window = (tkui_window *)tkui_core_tree_root(&tkui_sdl_app_tree, node);
    status = tkui_sdl_app_splitter_metrics(node, window, &layout, NULL);
    tkui_sdl_app_remember(node->state.app, status);
    return status == TKUI_OK ? splitter_dip(window, layout.position, 0) : 0;
}

/**
 * @brief Returns the requested axis of panels.
 * @param node Live UI thread Splitter or NULL.
 * @return HORIZONTAL or VERTICAL; if HORIZONTAL with application cause.
 */
tkui_orientation tkui_splitter_get_orientation(const tkui_widget *node)
{
    return splitter_check(node) == TKUI_OK ? node->splitter.orientation : TKUI_HORIZONTAL;
}

/**
 * @brief Returns the requested position without replacing AUTO with the calculated length.
 * @param node Live UI thread Splitter or NULL.
 * @return AUTO or DIP 0..32767; in case of AUTO error with the reason in the application.
 */
int tkui_splitter_get_position(const tkui_widget *node)
{
    return splitter_check(node) == TKUI_OK ? node->splitter.position : TKUI_AUTO;
}

/**
 * @brief Returns the explicit minimum of the selected panel.
 * @param node Live UI thread Splitter or NULL.
 * @param pane The panel index is 0 or 1.
 * @return DIP 0..32767 or zero on error; child minimum is not taken into account here.
 */
int tkui_splitter_get_minimum_size(const tkui_widget *node, int pane)
{
    if (splitter_check(node) != TKUI_OK)
    {
        return 0;
    }
    if (pane < 0 || pane > 1)
    {
        tkui_sdl_app_remember(node->state.app, TKUI_ERROR_ARGUMENT);
        return 0;
    }
    return node->splitter.min_sizes[pane];
}

/**
 * @brief Returns the specified handle thickness.
 * @param node Live UI thread Splitter or NULL.
 * @return Thickness 1..64 DIP or zero in case of error.
 */
int tkui_splitter_get_thickness(const tkui_widget *node)
{
    return splitter_check(node) == TKUI_OK ? node->splitter.thickness : 0;
}

#ifdef TACTIK_SDL_APP_TEXT
/**
 * @brief Publishes new panel borders and redraws the affected area.
 * @param node Live Splitter under SDK/lifetime guard, not NULL.
 * @param window A live tree window, not NULL.
 * @return OK or error with previous geometry; property rollback is executed by the calling code.
 */
static tkui_status splitter_publish(tkui_widget *node, tkui_window *window)
{
    tkui_widget *root;
    tkui_core_rect dirty;
    tkui_status status;
    if (window->state.update_depth)
    {
        /* The external end_update will place the changes and request the frame of the entire window. */
        window->state.layout_pending = 1;
        return TKUI_OK;
    }
    root = node->state.layout_placed && !window->state.layout_pending ? node : window;
    status = tkui_sdl_app_text_relayout_region(window, root, &dirty);
    if (status == TKUI_OK)
    {
        tkui_sdl_canvas_invalidate(window->canvas, &dirty);
    }
    return status;
}

/**
 * @brief Takes the position until CHANGE, skipping re-layout at the same panel borders.
 * @param node Live Splitter under guards router, not NULL.
 * @param window Live window, not NULL; gets a preparation error.
 * @param position Required length of first panel 0..32767 DIP or AUTO when roll-off.
 * @return 1 on success, 0 on failure; CHANGE can delete the tree or replace properties.
 */
static int splitter_user_position(tkui_widget *node, tkui_window *window, int position)
{
    int previous = node->splitter.position;
    tkui_splitter_layout before, candidate;
    int before_dip, after;
    if (previous == position)
    {
        return 1;
    }
    window->input_status = tkui_sdl_app_splitter_metrics(node, window, &before, NULL);
    if (window->input_status != TKUI_OK)
    {
        return 0;
    }
    before_dip = splitter_dip(window, before.position, 0);
    node->splitter.position = position;
    window->input_status = tkui_sdl_app_splitter_metrics(node, window, &candidate, NULL);
    if (window->input_status == TKUI_OK)
    {
        if (before.position == candidate.position)
        {
            /* Save the request, including AUTO when cancelled and position outside the minimum. */
            return 1;
        }
        window->input_status = splitter_publish(node, window);
    }
    if (window->input_status != TKUI_OK)
    {
        node->splitter.position = previous;
        return 0;
    }
    after = splitter_actual(node, window);
    if (before_dip != after)
    {
        tkui_sdl_app_value_event(node, TKUI_CHANGE, after);
    }
    return 1;
}

/**
 * @brief Ends the gesture and returns to the initial position when undone.
 * @param node Live held Splitter, not NULL.
 * @param window Live window router, not NULL.
 * @param cancelled A non-zero value also restores the original AUTO.
 * @param notify Non-zero values are returned by CHANGE and COMPLETED; setter finishes silently.
 * @return Nothing is returned; generations protect continuation after callbacks.
 */
static void splitter_finish(tkui_widget *node, tkui_window *window, int cancelled, int notify)
{
    unsigned serial, mutation;
    int origin;
    if (!node->splitter.dragging)
    {
        return;
    }
    origin = node->splitter.drag_origin_position;
    node->splitter.dragging = 0;
    serial = ++node->splitter.drag_serial;
    mutation = node->splitter.mutation_serial;
    node->state.pressed = 0;
    if (window->input.captured == node->state.id)
    {
        tkui_sdl_input_cancel_press(&window->input, node->state.id);
    }
    if (node->state.dead)
    {
        return;
    }
    if (cancelled)
    {
        if (notify)
        {
            /* Even failure to prepare a revert ends the capture; the cause remains in input_status. */
            splitter_user_position(node, window, origin);
        }
        else
        {
            node->splitter.position = origin;
        }
    }
    if (notify && !node->state.dead && node->splitter.drag_serial == serial &&
        node->splitter.mutation_serial == mutation)
    {
        node->splitter.drag_cancelled = !!cancelled;
        tkui_sdl_app_value_event(node, TKUI_SPLITTER_DRAG_COMPLETED, splitter_actual(node, window));
    }
}
#endif

/**
 * @brief Checks and changes one set of properties atomically without user events.
 * @param node Borrowed UI thread Splitter or NULL.
 * @param property 0 - axis, 1 - position, 2 - minimums, 3 - thickness.
 * @param first The value of the axis or DIP within the respective API.
 * @param second Second DIP minimum for property=2, otherwise ignored.
 * @return OK or error; a false argument does not interrupt the active gesture.
 */
static tkui_status splitter_set(tkui_widget *node, int property, int first, int second)
{
    tkui_status status = splitter_check(node);
    if (status != TKUI_OK)
    {
        return status;
    }
    if ((property == 0 && first != TKUI_HORIZONTAL && first != TKUI_VERTICAL) ||
        (property == 1 && (first < TKUI_AUTO || first > 32767)) ||
        (property == 2 && (first < 0 || first > 32767 || second < 0 || second > 32767)) ||
        (property == 3 && (first < 1 || first > 64)))
    {
        return tkui_sdl_app_remember(node->state.app, TKUI_ERROR_ARGUMENT);
    }
#ifdef TACTIK_SDL_APP_TEXT
    {
        tkui_app *app = node->state.app;
        tkui_window *window = (tkui_window *)tkui_core_tree_root(&tkui_sdl_app_tree, node);
        tkui_splitter_state previous = node->splitter;
        tkui_sdl_app_sdk_guard guard;
        tkui_sdl_app_dispatch_begin(app);
        guard = tkui_sdl_app_sdk_enter(app);
        /* First prepare new panels, then release the grip: refusal saves the gesture. */
        if (node->splitter.dragging)
        {
            node->splitter.position = node->splitter.drag_origin_position;
        }
        if (property == 0)
        {
            node->splitter.orientation = (tkui_orientation)first;
        }
        else if (property == 1)
        {
            node->splitter.position = first;
        }
        else if (property == 2)
        {
            node->splitter.min_sizes[0] = first;
            node->splitter.min_sizes[1] = second;
        }
        else
        {
            node->splitter.thickness = first;
        }
        status = splitter_publish(node, window);
        if (status != TKUI_OK)
        {
            node->splitter = previous;
        }
        else
        {
            /* The position is already published: finish should not change it again. */
            splitter_finish(node, window, 0, 0);
            ++node->splitter.drag_serial;
            ++node->splitter.mutation_serial;
            tkui_sdl_app_motion_update(node, (uint32_t)tkui_sdl_ticks());
            status = tkui_sdl_app_refresh_cursor(window);
        }
        tkui_sdl_app_sdk_leave(app, guard);
        return tkui_sdl_app_dispatch_end(app, status);
    }
#else
    return status;
#endif
}

/**
 * @brief Changes the direction of two panels without a CHANGE event.
 * @param node Live UI thread Splitter or NULL.
 * @param orientation HORIZONTAL or VERTICAL.
 * @return OK or error with saving the previous properties.
 */
tkui_status tkui_splitter_set_orientation(tkui_widget *node, tkui_orientation orientation)
{
    return splitter_set(node, 0, orientation, 0);
}

/**
 * @brief Changes the requested length of the first panel without the CHANGE event.
 * @param node Live UI thread Splitter or NULL.
 * @param position AUTO or length 0..32767 DIP; minimums limit the actual length.
 * @return OK or error with the previous geometry.
 */
tkui_status tkui_splitter_set_position(tkui_widget *node, int position)
{
    return splitter_set(node, 1, position, 0);
}

/**
 * @brief Changes the minimums of panels that are shrunk proportionally when space is limited.
 * @param node Live UI thread Splitter or NULL.
 * @param first Minimum first panel 0..32767 DIP.
 * @param second Minimum second panel 0..32767 DIP.
 * @return OK or error; minimum layout children are considered additionally.
 */
tkui_status tkui_splitter_set_minimum_sizes(tkui_widget *node, int first, int second)
{
    return splitter_set(node, 2, first, second);
}

/**
 * @brief Changes the width of the handle grip area without the CHANGE event.
 * @param node Live UI thread Splitter or NULL.
 * @param thickness Thickness 1..64 DIP, including invisible area around the marker.
 * @return OK or error with previous properties and drawing.
 */
tkui_status tkui_splitter_set_thickness(tkui_widget *node, int thickness)
{
    return splitter_set(node, 3, thickness, 0);
}

#ifdef TACTIK_SDL_APP_TEXT
/**
 * @brief Marks the handle to be redrawn after pointing, clicking, or focusing changes.
 * @param node Borrowed live Splitter with actual borders, not NULL.
 * @param window Borrowed component window with active canvas, not NULL.
 * @return SDL_OK on success or no handle, otherwise geometry or canvas error.
 */
tkui_sdl_status tkui_sdl_app_splitter_invalidate_handle(tkui_widget *node, tkui_window *window)
{
    tkui_splitter_layout layout;
    if (tkui_sdl_app_splitter_metrics(node, window, &layout, NULL) != TKUI_OK)
    {
        return TKUI_SDL_ARGUMENT;
    }
    return layout.count == 2 ? tkui_sdl_canvas_invalidate(window->canvas, &layout.handle)
                             : TKUI_SDL_OK;
}

/**
 * @brief Converts the window pointer to the physical coordinate of the selected axis.
 * @param node Live Splitter with checked axis, not NULL.
 * @param window A live window with a confirmed pixel density, not NULL.
 * @param event Borrowed snapshot pointer, not NULL.
 * @param coordinate Mandatory physical coordinate output, saved on failure.
 * @return 1 for the final permissible coordinates, otherwise 0.
 */
static int splitter_coordinate(const tkui_widget *node,
                               const tkui_window *window,
                               const tkui_sdl_event *event,
                               int *coordinate)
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
        return 0;
    }
    *coordinate = node->splitter.orientation == TKUI_VERTICAL ? y : x;
    return 1;
}

/**
 * @brief Continues to drag from the grab point and sends delta after applying constraints.
 * @param node Live captured Splitter under router guards, not NULL.
 * @param window Live input window, not NULL.
 * @param event Borrowed MOVE/UP snapshot, not NULL.
 * @return Returns nothing; CHANGE precedes DELTA, obsolete events are suppressed.
 */
static void splitter_pointer(tkui_widget *node, tkui_window *window, const tkui_sdl_event *event)
{
    tkui_splitter_layout layout;
    int coordinate, position, before;
    int64_t pixels;
    unsigned serial = node->splitter.drag_serial;
    unsigned mutation = node->splitter.mutation_serial;
    if (!splitter_coordinate(node, window, event, &coordinate) ||
        tkui_sdl_app_splitter_metrics(node, window, &layout, NULL) != TKUI_OK)
    {
        return;
    }
    pixels = (int64_t)coordinate - layout.axis_start - node->splitter.drag_pointer_offset;
    pixels = pixels < layout.minimum   ? layout.minimum
             : pixels > layout.maximum ? layout.maximum
                                       : pixels;
    position = splitter_dip(window, (int)pixels, 0);
    before = splitter_dip(window, layout.position, 0);
    if (!splitter_user_position(node, window, position))
    {
        return;
    }
    if (!node->state.dead && node->splitter.dragging && node->splitter.drag_serial == serial &&
        node->splitter.mutation_serial == mutation)
    {
        int actual = splitter_actual(node, window);
        if (before != actual)
        {
            tkui_sdl_app_value_event(node, TKUI_SPLITTER_DRAG_DELTA, actual);
        }
    }
}

/**
 * @brief Processes the keyboard command in DIP with regard to orientation and minimum sizes.
 * @param node Live Splitter under guards router, not NULL.
 * @param window Live input window, not NULL.
 * @param event Borrowed KEY_DOWN snapshot, not NULL.
 * @return 1 for the arrow of its axis, Page, Home/End and Escape of the active drag, otherwise 0.
 */
static int splitter_key(tkui_widget *node, tkui_window *window, const tkui_sdl_event *event)
{
    tkui_splitter_layout layout;
    int vertical = node->splitter.orientation == TKUI_VERTICAL;
    int step = event->modifiers & TKUI_SDL_MOD_SHIFT ? 10 : 1;
    int direction = 0, edge = 0, value;
    unsigned mutation = node->splitter.mutation_serial;
    if (event->key == TKUI_SDL_KEY_ESCAPE && node->splitter.dragging)
    {
        splitter_finish(node, window, 1, 1);
        return 1;
    }
    if (event->key == (vertical ? TKUI_SDL_KEY_UP : TKUI_SDL_KEY_LEFT))
    {
        direction = -1;
    }
    else if (event->key == (vertical ? TKUI_SDL_KEY_DOWN : TKUI_SDL_KEY_RIGHT))
    {
        direction = 1;
    }
    else if (event->key == TKUI_SDL_KEY_PAGE_UP || event->key == TKUI_SDL_KEY_PAGE_DOWN)
    {
        direction = event->key == TKUI_SDL_KEY_PAGE_UP ? -1 : 1;
        step = 10;
    }
    else if (event->key == TKUI_SDL_KEY_HOME || event->key == TKUI_SDL_KEY_END)
    {
        edge = event->key == TKUI_SDL_KEY_HOME ? -1 : 1;
    }
    else
    {
        return 0;
    }
    splitter_finish(node, window, 1, 1);
    if (node->state.dead || node->splitter.mutation_serial != mutation ||
        tkui_sdl_app_splitter_metrics(node, window, &layout, NULL) != TKUI_OK)
    {
        return 1;
    }
    value = edge ? splitter_dip(window, edge < 0 ? layout.minimum : layout.maximum, edge)
                 : splitter_dip(window, layout.position, 0) + direction * step;
    value = value < 0 ? 0 : value > 32767 ? 32767 : value;
    splitter_user_position(node, window, value);
    return 1;
}

/**
 * @brief Concords the gesture with the router and updates the handle area when the visual state changes.
 * @param node A held Splitter is not NULL; callbacks can remove it.
 * @param notice Notification to the router.
 * @param event Borrowed snapshot or NULL outside EVENT.
 * @param window The owner router is live, not NULL; gets preparation errors.
 * @return 1 for processed command, otherwise 0.
 */
int tkui_sdl_app_splitter_notify(tkui_widget *node,
                                 tkui_sdl_input_notice notice,
                                 const tkui_sdl_event *event,
                                 tkui_window *window)
{
    int handled = 0;
    int was_pressed = node->state.pressed;
    if (node->splitter.dragging &&
        (window->input.captured != node->state.id || notice == TKUI_SDL_INPUT_FOCUS_LOST))
    {
        splitter_finish(node, window, 1, 1);
    }
    if (node->state.dead)
    {
        return 0;
    }
    if (notice == TKUI_SDL_INPUT_REDRAW && event && event->type == TKUI_SDL_EVENT_POINTER_DOWN &&
        event->button == TKUI_SDL_BUTTON_LEFT && node->state.pressed &&
        window->input.captured == node->state.id && !node->splitter.dragging)
    {
        tkui_splitter_layout layout;
        int coordinate;
        if (splitter_coordinate(node, window, event, &coordinate) &&
            tkui_sdl_app_splitter_metrics(node, window, &layout, NULL) == TKUI_OK)
        {
            node->splitter.dragging = 1;
            node->splitter.drag_cancelled = 0;
            node->splitter.drag_origin_position = node->splitter.position;
            node->splitter.drag_origin_actual = splitter_dip(window, layout.position, 0);
            node->splitter.drag_pointer_offset = coordinate - layout.axis_start - layout.position;
            ++node->splitter.drag_serial;
            tkui_sdl_app_value_event(
                node, TKUI_SPLITTER_DRAG_STARTED, node->splitter.drag_origin_actual);
        }
    }
    else if (notice == TKUI_SDL_INPUT_EVENT && event)
    {
        if (event->type == TKUI_SDL_EVENT_KEY_DOWN)
        {
            handled = splitter_key(node, window, event);
        }
        else if (node->splitter.dragging && (event->type == TKUI_SDL_EVENT_POINTER_MOVE ||
                                             (event->type == TKUI_SDL_EVENT_POINTER_UP &&
                                              event->button == TKUI_SDL_BUTTON_LEFT)))
        {
            unsigned serial = node->splitter.drag_serial;
            splitter_pointer(node, window, event);
            if (!node->state.dead && node->splitter.dragging &&
                node->splitter.drag_serial == serial && event->type == TKUI_SDL_EVENT_POINTER_UP)
            {
                splitter_finish(node, window, 0, 1);
            }
            handled = 1;
        }
    }
    if (!node->state.dead)
    {
        tkui_sdl_app_motion_update(node, (uint32_t)tkui_sdl_ticks());
        /* Undo capture can remove pressed inside EVENT without a separate REDRAW. */
        if (notice != TKUI_SDL_INPUT_EVENT || node->state.pressed != was_pressed)
        {
            tkui_sdl_app_splitter_invalidate_handle(node, window);
        }
    }
    return handled;
}

/**
 * @brief Draws the splitter grip, pressed relief and local focus ring.
 * @param surface Borrowed surface with clip component and dirty, not NULL.
 * @param window Live frame window, not NULL.
 * @param node The placed Splitter, not NULL.
 * @param background The allowed RGB surface color.
 * @param now The monotonous time in milliseconds modulo 2^32.
 * @return SDL_OK or PLATFORM on renderer error; no custom callbacks.
 */
tkui_sdl_status tkui_sdl_app_splitter_draw(tkui_raster_surface *surface,
                                           tkui_window *window,
                                           tkui_widget *node,
                                           tkui_color background,
                                           uint32_t now)
{
    tkui_app *app = node->state.app;
    const tkui_theme *theme = &app->state.effective_theme;
    tkui_splitter_layout layout;
    tkui_core_rect grip, feedback;
    int width, height, gw, gh, fw, fh;
    int pressed = 0;
    int enabled = tkui_core_tree_enabled(&tkui_sdl_app_tree, node);
    unsigned mask = app->state.high_contrast ? 0 : node->state.style.override_mask;
    int radius = tkui_sdl_app_px(
        window, mask & TKUI_STYLE_RADIUS ? node->state.style.radius : theme->radius);
    tkui_color fill = background, foreground;
    if (!tkui_raster_box(surface, &node->state.layout_bounds, background, background, radius) ||
        tkui_sdl_app_splitter_metrics(node, window, &layout, NULL) != TKUI_OK)
    {
        return TKUI_SDL_PLATFORM;
    }
    if (layout.count != 2)
    {
        return TKUI_SDL_OK;
    }
    width = layout.handle.right - layout.handle.left;
    height = layout.handle.bottom - layout.handle.top;
    gw = tkui_sdl_app_px(window, layout.vertical ? 20 : 2);
    gh = tkui_sdl_app_px(window, layout.vertical ? 2 : 20);
    gw = gw < width ? gw : width;
    gh = gh < height ? gh : height;
    if (gw <= 0 || gh <= 0)
    {
        return TKUI_SDL_OK;
    }
    if (enabled)
    {
        pressed = tkui_motion_sample(&node->state.press_motion, now);
        fill = tkui_core_color_mix(fill,
                                   tkui_core_color_mix(background, theme->accent, 16),
                                   (unsigned)tkui_motion_sample(&node->state.hover_motion, now));
        fill = tkui_core_color_mix(
            fill, tkui_core_color_mix(background, theme->accent, 36), (unsigned)pressed);

        foreground = tkui_core_contrast_color(
            theme, app->state.high_contrast, theme->control_border, fill, 3.0);
    }
    else
    {
        foreground = app->state.high_contrast ? theme->muted
                                              : tkui_core_color_mix(background, theme->muted, 144);
    }

    if (mask & TKUI_STYLE_BORDER)
    {
        foreground = node->state.style.border;
    }
    if (mask & TKUI_STYLE_TEXT)
    {
        foreground = node->state.style.text;
    }
    fw = gw + tkui_sdl_app_px(window, 4);
    fh = gh + tkui_sdl_app_px(window, 4);
    fw = fw < width ? fw : width;
    fh = fh < height ? fh : height;
    grip.left = layout.handle.left + (width - gw) / 2;
    grip.top = layout.handle.top + (height - gh) / 2;
    grip.right = grip.left + gw;
    grip.bottom = grip.top + gh;
    feedback.left = layout.handle.left + (width - fw) / 2;
    feedback.top = layout.handle.top + (height - fh) / 2;
    feedback.right = feedback.left + fw;
    feedback.bottom = feedback.top + fh;
    if (!tkui_raster_theme_box(surface,
                               &feedback,
                               fill,
                               fill,
                               radius,
                               app->state.high_contrast ? NULL : theme,
                               tkui_sdl_app_px(window, 2),
                               -pressed) ||
        !tkui_raster_box(surface, &grip, foreground, foreground, (gw < gh ? gw : gh) / 2))
    {
        return TKUI_SDL_PLATFORM;
    }
    if (enabled && window->input.keyboard_active && window->input.focused == node->state.id &&
        !tkui_raster_focus(surface,
                           &feedback,
                           radius,
                           window->size.display_scale,
                           theme,
                           fill,
                           app->state.high_contrast))
    {
        return TKUI_SDL_PLATFORM;
    }
    return TKUI_SDL_OK;
}
#endif
