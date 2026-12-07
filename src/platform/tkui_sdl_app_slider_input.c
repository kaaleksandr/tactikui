/** @file tkui_sdl_app_slider_input.c @brief Capture and numerical events of public SDL Slider. */
#include "tkui_sdl_app_slider_internal.h"
#include <tactik/core/tkui_slider_input.h>
#include <tactik/core/tkui_hit.h>

/**
 * @brief Reads the general numeric settings without having to know the cut-off model.
 * @param node Borrowed live Slider UI thread; not NULL.
 * @return Borrowed snapshot for synchronous kernel call, without allocations.
 */
static tkui_slider_input slider_input(const tkui_widget *node)
{
    tkui_slider_input input;
    input.ticks = &node->state.slider.ticks;
    input.minimum = node->state.minimum;
    input.maximum = node->state.maximum;
    input.value = node->state.value;
    input.single_step = node->state.slider.single_step;
    input.page_step = node->state.slider.page_step;
    input.interval = node->state.slider.tick_interval;
    input.snap = node->state.slider.snap_to_ticks;
    input.reversed = node->state.slider.reversed;
    return input;
}

/**
 * @brief Immediately accepts the user value and synchronizes preview to CHANGE.
 * @param node Live Slider under router lifetime guard; not NULL.
 * @param value The value within the current inclusive range.
 * @param window Borrowed owner canvas; not NULL.
 * @return Returns nothing; the CHANGE callback can change properties or delete the tree.
 */
static void slider_value_change(tkui_widget *node, int value, tkui_window *window)
{
    node->state.slider.position = value;
    if (node->state.value != value)
    {
        node->state.value = value;
        tkui_sdl_canvas_invalidate(window->canvas, &node->state.layout_bounds);
        tkui_sdl_app_value_event(node, TKUI_CHANGE, value);
    }
}

/**
 * @brief Updates preview to physical pointer with protection from reentry and deletion in callback.
 * @param node Live captured Slider under router lifetime guard; not NULL.
 * @param event Borrowed pointer snapshot owner window; not NULL.
 * @param window Borrowed owner router/canvas; not NULL.
 * @return Returns nothing; tracking passes CHANGE to DRAG_DELTA, deferred mode only delta.
 */
static void slider_pointer(tkui_widget *node, const tkui_sdl_event *event, tkui_window *window)
{
    tkui_slider_layout_input layout;
    tkui_slider_placement placement;
    tkui_slider_input input = slider_input(node);
    int32_t x, y;
    int value;
    unsigned serial = node->state.slider.drag_serial;
    if (!tkui_core_point_to_pixels(event->x,
                                   event->y,
                                   window->size.width,
                                   window->size.height,
                                   window->size.pixel_width,
                                   window->size.pixel_height,
                                   &x,
                                   &y))
    {
        return;
    }
    tkui_sdl_app_slider_layout_input(window, node, 0, &layout);
    if (!tkui_core_slider_layout(&layout, &placement))
    {
        return;
    }
    value = tkui_core_slider_point_value(&input, &placement, x, y);
    if (node->state.slider.position != value)
    {
        node->state.slider.position = value;
        tkui_sdl_canvas_invalidate(window->canvas, &node->state.layout_bounds);
        if (node->state.slider.tracking)
        {
            slider_value_change(node, value, window);
        }
        if (!node->state.dead && node->state.slider.dragging &&
            node->state.slider.drag_serial == serial)
        {
            tkui_sdl_app_value_event(node, TKUI_SLIDER_DRAG_DELTA, node->state.slider.position);
        }
    }
}

/**
 * @brief Completes its own drag until synchronous release of the router capture.
 * @param node Live Slider under router lifetime guard; not NULL.
 * @param window Borrowed owner router; not NULL.
 * @param cancelled A non-zero value rejects the unaccepted preview.
 * @return Returns nothing; no completion is delivered to the new gesture after reentry from CHANGE.
 */
static void slider_finish(tkui_widget *node, tkui_window *window, int cancelled)
{
    int position = node->state.slider.position;
    unsigned serial;
    if (!node->state.slider.dragging)
    {
        return;
    }
    node->state.slider.dragging = 0;
    serial = ++node->state.slider.drag_serial;
    node->state.pressed = 0;
    node->state.slider.position = node->state.value;
    if (window->input.captured == node->state.id)
    {
        tkui_sdl_input_cancel_press(&window->input, node->state.id);
    }
    if (node->state.dead)
    {
        return;
    }
    tkui_sdl_canvas_invalidate(window->canvas, &node->state.layout_bounds);
    if (!cancelled && node->state.slider.drag_serial == serial)
    {
        position = position < node->state.minimum   ? node->state.minimum
                   : position > node->state.maximum ? node->state.maximum
                                                    : position;
        slider_value_change(node, position, window);
    }
    if (!node->state.dead && node->state.slider.drag_serial == serial)
    {
        node->state.slider.drag_cancelled = !!cancelled;
        tkui_sdl_app_value_event(
            node, TKUI_SLIDER_DRAG_COMPLETED, cancelled ? position : node->state.value);
    }
}

