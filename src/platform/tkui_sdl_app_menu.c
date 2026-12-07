/** @file tkui_sdl_app_menu.c @brief Public SDL Menu model and classic/UTF-8 command properties. */
#include "tkui_sdl_app_internal.h"
#ifdef TACTIK_SDL_APP_TEXT
#include "tkui_sdl_app_menu_bar_internal.h"
#endif
#include <tactik/core/tkui_menu_utf8.h>
#include <tactik/tkui_unicode.h>
#include <tactik/tkui_utf8.h>
#include <string.h>
#include <wchar.h>

/**
 * @brief Checks access to the custom command list of the composer button before reading the model.
 * @param widget Borrowed live SDL UI thread button or NULL.
 * @return OK or ARGUMENT/THREAD; without text resources, the composed button cannot be created.
 */
static tkui_status button_commands_check(const tkui_widget *widget)
{
    tkui_status status = tkui_sdl_app_button_check(widget);
    if (status == TKUI_OK && !tkui_sdl_app_button_menu_kind(widget->state.kind))
    {
        status = tkui_sdl_app_remember(widget->state.app, TKUI_ERROR_ARGUMENT);
    }
    return status;
}

/**
 * @brief Accepts the pre-copied command after reserving storage and closing the popup.
 * @param widget Verified live composer button of UI thread; not NULL.
 * @param item An independent self-copy; consumed on success, released on failure.
 * @return The command index is zero or -1; OOM preparation saves the list and open panel.
 */
static int button_commands_append(tkui_widget *widget, tkui_menu_item *item)
{
    int id = -1;
    tkui_status status = tkui_core_menu_prepare_append(&widget->state.menu, -1);
    if (status == TKUI_OK)
    {
        status = tkui_sdl_app_menu_cancel_branch(widget);
    }
    if (status == TKUI_OK)
    {
        status = tkui_core_menu_append_owned(&widget->state.menu, -1, item, &id);
    }
    tkui_core_menu_item_dispose(item);
    tkui_sdl_app_remember(widget->state.app, status);
    return status == TKUI_OK ? id : -1;
}

/**
 * @brief Copy the UTF-8 caption of the built-in command without changing the button caption.
 * @param widget Live DropDown/Split/ToggleSplit button of UI thread; not NULL.
 * @param text Strict UTF-8 up to 65536 bytes with zero; not NULL, copied.
 * @param data The commands' borrowed data is either NULL; the library does not release it.
 * @return Serial index either -1 with ARGUMENT/FORMAT/MEMORY/THREAD in app.
 */
int tkui_button_add_command_utf8(tkui_widget *widget, const char *text, void *data)
{
    tkui_menu_item_utf8 source = tkui_menu_item_default_utf8();
    tkui_menu_item item = { 0 };
    tkui_status status = button_commands_check(widget);
    if (status != TKUI_OK)
    {
        return -1;
    }
    if (!text || !tkui_utf8_validate(text))
    {
        tkui_sdl_app_remember(widget->state.app, TKUI_ERROR_ARGUMENT);
        return -1;
    }
    if (strlen(text) > 65536)
    {
        tkui_sdl_app_remember(widget->state.app, TKUI_ERROR_FORMAT);
        return -1;
    }
    source.text = text;
    source.data = data;
    source.command_id = widget->state.menu.item_count;
    status = tkui_core_menu_item_from_utf8(&source, &item);
    if (status != TKUI_OK)
    {
        tkui_sdl_app_remember(widget->state.app, status);
        return -1;
    }
    return button_commands_append(widget, &item);
}

/**
 * @brief Copy the classic caption of the command without Win32 and locale dependencies.
 * @param widget Live composed UI thread button; not NULL.
 * @param text UTF-16 Windows/Linux scalars, up to 65536 UTF-8 bytes; non-NULL, copied.
 * @param data The borrowed command data is either NULL; ownership is retained by the caller.
 * @return Index from zero or -1; incorrect Unicode and OOM keep the previous list/popup.
 */
int tkui_button_add_command(tkui_widget *widget, const wchar_t *text, void *data)
{
    tkui_menu_item source = tkui_menu_item_default(), item = { 0 };
    tkui_status status = button_commands_check(widget);
    size_t bytes;
    if (status != TKUI_OK)
    {
        return -1;
    }
    bytes = tkui_wide_to_utf8(text, NULL, 0);
    if (!bytes || bytes > 65537)
    {
        tkui_sdl_app_remember(widget->state.app, bytes ? TKUI_ERROR_FORMAT : TKUI_ERROR_ARGUMENT);
        return -1;
    }
    source.text = text;
    source.data = data;
    source.command_id = widget->state.menu.item_count;
    status = tkui_core_menu_item_copy(&source, &item);
    if (status != TKUI_OK)
    {
        tkui_sdl_app_remember(widget->state.app, status);
        return -1;
    }
    return button_commands_append(widget, &item);
}

