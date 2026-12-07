/** @file tkui_menu_model.c @brief General navigation and rules of hierarchical menu commands. */
#include "tkui_menu_model.h"
#include <string.h>
#include <wchar.h>
#include <limits.h>

enum
{
    TKUI_MENU_MAX_DEPTH = 32
};

/**
 * @brief Specifies an empty repository and sentinel links without ownership of system resources.
 * @param model An uninitialized mandatory record without its own array/string.
 * @return Returns nothing; first ID is 0, all strings are empty (-1).
 */
void tkui_core_menu_model_init(tkui_menu_model *model)
{
    memset(model, 0, sizeof(*model));
    model->first_alive = model->last_alive = -1;
    model->first_root = model->last_root = -1;
}

/**
 * @brief Returns an available command with empty borrowed string letters.
 * @return Initial properties without own memory; kind COMMAND, enabled 1, checked/data 0.
 */
tkui_menu_item tkui_menu_item_default(void)
{
    tkui_menu_item item;
    memset(&item, 0, sizeof(item));
    item.kind = TKUI_MENU_COMMAND;
    item.text = L"";
    item.icon_text = L"";
    item.shortcut_text = L"";
    item.enabled = 1;
    return item;
}

/**
 * @brief Copy the platform wchar_t string without Windows SDK and locale.
 * @param text A borrowed null-terminated string or NULL for empty.
 * @return Custom copy for tkui_free or NULL when SIZE_MAX/memory overrun is exceeded.
 */
static wchar_t *menu_string_copy(const wchar_t *text)
{
    size_t units;
    wchar_t *result;
    if (!text)
    {
        text = L"";
    }
    units = wcslen(text);
    if (units >= SIZE_MAX / sizeof(*result))
    {
        return NULL;
    }
    result = (wchar_t *)tkui_alloc((units + 1) * sizeof(*result));
    if (result)
    {
        memcpy(result, text, (units + 1) * sizeof(*result));
    }
    return result;
}

/**
 * @brief Prepares stable ID/data/text without changing the logical tag.
 * @param model Borrowing valid model or NULL to check the argument.
 * @param id Live ID enabled COMMAND/CHECK/RADIO.
 * @param command Mandatory null or its own previous payload; error retains it.
 * @return OK or ARGUMENT/MEMORY; the previous text is released only after complete success.
 */
tkui_status tkui_core_menu_command_prepare(const tkui_menu_model *model,
                                           int id,
                                           tkui_menu_command *command)
{
    tkui_menu_command next;
    const tkui_menu_node *node;
    if (!command || !tkui_core_menu_selectable(model, id))
    {
        return TKUI_ERROR_ARGUMENT;
    }
    node = tkui_core_menu_node_at(model, id);
    if (node->item.kind != TKUI_MENU_COMMAND && node->item.kind != TKUI_MENU_CHECK &&
        node->item.kind != TKUI_MENU_RADIO)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    next.text = menu_string_copy(node->item.text);
    if (!next.text)
    {
        return TKUI_ERROR_MEMORY;
    }
    next.item_id = id;
    next.command_id = node->item.command_id;
    next.data = node->item.data;
    tkui_core_menu_command_dispose(command);
    *command = next;
    return TKUI_OK;
}

/**
 * @brief Performs the logical action of the command without referring to the popup and the user code.
 * @param model Required a modifiable valid model or NULL to check the argument.
 * @param id Live ID enabled COMMAND/CHECK/RADIO.
 * @return OK or ARGUMENT; CHECK is switched, RADIO is selected in its parent/group area.
 */
tkui_status tkui_core_menu_command_apply(tkui_menu_model *model, int id)
{
    tkui_menu_node *node;
    if (!tkui_core_menu_selectable(model, id))
    {
        return TKUI_ERROR_ARGUMENT;
    }
    node = tkui_core_menu_node_at(model, id);
    if (node->item.kind != TKUI_MENU_COMMAND && node->item.kind != TKUI_MENU_CHECK &&
        node->item.kind != TKUI_MENU_RADIO)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    if (node->item.kind == TKUI_MENU_CHECK)
    {
        node->item.checked = !node->item.checked;
    }
    else if (node->item.kind == TKUI_MENU_RADIO)
    {
        node->item.checked = 1;
        tkui_core_menu_radio_group(model, id);
    }
    return TKUI_OK;
}

/**
 * @brief Releases the independent command text and discards the missing data.
 * @param command Null/own old payload or NULL.
 * @return Returns nothing; re-release is safe, data is not released.
 */
void tkui_core_menu_command_dispose(tkui_menu_command *command)
{
    if (command)
    {
        tkui_free(command->text);
        memset(command, 0, sizeof(*command));
    }
}

