/** @file tkui_sdl_app_menu_popup.c @brief Public SDL MenuFlyout lifecycle and popup cancellation. */
#include "tkui_sdl_app_internal.h"
#include "tkui_sdl_app_tooltip_internal.h"
#include "tkui_sdl_app_number_internal.h"
#include "tkui_sdl_app_combo_internal.h"
#include "tkui_sdl_app_picker_internal.h"
#ifdef TACTIK_SDL_APP_TEXT
#include "tkui_sdl_app_menu_panel_internal.h"
#include "tkui_sdl_app_menu_bar_internal.h"
#include <tactik/core/tkui_events.h>
#include <tactik/core/tkui_menu_search.h>
#include <tactik/tkui_utf8.h>
#include <tactik/tkui_unicode.h>
#include <SDL3/SDL.h>
#endif
#include <limits.h>

#ifdef TACTIK_SDL_APP_TEXT
/**
 * @brief Closes child levels when selecting or modifying the geometry of the parent.
 * @param menu Live Menu UI thread model; not NULL.
 * @param panel Custom panel to be saved; not NULL.
 * @return OK or SDK error with remaining ownership.
 */
static tkui_status menu_popup_close_children(tkui_widget *menu, tkui_sdl_menu_panel *panel);
#endif

/**
 * @brief Checks the public Menu model before reading the unfolding state.
 * @param menu Borrowed handle of UI thread or NULL.
 * @return OK or ARGUMENT/THREAD/PLATFORM; the error is saved in the available app.
 */
static tkui_status menu_popup_check(const tkui_widget *menu)
{
    tkui_status status = tkui_sdl_app_widget_check((tkui_widget *)menu);
    if (status == TKUI_OK && menu->state.kind != TKUI_MENU_FLYOUT &&
        menu->state.kind != TKUI_MENU_BAR)
    {
        status = tkui_sdl_app_remember(menu->state.app, TKUI_ERROR_ARGUMENT);
    }
    return status;
}

/**
 * @brief Releases the SDK chain before removing the Menu model or window owner.
 * @param menu Borrowed Menu node of UI thread until collector or NULL; dead is allowed.
 * @return OK or SDK error; on failure does not remove the remaining ownership from the menu.
 */
tkui_status tkui_sdl_app_menu_cancel(tkui_widget *menu)
{
    tkui_status status = TKUI_OK;
    if (!menu)
    {
        return TKUI_OK;
    }
#ifdef TACTIK_SDL_APP_TEXT
    if (menu->menu_popup)
    {
        tkui_sdl_app_sdk_guard previous = tkui_sdl_app_sdk_enter(menu->state.app);
        status = tkui_sdl_menu_panel_destroy(menu->menu_popup);
        tkui_sdl_app_sdk_leave(menu->state.app, previous);
        if (status != TKUI_OK)
        {
            return status;
        }
        menu->menu_popup = NULL;
    }
    menu->menu_anchor = TKUI_WIDGET_ID_NONE;
    if (menu->menu_bar)
    {
        menu->menu_pressed = -1;
        menu->state.pressed = 0;
        tkui_window *window = (tkui_window *)tkui_core_tree_root(&tkui_sdl_app_tree, menu);
        if (window && window->canvas)
        {
            tkui_sdl_canvas_invalidate(window->canvas, &menu->state.layout_bounds);
        }
    }
#endif
    if (menu->state.app->state.menu_active == menu)
    {
        menu->state.app->state.menu_active = NULL;
    }
    return status;
}

/**
 * @brief Checks the inclusion of a node in the branch, keeping access to the closed nodes until the collector.
 * @param node Borrowed UI thread node or NULL.
 * @param root The borrowed root of the branch you are looking for; not NULL.
 * @return 1 for node/root or child, otherwise 0; no memory is allocated.
 */
static int menu_popup_in_branch(const tkui_widget *node, const tkui_widget *root)
{
    for (; node; node = node->state.parent)
    {
        if (node == root)
        {
            return 1;
        }
    }
    return 0;
}

/**
 * @brief Cancels the menu, tooltip, and popup fields before changing the anchor branch.
 * @param root The borrowed live or closing root of the UI thread; not NULL.
 * @return OK or SDK error; no external events are created.
 */
tkui_status tkui_sdl_app_menu_cancel_branch(tkui_widget *root)
{
#ifdef TACTIK_SDL_APP_TEXT
    tkui_status popup_status = tkui_sdl_app_tooltip_cancel_branch(root);
    if (popup_status == TKUI_OK)
    {
        popup_status = tkui_sdl_app_combo_popup_cancel_branch(root);
    }
    if (popup_status == TKUI_OK)
    {
        popup_status = tkui_sdl_app_number_popup_cancel_branch(root);
    }
    if (popup_status == TKUI_OK)
    {
        popup_status = tkui_sdl_app_picker_popup_cancel_branch(root);
    }
    if (popup_status != TKUI_OK)
    {
        return popup_status;
    }
#endif
    tkui_widget *menu = root->state.app->state.menu_active;
    if (menu_popup_in_branch(menu, root))
    {
        return tkui_sdl_app_menu_cancel(menu);
    }
#ifdef TACTIK_SDL_APP_TEXT
    if (menu)
    {
        const tkui_widget *anchor = (const tkui_widget *)tkui_core_tree_find(
            &tkui_sdl_app_tree, tkui_core_tree_root(&tkui_sdl_app_tree, menu), menu->menu_anchor);
        if (menu_popup_in_branch(anchor, root))
        {
            return tkui_sdl_app_menu_cancel(menu);
        }
    }
#endif
    return TKUI_OK;
}

/**
 * @brief Closes the public menu without executing a command, including the already closed model.
 * @param menu Live MenuFlyout UI thread; not NULL.
 * @return OK or argument/stream/SDK error; no-text configuration supports closed object.
 */
tkui_status tkui_menu_hide(tkui_widget *menu)
{
    tkui_status status = menu_popup_check(menu);
    if (status != TKUI_OK)
    {
        return status;
    }
    return tkui_sdl_app_remember(menu->state.app, tkui_sdl_app_menu_cancel(menu));
}

/**
 * @brief Reads the existence of a Menu-specific SDL popup string.
 * @param menu Live MenuFlyout UI thread or NULL to check for errors.
 * @return 1 for open string, otherwise 0; no-text configuration always returns 0 on success.
 */
int tkui_menu_is_open(const tkui_widget *menu)
{
    if (menu_popup_check(menu) != TKUI_OK)
    {
        return 0;
    }
    tkui_sdl_app_remember(menu->state.app, TKUI_OK);
#ifdef TACTIK_SDL_APP_TEXT
    return menu->menu_popup != NULL;
#else
    return 0;
#endif
}

