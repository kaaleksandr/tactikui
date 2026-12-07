/** @file tkui_sdl_input.c @brief Bridge SDL events to the tree, focus, and common clicker. */
#include "tkui_sdl_input.h"
#include <limits.h>
#include <string.h>

/**
 * @brief Checks that the callback has not replaced the current operation with nested routing.
 * @param input Borrowed router maintained by owner; not NULL.
 * @param revision The number of the current transaction.
 * @return 1 for the current operation still connected, otherwise 0.
 */
static int tkui_input_current(const tkui_sdl_input *input, uint64_t revision)
{
    return input->window && input->revision == revision;
}

/**
 * @brief Finds the live node by its permanent ID and rereads its state.
 * @param input Connected router; not NULL.
 * @param id A fixed number or zero.
 * @param target Mandatory full output; reset if no node.
 * @return The borrowed node is either NULL; the result is valid only until the next callback.
 */
static void *tkui_input_resolve(tkui_sdl_input *input,
                                tkui_widget_id id,
                                tkui_sdl_input_target *target)
{
    void *node;
    memset(target, 0, sizeof(*target));
    if (!input->root || !id)
    {
        return NULL;
    }
    node = tkui_core_tree_find(&input->tree, input->root, id);
    if (node)
    {
        input->read(node, target, input->context);
        if (!target->state || target->state->id != id || target->state->dead)
        {
            return NULL;
        }
    }
    return node;
}

/**
 * @brief Checks the availability of the recipient with logical ancestors and backend.
 * @param input Connected router; not NULL.
 * @param node The borrowed node of the current tree or NULL.
 * @param target Node snapshot; not NULL.
 * @return 1 for visible available host, otherwise 0; callbacks are not called.
 */
static int tkui_input_usable(tkui_sdl_input *input, void *node, const tkui_sdl_input_target *target)
{
    return node && input->visible && target->state && !target->state->dead && target->hit.alive &&
           target->hit.visible && target->hit.enabled &&
           tkui_core_tree_enabled(&input->tree, node) &&
           tkui_core_tree_visible(&input->tree, node, NULL, NULL);
}

/**
 * @brief Passes the effect without retaining the recipient address after a user callback.
 * @param input Router protected by dispatch_depth; not NULL.
 * @param id A fixed recipient number, zero means absent.
 * @param notice Type of notification.
 * @param event Borrowed SDL snapshot or NULL.
 * @param consumed Optional output of callback result; NULL skips record.
 * @param revision The number of the current transaction.
 * @return 1 if the operation remains current; 0 if route/focus/refresh/detach is embedded.
 */
static int tkui_input_notify(tkui_sdl_input *input,
                             tkui_widget_id id,
                             tkui_sdl_input_notice notice,
                             const tkui_sdl_event *event,
                             int *consumed,
                             uint64_t revision)
{
    tkui_sdl_input_target target;
    void *node = tkui_input_resolve(input, id, &target);
    if (consumed)
    {
        *consumed = 0;
    }
    if (node && input->notify)
    {
        int result = input->notify(node, notice, event, input->context);
        if (consumed)
        {
            *consumed = result;
        }
    }
    return tkui_input_current(input, revision);
}

/**
 * @brief Releases only the explicitly acquired system capture by this router.
 * @param input The borrowed router of the current thread; not NULL.
 * @return Returns nothing; attribute is removed before SDL call.
 */
static void tkui_input_release_capture(tkui_sdl_input *input)
{
    int captured = input->native_capture;
    input->native_capture = 0;
    if (captured)
    {
        (void)tkui_sdl_window_capture_pointer(input->window, 0);
    }
}

/**
 * @brief Cancels the pending-click of the node and requests a redrawing if necessary.
 * @param input Router protected by dispatch_depth; not NULL.
 * @param id A fixed node number or zero.
 * @param hover A non-zero value additionally unhovers.
 * @param event The borrowed event is either NULL.
 * @param revision The number of the current transaction.
 * @return 1 for the current operation, otherwise 0 after callback.
 */
static int tkui_input_cancel_node(tkui_sdl_input *input,
                                  tkui_widget_id id,
                                  int hover,
                                  const tkui_sdl_event *event,
                                  uint64_t revision)
{
    tkui_sdl_input_target target;
    if (tkui_input_resolve(input, id, &target) &&
        (tkui_press_cancel(target.state, hover) & TKUI_PRESS_REDRAW))
    {
        return tkui_input_notify(input, id, TKUI_SDL_INPUT_REDRAW, event, NULL, revision);
    }
    return tkui_input_current(input, revision);
}