/**
 * @brief Releases the belonging copies of the string and resets the properties.
 * @param item Requires own copy or null record; data is borrowed.
 * @return Returns nothing; recall for the same reset record is safe.
 */
void tkui_core_menu_item_dispose(tkui_menu_item *item)
{
    tkui_free((void *)item->text);
    tkui_free((void *)item->icon_text);
    tkui_free((void *)item->shortcut_text);
    memset(item, 0, sizeof(*item));
}

/**
 * @brief Creates all three strings before publishing the atomic copy of the properties.
 * @param source Required borrowed properties; NULL strings are replaced with empty ones.
 * @param copy Mandatory exit without own possession; does not change on refusal.
 * @return OK or ARGUMENT/MEMORY; data is not copied deeply and not released.
 */
tkui_status tkui_core_menu_item_copy(const tkui_menu_item *source, tkui_menu_item *copy)
{
    tkui_menu_item candidate;
    if (!source || !copy || source->kind < TKUI_MENU_COMMAND || source->kind > TKUI_MENU_RADIO)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    candidate = *source;
    candidate.text = menu_string_copy(source->text);
    candidate.icon_text = menu_string_copy(source->icon_text);
    candidate.shortcut_text = menu_string_copy(source->shortcut_text);
    if (!candidate.text || !candidate.icon_text || !candidate.shortcut_text)
    {
        tkui_core_menu_item_dispose(&candidate);
        return TKUI_ERROR_MEMORY;
    }
    candidate.enabled = !!candidate.enabled;
    candidate.checked = !!candidate.checked;
    if (candidate.kind != TKUI_MENU_CHECK && candidate.kind != TKUI_MENU_RADIO)
    {
        candidate.checked = 0;
    }
    *copy = candidate;
    return TKUI_OK;
}

/**
 * @brief Checks the parent depth and space of the constant IDs before selecting the strings/array.
 * @param model Borrowing valid model; NULL is rejected.
 * @param parent The live SUBMENU ID or -1 for the root level.
 * @return OK or ARGUMENT/MEMORY; no model changes, no memory is allocated.
 */
tkui_status tkui_core_menu_can_append(const tkui_menu_model *model, int parent)
{
    int used;
    if (!model || !tkui_core_menu_parent_valid(model, parent))
    {
        return TKUI_ERROR_ARGUMENT;
    }
    used = model->next_item_id - model->item_base;
    if (model->next_item_id == INT_MAX || (size_t)used >= SIZE_MAX / sizeof(tkui_menu_node) - 1)
    {
        return TKUI_ERROR_MEMORY;
    }
    return TKUI_OK;
}

/**
 * @brief Reserves the next item until the popup closes without issuing a new ID and copying the lines.
 * @param model A required correct variable model with its own array.
 * @param parent SUBMENU ID or -1 for root; validity is re-checked before allocation.
 * @return OK or ARGUMENT/MEMORY; error saves the model, success can override storage.
 */
tkui_status tkui_core_menu_prepare_append(tkui_menu_model *model, int parent)
{
    tkui_menu_node *items;
    int capacity, used;
    tkui_status status;
    status = tkui_core_menu_can_append(model, parent);
    if (status != TKUI_OK)
    {
        return status;
    }
    used = model->next_item_id - model->item_base;
    if (used == model->item_capacity)
    {
        capacity = model->item_capacity < 8 ? 8 : model->item_capacity;
        if (capacity <= INT_MAX / 2 && (size_t)capacity <= SIZE_MAX / sizeof(*items) / 2)
        {
            capacity *= 2;
        }
        else
        {
            capacity = used + 1;
        }
        items = (tkui_menu_node *)tkui_alloc((size_t)capacity * sizeof(*items));
        if (!items)
        {
            return TKUI_ERROR_MEMORY;
        }
        memset(items, 0, (size_t)capacity * sizeof(*items));
        if (model->items)
        {
            memcpy(items, model->items, (size_t)used * sizeof(*items));
        }
        tkui_free(model->items);
        model->items = items;
        model->item_capacity = capacity;
    }
    return TKUI_OK;
}

/**
 * @brief Moves the pre-copied item after successful storage preparation.
 * @param model A required correct variable model with its own array.
 * @param parent Live SUBMENU ID or -1 for root; validity is being re-checked.
 * @param item Independent self copy; not NULL, reset on success.
 * @param id Requires new ID output; saved on failure.
 * @return OK or ARGUMENT/MEMORY; refusal retains the model and ownership of the item.
 */
