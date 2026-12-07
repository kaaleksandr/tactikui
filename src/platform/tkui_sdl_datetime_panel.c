/** @file tkui_sdl_datetime_panel.c @brief Independent work lists, input and resources SDL pickers. */
#include "tkui_sdl_datetime_panel.h"
#include <tactik/core/tkui_datetime_fields.h>
#include <tactik/core/tkui_hit.h>
#include <tactik/tkui_unicode.h>
#include <limits.h>
#include <string.h>

/**
 * @brief Translates the result of the window service into the general state of the library.
 * @param status The result of the SDL operation.
 * @return OK or argument/memory/stream/platform error.
 */
static tkui_status panel_status(tkui_sdl_status status)
{
    switch (status)
    {
        case TKUI_SDL_OK:
            return TKUI_OK;
        case TKUI_SDL_ARGUMENT:
        case TKUI_SDL_BUSY:
            return TKUI_ERROR_ARGUMENT;
        case TKUI_SDL_MEMORY:
            return TKUI_ERROR_MEMORY;
        case TKUI_SDL_THREAD:
            return TKUI_ERROR_THREAD;
        default:
            return TKUI_ERROR_PLATFORM;
    }
}

/**
 * @brief Copy an optional string so that the panel does not retain the caller settings.
 * @param text Strict UTF-8 or NULL; checked before call.
 * @param result Required possessive output, NULL if no string or OOM.
 * @return OK or MEMORY; the caller string is not changed.
 */
static tkui_status panel_copy(const char *text, char **result)
{
    size_t bytes;
    *result = NULL;
    if (!text)
    {
        return TKUI_OK;
    }
    bytes = strlen(text) + 1;
    *result = (char *)tkui_alloc(bytes);
    if (!*result)
    {
        return TKUI_ERROR_MEMORY;
    }
    memcpy(*result, text, bytes);
    return TKUI_OK;
}

/**
 * @brief Prepares an independent frame for the specified working image and scale.
 * @param panel A live or a newly created panel with layout copies, not NULL.
 * @param lists Borrowed independent snapshot of lists, not NULL.
 * @param size Verified physical size and scale, not NULL.
 * @param result Required possessive output, NULL on error.
 * @return OK or font/geometry/memory error; panel and lists remain unchanged.
 */
static tkui_status panel_snapshot(const tkui_sdl_datetime_panel *panel,
                                  const tkui_sdl_datetime_lists *lists,
                                  const tkui_sdl_size *size,
                                  tkui_sdl_datetime_view **result)
{
    tkui_sdl_datetime_view_options options = { 0 };
    tkui_status status;
    options.theme = &panel->theme;
    options.style = &panel->style;
    options.lists = lists;
    options.path = panel->path;
    options.scale = size->display_scale;
    options.high_contrast = panel->high_contrast;
    options.animate = panel->animate;
    status = tkui_sdl_datetime_view_create(&options, result);
    if (status == TKUI_OK)
    {
        status = tkui_sdl_datetime_view_prepare(*result, size->pixel_width, size->pixel_height);
    }
    if (status != TKUI_OK)
    {
        tkui_sdl_datetime_view_destroy(*result);
        *result = NULL;
    }
    return status;
}

/**
 * @brief Removes the pointer gesture and releases only the one belonging to the capture panel.
 * @param panel A live or partially created UI thread panel, not NULL.
 * @return OK or SDL error; unreleased capture remains for replay.
 */
static tkui_status panel_release(tkui_sdl_datetime_panel *panel)
{
    tkui_status status = TKUI_OK;
    panel->pressed = -1;
    if (panel->captured)
    {
        status = panel_status(tkui_sdl_window_capture_pointer(panel->native, 0));
        if (status == TKUI_OK)
        {
            panel->captured = 0;
        }
    }
    return status;
}

/**
 * @brief Closes the nested list until you change the geometry or remove its owner.
 * @param panel A live or partially created UI thread panel, not NULL.
 * @return OK or error; remaining possession is retained for a new destroy.
 */
static tkui_status panel_close_combo(tkui_sdl_datetime_panel *panel)
{
    tkui_status status = tkui_sdl_combo_panel_destroy(panel->combo);
    if (status == TKUI_OK)
    {
        panel->combo = NULL;
        panel->combo_field = -1;
    }
    return status;
}