/**
 * @brief Cancels all window paths, publishing empty IDs before any callbacks.
 * @param input Router protected by dispatch_depth; not NULL.
 * @param event The borrowed snapshot is either NULL.
 * @param revision The number of the current transaction.
 * @return 1 for the current operation, otherwise 0 after callback.
 */
static int tkui_input_cancel_all(tkui_sdl_input *input,
                                 const tkui_sdl_event *event,
                                 uint64_t revision)
{
    tkui_widget_id ids[4] = { input->captured, input->key_owner, input->hovered, input->focused };
    int index, earlier;
    input->captured = input->key_owner = input->hovered = input->focused = 0;
    input->held_key = 0;
    input->pointer_valid = 0;
    tkui_input_release_capture(input);
    for (index = 0; index < 4; ++index)
    {
        for (earlier = 0; earlier < index && ids[earlier] != ids[index]; ++earlier)
        {
        }
        if (earlier == index && !tkui_input_cancel_node(input, ids[index], 1, event, revision))
        {
            return 0;
        }
    }
    return tkui_input_notify(input, ids[3], TKUI_SDL_INPUT_FOCUS_LOST, event, NULL, revision);
}

/**
 * @brief Applies a change of logical focus; the old callback does not hold the new target.
 * @param input Router protected by dispatch_depth; not NULL.
 * @param id New verified ID or zero to unfocus.
 * @param event The borrowed snapshot is either NULL.
 * @param revision The number of the current transaction.
 * @return 1 for the current operation, otherwise 0 after callback.
 */
static int tkui_input_change_focus(tkui_sdl_input *input,
                                   tkui_widget_id id,
                                   const tkui_sdl_event *event,
                                   uint64_t revision)
{
    tkui_widget_id previous = input->focused;
    tkui_sdl_input_target target;
    void *node;
    if (id == previous)
    {
        return 1;
    }
    input->focused = id;
    if (input->key_owner == previous)
    {
        input->key_owner = 0;
        input->held_key = 0;
    }
    if (input->captured == previous)
    {
        input->captured = 0;
        tkui_input_release_capture(input);
    }
    if (!tkui_input_cancel_node(input, previous, 0, event, revision) ||
        !tkui_input_notify(input, previous, TKUI_SDL_INPUT_FOCUS_LOST, event, NULL, revision))
    {
        return 0;
    }
    node = tkui_input_resolve(input, id, &target);
    if (id && (!tkui_input_usable(input, node, &target) ||
               !tkui_core_focus_allowed(&target.focus, TKUI_CORE_FOCUS_PROGRAMMATIC)))
    {
        input->focused = 0;
        return 1;
    }
    return tkui_input_notify(input, id, TKUI_SDL_INPUT_FOCUS_GAINED, event, NULL, revision);
}

/**
 * @brief Adapts actual geometry to general hit testing without callback.
 * @param node Borrowed tree node; not NULL.
 * @param state Full geometry output is required.
 * @param context tkui_sdl_input connected; not NULL.
 * @return Returns nothing; the tree is not changed.
 */
static void tkui_input_hit_read(const void *node, tkui_core_hit_state *state, void *context)
{
    tkui_sdl_input *input = (tkui_sdl_input *)context;
    tkui_sdl_input_target target;
    memset(&target, 0, sizeof(target));
    input->read((void *)node, &target, input->context);
    *state = target.hit;
    state->alive = state->alive && target.state && !target.state->dead && target.state->id;
}

/**
 * @brief Passes the effective properties of the node to the general Tab selector.
 * @param node Borrowed tree node; not NULL.
 * @param state Required output of focus properties.
 * @param context tkui_sdl_input connected; not NULL.
 * @return Returns nothing; does not call user code.
 */
static void tkui_input_focus_read(const void *node, tkui_core_focus_state *state, void *context)
{
    tkui_sdl_input *input = (tkui_sdl_input *)context;
    tkui_sdl_input_target target;
    memset(&target, 0, sizeof(target));
    input->read((void *)node, &target, input->context);
    *state = target.focus;
    state->alive = state->alive && tkui_input_usable(input, (void *)node, &target);
}

/**
 * @brief Gets the ID of the top target by the window coordinates with independent axis scale.
 * @param input Connected router; not NULL.
 * @param size The actual window and framebuffer sizes; not NULL.
 * @param id Mandatory output; zero if no target.
 * @return 1 for final coordinates and permissible dimensions, otherwise 0.
 */