#ifdef TACTIK_SDL_APP_TEXT
/**
 * @brief Converts the physical pixel offset to SDL units with range checking.
 * @param physical The end coordinate relative to the client owner; negative values are allowed.
 * @param pixels Positive physical size of the corresponding owner axis.
 * @param units The positive size of the same axis in SDL units.
 * @param result Required exit; saved on error.
 * @return 1 on success, 0 on incorrect range/size; rounds to the nearest integer.
 */
static int menu_popup_coordinate(double physical, int pixels, int units, int *result)
{
    double value;
    if (pixels <= 0 || units <= 0)
    {
        return 0;
    }
    value = physical * units / pixels;
    if (!(value >= INT_MIN && value <= INT_MAX))
    {
        return 0;
    }
    *result = (int)value;
    /* First safe cut, then rounding: ±0.5 does not put the edge of INT outside the range. */
    if (value >= 0 && value - *result >= 0.5 && *result < INT_MAX)
    {
        ++*result;
    }
    else if (value < 0 && *result - value >= 0.5 && *result > INT_MIN)
    {
        --*result;
    }
    return 1;
}

/**
 * @brief Prepares a new popup before replacing the previous active application chain.
 * @param menu Verified live model of MenuFlyout UI thread; not NULL.
 * @param anchor Checked visible available anchor of the same window; not NULL.
 * @param window Borrowed root owner under lifetime/SDK guard; not NULL.
 * @param x DIP shift relative to anchor at at=1, physical coordinate owner at at=2.
 * @param y DIP shift relative to anchor at at=1, physical coordinate owner at at=2.
 * @param at Zero opens under anchor, 1 uses DIP, 2 — physical point owner.
 * @param parent The ID of the root SUBMENU MenuBar or -1 for the normal root MenuFlyout.
 * @return OK or SDK/resources/geometry error; custom OOM preparation retains previous popup.
 */
static tkui_status menu_popup_open(
    tkui_widget *menu, tkui_widget *anchor, tkui_window *window, int x, int y, int at, int parent)
{
    tkui_app *app = menu->state.app;
    tkui_sdl_menu_panel *candidate = NULL;
    tkui_widget *previous;
    const char *path;
    tkui_core_rect bounds;
    double physical_x, physical_y;
    int native_x, native_y;
    tkui_status status = tkui_sdl_app_menu_prepare_owner(window);
    if (status != TKUI_OK || menu->state.dead || anchor->state.dead)
    {
        return status == TKUI_OK ? TKUI_ERROR_ARGUMENT : status;
    }
    if (!tkui_core_tree_visible(&tkui_sdl_app_tree, anchor, NULL, NULL) ||
        !tkui_core_tree_visible(&tkui_sdl_app_tree, menu->state.parent, NULL, NULL) ||
        !tkui_core_tree_enabled(&tkui_sdl_app_tree, anchor) ||
        !tkui_core_tree_enabled(&tkui_sdl_app_tree, menu))
    {
        return TKUI_OK;
    }
    previous = app->state.menu_active;
    bounds = anchor->state.layout_bounds;
    if (anchor == window)
    {
        bounds.left = bounds.top = 0;
        bounds.right = window->size.pixel_width;
        bounds.bottom = window->size.pixel_height;
    }
    physical_x = at ? bounds.left + x * (double)window->size.display_scale : bounds.left;
    physical_y = at ? bounds.top + y * (double)window->size.display_scale : bounds.bottom;
    if (at == 2)
    {
        /* Pointer is already translated from SDL units; re-DIP rounding is not required here. */
        physical_x = x;
        physical_y = y;
    }
    if (!menu_popup_coordinate(
            physical_x, window->size.pixel_width, window->size.width, &native_x) ||
        !menu_popup_coordinate(
            physical_y, window->size.pixel_height, window->size.height, &native_y))
    {
        return TKUI_ERROR_ARGUMENT;
    }
    path = SDL_GetEnvironmentVariable(SDL_GetEnvironment(), "TACTIK_SDL_FONT");
    status = tkui_sdl_menu_panel_create(&menu->state.menu,
                                        parent,
                                        window->native,
                                        native_x,
                                        native_y,
                                        &app->state.effective_theme,
                                        &menu->state.style,
                                        app->state.high_contrast,
                                        path && *path ? path : NULL,
                                        0,
                                        &candidate);
    if (status != TKUI_OK || !candidate)
    {
        return status;
    }
    candidate->selected = tkui_core_menu_next(&menu->state.menu, parent, -1, 1);
    candidate->paint.selected = candidate->selected;
    candidate->alignment = (tkui_text_alignment)menu->state.text_align;
    status =
        tkui_sdl_menu_panel_present(candidate, &menu->state.menu, path && *path ? path : NULL, 0);
    /* Mapping, scale, texts and framebuffer are prepared before any previous panel is removed. */
    if (status == TKUI_OK)
    {
        status = tkui_sdl_app_number_popup_cancel(app);
    }
    if (status == TKUI_OK)
    {
        status = tkui_sdl_app_combo_popup_cancel(app);
    }
    if (status == TKUI_OK)
    {
        status = tkui_sdl_app_picker_popup_cancel(app);
    }
    if (status == TKUI_OK)
    {
        status = tkui_sdl_app_menu_cancel(previous);
    }
    if (status != TKUI_OK)
    {
        tkui_sdl_menu_panel_destroy(candidate);
        if (previous && previous->menu_popup)
        {
            /* SDL could switch focus between siblings; returns the previous displayed panel. */
            tkui_sdl_menu_panel_show(previous->menu_popup);
        }
        return status;
    }
    menu->menu_popup = candidate;
    menu->menu_anchor = anchor->state.id;
    if (window->input.focused)
    {
        window->menu_restore_focus = window->input.focused;
    }
    app->state.menu_active = menu;
    if (menu->menu_bar)
    {
        menu->menu_current = parent;
        tkui_sdl_canvas_invalidate(window->canvas, &menu->state.layout_bounds);
    }
    return TKUI_OK;
}
#endif

/**
 * @brief Checks the target and performs a common public show under SDK/lifetime guard.
 * @param menu Live MenuFlyout or composed button when commands=1; not NULL, UI thread.
 * @param anchor Borrowing component of the same window, except MenuFlyout; not NULL.
 * @param x Horizontal client coordinate DIP at at=1, physical owner at at=2.
 * @param y Vertical client coordinate DIP at at=1, physical owner at at=2.
 * @param at Zero selects the bottom edge anchor, 1 — the DIP point, 2 — the physical point owner.
 * @param commands A non-zero value allows the internal model of the menu==anchor compound button.
 * @return OK or ARGUMENT/THREAD/UNSUPPORTED/SDK error; hidden/disabled target gives OK without showing.
 */
