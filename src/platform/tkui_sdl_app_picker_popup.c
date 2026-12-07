/** @file tkui_sdl_app_picker_popup.c @brief Working calendar and list popup public pickers. */
#include "tkui_sdl_app_picker_internal.h"
#include "tkui_sdl_calendar_panel.h"
#include "tkui_sdl_datetime_panel.h"
#include "tkui_sdl_app_number_internal.h"
#include "tkui_sdl_app_combo_internal.h"
#include <tactik/core/tkui_datetime_model.h>
#include <SDL3/SDL.h>
#include <limits.h>
#include <string.h>

/**
 * @brief Negotiates the anchor disclosure and immediately requests its frame without allocations.
 * @param node A held field of the UI thread with resources or NULL; dead is not drawn.
 * @param open A non-zero value indicates that the custom panel was successfully displayed.
 * @return Returns nothing; the caption, font, and field geometry are preserved.
 */
static void picker_anchor_open(tkui_widget *node, int open)
{
    if (node && node->picker)
    {
        tkui_window *window = (tkui_window *)tkui_core_tree_root(&tkui_sdl_app_tree, node);
        tkui_sdl_picker_view_open(node->picker->view, open);
        tkui_sdl_picker_view_open(node->picker->pending, open);
        if (!node->state.dead && !window->state.dead)
        {
            tkui_sdl_canvas_invalidate(window->canvas, &node->state.layout_bounds);
        }
    }
}

tkui_status tkui_sdl_app_picker_popup_cancel(tkui_app *app)
{
    tkui_sdl_app_sdk_guard guard = tkui_sdl_app_sdk_enter(app);
    tkui_status status = tkui_sdl_calendar_panel_destroy(app->picker_popup);
    if (status == TKUI_OK)
    {
        /* Reset immediately after destroy makes repeat safe if the second panel fails. */
        app->picker_popup = NULL;
        status = tkui_sdl_datetime_panel_destroy(app->picker_list_popup);
        if (status == TKUI_OK)
        {
            app->picker_list_popup = NULL;
        }
    }
    if (status == TKUI_OK)
    {
        if (app->picker_active)
        {
            tkui_widget *node = app->picker_active;
            tkui_window *window = (tkui_window *)tkui_core_tree_root(&tkui_sdl_app_tree, node);
            picker_anchor_open(node, 0);
            if (!node->state.dead && !window->state.dead)
            {
                /* The shared owner router restores the anchor only if there is no new focus. */
                window->menu_restore_focus = node->state.id;
            }
        }
        app->picker_active = NULL;
    }
    tkui_sdl_app_sdk_leave(app, guard);
    return status;
}

tkui_status tkui_sdl_app_picker_popup_cancel_branch(tkui_widget *root)
{
    tkui_widget *node;
    for (node = root->state.app->picker_active; node; node = node->state.parent)
    {
        if (node == root)
        {
            return tkui_sdl_app_picker_popup_cancel(root->state.app);
        }
    }
    return TKUI_OK;
}