static int tkui_input_hit(tkui_sdl_input *input, const tkui_sdl_size *size, tkui_widget_id *id)
{
    int32_t x, y;
    void *node;
    tkui_sdl_input_target target;
    *id = 0;
    if (!tkui_core_point_to_pixels(input->pointer_x,
                                   input->pointer_y,
                                   size->width,
                                   size->height,
                                   size->pixel_width,
                                   size->pixel_height,
                                   &x,
                                   &y))
    {
        return 0;
    }
    node = tkui_core_hit_find(&input->tree, input->root, x, y, tkui_input_hit_read, input);
    if (node)
    {
        memset(&target, 0, sizeof(target));
        input->read(node, &target, input->context);
        if (tkui_input_usable(input, node, &target))
        {
            *id = target.state->id;
        }
    }
    return 1;
}

/**
 * @brief Repeats hit testing after a callback that might have moved a window or component.
 * @param input The connected router with the last pointer coordinates; not NULL.
 * @param id Mandatory output; zero if no target or geometry error.
 * @return 1 if window is active and coordinates are allowed, otherwise 0.
 */
static int tkui_input_current_hit(tkui_sdl_input *input, tkui_widget_id *id)
{
    tkui_sdl_size size;
    *id = 0;
    return input->pointer_valid && tkui_sdl_window_size(input->window, &size) == TKUI_SDL_OK &&
           tkui_input_hit(input, &size, id);
}

/**
 * @brief Refreshes the hover by ID, re-resolving the new target after the old one is called back.
 * @param input Router protected by dispatch_depth; not NULL.
 * @param id New ID or zero.
 * @param event The borrowed event is either NULL.
 * @param revision The number of the current transaction.
 * @return 1 for the current operation, otherwise 0 after callback.
 */
static int tkui_input_hover(tkui_sdl_input *input,
                            tkui_widget_id id,
                            const tkui_sdl_event *event,
                            uint64_t revision)
{
    tkui_widget_id previous = input->hovered;
    tkui_sdl_input_target target;
    void *node;
    if (previous == id)
    {
        return 1;
    }
    input->hovered = id;
    if (tkui_input_resolve(input, previous, &target) &&
        (tkui_press_hover(target.state, 0) & TKUI_PRESS_REDRAW) &&
        !tkui_input_notify(input, previous, TKUI_SDL_INPUT_REDRAW, event, NULL, revision))
    {
        return 0;
    }
    node = tkui_input_resolve(input, id, &target);
    if (!tkui_input_usable(input, node, &target))
    {
        input->hovered = 0;
        return 1;
    }
    if (tkui_press_hover(target.state, 1) & TKUI_PRESS_REDRAW)
    {
        tkui_widget_id hit;
        if (!tkui_input_notify(input, id, TKUI_SDL_INPUT_REDRAW, event, NULL, revision))
        {
            return 0;
        }
        node = tkui_input_resolve(input, id, &target);
        if (event && event->type == TKUI_SDL_EVENT_POINTER_MOVE &&
            tkui_input_usable(input, node, &target) && target.pressable &&
            target.click_mode == TKUI_CLICK_HOVER && tkui_input_current_hit(input, &hit) &&
            hit == id)
        {
            /* Geometry and recipient are reread: REDRAW is allowed to change the tree. */
            return tkui_input_notify(input, id, TKUI_SDL_INPUT_ACTIVATE, event, NULL, revision);
        }
    }
    return 1;
}

/**
 * @brief Refreshes the visual pressed of the captured button without undoing its gesture or activation.
 * @param input Connected router under dispatch guard; not NULL.
 * @param event Borrowed snapshot or NULL when changing geometry.
 * @param revision The number of the current transaction.
 * @return 1 for the current operation, otherwise 0 after callback; editor drag is not affected.
 */
static int tkui_input_pointer_pressed(tkui_sdl_input *input,
                                      const tkui_sdl_event *event,
                                      uint64_t revision)
{
    tkui_sdl_input_target target;
    tkui_widget_id hit = 0, id = input->captured;
    void *node = tkui_input_resolve(input, id, &target);
    if (node && target.track_press_inside)
    {
        int inside = tkui_input_usable(input, node, &target) &&
                     tkui_input_current_hit(input, &hit) && hit == id;
        if (target.state->pressed != inside)
        {
            target.state->pressed = inside;
            return tkui_input_notify(input, id, TKUI_SDL_INPUT_REDRAW, event, NULL, revision);
        }
    }
    return tkui_input_current(input, revision);
}

/**
 * @brief Removes obsolete routes, keeping available button or custom capture.
 * @param input Router protected by dispatch_depth; not NULL.
 * @param size The current window size; not NULL.
 * @param event The borrowed event is either NULL.
 * @param revision The number of the current transaction.
 * @return 1 for the current operation, otherwise 0 after callback.
 */
