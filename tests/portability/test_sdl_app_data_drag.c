/** @file test_sdl_app_data_drag.c @brief In-window SDL data transfer, snapshots and callbacks. */
#define SDL_MAIN_HANDLED
#include "../../src/core/tkui_hit.h"
#include "../../src/platform/tkui_sdl_app_data_drag_internal.h"
#include "../../src/platform/tkui_sdl_app_list_internal.h"
#include "../../src/platform/tkui_sdl_app_tree_internal.h"
#include "../tkui_test_hooks.h"
#include <tactik/tkui_utf8.h>
#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>
#include <float.h>
#include <stdio.h>
#include <string.h>
#include <wchar.h>
#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

/** @brief The number of violations independent of NDEBUG. */
static int failures;

/** @brief The action of the custom callback after saving the independent payload. */
enum
{
    ACTION_NONE,
    ACTION_DISABLE_SOURCE,
    ACTION_HIDE_SOURCE,
    ACTION_DISABLE_TARGET,
    ACTION_HIDE_TARGET,
    ACTION_REMOVE_PAGE,
    ACTION_CLOSE_WINDOW,
    ACTION_CLOSE_TARGET_WINDOW,
    ACTION_QUIT_RUN
};

/** @brief Expectations live on the stack until the window is destroyed and the last deferred callback. */
typedef struct drag_scene
{
    tkui_app *app;
    tkui_window *window;
    tkui_window *receiver_window; /**< Separate recipient owner in inter-window router checks. */
    tkui_widget *source, *target, *drop_parent, *tabs;
    tkui_widget_id source_id, target_id;
    tkui_widget_kind kind;
    int indices[8], count, primary, pressed;
    tkui_list_view_item_id ids[8];
    const char *texts[8];
    int events[6], order[32], order_count, cancelled;
    int ordinary_activated;   /**< The normal string ACTIVATE should not follow the drag DROP. */
    int drag_x[6], drag_y[6]; /**< The last local physical coordinates of each drag event. */
    int reject_start, reject_enter, cancel_enter, reject_drop;
    int action, action_fired, nested_up, mutate_change, external_action, external_fired;
    int quit_repeat, quit_repeated;
    tkui_event_type trigger;
    int classic;
    char external_text[64]; /**< Reusable external source buffer, not owned by the library. */
} drag_scene;

/**
 * @brief Considers a line number violation and an SDL error.
 * @param valid Nonzero on success.
 * @param expression Borrowing string of the checked expression; not NULL, not saved.
 * @param line Source line number.
 * @return No return value. Increments failures if the assertion fails.
 */
static void check(int valid, const char *expression, int line)
{
    if (!valid)
    {
        fprintf(stderr, "SDL data drag %d: %s: %s\n", line, expression, SDL_GetError());
        ++failures;
    }
}

/** @brief Checks the expression once, including Release. */
#define CHECK(value) check(!!(value), #value, __LINE__)

/**
 * @brief Deliver the production drag handler and then the unabsorbed event to the regular router.
 * @param scene Live UI thread scene, not NULL; window can be closed by callback.
 * @param event Borrowed snapshot owner, not NULL; not saved after return.
 * @return Production status of processing; lifetime/SDK guards repeat the application path.
 */
static tkui_status route(drag_scene *scene, const tkui_sdl_event *event)
{
    tkui_app *app = scene->app;
    tkui_sdl_app_sdk_guard guard;
    tkui_status status;
    int handled = 0;
    tkui_sdl_app_dispatch_begin(app);
    status = tkui_sdl_app_data_drag_event(app, event, &handled);
    if (status == TKUI_OK && !handled && !scene->window->state.dead)
    {
        guard = tkui_sdl_app_sdk_enter(app);
        scene->window->input_status = TKUI_OK;
        status = tkui_sdl_input_handle(&scene->window->input, event) == TKUI_SDL_OK
                     ? scene->window->input_status
                     : TKUI_ERROR_PLATFORM;
        tkui_sdl_app_sdk_leave(app, guard);
    }
    return tkui_sdl_app_dispatch_end(app, status);
}

/**
 * @brief Returns a pointer in the physical coordinates of the same top window.
 * @param scene Live scene, not NULL; callback can remove source/window.
 * @param type DOWN/MOVE/UP/LEAVE or other type to check for cancellation.
 * @param x The physical coordinate of the owner on the horizontal.
 * @param y The physical coordinate of the owner on the vertical.
 * @param modifiers Shared bits Shift/Control/Alt or zero.
 * @return Routing status; global coordinates and window transfer are not used.
 */
static tkui_status pointer(
    drag_scene *scene, tkui_sdl_event_type type, int x, int y, unsigned modifiers)
{
    tkui_sdl_event event = { 0 };
    event.window = scene->window->native;
    event.type = type;
    event.button = TKUI_SDL_BUTTON_LEFT;
    event.buttons = type == TKUI_SDL_EVENT_POINTER_UP ? 0 : TKUI_SDL_BUTTON_LEFT;
    event.modifiers = modifiers;
    event.x = (float)((double)x * scene->window->size.width / scene->window->size.pixel_width);
    event.y = (float)((double)y * scene->window->size.height / scene->window->size.pixel_height);
    return route(scene, &event);
}

/**
 * @brief Performs the callback action exactly once and takes into account the order of drag events.
 * @param scene A live scene with independent expectations, not NULL.
 * @param type One of six TKUI_DATA_* events.
 * @param x The local physical coordinate of the current receiver in the horizontal.
 * @param y The local physical vertical coordinate of the current receiver.
 * @return Returns nothing; the action may logically delete the source or owner.
 */
static void record(drag_scene *scene, tkui_event_type type, int x, int y)
{
    int slot = type - TKUI_DATA_DRAG_STARTING;
    CHECK(slot >= 0 && slot < 6);
    if (slot >= 0 && slot < 6)
    {
        ++scene->events[slot];
        scene->drag_x[slot] = x;
        scene->drag_y[slot] = y;
    }
    if (scene->order_count < 32)
    {
        scene->order[scene->order_count++] = type;
    }
    if (!scene->action_fired && scene->action && type == scene->trigger)
    {
        scene->action_fired = 1;
        if (scene->action == ACTION_DISABLE_SOURCE)
        {
            tkui_set_enabled(scene->source, 0);
        }
        else if (scene->action == ACTION_HIDE_SOURCE)
        {
            tkui_set_visible(scene->source, 0);
        }
        else if (scene->action == ACTION_DISABLE_TARGET)
        {
            CHECK(tkui_set_drop_enabled(scene->target, 0) == TKUI_OK);
        }
        else if (scene->action == ACTION_HIDE_TARGET)
        {
            tkui_set_visible(scene->target, 0);
        }
        else if (scene->action == ACTION_REMOVE_PAGE)
        {
            CHECK(tkui_tab_view_remove_item(scene->tabs, 0) == TKUI_OK);
        }
        else if (scene->action == ACTION_CLOSE_WINDOW)
        {
            tkui_window_destroy(scene->window);
        }
        else if (scene->action == ACTION_CLOSE_TARGET_WINDOW)
        {
            tkui_window_destroy(scene->receiver_window);
        }
        else if (scene->action == ACTION_QUIT_RUN)
        {
            tkui_app_quit(scene->app, 17);
            CHECK(!scene->app->data_drag.payload && !scene->app->data_drag.source_id);
            CHECK(!scene->window->input.captured);
        }
    }
    if (type == TKUI_DATA_DRAG_COMPLETED && scene->quit_repeat)
    {
        scene->quit_repeat = 0;
        scene->quit_repeated = 1;
        CHECK(!scene->app->data_drag.payload && !scene->app->data_drag.source_id);
        CHECK(!scene->window->input.captured);
        /* A repeat request from the embedded COMPLETED determines the final exit policy. */
        tkui_app_quit(scene->app, 29);
    }
    if (type == TKUI_DATA_DROP && scene->nested_up)
    {
        scene->nested_up = 0;
        CHECK(pointer(scene, TKUI_SDL_EVENT_POINTER_UP, 300, 50, 0) == TKUI_OK);
    }
}

/**
 * @brief Checks common source/receiver metadata independently of the text ABI.
 * @param scene Live scene, not NULL.
 * @param type The TKUI_DATA_* type.
 * @param source The borrowed recipient address of the current event, not NULL.
 * @param source_id The persistent ID of the source component from the payload.
 * @param item_id The permanent ID of the pressed outer string or zero.
 * @param index Source string/host ID for START/COMPLETED; recipient Label has -1.
 * @param count The number of fixed items in the package.
 * @return Does not return anything; does not invoke user actions.
 */
static void metadata(drag_scene *scene,
                     tkui_event_type type,
                     tkui_widget *source,
                     tkui_widget_id source_id,
                     tkui_list_view_item_id item_id,
                     int index,
                     int count)
{
    CHECK(source_id == scene->source_id && count == scene->count);
    CHECK(item_id == scene->ids[scene->primary]);
    if (type == TKUI_DATA_DRAG_STARTING || type == TKUI_DATA_DRAG_COMPLETED)
    {
        CHECK(source->state.id == scene->source_id && index == scene->pressed);
    }
    else
    {
        CHECK(source->state.id == scene->target_id && index == -1);
    }
}

/**
 * @brief Checks UTF-8 packet, handled/cancel handling, and retention of strings after deletion.
 * @param event Borrowed independent snapshot before return, not NULL.
 * @param context Borrowed drag_scene before app removal is not NULL.
 * @return Returns nothing; the model change from CHANGE occurs after the old text is captured.
 */
static void receive_utf8(tkui_event_utf8 *event, void *context)
{
    drag_scene *scene = (drag_scene *)context;
    int index;
    if (event->type == TKUI_ACTIVATE)
    {
        ++scene->ordinary_activated;
    }
    if (event->type == TKUI_CHANGE && scene->mutate_change)
    {
        scene->mutate_change = 0;
        CHECK(tkui_list_view_set_item_text_utf8(scene->source, 0, 0, "Changed model") == TKUI_OK);
        return;
    }
    if (event->type < TKUI_DATA_DRAG_STARTING || event->type > TKUI_DATA_DRAG_COMPLETED)
    {
        return;
    }
    metadata(scene,
             event->type,
             event->source,
             event->drag_source_id,
             event->item_id,
             event->index,
             event->drag_item_count);
    CHECK(event->drag_items && event->text == event->drag_items[scene->primary].text);
    if (!event->drag_items || event->drag_item_count != scene->count)
    {
        return;
    }
    for (index = 0; index < scene->count; ++index)
    {
        CHECK(event->drag_items[index].index == scene->indices[index]);
        CHECK(event->drag_items[index].item_id == scene->ids[index]);
        CHECK(!strcmp(event->drag_items[index].text, scene->texts[index]));
    }
    if (event->type == TKUI_DATA_DRAG_STARTING)
    {
        event->cancel = scene->reject_start;
    }
    else if (event->type == TKUI_DATA_DRAG_ENTER || event->type == TKUI_DATA_DRAG_OVER)
    {
        event->handled = !scene->reject_enter;
        event->cancel = scene->cancel_enter;
    }
    else if (event->type == TKUI_DATA_DROP)
    {
        event->handled = !scene->reject_drop;
    }
    else if (event->type == TKUI_DATA_DRAG_COMPLETED)
    {
        scene->cancelled = event->cancel;
    }
    record(scene, event->type, event->drag_x, event->drag_y);
    /* Even cancel/remove from a callback does not release the current immutable packet. */
    for (index = 0; index < scene->count; ++index)
    {
        CHECK(!strcmp(event->drag_items[index].text, scene->texts[index]));
    }
}