/**
 * @brief Processes logical keyboard commands by the common kernel regardless of orientation.
 * @param node Live Slider under router lifetime guard; not NULL.
 * @param key SDL key code from snapshot.
 * @param window Borrowed owner canvas; not NULL.
 * @return 1 for recognized command, otherwise 0; CHANGE is sent only when value changes.
 */
static int slider_key(tkui_widget *node, uint32_t key, tkui_window *window)
{
    tkui_slider_command command;
    tkui_slider_input input = slider_input(node);
    switch (key)
    {
        case TKUI_SDL_KEY_LEFT:
        case TKUI_SDL_KEY_DOWN:
            command = TKUI_SLIDER_PREVIOUS;
            break;
        case TKUI_SDL_KEY_RIGHT:
        case TKUI_SDL_KEY_UP:
            command = TKUI_SLIDER_NEXT;
            break;
        case TKUI_SDL_KEY_PAGE_DOWN:
            command = TKUI_SLIDER_PAGE_PREVIOUS;
            break;
        case TKUI_SDL_KEY_PAGE_UP:
            command = TKUI_SLIDER_PAGE_NEXT;
            break;
        case TKUI_SDL_KEY_HOME:
            command = TKUI_SLIDER_FIRST;
            break;
        case TKUI_SDL_KEY_END:
            command = TKUI_SLIDER_LAST;
            break;
        default:
            return 0;
    }
    slider_value_change(node, tkui_core_slider_command_value(&input, command), window);
    return 1;
}

/**
 * @brief Conciliates its own drag with the capture router and passes numeric events.
 * @param node Borrowed Slider under router lifetime guard; not NULL.
 * @param notice The type of notification router.
 * @param event Borrowed snapshot or NULL for refresh/focus.
 * @param window Borrowed owner router/canvas; not NULL.
 * @return 1 for the absorbed command, otherwise 0; callback can change/delete the tree.
 */
int tkui_sdl_app_slider_notify(tkui_widget *node,
                               tkui_sdl_input_notice notice,
                               const tkui_sdl_event *event,
                               tkui_window *window)
{
    int handled = 0;
    if (node->state.dead)
    {
        return 0;
    }
    if (node->state.slider.dragging && window->input.captured != node->state.id)
    {
        /* The capture, hide, disable and focus loss are already cleared by the common router before callback. */
        slider_finish(node, window, 1);
    }
    if (node->state.dead)
    {
        return 0;
    }
    if (notice == TKUI_SDL_INPUT_REDRAW && event && event->type == TKUI_SDL_EVENT_POINTER_DOWN &&
        event->button == TKUI_SDL_BUTTON_LEFT && node->state.pressed &&
        window->input.captured == node->state.id && !node->state.slider.dragging)
    {
        unsigned serial;
        node->state.slider.dragging = 1;
        node->state.slider.drag_cancelled = 0;
        node->state.slider.position = node->state.value;
        serial = ++node->state.slider.drag_serial;
        tkui_sdl_app_value_event(node, TKUI_SLIDER_DRAG_STARTED, node->state.slider.position);
        if (!node->state.dead && node->state.slider.dragging &&
            node->state.slider.drag_serial == serial)
        {
            slider_pointer(node, event, window);
        }
    }
    else if (notice == TKUI_SDL_INPUT_EVENT && event)
    {
        if (event->type == TKUI_SDL_EVENT_KEY_DOWN)
        {
            if (event->key == TKUI_SDL_KEY_ESCAPE && node->state.slider.dragging)
            {
                slider_finish(node, window, 1);
                handled = 1;
            }
            else
            {
                handled = slider_key(node, event->key, window);
            }
        }
        else if (node->state.slider.dragging && (event->type == TKUI_SDL_EVENT_POINTER_MOVE ||
                                                 (event->type == TKUI_SDL_EVENT_POINTER_UP &&
                                                  event->button == TKUI_SDL_BUTTON_LEFT)))
        {
            unsigned serial = node->state.slider.drag_serial;
            slider_pointer(node, event, window);
            if (!node->state.dead && node->state.slider.dragging &&
                node->state.slider.drag_serial == serial &&
                event->type == TKUI_SDL_EVENT_POINTER_UP)
            {
                slider_finish(node, window, 0);
            }
            handled = event->type == TKUI_SDL_EVENT_POINTER_UP;
        }
    }
    if (!node->state.dead)
    {
        tkui_sdl_app_motion_update(node, (uint32_t)tkui_sdl_ticks());
        tkui_sdl_canvas_invalidate(window->canvas, &node->state.layout_bounds);
    }
    return handled;
}