static int tkui_input_refresh(tkui_sdl_input *input,
                              const tkui_sdl_size *size,
                              const tkui_sdl_event *event,
                              uint64_t revision)
{
    tkui_sdl_input_target target;
    void *node = tkui_input_resolve(input, input->captured, &target);
    tkui_widget_id id;
    if (input->captured &&
        (!tkui_input_usable(input, node, &target) || (!target.pressable && !target.custom_capture)))
    {
        id = input->captured;
        input->captured = 0;
        tkui_input_release_capture(input);
        if (!tkui_input_cancel_node(input, id, 1, event, revision))
        {
            return 0;
        }
    }
    node = tkui_input_resolve(input, input->focused, &target);
    if (input->focused && (!tkui_input_usable(input, node, &target) ||
                           !tkui_core_focus_allowed(&target.focus, TKUI_CORE_FOCUS_PROGRAMMATIC)))
    {
        if (!tkui_input_change_focus(input, 0, event, revision))
        {
            return 0;
        }
    }
    node = tkui_input_resolve(input, input->key_owner, &target);
    if (input->key_owner &&
        (input->key_owner != input->focused || !tkui_input_usable(input, node, &target) ||
         !target.pressable || !(target.keys_down & input->held_key) ||
         !(target.keys_up & input->held_key)))
    {
        id = input->key_owner;
        input->key_owner = 0;
        input->held_key = 0;
        if (!tkui_input_cancel_node(input, id, 0, event, revision))
        {
            return 0;
        }
    }
    id = 0;
    if (input->visible && input->pointer_valid)
    {
        (void)tkui_input_hit(input, size, &id);
    }
    if (input->captured && id != input->captured)
    {
        id = 0;
    }
    return tkui_input_hover(input, id, event, revision) &&
           tkui_input_pointer_pressed(input, event, revision);
}

/**
 * @brief Checks the platform context and maintains a common lifetime guard.
 * @param input Connected router; not NULL.
 * @param size Mandatory output of the current sizes.
 * @param revision Required output of new operation number.
 * @return OK with increased dispatch_depth; on error the counter and revision are saved.
 */
static tkui_sdl_status tkui_input_begin(tkui_sdl_input *input,
                                        tkui_sdl_size *size,
                                        uint64_t *revision)
{
    tkui_sdl_status status;
    if (!input || !input->window || !input->root || !input->read || !input->dispatch_depth ||
        *input->dispatch_depth < 0)
    {
        return TKUI_SDL_ARGUMENT;
    }
    if (*input->dispatch_depth == INT_MAX)
    {
        return TKUI_SDL_BUSY;
    }
    status = tkui_sdl_window_size(input->window, size);
    if (status != TKUI_SDL_OK)
    {
        return status;
    }
    ++*input->dispatch_depth;
    *revision = ++input->revision;
    return TKUI_SDL_OK;
}

/**
 * @brief Attaches the new routing state to the live window.
 * @param input A new or disabled repository with no active calls; not NULL.
 * @param window Borrowed SDL window; not NULL.
 * @param root The borrowed tree root that lives until the end of dispatch; not NULL.
 * @param tree Required copyable tree adapter with read.
 * @param read Required state and geometry adapter.
 * @param notify Optional effects handler; NULL allowed.
 * @param context Borrowing data from adapters; NULL validity is set by them.
 * @param dispatch_depth The application's non-negative total counter; not NULL.
 * @return OK or argument/SDL error; if error, input is not changed.
 */
tkui_sdl_status tkui_sdl_input_initialize(tkui_sdl_input *input,
                                          tkui_sdl_window *window,
                                          void *root,
                                          const tkui_core_tree *tree,
                                          tkui_sdl_input_read_fn read,
                                          tkui_sdl_input_notify_fn notify,
                                          void *context,
                                          int *dispatch_depth)
{
    tkui_sdl_size size;
    tkui_sdl_status status;
    int visible, focused;
    if (!input || !root || !tree || !tree->read || !read || !dispatch_depth || *dispatch_depth < 0)
    {
        return TKUI_SDL_ARGUMENT;
    }
    status = tkui_sdl_window_size(window, &size);
    if (status != TKUI_SDL_OK)
    {
        return status;
    }
    if (!tkui_core_tree_alive(tree, root))
    {
        return TKUI_SDL_ARGUMENT;
    }
    status = tkui_sdl_window_input_state(window, &visible, &focused);
    if (status != TKUI_SDL_OK)
    {
        return status;
    }
    memset(input, 0, sizeof(*input));
    input->window = window;
    input->root = root;
    input->tree = *tree;
    input->read = read;
    input->notify = notify;
    input->context = context;
    input->dispatch_depth = dispatch_depth;
    input->visible = visible;
    input->keyboard_active = focused;
    return TKUI_SDL_OK;
}