/**
 * @brief Checks the same unchangeable packet through a direct classic callback without adapter allocations.
 * @param event Borrowing classic snapshot before returning, not NULL.
 * @param context Borrowed drag_scene before app removal is not NULL.
 * @return Returns nothing; wchar_t is checked by the default portable Unicode converter.
 */
static void receive_classic(tkui_event *event, void *context)
{
    drag_scene *scene = (drag_scene *)context;
    wchar_t expected[128];
    int index;
    if (event->type == TKUI_ACTIVATE)
    {
        ++scene->ordinary_activated;
    }
    if (event->type < TKUI_DATA_DRAG_STARTING || event->type > TKUI_DATA_DRAG_COMPLETED)
    {
        return;
    }
    metadata(scene,
             event->type,
             event->source,
             event->drag_source_id,
             event->item_id,
             event->index,
             event->drag_item_count);
    CHECK(event->drag_items && event->text == event->drag_items[scene->primary].text);
    if (!event->drag_items || event->drag_item_count != scene->count)
    {
        return;
    }
    for (index = 0; index < scene->count; ++index)
    {
        CHECK(tkui_utf8_to_wide(scene->texts[index], expected, 128));
        CHECK(!wcscmp(event->drag_items[index].text, expected));
        CHECK(event->drag_items[index].index == scene->indices[index]);
        CHECK(event->drag_items[index].item_id == scene->ids[index]);
    }
    if (event->type == TKUI_DATA_DRAG_STARTING)
    {
        event->cancel = scene->reject_start;
    }
    else if (event->type == TKUI_DATA_DRAG_ENTER || event->type == TKUI_DATA_DRAG_OVER)
    {
        event->handled = !scene->reject_enter;
        event->cancel = scene->cancel_enter;
    }
    else if (event->type == TKUI_DATA_DROP)
    {
        event->handled = !scene->reject_drop;
    }
    else if (event->type == TKUI_DATA_DRAG_COMPLETED)
    {
        scene->cancelled = event->cancel;
    }
    record(scene, event->type, event->drag_x, event->drag_y);
    CHECK(tkui_utf8_to_wide(scene->texts[scene->primary], expected, 128));
    CHECK(!wcscmp(event->text, expected));
}

/**
 * @brief Specifies a small explicit geometry before the pointer script starts.
 * @param node A live component of the UI thread, not NULL.
 * @param width The width of DIP or TKUI_FILL.
 * @param height The height of DIP or TKUI_FILL.
 * @param padding Internal DIP indentation 0..1024.
 * @return Returns nothing; the public layout error is taken into account by the test.
 */
static void size_node(tkui_widget *node, int width, int height, int padding)
{
    tkui_layout layout = tkui_layout_default();
    layout.width = width;
    layout.height = height;
    layout.padding = padding;
    layout.gap = 8;
    CHECK(tkui_set_layout(node, &layout) == TKUI_OK);
}

/**
 * @brief Creates two adjacent domains of the same owner: the source and the passive Label-recipient.
 * @param scene Mandatory exit of handles/waiting before window destruction.
 * @param app A non-null, live application on its UI thread.
 * @param kind LIST_BOX, LIST_VIEW or TREE_VIEW.
 * @param classic A non-zero value is assigned to classic callback, otherwise UTF-8.
 * @param tabbed A non-zero value places the source in the deleted TabViewItem.
 * @return One on creation, zero on failure; partial window releases caller through destroy.
 */
static int create_scene(
    drag_scene *scene, tkui_app *app, tkui_widget_kind kind, int classic, int tabbed)
{
    tkui_widget *row, *left, *parent;
    int index;
    static const char *texts[] = { "Alpha Йу", "Beta", "Gamma" };
    memset(scene, 0, sizeof(*scene));
    scene->app = app;
    scene->kind = kind;
    scene->classic = classic;
    scene->count = 1;
    scene->texts[0] = texts[0];
    scene->window = tkui_window_create_utf8(app, "Same-window data drag", 640, 300);
    CHECK(scene->window);
    if (!scene->window)
    {
        return 0;
    }
    row = tkui_row_layout(scene->window);
    size_node(row, TKUI_FILL, TKUI_FILL, 8);
    left = tkui_column_layout(row);
    size_node(left, 220, 240, 0);
    parent = left;
    if (tabbed)
    {
        scene->tabs = tkui_tab_view(left);
        size_node(scene->tabs, TKUI_FILL, TKUI_FILL, 0);
        parent = tkui_tab_view_add_item_utf8(scene->tabs, "Source page");
    }
    scene->source = kind == TKUI_TREE_VIEW   ? tkui_tree_view(parent)
                    : kind == TKUI_LIST_VIEW ? tkui_list_view(parent)
                                             : tkui_list_box(parent);
    scene->drop_parent = tkui_column_layout(row);
    size_node(scene->drop_parent, 220, 220, 12);
    scene->target = tkui_label_utf8(scene->drop_parent, "Passive drop receiver");
    CHECK(scene->source && scene->target);
    if (!scene->source || !scene->target)
    {
        return 0;
    }
    size_node(scene->source, TKUI_FILL, 180, 0);
    size_node(scene->target, TKUI_FILL, 100, 0);
    CHECK(!scene->source->state.drag_enabled && !scene->source->state.drop_enabled &&
          !scene->source->state.drag_selection_enabled);
    for (index = 0; index < 3; ++index)
    {
        if (kind == TKUI_TREE_VIEW)
        {
            CHECK(tkui_tree_view_add_item_utf8(scene->source, -1, texts[index], NULL) == index);
        }
        else
        {
            CHECK(tkui_list_view_add_item_utf8(scene->source, texts[index], NULL) == TKUI_OK);
        }
    }
    if (kind == TKUI_TREE_VIEW)
    {
        CHECK(tkui_tree_view_set_current_item(scene->source, 0) == TKUI_OK);
    }
    else
    {
        CHECK(tkui_list_view_set_current_index(scene->source, 0) == TKUI_OK);
    }
    scene->source_id = tkui_get_id(scene->source);
    scene->target_id = tkui_get_id(scene->target);
    if (classic)
    {
        CHECK(tkui_on_event(scene->source, receive_classic, scene, NULL) == TKUI_OK);
        CHECK(tkui_on_event(scene->target, receive_classic, scene, NULL) == TKUI_OK);
    }
    else
    {
        CHECK(tkui_on_event_utf8(scene->source, receive_utf8, scene, NULL) == TKUI_OK);
        CHECK(tkui_on_event_utf8(scene->target, receive_utf8, scene, NULL) == TKUI_OK);
    }
    CHECK(tkui_set_drag_enabled(scene->source, 1) == TKUI_OK);
    CHECK(tkui_set_drop_enabled(scene->target, 1) == TKUI_OK);
    tkui_window_show(scene->window);
    scene->window->input.visible = scene->window->input.keyboard_active = 1;
    tkui_focus(scene->source);
    return 1;
}

/**
 * @brief Finds the actual visible source string, excluding headers, arrows, and flags.
 * @param scene A live scene with invariant geometry, not NULL.
 * @param item The source string index or the permanent ID of the visible node.
 * @param x Required output of the physical coordinate owner.
 * @param y Required independent output of physical coordinate owner.
 * @return Returns nothing; uses the predefined geometry, does not duplicate the drawing.
 */
static void source_point(drag_scene *scene, int item, int *x, int *y)
{
    if (scene->kind == TKUI_TREE_VIEW)
    {
        tkui_core_rect rect = { 0 };
        CHECK(tkui_sdl_tree_view_text_rect(scene->source->tree->view, item, &rect) == TKUI_OK);
        *x = rect.left + (rect.right - rect.left) / 2;
        *y = rect.top + (rect.bottom - rect.top) / 2;
    }
    else
    {
        tkui_pixel_rect rect = { 0 };
        CHECK(tkui_list_view_get_item_rect(scene->source, item, &rect) == TKUI_OK);
        CHECK(rect.width > 0 && rect.height > 0);
        *x = scene->source->state.layout_bounds.left + rect.x + rect.width / 2;
        *y = scene->source->state.layout_bounds.top + rect.y + rect.height / 2;
    }
}

/**
 * @brief Passes the pointer to the center of the passive receiver without changing its public model.
 * @param scene Live UI thread scene, not NULL.
 * @param type MOVE or UP.
 * @return The status of semantic routing within the same owner.
 */
static tkui_status target_pointer(drag_scene *scene, tkui_sdl_event_type type)
{
    tkui_core_rect rect = scene->target->state.layout_bounds;
    return pointer(scene,
                   type,
                   rect.left + (rect.right - rect.left) / 2,
                   rect.top + (rect.bottom - rect.top) / 2,
                   0);
}

/**
 * @brief Presses the source string before moving and checking the backend threshold.
 * @param scene Live scene, not NULL.
 * @param item The visible string or host ID.
 * @param modifiers Common Ctrl/Shift or zero.
 * @return Processing status Down; the pressed field of expectations is locked before the user callback.
 */
static tkui_status begin(drag_scene *scene, int item, unsigned modifiers)
{
    int x, y;
    scene->pressed = item;
    source_point(scene, item, &x, &y);
    return pointer(scene, TKUI_SDL_EVENT_POINTER_DOWN, x, y, modifiers);
}

/**
 * @brief Closes the form, keeping the option to delete the already closed callback window.
 * @param scene A live record of the UI thread, not NULL; the app exists until returned.
 * @return Returns nothing; the data session and the logical capture should not remain active.
 */
static void destroy_scene(drag_scene *scene)
{
    if (scene->window && !scene->window->state.dead)
    {
        tkui_window_destroy(scene->window);
    }
    CHECK(!scene->app->data_drag.source_id && !scene->app->data_drag.payload);
}

/**
 * @brief Reconciliates targets after semantic input and checks the completion of regular fades without drag timer.
 * @param scene A live scene without removing callbacks is not NULL; animations remain enabled.
 * @return Returns nothing; with deadline in excess, it prints the active channels and session status.
 */