static tkui_status menu_popup_show(
    tkui_widget *menu, tkui_widget *anchor, int x, int y, int at, int commands)
{
    tkui_status status = commands ? tkui_sdl_app_button_check(menu) : menu_popup_check(menu);
    tkui_window *window;
    if (status != TKUI_OK)
    {
        return status;
    }
    if (commands && (menu != anchor || !tkui_sdl_app_button_menu_kind(menu->state.kind)))
    {
        return tkui_sdl_app_remember(menu->state.app, TKUI_ERROR_ARGUMENT);
    }
    if (!commands && menu->state.kind != TKUI_MENU_FLYOUT)
    {
        return tkui_sdl_app_remember(menu->state.app, TKUI_ERROR_ARGUMENT);
    }
    if (tkui_sdl_app_widget_check(anchor) != TKUI_OK || anchor->state.kind == TKUI_MENU_FLYOUT ||
        anchor->state.app != menu->state.app ||
        tkui_core_tree_root(&tkui_sdl_app_tree, anchor) !=
            tkui_core_tree_root(&tkui_sdl_app_tree, menu))
    {
        return tkui_sdl_app_remember(menu->state.app, TKUI_ERROR_ARGUMENT);
    }
    window = (tkui_window *)tkui_core_tree_root(&tkui_sdl_app_tree, anchor);
    if (window->state.update_depth)
    {
        return tkui_sdl_app_remember(menu->state.app, TKUI_ERROR_ARGUMENT);
    }
    if (!tkui_core_tree_visible(&tkui_sdl_app_tree, anchor, NULL, NULL) ||
        !tkui_core_tree_visible(&tkui_sdl_app_tree, menu->state.parent, NULL, NULL) ||
        !tkui_core_tree_enabled(&tkui_sdl_app_tree, anchor) ||
        !tkui_core_tree_enabled(&tkui_sdl_app_tree, menu))
    {
        return tkui_sdl_app_remember(menu->state.app, TKUI_OK);
    }
    if (menu->state.menu.first_root < 0)
    {
        return tkui_sdl_app_remember(menu->state.app,
                                     tkui_sdl_app_menu_cancel(menu->state.app->state.menu_active));
    }
#ifdef TACTIK_SDL_APP_TEXT
    {
        tkui_app *app = menu->state.app;
        tkui_sdl_app_sdk_guard previous;
        tkui_sdl_app_dispatch_begin(app);
        previous = tkui_sdl_app_sdk_enter(app);
        status = menu_popup_open(menu, anchor, window, x, y, at, -1);
        tkui_sdl_app_sdk_leave(app, previous);
        return tkui_sdl_app_dispatch_end(app, status);
    }
#else
    (void)x;
    (void)y;
    (void)at;
    return tkui_sdl_app_remember(menu->state.app, TKUI_ERROR_UNSUPPORTED);
#endif
}

/**
 * @brief Displays MenuFlyout under a component of the same logical window.
 * @param menu Live MenuFlyout UI thread; not NULL.
 * @param anchor A live component of the same window, except MenuFlyout; not NULL.
 * @return OK or validation/SDK/resource error; hidden or disabled target does not open menu.
 */
tkui_status tkui_menu_show(tkui_widget *menu, tkui_widget *anchor)
{
    return menu_popup_show(menu, anchor, 0, 0, 0, 0);
}

/**
 * @brief Displays MenuFlyout at the client anchor point without global desktop coordinates.
 * @param menu Live MenuFlyout UI thread; not NULL.
 * @param anchor A live component of the same window, except MenuFlyout; not NULL.
 * @param x The horizontal DIP coordinate relative to the anchor, a negative value is allowed.
 * @param y Vertical DIP coordinate relative to anchor, negative value allowed.
 * @return OK or validation/SDK/resource error; coordinate overflow rejected until popup created.
 */
tkui_status tkui_menu_show_at(tkui_widget *menu, tkui_widget *anchor, int x, int y)
{
    return menu_popup_show(menu, anchor, x, y, 1, 0);
}

/**
 * @brief Opens MenuFlyout or the custom commands of the composed button by the common presenter.
 * @param widget Live UI thread button; not NULL, custom commands are available to composite views.
 * @return OK or check/resource/SDK error; normal button without Menu gives ARGUMENT.
 * @note Empty/hidden/disabled menu uses the same rules as tkui_menu_show.
 */
tkui_status tkui_button_show_menu(tkui_widget *widget)
{
    tkui_widget *menu;
    tkui_status status = tkui_sdl_app_button_check(widget);
    if (status != TKUI_OK)
    {
        return status;
    }
    menu = tkui_button_get_menu(widget);
    if (!menu)
    {
        return menu_popup_show(widget, widget, 0, 0, 0, 1);
    }
    return tkui_menu_show(menu, widget);
}

#ifdef TACTIK_SDL_APP_TEXT
/**
 * @brief Advances the transitions of visible lines and schedules frames until they are complete.
 * @param app Live UI thread application; not NULL.
 * @param panel A live panel with its own string channels; not NULL.
 * @param now Absolute monotonous milliseconds; channel uses the lower 32 bits.
 * @param deadline Minimum absolute time or NULL to update after input.
 * @return Returns nothing; reduced motion/HC immediately ends channels without timers.
 */
static void menu_popup_motion(tkui_app *app,
                              tkui_sdl_menu_panel *panel,
                              uint64_t now,
                              uint64_t *deadline)
{
    int index, active = 0, dirty = 0;
    uint32_t remaining = 15;
    for (index = panel->view->first; index < panel->view->end; ++index)
    {
        tkui_sdl_menu_row *row = &panel->view->rows[index];
        tkui_motion_channel *channels[] = { &row->hover_motion, &row->press_motion };
        int targets[] = { row->enabled && row->id == panel->hovered ? 255 : 0,
                          row->enabled && row->id == panel->pressed ? 255 : 0 };
        uint32_t durations[] = { TKUI_HOVER_DURATION_MS, TKUI_PRESS_DURATION_MS };
        int channel;
        for (channel = 0; channel < 2; ++channel)
        {
            tkui_motion_channel *motion = channels[channel];
            dirty |= motion->duration != 0 || motion->target != targets[channel];
            if (!app->state.animate_controls || app->state.high_contrast)
            {
                motion->from = motion->target = targets[channel];
                motion->duration = 0;
            }
            else if (tkui_motion_retarget(
                         motion, targets[channel], durations[channel], (uint32_t)now))
            {
                uint32_t rest = motion->duration - ((uint32_t)now - motion->started);
                if (rest < remaining)
                {
                    remaining = rest;
                }
                active = 1;
            }
        }
    }
    if (dirty)
    {
        tkui_sdl_canvas_invalidate(panel->canvas, NULL);
    }
    if (active && deadline)
    {
        uint64_t next = now > UINT64_MAX - remaining ? UINT64_MAX : now + remaining;
        if (next < *deadline)
        {
            *deadline = next;
        }
    }
}
#endif

