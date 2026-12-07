/** @file tkui_tree_model.c @brief Persistent IDs, atomic strings and TreeView branch links. */
#include "tkui_tree_model.h"
#include "tkui_tree_selection.h"
#include "tkui_tree_sort.h"
#include "tkui_case_fold_internal.h"
#include <tactik/tkui_unicode.h>
#include <limits.h>
#include <string.h>

/**
 * @brief Changes the generation of a completed mutation.
 * @param model A mandatory live model.
 * @return Returns nothing; zero generation is skipped.
 */
static void changed(tkui_tree_model *model)
{
    if (!++model->revision)
    {
        model->revision = 1;
    }
}

/**
 * @brief Reads the relationships of the common model and provides its only state of choice.
 * @param context Borrowed live model; not NULL.
 * @param item Verified live ID until the transaction is completed.
 * @param node Required output; selection borrows the model field.
 * @return Returns nothing; links, ownership, and revisions remain unchanged.
 */
static void selection_read(void *context, int item, tkui_core_tree_selection_node *node)
{
    tkui_tree_model *model = (tkui_tree_model *)context;
    tkui_core_tree_item *source = &model->items[item];
    node->parent = source->parent;
    node->first_child = source->first_child;
    node->next = source->next;
    node->selection = &source->selection_state;
}

/**
 * @brief Reconciliates partial selection after link changes without changing the revision separately.
 * @param model A mandatory live model.
 * @param parent Alive parent or -1.
 * @return Nothing returns; the generation is changed by the completed external mutation.
 */
static void selection_parents(tkui_tree_model *model, int parent)
{
    tkui_core_tree_selection tree = { selection_read, model };
    tkui_core_tree_selection_parents(&tree, parent);
}

/**
 * @brief Selects the implemented branch by the common algorithm with the native TreeView.
 * @param model Initialized model, not NULL.
 * @param item The branch root live ID.
 * @param selected A non-zero value indicates full choice.
 * @return OK or ARGUMENT; the previous state does not change revision, no allocations.
 */
tkui_status tkui_core_tree_model_select(tkui_tree_model *model, int item, int selected)
{
    tkui_core_tree_selection tree = { selection_read, model };
    int selection_changed;
    if (!tkui_core_tree_model_item(model, item))
    {
        return TKUI_ERROR_ARGUMENT;
    }
    selection_changed = tkui_core_tree_selection_subtree(&tree, item, selected);
    if (tkui_core_tree_selection_parents(&tree, model->items[item].parent))
    {
        selection_changed = 1;
    }
    if (selection_changed)
    {
        changed(model);
    }
    return TKUI_OK;
}

/**
 * @brief Creates a copy of the string already checked.
 * @param text Strict UTF-8 with zero, not NULL; borrowed until return.
 * @return Copy for tkui_free or NULL if memory is out.
 */
static char *copy_text(const char *text)
{
    size_t length = strlen(text);
    char *copy = length < SIZE_MAX ? (char *)tkui_alloc(length + 1) : NULL;
    if (copy)
    {
        memcpy(copy, text, length + 1);
    }
    return copy;
}

/**
 * @brief Initializes an empty model without resources.
 * @param model Mandatory entry without own resources.
 * @return Returns nothing; no roots is expressed as -1.
 */
void tkui_core_tree_model_init(tkui_tree_model *model)
{
    memset(model, 0, sizeof(*model));
    model->first = model->last = -1;
    model->revision = 1;
}

/**
 * @brief Releases captions, keeping the ID and array history.
 * @param model Initialized model or NULL.
 * @return Returns nothing; data is not released.
 */
void tkui_core_tree_model_clear(tkui_tree_model *model)
{
    int item;
    if (!model)
    {
        return;
    }
    for (item = 0; item < model->next_id; ++item)
    {
        tkui_free(model->items[item].text);
        memset(&model->items[item], 0, sizeof(model->items[item]));
    }
    model->count = 0;
    model->first = model->last = -1;
    changed(model);
}