static void check_idle(drag_scene *scene)
{
    uint64_t now = tkui_sdl_ticks();
    uint64_t deadline = UINT64_MAX;
    /* The actual runner runs the changed targets in prepare immediately after processing the input. */
    CHECK(tkui_sdl_app_motion_frame(scene->window, now, NULL) == TKUI_OK);
    CHECK(tkui_sdl_app_motion_frame(scene->window, now + 1000, &deadline) == TKUI_OK);
    if (deadline != UINT64_MAX)
    {
        tkui_widget *node;
        fprintf(stderr,
                "SDL drag idle deadline=%llu now=%llu active=%d source=%llu capture=%llu\n",
                (unsigned long long)deadline,
                (unsigned long long)(now + 1000),
                scene->app->data_drag.active,
                (unsigned long long)scene->app->data_drag.source_id,
                (unsigned long long)scene->window->input.captured);
        for (node = scene->window; node;
             node = (tkui_widget *)tkui_core_tree_next(&tkui_sdl_app_tree, node, scene->window))
        {
            int list_active = node->list && node->list->motion_active;
            int tree_active = node->tree && node->tree->motion_active;
            if (list_active || tree_active || node->state.hover_motion.duration ||
                node->state.press_motion.duration || node->state.toggle_motion.duration)
            {
                fprintf(stderr,
                        "SDL drag idle node=%llu kind=%d list=%d tree=%d hover=%d/%u "
                        "press=%d/%u toggle=%u\n",
                        (unsigned long long)node->state.id,
                        (int)node->state.kind,
                        list_active,
                        tree_active,
                        node->state.hover,
                        (unsigned)node->state.hover_motion.duration,
                        node->state.pressed,
                        (unsigned)node->state.press_motion.duration,
                        (unsigned)node->state.toggle_motion.duration);
            }
        }
    }
    CHECK(deadline == UINT64_MAX);
}

/**
 * @brief Tests three sources, hover/capture and both ABIs without ready transition allocations.
 * @param app A non-null, live application on its UI thread.
 * @return Returns nothing; noalloc refers to the ready payload and callbacks without UI mutation.
 */
static void transfer_cases(tkui_app *app)
{
    tkui_widget_kind kinds[] = { TKUI_LIST_BOX, TKUI_LIST_VIEW, TKUI_TREE_VIEW };
    int kind, classic;
    for (kind = 0; kind < 3; ++kind)
    {
        for (classic = 0; classic < 2; ++classic)
        {
            drag_scene scene;
            size_t live;
            tkui_sdl_event move = { 0 };
            tkui_core_rect target;
            int source_x, source_y;
            int32_t expected_x = 0, expected_y = 0, actual_x = 0, actual_y = 0;
            if (!create_scene(&scene, app, kinds[kind], classic, 0))
            {
                destroy_scene(&scene);
                continue;
            }
            source_point(&scene, 0, &source_x, &source_y);
            move.window = scene.window->native;
            move.type = TKUI_SDL_EVENT_POINTER_MOVE;
            move.x = (float)((double)source_x * scene.window->size.width /
                             scene.window->size.pixel_width);
            move.y = (float)((double)source_y * scene.window->size.height /
                             scene.window->size.pixel_height);
            /* A normal MOVE without any buttons pressed first creates a real hover string. */
            CHECK(route(&scene, &move) == TKUI_OK);
            CHECK(scene.window->input.hovered == scene.source_id && scene.source->state.hover);
            CHECK(scene.kind == TKUI_TREE_VIEW ? scene.source->state.tree_view.hover == 0
                                               : scene.source->state.list.hover == 0);
            CHECK(begin(&scene, 0, 0) == TKUI_OK);
            CHECK(app->data_drag.payload && !app->data_drag.active);
            live = tkui_test_live_allocations();
            scene.nested_up = 1;
            tkui_test_fail_allocations_after(0);
            CHECK(target_pointer(&scene, TKUI_SDL_EVENT_POINTER_MOVE) == TKUI_OK);
            CHECK(scene.window->input.captured == scene.source_id);
            CHECK(scene.window->input.hovered != scene.source_id && !scene.source->state.hover);
            CHECK(scene.window->input.pointer_valid);
            target = scene.target->state.layout_bounds;
            move.x = (float)((double)(target.left + (target.right - target.left) / 2) *
                             scene.window->size.width / scene.window->size.pixel_width);
            move.y = (float)((double)(target.top + (target.bottom - target.top) / 2) *
                             scene.window->size.height / scene.window->size.pixel_height);
            CHECK(tkui_core_point_to_pixels(move.x,
                                            move.y,
                                            scene.window->size.width,
                                            scene.window->size.height,
                                            scene.window->size.pixel_width,
                                            scene.window->size.pixel_height,
                                            &expected_x,
                                            &expected_y));
            CHECK(tkui_core_point_to_pixels(scene.window->input.pointer_x,
                                            scene.window->input.pointer_y,
                                            scene.window->size.width,
                                            scene.window->size.height,
                                            scene.window->size.pixel_width,
                                            scene.window->size.pixel_height,
                                            &actual_x,
                                            &actual_y));
            CHECK(actual_x == expected_x && actual_y == expected_y);
            CHECK(target_pointer(&scene, TKUI_SDL_EVENT_POINTER_MOVE) == TKUI_OK);
            CHECK(pointer(&scene,
                          TKUI_SDL_EVENT_POINTER_MOVE,
                          scene.window->size.pixel_width - 4,
                          scene.window->size.pixel_height - 4,
                          0) == TKUI_OK);
            CHECK(target_pointer(&scene, TKUI_SDL_EVENT_POINTER_MOVE) == TKUI_OK);
            CHECK(target_pointer(&scene, TKUI_SDL_EVENT_POINTER_UP) == TKUI_OK);
            tkui_test_reset_allocations();
            CHECK(scene.events[0] == 1 && scene.events[1] >= 1 && scene.events[2] >= 1);
            CHECK(scene.events[3] >= 1 && scene.events[4] == 1 && scene.events[5] == 1);
            CHECK(!scene.cancelled && scene.order[0] == TKUI_DATA_DRAG_STARTING);
            CHECK(scene.order[scene.order_count - 1] == TKUI_DATA_DRAG_COMPLETED);
            CHECK(!app->data_drag.payload && !scene.window->input.captured);
            CHECK(!scene.ordinary_activated);
            CHECK(scene.kind == TKUI_TREE_VIEW ? scene.source->state.tree_view.hover == -1
                                               : scene.source->state.list.hover == -1);
            CHECK(tkui_test_live_allocations() < live);
            check_idle(&scene);
            destroy_scene(&scene);
        }
    }
}

/**
 * @brief Checks the source/receiver local physical coordinates in both text ABIs.
 * @param app Live application UI thread, not NULL; DPI is taken from the real SDL owner.
 * @return Returns nothing; START is negative to source, DROP is positive to Label.
 */
static void coordinate_cases(tkui_app *app)
{
    int classic;
    for (classic = 0; classic < 2; ++classic)
    {
        drag_scene scene;
        tkui_sdl_event event = { 0 };
        tkui_core_rect source, target;
        int32_t owner_x = 0, owner_y = 0;
        if (!create_scene(&scene, app, TKUI_LIST_VIEW, classic, 0))
        {
            destroy_scene(&scene);
            continue;
        }
        source = scene.source->state.layout_bounds;
        target = scene.target->state.layout_bounds;
        CHECK(source.left > 0 && source.top > 0);
        CHECK(begin(&scene, 0, 0) == TKUI_OK);
        CHECK(pointer(&scene, TKUI_SDL_EVENT_POINTER_MOVE, 0, 0, 0) == TKUI_OK);
        CHECK(scene.events[0] == 1 && !scene.events[1]);
        CHECK(scene.drag_x[0] == -source.left && scene.drag_y[0] == -source.top);
        event.window = scene.window->native;
        event.type = TKUI_SDL_EVENT_POINTER_MOVE;
        event.button = TKUI_SDL_BUTTON_LEFT;
        event.buttons = TKUI_SDL_BUTTON_LEFT;
        event.x = (float)((double)(target.left + 13) * scene.window->size.width /
                          scene.window->size.pixel_width);
        event.y = (float)((double)(target.top + 17) * scene.window->size.height /
                          scene.window->size.pixel_height);
        /* The common separately tested converter takes into account the rounding of the actual DPI. */
        CHECK(tkui_core_point_to_pixels(event.x,
                                        event.y,
                                        scene.window->size.width,
                                        scene.window->size.height,
                                        scene.window->size.pixel_width,
                                        scene.window->size.pixel_height,
                                        &owner_x,
                                        &owner_y));
        CHECK(owner_x > target.left && owner_y > target.top);
        CHECK(route(&scene, &event) == TKUI_OK);
        CHECK(scene.events[1] == 1);
        CHECK(scene.drag_x[1] == owner_x - target.left);
        CHECK(scene.drag_y[1] == owner_y - target.top);
        event.type = TKUI_SDL_EVENT_POINTER_UP;
        event.buttons = 0;
        CHECK(route(&scene, &event) == TKUI_OK);
        CHECK(scene.events[4] == 1 && scene.events[5] == 1 && !scene.cancelled);
        CHECK(scene.drag_x[4] == owner_x - target.left);
        CHECK(scene.drag_y[4] == owner_y - target.top);
        CHECK(scene.drag_x[5] == owner_x - source.left);
        CHECK(scene.drag_y[5] == owner_y - source.top);
        destroy_scene(&scene);
    }
}

/**
 * @brief Tests session cancellation at the pointer of the actual window of another application.
 * @param app Live application UI thread source, not NULL.
 * @return Returns nothing; the window of another app does not get DROP.
 */
static void foreign_owner_case(tkui_app *app)
{
    drag_scene scene;
    tkui_window *foreign;
    tkui_app *foreign_app;
    tkui_sdl_event event = { 0 };
    if (!create_scene(&scene, app, TKUI_LIST_BOX, 0, 0))
    {
        destroy_scene(&scene);
        return;
    }
    foreign_app = tkui_app_create();
    CHECK(foreign_app);
    if (!foreign_app)
    {
        destroy_scene(&scene);
        return;
    }
    foreign = tkui_window_create_utf8(foreign_app, "Foreign drag owner", 80, 60);
    CHECK(foreign);
    if (!foreign)
    {
        tkui_app_destroy(foreign_app);
        destroy_scene(&scene);
        return;
    }
    CHECK(begin(&scene, 0, 0) == TKUI_OK);
    CHECK(target_pointer(&scene, TKUI_SDL_EVENT_POINTER_MOVE) == TKUI_OK);
    CHECK(scene.events[0] == 1 && scene.events[1] == 1);
    event.window = foreign->native;
    event.type = TKUI_SDL_EVENT_POINTER_MOVE;
    event.buttons = TKUI_SDL_BUTTON_LEFT;
    event.x = 10;
    event.y = 10;
    CHECK(route(&scene, &event) == TKUI_OK);
    CHECK(scene.events[5] == 1 && scene.cancelled && !scene.events[4]);
    CHECK(!app->data_drag.payload && !app->data_drag.source_id && !scene.window->input.captured);
    tkui_window_destroy(foreign);
    tkui_app_destroy(foreign_app);
    destroy_scene(&scene);
}