/**
 * @brief Closes the button list and releases the commands, starting new indexes from scratch.
 * @param widget Live composed UI thread button; not NULL.
 * @return OK or check/SDK error; data not released, no events.
 */
tkui_status tkui_button_clear_commands(tkui_widget *widget)
{
    tkui_status status = button_commands_check(widget);
    if (status != TKUI_OK)
    {
        return status;
    }
    status = tkui_sdl_app_menu_cancel_branch(widget);
    if (status == TKUI_OK)
    {
        tkui_core_menu_model_dispose(&widget->state.menu);
    }
    return tkui_sdl_app_remember(widget->state.app, status);
}

/**
 * @brief Reads the number of built-in commands without allocating memory.
 * @param widget Live composed UI thread button or NULL to check for error.
 * @return The number of commands or 0 on error; the index after clear starts from zero again.
 */
int tkui_button_get_command_count(const tkui_widget *widget)
{
    if (button_commands_check(widget) != TKUI_OK)
    {
        return 0;
    }
    tkui_sdl_app_remember(widget->state.app, TKUI_OK);
    return widget->state.menu.item_count;
}

/**
 * @brief Addresses an existing command after checking the thread, type, and index.
 * @param widget Borrowed live composed UI thread button or NULL.
 * @param index The command index from 0 to count-1; other values are ignored.
 * @return Borrowing properties before changing the list or NULL with error in the app.
 */
static const tkui_menu_item *button_command_at(const tkui_widget *widget, int index)
{
    if (button_commands_check(widget) != TKUI_OK)
    {
        return NULL;
    }
    if (!tkui_core_menu_has_item(&widget->state.menu, index))
    {
        tkui_sdl_app_remember(widget->state.app, TKUI_ERROR_ARGUMENT);
        return NULL;
    }
    tkui_sdl_app_remember(widget->state.app, TKUI_OK);
    return &tkui_core_menu_node_at(&widget->state.menu, index)->item;
}

/**
 * @brief Copy the caption of the built-in command in the classic encoding platform.
 * @param widget Live composed UI thread button; not NULL.
 * @param index The command index is 0..count-1.
 * @param buffer Output without intersection with caption or NULL for counting.
 * @param capacity Capacity in wchar_t with zero; small buffer is not changed, NULL is ignored.
 * @return Required wchar_t with zero or 0 on error; no allocations.
 */
size_t tkui_button_get_command_text(const tkui_widget *widget,
                                    int index,
                                    wchar_t *buffer,
                                    size_t capacity)
{
    const tkui_menu_item *item = button_command_at(widget, index);
    size_t required;
    if (!item)
    {
        return 0;
    }
    required = wcslen(item->text) + 1;
    if (buffer && capacity >= required)
    {
        memcpy(buffer, item->text, required * sizeof(*buffer));
    }
    return required;
}

/**
 * @brief Copy the caption of the built-in command to strict UTF-8.
 * @param widget Live composed UI thread button; not NULL.
 * @param index The command index is 0..count-1.
 * @param buffer Output without intersection with caption or NULL for counting.
 * @param capacity Available bytes with zero; small buffer is not changed, NULL is ignored.
 * @return Required bytes with zero or 0 on error; no allocations.
 */
size_t tkui_button_get_command_text_utf8(const tkui_widget *widget,
                                         int index,
                                         char *buffer,
                                         size_t capacity)
{
    const tkui_menu_item *item = button_command_at(widget, index);
    return item ? tkui_wide_to_utf8(item->text, buffer, capacity) : 0;
}

/**
 * @brief Returns the borrowed command data without changing ownership.
 * @param widget Live composed UI thread button; not NULL.
 * @param index The command index is 0..count-1.
 * @return Saved data or NULL in case of no data/error; status varies by case.
 */
void *tkui_button_get_command_data(const tkui_widget *widget, int index)
{
    const tkui_menu_item *item = button_command_at(widget, index);
    return item ? item->data : NULL;
}