/**
 * @brief Match the frame to the WM size, keeping the old snapshot at OOM.
 * @param panel Live UI thread panel with native and view, not NULL.
 * @return OK or error; hit test gets new geometry only after a successful frame.
 */
static tkui_status panel_sync_size(tkui_sdl_datetime_panel *panel)
{
    tkui_sdl_size size;
    tkui_status status = panel_status(tkui_sdl_window_size(panel->native, &size));
    if (status != TKUI_OK)
    {
        return status;
    }
    if (size.pixel_width == panel->size.pixel_width &&
        size.pixel_height == panel->size.pixel_height &&
        size.display_scale == panel->size.display_scale)
    {
        panel->size = size;
        return TKUI_OK;
    }
    return tkui_sdl_datetime_panel_frame(panel, tkui_sdl_ticks(), NULL);
}

/**
 * @brief Draws the prepared snapshot without referring to the source field and without new allocations.
 * @param surface Borrowed framebuffer dirty area, not NULL.
 * @param context Live custom UI thread panel, not NULL.
 * @return SDL OK or PLATFORM when the general renderer fails.
 */
static tkui_sdl_status panel_draw(tkui_raster_surface *surface, void *context)
{
    tkui_sdl_datetime_panel *panel = (tkui_sdl_datetime_panel *)context;
    return tkui_sdl_datetime_view_draw(panel->view, surface, panel->now) == TKUI_OK
               ? TKUI_SDL_OK
               : TKUI_SDL_PLATFORM;
}

tkui_status tkui_sdl_datetime_panel_destroy(tkui_sdl_datetime_panel *panel)
{
    tkui_status status;
    if (!panel)
    {
        return TKUI_OK;
    }
    status = panel_status(tkui_sdl_check_thread());
    if (status != TKUI_OK)
    {
        return status;
    }
    status = panel_close_combo(panel);
    if (status == TKUI_OK)
    {
        status = panel_release(panel);
    }
    if (status == TKUI_OK)
    {
        status = panel_status(tkui_sdl_canvas_destroy(panel->canvas));
    }
    if (status != TKUI_OK)
    {
        return status;
    }
    panel->canvas = NULL;
    status = panel_status(tkui_sdl_window_destroy(panel->native));
    if (status != TKUI_OK)
    {
        return status;
    }
    tkui_sdl_datetime_view_destroy(panel->view);
    tkui_sdl_datetime_lists_destroy(panel->lists);
    tkui_free(panel->locale_name);
    tkui_free(panel->path);
    tkui_free(panel);
    return TKUI_OK;
}

tkui_status tkui_sdl_datetime_panel_frame(tkui_sdl_datetime_panel *panel,
                                          uint64_t now,
                                          uint64_t *deadline)
{
    tkui_status status = panel_status(tkui_sdl_check_thread());
    tkui_sdl_datetime_panel candidate;
    tkui_sdl_size size;
    uint64_t next_deadline = deadline ? *deadline : UINT64_MAX;
    int active, resized;
    if (status != TKUI_OK)
    {
        return status;
    }
    if (!panel)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    status = panel_status(tkui_sdl_window_size(panel->native, &size));
    if (status != TKUI_OK)
    {
        return status;
    }
    candidate = *panel;
    candidate.size = size;
    candidate.now = (uint32_t)now;
    resized = size.pixel_width != panel->size.pixel_width ||
              size.pixel_height != panel->size.pixel_height ||
              size.display_scale != panel->size.display_scale;
    if (resized)
    {
        status = panel_snapshot(panel, panel->lists, &size, &candidate.view);
        if (status != TKUI_OK)
        {
            return status;
        }
        tkui_sdl_datetime_view_copy_motion(candidate.view, panel->view);
        candidate.hovered = candidate.pressed = -1;
        /* Canvas separates the framebuffer from the text: the old image is needed before render. */
        tkui_sdl_canvas_invalidate(panel->canvas, NULL);
    }
    /* Resize closes the nested list after a successful mapped frame. */
    tkui_sdl_datetime_view_open(candidate.view, !resized && panel->combo ? panel->combo_field : -1);
    active =
        !candidate.cancelled && tkui_sdl_datetime_view_motion(
                                    candidate.view,
                                    candidate.hovered,
                                    candidate.pressed == candidate.hovered ? candidate.pressed : -1,
                                    candidate.focus,
                                    candidate.now);
    if (active || candidate.motion_active)
    {
        tkui_sdl_canvas_invalidate(panel->canvas, NULL);
    }
    candidate.motion_active = active;
    if (active)
    {
        uint64_t next = now > UINT64_MAX - 15 ? UINT64_MAX : now + 15;
        if (next < next_deadline)
        {
            next_deadline = next;
        }
    }
    status = panel_status(
        tkui_sdl_canvas_render(panel->canvas, panel->theme.surface, panel_draw, &candidate));
    if (resized && status == TKUI_OK)
    {
        status = panel_release(panel);
        if (status == TKUI_OK)
        {
            status = panel_close_combo(panel);
        }
    }
    if (status != TKUI_OK)
    {
        if (resized)
        {
            tkui_sdl_datetime_view_destroy(candidate.view);
        }
        return status;
    }
    if (resized)
    {
        tkui_sdl_datetime_view_destroy(panel->view);
        panel->view = candidate.view;
        panel->hovered = panel->pressed = -1;
    }
    panel->size = candidate.size;
    panel->now = candidate.now;
    panel->motion_active = candidate.motion_active;
    if (deadline)
    {
        *deadline = next_deadline;
    }
    if (status == TKUI_OK && panel->combo)
    {
        status = tkui_sdl_combo_panel_frame(panel->combo, now, deadline);
    }
    return status;
}