/**
 * @brief Draws the active chain before waiting and negotiates the deferred DPI change.
 * @param app Borrowed UI thread application under SDK guard; not NULL.
 * @param now Absolute monotonous milliseconds SDL.
 * @param deadline Minimum absolute term or NULL; does not change at rest.
 * @return OK or renderer/SDK error; repeated DPI change during reconciliation closes the menu.
 */
tkui_status tkui_sdl_app_menu_frame(tkui_app *app, uint64_t now, uint64_t *deadline)
{
#ifdef TACTIK_SDL_APP_TEXT
    tkui_widget *menu = app->state.menu_active;
    tkui_sdl_menu_panel *panel;
    if (!menu)
    {
        return TKUI_OK;
    }
    if (menu->state.dead)
    {
        return tkui_sdl_app_menu_cancel(menu);
    }
    for (panel = menu->menu_popup; panel; panel = panel->next)
    {
        tkui_status status;
        menu_popup_motion(app, panel, now, deadline);
        status = tkui_sdl_menu_panel_render(panel, (uint32_t)now);
        if (status == TKUI_ERROR_FORMAT)
        {
            const char *path = SDL_GetEnvironmentVariable(SDL_GetEnvironment(), "TACTIK_SDL_FONT");
            /* Some compositors report output scale after the first mapping is complete. */
            status = tkui_sdl_menu_panel_present(
                panel, &menu->state.menu, path && *path ? path : NULL, 0);
            if (status == TKUI_OK)
            {
                /* The child level binding is related to the previous physical geometry. */
                status = menu_popup_close_children(menu, panel);
            }
        }
        if (status == TKUI_ERROR_FORMAT)
        {
            return tkui_sdl_app_menu_cancel(menu);
        }
        if (status != TKUI_OK)
        {
            return status;
        }
    }
#else
    (void)app;
    (void)now;
    (void)deadline;
#endif
    return TKUI_OK;
}

/**
 * @brief Uses the router geometry for contextual hit, including containers and spacers.
 * @param node Borrowed node of the UI thread live tree; not NULL.
 * @param state Mandatory output of hit snapshot; not held.
 * @param context Borrowing tkui_sdl_input from the corresponding window; not NULL.
 * @return It does not return anything; it does not invoke any user events or change the tree.
 */
static void menu_context_hit_read(const void *node, tkui_core_hit_state *state, void *context)
{
    tkui_sdl_input *input = (tkui_sdl_input *)context;
    const tkui_widget *widget = (const tkui_widget *)node;
    tkui_sdl_input_target target;
    input->read((void *)node, &target, input->context);
    *state = target.hit;
    state->target = widget->state.kind != TKUI_MENU_FLYOUT && widget->state.layout_placed;
}

/**
 * @brief Opens the context menu by pointer/Menu/Shift+F10.
 * @param app Borrowed UI thread application without active menu; not NULL.
 * @param event Borrowing snapshot of shared SDL queue; not NULL.
 * @param handled Required output 1 only if context binding is found.
 * @return OK or show error; the event without available binding is left to the main router.
 */
static tkui_status menu_context_event(tkui_app *app, const tkui_sdl_event *event, int *handled)
{
    tkui_widget *window, *anchor;
    int pointer =
        event->type == TKUI_SDL_EVENT_POINTER_DOWN && event->button == TKUI_SDL_BUTTON_RIGHT;
    int keyboard = event->type == TKUI_SDL_EVENT_KEY_DOWN &&
                   (event->key == TKUI_SDL_KEY_MENU ||
                    (event->key == TKUI_SDL_KEY_F10 && (event->modifiers & TKUI_SDL_MOD_SHIFT)));
    int32_t x = 0, y = 0;
    if ((!pointer && !keyboard) || event->repeat || !event->window)
    {
        return TKUI_OK;
    }
    for (window = app->state.windows; window; window = window->state.next_window)
    {
        if (window->state.dead || window->native != event->window)
        {
            continue;
        }
        if (!window->state.visible || !tkui_core_tree_enabled(&tkui_sdl_app_tree, window))
        {
            return TKUI_OK;
        }
        if (pointer)
        {
            if (!tkui_core_point_to_pixels(event->x,
                                           event->y,
                                           window->size.width,
                                           window->size.height,
                                           window->size.pixel_width,
                                           window->size.pixel_height,
                                           &x,
                                           &y))
            {
                return TKUI_ERROR_ARGUMENT;
            }
            anchor = (tkui_widget *)tkui_core_hit_find(
                &tkui_sdl_app_tree, window, x, y, menu_context_hit_read, &window->input);
        }
        else
        {
            if (!window->input.keyboard_active)
            {
                return TKUI_OK;
            }
            anchor = (tkui_widget *)tkui_core_tree_find(
                &tkui_sdl_app_tree, window, window->input.focused);
            if (!anchor)
            {
                anchor = window;
            }
        }
        for (; anchor; anchor = anchor->state.parent)
        {
            tkui_widget *menu = tkui_get_context_menu(anchor);
            if (menu)
            {
                *handled = 1;
                return menu_popup_show(menu, anchor, x, y, pointer ? 2 : 0, 0);
            }
        }
        return TKUI_OK;
    }
    return TKUI_OK;
}

#ifdef TACTIK_SDL_APP_TEXT
/**
 * @brief Releases child levels until the parent selection is changed without deleting the parent itself.
 * @param menu Live Menu UI thread model; not NULL.
 * @param panel The live retained level of the chain; not NULL.
 * @return OK or SDK error; if error, the ownership of the remaining levels is retained.
 */
static tkui_status menu_popup_close_children(tkui_widget *menu, tkui_sdl_menu_panel *panel)
{
    tkui_sdl_app_sdk_guard previous = tkui_sdl_app_sdk_enter(menu->state.app);
    tkui_status status = tkui_sdl_menu_panel_destroy(panel->next);
    tkui_sdl_app_sdk_leave(menu->state.app, previous);
    if (status == TKUI_OK)
    {
        panel->next = NULL;
        panel->paint.opened = -1;
        tkui_sdl_canvas_invalidate(panel->canvas, NULL);
    }
    return status;
}