/**
 * @brief Tests the live SDL Menu model and UI thread before reading items and transforming strings.
 * @param menu Borrowed menu handle or NULL; ownership does not change.
 * @return OK or ARGUMENT/THREAD/PLATFORM; the reason is saved in the app if access is allowed.
 */
static tkui_status menu_check(const tkui_widget *menu)
{
    tkui_status status = tkui_sdl_app_widget_check((tkui_widget *)menu);
    if (status == TKUI_OK && menu->state.kind != TKUI_MENU_FLYOUT &&
        menu->state.kind != TKUI_MENU_BAR)
    {
        return tkui_sdl_app_remember(menu->state.app, TKUI_ERROR_ARGUMENT);
    }
    return status;
}

#ifdef TACTIK_SDL_APP_TEXT
/** @brief The view of the prepared change of the independent copy of the MenuBar model. */
enum
{
    BAR_MODEL_ADD,
    BAR_MODEL_SET,
    BAR_MODEL_REMOVE,
    BAR_MODEL_CLEAR
};

/**
 * @brief Modify the independent copy and publish it with the new snapshot/layout.
 * @param menu Verified live MenuBar UI thread; not NULL.
 * @param operation ADD/SET/REMOVE/CLEAR; arguments checked by caller.
 * @param id For ADD — parent ID, SET/REMOVE — item ID, CLEAR ignores.
 * @param item Borrowed properties ADD/SET; NULL for REMOVE/CLEAR.
 * @param added Optional output of new ID ADD, saved in case of error.
 * @return OK or error; the original model and drawing are saved at TUI OOM.
 */
static tkui_status bar_model_change(
    tkui_widget *menu, int operation, int id, const tkui_menu_item *item, int *added)
{
    tkui_menu_model candidate;
    tkui_menu_item copy = { 0 };
    tkui_status status;
    int next_id = -1;
    tkui_core_menu_model_init(&candidate);
    status = tkui_core_menu_model_clone(&menu->state.menu, &candidate);
    if (status == TKUI_OK && item)
    {
        status = tkui_core_menu_item_copy(item, &copy);
    }
    if (status == TKUI_OK)
    {
        switch (operation)
        {
            case BAR_MODEL_ADD:
                status = tkui_core_menu_append_owned(&candidate, id, &copy, &next_id);
                break;
            case BAR_MODEL_SET:
                status = tkui_core_menu_replace_owned(&candidate, id, &copy);
                break;
            case BAR_MODEL_REMOVE:
                status = tkui_core_menu_remove(&candidate, id);
                break;
            case BAR_MODEL_CLEAR:
                tkui_core_menu_clear(&candidate);
                break;
        }
    }
    if (status == TKUI_OK)
    {
        status = tkui_sdl_app_menu_bar_publish(menu, &candidate);
    }
    if (status == TKUI_OK && added)
    {
        *added = next_id;
    }
    tkui_core_menu_item_dispose(&copy);
    tkui_core_menu_model_dispose(&candidate);
    return tkui_sdl_app_remember(menu->state.app, status);
}
#endif

/**
 * @brief Prepares classic properties and storage before closing popup and adding item without event.
 * @param menu Live SDL Menu UI thread; not NULL, owns new lines.
 * @param parent_item_id Live SUBMENU ID or -1 for root, depth limited to 31.
 * @param item Borrowing properties; not NULL, NULL strings mean empty, data is borrowed.
 * @return New permanent ID or -1; check/memory/SDK error saves items and ID.
 */
int tkui_menu_add_item(tkui_widget *menu, int parent_item_id, const tkui_menu_item *item)
{
    tkui_menu_item copy;
    tkui_status status = menu_check(menu);
    int id = -1;
    if (status != TKUI_OK)
    {
        return -1;
    }
    if (!item || item->kind < TKUI_MENU_COMMAND || item->kind > TKUI_MENU_RADIO)
    {
        tkui_sdl_app_remember(menu->state.app, TKUI_ERROR_ARGUMENT);
        return -1;
    }
    status = tkui_core_menu_can_append(&menu->state.menu, parent_item_id);
#ifdef TACTIK_SDL_APP_TEXT
    if (status == TKUI_OK && menu->state.kind == TKUI_MENU_BAR)
    {
        bar_model_change(menu, BAR_MODEL_ADD, parent_item_id, item, &id);
        return id;
    }
#endif
    if (status == TKUI_OK)
    {
        status = tkui_core_menu_item_copy(item, &copy);
        if (status == TKUI_OK)
        {
            status = tkui_core_menu_prepare_append(&menu->state.menu, parent_item_id);
            if (status == TKUI_OK)
            {
                status = tkui_sdl_app_menu_cancel(menu);
            }
            if (status == TKUI_OK)
            {
                status = tkui_core_menu_append_owned(&menu->state.menu, parent_item_id, &copy, &id);
            }
            if (status != TKUI_OK)
            {
                tkui_core_menu_item_dispose(&copy);
            }
        }
    }
    tkui_sdl_app_remember(menu->state.app, status);
    return id;
}

