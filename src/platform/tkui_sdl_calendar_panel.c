/** @file tkui_sdl_calendar_panel.c @brief The lifecycle and calendar frames in the SDL child popup. */
#include "tkui_sdl_calendar_panel.h"
#include <tactik/tkui_unicode.h>
#include <tactik/core/tkui_hit.h>
#include <string.h>

/**
 * @brief Converts the SDL service statuses to the library's general statuses.
 * @param status The result of the SDL operation.
 * @return OK or the corresponding argument/memory/stream/platform error.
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
 * @brief Prepares a fully independent frame for the model and verified physical dimensions.
 * @param panel Live or creating dashboard with snapshot locale, not NULL.
 * @param state Borrowed working model, not NULL.
 * @param size Borrowed SDL sizes with positive framebuffer, not NULL.
 * @param result Mandatory possessive output; NULL on failure.
 * @return OK or formatting/geometry/font/memory error; panel does not change.
 */
static tkui_status panel_snapshot(const tkui_sdl_calendar_panel *panel,
                                  const tkui_calendar_state *state,
                                  const tkui_sdl_size *size,
                                  tkui_sdl_calendar_view **result)
{
    tkui_sdl_calendar_options options = { 0 };
    tkui_sdl_calendar_labels labels = { 0 };
    char title[512], today[512] = "";
    int index;
    *result = NULL;
    if (!tkui_calendar_locale_title(panel->locale, state, title, sizeof(title)))
    {
        return TKUI_ERROR_FORMAT;
    }
    if (state->today_visible && panel->today.year &&
        !tkui_calendar_locale_today(panel->locale, panel->today, today, sizeof(today)))
    {
        return TKUI_ERROR_FORMAT;
    }
    labels.title = title;
    labels.today = today;
    for (index = 0; index < 7; ++index)
    {
        labels.weekdays[index] = tkui_calendar_locale_weekday(panel->locale, index);
    }
    for (index = 0; index < 12; ++index)
    {
        labels.months[index] = tkui_calendar_locale_month(panel->locale, index + 1, 1);
    }
    options.theme = &panel->theme;
    options.style = &panel->style;
    options.state = state;
    options.labels = &labels;
    options.path = panel->path;
    options.today = panel->today;
    options.bounds.right = size->pixel_width;
    options.bounds.bottom = size->pixel_height;
    options.scale = size->display_scale;
    options.high_contrast = panel->high_contrast;
    options.enabled = 1;
    options.first_weekday = state->first_day >= 0
                                ? state->first_day
                                : tkui_calendar_locale_first_weekday(panel->locale);
    return tkui_sdl_calendar_view_create(&options, result);
}

/**
 * @brief Removes the logical click and the system capture belonging to the panel.
 * @param panel A live or partially created UI thread panel, not NULL.
 * @return OK or SDL error; unreleased capture remains for replay.
 */
