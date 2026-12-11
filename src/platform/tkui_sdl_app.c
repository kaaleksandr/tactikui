/** @file tkui_sdl_app.c @brief Public app/window UTF-8 over SDL and common loop/theme. */
#include "tkui_sdl_app_internal.h"
#ifdef TACTIK_ACCESSIBILITY
#include "tkui_sdl_accessibility.h"
#endif
#include "tkui_sdl_app_tab_internal.h"
#include "tkui_sdl_app_toolbar_internal.h"
#include "tkui_sdl_app_splitter_internal.h"
#include "tkui_sdl_app_scroll_internal.h"
#include "tkui_sdl_app_rating_internal.h"
#include "tkui_sdl_app_tooltip_internal.h"
#include "tkui_sdl_app_number_internal.h"
#include "tkui_sdl_app_combo_internal.h"
#include "tkui_sdl_app_data_drag_internal.h"
#include <tactik/core/tkui_number_text.h>
#include <tactik/core/tkui_image_decode.h>
#include "tkui_sdl_loop.h"
#include "../core/tkui_unicode_internal.h"
#ifdef TACTIK_SDL_APP_TEXT
#include "tkui_sdl_app_sprite_internal.h"
#include "tkui_sdl_app_text_internal.h"
#include "tkui_sdl_app_edit_internal.h"
#include "tkui_sdl_label.h"
#include "tkui_sdl_app_button_internal.h"
#include "tkui_sdl_app_menu_bar_internal.h"
#include "tkui_sdl_app_progress_internal.h"
#include "tkui_sdl_app_spinner_internal.h"
#include "tkui_sdl_app_chart_internal.h"
#include "tkui_sdl_app_slider_internal.h"
#include "tkui_sdl_code_editor.h"
#include "tkui_sdl_app_list_internal.h"
#include "tkui_sdl_app_tree_internal.h"
#include "tkui_sdl_app_breadcrumb_internal.h"
#include "tkui_sdl_app_calendar_internal.h"
#include "tkui_sdl_app_picker_internal.h"
#include <tactik/core/tkui_number_layout.h>
#endif
#include <tactik/tkui_utf8.h>
#include <tactik/tkui_code_editor.h>
#include <tactik/core/tkui_limits.h>
#include <tactik/core/tkui_theme.h>
#include <tactik/core/tkui_theme_utf8.h>
#include <tactik/core/tkui_events.h>
#include <tactik/core/tkui_lifetime.h>
#include <tactik/core/tkui_layout.h>
#include <tactik/core/tkui_choice.h>
#include <SDL3/SDL.h>
#include <limits.h>
#include <string.h>
#include <wchar.h>
#include <float.h>

/** @brief The registry belongs to a single UI thread; the SDL queue serves all its applications. */
static tkui_app *sdl_applications;
/** @brief Guards protect the registry from removing the application from the embedded SDK calls. */
static int sdl_app_transaction, sdl_app_dispatching;
/** @brief The single asynchronous system session holds the shared user of the SDL queue. */
static int sdl_app_dialog_active;
/** @brief The final build of the general dialog forbids the new display from the bindings destructors. */
static int sdl_app_modal_cleanup;
/** @brief Restoring an async snapshot retains the SDK and bindings of all affected applications. */
static int sdl_app_async_cleanup;

/**
 * @brief Completes ready asynchronous displays before the SDK releases the windows.
 * @param ending The application that terminates run/destroy, or NULL for normal build.
 * @param destroying A non-zero value also cancels snapshots with windows of the deleted ending.
 * @return OK or SDK recovery error; events are delivered after the lock is unlocked.
 */
static tkui_status app_async_collect(tkui_app *ending, int destroying);
/**
 * @brief Marks the accepted CLOSE of the asynchronous window to save the assigned response.
 * @param window A live UI thread window; not NULL, may not have an asynchronous session.
 * @return Returns nothing; simple hide/destroy still means CANCEL.
 */
static void app_async_accept(tkui_window *window);

/**
 * @brief Deliver a common classic/UTF-8 event pair outside the SDK guard under dispatch_depth.
 * @param widget Borrowed source or tombstone for FINISHED; not NULL, retained dispatch.
 * @param type Public event code without text payload.
 * @param value The event value.
 * @return cancel after callback, or 0 without handler.
 */
static int app_emit(tkui_widget *widget, tkui_event_type type, int value);
/**
 * @brief Provides revocable shutdown under lifetime guard, including activation from the router.
 * @param window Live validated UI thread window; not NULL, borrowed.
 * @return OK or completion error; the re-nested request is not sent.
 */
static tkui_status app_request_close(tkui_window *window);
/**
 * @brief Checks the Escape priority for popup, IME, active gesture, and component editor.
 * @param window Live UI thread window; not NULL, borrowed.
 * @return 1 when the key is allowed to pass to the assigned button/close; otherwise 0.
 */
static int app_modal_escape_closes(tkui_window *window);
#ifdef TACTIK_SDL_APP_TEXT
/**
 * @brief Deliver the EditLine input/focus after preparation and returns the absorption command.
 * @param widget Borrowed live EditLine under router dispatch_depth; not NULL.
 * @param notice The type of notification router.
 * @param event Borrowed input snapshot. An event notice without a snapshot is ignored.
 * @param window Borrowed live canvas; not NULL.
 * @return 1 for the absorbed command, otherwise 0; errors are stored in window.input_status.
 */
static int app_edit_notify(tkui_widget *widget,
                           tkui_sdl_input_notice notice,
                           const tkui_sdl_event *event,
                           tkui_window *window);
#endif

/**
 * @brief Reads the tree with page/Toolbar visibility and locks the owner of the general dialog.
 * @param node Borrowed tkui_widget; not NULL, memory is valid.
 * @param state Required output snapshot of links and flags.
 * @param context Unused adapter context; NULL is allowed.
 * @return Returns nothing; does not refer to SDL or user code.
 */
static void app_tree_read(const void *node, tkui_core_tree_state *state, void *context)
{
    (void)context;
    tkui_widget_state_read_tree(&((const tkui_widget *)node)->state, state);
    state->enabled = state->enabled && !((const tkui_widget *)node)->dialog_blocked;
    state->visible = state->visible && tkui_sdl_app_tab_page_active((const tkui_widget *)node);
    if (((const tkui_widget *)node)->state.parent &&
        ((const tkui_widget *)node)->state.parent->state.kind == TKUI_TOOL_BAR)
    {
        /* Overflow does not change the command's own visible and its natural size. */
        state->visible = state->visible && !((const tkui_widget *)node)->state.tool_bar.hidden;
    }
}

/**
 * @brief Writes the relationships of the shared tree without creating a shadow copy.
 * @param node A live tkui_widget that can be modified; not NULL.
 * @param links Borrowing new links; non-NULL, no loops.
 * @param context Unused adapter context; NULL is allowed.
 * @return Returns nothing; the rest of the node properties are preserved.
 */
static void app_tree_write(void *node, const tkui_core_tree_links *links, void *context)
{
    (void)context;
    tkui_widget_state_write_links(&((tkui_widget *)node)->state, links);
}

/** @brief The adapter does not possess the single SDL tree of the UI thread. */
const tkui_core_tree tkui_sdl_app_tree = { app_tree_read, app_tree_write, NULL };

/**
 * @brief Prepares geometry and text or postpones placement within the update package.
 * @param window Borrowed live window of UI thread; not NULL.
 * @return OK or layout/view/input error; inside the package updates the input to the previous geometry.
 */
tkui_status tkui_sdl_app_layout_window(tkui_window *window)
{
    tkui_status status;
    tkui_app *app = window->state.app;
    int previous_busy = app->busy, previous_transaction = sdl_app_transaction;
    app->busy = 1;
    sdl_app_transaction = 1;
    if (window->state.update_depth)
    {
        window->state.layout_pending = 1;
        status = tkui_sdl_app_refresh_input(window);
    }
    else
    {
#ifdef TACTIK_SDL_APP_TEXT
        status = tkui_sdl_app_text_layout(window);
#else
        status = tkui_sdl_app_layout(window);
#endif
        if (status == TKUI_OK)
        {
            status = tkui_sdl_app_refresh_input(window);
        }
        window->state.layout_pending = status != TKUI_OK;
    }
    app->busy = previous_busy;
    sdl_app_transaction = previous_transaction;
    return status;
}

/**
 * @brief Converts the SDL service error to a public result.
 * @param status The result of the SDL service.
 * @return OK or ARGUMENT/MEMORY/THREAD/UNSUPPORTED/PLATFORM; the reason for failure is retained.
 */
static tkui_status app_sdl_status(tkui_sdl_status status)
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
        case TKUI_SDL_UNSUPPORTED:
            return TKUI_ERROR_UNSUPPORTED;
        default:
            return TKUI_ERROR_PLATFORM;
    }
}

/**
 * @brief Applies the requested DIP constraints to the current geometry with the guard of the calling code.
 * @param window Borrowed live window of UI thread; not NULL, SDK reentry already disabled.
 * @param limits Borrowed checked DIP constraints; not NULL, not changing.
 * @param size Borrowed current geometry from SDK; not NULL.
 * @return OK or conversion/SDK error; DIP state is not published by this function.
 */
static tkui_status app_apply_limits(tkui_window *window,
                                    const tkui_window_limits *limits,
                                    const tkui_sdl_size *size)
{
    tkui_window_limits mapped;
    if (!tkui_sdl_app_limits_units(size, limits, &mapped))
    {
        return TKUI_ERROR_PLATFORM;
    }
    return app_sdl_status(tkui_sdl_window_set_limits(
        window->native, mapped.min_width, mapped.min_height, mapped.max_width, mapped.max_height));
}

/**
 * @brief Updates geometry, DIP constraints and text resources when DPI changes.
 * @param window Borrowed live window of UI thread; not NULL, memory holds the calling code.
 * @param force_layout A non-zero value explicitly requests placement; zero checks geometry only
 * for the next frame.
 * @return OK or SDK/font/layout error; failed DPI change returns the previous cache/font.
 */
static tkui_status app_refresh_geometry(tkui_window *window, int force_layout)
{
    tkui_app *app = window->state.app;
    int previous_busy = app->busy, previous_transaction = sdl_app_transaction;
    tkui_status status;
    tkui_sdl_size previous_size = window->size;
#ifdef TACTIK_SDL_APP_TEXT
    int rebuild = 0;
#endif
    if (window->state.update_depth)
    {
        return tkui_sdl_app_layout_window(window);
    }
    app->busy = 1;
    sdl_app_transaction = 1;
    status = app_sdl_status(tkui_sdl_window_size(window->native, &window->size));
    if (status == TKUI_OK && !force_layout && !window->state.layout_pending &&
        window->state.layout_placed && previous_size.width == window->size.width &&
        previous_size.height == window->size.height &&
        previous_size.pixel_width == window->size.pixel_width &&
        previous_size.pixel_height == window->size.pixel_height &&
        previous_size.display_scale == window->size.display_scale)
    {
        /* Between the input events the geometry is usually the same. We coordinate the hover and capture
           with the current drawing, keeping the already placed lists and prepared captions. */
        status = tkui_sdl_app_refresh_input(window);
        app->busy = previous_busy;
        sdl_app_transaction = previous_transaction;
        return status;
    }
#ifdef TACTIK_SDL_APP_TEXT
    rebuild = status == TKUI_OK && previous_size.display_scale != window->size.display_scale;
#endif
    if (status == TKUI_OK)
    {
        status = app_apply_limits(window, &window->state.window_limits, &window->size);
    }
#ifdef TACTIK_SDL_APP_TEXT
    if (rebuild && status == TKUI_OK)
    {
        status =
            tkui_sdl_app_text_stage(window, &app->state.effective_theme, app->state.high_contrast);
    }
#endif
    if (status == TKUI_OK)
    {
        status = tkui_sdl_app_layout_window(window);
    }
#ifdef TACTIK_SDL_APP_TEXT
    if (rebuild)
    {
        tkui_sdl_app_text_finish(window, status == TKUI_OK);
        if (status != TKUI_OK)
        {
            window->size = previous_size;
            tkui_sdl_app_layout_window(window);
        }
    }
#endif
    if (status != TKUI_OK)
    {
        /* After a failure, DPI rollback places the old resources, but does not remove the retry request. */
        window->state.layout_pending = 1;
    }
    app->busy = previous_busy;
    sdl_app_transaction = previous_transaction;
    return status;
}

/**
 * @brief Preserves the current SDK guard and prohibits public reentry of all SDL applications.
 * @param app Borrowed UI thread retained application; not NULL.
 * @return The previous guard that needs to be passed to sdk_leave exactly once.
 */
tkui_sdl_app_sdk_guard tkui_sdl_app_sdk_enter(tkui_app *app)
{
    tkui_sdl_app_sdk_guard previous = { sdl_app_transaction, app->busy };
    sdl_app_transaction = 1;
    app->busy = 1;
    return previous;
}

/**
 * @brief Restores nested values of SDK guard without releasing application resources.
 * @param app Borrowing application after sdk_enter; not NULL.
 * @param previous A snapshot of the corresponding sdk_enter.
 * @return It returns nothing; it does not call user callbacks.
 */
void tkui_sdl_app_sdk_leave(tkui_app *app, tkui_sdl_app_sdk_guard previous)
{
    app->busy = previous.busy;
    sdl_app_transaction = previous.transaction;
}

/**
 * @brief Completes gestures and closes the owner popup until the system dialog under lifetime guard.
 * @param owner The checked live window of the UI thread is either NULL; ownership is not passed.
 * @return OK or error; active system SDK/cleanup, shutdown, disable, update or quit cancels the
 *     preparation. A common nested host is allowed outside the SDK and final collector.
 */
tkui_status tkui_sdl_app_dialog_prepare(tkui_window *owner)
{
    tkui_app *app;
    tkui_status status, previous_input;
    tkui_sdl_app_sdk_guard guard;
    if (sdl_app_dialog_active || sdl_app_modal_cleanup)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    if (!owner)
    {
        return TKUI_OK;
    }
    app = owner->state.app;
    if (app->state.dispatch_depth == INT_MAX)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    tkui_sdl_app_dispatch_begin(app);
    guard = tkui_sdl_app_sdk_enter(app);
    previous_input = owner->input_status;
    owner->input_status = TKUI_OK;
    /* The port session separates the packet before callbacks; the embedded undo does not re-end it. */
    tkui_sdl_app_data_drag_cancel_branch(owner);
    status = owner->state.dead ? TKUI_ERROR_ARGUMENT
                               : app_sdl_status(tkui_sdl_input_cancel_gestures(&owner->input));
    if (status == TKUI_OK)
    {
        status = owner->input_status;
    }
    if (status == TKUI_OK && !owner->state.dead)
    {
        /* Independent SDK popups should not remain interactive over the system UI. */
        status = tkui_sdl_app_menu_cancel_branch(owner);
    }
    if (owner->input_status == TKUI_OK)
    {
        owner->input_status = previous_input;
    }
    if (status == TKUI_OK && (owner->state.dead || !owner->state.enabled ||
                              owner->state.update_depth || app->state.quit_requested))
    {
        status = TKUI_ERROR_ARGUMENT;
    }
    tkui_sdl_app_sdk_leave(app, guard);
    return tkui_sdl_app_dispatch_end(app, status);
}

/**
 * @brief Holds SDK resources until the file dialog responds and disables nested display.
 * @param app Verified live application UI thread outside SDK guard; not NULL.
 * @return OK with mandatory dialog_end or ARGUMENT without changing the state.
 */
tkui_status tkui_sdl_app_dialog_begin(tkui_app *app)
{
    if (sdl_app_dialog_active || sdl_app_modal_cleanup || app->state.dispatch_depth == INT_MAX)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    sdl_app_dialog_active = 1;
    tkui_sdl_app_dispatch_begin(app);
    return TKUI_OK;
}

/**
 * @brief Unholds hold after the SDK callback is completed and the temporary response is released.
 * @param app App held after dialog_begin; not NULL, out of SDK guard.
 * @param status The main result of the operation that has priority over the collector error.
 * @return Final status with app saving; deleted windows are deferred.
 */
tkui_status tkui_sdl_app_dialog_end(tkui_app *app, tkui_status status)
{
    /* Collector destructors should not open a new system dialog yet. */
    status = tkui_sdl_app_dispatch_end(app, status);
    sdl_app_dialog_active = 0;
    return status;
}

/**
 * @brief Confirms the first parent frame for the popup, including the required Wayland mapping.
 * @param window Borrowed live window under SDK/lifetime guard; not NULL.
 * @return OK or geometry/layout/canvas error; incomplete update rejected.
 */
tkui_status tkui_sdl_app_menu_prepare_owner(tkui_window *window)
{
    tkui_status status;
    if (window->state.update_depth)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    status = app_refresh_geometry(window, 1);
    if (status != TKUI_OK || window->state.dead)
    {
        return status == TKUI_OK ? TKUI_ERROR_ARGUMENT : status;
    }
#ifdef TACTIK_SDL_APP_TEXT
    return app_sdl_status(
        tkui_sdl_canvas_render(window->canvas,
                               window->state.app->state.effective_theme.background,
                               tkui_sdl_app_text_draw,
                               window));
#else
    return TKUI_ERROR_UNSUPPORTED;
#endif
}

#ifdef TACTIK_SDL_APP_TEXT
/**
 * @brief Checks whether the active RepeatButton hold is retained.
 * @param node Borrowed node with button UI thread resource; not NULL.
 * @param window Borrowing root of the same tree; not NULL.
 * @return 1 only for live available click with own capture or key owner.
 */
static int app_repeat_held(const tkui_widget *node, const tkui_window *window)
{
    return node->state.kind == TKUI_REPEAT_BUTTON && !node->state.dead && !window->state.dead &&
           window->state.visible && window->input.visible && node->state.pressed &&
           tkui_core_tree_enabled(&tkui_sdl_app_tree, node) &&
           tkui_core_tree_visible(&tkui_sdl_app_tree, node, NULL, NULL) &&
           (window->input.captured == node->state.id || window->input.key_owner == node->state.id);
}

/**
 * @brief Specifies an absolute retention time with overflow protection.
 * @param node Borrowed RepeatButton with button resource; not NULL, retention checked.
 * @param now SDL monotonous milliseconds or controlled test time.
 * @param waiting A non-zero value selects initial delay, zero - interval.
 * @return Returns nothing; zero delay returns the nearest next 1 ms tick.
 */
static void app_repeat_schedule(tkui_widget *node, uint64_t now, int waiting)
{
    uint64_t delay = (uint64_t)(waiting ? node->state.button.repeat_delay_ms
                                        : node->state.button.repeat_interval_ms);
    if (!delay)
    {
        delay = 1;
    }
    ++node->button->repeat_generation;
    node->button->repeat_active = 1;
    node->button->repeat_waiting = waiting != 0;
    node->button->repeat_at = now <= UINT64_MAX - delay ? now + delay : UINT64_MAX;
}

/**
 * @brief Reconciliates the deadline with availability and the retention phase without user events.
 * @param node Borrowed node with button resource; not NULL.
 * @param window Borrowing tree root; not NULL.
 * @param now Absolute monotonous milliseconds.
 * @param restart A non-zero value starts the initial delay after the first CLICK.
 * @return Returns nothing; an unavailable hold immediately loses its waiting time.
 */
static void app_repeat_sync(tkui_widget *node, tkui_window *window, uint64_t now, int restart)
{
    if (!app_repeat_held(node, window))
    {
        if (node->button->repeat_active)
        {
            ++node->button->repeat_generation;
        }
        node->button->repeat_active = node->button->repeat_waiting = 0;
        node->button->repeat_at = 0;
    }
    else if (restart || !node->button->repeat_active)
    {
        app_repeat_schedule(node, now, 1);
    }
}

/**
 * @brief Supports retention in the UI thread by combining the replay deadlines with the deadline of the cycle.
 * @param window Borrowed live root of UI thread; not NULL, can close from CLICK.
 * @param now Monotone milliseconds of frame without clipping.
 * @param deadline Required minimum absolute timeout; UINT64_MAX removes waiting.
 * @return OK; collector may return an SDK release error after callback.
 */
tkui_status tkui_sdl_app_repeat_frame(tkui_window *window, uint64_t now, uint64_t *deadline)
{
    tkui_widget *node;
    tkui_app *app = window->state.app;
    tkui_widget_id last_id = app->state.last_widget_id;
    tkui_sdl_app_dispatch_begin(app);
    for (node = window; node && !window->state.dead;
         node = (tkui_widget *)tkui_core_tree_next(&tkui_sdl_app_tree, node, window))
    {
        if (node->state.kind == TKUI_REPEAT_BUTTON && node->button && node->state.id <= last_id)
        {
            tkui_sdl_app_button *button = node->button;
            app_repeat_sync(node, window, now, 0);
            if (button->repeat_active && button->repeat_at <= now)
            {
                uint64_t generation = button->repeat_generation;
                app_emit(node, TKUI_CLICK, 0);
                app_repeat_sync(node, window, now, 0);
                if (button->repeat_active && button->repeat_generation == generation)
                {
                    /* Do not catch up with a CLICK pack after a long callback. */
                    app_repeat_schedule(node, now, 0);
                }
            }
            if (button->repeat_active && button->repeat_at < *deadline)
            {
                *deadline = button->repeat_at;
            }
        }
    }
    return tkui_sdl_app_dispatch_end(app, TKUI_OK);
}
#endif

/**
 * @brief Reads bounds/clip, availability and support for custom grab for router.
 * @param item Borrowing live node of single tree; not NULL.
 * @param target Full exit mandatory; not held.
 * @param context Borrowed window router or NULL when checking the public focus policy.
 * @return Returns nothing; takes into account all ancestors, allows a common open gesture for
 *     all three pickers, and does not call callbacks.
 */
void tkui_sdl_app_input_read(void *item, tkui_sdl_input_target *target, void *context)
{
    tkui_widget *node = (tkui_widget *)item;
    const tkui_widget *parent;
    (void)context;
    memset(target, 0, sizeof(*target));
    target->state = &node->state;
    target->hit.bounds = target->hit.clip = node->state.layout_bounds;
    target->hit.alive = !node->state.dead;
    target->hit.visible =
        node->state.layout_placed && tkui_core_tree_visible(&tkui_sdl_app_tree, node, NULL, NULL);
    target->hit.enabled = tkui_core_tree_enabled(&tkui_sdl_app_tree, node);
    for (parent = node->state.parent; parent; parent = parent->state.parent)
    {
        const tkui_core_rect *bounds = parent->state.kind == TKUI_SCROLL_VIEW
                                           ? &parent->scroll.page
                                           : &parent->state.layout_bounds;
        if (target->hit.clip.left < bounds->left)
        {
            target->hit.clip.left = bounds->left;
        }
        if (target->hit.clip.top < bounds->top)
        {
            target->hit.clip.top = bounds->top;
        }
        if (target->hit.clip.right > bounds->right)
        {
            target->hit.clip.right = bounds->right;
        }
        if (target->hit.clip.bottom > bounds->bottom)
        {
            target->hit.clip.bottom = bounds->bottom;
        }
    }
#ifdef TACTIK_SDL_APP_TEXT
    target->hit.target = (node->label && node->label->control) || node->edit || node->code ||
                         (node->button && node->state.kind != TKUI_BADGE) || node->menu_bar ||
                         node->slider || node->list || node->tree || node->breadcrumb ||
                         node->tab || node->calendar || node->picker ||
                         (node->chart && node->chart->data) || node->state.kind == TKUI_SCROLL_VIEW;
    if (node->state.kind == TKUI_RATING_CONTROL && node->button)
    {
        target->hit.bounds = node->button->rating_layout.stars;
        target->hit.target = node->button->rating_layout.item_size > 0;
    }
    if (node->state.kind == TKUI_SPLITTER)
    {
        tkui_splitter_layout layout;
        tkui_window *owner = context ? (tkui_window *)context
                                     : (tkui_window *)tkui_core_tree_root(&tkui_sdl_app_tree, node);
        if (tkui_sdl_app_splitter_metrics(node, owner, &layout, NULL) == TKUI_OK)
        {
            target->hit.bounds = layout.handle;
            target->hit.target = layout.count == 2 && layout.handle.right > layout.handle.left &&
                                 layout.handle.bottom > layout.handle.top;
        }
    }
    if (node->button)
    {
        target->click_mode = node->state.button.click_mode;
        target->track_press_inside = 1;
        target->keys_down = TKUI_PRESS_KEY_SPACE | TKUI_PRESS_KEY_ENTER;
        target->keys_up = target->keys_down;
        if (tkui_sdl_app_choice_kind(node->state.kind) || node->state.kind == TKUI_TOGGLE_SWITCH)
        {
            target->keys_down = target->keys_up = TKUI_PRESS_KEY_SPACE;
        }
    }
    if (node->state.kind == TKUI_CALENDAR_DATE_PICKER || node->state.kind == TKUI_DATE_PICKER ||
        node->state.kind == TKUI_TIME_PICKER)
    {
        /* All types of picker open the panel after releasing the common pointer/Enter/Space gesture. */
        target->track_press_inside = 1;
        target->keys_down = target->keys_up = TKUI_PRESS_KEY_SPACE | TKUI_PRESS_KEY_ENTER;
    }
#endif
    target->hit.blocks_input = target->hit.target;
    target->focus.policy = node->state.focus_policy;
    target->focus.alive = target->hit.alive;
    target->focus.visible = target->hit.visible;
    target->focus.enabled = target->hit.enabled;
    target->focus.focusable = target->focus.tab_stop = target->hit.target;
    if (node->state.kind == TKUI_RADIO_BUTTON)
    {
        target->focus.tab_stop = tkui_core_choice_radio_tab(&tkui_sdl_app_choice, node) == node;
    }
    if (node->state.parent && node->state.parent->state.kind == TKUI_TOOL_BAR)
    {
        /* Commands retain pointer/programmatic focus, but the entire panel has one Tab stop. */
        target->focus.tab_stop = tkui_sdl_app_toolbar_tab_target(node->state.parent) == node;
    }
    target->pressable = target->hit.target;
    if (node->state.kind == TKUI_SCROLL_VIEW)
    {
        target->pressable = node->scroll.bars && (!node->scroll.drag_axis ||
                                                  (node->scroll.axes & node->scroll.drag_axis));
    }
    if (node->state.kind == TKUI_RATING_CONTROL && node->rating.read_only)
    {
        target->pressable = 0;
    }
    if (node->state.kind == TKUI_MENU_BAR || node->state.kind == TKUI_LIST_VIEW ||
        node->state.kind == TKUI_LIST_BOX || node->state.kind == TKUI_TREE_VIEW ||
        node->state.kind == TKUI_BREADCRUMB_BAR || node->state.kind == TKUI_TAB_VIEW ||
        node->state.kind == TKUI_CALENDAR || node->state.kind == TKUI_CODE_EDITOR ||
        node->state.kind == TKUI_CHART)
    {
        /* The composer and editor handle input without the usual button gesture. */
        target->pressable = 0;
    }
    /* Components retain their own line, header, and highlight gestures. */
    target->custom_capture =
        node->state.kind == TKUI_LIST_VIEW || node->state.kind == TKUI_LIST_BOX ||
        node->state.kind == TKUI_TREE_VIEW || node->state.kind == TKUI_BREADCRUMB_BAR ||
        node->state.kind == TKUI_TAB_VIEW || node->state.kind == TKUI_CALENDAR ||
        node->state.kind == TKUI_CODE_EDITOR;
}

#ifdef TACTIK_SDL_APP_TEXT
/**
 * @brief Reads the actual clip and top surface for independent drop target search.
 * @param item Borrowing node of the retained tree, not NULL.
 * @param hit Required output of geometry and overlap rules, not NULL.
 * @param context A live window of the same tree, not NULL.
 * @return Returns nothing; the passive visible surface also covers the lower targets.
 */
void tkui_sdl_app_data_drag_hit_read(const void *item, tkui_core_hit_state *hit, void *context)
{
    tkui_sdl_input_target target;
    tkui_sdl_app_input_read((void *)item, &target, context);
    *hit = target.hit;
    hit->target = hit->blocks_input = 1;
}

/**
 * @brief Removes the normal row/header/tree actions before starting the move without removing the capture.
 * @param source Borrowing a live or dead source under lifetime guard; NULL allowed.
 * @return Returns nothing; root pressed is saved for the general custom capture router.
 */
void tkui_sdl_app_data_drag_clear_press(tkui_widget *source)
{
    if (!source)
    {
        return;
    }
    if (source->list)
    {
        source->state.list.pressed = source->state.list.pressed_header = -1;
        source->state.list.header_mode = 0;
        source->state.list.deferred_selection = 0;
    }
    if (source->tree)
    {
        source->state.tree_view.pressed = -1;
        source->state.tree_view.pressed_part = TKUI_TREE_HIT_NONE;
        source->state.tree_view.pressed_double = 0;
    }
}

/**
 * @brief Negotiates logical/native capture ports without user callbacks.
 * @param window A live or closing owner with a still active native, not NULL.
 * @param source Source of the same window if enabled; if removed allows dead under lifetime
 *     guard. NULL removes only the residual native capture with already empty logical owner.
 * @param enabled A non-zero value preserves the normal click and starts the pending capture.
 * @return One for logical success; zero for a foreign capture or an inactive source. Failure of
 *     a system capture leaves a local fallback; start of data drag suppresses normal string
 *     action after releasing the mouse button.
 */
int tkui_sdl_app_data_drag_capture(tkui_window *window, tkui_widget *source, int enabled)
{
    tkui_sdl_app_sdk_guard guard;
    tkui_sdl_input *input = &window->input;
    if (enabled && (!source || source->state.dead || window->state.dead ||
                    (input->captured && input->captured != source->state.id)))
    {
        return 0;
    }
    if (!enabled && input->captured && (!source || input->captured != source->state.id))
    {
        /* The old session does not release a capture that has already been passed to another component. */
        return 0;
    }
    guard = tkui_sdl_app_sdk_enter(window->state.app);
    if (enabled)
    {
        source->state.pressed = 1;
        input->captured = source->state.id;
        if (!input->native_capture)
        {
            input->native_capture =
                tkui_sdl_window_capture_pointer(window->native, 1) == TKUI_SDL_OK;
        }
    }
    else
    {
        int captured = input->native_capture;
        tkui_sdl_app_data_drag_clear_press(source);
        if (source)
        {
            source->state.pressed = 0;
        }
        input->captured = 0;
        input->native_capture = 0;
        if (captured && window->native)
        {
            tkui_sdl_window_capture_pointer(window->native, 0);
        }
    }
    tkui_sdl_app_sdk_leave(window->state.app, guard);
    return 1;
}

/**
 * @brief Reconciliates pointer/hover absorbed drag event without RAW, activation and string selection.
 * @param window A held UI thread window, not NULL; dead or a disabled router gives OK.
 * @param event Borrowing MOVE/UP from the same owner with either SDL or NULL end coordinates.
 *     NULL saves the last coordinates and recalculates the hover after the capture is released.
 * @return OK or error argument/router/SDK; current custom capture is kept while available. Does
 *     not allocate TUI memory; lifetime/SDK guard is removed without local deferred cleanup.
 */
tkui_status tkui_sdl_app_data_drag_sync_pointer(tkui_window *window, const tkui_sdl_event *event)
{
    tkui_app *app;
    tkui_sdl_app_sdk_guard guard;
    tkui_status status;
    if (!window)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    if (window->state.dead || !window->native || !window->input.window)
    {
        return TKUI_OK;
    }
    if (event)
    {
        tkui_data_drag_point point;
        if (event->window != window->native ||
            (event->type != TKUI_SDL_EVENT_POINTER_MOVE &&
             event->type != TKUI_SDL_EVENT_POINTER_UP) ||
            !tkui_core_point_to_pixels(event->x,
                                       event->y,
                                       window->size.width,
                                       window->size.height,
                                       window->size.pixel_width,
                                       window->size.pixel_height,
                                       &point.x,
                                       &point.y))
        {
            return TKUI_ERROR_ARGUMENT;
        }
    }
    app = window->state.app;
    if (app->state.dispatch_depth == INT_MAX)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    ++app->state.dispatch_depth;
    guard = tkui_sdl_app_sdk_enter(app);
    if (event)
    {
        window->input.pointer_x = event->x;
        window->input.pointer_y = event->y;
        window->input.pointer_valid = 1;
    }
    /* Refresh passes NULL instead of MOVE: even CLICK_HOVER targets do not get ACTIVATE. */
    status = tkui_sdl_app_refresh_input(window);
    tkui_sdl_app_sdk_leave(app, guard);
    --app->state.dispatch_depth;
    return status;
}

/**
 * @brief Performs a Checkbox/Radio/ToggleSwitch selection and delivers only CHANGE after the model.
 * @param node Live component under router lifetime guard; not NULL, UI thread.
 * @return Returns nothing; re-choosing Radio does not create an event, callback is allowed to remove the node.
 */
static void app_choice_activate(tkui_widget *node)
{
    tkui_window *window = (tkui_window *)tkui_core_tree_root(&tkui_sdl_app_tree, node);
    if (node->state.kind == TKUI_RADIO_BUTTON)
    {
        if (node->state.checked)
        {
            return;
        }
        tkui_core_choice_set_checked(&tkui_sdl_app_choice, node, 1);
    }
    else
    {
        if (node->state.kind == TKUI_TOGGLE_SWITCH)
        {
            tkui_core_choice_set_checked(&tkui_sdl_app_choice, node, !node->state.checked);
            tkui_sdl_app_motion_update(node, (uint32_t)tkui_sdl_ticks());
        }
        else
        {
            tkui_core_choice_advance(&node->state);
        }
        tkui_sdl_canvas_invalidate(window->canvas, &node->state.layout_bounds);
    }
    app_emit(node, TKUI_CHANGE, node->state.checked);
}

/**
 * @brief Moves Radio with the arrows within the available group and re-checks the target after focus.
 * @param node Live Radio under router lifetime guard; not NULL.
 * @param event Borrowed KEY_DOWN snapshot of the arrow; not NULL.
 * @param window Borrowed owner router; not NULL, gets focus SDK error.
 * @return Returns nothing; a focus callback may remove the target or change its group.
 */
static void app_choice_arrow(tkui_widget *node, const tkui_sdl_event *event, tkui_window *window)
{
    int reverse = event->key == TKUI_SDL_KEY_LEFT || event->key == TKUI_SDL_KEY_UP;
    tkui_widget *next =
        (tkui_widget *)tkui_core_choice_radio_next(&tkui_sdl_app_choice, node, reverse);
    if (!next)
    {
        return;
    }
    window->input_status = app_sdl_status(tkui_sdl_input_focus(&window->input, next->state.id));
    if (window->input_status == TKUI_OK && !node->state.dead && !next->state.dead &&
        window->input.focused == next->state.id && next->state.layout_placed &&
        tkui_core_tree_enabled(&tkui_sdl_app_tree, next) &&
        tkui_core_tree_visible(&tkui_sdl_app_tree, next, NULL, NULL) &&
        tkui_core_choice_radio_matches(&tkui_sdl_app_choice, next, node))
    {
        app_choice_activate(next);
    }
}

/**
 * @brief Performs the basic action of the button and passes the assigned response to the public dialog.
 * @param node Live UI thread button under dispatch guard; not NULL, can be removed from callback.
 * @return Returns nothing; CLICK sees the assigned response and can reset it to NONE.
 */
void tkui_sdl_app_button_invoke(tkui_widget *node)
{
    tkui_window *window = (tkui_window *)tkui_core_tree_root(&tkui_sdl_app_tree, node);
    if (node->state.kind == TKUI_TOGGLE_BUTTON || node->state.kind == TKUI_TOGGLE_SPLIT_BUTTON)
    {
        tkui_core_choice_advance(&node->state);
        tkui_sdl_canvas_invalidate(window->canvas, &node->state.layout_bounds);
        app_emit(node, TKUI_CHANGE, node->state.checked);
    }
    if (!node->state.dead)
    {
        /* CHANGE can close the window or replace the binding until the next event. */
        if (node->dialog_result != TKUI_DIALOG_NONE)
        {
            window->dialog_result = node->dialog_result;
        }
        app_emit(node, TKUI_CLICK, 0);
        if (!window->state.dead && window->public_modal && window->modal_active &&
            window->dialog_result != TKUI_DIALOG_NONE)
        {
            tkui_status closed = app_request_close(window);
            if (closed != TKUI_OK)
            {
                window->input_status = closed;
            }
        }
    }
}

/**
 * @brief Determines the part of the composed button by the owner coordinate with the actual pixel density.
 * @param node Borrowed UI thread button; not NULL.
 * @param window Borrowed owner with confirmed size; not NULL.
 * @param event Pointer snapshot or NULL for the keystroke action.
 * @return 1 for the right menu area, otherwise 0; the geometry of the hit itself is checked by the router.
 */
static int app_button_part(tkui_widget *node, tkui_window *window, const tkui_sdl_event *event)
{
    tkui_button_parts parts;
    int32_t x, y;
    if (!event ||
        (event->type != TKUI_SDL_EVENT_POINTER_MOVE && event->type != TKUI_SDL_EVENT_POINTER_DOWN &&
         event->type != TKUI_SDL_EVENT_POINTER_UP) ||
        !tkui_core_point_to_pixels(event->x,
                                   event->y,
                                   window->size.width,
                                   window->size.height,
                                   window->size.pixel_width,
                                   window->size.pixel_height,
                                   &x,
                                   &y) ||
        !tkui_core_button_parts_layout(
            &node->state.layout_bounds, tkui_sdl_app_px(window, 32), &parts))
    {
        return 0;
    }
    return x >= parts.menu.left;
}

/**
 * @brief Map the SDL coordinates to the drawn text box buttons.
 * @param widget A live placed field, not NULL.
 * @param window Owner window with actual size, not NULL.
 * @param x The horizontal coordinate in units of the SDL window.
 * @param y Vertical coordinate in units of the SDL window.
 * @return 0 for ComboBox arrow or NumberBox decrease, 1 for increase, otherwise -1.
 */
int tkui_sdl_app_edit_button_at(tkui_widget *widget, tkui_window *window, float x, float y)
{
    int32_t px, py;
    const tkui_core_rect *bounds = &widget->state.layout_bounds;
    if ((widget->state.kind != TKUI_COMBO_BOX && widget->state.kind != TKUI_NUMBER_BOX) ||
        !tkui_core_point_to_pixels(x,
                                   y,
                                   window->size.width,
                                   window->size.height,
                                   window->size.pixel_width,
                                   window->size.pixel_height,
                                   &px,
                                   &py))
    {
        return -1;
    }
    if (widget->state.kind == TKUI_NUMBER_BOX)
    {
        tkui_core_rect down, up;
        tkui_sdl_app_number_parts(widget, &down, &up);
        return tkui_core_number_hit(&down, &up, px, py);
    }
    /* The arrow of the compact ComboBox is limited by the component's width. */
    if (px >= bounds->left && (int64_t)px >= (int64_t)bounds->right - tkui_sdl_app_px(window, 28) &&
        px < bounds->right && py >= bounds->top && py < bounds->bottom)
    {
        return 0;
    }
    return -1;
}

/**
 * @brief Launches a public menu button/Toolbar outside of the SDK input, keeping the router guards.
 * @param node Live button under lifetime guard; not NULL.
 * @param window Live owner router; not NULL, gets a display error.
 * @return Returns nothing; synchronous SDL watches remain protected by the presenter itself.
 */
static void app_button_open_menu(tkui_widget *node, tkui_window *window)
{
    tkui_app *app = node->state.app;
    int transaction = sdl_app_transaction, busy = app->busy;
    sdl_app_transaction = 0;
    app->busy = 0;
    window->input_status = node->state.tool_bar.internal && node->state.parent &&
                                   node->state.parent->state.kind == TKUI_TOOL_BAR
                               ? tkui_tool_bar_show_overflow(node->state.parent)
                               : tkui_button_show_menu(node);
    app->busy = busy;
    sdl_app_transaction = transaction;
}
#endif

/**
 * @brief Passes input to controllers, Toolbar group and Ctrl-commands of tabs.
 * @param item Borrowed node under dispatch_depth and SDK guard; not NULL.
 * @param notice The type of notification router.
 * @param event Borrowed snapshot or NULL outside EVENT.
 * @param context Borrowed live canvas; not NULL.
 * @return A non-zero value absorbs the command; the pointer down remains to the common router.
 */
static int app_input_notify_local(void *item,
                                  tkui_sdl_input_notice notice,
                                  const tkui_sdl_event *event,
                                  void *context)
{
    tkui_widget *node = (tkui_widget *)item;
    tkui_window *window = (tkui_window *)context;
    int handled = 0, redraw = notice != TKUI_SDL_INPUT_EVENT;
#ifdef TACTIK_SDL_APP_TEXT
    if (notice == TKUI_SDL_INPUT_FOCUS_LOST &&
        node->state.app->data_drag.source_id == node->state.id)
    {
        /* Cancel disconnects the packet before callbacks, so the nested finish does not repeat the action. */
        tkui_sdl_app_data_drag_cancel_branch(node);
        if (node->state.dead || window->state.dead)
        {
            return 1;
        }
    }
    if (notice == TKUI_SDL_INPUT_EVENT && event && event->type == TKUI_SDL_EVENT_POINTER_DOWN &&
        event->button == TKUI_SDL_BUTTON_LEFT && (node->list || node->tree))
    {
        /* The source is copied to any focus/CHANGE of the regular list/tree controller. */
        tkui_sdl_app_data_drag_down(node, event, window);
        if (window->input_status != TKUI_OK || node->state.dead || window->state.dead)
        {
            return 1;
        }
    }
    if (node->state.parent && node->state.parent->state.kind == TKUI_TOOL_BAR)
    {
        tkui_widget *target;
        if (notice == TKUI_SDL_INPUT_FOCUS_GAINED)
        {
            node->state.parent->state.tool_bar.focus_id = node->state.id;
        }
        if (node->state.tool_bar.internal &&
            (notice == TKUI_SDL_INPUT_ACTIVATE ||
             (notice == TKUI_SDL_INPUT_EVENT && event && event->type == TKUI_SDL_EVENT_KEY_DOWN &&
              event->key == TKUI_SDL_KEY_DOWN &&
              !(event->modifiers &
                (TKUI_SDL_MOD_CONTROL | TKUI_SDL_MOD_ALT | TKUI_SDL_MOD_SUPER)))))
        {
            app_button_open_menu(node, window);
            return 1;
        }
        target =
            notice == TKUI_SDL_INPUT_EVENT ? tkui_sdl_app_toolbar_key_target(node, event) : NULL;
        if (target)
        {
            window->input_status =
                app_sdl_status(tkui_sdl_input_focus(&window->input, target->state.id));
            return 1;
        }
    }
    if (notice == TKUI_SDL_INPUT_EVENT && event &&
        (event->type == TKUI_SDL_EVENT_KEY_DOWN || event->type == TKUI_SDL_EVENT_KEY_UP) &&
        (event->modifiers & TKUI_SDL_MOD_CONTROL) &&
        !(event->modifiers & (TKUI_SDL_MOD_ALT | TKUI_SDL_MOD_SUPER)) &&
        (event->key == TKUI_SDL_KEY_TAB || event->key == TKUI_SDL_KEY_F4))
    {
        tkui_widget *ancestor;
        /* The nearest bar gets the shortcut before the child editor and nested controls. */
        for (ancestor = node; ancestor; ancestor = ancestor->state.parent)
        {
            if (ancestor->tab)
            {
                return tkui_sdl_app_tab_notify(ancestor, notice, event, window);
            }
        }
    }
    if (notice == TKUI_SDL_INPUT_FOCUS_GAINED && window->combo_restore_focus != node->state.id)
    {
        /* Explicit switching to another field cancels the delayed return from the previous popup. */
        window->combo_restore_focus = 0;
    }

    if (node->state.kind == TKUI_SCROLL_VIEW)
    {
        return tkui_sdl_app_scroll_notify(node, notice, event, window);
    }
    if (node->code)
    {
        return tkui_sdl_code_notify(node, notice, event, window);
    }
    if (node->state.kind == TKUI_RATING_CONTROL)
    {
        return tkui_sdl_app_rating_notify(node, notice, event, window);
    }
    if (node->state.kind == TKUI_SPLITTER)
    {
        return tkui_sdl_app_splitter_notify(node, notice, event, window);
    }
    if (node->slider)
    {
        return tkui_sdl_app_slider_notify(node, notice, event, window);
    }
    if (node->chart)
    {
        return tkui_sdl_app_chart_notify(node, notice, event, window);
    }
    if (node->list)
    {
        handled = tkui_sdl_app_list_text_notify(node, notice, event, window);
        if (!handled && !node->state.dead && notice == TKUI_SDL_INPUT_EVENT && event)
        {
            handled = event->type == TKUI_SDL_EVENT_KEY_DOWN
                          ? tkui_sdl_app_list_key(node, event, window)
                          : tkui_sdl_app_list_pointer(node, event, window);
        }
        if (!node->state.dead)
        {
            tkui_sdl_app_list_motion(node, tkui_sdl_ticks(), NULL, 0);
            tkui_sdl_canvas_invalidate(window->canvas, &node->state.layout_bounds);
        }
        return handled;
    }
    if (node->breadcrumb)
    {
        return tkui_sdl_app_breadcrumb_notify(node, notice, event, window);
    }
    if (node->calendar)
    {
        return tkui_sdl_app_calendar_notify(node, notice, event, window);
    }
    if (node->picker)
    {
        return tkui_sdl_app_picker_notify(node, notice, event, window);
    }
    if (node->tab)
    {
        return tkui_sdl_app_tab_notify(node, notice, event, window);
    }
    if (node->tree)
    {
        return tkui_sdl_app_tree_notify(node, notice, event, window);
    }
    if (node->menu_bar)
    {
        return tkui_sdl_app_menu_bar_notify(node, notice, event, window);
    }
    if (tkui_sdl_app_choice_kind(node->state.kind) || node->state.kind == TKUI_TOGGLE_SWITCH)
    {
        if (notice == TKUI_SDL_INPUT_ACTIVATE)
        {
            app_choice_activate(node);
            return 0;
        }
        if (node->state.kind == TKUI_RADIO_BUTTON && notice == TKUI_SDL_INPUT_EVENT && event &&
            event->type == TKUI_SDL_EVENT_KEY_DOWN &&
            (event->key == TKUI_SDL_KEY_LEFT || event->key == TKUI_SDL_KEY_RIGHT ||
             event->key == TKUI_SDL_KEY_UP || event->key == TKUI_SDL_KEY_DOWN))
        {
            app_choice_arrow(node, event, window);
            return 1;
        }
    }
    if (node->button && tkui_sdl_app_button_menu_kind(node->state.kind) && event)
    {
        int part = app_button_part(node, window, event);
        int split = node->state.kind != TKUI_DROP_DOWN_BUTTON;
        if (notice == TKUI_SDL_INPUT_EVENT && event->type == TKUI_SDL_EVENT_KEY_DOWN &&
            (event->key == TKUI_SDL_KEY_F4 ||
             (event->key == TKUI_SDL_KEY_DOWN && (event->modifiers & TKUI_SDL_MOD_ALT))))
        {
            if (!event->repeat)
            {
                app_button_open_menu(node, window);
            }
            return 1;
        }
        if (event->type == TKUI_SDL_EVENT_POINTER_MOVE ||
            event->type == TKUI_SDL_EVENT_POINTER_DOWN || event->type == TKUI_SDL_EVENT_POINTER_UP)
        {
            int changed_part = node->button->hover_part != part;
            redraw |= node->button->hover_part != part;
            node->button->hover_part = part;
            if (notice == TKUI_SDL_INPUT_EVENT && event->type == TKUI_SDL_EVENT_POINTER_DOWN &&
                event->button == TKUI_SDL_BUTTON_LEFT)
            {
                node->button->pressed_part = part;
            }
            if (split && window->input.captured == node->state.id &&
                node->button->pressed_part != part)
            {
                node->state.pressed = 0;
                redraw = 1;
                handled = event->type == TKUI_SDL_EVENT_POINTER_UP;
            }
            if (split && changed_part && notice == TKUI_SDL_INPUT_EVENT &&
                event->type == TKUI_SDL_EVENT_POINTER_MOVE && node->state.hover &&
                node->state.button.click_mode == TKUI_CLICK_HOVER)
            {
                /* Entering another part of the already named Split is a separate HOVER action. */
                tkui_sdl_app_motion_update(node, (uint32_t)tkui_sdl_ticks());
                tkui_sdl_canvas_invalidate(window->canvas, &node->state.layout_bounds);
                return app_input_notify_local(node, TKUI_SDL_INPUT_ACTIVATE, event, window);
            }
        }
        else if (notice == TKUI_SDL_INPUT_EVENT && event->type == TKUI_SDL_EVENT_KEY_DOWN &&
                 (event->key == TKUI_SDL_KEY_ENTER || event->key == ' '))
        {
            node->button->pressed_part = 0;
        }
    }
    if (node->button && notice == TKUI_SDL_INPUT_ACTIVATE)
    {
        tkui_widget *attached = (tkui_widget *)tkui_core_tree_find(
            &tkui_sdl_app_tree, window, node->state.button_menu_id);
        if (node->state.kind == TKUI_DROP_DOWN_BUTTON ||
            ((node->state.kind != TKUI_SPLIT_BUTTON &&
              node->state.kind != TKUI_TOGGLE_SPLIT_BUTTON) &&
             attached && attached->state.kind == TKUI_MENU_FLYOUT) ||
            (tkui_sdl_app_button_menu_kind(node->state.kind) &&
             app_button_part(node, window, event)))
        {
            app_button_open_menu(node, window);
            return 0;
        }
        /* The router and the overflow menu perform the same basic action. */
        tkui_sdl_app_button_invoke(node);
        app_repeat_sync(node, window, tkui_sdl_ticks(), 1);
    }
    if (node->edit)
    {
        if (node->state.kind == TKUI_COMBO_BOX)
        {
            int result = tkui_sdl_app_combo_notify(node, notice, event, window);
            if (result >= 0)
            {
                return result;
            }
        }
        if (node->state.kind == TKUI_NUMBER_BOX &&
            tkui_sdl_app_number_pointer(node, notice, event, &handled))
        {
            return handled;
        }
        return app_edit_notify(node, notice, event, window);
    }
    if (node->label && node->label->control)
    {
        tkui_status status = TKUI_OK;
        unsigned actions = 0;
        if (notice == TKUI_SDL_INPUT_EVENT)
        {
            int padding = tkui_sdl_app_px(window,
                                          node->state.style.override_mask & TKUI_STYLE_PADDING
                                              ? node->state.style.padding
                                              : node->state.layout.padding);
            status = tkui_sdl_label_prepare(node->label->control,
                                            &node->state.layout_bounds,
                                            padding,
                                            padding,
                                            (tkui_text_alignment)node->state.text_align,
                                            TKUI_LABEL_WRAP_UNICODE);
            if (status == TKUI_OK)
            {
                status = tkui_sdl_label_handle(node->label->control, event, &actions);
            }
        }
        else if (notice == TKUI_SDL_INPUT_FOCUS_GAINED || notice == TKUI_SDL_INPUT_FOCUS_LOST)
        {
            status =
                tkui_sdl_label_focus(node->label->control, notice == TKUI_SDL_INPUT_FOCUS_GAINED);
        }
        else if (notice == TKUI_SDL_INPUT_REDRAW && !node->state.pressed)
        {
            status = tkui_sdl_label_cancel_pointer(node->label->control);
        }
        if (status != TKUI_OK)
        {
            window->input_status = status;
        }
        handled = (actions & TKUI_SDL_LABEL_HANDLED) != 0;
        redraw = redraw || (actions & TKUI_SDL_LABEL_SELECTION);
    }
#else
    (void)event;
#endif
    if (redraw)
    {
#ifdef TACTIK_SDL_APP_TEXT
        if (node->button)
        {
            app_repeat_sync(node, window, tkui_sdl_ticks(), 0);
        }
#endif
        /* The input has already changed flags; the visual target starts at the time of the router notification. */
        tkui_sdl_app_motion_update(node, (uint32_t)tkui_sdl_ticks());
        tkui_sdl_canvas_invalidate(window->canvas, &node->state.layout_bounds);
    }
    return handled;
}

/**
 * @brief Deliver input, cancels a failed pending drag, and passes the wheel to the ancestors.
 * @param item Borrowed live router node, not NULL.
 * @param notice Notification to the router.
 * @param event Borrowed snapshot or NULL outside EVENT.
 * @param context Borrowed held window, not NULL.
 * @return 1 for the absorbed command; getting focus opens the element in the viewport.
 */
static int app_input_notify(void *item,
                            tkui_sdl_input_notice notice,
                            const tkui_sdl_event *event,
                            void *context)
{
    int handled = app_input_notify_local(item, notice, event, context);
#ifdef TACTIK_SDL_APP_TEXT
    tkui_widget *node = (tkui_widget *)item;
    tkui_window *window = (tkui_window *)context;
    if (window->input_status != TKUI_OK && node->state.app->data_drag.source_id == node->state.id)
    {
        /* Failure of the ordinary DOWN after the snapshot does not leave the hidden packet and pointer capture. */
        tkui_status failed = window->input_status;
        tkui_sdl_app_data_drag_cancel_branch(node);
        window->input_status = failed;
    }
    if (!node->state.dead && !window->state.dead && window->input_status == TKUI_OK)
    {
        if (!handled && notice == TKUI_SDL_INPUT_EVENT && event &&
            event->type == TKUI_SDL_EVENT_WHEEL && node->state.parent && node->state.parent->tree &&
            node->state.parent->tree->edit_control == node)
        {
            /* The wheel above the inline field belongs to the tree and silently terminates its session. */
            handled = tkui_sdl_app_tree_notify(node->state.parent, notice, event, window);
        }
        if (!handled && notice == TKUI_SDL_INPUT_EVENT && event &&
            event->type == TKUI_SDL_EVENT_WHEEL)
        {
            handled = tkui_sdl_app_scroll_wheel(node, event, window);
        }
        if (notice == TKUI_SDL_INPUT_FOCUS_GAINED && window->input.focused == node->state.id)
        {
            tkui_sdl_app_scroll_reveal_focus(node);
        }
    }
#endif
    return handled;
}

/**
 * @brief Selects the shape of the pointer for the gesture, text, input field buttons, and line number area.
 * @param window Borrowed UI thread window; non-NULL, closed is allowed.
 * @return OK or SDL error; does not change cursor of another window and does not call callbacks.
 */
tkui_status tkui_sdl_app_refresh_cursor(tkui_window *window)
{
    tkui_sdl_cursor_kind kind = TKUI_SDL_CURSOR_DEFAULT;
    tkui_status status;
    int previous = sdl_app_transaction;
    if (window->state.dead || !window->native)
    {
        return TKUI_OK;
    }
#ifdef TACTIK_SDL_APP_TEXT
    if (window->state.app->data_drag.active &&
        (window->state.app->data_drag_window == window->state.id ||
         window->state.app->data_drag_target_window == window->state.id))
    {
        kind = window->state.app->data_drag.accepted ? TKUI_SDL_CURSOR_CROSS : TKUI_SDL_CURSOR_NO;
    }
    else
    {
        tkui_widget *node =
            (tkui_widget *)tkui_core_tree_find(&tkui_sdl_app_tree, window, window->input.captured);
        if ((!node || node->state.kind != TKUI_SPLITTER || !node->splitter.dragging) &&
            (!node || !node->list ||
             (node->state.list.header_mode != TKUI_SDL_LIST_HEADER_DRAGGING &&
              !tkui_sdl_app_list_resize_cursor(node, window))))
        {
            node = (tkui_widget *)tkui_core_tree_find(
                &tkui_sdl_app_tree, window, window->input.hovered);
        }
        if (node && !node->state.dead && tkui_core_tree_enabled(&tkui_sdl_app_tree, node) &&
            tkui_core_tree_visible(&tkui_sdl_app_tree, node, NULL, NULL))
        {
            if (node->state.kind == TKUI_SPLITTER)
            {
                kind = node->splitter.orientation == TKUI_VERTICAL
                           ? TKUI_SDL_CURSOR_RESIZE_VERTICAL
                           : TKUI_SDL_CURSOR_RESIZE_HORIZONTAL;
            }
            else if (node->list && window->input.captured == node->state.id &&
                     node->state.list.header_mode == TKUI_SDL_LIST_HEADER_DRAGGING)
            {
                kind = TKUI_SDL_CURSOR_MOVE;
            }
            else if (node->list && tkui_sdl_app_list_resize_cursor(node, window))
            {
                kind = TKUI_SDL_CURSOR_RESIZE_HORIZONTAL;
            }
            else if (node->state.kind == TKUI_HYPERLINK_BUTTON)
            {
                kind = TKUI_SDL_CURSOR_POINTER;
            }
            else if (node->code)
            {
                size_t line, byte;
                int32_t x, y;
                int gutter;
                /* The border of the text area and the left panel is measured in frame pixels. */
                if (tkui_core_point_to_pixels(window->input.pointer_x,
                                              window->input.pointer_y,
                                              window->size.width,
                                              window->size.height,
                                              window->size.pixel_width,
                                              window->size.pixel_height,
                                              &x,
                                              &y) &&
                    tkui_code_view_hit(node->code->view, x, y, &line, &byte, &gutter, NULL) &&
                    gutter == TKUI_CODE_GUTTER_NONE)
                {
                    kind = TKUI_SDL_CURSOR_TEXT;
                }
            }
            else if ((node->edit &&
                      (node->state.kind != TKUI_COMBO_BOX || node->state.combo.editable) &&
                      tkui_sdl_app_edit_button_at(
                          node, window, window->input.pointer_x, window->input.pointer_y) < 0) ||
                     (node->label && node->label->control))
            {
                kind = TKUI_SDL_CURSOR_TEXT;
            }
        }
    }
#endif
    /* Creating/selecting a system cursor can also be entered in the window callbacks SDK. */
    sdl_app_transaction = 1;
    status = app_sdl_status(tkui_sdl_window_set_cursor(window->native, kind));
    sdl_app_transaction = previous;
    return status;
}

/**
 * @brief Conciliates router, drag and cursor under SDK/lifetime guard without local garbage collection.
 * @param window Borrowed UI thread window; not NULL, empty input allowed before initialize.
 * @return OK or router/controller error; completion of inline input may cause callbacks. The
 *     external transaction remains the owner of the deferred cleanup after the function
 *     returns.
 */
tkui_status tkui_sdl_app_refresh_input(tkui_window *window)
{
    int previous = sdl_app_transaction;
    tkui_app *app = window->state.app;
    tkui_status status;
    if (!window->input.window)
    {
        return TKUI_OK;
    }
    if (app->state.dispatch_depth == INT_MAX)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    /* We keep participants also after the internal guard router, until the end of cancellation and motion. */
    ++app->state.dispatch_depth;
    window->input_status = TKUI_OK;
    window->input.visible = window->state.visible;
    sdl_app_transaction = 1;
    status = app_sdl_status(tkui_sdl_input_refresh(&window->input));
    if (status == TKUI_OK)
    {
        status = window->input_status;
    }
    if (status == TKUI_OK && window->state.app->data_drag.payload &&
        window->state.app->data_drag_window == window->state.id &&
        window->input.captured != window->state.app->data_drag.source_id)
    {
        /* Refresh could remove capture after changing availability or geometry of the source. */
        tkui_sdl_app_data_drag_cancel_branch(window);
    }
    if (status == TKUI_OK)
    {
        status = tkui_sdl_app_motion_frame(window, tkui_sdl_ticks(), NULL);
    }
    if (status == TKUI_OK)
    {
        status = tkui_sdl_app_refresh_cursor(window);
    }
    sdl_app_transaction = previous;
    --app->state.dispatch_depth;
    return status;
}

/**
 * @brief Saves the result only in the UI thread, excluding the record from the worker stream.
 * @param app Borrowed live application or NULL.
 * @param status The result of the operation.
 * @return Passed status; if NULL/foreign stream, application memory is not read or changed.
 */
tkui_status tkui_sdl_app_remember(tkui_app *app, tkui_status status)
{
    if (app && tkui_sdl_check_thread() == TKUI_SDL_OK)
    {
        app->state.last_status = status;
    }
    return status;
}

/**
 * @brief Checks the stream before reading fields and rejects the change during the SDK transaction.
 * @param app Borrowed application or NULL.
 * @return OK or ARGUMENT/THREAD/PLATFORM; no change in status.
 */
tkui_status tkui_sdl_app_check(const tkui_app *app)
{
    tkui_status status;
    if (!app)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    status = app_sdl_status(tkui_sdl_check_thread());
    if (status != TKUI_OK)
    {
        return status;
    }
    return app->busy || app->state.destroying || sdl_app_transaction ? TKUI_ERROR_ARGUMENT
                                                                     : TKUI_OK;
}

/**
 * @brief Checks the appearance and vividness of the window after checking the UI thread.
 * @param window The borrowed window save record is either NULL.
 * @return OK or ARGUMENT/THREAD/PLATFORM; fields remain unchanged.
 */
static tkui_status app_window_check(const tkui_window *window)
{
    tkui_status status;
    if (!window)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    status = app_sdl_status(tkui_sdl_check_thread());
    if (status != TKUI_OK)
    {
        return status;
    }
    status = tkui_sdl_app_check(window->state.app);
    if (status != TKUI_OK)
    {
        return status;
    }
    return window->state.kind != TKUI_WINDOW || window->state.dead || !window->native
               ? TKUI_ERROR_ARGUMENT
               : TKUI_OK;
}

/**
 * @brief Extracts a window ready to be released or a disconnected subtree.
 * @param owner Borrowed tkui_app UI thread; not NULL.
 * @return The root of the subtree or NULL; only the window record is retained until the application is deleted.
 */
static void *app_take_node(void *owner)
{
    tkui_app *app = (tkui_app *)owner;
    tkui_widget *node = app->state.garbage;
    if (node)
    {
        app->state.garbage = node->state.next_garbage;
        node->state.next_garbage = NULL;
    }
    return node;
}

/**
 * @brief Releases the disconnected host, its icon and resources after the controllers SDK stops.
 * @param app The owner of the retired UI thread queue, not NULL.
 * @param node Owner node without children and active SDK controllers, not NULL; not window.
 * @return Returns nothing; the handler context is passed to the queue.
 */
static void app_dispose_widget(tkui_app *app, tkui_widget *node)
{
    tkui_events_retire(&app->state.retired, node->state.binding);
#ifdef TACTIK_SDL_APP_TEXT
    tkui_sdl_app_label_destroy(node->label);
    tkui_sdl_app_edit_destroy(node->edit);
    tkui_sdl_code_destroy(node->code);
    tkui_sdl_app_chart_destroy(node->chart);
    tkui_sdl_app_button_destroy(node->button);
    tkui_sdl_app_progress_destroy(node->progress);
    tkui_sdl_app_slider_destroy(node->slider);
    tkui_sdl_app_list_destroy(node->list);
    tkui_sdl_app_tree_destroy(node->tree);
    tkui_sdl_app_breadcrumb_destroy(node->breadcrumb);
    tkui_sdl_app_calendar_destroy(node->calendar);
    tkui_sdl_app_picker_destroy(node->picker);
    tkui_sdl_app_tab_destroy(node->tab);
    tkui_free(node->tab_icon);
    tkui_sdl_menu_bar_view_destroy(node->menu_bar);
    tkui_sdl_menu_bar_view_destroy(node->pending_menu_bar);
#endif
    /* The shared image buffer lives until all callbacks of the node are completed. */
    if (node->state.kind == TKUI_GIF_ANIMATION)
    {
        tkui_decoded_gif_destroy(node->state.gif.data);
    }
    else
    {
        tkui_free(node->state.picture.pixels);
    }
    tkui_free(node->text);
    tkui_free(node->tooltip);
    tkui_free(node->validation_error);
    tkui_core_menu_model_dispose(&node->state.menu);
    tkui_core_slider_model_dispose(&node->state.slider.ticks);
    tkui_core_combo_model_dispose(&node->combo_items);
    tkui_free(node->grid);
    tkui_free(node);
}

/**
 * @brief Releases the finished subtree without recursion after callbacks and SDK stops.
 * @param owner Borrowed tkui_app, owner of retired queue; not NULL.
 * @param item The extracted root is not NULL; only the window remains tombstone.
 * @return Returns nothing; contexts are passed to the general queue without calling destructors.
 */
static void app_dispose_node(void *owner, void *item)
{
    tkui_app *app = (tkui_app *)owner;
    tkui_widget *window = (tkui_widget *)item;
    tkui_widget *node = window->state.first_child;
    /* Before the bypass, remove first_child: when returning, the parent is ready to be released.
       Contexts are only passed retired and are not called during the bypass. */
    while (node)
    {
        if (node->state.first_child)
        {
            tkui_widget *child = node->state.first_child;
            node->state.first_child = NULL;
            node = child;
        }
        else
        {
            tkui_widget *next = node->state.next;
            tkui_widget *parent = node->state.parent;
            app_dispose_widget(app, node);
            node = next ? next : parent == window ? NULL : parent;
        }
    }
    if (window->state.kind != TKUI_WINDOW)
    {
        app_dispose_widget(app, window);
        return;
    }
    window->state.first_child = NULL;
    window->state.last_child = NULL;
    tkui_events_retire(&app->state.retired, window->state.binding);
    window->state.binding = NULL;
    tkui_free(window->text);
    window->text = NULL;
    tkui_free(window->tooltip);
    window->tooltip = NULL;
    tkui_free(window->validation_error);
    window->validation_error = NULL;
}

/**
 * @brief Extracts the removed handler before calling the user destructor.
 * @param owner Borrowed tkui_app UI thread; not NULL.
 * @return The owner record is either NULL; the queue no longer contains the extracted record.
 */
static void *app_take_binding(void *owner)
{
    return tkui_events_take_retired(&((tkui_app *)owner)->state.retired);
}

/**
 * @brief Releases the handler under the dispatch_depth hold by the common collector.
 * @param owner Unused borrowed application.
 * @param item The tkui_binding owner record; not NULL.
 * @return Returns nothing; context and record are released once.
 */
static void app_dispose_binding(void *owner, void *item)
{
    (void)owner;
    tkui_events_dispose((tkui_binding *)item);
}

/**
 * @brief Tests both queues for deferred deletion without user code.
 * @param owner Borrowed tkui_app UI thread; not NULL.
 * @return 1 if resources or processors are available, otherwise 0.
 */
static int app_has_garbage(void *owner)
{
    tkui_app *app = (tkui_app *)owner;
    return app->state.garbage != NULL || app->state.retired != NULL;
}

/**
 * @brief Stops the SDK from entering the subtree, saving the partial result for retry.
 * @param root Retained UI thread root under SDK guard, not NULL; dead allowed.
 * @return OK or SDK error; successfully removed controllers are reset immediately.
 */
static tkui_status app_release_controllers(tkui_widget *root)
{
#ifdef TACTIK_SDL_APP_TEXT
    tkui_status status;
    tkui_widget *node;
    for (node = root; node;
         node = (tkui_widget *)tkui_core_tree_next(&tkui_sdl_app_tree, node, root))
    {
        if (node->label)
        {
            status = tkui_sdl_label_destroy(node->label->control);
            if (status != TKUI_OK)
            {
                return status;
            }
            node->label->control = NULL;
        }
        if (node->code && node->code->session)
        {
            /* Complete the entry before releasing the window or submitting the SDK to another branch. */
            status = tkui_sdl_edit_session_destroy(node->code->session);
            if (status != TKUI_OK)
            {
                return status;
            }
            node->code->session = NULL;
        }
        if (node->edit)
        {
            status = tkui_sdl_edit_control_destroy(node->edit->control);
            if (status != TKUI_OK)
            {
                return status;
            }
            node->edit->control = NULL;
        }
        if (node->list)
        {
            status = tkui_sdl_edit_session_destroy(node->list->search_session);
            if (status != TKUI_OK)
            {
                return status;
            }
            node->list->search_session = NULL;
        }
        if (node->tree)
        {
            status = tkui_sdl_edit_session_destroy(node->tree->search_session);
            if (status != TKUI_OK)
            {
                return status;
            }
            node->tree->search_session = NULL;
        }
    }
#endif
#ifndef TACTIK_SDL_APP_TEXT
    (void)root;
#endif
    return TKUI_OK;
}

/**
 * @brief Prepares disconnected subtrees to the collector, keeping the branch callbacks added.
 * @param app Retained owner of UI thread under SDK/collector guard, not NULL.
 * @return OK or SDK error; the unready root remains first for retry.
 */
static tkui_status app_release_branches(tkui_app *app)
{
    while (app->pending_branches)
    {
        tkui_widget *root = app->pending_branches;
        tkui_widget **link;
        tkui_status status;
        tkui_sdl_app_data_drag_cancel_branch(root);
        status = app_release_controllers(root);
        if (status != TKUI_OK)
        {
            return status;
        }
        /* LEAVE could add a new head: remove the ready root from the current queue. */
        link = &app->pending_branches;
        while (*link && *link != root)
        {
            link = &(*link)->state.next_garbage;
        }
        if (*link)
        {
            *link = root->state.next_garbage;
        }
        root->state.next_garbage = app->state.garbage;
        app->state.garbage = root;
    }
    return TKUI_OK;
}

/**
 * @brief Disconnects system descendants and releases the closed window from active callbacks.
 * @param window Borrowed tombstone with close_pending; not NULL, UI thread under SDK guard.
 * @return OK or service error; partially released result allows retry.
 */
static tkui_status app_release_window(tkui_window *window)
{
    tkui_status status = app_async_collect(NULL, 0);
    tkui_window *child;
    void *native = NULL;
    if (status != TKUI_OK)
    {
        return status;
    }
    if (!window->close_pending)
    {
        /* Async FINISHED could have already released this tombstone record before the external collector. */
        return TKUI_OK;
    }
    /* SDL should not bypass logical closure and deferred cleanup of the windows it owns. */
    if (window->native && tkui_sdl_window_native_handle(window->native, &native) == TKUI_SDL_OK)
    {
        for (child = window->state.app->state.windows; child; child = child->state.next_window)
        {
            void *child_native = NULL;
            if (child != window && child->native &&
                tkui_sdl_window_native_handle(child->native, &child_native) == TKUI_SDL_OK &&
                SDL_GetWindowParent((SDL_Window *)child_native) == (SDL_Window *)native)
            {
                if (!SDL_SetWindowParent((SDL_Window *)child_native, NULL))
                {
                    return TKUI_ERROR_PLATFORM;
                }
            }
        }
    }
    tkui_sdl_app_data_drag_cancel_branch(window);
    status = tkui_sdl_app_menu_cancel_branch(window);
    if (status != TKUI_OK)
    {
        return status;
    }
    status = app_release_controllers(window);
    if (status != TKUI_OK)
    {
        return status;
    }
    status = app_sdl_status(tkui_sdl_canvas_destroy(window->canvas));
    if (status != TKUI_OK)
    {
        return status;
    }
    window->canvas = NULL;
#ifdef TACTIK_ACCESSIBILITY
    tkui_accessibility_detach(window);
#endif
    status = app_sdl_status(tkui_sdl_window_destroy(window->native));
    if (status != TKUI_OK)
    {
        return status;
    }
    window->native = NULL;
    window->close_pending = 0;
    window->state.next_garbage = window->state.app->state.garbage;
    window->state.app->state.garbage = window;
    return TKUI_OK;
}

/**
 * @brief Frees SDK resources and logical queues with general protection from nested collector.
 * @param app Borrowed live application UI thread; not NULL.
 * @return OK or error release SDK stored in app; nested build is postponed.
 */
static tkui_status app_collect(tkui_app *app)
{
    static const tkui_lifetime_ops operations = {
        app_take_node, app_dispose_node, app_take_binding, app_dispose_binding, app_has_garbage
    };
    if (app->state.dispatch_depth || app->state.collecting || sdl_app_async_cleanup)
    {
        return TKUI_OK;
    }
    {
        tkui_status status = app_async_collect(NULL, 0);
        if (status != TKUI_OK)
        {
            return tkui_sdl_app_remember(app, status);
        }
    }
    for (;;)
    {
        tkui_widget *window;
        tkui_status status = TKUI_OK;
        int previous_busy = app->busy, previous_transaction = sdl_app_transaction;
        /* Cleanup drag can deliver LEAVE outside SDK guard; the embedded setter does not release root. */
        app->state.collecting = 1;
        app->busy = 1;
        sdl_app_transaction = 1;
        status = app_release_branches(app);
        for (window = app->state.windows; status == TKUI_OK && window;
             window = window->state.next_window)
        {
            if (window->close_pending)
            {
                status = app_release_window(window);
                if (status != TKUI_OK)
                {
                    break;
                }
            }
        }
        app->busy = previous_busy;
        sdl_app_transaction = previous_transaction;
        app->state.collecting = 0;
        if (status != TKUI_OK)
        {
            return tkui_sdl_app_remember(app, status);
        }
        tkui_lifetime_collect(app, &app->state.dispatch_depth, &app->state.collecting, &operations);
        /* The binding destructor could delete a branch or close a window: stop the SDK first. */
        for (window = app->state.windows; window && !window->close_pending;
             window = window->state.next_window)
        {
        }
        if (!window && !app->pending_branches)
        {
            return TKUI_OK;
        }
    }
}

/**
 * @brief Closes the public change after widget calls and supports deferred close.
 * @param app Borrowed live owner of UI thread; not NULL.
 * @param status The main result of the operation that has priority over the collector error.
 * @return Final status; removed from callback widget handles may no longer be valid.
 */
tkui_status tkui_sdl_app_complete(tkui_app *app, tkui_status status)
{
    tkui_status collected = app_collect(app);
    return tkui_sdl_app_remember(app, status == TKUI_OK ? collected : status);
}

/**
 * @brief Accepts the disconnected branch under callbacks hold and removes the inactive input.
 * @param root Live disconnected root with parent saved, not NULL; window not allowed.
 * @return OK or ARGUMENT/SDK error; accepted branch remains dead until deferred cleanup.
 */
tkui_status tkui_sdl_app_retire_subtree(tkui_widget *root)
{
    tkui_widget *node;
    tkui_window *window;
    tkui_app *app;
    if (!root || root->state.dead || root->state.kind == TKUI_WINDOW || !root->state.parent ||
        root->state.parent->state.kind == TKUI_WINDOW || root->state.next)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    app = root->state.app;
    if (!app || !app->busy || !app->state.dispatch_depth || tkui_sdl_check_thread() != TKUI_SDL_OK)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    for (node = root->state.parent->state.first_child; node; node = node->state.next)
    {
        if (node == root)
        {
            return TKUI_ERROR_ARGUMENT;
        }
    }
    window = (tkui_window *)tkui_core_tree_root(&tkui_sdl_app_tree, root);
    /* The disconnected root is still alive: the package is released until dead and SDK cleanup. */
    tkui_sdl_app_data_drag_cancel_branch(root);
    if (root->state.dead)
    {
        return TKUI_OK;
    }
    tkui_sdl_app_motion_reset(root);
    for (node = root; node;
         node = (tkui_widget *)tkui_core_tree_next(&tkui_sdl_app_tree, node, root))
    {
        node->state.dead = 1;
    }
    root->state.next_garbage = app->pending_branches;
    app->pending_branches = root;
    /* The controllers are still alive, but resolve no longer outputs a branch: it doesn't need focus callbacks. */
    return window && !window->state.dead ? tkui_sdl_app_refresh_input(window) : TKUI_OK;
}

/**
 * @brief Checks the logical event source before reading the binding.
 * @param widget Borrowed live handle of UI thread or NULL.
 * @return OK or ARGUMENT/THREAD/PLATFORM; the other thread does not read the handle field.
 */
tkui_status tkui_sdl_app_widget_check(tkui_widget *widget)
{
    tkui_status status;
    if (!widget)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    status = app_sdl_status(tkui_sdl_check_thread());
    if (status != TKUI_OK)
    {
        return status;
    }
    status = tkui_sdl_app_check(widget->state.app);
    if (status == TKUI_OK && widget->state.dead)
    {
        status = TKUI_ERROR_ARGUMENT;
    }
    return tkui_sdl_app_remember(widget->state.app, status);
}

/**
 * @brief Keeps the common registry and application tree before returning user callbacks.
 * @param app Borrowed live application UI thread; not NULL.
 * @return Returns nothing; the pair dispatch_end is required.
 */
void tkui_sdl_app_dispatch_begin(tkui_app *app)
{
    ++sdl_app_dispatching;
    ++app->state.dispatch_depth;
}

/**
 * @brief Unholds the tree and then releases the deferred SDK/logical resources.
 * @param app Borrowing application after dispatch_begin; not NULL.
 * @param status The main result of the operation.
 * @return The result collector if the operation is successful, otherwise the initial status.
 */
tkui_status tkui_sdl_app_dispatch_end(tkui_app *app, tkui_status status)
{
    --app->state.dispatch_depth;
    status = tkui_sdl_app_complete(app, status);
    --sdl_app_dispatching;
    return status;
}

/**
 * @brief Creates a container or text component atomically in the window tree.
 * @param parent A live window or UI thread container; the window is redirected to its root.
 * @param kind Supported SDL view, including Toolbar, layout, text, buttons and menus.
 * @param text Copyable UTF-8, ComboBox has an empty selection hint. Limit 65536 bytes except
 *     CodeEditor; for containers without text, allow NULL.
 * @param initial_value The ProgressBar/Spinner/Slider value (0..100) or the checked Splitter axis.
 * @param rows Number of rows 1..1024 for Grid/Form, zero for other types.
 * @param columns Number of columns 1..1024 for Grid/Form, zero for other types.
 * @return Borrowing node is either NULL on check/memory/measurement error; failure does not waste ID.
 */
static tkui_widget *app_create_widget_value(tkui_widget *parent,
                                            tkui_widget_kind kind,
                                            const char *text,
                                            int initial_value,
                                            int rows,
                                            int columns)
{
    tkui_status status = tkui_sdl_app_widget_check(parent);
    tkui_widget *node;
    tkui_app *app;
    tkui_window *window;
    int tab_transaction = kind == TKUI_TAB_VIEW || kind == TKUI_TAB_VIEW_ITEM ||
                          kind == TKUI_TOOL_BAR || kind == TKUI_CALENDAR ||
                          kind == TKUI_DATE_PICKER || kind == TKUI_CALENDAR_DATE_PICKER ||
                          kind == TKUI_TIME_PICKER;
    int allocated_ids = kind == TKUI_TOOL_BAR ? 2 : 1;
    tkui_widget *ancestor;
    if (status != TKUI_OK)
    {
        return NULL;
    }
    app = parent->state.app;
    if (parent->state.kind == TKUI_WINDOW)
    {
        parent = parent->state.first_child;
    }
    if (!parent ||
        (parent->state.kind != TKUI_COLUMN_LAYOUT && parent->state.kind != TKUI_ROW_LAYOUT &&
         parent->state.kind != TKUI_SPLITTER && parent->state.kind != TKUI_SCROLL_VIEW &&
         parent->state.kind != TKUI_TAB_VIEW_ITEM &&
         !(parent->state.kind == TKUI_TOOL_BAR &&
           (tkui_core_button_is_kind(kind) || kind == TKUI_SPACER || kind == TKUI_MENU_FLYOUT)) &&
         !(parent->state.kind == TKUI_TAB_VIEW && kind == TKUI_TAB_VIEW_ITEM) && !parent->grid &&
         !(parent->state.kind == TKUI_BREADCRUMB_BAR && kind == TKUI_MENU_FLYOUT) &&
         !(parent->state.kind == TKUI_LIST_VIEW && kind == TKUI_EDIT_LINE &&
           parent->state.list.edit_starting) &&
         !(parent->state.kind == TKUI_TREE_VIEW && kind == TKUI_EDIT_LINE &&
           parent->state.tree_view.edit_starting)))
    {
        tkui_sdl_app_remember(app, TKUI_ERROR_ARGUMENT);
        return NULL;
    }
    if (kind == TKUI_TAB_VIEW_ITEM && parent->state.kind != TKUI_TAB_VIEW)
    {
        tkui_sdl_app_remember(app, TKUI_ERROR_ARGUMENT);
        return NULL;
    }
    if (((kind == TKUI_GRID_LAYOUT || kind == TKUI_FORM_LAYOUT) &&
         (!tkui_sdl_app_grid_dimensions_valid(rows, columns) ||
          (kind == TKUI_FORM_LAYOUT && columns != 2))) ||
        (parent->grid && kind != TKUI_MENU_FLYOUT && !tkui_sdl_app_grid_resolve(parent, 1)))
    {
        tkui_sdl_app_remember(app, TKUI_ERROR_ARGUMENT);
        return NULL;
    }
    if (parent->state.kind == TKUI_SPLITTER && kind != TKUI_MENU_FLYOUT)
    {
        tkui_widget *child;
        int count = 0;
        /* The menu does not occupy the panel, the hidden ordinary child retains its slot. */
        for (child = parent->state.first_child; child; child = child->state.next)
        {
            if (!child->state.dead && child->state.kind != TKUI_MENU_FLYOUT)
            {
                ++count;
            }
        }
        if (count >= 2)
        {
            tkui_sdl_app_remember(app, TKUI_ERROR_ARGUMENT);
            return NULL;
        }
    }
    for (ancestor = parent; ancestor; ancestor = ancestor->state.parent)
    {
        if (ancestor->state.kind == TKUI_TAB_VIEW || ancestor->state.kind == TKUI_TOOL_BAR)
        {
            tab_transaction = 1;
            break;
        }
    }
    if (app->state.last_widget_id > UINT64_MAX - allocated_ids)
    {
        tkui_sdl_app_remember(app, TKUI_ERROR_MEMORY);
        return NULL;
    }
    if (kind == TKUI_LABEL || kind == TKUI_BADGE || kind == TKUI_EDIT_LINE ||
        kind == TKUI_CODE_EDITOR || kind == TKUI_CHART || kind == TKUI_NUMBER_BOX ||
        kind == TKUI_COMBO_BOX || tkui_core_button_is_kind(kind) ||
        tkui_sdl_app_choice_kind(kind) || kind == TKUI_TOGGLE_SWITCH || kind == TKUI_MENU_BAR ||
        kind == TKUI_PROGRESS_BAR || kind == TKUI_PROGRESS_SPINNER || kind == TKUI_SLIDER ||
        kind == TKUI_PICTURE_BOX || kind == TKUI_GIF_ANIMATION || kind == TKUI_LIST_VIEW ||
        kind == TKUI_LIST_BOX || kind == TKUI_TREE_VIEW || kind == TKUI_BREADCRUMB_BAR ||
        kind == TKUI_SPLITTER || kind == TKUI_RATING_CONTROL || kind == TKUI_SCROLL_VIEW ||
        kind == TKUI_TAB_VIEW || kind == TKUI_TAB_VIEW_ITEM || kind == TKUI_TOOL_BAR ||
        kind == TKUI_CALENDAR || kind == TKUI_DATE_PICKER || kind == TKUI_CALENDAR_DATE_PICKER ||
        kind == TKUI_TIME_PICKER)
    {
        /* The explicit NULL check preserves the strict Release-assembly when inlining factories layout. */
        if (!text || !tkui_utf8_validate(text))
        {
            tkui_sdl_app_remember(app, TKUI_ERROR_ARGUMENT);
            return NULL;
        }
        if (kind != TKUI_CODE_EDITOR && strlen(text) > 65536)
        {
            tkui_sdl_app_remember(app, TKUI_ERROR_FORMAT);
            return NULL;
        }
#ifndef TACTIK_SDL_APP_TEXT
        tkui_sdl_app_remember(app, TKUI_ERROR_UNSUPPORTED);
        return NULL;
#endif
    }
    node = (tkui_widget *)tkui_alloc(sizeof(*node));
    if (!node)
    {
        tkui_sdl_app_remember(app, TKUI_ERROR_MEMORY);
        return NULL;
    }
    window = (tkui_window *)tkui_core_tree_root(&tkui_sdl_app_tree, parent);
    app->busy = 1;
    sdl_app_transaction = 1;
    tkui_widget_state_init(&node->state, app, NULL, kind, app->state.last_widget_id + 1);
    if (kind == TKUI_LIST_VIEW || kind == TKUI_LIST_BOX || kind == TKUI_TREE_VIEW ||
        ((kind == TKUI_PROGRESS_SPINNER || kind == TKUI_CHART) && *text))
    {
        /* The node owns the accessible description or the empty collection caption. */
        size_t bytes = strlen(text) + 1;
        node->text = (char *)tkui_alloc(bytes);
        if (!node->text)
        {
            status = TKUI_ERROR_MEMORY;
            goto failure;
        }
        memcpy(node->text, text, bytes);
    }
    if (parent->state.kind == TKUI_TOOL_BAR && tkui_core_button_is_kind(kind))
    {
        /* The quiet version matches the native panel and preserves subsequent overrides. */
        node->state.button.variant = TKUI_BUTTON_SUBTLE;
    }
    if (parent->state.kind == TKUI_LIST_VIEW || parent->state.kind == TKUI_TREE_VIEW)
    {
        /* The internal editor is published hidden until the full session is prepared. */
        node->state.visible = 0;
    }
    if (kind == TKUI_GRID_LAYOUT || kind == TKUI_FORM_LAYOUT)
    {
        node->grid = tkui_sdl_app_grid_allocate(rows, columns, kind == TKUI_FORM_LAYOUT);
        if (!node->grid)
        {
            status = TKUI_ERROR_MEMORY;
            goto failure;
        }
    }
    if (kind == TKUI_PROGRESS_BAR || kind == TKUI_PROGRESS_SPINNER || kind == TKUI_SLIDER)
    {
        node->state.value = initial_value < 0 ? 0 : initial_value > 100 ? 100 : initial_value;
    }
    if (kind == TKUI_SPLITTER)
    {
        tkui_core_splitter_init(&node->splitter);
        node->splitter.orientation = (tkui_orientation)initial_value;
        node->state.focus_policy = TKUI_FOCUS_STRONG;
    }
    if (kind == TKUI_SCROLL_VIEW)
    {
        node->scroll.axes = 3;
        /* The container keeps NONE by default; Tab continues to move between form fields. */
        node->state.layout.gap = app->state.effective_theme.spacing;
    }
    if (kind == TKUI_RATING_CONTROL)
    {
        tkui_core_rating_init(&node->rating);
    }
    if (kind == TKUI_SPACER)
    {
        node->state.layout.grow = 1;
        if (parent->state.kind == TKUI_TOOL_BAR)
        {
            /* The separator gets the final measures before the first general layout. */
            node->state.tool_bar.separator = 1;
            node->state.layout.grow = 0;
            node->state.layout.width = 9;
            node->state.layout.height = TKUI_FILL;
        }
    }
    else if (kind == TKUI_MENU_FLYOUT)
    {
        /* The command owner is not a regular layout string and does not require text resources. */
        node->state.visible = 0;
    }
#ifdef TACTIK_SDL_APP_TEXT
    if (kind == TKUI_TOOL_BAR)
    {
        status = tkui_sdl_app_toolbar_prepare(node, window);
        if (status != TKUI_OK)
        {
            goto failure;
        }
    }
    else if (kind == TKUI_TAB_VIEW)
    {
        status = tkui_sdl_app_tab_stage(node,
                                        &app->state.effective_theme,
                                        window->size.display_scale,
                                        app->state.high_contrast);
        if (status != TKUI_OK)
        {
            goto failure;
        }
        tkui_sdl_app_tab_finish(node, 1);
        node->state.focus_policy = TKUI_FOCUS_STRONG;
    }
    else if (kind == TKUI_TAB_VIEW_ITEM)
    {
        size_t bytes = strlen(text) + 1;
        node->text = (char *)tkui_alloc(bytes);
        if (!node->text)
        {
            status = TKUI_ERROR_MEMORY;
            goto failure;
        }
        memcpy(node->text, text, bytes);
        node->state.layout.gap = app->state.effective_theme.spacing;
    }
    else if (kind == TKUI_DATE_PICKER || kind == TKUI_CALENDAR_DATE_PICKER ||
             kind == TKUI_TIME_PICKER)
    {
        /* The closed field is published only after the locale, font and snapshot are prepared. */
        status = tkui_sdl_app_picker_stage(node,
                                           &app->state.effective_theme,
                                           window->size.display_scale,
                                           app->state.high_contrast);
        if (status != TKUI_OK)
        {
            goto failure;
        }
        tkui_sdl_app_picker_finish(node, 1);
        node->state.focus_policy = TKUI_FOCUS_STRONG;
        node->measure = tkui_sdl_app_picker_measure;
    }
    else if (kind == TKUI_CALENDAR)
    {
        /* Local date, locale and custom frame are ready before publishing the node and ID. */
        status = tkui_sdl_app_calendar_stage(node,
                                             &app->state.effective_theme,
                                             window->size.display_scale,
                                             app->state.high_contrast);
        if (status != TKUI_OK)
        {
            goto failure;
        }
        tkui_sdl_app_calendar_finish(node, 1);
        node->state.focus_policy = TKUI_FOCUS_STRONG;
        node->measure = tkui_sdl_app_calendar_measure;
    }
    else if (kind == TKUI_BREADCRUMB_BAR)
    {
        /* Path resources are prepared before publishing a permanent widget ID. */
        status = tkui_sdl_app_breadcrumb_stage(node,
                                               &app->state.effective_theme,
                                               window->size.display_scale,
                                               app->state.high_contrast);
        if (status != TKUI_OK)
        {
            goto failure;
        }
        tkui_sdl_app_breadcrumb_finish(node, 1);
        node->state.focus_policy = TKUI_FOCUS_STRONG;
        node->measure = tkui_sdl_app_breadcrumb_measure;
    }
    else if (kind == TKUI_TREE_VIEW)
    {
        /* The custom UTF-8 model and snapshot are created before the permanent ID is published. */
        status = tkui_sdl_app_tree_stage(node,
                                         &app->state.effective_theme,
                                         window->size.display_scale,
                                         app->state.high_contrast);
        if (status != TKUI_OK)
        {
            goto failure;
        }
        tkui_sdl_app_tree_finish(node, 1);
        status = tkui_sdl_edit_session_create_search(window->native, &node->tree->search_session);
        if (status != TKUI_OK)
        {
            goto failure;
        }
        node->state.focus_policy = TKUI_FOCUS_STRONG;
        node->measure = tkui_sdl_app_tree_measure;
    }
    else if (kind == TKUI_LIST_VIEW || kind == TKUI_LIST_BOX)
    {
        /* The snapshot is created before the node is published and is released by the general cleanup on failure. */
        status = tkui_sdl_app_list_stage(node,
                                         &app->state.effective_theme,
                                         window->size.display_scale,
                                         app->state.high_contrast);
        if (status != TKUI_OK)
        {
            goto failure;
        }
        tkui_sdl_app_list_finish(node, 1);
        status = tkui_sdl_edit_session_create_search(window->native, &node->list->search_session);
        if (status != TKUI_OK)
        {
            goto failure;
        }
        node->state.focus_policy = TKUI_FOCUS_STRONG;
        node->measure = tkui_sdl_app_list_measure;
    }
    else if (kind == TKUI_CHART)
    {
        node->chart = (tkui_sdl_app_chart *)tkui_alloc(sizeof(*node->chart));
        if (!node->chart)
        {
            status = TKUI_ERROR_MEMORY;
            goto failure;
        }
        node->measure = tkui_sdl_app_chart_measure;
        node->state.focus_policy = TKUI_FOCUS_STRONG;
    }
    else if (kind == TKUI_CODE_EDITOR)
    {
        status = tkui_sdl_code_create(node, window, text);
        if (status == TKUI_OK)
        {
            status = tkui_sdl_code_stage(node,
                                         &app->state.effective_theme,
                                         window->size.display_scale,
                                         app->state.high_contrast);
            tkui_sdl_code_finish(node->code, status == TKUI_OK);
        }
        if (status != TKUI_OK)
        {
            goto failure;
        }
        node->state.focus_policy = TKUI_FOCUS_STRONG;
        node->measure = tkui_sdl_code_measure;
    }
    else if (kind == TKUI_SLIDER)
    {
        node->state.slider.position = node->state.value;
        node->state.focus_policy = TKUI_FOCUS_STRONG;
        status = tkui_sdl_app_slider_create(node, window->size.display_scale);
        if (status != TKUI_OK)
        {
            goto failure;
        }
        node->measure = tkui_sdl_app_slider_measure;
    }
    else if (kind == TKUI_PROGRESS_SPINNER)
    {
        /* The ring does not create font/caption: only the general numeric state and measure callback. */
        node->measure = tkui_sdl_app_spinner_measure;
    }
    else if (kind == TKUI_PROGRESS_BAR)
    {
        status = tkui_sdl_app_progress_create(node, text, window->size.display_scale);
        if (status != TKUI_OK)
        {
            goto failure;
        }
        node->state.text_align = TKUI_TEXT_CENTER;
        node->measure = tkui_sdl_app_progress_measure;
        node->measure_context = node->progress;
    }
    else if (kind == TKUI_MENU_BAR)
    {
        node->menu_current = node->menu_hover = node->menu_pressed = -1;
        status = tkui_sdl_app_menu_bar_stage(node,
                                             &app->state.effective_theme,
                                             &node->state.style,
                                             window->size.display_scale,
                                             app->state.high_contrast);
        if (status != TKUI_OK)
        {
            goto failure;
        }
        tkui_sdl_app_menu_bar_finish(node, 1);
        node->state.focus_policy = TKUI_FOCUS_STRONG;
        node->measure = tkui_sdl_app_menu_bar_measure;
    }
    else if (kind == TKUI_LABEL)
    {
        const char *path = SDL_GetEnvironmentVariable(SDL_GetEnvironment(), "TACTIK_SDL_FONT");
        status = tkui_sdl_app_label_create(app->font_cache,
                                           text,
                                           &app->state.effective_theme,
                                           &node->state.style,
                                           window->size.display_scale,
                                           app->state.high_contrast,
                                           path && *path ? path : NULL,
                                           0,
                                           &node->label);
        if (status != TKUI_OK)
        {
            goto failure;
        }
        node->measure = tkui_sdl_app_text_measure;
        node->measure_context = node->label;
    }
    else if (kind == TKUI_BADGE || kind == TKUI_RATING_CONTROL || tkui_core_button_is_kind(kind) ||
             tkui_sdl_app_choice_kind(kind) || kind == TKUI_TOGGLE_SWITCH)
    {
        const char *path = SDL_GetEnvironmentVariable(SDL_GetEnvironment(), "TACTIK_SDL_FONT");
        status = tkui_sdl_app_button_create(app->font_cache,
                                            text,
                                            &app->state.effective_theme,
                                            &node->state.style,
                                            window->size.display_scale,
                                            app->state.high_contrast,
                                            path && *path ? path : NULL,
                                            0,
                                            kind == TKUI_HYPERLINK_BUTTON,
                                            &node->button);
        if (status != TKUI_OK)
        {
            goto failure;
        }
        if (kind == TKUI_TOGGLE_SWITCH)
        {
            int index;
            for (index = 0; index < 2; ++index)
            {
                status = tkui_sdl_app_button_create(app->font_cache,
                                                    index ? "On" : "Off",
                                                    &app->state.effective_theme,
                                                    &node->state.style,
                                                    window->size.display_scale,
                                                    app->state.high_contrast,
                                                    path && *path ? path : NULL,
                                                    0,
                                                    0,
                                                    &node->button->toggle_content[index]);
                if (status != TKUI_OK)
                {
                    goto failure;
                }
            }
        }
        node->state.text_align = tkui_core_button_is_kind(kind) ? TKUI_TEXT_CENTER : TKUI_TEXT_LEFT;
        if (kind == TKUI_HYPERLINK_BUTTON)
        {
            node->state.button.variant = TKUI_BUTTON_SUBTLE;
        }
        node->state.focus_policy = TKUI_FOCUS_STRONG;
        node->measure = kind == TKUI_TOGGLE_SWITCH ? tkui_sdl_app_toggle_measure
                                                   : tkui_sdl_app_button_measure_leaf;
        node->measure_context = node->button;
        if (kind == TKUI_RATING_CONTROL)
        {
            node->measure = tkui_sdl_app_rating_measure;
        }
        if (kind == TKUI_BADGE)
        {
            /* Badge uses a common single-line caption without behavior and minimum button measures. */
            node->state.focus_policy = TKUI_FOCUS_NONE;
            node->state.text_align = TKUI_TEXT_CENTER;
            node->state.layout.padding = 4;
        }
    }
    else if (kind == TKUI_PICTURE_BOX || kind == TKUI_GIF_ANIMATION)
    {
        /* The image is measured from the general state, there are no separate font/view resources. */
        node->measure = tkui_sdl_app_picture_measure;
    }
    else if (kind == TKUI_EDIT_LINE || kind == TKUI_NUMBER_BOX || kind == TKUI_COMBO_BOX)
    {
        const char *path = SDL_GetEnvironmentVariable(SDL_GetEnvironment(), "TACTIK_SDL_FONT");
        status = tkui_sdl_app_edit_create(app->font_cache,
                                          window->native,
                                          kind == TKUI_COMBO_BOX ? "" : text,
                                          &app->state.effective_theme,
                                          &node->state.style,
                                          window->size.display_scale,
                                          app->state.high_contrast,
                                          path && *path ? path : NULL,
                                          0,
                                          &node->edit);
        if (status != TKUI_OK)
        {
            /* Do not publish node without model/controller and keep the original factory error. */
            goto failure;
        }
        if (kind == TKUI_COMBO_BOX)
        {
            /* The tooltip remains visible when the selection is empty, without replacing the editor value. */
            tkui_edit_model_read_only(node->edit->model, 1);
            if (*text)
            {
                status = tkui_sdl_edit_control_set_placeholder(node->edit->control, text);
                if (status != TKUI_OK)
                {
                    goto failure;
                }
            }
        }
        if (kind == TKUI_NUMBER_BOX)
        {
            tkui_edit_model_set_maximum_utf16(node->edit->model, TKUI_NUMBER_TEXT_LIMIT);
        }
        node->state.focus_policy = TKUI_FOCUS_STRONG;
        node->measure = tkui_sdl_app_edit_measure_leaf;
        node->measure_context = node->edit;
    }
#endif
    if (!tkui_core_tree_append(&tkui_sdl_app_tree, parent, node))
    {
        status = TKUI_ERROR_ARGUMENT;
        goto failure;
    }
#ifdef TACTIK_SDL_APP_TEXT
    if (node->label || node->edit || node->list || node->tree || node->code)
    {
        tkui_widget *ancestor;
        /* The label is conservative: after removal, allow a bypass, but not a node omission. */
        for (ancestor = node; ancestor && !ancestor->text_update_branch;
             ancestor = ancestor->state.parent)
        {
            ancestor->text_update_branch = 1;
        }
    }
#endif
    app->state.last_widget_id += allocated_ids;
    {
        int previous_current = parent->state.tab_view.current;
        int previous_focus = parent->state.tab_view.focus;
        if (kind == TKUI_TAB_VIEW_ITEM)
        {
            ++parent->state.tab_view.count;
            if (parent->state.tab_view.count == 1)
            {
                parent->state.tab_view.current = parent->state.tab_view.focus = 0;
            }
        }
#ifdef TACTIK_SDL_APP_TEXT
        /* A hidden menu model does not take up space; its creation should not close the previous popup. */
        status = kind == TKUI_MENU_FLYOUT ? TKUI_OK
                 : !window->state.update_depth && tab_transaction
                     ? tkui_sdl_app_text_relayout_atomic(window)
                     : tkui_sdl_app_layout_window(window);
#else
        status = kind == TKUI_MENU_FLYOUT ? TKUI_OK : tkui_sdl_app_layout_window(window);
#endif
        if (status != TKUI_OK)
        {
            /* Do not publish a new container when the measurement of existing content fails. */
            tkui_core_tree_detach(&tkui_sdl_app_tree, node, 0);
            app->state.last_widget_id -= allocated_ids;
            if (kind == TKUI_TAB_VIEW_ITEM)
            {
                --parent->state.tab_view.count;
                parent->state.tab_view.current = previous_current;
                parent->state.tab_view.focus = previous_focus;
            }
            goto failure;
        }
        /* New node published, geometry change requires new window frame. */
        tkui_sdl_canvas_invalidate(window->canvas, NULL);
    }
    app->busy = 0;
    sdl_app_transaction = 0;
    tkui_sdl_app_remember(app, TKUI_OK);
    return node;

failure:
    /* The unpublished panel only has a prepared service button. */
    tkui_sdl_app_toolbar_discard(node);
#ifdef TACTIK_SDL_APP_TEXT
    tkui_sdl_app_label_destroy(node->label);
    tkui_sdl_app_edit_destroy(node->edit);
    tkui_sdl_code_destroy(node->code);
    tkui_sdl_app_chart_destroy(node->chart);
    tkui_sdl_app_button_destroy(node->button);
    tkui_sdl_app_progress_destroy(node->progress);
    tkui_sdl_app_slider_destroy(node->slider);
    tkui_sdl_app_list_destroy(node->list);
    tkui_sdl_app_tree_destroy(node->tree);
    tkui_sdl_app_breadcrumb_destroy(node->breadcrumb);
    tkui_sdl_app_calendar_destroy(node->calendar);
    tkui_sdl_app_picker_destroy(node->picker);
    tkui_sdl_app_tab_destroy(node->tab);
    tkui_sdl_menu_bar_view_destroy(node->menu_bar);
    tkui_sdl_menu_bar_view_destroy(node->pending_menu_bar);
#endif
    tkui_free(node->text);
    tkui_free(node->grid);
    tkui_free(node);
    if (!tab_transaction && kind != TKUI_MENU_FLYOUT)
    {
        tkui_sdl_app_layout_window(window);
    }
    app->busy = 0;
    sdl_app_transaction = 0;
    tkui_sdl_app_remember(app, status);
    return NULL;
}

/**
 * @brief Creates a two-panel SDL container with a tested orientation.
 * @param parent A live UI thread container, not NULL; owns the result.
 * @param orientation HORIZONTAL places panels from left to right, VERTICAL from top to bottom.
 * @return Borrowed Splitter or NULL with the application failure reason.
 */
tkui_widget *tkui_splitter(tkui_widget *parent, tkui_orientation orientation)
{
    if (orientation != TKUI_HORIZONTAL && orientation != TKUI_VERTICAL)
    {
        if (tkui_sdl_app_widget_check(parent) == TKUI_OK)
        {
            tkui_sdl_app_remember(parent->state.app, TKUI_ERROR_ARGUMENT);
        }
        return NULL;
    }
    return app_create_widget_value(parent, TKUI_SPLITTER, "", orientation, 0, 0);
}

/**
 * @brief Creates a vertical container with two allowed scroll axes.
 * @param parent A live UI thread container, not NULL; takes ownership of the result.
 * @return Borrowed ScrollView or NULL with the application failure reason.
 */
tkui_widget *tkui_scroll_view(tkui_widget *parent)
{
    return app_create_widget_value(parent, TKUI_SCROLL_VIEW, "", 0, 0, 0);
}

/**
 * @brief Creates five stars with a base fractional rating without a system control window.
 * @param parent A live UI thread container, not NULL; owns the result.
 * @param value -1 or the final value in (0, 5].
 * @return Borrowed RatingControl or NULL with the application failure reason.
 */
tkui_widget *tkui_rating_control(tkui_widget *parent, double value)
{
    tkui_widget *node;
    if (tkui_sdl_app_widget_check(parent) != TKUI_OK)
    {
        return NULL;
    }
    if (!tkui_core_rating_value_valid(value, 5))
    {
        tkui_sdl_app_remember(parent->state.app, TKUI_ERROR_ARGUMENT);
        return NULL;
    }
    node = app_create_widget_value(parent, TKUI_RATING_CONTROL, "", 0, 0, 0);
    if (node)
    {
        node->rating.value = value;
    }
    return node;
}

/**
 * @brief Creates a regular layout/text node without a starting numeric value.
 * @param parent The live owner Window/Row/Column of the UI thread; not NULL.
 * @param kind The validated type of the supported SDL component.
 * @param text Copyable UTF-8 up to 65536 bytes for text types or NULL for layout.
 * @return The borrowed host is either NULL on failure; failure does not consume the persistent ID.
 */
static tkui_widget *app_create_widget(tkui_widget *parent, tkui_widget_kind kind, const char *text)
{
    return app_create_widget_value(parent, kind, text, 0, 0, 0);
}

/**
 * @brief Creates any public SDL child component through existing shared factories.
 * @param parent A live window or a valid UI thread container, not NULL; owns the result.
 * @param kind Type COLUMN_LAYOUT..CODE_EDITOR; WINDOW and unknown values are not allowed.
 * @param text Copyable UTF-8 with zero, not NULL. Limit 65536 bytes except CodeEditor. For
 *     ComboBox sets the hint, for NumberBox the initial draft.
 * @return Borrowed node either NULL with error in app; failure saves tree and ID.
 * @note The grid is created 1x1, the form 1x2, the Splitter is horizontal; TabViewItem requires TabView.
 */
tkui_widget *tkui_create_utf8(tkui_widget *parent, tkui_widget_kind kind, const char *text)
{
    tkui_widget *widget;
    if (tkui_sdl_app_widget_check(parent) != TKUI_OK)
    {
        return NULL;
    }
    if (kind < TKUI_COLUMN_LAYOUT || kind > TKUI_CHART || !text || !tkui_utf8_validate(text))
    {
        tkui_sdl_app_remember(parent->state.app, TKUI_ERROR_ARGUMENT);
        return NULL;
    }
    if (kind != TKUI_CODE_EDITOR && strlen(text) > 65536)
    {
        tkui_sdl_app_remember(parent->state.app, TKUI_ERROR_FORMAT);
        return NULL;
    }
    if (kind == TKUI_TAB_VIEW_ITEM)
    {
        /* Public adding of the first page preserves CHANGE and protection against deletion. */
        return tkui_tab_view_add_item_utf8(parent, text);
    }
    if (*text && kind != TKUI_LABEL && kind != TKUI_BADGE && kind != TKUI_EDIT_LINE &&
        kind != TKUI_CODE_EDITOR && kind != TKUI_CHART && kind != TKUI_NUMBER_BOX &&
        kind != TKUI_COMBO_BOX && kind != TKUI_PROGRESS_BAR && kind != TKUI_PROGRESS_SPINNER &&
        kind != TKUI_TOGGLE_SWITCH && kind != TKUI_RATING_CONTROL && kind != TKUI_LIST_VIEW &&
        kind != TKUI_LIST_BOX && kind != TKUI_TREE_VIEW && !tkui_core_button_is_kind(kind) &&
        !tkui_sdl_app_choice_kind(kind))
    {
        /* Species without their own caption should not silently lose the text transmitted. */
        tkui_sdl_app_remember(parent->state.app, TKUI_ERROR_UNSUPPORTED);
        return NULL;
    }
    widget = app_create_widget_value(parent, kind, text, 0, 1, kind == TKUI_FORM_LAYOUT ? 2 : 1);
    if (widget && kind == TKUI_NUMBER_BOX && *text)
    {
        /* Unlike a factory with double, the editor will validate the source code. */
        widget->state.number.edit_dirty = 1;
    }
    return widget;
}

/**
 * @brief Creates a command bar with its own overflow button.
 * @param parent A live UI thread container, not NULL; takes ownership of the panel.
 * @return Borrowed panel is either NULL; tree and permanent IDs are preserved on failure.
 */
tkui_widget *tkui_tool_bar(tkui_widget *parent)
{
    return app_create_widget(parent, TKUI_TOOL_BAR, "");
}

/**
 * @brief Adds a separator without stopping the keyboard focus.
 * @param widget Live UI thread panel, not NULL; takes ownership of separator.
 * @return Borrowing separator or NULL with the application failure reason.
 */
tkui_widget *tkui_tool_bar_add_separator(tkui_widget *widget)
{
    if (tkui_sdl_app_widget_check(widget) != TKUI_OK)
    {
        return NULL;
    }
    if (widget->state.kind != TKUI_TOOL_BAR)
    {
        tkui_sdl_app_remember(widget->state.app, TKUI_ERROR_ARGUMENT);
        return NULL;
    }
    return app_create_widget(widget, TKUI_SPACER, NULL);
}

/**
 * @brief Creates an empty navigation path string in the SDL tree.
 * @param parent The live container of the current UI thread; NULL is not allowed.
 * @return Borrowed component or NULL on error; without text - UNSUPPORTED.
 */
tkui_widget *tkui_breadcrumb_bar(tkui_widget *parent)
{
    return app_create_widget(parent, TKUI_BREADCRUMB_BAR, "");
}

/**
 * @brief Creates an empty closed date/time field with an independent CPU snapshot.
 * @param parent A live UI thread container, not NULL; owns the result.
 * @return Borrowed component or NULL with the application failure reason.
 */
tkui_widget *tkui_date_picker(tkui_widget *parent)
{
    return app_create_widget(parent, TKUI_DATE_PICKER, "");
}

/**
 * @brief Creates an empty closed date/time field with an independent CPU snapshot.
 * @param parent A live UI thread container, not NULL; owns the result.
 * @return Borrowed component or NULL with the application failure reason.
 */
tkui_widget *tkui_calendar_date_picker(tkui_widget *parent)
{
    return app_create_widget(parent, TKUI_CALENDAR_DATE_PICKER, "");
}

/**
 * @brief Creates an empty closed date/time field with an independent CPU snapshot.
 * @param parent A live UI thread container, not NULL; owns the result.
 * @return Borrowed component or NULL with the application failure reason.
 */
tkui_widget *tkui_time_picker(tkui_widget *parent)
{
    return app_create_widget(parent, TKUI_TIME_PICKER, "");
}

/**
 * @brief Creates an SDL Calendar with the current local date and system locale before publishing the ID.
 * @param parent A live UI thread container, not NULL; owns the returned component.
 * @return Borrowed Calendar or NULL with error; without text returns UNSUPPORTED.
 */
tkui_widget *tkui_calendar(tkui_widget *parent)
{
    return app_create_widget(parent, TKUI_CALENDAR, "");
}

/**
 * @brief Creates an empty SDL TabView with an independent header bar.
 * @param parent A live UI thread container, not NULL; owns the result.
 * @return Borrowed TabView or NULL with reason in last_status; without text - UNSUPPORTED.
 */
tkui_widget *tkui_tab_view(tkui_widget *parent)
{
    return app_create_widget(parent, TKUI_TAB_VIEW, "");
}

/**
 * @brief Adds a page with a strict UTF-8 header and selects the first one with CHANGE.
 * @param view Live TabView UI thread, not NULL; takes ownership of the page.
 * @param header The copyable strict UTF-8 string up to 65536 bytes with zero, not NULL.
 * @return The borrowed page is either NULL when cancelled/deleted from the first CHANGE.
 */
tkui_widget *tkui_tab_view_add_item_utf8(tkui_widget *view, const char *header)
{
    tkui_app *app;
    tkui_widget *page;
    tkui_status status;
    int first;
    if (tkui_sdl_app_widget_check(view) != TKUI_OK)
    {
        return NULL;
    }
    app = view->state.app;
    if (view->state.kind != TKUI_TAB_VIEW || view->state.tab_view.count == INT_MAX)
    {
        tkui_sdl_app_remember(
            app, view->state.kind == TKUI_TAB_VIEW ? TKUI_ERROR_MEMORY : TKUI_ERROR_ARGUMENT);
        return NULL;
    }
    first = !view->state.tab_view.count;
    tkui_sdl_app_dispatch_begin(app);
    page = app_create_widget(view, TKUI_TAB_VIEW_ITEM, header);
    status = app->state.last_status;
    if (page && first && !page->state.dead && !view->state.dead &&
        view->state.tab_view.current == 0)
    {
        tkui_sdl_app_value_event(view, TKUI_CHANGE, 0);
    }
    if (page && page->state.dead)
    {
        page = NULL;
    }
    /* An arbitrary request error from CHANGE does not overwrite the page creation result. */
    tkui_sdl_app_dispatch_end(app, status);
    return page;
}

/**
 * @brief Creates an SDL TreeView with its own UTF-8 model and CPU snapshot.
 * @param parent A live Window or layout of the UI thread, not NULL; owns the result.
 * @return Borrowed tree or NULL with reason in last_status; without text - UNSUPPORTED.
 */
tkui_widget *tkui_tree_view(tkui_widget *parent)
{
    return app_create_widget(parent, TKUI_TREE_VIEW, "");
}

/**
 * @brief Creates an empty SDL ListView with its own UTF-8 model.
 * @param parent Live Window/Row/Column UI thread, not NULL.
 * @return Borrowed node or NULL on error; without text backend view is not supported.
 */
tkui_widget *tkui_list_view(tkui_widget *parent)
{
    return app_create_widget(parent, TKUI_LIST_VIEW, "");
}

/**
 * @brief Creates an empty SDL ListBox with a common model and list renderer.
 * @param parent Live Window/Row/Column UI thread, not NULL.
 * @return Borrowed host or NULL on error; owner of the resources is the window.
 */
tkui_widget *tkui_list_box(tkui_widget *parent)
{
    return app_create_widget(parent, TKUI_LIST_BOX, "");
}

/**
 * @brief Creates an SDL ComboBox with an empty UTF-8 model and a missing selection.
 * @param parent A live Window/Row/Column of the UI thread, not NULL; owns the new node.
 * @return Borrowed ComboBox or NULL with error in app; without text backend — UNSUPPORTED.
 */
tkui_widget *tkui_combo_box(tkui_widget *parent)
{
    return app_create_widget(parent, TKUI_COMBO_BOX, "");
}

/**
 * @brief Creates an SDL NumberBox in a common UTF-8 editor with an empty or finite number.
 * @param parent A live Window/Row/Column of the UI thread, not NULL; owns the result.
 * @param value A finite number or NaN for an empty value; Infinity is rejected.
 * @return Borrowed NumberBox or NULL; the source double is retained without reverse parsing.
 */
tkui_widget *tkui_number_box(tkui_widget *parent, double value)
{
    char text[40];
    tkui_widget *widget;
    if (tkui_sdl_app_widget_check(parent) != TKUI_OK)
    {
        return NULL;
    }
    if (!tkui_core_number_format(value, text, sizeof(text)))
    {
        tkui_sdl_app_remember(parent->state.app, TKUI_ERROR_ARGUMENT);
        return NULL;
    }
    widget = app_create_widget(parent, TKUI_NUMBER_BOX, text);
    if (widget)
    {
        widget->state.number.value = value;
    }
    return widget;
}

/**
 * @brief Creates a public SDL Slider with a common numeric model and UTF-8 captions.
 * @param parent Live window/Row/Column of UI thread; not NULL, owns new node.
 * @param value Initial value limited to 0..100 without user events.
 * @return Borrowed Slider or NULL on error; without APP_TEXT returns UNSUPPORTED.
 */
tkui_widget *tkui_slider(tkui_widget *parent, int value)
{
    return app_create_widget_value(parent, TKUI_SLIDER, "", value, 0, 0);
}

/**
 * @brief Creates a non-interactive SDL ProgressBar with a common range of 0..100 and a hidden caption.
 * @param parent The live owner Window/Row/Column of the UI thread; not NULL, owns the new node.
 * @param value Initial value limited to 0..100 without user CHANGE.
 * @return Borrowing string or NULL on error; without APP_TEXT UNSUPPORTED is retained.
 */
tkui_widget *tkui_progress_bar(tkui_widget *parent, int value)
{
    return app_create_widget_value(parent, TKUI_PROGRESS_BAR, "", value, 0, 0);
}

/**
 * @brief Creates a non-interactive circular SDL scale with a total range of 0..100.
 * @param parent Live window/Row/Column of UI thread; not NULL, owns new node.
 * @param value Initial value limited to 0..100 without a CHANGE event.
 * @return Borrowed ring or NULL on error; without APP_TEXT returns UNSUPPORTED.
 */
tkui_widget *tkui_progress_spinner(tkui_widget *parent, int value)
{
    return app_create_widget_value(parent, TKUI_PROGRESS_SPINNER, "", value, 0, 0);
}

/**
 * @brief Creates a circular SDL scale of unknown volume without SDK timer and font resources.
 * @param parent Live window/Row/Column of UI thread; not NULL, owns new node.
 * @return Borrowed Spinner or NULL on creation failure; ID is not spent on failure.
 */
tkui_widget *tkui_spinner(tkui_widget *parent)
{
    tkui_widget *node = tkui_progress_spinner(parent, 0);
    if (node)
    {
        /* For a live published node, this setter does not allocate memory or create a timer. */
        tkui_progress_spinner_set_mode(node, TKUI_PROGRESS_INDETERMINATE);
    }
    return node;
}

/**
 * @brief Creates a logical column without its own OS window.
 * @param parent Live window/Row/Column of UI thread; not NULL, owns new node.
 * @return Borrowed column or NULL on tree check/memory/measurement error.
 */
tkui_widget *tkui_column_layout(tkui_widget *parent)
{
    return app_create_widget(parent, TKUI_COLUMN_LAYOUT, NULL);
}

/**
 * @brief Creates an SDL grid with AUTO tracks and automatic child placement.
 * @param parent A live window or UI thread container, not NULL; owns a new node.
 * @param rows Number of lines 1..1024.
 * @param columns Number of columns 1..1024; total not more than 65536 cells.
 * @return Borrowed grid or NULL on error; fail does not consume ID.
 */
tkui_widget *tkui_grid_layout(tkui_widget *parent, int rows, int columns)
{
    return app_create_widget_value(parent, TKUI_GRID_LAYOUT, NULL, 0, rows, columns);
}

/**
 * @brief Creates an SDL form with a common AUTO caption column and a FILL field column.
 * @param parent A live window or UI thread container, not NULL; owns a new node.
 * @param rows Number of AUTO rows 1..1024.
 * @return Borrowed form or NULL on error; fail does not waste ID.
 */
tkui_widget *tkui_form_layout(tkui_widget *parent, int rows)
{
    return app_create_widget_value(parent, TKUI_FORM_LAYOUT, NULL, 0, rows, 2);
}

/**
 * @brief Creates a logical string without its own OS window.
 * @param parent Live window/Row/Column of UI thread; not NULL, owns new node.
 * @return Borrowing string or NULL on tree check/memory/measurement error.
 */
tkui_widget *tkui_row_layout(tkui_widget *parent)
{
    return app_create_widget(parent, TKUI_ROW_LAYOUT, NULL);
}

/**
 * @brief Creates an empty logical element with a stretch weight of 1.
 * @param parent Live window/Row/Column of UI thread; not NULL, owns new node.
 * @return Borrowed Spacer or NULL on check/memory/tree measurement error.
 */
tkui_widget *tkui_spacer(tkui_widget *parent)
{
    return app_create_widget(parent, TKUI_SPACER, NULL);
}

/**
 * @brief Creates a hidden owner of menu commands without popup/text resources.
 * @param parent Live window/Column/Row of UI thread; not NULL, owns the model until window is removed.
 * @return Borrowed MenuFlyout or NULL with check/memory/layout error in app.
 * @note The model also works without APP_TEXT; the popup display is connected separately.
 */
tkui_widget *tkui_menu(tkui_widget *parent)
{
    return app_create_widget(parent, TKUI_MENU_FLYOUT, NULL);
}

/**
 * @brief Creates a UTF-8 Button with common renderer, focus and RELEASE CLICK without its own OS window.
 * @param parent Borrowed from the live Window/Column/Row UI thread; not NULL, owns the result.
 * @param text Copyable valid UTF-8 up to 65536 bytes; not NULL, transfers are represented by spaces.
 * @return Borrowed Button or NULL with error in app; without APP_TEXT – UNSUPPORTED.
 */
tkui_widget *tkui_button_utf8(tkui_widget *parent, const char *text)
{
    return app_create_widget(parent, TKUI_BUTTON, text);
}

/**
 * @brief Creates a public horizontal SDL MenuBar without a separate OS window.
 * @param parent Live Window/Row/Column of UI thread; not NULL, owns the result.
 * @return Borrowed empty MenuBar or NULL with error; without text returns UNSUPPORTED.
 */
tkui_widget *tkui_menu_bar(tkui_widget *parent)
{
    return app_create_widget(parent, TKUI_MENU_BAR, "");
}

/**
 * @brief Creates an SDL Checkbox with UTF-8 caption and a common three-state model.
 * @param parent Live Window/Row/Column of UI thread; not NULL, owns the result.
 * @param text Strict UTF-8 up to 65536 bytes with zero; not NULL, copied.
 * @return Borrowed Checkbox or NULL with error in app; without stack text – UNSUPPORTED.
 */
tkui_widget *tkui_checkbox_utf8(tkui_widget *parent, const char *text)
{
    return app_create_widget(parent, TKUI_CHECKBOX, text);
}

/**
 * @brief Creates an SDL ToggleSwitch with a header and independent Off/On captions.
 * @param parent Live Window/Row/Column of UI thread; not NULL, owns the result.
 * @param header Copyable strict UTF-8 up to 65536 bytes with zero; not NULL, empty hides the header.
 * @return Borrowed disabled ToggleSwitch or NULL with error in app.
 */
tkui_widget *tkui_toggle_switch_utf8(tkui_widget *parent, const char *header)
{
    return app_create_widget(parent, TKUI_TOGGLE_SWITCH, header);
}

/**
 * @brief Creates SDL Radio with UTF-8 caption in the immediate parent group.
 * @param parent Live Window/Row/Column of UI thread; not NULL, owns the result.
 * @param text Strict UTF-8 up to 65536 bytes with zero; not NULL, copied.
 * @return Borrowed Radio or NULL with error in app; not selected by default.
 */
tkui_widget *tkui_radio_button_utf8(tkui_widget *parent, const char *text)
{
    return app_create_widget(parent, TKUI_RADIO_BUTTON, text);
}

/**
 * @brief Creates an SDL unfold button with its own UTF-8 caption.
 * @param parent Live Window/Row/Column of UI thread; not NULL, owns the result.
 * @param text Strict UTF-8 up to 65536 bytes with zero; not NULL, copied.
 * @return Borrowed button or NULL with error in app; OOM does not publish partial node.
 */
tkui_widget *tkui_drop_down_button_utf8(tkui_widget *parent, const char *text)
{
    return app_create_widget(parent, TKUI_DROP_DOWN_BUTTON, text);
}

/**
 * @brief Creates an SDL compound button with a separate right expand area.
 * @param parent Live Window/Row/Column of UI thread; not NULL, owns the result.
 * @param text Strict UTF-8 up to 65536 bytes with zero; not NULL, copied.
 * @return Borrowed button or NULL with error in app; previous tree is retained on failure.
 */
tkui_widget *tkui_split_button_utf8(tkui_widget *parent, const char *text)
{
    return app_create_widget(parent, TKUI_SPLIT_BUTTON, text);
}

/**
 * @brief Creates an SDL compound button with a boolean mark of the main action.
 * @param parent Live Window/Row/Column of UI thread; not NULL, owns the result.
 * @param text Strict UTF-8 up to 65536 bytes with zero; not NULL, copied.
 * @return Borrowed button or NULL with error in app; source check mark UNCHECKED.
 */
tkui_widget *tkui_toggle_split_button_utf8(tkui_widget *parent, const char *text)
{
    return app_create_widget(parent, TKUI_TOGGLE_SPLIT_BUTTON, text);
}

/**
 * @brief Creates an SDL checkable button with a common UTF-8 caption and choice model.
 * @param parent Borrowed from the live Window/Column/Row UI thread; not NULL, owns the result.
 * @param text Copyable valid UTF-8 up to 65536 bytes; not NULL.
 * @return Borrowed ToggleButton or NULL; without APP_TEXT - UNSUPPORTED.
 */
tkui_widget *tkui_toggle_button_utf8(tkui_widget *parent, const char *text)
{
    return app_create_widget(parent, TKUI_TOGGLE_BUTTON, text);
}

/**
 * @brief Creates an SDL RepeatButton with PRESS action and repeat over the deadline UI loop.
 * @param parent Borrowed from the live Window/Column/Row UI thread; not NULL, owns the result.
 * @param text Copyable valid UTF-8 up to 65536 bytes; not NULL.
 * @return Borrowed RepeatButton or NULL; defaults delay 500ms, interval 100ms.
 */
tkui_widget *tkui_repeat_button_utf8(tkui_widget *parent, const char *text)
{
    return app_create_widget(parent, TKUI_REPEAT_BUTTON, text);
}

/**
 * @brief Creates an SDL button-link; the transition is performed by the CLICK user handler.
 * @param parent Borrowed from the live Window/Column/Row UI thread; not NULL, owns the result.
 * @param text Copy valid UTF-8 up to 65536 bytes; not NULL, URL opens not performed.
 * @return Borrowed HyperlinkButton or NULL; default SUBTLE/RELEASE and underline.
 */
tkui_widget *tkui_hyperlink_button_utf8(tkui_widget *parent, const char *text)
{
    return app_create_widget(parent, TKUI_HYPERLINK_BUTTON, text);
}

/**
 * @brief Checks the live public Button before reading its logical properties.
 * @param widget Borrowed handle of UI thread or NULL.
 * @return OK or check error; unsupported type returns an ARGUMENT stored in the app.
 */
tkui_status tkui_sdl_app_button_check(const tkui_widget *widget)
{
    tkui_status status = tkui_sdl_app_widget_check((tkui_widget *)widget);
    if (status != TKUI_OK)
    {
        return status;
    }
#ifdef TACTIK_SDL_APP_TEXT
    if (tkui_core_button_is_kind(widget->state.kind) && widget->button)
    {
        return TKUI_OK;
    }
#endif
    return tkui_sdl_app_remember(widget->state.app, TKUI_ERROR_ARGUMENT);
}

/**
 * @brief Changes the semantic version of the Button without changing the text, focus, and layout.
 * @param widget Borrowed live Button UI thread; not NULL.
 * @param variant PRIMARY, SECONDARY or SUBTLE; other values are ignored.
 * @return OK or check/canvas error; the new version is immediately effective, no allocations.
 */
tkui_status tkui_button_set_variant(tkui_widget *widget, tkui_button_variant variant)
{
    tkui_status status = tkui_sdl_app_button_check(widget);
    tkui_window *window;
    if (status != TKUI_OK)
    {
        return status;
    }
    if (variant < TKUI_BUTTON_PRIMARY || variant > TKUI_BUTTON_SUBTLE)
    {
        return tkui_sdl_app_remember(widget->state.app, TKUI_ERROR_ARGUMENT);
    }
    widget->state.button.variant = variant;
    window = (tkui_window *)tkui_core_tree_root(&tkui_sdl_app_tree, widget);
    return tkui_sdl_app_complete(
        widget->state.app,
        app_sdl_status(tkui_sdl_canvas_invalidate(window->canvas, &widget->state.layout_bounds)));
}

/**
 * @brief Reads the requested public Button layout.
 * @param widget Borrowed live Button UI thread or NULL.
 * @return PRIMARY/SECONDARY/SUBTLE or PRIMARY when error occurs; the cause is stored in the app.
 */
tkui_button_variant tkui_button_get_variant(const tkui_widget *widget)
{
    if (tkui_sdl_app_button_check(widget) != TKUI_OK)
    {
        return TKUI_BUTTON_PRIMARY;
    }
    tkui_sdl_app_remember(widget->state.app, TKUI_OK);
    return widget->state.button.variant;
}

/**
 * @brief Selects the CLICK moment and cancels the unfinished gesture before changing mode.
 * @param widget Borrowed live Button UI thread; not NULL.
 * @param mode RELEASE, PRESS or HOVER; HOVER only works when the pointer is entered.
 * @return OK or ARGUMENT/THREAD/PLATFORM; if the cancel is rejected, the previous mode is retained.
 */
tkui_status tkui_button_set_click_mode(tkui_widget *widget, tkui_click_mode mode)
{
    tkui_status status = tkui_sdl_app_button_check(widget);
    tkui_window *window;
    if (status != TKUI_OK)
    {
        return status;
    }
    if (mode < TKUI_CLICK_RELEASE || mode > TKUI_CLICK_HOVER ||
        widget->state.kind == TKUI_REPEAT_BUTTON)
    {
        return tkui_sdl_app_remember(widget->state.app, TKUI_ERROR_ARGUMENT);
    }
    if (widget->state.button.click_mode == mode)
    {
        return tkui_sdl_app_remember(widget->state.app, TKUI_OK);
    }
    window = (tkui_window *)tkui_core_tree_root(&tkui_sdl_app_tree, widget);
    sdl_app_transaction = 1;
    status = app_sdl_status(tkui_sdl_input_cancel_press(&window->input, widget->state.id));
    sdl_app_transaction = 0;
    if (status == TKUI_OK)
    {
        widget->state.button.click_mode = mode;
        tkui_sdl_app_motion_reset(widget);
        status = app_sdl_status(
            tkui_sdl_canvas_invalidate(window->canvas, &widget->state.layout_bounds));
    }
    return tkui_sdl_app_complete(widget->state.app, status);
}

/**
 * @brief Returns the current moment of activation of the public Button.
 * @param widget Borrowed live Button UI thread or NULL.
 * @return RELEASE/PRESS/HOVER or RELEASE when error; the reason is saved in the app.
 */
tkui_click_mode tkui_button_get_click_mode(const tkui_widget *widget)
{
    if (tkui_sdl_app_button_check(widget) != TKUI_OK)
    {
        return TKUI_CLICK_RELEASE;
    }
    tkui_sdl_app_remember(widget->state.app, TKUI_OK);
    return widget->state.button.click_mode;
}

/**
 * @brief Checks the UI thread and the RepeatButton view before reading hold parameters.
 * @param widget Borrowed live handle of UI thread or NULL.
 * @return OK or error check/ARGUMENT; the reason is saved in the app.
 */
static tkui_status app_repeat_check(const tkui_widget *widget)
{
    tkui_status status = tkui_sdl_app_button_check(widget);
    if (status == TKUI_OK && widget->state.kind != TKUI_REPEAT_BUTTON)
    {
        status = tkui_sdl_app_remember(widget->state.app, TKUI_ERROR_ARGUMENT);
    }
    return status;
}

/**
 * @brief Updates the overall configuration and restarts only the appropriate active phase.
 * @param widget Borrowed live RepeatButton UI thread; not NULL.
 * @param milliseconds Delay >=0 or interval >=1 in milliseconds.
 * @param waiting A non-zero value selects initial delay, zero - interval.
 * @return OK or ARGUMENT/THREAD/PLATFORM; error saves the configuration and deadline.
 */
static tkui_status app_repeat_parameter(tkui_widget *widget, int milliseconds, int waiting)
{
    tkui_status status = app_repeat_check(widget);
    if (status != TKUI_OK)
    {
        return status;
    }
    if (milliseconds < (waiting ? 0 : 1))
    {
        return tkui_sdl_app_remember(widget->state.app, TKUI_ERROR_ARGUMENT);
    }
    if (waiting)
    {
        widget->state.button.repeat_delay_ms = milliseconds;
    }
    else
    {
        widget->state.button.repeat_interval_ms = milliseconds;
    }
#ifdef TACTIK_SDL_APP_TEXT
    if (widget->button->repeat_active && widget->button->repeat_waiting == waiting)
    {
        app_repeat_schedule(widget, tkui_sdl_ticks(), waiting);
    }
#endif
    return tkui_sdl_app_remember(widget->state.app, TKUI_OK);
}

/**
 * @brief Sets the delay before the first repeat of the holding RepeatButton.
 * @param widget Borrowed live RepeatButton UI thread; not NULL.
 * @param milliseconds Non-negative delay in milliseconds; 0 gives the nearest tick.
 * @return OK or ARGUMENT/THREAD/PLATFORM; the active initial phase starts over.
 */
tkui_status tkui_repeat_button_set_initial_delay_ms(tkui_widget *widget, int milliseconds)
{
    return app_repeat_parameter(widget, milliseconds, 1);
}

/**
 * @brief Reads the requested initial RepeatButton delay without allocations.
 * @param widget Borrowed live RepeatButton UI thread or NULL.
 * @return Delay >=0 in milliseconds or 0 in case of error; the cause is stored in the app.
 */
int tkui_repeat_button_get_initial_delay_ms(const tkui_widget *widget)
{
    if (app_repeat_check(widget) != TKUI_OK)
    {
        return 0;
    }
    tkui_sdl_app_remember(widget->state.app, TKUI_OK);
    return widget->state.button.repeat_delay_ms;
}

/**
 * @brief Sets the period of repeat buttons without creating a timer/thread.
 * @param widget Borrowed live RepeatButton UI thread; not NULL.
 * @param milliseconds The strictly positive interval in milliseconds.
 * @return OK or ARGUMENT/THREAD/PLATFORM; the active interval phase starts over.
 */
tkui_status tkui_repeat_button_set_interval_ms(tkui_widget *widget, int milliseconds)
{
    return app_repeat_parameter(widget, milliseconds, 0);
}

/**
 * @brief Reads the requested RepeatButton interval without allocations.
 * @param widget Borrowed live RepeatButton UI thread or NULL.
 * @return Positive interval in milliseconds or 0 in case of error.
 */
int tkui_repeat_button_get_interval_ms(const tkui_widget *widget)
{
    if (app_repeat_check(widget) != TKUI_OK)
    {
        return 0;
    }
    tkui_sdl_app_remember(widget->state.app, TKUI_OK);
    return widget->state.button.repeat_interval_ms;
}

/**
 * @brief Checks access to the ported ToggleButton before reading the choice model.
 * @param widget Borrowed live handle of UI thread or NULL.
 * @return OK or error check/ARGUMENT; the reason is saved in the app.
 */
static tkui_status app_toggle_check(const tkui_widget *widget)
{
    tkui_status status = tkui_sdl_app_button_check(widget);
    if (status == TKUI_OK && widget->state.kind != TKUI_TOGGLE_BUTTON)
    {
        status = tkui_sdl_app_remember(widget->state.app, TKUI_ERROR_ARGUMENT);
    }
    return status;
}

/**
 * @brief Plans the drawing of the marker without layout, allocations and user events.
 * @param widget Borrowed proven live ToggleButton UI thread; not NULL.
 * @return OK or canvas error; the result is saved in the app after the build of the deferred resources.
 */
static tkui_status app_toggle_invalidate(tkui_widget *widget)
{
    tkui_window *window = (tkui_window *)tkui_core_tree_root(&tkui_sdl_app_tree, widget);
    return tkui_sdl_app_complete(
        widget->state.app,
        app_sdl_status(tkui_sdl_canvas_invalidate(window->canvas, &widget->state.layout_bounds)));
}

/**
 * @brief Enables the third state of ToggleButton; disable unchecks the partial checkbox.
 * @param widget Borrowed from the live ToggleButton UI thread; not NULL.
 * @param enabled A non-zero value includes the cycle 0 → 1 → 2 → 0, zero leaves 0 → 1 → 0.
 * @return OK or check/draw error; program change does not create CHANGE/CLICK.
 */
tkui_status tkui_toggle_button_set_three_state(tkui_widget *widget, int enabled)
{
    tkui_status status = app_toggle_check(widget);
    if (status != TKUI_OK)
    {
        return status;
    }
    tkui_core_choice_set_three_state(&widget->state, enabled);
    return app_toggle_invalidate(widget);
}

/**
 * @brief Reads the partial state resolution of ToggleButton without allocations.
 * @param widget Borrowed live ToggleButton UI thread or NULL.
 * @return 1 if the third state is resolved, otherwise 0, including error.
 */
int tkui_toggle_button_get_three_state(const tkui_widget *widget)
{
    if (app_toggle_check(widget) != TKUI_OK)
    {
        return 0;
    }
    tkui_sdl_app_remember(widget->state.app, TKUI_OK);
    return widget->state.choice_three_state;
}

/**
 * @brief Assigns a full ToggleButton without events.
 * @param widget Borrowed from the live ToggleButton UI thread; not NULL.
 * @param state UNCHECKED/CHECKED; INDETERMINATE is allowed only with three_state.
 * @return OK or ARGUMENT/THREAD/PLATFORM; false state keeps the previous check mark.
 */
tkui_status tkui_toggle_button_set_state(tkui_widget *widget, tkui_check_state state)
{
    tkui_status status = app_toggle_check(widget);
    if (status != TKUI_OK)
    {
        return status;
    }
    if (!tkui_core_choice_set_state(&widget->state, state))
    {
        return tkui_sdl_app_remember(widget->state.app, TKUI_ERROR_ARGUMENT);
    }
    return app_toggle_invalidate(widget);
}

/**
 * @brief Reads the full ToggleButton, including the partial state.
 * @param widget Borrowed live ToggleButton UI thread or NULL.
 * @return UNCHECKED/CHECKED/INDETERMINATE or UNCHECKED in case of error; the reason is saved in the app.
 */
tkui_check_state tkui_toggle_button_get_state(const tkui_widget *widget)
{
    if (app_toggle_check(widget) != TKUI_OK)
    {
        return TKUI_UNCHECKED;
    }
    tkui_sdl_app_remember(widget->state.app, TKUI_OK);
    return (tkui_check_state)widget->state.checked;
}

/**
 * @brief Sets the boolean checkbox/Radio/ToggleSwitch/button to no events.
 * @param widget Borrowed live UI thread marked component; not NULL.
 * @param checked A non-zero value means CHECKED, zero means UNCHECKED.
 * @return Nothing is returned; partial check is replaced, status is saved in the app.
 */
void tkui_set_checked(tkui_widget *widget, int checked)
{
    if (tkui_sdl_app_widget_check(widget) != TKUI_OK)
    {
        return;
    }
    if (widget->state.kind == TKUI_TOGGLE_SWITCH ||
        widget->state.kind == TKUI_TOGGLE_SPLIT_BUTTON ||
        tkui_sdl_app_choice_kind(widget->state.kind))
    {
        /* The general model deselects all other Radio participants without user events. */
        tkui_core_choice_set_checked(&tkui_sdl_app_choice, widget, checked);
        if (widget->state.kind == TKUI_TOGGLE_SWITCH)
        {
            tkui_sdl_app_motion_update(widget, (uint32_t)tkui_sdl_ticks());
        }
        tkui_sdl_app_remember(widget->state.app, TKUI_OK);
        return;
    }
    tkui_toggle_button_set_state(widget, checked ? TKUI_CHECKED : TKUI_UNCHECKED);
}

/**
 * @brief Reads the Boolean full checkmark of a Checkbox/Radio/ToggleSwitch/toggle button.
 * @param widget Borrowed live UI thread marked component or NULL.
 * @return 1 only for CHECKED; INDETERMINATE, error and UNCHECKED return 0.
 */
int tkui_get_checked(const tkui_widget *widget)
{
    if (tkui_sdl_app_widget_check((tkui_widget *)widget) != TKUI_OK)
    {
        return 0;
    }
    if (widget->state.kind == TKUI_TOGGLE_SWITCH ||
        widget->state.kind == TKUI_TOGGLE_SPLIT_BUTTON ||
        tkui_sdl_app_choice_kind(widget->state.kind))
    {
        tkui_sdl_app_remember(widget->state.app, TKUI_OK);
        return widget->state.checked == TKUI_CHECKED;
    }
    return tkui_toggle_button_get_state(widget) == TKUI_CHECKED;
}

/**
 * @brief Creates a regular UTF-8 encoding with Unicode wrap without its own OS window.
 * @param parent Borrowed from the live Window/Column/Row UI thread; not NULL, owns the result.
 * @param text Copyable valid UTF-8 with zero up to 65536 bytes; not NULL.
 * @return Borrowing Label or NULL on error; without APP_TEXT UNSUPPORTED is retained.
 * @note The explicit TACTIK_SDL_FONT has priority over the directory; highlighting is disabled by default.
 */
tkui_widget *tkui_label_utf8(tkui_widget *parent, const char *text)
{
    return app_create_widget(parent, TKUI_LABEL, text);
}

/**
 * @brief Creates a single-line rounded tag without keyboard focus and keystrokes.
 * @param parent A live window or UI thread container, not NULL; owns the result.
 * @param text Copiable strict UTF-8 up to 65536 bytes, not NULL.
 * @return Borrowed Badge or NULL on argument/memory/backend error.
 */
tkui_widget *tkui_badge_utf8(tkui_widget *parent, const char *text)
{
    return app_create_widget(parent, TKUI_BADGE, text);
}

/**
 * @brief Creates a single-line UTF-8 EditLine without a system child EDIT.
 * @param parent Borrowed live window/Row/Column of UI thread; not NULL, owns the result.
 * @param text A copyable single-line UTF-8 string with zero up to 65536 bytes; not NULL.
 * @return Borrowed EditLine or NULL on error; without APP_TEXT - UNSUPPORTED.
 * @note The base value is reduced to 32767 UTF-16 units without the supplementary scalar partition.
 */
tkui_widget *tkui_edit_line_utf8(tkui_widget *parent, const char *text)
{
    return app_create_widget(parent, TKUI_EDIT_LINE, text);
}

/**
 * @brief Creates a UTF-8 editor with C/C++ background highlighting.
 * @param parent The UI thread container that takes ownership of the component.
 * @param text Source UTF-8 string with zero, copied. Empty string allowed.
 * @return Borrowed editor or NULL with reason in last_status.
 */
tkui_widget *tkui_code_editor_utf8(tkui_widget *parent, const char *text)
{
    return tkui_create_utf8(parent, TKUI_CODE_EDITOR, text);
}

/**
 * @brief Checks the public EditLine before reading or modifying its model.
 * @param widget Borrowed live handle of UI thread or NULL.
 * @return OK or ARGUMENT/THREAD/PLATFORM; other types of elements are rejected.
 */
static tkui_status app_edit_check(const tkui_widget *widget)
{
    tkui_status status = tkui_sdl_app_widget_check((tkui_widget *)widget);
    if (status != TKUI_OK)
    {
        return status;
    }
    return tkui_sdl_app_remember(
        widget->state.app, widget->state.kind == TKUI_EDIT_LINE ? TKUI_OK : TKUI_ERROR_ARGUMENT);
}

/** @brief The explicit model and clipboard commands use the common CHANGE protocol. */
enum
{
    APP_EDIT_REPLACE,
    APP_EDIT_UNDO,
    APP_EDIT_CLEAR_UNDO,
    APP_EDIT_COPY,
    APP_EDIT_CUT,
    APP_EDIT_PASTE
};

/**
 * @brief Executes an explicit model command, holding the source until the CHANGE callback returns.
 * @param widget A non-null, borrowed EditLine on its UI thread.
 * @param operation APP_EDIT_REPLACE/UNDO/CLEAR_UNDO/COPY/CUT/PASTE.
 * @param text Borrowed UTF-8 before return for REPLACE; for other commands NULL.
 * @return OK or check/model/SDK/layout error; CHANGE only follows the actual change of bytes.
 */
static tkui_status app_edit_command(tkui_widget *widget, int operation, const char *text)
{
    tkui_status status = app_edit_check(widget);
    if (status != TKUI_OK)
    {
        return status;
    }
    if (operation == APP_EDIT_REPLACE && !tkui_utf8_validate(text))
    {
        return tkui_sdl_app_remember(widget->state.app, TKUI_ERROR_ARGUMENT);
    }
#ifdef TACTIK_SDL_APP_TEXT
    {
        tkui_app *app = widget->state.app;
        tkui_sdl_app_edit *edit = widget->edit;
        tkui_window *window = (tkui_window *)tkui_core_tree_root(&tkui_sdl_app_tree, widget);
        uint64_t revision = tkui_edit_model_revision(edit->model);
        if ((operation != APP_EDIT_COPY && (!tkui_core_tree_enabled(&tkui_sdl_app_tree, widget) ||
                                            tkui_edit_model_is_read_only(edit->model))) ||
            ((operation == APP_EDIT_COPY || operation == APP_EDIT_CUT) &&
             tkui_edit_model_is_password(edit->model)))
        {
            return tkui_sdl_app_remember(app, TKUI_OK);
        }
        ++sdl_app_dispatching;
        ++app->state.dispatch_depth;
        app->busy = 1;
        sdl_app_transaction = 1;
        if (operation == APP_EDIT_REPLACE)
        {
            status = tkui_edit_model_insert(edit->model, text);
        }
        else if (operation == APP_EDIT_UNDO)
        {
            /* The standard EDIT allows a re-undo to return a undone change. */
            status = tkui_edit_model_can_history(edit->model, 0)
                         ? tkui_edit_model_undo(edit->model)
                         : tkui_edit_model_redo(edit->model);
        }
        else if (operation == APP_EDIT_CLEAR_UNDO)
        {
            tkui_edit_model_clear_history(edit->model);
        }
        else
        {
            status = tkui_sdl_edit_clipboard_command(tkui_sdl_edit_control_editor(edit->control),
                                                     operation - APP_EDIT_COPY);
        }
        if (status == TKUI_OK && operation != APP_EDIT_CLEAR_UNDO)
        {
            status = tkui_sdl_edit_control_refresh(edit->control);
            if (status == TKUI_OK)
            {
                status = tkui_sdl_app_layout_window(window);
            }
            tkui_sdl_canvas_invalidate(window->canvas, NULL);
        }
        app->busy = 0;
        sdl_app_transaction = 0;
        if (!widget->state.dead && tkui_edit_model_revision(edit->model) != revision)
        {
            widget->state.edit.pending = 1;
            app_emit(widget, TKUI_CHANGE, 0);
        }
        --app->state.dispatch_depth;
        status = tkui_sdl_app_complete(app, status);
        --sdl_app_dispatching;
    }
#else
    (void)operation;
    (void)text;
    status = TKUI_ERROR_UNSUPPORTED;
#endif
    return status;
}

/**
 * @brief Replaces EditLine selection with UTF-8 input with one undo and CHANGE step.
 * @param widget A non-null, borrowed EditLine on its UI thread.
 * @param text Borrowing single-line UTF-8 with zero up to 65536 bytes; not NULL.
 * @return OK or error; readonly/disabled gives OK without writing, max_length UTF-16 is active.
 */
tkui_status tkui_edit_line_replace_selection_utf8(tkui_widget *widget, const char *text)
{
    return app_edit_command(widget, APP_EDIT_REPLACE, text);
}

/**
 * @brief Copy the EditLine selection through the common snapshot clipboard without focus requirement.
 * @param widget A non-null, borrowed EditLine on its UI thread.
 * @return OK or memory/clipboard/SDK error; password gives OK without export, CHANGE is missing.
 */
tkui_status tkui_edit_line_copy(tkui_widget *widget)
{
    return app_edit_command(widget, APP_EDIT_COPY, NULL);
}

/**
 * @brief Copy and delete the selection with one undo and CHANGE when changing the value.
 * @param widget A non-null, borrowed EditLine on its UI thread.
 * @return OK or error; readonly/disabled/password gives OK without writing and exporting.
 */
tkui_status tkui_edit_line_cut(tkui_widget *widget)
{
    return app_edit_command(widget, APP_EDIT_CUT, NULL);
}

/**
 * @brief Inserts the first line of the clipboard, taking into account the UTF-16 limit and the undo option.
 * @param widget A non-null, borrowed EditLine on its UI thread.
 * @return OK or error; readonly/disabled and empty clipboard save text/selection.
 */
tkui_status tkui_edit_line_paste(tkui_widget *widget)
{
    return app_edit_command(widget, APP_EDIT_PASTE, NULL);
}

/**
 * @brief Checks for an undo or a re-undo that restores the undone value.
 * @param widget A non-null, borrowed EditLine on its UI thread.
 * @return 1 if history is available, otherwise 0, including check error; no allocations.
 */
int tkui_edit_line_can_undo(const tkui_widget *widget)
{
    if (app_edit_check(widget) != TKUI_OK)
    {
        return 0;
    }
#ifdef TACTIK_SDL_APP_TEXT
    return tkui_edit_model_can_history(widget->edit->model, 0) ||
           tkui_edit_model_can_history(widget->edit->model, 1);
#else
    return 0;
#endif
}

/**
 * @brief Cancels the last record or restores it when called again.
 * @param widget A non-null, borrowed EditLine on its UI thread.
 * @return OK or error; readonly/disabled/empty history gives OK without CHANGE.
 */
tkui_status tkui_edit_line_undo(tkui_widget *widget)
{
    return app_edit_command(widget, APP_EDIT_UNDO, NULL);
}

/**
 * @brief Clears undo/redo without text modification/modified and without CHANGE.
 * @param widget A non-null, borrowed EditLine on its UI thread.
 * @return OK or check error; readonly/disabled keep history as the old backend.
 */
tkui_status tkui_edit_line_clear_undo(tkui_widget *widget)
{
    return app_edit_command(widget, APP_EDIT_CLEAR_UNDO, NULL);
}

/**
 * @brief Specifies modified without changing text/history and without CHANGE, including readonly/disabled.
 * @param widget A non-null, borrowed EditLine on its UI thread.
 * @param modified A non-zero value sets the attribute, a zero removes it.
 * @return OK or validation error; no SDK and allocation required.
 */
tkui_status tkui_edit_line_set_modified(tkui_widget *widget, int modified)
{
    tkui_status status = app_edit_check(widget);
    if (status != TKUI_OK)
    {
        return status;
    }
#ifdef TACTIK_SDL_APP_TEXT
    tkui_edit_model_modified(widget->edit->model, modified);
#else
    (void)modified;
#endif
    return tkui_sdl_app_remember(widget->state.app, TKUI_OK);
}

/**
 * @brief Reads modified models without SDK and allocations.
 * @param widget A non-null, borrowed EditLine on its UI thread.
 * @return 0/1 of the attribute or 0 if the verification fails.
 */
int tkui_edit_line_get_modified(const tkui_widget *widget)
{
    if (app_edit_check(widget) != TKUI_OK)
    {
        return 0;
    }
#ifdef TACTIK_SDL_APP_TEXT
    return tkui_edit_model_is_modified(widget->edit->model);
#else
    return 0;
#endif
}

/**
 * @brief Changes the read-only or password policy and negotiates the session/geometry without CHANGE.
 * @param widget A non-null, borrowed EditLine on its UI thread.
 * @param enabled Zero disables the policy, non-zero enables it.
 * @param password A non-zero value selects password, zero selects read-only.
 * @return OK or model/SDK/layout error; committed text is not changed.
 */
static tkui_status app_edit_set_policy(tkui_widget *widget, int enabled, int password)
{
    tkui_status status = app_edit_check(widget);
    if (status != TKUI_OK)
    {
        return status;
    }
#ifdef TACTIK_SDL_APP_TEXT
    {
        tkui_app *app = widget->state.app;
        tkui_window *window = (tkui_window *)tkui_core_tree_root(&tkui_sdl_app_tree, widget);
        if (password)
        {
            tkui_edit_model_password(widget->edit->model, enabled);
        }
        else
        {
            tkui_edit_model_read_only(widget->edit->model, enabled);
        }
        app->busy = 1;
        sdl_app_transaction = 1;
        status = tkui_sdl_edit_control_refresh(widget->edit->control);
        if (status == TKUI_OK)
        {
            status = tkui_sdl_app_layout_window(window);
        }
        tkui_sdl_canvas_invalidate(window->canvas, NULL);
        app->busy = 0;
        sdl_app_transaction = 0;
        return tkui_sdl_app_complete(app, status);
    }
#else
    (void)enabled;
    (void)password;
    return TKUI_ERROR_UNSUPPORTED;
#endif
}

/**
 * @brief Changes the UTF-16 limit of the public EditLine without CHANGE and with the cleanup of the inappropriate history.
 * @param widget A non-null, borrowed EditLine on its UI thread.
 * @param length The number of UTF-16 units is 0..32767 without zero.
 * @return OK or check/SDK/layout error; current suffix is reduced to integer graphs.
 */
tkui_status tkui_edit_line_set_max_length(tkui_widget *widget, int length)
{
    tkui_status status = app_edit_check(widget);
    if (status != TKUI_OK)
    {
        return status;
    }
    if (length < 0 || length > 32767)
    {
        return tkui_sdl_app_remember(widget->state.app, TKUI_ERROR_ARGUMENT);
    }
#ifdef TACTIK_SDL_APP_TEXT
    {
        tkui_app *app = widget->state.app;
        tkui_window *window = (tkui_window *)tkui_core_tree_root(&tkui_sdl_app_tree, widget);
        if (tkui_edit_model_maximum(widget->edit->model) == (size_t)length)
        {
            return tkui_sdl_app_remember(app, TKUI_OK);
        }
        app->busy = 1;
        sdl_app_transaction = 1;
        status = tkui_edit_model_set_maximum_utf16(widget->edit->model, (size_t)length);
        if (status == TKUI_OK)
        {
            status = tkui_sdl_edit_control_refresh(widget->edit->control);
        }
        if (status == TKUI_OK)
        {
            status = tkui_sdl_app_layout_window(window);
        }
        tkui_sdl_canvas_invalidate(window->canvas, NULL);
        app->busy = 0;
        sdl_app_transaction = 0;
        return tkui_sdl_app_complete(app, status);
    }
#else
    return TKUI_ERROR_UNSUPPORTED;
#endif
}

/**
 * @brief Reads the UTF-16 boundary of the public EditLine regardless of the wchar_t platform.
 * @param widget A non-null, borrowed EditLine on its UI thread.
 * @return Limit 0..32767 or 0 if check is wrong; default value is 32767.
 */
int tkui_edit_line_get_max_length(const tkui_widget *widget)
{
    if (app_edit_check(widget) != TKUI_OK)
    {
        return 0;
    }
#ifdef TACTIK_SDL_APP_TEXT
    return (int)tkui_edit_model_maximum(widget->edit->model);
#else
    return 0;
#endif
}

/**
 * @brief Allows readonly navigation/copying, prohibiting user change of value.
 * @param widget A non-null, borrowed EditLine on its UI thread.
 * @param read_only Zero allows input, non-zero denies.
 * @return OK or check/SDK/layout error; set_text remains enabled.
 */
tkui_status tkui_edit_line_set_read_only(tkui_widget *widget, int read_only)
{
    return app_edit_set_policy(widget, read_only, 0);
}

/**
 * @brief Reads the read-only field policy.
 * @param widget Borrowed live EditLine UI thread or NULL.
 * @return 0/1 policy, or 0 if validation fails.
 */
int tkui_edit_line_get_read_only(const tkui_widget *widget)
{
    if (app_edit_check(widget) != TKUI_OK)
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
 * @brief Enables password masking and disables custom export without changing text.
 * @param widget A non-null, borrowed EditLine on its UI thread.
 * @param password Zero displays text, non-zero includes a mask.
 * @return OK or check/SDK/layout error; software getter reads the source value.
 */
tkui_status tkui_edit_line_set_password(tkui_widget *widget, int password)
{
    return app_edit_set_policy(widget, password, 1);
}

/**
 * @brief Reads the password policy field.
 * @param widget Borrowed live EditLine UI thread or NULL.
 * @return 0/1 policy, or 0 if validation fails.
 */
int tkui_edit_line_get_password(const tkui_widget *widget)
{
    if (app_edit_check(widget) != TKUI_OK)
    {
        return 0;
    }
#ifdef TACTIK_SDL_APP_TEXT
    return tkui_edit_model_is_password(widget->edit->model);
#else
    return 0;
#endif
}

/**
 * @brief Atomically changes the UTF-8 placeholder without changing the value and without events.
 * @param widget A non-null, borrowed EditLine on its UI thread.
 * @param text Copyable single-line UTF-8 with zero up to 65536 bytes; not NULL, empty string removes hint.
 * @return OK or check/memory/text error; previous hint is retained on failure.
 */
tkui_status tkui_edit_line_set_placeholder_utf8(tkui_widget *widget, const char *text)
{
    tkui_status status = app_edit_check(widget);
    if (status != TKUI_OK)
    {
        return status;
    }
#ifdef TACTIK_SDL_APP_TEXT
    {
        tkui_app *app = widget->state.app;
        tkui_window *window = (tkui_window *)tkui_core_tree_root(&tkui_sdl_app_tree, widget);
        app->busy = 1;
        sdl_app_transaction = 1;
        status = tkui_sdl_edit_control_set_placeholder(widget->edit->control, text);
        app->busy = 0;
        sdl_app_transaction = 0;
        if (status == TKUI_OK)
        {
            tkui_sdl_canvas_invalidate(window->canvas, NULL);
        }
        return tkui_sdl_app_complete(app, status);
    }
#else
    (void)text;
    return TKUI_ERROR_UNSUPPORTED;
#endif
}

/**
 * @brief Copy UTF-8 placeholder regardless of value, readonly and password.
 * @param widget A non-null, borrowed EditLine on its UI thread.
 * @param buffer Output without intersection with the inner string; NULL requests size.
 * @param capacity Available bytes with zero; NULL is ignored, small buffer is kept.
 * @return Required bytes with zero, 1 without hint, or 0 if check failed.
 */
size_t tkui_edit_line_get_placeholder_utf8(const tkui_widget *widget, char *buffer, size_t capacity)
{
    if (app_edit_check(widget) != TKUI_OK)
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

/**
 * @brief Reads the single source of committed text for UTF-8 and classic getters.
 * @param widget Borrowing live node of UI thread after verification; not NULL.
 * @return Borrowed UTF-8 until next record/destroy; empty container text is not NULL.
 */
const char *tkui_sdl_app_widget_text(const tkui_widget *widget)
{
#ifdef TACTIK_SDL_APP_TEXT
    if (widget->progress)
    {
        return tkui_label_model_text(widget->progress->source);
    }
    if (widget->button)
    {
        return tkui_label_model_text(widget->button->model);
    }
    if (widget->label)
    {
        return tkui_label_model_text(widget->label->model);
    }
    if (widget->edit)
    {
        return tkui_edit_model_text(widget->edit->model);
    }
#endif
    return widget->text ? widget->text : "";
}

/**
 * @brief Copy the source UTF-8 text of the window/text view or the container's service caption.
 * @param widget Borrowed live handle of UI thread; not NULL.
 * @param buffer Borrowing output without intersection with internal text; NULL requests size.
 * @param capacity Available bytes with zero; ignored by NULL buffer.
 * @return Required capacity with zero or 0 on error; small buffer is retained.
 */
size_t tkui_get_text_utf8(const tkui_widget *widget, char *buffer, size_t capacity)
{
    const char *text;
    size_t bytes;
    if (tkui_sdl_app_widget_check((tkui_widget *)widget) != TKUI_OK)
    {
        return 0;
    }
#ifdef TACTIK_SDL_APP_TEXT
    if (widget->code)
    {
        return tkui_sdl_code_get_text(widget, buffer, capacity);
    }
#endif
    text = tkui_sdl_app_widget_text(widget);
    bytes = strlen(text) + 1;
    if (buffer && capacity >= bytes)
    {
        memcpy(buffer, text, bytes);
    }
    tkui_sdl_app_remember(widget->state.app, TKUI_OK);
    return bytes;
}

#ifdef TACTIK_SDL_APP_TEXT
/**
 * @brief Transactionally replaces the common caption model of the header or Off/On caption.
 * @param widget Borrowed live owner of UI thread; not NULL, already checked caller.
 * @param button Borrowed custom caption entry widget; not NULL.
 * @param text The verified caller is strict UTF-8 up to 65536 bytes with zero; not NULL, copied.
 * @return OK or error; if failed, the previous model/view and geometry are restored without CHANGE.
 */
tkui_status tkui_sdl_app_caption_set_text(tkui_widget *widget,
                                          tkui_sdl_app_button *button,
                                          const char *text)
{
    tkui_app *app = widget->state.app;
    tkui_status status;
    tkui_label_model *model = NULL, *previous_model;
    tkui_caption_view *view = NULL, *previous_view;
    tkui_button_content_placement previous_image_layout = button->image_layout;
    tkui_choice_placement previous_choice_layout = button->choice_layout;
    tkui_rating_placement previous_rating_layout = button->rating_layout;
    tkui_toggle_layout_input previous_toggle_input = widget->button->toggle_input;
    tkui_window *window = (tkui_window *)tkui_core_tree_root(&tkui_sdl_app_tree, widget);
    if (!strcmp(tkui_label_model_text(button->model), text))
    {
        return tkui_sdl_app_remember(app, TKUI_OK);
    }
    status = tkui_label_model_create(text, &model);
    if (status == TKUI_OK)
    {
        status = tkui_caption_view_create(model, button->font, &view);
    }
    if (status != TKUI_OK)
    {
        tkui_label_model_destroy(model);
        return tkui_sdl_app_remember(app, status);
    }
    /* Changing the caption does not reread the font file; the old cache lives until the full layout is successful. */
    previous_model = button->model;
    previous_view = button->view;
    button->model = model;
    button->view = view;
    app->busy = 1;
    status = tkui_sdl_app_layout_window(window);
    if (status != TKUI_OK)
    {
        button->model = previous_model;
        button->view = previous_view;
        button->image_layout = previous_image_layout;
        button->choice_layout = previous_choice_layout;
        button->rating_layout = previous_rating_layout;
        widget->button->toggle_input = previous_toggle_input;
        tkui_sdl_app_layout_window(window);
        tkui_caption_view_destroy(view);
        tkui_label_model_destroy(model);
    }
    else
    {
        tkui_caption_view_destroy(previous_view);
        tkui_label_model_destroy(previous_model);
        status = app_sdl_status(tkui_sdl_canvas_invalidate(window->canvas, NULL));
    }
    app->busy = 0;
    return tkui_sdl_app_remember(app, status);
}

/**
 * @brief Atomically replaces the empty list/tree caption and the mixed window snapshot.
 * @param widget Live ListView/ListBox/TreeView UI thread; not NULL, checked caller.
 * @param text Verified strict UTF-8 up to 65536 bytes with zero; is being copied.
 * @return OK or preparation error; failure saves the string, frame and geometry.
 */
static tkui_status app_set_empty_text(tkui_widget *widget, const char *text)
{
    tkui_app *app = widget->state.app;
    tkui_window *window = (tkui_window *)tkui_core_tree_root(&tkui_sdl_app_tree, widget);
    char *previous = widget->text, *copy;
    tkui_status status;
    tkui_sdl_app_sdk_guard guard;
    if (!strcmp(previous, text))
    {
        return tkui_sdl_app_remember(app, TKUI_OK);
    }
    copy = (char *)tkui_alloc(strlen(text) + 1);
    if (!copy)
    {
        return tkui_sdl_app_remember(app, TKUI_ERROR_MEMORY);
    }
    memcpy(copy, text, strlen(text) + 1);
    /* External neighbor lists can close the window from a callback when preparing a new layout. */
    tkui_sdl_app_dispatch_begin(app);
    guard = tkui_sdl_app_sdk_enter(app);
    widget->text = copy;
    if (window->state.update_depth)
    {
        if (widget->tree)
        {
            status = tkui_sdl_app_tree_stage(widget,
                                             &app->state.effective_theme,
                                             window->size.display_scale,
                                             app->state.high_contrast);
            tkui_sdl_app_tree_finish(widget, status == TKUI_OK);
        }
        else
        {
            status = tkui_sdl_app_list_stage(widget,
                                             &app->state.effective_theme,
                                             window->size.display_scale,
                                             app->state.high_contrast);
            tkui_sdl_app_list_finish(widget, status == TKUI_OK);
        }
        if (status == TKUI_OK)
        {
            window->state.layout_pending = 1;
        }
    }
    else
    {
        status = tkui_sdl_app_text_relayout_atomic(window);
    }
    if (status == TKUI_OK)
    {
        tkui_free(previous);
        tkui_sdl_canvas_invalidate(window->canvas, NULL);
    }
    else
    {
        widget->text = previous;
        tkui_free(copy);
    }
    tkui_sdl_app_sdk_leave(app, guard);
    return tkui_sdl_app_dispatch_end(app, status);
}

/**
 * @brief Prepares new Label text and recalculates the window if the caption measure has changed.
 * @param window Live UI thread window, not NULL. Saves layout request when package is open.
 * @param widget The placed caption with the new model and representation, not NULL.
 * @param local Required output. One means that the geometry of the tree remained the same.
 * @return OK or measurement or preparation error. The test measurement retains the previous dimensions.
 */
static tkui_status app_layout_label_text(tkui_window *window, tkui_widget *widget, int *local)
{
    int width = widget->state.desired_w;
    tkui_status status;
    *local = 0;
    if (!window->state.update_depth && !window->state.layout_pending &&
        widget->state.layout_placed && widget->state.layout.height >= 0)
    {
        /* The AUTO-height moves can change the selection of scroll bars to the width of the test
           viewport. With a fixed height, it is enough to check the previous width. */
        status = tkui_sdl_app_measure_axis(window, widget, 0);
        *local = width == widget->state.desired_w;
        widget->state.desired_w = width;
        if (status != TKUI_OK || *local)
        {
            return status == TKUI_OK ? tkui_sdl_app_text_prepare_label(window, widget) : status;
        }
    }
    return tkui_sdl_app_layout_window(window);
}
#endif

/**
 * @brief Changes UTF-8 text, official caption, empty list caption, or header without CHANGE.
 * @param widget A live UI thread component, including a container without a visible caption; not NULL.
 * @param text The UTF-8 string to be copied with zero, not NULL. The 65536 byte limit applies to captions.
 * @return Label/Window save text on failure; EditLine save the already written model on
 * subsequent failure of SDK/layout.
 * @note The same Label/Window text does not allocate memory and retains the selection. The text
 * of the Label placed with the previous measure is updated within its current boundaries.
 * EditLine discards undo, selection and preedit also when writing the previous value.
 */
tkui_status tkui_set_text_utf8(tkui_widget *widget, const char *text)
{
    tkui_status status = tkui_sdl_app_widget_check(widget);
    tkui_app *app;
    if (status != TKUI_OK)
    {
        return status;
    }
    app = widget->state.app;
#ifdef TACTIK_SDL_APP_TEXT
    if (widget->code)
    {
        return tkui_sdl_code_set_text(widget, text);
    }
#endif
    if (!tkui_utf8_validate(text) || strlen(text) > 65536)
    {
        return tkui_sdl_app_remember(app, TKUI_ERROR_ARGUMENT);
    }
#ifdef TACTIK_SDL_APP_TEXT
    if (widget->state.kind == TKUI_TAB_VIEW_ITEM)
    {
        return tkui_sdl_app_tab_set_header(widget, text);
    }
    if (widget->list || widget->tree)
    {
        return app_set_empty_text(widget, text);
    }
#endif
    if (widget->state.kind == TKUI_WINDOW)
    {
        char *copy;
        if (!strcmp(widget->text, text))
        {
            return tkui_sdl_app_remember(app, TKUI_OK);
        }
        copy = (char *)tkui_alloc(strlen(text) + 1);
        if (!copy)
        {
            return tkui_sdl_app_remember(app, TKUI_ERROR_MEMORY);
        }
        memcpy(copy, text, strlen(text) + 1);
        app->busy = 1;
        sdl_app_transaction = 1;
        status = app_sdl_status(tkui_sdl_window_set_title(widget->native, copy));
        sdl_app_transaction = 0;
        app->busy = 0;
        if (status == TKUI_OK)
        {
            tkui_free(widget->text);
            widget->text = copy;
        }
        else
        {
            tkui_free(copy);
        }
        return tkui_sdl_app_remember(app, status);
    }
#ifdef TACTIK_SDL_APP_TEXT
    if (widget->progress)
    {
        return tkui_sdl_app_progress_set_text(widget, text);
    }
    if (widget->state.kind == TKUI_COMBO_BOX)
    {
        return tkui_sdl_app_combo_text(widget, text);
    }
    if (widget->state.kind == TKUI_NUMBER_BOX)
    {
        return tkui_sdl_app_number_text(widget, text);
    }
    if (widget->edit)
    {
        tkui_window *window = (tkui_window *)tkui_core_tree_root(&tkui_sdl_app_tree, widget);
        app->busy = 1;
        sdl_app_transaction = 1;
        status = tkui_edit_model_set(widget->edit->model, text);
        if (status == TKUI_OK)
        {
            widget->state.edit.pending = 0;
            status = tkui_sdl_edit_control_refresh(widget->edit->control);
            if (status == TKUI_OK)
            {
                status = tkui_sdl_app_layout_window(window);
            }
            tkui_sdl_canvas_invalidate(window->canvas, NULL);
        }
        app->busy = 0;
        sdl_app_transaction = 0;
        return tkui_sdl_app_complete(app, status);
    }
    if (widget->button)
    {
        return tkui_sdl_app_caption_set_text(widget, widget->button, text);
    }
    if (widget->label)
    {
        tkui_sdl_app_label *label = widget->label;
        tkui_label_model *model = NULL, *previous_model;
        tkui_label_view *view = NULL, *previous_view;
        int local;
        tkui_window *window = (tkui_window *)tkui_core_tree_root(&tkui_sdl_app_tree, widget);
        if (!strcmp(tkui_label_model_text(label->model), text))
        {
            return tkui_sdl_app_remember(app, TKUI_OK);
        }
        if (label->pending_view || label->changing_text)
        {
            /* When re-entering from the list source, the current model is still borrowed by the window
               preview or the previous call to change the text. */
            return tkui_sdl_app_remember(app, TKUI_ERROR_ARGUMENT);
        }
        status = tkui_label_model_create(text, &model);
        if (status == TKUI_OK)
        {
            status = tkui_label_view_create(model, label->font, &view);
        }
        if (status != TKUI_OK)
        {
            tkui_label_model_destroy(model);
            return tkui_sdl_app_remember(app, status);
        }
        /* Full layout can call the list source and close the window. */
        tkui_sdl_app_dispatch_begin(app);
        label->changing_text = 1;
        previous_model = label->model;
        previous_view = label->view;
        label->model = model;
        label->view = view;
        label->measured_font = NULL;
        app->busy = 1;
        status = app_layout_label_text(window, widget, &local);
        if (status != TKUI_OK)
        {
            label->model = previous_model;
            label->view = previous_view;
            label->measured_font = NULL;
            if (!local && !widget->state.dead)
            {
                tkui_sdl_app_layout_window(window);
            }
            tkui_label_view_destroy(view);
            tkui_label_model_destroy(model);
        }
        else
        {
            if (label->control)
            {
                tkui_sdl_label_bind(label->control, model, view);
            }
            tkui_label_view_destroy(previous_view);
            tkui_label_model_destroy(previous_model);
            status = app_sdl_status(tkui_sdl_canvas_invalidate(
                window->canvas, local ? &widget->state.layout_bounds : NULL));
        }
        label->changing_text = 0;
        app->busy = 0;
        return tkui_sdl_app_dispatch_end(app, status);
    }
#endif
    /* Containers and graphic views store service text without changing the drawing or layout. */
    {
        char *copy;
        if (!strcmp(tkui_sdl_app_widget_text(widget), text))
        {
            return tkui_sdl_app_remember(app, TKUI_OK);
        }
        copy = (char *)tkui_alloc(strlen(text) + 1);
        if (!copy)
        {
            return tkui_sdl_app_remember(app, TKUI_ERROR_MEMORY);
        }
        memcpy(copy, text, strlen(text) + 1);
        tkui_free(widget->text);
        widget->text = copy;
        return tkui_sdl_app_remember(app, TKUI_OK);
    }
}

/**
 * @brief Configures the automatic focus modes of the available component.
 * @param widget Borrowed live node of UI thread; not NULL.
 * @param policy NONE/TAB/CLICK/STRONG; non-interactive nodes are allowed only NONE.
 * @return OK or ARGUMENT/THREAD; the current focus remains unchanged.
 */
tkui_status tkui_set_focus_policy(tkui_widget *widget, tkui_focus_policy policy)
{
    tkui_sdl_input_target target;
    tkui_status status = tkui_sdl_app_widget_check(widget);
    if (status != TKUI_OK)
    {
        return status;
    }
    tkui_sdl_app_input_read(widget, &target, NULL);
    if (!tkui_core_focus_policy_valid(policy, target.focus.focusable))
    {
        return tkui_sdl_app_remember(widget->state.app, TKUI_ERROR_ARGUMENT);
    }
    widget->state.focus_policy = policy;
    return tkui_sdl_app_remember(widget->state.app, TKUI_OK);
}

/**
 * @brief Borrows the SDK object of the top window, while preserving the virtuality of the components.
 * @param widget Live handle of the UI thread or NULL; ownership is retained by the tree.
 * @return SDL_Window* or NULL with UNSUPPORTED for virtual element/error cause in app.
 */
void *tkui_native_handle(const tkui_widget *widget)
{
    void *handle = NULL;
    tkui_status status = tkui_sdl_app_widget_check((tkui_widget *)widget);
    if (status != TKUI_OK)
    {
        return NULL;
    }
    if (widget->state.kind != TKUI_WINDOW)
    {
        tkui_sdl_app_remember(widget->state.app, TKUI_ERROR_UNSUPPORTED);
        return NULL;
    }
    status = app_sdl_status(tkui_sdl_window_native_handle(widget->native, &handle));
    tkui_sdl_app_remember(widget->state.app, status);
    return status == TKUI_OK ? handle : NULL;
}

/**
 * @brief Validate a public window and borrow its backend window.
 * @param window Borrowed window handle from the UI thread, possibly NULL.
 * @param native Required output for the borrowed backend handle.
 * @return OK or the window or backend error. Output changes on success.
 */
static tkui_status app_get_native_window(const tkui_window *window, SDL_Window **native)
{
    tkui_status status = app_window_check(window);
    if (status == TKUI_OK)
    {
        void *handle = NULL;
        status = app_sdl_status(tkui_sdl_window_native_handle(window->native, &handle));
        if (status == TKUI_OK)
        {
            *native = (SDL_Window *)handle;
        }
    }
    return status;
}

/**
 * @brief Read the client's size and display work area in desktop units.
 * @param window Borrowed live window of the UI thread.
 * @param client_size Optional client rectangle output.
 * @param work_area Optional display rectangle output.
 * @return OK or ARGUMENT, THREAD or PLATFORM. Outputs change only on success.
 */
tkui_status tkui_window_get_screen_geometry(const tkui_window *window,
                                            tkui_rect *client_size,
                                            tkui_rect *work_area)
{
    SDL_Window *native;
    tkui_rect client = { 0 };
    SDL_Rect desktop;
    tkui_status status = app_get_native_window(window, &native);
    if (status != TKUI_OK)
    {
        return status;
    }
    if (!client_size && !work_area)
    {
        return tkui_sdl_app_remember(window->state.app, TKUI_ERROR_ARGUMENT);
    }
    if ((client_size && !SDL_GetWindowSize(native, &client.width, &client.height)) ||
        (work_area && !SDL_GetDisplayUsableBounds(SDL_GetDisplayForWindow(native), &desktop)))
    {
        return tkui_sdl_app_remember(window->state.app, TKUI_ERROR_PLATFORM);
    }
    if (client_size)
    {
        *client_size = client;
    }
    if (work_area)
    {
        *work_area = (tkui_rect){ desktop.x, desktop.y, desktop.w, desktop.h };
    }
    return tkui_sdl_app_remember(window->state.app, TKUI_OK);
}

/**
 * @brief Request an absolute desktop position for the window.
 * @param window Borrowed live window of the UI thread.
 * @param x Horizontal desktop coordinate.
 * @param y Vertical desktop coordinate.
 * @return OK on submission or a validation or platform error.
 */
tkui_status tkui_window_set_position(tkui_window *window, int x, int y)
{
    SDL_Window *native;
    tkui_status status = app_get_native_window(window, &native);
    if (status != TKUI_OK)
    {
        return status;
    }
    return tkui_sdl_app_remember(
        window->state.app, SDL_SetWindowPosition(native, x, y) ? TKUI_OK : TKUI_ERROR_PLATFORM);
}

/**
 * @brief Request activation of a shown window.
 * @param window Borrowed live window of the UI thread.
 * @return OK on submission or a validation or platform error.
 */
tkui_status tkui_window_raise(tkui_window *window)
{
    SDL_Window *native;
    tkui_status status = app_get_native_window(window, &native);
    if (status != TKUI_OK)
    {
        return status;
    }
    return tkui_sdl_app_remember(window->state.app,
                                 SDL_RaiseWindow(native) ? TKUI_OK : TKUI_ERROR_PLATFORM);
}

/**
 * @brief Submit an asynchronous desktop fullscreen request.
 * @param window Borrowed live window of the UI thread.
 * @param fullscreen Nonzero to enter fullscreen or zero to restore the previous state.
 * @return OK on submission or a validation or platform error.
 */
tkui_status tkui_window_set_fullscreen(tkui_window *window, int fullscreen)
{
    SDL_Window *native;
    tkui_status status = app_get_native_window(window, &native);
    if (status != TKUI_OK)
    {
        return status;
    }
    status = SDL_SetWindowFullscreen(native, fullscreen != 0) ? TKUI_OK : TKUI_ERROR_PLATFORM;
    return tkui_sdl_app_remember(window->state.app, status);
}

/**
 * @brief Read the fullscreen state reported by the window system.
 * @param window Borrowed live window of the UI thread.
 * @param fullscreen Required output, assigned one in fullscreen or zero otherwise.
 * @return OK or a validation or platform error. Output changes on success.
 */
tkui_status tkui_window_get_fullscreen(const tkui_window *window, int *fullscreen)
{
    SDL_Window *native;
    tkui_status status = app_get_native_window(window, &native);
    if (status != TKUI_OK)
    {
        return status;
    }
    if (!fullscreen)
    {
        return tkui_sdl_app_remember(window->state.app, TKUI_ERROR_ARGUMENT);
    }
    *fullscreen = (SDL_GetWindowFlags(native) & SDL_WINDOW_FULLSCREEN) != 0;
    return tkui_sdl_app_remember(window->state.app, TKUI_OK);
}

/**
 * @brief Converts the physical sign offset to DIP with rounding from zero to half.
 * @param pixels The difference of coordinates int32_t or a non-negative physical size.
 * @param scale Positive end display scale window.
 * @return DIP with saturation to int, no overflow at very small scale.
 */
static int app_bounds_dip(int64_t pixels, double scale)
{
    double value = pixels / scale;
    value += value < 0 ? -0.5 : 0.5;
    if (value >= INT_MAX)
    {
        return INT_MAX;
    }
    if (value <= INT_MIN)
    {
        return INT_MIN;
    }
    return (int)value;
}

/**
 * @brief Reads the geometry of a virtual element relative to the logical parent in the DIP.
 * @param widget Live handle of UI thread or NULL; hidden node retains last placement.
 * @return A published rectangle; the window returns the client area x=y=0, error - all zeros.
 */
tkui_rect tkui_get_bounds(const tkui_widget *widget)
{
    tkui_rect result = { 0, 0, 0, 0 };
    const tkui_window *window;
    const tkui_core_rect *bounds, *parent;
    double scale;
    tkui_status status = tkui_sdl_app_widget_check((tkui_widget *)widget);
    if (status != TKUI_OK)
    {
        return result;
    }
    if (widget->state.kind == TKUI_WINDOW)
    {
        /* Wayland does not require global window coordinates; size reads the common SDK adapter. */
        tkui_window_get_client_size(widget, &result.width, &result.height);
        return result;
    }
    window = (const tkui_window *)tkui_core_tree_root(&tkui_sdl_app_tree, widget);
    scale = window->size.display_scale;
    if (!(scale > 0 && scale <= FLT_MAX))
    {
        tkui_sdl_app_remember(widget->state.app, TKUI_ERROR_PLATFORM);
        return result;
    }
    bounds = &widget->state.layout_bounds;
    parent = &widget->state.parent->state.layout_bounds;
    if (bounds->right < bounds->left || bounds->bottom < bounds->top)
    {
        tkui_sdl_app_remember(widget->state.app, TKUI_ERROR_PLATFORM);
        return result;
    }
    result.x = app_bounds_dip((int64_t)bounds->left - parent->left, scale);
    result.y = app_bounds_dip((int64_t)bounds->top - parent->top, scale);
    result.width = app_bounds_dip((int64_t)bounds->right - bounds->left, scale);
    result.height = app_bounds_dip((int64_t)bounds->bottom - bounds->top, scale);
    tkui_sdl_app_remember(widget->state.app, TKUI_OK);
    return result;
}

/**
 * @brief Reads the item's own focus policy.
 * @param widget Borrowed live handle of UI thread or NULL.
 * @return NONE/TAB/CLICK/STRONG; NONE on error/NULL.
 */
tkui_focus_policy tkui_get_focus_policy(const tkui_widget *widget)
{
    return tkui_sdl_app_widget_check((tkui_widget *)widget) == TKUI_OK ? widget->state.focus_policy
                                                                       : TKUI_FOCUS_NONE;
}

/**
 * @brief Checks the logical keyboard focus of a particular window element.
 * @param widget Borrowed live node of UI thread or NULL.
 * @return 1 for the current router focus recipient, otherwise 0, including errors.
 */
int tkui_has_focus(const tkui_widget *widget)
{
    tkui_window *window;
    if (tkui_sdl_app_widget_check((tkui_widget *)widget) != TKUI_OK)
    {
        return 0;
    }
    window = (tkui_window *)tkui_core_tree_root(&tkui_sdl_app_tree, widget);
    return window->input.focused == widget->state.id;
}

/**
 * @brief Passes the logical focus to the available visible element without activating the OS window.
 * @param widget Borrowed live interactive node of UI thread; not NULL.
 * @return Returns nothing; the status of the check/router is stored in the application.
 */
void tkui_focus(tkui_widget *widget)
{
    tkui_window *window;
    tkui_status status = tkui_sdl_app_widget_check(widget);
    if (status != TKUI_OK)
    {
        return;
    }
    window = (tkui_window *)tkui_core_tree_root(&tkui_sdl_app_tree, widget);
    sdl_app_transaction = 1;
    window->input_status = TKUI_OK;
    status = app_sdl_status(tkui_sdl_input_focus(&window->input, widget->state.id));
    sdl_app_transaction = 0;
    tkui_sdl_app_complete(widget->state.app, status == TKUI_OK ? window->input_status : status);
}

/**
 * @brief Enables or disables the Label selection controller and clears the range.
 * @param widget Borrowed live Label UI thread; not NULL.
 * @param selectable Zero prohibits selection, non-zero allows.
 * @return OK or ARGUMENT/THREAD/MEMORY/PLATFORM; failure to create retains the previous state.
 */
tkui_status tkui_label_set_selectable(tkui_widget *widget, int selectable)
{
    tkui_status status = tkui_sdl_app_widget_check(widget);
    if (status != TKUI_OK)
    {
        return status;
    }
    if (widget->state.kind != TKUI_LABEL)
    {
        return tkui_sdl_app_remember(widget->state.app, TKUI_ERROR_ARGUMENT);
    }
#ifdef TACTIK_SDL_APP_TEXT
    {
        tkui_sdl_app_label *label = widget->label;
        tkui_window *window = (tkui_window *)tkui_core_tree_root(&tkui_sdl_app_tree, widget);
        if ((label->control != NULL) == (selectable != 0))
        {
            return tkui_sdl_app_remember(widget->state.app, TKUI_OK);
        }
        if (selectable)
        {
            status = tkui_sdl_label_create_borrowed(
                window->native, label->model, label->view, &label->control);
            if (status != TKUI_OK)
            {
                return tkui_sdl_app_remember(widget->state.app, status);
            }
        }
        else
        {
            tkui_sdl_label_destroy(label->control);
            label->control = NULL;
        }
        widget->state.focus_policy = selectable ? TKUI_FOCUS_STRONG : TKUI_FOCUS_NONE;
        tkui_label_model_select(label->model, 0, 0);
        status = tkui_sdl_app_refresh_input(window);
        tkui_sdl_canvas_invalidate(window->canvas, NULL);
    }
#else
    (void)selectable;
    status = TKUI_ERROR_UNSUPPORTED;
#endif
    return tkui_sdl_app_remember(widget->state.app, status);
}

/**
 * @brief Reads the permission to assign a public Label.
 * @param widget Borrowed live Label UI thread or NULL.
 * @return 1 if a selection controller is present, otherwise 0, including incorrect type/stream.
 */
int tkui_label_get_selectable(const tkui_widget *widget)
{
    if (tkui_sdl_app_widget_check((tkui_widget *)widget) != TKUI_OK ||
        widget->state.kind != TKUI_LABEL)
    {
        return 0;
    }
#ifdef TACTIK_SDL_APP_TEXT
    return widget->label->control != NULL;
#else
    return 0;
#endif
}

/**
 * @brief Checks the live selectable Label before software selection operations.
 * @param widget Borrowed handle of UI thread or NULL.
 * @return OK or selection verification/type/deny error; no model state change.
 */
static tkui_status app_selection_check(const tkui_widget *widget)
{
    tkui_status status = tkui_sdl_app_widget_check((tkui_widget *)widget);
    if (status != TKUI_OK)
    {
        return status;
    }
    return tkui_sdl_app_remember(widget->state.app,
                                 tkui_label_get_selectable(widget) ? TKUI_OK : TKUI_ERROR_ARGUMENT);
}

/**
 * @brief Specifies a directional Label selection by UTF-16 indices with an extension to integers by graph.
 * @param widget Borrowed live selectable Label UI thread; not NULL.
 * @param start Non-negative UTF-16 anchor index; limited by text length.
 * @param end Non-negative UTF-16 active end index; reverse direction is allowed.
 * @return OK or ARGUMENT/THREAD; does not create events, empty cart is rounded to the left.
 */
tkui_status tkui_label_set_selection(tkui_widget *widget, int start, int end)
{
    tkui_status status = app_selection_check(widget);
    if (status != TKUI_OK)
    {
        return status;
    }
    if (start < 0 || end < 0)
    {
        return tkui_sdl_app_remember(widget->state.app, TKUI_ERROR_ARGUMENT);
    }
#ifdef TACTIK_SDL_APP_TEXT
    {
        tkui_window *window = (tkui_window *)tkui_core_tree_root(&tkui_sdl_app_tree, widget);
        status = tkui_label_model_select_utf16(widget->label->model, (size_t)start, (size_t)end);
        tkui_sdl_label_cancel_pointer(widget->label->control);
        tkui_sdl_canvas_invalidate(window->canvas, &widget->state.layout_bounds);
    }
#endif
    return tkui_sdl_app_remember(widget->state.app, status);
}

/**
 * @brief Reads the ordered Label range in UTF-16 code units on both platforms.
 * @param widget Borrowed live selectable Label UI thread; not NULL.
 * @param start Mandatory output start, saved on error.
 * @param end Mandatory non-exclusive end output, saved on error.
 * @return OK or ARGUMENT/THREAD; outputs must be separate objects.
 */
tkui_status tkui_label_get_selection(const tkui_widget *widget, int *start, int *end)
{
    tkui_status status = app_selection_check(widget);
    if (status != TKUI_OK)
    {
        return status;
    }
    if (!start || !end || start == end)
    {
        return tkui_sdl_app_remember(widget->state.app, TKUI_ERROR_ARGUMENT);
    }
#ifdef TACTIK_SDL_APP_TEXT
    {
        size_t anchor, caret;
        tkui_label_model_selection_utf16(widget->label->model, &anchor, &caret);
        *start = (int)(anchor < caret ? anchor : caret);
        *end = (int)(anchor > caret ? anchor : caret);
    }
#endif
    return tkui_sdl_app_remember(widget->state.app, TKUI_OK);
}

/**
 * @brief Copy selected UTF-8 Label text without allocations and reference to clipboard.
 * @param widget Borrowed live selectable Label UI thread; not NULL.
 * @param buffer Output without intersection with internal text, NULL requests size.
 * @param capacity Available bytes with zero; small buffer is saved, NULL is ignored.
 * @return Required bytes with zero, 1 for empty selection, 0 for validation failure.
 */
size_t tkui_label_get_selected_text_utf8(const tkui_widget *widget, char *buffer, size_t capacity)
{
    if (app_selection_check(widget) != TKUI_OK)
    {
        return 0;
    }
#ifdef TACTIK_SDL_APP_TEXT
    return tkui_label_model_selected_text(widget->label->model, buffer, capacity);
#else
    (void)buffer;
    (void)capacity;
    return 0;
#endif
}

/**
 * @brief Converts the checked UTF-8 range to wchar_t without allocations.
 * @param text Borrowed valid string; not NULL.
 * @param first Initial scalar byte limit, no longer last.
 * @param last The final byte limit in a string.
 * @param buffer Output of sufficient size or NULL for counting; does not intersect with text.
 * @return The number of wchar_t with zero; UTF-16 with sizeof(wchar_t)=2, scalars with sizeof(wchar_t)=4.
 */
size_t tkui_sdl_app_wide_range(const char *text, size_t first, size_t last, wchar_t *buffer)
{
    size_t written = 0;
    while (first < last)
    {
        uint32_t scalar;
        size_t bytes =
            tkui_utf8_decode_scalar((const unsigned char *)text + first, last - first, &scalar);
        if (sizeof(wchar_t) == 2 && scalar > 0xffffu)
        {
            if (buffer)
            {
                buffer[written] = (wchar_t)(0xd800u + ((scalar - 0x10000u) >> 10));
                buffer[written + 1] = (wchar_t)(0xdc00u + ((scalar - 0x10000u) & 0x3ffu));
            }
            written += 2;
        }
        else
        {
            if (buffer)
            {
                buffer[written] = (wchar_t)scalar;
            }
            ++written;
        }
        first += bytes;
    }
    if (buffer)
    {
        buffer[written] = 0;
    }
    return written + 1;
}

/**
 * @brief Sets the EditLine range to UTF-16, extending non-empty boundaries to graphs.
 * @param widget A non-null, borrowed EditLine on its UI thread.
 * @param start Non-negative UTF-16 index, after the end is limited by length.
 * @param length Non-negative UTF-16 length; zero sets the cart to the left.
 * @return OK or argument/flow/SDK/prepare error; text and CHANGE remain unchanged.
 */
tkui_status tkui_edit_line_set_selection(tkui_widget *widget, int start, int length)
{
    tkui_status status = app_edit_check(widget);
    if (status != TKUI_OK)
    {
        return status;
    }
    if (start < 0 || length < 0)
    {
        return tkui_sdl_app_remember(widget->state.app, TKUI_ERROR_ARGUMENT);
    }
#ifdef TACTIK_SDL_APP_TEXT
    {
        tkui_app *app = widget->state.app;
        tkui_window *window = (tkui_window *)tkui_core_tree_root(&tkui_sdl_app_tree, widget);
        /* The addition is performed in size_t: two non-negative ints do not overflow it. */
        status = tkui_edit_model_select_utf16(
            widget->edit->model, (size_t)start, (size_t)start + (size_t)length);
        app->busy = 1;
        sdl_app_transaction = 1;
        if (status == TKUI_OK)
        {
            status = tkui_sdl_edit_control_refresh(widget->edit->control);
        }
        if (status == TKUI_OK)
        {
            status = tkui_sdl_edit_control_prepare_current(widget->edit->control);
        }
        tkui_sdl_canvas_invalidate(window->canvas, &widget->state.layout_bounds);
        app->busy = 0;
        sdl_app_transaction = 0;
    }
#endif
    return tkui_sdl_app_remember(widget->state.app, status);
}

/**
 * @brief Selects the entire EditLine without changing the text/history and without CHANGE.
 * @param widget A non-null, borrowed EditLine on its UI thread.
 * @return OK or check/SDK/prepare error; works also without focus and in readonly.
 */
tkui_status tkui_edit_line_select_all(tkui_widget *widget)
{
    return tkui_edit_line_set_selection(widget, 0, INT_MAX);
}

/**
 * @brief Checks and atomically replaces field command combinations.
 * @param widget The EditLine live field of the UI thread, not NULL.
 * @param items The application command table to be copied or NULL if count=0.
 * @param count The number of elements in the array.
 * @return OK or a validation, platform, or memory error.
 */
tkui_status tkui_edit_line_set_command_keymap(tkui_widget *widget,
                                              const tkui_code_binding *items,
                                              size_t count)
{
    tkui_status status = app_edit_check(widget);
    if (status != TKUI_OK)
    {
        return status;
    }
#ifdef TACTIK_SDL_APP_TEXT
    tkui_code_binding *copy = NULL;
    size_t i;
    if ((count && !items) || count > SIZE_MAX / sizeof(*copy))
    {
        return tkui_sdl_app_remember(widget->state.app, TKUI_ERROR_ARGUMENT);
    }
    for (i = 0; i < count; ++i)
    {
        if (!items[i].key || items[i].modifiers > 15 || items[i].extend ||
            items[i].command < TKUI_CODE_ACTION_CUSTOM_FIRST ||
            items[i].command > TKUI_CODE_ACTION_CUSTOM_LAST)
        {
            return tkui_sdl_app_remember(widget->state.app, TKUI_ERROR_ARGUMENT);
        }
    }
    if (count)
    {
        copy = tkui_alloc(count * sizeof(*copy));
        if (!copy)
        {
            return tkui_sdl_app_remember(widget->state.app, TKUI_ERROR_MEMORY);
        }
        memcpy(copy, items, count * sizeof(*copy));
    }
    tkui_free(widget->edit->command_keys);
    widget->edit->command_keys = copy;
    widget->edit->command_key_count = count;
    return TKUI_OK;
#else
    (void)items;
    (void)count;
    return tkui_sdl_app_remember(widget->state.app, TKUI_ERROR_UNSUPPORTED);
#endif
}

/**
 * @brief Reads EditLine ordered selection in UTF-16 units on both platforms.
 * @param widget A non-null, borrowed EditLine on its UI thread.
 * @param start The start output is either NULL if only length is needed.
 * @param length Output length or NULL if only start is required; at least one output is required.
 * @return OK or check/argument error; error saves output, no allocations.
 */
tkui_status tkui_edit_line_get_selection(const tkui_widget *widget, int *start, int *length)
{
    tkui_status status = app_edit_check(widget);
    if (status != TKUI_OK)
    {
        return status;
    }
    if (!start && !length)
    {
        return tkui_sdl_app_remember(widget->state.app, TKUI_ERROR_ARGUMENT);
    }
#ifdef TACTIK_SDL_APP_TEXT
    {
        size_t anchor, caret, first, last;
        status = tkui_edit_model_selection_utf16(widget->edit->model, &anchor, &caret);
        if (status == TKUI_OK)
        {
            first = anchor < caret ? anchor : caret;
            last = anchor > caret ? anchor : caret;
            if (start)
            {
                *start = (int)first;
            }
            if (length)
            {
                *length = (int)(last - first);
            }
        }
    }
#endif
    return tkui_sdl_app_remember(widget->state.app, status);
}

/**
 * @brief Copy the selected UTF-8 EditLine without allocations and without referring to the clipboard.
 * @param widget A non-null, borrowed EditLine on its UI thread.
 * @param buffer Output without intersection with the model or NULL for size request.
 * @param capacity Available bytes with zero; small buffer is saved, NULL is ignored.
 * @return Required bytes with zero, 1 for empty range, 0 for check error.
 */
size_t tkui_edit_line_get_selected_text_utf8(const tkui_widget *widget,
                                             char *buffer,
                                             size_t capacity)
{
    if (app_edit_check(widget) != TKUI_OK)
    {
        return 0;
    }
#ifdef TACTIK_SDL_APP_TEXT
    {
        const char *text = tkui_edit_model_text(widget->edit->model);
        size_t anchor, caret, first, last, required;
        tkui_edit_model_selection(widget->edit->model, &anchor, &caret);
        first = anchor < caret ? anchor : caret;
        last = anchor > caret ? anchor : caret;
        required = last - first + 1;
        if (buffer && capacity >= required)
        {
            memcpy(buffer, text + first, required - 1);
            buffer[required - 1] = 0;
        }
        return required;
    }
#else
    (void)buffer;
    (void)capacity;
    return 0;
#endif
}

/**
 * @brief Copy the EditLine selection to the wchar_t platform without allocations.
 * @param widget A non-null, borrowed EditLine on its UI thread.
 * @param buffer Output without intersection with the model or NULL for size request.
 * @param capacity wchar_t capacity with zero; small buffer is saved, NULL is ignored.
 * @return Required wchar_t with zero, 1 for empty range, 0 for validation error.
 */
size_t tkui_edit_line_get_selected_text(const tkui_widget *widget, wchar_t *buffer, size_t capacity)
{
    if (app_edit_check(widget) != TKUI_OK)
    {
        return 0;
    }
#ifdef TACTIK_SDL_APP_TEXT
    {
        const char *text = tkui_edit_model_text(widget->edit->model);
        size_t anchor, caret, first, last, required;
        tkui_edit_model_selection(widget->edit->model, &anchor, &caret);
        first = anchor < caret ? anchor : caret;
        last = anchor > caret ? anchor : caret;
        required = tkui_sdl_app_wide_range(text, first, last, NULL);
        if (buffer && capacity >= required)
        {
            tkui_sdl_app_wide_range(text, first, last, buffer);
        }
        return required;
    }
#else
    (void)buffer;
    (void)capacity;
    return 0;
#endif
}

/**
 * @brief Copy the selection to wchar_t of the appropriate platform without allocations.
 * @param widget Borrowed live selectable Label UI thread; not NULL.
 * @param buffer Output without intersection with the model or NULL for size request.
 * @param capacity Capacity in wchar_t with zero; small buffer is saved, NULL is ignored.
 * @return Required capacity with zero, 1 for empty range, 0 for check error.
 */
size_t tkui_label_get_selected_text(const tkui_widget *widget, wchar_t *buffer, size_t capacity)
{
    if (app_selection_check(widget) != TKUI_OK)
    {
        return 0;
    }
#ifdef TACTIK_SDL_APP_TEXT
    {
        const char *text = tkui_label_model_text(widget->label->model);
        size_t anchor, caret, first, last, required;
        tkui_label_model_selection(widget->label->model, &anchor, &caret);
        first = anchor < caret ? anchor : caret;
        last = anchor > caret ? anchor : caret;
        required = tkui_sdl_app_wide_range(text, first, last, NULL);
        if (buffer && capacity >= required)
        {
            tkui_sdl_app_wide_range(text, first, last, buffer);
        }
        return required;
    }
#else
    (void)buffer;
    (void)capacity;
    return 0;
#endif
}

/**
 * @brief Copy selected text to the clipboard regardless of enabled/visible and logical focus.
 * @param widget Borrowed live selectable Label UI thread; not NULL.
 * @return OK or check/memory/clipboard error; empty selection saves clipboard.
 */
tkui_status tkui_label_copy_selection(tkui_widget *widget)
{
    tkui_status status = app_selection_check(widget);
    if (status != TKUI_OK)
    {
        return status;
    }
#ifdef TACTIK_SDL_APP_TEXT
    sdl_app_transaction = 1;
    status = tkui_sdl_label_copy_selection(widget->label->control);
    sdl_app_transaction = 0;
#endif
    return tkui_sdl_app_remember(widget->state.app, status);
}

/**
 * @brief Changes the horizontal alignment of the text and prepares a new frame.
 * @param widget Borrowed live handle of UI thread; not NULL.
 * @param alignment LEFT/CENTER/RIGHT; other values are rejected without changing the state.
 * @return OK or argument/flow/measurement error; failure keeps alignment.
 */
tkui_status tkui_set_text_align(tkui_widget *widget, tkui_text_align alignment)
{
    tkui_status status = tkui_sdl_app_widget_check(widget);
    tkui_text_align previous;
    tkui_window *window;
    if (status != TKUI_OK)
    {
        return status;
    }
    if (alignment < TKUI_TEXT_LEFT || alignment > TKUI_TEXT_RIGHT)
    {
        return tkui_sdl_app_remember(widget->state.app, TKUI_ERROR_ARGUMENT);
    }
#ifdef TACTIK_SDL_APP_TEXT
    if (widget->picker)
    {
        return tkui_sdl_app_picker_set_appearance(widget, NULL, alignment);
    }
    if (widget->calendar)
    {
        return tkui_sdl_app_calendar_set_appearance(widget, NULL, alignment);
    }
    if (widget->tab || widget->state.kind == TKUI_TAB_VIEW_ITEM)
    {
        return tkui_sdl_app_tab_set_appearance(widget, NULL, alignment);
    }
#endif
    previous = widget->state.text_align;
    widget->state.text_align = alignment;
    window = (tkui_window *)tkui_core_tree_root(&tkui_sdl_app_tree, widget);
#ifdef TACTIK_SDL_APP_TEXT
    if (widget->tree || widget->breadcrumb)
    {
        tkui_app *app = widget->state.app;
        tkui_sdl_app_sdk_guard guard;
        tkui_widget *editor =
            widget->tree && widget->state.tree_view.edit_active ? widget->tree->edit_control : NULL;
        tkui_text_align editor_alignment = editor ? editor->state.text_align : TKUI_TEXT_LEFT;
        if (editor)
        {
            /* The caption and service field alignment is changed by one transaction. */
            editor->state.text_align = alignment;
        }
        /* Placed captions are published together: late refusal preserves the neighboring frame. */
        tkui_sdl_app_dispatch_begin(app);
        guard = tkui_sdl_app_sdk_enter(app);
        if (window->state.update_depth)
        {
            if (widget->breadcrumb)
            {
                status = tkui_sdl_app_breadcrumb_stage(widget,
                                                       &app->state.effective_theme,
                                                       window->size.display_scale,
                                                       app->state.high_contrast);
                tkui_sdl_app_breadcrumb_finish(widget, status == TKUI_OK);
            }
            else
            {
                status = tkui_sdl_app_tree_stage(widget,
                                                 &app->state.effective_theme,
                                                 window->size.display_scale,
                                                 app->state.high_contrast);
                tkui_sdl_app_tree_finish(widget, status == TKUI_OK);
            }
            if (status == TKUI_OK)
            {
                window->state.layout_pending = 1;
            }
        }
        else
        {
            status = tkui_sdl_app_text_relayout_atomic(window);
        }
        if (status != TKUI_OK)
        {
            widget->state.text_align = previous;
            if (editor)
            {
                editor->state.text_align = editor_alignment;
            }
        }
        else
        {
            tkui_sdl_canvas_invalidate(window->canvas, NULL);
        }
        tkui_sdl_app_sdk_leave(app, guard);
        return tkui_sdl_app_dispatch_end(app, status);
    }
#endif
    status = tkui_sdl_app_layout_window(window);
    if (status != TKUI_OK)
    {
        widget->state.text_align = previous;
        tkui_sdl_app_layout_window(window);
        return tkui_sdl_app_remember(widget->state.app, status);
    }
    status = tkui_sdl_app_menu_cancel_branch(widget);
    if (status != TKUI_OK)
    {
        return tkui_sdl_app_complete(widget->state.app, status);
    }
    return tkui_sdl_app_complete(widget->state.app,
                                 app_sdl_status(tkui_sdl_canvas_invalidate(window->canvas, NULL)));
}

/**
 * @brief Returns its own horizontal alignment without reading another stream.
 * @param widget Borrowed live handle of UI thread or NULL.
 * @return Saved LEFT/CENTER/RIGHT or LEFT on error/NULL.
 */
tkui_text_align tkui_get_text_align(const tkui_widget *widget)
{
    return tkui_sdl_app_widget_check((tkui_widget *)widget) == TKUI_OK ? widget->state.text_align
                                                                       : TKUI_TEXT_LEFT;
}

/**
 * @brief Copy the checked rules and immediately recalculate the physical geometry of the window.
 * @param widget Borrowed live element of UI thread; not NULL.
 * @param layout Borrowing DIP rules; not NULL, copied with valid fields.
 * @return OK or check/flow/measurement error; refusal preserves previous rules.
 */
tkui_status tkui_set_layout(tkui_widget *widget, const tkui_layout *layout)
{
    tkui_status status = tkui_sdl_app_widget_check(widget);
    tkui_window *window;
    tkui_layout previous;
    if (status != TKUI_OK)
    {
        return status;
    }
    if (!tkui_layout_valid(layout))
    {
        return tkui_sdl_app_remember(widget->state.app, TKUI_ERROR_ARGUMENT);
    }
    previous = widget->state.layout;
    widget->state.layout = *layout;
    window = (tkui_window *)tkui_core_tree_root(&tkui_sdl_app_tree, widget);
    status = tkui_sdl_app_layout_window(window);
    if (status != TKUI_OK)
    {
        widget->state.layout = previous;
        tkui_sdl_app_layout_window(window);
        return tkui_sdl_app_remember(widget->state.app, status);
    }
    status = tkui_sdl_app_menu_cancel_branch(widget);
    if (status != TKUI_OK)
    {
        return tkui_sdl_app_complete(widget->state.app, status);
    }
    return tkui_sdl_app_complete(widget->state.app,
                                 app_sdl_status(tkui_sdl_canvas_invalidate(window->canvas, NULL)));
}

/**
 * @brief Returns a copy of the logical rules without converting DIP to pixels.
 * @param widget Borrowed live element of UI thread or NULL.
 * @return Copy rules or default rules on error/NULL; the other thread does not read the field.
 */
tkui_layout tkui_get_layout(const tkui_widget *widget)
{
    return tkui_sdl_app_widget_check((tkui_widget *)widget) == TKUI_OK ? widget->state.layout
                                                                       : tkui_layout_default();
}

/**
 * @brief Preserves custom style and updates placement/frame without user events.
 * @param widget Borrowed live element of UI thread; not NULL.
 * @param style Borrowed style; not NULL, only enabled override_mask fields are checked.
 * @return OK or check/flow/measurement error; reject retains the previous style.
 */
tkui_status tkui_set_style(tkui_widget *widget, const tkui_style *style)
{
    tkui_status status = tkui_sdl_app_widget_check(widget);
    tkui_window *window;
    tkui_style previous;
    if (status != TKUI_OK)
    {
        return status;
    }
    if (!tkui_core_style_valid(style))
    {
        return tkui_sdl_app_remember(widget->state.app, TKUI_ERROR_ARGUMENT);
    }
#ifdef TACTIK_SDL_APP_TEXT
    if (widget->picker)
    {
        return tkui_sdl_app_picker_set_appearance(widget, style, widget->state.text_align);
    }
    if (widget->calendar)
    {
        return tkui_sdl_app_calendar_set_appearance(widget, style, widget->state.text_align);
    }
    if (widget->tab || widget->state.kind == TKUI_TAB_VIEW_ITEM)
    {
        return tkui_sdl_app_tab_set_appearance(widget, style, widget->state.text_align);
    }
#endif
    previous = widget->state.style;
#ifdef TACTIK_SDL_APP_TEXT
    if (widget->list || widget->tree || widget->breadcrumb || widget->code || widget->chart)
    {
        tkui_app *app = widget->state.app;
        tkui_sdl_app_sdk_guard guard;
        tkui_widget *editor =
            widget->tree && widget->state.tree_view.edit_active ? widget->tree->edit_control : NULL;
        tkui_style editor_style;
        if (editor)
        {
            editor_style = editor->state.style;
            editor->state.style = *style;
        }
        window = (tkui_window *)tkui_core_tree_root(&tkui_sdl_app_tree, widget);
        tkui_sdl_app_dispatch_begin(app);
        guard = tkui_sdl_app_sdk_enter(app);
        widget->state.style = *style;
        if (window->state.update_depth)
        {
            if (widget->chart)
            {
                status = tkui_sdl_app_chart_stage(widget,
                                                  &app->state.effective_theme,
                                                  window->size.display_scale,
                                                  app->state.high_contrast);
                tkui_sdl_app_chart_finish(widget, status == TKUI_OK);
            }
            else if (widget->code)
            {
                status = tkui_sdl_code_stage(widget,
                                             &app->state.effective_theme,
                                             window->size.display_scale,
                                             app->state.high_contrast);
                tkui_sdl_code_finish(widget->code, status == TKUI_OK);
            }
            else if (widget->tree)
            {
                status = tkui_sdl_app_tree_stage(widget,
                                                 &app->state.effective_theme,
                                                 window->size.display_scale,
                                                 app->state.high_contrast);
                if (status == TKUI_OK && editor)
                {
                    status = tkui_sdl_app_edit_stage(editor->edit,
                                                     &app->state.effective_theme,
                                                     style,
                                                     window->size.display_scale,
                                                     app->state.high_contrast);
                }
                if (editor)
                {
                    if (status == TKUI_OK)
                    {
                        tkui_sdl_app_edit_commit(editor->edit);
                    }
                    else
                    {
                        tkui_sdl_app_edit_discard(editor->edit);
                    }
                }
                tkui_sdl_app_tree_finish(widget, status == TKUI_OK);
            }
            else if (widget->breadcrumb)
            {
                status = tkui_sdl_app_breadcrumb_stage(widget,
                                                       &app->state.effective_theme,
                                                       window->size.display_scale,
                                                       app->state.high_contrast);
                tkui_sdl_app_breadcrumb_finish(widget, status == TKUI_OK);
            }
            else
            {
                status = tkui_sdl_app_list_stage(widget,
                                                 &app->state.effective_theme,
                                                 window->size.display_scale,
                                                 app->state.high_contrast);
                tkui_sdl_app_list_finish(widget, status == TKUI_OK);
            }
            if (status == TKUI_OK)
            {
                window->state.layout_pending = 1;
            }
        }
        else
        {
            /* All neighbors are prepared independently, so the late OOM retains the previous frame. */
            status = tkui_sdl_app_text_relayout_atomic(window);
        }
        if (status != TKUI_OK)
        {
            widget->state.style = previous;
            if (editor)
            {
                editor->state.style = editor_style;
            }
        }
        else
        {
            tkui_sdl_canvas_invalidate(window->canvas, NULL);
        }
        tkui_sdl_app_sdk_leave(app, guard);
        return tkui_sdl_app_dispatch_end(app, status);
    }
    if (widget->menu_bar)
    {
        widget->state.style = *style;
        status = tkui_sdl_app_menu_bar_publish(widget, NULL);
        if (status != TKUI_OK)
        {
            widget->state.style = previous;
        }
        return tkui_sdl_app_remember(widget->state.app, status);
    }
    if (widget->slider)
    {
        tkui_app *app = widget->state.app;
        tkui_sdl_app_sdk_guard guard;
        tkui_sdl_app_dispatch_begin(app);
        guard = tkui_sdl_app_sdk_enter(app);
        widget->state.style = *style;
        status = tkui_sdl_app_slider_publish(widget);
        if (status != TKUI_OK)
        {
            widget->state.style = previous;
        }
        tkui_sdl_app_sdk_leave(app, guard);
        return tkui_sdl_app_dispatch_end(app, status);
    }
    if (widget->progress)
    {
        tkui_app *app = widget->state.app;
        tkui_sdl_app_sdk_guard guard;
        tkui_sdl_app_dispatch_begin(app);
        guard = tkui_sdl_app_sdk_enter(app);
        widget->state.style = *style;
        status = tkui_sdl_app_progress_publish(widget, 1);
        if (status != TKUI_OK)
        {
            widget->state.style = previous;
        }
        tkui_sdl_app_sdk_leave(app, guard);
        return tkui_sdl_app_dispatch_end(app, status);
    }
    if ((widget->label || widget->edit || widget->button) &&
        !tkui_core_style_fonts_equal(&previous, style))
    {
        window = (tkui_window *)tkui_core_tree_root(&tkui_sdl_app_tree, widget);
        widget->state.app->busy = 1;
        sdl_app_transaction = 1;
        if (widget->button)
        {
            status = tkui_sdl_app_button_stage(widget->button,
                                               &widget->state.app->state.effective_theme,
                                               style,
                                               window->size.display_scale,
                                               widget->state.app->state.high_contrast);
        }
        else if (widget->label)
        {
            status = tkui_sdl_app_label_stage(widget->label,
                                              &widget->state.app->state.effective_theme,
                                              style,
                                              window->size.display_scale,
                                              widget->state.app->state.high_contrast);
        }
        else
        {
            status = tkui_sdl_app_edit_stage(widget->edit,
                                             &widget->state.app->state.effective_theme,
                                             style,
                                             window->size.display_scale,
                                             widget->state.app->state.high_contrast);
        }
        widget->state.app->busy = 0;
        sdl_app_transaction = 0;
        if (status != TKUI_OK)
        {
            return tkui_sdl_app_remember(widget->state.app, status);
        }
    }
#endif
    widget->state.style = *style;
    window = (tkui_window *)tkui_core_tree_root(&tkui_sdl_app_tree, widget);
    status = tkui_sdl_app_layout_window(window);
    if (status != TKUI_OK)
    {
        widget->state.style = previous;
#ifdef TACTIK_SDL_APP_TEXT
        tkui_sdl_app_label_discard(widget->label);
        tkui_sdl_app_edit_discard(widget->edit);
        tkui_sdl_app_button_discard(widget->button);
        tkui_sdl_app_menu_bar_finish(widget, 0);
#endif
        tkui_sdl_app_layout_window(window);
        return tkui_sdl_app_remember(widget->state.app, status);
    }
#ifdef TACTIK_SDL_APP_TEXT
    tkui_sdl_app_label_commit(widget->label);
    tkui_sdl_app_edit_commit(widget->edit);
    tkui_sdl_app_button_commit(widget->button);
    tkui_sdl_app_menu_bar_finish(widget, 1);
#endif
    status = tkui_sdl_app_menu_cancel_branch(widget);
    if (status != TKUI_OK)
    {
        return tkui_sdl_app_complete(widget->state.app, status);
    }
    return tkui_sdl_app_complete(widget->state.app,
                                 app_sdl_status(tkui_sdl_canvas_invalidate(window->canvas, NULL)));
}

/**
 * @brief Returns a copy of the requested style without theme resolution and high contrast.
 * @param widget Borrowed live element of UI thread or NULL.
 * @return Copy of style or null structure on error/NULL; the other thread does not read the field.
 */
tkui_style tkui_get_style(const tkui_widget *widget)
{
    tkui_style empty = { 0 };
    return tkui_sdl_app_widget_check((tkui_widget *)widget) == TKUI_OK ? widget->state.style
                                                                       : empty;
}

/**
 * @brief Allows or denies logical entry of the branch without changing the local flags of the children.
 * @param widget Borrowed live element of UI thread; not NULL.
 * @param enabled Zero prohibits, any other value allows interaction.
 * @return Returns nothing; terminates the transitions of the inaccessible branch, disables the
 * frame, the transfer is cancelled until the branch is disconnected; the result is saved in the
 * app.
 */
void tkui_set_enabled(tkui_widget *widget, int enabled)
{
    tkui_window *window;
    tkui_app *app;
    tkui_status status;
    if (tkui_sdl_app_widget_check(widget) != TKUI_OK)
    {
        return;
    }
    app = widget->state.app;
    tkui_sdl_app_dispatch_begin(app);
    if (!enabled)
    {
        tkui_sdl_app_data_drag_cancel_branch(widget);
        if (widget->state.dead)
        {
            tkui_sdl_app_dispatch_end(app, TKUI_OK);
            return;
        }
    }
    widget->state.enabled = enabled != 0;
    if (!enabled)
    {
        /* The stop of transitions is not dependent on the subsequent success of measuring the tree. */
        tkui_sdl_app_motion_reset(widget);
        status = tkui_sdl_app_menu_cancel_branch(widget);
        if (status != TKUI_OK)
        {
            tkui_sdl_app_dispatch_end(app, status);
            return;
        }
    }
    window = (tkui_window *)tkui_core_tree_root(&tkui_sdl_app_tree, widget);
    status = tkui_sdl_app_refresh_input(window);
    tkui_sdl_canvas_invalidate(window->canvas, NULL);
#ifdef TACTIK_SDL_APP_TEXT
    if (status == TKUI_OK && !window->state.dead)
    {
        /* The GIF resuming after enable is not dependent on the first subsequent prepare. */
        tkui_sdl_app_gif_refresh(widget);
    }
#endif
    tkui_sdl_app_dispatch_end(app, status);
}

/**
 * @brief Checks the logical availability of an element over the entire parent chain.
 * @param widget Borrowed live handle of UI thread or NULL.
 * @return 1 if element and ancestors enabled, otherwise 0; hiding does not change availability.
 */
int tkui_get_enabled(const tkui_widget *widget)
{
    return tkui_sdl_app_widget_check((tkui_widget *)widget) == TKUI_OK &&
           tkui_core_tree_enabled(&tkui_sdl_app_tree, widget);
}

/**
 * @brief Immediately changes the visibility of the branch, putting off the layout when an update package is active.
 * @param widget Borrowed live handle of UI thread; not NULL.
 * @param visible Zero hides, nonzero shows; WINDOW display requires a completed package.
 * @return Returns nothing; port cancels before hiding, SDL show/hide only for WINDOW; result
 * saved in app, callbacks can cancel and delete branch.
 */
void tkui_set_visible(tkui_widget *widget, int visible)
{
    tkui_status status = tkui_sdl_app_widget_check(widget);
    tkui_app *app;
    tkui_window *window;
    if (status != TKUI_OK)
    {
        return;
    }
    app = widget->state.app;
    tkui_sdl_app_dispatch_begin(app);
    if (!visible)
    {
        tkui_sdl_app_data_drag_cancel_branch(widget);
        if (widget->state.dead)
        {
            tkui_sdl_app_dispatch_end(app, TKUI_OK);
            return;
        }
        status = tkui_sdl_app_menu_cancel_branch(widget);
        if (status != TKUI_OK)
        {
            tkui_sdl_app_dispatch_end(app, status);
            return;
        }
    }
    if (widget->state.kind == TKUI_WINDOW)
    {
        if (visible && widget->state.update_depth)
        {
            tkui_sdl_app_dispatch_end(app, TKUI_ERROR_ARGUMENT);
            return;
        }
        app->busy = 1;
        sdl_app_transaction = 1;
#ifdef TACTIK_ACCESSIBILITY
        if (visible)
        {
            tkui_accessibility_attach(widget);
        }
#endif
        status = app_sdl_status(tkui_sdl_window_show(widget->native, visible != 0));
#ifdef TACTIK_ACCESSIBILITY
        if ((!visible && status == TKUI_OK) || (visible && status != TKUI_OK))
        {
            tkui_accessibility_detach(widget);
        }
#endif
        app->busy = 0;
        sdl_app_transaction = 0;
    }
    if (status == TKUI_OK)
    {
        widget->state.visible = visible != 0;
        if (!visible)
        {
            /* Even when layout fails, the hidden branch no longer requires transition frames. */
            tkui_sdl_app_motion_reset(widget);
        }
        window = (tkui_window *)tkui_core_tree_root(&tkui_sdl_app_tree, widget);
        /* The discharge of the concealment is not dependent on the success of the subsequent measurement. */
        status = tkui_sdl_app_refresh_input(window);
        if (status == TKUI_OK && !window->state.dead)
        {
            status = tkui_sdl_app_layout_window(window);
        }
        if (status == TKUI_OK && !window->state.dead)
        {
#ifdef TACTIK_SDL_APP_TEXT
            tkui_sdl_app_gif_refresh(widget);
#endif
            status = app_sdl_status(tkui_sdl_canvas_invalidate(window->canvas, NULL));
        }
    }
    tkui_sdl_app_dispatch_end(app, status);
}

/**
 * @brief Checks the visibility of the item and its ancestors, including the state of the top window.
 * @param widget Borrowed live handle of UI thread or NULL.
 * @return 1 for visible chain, otherwise 0; local flags of descendants are preserved when the parent is hidden.
 */
int tkui_get_visible(const tkui_widget *widget)
{
    return tkui_sdl_app_widget_check((tkui_widget *)widget) == TKUI_OK &&
           tkui_core_tree_visible(&tkui_sdl_app_tree, widget, NULL, NULL);
}

/**
 * @brief Returns the appearance of the live logical element after checking the UI thread.
 * @param widget The borrowed handle is either valid or NULL; memory has not yet been released.
 * @return Type or KIND_INVALID on error; the foreign stream does not read the state.
 */
tkui_widget_kind tkui_get_kind(const tkui_widget *widget)
{
    return tkui_sdl_app_widget_check((tkui_widget *)widget) == TKUI_OK ? widget->state.kind
                                                                       : TKUI_KIND_INVALID;
}

/**
 * @brief Returns the constant number of the live element in the UI thread.
 * @param widget The borrowed handle is either valid or NULL; memory has not yet been released.
 * @return Non-zero ID or NONE on error; ID is not reused.
 */
tkui_widget_id tkui_get_id(const tkui_widget *widget)
{
    return tkui_sdl_app_widget_check((tkui_widget *)widget) == TKUI_OK ? widget->state.id
                                                                       : TKUI_WIDGET_ID_NONE;
}

/**
 * @brief Finds a live member in a limited subtree by a common algorithm.
 * @param root Borrowed live root of UI thread; not NULL.
 * @param id Non-zero constant number; non-match is allowed.
 * @return Borrowed node is either NULL; not found ID saves OK, null returns ARGUMENT.
 */
tkui_widget *tkui_find_widget(tkui_widget *root, tkui_widget_id id)
{
    if (tkui_sdl_app_widget_check(root) != TKUI_OK)
    {
        return NULL;
    }
    if (!id)
    {
        tkui_sdl_app_remember(root->state.app, TKUI_ERROR_ARGUMENT);
        return NULL;
    }
    return (tkui_widget *)tkui_core_tree_find(&tkui_sdl_app_tree, root, id);
}

/**
 * @brief Searches for a live element in all the application trees without recursion.
 * @param app Borrowed UI thread application; not NULL.
 * @param id Non-zero constant number; non-match is allowed.
 * @return Borrowed element or NULL; closed windows are excluded, absence is OK.
 */
tkui_widget *tkui_app_find_widget(tkui_app *app, tkui_widget_id id)
{
    tkui_widget *window;
    tkui_status status = tkui_sdl_app_check(app);
    if (status != TKUI_OK || !id)
    {
        tkui_sdl_app_remember(app, status != TKUI_OK ? status : TKUI_ERROR_ARGUMENT);
        return NULL;
    }
    tkui_sdl_app_remember(app, TKUI_OK);
    for (window = app->state.windows; window; window = window->state.next_window)
    {
        if (!window->state.dead)
        {
            tkui_widget *found = (tkui_widget *)tkui_core_tree_find(&tkui_sdl_app_tree, window, id);
            if (found)
            {
                return found;
            }
        }
    }
    return NULL;
}

/**
 * @brief Assigns or removes the classic handler of the logical element.
 * @param widget Borrowed live handle of UI thread; not NULL.
 * @param handler Callback or NULL to remove.
 * @param context Context that is passed to ownership only on success; NULL is allowed.
 * @param destroy_context Context destroyer or NULL; when context/destroy is removed, it is NULL.
 * @return OK or ARGUMENT/THREAD/PLATFORM/MEMORY; if failed, the previous handler is saved.
 */
tkui_status tkui_on_event(tkui_widget *widget,
                          tkui_event_fn handler,
                          void *context,
                          tkui_context_destroy_fn destroy_context)
{
    tkui_status status = tkui_sdl_app_widget_check(widget);
    tkui_app *app;
    if (status != TKUI_OK)
    {
        return status;
    }
    app = widget->state.app;
    status = tkui_events_replace(
        &widget->state.binding, &app->state.retired, handler, context, destroy_context);
    app_collect(app);
    return tkui_sdl_app_remember(app, status);
}

/**
 * @brief Assigns or removes the UTF-8 handler in the same slot as the classic API.
 * @param widget Borrowed live handle of UI thread; not NULL.
 * @param handler UTF-8 callback or NULL to remove.
 * @param context Context is owned only on success; NULL is allowed.
 * @param destroy_context Destroyer or NULL; when context/destroy is removed, it is NULL.
 * @return OK or ARGUMENT/THREAD/PLATFORM/MEMORY; the previous encoding record is replaced atomically.
 */
tkui_status tkui_on_event_utf8(tkui_widget *widget,
                               tkui_event_fn_utf8 handler,
                               void *context,
                               tkui_context_destroy_fn destroy_context)
{
    tkui_status status = tkui_sdl_app_widget_check(widget);
    tkui_app *app;
    if (status != TKUI_OK)
    {
        return status;
    }
    app = widget->state.app;
    status = tkui_events_replace_utf8(
        &widget->state.binding, &app->state.retired, handler, context, destroy_context);
    app_collect(app);
    return tkui_sdl_app_remember(app, status);
}

/**
 * @brief Deliver a common event to the explicit encoding record snapshot.
 * @param window UI thread source or tombstone for FINISHED; not NULL, dispatch_depth retained.
 * @param type The event type without a string payload, such as CLOSE or THEME_CHANGE.
 * @param value A numeric value; CLOSE returns 0, THEME_CHANGE — LIGHT/DARK, Slider — position.
 * @return A cancel flag after a callback; the window can be tombstoned during a call.
 */
static int app_emit(tkui_window *window, tkui_event_type type, int value)
{
    tkui_app *app = window->state.app;
    tkui_binding *binding = window->state.binding;
    int cancel;
    /* The drag completion reports an undo as the exit flag; the controller does not undo the completion again. */
    int initial_cancel = type == TKUI_SLIDER_DRAG_COMPLETED ? window->state.slider.drag_cancelled
                         : type == TKUI_SPLITTER_DRAG_COMPLETED ? window->splitter.drag_cancelled
                                                                : 0;
    int previous_transaction = sdl_app_transaction, previous_busy = app->busy;
    /* SDK operation completed; public callback changes the tree under the common lifetime guard. */
    sdl_app_transaction = 0;
    app->busy = 0;
    if (binding && binding->handler_utf8)
    {
        tkui_event_utf8 event = { 0 };
        event.type = type;
        event.source = window;
        event.value = value;
        event.index = window->state.kind == TKUI_TAB_VIEW ? value : -1;
        event.cancel = initial_cancel;
        tkui_events_dispatch_utf8(&app->state.dispatch_depth, binding, &event);
        cancel = event.cancel;
    }
    else
    {
        tkui_event event = { 0 };
        event.type = type;
        event.source = window;
        event.value = value;
        event.index = window->state.kind == TKUI_TAB_VIEW ? value : -1;
        event.cancel = initial_cancel;
        tkui_events_dispatch(&app->state.dispatch_depth, binding, &event);
        cancel = event.cancel;
    }
    app->busy = previous_busy;
    sdl_app_transaction = previous_transaction;
    app_collect(app);
    return cancel;
}

/**
 * @brief Passes a numeric event of the controller through the common lifetime and SDK callback guard.
 * @param widget Live UI thread source under dispatch_depth; not NULL.
 * @param type The event type without a string payload.
 * @param value The numeric value of the int event.
 * @return The cancel flag of the handler; the widget can become a tombstone before returning.
 */
int tkui_sdl_app_value_event(tkui_widget *widget, tkui_event_type type, int value)
{
    return app_emit(widget, type, value);
}

/**
 * @brief Deliveres an independent text snapshot to the processor with explicit C ABI encoding.
 * @param widget Borrowed live source under dispatch_depth; not NULL.
 * @param type VALIDATING, EDITING_FINISHED or TEXT_SUBMITTED.
 * @param text Independent UTF-8 snapshot before return; not NULL.
 * @param value The value of the event, for example the cause finish.
 * @param cancel Optional cancel flag output; without handler is zero.
 * @param handled Optional self-processing output; without processor is zero.
 * @return OK or MEMORY; classic snapshot is converted to platform wchar_t.
 */
tkui_status tkui_sdl_app_text_event(tkui_widget *widget,
                                    tkui_event_type type,
                                    const char *text,
                                    int value,
                                    int *cancel,
                                    int *handled)
{
    tkui_app *app = widget->state.app;
    tkui_binding *binding = widget->state.binding;
    wchar_t *wide = NULL;
    int previous_transaction = sdl_app_transaction, previous_busy = app->busy;
    if (cancel)
    {
        *cancel = 0;
    }
    if (handled)
    {
        *handled = 0;
    }
    if (!binding)
    {
        return TKUI_OK;
    }
    if (binding->handler)
    {
        size_t required = tkui_sdl_app_wide_range(text, 0, strlen(text), NULL);
        wide = (wchar_t *)tkui_alloc(required * sizeof(*wide));
        if (!wide)
        {
            return TKUI_ERROR_MEMORY;
        }
        tkui_sdl_app_wide_range(text, 0, strlen(text), wide);
    }
    sdl_app_transaction = 0;
    app->busy = 0;
    if (binding->handler_utf8)
    {
        tkui_event_utf8 event = { 0 };
        event.type = type;
        event.source = widget;
        event.value = value;
        event.index = -1;
        event.text = text;
        tkui_events_dispatch_utf8(&app->state.dispatch_depth, binding, &event);
        if (cancel)
        {
            *cancel = event.cancel;
        }
        if (handled)
        {
            *handled = event.handled;
        }
    }
    else if (binding->handler)
    {
        tkui_event event = { 0 };
        event.type = type;
        event.source = widget;
        event.value = value;
        event.index = -1;
        event.text = wide;
        tkui_events_dispatch(&app->state.dispatch_depth, binding, &event);
        if (cancel)
        {
            *cancel = event.cancel;
        }
        if (handled)
        {
            *handled = event.handled;
        }
    }
    app->busy = previous_busy;
    sdl_app_transaction = previous_transaction;
    tkui_free(wide);
    return TKUI_OK;
}

#ifdef TACTIK_SDL_APP_TEXT
/**
 * @brief Deliver FINISHED over the common bridge of text classic/UTF-8 events.
 * @param context Borrowed live EditLine under finish dispatch_depth; not NULL.
 * @param text Independent UTF-8 snapshot core before return; not NULL.
 * @param reason ENTER or FOCUS_LOST.
 * @return OK or MEMORY; controller is held by owner until returned.
 */
static tkui_status app_edit_emit_finished(void *context,
                                          const char *text,
                                          tkui_edit_finish_reason reason)
{
    return tkui_sdl_app_text_event(
        (tkui_widget *)context, TKUI_EDITING_FINISHED, text, reason, NULL, NULL);
}

/**
 * @brief Calls public validation from finish after removing the external SDK guard.
 * @param context Borrowed live EditLine under finish dispatch_depth; not NULL.
 * @return The result of validation; the external SDK guard is restored after the callback.
 */
tkui_status tkui_sdl_app_edit_validate(void *context)
{
    tkui_widget *widget = (tkui_widget *)context;
    tkui_app *app = widget->state.app;
    int previous_transaction = sdl_app_transaction, previous_busy = app->busy;
    tkui_status status;
    sdl_app_transaction = 0;
    app->busy = 0;
    status = tkui_validate(widget);
    app->busy = previous_busy;
    sdl_app_transaction = previous_transaction;
    return status;
}

/**
 * @brief Provides EditLine input, inline list/tree fields, NumberBox and editable ComboBox.
 * @param widget Borrowed live editor under router dispatch_depth; not NULL.
 * @param notice The type of notification router.
 * @param event Borrowed snapshot or NULL outside EVENT.
 * @param window Borrowed live window before returning router; not NULL.
 * @return 1 for the absorbed command; resource/SDK errors are stored in input_status.
 */
static int app_edit_notify(tkui_widget *widget,
                           tkui_sdl_input_notice notice,
                           const tkui_sdl_event *event,
                           tkui_window *window)
{
    tkui_sdl_app_edit *edit = widget->edit;
    tkui_app *app = widget->state.app;
    tkui_status status = TKUI_OK;
    unsigned actions = 0;
    int finish = notice == TKUI_SDL_INPUT_FOCUS_LOST;
    int redraw = notice != TKUI_SDL_INPUT_EVENT;
    tkui_widget *cell_owner =
        widget->state.parent && widget->state.parent->state.kind == TKUI_LIST_VIEW
            ? widget->state.parent
            : NULL;
    tkui_widget *tree_owner =
        widget->state.parent && widget->state.parent->state.kind == TKUI_TREE_VIEW
            ? widget->state.parent
            : NULL;
    if (tree_owner && !tree_owner->state.tree_view.edit_active)
    {
        finish = 0;
    }
    if (tree_owner && tree_owner->state.tree_view.edit_active &&
        !tree_owner->state.tree_view.edit_busy && notice == TKUI_SDL_INPUT_EVENT && event &&
        event->type == TKUI_SDL_EVENT_KEY_DOWN && event->key == TKUI_SDL_KEY_ESCAPE)
    {
        int start, length;
        const char *preedit =
            tkui_sdl_edit_preedit(tkui_sdl_edit_control_editor(edit->control), &start, &length);
        if (!*preedit)
        {
            window->input_status = tkui_sdl_app_tree_edit_finish(widget, 1);
            return 1;
        }
    }
    if (cell_owner && !cell_owner->state.list.edit_active)
    {
        finish = 0;
    }
    if (cell_owner && cell_owner->state.list.edit_active && !cell_owner->state.list.edit_busy &&
        notice == TKUI_SDL_INPUT_EVENT && event && event->type == TKUI_SDL_EVENT_KEY_DOWN &&
        event->key == TKUI_SDL_KEY_ESCAPE)
    {
        int start, length;
        const char *preedit =
            tkui_sdl_edit_preedit(tkui_sdl_edit_control_editor(edit->control), &start, &length);
        if (!*preedit)
        {
            window->input_status = tkui_sdl_app_list_edit_finish(widget, 1);
            return 1;
        }
    }
    if (notice == TKUI_SDL_INPUT_FOCUS_LOST && app->number_active == widget)
    {
        status = tkui_sdl_app_number_popup_cancel(app);
    }
    if (notice == TKUI_SDL_INPUT_FOCUS_LOST && app->combo_active == widget)
    {
        status = tkui_sdl_app_combo_popup_cancel(app);
    }
    if (notice == TKUI_SDL_INPUT_EVENT && event)
    {
        int number_handled = 0;
        uint64_t revision = tkui_edit_model_revision(edit->model);
        if (event->type == TKUI_SDL_EVENT_KEY_DOWN && edit->command_key_count)
        {
            size_t i;
            int start, length;
            const char *preedit =
                tkui_sdl_edit_preedit(tkui_sdl_edit_control_editor(edit->control), &start, &length);
            for (i = 0; !*preedit && i < edit->command_key_count; ++i)
            {
                const tkui_code_binding *binding = edit->command_keys + i;
                if (binding->key == event->key && binding->modifiers == (event->modifiers & 15u))
                {
                    if (!event->repeat)
                    {
                        app_emit(widget, TKUI_CODE_COMMAND, binding->command);
                    }
                    return 1;
                }
            }
        }
        if (event->type == TKUI_SDL_EVENT_POINTER_MOVE &&
            !(event->buttons & TKUI_SDL_BUTTON_LEFT) && window->input.captured == widget->state.id)
        {
            /* After the missed release, the next click should hit the field under the mouse. */
            window->input_status =
                app_sdl_status(tkui_sdl_input_cancel_press(&window->input, widget->state.id));
            return 1;
        }
        if (widget->state.kind == TKUI_NUMBER_BOX)
        {
            status = tkui_sdl_app_number_input(widget, event, &number_handled);
            if (widget->state.dead)
            {
                return 1;
            }
            if (number_handled)
            {
                window->input_status = status;
                tkui_sdl_canvas_invalidate(window->canvas, NULL);
                return 1;
            }
        }
        status = tkui_sdl_edit_control_prepare_current(edit->control);
        if (status == TKUI_OK)
        {
            /* The ComboBox adds to CHANGE so that the callback sees the resulting text and selection. */
            status = widget->state.kind == TKUI_COMBO_BOX
                         ? tkui_sdl_app_combo_edit_input(widget, event, &actions)
                         : tkui_sdl_edit_control_handle(edit->control, event, &actions);
        }
        if (tkui_edit_model_revision(edit->model) != revision)
        {
            widget->state.edit.pending = 1;
            if (widget->state.kind == TKUI_NUMBER_BOX)
            {
                widget->state.number.edit_dirty = 1;
            }
            else if (widget->state.kind == TKUI_COMBO_BOX)
            {
                widget->state.combo.edit_dirty = 1;
                ++widget->state.combo.edit_revision;
                app_emit(widget, TKUI_CHANGE, widget->state.combo.index);
            }
            else
            {
                app_emit(widget, TKUI_CHANGE, 0);
            }
            if (widget->state.dead)
            {
                return 1;
            }
        }
        finish = (actions & TKUI_SDL_EDIT_SUBMIT) != 0;
        redraw =
            (actions & (TKUI_SDL_EDIT_TEXT | TKUI_SDL_EDIT_SELECTION | TKUI_SDL_EDIT_PREEDIT)) != 0;
        /* A rejected paste/length limit does not end the UI cycle and does not change the committed value. */
        if (status == TKUI_ERROR_ARGUMENT || status == TKUI_ERROR_FORMAT ||
            status == TKUI_ERROR_VALIDATION)
        {
            tkui_sdl_app_remember(app, status);
            status = TKUI_OK;
        }
    }
    if (finish && status == TKUI_OK && widget->state.kind == TKUI_NUMBER_BOX)
    {
        int start, length;
        const char *preedit =
            tkui_sdl_edit_preedit(tkui_sdl_edit_control_editor(edit->control), &start, &length);
        /* The incomplete IME composition does not confirm the numeric value. */
        if (!*preedit)
        {
            status = tkui_sdl_app_number_commit(widget, 1);
        }
        if (widget->state.dead)
        {
            return 1;
        }
    }
    if (finish && status == TKUI_OK && widget->state.kind == TKUI_COMBO_BOX)
    {
        status = tkui_sdl_app_combo_commit(widget);
        if (widget->state.dead)
        {
            return 1;
        }
        if (status == TKUI_ERROR_VALIDATION)
        {
            tkui_sdl_app_remember(app, status);
            status = TKUI_OK;
            finish = 0;
        }
    }
    if (finish && status == TKUI_OK && cell_owner)
    {
        if (cell_owner->state.list.edit_active && !cell_owner->state.list.edit_busy)
        {
            int cancel = !widget->state.layout_placed ||
                         !tkui_core_tree_enabled(&tkui_sdl_app_tree, widget) ||
                         !tkui_core_tree_visible(&tkui_sdl_app_tree, widget, NULL, NULL);
            status = tkui_sdl_app_list_edit_finish(widget, cancel);
        }
        finish = 0;
        if (widget->state.dead)
        {
            return 1;
        }
        if (status == TKUI_ERROR_VALIDATION)
        {
            tkui_sdl_app_remember(app, status);
            status = TKUI_OK;
        }
    }
    if (finish && status == TKUI_OK && tree_owner)
    {
        if (tree_owner->state.tree_view.edit_active && !tree_owner->state.tree_view.edit_busy)
        {
            int cancel = !widget->state.layout_placed ||
                         !tkui_core_tree_enabled(&tkui_sdl_app_tree, widget) ||
                         !tkui_core_tree_visible(&tkui_sdl_app_tree, widget, NULL, NULL);
            status = tkui_sdl_app_tree_edit_finish(widget, cancel ? 2 : 0);
        }
        finish = 0;
        if (widget->state.dead)
        {
            return 1;
        }
        if (status == TKUI_ERROR_VALIDATION)
        {
            tkui_sdl_app_remember(app, status);
            status = TKUI_OK;
        }
    }
    if (finish && status == TKUI_OK && !widget->state.edit.finishing)
    {
        tkui_field_edit_utf8_source source = { 0 };
        source.state = &widget->state;
        source.widget = widget;
        source.model = edit->model;
        source.dispatch_depth = &app->state.dispatch_depth;
        source.context = widget;
        source.validate = widget->state.kind == TKUI_COMBO_BOX ? NULL : tkui_sdl_app_edit_validate;
        source.emit = app_edit_emit_finished;
        status = tkui_sdl_edit_control_finish(
            edit->control,
            &source,
            notice == TKUI_SDL_INPUT_FOCUS_LOST ? TKUI_EDIT_FINISH_FOCUS_LOST
                                                : TKUI_EDIT_FINISH_ENTER,
            tkui_core_tree_enabled(&tkui_sdl_app_tree, widget),
            tkui_core_tree_visible(&tkui_sdl_app_tree, widget, NULL, NULL));
        if (widget->state.dead)
        {
            return 1;
        }
        if (status == TKUI_ERROR_VALIDATION)
        {
            /* The expected failure field keeps pending, but does not stop the window cycle. */
            tkui_sdl_app_remember(app, status);
            status = TKUI_OK;
        }
    }
    if (status == TKUI_OK &&
        (notice == TKUI_SDL_INPUT_FOCUS_GAINED || notice == TKUI_SDL_INPUT_FOCUS_LOST))
    {
        int focused = notice == TKUI_SDL_INPUT_FOCUS_GAINED && window->input.keyboard_active;
        if (!focused && widget->state.kind == TKUI_NUMBER_BOX)
        {
            /* The remaining wheel belongs only to the current focus session. */
            widget->state.number.wheel = 0;
        }
        if (!focused && widget->state.kind == TKUI_COMBO_BOX)
        {
            /* The composition and the ability to override the tooltip belong to the current focus session. */
            edit->combo_composing = 0;
            edit->combo_completion_end = 0;
        }
        status = tkui_sdl_edit_control_focus(edit->control, focused);
        if (status == TKUI_OK)
        {
            edit->focused = focused;
        }
    }
    if (notice == TKUI_SDL_INPUT_REDRAW && !widget->state.pressed)
    {
        tkui_sdl_edit_control_cancel_pointer(edit->control);
    }
    if (redraw)
    {
        tkui_sdl_canvas_invalidate(window->canvas, &widget->state.layout_bounds);
    }
    if (status != TKUI_OK)
    {
        window->input_status = status;
    }
    return (actions & TKUI_SDL_EDIT_HANDLED) != 0;
}
#endif

/**
 * @brief Notifies live windows after publishing resources with a nested shift restart.
 * @param app Borrowed UI thread application; not NULL, dispatch_depth is retained.
 * @return Returns nothing; outdated mail is interrupted, deleted windows are skipped.
 */
static void app_notify_theme(tkui_app *app)
{
    app->state.pending_theme_notification = 1;
    if (app->state.notifying_theme)
    {
        return;
    }
    app->state.notifying_theme = 1;
    ++sdl_app_dispatching;
    ++app->state.dispatch_depth;
    do
    {
        tkui_widget *window;
        unsigned revision = app->state.theme_revision;
        int mode = tkui_color_contrast(app->state.effective_theme.background, 0xffffff) >
                           tkui_color_contrast(app->state.effective_theme.background, 0)
                       ? TKUI_THEME_MODE_DARK
                       : TKUI_THEME_MODE_LIGHT;
        app->state.pending_theme_notification = 0;
        for (window = app->state.windows; window; window = window->state.next_window)
        {
            if (!window->state.dead)
            {
                app_emit(window, TKUI_THEME_CHANGE, mode);
                if (revision != app->state.theme_revision)
                {
                    break;
                }
            }
        }
    }
    while (app->state.pending_theme_notification);
    --app->state.dispatch_depth;
    app->state.notifying_theme = 0;
    app_collect(app);
    --sdl_app_dispatching;
}

#ifdef TACTIK_SDL_APP_TEXT
/**
 * @brief Prepares fonts, image palettes and geometry before publishing a new theme.
 * @param app Borrowed UI thread application; not NULL.
 * @param theme Borrowed new valid valid topic; not NULL.
 * @param high_contrast A non-zero value disables colored glyphs.
 * @return OK or error; if failed, pending is dropped, current resources remain the same.
 */
static tkui_status app_stage_theme_text(tkui_app *app, const tkui_theme *theme, int high_contrast)
{
    /* Label takes the palette when drawing. Pictures of other species are prepared with new colors. */
    int stage_labels = high_contrast != app->state.high_contrast ||
                       !tkui_core_theme_fonts_equal(&app->state.effective_theme, theme);
    tkui_widget *window;
    tkui_status status = TKUI_OK;
    int previous_busy = app->busy;
    int previous_transaction = sdl_app_transaction;
    app->busy = 1;
    sdl_app_transaction = 1;
    for (window = app->state.windows; window && status == TKUI_OK;
         window = window->state.next_window)
    {
        if (!window->state.dead)
        {
            status = tkui_sdl_app_text_stage_resources(window, theme, high_contrast, stage_labels);
            if (status == TKUI_OK)
            {
                status = tkui_sdl_app_layout_window(window);
            }
        }
    }
    for (window = app->state.windows; window; window = window->state.next_window)
    {
        if (!window->state.dead)
        {
            tkui_sdl_app_text_finish(window, status == TKUI_OK);
            if (status != TKUI_OK)
            {
                tkui_sdl_app_layout_window(window);
            }
        }
    }
    app->busy = previous_busy;
    sdl_app_transaction = previous_transaction;
    return status;
}
#endif

/**
 * @brief Converts DIP through content scale and actual pixel/window ratio units.
 * @param size Borrowed positive dimensions and scale; not NULL.
 * @param width Width from 1 to TKUI_MAX_DIMENSION_DIP.
 * @param height Height in the same DIP range.
 * @param window_width A separate width output is required.
 * @param window_height Required height output; error preserves both outputs.
 * @return 1 on success, otherwise 0; the minimum result is equal to one SDL coordinate unit.
 */
int tkui_sdl_app_window_units(
    const tkui_sdl_size *size, int width, int height, int *window_width, int *window_height)
{
    double mapped_width, mapped_height;
    int result_width, result_height;
    if (!size || !window_width || !window_height || window_width == window_height || width < 1 ||
        height < 1 || width > TKUI_MAX_DIMENSION_DIP || height > TKUI_MAX_DIMENSION_DIP ||
        size->width <= 0 || size->height <= 0 || size->pixel_width <= 0 ||
        size->pixel_height <= 0 || !(size->display_scale > 0.0f))
    {
        return 0;
    }
    mapped_width = (double)width * size->display_scale * size->width / size->pixel_width;
    mapped_height = (double)height * size->display_scale * size->height / size->pixel_height;
    if (!(mapped_width > 0.0 && mapped_width < (double)INT_MAX - 0.5) ||
        !(mapped_height > 0.0 && mapped_height < (double)INT_MAX - 0.5))
    {
        return 0;
    }
    result_width = (int)(mapped_width + 0.5);
    result_height = (int)(mapped_height + 0.5);
    *window_width = result_width > 0 ? result_width : 1;
    *window_height = result_height > 0 ? result_height : 1;
    return 1;
}

/**
 * @brief Counts DIP from physical pixels, independent of window-coordinate pixel density.
 * @param size Borrowed image with non-negative pixel sizes and final scale > 0.
 * @param width Required separate output width, saved in case of error.
 * @param height Mandatory separate height output, saved in case of error.
 * @return 1 on success, otherwise 0; zero client gives 0 DIP, overflow is rejected.
 */
int tkui_sdl_app_client_dip(const tkui_sdl_size *size, int *width, int *height)
{
    double mapped_width, mapped_height;
    if (!size || !width || !height || width == height || size->pixel_width < 0 ||
        size->pixel_height < 0 || !(size->display_scale > 0.0f && size->display_scale <= FLT_MAX))
    {
        return 0;
    }
    mapped_width = size->pixel_width / (double)size->display_scale;
    mapped_height = size->pixel_height / (double)size->display_scale;
    if (!(mapped_width >= 0.0 && mapped_width < (double)INT_MAX - 0.5) ||
        !(mapped_height >= 0.0 && mapped_height < (double)INT_MAX - 0.5))
    {
        return 0;
    }
    *width = (int)(mapped_width + 0.5);
    *height = (int)(mapped_height + 0.5);
    return 1;
}

/**
 * @brief Reads SDL boundaries from DIP; zero boundaries are not converted to single boundaries.
 * @param size Borrowed actual geometry; non-NULL, positive at non-zero boundaries.
 * @param limits Borrowing DIP boundaries; not NULL, checked before writing output.
 * @param mapped Required output, including limits; error retains the previous value.
 * @return 1 on success, otherwise 0; does not allocate memory or call the SDK.
 */
int tkui_sdl_app_limits_units(const tkui_sdl_size *size,
                              const tkui_window_limits *limits,
                              tkui_window_limits *mapped)
{
    tkui_window_limits result;
    if (!size || !mapped || !tkui_core_window_limits_valid(limits))
    {
        return 0;
    }
    result = *limits;
    if (limits->min_width || limits->min_height || limits->max_width || limits->max_height)
    {
        if (!tkui_sdl_app_window_units(size,
                                       limits->min_width ? limits->min_width : 1,
                                       limits->min_height ? limits->min_height : 1,
                                       &result.min_width,
                                       &result.min_height) ||
            !tkui_sdl_app_window_units(size,
                                       limits->max_width ? limits->max_width : 1,
                                       limits->max_height ? limits->max_height : 1,
                                       &result.max_width,
                                       &result.max_height))
        {
            return 0;
        }
        result.min_width = limits->min_width ? result.min_width : 0;
        result.min_height = limits->min_height ? result.min_height : 0;
        result.max_width = limits->max_width ? result.max_width : 0;
        result.max_height = limits->max_height ? result.max_height : 0;
    }
    *mapped = result;
    return 1;
}

/**
 * @brief Prepares text resources and publishes theme/system policy before window notifications.
 * @param app The UI thread application that can be modified; not NULL.
 * @param requested Borrowing requested topic; not NULL.
 * @param preferences Borrowed validated system image; not NULL.
 * @param preset The requested preset, counted with uses_preset=1.
 * @param mode The requested mode of the theme selection.
 * @param uses_preset 0 for explicit theme, 1 for preset.
 * @return OK or check/resource/canvas error; failure to prepare keeps the previous theme.
 */
static tkui_status app_publish_theme(tkui_app *app,
                                     const tkui_theme *requested,
                                     const tkui_system_preferences *preferences,
                                     tkui_theme_preset preset,
                                     tkui_theme_mode mode,
                                     int uses_preset)
{
    tkui_theme effective;
    tkui_widget *window;
    tkui_status status = tkui_system_effective_theme(requested, preferences, &effective);
    int changed, motion_changed;
    if (status != TKUI_OK)
    {
        return status;
    }
    motion_changed =
        app->state.animate_controls != (preferences->animations && !preferences->high_contrast) ||
        app->state.high_contrast != preferences->high_contrast;
    changed =
        app->state.high_contrast != preferences->high_contrast ||
        app->state.theme_uses_preset != uses_preset ||
        (uses_preset && (app->state.theme_preset != preset || app->state.theme_mode != mode)) ||
        !tkui_core_themes_equal(&app->state.effective_theme, &effective);
#ifdef TACTIK_SDL_APP_TEXT
    if (changed)
    {
        /* TabView and other ready-made images have colors: the same fonts are not enough. */
        status = app_stage_theme_text(app, &effective, preferences->high_contrast);
        if (status != TKUI_OK)
        {
            return status;
        }
    }
#endif
    if (changed)
    {
        status = tkui_sdl_app_menu_cancel(app->state.menu_active);
        if (status != TKUI_OK)
        {
#ifdef TACTIK_SDL_APP_TEXT
            /* Font snapshots are not yet published; a shutdown refusal should not keep pending. */
            for (window = app->state.windows; window; window = window->state.next_window)
            {
                if (!window->state.dead)
                {
                    tkui_sdl_app_text_finish(window, 0);
                }
            }
#endif
            return status;
        }
    }
    app->state.theme = *requested;
    app->state.effective_theme = effective;
    app->state.theme_preset = preset;
    app->state.theme_mode = mode;
    app->state.theme_uses_preset = uses_preset;
    app->state.high_contrast = preferences->high_contrast;
    app->state.animate_controls = preferences->animations && !preferences->high_contrast;
    app->preferences = *preferences;
    if (motion_changed)
    {
        for (window = app->state.windows; window; window = window->state.next_window)
        {
            if (!window->state.dead)
            {
                tkui_sdl_app_motion_reset(window);
                status = app_sdl_status(tkui_sdl_canvas_invalidate(window->canvas, NULL));
                if (status != TKUI_OK)
                {
                    return status;
                }
            }
        }
    }
    if (!changed)
    {
        return TKUI_OK;
    }
    ++app->state.theme_revision;
    for (window = app->state.windows; window; window = window->state.next_window)
    {
        if (!window->state.dead)
        {
            status = app_sdl_status(tkui_sdl_canvas_invalidate(window->canvas, NULL));
            if (status != TKUI_OK)
            {
                return status;
            }
        }
    }
    app_notify_theme(app);
    return TKUI_OK;
}

/**
 * @brief Rereads available settings and enables system preset mode.
 * @param app The UI thread application that can be modified; not NULL.
 * @return OK or read/thread error; system settings are not changed.
 */
static tkui_status app_refresh_theme(tkui_app *app)
{
    tkui_system_preferences preferences;
    tkui_theme requested = app->state.theme;
    tkui_status status = app_sdl_status(tkui_sdl_preferences_read(&preferences));
    if (status != TKUI_OK)
    {
        return status;
    }
    if (app->state.theme_uses_preset)
    {
        status = tkui_theme_resolve_preset(
            &requested, app->state.theme_preset, app->state.theme_mode, preferences.dark);
        if (status != TKUI_OK)
        {
            return status;
        }
    }
    return app_publish_theme(app,
                             &requested,
                             &preferences,
                             app->state.theme_preset,
                             app->state.theme_mode,
                             app->state.theme_uses_preset);
}

/**
 * @brief Creates an SDL application with a blue palette that follows system mode.
 * @return Owner application or NULL on thread/initialization/memory/topic error.
 * @note The first call belongs to the main thread.
 */
tkui_app *tkui_app_create(void)
{
    tkui_app *app = NULL;
    tkui_status status;
    if (!SDL_IsMainThread() || sdl_app_transaction || sdl_app_dispatching)
    {
        return NULL;
    }
    sdl_app_transaction = 1;
    if (tkui_sdl_initialize() != TKUI_SDL_OK)
    {
        sdl_app_transaction = 0;
        return NULL;
    }
    app = (tkui_app *)tkui_alloc(sizeof(*app));
    if (!app)
    {
        tkui_sdl_shutdown();
        sdl_app_transaction = 0;
        return NULL;
    }
    memset(app, 0, sizeof(*app));
    app->state.dpi = 96;
    app->state.theme_preset = TKUI_THEME_BLUE;
    app->state.theme_mode = TKUI_THEME_MODE_SYSTEM;
    app->state.theme_uses_preset = 1;
    status = app_refresh_theme(app);
#ifdef TACTIK_SDL_APP_TEXT
    if (status == TKUI_OK)
    {
        status = tkui_sdl_app_text_status(tkui_text_font_cache_create(&app->font_cache));
    }
#endif
    if (status != TKUI_OK)
    {
#ifdef TACTIK_SDL_APP_TEXT
        tkui_text_font_cache_destroy(app->font_cache);
#endif
        tkui_free(app);
        tkui_sdl_shutdown();
        sdl_app_transaction = 0;
        return NULL;
    }
    app->next_app = sdl_applications;
    sdl_applications = app;
    sdl_app_transaction = 0;
    return app;
}

/**
 * @brief Reads the last error without writing from a foreign thread.
 * @param app Borrowed application or NULL.
 * @return Saved status, ARGUMENT if NULL, THREAD/PLATFORM if wrong thread/service.
 */
tkui_status tkui_app_last_status(const tkui_app *app)
{
    tkui_status status;
    if (!app)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    status = app_sdl_status(tkui_sdl_check_thread());
    return status == TKUI_OK ? app->state.last_status : status;
}

/**
 * @brief Assigns an explicit theme while maintaining the system priority high contrast.
 * @param app The UI thread application that can be modified; not NULL.
 * @param theme Borrowed structurally valid theme; not NULL, copied on success.
 * @return OK or ARGUMENT/THREAD/PLATFORM; wrong topic keeps the previous layout.
 */
tkui_status tkui_app_set_theme(tkui_app *app, const tkui_theme *theme)
{
    tkui_system_preferences preferences;
    tkui_status status = tkui_sdl_app_check(app);
    if (status != TKUI_OK)
    {
        return tkui_sdl_app_remember(app, status);
    }
    if (!tkui_core_theme_valid(theme))
    {
        return tkui_sdl_app_remember(app, TKUI_ERROR_ARGUMENT);
    }
    status = app_sdl_status(tkui_sdl_preferences_read(&preferences));
    if (status == TKUI_OK)
    {
        status = app_publish_theme(
            app, theme, &preferences, app->state.theme_preset, TKUI_THEME_MODE_LIGHT, 0);
    }
    return tkui_sdl_app_remember(app, status);
}

/**
 * @brief Replaces the application sprite atlas and schedules repaint of its live windows.
 * @param app Borrowed application of the current UI thread; not NULL.
 * @param theme Borrowed configuration and input buffers until return; NULL clears the atlas.
 * @return TKUI_OK or an error code. The atlas is replaced only after successful preparation.
 */
tkui_status tkui_app_set_sprite_theme(tkui_app *app, const tkui_sprite_theme *theme)
{
    tkui_status status = tkui_sdl_app_check(app);
    if (status != TKUI_OK)
    {
        return tkui_sdl_app_remember(app, status);
    }
#ifdef TACTIK_SDL_APP_TEXT
    tkui_sdl_sprite_atlas *atlas = NULL;
    tkui_widget *window;
    if (!theme && !app->sprite_atlas)
    {
        return tkui_sdl_app_remember(app, TKUI_OK);
    }
    if (theme)
    {
        status = tkui_sdl_app_sprite_create(theme, &atlas);
    }
    for (window = app->state.windows; window && status == TKUI_OK;
         window = window->state.next_window)
    {
        if (!window->state.dead)
        {
            status = app_sdl_status(tkui_sdl_canvas_invalidate(window->canvas, NULL));
        }
    }
    if (status == TKUI_OK)
    {
        tkui_sdl_app_sprite_destroy(app->sprite_atlas);
        app->sprite_atlas = atlas;
    }
    else
    {
        tkui_sdl_app_sprite_destroy(atlas);
    }
#else
    status = theme ? TKUI_ERROR_UNSUPPORTED : TKUI_OK;
#endif
    return tkui_sdl_app_remember(app, status);
}

/**
 * @brief Loads a sprite atlas and its region map for the component renderer.
 * @param app Borrowed application of the current UI thread; not NULL.
 * @param atlas_path Borrowed non-empty UTF-8 path to the encoded image.
 * @param map_path Borrowed non-empty UTF-8 path to the text map.
 * @return TKUI_OK or an error code. Failure leaves the previous atlas installed.
 */
tkui_status tkui_app_load_sprite_theme_file_utf8(tkui_app *app,
                                                 const char *atlas_path,
                                                 const char *map_path)
{
    tkui_status status = tkui_sdl_app_check(app);
    if (status == TKUI_OK)
    {
#ifdef TACTIK_SDL_APP_TEXT
        status = tkui_sdl_app_sprite_load(app, atlas_path, map_path);
#else
        (void)atlas_path;
        (void)map_path;
        status = TKUI_ERROR_UNSUPPORTED;
#endif
    }
    return tkui_sdl_app_remember(app, status);
}

/**
 * @brief Assigns preset and mode, maintaining system high contrast.
 * @param app The UI thread application that can be modified; not NULL.
 * @param preset The valid built-in palette.
 * @param mode SYSTEM/LIGHT/DARK.
 * @return OK or ARGUMENT/THREAD/PLATFORM; decline keeps the previous thread.
 */
tkui_status tkui_app_set_preset(tkui_app *app, tkui_theme_preset preset, tkui_theme_mode mode)
{
    tkui_system_preferences preferences;
    tkui_theme requested;
    tkui_status status = tkui_sdl_app_check(app);
    if (status != TKUI_OK)
    {
        return tkui_sdl_app_remember(app, status);
    }
    status = app_sdl_status(tkui_sdl_preferences_read(&preferences));
    if (status == TKUI_OK)
    {
        status = tkui_theme_resolve_preset(&requested, preset, mode, preferences.dark);
    }
    if (status == TKUI_OK)
    {
        status = app_publish_theme(app, &requested, &preferences, preset, mode, 1);
    }
    return tkui_sdl_app_remember(app, status);
}

/**
 * @brief Returns the specified theme without system HC color substitution.
 * @param app The borrowed application of the current thread or NULL.
 * @return Copy of the assigned theme; NULL/foreign stream gives the default light theme without reading the app.
 */
tkui_theme tkui_app_theme(const tkui_app *app)
{
    tkui_theme theme;
    if (app && tkui_sdl_check_thread() == TKUI_SDL_OK)
    {
        return app->state.theme;
    }
    tkui_theme_light(&theme);
    return theme;
}

/**
 * @brief Reads the palette used when rendering after applying system settings.
 * @param app Borrowing application of the current UI thread or NULL.
 * @param high_contrast Optional output: 1 with system high contrast active.
 * @return An independent copy of the current theme. For NULL or a foreign stream, returns a
 *     light palette and discards the high contrast attribute.
 */
tkui_theme tkui_app_effective_theme(const tkui_app *app, int *high_contrast)
{
    int available = app && tkui_sdl_check_thread() == TKUI_SDL_OK;
    if (high_contrast)
    {
        *high_contrast = available && app->state.high_contrast;
    }
    if (available)
    {
        return app->state.effective_theme;
    }
    return tkui_app_theme(NULL);
}

/**
 * @brief Apply a theme with UTF-8 name through a common strict converter and public setter.
 * @param app Borrowed UI thread application; not NULL.
 * @param theme Borrowed theme; non-NULL, name up to 63 units UTF-16, valid UTF-8.
 * @return OK or ARGUMENT/THREAD/PLATFORM; conversion error retains the previous layout.
 */
tkui_status tkui_app_set_theme_utf8(tkui_app *app, const tkui_theme_utf8 *theme)
{
    tkui_theme converted;
    tkui_status status = tkui_sdl_app_check(app);
    if (status == TKUI_OK)
    {
        status = tkui_core_theme_from_utf8(theme, &converted);
        if (status == TKUI_OK)
        {
            return tkui_app_set_theme(app, &converted);
        }
    }
    return tkui_sdl_app_remember(app, status);
}

/**
 * @brief Returns an independent UTF-8 copy of the assigned theme, including the font name.
 * @param app Borrowed UI thread application or NULL for light theme.
 * @return Copy of the theme or null structure with incorrect legacy name; error is stored in the app.
 */
tkui_theme_utf8 tkui_app_theme_utf8(const tkui_app *app)
{
    tkui_theme converted = tkui_app_theme(app);
    tkui_theme_utf8 result = { 0 };
    tkui_status status = tkui_core_theme_to_utf8(&converted, &result);
    if (status != TKUI_OK)
    {
        tkui_sdl_app_remember((tkui_app *)app, status);
    }
    return result;
}

/**
 * @brief Assigns a custom style with UTF-8 font name without dependence on wchar_t ABI.
 * @param widget Borrowed live handle of UI thread; not NULL.
 * @param style Borrowed style; not NULL, disabled FONT_FAMILY name is not read.
 * @return OK or ARGUMENT/THREAD/PLATFORM; if rejected, the previous style is retained.
 */
tkui_status tkui_set_style_utf8(tkui_widget *widget, const tkui_style_utf8 *style)
{
    tkui_style converted;
    tkui_status status = tkui_sdl_app_widget_check(widget);
    if (status != TKUI_OK)
    {
        return status;
    }
    status = tkui_core_style_from_utf8(style, &converted);
    return status == TKUI_OK ? tkui_set_style(widget, &converted)
                             : tkui_sdl_app_remember(widget->state.app, status);
}

/**
 * @brief Returns an independent UTF-8 copy of the requested custom style.
 * @param widget Borrowed live handle of UI thread or NULL for null style.
 * @return Copy style or null structure on access/encoding error; ownership is not transferred.
 */
tkui_style_utf8 tkui_get_style_utf8(const tkui_widget *widget)
{
    tkui_style_utf8 result = { 0 };
    tkui_style converted;
    tkui_status status;
    if (tkui_sdl_app_widget_check((tkui_widget *)widget) != TKUI_OK)
    {
        return result;
    }
    converted = widget->state.style;
    status = tkui_core_style_to_utf8(&converted, &result);
    tkui_sdl_app_remember(widget->state.app, status);
    return result;
}

/**
 * @brief Creates a hidden window with its own UTF-8 header, canvas, and logical root.
 * @param app UI thread application; not NULL.
 * @param title Copyable UTF-8 with zero; not NULL, up to 65536 bytes.
 * @param width Requested client width from 1 to TKUI_MAX_DIMENSION_DIP.
 * @param height The requested height is in the same DIP range.
 * @return The borrowed window is owned by the app or NULL; the error is retained in the application.
 */
tkui_window *tkui_window_create_utf8(tkui_app *app, const char *title, int width, int height)
{
    tkui_widget *window = NULL, *root = NULL;
    size_t bytes;
    int window_width, window_height;
    tkui_status status = tkui_sdl_app_check(app);
    if (status != TKUI_OK)
    {
        tkui_sdl_app_remember(app, status);
        return NULL;
    }
    if (!tkui_utf8_validate(title) || width < 1 || height < 1 || width > TKUI_MAX_DIMENSION_DIP ||
        height > TKUI_MAX_DIMENSION_DIP)
    {
        tkui_sdl_app_remember(app, TKUI_ERROR_ARGUMENT);
        return NULL;
    }
    bytes = strlen(title);
    if (bytes > 65536 || app->state.last_widget_id > UINT64_MAX - 2)
    {
        tkui_sdl_app_remember(app, bytes > 65536 ? TKUI_ERROR_FORMAT : TKUI_ERROR_MEMORY);
        return NULL;
    }
    app->busy = 1;
    sdl_app_transaction = 1;
    window = (tkui_widget *)tkui_alloc(sizeof(*window));
    root = (tkui_widget *)tkui_alloc(sizeof(*root));
    if (!window || !root)
    {
        status = TKUI_ERROR_MEMORY;
        goto failure;
    }
    tkui_widget_state_init(&window->state, app, NULL, TKUI_WINDOW, app->state.last_widget_id + 1);
    tkui_widget_state_init(
        &root->state, app, window, TKUI_COLUMN_LAYOUT, app->state.last_widget_id + 2);
    window->state.visible = 0;
    window->text = (char *)tkui_alloc(bytes + 1);
    if (!window->text)
    {
        status = TKUI_ERROR_MEMORY;
        goto failure;
    }
    memcpy(window->text, title, bytes + 1);
    root->state.layout.width = TKUI_FILL;
    root->state.layout.height = TKUI_FILL;
    root->state.layout.padding = 24;
    status = app_sdl_status(tkui_sdl_window_create(
        title, width, height, TKUI_SDL_WINDOW_HIDDEN | TKUI_SDL_WINDOW_RESIZABLE, &window->native));
    if (status != TKUI_OK)
    {
        goto failure;
    }
    status = app_sdl_status(tkui_sdl_window_size(window->native, &window->size));
    if (status != TKUI_OK)
    {
        goto failure;
    }
    if (!tkui_sdl_app_window_units(&window->size, width, height, &window_width, &window_height))
    {
        status = TKUI_ERROR_PLATFORM;
        goto failure;
    }
    if (window_width != window->size.width || window_height != window->size.height)
    {
        status =
            app_sdl_status(tkui_sdl_window_resize(window->native, window_width, window_height));
        if (status != TKUI_OK)
        {
            goto failure;
        }
    }
    status = app_sdl_status(tkui_sdl_canvas_create(window->native, &window->canvas));
    if (status != TKUI_OK)
    {
        goto failure;
    }
    window->state.first_child = root;
    window->state.last_child = root;
    status = app_sdl_status(tkui_sdl_input_initialize(&window->input,
                                                      window->native,
                                                      window,
                                                      &tkui_sdl_app_tree,
                                                      tkui_sdl_app_input_read,
                                                      app_input_notify,
                                                      window,
                                                      &app->state.dispatch_depth));
    if (status != TKUI_OK)
    {
        goto failure;
    }
    window->state.next_window = app->state.windows;
    app->state.windows = window;
    app->state.last_widget_id += 2;
    app->busy = 0;
    sdl_app_transaction = 0;
    tkui_sdl_app_remember(app, TKUI_OK);
    return window;

failure:
    if (window)
    {
        tkui_sdl_input_detach(&window->input);
        tkui_sdl_canvas_destroy(window->canvas);
        tkui_sdl_window_destroy(window->native);
        tkui_free(window->text);
    }
    tkui_free(root);
    tkui_free(window);
    app->busy = 0;
    sdl_app_transaction = 0;
    tkui_sdl_app_remember(app, status);
    return NULL;
}

/**
 * @brief Returns the unique logical root of the active window.
 * @param window The borrowed entry of the current thread window or NULL.
 * @return Borrowed root or NULL for removed/wrong window/stream; no state changes.
 */
tkui_widget *tkui_window_root(tkui_window *window)
{
    return app_window_check(window) == TKUI_OK ? window->state.first_child : NULL;
}

/**
 * @brief Sets a logical caption without holding the window or widget.
 * @param widget A live borrowed component of the UI thread, not NULL.
 * @param label Live caption of the same window or NULL to disconnect.
 * @return OK or check error, if failed the previous connection is retained.
 */
tkui_status tkui_set_labelled_by(tkui_widget *widget, tkui_widget *label)
{
    tkui_status status = tkui_sdl_app_widget_check(widget);
    if (status != TKUI_OK)
    {
        return status;
    }
    if (label)
    {
        status = tkui_sdl_app_widget_check(label);
        if (status != TKUI_OK)
        {
            return tkui_sdl_app_remember(widget->state.app, status);
        }
        if (label == widget || label->state.kind != TKUI_LABEL ||
            tkui_core_tree_root(&tkui_sdl_app_tree, label) !=
                tkui_core_tree_root(&tkui_sdl_app_tree, widget))
        {
            return tkui_sdl_app_remember(widget->state.app, TKUI_ERROR_ARGUMENT);
        }
    }
    widget->labelled_by = label ? label->state.id : 0;
    return tkui_sdl_app_remember(widget->state.app, TKUI_OK);
}

/**
 * @brief Shows the window in the general view path and plans the full canvas frame.
 * @param window Borrowed active UI thread window; not NULL.
 * @return Returns nothing; the result is saved in the app, the first frame is executed in the run.
 */
void tkui_window_show(tkui_window *window)
{
    tkui_status status = app_window_check(window);
    if (status != TKUI_OK)
    {
        if (status == TKUI_ERROR_ARGUMENT && window)
        {
            tkui_sdl_app_remember(window->state.app, status);
        }
        return;
    }
    tkui_set_visible(window, 1);
}

/**
 * @brief Cancels the move and marks the window's logical tree closed without releasing the SDK.
 * @param window A live or already closed UI thread record, not NULL; app is held by caller.
 * @return Returns nothing; SDK and bindings remain available until the collector.
 */
static void app_mark_window_closed(tkui_window *window)
{
    tkui_widget *node;
    if (window->state.dead)
    {
        return;
    }
    tkui_sdl_app_data_drag_cancel_branch(window);
    if (window->state.dead)
    {
        return;
    }
    tkui_sdl_input_detach(&window->input);
    window->state.visible = 0;
    tkui_sdl_app_motion_reset(window);
    for (node = window; node;
         node = (tkui_widget *)tkui_core_tree_next(&tkui_sdl_app_tree, node, window))
    {
        node->state.dead = 1;
    }
    window->close_pending = 1;
}

/**
 * @brief Closes the window and its chains without recurrence or new allocations.
 * @param window A live or closed UI thread record, not NULL; app is held by caller.
 * @return OK or SDK release error; incomplete cleanup allows retry.
 * @note The SDK temporary parent of the shared host is not a public logical owner.
 */
static tkui_status app_close_window(tkui_window *window)
{
    tkui_window *child;
    int changed;
    app_mark_window_closed(window);
    do
    {
        changed = 0;
        for (child = window->state.app->state.windows; child; child = child->state.next_window)
        {
            if (!child->state.dead && child->dialog_owner && child->dialog_owner->state.dead)
            {
                /* The order of the registry does not have to coincide with the direction of the ownership chain. */
                app_mark_window_closed(child);
                changed = 1;
            }
        }
    }
    while (changed);
    return window->state.app->state.dispatch_depth || window->state.app->pending_branches ? TKUI_OK
           : window->close_pending ? app_release_window(window)
                                   : TKUI_OK;
}

/**
 * @brief Reads the actual client size in the DIP without publishing a new DPI to the renderer.
 * @param window Borrowed live window of UI thread; not NULL.
 * @param width Mandatory DIP width output; saved on error.
 * @param height Mandatory DIP height output; saved on error.
 * @return OK or argument/stream/SDK/geometry error; does not allocate TUI memory.
 */
tkui_status tkui_window_get_client_size(const tkui_window *window, int *width, int *height)
{
    tkui_status status = app_window_check(window);
    tkui_sdl_size size;
    tkui_app *app;
    int dip_width, dip_height;
    if (status != TKUI_OK)
    {
        if (status == TKUI_ERROR_ARGUMENT && window)
        {
            tkui_sdl_app_remember(window->state.app, status);
        }
        return status;
    }
    app = window->state.app;
    if (!width || !height)
    {
        return tkui_sdl_app_remember(app, TKUI_ERROR_ARGUMENT);
    }
    app->busy = 1;
    sdl_app_transaction = 1;
    status = app_sdl_status(tkui_sdl_window_size(window->native, &size));
    app->busy = 0;
    sdl_app_transaction = 0;
    if (status == TKUI_OK)
    {
        if (!tkui_sdl_app_client_dip(&size, &dip_width, &dip_height))
        {
            status = TKUI_ERROR_PLATFORM;
        }
        else
        {
            /* Getter does not change window->size: the next geometry refresh should see the DPI change. */
            *width = dip_width;
            *height = dip_height;
        }
    }
    return tkui_sdl_app_remember(app, status);
}

/**
 * @brief Reads the frame properties of the live SDL window after checking the stream and handle view.
 * @param window Borrowed UI thread window; NULL is not allowed.
 * @return tkui_window_flag bits either zero on error; the cause is saved in the app.
 */
unsigned tkui_window_get_flags(const tkui_window *window)
{
    unsigned flags = 0;
    tkui_status status = app_window_check(window);
    if (status == TKUI_OK)
    {
        status = app_sdl_status(tkui_sdl_window_get_frame(window->native, &flags));
    }
    if (window && status != TKUI_ERROR_THREAD)
    {
        tkui_sdl_app_remember(window->state.app, status);
    }
    return flags;
}

/**
 * @brief Changes the properties of the SDL window frame under the SDK guard without calling user callbacks.
 * @param window Borrowed live window of UI thread; NULL is not allowed.
 * @param flags The checked combination is tkui_window_flag; unknown bits are forbidden.
 * @return OK or error check/SDK; UNSUPPORTED for individual buttons outside of Windows.
 */
tkui_status tkui_window_set_flags(tkui_window *window, unsigned flags)
{
    tkui_status status = app_window_check(window);
    tkui_sdl_app_sdk_guard guard;
    if (status != TKUI_OK)
    {
        if (window && status != TKUI_ERROR_THREAD)
        {
            tkui_sdl_app_remember(window->state.app, status);
        }
        return status;
    }
    guard = tkui_sdl_app_sdk_enter(window->state.app);
    status = app_sdl_status(tkui_sdl_window_set_frame(window->native, flags));
    tkui_sdl_app_sdk_leave(window->state.app, guard);
    return tkui_sdl_app_remember(window->state.app, status);
}

/**
 * @brief Requests the client size of the normal SDL window in the DIP and updates the committed geometry.
 * @param window Borrowed live window of UI thread; not NULL, hidden/disabled allowed.
 * @param width Width 1..16000 DIP, limited by state.window_limits; not for minimized/maximized.
 * @param height Height 1..16000 DIP with common borders; scale and pixel density are taken separately.
 * @return OK or check/SDK/font/layout error. SDL confirms the request asynchronously; a
 * preparation error after SDK resize does not cancel the request already sent to the window
 * system.
 */
tkui_status tkui_window_set_client_size(tkui_window *window, int width, int height)
{
    tkui_status status = app_window_check(window);
    tkui_sdl_size size;
    tkui_app *app;
    int window_width, window_height, normal;
    if (status != TKUI_OK)
    {
        if (status == TKUI_ERROR_ARGUMENT && window)
        {
            tkui_sdl_app_remember(window->state.app, status);
        }
        return status;
    }
    app = window->state.app;
    if (width < 1 || height < 1 || width > TKUI_MAX_DIMENSION_DIP ||
        height > TKUI_MAX_DIMENSION_DIP)
    {
        return tkui_sdl_app_remember(app, TKUI_ERROR_ARGUMENT);
    }
    width = tkui_core_window_limit(
        width, window->state.window_limits.min_width, window->state.window_limits.max_width);
    height = tkui_core_window_limit(
        height, window->state.window_limits.min_height, window->state.window_limits.max_height);
    tkui_sdl_app_dispatch_begin(app);
    app->busy = 1;
    sdl_app_transaction = 1;
    status = app_sdl_status(tkui_sdl_window_normal(window->native, &normal));
    if (status == TKUI_OK && !normal)
    {
        status = TKUI_ERROR_ARGUMENT;
    }
    if (status == TKUI_OK)
    {
        status = app_sdl_status(tkui_sdl_window_size(window->native, &size));
    }
    if (status == TKUI_OK &&
        !tkui_sdl_app_window_units(&size, width, height, &window_width, &window_height))
    {
        status = TKUI_ERROR_PLATFORM;
    }
    if (status == TKUI_OK)
    {
        status =
            app_sdl_status(tkui_sdl_window_resize(window->native, window_width, window_height));
    }
    if (status == TKUI_OK)
    {
        status = app_refresh_geometry(window, 1);
    }
    if (status == TKUI_OK && !window->state.dead)
    {
        status = app_sdl_status(tkui_sdl_canvas_invalidate(window->canvas, NULL));
    }
    app->busy = 0;
    sdl_app_transaction = 0;
    return tkui_sdl_app_dispatch_end(app, status);
}

/**
 * @brief Reads requested DIP limits regardless of rounding and SDK confirmation.
 * @param window Borrowed live window of UI thread; not NULL.
 * @param min_width Mandatory minimum DIP width output; 0 removes the boundary.
 * @param min_height Mandatory minimum DIP height output; 0 removes the boundary.
 * @param max_width Mandatory maximum DIP width output; 0 removes the boundary.
 * @param max_height Mandatory maximum DIP height output; 0 removes the boundary.
 * @return OK or argument/stream error; on error all outputs are saved, no allocations.
 */
tkui_status tkui_window_get_size_limits(
    const tkui_window *window, int *min_width, int *min_height, int *max_width, int *max_height)
{
    tkui_status status = app_window_check(window);
    if (status != TKUI_OK)
    {
        if (status == TKUI_ERROR_ARGUMENT && window)
        {
            tkui_sdl_app_remember(window->state.app, status);
        }
        return status;
    }
    if (!min_width || !min_height || !max_width || !max_height)
    {
        return tkui_sdl_app_remember(window->state.app, TKUI_ERROR_ARGUMENT);
    }
    *min_width = window->state.window_limits.min_width;
    *min_height = window->state.window_limits.min_height;
    *max_width = window->state.window_limits.max_width;
    *max_height = window->state.window_limits.max_height;
    return tkui_sdl_app_remember(window->state.app, TKUI_OK);
}

/**
 * @brief Applies general DIP restrictions to a regular SDL window, including custom resize.
 * @param window Borrowed live window of UI thread; not NULL, hidden/disabled allowed.
 * @param min_width Minimum client width 0..16000 DIP; 0 removes the boundary.
 * @param min_height Minimum client height 0..16000 DIP; 0 removes the boundary.
 * @param max_width The maximum width is 0..16000 DIP; 0 or not less than min_width.
 * @param max_height Maximum height 0..16000 DIP; 0 or not less than min_height.
 * @return OK or check/SDK/resources fail; after SDK success, new DIP boundaries are preserved
 * even if frame preparation fails. Actual size change is confirmed asynchronously.
 */
tkui_status tkui_window_set_size_limits(
    tkui_window *window, int min_width, int min_height, int max_width, int max_height)
{
    tkui_status status = app_window_check(window);
    tkui_window_limits limits = { min_width, min_height, max_width, max_height };
    tkui_sdl_size size;
    tkui_app *app;
    int normal;
    if (status != TKUI_OK)
    {
        if (status == TKUI_ERROR_ARGUMENT && window)
        {
            tkui_sdl_app_remember(window->state.app, status);
        }
        return status;
    }
    app = window->state.app;
    if (!tkui_core_window_limits_valid(&limits))
    {
        return tkui_sdl_app_remember(app, TKUI_ERROR_ARGUMENT);
    }
    tkui_sdl_app_dispatch_begin(app);
    app->busy = 1;
    sdl_app_transaction = 1;
    status = app_sdl_status(tkui_sdl_window_normal(window->native, &normal));
    if (status == TKUI_OK && !normal)
    {
        status = TKUI_ERROR_ARGUMENT;
    }
    if (status == TKUI_OK)
    {
        status = app_sdl_status(tkui_sdl_window_size(window->native, &size));
    }
    if (status == TKUI_OK)
    {
        status = app_apply_limits(window, &limits, &size);
    }
    if (status == TKUI_OK)
    {
        /* The SDK has already accepted the limits: late failure layout should not disagree with DIP and SDK. */
        window->state.window_limits = limits;
        status = app_refresh_geometry(window, 1);
    }
    if (status == TKUI_OK)
    {
        status = app_sdl_status(tkui_sdl_canvas_invalidate(window->canvas, NULL));
    }
    app->busy = 0;
    sdl_app_transaction = 0;
    return tkui_sdl_app_dispatch_end(app, status);
}

/**
 * @brief Returns a revocable CLOSE, either by hiding a public dialog or closing a regular window.
 * @param window Borrowed live validated UI thread window; not NULL.
 * @return OK on cancel/re-nested request or close/collector result.
 */
static tkui_status app_request_close(tkui_window *window)
{
    tkui_app *app = window->state.app;
    tkui_status status = TKUI_OK;
    int cancel;
    if (window->requesting_close ||
        (window->public_modal && window->modal_active && !window->state.visible))
    {
        return tkui_sdl_app_remember(app, TKUI_OK);
    }
    tkui_sdl_app_dispatch_begin(app);
    window->requesting_close = 1;
    if ((window->public_modal || window->dialog_window) &&
        window->dialog_result == TKUI_DIALOG_NONE)
    {
        window->dialog_result = TKUI_DIALOG_CANCEL;
    }
    cancel = app_emit(window, TKUI_CLOSE, 0);
    if (cancel && !window->state.dead)
    {
        window->dialog_result = TKUI_DIALOG_NONE;
    }
    else if (!window->state.dead && window->public_modal && window->modal_active)
    {
        int previous_busy = app->busy, previous_transaction = sdl_app_transaction;
        if (window->dialog_result == TKUI_DIALOG_NONE)
        {
            window->dialog_result = TKUI_DIALOG_CANCEL;
        }
        /* Router calls the main action under SDK guard; setter itself protects SDK hide. */
        app_async_accept(window);
        app->busy = 0;
        sdl_app_transaction = 0;
        tkui_set_visible(window, 0);
        status = app->state.last_status;
        app->busy = previous_busy;
        sdl_app_transaction = previous_transaction;
    }
    else if (!cancel && !window->state.dead)
    {
        app->busy = 1;
        sdl_app_transaction = 1;
        status = app_close_window(window);
        app->busy = 0;
        sdl_app_transaction = 0;
    }
    window->requesting_close = 0;
    return tkui_sdl_app_dispatch_end(app, status);
}

/**
 * @brief Programmatically requests the revocable CLOSE of the ordinary SDL window, including disabled/hidden.
 * @param window Borrowed live window of UI thread; not NULL.
 * @return OK on closing/cancelling or check/release error; repeated CLOSE from callback is not sent.
 * @note The direct destroy remains unconditional; the public modal CLOSE preserves the window tree.
 */
tkui_status tkui_window_close(tkui_window *window)
{
    tkui_status status = app_window_check(window);
    if (status == TKUI_ERROR_ARGUMENT && window)
    {
        tkui_sdl_app_remember(window->state.app, status);
    }
    return status == TKUI_OK ? app_request_close(window) : status;
}

/**
 * @brief Places the tree by the size of the SDL window and agrees on the timing of the finished GIFs.
 * @param window Borrowed live window of UI thread; not NULL.
 * @return Nothing is returned; the result is saved in the app, the live window is completely disabled.
 */
void tkui_window_update_layout(tkui_window *window)
{
    tkui_app *app;
    tkui_status status = app_window_check(window);
    if (status != TKUI_OK)
    {
        if (status == TKUI_ERROR_ARGUMENT && window)
        {
            /* In the current UI thread, the void API reports failure via last_status. */
            tkui_sdl_app_remember(window->state.app, status);
        }
        return;
    }
    app = window->state.app;
    tkui_sdl_app_dispatch_begin(app);
    status = app_refresh_geometry(window, 1);
    if (status == TKUI_OK && !window->state.dead)
    {
#ifdef TACTIK_SDL_APP_TEXT
        if (!window->state.dead)
        {
            /* Include the time of new GIFs after successful placement, including retry package. */
            tkui_sdl_app_gif_refresh(window);
        }
#endif
        status = app_sdl_status(tkui_sdl_canvas_invalidate(window->canvas, NULL));
    }
    tkui_sdl_app_dispatch_end(app, status);
}

/**
 * @brief Starts the nested update package without measurement, allocations and event delay.
 * @param window Borrowed live window of UI thread; not NULL, hidden/disabled allowed.
 * @return OK or unsigned depth check/overflow error; failure preserves depth.
 */
tkui_status tkui_window_begin_update(tkui_window *window)
{
    tkui_status status = app_window_check(window);
    if (status != TKUI_OK)
    {
        if (status == TKUI_ERROR_ARGUMENT && window)
        {
            tkui_sdl_app_remember(window->state.app, status);
        }
        return status;
    }
    if (window->state.update_depth == UINT_MAX)
    {
        return tkui_sdl_app_remember(window->state.app, TKUI_ERROR_ARGUMENT);
    }
    ++window->state.update_depth;
    return tkui_sdl_app_remember(window->state.app, TKUI_OK);
}

/**
 * @brief Completes the external update package, places the changes and starts the deadline of the finished GIF.
 * @param window Borrowed live UI thread window with positive depth; not NULL.
 * @return OK or check/layout/SDK error; placement error keeps pending for retry via
 * update_layout. The depth of the already completed package remains zero in such an error.
 */
tkui_status tkui_window_end_update(tkui_window *window)
{
    tkui_app *app;
    tkui_status status = app_window_check(window);
    if (status != TKUI_OK)
    {
        if (status == TKUI_ERROR_ARGUMENT && window)
        {
            tkui_sdl_app_remember(window->state.app, status);
        }
        return status;
    }
    app = window->state.app;
    if (!window->state.update_depth)
    {
        return tkui_sdl_app_remember(app, TKUI_ERROR_ARGUMENT);
    }
    --window->state.update_depth;
    if (window->state.update_depth || !window->state.layout_pending)
    {
        return tkui_sdl_app_remember(app, TKUI_OK);
    }
    tkui_sdl_app_dispatch_begin(app);
    status = app_refresh_geometry(window, 1);
    if (status == TKUI_OK)
    {
#ifdef TACTIK_SDL_APP_TEXT
        if (!window->state.dead)
        {
            /* Include the time of new GIFs after successful placement, including retry package. */
            tkui_sdl_app_gif_refresh(window);
        }
#endif
        status = app_sdl_status(tkui_sdl_canvas_invalidate(window->canvas, NULL));
    }
    return tkui_sdl_app_dispatch_end(app, status);
}

/**
 * @brief Closes the window directly without the TKUI_CLOSE event, keeping the safe tombstone.
 * @param window Borrowed window record; NULL/reclosure allowed.
 * @return Returns nothing; the port is cancelled before closing, the SDK is released outside
 * the callbacks. The foreign stream and the nested SDK transaction do not change the window;
 * the error is retained in the application.
 */
void tkui_window_destroy(tkui_window *window)
{
    tkui_status status;
    tkui_app *app;
    if (!window || tkui_sdl_check_thread() != TKUI_SDL_OK)
    {
        return;
    }
    app = window->state.app;
    status = tkui_sdl_app_check(app);
    if (status != TKUI_OK || window->state.kind != TKUI_WINDOW)
    {
        tkui_sdl_app_remember(app, status != TKUI_OK ? status : TKUI_ERROR_ARGUMENT);
        return;
    }
    tkui_sdl_app_dispatch_begin(app);
    app->busy = 1;
    sdl_app_transaction = 1;
    status = app_close_window(window);
    app->busy = 0;
    sdl_app_transaction = 0;
    tkui_sdl_app_dispatch_end(app, status);
}

/**
 * @brief Checks for a live main window of a specific application.
 * @param context Borrowed tkui_app from current thread; not NULL.
 * @return 1 if window is present, otherwise 0; the hidden main window also holds run.
 */
static int app_pending(void *context)
{
    tkui_app *app = (tkui_app *)context;
    const tkui_widget *window;
    app->run_entered = 1;
    for (window = app->state.windows; window; window = window->state.next_window)
    {
        if (!window->state.dead)
        {
            return 1;
        }
    }
    return 0;
}

/**
 * @brief Checks the completion of update packages of all applications using the same SDL queue.
 * @return 1 if no live window packages, otherwise 0; UI threads, no SDK and allocations.
 */
static int app_batches_ready(void)
{
    const tkui_app *app;
    for (app = sdl_applications; app; app = app->next_app)
    {
        const tkui_widget *window;
        for (window = app->state.windows; window; window = window->state.next_window)
        {
            if (!window->state.dead && window->state.update_depth)
            {
                return 0;
            }
        }
    }
    return 1;
}

/**
 * @brief Prepares text views for the current layout and displays the window frame.
 * @param window Live visible UI thread window under SDK protection, not NULL.
 * @param now The monotonous frame time in SDL milliseconds.
 * @param deadline The nearest time to update the cart or editor, not NULL.
 * @return OK or error in text preparation or surface display.
 */
static tkui_status app_paint_window(tkui_window *window, uint64_t now, uint64_t *deadline)
{
    tkui_sdl_canvas_draw_fn draw = NULL;
#ifdef TACTIK_SDL_APP_TEXT
    tkui_status status = tkui_sdl_app_text_update(window, now, deadline);
    if (status != TKUI_OK || window->state.dead || !window->state.visible ||
        window->state.update_depth)
    {
        return status;
    }
    draw = tkui_sdl_app_text_draw;
#else
    (void)now;
    (void)deadline;
#endif
    return app_sdl_status(tkui_sdl_canvas_render(
        window->canvas, window->state.app->state.effective_theme.background, draw, window));
}

/**
 * @brief Rearranges the modified window while Windows keeps the application main cycle.
 * @param native Borrowed window with SDL validated geometry, not NULL.
 * @return Returns nothing. The normal event delivery is retained for the main loop.
 */
static void app_live_resize(tkui_sdl_window *native)
{
    tkui_app *app;
    for (app = sdl_applications; app; app = app->next_app)
    {
        tkui_window *window;
        for (window = app->state.windows; window; window = window->state.next_window)
        {
            tkui_sdl_app_sdk_guard guard;
            tkui_status status;
            uint64_t deadline = UINT64_MAX;
            if (window->native != native)
            {
                continue;
            }
            if (window->state.dead || !window->state.visible || window->state.update_depth ||
                app->state.quit_requested || app->state.dispatch_depth == INT_MAX)
            {
                return;
            }

            /* The list source or focus handler can close a window inside the layout. Release the tree and
               HWND will be the main loop after returning from the window procedure. */
            ++sdl_app_dispatching;
            ++app->state.dispatch_depth;
            guard = tkui_sdl_app_sdk_enter(app);
            status = app_refresh_geometry(window, 1);
            if (status == TKUI_OK && !window->state.dead && window->state.visible &&
                !window->state.update_depth)
            {
                status = app_paint_window(window, tkui_sdl_ticks(), &deadline);
            }
            tkui_sdl_app_sdk_leave(app, guard);
            --app->state.dispatch_depth;
            --sdl_app_dispatching;
            if (status != TKUI_OK)
            {
                tkui_sdl_app_remember(app, status);
            }
            return;
        }
    }
}

/**
 * @brief Refreshes animations and draws windows of the common SDL queue in the same way as resize.
 * @param context Borrowed owner of active run; not NULL.
 * @param now Monotone milliseconds for refreshing the cart and timing the next frame.
 * @param deadline Required output; UINT64_MAX means waiting for event without timer.
 * @return OK or canvas/size/measurement/unfinished package error; guards are always removed.
 */
static tkui_status app_prepare(void *context, uint64_t now, uint64_t *deadline)
{
    tkui_app *app;
    tkui_status status = TKUI_OK;
    *deadline = UINT64_MAX;
    if (!app_batches_ready())
    {
        return tkui_sdl_app_remember((tkui_app *)context, TKUI_ERROR_ARGUMENT);
    }
    ++sdl_app_dispatching;
    sdl_app_transaction = 1;
    for (app = sdl_applications; app && status == TKUI_OK; app = app->next_app)
    {
        tkui_widget *window;
        app->busy = 1;
        for (window = app->state.windows; window && status == TKUI_OK;
             window = window->state.next_window)
        {
            if (!window->state.dead && window->state.visible)
            {
                status = app_refresh_geometry(window, 0);
                if (status == TKUI_OK)
                {
                    /* Geometry/input refresh could start the transition after the original prepare timestamp. */
                    now = tkui_sdl_ticks();
                    status = tkui_sdl_app_motion_frame(window, now, deadline);
                }
                if (status == TKUI_OK && !window->state.dead)
                {
#ifdef TACTIK_SDL_APP_TEXT
                    status = tkui_sdl_app_scroll_frame(window, now, deadline);
                    if (status == TKUI_OK)
                    {
                        status = tkui_sdl_app_tooltip_frame(window, now, deadline);
                    }
                    if (status == TKUI_OK)
                    {
                        status = tkui_sdl_app_repeat_frame(window, now, deadline);
                    }
                    if (status == TKUI_OK && !app_batches_ready())
                    {
                        /* The iteration first calls the user code directly from prepare. */
                        status = TKUI_ERROR_ARGUMENT;
                    }
#endif
                    if (status == TKUI_OK && !window->state.dead)
                    {
                        status = app_paint_window(window, now, deadline);
#ifdef TACTIK_ACCESSIBILITY
                        if (status == TKUI_OK && !window->state.dead)
                        {
                            tkui_accessibility_update(window);
                        }
#endif
                    }
                }
            }
        }
        if (status == TKUI_OK)
        {
            status = tkui_sdl_app_menu_frame(app, now, deadline);
        }
#ifdef TACTIK_SDL_APP_TEXT
        if (status == TKUI_OK)
        {
            status = tkui_sdl_app_number_popup_frame(app, now, deadline);
        }
        if (status == TKUI_OK)
        {
            status = tkui_sdl_app_combo_popup_frame(app, now, deadline);
        }
        if (status == TKUI_OK)
        {
            status = tkui_sdl_app_picker_popup_frame(app, now, deadline);
        }
#endif
        if (status != TKUI_OK)
        {
            tkui_sdl_app_remember(app, status);
        }
        app->busy = 0;
    }
    sdl_app_transaction = 0;
    {
        /* The sync runner keeps dispatch_depth between events; async ends anyway. */
        tkui_status finished = app_async_collect(NULL, 0);
        if (status == TKUI_OK)
        {
            status = finished;
        }
    }
    for (app = sdl_applications; app; app = app->next_app)
    {
        tkui_status collected = app_collect(app);
        if (status == TKUI_OK)
        {
            status = collected;
        }
    }
    --sdl_app_dispatching;
    return status;
}

/**
 * @brief Executes the assigned Enter/Escape command after the popup and before the normal router.
 * @param window Live window of the UI thread event destination; not NULL, borrowed.
 * @param event Borrowed snapshot before return, not NULL; arbitrary event type.
 * @param handled Mandatory absorption output; at 0 normal delivery continues.
 * @return OK or closing/handler error; callback is allowed to remove the button and the entire window.
 */
static tkui_status app_dialog_key(tkui_window *window, const tkui_sdl_event *event, int *handled)
{
    tkui_widget *button, *focused;
    tkui_widget_id id;
    tkui_status status = TKUI_OK;
    int enter = event->key == TKUI_SDL_KEY_ENTER;
    *handled = 0;
    if (event->type != TKUI_SDL_EVENT_KEY_DOWN || (!enter && event->key != TKUI_SDL_KEY_ESCAPE) ||
        (event->modifiers & (TKUI_SDL_MOD_CONTROL | TKUI_SDL_MOD_ALT | TKUI_SDL_MOD_SUPER)) ||
        !tkui_core_tree_enabled(&tkui_sdl_app_tree, window) || !window->state.visible ||
        !app_modal_escape_closes(window))
    {
        return TKUI_OK;
    }
    focused = (tkui_widget *)tkui_core_tree_find(&tkui_sdl_app_tree, window, window->input.focused);
    if (enter && focused &&
        (tkui_core_button_is_kind(focused->state.kind) || focused->state.kind == TKUI_MENU_BAR ||
         focused->state.kind == TKUI_NUMBER_BOX || focused->state.kind == TKUI_CALENDAR ||
         focused->state.kind == TKUI_DATE_PICKER ||
         focused->state.kind == TKUI_CALENDAR_DATE_PICKER ||
         focused->state.kind == TKUI_TIME_PICKER || focused->state.kind == TKUI_RATING_CONTROL ||
         focused->state.kind == TKUI_TAB_VIEW || focused->state.kind == TKUI_CODE_EDITOR ||
         ((focused->state.kind == TKUI_LIST_VIEW || focused->state.kind == TKUI_LIST_BOX) &&
          focused->state.list.current >= 0) ||
         (focused->state.kind == TKUI_TREE_VIEW && focused->state.tree_view.current >= 0) ||
         (focused->state.kind == TKUI_COMBO_BOX && focused->state.combo.editable)))
    {
        return TKUI_OK;
    }
    id = enter ? window->dialog_accept : window->dialog_cancel;
    button = (tkui_widget *)tkui_core_tree_find(&tkui_sdl_app_tree, window, id);
    if (button)
    {
        if (!tkui_core_tree_enabled(&tkui_sdl_app_tree, button) ||
            !tkui_core_tree_visible(&tkui_sdl_app_tree, button, NULL, NULL))
        {
            /* The assigned unavailable button does not convert Escape to a window close. */
            return TKUI_OK;
        }
        *handled = 1;
        if (!event->repeat)
        {
#ifdef TACTIK_SDL_APP_TEXT
            tkui_app *app = window->state.app;
            tkui_sdl_app_dispatch_begin(app);
            window->input_status = TKUI_OK;
            tkui_sdl_app_button_invoke(button);
            status = tkui_sdl_app_dispatch_end(app, window->input_status);
#else
            /* The minimal backend does not create buttons and does not link to the text renderer. */
            status = TKUI_ERROR_UNSUPPORTED;
#endif
        }
    }
    else if (!enter && window->public_modal && window->modal_active)
    {
        *handled = 1;
        if (!event->repeat)
        {
            status = app_request_close(window);
        }
    }
    return status;
}

/**
 * @brief First supports relocation, then popup/key dialog/SDL window and deferred removal.
 * @param context Borrowed tkui_app from active run; not NULL.
 * @param event Borrowing semantic snapshot before return; not NULL.
 * @return OK or owner error; snapshot is not retained, app is not removed from embedded SDK.
 */
static tkui_status app_event(void *context, const tkui_sdl_event *event)
{
    tkui_app *app;
    tkui_status status = TKUI_OK;
    ++sdl_app_dispatching;
    if (event->type == TKUI_SDL_EVENT_QUIT)
    {
        tkui_app_loop_quit(&((tkui_app *)context)->state, 0, 0);
    }
    for (app = sdl_applications; app && status == TKUI_OK; app = app->next_app)
    {
        tkui_widget *window;
        int menu_handled = 0;
        status = tkui_sdl_app_data_drag_event(app, event, &menu_handled);
        if (status != TKUI_OK || menu_handled)
        {
            continue;
        }
        status = tkui_sdl_app_tooltip_event(app, event);
        if (status != TKUI_OK)
        {
            continue;
        }
#ifdef TACTIK_SDL_APP_TEXT
        status = tkui_sdl_app_picker_popup_event(app, event, &menu_handled);
        if (status != TKUI_OK || menu_handled)
        {
            continue;
        }
        status = tkui_sdl_app_combo_popup_event(app, event, &menu_handled);
        if (status != TKUI_OK || menu_handled)
        {
            continue;
        }
        status = tkui_sdl_app_number_popup_event(app, event, &menu_handled);
        if (status != TKUI_OK || menu_handled)
        {
            continue;
        }
#endif
        status = tkui_sdl_app_menu_event(app, event, &menu_handled);
        if (status != TKUI_OK || menu_handled)
        {
            continue;
        }
        if (event->type == TKUI_SDL_EVENT_SETTINGS_CHANGED)
        {
            status = app_refresh_theme(app);
        }
        for (window = app->state.windows; window && status == TKUI_OK;
             window = window->state.next_window)
        {
            if (window->state.dead || window->native != event->window)
            {
                continue;
            }
#ifdef TACTIK_ACCESSIBILITY
            if (event->type == TKUI_SDL_EVENT_EXPOSED && window->accessibility)
            {
                /* The command can delete a window. Hold the tree until the end of the queue. */
                tkui_sdl_app_dispatch_begin(app);
                tkui_accessibility_dispatch(window);
                status = tkui_sdl_app_dispatch_end(app, TKUI_OK);
                if (window->state.dead || status != TKUI_OK)
                {
                    continue;
                }
            }
#endif
            if (event->type == TKUI_SDL_EVENT_HIDDEN || event->type == TKUI_SDL_EVENT_SHOWN)
            {
                void *native = NULL;
                if (tkui_sdl_window_native_handle(window->native, &native) == TKUI_SDL_OK &&
                    (!!(SDL_GetWindowFlags((SDL_Window *)native) & SDL_WINDOW_HIDDEN) !=
                     (event->type == TKUI_SDL_EVENT_HIDDEN)))
                {
                    /* Changing roles and re-showing can leave an obsolete SHOWN/HIDDEN. */
                    continue;
                }
#ifdef TACTIK_ACCESSIBILITY
                /* An asynchronous dialog also creates and deletes the system tree of its window. */
                if (event->type == TKUI_SDL_EVENT_SHOWN)
                {
                    tkui_accessibility_attach(window);
                }
                else
                {
                    tkui_accessibility_detach(window);
                }
#endif
            }
            {
                int handled;
                status = app_dialog_key(window, event, &handled);
                if (status != TKUI_OK || handled)
                {
                    continue;
                }
            }
            if (event->type == TKUI_SDL_EVENT_CLOSE)
            {
                /* The OS request refers to user input; direct destroy is always allowed. */
                if (!tkui_core_tree_enabled(&tkui_sdl_app_tree, window))
                {
                    continue;
                }
                status = app_request_close(window);
            }
            else
            {
                if (event->type == TKUI_SDL_EVENT_SHOWN)
                {
                    window->state.visible = 1;
                }
                else if (event->type == TKUI_SDL_EVENT_HIDDEN)
                {
                    window->state.visible = 0;
                }
                if (event->type == TKUI_SDL_EVENT_FOCUS_GAINED)
                {
                    status = app_refresh_theme(app);
                }
                if (window->state.dead)
                {
                    continue;
                }
                if (status == TKUI_OK)
                {
                    status = app_sdl_status(tkui_sdl_canvas_handle(window->canvas, event));
                }
                if (status == TKUI_OK)
                {
                    window->input_status = TKUI_OK;
                    sdl_app_transaction = 1;
                    status = app_sdl_status(tkui_sdl_input_handle(&window->input, event));
#ifdef TACTIK_SDL_APP_TEXT
                    if (status == TKUI_OK && event->type == TKUI_SDL_EVENT_FOCUS_GAINED &&
                        window->menu_restore_focus && !window->state.dead &&
                        (!app->state.menu_active ||
                         tkui_core_tree_root(&tkui_sdl_app_tree, app->state.menu_active) != window))
                    {
                        tkui_widget_id restore = window->menu_restore_focus;
                        window->menu_restore_focus = TKUI_WIDGET_ID_NONE;
                        /* The callback command could have already selected another node: its choice has priority. */
                        if (!window->input.focused &&
                            tkui_core_tree_find(&tkui_sdl_app_tree, window, restore))
                        {
                            status = app_sdl_status(tkui_sdl_input_focus(&window->input, restore));
                        }
                    }
                    if (event->type == TKUI_SDL_EVENT_HIDDEN)
                    {
                        window->menu_restore_focus = TKUI_WIDGET_ID_NONE;
                    }
#endif
                    sdl_app_transaction = 0;
                    if (status == TKUI_OK)
                    {
                        status = window->input_status;
                    }
                    if (status == TKUI_OK)
                    {
                        status = tkui_sdl_app_refresh_cursor(window);
                    }
                    if (status == TKUI_OK && event->type == TKUI_SDL_EVENT_HIDDEN &&
                        !window->state.dead)
                    {
                        tkui_sdl_app_motion_reset(window);
                    }
                }
            }
        }
        if (status != TKUI_OK)
        {
            tkui_sdl_app_remember(app, status);
        }
    }
    /* Router/finish have returned control: you can delete the SDK resources borrowed by them. */
    {
        tkui_status finished = app_async_collect(NULL, 0);
        if (status == TKUI_OK)
        {
            status = finished;
        }
    }
    for (app = sdl_applications; app; app = app->next_app)
    {
        tkui_status collected = app_collect(app);
        if (status == TKUI_OK)
        {
            status = collected;
        }
    }
    --sdl_app_dispatching;
    return status;
}

/**
 * @brief Checks whether Escape remains a dialog command after popup, gesture, and editor.
 * @param window A held live UI thread window; not NULL, can be a regular window.
 * @return 1 for dialog command, 0 if Escape is required first for popup, gesture, field or IME.
 */
static int app_modal_escape_closes(tkui_window *window)
{
    if (window->input.captured)
    {
        return 0;
    }
#ifdef TACTIK_SDL_APP_TEXT
    tkui_app *app = window->state.app;
    tkui_widget *focused;
    if (app->state.menu_active || app->combo_popup || app->number_popup || app->picker_popup ||
        app->picker_list_popup)
    {
        return 0;
    }
    focused = (tkui_widget *)tkui_core_tree_find(&tkui_sdl_app_tree, window, window->input.focused);
    if (focused && (focused->state.kind == TKUI_MENU_BAR ||
                    (focused->state.kind == TKUI_NUMBER_BOX && focused->state.number.edit_dirty) ||
                    (focused->state.kind == TKUI_CALENDAR &&
                     focused->state.calendar.view != TKUI_CALENDAR_DAYS)))
    {
        return 0;
    }
    if (focused && focused->edit)
    {
        int start, length;
        const char *preedit = tkui_sdl_edit_preedit(
            tkui_sdl_edit_control_editor(focused->edit->control), &start, &length);
        if (*preedit)
        {
            return 0;
        }
        if (focused->state.parent && ((focused->state.parent->state.kind == TKUI_TREE_VIEW &&
                                       focused->state.parent->state.tree_view.edit_active) ||
                                      (focused->state.parent->state.kind == TKUI_LIST_VIEW &&
                                       focused->state.parent->state.list.edit_active)))
        {
            return 0;
        }
    }
#else
    (void)window;
#endif
    return 1;
}

/**
 * @brief Removes the lifetime hold of the shared host, preventing the opening of dialogs from the final collector.
 * @param app App held after dispatch_begin, not NULL; SDK guard has been removed.
 * @param status The main error of the operation is either OK; it has priority over the collector.
 * @return Final status; re-call normal after return is again allowed.
 */
static tkui_status app_modal_end(tkui_app *app, tkui_status status)
{
    int previous = sdl_app_modal_cleanup;
    sdl_app_modal_cleanup = 1;
    status = tkui_sdl_app_dispatch_end(app, status);
    sdl_app_modal_cleanup = previous;
    return status;
}

/**
 * @brief Adds its own modal hold without losing the lock of the nested callback.
 * @param window Live UI thread window under SDK guard, not NULL; ownership is not passed.
 * @return OK or ARGUMENT for the maximum number of hold; pair decrement required on success.
 */
static tkui_status app_dialog_hold(tkui_window *window)
{
    if (window->dialog_blocked == INT_MAX)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    ++window->dialog_blocked;
    return TKUI_OK;
}

/**
 * @brief Maintains the internal general dialog while maintaining the rest of the UI thread windows.
 * @param window The hidden dialog itself, not NULL; is destroyed by the calling code.
 * @param owner A live available window of the same application or NULL; borrowed until returned.
 * @param result Required entry NONE; dialog handlers assign the result before returning.
 * @return OK or error; CLOSE/Escape/quit/delete owner returns CANCEL, error returns NONE.
 *     During waiting, window is rearranged when resized. Owner focus is restored to permanent
 *     ID. Unhandled owner input during lock is removed until availability is restored. The own
 *     modal_key can absorb commands before Escape and normal router. Nested shared host
 *     temporarily changes SDK parent and restores the live previous owner. Missing/unavailable
 *     old focus is skipped; new focus callbacks have priority.
 */
tkui_status tkui_sdl_app_modal_run(tkui_window *window,
                                   tkui_window *owner,
                                   tkui_dialog_result *result)
{
    tkui_status status = app_window_check(window);
    tkui_app *app;
    tkui_sdl_app_sdk_guard guard;
    tkui_widget_id focus = TKUI_WIDGET_ID_NONE;
    SDL_Window *native = NULL, *parent = NULL, *previous_parent = NULL;
    void *handle = NULL;
    uint64_t blocked_since = 0;
    int parent_set = 0, modal_set = 0, blocked = 0;
    if (status != TKUI_OK)
    {
        return status;
    }
    app = window->state.app;
    if (!result || *result != TKUI_DIALOG_NONE || window == owner || window->state.visible ||
        window->modal_active || app->state.dispatch_depth == INT_MAX || !window->state.enabled ||
        window->state.update_depth || app->state.quit_requested ||
        app->state.modal_depth == INT_MAX || !app_batches_ready() ||
        (owner && (app_window_check(owner) != TKUI_OK || owner->state.app != app ||
                   !tkui_core_tree_enabled(&tkui_sdl_app_tree, owner))))
    {
        return tkui_sdl_app_remember(app, TKUI_ERROR_ARGUMENT);
    }
    /* Reserve the hidden record until callbacks are prepared and do not give it to the SDK resources collector. */
    window->modal_active = 1;
    tkui_sdl_app_dispatch_begin(app);
    status = tkui_sdl_app_dialog_prepare(owner);
    if (status == TKUI_OK &&
        (window->state.dead || !window->state.enabled || window->state.visible ||
         window->state.update_depth || !app_batches_ready()))
    {
        /* The owner preparation could call user code and change the hidden window. */
        status = TKUI_ERROR_ARGUMENT;
    }
    if (status != TKUI_OK)
    {
        window->modal_active = 0;
        return app_modal_end(app, status);
    }
    ++app->state.modal_depth;
    guard = tkui_sdl_app_sdk_enter(app);
    status = app_sdl_status(tkui_sdl_window_native_handle(window->native, &handle));
    native = (SDL_Window *)handle;
    if (status == TKUI_OK)
    {
        previous_parent = SDL_GetWindowParent(native);
    }
    if (status == TKUI_OK && owner)
    {
        if (owner->state.visible)
        {
            /* Wayland requires a published parent surface before assigning a transient. */
            status = app_refresh_geometry(owner, 1);
            if (status == TKUI_OK && !owner->state.dead)
            {
#ifdef TACTIK_SDL_APP_TEXT
                status =
                    app_sdl_status(tkui_sdl_canvas_render(owner->canvas,
                                                          app->state.effective_theme.background,
                                                          tkui_sdl_app_text_draw,
                                                          owner));
#else
                status = app_sdl_status(tkui_sdl_canvas_render(
                    owner->canvas, app->state.effective_theme.background, NULL, NULL));
#endif
            }
        }
        if (status == TKUI_OK && !owner->state.dead)
        {
            status = app_sdl_status(tkui_sdl_window_native_handle(owner->native, &handle));
        }
        else if (status == TKUI_OK)
        {
            status = TKUI_ERROR_ARGUMENT;
        }
        parent = (SDL_Window *)handle;
        if (status == TKUI_OK)
        {
            parent_set = SDL_SetWindowParent(native, parent);
            modal_set = parent_set && SDL_SetWindowModal(native, true);
            if (!modal_set)
            {
                status = TKUI_ERROR_PLATFORM;
            }
        }
        if (status == TKUI_OK)
        {
            focus = owner->input.focused;
            blocked_since = SDL_GetTicksNS();
            status = app_dialog_hold(owner);
            if (status == TKUI_OK)
            {
                blocked = 1;
                status = tkui_sdl_app_refresh_input(owner);
                tkui_sdl_canvas_invalidate(owner->canvas, NULL);
            }
        }
    }
    tkui_sdl_app_sdk_leave(app, guard);
    if (status == TKUI_OK)
    {
        tkui_window_show(window);
        status = app->state.last_status;
    }
    while (status == TKUI_OK && *result == TKUI_DIALOG_NONE && !window->state.dead &&
           window->state.visible && (!owner || !owner->state.dead) && !app->state.quit_requested)
    {
        tkui_sdl_event event = { 0 };
        uint64_t deadline, now;
        int timeout = -1;
        tkui_sdl_status waited;
        status = app_prepare(app, tkui_sdl_ticks(), &deadline);
        if (status != TKUI_OK || *result != TKUI_DIALOG_NONE || window->state.dead ||
            !window->state.visible || (owner && owner->state.dead) || app->state.quit_requested)
        {
            break;
        }
        now = tkui_sdl_ticks();
        if (deadline != UINT64_MAX)
        {
            uint64_t remaining = deadline > now ? deadline - now : 0;
            timeout = remaining > INT_MAX ? INT_MAX : (int)remaining;
        }
        guard = tkui_sdl_app_sdk_enter(app);
        {
            /* The modal window gets the same drag frames as the app_run window. */
            tkui_sdl_live_resize_fn previous = tkui_sdl_set_live_resize(app_live_resize);
            waited = tkui_sdl_wait(&event, timeout);
            tkui_sdl_set_live_resize(previous);
        }
        tkui_sdl_app_sdk_leave(app, guard);
        if (waited == TKUI_SDL_OK)
        {
            if (event.window == window->native && event.type == TKUI_SDL_EVENT_KEY_DOWN &&
                window->modal_key && window->modal_key(window, &event, window->modal_context))
            {
                tkui_sdl_event_clear(&event);
                continue;
            }
            if (event.window == window->native && window->modal_pointer &&
                window->modal_pointer(window, &event, window->modal_context))
            {
                tkui_sdl_event_clear(&event);
                continue;
            }
            if (event.window == window->native && event.type == TKUI_SDL_EVENT_HIDDEN &&
                !(SDL_GetWindowFlags(native) & SDL_WINDOW_HIDDEN))
            {
                /* Wayland can set HIDDEN when changing roles until the next ShowWindow. An already shown SDK
                 * window should not end at this old entry. */
                tkui_sdl_event_clear(&event);
                continue;
            }
            if (event.window == window->native && event.type == TKUI_SDL_EVENT_KEY_DOWN &&
                event.key == TKUI_SDL_KEY_ESCAPE && !event.repeat && !window->public_modal &&
                app_modal_escape_closes(window))
            {
                *result = TKUI_DIALOG_CANCEL;
            }
            else
            {
                status = app_event(app, &event);
            }
        }
        else if (waited != TKUI_SDL_TIMEOUT)
        {
            status = app_sdl_status(waited);
        }
        tkui_sdl_event_clear(&event);
    }
    if (*result == TKUI_DIALOG_NONE || app->state.quit_requested || (owner && owner->state.dead))
    {
        *result = TKUI_DIALOG_CANCEL;
    }
    /* Lifetime guard keeps even logically closed SDL windows until the parent/modal is removed. */
    guard = tkui_sdl_app_sdk_enter(app);
    if (!window->state.dead)
    {
        tkui_status hidden;
        window->state.visible = 0;
        if (tkui_sdl_window_show(window->native, 0) != TKUI_SDL_OK && status == TKUI_OK)
        {
            status = TKUI_ERROR_PLATFORM;
        }
        hidden = tkui_sdl_app_refresh_input(window);
        if (status == TKUI_OK)
        {
            status = hidden;
        }
        tkui_sdl_app_motion_reset(window);
    }
    if (modal_set && !SDL_SetWindowModal(native, false) && status == TKUI_OK)
    {
        status = TKUI_ERROR_PLATFORM;
    }
    /* The designated owner could have been removed from the callback; its SDK record still holds the dispatch. */
    if (window->dialog_owner && window->dialog_owner->state.dead)
    {
        previous_parent = NULL;
    }
    if (parent_set && !SDL_SetWindowParent(native, previous_parent) && status == TKUI_OK)
    {
        status = TKUI_ERROR_PLATFORM;
    }
    if (blocked)
    {
        tkui_status restored;
        /* The result may have been completed by the runner before the queue tail; the input should not be relive at the owner. */
        tkui_sdl_app_dialog_discard_input(parent, blocked_since);
        --owner->dialog_blocked;
        restored = tkui_sdl_app_refresh_input(owner);
        if (!owner->state.dead)
        {
            tkui_sdl_canvas_invalidate(owner->canvas, NULL);
            if (restored == TKUI_OK && focus && !owner->input.focused)
            {
                tkui_widget *target =
                    (tkui_widget *)tkui_core_tree_find(&tkui_sdl_app_tree, owner, focus);
                if (target)
                {
                    tkui_sdl_input_target snapshot;
                    tkui_sdl_app_input_read(target, &snapshot, owner);
                    /* Hide/disable or change the interactive part during the display is allowed. */
                    if (tkui_core_focus_allowed(&snapshot.focus, TKUI_CORE_FOCUS_PROGRAMMATIC))
                    {
                        restored = app_sdl_status(tkui_sdl_input_focus(&owner->input, focus));
                    }
                }
            }
        }
        if (status == TKUI_OK)
        {
            status = restored;
        }
    }
    tkui_sdl_app_sdk_leave(app, guard);
    if (window->state.dead || app->state.quit_requested || (owner && owner->state.dead))
    {
        /* Cleanup can deliver FOCUS/validation and close the owner via callback. */
        *result = TKUI_DIALOG_CANCEL;
    }
    --app->state.modal_depth;
    window->modal_active = 0;
    status = app_modal_end(app, status);
    if (status != TKUI_OK)
    {
        *result = TKUI_DIALOG_NONE;
    }
    return status;
}

/**
 * @brief A snapshot of one available stream window for public mode display.
 */
typedef struct app_dialog_peer
{
    tkui_window *window; /**< A borrowed tombstone record protected by a shared dispatch. */
    tkui_widget_id focus;
    uint64_t started;
    int blocked;
} app_dialog_peer;

/**
 * @brief Checks whether to include the window in the fixed snapshot of the public dialog block.
 * @param window Borrowed UI thread register window; not NULL.
 * @param dialog The window displayed, not NULL; not included in the snapshot.
 * @param owner The individually blocked shared host owner or NULL.
 * @return 1 for a live visible available neighbor, otherwise 0; callbacks are not called.
 */
static int app_dialog_peer_allowed(tkui_window *window, tkui_window *dialog, tkui_window *owner)
{
    return window != dialog && window != owner && !window->state.dead && window->state.visible &&
           tkui_core_tree_enabled(&tkui_sdl_app_tree, window);
}

/**
 * @brief Shows the public dialog to the common runner with a fixed snapshot of the UI thread windows.
 * @param window Hidden accessible UI thread window; not NULL, retained after normal CLOSE.
 * @param owner Available window of the same app or NULL for the assigned/active owner.
 * @return Answer either NONE if error; quit/delete give CANCEL, the reason for the error is recorded in the app.
 * @note New displays drop the response. Windows created after the snapshot are not blocked; the
 *     original disabled and user changes enabled during the display are preserved.
 */
tkui_dialog_result tkui_window_show_dialog(tkui_window *window, tkui_window *owner)
{
    tkui_status status = app_window_check(window);
    tkui_app *app, *entry;
    tkui_window *peer;
    app_dialog_peer *peers = NULL;
    size_t count = 0, index = 0;
    if (status != TKUI_OK)
    {
        if (window)
        {
            tkui_sdl_app_remember(window->state.app, status);
        }
        return TKUI_DIALOG_NONE;
    }
    app = window->state.app;
    if (!owner)
    {
        owner = tkui_window_get_owner(window);
        if (!owner)
        {
            SDL_Window *active = SDL_GetKeyboardFocus();
            for (peer = app->state.windows; peer; peer = peer->state.next_window)
            {
                void *native = NULL;
                if (peer != window && !peer->state.dead && active &&
                    tkui_sdl_window_native_handle(peer->native, &native) == TKUI_SDL_OK &&
                    native == active)
                {
                    owner = peer;
                    break;
                }
            }
        }
    }
    if (window->public_modal || window->modal_active || window->state.visible ||
        !window->state.enabled || window->state.update_depth || app->state.quit_requested ||
        app->state.dispatch_depth >= INT_MAX - 1 || !app_batches_ready() || sdl_app_dialog_active ||
        sdl_app_modal_cleanup || window == owner ||
        (owner && (app_window_check(owner) != TKUI_OK || owner->state.app != app ||
                   !tkui_core_tree_enabled(&tkui_sdl_app_tree, owner))))
    {
        tkui_sdl_app_remember(app, TKUI_ERROR_ARGUMENT);
        return TKUI_DIALOG_NONE;
    }
    for (entry = sdl_applications; entry; entry = entry->next_app)
    {
        for (peer = entry->state.windows; peer; peer = peer->state.next_window)
        {
            if (app_dialog_peer_allowed(peer, window, owner))
            {
                if (count == SIZE_MAX / sizeof(*peers))
                {
                    tkui_sdl_app_remember(app, TKUI_ERROR_MEMORY);
                    return TKUI_DIALOG_NONE;
                }
                ++count;
            }
        }
    }
    if (count)
    {
        peers = (app_dialog_peer *)tkui_alloc(count * sizeof(*peers));
        if (!peers)
        {
            tkui_sdl_app_remember(app, TKUI_ERROR_MEMORY);
            return TKUI_DIALOG_NONE;
        }
    }
    /* Fill the snapshot entirely before preparing callbacks: new windows do not enter it. */
    for (entry = sdl_applications; entry && index < count; entry = entry->next_app)
    {
        for (peer = entry->state.windows; peer && index < count; peer = peer->state.next_window)
        {
            if (app_dialog_peer_allowed(peer, window, owner))
            {
                peers[index].window = peer;
                peers[index].focus = peer->input.focused;
                ++index;
            }
        }
    }
    tkui_sdl_app_dispatch_begin(app);
    window->public_modal = 1;
    window->dialog_result = TKUI_DIALOG_NONE;
    for (index = 0; index < count && status == TKUI_OK; ++index)
    {
        tkui_sdl_app_sdk_guard guard;
        peer = peers[index].window;
        if (!app_dialog_peer_allowed(peer, window, owner))
        {
            continue;
        }
        status = tkui_sdl_app_dialog_prepare(peer);
        if (status != TKUI_OK)
        {
            break;
        }
        guard = tkui_sdl_app_sdk_enter(peer->state.app);
        peers[index].started = SDL_GetTicksNS();
        status = app_dialog_hold(peer);
        if (status == TKUI_OK)
        {
            peers[index].blocked = 1;
            status = tkui_sdl_app_refresh_input(peer);
            tkui_sdl_canvas_invalidate(peer->canvas, NULL);
        }
        tkui_sdl_app_sdk_leave(peer->state.app, guard);
    }
    if (status == TKUI_OK)
    {
        status = tkui_sdl_app_modal_run(window, owner, &window->dialog_result);
    }
    for (index = 0; index < count; ++index)
    {
        tkui_status restored = TKUI_OK;
        tkui_sdl_app_sdk_guard guard;
        peer = peers[index].window;
        if (!peers[index].blocked)
        {
            continue;
        }
        guard = tkui_sdl_app_sdk_enter(peer->state.app);
        if (!peer->state.dead)
        {
            void *native = NULL;
            restored = app_sdl_status(tkui_sdl_window_native_handle(peer->native, &native));
            if (restored == TKUI_OK)
            {
                tkui_sdl_app_dialog_discard_input(native, peers[index].started);
            }
        }
        --peer->dialog_blocked;
        if (!peer->state.dead)
        {
            tkui_status refreshed = tkui_sdl_app_refresh_input(peer);
            if (restored == TKUI_OK)
            {
                restored = refreshed;
            }
            if (!peer->state.dead)
            {
                tkui_sdl_canvas_invalidate(peer->canvas, NULL);
                if (restored == TKUI_OK && !peer->input.focused && peers[index].focus)
                {
                    tkui_widget *target = (tkui_widget *)tkui_core_tree_find(
                        &tkui_sdl_app_tree, peer, peers[index].focus);
                    if (target)
                    {
                        tkui_sdl_input_target snapshot;
                        tkui_sdl_app_input_read(target, &snapshot, peer);
                        if (tkui_core_focus_allowed(&snapshot.focus, TKUI_CORE_FOCUS_PROGRAMMATIC))
                        {
                            restored = app_sdl_status(
                                tkui_sdl_input_focus(&peer->input, peers[index].focus));
                        }
                    }
                }
            }
        }
        tkui_sdl_app_sdk_leave(peer->state.app, guard);
        if (status == TKUI_OK)
        {
            status = restored;
        }
    }
    tkui_free(peers);
    window->public_modal = 0;
    if (status != TKUI_OK)
    {
        window->dialog_result = TKUI_DIALOG_NONE;
    }
    status = app_modal_end(app, status);
    if (status != TKUI_OK)
    {
        window->dialog_result = TKUI_DIALOG_NONE;
    }
    return window->dialog_result;
}

/** @brief A custom snapshot of the async display; SDK handles are retained until the session ends. */
typedef struct app_async_dialog
{
    struct app_async_dialog *next;
    tkui_window *window, *owner;
    app_dialog_peer *peers;
    size_t count;
    SDL_Window *native, *previous_parent;
    int starting, accepted, parent_set, modal_set, owner_modal;
} app_async_dialog;

/** @brief Stack of async sessions of the UI thread; window records are borrowed from tombstone registers. */
static app_async_dialog *sdl_async_dialogs;

/**
 * @brief Marks the CLOSE accepted without closing the session within the user callback.
 * @param window Live UI thread window, not NULL; ownership is not passed.
 * @return Returns nothing; if there is no async display, the state does not change.
 */
static void app_async_accept(tkui_window *window)
{
    app_async_dialog *session;
    for (session = sdl_async_dialogs; session; session = session->next)
    {
        if (session->window == window)
        {
            session->accepted = 1;
            break;
        }
    }
}

/**
 * @brief Removes SDK-modality and snapshot locks, then delivers one FINISHED.
 * @param session A custom disconnectable record; not NULL, released before return.
 * @param status A major start error or OK for a standard exit.
 * @param notify A non-zero value returns FINISHED; failure to start does not create an event.
 * @return A major error or a recovery error; callbacks may open a new view.
 */
static tkui_status app_async_finish(app_async_dialog *session, tkui_status status, int notify)
{
    tkui_window *window = session->window;
    tkui_app *app = window->state.app;
    app_async_dialog **link = &sdl_async_dialogs;
    tkui_sdl_app_sdk_guard guard;
    size_t index;
    int previous_cleanup = sdl_app_modal_cleanup;
    tkui_dialog_result result = session->accepted ? window->dialog_result : TKUI_DIALOG_CANCEL;
    while (*link != session)
    {
        link = &(*link)->next;
    }
    *link = session->next;
    ++sdl_app_async_cleanup;
    sdl_app_modal_cleanup = 1;
    tkui_sdl_app_dispatch_begin(app);
    guard = tkui_sdl_app_sdk_enter(app);
    if (window->state.dead || app->state.quit_requested ||
        (session->owner && session->owner->state.dead) || result == TKUI_DIALOG_NONE)
    {
        result = TKUI_DIALOG_CANCEL;
    }
    if (!window->state.dead)
    {
        window->state.visible = 0;
        if (tkui_sdl_window_show(window->native, 0) != TKUI_SDL_OK && status == TKUI_OK)
        {
            status = TKUI_ERROR_PLATFORM;
        }
        {
            tkui_status hidden = tkui_sdl_app_refresh_input(window);
            if (status == TKUI_OK)
            {
                status = hidden;
            }
        }
        tkui_sdl_app_motion_reset(window);
    }
    if (session->modal_set && !SDL_SetWindowModal(session->native, false) && status == TKUI_OK)
    {
        status = TKUI_ERROR_PLATFORM;
    }
    if (window->dialog_owner && window->dialog_owner->state.dead)
    {
        session->previous_parent = NULL;
    }
    if (session->parent_set && !SDL_SetWindowParent(session->native, session->previous_parent) &&
        status == TKUI_OK)
    {
        status = TKUI_ERROR_PLATFORM;
    }
    tkui_sdl_app_sdk_leave(app, guard);
    for (index = 0; index < session->count; ++index)
    {
        app_dialog_peer *entry = &session->peers[index];
        tkui_window *peer = entry->window;
        tkui_status restored = TKUI_OK;
        if (!entry->blocked)
        {
            continue;
        }
        guard = tkui_sdl_app_sdk_enter(peer->state.app);
        if (!peer->state.dead)
        {
            void *native = NULL;
            restored = app_sdl_status(tkui_sdl_window_native_handle(peer->native, &native));
            if (restored == TKUI_OK)
            {
                tkui_sdl_app_dialog_discard_input(native, entry->started);
            }
        }
        --peer->dialog_blocked;
        if (!peer->state.dead)
        {
            tkui_status refreshed = tkui_sdl_app_refresh_input(peer);
            if (restored == TKUI_OK)
            {
                restored = refreshed;
            }
            if (!peer->state.dead)
            {
                tkui_sdl_canvas_invalidate(peer->canvas, NULL);
                if (restored == TKUI_OK && !peer->input.focused && entry->focus)
                {
                    tkui_widget *target =
                        (tkui_widget *)tkui_core_tree_find(&tkui_sdl_app_tree, peer, entry->focus);
                    if (target)
                    {
                        tkui_sdl_input_target snapshot;
                        tkui_sdl_app_input_read(target, &snapshot, peer);
                        if (tkui_core_focus_allowed(&snapshot.focus, TKUI_CORE_FOCUS_PROGRAMMATIC))
                        {
                            restored =
                                app_sdl_status(tkui_sdl_input_focus(&peer->input, entry->focus));
                        }
                    }
                }
            }
        }
        tkui_sdl_app_sdk_leave(peer->state.app, guard);
        if (status == TKUI_OK)
        {
            status = restored;
        }
    }
    window->public_modal = 0;
    window->modal_active = 0;
    if (window->state.dead || app->state.quit_requested ||
        (session->owner && session->owner->state.dead))
    {
        /* Restoring the focus could close the owner or the dialog itself via a callback. */
        result = TKUI_DIALOG_CANCEL;
    }
    window->dialog_result = notify ? result : TKUI_DIALOG_NONE;
    if (window->state.dead && window->close_pending)
    {
        /* FINISHED sees tombstone without SDK, but binding is held until the event is returned. */
        guard = tkui_sdl_app_sdk_enter(app);
        {
            tkui_status released = app_release_window(window);
            if (status == TKUI_OK)
            {
                status = released;
            }
        }
        tkui_sdl_app_sdk_leave(app, guard);
    }
    tkui_free(session->peers);
    tkui_free(session);
    sdl_app_modal_cleanup = previous_cleanup;
    if (notify)
    {
        app_emit(window, TKUI_DIALOG_FINISHED, window->dialog_result);
    }
    --sdl_app_async_cleanup;
    return tkui_sdl_app_dispatch_end(app, status);
}

/**
 * @brief Ends async displays after hide/destroy/quit or the end of an external run.
 * @param ending Applies a completed run/destroy or NULL for a regular collector.
 * @param destroying A non-zero value overrides snapshots borrowing ending windows.
 * @return OK or first SDK error; the stack is reread after each external callback.
 */
static tkui_status app_async_collect(tkui_app *ending, int destroying)
{
    tkui_status status = TKUI_OK;
    int previous_cleanup = sdl_app_modal_cleanup;
    if (sdl_app_async_cleanup)
    {
        return TKUI_OK;
    }
    if (ending)
    {
        /* The run/destroy finish prevents infinite restarts from FINISHED. */
        sdl_app_modal_cleanup = 1;
    }
    for (;;)
    {
        app_async_dialog *session;
        for (session = sdl_async_dialogs; session; session = session->next)
        {
            tkui_window *window = session->window;
            size_t index;
            int cancel = ending && window->state.app == ending;
            if (destroying)
            {
                for (index = 0; index < session->count && !cancel; ++index)
                {
                    cancel = session->peers[index].window->state.app == ending;
                }
            }
            if (!session->starting &&
                (cancel || window->state.dead || !window->state.visible ||
                 window->state.app->state.quit_requested ||
                 (session->owner && (session->owner->state.dead ||
                                     (session->owner_modal && (!session->owner->public_modal ||
                                                               !session->owner->state.visible))))))
            {
                if (cancel)
                {
                    session->accepted = 0;
                }
                break;
            }
        }
        if (!session)
        {
            break;
        }
        {
            tkui_status finished = app_async_finish(session, TKUI_OK, 1);
            if (status == TKUI_OK)
            {
                status = finished;
            }
        }
    }
    sdl_app_modal_cleanup = previous_cleanup;
    return status;
}

/**
 * @brief Displays the public SDL dialog asynchronously with its own fixed window snapshot.
 * @param window A hidden accessible window of the UI thread, not NULL; is retained after the normal CLOSE.
 * @param owner Available window of the same app or NULL for the assigned/active owner.
 * @return OK on start or error; fail restores snapshot without FINISHED.
 */
tkui_status tkui_window_show_dialog_async(tkui_window *window, tkui_window *owner)
{
    tkui_status status = app_window_check(window);
    tkui_app *app, *entry;
    tkui_window *peer;
    app_async_dialog *session;
    size_t count = 0, index = 0;
    tkui_sdl_app_sdk_guard guard;
    void *native = NULL;
    if (status != TKUI_OK)
    {
        return window ? tkui_sdl_app_remember(window->state.app, status) : status;
    }
    app = window->state.app;
    if (!owner)
    {
        owner = tkui_window_get_owner(window);
        if (!owner)
        {
            SDL_Window *active = SDL_GetKeyboardFocus();
            for (peer = app->state.windows; peer; peer = peer->state.next_window)
            {
                if (peer != window && !peer->state.dead && active &&
                    tkui_sdl_window_native_handle(peer->native, &native) == TKUI_SDL_OK &&
                    native == active)
                {
                    owner = peer;
                    break;
                }
            }
        }
    }
    if (window->public_modal || window->modal_active || window->state.visible ||
        !window->state.enabled || window->state.update_depth || app->state.quit_requested ||
        app->state.dispatch_depth >= INT_MAX - 1 || !app_batches_ready() || sdl_app_dialog_active ||
        sdl_app_modal_cleanup || window == owner ||
        (owner && (app_window_check(owner) != TKUI_OK || owner->state.app != app ||
                   !tkui_core_tree_enabled(&tkui_sdl_app_tree, owner))))
    {
        return tkui_sdl_app_remember(app, TKUI_ERROR_ARGUMENT);
    }
    for (entry = sdl_applications; entry; entry = entry->next_app)
    {
        for (peer = entry->state.windows; peer; peer = peer->state.next_window)
        {
            if (peer == owner || app_dialog_peer_allowed(peer, window, NULL))
            {
                if (count == SIZE_MAX / sizeof(app_dialog_peer))
                {
                    return tkui_sdl_app_remember(app, TKUI_ERROR_MEMORY);
                }
                ++count;
            }
        }
    }
    session = (app_async_dialog *)tkui_alloc(sizeof(*session));
    if (!session)
    {
        return tkui_sdl_app_remember(app, TKUI_ERROR_MEMORY);
    }
    session->peers = count ? (app_dialog_peer *)tkui_alloc(count * sizeof(*session->peers)) : NULL;
    if (count && !session->peers)
    {
        tkui_free(session);
        return tkui_sdl_app_remember(app, TKUI_ERROR_MEMORY);
    }
    session->window = window;
    session->owner = owner;
    session->owner_modal = owner && owner->public_modal;
    session->count = count;
    session->starting = 1;
    session->next = sdl_async_dialogs;
    sdl_async_dialogs = session;
    for (entry = sdl_applications; entry && index < count; entry = entry->next_app)
    {
        for (peer = entry->state.windows; peer && index < count; peer = peer->state.next_window)
        {
            if (peer == owner || app_dialog_peer_allowed(peer, window, NULL))
            {
                session->peers[index].window = peer;
                session->peers[index].focus = peer->input.focused;
                ++index;
            }
        }
    }
    tkui_sdl_app_dispatch_begin(app);
    window->public_modal = 1;
    window->modal_active = 1;
    window->dialog_result = TKUI_DIALOG_NONE;
    for (index = 0; index < count && status == TKUI_OK; ++index)
    {
        app_dialog_peer *captured = &session->peers[index];
        peer = captured->window;
        if (peer != owner && !app_dialog_peer_allowed(peer, window, NULL))
        {
            continue;
        }
        status = tkui_sdl_app_dialog_prepare(peer);
        if (status == TKUI_OK)
        {
            guard = tkui_sdl_app_sdk_enter(peer->state.app);
            captured->started = SDL_GetTicksNS();
            status = app_dialog_hold(peer);
            if (status == TKUI_OK)
            {
                captured->blocked = 1;
                status = tkui_sdl_app_refresh_input(peer);
                tkui_sdl_canvas_invalidate(peer->canvas, NULL);
            }
            tkui_sdl_app_sdk_leave(peer->state.app, guard);
        }
    }
    if (status == TKUI_OK &&
        (window->state.dead || !window->state.enabled || window->state.visible ||
         !app_batches_ready() || app->state.quit_requested || (owner && owner->state.dead)))
    {
        status = TKUI_ERROR_ARGUMENT;
    }
    guard = tkui_sdl_app_sdk_enter(app);
    if (status == TKUI_OK)
    {
        status = app_sdl_status(tkui_sdl_window_native_handle(window->native, &native));
        session->native = (SDL_Window *)native;
        session->previous_parent = SDL_GetWindowParent(session->native);
    }
    if (status == TKUI_OK && owner)
    {
        if (owner->state.visible)
        {
            status = app_refresh_geometry(owner, 1);
            if (status == TKUI_OK)
            {
#ifdef TACTIK_SDL_APP_TEXT
                status =
                    app_sdl_status(tkui_sdl_canvas_render(owner->canvas,
                                                          app->state.effective_theme.background,
                                                          tkui_sdl_app_text_draw,
                                                          owner));
#else
                status = app_sdl_status(tkui_sdl_canvas_render(
                    owner->canvas, app->state.effective_theme.background, NULL, NULL));
#endif
            }
        }
        if (status == TKUI_OK)
        {
            status = app_sdl_status(tkui_sdl_window_native_handle(owner->native, &native));
        }
        if (status == TKUI_OK)
        {
            session->parent_set = SDL_SetWindowParent(session->native, (SDL_Window *)native);
            session->modal_set = session->parent_set && SDL_SetWindowModal(session->native, true);
            if (!session->modal_set)
            {
                status = TKUI_ERROR_PLATFORM;
            }
        }
    }
    tkui_sdl_app_sdk_leave(app, guard);
    if (status == TKUI_OK)
    {
        tkui_window_show(window);
        status = app->state.last_status;
    }
    session->starting = 0;
    if (status != TKUI_OK)
    {
        status = app_async_finish(session, status, 0);
    }
    return tkui_sdl_app_dispatch_end(app, status);
}

/**
 * @brief Handles frames and new events from other windows before the asynchronous SDK responds.
 * @param app App UI thread retained under external SDK guard; not NULL.
 * @param owner Owner's held window or NULL; logically closed is allowed.
 * @param started Starts the SDK display in SDL nanoseconds; previous events are postponed.
 * @param delay Mandatory output delay 0..16 ms with the overall deadline.
 * @return OK or error; external SDK guard restored, native owner not released.
 */
tkui_status tkui_sdl_app_dialog_step(tkui_app *app,
                                     tkui_window *owner,
                                     uint64_t started,
                                     unsigned *delay)
{
    uint64_t deadline, now;
    tkui_status status;
    int previous_busy = app->busy, previous_transaction = sdl_app_transaction;
    unsigned count;
    app->busy = 0;
    sdl_app_transaction = 0;
    status = app_prepare(app, tkui_sdl_ticks(), &deadline);
    *delay = 16;
    for (count = 0; count < 64 && status == TKUI_OK; ++count)
    {
        tkui_sdl_event event = { 0 };
        tkui_sdl_status polled;
        /* SDK event watchers are not allowed to publicly reentry. */
        app->busy = 1;
        sdl_app_transaction = 1;
        polled = tkui_sdl_poll_after(&event, owner ? owner->native : NULL, started);
        app->busy = 0;
        sdl_app_transaction = 0;
        if (polled == TKUI_SDL_OK)
        {
            status = app_event(app, &event);
            *delay = 0;
        }
        tkui_sdl_event_clear(&event);
        if (polled != TKUI_SDL_OK)
        {
            if (polled != TKUI_SDL_TIMEOUT)
            {
                status = app_sdl_status(polled);
            }
            break;
        }
    }
    now = tkui_sdl_ticks();
    if (status == TKUI_OK && !app_batches_ready())
    {
        status = TKUI_ERROR_ARGUMENT;
    }
    if (deadline != UINT64_MAX && (deadline <= now || deadline - now < *delay))
    {
        *delay = deadline > now ? (unsigned)(deadline - now) : 0;
    }
    app->busy = previous_busy;
    sdl_app_transaction = previous_transaction;
    return status;
}

/**
 * @brief Blocks public input from SDL pump/wait and enables system resize redrawing.
 * @param context Borrowed runner application; not NULL, not changing.
 * @param entering One before wait, zero after any wait result.
 * @return Returns nothing; the normal delivery of the event is after the guard is removed.
 */
static void app_wait_guard(void *context, int entering)
{
    (void)context;
    sdl_app_transaction = entering;
    tkui_sdl_set_live_resize(entering ? app_live_resize : NULL);
}

/**
 * @brief Releases its own drag capture under lifetime guard, keeping the previous last_status.
 * @param app The retained UI thread application outside the SDK call, not NULL.
 * @return Nothing returned; windows are preserved, the previous error status is not overwritten by cleanup.
 */
static void app_cancel_data_drag(tkui_app *app)
{
    tkui_widget *window;
    tkui_status previous_status = app->state.last_status;
    tkui_sdl_app_dispatch_begin(app);
    for (window = app->state.windows; window; window = window->state.next_window)
    {
        if (window->state.id == app->data_drag_window)
        {
            tkui_sdl_app_data_drag_cancel_branch(window);
            break;
        }
    }
    tkui_sdl_app_dispatch_end(app, previous_status);
}

/**
 * @brief Removes capture and ends async shows after exiting run, keeping the runner error.
 * @param context Application of a finished SDL runner, not NULL; running is still installed.
 * @return Returns nothing; callbacks cannot convert a run error into a successful exit_code.
 */
static void app_finish(void *context)
{
    tkui_app *app = (tkui_app *)context;
    int failed = app->state.last_status != TKUI_OK && app->state.exit_code == -1;
    app_cancel_data_drag(app);
    {
        tkui_status status = app_async_collect(app, 0);
        if (status != TKUI_OK)
        {
            tkui_sdl_app_remember(app, status);
            failed = 1;
        }
    }
    if (failed)
    {
        app->state.exit_code = -1;
    }
}

/**
 * @brief Runs a common SDL loop until its own windows are closed or quit requested.
 * @param app Borrowing application of the main thread; not NULL.
 * @return Code either -1 on error/rerun/active update package; app resources are saved.
 */
int tkui_app_run(tkui_app *app)
{
    static const tkui_sdl_loop_ops operations = {
        app_pending, app_prepare, app_event, app_finish, app_wait_guard
    };
    tkui_status status = tkui_sdl_app_check(app);
    int result;
    if (status != TKUI_OK)
    {
        tkui_sdl_app_remember(app, status);
        return -1;
    }
    if (app->state.running || app->state.dispatch_depth || sdl_app_dispatching ||
        !app_batches_ready())
    {
        tkui_sdl_app_remember(app, TKUI_ERROR_ARGUMENT);
        return -1;
    }
    status = app_refresh_theme(app);
    if (status != TKUI_OK)
    {
        tkui_sdl_app_remember(app, status);
        return -1;
    }
    tkui_sdl_app_remember(app, TKUI_OK);
    app->run_entered = 0;
    result = tkui_sdl_loop_run(&app->state, &operations, app);
    if (result == -1 && !app->run_entered)
    {
        tkui_sdl_app_remember(app, TKUI_ERROR_ARGUMENT);
    }
    return result;
}

/**
 * @brief Requests run to be terminated and cancels the transfer, saving the windows and OS queue.
 * @param app Borrowed UI thread application or NULL.
 * @param exit_code Code of active run; outside run request is invalid.
 * @return Returns nothing; repeated quit from callback sets the last exit_code. Inside the SDK,
 *     the capture undo is postponed until finish; callback cannot delete the app.
 */
void tkui_app_quit(tkui_app *app, int exit_code)
{
    if (app && tkui_sdl_check_thread() == TKUI_SDL_OK && !app->state.destroying)
    {
        if (tkui_app_loop_quit(&app->state, exit_code, 0) && !app->busy && !sdl_app_transaction)
        {
            /* Publish quit before callbacks: the nested request is not overwritten by external code. */
            app_cancel_data_drag(app);
        }
    }
}

/**
 * @brief Removes windows/tombstones, their font snapshots and only their SDL reference.
 * @param app The passed application is either NULL; outside of run/dispatch and all SDK transactions.
 * @return Returns nothing; fail saves the app and last_status for retry.
 */
void tkui_app_destroy(tkui_app *app)
{
    tkui_app **link;
    tkui_widget *window;
    tkui_status status;
    if (!app)
    {
        return;
    }
    status = tkui_sdl_app_check(app);
    if (status != TKUI_OK)
    {
        tkui_sdl_app_remember(app, status);
        return;
    }
    if (app->state.running || app->state.dispatch_depth || sdl_app_dispatching)
    {
        tkui_sdl_app_remember(app, TKUI_ERROR_ARGUMENT);
        return;
    }
    /* FINISHED is delivered before the app is uninstalled and can read the tombstones of its windows. */
    ++sdl_app_dispatching;
    status = app_async_collect(app, 1);
    --sdl_app_dispatching;
    if (status != TKUI_OK)
    {
        tkui_sdl_app_remember(app, status);
        return;
    }
    app->state.destroying = 1;
    app->busy = 1;
    sdl_app_transaction = 1;
    for (window = app->state.windows; window; window = window->state.next_window)
    {
        status = app_close_window(window);
        if (status != TKUI_OK)
        {
            break;
        }
    }
    if (status == TKUI_OK)
    {
        status = app_collect(app);
    }
    if (status == TKUI_OK)
    {
        status = app_sdl_status(tkui_sdl_shutdown());
    }
    if (status != TKUI_OK)
    {
        app->busy = 0;
        app->state.destroying = 0;
        sdl_app_transaction = 0;
        tkui_sdl_app_remember(app, status);
        return;
    }
    sdl_app_transaction = 0;
    link = &sdl_applications;
    while (*link && *link != app)
    {
        link = &(*link)->next_app;
    }
    if (*link)
    {
        *link = app->next_app;
    }
    window = app->state.windows;
    while (window)
    {
        tkui_widget *next = window->state.next_window;
        tkui_free(window);
        window = next;
    }
#ifdef TACTIK_SDL_APP_TEXT
    /* All window fonts are destroyed; release the last links to snapshots files. */
    tkui_text_font_cache_destroy(app->font_cache);
    tkui_sdl_app_sprite_destroy(app->sprite_atlas);
#endif
    tkui_free(app);
}

/**
 * @brief Creates an empty SDL PictureBox without decoding and text resources.
 * @param parent Live Window/Row/Column of UI thread; not NULL, owns new component.
 * @return Borrowed PictureBox or NULL on error; without APP_TEXT - UNSUPPORTED.
 */
tkui_widget *tkui_picture_box(tkui_widget *parent)
{
    return app_create_widget(parent, TKUI_PICTURE_BOX, "");
}

/**
 * @brief Creates an empty SDL GifAnimation with a common model and 100% speed without a timer.
 * @param parent The live Window/Row/Column of the current thread; not NULL, owns the new component.
 * @return Borrowed GifAnimation or NULL on error; without APP_TEXT - UNSUPPORTED.
 */
tkui_widget *tkui_gif_animation(tkui_widget *parent)
{
    return app_create_widget(parent, TKUI_GIF_ANIMATION, "");
}