/**
 * @brief Deliver a local event of a single real owner to the production drag router.
 * @param scene The source scene is retained, not NULL; callback can close any owner.
 * @param window A live window of the same app, not NULL; physical coordinates refer to it.
 * @param type MOVE/UP/LEAVE or cancel event.
 * @param x The physical coordinate X in the window.
 * @param y The physical Y coordinate in the window.
 * @return Router status; global window and pointer position is not requested.
 */
static tkui_status receiver_pointer(
    drag_scene *scene, tkui_window *window, tkui_sdl_event_type type, int x, int y)
{
    tkui_sdl_event event = { 0 };
    event.window = window->native;
    event.type = type;
    event.button = TKUI_SDL_BUTTON_LEFT;
    event.buttons = type == TKUI_SDL_EVENT_POINTER_UP ? 0 : TKUI_SDL_BUTTON_LEFT;
    event.x = (float)((double)x * window->size.width / window->size.pixel_width);
    event.y = (float)((double)y * window->size.height / window->size.pixel_height);
    return route(scene, &event);
}

/**
 * @brief Tests two real owner with local events, callbacks and different DPI metrics.
 * @param app A non-null, live application on its UI thread.
 * @return Does not return anything; checks the router without declaring the delivery of movements by the window system.
 */
static void interwindow_cases(tkui_app *app)
{
    int classic, mode;
    for (classic = 0; classic < 2; ++classic)
    {
        for (mode = 0; mode < 8; ++mode)
        {
            drag_scene scene;
            tkui_window *receiver;
            tkui_widget *old_target;
            tkui_sdl_size previous_size;
            int x, y, source_x, source_y;
            size_t baseline;
            if (!create_scene(&scene, app, TKUI_LIST_BOX, classic, 0))
            {
                destroy_scene(&scene);
                continue;
            }
            receiver = tkui_window_create_utf8(app, "Local receiver coordinates", 360, 180);
            CHECK(receiver);
            if (!receiver)
            {
                destroy_scene(&scene);
                continue;
            }
            scene.receiver_window = receiver;
            old_target = scene.target;
            scene.target = tkui_label_utf8(receiver, "Second window receiver");
            CHECK(scene.target);
            if (!scene.target)
            {
                tkui_window_destroy(receiver);
                destroy_scene(&scene);
                continue;
            }
            size_node(scene.target, TKUI_FILL, 100, 7);
            scene.target_id = tkui_get_id(scene.target);
            CHECK(tkui_set_drop_enabled(old_target, 0) == TKUI_OK);
            CHECK(tkui_set_drop_enabled(scene.target, 1) == TKUI_OK);
            if (classic)
            {
                CHECK(tkui_on_event(scene.target, receive_classic, &scene, NULL) == TKUI_OK);
            }
            else
            {
                CHECK(tkui_on_event_utf8(scene.target, receive_utf8, &scene, NULL) == TKUI_OK);
            }
            tkui_window_show(receiver);
            receiver->input.visible = 1;
            receiver->input.keyboard_active = 1;
            x = scene.target->state.layout_bounds.left + 20;
            y = scene.target->state.layout_bounds.top + 20;
            baseline = tkui_test_live_allocations();
            CHECK(begin(&scene, 0, 0) == TKUI_OK);
            source_point(&scene, 0, &source_x, &source_y);
            source_x += 40;
            if (mode != 7)
            {
                CHECK(pointer(&scene, TKUI_SDL_EVENT_POINTER_MOVE, source_x, source_y, 0) ==
                      TKUI_OK);
                CHECK(app->data_drag.active && scene.events[0] == 1);
            }
            if (mode >= 1 && mode <= 4)
            {
                scene.trigger = mode == 4 ? TKUI_DATA_DROP : TKUI_DATA_DRAG_ENTER;
                scene.action = mode == 1   ? ACTION_DISABLE_TARGET
                               : mode == 3 ? ACTION_CLOSE_WINDOW
                                           : ACTION_CLOSE_TARGET_WINDOW;
            }
            /* Different logical/pixel relationships are only needed for coordinate adapter, not drawing. */
            previous_size = receiver->size;
            receiver->size.width *= 2;
            receiver->size.height *= 2;
            if (mode == 0 || mode == 5 || mode == 6)
            {
                tkui_test_fail_allocations_after(0);
            }
            CHECK(receiver_pointer(&scene, receiver, TKUI_SDL_EVENT_POINTER_MOVE, x, y) == TKUI_OK);
            if (app->data_drag.active)
            {
                CHECK(app->data_drag_window == scene.window->state.id);
                CHECK(app->data_drag_target_window == receiver->state.id);
                CHECK(scene.window->input.captured == scene.source_id && !receiver->input.captured);
                CHECK(scene.drag_x[1] == 20 && scene.drag_y[1] == 20);
                if (mode == 5)
                {
                    CHECK(receiver_pointer(&scene, receiver, TKUI_SDL_EVENT_POINTER_LEAVE, x, y) ==
                          TKUI_OK);
                    CHECK(app->data_drag.active && !app->data_drag.target_id);
                    CHECK(scene.events[3] == 1 && scene.drag_x[3] == 20 && scene.drag_y[3] == 20);
                    CHECK(receiver_pointer(&scene, receiver, TKUI_SDL_EVENT_POINTER_MOVE, x, y) ==
                          TKUI_OK);
                    CHECK(scene.events[1] == 2);
                }
                if (mode == 6)
                {
                    CHECK(receiver_pointer(&scene, receiver, TKUI_SDL_EVENT_HIDDEN, x, y) ==
                          TKUI_OK);
                }
                else
                {
                    CHECK(receiver_pointer(&scene, receiver, TKUI_SDL_EVENT_POINTER_UP, x, y) ==
                          TKUI_OK);
                }
            }
            tkui_test_reset_allocations();
            receiver->size = previous_size;
            if (mode == 0 || mode == 5)
            {
                CHECK(scene.events[4] == 1 && scene.events[5] == 1 && !scene.cancelled);
                CHECK(scene.drag_x[4] == 20 && scene.drag_y[4] == 20);
                CHECK(scene.drag_x[5] == source_x - scene.source->state.layout_bounds.left);
                CHECK(scene.drag_y[5] == source_y - scene.source->state.layout_bounds.top);
                CHECK(tkui_test_live_allocations() == baseline);
            }
            else if (mode == 7)
            {
                CHECK(!scene.events[0] && !scene.events[5] && !scene.events[4]);
            }
            else
            {
                /* Closing owner cancels the port until the available source handler is removed. */
                CHECK(scene.events[5] == 1 && scene.cancelled);
                CHECK(scene.events[4] == (mode == 4));
            }
            CHECK(!app->data_drag.source_id && !app->data_drag.payload);
            CHECK(!app->data_drag_target_window && !scene.ordinary_activated);
            CHECK(!scene.window->input.captured);
            if (!receiver->state.dead)
            {
                tkui_window_destroy(receiver);
            }
            destroy_scene(&scene);
        }
    }
}

/**
 * @brief Checks START/ENTER/OVER/DROP and cancel failures independently of handled.
 * @param app A non-null, live application on its UI thread.
 * @return Returns nothing; a fail does not confirm the DROP and terminates the source with cancel=1.
 */
static void rejection_cases(tkui_app *app)
{
    int mode;
    for (mode = 0; mode < 4; ++mode)
    {
        drag_scene scene;
        if (!create_scene(&scene, app, TKUI_LIST_BOX, 0, 0))
        {
            destroy_scene(&scene);
            continue;
        }
        scene.reject_start = mode == 0;
        scene.reject_enter = mode == 1;
        scene.cancel_enter = mode == 2;
        scene.reject_drop = mode == 3;
        CHECK(begin(&scene, 0, 0) == TKUI_OK);
        CHECK(target_pointer(&scene, TKUI_SDL_EVENT_POINTER_MOVE) == TKUI_OK);
        if (app->data_drag.payload)
        {
            CHECK(target_pointer(&scene, TKUI_SDL_EVENT_POINTER_UP) == TKUI_OK);
        }
        CHECK(scene.events[0] == 1 && scene.events[5] == 1 && scene.cancelled);
        CHECK(scene.events[4] == (mode == 3));
        CHECK(!app->data_drag.payload);
        destroy_scene(&scene);
    }
}

/**
 * @brief Checks the selected string bundle and the compatible single payload for modifiers.
 * @param app A non-null, live application on its UI thread.
 * @return Returns nothing; Ctrl/Shift and an unselected string pass exactly one item.
 */
static void list_batch_cases(tkui_app *app)
{
    tkui_widget_kind kinds[] = { TKUI_LIST_BOX, TKUI_LIST_VIEW };
    int kind, mode;
    for (kind = 0; kind < 2; ++kind)
    {
        for (mode = 0; mode < 6; ++mode)
        {
            drag_scene scene;
            unsigned modifiers = mode == 1   ? TKUI_SDL_MOD_CONTROL
                                 : mode == 2 ? TKUI_SDL_MOD_SHIFT
                                             : 0;
            int pressed = mode == 3 ? 1 : 2;
            if (!create_scene(&scene, app, kinds[kind], 0, 0))
            {
                destroy_scene(&scene);
                continue;
            }
            CHECK(tkui_list_view_set_selection_mode(scene.source,
                                                    TKUI_LIST_VIEW_EXTENDED_SELECTION) == TKUI_OK);
            CHECK(tkui_list_view_set_current_index(scene.source, 2) == TKUI_OK);
            CHECK(tkui_list_view_set_item_selected(scene.source, 0, 1) == TKUI_OK);
            CHECK(tkui_list_view_set_item_selected(scene.source, 2, 1) == TKUI_OK);
            CHECK(tkui_set_drag_selection_enabled(scene.source, mode != 4) == TKUI_OK);
            if (mode == 0 || mode == 5)
            {
                scene.count = 2;
                scene.primary = 1;
                scene.indices[0] = 0;
                scene.indices[1] = 2;
                scene.texts[1] = "Gamma";
            }
            else
            {
                scene.indices[0] = pressed;
                scene.texts[0] = pressed == 1 ? "Beta" : "Gamma";
            }
            CHECK(begin(&scene, pressed, modifiers) == TKUI_OK);
            CHECK(app->data_drag.payload && app->data_drag.payload->count == scene.count);
            if (mode == 0 || mode == 5)
            {
                CHECK(tkui_list_view_selected_count(scene.source) == 2);
            }
            if (mode == 5)
            {
                int x, y;
                source_point(&scene, pressed, &x, &y);
                CHECK(pointer(&scene, TKUI_SDL_EVENT_POINTER_UP, x, y, 0) == TKUI_OK);
                CHECK(!app->data_drag.payload && !scene.events[0] && !scene.events[5]);
                CHECK(tkui_list_view_selected_count(scene.source) == 1);
                CHECK(tkui_list_view_get_current_index(scene.source) == pressed);
                destroy_scene(&scene);
                continue;
            }
            CHECK(target_pointer(&scene, TKUI_SDL_EVENT_POINTER_MOVE) == TKUI_OK);
            CHECK(target_pointer(&scene, TKUI_SDL_EVENT_POINTER_UP) == TKUI_OK);
            CHECK(scene.events[4] == 1 && scene.events[5] == 1 && !scene.cancelled);
            destroy_scene(&scene);
        }
    }
}