/**
 * @brief Releases all of its own resources and begins a new lifetime of ID.
 * @param model Initialized model or NULL.
 * @return Returns nothing; data remains with the owner.
 */
void tkui_core_tree_model_dispose(tkui_tree_model *model)
{
    if (model)
    {
        tkui_core_tree_model_clear(model);
        tkui_free(model->items);
        tkui_core_tree_model_init(model);
    }
}

/**
 * @brief Reads only the live persistent number.
 * @param model Initialized model or NULL.
 * @param item The ID to be verified.
 * @return Borrowed node before mutation or NULL on error.
 */
const tkui_core_tree_item *tkui_core_tree_model_item(const tkui_tree_model *model, int item)
{
    return model && item >= 0 && item < model->next_id && model->items[item].text
               ? &model->items[item]
               : NULL;
}

/**
 * @brief Reserves the array without changing the logical data and generation.
 * @param model Initialized model, not NULL.
 * @param capacity The non-negative desired size in knots.
 * @return OK or ARGUMENT/MEMORY; error saves the previous array.
 */
tkui_status tkui_core_tree_model_reserve(tkui_tree_model *model, int capacity)
{
    tkui_core_tree_item *items;
    if (!model || capacity < 0)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    if (capacity <= model->capacity)
    {
        return TKUI_OK;
    }
    if ((size_t)capacity > SIZE_MAX / sizeof(*items))
    {
        return TKUI_ERROR_MEMORY;
    }
    items = (tkui_core_tree_item *)tkui_alloc((size_t)capacity * sizeof(*items));
    if (!items)
    {
        return TKUI_ERROR_MEMORY;
    }
    if (model->next_id)
    {
        memcpy(items, model->items, (size_t)model->next_id * sizeof(*items));
    }
    tkui_free(model->items);
    model->items = items;
    model->capacity = capacity;
    return TKUI_OK;
}

/**
 * @brief Copies live captions and tombstones before replacing the assignment.
 * @param source Initialized source, not NULL.
 * @param result Initialized target, not NULL; alias allowed.
 * @return OK or ARGUMENT/MEMORY; error saves both models.
 */
tkui_status tkui_core_tree_model_clone(const tkui_tree_model *source, tkui_tree_model *result)
{
    tkui_tree_model copy;
    int item;
    if (!source || !result)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    if (source == result)
    {
        return TKUI_OK;
    }
    tkui_core_tree_model_init(&copy);
    if (tkui_core_tree_model_reserve(&copy, source->next_id) != TKUI_OK)
    {
        return TKUI_ERROR_MEMORY;
    }
    for (item = 0; item < source->next_id; ++item)
    {
        tkui_core_tree_item node = source->items[item];
        node.text = node.text ? copy_text(node.text) : NULL;
        if (source->items[item].text && !node.text)
        {
            tkui_core_tree_model_dispose(&copy);
            return TKUI_ERROR_MEMORY;
        }
        copy.items[item] = node;
        ++copy.next_id;
    }
    copy.count = source->count;
    copy.first = source->first;
    copy.last = source->last;
    copy.revision = source->revision;
    tkui_core_tree_model_dispose(result);
    *result = copy;
    return TKUI_OK;
}

/**
 * @brief Checks the parent and neighbor before modifying the list.
 * @param model Initialized model, not NULL.
 * @param parent Parent ID or -1.
 * @param before The child ID of the parent or -1.
 * @return A non-zero value when correctly assigned.
 */
static int destination_valid(const tkui_tree_model *model, int parent, int before)
{
    const tkui_core_tree_item *sibling = tkui_core_tree_model_item(model, before);
    return (parent == -1 || tkui_core_tree_model_item(model, parent)) &&
           (before == -1 || (sibling && sibling->parent == parent));
}

/**
 * @brief Attach the disconnected branch to the verified destination.
 * @param model Mandatory model with prepared container.
 * @param item The ID of a host that is not in the neighbor list.
 * @param parent Verified live ID or -1.
 * @param before Checked neighbor or -1.
 * @return Returns nothing; depth and revision are changed by the caller.
 */