tkui_status tkui_core_menu_append_owned(tkui_menu_model *model,
                                        int parent,
                                        tkui_menu_item *item,
                                        int *id)
{
    int index;
    tkui_status status;
    if (!item || !id || item->kind < TKUI_MENU_COMMAND || item->kind > TKUI_MENU_RADIO)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    status = tkui_core_menu_prepare_append(model, parent);
    if (status != TKUI_OK)
    {
        return status;
    }
    index = model->next_item_id++;
    tkui_core_menu_node_at(model, index)->item = *item;
    memset(item, 0, sizeof(*item));
    tkui_core_menu_node_at(model, index)->parent = parent;
    tkui_core_menu_node_at(model, index)->alive = 1;
    tkui_core_menu_node_at(model, index)->first_child =
        tkui_core_menu_node_at(model, index)->last_child = -1;
    tkui_core_menu_node_at(model, index)->next_alive = -1;
    tkui_core_menu_node_at(model, index)->previous_alive = model->last_alive;
    if (model->last_alive >= 0)
    {
        tkui_core_menu_node_at(model, model->last_alive)->next_alive = index;
    }
    else
    {
        model->first_alive = index;
    }
    model->last_alive = index;
    {
        int *first =
            parent < 0 ? &model->first_root : &tkui_core_menu_node_at(model, parent)->first_child;
        int *last =
            parent < 0 ? &model->last_root : &tkui_core_menu_node_at(model, parent)->last_child;
        tkui_core_menu_node_at(model, index)->next_sibling = -1;
        tkui_core_menu_node_at(model, index)->previous_sibling = *last;
        if (*last >= 0)
        {
            tkui_core_menu_node_at(model, *last)->next_sibling = index;
        }
        else
        {
            *first = index;
        }
        *last = index;
    }
    ++model->item_count;
    tkui_core_menu_radio_group(model, index);
    *id = index;
    return TKUI_OK;
}

/**
 * @brief Overrides properties after checking the permanent ID and the unchangeable kind.
 * @param model Mandatory correct modifiable model.
 * @param id The live item ID.
 * @param item Independent own copy of the same kind; not NULL, reset on success.
 * @return OK or ARGUMENT; ownership and output remain unchanged until successfully verified.
 */
tkui_status tkui_core_menu_replace_owned(tkui_menu_model *model, int id, tkui_menu_item *item)
{
    tkui_menu_node *node;
    if (!item || !tkui_core_menu_has_item(model, id))
    {
        return TKUI_ERROR_ARGUMENT;
    }
    node = tkui_core_menu_node_at(model, id);
    if (item->kind != node->item.kind)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    tkui_core_menu_item_dispose(&node->item);
    node->item = *item;
    memset(item, 0, sizeof(*item));
    tkui_core_menu_radio_group(model, id);
    return TKUI_OK;
}

/**
 * @brief Frees up empty storage without re-using the issued IDs.
 * @param model Mandatory model without live paragraphs; lines are already freed.
 * @return Returns nothing; next_item_id is retained, all strings are empty.
 */
static void menu_release_storage(tkui_menu_model *model)
{
    tkui_free(model->items);
    model->items = NULL;
    model->item_count = model->item_capacity = 0;
    model->item_base = model->next_item_id;
    model->first_alive = model->last_alive = -1;
    model->first_root = model->last_root = -1;
}

/**
 * @brief Releases all live strings and delete history without callbacks and allocations.
 * @param model Required valid model with own strings/array or empty.
 * @return Returns nothing; data is borrowed, ID sequence is retained.
 */
void tkui_core_menu_clear(tkui_menu_model *model)
{
    int index;
    for (index = model->first_alive; index >= 0;
         index = tkui_core_menu_node_at(model, index)->next_alive)
    {
        tkui_core_menu_item_dispose(&tkui_core_menu_node_at(model, index)->item);
    }
    menu_release_storage(model);
}

/**
 * @brief Releases the model and restores the original empty record.
 * @param model A correct model or a previously released entry is required.
 * @return Nothing returned; borrowed data is not released, recall is safe.
 */
void tkui_core_menu_model_dispose(tkui_menu_model *model)
{
    tkui_core_menu_clear(model);
    tkui_core_menu_model_init(model);
}

/**
 * @brief Deeply copies strings and arrays until the previous own destination is replaced.
 * @param source Borrowed valid own model; not NULL, not changing.
 * @param result A valid initialized own model; not NULL, does not share ownership with source
 * except in the permissible case of source==result.
 * @return OK or ARGUMENT/MEMORY; on failure both models and their strings are saved.
 */