tkui_status tkui_sdl_datetime_panel_show(tkui_sdl_datetime_panel *panel)
{
    tkui_status status;
    if (!panel)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    status = panel_status(tkui_sdl_window_show(panel->native, 1));
    if (status == TKUI_OK)
    {
        panel->cancelled = 0;
        tkui_sdl_canvas_invalidate(panel->canvas, NULL);
        status = tkui_sdl_datetime_panel_frame(panel, tkui_sdl_ticks(), NULL);
    }
    return status;
}

tkui_status tkui_sdl_datetime_panel_create(tkui_sdl_window *owner,
                                           int x,
                                           int y,
                                           const tkui_sdl_datetime_panel_options *options,
                                           tkui_sdl_datetime_panel **result)
{
    tkui_sdl_datetime_lists_options lists_options = { 0 };
    tkui_sdl_datetime_panel *panel;
    tkui_sdl_size size, probe;
    tkui_status status;
    int width, height;
    int64_t native_width, native_height;
    if (!result)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    *result = NULL;
    status = panel_status(tkui_sdl_window_size(owner, &size));
    if (status != TKUI_OK)
    {
        return status;
    }
    if (!options || !options->theme || !options->style || !options->calendar ||
        !options->datetime || size.width <= 0 || size.height <= 0 || size.pixel_width <= 0 ||
        size.pixel_height <= 0 || (options->path && !tkui_utf8_validate(options->path)) ||
        (options->locale && !tkui_utf8_validate(options->locale)))
    {
        return TKUI_ERROR_ARGUMENT;
    }
    panel = (tkui_sdl_datetime_panel *)tkui_alloc(sizeof(*panel));
    if (!panel)
    {
        return TKUI_ERROR_MEMORY;
    }
    panel->theme = *options->theme;
    panel->style = *options->style;
    panel->calendar = *options->calendar;
    panel->datetime = *options->datetime;
    panel->high_contrast = !!options->high_contrast;
    panel->animate = !!options->animate;
    panel->hovered = panel->pressed = panel->combo_field = -1;
    lists_options.calendar = &panel->calendar;
    lists_options.datetime = &panel->datetime;
    lists_options.kind = options->kind;
    lists_options.date = options->date;
    lists_options.time = options->time;
    lists_options.locale = options->locale;
    status = tkui_sdl_datetime_lists_create(&lists_options, &panel->lists);
    if (status == TKUI_OK)
    {
        panel->focus = panel->lists->order[0];
        status = panel_copy(options->locale, &panel->locale_name);
    }
    if (status == TKUI_OK)
    {
        status = panel_copy(options->path, &panel->path);
    }
    if (status == TKUI_OK)
    {
        probe = size;
        probe.pixel_width = probe.pixel_height = 1;
        status = panel_snapshot(panel, panel->lists, &probe, &panel->view);
    }
    if (status == TKUI_OK)
    {
        status = tkui_sdl_datetime_view_metrics(panel->view, &width, &height);
    }
    if (status == TKUI_OK)
    {
        native_width = ((int64_t)width * size.width + size.pixel_width - 1) / size.pixel_width;
        native_height = ((int64_t)height * size.height + size.pixel_height - 1) / size.pixel_height;
        if (native_width <= 0 || native_height <= 0 || native_width > INT_MAX ||
            native_height > INT_MAX)
        {
            status = TKUI_ERROR_FORMAT;
        }
        else
        {
            status = panel_status(tkui_sdl_window_create_popup(owner,
                                                               x,
                                                               y,
                                                               (int)native_width,
                                                               (int)native_height,
                                                               TKUI_SDL_WINDOW_HIDDEN,
                                                               &panel->native));
        }
    }
    if (status == TKUI_OK)
    {
        status = panel_status(tkui_sdl_canvas_create(panel->native, &panel->canvas));
    }
    if (status == TKUI_OK)
    {
        status = tkui_sdl_datetime_panel_frame(panel, tkui_sdl_ticks(), NULL);
    }
    if (status != TKUI_OK)
    {
        tkui_sdl_datetime_panel_destroy(panel);
        return status;
    }
    *result = panel;
    return TKUI_OK;
}