/**
 * @brief Applies a program focus with effective availability testing.
 * @param input Connected router; not NULL.
 * @param id A non-zero ID of the available host or zero to unfocus.
 * @return OK or ARGUMENT/BUSY/SDL error; guard is reset before return.
 */
tkui_sdl_status tkui_sdl_input_focus(tkui_sdl_input *input, tkui_widget_id id)
{
    tkui_sdl_size size;
    uint64_t revision;
    tkui_sdl_status status = tkui_input_begin(input, &size, &revision);
    if (status == TKUI_SDL_OK)
    {
        tkui_sdl_input_target target;
        void *node = tkui_input_resolve(input, id, &target);
        if (id && (!tkui_input_usable(input, node, &target) ||
                   !tkui_core_focus_allowed(&target.focus, TKUI_CORE_FOCUS_PROGRAMMATIC)))
        {
            status = TKUI_SDL_ARGUMENT;
        }
        else
        {
            (void)tkui_input_change_focus(input, id, NULL, revision);
        }
        --*input->dispatch_depth;
    }
    return status;
}

/**
 * @brief Reconcile logical paths with changed properties and geometry.
 * @param input Connected router; not NULL.
 * @return OK or BUSY/SDL error; does not start assembly of deferred objects.
 */
tkui_sdl_status tkui_sdl_input_refresh(tkui_sdl_input *input)
{
    tkui_sdl_size size;
    uint64_t revision;
    tkui_sdl_status status = tkui_input_begin(input, &size, &revision);
    if (status == TKUI_SDL_OK)
    {
        (void)tkui_input_refresh(input, &size, NULL, revision);
        --*input->dispatch_depth;
    }
    return status;
}

/**
 * @brief Interrupts the gesture of the specified host before changing the activation policy.
 * @param input The connected UI thread router; not NULL.
 * @param id A persistent live host ID; not zero.
 * @return OK or ARGUMENT/BUSY/SDL error; hover/focus are retained, no action.
 */
tkui_sdl_status tkui_sdl_input_cancel_press(tkui_sdl_input *input, tkui_widget_id id)
{
    tkui_sdl_size size;
    uint64_t revision;
    tkui_sdl_status status = tkui_input_begin(input, &size, &revision);
    if (status == TKUI_SDL_OK)
    {
        tkui_sdl_input_target target;
        if (!tkui_input_resolve(input, id, &target))
        {
            status = TKUI_SDL_ARGUMENT;
        }
        else
        {
            if (input->captured == id)
            {
                input->captured = 0;
                tkui_input_release_capture(input);
            }
            if (input->key_owner == id)
            {
                input->key_owner = 0;
                input->held_key = 0;
            }
            (void)tkui_input_cancel_node(input, id, 0, NULL, revision);
        }
        --*input->dispatch_depth;
    }
    return status;
}

/**
 * @brief Cancels both unfinished gestures before switching to the system dialog or another input mode.
 * @param input Connected UI thread router; not NULL, memory is held by the caller.
 * @return OK or ARGUMENT/BUSY/SDL error; hover and focus remain the same without ACTIVATE.
 */
tkui_sdl_status tkui_sdl_input_cancel_gestures(tkui_sdl_input *input)
{
    tkui_sdl_size size;
    uint64_t revision;
    tkui_sdl_status status = tkui_input_begin(input, &size, &revision);
    if (status == TKUI_SDL_OK)
    {
        tkui_widget_id ids[2] = { input->captured, input->key_owner };
        unsigned actions[2] = { 0, 0 };
        int index;
        input->captured = input->key_owner = 0;
        input->held_key = 0;
        for (index = 0; index < 2; ++index)
        {
            tkui_sdl_input_target target;
            if ((index == 0 || ids[index] != ids[0]) &&
                tkui_input_resolve(input, ids[index], &target))
            {
                /* The first callback should already see both fully canceled states. */
                actions[index] = tkui_press_cancel(target.state, 0);
            }
        }
        tkui_input_release_capture(input);
        for (index = 0; index < 2 && tkui_input_current(input, revision); ++index)
        {
            if (actions[index] & TKUI_PRESS_REDRAW)
            {
                (void)tkui_input_notify(
                    input, ids[index], TKUI_SDL_INPUT_REDRAW, NULL, NULL, revision);
            }
        }
        --*input->dispatch_depth;
    }
    return status;
}