tkui_status tkui_sdl_app_picker_popup_open(tkui_widget *node)
{
    tkui_app *app = node->state.app;
    tkui_window *window = (tkui_window *)tkui_core_tree_root(&tkui_sdl_app_tree, node);
    tkui_calendar_state state = node->state.calendar;
    tkui_sdl_calendar_panel_options options = { 0 };
    tkui_sdl_datetime_panel_options list_options = { 0 };
    tkui_sdl_calendar_panel *candidate = NULL;
    tkui_sdl_datetime_panel *list_candidate = NULL;
    tkui_sdl_app_sdk_guard guard;
    SDL_Time ticks;
    SDL_DateTime local;
    tkui_time now, working_time;
    tkui_date date;
    tkui_status status;
    const char *path;
    int visible, focused;
    int64_t x, y;
    if (app->picker_active == node)
    {
        return TKUI_OK;
    }
    if (node->state.kind != TKUI_CALENDAR_DATE_PICKER && node->state.kind != TKUI_DATE_PICKER &&
        node->state.kind != TKUI_TIME_PICKER)
    {
        return TKUI_ERROR_UNSUPPORTED;
    }
    if (!tkui_core_tree_enabled(&tkui_sdl_app_tree, node) ||
        !tkui_core_tree_visible(&tkui_sdl_app_tree, node, NULL, NULL) || window->state.update_depth)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    if (tkui_sdl_window_input_state(window->native, &visible, &focused) != TKUI_SDL_OK ||
        !visible || window->size.pixel_width <= 0 || window->size.pixel_height <= 0)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    guard = tkui_sdl_app_sdk_enter(app);
    if (!SDL_GetCurrentTime(&ticks) || !SDL_TimeToDateTime(ticks, &local, true))
    {
        tkui_sdl_app_sdk_leave(app, guard);
        return TKUI_ERROR_PLATFORM;
    }
    options.today = (tkui_date){ local.year, local.month, local.day };
    now = (tkui_time){ local.hour, local.minute };
    if (!tkui_core_datetime_begin(
            &state, &node->state.datetime, options.today, now, &date, &working_time) ||
        !tkui_core_calendar_set_date(&state, date))
    {
        tkui_sdl_app_sdk_leave(app, guard);
        return TKUI_ERROR_FORMAT;
    }
    path = SDL_GetEnvironmentVariable(SDL_GetEnvironment(), "TACTIK_SDL_FONT");
    options.theme = &app->state.effective_theme;
    options.style = &node->state.style;
    options.state = &state;
    options.locale = node->picker->locale_name;
    options.path = path && *path ? path : NULL;
    options.high_contrast = app->state.high_contrast;
    options.animate = app->state.animate_controls;
    x = (int64_t)node->state.layout_bounds.left * window->size.width / window->size.pixel_width;
    y = (int64_t)node->state.layout_bounds.bottom * window->size.height / window->size.pixel_height;
    if (x < INT_MIN || x > INT_MAX || y < INT_MIN || y > INT_MAX)
    {
        tkui_sdl_app_sdk_leave(app, guard);
        return TKUI_ERROR_FORMAT;
    }
    if (node->state.kind == TKUI_CALENDAR_DATE_PICKER)
    {
        status =
            tkui_sdl_calendar_panel_create(window->native, (int)x, (int)y, &options, &candidate);
        if (status == TKUI_OK)
        {
            /* The previous popup is kept until the mapped frame is prepared and agreed. */
            status = tkui_sdl_calendar_panel_show(candidate);
        }
    }
    else
    {
        list_options.theme = options.theme;
        list_options.style = options.style;
        list_options.calendar = &state;
        list_options.datetime = &node->state.datetime;
        list_options.kind = node->state.kind;
        list_options.date = date;
        list_options.time = working_time;
        list_options.locale = options.locale;
        list_options.path = options.path;
        list_options.high_contrast = options.high_contrast;
        list_options.animate = options.animate;
        status = tkui_sdl_datetime_panel_create(
            window->native, (int)x, (int)y, &list_options, &list_candidate);
        if (status == TKUI_OK)
        {
            status = tkui_sdl_datetime_panel_show(list_candidate);
        }
    }
    if (status == TKUI_OK)
    {
        status = tkui_sdl_app_menu_cancel(app->state.menu_active);
    }
    if (status == TKUI_OK)
    {
        status = tkui_sdl_app_combo_popup_cancel(app);
    }
    if (status == TKUI_OK)
    {
        status = tkui_sdl_app_number_popup_cancel(app);
    }
    if (status == TKUI_OK)
    {
        status = tkui_sdl_app_picker_popup_cancel(app);
    }
    if (status == TKUI_OK)
    {
        app->picker_popup = candidate;
        app->picker_list_popup = list_candidate;
        app->picker_active = node;
        app->picker_anchor = node->state.layout_bounds;
        /* The new work session cancels the continuation of the old ACCEPT from the callback. */
        app->picker_serial = ++node->picker->input_serial;
        picker_anchor_open(node, 1);
    }
    else
    {
        tkui_sdl_calendar_panel_destroy(candidate);
        tkui_sdl_datetime_panel_destroy(list_candidate);
    }
    tkui_sdl_app_sdk_leave(app, guard);
    return status;
}

tkui_status tkui_sdl_app_picker_popup_frame(tkui_app *app, uint64_t now, uint64_t *deadline)
{
    tkui_widget *node = app->picker_active;
    tkui_sdl_calendar_panel *panel = app->picker_popup;
    tkui_sdl_datetime_panel *list_panel = app->picker_list_popup;
    const tkui_theme *theme;
    const tkui_style *style;
    int high_contrast, animate;
    if (!node || (!panel && !list_panel))
    {
        return TKUI_OK;
    }
    theme = panel ? &panel->theme : &list_panel->theme;
    style = panel ? &panel->style : &list_panel->style;
    high_contrast = panel ? panel->high_contrast : list_panel->high_contrast;
    animate = panel ? panel->animate : list_panel->animate;
    if (node->state.dead || !tkui_core_tree_enabled(&tkui_sdl_app_tree, node) ||
        !tkui_core_tree_visible(&tkui_sdl_app_tree, node, NULL, NULL) ||
        app->picker_serial != node->picker->input_serial ||
        memcmp(&app->picker_anchor, &node->state.layout_bounds, sizeof(app->picker_anchor)) ||
        memcmp(theme, &app->state.effective_theme, sizeof(*theme)) ||
        memcmp(style, &node->state.style, sizeof(*style)) ||
        high_contrast != app->state.high_contrast || animate != app->state.animate_controls)
    {
        return tkui_sdl_app_picker_popup_cancel(app);
    }
    return panel ? tkui_sdl_calendar_panel_frame(panel, now, deadline)
                 : tkui_sdl_datetime_panel_frame(list_panel, now, deadline);
}