/**
 * @brief Checks the logical visibility of the part regardless of the narrow geometry of the popup.
 * @param panel Live dashboard with snapshot lists, not NULL.
 * @param field Part to be checked 0..2; no other index visible.
 * @return Unit for part in order[0..count], otherwise zero; no memory is allocated.
 */
static int panel_field_visible(const tkui_sdl_datetime_panel *panel, int field)
{
    int index;
    for (index = 0; index < panel->lists->count; ++index)
    {
        if (panel->lists->order[index] == field)
        {
            return 1;
        }
    }
    return 0;
}

tkui_status tkui_sdl_datetime_panel_select(tkui_sdl_datetime_panel *panel, int field, int index)
{
    tkui_sdl_datetime_lists_options options = { 0 };
    tkui_sdl_datetime_lists *lists = NULL;
    tkui_sdl_datetime_view *view = NULL;
    tkui_status status = panel_status(tkui_sdl_check_thread());
    int value, hour, minute, period;
    if (status != TKUI_OK)
    {
        return status;
    }
    if (!panel || field < 0 || field >= 3 || index < 0 ||
        index >= panel->lists->fields[field].count || !panel_field_visible(panel, field))
    {
        return TKUI_ERROR_ARGUMENT;
    }
    if (index == panel->lists->selected[field])
    {
        return TKUI_OK;
    }
    options.calendar = &panel->calendar;
    options.datetime = &panel->datetime;
    options.kind = panel->lists->kind;
    options.date = panel->lists->date;
    options.time = panel->lists->time;
    options.locale = panel->locale_name;
    value = panel->lists->first[field] + index * panel->lists->step[field];
    if (options.kind == TKUI_DATE_PICKER)
    {
        if (!tkui_core_datetime_date_field_select(&panel->calendar,
                                                  options.date,
                                                  (tkui_datetime_date_field)field,
                                                  value,
                                                  &options.date))
        {
            return TKUI_ERROR_ARGUMENT;
        }
    }
    else
    {
        hour = panel->lists->first[0] + panel->lists->selected[0] * panel->lists->step[0];
        minute = panel->lists->first[1] + panel->lists->selected[1] * panel->lists->step[1];
        period = panel->lists->first[2] + panel->lists->selected[2] * panel->lists->step[2];
        if (field == 0)
        {
            hour = value;
        }
        else if (field == 1)
        {
            minute = value;
        }
        else
        {
            period = value;
        }
        if (!tkui_core_datetime_time_fields_compose(
                &panel->datetime, hour, minute, period, &options.time))
        {
            return TKUI_ERROR_ARGUMENT;
        }
    }
    status = tkui_sdl_datetime_lists_create(&options, &lists);
    if (status == TKUI_OK)
    {
        status = panel_snapshot(panel, lists, &panel->size, &view);
    }
    if (status == TKUI_OK)
    {
        status = panel_release(panel);
    }
    if (status != TKUI_OK)
    {
        tkui_sdl_datetime_lists_destroy(lists);
        tkui_sdl_datetime_view_destroy(view);
        return status;
    }
    tkui_sdl_datetime_view_copy_motion(view, panel->view);
    tkui_sdl_datetime_view_destroy(panel->view);
    tkui_sdl_datetime_lists_destroy(panel->lists);
    panel->lists = lists;
    panel->view = view;
    return panel_status(tkui_sdl_canvas_invalidate(panel->canvas, NULL));
}