/**
 * @brief Checks the DFS order of the tree and the selected child of the collapsed branch.
 * @param app A non-null, live application on its UI thread.
 * @return Returns nothing; the primary item is in the middle of the immutable packet.
 */
static void tree_batch_case(tkui_app *app)
{
    drag_scene scene;
    int child, first;
    if (!create_scene(&scene, app, TKUI_TREE_VIEW, 1, 0))
    {
        destroy_scene(&scene);
        return;
    }
    child = tkui_tree_view_add_item_utf8(scene.source, 0, "Hidden child", NULL);
    first = tkui_tree_view_insert_item_utf8(scene.source, -1, 0, "First root", NULL);
    CHECK(child >= 0 && first >= 0);
    CHECK(tkui_tree_view_set_selection_mode(scene.source, TKUI_TREE_VIEW_MULTIPLE_SELECTION) ==
          TKUI_OK);
    CHECK(tkui_tree_view_set_item_selected(scene.source, 0, 1) == TKUI_OK);
    CHECK(tkui_tree_view_set_item_selected(scene.source, first, 1) == TKUI_OK);
    CHECK(tkui_tree_view_set_expanded(scene.source, 0, 0) == TKUI_OK);
    CHECK(tkui_set_drag_selection_enabled(scene.source, 1) == TKUI_OK);
    scene.count = 3;
    scene.primary = 1;
    scene.indices[0] = first;
    scene.indices[1] = 0;
    scene.indices[2] = child;
    scene.texts[0] = "First root";
    scene.texts[1] = "Alpha Йу";
    scene.texts[2] = "Hidden child";
    CHECK(begin(&scene, 0, 0) == TKUI_OK);
    CHECK(target_pointer(&scene, TKUI_SDL_EVENT_POINTER_MOVE) == TKUI_OK);
    CHECK(target_pointer(&scene, TKUI_SDL_EVENT_POINTER_UP) == TKUI_OK);
    CHECK(scene.events[4] == 1 && !scene.cancelled);
    destroy_scene(&scene);
}

/**
 * @brief Checks the saving of the press text when the ordinary CHANGE replaces the original caption.
 * @param app A non-null, live application on its UI thread.
 * @return Returns nothing; DROP gets Alpha, and the public model already contains Changed.
 */
static void change_snapshot_case(tkui_app *app)
{
    drag_scene scene;
    char text[64];
    if (!create_scene(&scene, app, TKUI_LIST_VIEW, 0, 0))
    {
        destroy_scene(&scene);
        return;
    }
    CHECK(tkui_list_view_set_current_index(scene.source, 1) == TKUI_OK);
    scene.mutate_change = 1;
    CHECK(begin(&scene, 0, 0) == TKUI_OK);
    CHECK(!scene.mutate_change && app->data_drag.payload);
    CHECK(tkui_list_view_get_item_text_utf8(scene.source, 0, 0, text, sizeof(text)) > 0);
    CHECK(!strcmp(text, "Changed model"));
    CHECK(target_pointer(&scene, TKUI_SDL_EVENT_POINTER_MOVE) == TKUI_OK);
    CHECK(target_pointer(&scene, TKUI_SDL_EVENT_POINTER_UP) == TKUI_OK);
    CHECK(scene.events[4] == 1 && !scene.cancelled);
    destroy_scene(&scene);
}

/**
 * @brief Checks defaults, allowed types of public flags, and prohibits changes from the worker.
 * @param context A borrowed UI thread scene stored before SDL_WaitThread.
 * @return Zero for three THREAD, one for violation; the other thread does not read/change the widget field.
 */
static int SDLCALL flags_worker(void *context)
{
    drag_scene *scene = (drag_scene *)context;
    return tkui_set_drag_enabled(scene->source, 0) == TKUI_ERROR_THREAD &&
                   tkui_set_drag_selection_enabled(scene->source, 1) == TKUI_ERROR_THREAD &&
                   tkui_set_drop_enabled(scene->target, 0) == TKUI_ERROR_THREAD
               ? 0
               : 1;
}

/**
 * @brief Checks public flags and passive Label regardless of the presence of a common target pointer.
 * @param app A non-null, live application on its UI thread.
 * @return Returns nothing; invalid types/threads do not change saved permissions.
 */
static void flags_case(tkui_app *app)
{
    drag_scene scene;
    SDL_Thread *thread;
    tkui_widget *menu;
    int result = -1;
    if (!create_scene(&scene, app, TKUI_LIST_BOX, 0, 0))
    {
        destroy_scene(&scene);
        return;
    }
    menu = tkui_menu(scene.window);
    CHECK(menu);
    CHECK(tkui_set_drag_enabled(NULL, 1) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_set_drag_selection_enabled(NULL, 1) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_set_drop_enabled(NULL, 1) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_set_drag_enabled(scene.target, 1) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_set_drag_selection_enabled(scene.target, 1) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_set_drop_enabled(menu, 1) == TKUI_ERROR_ARGUMENT);
    CHECK(scene.target->state.drop_enabled && !scene.target->state.drag_enabled);
    thread = SDL_CreateThread(flags_worker, "drag flags", &scene);
    CHECK(thread);
    if (thread)
    {
        SDL_WaitThread(thread, &result);
        CHECK(!result);
    }
    CHECK(scene.source->state.drag_enabled && !scene.source->state.drag_selection_enabled);
    CHECK(scene.target->state.drop_enabled);
    destroy_scene(&scene);
}

/**
 * @brief Checks disabled/hide/remove/close from START/ENTER/DROP when the payload is live.
 * @param app A non-null, live application on its UI thread.
 * @return Returns nothing; re-delivery and hanging links after callback are not allowed.
 */
static void callback_lifetime_cases(tkui_app *app)
{
    static const int actions[] = { ACTION_DISABLE_SOURCE, ACTION_HIDE_SOURCE, ACTION_DISABLE_TARGET,
                                   ACTION_HIDE_TARGET,    ACTION_REMOVE_PAGE, ACTION_CLOSE_WINDOW,
                                   ACTION_REMOVE_PAGE,    ACTION_CLOSE_WINDOW };
    static const tkui_event_type triggers[] = { TKUI_DATA_DRAG_STARTING, TKUI_DATA_DRAG_STARTING,
                                                TKUI_DATA_DRAG_ENTER,    TKUI_DATA_DRAG_ENTER,
                                                TKUI_DATA_DROP,          TKUI_DATA_DROP,
                                                TKUI_DATA_DRAG_ENTER,    TKUI_DATA_DRAG_STARTING };
    int mode;
    for (mode = 0; mode < 8; ++mode)
    {
        drag_scene scene;
        if (!create_scene(&scene, app, TKUI_LIST_BOX, mode & 1, mode == 4 || mode == 6))
        {
            destroy_scene(&scene);
            continue;
        }
        scene.action = actions[mode];
        scene.trigger = triggers[mode];
        CHECK(begin(&scene, 0, 0) == TKUI_OK);
        CHECK(target_pointer(&scene, TKUI_SDL_EVENT_POINTER_MOVE) == TKUI_OK);
        if (!scene.window->state.dead && app->data_drag.payload)
        {
            CHECK(target_pointer(&scene, TKUI_SDL_EVENT_POINTER_UP) == TKUI_OK);
        }
        CHECK(scene.action_fired && scene.events[0] == 1 && scene.events[5] == 1);
        CHECK(!app->data_drag.payload && !app->data_drag.source_id);
        if (mode == 4 || mode == 6)
        {
            CHECK(!tkui_app_find_widget(app, scene.source_id));
        }
        destroy_scene(&scene);
    }
}

/**
 * @brief Checks Escape, loss of focus, owner hidden and logical capture undo.
 * @param app A non-null, live application on its UI thread.
 * @return Returns nothing; in all cases, DROP is missing and the completion is cancelled.
 */
static void cancellation_cases(tkui_app *app)
{
    int mode;
    for (mode = 0; mode < 4; ++mode)
    {
        drag_scene scene;
        tkui_sdl_event event = { 0 };
        if (!create_scene(&scene, app, TKUI_LIST_VIEW, 0, 0))
        {
            destroy_scene(&scene);
            continue;
        }
        CHECK(begin(&scene, 0, 0) == TKUI_OK);
        CHECK(target_pointer(&scene, TKUI_SDL_EVENT_POINTER_MOVE) == TKUI_OK);
        event.window = scene.window->native;
        if (mode == 0)
        {
            event.type = TKUI_SDL_EVENT_KEY_DOWN;
            event.key = TKUI_SDL_KEY_ESCAPE;
        }
        else if (mode == 1)
        {
            event.type = TKUI_SDL_EVENT_FOCUS_LOST;
        }
        else if (mode == 2)
        {
            event.type = TKUI_SDL_EVENT_HIDDEN;
        }
        else
        {
            event.type = TKUI_SDL_EVENT_POINTER_MOVE;
            event.x = 300;
            event.y = 50;
            event.buttons = 0;
        }
        CHECK(route(&scene, &event) == TKUI_OK);
        CHECK(!app->data_drag.payload && scene.events[5] == 1 && scene.cancelled);
        CHECK(!scene.events[4]);
        destroy_scene(&scene);
    }
}

/**
 * @brief Checks LEAVE for actual SDL capture and repeated QUIT without DROP.
 * @param app Live application UI thread, not NULL; each mode creates a separate window.
 * @return Returns nothing; pending does not notify, active does not end more than once.
 */