/**
 * @brief Changes the keyboard selection and displays the string in the existing viewport without allocations.
 * @param panel Live UI thread panel; not NULL, captions are already prepared.
 * @param item The available ID of the given level or -1 to deselect.
 * @return OK or geometry/SDK error; if failed, the previous selection is retained.
 */
static tkui_status menu_popup_select(tkui_sdl_menu_panel *panel, int item)
{
    int index, top = panel->view->top;
    tkui_status status;
    for (index = 0; index < panel->view->count; ++index)
    {
        const tkui_sdl_menu_row *row = &panel->view->rows[index];
        if (row->id == item &&
            !tkui_core_menu_reveal_row(&panel->view->metrics, row->kind, row->offset, top, &top))
        {
            return TKUI_ERROR_FORMAT;
        }
    }
    status = tkui_sdl_menu_view_arrange(
        panel->view, panel->size.pixel_width, panel->size.pixel_height, top, panel->alignment);
    if (status != TKUI_OK)
    {
        return status;
    }
    panel->selected = panel->paint.selected = item;
    return tkui_sdl_canvas_invalidate(panel->canvas, NULL) == TKUI_SDL_OK ? TKUI_OK
                                                                          : TKUI_ERROR_PLATFORM;
}

/**
 * @brief Runs an independent payload after the popup is closed and before the tree is released.
 * @param menu Active MenuFlyout/MenuBar or composed button; not NULL, UI thread.
 * @param item The ID of the available command; SUBMENU is skipped without an event.
 * @return OK or error in preparation/closing; OOM saves popup and CHECK/RADIO checks.
 */
static tkui_status menu_popup_command(tkui_widget *menu, int item)
{
    tkui_app *app = menu->state.app;
    tkui_binding *binding = menu->state.binding;
    tkui_menu_command command = { 0 };
    char *text = NULL;
    int commands = tkui_sdl_app_button_menu_kind(menu->state.kind);
    tkui_status status;
    if (!tkui_core_menu_selectable(&menu->state.menu, item) ||
        tkui_core_menu_node_at(&menu->state.menu, item)->item.kind == TKUI_MENU_SUBMENU)
    {
        return TKUI_OK;
    }
    status = tkui_core_menu_command_prepare(&menu->state.menu, item, &command);
    if (status != TKUI_OK)
    {
        return status;
    }
    if (!commands && binding && binding->handler_utf8 && command.text)
    {
        size_t bytes = tkui_wide_to_utf8(command.text, NULL, 0);
        text = (char *)tkui_alloc(bytes);
        if (!text)
        {
            tkui_core_menu_command_dispose(&command);
            return TKUI_ERROR_MEMORY;
        }
        tkui_wide_to_utf8(command.text, text, bytes);
    }
    /* SDK closure does not invoke a user callback; binding is retained until dispatch_end. */
    tkui_sdl_app_dispatch_begin(app);
    status = tkui_sdl_app_menu_cancel(menu);
    if (status == TKUI_OK)
    {
        status = tkui_core_menu_command_apply(&menu->state.menu, item);
    }
    if (status == TKUI_OK && menu->menu_bar &&
        tkui_core_menu_node_at(&menu->state.menu, item)->parent == -1)
    {
        menu->menu_current = item;
    }
    if (status == TKUI_OK && binding)
    {
        if (binding->handler_utf8)
        {
            tkui_event_utf8 event = { 0 };
            event.type = TKUI_MENU;
            event.source = menu;
            event.value = command.command_id;
            event.index = commands ? -1 : command.item_id;
            event.data = commands ? NULL : command.data;
            event.text = commands ? NULL : text;
            tkui_events_dispatch_utf8(&app->state.dispatch_depth, binding, &event);
        }
        else
        {
            tkui_event event = { 0 };
            event.type = TKUI_MENU;
            event.source = menu;
            event.value = command.command_id;
            event.index = commands ? -1 : command.item_id;
            event.data = commands ? NULL : command.data;
            event.text = commands ? NULL : command.text;
            tkui_events_dispatch(&app->state.dispatch_depth, binding, &event);
        }
    }
    tkui_free(text);
    tkui_core_menu_command_dispose(&command);
    return tkui_sdl_app_dispatch_end(app, status);
}

/**
 * @brief Opens the root SUBMENU under the header or sends the root MENU payload after preparation.
 * @param menu Live MenuBar UI thread under lifetime guard; not NULL.
 * @param id The permanent ID of the available root.
 * @return OK or error; callback is allowed to delete menu, so after source it is not read.
 */
tkui_status tkui_sdl_app_menu_bar_activate(tkui_widget *menu, int id)
{
    tkui_window *window = (tkui_window *)tkui_core_tree_root(&tkui_sdl_app_tree, menu);
    tkui_sdl_app_sdk_guard previous;
    tkui_status status;
    int index;
    if (!menu->menu_bar || !window || menu->state.dead || window->state.update_depth ||
        !menu->state.layout_placed ||
        !tkui_core_tree_visible(&tkui_sdl_app_tree, menu, NULL, NULL) ||
        !tkui_core_tree_enabled(&tkui_sdl_app_tree, menu) ||
        !tkui_core_menu_selectable(&menu->state.menu, id) ||
        tkui_core_menu_node_at(&menu->state.menu, id)->parent != -1)
    {
        return TKUI_OK;
    }
    if (tkui_core_menu_node_at(&menu->state.menu, id)->item.kind != TKUI_MENU_SUBMENU)
    {
        return menu_popup_command(menu, id);
    }
    if (tkui_core_menu_node_at(&menu->state.menu, id)->first_child < 0)
    {
        status = tkui_sdl_app_menu_cancel(menu);
        if (status == TKUI_OK)
        {
            menu->menu_current = id;
        }
        return status;
    }
    for (index = 0; index < menu->menu_bar->count; ++index)
    {
        if (menu->menu_bar->items[index].id == id)
        {
            tkui_core_rect row;
            if (!tkui_core_menu_bar_project_item(&menu->state.layout_bounds,
                                                 menu->menu_bar->items[index].left,
                                                 menu->menu_bar->items[index].right,
                                                 &row))
            {
                return TKUI_ERROR_FORMAT;
            }
            previous = tkui_sdl_app_sdk_enter(menu->state.app);
            status = menu_popup_open(menu, menu, window, row.left, row.bottom, 2, id);
            tkui_sdl_app_sdk_leave(menu->state.app, previous);
            return status;
        }
    }
    return TKUI_ERROR_ARGUMENT;
}