/**
 * @brief Reads the actual focus of the window without changing the focus of the logical anchor.
 * @param window Borrowed live SDL window or NULL.
 * @return The one for the displayed window with keyboard focus, otherwise zero.
 */
static int picker_window_focused(tkui_sdl_window *window)
{
    int visible, focused;
    return window && tkui_sdl_window_input_state(window, &visible, &focused) == TKUI_SDL_OK &&
           visible && focused;
}

tkui_status tkui_sdl_app_picker_popup_event(tkui_app *app,
                                            const tkui_sdl_event *event,
                                            int *handled)
{
    tkui_widget *node = app->picker_active;
    tkui_sdl_calendar_panel *panel = app->picker_popup;
    tkui_sdl_datetime_panel *list_panel = app->picker_list_popup;
    tkui_sdl_window *native, *nested;
    tkui_window *window;
    tkui_status status;
    int is_calendar = panel != NULL;
    *handled = 0;
    if (!node || (!panel && !list_panel))
    {
        return TKUI_OK;
    }
    if (node->picker->input_serial != app->picker_serial)
    {
        return tkui_sdl_app_picker_popup_cancel(app);
    }
    window = (tkui_window *)tkui_core_tree_root(&tkui_sdl_app_tree, node);
    native = panel ? panel->native : list_panel->native;
    nested = list_panel && list_panel->combo ? list_panel->combo->native : NULL;
    if (event->window == window->native && event->type == TKUI_SDL_EVENT_FOCUS_LOST)
    {
        if (picker_window_focused(native) || picker_window_focused(nested))
        {
            /* Passing the keyboard to your popup preserves the logical focus anchor. */
            *handled = 1;
            return TKUI_OK;
        }
    }
    if (event->window == native || (nested && event->window == nested) ||
        (event->window == window->native && event->type == TKUI_SDL_EVENT_KEY_DOWN))
    {
        tkui_sdl_event local = *event;
        tkui_sdl_app_sdk_guard guard;
        unsigned actions;
        if (event->window == window->native)
        {
            /* The list itself will send a key to its child; the child pointer event saves the window. */
            local.window = native;
        }
        *handled = 1;
        tkui_sdl_app_dispatch_begin(app);
        guard = tkui_sdl_app_sdk_enter(app);
        status = panel ? tkui_sdl_calendar_panel_handle(panel, &local, &actions)
                       : tkui_sdl_datetime_panel_handle(list_panel, &local, &actions);
        tkui_sdl_app_sdk_leave(app, guard);
        if (status == TKUI_OK &&
            (actions & (is_calendar ? TKUI_CALENDAR_PANEL_ACCEPT : TKUI_DATETIME_PANEL_ACCEPT)))
        {
            /* The value is copied before commit: the callback can close or replace the entire popup. */
            tkui_date date = panel ? panel->state.date : list_panel->lists->date;
            tkui_time time = list_panel ? list_panel->lists->time : (tkui_time){ 0, 0 };
            int is_time = node->state.kind == TKUI_TIME_PICKER;
            status =
                tkui_sdl_app_picker_accept(node, is_time ? NULL : &date, is_time ? &time : NULL, 1);
        }
        else if (status == TKUI_OK && (actions & (is_calendar ? TKUI_CALENDAR_PANEL_CANCEL
                                                              : TKUI_DATETIME_PANEL_CANCEL)))
        {
            status = tkui_sdl_app_picker_popup_cancel(app);
            if (status == TKUI_OK && is_calendar && event->type == TKUI_SDL_EVENT_KEY_DOWN &&
                event->key == TKUI_SDL_KEY_TAB)
            {
                local.window = window->native;
                window->input.keyboard_active = 1;
                guard = tkui_sdl_app_sdk_enter(app);
                window->input_status = TKUI_OK;
                status = tkui_sdl_input_handle(&window->input, &local) == TKUI_SDL_OK
                             ? window->input_status
                             : TKUI_ERROR_PLATFORM;
                tkui_sdl_app_sdk_leave(app, guard);
            }
        }
        return tkui_sdl_app_dispatch_end(app, status);
    }
    if (event->type == TKUI_SDL_EVENT_SETTINGS_CHANGED ||
        (event->window && event->type == TKUI_SDL_EVENT_POINTER_DOWN) ||
        (event->window == window->native &&
         (event->type == TKUI_SDL_EVENT_CLOSE || event->type == TKUI_SDL_EVENT_HIDDEN ||
          event->type == TKUI_SDL_EVENT_RESIZED || event->type == TKUI_SDL_EVENT_SCALE_CHANGED ||
          event->type == TKUI_SDL_EVENT_FOCUS_LOST)))
    {
        *handled = event->type == TKUI_SDL_EVENT_POINTER_DOWN;
        return tkui_sdl_app_picker_popup_cancel(app);
    }
    return TKUI_OK;
}