static void leave_quit_cases(tkui_app *app)
{
    int mode;
    for (mode = 0; mode < 4; ++mode)
    {
        drag_scene scene;
        tkui_sdl_event event = { 0 };
        SDL_Window *native;
        int active = mode & 1;
        int captured;
        int leaves;
        if (!create_scene(&scene, app, TKUI_LIST_BOX, active, 0))
        {
            destroy_scene(&scene);
            continue;
        }
        CHECK(begin(&scene, 0, 0) == TKUI_OK);
        if (active)
        {
            CHECK(target_pointer(&scene, TKUI_SDL_EVENT_POINTER_MOVE) == TKUI_OK);
        }
        CHECK(app->data_drag.payload && app->data_drag.active == active);
        native = (SDL_Window *)tkui_native_handle(scene.window);
        captured = (SDL_GetWindowFlags(native) & SDL_WINDOW_MOUSE_CAPTURE) != 0;
        event.window = scene.window->native;
        if (mode >= 2)
        {
            event.type = TKUI_SDL_EVENT_POINTER_LEAVE;
            CHECK(route(&scene, &event) == TKUI_OK);
            if (captured)
            {
                /* Synthetic LEAVE does not replace capture: the branch depends on the window SDK. */
                CHECK(app->data_drag.payload && app->data_drag.source_id == scene.source_id);
                CHECK(app->data_drag.active == active && !app->data_drag.target_id);
                CHECK(!app->data_drag.accepted && !scene.events[5]);
                CHECK(scene.window->input.captured == scene.source_id);
                CHECK(scene.events[3] == active);
            }
            else
            {
                CHECK(!app->data_drag.payload && !app->data_drag.source_id);
                CHECK(scene.events[5] == active);
                CHECK(!active || scene.cancelled);
            }
            leaves = scene.events[3];
            CHECK(route(&scene, &event) == TKUI_OK);
            CHECK(scene.events[3] == leaves);
        }
        event.type = TKUI_SDL_EVENT_QUIT;
        CHECK(route(&scene, &event) == TKUI_OK);
        CHECK(!app->data_drag.payload && !app->data_drag.source_id);
        CHECK(scene.events[0] == active && scene.events[5] == active);
        CHECK(!scene.events[4] && (!active || scene.cancelled));
        CHECK(route(&scene, &event) == TKUI_OK);
        CHECK(scene.events[5] == active && !scene.events[4]);
        check_idle(&scene);
        destroy_scene(&scene);
    }
}

/**
 * @brief Returns three outer strings without creating its own model array.
 * @param context Borrowed scene, not used.
 * @return Three records, including lines 0 and 2 of the thinned selection.
 */
static int external_count(void *context)
{
    (void)context;
    return 3;
}

/**
 * @brief Reads stable external ID, when injecting, rejects ID inside snapshot once.
 * @param index Existing index 0..2.
 * @param context Borrowed live drag_scene, not NULL.
 * @return Non-zero ID 100+index or zero to check for undo before attach.
 */
static tkui_list_view_item_id external_id(int index, void *context)
{
    drag_scene *scene = (drag_scene *)context;
    if (scene->external_action == 3 && !scene->external_fired &&
        scene->app->data_drag.source_id == scene->source_id && scene->app->data_drag.notifying)
    {
        scene->external_fired = 1;
        return 0;
    }
    return (tkui_list_view_item_id)index + 100;
}

/**
 * @brief Reverses the ID without user events and allocations.
 * @param id A persistent source ID.
 * @param context Not used, NULL is allowed.
 * @return Index 0..2 for ID 100..102, otherwise -1.
 */
static int external_find(tkui_list_view_item_id id, void *context)
{
    (void)context;
    return id >= 100 && id <= 102 ? (int)(id - 100) : -1;
}

/**
 * @brief Returns reusable text and, when injected, cancels the preparation from the callback.
 * @param index Existing index 0..2, all lines have the same caption.
 * @param column Boolean column, zero only used.
 * @param context Borrowed drag_scene before app removal is not NULL.
 * @return The scene buffer; the library should copy it before the next external call.
 */
static const char *external_read(int index, int column, void *context)
{
    drag_scene *scene = (drag_scene *)context;
    (void)index;
    (void)column;
    if (scene->external_action && !scene->external_fired &&
        scene->app->data_drag.source_id == scene->source_id && scene->app->data_drag.notifying)
    {
        scene->external_fired = 1;
        if (scene->external_action == 1)
        {
            CHECK(tkui_set_drag_enabled(scene->source, 0) == TKUI_OK);
        }
        else if (scene->external_action == 2)
        {
            tkui_window_destroy(scene->window);
        }
    }
    return scene->external_text;
}

/**
 * @brief Checks external batch, text reuse, and undo from callbacks before attach.
 * @param app A non-null, live application on its UI thread.
 * @return Returns nothing; the original stable IDs and strings survive subsequent reads.
 */
static void external_cases(tkui_app *app)
{
    int mode;
    for (mode = 0; mode < 4; ++mode)
    {
        drag_scene scene;
        tkui_list_view_data_source_utf8 source = { 0 };
        if (!create_scene(&scene, app, TKUI_LIST_VIEW, 0, 0))
        {
            destroy_scene(&scene);
            continue;
        }
        memcpy(scene.external_text, "Alpha Йу", sizeof("Alpha Йу"));
        source.context = &scene;
        source.get_count = external_count;
        source.get_id = external_id;
        source.find_id = external_find;
        source.get_text = external_read;
        CHECK(tkui_list_view_set_data_source_utf8(scene.source, &source) == TKUI_OK);
        CHECK(tkui_list_view_set_selection_mode(scene.source, TKUI_LIST_VIEW_EXTENDED_SELECTION) ==
              TKUI_OK);
        CHECK(tkui_list_view_set_current_index(scene.source, 0) == TKUI_OK);
        CHECK(tkui_list_view_set_item_selected(scene.source, 2, 1) == TKUI_OK);
        CHECK(tkui_set_drag_selection_enabled(scene.source, 1) == TKUI_OK);
        scene.count = 2;
        scene.indices[1] = 2;
        scene.ids[0] = 100;
        scene.ids[1] = 102;
        scene.texts[1] = "Alpha Йу";
        scene.external_action = mode;
        CHECK(begin(&scene, 0, 0) == TKUI_OK);
        if (!mode)
        {
            CHECK(app->data_drag.payload && app->data_drag.payload->count == 2);
            memcpy(scene.external_text, "Reused external buffer", sizeof("Reused external buffer"));
            CHECK(target_pointer(&scene, TKUI_SDL_EVENT_POINTER_MOVE) == TKUI_OK);
            CHECK(target_pointer(&scene, TKUI_SDL_EVENT_POINTER_UP) == TKUI_OK);
            CHECK(scene.events[4] == 1 && !scene.cancelled);
        }
        else
        {
            CHECK(scene.external_fired && !app->data_drag.source_id && !app->data_drag.payload);
            CHECK(!app->data_drag.notifying && !scene.events[0] && !scene.events[5]);
            if (!scene.window->state.dead)
            {
                int x, y;
                source_point(&scene, 0, &x, &y);
                CHECK(pointer(&scene, TKUI_SDL_EVENT_POINTER_UP, x, y, 0) == TKUI_OK);
            }
        }
        destroy_scene(&scene);
    }
}

/**
 * @brief Retrieves the own OOM snapshot to the first full classic/UTF-8 payload.
 * @param app A non-null, live application on its UI thread.
 * @return Nothing is returned; UP and a repeated ordinary click release the pending without
 *     drag events. OOM of the ordinary transaction selection after hook is allowed separately
 *     from the silent snapshot failure.
 */
static void allocation_cases(tkui_app *app)
{
    tkui_widget_kind kinds[] = { TKUI_LIST_BOX, TKUI_LIST_VIEW, TKUI_TREE_VIEW };
    int kind;
    for (kind = 0; kind < 3; ++kind)
    {
        drag_scene scene;
        size_t budget;
        int succeeded = 0;
        if (!create_scene(&scene, app, kinds[kind], 0, 0))
        {
            destroy_scene(&scene);
            continue;
        }
        for (budget = 0; budget < 1024; ++budget)
        {
            int x, y;
            tkui_status status;
            size_t live = tkui_test_live_allocations();
            tkui_test_fail_allocations_after(budget);
            status = begin(&scene, 0, 0);
            tkui_test_reset_allocations();
            CHECK(status == TKUI_OK || status == TKUI_ERROR_MEMORY);
            if (app->data_drag.payload)
            {
                tkui_data_payload *payload = app->data_drag.payload;
                CHECK(payload->count == 1 && payload->primary == 0);
                CHECK(payload->items && payload->items_utf8);
                CHECK(!strcmp(payload->items_utf8[0].text, "Alpha Йу"));
                succeeded = 1;
            }
            else
            {
                CHECK(!app->data_drag.source_id && !app->data_drag.active);
            }
            source_point(&scene, 0, &x, &y);
            CHECK(pointer(&scene, TKUI_SDL_EVENT_POINTER_UP, x, y, 0) == TKUI_OK);
            CHECK(!app->data_drag.payload && !app->data_drag.source_id);
            CHECK(!scene.events[0] && !scene.events[4] && !scene.events[5]);
            CHECK(!scene.window->input.captured && tkui_test_live_allocations() == live);
            if (succeeded)
            {
                break;
            }
        }
        CHECK(succeeded && budget > 0 && budget < 1024);
        CHECK(begin(&scene, 0, 0) == TKUI_OK);
        {
            int x, y;
            source_point(&scene, 0, &x, &y);
            CHECK(pointer(&scene, TKUI_SDL_EVENT_POINTER_UP, x, y, 0) == TKUI_OK);
        }
        CHECK(!app->data_drag.payload && !scene.events[0] && !scene.events[5]);
        CHECK(scene.kind == TKUI_TREE_VIEW ? tkui_tree_view_get_current_item(scene.source) == 0
                                           : tkui_list_view_get_current_index(scene.source) == 0);
        destroy_scene(&scene);
    }
}

/**
 * @brief Checks the exclusion of the list header and tree arrows from draggable rows.
 * @param app A non-null, live application on its UI thread.
 * @return Returns nothing; the normal header/expand commands continue to work.
 */
static void excluded_parts_cases(tkui_app *app)
{
    drag_scene scene;
    if (create_scene(&scene, app, TKUI_LIST_VIEW, 0, 0))
    {
        tkui_pixel_rect rect = { 0 };
        int x, y;
        CHECK(tkui_list_view_add_column_utf8(scene.source, "Header", 160, TKUI_TEXT_LEFT) >= 0);
        CHECK(tkui_list_view_set_view(scene.source, TKUI_LIST_VIEW_DETAILS) == TKUI_OK);
        CHECK(tkui_list_view_get_header_rect(scene.source, 0, &rect) == TKUI_OK);
        x = scene.source->state.layout_bounds.left + rect.x + rect.width / 2;
        y = scene.source->state.layout_bounds.top + rect.y + rect.height / 2;
        CHECK(pointer(&scene, TKUI_SDL_EVENT_POINTER_DOWN, x, y, 0) == TKUI_OK);
        CHECK(!app->data_drag.payload && !app->data_drag.source_id);
        CHECK(pointer(&scene, TKUI_SDL_EVENT_POINTER_UP, x, y, 0) == TKUI_OK);
    }
    destroy_scene(&scene);
    if (create_scene(&scene, app, TKUI_TREE_VIEW, 0, 0))
    {
        int x, y, text_x, hit = 0;
        CHECK(tkui_tree_view_add_item_utf8(scene.source, 0, "Child", NULL) >= 0);
        source_point(&scene, 0, &text_x, &y);
        for (x = scene.source->state.layout_bounds.left; x < text_x; ++x)
        {
            tkui_tree_hit_part part;
            if (tkui_tree_view_hit_test(scene.source,
                                        x - scene.source->state.layout_bounds.left,
                                        y - scene.source->state.layout_bounds.top,
                                        &part) == 0 &&
                part == TKUI_TREE_HIT_EXPANDER)
            {
                hit = 1;
                break;
            }
        }
        CHECK(hit);
        CHECK(pointer(&scene, TKUI_SDL_EVENT_POINTER_DOWN, x, y, 0) == TKUI_OK);
        CHECK(!app->data_drag.payload && !app->data_drag.source_id);
        CHECK(pointer(&scene, TKUI_SDL_EVENT_POINTER_UP, x, y, 0) == TKUI_OK);
    }
    destroy_scene(&scene);
}