/**
 * @brief Prepares classic properties before closing popup and replaces item without changing kind/ID/event.
 * @param menu Live SDL Menu UI thread; not NULL.
 * @param item_id The live item ID.
 * @param item Borrowing properties from the old kind; not NULL, strings are copied, data is borrowed.
 * @return OK or check/memory/SDK error; failure saves the previous item and radio group.
 */
tkui_status tkui_menu_set_item(tkui_widget *menu, int item_id, const tkui_menu_item *item)
{
    tkui_menu_item copy;
    tkui_status status = menu_check(menu);
    if (status != TKUI_OK)
    {
        return status;
    }
    if (!item || !tkui_core_menu_has_item(&menu->state.menu, item_id) ||
        item->kind != tkui_core_menu_node_at(&menu->state.menu, item_id)->item.kind)
    {
        return tkui_sdl_app_remember(menu->state.app, TKUI_ERROR_ARGUMENT);
    }
#ifdef TACTIK_SDL_APP_TEXT
    if (menu->state.kind == TKUI_MENU_BAR)
    {
        return bar_model_change(menu, BAR_MODEL_SET, item_id, item, NULL);
    }
#endif
    status = tkui_core_menu_item_copy(item, &copy);
    if (status == TKUI_OK)
    {
        status = tkui_sdl_app_menu_cancel(menu);
        if (status == TKUI_OK)
        {
            status = tkui_core_menu_replace_owned(&menu->state.menu, item_id, &copy);
        }
        if (status != TKUI_OK)
        {
            tkui_core_menu_item_dispose(&copy);
        }
    }
    return tkui_sdl_app_remember(menu->state.app, status);
}

/**
 * @brief Returns the borrowed classic properties until the next model change/window deletion.
 * @param menu Live SDL Menu UI thread; not NULL.
 * @param item_id The live item ID.
 * @param item Mandatory exit without transfer of possession; retained on refusal.
 * @return OK or ARGUMENT/THREAD; strings and data cannot be released.
 */
tkui_status tkui_menu_get_item(const tkui_widget *menu, int item_id, tkui_menu_item *item)
{
    tkui_status status = menu_check(menu);
    if (status != TKUI_OK)
    {
        return status;
    }
    if (!item || !tkui_core_menu_has_item(&menu->state.menu, item_id))
    {
        return tkui_sdl_app_remember(menu->state.app, TKUI_ERROR_ARGUMENT);
    }
    *item = tkui_core_menu_node_at(&menu->state.menu, item_id)->item;
    return tkui_sdl_app_remember(menu->state.app, TKUI_OK);
}

/**
 * @brief Reads the number of live teams of all levels without allocations.
 * @param menu Live SDL Menu UI thread or NULL to check for errors.
 * @return Number of items or 0 in case of error; the reason is stored in the available app.
 */
int tkui_menu_get_item_count(const tkui_widget *menu)
{
    if (menu_check(menu) != TKUI_OK)
    {
        return 0;
    }
    tkui_sdl_app_remember(menu->state.app, TKUI_OK);
    return menu->state.menu.item_count;
}

/**
 * @brief Reads the permanent ID of the parent without bypassing the UI tree.
 * @param menu Live SDL Menu UI thread; not NULL.
 * @param item_id The live item ID.
 * @return SUBMENU ID or -1 for root/error; the error cause is differentiated by the last_status app.
 */
int tkui_menu_get_parent_item_id(const tkui_widget *menu, int item_id)
{
    tkui_menu_item ignored;
    if (tkui_menu_get_item(menu, item_id, &ignored) != TKUI_OK)
    {
        return -1;
    }
    return tkui_core_menu_node_at(&menu->state.menu, item_id)->parent;
}

/**
 * @brief Atomically deletes the branch by updating the visible MenuBar or closing the MenuFlyout without events.
 * @param menu Live SDL Menu UI thread; not NULL.
 * @param item_id The live root ID of the branch being deleted.
 * @return OK or check/memory/SDK error; other IDs are saved, data is not released.
 */