/**
 * @brief Cyclically changes the open root header without executing direct commands from navigation.
 * @param menu Live MenuBar UI thread with current root; not NULL.
 * @param direction 1 forward or -1 back.
 * @return OK or error popup; with OOM the previously unfolded level and its header are retained.
 */
tkui_status tkui_sdl_app_menu_bar_step(tkui_widget *menu, int direction)
{
    int next = tkui_core_menu_next(&menu->state.menu, -1, menu->menu_current, direction);
    if (next < 0)
    {
        return TKUI_OK;
    }
    if (tkui_core_menu_node_at(&menu->state.menu, next)->item.kind == TKUI_MENU_SUBMENU)
    {
        return tkui_sdl_app_menu_bar_activate(menu, next);
    }
    {
        tkui_status status = tkui_sdl_app_menu_cancel(menu);
        if (status == TKUI_OK)
        {
            menu->menu_current = next;
        }
        return status;
    }
}

/**
 * @brief Prepares the submenu before replacing the child string with coordinates relative to the parent popup.
 * @param menu Live active Menu UI thread model; not NULL.
 * @param panel The borrowed parent level of the chain; not NULL.
 * @return OK or resource/SDK error; OOM retains previous child levels and selection.
 */
static tkui_status menu_popup_submenu(tkui_widget *menu, tkui_sdl_menu_panel *panel)
{
    tkui_sdl_menu_panel *candidate = NULL;
    tkui_sdl_app_sdk_guard previous;
    tkui_status status = TKUI_OK;
    int index, x = 0, y = 0, found = 0;
    const char *path;
    if (!tkui_core_menu_selectable(&menu->state.menu, panel->selected) ||
        tkui_core_menu_node_at(&menu->state.menu, panel->selected)->item.kind !=
            TKUI_MENU_SUBMENU ||
        (panel->next && panel->next->parent_item == panel->selected))
    {
        return TKUI_OK;
    }
    for (index = 0; index < panel->view->count; ++index)
    {
        const tkui_sdl_menu_row *row = &panel->view->rows[index];
        if (row->id == panel->selected)
        {
            tkui_core_rect bounds;
            if (!tkui_core_menu_project_row(
                    &panel->view->metrics, row->kind, row->offset, panel->view->top, &bounds) ||
                !menu_popup_coordinate(
                    bounds.right, panel->size.pixel_width, panel->size.width, &x) ||
                !menu_popup_coordinate(
                    bounds.top, panel->size.pixel_height, panel->size.height, &y))
            {
                return TKUI_ERROR_FORMAT;
            }
            found = 1;
            break;
        }
    }
    if (!found)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    previous = tkui_sdl_app_sdk_enter(menu->state.app);
    path = SDL_GetEnvironmentVariable(SDL_GetEnvironment(), "TACTIK_SDL_FONT");
    status = tkui_sdl_menu_panel_create(&menu->state.menu,
                                        panel->selected,
                                        panel->native,
                                        x,
                                        y,
                                        &panel->theme,
                                        &panel->style,
                                        panel->paint.high_contrast,
                                        path && *path ? path : NULL,
                                        0,
                                        &candidate);
    if (status == TKUI_OK && candidate)
    {
        candidate->alignment = panel->alignment;
        status = menu_popup_select(candidate,
                                   tkui_core_menu_next(&menu->state.menu, panel->selected, -1, 1));
        if (status == TKUI_OK)
        {
            status = tkui_sdl_menu_panel_present(
                candidate, &menu->state.menu, path && *path ? path : NULL, 0);
        }
        if (status == TKUI_OK)
        {
            status = menu_popup_close_children(menu, panel);
        }
        if (status == TKUI_OK)
        {
            panel->next = candidate;
            panel->paint.opened = panel->selected;
            tkui_sdl_canvas_invalidate(panel->canvas, NULL);
        }
        else
        {
            tkui_sdl_menu_panel_destroy(candidate);
        }
    }
    tkui_sdl_app_sdk_leave(menu->state.app, previous);
    return status;
}

/**
 * @brief Returns the keyboard to the parent level, closing the root menu with Escape.
 * @param menu Live active Menu UI thread model; not NULL.
 * @param panel The current level to close; not NULL.
 * @param escape A non-zero value also closes the root level.
 * @return OK or SDK error; Left root level does not change anything.
 */
static tkui_status menu_popup_back(tkui_widget *menu, tkui_sdl_menu_panel *panel, int escape)
{
    tkui_sdl_menu_panel *parent;
    if (panel == menu->menu_popup)
    {
        return escape ? (menu->menu_bar ? tkui_sdl_app_menu_bar_leave(menu)
                                        : tkui_sdl_app_menu_cancel(menu))
                      : TKUI_OK;
    }
    for (parent = menu->menu_popup; parent; parent = parent->next)
    {
        if (parent->next == panel)
        {
            tkui_status status = menu_popup_close_children(menu, parent);
            if (status == TKUI_OK)
            {
                tkui_sdl_app_sdk_guard previous = tkui_sdl_app_sdk_enter(menu->state.app);
                status = tkui_sdl_menu_panel_show(parent);
                tkui_sdl_app_sdk_leave(menu->state.app, previous);
            }
            return status;
        }
    }
    return TKUI_ERROR_ARGUMENT;
}

/**
 * @brief Handles navigation and general Unicode search, absorbing keys up to the router owner.
 * @param menu Live active Menu UI thread model; not NULL.
 * @param panel The current level of the chain; not NULL.
 * @param event Borrowed KEY_DOWN event; not NULL.
 * @return OK or error of choice/command; repeat allowed only for move.
 */