static void attach(tkui_tree_model *model, int item, int parent, int before)
{
    tkui_core_tree_item *node = &model->items[item];
    int previous = before >= 0 ? model->items[before].previous
                               : (parent >= 0 ? model->items[parent].last_child : model->last);
    node->parent = parent;
    node->previous = previous;
    node->next = before;
    if (previous >= 0)
    {
        model->items[previous].next = item;
    }
    else if (parent >= 0)
    {
        model->items[parent].first_child = item;
    }
    else
    {
        model->first = item;
    }
    if (before >= 0)
    {
        model->items[before].previous = item;
    }
    else if (parent >= 0)
    {
        model->items[parent].last_child = item;
    }
    else
    {
        model->last = item;
    }
}

/**
 * @brief Disconnects the root of the branch, preserving its internal links.
 * @param model A mandatory live model.
 * @param item The branch root live ID.
 * @return Returns nothing; the node is preserved until attached or deleted.
 */
static void detach(tkui_tree_model *model, int item)
{
    const tkui_core_tree_item *node = &model->items[item];
    if (node->previous >= 0)
    {
        model->items[node->previous].next = node->next;
    }
    else if (node->parent >= 0)
    {
        model->items[node->parent].first_child = node->next;
    }
    else
    {
        model->first = node->next;
    }
    if (node->next >= 0)
    {
        model->items[node->next].previous = node->previous;
    }
    else if (node->parent >= 0)
    {
        model->items[node->parent].last_child = node->previous;
    }
    else
    {
        model->last = node->previous;
    }
}

/**
 * @brief Inserts a UTF-8 node with a permanent ID without bypassing the already negotiated ancestors.
 * @param model Initialized model, not NULL.
 * @param parent Alive parent or -1.
 * @param before Child parent or -1.
 * @param text Copyable strict UTF-8, not NULL; alias allowed.
 * @param data Borrowing data is either NULL.
 * @param item Mandatory exit from the model; saved if error.
 * @return OK or ARGUMENT/MEMORY; no partial insertion or growth on error.
 */
tkui_status tkui_core_tree_model_insert(
    tkui_tree_model *model, int parent, int before, const char *text, void *data, int *item)
{
    tkui_core_tree_item node = { 0 };
    int capacity;
    if (!model || !item || !tkui_utf8_validate(text) || !destination_valid(model, parent, before))
    {
        return TKUI_ERROR_ARGUMENT;
    }
    if (model->next_id == INT_MAX || (parent >= 0 && model->items[parent].depth == INT_MAX))
    {
        return TKUI_ERROR_MEMORY;
    }
    node.text = copy_text(text);
    if (!node.text)
    {
        return TKUI_ERROR_MEMORY;
    }
    if (model->next_id == model->capacity)
    {
        capacity = !model->capacity                 ? 8
                   : model->capacity <= INT_MAX / 2 ? model->capacity * 2
                                                    : model->next_id + 1;
        /* On 32 bits, the geometric growth should not reject a valid single node. */
        if ((size_t)capacity > SIZE_MAX / sizeof(node))
        {
            capacity = model->next_id + 1;
        }
        if (tkui_core_tree_model_reserve(model, capacity) != TKUI_OK)
        {
            tkui_free(node.text);
            return TKUI_ERROR_MEMORY;
        }
    }
    node.data = data;
    node.first_child = node.last_child = -1;
    node.depth = parent >= 0 ? model->items[parent].depth + 1 : 0;
    if (parent >= 0 && model->items[parent].selection_state == TKUI_TREE_CHECKED)
    {
        node.selection_state = TKUI_TREE_CHECKED;
    }
    model->items[model->next_id] = node;
    attach(model, model->next_id, parent, before);
    *item = model->next_id++;
    ++model->count;
    /* The new sheet inherits CHECKED, otherwise UNCHECKED: the parent aggregate is already
     * negotiated. MIXED already has different state of children; another UNCHECKED does not
     * change it. Therefore, insertion does not bypass the ancestors and the deep chain
     * construction remains linear. */
    changed(model);
    return TKUI_OK;
}