tkui_status tkui_core_menu_model_clone(const tkui_menu_model *source, tkui_menu_model *result)
{
    tkui_menu_model next;
    int index, used;
    if (!source || !result || source->item_base < 0 || source->next_item_id < source->item_base ||
        source->item_count < 0 || source->item_capacity < 0 ||
        source->next_item_id - source->item_base > source->item_capacity ||
        source->item_count > source->next_item_id - source->item_base ||
        (source->item_capacity && !source->items))
    {
        return TKUI_ERROR_ARGUMENT;
    }
    if (source == result)
    {
        return TKUI_OK;
    }
    if ((size_t)source->item_capacity > SIZE_MAX / sizeof(*source->items))
    {
        return TKUI_ERROR_MEMORY;
    }
    next = *source;
    next.items = NULL;
    used = source->next_item_id - source->item_base;
    if (source->item_capacity)
    {
        next.items =
            (tkui_menu_node *)tkui_alloc((size_t)source->item_capacity * sizeof(*next.items));
        if (!next.items)
        {
            return TKUI_ERROR_MEMORY;
        }
        memcpy(next.items, source->items, (size_t)source->item_capacity * sizeof(*next.items));
        /* A partially completed copy does not have any lines of the source even at the first OOM. */
        for (index = 0; index < source->item_capacity; ++index)
        {
            next.items[index].item.text = NULL;
            next.items[index].item.icon_text = NULL;
            next.items[index].item.shortcut_text = NULL;
        }
        for (index = 0; index < used; ++index)
        {
            if (source->items[index].alive)
            {
                tkui_status status =
                    tkui_core_menu_item_copy(&source->items[index].item, &next.items[index].item);
                if (status != TKUI_OK)
                {
                    tkui_core_menu_model_dispose(&next);
                    return status;
                }
            }
        }
    }
    tkui_core_menu_model_dispose(result);
    *result = next;
    return TKUI_OK;
}

/**
 * @brief Checks the permanent number of the live point.
 * @param model Borrowing valid model or NULL; ownership does not change.
 * @param item Permanent item number; negative and deleted numbers are rejected.
 * @return A non-zero value if the number corresponds to a live model point.
 */
int tkui_core_menu_has_item(const tkui_menu_model *model, int item)
{
    return model && model->items && item >= model->item_base && item < model->next_item_id &&
           tkui_core_menu_node_at(model, item)->alive;
}

/**
 * @brief Tests whether the item can be selected with the mouse or keyboard.
 * @param model Menu with initialized item model; NULL is not allowed.
 * @param item The permanent item number to be checked.
 * @return A non-zero value for a live accessible item, except for a separator.
 */
int tkui_core_menu_selectable(const tkui_menu_model *model, int item)
{
    return tkui_core_menu_has_item(model, item) &&
           tkui_core_menu_node_at(model, item)->item.enabled &&
           tkui_core_menu_node_at(model, item)->item.kind != TKUI_MENU_SEPARATOR;
}

/**
 * @brief Checks the parent and limits the depth of the submenu chain.
 * @param model Menu with existing links of items; NULL is not allowed.
 * @param parent The number of the parent submenu or -1 for the root level.
 * @return Non-zero if parent and whole submenu chain are allowed and depth is less
 *     TKUI_MENU_MAX_DEPTH.
 */
int tkui_core_menu_parent_valid(const tkui_menu_model *model, int parent)
{
    int depth = 0;
    if (parent < -1)
    {
        return 0;
    }
    while (parent >= 0)
    {
        if (!tkui_core_menu_has_item(model, parent) ||
            tkui_core_menu_node_at(model, parent)->item.kind != TKUI_MENU_SUBMENU ||
            ++depth >= TKUI_MENU_MAX_DEPTH)
        {
            return 0;
        }
        parent = tkui_core_menu_node_at(model, parent)->parent;
    }
    return 1;
}

/**
 * @brief Removes checks from the other radios in the same group at the same level.
 * @param model Menu with model changeable; NULL is not allowed.
 * @param selected Number of existing item; processing is only performed for the selected RADIO.
 * @return No return value.
 */
void tkui_core_menu_radio_group(tkui_menu_model *model, int selected)
{
    tkui_menu_node *node = tkui_core_menu_node_at(model, selected);
    int index;
    if (node->item.kind != TKUI_MENU_RADIO || !node->item.checked)
    {
        return;
    }
    for (index = model->first_alive; index >= 0;
         index = tkui_core_menu_node_at(model, index)->next_alive)
    {
        tkui_menu_node *other = tkui_core_menu_node_at(model, index);
        if (index != selected && other->alive && other->parent == node->parent &&
            other->item.kind == TKUI_MENU_RADIO &&
            other->item.radio_group == node->item.radio_group)
        {
            other->item.checked = 0;
        }
    }
}

