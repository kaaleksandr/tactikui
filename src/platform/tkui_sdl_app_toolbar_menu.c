/** @file tkui_sdl_app_toolbar_menu.c @brief An independent snapshot of the SDL Toolbar overflow. */
#include "tkui_sdl_app_toolbar_internal.h"
#ifdef TACTIK_SDL_APP_TEXT
#include "tkui_sdl_app_button_internal.h"
#include <tactik/core/tkui_menu_utf8.h>
#include <tactik/core/tkui_events.h>
#include <tactik/tkui_utf8.h>
#include <string.h>
#include <wchar.h>

/** @brief The route stores only permanent IDs; the payload text belongs to the snapshot. */
typedef struct toolbar_command
{
    struct toolbar_command *next;
    tkui_widget_id button, source;
    int proxy, item, command;
    tkui_menu_item_kind kind;
    void *data;
    wchar_t *text;
} toolbar_command;

/** @brief Independent model menus and routes before transferring the model to a hidden owner. */
typedef struct toolbar_snapshot
{
    tkui_menu_model model;
    toolbar_command *commands;
    unsigned signature;
} toolbar_snapshot;

/**
 * @brief Releases the snapshot after the last callback of its binding.
 * @param context The pass property of toolbar_snapshot is either NULL.
 * @return Nothing is returned; user data and source components are not released.
 */
static void toolbar_snapshot_destroy(void *context)
{
    toolbar_snapshot *snapshot = (toolbar_snapshot *)context;
    if (snapshot)
    {
        toolbar_command *command = snapshot->commands;
        while (command)
        {
            toolbar_command *next = command->next;
            tkui_free(command->text);
            tkui_free(command);
            command = next;
        }
        tkui_core_menu_model_dispose(&snapshot->model);
        tkui_free(snapshot);
    }
}

/**
 * @brief Adds an independent string and path before publishing a new popup.
 * @param snapshot Owner of the build snapshot, not NULL.
 * @param parent The proxy parent ID or -1 for the root.
 * @param item Borrowed valid classic string; copied, not NULL.
 * @param button The source button or NULL for the decorative separator.
 * @param source The default owner of the menu model or NULL for the basic button action.
 * @param original The permanent ID of the starting point or -1 for the main action.
 * @param added Mandatory proxy ID output; saved on error.
 * @return OK or MEMORY/model error; partial resources belong to snapshot.
 */
static tkui_status toolbar_snapshot_add(toolbar_snapshot *snapshot,
                                        int parent,
                                        const tkui_menu_item *item,
                                        const tkui_widget *button,
                                        const tkui_widget *source,
                                        int original,
                                        int *added)
{
    tkui_menu_item owned = { 0 };
    toolbar_command *command = NULL;
    tkui_status status;
    if (button)
    {
        command = (toolbar_command *)tkui_alloc(sizeof(*command));
        if (!command)
        {
            return TKUI_ERROR_MEMORY;
        }
        if (source && source != button && item->text)
        {
            size_t units = wcslen(item->text) + 1;
            command->text = (wchar_t *)tkui_alloc(units * sizeof(*command->text));
            if (!command->text)
            {
                tkui_free(command);
                return TKUI_ERROR_MEMORY;
            }
            memcpy(command->text, item->text, units * sizeof(*command->text));
        }
    }
    status = tkui_core_menu_item_copy(item, &owned);
    if (status == TKUI_OK)
    {
        status = tkui_core_menu_append_owned(&snapshot->model, parent, &owned, added);
    }
    tkui_core_menu_item_dispose(&owned);
    if (status != TKUI_OK)
    {
        if (command)
        {
            tkui_free(command->text);
            tkui_free(command);
        }
        return status;
    }
    if (command)
    {
        command->button = button->state.id;
        command->source = source ? source->state.id : TKUI_WIDGET_ID_NONE;
        command->proxy = *added;
        command->item = original;
        command->command = item->command_id;
        command->kind = item->kind;
        command->data = item->data;
        command->next = snapshot->commands;
        snapshot->commands = command;
    }
    return TKUI_OK;
}

/**
 * @brief Copy all live layers of the source model without recursive bypass.
 * @param snapshot Owner of the build snapshot, not NULL.
 * @param parent Proxy root of button subcommands, -1 allowed.
 * @param button The source live button, not NULL.
 * @param source The source MenuFlyout or the button itself for the built-in list is not NULL.
 * @return OK or MEMORY/FORMAT; parent is always created before children in the source model.
 */
