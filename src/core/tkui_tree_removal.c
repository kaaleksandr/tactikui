/** @file tkui_tree_removal.c @brief The general focus policy when removing TreeView branches. */
#include "tkui_tree_removal.h"

/**
 * @brief Locates the current node that remains by links before the branch is deleted.
 * @param read A required live node adapter of a valid acyclic forest.
 * @param context Borrowed adapter context; NULL validity is set by read.
 * @param removed The live root ID of the branch being deleted, not less than zero.
 * @param current The live ID of the current host or -1.
 * @param mode One of three public policy replacements.
 * @param result Required output ID or -1; saved on error.
 * @return OK or ARGUMENT; the state, events, and memory remain with the calling code.
 */
tkui_status tkui_core_tree_removal_current(tkui_tree_removal_read_fn read,
                                           const void *context,
                                           int removed,
                                           int current,
                                           tkui_selection_after_remove mode,
                                           int *result)
{
    tkui_tree_removal_node node, root;
    int item = current, collapsed = -1, following;
    if (!read || !result || removed < 0 || current < -1 ||
        (mode != TKUI_SELECTION_AFTER_REMOVE_DEFAULT && mode != TKUI_SELECTION_AFTER_REMOVE_CLEAR &&
         mode != TKUI_SELECTION_AFTER_REMOVE_NEXT))
    {
        return TKUI_ERROR_ARGUMENT;
    }
    while (item >= 0 && item != removed)
    {
        read(context, item, &node);
        item = node.parent;
    }
    if (item < 0)
    {
        *result = current;
        return TKUI_OK;
    }
    read(context, removed, &root);
    if (mode == TKUI_SELECTION_AFTER_REMOVE_CLEAR)
    {
        *result = -1;
        return TKUI_OK;
    }
    if (mode == TKUI_SELECTION_AFTER_REMOVE_DEFAULT)
    {
        *result = root.parent >= 0 ? root.parent : (root.next >= 0 ? root.next : root.previous);
        return TKUI_OK;
    }
    /* The neighbors of the hidden branch are also hidden; start after the outer collapsed ancestor. */
    item = root.parent;
    while (item >= 0)
    {
        read(context, item, &node);
        if (!node.expanded)
        {
            collapsed = item;
        }
        item = node.parent;
    }
    item = collapsed >= 0 ? collapsed : removed;
    following = -1;
    while (item >= 0)
    {
        read(context, item, &node);
        if (node.next >= 0)
        {
            following = node.next;
            break;
        }
        item = node.parent;
    }
    if (following >= 0)
    {
        *result = following;
    }
    else if (collapsed >= 0)
    {
        *result = collapsed;
    }
    else if (root.previous < 0)
    {
        *result = root.parent;
    }
    else
    {
        item = root.previous;
        read(context, item, &node);
        while (node.expanded && node.last_child >= 0)
        {
            item = node.last_child;
            read(context, item, &node);
        }
        *result = item;
    }
    return TKUI_OK;
}

/**
 * @brief Reads validated UTF-8 model links without converting captions.
 * @param context Borrowed live model, not NULL.
 * @param item Verified live ID.
 * @param node Obligatory output of the picture.
 * @return Returns nothing; the model and its generation are preserved.
 */
static void model_read(const void *context, int item, tkui_tree_removal_node *node)
{
    const tkui_tree_model *model = (const tkui_tree_model *)context;
    const tkui_core_tree_item *source = &model->items[item];
    node->parent = source->parent;
    node->previous = source->previous;
    node->next = source->next;
    node->last_child = source->last_child;
    node->expanded = source->expanded;
}

/**
 * @brief Checks the ID and applies a general non-alterative calculation to the UTF-8 model.
 * @param model Initialized model, not NULL.
 * @param removed The live ID of the branch being removed.
 * @param current The live ID of the current host or -1.
 * @param mode DEFAULT/CLEAR/NEXT public policy.
 * @param result Mandatory exit; maintained on failure.
 * @return OK or ARGUMENT; no highlights, revision changes, or user events.
 */
tkui_status tkui_core_tree_model_removal_current(const tkui_tree_model *model,
                                                 int removed,
                                                 int current,
                                                 tkui_selection_after_remove mode,
                                                 int *result)
{
    if (!tkui_core_tree_model_item(model, removed) || current < -1 ||
        (current >= 0 && !tkui_core_tree_model_item(model, current)))
    {
        return TKUI_ERROR_ARGUMENT;
    }
    return tkui_core_tree_removal_current(model_read, model, removed, current, mode, result);
}