/**
 * @brief Opens a custom nested list relative to the physical field rectangle.
 * @param panel Live UI thread panel with current geometry, not NULL.
 * @param field The visible part of 0..2, selected by keyboard or mouse.
 * @return OK or error; the old nested list is kept until the new one is created.
 */
static tkui_status panel_open_combo(tkui_sdl_datetime_panel *panel, int field)
{
    tkui_sdl_combo_view_options options = { 0 };
    tkui_sdl_combo_panel *candidate = NULL;
    tkui_core_rect rect;
    tkui_status status;
    int64_t x, y;
    if (panel->combo && panel->combo_field == field)
    {
        return TKUI_OK;
    }
    if (!tkui_sdl_datetime_view_rect(panel->view, field, &rect))
    {
        return TKUI_ERROR_ARGUMENT;
    }
    options.theme = &panel->theme;
    options.style = &panel->style;
    options.path = panel->path;
    options.scale = panel->size.display_scale;
    options.high_contrast = panel->high_contrast;
    options.animate = panel->animate;
    options.max_rows = 8;
    options.minimum_width = rect.right - rect.left;
    options.selected = panel->lists->selected[field];
    options.alignment = TKUI_TEXT_ALIGN_LEFT;
    x = (int64_t)rect.left * panel->size.width / panel->size.pixel_width;
    y = (int64_t)rect.bottom * panel->size.height / panel->size.pixel_height;
    if (x > INT_MAX || y > INT_MAX || x < INT_MIN || y < INT_MIN)
    {
        return TKUI_ERROR_FORMAT;
    }
    status = tkui_sdl_combo_panel_create(
        panel->native, (int)x, (int)y, &panel->lists->fields[field], &options, &candidate);
    if (status == TKUI_OK)
    {
        status = tkui_sdl_combo_panel_show(candidate);
    }
    if (status == TKUI_OK)
    {
        status = panel_close_combo(panel);
    }
    if (status != TKUI_OK)
    {
        tkui_sdl_combo_panel_destroy(candidate);
        return status;
    }
    panel->combo = candidate;
    panel->combo_field = field;
    panel->hovered = -1;
    return TKUI_OK;
}

/**
 * @brief Performs the available panel target without confirming the value of the caller field itself.
 * @param panel Live UI thread panel, not NULL.
 * @param target Visible part 0..2, OK=3 or Cancel=4.
 * @param actions Required reset of the caller command.
 * @return OK or error preparing nested list; callbacks are not called.
 */
static tkui_status panel_activate(tkui_sdl_datetime_panel *panel, int target, unsigned *actions)
{
    if (target >= 0 && target < 3)
    {
        return panel_open_combo(panel, target);
    }
    if (target == 3)
    {
        *actions = TKUI_DATETIME_PANEL_ACCEPT;
    }
    else if (target == 4)
    {
        *actions = TKUI_DATETIME_PANEL_CANCEL;
    }
    return TKUI_OK;
}

/**
 * @brief Moves the logical focus cyclically across the visible fields and two buttons.
 * @param panel Live UI thread panel with lists, not NULL.
 * @param direction Direction -1 or 1.
 * @return Returns nothing; hidden parts never get focus.
 */
static void panel_focus(tkui_sdl_datetime_panel *panel, int direction)
{
    int targets[5], index, selected = 0, count = panel->lists->count + 2;
    for (index = 0; index < panel->lists->count; ++index)
    {
        targets[index] = panel->lists->order[index];
    }
    targets[panel->lists->count] = 3;
    targets[panel->lists->count + 1] = 4;
    for (index = 0; index < count; ++index)
    {
        if (targets[index] == panel->focus)
        {
            selected = index;
            break;
        }
    }
    panel->focus = targets[(selected + direction + count) % count];
}