static tkui_status toolbar_snapshot_tree(toolbar_snapshot *snapshot,
                                         int parent,
                                         const tkui_widget *button,
                                         const tkui_widget *source)
{
    int id;
    for (id = source->state.menu.first_alive; id >= 0;
         id = tkui_core_menu_node_at(&source->state.menu, id)->next_alive)
    {
        const tkui_menu_node *node = tkui_core_menu_node_at(&source->state.menu, id);
        tkui_menu_item item = node->item;
        int proxy_parent = parent, added;
        tkui_status status;
        if (node->parent >= 0)
        {
            const toolbar_command *route;
            for (route = snapshot->commands; route; route = route->next)
            {
                if (route->button == button->state.id && route->source == source->state.id &&
                    route->item == node->parent)
                {
                    break;
                }
            }
            if (!route)
            {
                return TKUI_ERROR_FORMAT;
            }
            proxy_parent = route->proxy;
        }
        item.enabled = item.enabled && tkui_core_tree_enabled(&tkui_sdl_app_tree, source);
        status = toolbar_snapshot_add(snapshot, proxy_parent, &item, button, source, id, &added);
        if (status != TKUI_OK)
        {
            return status;
        }
    }
    return TKUI_OK;
}

/**
 * @brief Copy the button caption as literal text, keeping the ampersands.
 * @param button A live button with UTF-8 model, not NULL.
 * @param result Required classic string owner output; NULL on failure.
 * @return OK or MEMORY; empty caption is replaced by tooltip or Command.
 */
static tkui_status toolbar_snapshot_caption(const tkui_widget *button, wchar_t **result)
{
    const char *text = tkui_label_model_text(button->button->model);
    char *escaped;
    size_t bytes, index, next = 0, units;
    *result = NULL;
    if (!text || !*text)
    {
        text = button->tooltip && *button->tooltip ? button->tooltip : "Command";
    }
    bytes = strlen(text);
    escaped = (char *)tkui_alloc(bytes * 2 + 1);
    if (!escaped)
    {
        return TKUI_ERROR_MEMORY;
    }
    for (index = 0; index < bytes; ++index)
    {
        escaped[next++] = text[index];
        if (text[index] == '&')
        {
            escaped[next++] = '&';
        }
    }
    escaped[next] = 0;
    units = tkui_utf8_to_wide(escaped, NULL, 0);
    *result = (wchar_t *)tkui_alloc(units * sizeof(**result));
    if (*result)
    {
        tkui_utf8_to_wide(escaped, *result, units);
    }
    tkui_free(escaped);
    return *result ? TKUI_OK : TKUI_ERROR_MEMORY;
}

/**
 * @brief Copy the main action, bookmark, and subcommand tree of a single hidden button.
 * @param snapshot Owner of the build snapshot, not NULL.
 * @param button A live, user-visible but overflow-hidden button, not NULL.
 * @return OK or memory/model error; the source model and processors remain unchanged.
 */
static tkui_status toolbar_snapshot_button(toolbar_snapshot *snapshot, tkui_widget *button)
{
    tkui_widget *source = tkui_button_get_menu(button);
    tkui_menu_item item = tkui_menu_item_default();
    wchar_t *caption;
    int parent = -1, added;
    int split =
        button->state.kind == TKUI_SPLIT_BUTTON || button->state.kind == TKUI_TOGGLE_SPLIT_BUTTON;
    int has_menu = source || tkui_sdl_app_button_menu_kind(button->state.kind);
    tkui_status status = toolbar_snapshot_caption(button, &caption);
    if (status != TKUI_OK)
    {
        return status;
    }
    item.text = caption;
    item.enabled = tkui_core_tree_enabled(&tkui_sdl_app_tree, button) &&
                   (!source || split || tkui_core_tree_enabled(&tkui_sdl_app_tree, source));
    if (has_menu)
    {
        item.kind = TKUI_MENU_SUBMENU;
        status = toolbar_snapshot_add(snapshot, -1, &item, NULL, NULL, -1, &parent);
    }
    if (status == TKUI_OK && (!has_menu || split))
    {
        item.kind = button->state.kind == TKUI_TOGGLE_BUTTON ||
                            button->state.kind == TKUI_TOGGLE_SPLIT_BUTTON
                        ? TKUI_MENU_CHECK
                        : TKUI_MENU_COMMAND;
        item.checked = button->state.checked != TKUI_UNCHECKED;
        status = toolbar_snapshot_add(snapshot, parent, &item, button, NULL, -1, &added);
        if (status == TKUI_OK && has_menu &&
            (source ? source->state.menu.first_root >= 0 : button->state.menu.first_root >= 0))
        {
            tkui_menu_item separator = tkui_menu_item_default();
            separator.kind = TKUI_MENU_SEPARATOR;
            status = toolbar_snapshot_add(snapshot, parent, &separator, NULL, NULL, -1, &added);
        }
    }
    tkui_free(caption);
    if (status == TKUI_OK && has_menu)
    {
        status = toolbar_snapshot_tree(snapshot, parent, button, source ? source : button);
    }
    return status;
}