/**
 * @brief Replaces the caption after an independent copy is created.
 * @param model Initialized model, not NULL.
 * @param item The live host ID.
 * @param text Strict copyable UTF-8 string, not NULL; alias allowed.
 * @return OK or ARGUMENT/MEMORY; error saves resources and generation.
 */
tkui_status tkui_core_tree_model_set_text(tkui_tree_model *model, int item, const char *text)
{
    char *copy;
    if (!tkui_core_tree_model_item(model, item) || !tkui_utf8_validate(text))
    {
        return TKUI_ERROR_ARGUMENT;
    }
    copy = copy_text(text);
    if (!copy)
    {
        return TKUI_ERROR_MEMORY;
    }
    tkui_free(model->items[item].text);
    model->items[item].text = copy;
    changed(model);
    return TKUI_OK;
}

/**
 * @brief Changes borrowed data without releasing the previous pointer.
 * @param model Initialized model, not NULL.
 * @param item The live host ID.
 * @param data Borrowing data is either NULL.
 * @return OK or ARGUMENT; no highlights, the previous pointer does not change the revision.
 */
tkui_status tkui_core_tree_model_set_data(tkui_tree_model *model, int item, void *data)
{
    if (!tkui_core_tree_model_item(model, item))
    {
        return TKUI_ERROR_ARGUMENT;
    }
    if (model->items[item].data != data)
    {
        model->items[item].data = data;
        changed(model);
    }
    return TKUI_OK;
}

/**
 * @brief Changes the lazy fill hint without creating children.
 * @param model Initialized model, not NULL.
 * @param item The live host ID.
 * @param has_children_hint A non-zero value includes a tooltip.
 * @return OK or ARGUMENT; no events or selections, the previous flag does not change the revision.
 */
tkui_status tkui_core_tree_model_set_children_hint(tkui_tree_model *model,
                                                   int item,
                                                   int has_children_hint)
{
    if (!tkui_core_tree_model_item(model, item))
    {
        return TKUI_ERROR_ARGUMENT;
    }
    has_children_hint = !!has_children_hint;
    if (model->items[item].has_children_hint != has_children_hint)
    {
        model->items[item].has_children_hint = has_children_hint;
        changed(model);
    }
    return TKUI_OK;
}

/**
 * @brief Changes only the independent app mark.
 * @param model Initialized model, not NULL.
 * @param item The live host ID.
 * @param state UNCHECKED/CHECKED/MIXED.
 * @return OK or ARGUMENT; no events or selections, the previous check does not change the revision.
 */
tkui_status tkui_core_tree_model_set_check(tkui_tree_model *model,
                                           int item,
                                           tkui_tree_check_state state)
{
    if (!tkui_core_tree_model_item(model, item) || state < TKUI_TREE_UNCHECKED ||
        state > TKUI_TREE_MIXED)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    if (model->items[item].check_state != state)
    {
        model->items[item].check_state = state;
        changed(model);
    }
    return TKUI_OK;
}

/**
 * @brief Checks branch membership without allocating memory.
 * @param model Initialized model or NULL.
 * @param root The branch root live ID.
 * @param item A live verifiable ID.
 * @return 1 for root and its descendants, otherwise 0.
 */
int tkui_core_tree_model_contains(const tkui_tree_model *model, int root, int item)
{
    if (!tkui_core_tree_model_item(model, root) || !tkui_core_tree_model_item(model, item))
    {
        return 0;
    }
    while (item >= 0)
    {
        if (root == item)
        {
            return 1;
        }
        item = model->items[item].parent;
    }
    return 0;
}

/**
 * @brief Changes only the sign of the live node unfolding.
 * @param model Initialized model, not NULL.
 * @param item Live Permanent ID.
 * @param expanded A non-zero value indicates disclosure.
 * @return OK or ARGUMENT; no allocations or callbacks.
 */