static tkui_status panel_release(tkui_sdl_calendar_panel *panel)
{
    tkui_status status = TKUI_OK;
    panel->pressed = TKUI_CORE_CALENDAR_NONE;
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
 * @brief Replaces the worker and discards the wheel shards after successful resource preparation.
 * @param panel Live UI thread panel, not NULL.
 * @param state Borrowed model; alias panel.state is acceptable.
 * @param size Borrowed actual sizes; alias panel.size allowed.
 * @return OK or error without changing model, sizes and committed photo.
 */
static tkui_status panel_replace(tkui_sdl_calendar_panel *panel,
                                 const tkui_calendar_state *state,
                                 const tkui_sdl_size *size)
{
    tkui_sdl_calendar_view *candidate = NULL;
    tkui_status status = panel_snapshot(panel, state, size, &candidate);
    if (status != TKUI_OK)
    {
        return status;
    }
    status = panel_release(panel);
    if (status != TKUI_OK)
    {
        tkui_sdl_calendar_view_destroy(candidate);
        return status;
    }
    panel->hovered = TKUI_CORE_CALENDAR_NONE;
    tkui_sdl_calendar_view_copy_motion(candidate, panel->view);
    tkui_sdl_calendar_view_destroy(panel->view);
    panel->view = candidate;
    panel->state = *state;
    panel->size = *size;
    panel->wheel_y = 0;
    return panel_status(tkui_sdl_canvas_invalidate(panel->canvas, NULL));
}

/**
 * @brief Draws the finished Calendar in the clip of the common canvas without memory allocations.
 * @param surface The borrowed framebuffer before returning is not NULL.
 * @param context Live UI thread panel, not NULL; ownership is not passed.
 * @return SDL OK or PLATFORM when the general renderer fails.
 */
static tkui_sdl_status panel_draw(tkui_raster_surface *surface, void *context)
{
    tkui_sdl_calendar_panel *panel = (tkui_sdl_calendar_panel *)context;
    return tkui_sdl_calendar_view_draw(panel->view, surface, panel->now, 1) == TKUI_OK
               ? TKUI_SDL_OK
               : TKUI_SDL_PLATFORM;
}

/**
 * @brief Reconciliates the geometry of the image before hit test or drawing and removes the obsolete gesture.
 * @param panel Live UI thread panel, not NULL.
 * @return OK or SDL/prep error; OOM keeps old model/size/frame.
 */
static tkui_status panel_sync_size(tkui_sdl_calendar_panel *panel)
{
    tkui_sdl_size size;
    tkui_status status = panel_status(tkui_sdl_window_size(panel->native, &size));
    if (status != TKUI_OK)
    {
        return status;
    }
    if (size.pixel_width != panel->size.pixel_width ||
        size.pixel_height != panel->size.pixel_height ||
        size.display_scale != panel->size.display_scale)
    {
        status = panel_release(panel);
        if (status == TKUI_OK)
        {
            panel->hovered = TKUI_CORE_CALENDAR_NONE;
            status = panel_replace(panel, &panel->state, &size);
        }
        if (status != TKUI_OK)
        {
            return status;
        }
    }
    panel->size = size;
    return TKUI_OK;
}

tkui_status tkui_sdl_calendar_panel_destroy(tkui_sdl_calendar_panel *panel)
{
    tkui_status status;
    if (!panel)
    {
        return TKUI_OK;
    }
    status = panel_release(panel);
    if (status != TKUI_OK)
    {
        return status;
    }
    status = panel_status(tkui_sdl_canvas_destroy(panel->canvas));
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
    tkui_sdl_calendar_view_destroy(panel->view);
    tkui_calendar_locale_destroy(panel->locale);
    tkui_free(panel->path);
    tkui_free(panel);
    return TKUI_OK;
}

tkui_status tkui_sdl_calendar_panel_frame(tkui_sdl_calendar_panel *panel,
                                          uint64_t now,
                                          uint64_t *deadline)
{
    tkui_status status;
    int active;
    if (!panel)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    status = panel_sync_size(panel);
    if (status != TKUI_OK)
    {
        return status;
    }
    panel->now = (uint32_t)now;
    active = tkui_sdl_calendar_view_motion(
        panel->view,
        panel->hovered,
        panel->hovered == panel->pressed ? panel->pressed : TKUI_CORE_CALENDAR_NONE,
        1,
        panel->animate,
        panel->now);
    if (active || panel->motion_active)
    {
        tkui_sdl_canvas_invalidate(panel->canvas, NULL);
    }
    panel->motion_active = active;
    if (active && deadline)
    {
        uint64_t next = now > UINT64_MAX - 15 ? UINT64_MAX : now + 15;
        if (next < *deadline)
        {
            *deadline = next;
        }
    }
    return panel_status(
        tkui_sdl_canvas_render(panel->canvas, panel->theme.surface, panel_draw, panel));
}

tkui_status tkui_sdl_calendar_panel_update(tkui_sdl_calendar_panel *panel,
                                           const tkui_calendar_state *state)
{
    tkui_status status = panel_status(tkui_sdl_check_thread());
    if (status != TKUI_OK)
    {
        return status;
    }
    if (!panel || !state)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    if (!memcmp(state, &panel->state, sizeof(*state)))
    {
        return TKUI_OK;
    }
    return panel_replace(panel, state, &panel->size);
}

/**
 * @brief Apply the general keyboard layout to the working model before issuing ACCEPT.
 * @param panel Live UI thread panel, not NULL.
 * @param event Borrowed key KEY_DOWN, not NULL.
 * @param actions Mandatory exit of the command, already reset by the caller.
 * @return OK or preparation error; repeating Enter/Space does not create the command.
 */
static tkui_status panel_key(tkui_sdl_calendar_panel *panel,
                             const tkui_sdl_event *event,
                             unsigned *actions)
{
    tkui_calendar_key_command command;
    tkui_calendar_key_result result;
    tkui_calendar_state candidate = panel->state;
    tkui_status status;
    if (event->key == TKUI_SDL_KEY_TAB)
    {
        *actions = TKUI_CALENDAR_PANEL_CANCEL;
        return panel_release(panel);
    }
    if (!tkui_sdl_calendar_command(event->key, &command) ||
        (event->modifiers & (TKUI_SDL_MOD_ALT | TKUI_SDL_MOD_SUPER)) ||
        (command == TKUI_CALENDAR_KEY_ENTER && event->repeat))
    {
        return TKUI_OK;
    }
    status = panel_release(panel);
    if (status != TKUI_OK)
    {
        return status;
    }
    panel->hovered = TKUI_CORE_CALENDAR_NONE;
    if (!tkui_core_calendar_key(&candidate,
                                command,
                                !!(event->modifiers & TKUI_SDL_MOD_CONTROL),
                                !!(event->modifiers & TKUI_SDL_MOD_SHIFT),
                                panel->today,
                                &result))
    {
        if (command == TKUI_CALENDAR_KEY_ESCAPE)
        {
            *actions = TKUI_CALENDAR_PANEL_CANCEL;
        }
        return TKUI_OK;
    }
    switch (result.action)
    {
        case TKUI_CALENDAR_ACTION_ACTIVATE:
            *actions = TKUI_CALENDAR_PANEL_ACCEPT;
            return TKUI_OK;
        case TKUI_CALENDAR_ACTION_DATE:
            tkui_core_calendar_set_date(&candidate, result.date);
            break;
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
            return TKUI_OK;
    }
    return tkui_sdl_calendar_panel_update(panel, &candidate);
}

/**
 * @brief Performs the available mouse target after dropping over the source part.
 * @param panel Live UI thread panel, not NULL.
 * @param target Available last snapshot destination or NONE.
 * @param actions Mandatory exit of the command, already reset by the caller.
 * @return OK or preparation error; ACCEPT appears only after the work frame is published.
 */
static tkui_status panel_activate(tkui_sdl_calendar_panel *panel, int target, unsigned *actions)
{
    tkui_calendar_state candidate = panel->state;
    tkui_date date;
    tkui_status status;
    int accept = 0;
    if (target == TKUI_CORE_CALENDAR_PREVIOUS || target == TKUI_CORE_CALENDAR_NEXT)
    {
        tkui_core_calendar_browse(&candidate, target == TKUI_CORE_CALENDAR_PREVIOUS ? -1 : 1);
    }
    else if (target == TKUI_CORE_CALENDAR_HEADER)
    {
        tkui_core_calendar_set_view(&candidate, (tkui_calendar_view)(candidate.view + 1));
    }
    else if (target == TKUI_CORE_CALENDAR_TODAY)
    {
        accept = tkui_core_calendar_set_date(&candidate, panel->today);
    }
    else if (target >= 0 && candidate.view != TKUI_CALENDAR_DAYS)
    {
        tkui_core_calendar_choose_period(&candidate, target);
    }
    else if (target >= 0)
    {
        int first = candidate.first_day >= 0 ? candidate.first_day
                                             : tkui_calendar_locale_first_weekday(panel->locale);
        if (tkui_core_calendar_cell_date(&candidate, first, target, &date))
        {
            accept = tkui_core_calendar_set_date(&candidate, date);
        }
    }
    status = tkui_sdl_calendar_panel_update(panel, &candidate);
    if (status == TKUI_OK && accept)
    {
        *actions = TKUI_CALENDAR_PANEL_ACCEPT;
    }
    return status;
}

/**
 * @brief Leaps the work pages in general plan, keeping the date and balance at OOM.
 * @param panel Live UI thread panel, not NULL.
 * @param event Borrowing WHEEL event, not NULL; infinite/zero steps are ignored.
 * @return OK or error in preparation; field confirmation and callbacks are not executed.
 */
static tkui_status panel_wheel(tkui_sdl_calendar_panel *panel, const tkui_sdl_event *event)
{
    tkui_calendar_state candidate = panel->state;
    double remainder;
    int pages;
    tkui_status status = TKUI_OK;
    if (!tkui_core_calendar_wheel(&candidate, panel->wheel_y, event->delta_y, &pages, &remainder))
    {
        return TKUI_OK;
    }
    if (pages)
    {
        tkui_core_calendar_browse(&candidate, pages);
        status = tkui_sdl_calendar_panel_update(panel, &candidate);
    }
    if (status == TKUI_OK)
    {
        panel->wheel_y = remainder;
    }
    return status;
}

tkui_status tkui_sdl_calendar_panel_handle(tkui_sdl_calendar_panel *panel,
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
    if (event->window != panel->native)
    {
        return TKUI_OK;
    }
    status = panel_status(tkui_sdl_canvas_handle(panel->canvas, event));
    if (status != TKUI_OK)
    {
        return status;
    }
    if (event->type == TKUI_SDL_EVENT_CLOSE || event->type == TKUI_SDL_EVENT_HIDDEN ||
        event->type == TKUI_SDL_EVENT_FOCUS_LOST)
    {
        panel->hovered = TKUI_CORE_CALENDAR_NONE;
        status = panel_release(panel);
        if (status == TKUI_OK)
        {
            *actions = TKUI_CALENDAR_PANEL_CANCEL;
        }
    }
    else if (event->type == TKUI_SDL_EVENT_KEY_DOWN)
    {
        status = panel_sync_size(panel);
        if (status == TKUI_OK)
        {
            status = panel_key(panel, event, actions);
        }
    }
    else if (event->type == TKUI_SDL_EVENT_POINTER_LEAVE)
    {
        panel->hovered = TKUI_CORE_CALENDAR_NONE;
        if (!panel->captured)
        {
            status = panel_release(panel);
        }
    }
    else if (event->type == TKUI_SDL_EVENT_WHEEL)
    {
        status = panel_sync_size(panel);
        if (status == TKUI_OK)
        {
            status = panel_wheel(panel, event);
        }
    }
    else if (event->type == TKUI_SDL_EVENT_POINTER_MOVE ||
             event->type == TKUI_SDL_EVENT_POINTER_DOWN || event->type == TKUI_SDL_EVENT_POINTER_UP)
    {
        int32_t x, y;
        int target;
        status = panel_sync_size(panel);
        if (status != TKUI_OK)
        {
            return status;
        }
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
        target = tkui_sdl_calendar_view_hit(panel->view, x, y);
        panel->hovered = target;
        if (event->button == TKUI_SDL_BUTTON_LEFT && event->type == TKUI_SDL_EVENT_POINTER_DOWN)
        {
            status = panel_release(panel);
            if (status == TKUI_OK && target != TKUI_CORE_CALENDAR_NONE)
            {
                panel->pressed = target;
                /* A driver without a global capture keeps the logical gesture inside the popup. */
                panel->captured = tkui_sdl_window_capture_pointer(panel->native, 1) == TKUI_SDL_OK;
            }
        }
        else if (event->button == TKUI_SDL_BUTTON_LEFT && event->type == TKUI_SDL_EVENT_POINTER_UP)
        {
            int activate = target != TKUI_CORE_CALENDAR_NONE && target == panel->pressed;
            status = panel_release(panel);
            if (status == TKUI_OK && activate)
            {
                status = panel_activate(panel, target, actions);
            }
        }
    }
    if (status == TKUI_OK && (*actions & TKUI_CALENDAR_PANEL_CANCEL))
    {
        /* Cancel terminates the runner immediately, even if the caller destroys the popup later. */
        tkui_sdl_calendar_view_motion(panel->view,
                                      TKUI_CORE_CALENDAR_NONE,
                                      TKUI_CORE_CALENDAR_NONE,
                                      0,
                                      0,
                                      (uint32_t)tkui_sdl_ticks());
        panel->motion_active = 0;
        panel->wheel_y = 0;
    }
    if (status != TKUI_OK)
    {
        *actions = 0;
    }
    tkui_sdl_canvas_invalidate(panel->canvas, NULL);
    return status;
}

tkui_status tkui_sdl_calendar_panel_show(tkui_sdl_calendar_panel *panel)
{
    tkui_status status;
    if (!panel)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    status = panel_status(tkui_sdl_window_show(panel->native, 1));
    if (status == TKUI_OK)
    {
        tkui_sdl_canvas_invalidate(panel->canvas, NULL);
        status = tkui_sdl_calendar_panel_frame(panel, tkui_sdl_ticks(), NULL);
    }
    return status;
}

tkui_status tkui_sdl_calendar_panel_create(tkui_sdl_window *owner,
                                           int x,
                                           int y,
                                           const tkui_sdl_calendar_panel_options *options,
                                           tkui_sdl_calendar_panel **result)
{
    tkui_sdl_calendar_panel *panel;
    tkui_sdl_calendar_view *measure = NULL;
    tkui_calendar_layout layout;
    tkui_sdl_size size;
    tkui_sdl_size probe;
    tkui_status status;
    int width, height;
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
    if (!options || !options->theme || !options->style || !options->state || size.width <= 0 ||
        size.height <= 0 || size.pixel_width <= 0 || size.pixel_height <= 0 ||
        (options->path && !tkui_utf8_validate(options->path)))
    {
        return TKUI_ERROR_ARGUMENT;
    }
    panel = (tkui_sdl_calendar_panel *)tkui_alloc(sizeof(*panel));
    if (!panel)
    {
        return TKUI_ERROR_MEMORY;
    }
    panel->theme = *options->theme;
    panel->style = *options->style;
    panel->state = *options->state;
    panel->today = options->today;
    panel->high_contrast = !!options->high_contrast;
    panel->animate = !!options->animate;
    panel->hovered = panel->pressed = TKUI_CORE_CALENDAR_NONE;
    status = tkui_calendar_locale_create(options->locale, &panel->locale);
    if (status == TKUI_OK && options->path)
    {
        size_t bytes = strlen(options->path) + 1;
        panel->path = (char *)tkui_alloc(bytes);
        if (!panel->path)
        {
            status = TKUI_ERROR_MEMORY;
        }
        else
        {
            memcpy(panel->path, options->path, bytes);
        }
    }
    if (status == TKUI_OK)
    {
        /* The natural size depends on the font/theme, not on the huge framebuffer owner. */
        probe = size;
        probe.pixel_width = probe.pixel_height = 1;
        status = panel_snapshot(panel, &panel->state, &probe, &measure);
    }
    if (status == TKUI_OK)
    {
        status = tkui_sdl_calendar_view_metrics(measure, &layout, &width, &height);
    }
    tkui_sdl_calendar_view_destroy(measure);
    if (status == TKUI_OK)
    {
        /* The size of the actual font is converted from pixels to owner window units. */
        width = (int)(((int64_t)width * size.width + size.pixel_width - 1) / size.pixel_width);
        height = (int)(((int64_t)height * size.height + size.pixel_height - 1) / size.pixel_height);
        status = panel_status(tkui_sdl_window_create_popup(
            owner, x, y, width, height, TKUI_SDL_WINDOW_HIDDEN, &panel->native));
    }
    if (status == TKUI_OK)
    {
        status = panel_status(tkui_sdl_canvas_create(panel->native, &panel->canvas));
    }
    if (status == TKUI_OK)
    {
        status = tkui_sdl_calendar_panel_frame(panel, tkui_sdl_ticks(), NULL);
    }
    if (status != TKUI_OK)
    {
        tkui_sdl_calendar_panel_destroy(panel);
        return status;
    }
    *result = panel;
    return TKUI_OK;
}