static tkui_status menu_popup_key(tkui_widget *menu,
                                  tkui_sdl_menu_panel *panel,
                                  const tkui_sdl_event *event)
{
    int direction = 0, current = panel->selected;
    /* The keyboard releases the pointer hold immediately; color channels will end with a common frame. */
    panel->hovered = panel->pressed = -1;
    switch (event->key)
    {
        case TKUI_SDL_KEY_ESCAPE:
            return event->repeat ? TKUI_OK : menu_popup_back(menu, panel, 1);
        case TKUI_SDL_KEY_LEFT:
            if (menu->menu_bar && panel == menu->menu_popup)
            {
                return tkui_sdl_app_menu_bar_step(menu, -1);
            }
            return event->repeat ? TKUI_OK : menu_popup_back(menu, panel, 0);
        case TKUI_SDL_KEY_RIGHT:
            if (menu->menu_bar &&
                (!tkui_core_menu_selectable(&menu->state.menu, panel->selected) ||
                 tkui_core_menu_node_at(&menu->state.menu, panel->selected)->item.kind !=
                     TKUI_MENU_SUBMENU))
            {
                return tkui_sdl_app_menu_bar_step(menu, 1);
            }
            return event->repeat ? TKUI_OK : menu_popup_submenu(menu, panel);
        case TKUI_SDL_KEY_UP:
            direction = -1;
            break;
        case TKUI_SDL_KEY_DOWN:
            direction = 1;
            break;
        case TKUI_SDL_KEY_HOME:
            current = -1;
            direction = 1;
            break;
        case TKUI_SDL_KEY_END:
            current = -1;
            direction = -1;
            break;
        case TKUI_SDL_KEY_ENTER:
        case ' ':
            if (event->repeat || !tkui_core_menu_selectable(&menu->state.menu, panel->selected))
            {
                return TKUI_OK;
            }
            return tkui_core_menu_node_at(&menu->state.menu, panel->selected)->item.kind ==
                           TKUI_MENU_SUBMENU
                       ? menu_popup_submenu(menu, panel)
                       : menu_popup_command(menu, panel->selected);
        default:
        {
            int matches, id;
            tkui_status status;
            if (event->modifiers & (TKUI_SDL_MOD_CONTROL | TKUI_SDL_MOD_SUPER))
            {
                return TKUI_OK;
            }
            id = tkui_core_menu_find_character(
                &menu->state.menu, panel->parent_item, panel->selected, event->key, &matches);
            if (id < 0)
            {
                return TKUI_OK;
            }
            status = menu_popup_close_children(menu, panel);
            if (status == TKUI_OK)
            {
                status = menu_popup_select(panel, id);
            }
            if (status != TKUI_OK || matches != 1 || event->repeat)
            {
                return status;
            }
            return tkui_core_menu_node_at(&menu->state.menu, id)->item.kind == TKUI_MENU_SUBMENU
                       ? menu_popup_submenu(menu, panel)
                       : menu_popup_command(menu, id);
        }
    }
    current = tkui_core_menu_next(&menu->state.menu, panel->parent_item, current, direction);
    if (current != panel->selected)
    {
        tkui_status status = menu_popup_close_children(menu, panel);
        if (status != TKUI_OK)
        {
            return status;
        }
    }
    return menu_popup_select(panel, current);
}

/**
 * @brief Looks for an available visible string based on pixel density and scroll.
 * @param panel Live prepared UI thread panel; not NULL.
 * @param event Borrowed pointer event with local SDL coordinates; not NULL.
 * @return ID enabled string or -1 for viewport, on frame/disabled/separator/NaN.
 */
static int menu_popup_hit(const tkui_sdl_menu_panel *panel, const tkui_sdl_event *event)
{
    const tkui_menu_metrics *metrics = &panel->view->metrics;
    double x = (double)event->x * panel->size.pixel_width / panel->size.width;
    double y = (double)event->y * panel->size.pixel_height / panel->size.height;
    int index;
    if (!(x >= metrics->inset && x < metrics->width - metrics->inset && y >= metrics->inset &&
          y < metrics->height - metrics->inset))
    {
        return -1;
    }
    for (index = panel->view->first; index < panel->view->end; ++index)
    {
        const tkui_sdl_menu_row *row = &panel->view->rows[index];
        tkui_core_rect bounds;
        if (row->enabled && row->kind != TKUI_MENU_SEPARATOR &&
            tkui_core_menu_project_row(
                metrics, row->kind, row->offset, panel->view->top, &bounds) &&
            y >= bounds.top && y < bounds.bottom)
        {
            return row->id;
        }
    }
    return -1;
}

/**
 * @brief Scrolls snapshot three lines per wheel step with saturation and closing children.
 * @param menu Live active Menu UI thread model; not NULL.
 * @param panel Live wheel receiver panel; not NULL.
 * @param delta The number of steps up; NaN is ignored, large values are saturated.
 * @return OK or SDK/layout error; captions of the same size do not allocate memory.
 */
static tkui_status menu_popup_scroll(tkui_widget *menu, tkui_sdl_menu_panel *panel, float delta)
{
    double position;
    int top;
    tkui_status status;
    if (!(delta > 0 || delta < 0))
    {
        return TKUI_OK;
    }
    position = panel->view->top - (double)delta * panel->view->metrics.row_height * 3;
    top = position <= 0 ? 0 : position >= INT_MAX ? INT_MAX : (int)position;
    status = menu_popup_close_children(menu, panel);
    if (status != TKUI_OK)
    {
        return status;
    }
    status = tkui_sdl_menu_view_arrange(
        panel->view, panel->size.pixel_width, panel->size.pixel_height, top, panel->alignment);
    if (status == TKUI_OK)
    {
        panel->hovered = panel->pressed = panel->selected = panel->paint.selected = -1;
        tkui_sdl_canvas_invalidate(panel->canvas, NULL);
    }
    return status;
}

/**
 * @brief Handles pointer selection, submenu opening and pair execution of commands.
 * @param menu Live active Menu UI thread model; not NULL.
 * @param panel Live event recipient dashboard; not NULL.
 * @param event Borrowed semantic pointer/wheel snapshot; not NULL.
 * @return OK or popup/command error; right/middle button does not execute command.
 */
static tkui_status menu_popup_pointer(tkui_widget *menu,
                                      tkui_sdl_menu_panel *panel,
                                      const tkui_sdl_event *event)
{
    int hit, pressed;
    tkui_status status;
    if (event->type == TKUI_SDL_EVENT_WHEEL)
    {
        return menu_popup_scroll(menu, panel, event->delta_y);
    }
    if (event->type == TKUI_SDL_EVENT_POINTER_LEAVE)
    {
        panel->hovered = panel->pressed = -1;
        tkui_sdl_canvas_invalidate(panel->canvas, NULL);
        return TKUI_OK;
    }
    if ((event->type == TKUI_SDL_EVENT_POINTER_DOWN || event->type == TKUI_SDL_EVENT_POINTER_UP) &&
        event->button != TKUI_SDL_BUTTON_LEFT)
    {
        return TKUI_OK;
    }
    hit = menu_popup_hit(panel, event);
    pressed = panel->pressed;
    if (panel->selected != hit)
    {
        status = menu_popup_close_children(menu, panel);
        if (status != TKUI_OK)
        {
            return status;
        }
        panel->pressed = -1;
    }
    panel->hovered = panel->selected = panel->paint.selected = hit;
    tkui_sdl_canvas_invalidate(panel->canvas, NULL);
    if (event->type == TKUI_SDL_EVENT_POINTER_UP)
    {
        panel->pressed = -1;
        return hit >= 0 && hit == pressed ? menu_popup_command(menu, hit) : TKUI_OK;
    }
    if (event->type == TKUI_SDL_EVENT_POINTER_DOWN)
    {
        tkui_sdl_menu_panel *other;
        /* Only one panel has a click; dropping in another window does not create a command. */
        for (other = menu->menu_popup; other; other = other->next)
        {
            other->pressed = -1;
        }
        panel->pressed = hit;
    }
    return hit < 0 ? TKUI_OK : menu_popup_submenu(menu, panel);
}
#endif