tkui_status tkui_menu_remove_item(tkui_widget *menu, int item_id)
{
    tkui_status status = menu_check(menu);
    if (status != TKUI_OK)
    {
        return status;
    }
    if (!tkui_core_menu_has_item(&menu->state.menu, item_id))
    {
        return tkui_sdl_app_remember(menu->state.app, TKUI_ERROR_ARGUMENT);
    }
#ifdef TACTIK_SDL_APP_TEXT
    if (menu->state.kind == TKUI_MENU_BAR)
    {
        return bar_model_change(menu, BAR_MODEL_REMOVE, item_id, NULL, NULL);
    }
#endif
    status = tkui_sdl_app_menu_cancel(menu);
    if (status == TKUI_OK)
    {
        status = tkui_core_menu_remove(&menu->state.menu, item_id);
    }
    return tkui_sdl_app_remember(menu->state.app, status);
}

/**
 * @brief Closes the popup and cleans the model without re-using the issued IDs.
 * @param menu Live SDL Menu UI thread; not NULL, re-cleaning allowed.
 * @return OK or check/SDK error; on success array/strings are released, data is borrowed.
 */
tkui_status tkui_menu_clear(tkui_widget *menu)
{
    tkui_status status = menu_check(menu);
    if (status != TKUI_OK)
    {
        return status;
    }
#ifdef TACTIK_SDL_APP_TEXT
    if (menu->state.kind == TKUI_MENU_BAR)
    {
        return bar_model_change(menu, BAR_MODEL_CLEAR, -1, NULL, NULL);
    }
#endif
    status = tkui_sdl_app_menu_cancel(menu);
    if (status != TKUI_OK)
    {
        return tkui_sdl_app_remember(menu->state.app, status);
    }
    tkui_core_menu_clear(&menu->state.menu);
    return tkui_sdl_app_remember(menu->state.app, TKUI_OK);
}

/**
 * @brief Converts UTF-8 properties before calling the general classic add with copy.
 * @param menu Live SDL Menu UI thread; not NULL, has successful item.
 * @param parent_item_id SUBMENU ID or -1 for root.
 * @param item Required borrowed strict UTF-8 properties; data borrowed.
 * @return New ID or -1; Unicode/memory errors keep the old model.
 */
int tkui_menu_add_item_utf8(tkui_widget *menu, int parent_item_id, const tkui_menu_item_utf8 *item)
{
    tkui_menu_item wide;
    tkui_status status = menu_check(menu);
    int id = -1;
    if (status != TKUI_OK)
    {
        return -1;
    }
    status = tkui_core_menu_item_from_utf8(item, &wide);
    if (status != TKUI_OK)
    {
        tkui_sdl_app_remember(menu->state.app, status);
        return -1;
    }
    id = tkui_menu_add_item(menu, parent_item_id, &wide);
    tkui_core_menu_item_dispose(&wide);
    return id;
}

/**
 * @brief Atomically replaces properties from strict UTF-8 strings without events.
 * @param menu Live SDL Menu UI thread; not NULL.
 * @param item_id The ID of the live item of the previous kind.
 * @param item Required borrowed UTF-8 properties; strings are copied, data is borrowed.
 * @return OK or ARGUMENT/THREAD/MEMORY; error saves old strings/markers.
 */
tkui_status tkui_menu_set_item_utf8(tkui_widget *menu, int item_id, const tkui_menu_item_utf8 *item)
{
    tkui_menu_item wide;
    tkui_status status = menu_check(menu);
    if (status != TKUI_OK)
    {
        return status;
    }
    status = tkui_core_menu_item_from_utf8(item, &wide);
    if (status != TKUI_OK)
    {
        return tkui_sdl_app_remember(menu->state.app, status);
    }
    status = tkui_menu_set_item(menu, item_id, &wide);
    tkui_core_menu_item_dispose(&wide);
    return status;
}

/**
 * @brief Returns a custom UTF-8 snapshot, independent of the subsequent changes/deletions of the window.
 * @param menu Live SDL Menu UI thread; not NULL.
 * @param item_id The live item ID.
 * @param snapshot Requires a null/own previous snapshot; error preserves it.
 * @return OK or ARGUMENT/THREAD/MEMORY; success to clear tkui_menu_item_snapshot_clear_utf8.
 */
tkui_status tkui_menu_get_item_utf8(const tkui_widget *menu,
                                    int item_id,
                                    tkui_menu_item_snapshot_utf8 *snapshot)
{
    tkui_menu_item item;
    tkui_status status = tkui_menu_get_item(menu, item_id, &item);
    if (status != TKUI_OK)
    {
        return status;
    }
    return tkui_sdl_app_remember(menu->state.app, tkui_core_menu_item_to_utf8(&item, snapshot));
}