/**
 * @brief Checks the validity of the source command and passes the already prepared payload.
 * @param event Independent UTF-8 payload proxy, not NULL; valid until returned.
 * @param context The borrowed snapshot, held binding until the end of the dispatch, is not NULL.
 * @return Returns nothing; outdated routes are skipped, callbacks allow deletion.
 */
static void toolbar_snapshot_event(tkui_event_utf8 *event, void *context)
{
    toolbar_snapshot *snapshot = (toolbar_snapshot *)context;
    toolbar_command *route;
    tkui_widget *bar = event->source->state.parent;
    tkui_widget *button, *source;
    tkui_window *window;
    tkui_binding *binding;
    tkui_status status;
    if (event->type != TKUI_MENU || !bar || bar->state.dead ||
        bar->state.tool_bar.overflow_menu_id != event->source->state.id ||
        bar->state.tool_bar.layout_signature != snapshot->signature ||
        !tkui_core_tree_enabled(&tkui_sdl_app_tree, bar) ||
        !tkui_core_tree_visible(&tkui_sdl_app_tree, bar, NULL, NULL))
    {
        return;
    }
    for (route = snapshot->commands; route && route->proxy != event->index; route = route->next)
    {
    }
    window = (tkui_window *)tkui_core_tree_root(&tkui_sdl_app_tree, bar);
    button = route ? (tkui_widget *)tkui_core_tree_find(&tkui_sdl_app_tree, window, route->button)
                   : NULL;
    if (!button || button->state.parent != bar || !button->state.visible ||
        !button->state.tool_bar.hidden || !tkui_core_tree_enabled(&tkui_sdl_app_tree, button))
    {
        return;
    }
    if (!route->source)
    {
        tkui_sdl_app_button_invoke(button);
        return;
    }
    source = (tkui_widget *)tkui_core_tree_find(&tkui_sdl_app_tree, window, route->source);
    if (!source || !tkui_core_tree_enabled(&tkui_sdl_app_tree, source) ||
        (source != button && button->state.button_menu_id != source->state.id) ||
        (source == button && tkui_button_get_menu(button)) ||
        !tkui_core_menu_selectable(&source->state.menu, route->item))
    {
        return;
    }
    {
        const tkui_menu_item *item =
            &tkui_core_menu_node_at(&source->state.menu, route->item)->item;
        if (item->kind != route->kind || item->command_id != route->command ||
            item->data != route->data ||
            (source != button &&
             ((!item->text != !route->text) || (item->text && wcscmp(item->text, route->text)))))
        {
            return;
        }
    }
    status = tkui_core_menu_command_apply(&source->state.menu, route->item);
    binding = source->state.binding;
    if (status == TKUI_OK && binding)
    {
        if (binding->handler_utf8)
        {
            tkui_event_utf8 forwarded = *event;
            forwarded.source = source;
            forwarded.value = route->command;
            forwarded.index = source == button ? -1 : route->item;
            forwarded.text = source == button ? NULL : event->text;
            forwarded.data = source == button ? NULL : route->data;
            tkui_events_dispatch_utf8(
                &source->state.app->state.dispatch_depth, binding, &forwarded);
        }
        else if (binding->handler)
        {
            tkui_event forwarded = { 0 };
            forwarded.type = TKUI_MENU;
            forwarded.source = source;
            forwarded.value = route->command;
            forwarded.index = source == button ? -1 : route->item;
            forwarded.text = source == button ? NULL : route->text;
            forwarded.data = source == button ? NULL : route->data;
            tkui_events_dispatch(&source->state.app->state.dispatch_depth, binding, &forwarded);
        }
    }
}

/**
 * @brief Builds a complete independent snapshot of the current hidden commands before calling the SDK.
 * @param bar Live UI thread panel, not NULL.
 * @param result Mandatory possessive output; NULL on failure.
 * @return OK or MEMORY/model error; unfinished image is released.
 */
static tkui_status toolbar_snapshot_create(tkui_widget *bar, toolbar_snapshot **result)
{
    toolbar_snapshot *snapshot = (toolbar_snapshot *)tkui_alloc(sizeof(*snapshot));
    tkui_widget *child;
    int has_item = 0, separator = 0;
    tkui_status status = TKUI_OK;
    *result = NULL;
    if (!snapshot)
    {
        return TKUI_ERROR_MEMORY;
    }
    tkui_core_menu_model_init(&snapshot->model);
    snapshot->signature = bar->state.tool_bar.layout_signature;
    for (child = bar->state.first_child; child && status == TKUI_OK; child = child->state.next)
    {
        if (child->state.dead || !child->state.visible || child->state.tool_bar.internal)
        {
            continue;
        }
        if (child->state.tool_bar.separator && has_item)
        {
            separator = 1;
        }
        else if (tkui_core_button_is_kind(child->state.kind) && child->state.tool_bar.hidden)
        {
            if (separator)
            {
                tkui_menu_item item = tkui_menu_item_default();
                int added;
                item.kind = TKUI_MENU_SEPARATOR;
                status = toolbar_snapshot_add(snapshot, -1, &item, NULL, NULL, -1, &added);
            }
            if (status == TKUI_OK)
            {
                status = toolbar_snapshot_button(snapshot, child);
            }
            has_item = 1;
            separator = 0;
        }
    }
    if (status != TKUI_OK)
    {
        toolbar_snapshot_destroy(snapshot);
        return status;
    }
    *result = snapshot;
    return TKUI_OK;
}