/**
 * @brief Disconnects the router without user calls before destroying the window.
 * @param input Initialized router or NULL; memory is saved until exiting dispatch.
 * @return Does not return anything; cancels states and terminates old operations.
 */
void tkui_sdl_input_detach(tkui_sdl_input *input)
{
    tkui_widget_id ids[4];
    tkui_sdl_window *window;
    int index, native_capture;
    if (!input || !input->window)
    {
        return;
    }
    ids[0] = input->focused;
    ids[1] = input->hovered;
    ids[2] = input->captured;
    ids[3] = input->key_owner;
    window = input->window;
    native_capture = input->native_capture;
    ++input->revision;
    input->window = NULL;
    input->focused = input->hovered = input->captured = input->key_owner = 0;
    input->held_key = 0;
    input->pointer_valid = 0;
    input->native_capture = 0;
    if (native_capture)
    {
        /* Do not uncapture another window, obtained after the automatic loss of ours. */
        (void)tkui_sdl_window_capture_pointer(window, 0);
    }
    for (index = 0; index < 4; ++index)
    {
        tkui_sdl_input_target target;
        if (tkui_input_resolve(input, ids[index], &target))
        {
            (void)tkui_press_cancel(target.state, 1);
        }
    }
    input->root = NULL;
}

/**
 * @brief Apply redraw/activate to the general automaton, without holding the node after callback.
 * @param input Router protected by dispatch_depth; not NULL.
 * @param id Permanent recipient number.
 * @param actions The TKUI_PRESS_* mask.
 * @param event Borrowed SDL snapshot; not NULL.
 * @param revision The number of the current transaction.
 * @return Returns nothing; the nested operation interrupts the remaining effects.
 */
static void tkui_input_actions(tkui_sdl_input *input,
                               tkui_widget_id id,
                               unsigned actions,
                               const tkui_sdl_event *event,
                               uint64_t revision)
{
    tkui_sdl_input_target target;
    void *node;
    tkui_widget_id hit;
    if ((actions & TKUI_PRESS_REDRAW) &&
        !tkui_input_notify(input, id, TKUI_SDL_INPUT_REDRAW, event, NULL, revision))
    {
        return;
    }
    node = tkui_input_resolve(input, id, &target);
    if ((actions & TKUI_PRESS_ACTIVATE) && tkui_input_usable(input, node, &target) &&
        target.pressable)
    {
        int down =
            event->type == TKUI_SDL_EVENT_POINTER_DOWN || event->type == TKUI_SDL_EVENT_KEY_DOWN;
        if (target.click_mode != (down ? TKUI_CLICK_PRESS : TKUI_CLICK_RELEASE))
        {
            return;
        }
        /* REDRAW can also move the recipient: the previous geometry cannot be activated. */
        if ((event->type == TKUI_SDL_EVENT_POINTER_UP ||
             event->type == TKUI_SDL_EVENT_POINTER_DOWN) &&
            (!tkui_input_current_hit(input, &hit) || hit != id))
        {
            return;
        }
        (void)tkui_input_notify(input, id, TKUI_SDL_INPUT_ACTIVATE, event, NULL, revision);
    }
}

/**
 * @brief Handles pointer event after calculating coordinates and hover.
 * @param input Router protected by dispatch_depth; not NULL.
 * @param event Borrowed MOVE/DOWN/UP/WHEEL event; not NULL.
 * @param hit A permanent top-level target ID or zero.
 * @param revision The number of the current transaction.
 * @return Returns nothing; a consumed release cancels the gesture without action.
 */