/**
 * @brief Binds the missing menu ID to a component of the same application and logical window.
 * @param widget The live owner of the UI thread; not NULL.
 * @param menu Live MenuFlyout of the same window or NULL to remove the binding.
 * @param button A non-zero value requires a button family and selects button binding.
 * @return OK or ARGUMENT/THREAD; error retains previous ID, no memory is allocated.
 */
static tkui_status menu_attach(tkui_widget *widget, tkui_widget *menu, int button)
{
    tkui_status status = tkui_sdl_app_widget_check(widget);
    if (status != TKUI_OK)
    {
        return status;
    }
    if ((button && !tkui_core_button_is_kind(widget->state.kind)) ||
        (menu && (menu_check(menu) != TKUI_OK || menu->state.app != widget->state.app ||
                  tkui_core_tree_root(&tkui_sdl_app_tree, menu) !=
                      tkui_core_tree_root(&tkui_sdl_app_tree, widget))))
    {
        return tkui_sdl_app_remember(widget->state.app, TKUI_ERROR_ARGUMENT);
    }
    if (button)
    {
        widget->state.button_menu_id = menu ? menu->state.id : TKUI_WIDGET_ID_NONE;
    }
    else
    {
        widget->state.context_menu_id = menu ? menu->state.id : TKUI_WIDGET_ID_NONE;
    }
    return tkui_sdl_app_remember(widget->state.app, TKUI_OK);
}

/**
 * @brief Assigns a custom context menu without transferring ownership of the model.
 * @param widget Live SDL component of the UI thread; not NULL.
 * @param menu Live MenuFlyout of the same application/window or NULL to unbind.
 * @return OK or ARGUMENT/THREAD; no allocations, old binding is retained on failure.
 */
tkui_status tkui_set_context_menu(tkui_widget *widget, tkui_widget *menu)
{
    return menu_attach(widget, menu, 0);
}

/**
 * @brief Assigns the command menu to the button by the permanently failed ID.
 * @param widget Live SDL UI thread button; not NULL, other types are rejected.
 * @param menu Live MenuFlyout of the same application/window or NULL to unbind.
 * @return OK or ARGUMENT/THREAD; memory is not allocated, wrong target retains binding.
 */
tkui_status tkui_button_set_menu(tkui_widget *widget, tkui_widget *menu)
{
    return menu_attach(widget, menu, 1);
}

/**
 * @brief Allows a permanent ID in the same logical window without holding the removed model.
 * @param widget A live component of the UI thread; not NULL.
 * @param button A non-zero value selects a button binding and requires a button family.
 * @return Borrowed live MenuFlyout or NULL on missing/error; no memory allocated.
 */
static tkui_widget *menu_attached(const tkui_widget *widget, int button)
{
    tkui_widget_id id;
    tkui_widget *menu = NULL;
    tkui_status status = tkui_sdl_app_widget_check((tkui_widget *)widget);
    if (status != TKUI_OK)
    {
        return NULL;
    }
    if (button && !tkui_core_button_is_kind(widget->state.kind))
    {
        tkui_sdl_app_remember(widget->state.app, TKUI_ERROR_ARGUMENT);
        return NULL;
    }
    id = button ? widget->state.button_menu_id : widget->state.context_menu_id;
    if (id)
    {
        menu = (tkui_widget *)tkui_core_tree_find(
            &tkui_sdl_app_tree, tkui_core_tree_root(&tkui_sdl_app_tree, widget), id);
    }
    tkui_sdl_app_remember(widget->state.app, TKUI_OK);
    return menu && menu->state.kind == TKUI_MENU_FLYOUT ? menu : NULL;
}

/**
 * @brief Reads its own context binding without looking in the parent.
 * @param widget Live SDL component of the UI thread; not NULL.
 * @return Borrowed MenuFlyout or NULL if no live ID/error.
 */
tkui_widget *tkui_get_context_menu(const tkui_widget *widget)
{
    return menu_attached(widget, 0);
}

/**
 * @brief Reads the attached button menu model without ownership and allocations.
 * @param widget Live SDL UI thread button; not NULL.
 * @return Borrowed MenuFlyout or NULL if no live ID/error.
 */
tkui_widget *tkui_button_get_menu(const tkui_widget *widget)
{
    return menu_attached(widget, 1);
}