/**
 * @brief Checks the nearest drop-ancestor under the passive Label and intersects its area.
 * @param app A non-null, live application on its UI thread.
 * @return Returns nothing; exiting the ancestor clip returns LEAVE without DROP.
 */
static void parent_clip_case(tkui_app *app)
{
    drag_scene scene;
    tkui_core_rect bounds;
    int x, y;
    if (!create_scene(&scene, app, TKUI_LIST_BOX, 0, 0))
    {
        destroy_scene(&scene);
        return;
    }
    CHECK(tkui_set_drop_enabled(scene.target, 0) == TKUI_OK);
    CHECK(tkui_set_drop_enabled(scene.drop_parent, 1) == TKUI_OK);
    CHECK(tkui_on_event_utf8(scene.drop_parent, receive_utf8, &scene, NULL) == TKUI_OK);
    size_node(scene.drop_parent, 220, 60, 12);
    scene.target_id = tkui_get_id(scene.drop_parent);
    bounds = scene.drop_parent->state.layout_bounds;
    x = bounds.left + (bounds.right - bounds.left) / 2;
    y = bounds.top + 20;
    CHECK(begin(&scene, 0, 0) == TKUI_OK);
    CHECK(pointer(&scene, TKUI_SDL_EVENT_POINTER_MOVE, x, y, 0) == TKUI_OK);
    CHECK(scene.events[1] == 1);
    CHECK(pointer(&scene, TKUI_SDL_EVENT_POINTER_MOVE, x, bounds.bottom + 4, 0) == TKUI_OK);
    CHECK(pointer(&scene, TKUI_SDL_EVENT_POINTER_UP, x, bounds.bottom + 4, 0) == TKUI_OK);
    CHECK(scene.events[3] == 1 && !scene.events[4] && scene.cancelled);
    destroy_scene(&scene);
}

/**
 * @brief Puts the pointer to the actual SDL queue in the window units of the same owner.
 * @param scene Live shown scene, not NULL.
 * @param type SDK DOWN/MOVE/UP.
 * @param x The physical coordinate of the owner on the horizontal.
 * @param y The physical coordinate of the owner on the vertical.
 * @return Returns nothing; the input does not use the global pointer position.
 */
static void queue_pointer(drag_scene *scene, SDL_EventType type, int x, int y)
{
    SDL_Event event = { 0 };
    SDL_Window *window = (SDL_Window *)tkui_native_handle(scene->window);
    float sx = (float)((double)x * scene->window->size.width / scene->window->size.pixel_width);
    float sy = (float)((double)y * scene->window->size.height / scene->window->size.pixel_height);
    event.type = type;
    if (type == SDL_EVENT_MOUSE_MOTION)
    {
        event.motion.windowID = SDL_GetWindowID(window);
        event.motion.state = SDL_BUTTON_LMASK;
        event.motion.x = sx;
        event.motion.y = sy;
    }
    else
    {
        event.button.windowID = SDL_GetWindowID(window);
        event.button.button = SDL_BUTTON_LEFT;
        event.button.x = sx;
        event.button.y = sy;
    }
    CHECK(SDL_PushEvent(&event));
}

/**
 * @brief Checks the actual owner route and quits from ENTER/OVER with a repeat from COMPLETED.
 * @param quit_trigger -1 executes DROP; 0 requests quit from ENTER, 1 from OVER.
 * @return Returns nothing; the result is only for moving within a single window.
 */
static void queue_case(int quit_trigger)
{
    tkui_app *app = tkui_app_create();
    drag_scene scene;
    SDL_Event event = { 0 };
    int x, y;
    CHECK(app);
    if (!app)
    {
        return;
    }
    if (!create_scene(&scene, app, TKUI_LIST_BOX, 0, 0))
    {
        destroy_scene(&scene);
        tkui_app_destroy(app);
        return;
    }
    if (quit_trigger >= 0)
    {
        scene.action = ACTION_QUIT_RUN;
        scene.trigger = quit_trigger ? TKUI_DATA_DRAG_OVER : TKUI_DATA_DRAG_ENTER;
        scene.quit_repeat = 1;
    }
    SDL_PumpEvents();
    SDL_FlushEvents(SDL_EVENT_FIRST, SDL_EVENT_LAST);
    event.type = SDL_EVENT_WINDOW_FOCUS_GAINED;
    event.window.windowID = SDL_GetWindowID((SDL_Window *)tkui_native_handle(scene.window));
    CHECK(SDL_PushEvent(&event));
    source_point(&scene, 0, &x, &y);
    queue_pointer(&scene, SDL_EVENT_MOUSE_BUTTON_DOWN, x, y);
    x = scene.target->state.layout_bounds.left + 30;
    y = scene.target->state.layout_bounds.top + 30;
    queue_pointer(&scene, SDL_EVENT_MOUSE_MOTION, x, y);
    if (quit_trigger == 1)
    {
        queue_pointer(&scene, SDL_EVENT_MOUSE_MOTION, x, y);
    }
    queue_pointer(&scene, SDL_EVENT_MOUSE_BUTTON_UP, x, y);
    memset(&event, 0, sizeof(event));
    event.type = SDL_EVENT_QUIT;
    CHECK(SDL_PushEvent(&event));
    CHECK(tkui_app_run(app) == (quit_trigger < 0 ? 0 : 29));
    CHECK(scene.events[0] == 1 && scene.events[5] == 1);
    if (quit_trigger < 0)
    {
        CHECK(scene.events[4] == 1 && !scene.cancelled);
    }
    else
    {
        CHECK(scene.action_fired && scene.quit_repeated && !scene.quit_repeat);
        CHECK(scene.events[1] == 1 && scene.events[2] == quit_trigger);
        CHECK(!scene.events[4] && scene.cancelled);
    }
    CHECK(!app->data_drag.payload && !app->data_drag.source_id && !scene.window->input.captured);
    destroy_scene(&scene);
    tkui_app_destroy(app);
}

/**
 * @brief Tests production app_event through the current SDL queue of two windows.
 * @return Returns nothing; movements are synthetic, global coordinates are not needed.
 */
static void interwindow_queue_case(void)
{
    tkui_app *app = tkui_app_create();
    drag_scene scene, receiver_queue;
    tkui_window *receiver;
    SDL_Event event = { 0 };
    int x, y, target_x, target_y;
    CHECK(app);
    if (!app)
    {
        return;
    }
    if (!create_scene(&scene, app, TKUI_LIST_BOX, 0, 0))
    {
        destroy_scene(&scene);
        tkui_app_destroy(app);
        return;
    }
    receiver = tkui_window_create_utf8(app, "Queued receiver", 360, 180);
    CHECK(receiver);
    if (!receiver)
    {
        destroy_scene(&scene);
        tkui_app_destroy(app);
        return;
    }
    CHECK(tkui_set_drop_enabled(scene.target, 0) == TKUI_OK);
    scene.target = tkui_label_utf8(receiver, "Queued drop");
    CHECK(scene.target);
    if (scene.target)
    {
        size_node(scene.target, TKUI_FILL, 100, 7);
        scene.target_id = tkui_get_id(scene.target);
        CHECK(tkui_on_event_utf8(scene.target, receive_utf8, &scene, NULL) == TKUI_OK);
        CHECK(tkui_set_drop_enabled(scene.target, 1) == TKUI_OK);
        tkui_window_show(receiver);
        SDL_PumpEvents();
        SDL_FlushEvents(SDL_EVENT_FIRST, SDL_EVENT_LAST);
        event.type = SDL_EVENT_WINDOW_FOCUS_GAINED;
        event.window.windowID = SDL_GetWindowID((SDL_Window *)tkui_native_handle(scene.window));
        CHECK(SDL_PushEvent(&event));
        scene.pressed = 0;
        source_point(&scene, 0, &x, &y);
        queue_pointer(&scene, SDL_EVENT_MOUSE_BUTTON_DOWN, x, y);
        queue_pointer(&scene, SDL_EVENT_MOUSE_MOTION, x + 40, y);
        /* The copy only sets the owner of the queue; the callback still retains the original scene. */
        receiver_queue = scene;
        receiver_queue.window = receiver;
        target_x = scene.target->state.layout_bounds.left + 20;
        target_y = scene.target->state.layout_bounds.top + 20;
        queue_pointer(&receiver_queue, SDL_EVENT_MOUSE_MOTION, target_x, target_y);
        queue_pointer(&receiver_queue, SDL_EVENT_MOUSE_BUTTON_UP, target_x, target_y);
        memset(&event, 0, sizeof(event));
        event.type = SDL_EVENT_QUIT;
        CHECK(SDL_PushEvent(&event));
        CHECK(tkui_app_run(app) == 0);
        CHECK(scene.events[0] == 1 && scene.events[1] == 1 && scene.events[4] == 1);
        CHECK(scene.events[5] == 1 && !scene.cancelled && !scene.ordinary_activated);
        CHECK(scene.drag_x[4] == 20 && scene.drag_y[4] == 20);
        CHECK(!app->data_drag.payload && !app->data_drag_target_window);
    }
    tkui_window_destroy(receiver);
    destroy_scene(&scene);
    tkui_app_destroy(app);
}

#ifdef _WIN32
/**
 * @brief Waiting for real foreground focus via default SDL Windows raise.
 * @param window Borrowed SDL displayed test window; not NULL, lives until returned.
 * @return Non-zero value if keyboard focus is ready, otherwise 0; hint is restored.
 * @note The ordinary SetForegroundWindow can be rejected by Windows. Only the test includes the
 * documented FORCE_RAISEWINDOW at raise time; the system pointer is not moved.
 */
static int focus_native_source(SDL_Window *window)
{
    const char *previous = SDL_GetHint(SDL_HINT_FORCE_RAISEWINDOW);
    char *saved = previous ? SDL_strdup(previous) : NULL;
    Uint64 deadline;
    int raised;
    if (previous && !saved)
    {
        return 0;
    }
    raised = SDL_SetHint(SDL_HINT_FORCE_RAISEWINDOW, "1") && SDL_RaiseWindow(window);
    if (saved)
    {
        SDL_SetHint(SDL_HINT_FORCE_RAISEWINDOW, saved);
    }
    else
    {
        SDL_ResetHint(SDL_HINT_FORCE_RAISEWINDOW);
    }
    SDL_free(saved);
    if (!raised)
    {
        return 0;
    }
    deadline = SDL_GetTicks() + 2000;
    do
    {
        SDL_PumpEvents();
        if (SDL_GetKeyboardFocus() == window)
        {
            return 1;
        }
        SDL_Delay(10);
    }
    while (SDL_GetTicks() < deadline);
    return 0;
}
#endif