/**
 * @brief Verifies the membership of the item in the branch being deleted.
 * @param model Menu with valid parent relations; NULL is not allowed.
 * @param item The number of the checked item or -1 for an empty string.
 * @param ancestor The number of the supposed ancestor.
 * @return A non-zero value if the item is the same as or is in the branch of the ancestor.
 */
int tkui_core_menu_item_descends(const tkui_menu_model *model, int item, int ancestor)
{
    while (item >= 0)
    {
        if (item == ancestor)
        {
            return 1;
        }
        item = tkui_core_menu_node_at(model, item)->parent;
    }
    return 0;
}

/**
 * @brief Finds the next available level point, skipping the separators.
 * @param model Menu with existing item model; NULL is not allowed.
 * @param parent The number of the parent submenu or -1 for the root.
 * @param current The number of the point after which the search starts, or -1 to start from the edge.
 * @param direction Direction of bypass: 1 forward, -1 back, with transition over the edge of the model.
 * @return The number of available items of this level or -1 if no suitable items are available.
 */
int tkui_core_menu_next(const tkui_menu_model *model, int parent, int current, int direction)
{
    int first = parent < 0 ? model->first_root : tkui_core_menu_node_at(model, parent)->first_child;
    int last = parent < 0 ? model->last_root : tkui_core_menu_node_at(model, parent)->last_child;
    int index = current;
    int start;
    if (first < 0)
    {
        return -1;
    }
    if (!tkui_core_menu_has_item(model, index) ||
        tkui_core_menu_node_at(model, index)->parent != parent)
    {
        index = direction > 0 ? last : first;
    }
    start = index;
    do
    {
        index = direction > 0 ? tkui_core_menu_node_at(model, index)->next_sibling
                              : tkui_core_menu_node_at(model, index)->previous_sibling;
        if (index < 0)
        {
            index = direction > 0 ? first : last;
        }
        if (tkui_core_menu_selectable(model, index))
        {
            return index;
        }
    }
    while (index != start);
    return -1;
}

/**
 * @brief Removes a live item from the chains, keeping its permanent number in the history.
 * @param model Owner of existing model; NULL is not allowed.
 * @param index The number of the live item; its children should be deleted separately.
 * @return Returns nothing; frees lines and reduces the number of live points.
 */
static void menu_unlink_item(tkui_menu_model *model, int index)
{
    tkui_menu_node *node = tkui_core_menu_node_at(model, index);
    int *first = node->parent < 0 ? &model->first_root
                                  : &tkui_core_menu_node_at(model, node->parent)->first_child;
    int *last = node->parent < 0 ? &model->last_root
                                 : &tkui_core_menu_node_at(model, node->parent)->last_child;
    if (node->previous_sibling >= 0)
    {
        tkui_core_menu_node_at(model, node->previous_sibling)->next_sibling = node->next_sibling;
    }
    else
    {
        *first = node->next_sibling;
    }
    if (node->next_sibling >= 0)
    {
        tkui_core_menu_node_at(model, node->next_sibling)->previous_sibling =
            node->previous_sibling;
    }
    else
    {
        *last = node->previous_sibling;
    }
    if (node->previous_alive >= 0)
    {
        tkui_core_menu_node_at(model, node->previous_alive)->next_alive = node->next_alive;
    }
    else
    {
        model->first_alive = node->next_alive;
    }
    if (node->next_alive >= 0)
    {
        tkui_core_menu_node_at(model, node->next_alive)->previous_alive = node->previous_alive;
    }
    else
    {
        model->last_alive = node->previous_alive;
    }
    tkui_core_menu_item_dispose(&node->item);
    node->alive = 0;
    --model->item_count;
}

/**
 * @brief Removes the root and all children, keeping the references of the removed IDs until the end of the workaround.
 * @param model A required correct modifiable model with its own strings.
 * @param id The live root ID of the branch being deleted.
 * @return OK or ARGUMENT; no allocations/events, empty storage is released.
 */
tkui_status tkui_core_menu_remove(tkui_menu_model *model, int id)
{
    int index;
    if (!tkui_core_menu_has_item(model, id))
    {
        return TKUI_ERROR_ARGUMENT;
    }
    for (index = model->first_alive; index >= 0;)
    {
        int next = tkui_core_menu_node_at(model, index)->next_alive;
        /* A parent may have already been deleted: its parent and history links are still available. */
        if (tkui_core_menu_item_descends(model, index, id))
        {
            menu_unlink_item(model, index);
        }
        index = next;
    }
    if (!model->item_count)
    {
        menu_release_storage(model);
    }
    return TKUI_OK;
}