static void tkui_input_pointer(tkui_sdl_input *input,
                               const tkui_sdl_event *event,
                               tkui_widget_id hit,
                               uint64_t revision)
{
    tkui_widget_id id = input->captured ? input->captured : hit;
    tkui_sdl_input_target target;
    void *node;
    int consumed;
    unsigned actions;
    if (!tkui_input_notify(input, id, TKUI_SDL_INPUT_EVENT, event, &consumed, revision))
    {
        return;
    }
    /* The RAW callback could change the overlay or position of the node without changing the ID itself. */
    (void)tkui_input_current_hit(input, &hit);
    node = tkui_input_resolve(input, id, &target);
    if (event->type == TKUI_SDL_EVENT_POINTER_UP && event->button == TKUI_SDL_BUTTON_LEFT &&
        input->captured)
    {
        input->captured = 0;
        tkui_input_release_capture(input);
        if (node)
        {
            actions = tkui_press_pointer_up(
                target.state, !consumed && tkui_input_usable(input, node, &target), hit == id, 1);
            tkui_input_actions(input, id, actions, event, revision);
        }
        return;
    }
    if (consumed || event->type != TKUI_SDL_EVENT_POINTER_DOWN ||
        event->button != TKUI_SDL_BUTTON_LEFT || input->captured ||
        !tkui_input_usable(input, node, &target) || hit != id ||
        target.click_mode == TKUI_CLICK_HOVER)
    {
        return;
    }
    if (input->key_owner)
    {
        tkui_widget_id key_owner = input->key_owner;
        input->key_owner = 0;
        input->held_key = 0;
        if (!tkui_input_cancel_node(input, key_owner, 0, event, revision))
        {
            return;
        }
    }
    node = tkui_input_resolve(input, id, &target);
    if (!tkui_input_usable(input, node, &target))
    {
        return;
    }
    if (tkui_core_focus_allowed(&target.focus, TKUI_CORE_FOCUS_POINTER) &&
        !tkui_input_change_focus(input, id, event, revision))
    {
        return;
    }
    node = tkui_input_resolve(input, id, &target);
    if (!tkui_input_usable(input, node, &target) || !target.pressable ||
        !tkui_input_current_hit(input, &hit) || hit != id)
    {
        return;
    }
    actions = tkui_press_pointer_down(target.state, 1);
    if ((actions & TKUI_PRESS_HANDLED) && target.click_mode == TKUI_CLICK_PRESS)
    {
        actions |= TKUI_PRESS_ACTIVATE;
    }
    input->captured = id;
    input->native_capture = tkui_sdl_window_capture_pointer(input->window, 1) == TKUI_SDL_OK;
    tkui_input_actions(input, id, actions, event, revision);
}

/**
 * @brief Routes keys/UTF-8 to the current focus, separating the keyboard gesture from the mouse.
 * @param input Router protected by dispatch_depth; not NULL.
 * @param event Borrowed KEY/TEXT/COMPOSITION event; not NULL.
 * @param revision The number of the current transaction.
 * @return Returns nothing; a foreign keyup does not trigger a pending keystroke.
 */
static void tkui_input_keyboard(tkui_sdl_input *input,
                                const tkui_sdl_event *event,
                                uint64_t revision)
{
    tkui_widget_id id = input->focused;
    tkui_sdl_input_target target;
    void *node;
    int consumed;
    unsigned key, actions;
    if (!tkui_input_notify(input, id, TKUI_SDL_INPUT_EVENT, event, &consumed, revision))
    {
        return;
    }
    if (!consumed && event->type == TKUI_SDL_EVENT_KEY_DOWN && event->key == TKUI_SDL_KEY_TAB &&
        !(event->modifiers & (TKUI_SDL_MOD_CONTROL | TKUI_SDL_MOD_ALT | TKUI_SDL_MOD_SUPER)))
    {
        tkui_sdl_input_target focused_target;
        void *focused = tkui_input_resolve(input, id, &focused_target);
        node = tkui_core_focus_next(&input->tree,
                                    input->root,
                                    focused,
                                    (event->modifiers & TKUI_SDL_MOD_SHIFT) != 0,
                                    tkui_input_focus_read,
                                    input);
        if (node)
        {
            memset(&target, 0, sizeof(target));
            input->read(node, &target, input->context);
            (void)tkui_input_change_focus(input, target.state->id, event, revision);
        }
        return;
    }
    key = event->key == ' '                  ? TKUI_PRESS_KEY_SPACE
          : event->key == TKUI_SDL_KEY_ENTER ? TKUI_PRESS_KEY_ENTER
                                             : 0;
    if (!key || (event->type != TKUI_SDL_EVENT_KEY_DOWN && event->type != TKUI_SDL_EVENT_KEY_UP))
    {
        return;
    }
    node = tkui_input_resolve(input, id, &target);
    if (event->type == TKUI_SDL_EVENT_KEY_UP && input->key_owner == id && input->held_key == key)
    {
        input->key_owner = 0;
        input->held_key = 0;
        if (node)
        {
            actions = tkui_press_key(target.state,
                                     key,
                                     0,
                                     !consumed && tkui_input_usable(input, node, &target) &&
                                         target.pressable,
                                     target.keys_up);
            if (!(actions & TKUI_PRESS_HANDLED))
            {
                actions = tkui_press_cancel(target.state, 0);
            }
            tkui_input_actions(input, id, actions, event, revision);
        }
    }
    else if (!consumed && event->type == TKUI_SDL_EVENT_KEY_DOWN && !input->captured &&
             (!input->held_key || (input->held_key == key && input->key_owner == id)) &&
             tkui_input_usable(input, node, &target) && target.pressable &&
             target.click_mode != TKUI_CLICK_HOVER)
    {
        int starting = !input->held_key;
        actions = tkui_press_key(target.state, key, 1, 1, target.keys_down);
        if (actions & TKUI_PRESS_HANDLED)
        {
            input->key_owner = id;
            input->held_key = key;
            if (starting && target.click_mode == TKUI_CLICK_PRESS)
            {
                actions |= TKUI_PRESS_ACTIVATE;
            }
        }
        tkui_input_actions(input, id, actions, event, revision);
    }
}