tkui_status tkui_core_tree_model_set_expanded(tkui_tree_model *model, int item, int expanded)
{
    if (!tkui_core_tree_model_item(model, item))
    {
        return TKUI_ERROR_ARGUMENT;
    }
    expanded = !!expanded;
    if (model->items[item].expanded != expanded)
    {
        model->items[item].expanded = expanded;
        changed(model);
    }
    return TKUI_OK;
}

/**
 * @brief Continues the direct bypass of the forest, taking into account the disclosure if necessary.
 * @param model Initialized model or NULL.
 * @param item The current live ID or -1 for the start.
 * @param visible_only A non-zero value takes into account expanded.
 * @return The next ID is either -1 at the end or with incorrect arguments.
 */
int tkui_core_tree_model_next(const tkui_tree_model *model, int item, int visible_only)
{
    const tkui_core_tree_item *node;
    if (model && item == -1)
    {
        return model->first;
    }
    node = tkui_core_tree_model_item(model, item);
    if (!node)
    {
        return -1;
    }
    if (node->first_child >= 0 && (!visible_only || node->expanded))
    {
        return node->first_child;
    }
    while (item >= 0 && model->items[item].next < 0)
    {
        item = model->items[item].parent;
    }
    return item >= 0 ? model->items[item].next : -1;
}

/**
 * @brief Continues the full bypass only within one branch.
 * @param model A mandatory live model.
 * @param root A living root of a branch.
 * @param item The live current node within the root.
 * @return The next ID or -1 after the last child.
 */
static int next_in_subtree(const tkui_tree_model *model, int root, int item)
{
    if (model->items[item].first_child >= 0)
    {
        return model->items[item].first_child;
    }
    while (item != root && model->items[item].next < 0)
    {
        item = model->items[item].parent;
    }
    return item == root ? -1 : model->items[item].next;
}

/**
 * @brief Ports a branch with depth check and reconciliation of the choice of both ancestor chains.
 * @param model Initialized model, not NULL.
 * @param item A living root of a portable branch.
 * @param parent A living parent outside the branch or -1.
 * @param before The live neighbor of the destination is either -1.
 * @return OK or ARGUMENT/MEMORY; error does not change links and revision.
 */
tkui_status tkui_core_tree_model_move(tkui_tree_model *model, int item, int parent, int before)
{
    int cursor, old_parent;
    int64_t depth_change;
    const tkui_core_tree_item *node = tkui_core_tree_model_item(model, item);
    if (!node || !destination_valid(model, parent, before) ||
        tkui_core_tree_model_contains(model, item, parent))
    {
        return TKUI_ERROR_ARGUMENT;
    }
    if (node->parent == parent && (before == item || before == node->next))
    {
        return TKUI_OK;
    }
    depth_change = (parent >= 0 ? (int64_t)model->items[parent].depth + 1 : 0) - node->depth;
    for (cursor = item; cursor >= 0; cursor = next_in_subtree(model, item, cursor))
    {
        if ((int64_t)model->items[cursor].depth + depth_change > INT_MAX)
        {
            return TKUI_ERROR_MEMORY;
        }
    }
    old_parent = node->parent;
    detach(model, item);
    /* Neighboring destination references are read after disconnecting from the same list. */
    attach(model, item, parent, before);
    selection_parents(model, old_parent);
    selection_parents(model, parent);
    for (cursor = item; cursor >= 0; cursor = next_in_subtree(model, item, cursor))
    {
        model->items[cursor].depth = (int)((int64_t)model->items[cursor].depth + depth_change);
    }
    changed(model);
    return TKUI_OK;
}

/**
 * @brief Removes the branch without recursion and selections, then negotiates the partial selection of ancestors.
 * @param model Initialized model, not NULL.
 * @param item The live root ID of the branch being deleted.
 * @return OK or ARGUMENT; the fixed numbers and data of the other nodes are saved.
 */