/**
 * @brief Apply the main panel keyboard after the pointer gesture is completed.
 * @param panel Live UI thread panel, not NULL.
 * @param event The borrowed event KEY_DOWN, not NULL.
 * @param actions Required reset of the caller command.
 * @return OK or error opening list; autorepeat confirmation is ignored.
 */
static tkui_status panel_key(tkui_sdl_datetime_panel *panel,
                             const tkui_sdl_event *event,
                             unsigned *actions)
{
    tkui_status status;
    if (event->modifiers & (TKUI_SDL_MOD_CONTROL | TKUI_SDL_MOD_SUPER))
    {
        return TKUI_OK;
    }
    status = panel_release(panel);
    if (status != TKUI_OK)
    {
        return status;
    }
    panel->hovered = -1;
    if (event->key == TKUI_SDL_KEY_ESCAPE)
    {
        *actions = TKUI_DATETIME_PANEL_CANCEL;
    }
    else if (event->key == TKUI_SDL_KEY_TAB)
    {
        panel_focus(panel, event->modifiers & TKUI_SDL_MOD_SHIFT ? -1 : 1);
    }
    else if (event->key == TKUI_SDL_KEY_LEFT || event->key == TKUI_SDL_KEY_RIGHT)
    {
        panel_focus(panel, event->key == TKUI_SDL_KEY_LEFT ? -1 : 1);
    }
    else if (!event->repeat && event->key == TKUI_SDL_KEY_ENTER)
    {
        /* Native popup confirms working value with Enter and with focus list. */
        *actions = panel->focus == 4 ? TKUI_DATETIME_PANEL_CANCEL : TKUI_DATETIME_PANEL_ACCEPT;
    }
    else if (!event->repeat && (event->key == ' ' || ((event->key == TKUI_SDL_KEY_F4 ||
                                                       event->key == TKUI_SDL_KEY_DOWN) &&
                                                      panel->focus < 3)))
    {
        status = panel_activate(panel, panel->focus, actions);
    }
    return status;
}

/**
 * @brief Deliver an event to a nested list and accepts its pre-selection atomically.
 * @param panel Live UI thread panel with nested list, not NULL.
 * @param event The borrowed event of this list is not NULL.
 * @param actions Mandatory reset output to cancel the entire panel when losing external focus.
 * @return OK or error; with OOM the list and working value are available for re-selection.
 */
static tkui_status panel_combo_event(tkui_sdl_datetime_panel *panel,
                                     const tkui_sdl_event *event,
                                     unsigned *actions)
{
    tkui_status status;
    int result = -1;
    /* The common ComboBox allows a repeat Enter; the parent does not accept a repeat gesture. */
    if (event->type == TKUI_SDL_EVENT_KEY_DOWN && event->repeat &&
        (event->key == TKUI_SDL_KEY_ENTER || event->key == ' '))
    {
        return TKUI_OK;
    }
    status = tkui_sdl_combo_panel_handle(panel->combo, event, &result);
    if (status == TKUI_OK && result >= 0)
    {
        status = tkui_sdl_datetime_panel_select(panel, panel->combo_field, result);
    }
    if (status == TKUI_OK && result != -1)
    {
        status = panel_close_combo(panel);
        if (status == TKUI_OK && event->type == TKUI_SDL_EVENT_FOCUS_LOST)
        {
            int visible, focused;
            if (tkui_sdl_window_input_state(panel->native, &visible, &focused) != TKUI_SDL_OK ||
                !visible || !focused)
            {
                *actions = TKUI_DATETIME_PANEL_CANCEL;
            }
        }
        if (status == TKUI_OK && event->type == TKUI_SDL_EVENT_KEY_DOWN &&
            event->key == TKUI_SDL_KEY_TAB)
        {
            panel_focus(panel, event->modifiers & TKUI_SDL_MOD_SHIFT ? -1 : 1);
        }
    }
    return status;
}