/**
 * @brief Routes popup/cancel, keyboard selection and opening of attached context.
 * @param app Borrowed UI thread application; not NULL.
 * @param event Borrowing snapshot of shared SDL queue; not NULL.
 * @param handled A mandatory event absorption output.
 * @return OK or canvas/close/command error; command preparation error saves menu.
 */
tkui_status tkui_sdl_app_menu_event(tkui_app *app, const tkui_sdl_event *event, int *handled)
{
    *handled = 0;
#ifdef TACTIK_SDL_APP_TEXT
    if (app->state.menu_active)
    {
        tkui_widget *menu = app->state.menu_active;
        tkui_sdl_menu_panel *panel;
        tkui_window *window = (tkui_window *)tkui_core_tree_root(&tkui_sdl_app_tree, menu);
        if (menu->menu_bar && event->window == window->native &&
            (event->type == TKUI_SDL_EVENT_POINTER_MOVE ||
             event->type == TKUI_SDL_EVENT_POINTER_DOWN ||
             event->type == TKUI_SDL_EVENT_POINTER_UP))
        {
            tkui_status status = tkui_sdl_app_menu_bar_pointer(menu, event, handled);
            if (status != TKUI_OK || *handled)
            {
                return status;
            }
        }
        for (panel = menu->menu_popup; panel; panel = panel->next)
        {
            if (panel->native == event->window)
            {
                tkui_sdl_status status;
                *handled = 1;
                if (event->type == TKUI_SDL_EVENT_CLOSE || event->type == TKUI_SDL_EVENT_HIDDEN ||
                    (event->type == TKUI_SDL_EVENT_KEY_DOWN &&
                     (event->key == TKUI_SDL_KEY_TAB || event->key == TKUI_SDL_KEY_MENU ||
                      event->key == TKUI_SDL_KEY_ALT || event->key == TKUI_SDL_KEY_F10)))
                {
                    if (menu->menu_bar && event->type == TKUI_SDL_EVENT_KEY_DOWN &&
                        (event->key == TKUI_SDL_KEY_ALT || event->key == TKUI_SDL_KEY_F10))
                    {
                        return tkui_sdl_app_menu_bar_leave(menu);
                    }
                    return tkui_sdl_app_menu_cancel(menu);
                }
                if (event->type == TKUI_SDL_EVENT_KEY_DOWN)
                {
                    while (panel->next)
                    {
                        panel = panel->next;
                    }
                    return menu_popup_key(menu, panel, event);
                }
                if (event->type == TKUI_SDL_EVENT_POINTER_MOVE ||
                    event->type == TKUI_SDL_EVENT_POINTER_DOWN ||
                    event->type == TKUI_SDL_EVENT_POINTER_UP ||
                    event->type == TKUI_SDL_EVENT_POINTER_LEAVE ||
                    event->type == TKUI_SDL_EVENT_WHEEL)
                {
                    tkui_status pointer_status;
                    tkui_sdl_app_dispatch_begin(app);
                    pointer_status = menu_popup_pointer(menu, panel, event);
                    if (!menu->state.dead)
                    {
                        /* The callback may have closed or replaced the chain; the previous panel is no longer valid. */
                        for (panel = menu->menu_popup; panel; panel = panel->next)
                        {
                            menu_popup_motion(app, panel, tkui_sdl_ticks(), NULL);
                        }
                    }
                    return tkui_sdl_app_dispatch_end(app, pointer_status);
                }
                status = tkui_sdl_canvas_handle(panel->canvas, event);
                return status == TKUI_SDL_OK ? TKUI_OK : TKUI_ERROR_PLATFORM;
            }
        }
        if (event->window && event->type == TKUI_SDL_EVENT_POINTER_DOWN)
        {
            *handled = 1;
            return tkui_sdl_app_menu_cancel(menu);
        }
        if (event->window == window->native && event->type == TKUI_SDL_EVENT_KEY_DOWN)
        {
            /* Some WMs leave the keyboard focus on owner when a popup is open. */
            *handled = 1;
            if (event->key == TKUI_SDL_KEY_TAB || event->key == TKUI_SDL_KEY_MENU ||
                event->key == TKUI_SDL_KEY_ALT || event->key == TKUI_SDL_KEY_F10)
            {
                if (menu->menu_bar &&
                    (event->key == TKUI_SDL_KEY_ALT || event->key == TKUI_SDL_KEY_F10))
                {
                    return tkui_sdl_app_menu_bar_leave(menu);
                }
                return tkui_sdl_app_menu_cancel(menu);
            }
            panel = menu->menu_popup;
            if (!panel)
            {
                /* An active menu without a published panel has no navigation recipient. */
                return tkui_sdl_app_menu_cancel(menu);
            }
            while (panel->next)
            {
                panel = panel->next;
            }
            return menu_popup_key(menu, panel, event);
        }
        if (event->window == window->native &&
            (event->type == TKUI_SDL_EVENT_HIDDEN || event->type == TKUI_SDL_EVENT_RESIZED ||
             event->type == TKUI_SDL_EVENT_SCALE_CHANGED ||
             (event->type == TKUI_SDL_EVENT_KEY_DOWN &&
              (event->key == TKUI_SDL_KEY_ESCAPE || event->key == TKUI_SDL_KEY_TAB ||
               event->key == TKUI_SDL_KEY_MENU || event->key == TKUI_SDL_KEY_ALT ||
               event->key == TKUI_SDL_KEY_F10))))
        {
            /* Canceling a menu should not simultaneously send Escape/Tab to the owner editor. */
            *handled = event->type == TKUI_SDL_EVENT_KEY_DOWN;
            return tkui_sdl_app_menu_cancel(menu);
        }
    }
#endif
#ifdef TACTIK_SDL_APP_TEXT
    if (!app->state.menu_active)
    {
        tkui_status status = tkui_sdl_app_menu_bar_global(app, event, handled);
        if (status != TKUI_OK || *handled)
        {
            return status;
        }
    }
#endif
    return app->state.menu_active ? TKUI_OK : menu_context_event(app, event, handled);
}
