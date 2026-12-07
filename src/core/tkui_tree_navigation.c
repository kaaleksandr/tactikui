/** @file tkui_tree_navigation.c @brief Common Left/Right solutions for native and UTF-8 trees. */
#include "tkui_tree_navigation.h"

/**
 * @brief Returns the outer fold parent or the current node itself on fresh links.
 * @param read A required live node adapter of a valid acyclic forest.
 * @param context Borrowed context of the adapter; NULL is allowed by its contract.
 * @param current Live ID is either -1.
 * @param result Required output; false arguments do not change it.
 * @return OK or ARGUMENT; no recursion, allocations, or user events.
 */
tkui_status tkui_core_tree_visible_current(tkui_tree_navigation_read_fn read,
                                           const void *context,
                                           int current,
                                           int *result)
{
    tkui_tree_navigation_node node;
    int visible = current, ancestor;
    if (!read || !result || current < -1)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    if (current >= 0)
    {
        read(context, current, &node);
        ancestor = node.parent;
        while (ancestor >= 0)
        {
            read(context, ancestor, &node);
            if (!node.expanded)
            {
                /* The nested folded node is hidden until its ancestor is folded. */
                visible = ancestor;
            }
            ancestor = node.parent;
        }
    }
    *result = visible;
    return TKUI_OK;
}

/**
 * @brief Reads the navigation snapshot of the validated UTF-8 node of the model.
 * @param context A live invariant model, not NULL; borrowed until returned.
 * @param item Live Permanent ID.
 * @param node Requires snapshot output; does not own model resources.
 * @return Returns nothing; the rows, generation, and selection are preserved.
 */
static void model_navigation_read(const void *context, int item, tkui_tree_navigation_node *node)
{
    const tkui_tree_model *model = (const tkui_tree_model *)context;
    const tkui_core_tree_item *source = &model->items[item];
    node->item = item;
    node->parent = source->parent;
    node->first_child = source->first_child;
    node->expanded = source->expanded;
    node->has_children_hint = source->has_children_hint;
}

/**
 * @brief Checks the current ID and calculates its visible replacement by a common algorithm.
 * @param model Initialized invariant model, not NULL.
 * @param current Live permanent ID or -1.
 * @param result Required exit; saved on error.
 * @return OK or ARGUMENT; does not change the model or create a projection or selection.
 */
tkui_status tkui_core_tree_model_visible_current(const tkui_tree_model *model,
                                                 int current,
                                                 int *result)
{
    if (!model || current < -1 || (current >= 0 && !tkui_core_tree_model_item(model, current)))
    {
        return TKUI_ERROR_ARGUMENT;
    }
    return tkui_core_tree_visible_current(model_navigation_read, model, current, result);
}

/**
 * @brief Calculates the hierarchical transition, leaving the application and events to the calling code.
 * @param node Required snapshot of live node or item=-1; links not less than -1.
 * @param command LEFT/RIGHT; other values are ignored.
 * @param result Mandatory output; not changed on error.
 * @return OK or ARGUMENT; no selections and no window status reading.
 */
tkui_status tkui_core_tree_navigate(const tkui_tree_navigation_node *node,
                                    tkui_tree_navigation_command command,
                                    tkui_tree_navigation_result *result)
{
    tkui_tree_navigation_result next = { TKUI_TREE_NAVIGATION_NONE, -1 };
    if (!node || !result || node->item < -1 || node->parent < -1 || node->first_child < -1 ||
        (command != TKUI_TREE_NAVIGATE_LEFT && command != TKUI_TREE_NAVIGATE_RIGHT))
    {
        return TKUI_ERROR_ARGUMENT;
    }
    if (node->item >= 0)
    {
        if (command == TKUI_TREE_NAVIGATE_LEFT)
        {
            if (node->expanded)
            {
                next.action = TKUI_TREE_NAVIGATION_COLLAPSE;
                next.item = node->item;
            }
            else if (node->parent >= 0)
            {
                next.action = TKUI_TREE_NAVIGATION_CURRENT;
                next.item = node->parent;
            }
        }
        else if (!node->expanded && (node->first_child >= 0 || node->has_children_hint))
        {
            /* The uncovering first goes through the revert event and the lazy loading of the adapter. */
            next.action = TKUI_TREE_NAVIGATION_EXPAND;
            next.item = node->item;
        }
        else if (node->first_child >= 0)
        {
            next.action = TKUI_TREE_NAVIGATION_CURRENT;
            next.item = node->first_child;
        }
    }
    *result = next;
    return TKUI_OK;
}

/**
 * @brief Prepares a non-alterative UTF-8 snapshot of the model for general Left/Right calculation.
 * @param model Initialized model, not NULL; ownership is not transferred.
 * @param current Live permanent ID or -1.
 * @param command LEFT/RIGHT; other values are rejected by the general calculation.
 * @param result Required exit; saved on error.
 * @return OK or ARGUMENT; revision and model resources remain the same.
 */
tkui_status tkui_core_tree_model_navigate(const tkui_tree_model *model,
                                          int current,
                                          tkui_tree_navigation_command command,
                                          tkui_tree_navigation_result *result)
{
    tkui_tree_navigation_node node = { -1, -1, -1, 0, 0 };
    if (!model || current < -1)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    if (current >= 0)
    {
        if (!tkui_core_tree_model_item(model, current))
        {
            return TKUI_ERROR_ARGUMENT;
        }
        model_navigation_read(model, current, &node);
    }
    return tkui_core_tree_navigate(&node, command, result);
}