/**
 * @brief Handles the SDL event, holding the model until all nested callbacks are completed.
 * @param input Connected router; not NULL.
 * @param event Borrowed SDL unchangeable snapshot; not NULL.
 * @return OK or ARGUMENT/BUSY/SDL error; guard balanced even after detach from callback.
 */
tkui_sdl_status tkui_sdl_input_handle(tkui_sdl_input *input, const tkui_sdl_event *event)
{
    tkui_sdl_size size;
    uint64_t revision;
    tkui_sdl_status status;
    tkui_widget_id hit = 0;
    int *depth;
    if (!input || !event)
    {
        return TKUI_SDL_ARGUMENT;
    }
    if (event->window != input->window && event->type != TKUI_SDL_EVENT_QUIT)
    {
        return TKUI_SDL_OK;
    }
    status = tkui_input_begin(input, &size, &revision);
    if (status != TKUI_SDL_OK)
    {
        return status;
    }
    depth = input->dispatch_depth;
    if (event->type == TKUI_SDL_EVENT_HIDDEN || event->type == TKUI_SDL_EVENT_FOCUS_LOST ||
        event->type == TKUI_SDL_EVENT_QUIT)
    {
        input->keyboard_active = 0;
        if (event->type == TKUI_SDL_EVENT_HIDDEN)
        {
            input->visible = 0;
        }
        (void)tkui_input_cancel_all(input, event, revision);
    }
    else if (event->type == TKUI_SDL_EVENT_SHOWN)
    {
        input->visible = 1;
    }
    else if (event->type == TKUI_SDL_EVENT_FOCUS_GAINED)
    {
        input->keyboard_active = 1;
    }
    else if (event->type == TKUI_SDL_EVENT_POINTER_LEAVE)
    {
        input->pointer_valid = 0;
        if (input->captured && !input->native_capture)
        {
            tkui_widget_id captured = input->captured;
            input->captured = 0;
            if (!tkui_input_cancel_node(input, captured, 1, event, revision))
            {
                --*depth;
                return TKUI_SDL_OK;
            }
        }
        (void)tkui_input_hover(input, 0, event, revision);
        if (tkui_input_current(input, revision))
        {
            (void)tkui_input_pointer_pressed(input, event, revision);
        }
    }
    else if (input->visible)
    {
        int pointer = event->type == TKUI_SDL_EVENT_POINTER_MOVE ||
                      event->type == TKUI_SDL_EVENT_POINTER_DOWN ||
                      event->type == TKUI_SDL_EVENT_POINTER_UP ||
                      event->type == TKUI_SDL_EVENT_WHEEL;
        if (pointer)
        {
            input->pointer_x = event->x;
            input->pointer_y = event->y;
            input->pointer_valid = 1;
            if (!tkui_input_hit(input, &size, &hit))
            {
                (void)tkui_input_cancel_all(input, event, revision);
                --*depth;
                return TKUI_SDL_ARGUMENT;
            }
        }
        if (event->type != TKUI_SDL_EVENT_POINTER_ENTER &&
            tkui_input_refresh(input, &size, event, revision))
        {
            if (pointer)
            {
                /* Hover REDRAW can change the top target; RAW will get the current hit. */
                (void)tkui_input_current_hit(input, &hit);
                if ((event->type != TKUI_SDL_EVENT_POINTER_DOWN &&
                     event->type != TKUI_SDL_EVENT_POINTER_UP) ||
                    event->button)
                {
                    tkui_input_pointer(input, event, hit, revision);
                }
            }
            else if (input->keyboard_active &&
                     (event->type == TKUI_SDL_EVENT_KEY_DOWN ||
                      event->type == TKUI_SDL_EVENT_KEY_UP || event->type == TKUI_SDL_EVENT_TEXT ||
                      event->type == TKUI_SDL_EVENT_COMPOSITION))
            {
                tkui_input_keyboard(input, event, revision);
            }
        }
    }
    --*depth;
    return TKUI_SDL_OK;
}