/**
 * @brief Disconnects an old or failed hidden owner after stopping its popup.
 * @param menu Live MenuFlyout child under dispatch_depth, not NULL.
 * @return OK or SDK error; collector releases binding/model after external callback.
 */
static tkui_status toolbar_menu_retire(tkui_widget *menu)
{
    tkui_app *app = menu->state.app;
    tkui_sdl_app_sdk_guard guard = tkui_sdl_app_sdk_enter(app);
    tkui_status status = tkui_sdl_app_menu_cancel(menu);
    if (status == TKUI_OK)
    {
        tkui_core_tree_detach(&tkui_sdl_app_tree, menu, 1);
        status = tkui_sdl_app_retire_subtree(menu);
    }
    tkui_sdl_app_sdk_leave(app, guard);
    return status;
}
#endif

/**
 * @brief Opens a fully prepared menu of hidden commands under the service button.
 * @param widget Live visible available UI thread panel, not NULL; outside of update package.
 * @return OK or ARGUMENT/MEMORY/PLATFORM/UNSUPPORTED; OOM preparation keeps the old menu.
 */
tkui_status tkui_tool_bar_show_overflow(tkui_widget *widget)
{
    tkui_status status = tkui_sdl_app_widget_check(widget);
    tkui_widget *button;
    tkui_window *window;
    if (status != TKUI_OK)
    {
        return status;
    }
    window = (tkui_window *)tkui_core_tree_root(&tkui_sdl_app_tree, widget);
    if (widget->state.kind != TKUI_TOOL_BAR || window->state.update_depth ||
        !widget->state.tool_bar.overflow_count ||
        !tkui_core_tree_enabled(&tkui_sdl_app_tree, widget) ||
        !tkui_core_tree_visible(&tkui_sdl_app_tree, widget, NULL, NULL))
    {
        return tkui_sdl_app_remember(widget->state.app, TKUI_ERROR_ARGUMENT);
    }
    button = tkui_tool_bar_get_overflow_button(widget);
    if (!button || !button->state.layout_placed || !button->state.enabled)
    {
        return tkui_sdl_app_remember(widget->state.app, TKUI_ERROR_ARGUMENT);
    }
#ifdef TACTIK_SDL_APP_TEXT
    {
        tkui_app *app = widget->state.app;
        toolbar_snapshot *snapshot;
        tkui_widget *menu = NULL;
        tkui_widget_id old_id = widget->state.tool_bar.overflow_menu_id;
        status = toolbar_snapshot_create(widget, &snapshot);
        if (status != TKUI_OK)
        {
            return tkui_sdl_app_remember(app, status);
        }
        tkui_sdl_app_dispatch_begin(app);
        menu = tkui_menu(widget);
        if (!menu)
        {
            status = tkui_app_last_status(app);
            if (status == TKUI_OK)
            {
                /* Do not publish the menu ID if the factory did not return the handle. */
                status = TKUI_ERROR_MEMORY;
            }
        }
        else
        {
            status = tkui_on_event_utf8(
                menu, toolbar_snapshot_event, snapshot, toolbar_snapshot_destroy);
            if (status == TKUI_OK)
            {
                /* Binding owns the routes; the model is passed without re-copying the strings. */
                tkui_core_menu_model_dispose(&menu->state.menu);
                menu->state.menu = snapshot->model;
                tkui_core_menu_model_init(&snapshot->model);
                menu->state.style = widget->state.style;
                snapshot = NULL;
                status = tkui_menu_show(menu, button);
            }
        }
        if (status == TKUI_OK)
        {
            tkui_widget *old =
                (tkui_widget *)tkui_core_tree_find(&tkui_sdl_app_tree, window, old_id);
            widget->state.tool_bar.overflow_menu_id = menu->state.id;
            if (old)
            {
                status = toolbar_menu_retire(old);
            }
        }
        else if (menu)
        {
            toolbar_menu_retire(menu);
        }
        toolbar_snapshot_destroy(snapshot);
        return tkui_sdl_app_dispatch_end(app, status);
    }
#else
    return tkui_sdl_app_remember(widget->state.app, TKUI_ERROR_UNSUPPORTED);
#endif
}