tkui_status tkui_core_tree_model_remove(tkui_tree_model *model, int item)
{
    int cursor = item, selection_parent;
    if (!tkui_core_tree_model_item(model, item))
    {
        return TKUI_ERROR_ARGUMENT;
    }
    selection_parent = model->items[item].parent;
    detach(model, item);
    while (cursor >= 0)
    {
        tkui_core_tree_item *node = &model->items[cursor];
        int parent, next;
        if (node->first_child >= 0)
        {
            cursor = node->first_child;
            continue;
        }
        parent = node->parent;
        next = node->next;
        tkui_free(node->text);
        memset(node, 0, sizeof(*node));
        --model->count;
        if (cursor == item)
        {
            break;
        }
        if (next >= 0)
        {
            cursor = next;
        }
        else
        {
            model->items[parent].first_child = -1;
            cursor = parent;
        }
    }
    selection_parents(model, selection_parent);
    changed(model);
    return TKUI_OK;
}

/**
 * @brief Reads UTF-8 model links for general sorting.
 * @param context Borrowed live model, not NULL.
 * @param item Live ID or -1 for root pseudo-host.
 * @param node Required output; only first_child is specified for the pseudohost.
 * @return Returns nothing; the model does not change.
 */
static void sort_read(void *context, int item, tkui_core_tree_sort_node *node)
{
    const tkui_tree_model *model = (const tkui_tree_model *)context;
    if (item < 0)
    {
        node->first_child = model->first;
        return;
    }
    node->parent = model->items[item].parent;
    node->first_child = model->items[item].first_child;
    node->previous = model->items[item].previous;
    node->next = model->items[item].next;
}

/**
 * @brief Publishes neighbors of one node UTF-8 model without generation change.
 * @param context Borrowed live model, not NULL.
 * @param item Live Permanent ID.
 * @param previous Previous neighbor or -1.
 * @param next The next neighbor is either -1.
 * @return Returns nothing; parent, children, text, and selection are preserved.
 */
static void sort_write(void *context, int item, int previous, int next)
{
    tkui_tree_model *model = (tkui_tree_model *)context;
    model->items[item].previous = previous;
    model->items[item].next = next;
}

/**
 * @brief Publishes the boundaries of the sorted group of the UTF-8 model.
 * @param context Borrowed live model, not NULL.
 * @param parent Live parent or -1 for the root list.
 * @param first The first child is either -1.
 * @param last The last child is either -1.
 * @return Nothing returns; the generation changes only after all groups are completed.
 */
static void sort_children_write(void *context, int parent, int first, int last)
{
    tkui_tree_model *model = (tkui_tree_model *)context;
    if (parent >= 0)
    {
        model->items[parent].first_child = first;
        model->items[parent].last_child = last;
    }
    else
    {
        model->first = first;
        model->last = last;
    }
}

/**
 * @brief Compares strict UTF-8 captions with the same Unicode simple fold as lists.
 * @param context Borrowed live model, not NULL.
 * @param left The live ID of the first host.
 * @param right The live ID of the second host.
 * @return Equation mark; equal captions keep order, no allocations.
 */
static int sort_compare(void *context, int left, int right)
{
    const tkui_tree_model *model = (const tkui_tree_model *)context;
    return tkui_core_utf8_case_compare(model->items[left].text, model->items[right].text);
}

/**
 * @brief Sorts the UTF-8 model with the same algorithm as the native one without changing the permanent IDs.
 * @param model Initialized model, not NULL.
 * @param parent Alive parent or -1 for roots.
 * @param recursive A non-zero value includes implemented nested groups.
 * @param descending A non-zero value sets decrease.
 * @return OK or ARGUMENT/MEMORY; error and previous order do not change revision.
 */
tkui_status tkui_core_tree_model_sort(tkui_tree_model *model,
                                      int parent,
                                      int recursive,
                                      int descending)
{
    tkui_core_tree_sort tree = { sort_read, sort_write, sort_children_write, sort_compare, model };
    int order_changed;
    tkui_status status;
    if (!model || (parent != -1 && !tkui_core_tree_model_item(model, parent)))
    {
        return TKUI_ERROR_ARGUMENT;
    }
    status = tkui_core_tree_sort_apply(&tree, parent, recursive, descending, &order_changed);
    if (status == TKUI_OK && order_changed)
    {
        changed(model);
    }
    return status;
}