tkui_status tkui_sdl_datetime_panel_handle(tkui_sdl_datetime_panel *panel,
                                           const tkui_sdl_event *event,
                                           unsigned *actions)
{
    tkui_status status = panel_status(tkui_sdl_check_thread());
    if (!actions)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    *actions = 0;
    if (status != TKUI_OK)
    {
        return status;
    }
    if (!panel || !event)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    if (panel->combo && event->window == panel->combo->native)
    {
        status = panel_combo_event(panel, event, actions);
        if (status == TKUI_OK && (*actions & TKUI_DATETIME_PANEL_CANCEL))
        {
            panel->hovered = panel->pressed = -1;
            tkui_sdl_datetime_view_reset_motion(panel->view, panel->now);
            panel->cancelled = 1;
            panel->motion_active = 0;
        }
        tkui_sdl_canvas_invalidate(panel->canvas, NULL);
        return status;
    }
    if (event->window != panel->native)
    {
        return TKUI_OK;
    }
    status = panel_status(tkui_sdl_canvas_handle(panel->canvas, event));
    if (status != TKUI_OK)
    {
        return status;
    }
    if (event->type == TKUI_SDL_EVENT_FOCUS_LOST && panel->combo)
    {
        int visible, focused;
        if (tkui_sdl_window_input_state(panel->combo->native, &visible, &focused) == TKUI_SDL_OK &&
            visible && focused)
        {
            return TKUI_OK;
        }
    }
    if (event->type == TKUI_SDL_EVENT_CLOSE || event->type == TKUI_SDL_EVENT_HIDDEN ||
        event->type == TKUI_SDL_EVENT_FOCUS_LOST)
    {
        panel->hovered = -1;
        status = panel_release(panel);
        if (status == TKUI_OK)
        {
            status = panel_close_combo(panel);
        }
        if (status == TKUI_OK)
        {
            *actions = TKUI_DATETIME_PANEL_CANCEL;
        }
    }
    else
    {
        status = panel_sync_size(panel);
        if (status != TKUI_OK)
        {
            return status;
        }
        if (panel->combo && event->type == TKUI_SDL_EVENT_KEY_DOWN)
        {
            tkui_sdl_event local = *event;
            local.window = panel->combo->native;
            status = panel_combo_event(panel, &local, actions);
        }
        else if (event->type == TKUI_SDL_EVENT_KEY_DOWN)
        {
            status = panel_key(panel, event, actions);
        }
        else if (event->type == TKUI_SDL_EVENT_POINTER_LEAVE)
        {
            panel->hovered = -1;
            if (!panel->captured)
            {
                status = panel_release(panel);
            }
        }
        else if (event->type == TKUI_SDL_EVENT_POINTER_MOVE ||
                 event->type == TKUI_SDL_EVENT_POINTER_DOWN ||
                 event->type == TKUI_SDL_EVENT_POINTER_UP)
        {
            int32_t x, y;
            int target;
            if (!tkui_core_point_to_pixels(event->x,
                                           event->y,
                                           panel->size.width,
                                           panel->size.height,
                                           panel->size.pixel_width,
                                           panel->size.pixel_height,
                                           &x,
                                           &y))
            {
                return TKUI_ERROR_ARGUMENT;
            }
            target = tkui_sdl_datetime_view_hit(panel->view, x, y);
            panel->hovered = target;
            if (event->button == TKUI_SDL_BUTTON_LEFT && event->type == TKUI_SDL_EVENT_POINTER_DOWN)
            {
                status = panel_close_combo(panel);
                if (status == TKUI_OK)
                {
                    status = panel_release(panel);
                }
                if (status == TKUI_OK && target >= 0)
                {
                    panel->focus = panel->pressed = target;
                    panel->captured =
                        tkui_sdl_window_capture_pointer(panel->native, 1) == TKUI_SDL_OK;
                }
            }
            else if (event->button == TKUI_SDL_BUTTON_LEFT &&
                     event->type == TKUI_SDL_EVENT_POINTER_UP)
            {
                int activate = target >= 0 && target == panel->pressed;
                status = panel_release(panel);
                if (status == TKUI_OK && activate)
                {
                    status = panel_activate(panel, target, actions);
                }
            }
        }
    }
    if (status != TKUI_OK)
    {
        *actions = 0;
    }
    else if (*actions & TKUI_DATETIME_PANEL_CANCEL)
    {
        panel->hovered = panel->pressed = -1;
        tkui_sdl_datetime_view_reset_motion(panel->view, panel->now);
        panel->cancelled = 1;
        panel->motion_active = 0;
    }
    tkui_sdl_canvas_invalidate(panel->canvas, NULL);
    return status;
}