/**
 * @brief Checks Windows native hit test after actual focus and SDL capture without cursor movement.
 * @param app A non-null, live application on its UI thread.
 * @param classic Non-zero values are checked by classic ABI, otherwise UTF-8.
 * @param outcome Zero checks DROP, 1 exit, 2 close from ENTER, 3 close from DROP, 4 error
 *     native-coordinates with undo, 5 first MOVE directly into a foreign window.
 * @return Nonzero if the native setup succeeded. Assertions report any routing failure.
 */
static int native_capture_case(tkui_app *app, int classic, int outcome)
{
#ifdef _WIN32
    drag_scene scene;
    tkui_window *receiver;
    SDL_Window *source_native;
    HWND source_handle, receiver_handle;
    POINT point = { 0, 0 };
    RECT bounds;
    int source_x, source_y, target_x, target_y;
    int captured = 0;
    if (!create_scene(&scene, app, TKUI_LIST_BOX, classic, 0))
    {
        destroy_scene(&scene);
        return 0;
    }
    source_native = (SDL_Window *)tkui_native_handle(scene.window);
    source_handle = (HWND)SDL_GetPointerProperty(
        SDL_GetWindowProperties(source_native), SDL_PROP_WINDOW_WIN32_HWND_POINTER, NULL);
    if (!source_handle)
    {
        CHECK(source_handle);
        destroy_scene(&scene);
        return 0;
    }
    receiver = tkui_window_create_utf8(app, "Native captured receiver", 320, 180);
    CHECK(receiver);
    if (!receiver)
    {
        destroy_scene(&scene);
        return 0;
    }
    scene.target = tkui_label_utf8(receiver, "Native drop");
    CHECK(scene.target);
    if (scene.target)
    {
        size_node(scene.target, TKUI_FILL, 100, 7);
        scene.target_id = tkui_get_id(scene.target);
        if (classic)
        {
            CHECK(tkui_on_event(scene.target, receive_classic, &scene, NULL) == TKUI_OK);
        }
        else
        {
            CHECK(tkui_on_event_utf8(scene.target, receive_utf8, &scene, NULL) == TKUI_OK);
        }
        scene.receiver_window = receiver;
        if (outcome == 2 || outcome == 3)
        {
            scene.action = ACTION_CLOSE_TARGET_WINDOW;
            scene.trigger = outcome == 2 ? TKUI_DATA_DRAG_ENTER : TKUI_DATA_DROP;
        }
        CHECK(tkui_set_drop_enabled(scene.target, 1) == TKUI_OK);
        tkui_window_show(receiver);
        receiver_handle = (HWND)SDL_GetPointerProperty(
            SDL_GetWindowProperties((SDL_Window *)tkui_native_handle(receiver)),
            SDL_PROP_WINDOW_WIN32_HWND_POINTER,
            NULL);
        CHECK(SetWindowPos(source_handle, HWND_TOPMOST, 20, 40, 0, 0, SWP_NOSIZE | SWP_NOACTIVATE));
        CHECK(SetWindowPos(
            receiver_handle, HWND_TOPMOST, 720, 40, 0, 0, SWP_NOSIZE | SWP_NOACTIVATE));
        int focused = focus_native_source(source_native);
        if (!focused)
        {
            fprintf(stderr, "Native drag requires foreground focus on an interactive desktop.\n");
            CHECK(focused);
            goto cleanup;
        }
        source_point(&scene, 0, &source_x, &source_y);
        /* First read the creation/focus: pump checks the buttons with the real async key state. */
        SDL_PumpEvents();
        SDL_FlushEvents(SDL_EVENT_FIRST, SDL_EVENT_LAST);
        /* SDL receives real window messages, but the system pointer does not move. */
        (void)SendMessageW(source_handle, WM_MOUSEMOVE, 0, MAKELPARAM(source_x + 1, source_y));
        (void)SendMessageW(source_handle, WM_MOUSEMOVE, 0, MAKELPARAM(source_x, source_y));
        (void)SendMessageW(
            source_handle, WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(source_x, source_y));
        /* The synthetic DOWN does not hold the physical button; we request an explicit SDL capture. */
        captured = SDL_CaptureMouse(true);
        CHECK(captured);
        if (!captured)
        {
            (void)SendMessageW(source_handle, WM_LBUTTONUP, 0, MAKELPARAM(0, 0));
            goto cleanup;
        }
        SDL_FlushEvents(SDL_EVENT_FIRST, SDL_EVENT_LAST);
        CHECK(begin(&scene, 0, 0) == TKUI_OK);
        if (outcome != 5)
        {
            CHECK(pointer(&scene, TKUI_SDL_EVENT_POINTER_MOVE, source_x + 40, source_y, 0) ==
                  TKUI_OK);
            CHECK(app->data_drag.active);
        }
        /* The explicit SDL capture must match the actual Win32 capture owner. */
        CHECK(SDL_GetWindowFlags(source_native) & SDL_WINDOW_MOUSE_CAPTURE);
        CHECK(GetCapture() == source_handle);
        target_x = scene.target->state.layout_bounds.left + 20;
        target_y = scene.target->state.layout_bounds.top + 20;
        point.x = target_x;
        point.y = target_y;
        CHECK(ClientToScreen(receiver_handle, &point));
        CHECK(ScreenToClient(source_handle, &point));
        CHECK(GetClientRect(source_handle, &bounds));
        source_x = (int)((double)point.x * scene.window->size.pixel_width / bounds.right);
        source_y = (int)((double)point.y * scene.window->size.pixel_height / bounds.bottom);
        if (outcome < 2 || outcome == 5)
        {
            tkui_test_fail_allocations_after(0);
        }
        CHECK(pointer(&scene, TKUI_SDL_EVENT_POINTER_MOVE, source_x, source_y, 0) == TKUI_OK);
        if (outcome == 5)
        {
            CHECK(scene.events[0] == 1 && scene.events[1] == 1);
            CHECK(!scene.window->input.pointer_valid && !scene.window->input.hovered);
        }
        if (outcome != 2)
        {
            CHECK(app->data_drag_target_window == receiver->state.id);
            CHECK(scene.window->input.captured == scene.source_id && !receiver->input.captured);
        }
        if (outcome == 1)
        {
            /* The point is intentionally outside the virtual desktop: the previous target gets exactly one LEAVE. */
            source_x = -20000;
            source_y = -20000;
            CHECK(pointer(&scene, TKUI_SDL_EVENT_POINTER_MOVE, source_x, source_y, 0) == TKUI_OK);
            CHECK(app->data_drag.active && !app->data_drag.target_id);
            CHECK(!app->data_drag_target_window && scene.events[3] == 1);
        }
        if (outcome == 4)
        {
            tkui_sdl_event invalid = { 0 };
            invalid.type = TKUI_SDL_EVENT_POINTER_MOVE;
            invalid.window = scene.window->native;
            invalid.buttons = TKUI_SDL_BUTTON_LEFT;
            invalid.x = FLT_MAX;
            invalid.y = 0;
            CHECK(route(&scene, &invalid) == TKUI_ERROR_ARGUMENT);
            CHECK(!app->data_drag.active && !app->data_drag.payload);
        }
        CHECK(pointer(&scene, TKUI_SDL_EVENT_POINTER_UP, source_x, source_y, 0) == TKUI_OK);
        tkui_test_fail_allocations_after(-1);
        CHECK(scene.events[5] == 1);
        if (outcome == 0 || outcome == 5)
        {
            CHECK(scene.events[4] == 1 && !scene.cancelled);
            CHECK(scene.drag_x[4] == 20 && scene.drag_y[4] == 20);
            CHECK(scene.drag_x[5] == source_x - scene.source->state.layout_bounds.left);
            CHECK(scene.drag_y[5] == source_y - scene.source->state.layout_bounds.top);
        }
        else
        {
            CHECK(scene.cancelled && scene.events[4] == (outcome == 3));
            CHECK((outcome != 2 && outcome != 3) || scene.action_fired);
        }
        CHECK(!app->data_drag.payload && !scene.window->input.captured);
        (void)SendMessageW(source_handle, WM_LBUTTONUP, 0, MAKELPARAM(0, 0));
        CHECK(SDL_CaptureMouse(false));
    }
cleanup:
    if (!receiver->state.dead)
    {
        tkui_window_destroy(receiver);
    }
    destroy_scene(&scene);
    return captured;
#else
    (void)app;
    (void)classic;
    (void)outcome;
    return 1;
#endif
}

/**
 * @brief Runs SDL tests of the transfer and local routing of two real windows.
 * @param argc The number of arguments; without group, all checks are performed.
 * @param argv argv[1] can be contract, snapshot, lifetime, queue or interwindow.
 * @return Zero for success, one for breach/leak, two for unknown group.
 */
int main(int argc, char **argv)
{
    tkui_app *app;
    size_t baseline = tkui_test_live_allocations();
    SDL_SetMainReady();
    if (argc > 1 && strcmp(argv[1], "contract") && strcmp(argv[1], "snapshot") &&
        strcmp(argv[1], "lifetime") && strcmp(argv[1], "queue") && strcmp(argv[1], "interwindow"))
    {
        return 2;
    }
    if (argc == 1 || !strcmp(argv[1], "queue"))
    {
        queue_case(-1);
        queue_case(0);
        queue_case(1);
        interwindow_queue_case();
    }
    app = tkui_app_create();
    CHECK(app);
    if (app)
    {
        if (argc == 1 || !strcmp(argv[1], "interwindow"))
        {
            interwindow_cases(app);
            {
                int classic, outcome;
                int native_ready = 1;
                for (classic = 0; classic < 2 && native_ready; ++classic)
                {
                    for (outcome = 0; outcome < 6 && native_ready; ++outcome)
                    {
                        native_ready = native_capture_case(app, classic, outcome);
                    }
                }
            }
        }
        if (argc == 1 || !strcmp(argv[1], "contract"))
        {
            flags_case(app);
            transfer_cases(app);
            coordinate_cases(app);
            foreign_owner_case(app);
            rejection_cases(app);
            excluded_parts_cases(app);
            parent_clip_case(app);
        }
        if (argc == 1 || !strcmp(argv[1], "snapshot"))
        {
            list_batch_cases(app);
            tree_batch_case(app);
            change_snapshot_case(app);
            external_cases(app);
            allocation_cases(app);
        }
        if (argc == 1 || !strcmp(argv[1], "lifetime"))
        {
            callback_lifetime_cases(app);
            cancellation_cases(app);
            leave_quit_cases(app);
        }
        tkui_app_destroy(app);
    }
    CHECK(tkui_test_live_allocations() == baseline);
    return failures ? 1 : 0;
}
