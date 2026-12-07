/**
 * @file
 * @brief Page of work with the tree in the gallery C99.
 * @note String capacity is bytes; a 4 * previous size reserve preserves all Unicode scalars.
 */
#ifndef TACTIK_DEMO_TREE_VIEW_H
#define TACTIK_DEMO_TREE_VIEW_H

/** @brief Indexes of the tree property switches on the example page. */
enum demo_tree_option
{
    DEMO_TREE_ENABLED,
    DEMO_TREE_CHECKBOXES,
    DEMO_TREE_BLOCK_EXPANSION,
    DEMO_TREE_ROW_HEIGHT,
    DEMO_TREE_INDENTATION,
    DEMO_TREE_SORT_SCOPE,
    DEMO_TREE_SELECTION_MODE,
    DEMO_TREE_AFTER_REMOVE,
    DEMO_TREE_OPTION_COUNT
};

/**
 * @brief Displays the result of the action next to the tree and in the general status bar.
 * @param view Non-null, caller-owned state of the demo window.
 * @param message Diagnostic message; non-NULL, null-complete string, ownership not passed.
 * @return No return value.
 */
static void demo_tree_message(demo_view *view, const char *message)
{
    demo_remember_status(view, tkui_set_text_utf8(view->tree_status, message));
    demo_remember_status(view, tkui_set_text_utf8(view->status_label, message));
}

/**
 * @brief Shows only the selection and check action available in the current mode.
 * @param view Non-null, caller-owned state of the demo window.
 * @param mode The mode of operation of the component or theme as specified by the corresponding enumeration.
 * @return No return value.
 */
static void demo_tree_refresh_actions(demo_view *view, tkui_tree_view_selection_mode mode)
{
    int multiple = mode == TKUI_TREE_VIEW_MULTIPLE_SELECTION;
    int action;

    tkui_set_enabled(view->tree_actions[DEMO_TREE_SELECT_ALL], multiple);
    tkui_set_enabled(view->tree_actions[DEMO_TREE_CLEAR_CHOSEN],
                     mode != TKUI_TREE_VIEW_NONE_SELECTION);
    tkui_set_enabled(view->tree_options[DEMO_TREE_CHECKBOXES], !multiple);
    for (action = DEMO_TREE_UNCHECKED; action <= DEMO_TREE_MIXED; ++action)
    {
        tkui_set_enabled(view->tree_actions[action], !multiple);
    }
    demo_remember_status(view,
                         tkui_set_text_utf8(view->tree_actions[DEMO_TREE_DESELECT],
                                            mode == TKUI_TREE_VIEW_SINGLE_SELECTION
                                                ? "Clear selection"
                                                : "Clear focus"));
}

/**
 * @brief Reads the host and connection status, keeping the original font size.
 * @param view Non-null, caller-owned state of the demo window.
 * @return No return value.
 */
static void demo_tree_refresh_details(demo_view *view)
{
    static const char *checks[] = { "Unchecked", "Checked", "Mixed" };
    static const char *modes[] = { "Single", "None", "Multiple" };
    char text[4 * 96] = { 0 };
    char details[4 * 512] = { 0 };
    tkui_tree_view_selection_mode mode = tkui_tree_view_get_selection_mode(view->tree);
    int item = tkui_tree_view_get_current_item(view->tree);

    demo_tree_refresh_actions(view, mode);
    if (item < 0)
    {
        if (mode != TKUI_TREE_VIEW_SINGLE_SELECTION)
        {
            demo_utf8_format(details,
                             sizeof(details) / sizeof(details[0]),
                             "No focused node.\nSelection: %s   Chosen: %d\nFirst chosen ID: %d",
                             modes[mode],
                             tkui_tree_view_get_selected_count(view->tree),
                             tkui_tree_view_get_selected_item(view->tree, 0));
            demo_remember_status(view, tkui_set_text_utf8(view->tree_details, details));
            return;
        }
        demo_remember_status(view,
                             tkui_set_text_utf8(view->tree_details,
                                                "No node selected.\n"
                                                "Choose a node to inspect its stable ID,\n"
                                                "relations, check state and borrowed data."));
        return;
    }
    tkui_tree_view_get_item_text_utf8(view->tree, item, text, sizeof(text));
    demo_utf8_format(details,
                     sizeof(details) / sizeof(details[0]),
                     "%s\nID: %d   Parent: %d\nFirst child: %d   Next sibling: %d\n"
                     "Has children: %s   Expanded: %s\nCheck: %s   Data: %d",
                     text,
                     item,
                     tkui_tree_view_get_parent(view->tree, item),
                     tkui_tree_view_get_first_child(view->tree, item),
                     tkui_tree_view_get_next_sibling(view->tree, item),
                     tkui_tree_view_can_expand(view->tree, item) ? "yes" : "no",
                     tkui_tree_view_is_expanded(view->tree, item) ? "yes" : "no",
                     checks[tkui_tree_view_get_check_state(view->tree, item)],
                     (int)(intptr_t)tkui_tree_view_get_item_data(view->tree, item));
    if (mode != TKUI_TREE_VIEW_SINGLE_SELECTION)
    {
        demo_utf8_format(details + strlen(details),
                         (sizeof(details) / sizeof(details[0]) - strlen(details)),
                         "\nSelection: %s   Chosen: %d\nFocused chosen: %s   First ID: %d",
                         modes[mode],
                         tkui_tree_view_get_selected_count(view->tree),
                         tkui_tree_view_is_item_selected(view->tree, item) ? "yes" : "no",
                         tkui_tree_view_get_selected_item(view->tree, 0));
    }
    demo_remember_status(view, tkui_set_text_utf8(view->tree_details, details));
}

/**
 * @brief Adds a node with a stable ID and demo data.
 * @param view Non-null, caller-owned state of the demo window.
 * @param parent The index of the parent node; -1 means the root of the model.
 * @param text Input text; non-NULL, string with null ending, ownership not passed.
 * @return The index of the added host or a negative value in case of an API error.
 */
static int demo_tree_add(demo_view *view, int parent, const char *text)
{
    int item = tkui_tree_view_add_item_utf8(view->tree, parent, text, NULL);
    if (item < 0)
    {
        demo_remember_status(view, tkui_app_last_status(view->app));
        return item;
    }
    demo_remember_status(
        view, tkui_tree_view_set_item_data(view->tree, item, (void *)(intptr_t)(item + 100)));
    /* data here encodes a number for the inspector; it cannot be renamed or released. */
    return item;
}

/**
 * @brief Restores data by group, preserving the selection mode and deletion policy.
 * @param view Non-null, caller-owned state of the demo window.
 * @return No return value.
 */
static void demo_tree_seed(demo_view *view)
{
    int active;
    int first;

    demo_remember_status(view, tkui_tree_view_begin_update(view->tree));
    /* Cleanup preserves the properties of the same tree; the user's mode selection is not lost. */
    demo_remember_status(view, tkui_tree_view_clear(view->tree));
    demo_remember_status(view, tkui_tree_view_reserve(view->tree, 64));
    active = demo_tree_add(view, -1, "Active units");
    first = demo_tree_add(view, active, "Alpha-1");
    demo_tree_add(view, active, "Bravo-2");
    demo_tree_add(view, active, "Charlie-3");
    view->tree_archive = demo_tree_add(view, -1, "Archive (lazy)");
    if (active >= 0 && first >= 0 && view->tree_archive >= 0)
    {
        demo_remember_status(view,
                             tkui_tree_view_set_children_hint(view->tree, view->tree_archive, 1));
        demo_remember_status(view,
                             tkui_tree_view_set_check_state(view->tree, active, TKUI_TREE_MIXED));
        demo_remember_status(view,
                             tkui_tree_view_set_check_state(view->tree, first, TKUI_TREE_CHECKED));
        demo_remember_status(view, tkui_tree_view_set_expanded(view->tree, active, 1));
        demo_remember_status(view, tkui_tree_view_set_current_item(view->tree, first));
    }
    demo_remember_status(view, tkui_tree_view_end_update(view->tree));
    demo_tree_refresh_details(view);
}

/**
 * @brief Looks for a loaded host through bypass and precise search among neighbors.
 * @param view Non-null, caller-owned state of the demo window.
 * @param text Input text; non-NULL, string with null ending, ownership not passed.
 * @return The index of the first node with the specified caption; -1 if no node was found.
 */
static int demo_tree_find(demo_view *view, const char *text)
{
    int item = tkui_tree_view_get_first_child(view->tree, -1);
    while (item >= 0)
    {
        int parent = tkui_tree_view_get_parent(view->tree, item);
        int found = tkui_tree_view_find_text_utf8(view->tree, parent, text);
        int child;
        if (found >= 0)
        {
            return found;
        }
        child = tkui_tree_view_get_first_child(view->tree, item);
        if (child >= 0)
        {
            item = child;
        }
        else
        {
            int next = tkui_tree_view_get_next_sibling(view->tree, item);
            while (next < 0 && parent >= 0)
            {
                item = parent;
                parent = tkui_tree_view_get_parent(view->tree, item);
                next = tkui_tree_view_get_next_sibling(view->tree, item);
            }
            item = next;
        }
    }
    return -1;
}

/**
 * @brief Loads the archive, checks captions for correction, and displays tree events.
 * @param event UTF-8 event of the current call; not NULL, belongs to the library and is not saved.
 * @param context Non-null scenario state borrowed for the duration of the call.
 * @return No return value.
 */
static void demo_tree_event(tkui_event_utf8 *event, void *context)
{
    demo_view *view = (demo_view *)context;
    char text[4 * 96] = { 0 };
    char message[4 * 192] = { 0 };
    int index;

    if (event->type == TKUI_EXPANDING)
    {
        if (tkui_get_checked(view->tree_options[DEMO_TREE_BLOCK_EXPANSION]))
        {
            event->cancel = 1;
            demo_tree_message(view, "Tree expansion blocked. Uncheck Block expansion to continue.");
            return;
        }
        if (event->value == view->tree_archive &&
            tkui_tree_view_get_first_child(view->tree, view->tree_archive) < 0)
        {
            /* EXPANDING comes to the unveiling: new children will be included in the first show of the branch. */
            demo_remember_status(view, tkui_tree_view_begin_update(view->tree));
            for (index = 1; index <= 24; ++index)
            {
                demo_utf8_format(text, sizeof(text) / sizeof(text[0]), "Reserve-%02d", index);
                if (demo_tree_add(view, view->tree_archive, text) < 0)
                {
                    event->cancel = 1;
                    break;
                }
            }
            demo_remember_status(
                view, tkui_tree_view_set_children_hint(view->tree, view->tree_archive, 0));
            demo_remember_status(view, tkui_tree_view_end_update(view->tree));
        }
        return;
    }
    if (event->type == TKUI_TREE_EDIT_STARTING)
    {
        demo_tree_message(view, "Edit label: Enter saves, Escape cancels. Use 1-95 characters.");
        return;
    }
    if (event->type == TKUI_TREE_VALIDATING)
    {
        /* Keep the previous 95 UTF-16 units regardless of the number of UTF-8 bytes. */
        if (!demo_utf8_text_fits(event->text, 95))
        {
            event->cancel = 1;
            demo_tree_message(view, "Label rejected: enter 1-95 characters, or press Escape.");
        }
        return;
    }
    if (event->type == TKUI_TREE_EDIT_FINISHED)
    {
        demo_tree_refresh_details(view);
        if (!event->cancel)
        {
            tkui_tree_view_get_item_text_utf8(view->tree, event->value, text, sizeof(text));
            demo_remember_status(view, tkui_set_text_utf8(view->tree_text, text));
        }
        demo_tree_message(view,
                          event->cancel
                              ? "Label editing cancelled; the original caption is preserved."
                              : "Label saved; node ID, data, selection and checks are preserved.");
        return;
    }
    if (event->type != TKUI_CHANGE && event->type != TKUI_ACTIVATE &&
        event->type != TKUI_ITEM_CHECK && event->type != TKUI_EXPANDED &&
        event->type != TKUI_COLLAPSED)
    {
        return;
    }
    demo_tree_refresh_details(view);
    if (event->value < 0)
    {
        demo_tree_message(view, "No tree node selected.");
        return;
    }
    if (!tkui_tree_view_get_item_text_utf8(view->tree, event->value, text, sizeof(text)))
    {
        return;
    }
    if (event->type == TKUI_CHANGE)
    {
        demo_remember_status(view, tkui_set_text_utf8(view->tree_text, text));
    }
    demo_utf8_format(message,
                     sizeof(message) / sizeof(message[0]),
                     "Tree: %s (%s), stable ID %d.",
                     text,
                     event->type == TKUI_ACTIVATE     ? "activated"
                     : event->type == TKUI_ITEM_CHECK ? "check changed"
                     : event->type == TKUI_EXPANDED   ? "expanded"
                     : event->type == TKUI_COLLAPSED  ? "collapsed"
                                                      : "selected",
                     event->value);
    demo_tree_message(view, message);
}

/**
 * @brief Apply the tree settings and the deletion policy immediately without changing the tree data.
 * @param event UTF-8 event of the current call; not NULL, belongs to the library and is not saved.
 * @param context Non-null scenario state borrowed for the duration of the call.
 * @return No return value.
 */
static void demo_tree_option_event(tkui_event_utf8 *event, void *context)
{
    demo_view *view = (demo_view *)context;
    static const int heights[] = { 0, 24, 32, 44 };
    static const int indentations[] = { 16, 24, 32 };
    if (event->type != TKUI_CHANGE)
    {
        return;
    }
    if (event->source == view->tree_options[DEMO_TREE_ENABLED])
    {
        tkui_set_enabled(view->tree, event->value);
    }
    else if (event->source == view->tree_options[DEMO_TREE_CHECKBOXES])
    {
        demo_remember_status(view, tkui_tree_view_set_checkboxes(view->tree, event->value));
    }
    else if (event->source == view->tree_options[DEMO_TREE_ROW_HEIGHT] && event->value >= 0 &&
             event->value < 4)
    {
        demo_remember_status(view,
                             tkui_tree_view_set_row_height(view->tree, heights[event->value]));
    }
    else if (event->source == view->tree_options[DEMO_TREE_INDENTATION] && event->value >= 0 &&
             event->value < 3)
    {
        demo_remember_status(
            view, tkui_tree_view_set_indentation(view->tree, indentations[event->value]));
    }
    else if (event->source == view->tree_options[DEMO_TREE_SELECTION_MODE] && event->value >= 0 &&
             event->value < 3)
    {
        demo_remember_status(view,
                             tkui_tree_view_set_selection_mode(
                                 view->tree, (tkui_tree_view_selection_mode)event->value));
        demo_tree_message(view,
                          event->value == TKUI_TREE_VIEW_MULTIPLE_SELECTION
                              ? "Choose branches with selection checks; arrows move focus."
                          : event->value == TKUI_TREE_VIEW_NONE_SELECTION
                              ? "Selection is off. Click a label or press Enter to invoke it."
                              : "Single selection follows the focused node.");
    }
    else if (event->source == view->tree_options[DEMO_TREE_AFTER_REMOVE] && event->value >= 0 &&
             event->value < 3)
    {
        demo_remember_status(
            view,
            tkui_set_selection_after_remove(view->tree, (tkui_selection_after_remove)event->value));
        demo_tree_message(view,
                          event->value == TKUI_SELECTION_AFTER_REMOVE_CLEAR
                              ? "Removing the focused branch clears its selection and focus."
                          : event->value == TKUI_SELECTION_AFTER_REMOVE_NEXT
                              ? "Removing the focused branch selects the next node, "
                                "or the previous node at the end."
                              : "Removing the focused branch uses the default tree behavior.");
    }
    demo_tree_refresh_details(view);
}

/**
 * @brief Performs tree operations, including branch transfers with ID and data preservation.
 * @param event UTF-8 event of the current call; not NULL, belongs to the library and is not saved.
 * @param context Non-null scenario state borrowed for the duration of the call.
 * @return No return value.
 */
static void demo_tree_action_event(tkui_event_utf8 *event, void *context)
{
    demo_view *view = (demo_view *)context;
    char text[4 * 96] = { 0 };
    char message[4 * 256] = { 0 };
    int action;
    int item = tkui_tree_view_get_current_item(view->tree);
    int target = -1;
    int needs_selection;
    if (event->type != TKUI_CLICK)
    {
        return;
    }
    for (action = 0; action < DEMO_TREE_ACTION_COUNT; ++action)
    {
        if (event->source == view->tree_actions[action])
        {
            break;
        }
    }
    needs_selection = action == DEMO_TREE_ADD_CHILD || action == DEMO_TREE_INSERT ||
                      action == DEMO_TREE_REMOVE || action == DEMO_TREE_RENAME ||
                      action == DEMO_TREE_TOGGLE_EXPANDED || action == DEMO_TREE_ENSURE_VISIBLE ||
                      action == DEMO_TREE_SET_DATA || action == DEMO_TREE_PARENT ||
                      action == DEMO_TREE_FIRST_CHILD || action == DEMO_TREE_NEXT_SIBLING ||
                      action == DEMO_TREE_MOVE_UP || action == DEMO_TREE_MOVE_DOWN ||
                      action == DEMO_TREE_OUTDENT || action == DEMO_TREE_EDIT_LABEL ||
                      (action >= DEMO_TREE_UNCHECKED && action <= DEMO_TREE_MIXED);
    if (needs_selection && item < 0)
    {
        demo_tree_message(view, "Select a tree node first.");
        return;
    }
    tkui_get_text_utf8(view->tree_text, text, sizeof(text));
    switch (action)
    {
        case DEMO_TREE_ADD_ROOT:
        case DEMO_TREE_ADD_CHILD:
        case DEMO_TREE_INSERT:
        {
            int parent = action == DEMO_TREE_ADD_ROOT ? -1 : item;
            if (!text[0])
            {
                demo_utf8_format(
                    text, sizeof(text) / sizeof(text[0]), "New node %d", ++view->tree_serial);
            }
            if (action == DEMO_TREE_INSERT)
            {
                parent = tkui_tree_view_get_parent(view->tree, item);
                target = tkui_tree_view_insert_item_utf8(view->tree, parent, item, text, NULL);
                if (target >= 0)
                {
                    demo_remember_status(view,
                                         tkui_tree_view_set_item_data(
                                             view->tree, target, (void *)(intptr_t)(target + 100)));
                }
                else
                {
                    demo_remember_status(view, tkui_app_last_status(view->app));
                }
            }
            else
            {
                target = demo_tree_add(view, parent, text);
            }
            break;
        }
        case DEMO_TREE_REMOVE:
            /* target remains -1: the new current node is defined only by the component policy. */
            demo_remember_status(view, tkui_tree_view_remove_item(view->tree, item));
            demo_tree_message(view, "Node and all descendants removed; surviving IDs stay stable.");
            break;
        case DEMO_TREE_MOVE_UP:
        case DEMO_TREE_MOVE_DOWN:
        {
            int parent = tkui_tree_view_get_parent(view->tree, item);
            int sibling = action == DEMO_TREE_MOVE_UP
                              ? tkui_tree_view_get_previous_sibling(view->tree, item)
                              : tkui_tree_view_get_next_sibling(view->tree, item);
            if (sibling < 0)
            {
                demo_tree_message(view, "This node is already at the edge of its sibling list.");
                break;
            }
            demo_remember_status(view,
                                 tkui_tree_view_move_item(
                                     view->tree,
                                     item,
                                     parent,
                                     action == DEMO_TREE_MOVE_UP
                                         ? sibling
                                         : tkui_tree_view_get_next_sibling(view->tree, sibling)));
            demo_tree_message(view, "Subtree reordered; IDs, data and check states preserved.");
            break;
        }
        case DEMO_TREE_OUTDENT:
        {
            int parent = tkui_tree_view_get_parent(view->tree, item);
            if (parent < 0)
            {
                demo_tree_message(view, "This node is already at the root level.");
                break;
            }
            demo_remember_status(
                view,
                tkui_tree_view_move_item(view->tree,
                                         item,
                                         tkui_tree_view_get_parent(view->tree, parent),
                                         tkui_tree_view_get_next_sibling(view->tree, parent)));
            demo_tree_message(view, "Subtree moved after its parent; node IDs stay stable.");
            break;
        }
        case DEMO_TREE_RENAME:
            demo_remember_status(view, tkui_tree_view_set_item_text_utf8(view->tree, item, text));
            demo_tree_message(view, "Node renamed; its ID, state and data are preserved.");
            break;
        case DEMO_TREE_EDIT_LABEL:
            demo_remember_status(view, tkui_tree_view_begin_edit(view->tree, item));
            break;
        case DEMO_TREE_CLEAR:
            demo_remember_status(view, tkui_tree_view_clear(view->tree));
            view->tree_archive = -1;
            demo_tree_message(view, "Tree cleared. Add a root or reset the sample.");
            break;
        case DEMO_TREE_RESET:
            demo_tree_seed(view);
            demo_tree_message(view,
                              "Tree sample restored in one batch; removed IDs are not reused.");
            break;
        case DEMO_TREE_SORT_ASCENDING:
        case DEMO_TREE_SORT_DESCENDING:
        {
            int scope = tkui_combo_box_get_current_index(view->tree_options[DEMO_TREE_SORT_SCOPE]);
            if (scope > 0 && item < 0)
            {
                demo_tree_message(view, "Select a parent node to sort its children.");
                return;
            }
            demo_remember_status(view,
                                 tkui_tree_view_sort(view->tree,
                                                     scope == 0 ? -1 : item,
                                                     scope != 1,
                                                     action == DEMO_TREE_SORT_DESCENDING));
            demo_tree_message(view,
                              action == DEMO_TREE_SORT_ASCENDING
                                  ? "Tree sorted A-Z; node IDs and selection are preserved."
                                  : "Tree sorted Z-A; node IDs and selection are preserved.");
            break;
        }
        case DEMO_TREE_EXPAND_ALL:
            demo_remember_status(view, tkui_tree_view_expand_all(view->tree));
            break;
        case DEMO_TREE_COLLAPSE_ALL:
            demo_remember_status(view, tkui_tree_view_collapse_all(view->tree));
            break;
        case DEMO_TREE_TOGGLE_EXPANDED:
            demo_remember_status(
                view,
                tkui_tree_view_set_expanded(
                    view->tree, item, !tkui_tree_view_is_expanded(view->tree, item)));
            break;
        case DEMO_TREE_DESELECT:
            demo_remember_status(view, tkui_tree_view_set_current_item(view->tree, -1));
            break;
        case DEMO_TREE_SELECT_ALL:
            demo_remember_status(view, tkui_tree_view_select_all(view->tree));
            demo_tree_message(view,
                              "All loaded nodes chosen; lazy children inherit branch choice.");
            break;
        case DEMO_TREE_CLEAR_CHOSEN:
            demo_remember_status(view, tkui_tree_view_clear_selection(view->tree));
            demo_tree_message(view, "Chosen nodes cleared.");
            break;
        case DEMO_TREE_UNCHECKED:
        case DEMO_TREE_CHECKED:
        case DEMO_TREE_MIXED:
            demo_remember_status(
                view,
                tkui_tree_view_set_check_state(
                    view->tree, item, (tkui_tree_check_state)(action - DEMO_TREE_UNCHECKED)));
            break;
        case DEMO_TREE_FIND:
            target = demo_tree_find(view, text);
            if (target < 0)
            {
                demo_tree_message(view,
                                  "No loaded node matches this text. Expand lazy branches first.");
            }
            break;
        case DEMO_TREE_ENSURE_VISIBLE:
            demo_remember_status(view, tkui_tree_view_ensure_visible(view->tree, item));
            demo_tree_message(view,
                              "Selected node revealed; closed ancestors expand automatically.");
            break;
        case DEMO_TREE_SET_DATA:
            demo_remember_status(
                view,
                tkui_tree_view_set_item_data(
                    view->tree,
                    item,
                    (void *)((intptr_t)tkui_tree_view_get_item_data(view->tree, item) + 1)));
            demo_tree_message(view, "Borrowed node data increased by one.");
            break;
        case DEMO_TREE_READ_STATE:
            demo_utf8_format(message,
                             sizeof(message) / sizeof(message[0]),
                             "TreeView: nodes=%d current=%d checks=%d row=%d indent=%d enabled=%d",
                             tkui_tree_view_count(view->tree),
                             item,
                             tkui_tree_view_get_checkboxes(view->tree),
                             tkui_tree_view_get_row_height(view->tree),
                             tkui_tree_view_get_indentation(view->tree),
                             tkui_get_enabled(view->tree));
            if (tkui_tree_view_get_selection_mode(view->tree) != TKUI_TREE_VIEW_SINGLE_SELECTION)
            {
                demo_utf8_format(message + strlen(message),
                                 (sizeof(message) / sizeof(message[0]) - strlen(message)),
                                 " mode=%d selected=%d first=%d current_selected=%d",
                                 (int)tkui_tree_view_get_selection_mode(view->tree),
                                 tkui_tree_view_get_selected_count(view->tree),
                                 tkui_tree_view_get_selected_item(view->tree, 0),
                                 tkui_tree_view_is_item_selected(view->tree, item));
            }
            demo_tree_message(view, message);
            break;
        case DEMO_TREE_PARENT:
            target = tkui_tree_view_get_parent(view->tree, item);
            break;
        case DEMO_TREE_FIRST_CHILD:
            target = tkui_tree_view_get_first_child(view->tree, item);
            break;
        case DEMO_TREE_NEXT_SIBLING:
            target = tkui_tree_view_get_next_sibling(view->tree, item);
            break;
        default:
            return;
    }
    if (target >= 0)
    {
        demo_remember_status(view, tkui_tree_view_set_current_item(view->tree, target));
        demo_remember_status(view, tkui_tree_view_ensure_visible(view->tree, target));
    }
    else if (action >= DEMO_TREE_PARENT && action <= DEMO_TREE_NEXT_SIBLING)
    {
        demo_tree_message(view, "This node has no such relation.");
    }
    demo_tree_refresh_details(view);
}

/**
 * @brief Creates a compact page button and assigns a common handler.
 * @param view Non-null, caller-owned state of the demo window.
 * @param parent Parent container; not NULL, ownership remains with the application.
 * @param action A demonstration action associated with a component event.
 * @param text Input text; non-NULL, string with null ending, ownership not passed.
 * @param width Width in logical units 96 DPI or the special value layout.
 * @return No return value.
 */
static void demo_tree_button(
    demo_view *view, tkui_widget *parent, demo_tree_action action, const char *text, int width)
{
    tkui_widget *button = demo_layout(view, tkui_button_utf8(parent, text), width, 32, 0, 0);
    view->tree_actions[action] = button;
    demo_remember_status(view, tkui_button_set_variant(button, TKUI_BUTTON_SECONDARY));
    demo_remember_status(view, tkui_on_event_utf8(button, demo_tree_action_event, view, NULL));
}

/**
 * @brief Creates a page with the branch move, deletion policy, parameters, and host inspector.
 * @param view Non-null, caller-owned state of the demo window.
 * @param page Page script component; not NULL, ownership remains with the application.
 * @return No return value.
 */
static void demo_build_tree_page(demo_view *view, tkui_widget *page)
{
    static const char *heights[] = { "Auto height", "24 DIP", "32 DIP", "44 DIP" };
    static const char *indentations[] = { "16 DIP", "24 DIP", "32 DIP" };
    static const char *scopes[] = { "All branches", "Selected children", "Selected subtree" };
    static const char *modes[] = { "Single", "None", "Multiple" };
    static const char *removal_policies[] = { "Default behavior",
                                              "Clear selection",
                                              "Select next" };
    tkui_widget *row;
    tkui_widget *body;
    tkui_widget *inspector;
    tkui_widget *editor;
    int index;

    demo_font(view,
              demo_label_utf8(view, page, "TreeView: hierarchy and node states", TKUI_FILL, 28),
              20);
    demo_appearance_add(
        view,
        demo_label_utf8(
            view,
            page,
            "Arrows move focus. Click a label or press Enter to invoke; type to search. Archive loads 24 nodes on demand.",
            TKUI_FILL,
            38),
        DEMO_MUTED);
    row = demo_layout(view, tkui_row_layout(page), TKUI_FILL, 32, 0, 8);
    view->tree_options[DEMO_TREE_ENABLED] =
        demo_layout(view, tkui_checkbox_utf8(row, "Tree enabled"), 132, TKUI_FILL, 0, 0);
    view->tree_options[DEMO_TREE_CHECKBOXES] =
        demo_layout(view, tkui_checkbox_utf8(row, "Show checks"), 128, TKUI_FILL, 0, 0);
    view->tree_options[DEMO_TREE_BLOCK_EXPANSION] =
        demo_layout(view, tkui_checkbox_utf8(row, "Block expansion"), 162, TKUI_FILL, 0, 0);
    demo_label_utf8(view, row, "Row", 34, TKUI_FILL);
    view->tree_options[DEMO_TREE_ROW_HEIGHT] =
        demo_layout(view, tkui_combo_box(row), TKUI_FILL, TKUI_FILL, 0, 0);
    demo_label_utf8(view, row, "Indent", 46, TKUI_FILL);
    view->tree_options[DEMO_TREE_INDENTATION] =
        demo_layout(view, tkui_combo_box(row), 106, TKUI_FILL, 0, 0);
    for (index = 0; index < 4; ++index)
    {
        demo_remember_status(view,
                             tkui_combo_box_add_item_utf8(
                                 view->tree_options[DEMO_TREE_ROW_HEIGHT], heights[index], NULL));
    }
    for (index = 0; index < 3; ++index)
    {
        demo_remember_status(view,
                             tkui_combo_box_add_item_utf8(view->tree_options[DEMO_TREE_INDENTATION],
                                                          indentations[index],
                                                          NULL));
    }
    tkui_set_checked(view->tree_options[DEMO_TREE_ENABLED], 1);
    tkui_set_checked(view->tree_options[DEMO_TREE_CHECKBOXES], 1);
    demo_remember_status(
        view, tkui_combo_box_set_current_index(view->tree_options[DEMO_TREE_ROW_HEIGHT], 1));
    demo_remember_status(
        view, tkui_combo_box_set_current_index(view->tree_options[DEMO_TREE_INDENTATION], 0));

    row = demo_layout(view, tkui_row_layout(page), TKUI_FILL, 32, 0, 6);
    view->tree_options[DEMO_TREE_SORT_SCOPE] =
        demo_layout(view, tkui_combo_box(row), TKUI_FILL, TKUI_FILL, 0, 0);
    for (index = 0; index < 3; ++index)
    {
        demo_remember_status(view,
                             tkui_combo_box_add_item_utf8(
                                 view->tree_options[DEMO_TREE_SORT_SCOPE], scopes[index], NULL));
    }
    demo_remember_status(
        view, tkui_combo_box_set_current_index(view->tree_options[DEMO_TREE_SORT_SCOPE], 0));
    demo_tree_button(view, row, DEMO_TREE_SORT_ASCENDING, "TreeView: sort A-Z", 150);
    demo_tree_button(view, row, DEMO_TREE_SORT_DESCENDING, "TreeView: sort Z-A", 150);
    demo_tree_button(view, row, DEMO_TREE_EXPAND_ALL, "Expand", 80);
    demo_tree_button(view, row, DEMO_TREE_COLLAPSE_ALL, "Collapse", 80);
    demo_tree_button(view, row, DEMO_TREE_DESELECT, "Clear selection", 122);

    row = demo_layout(view, tkui_row_layout(page), TKUI_FILL, 32, 0, 6);
    demo_label_utf8(view, row, "Selection", 70, TKUI_FILL);
    view->tree_options[DEMO_TREE_SELECTION_MODE] =
        demo_layout(view, tkui_combo_box(row), 140, TKUI_FILL, 0, 0);
    for (index = 0; index < 3; ++index)
    {
        demo_remember_status(view,
                             tkui_combo_box_add_item_utf8(
                                 view->tree_options[DEMO_TREE_SELECTION_MODE], modes[index], NULL));
    }
    demo_remember_status(
        view, tkui_combo_box_set_current_index(view->tree_options[DEMO_TREE_SELECTION_MODE], 0));
    demo_tree_button(view, row, DEMO_TREE_SELECT_ALL, "Select all", 100);
    demo_tree_button(view, row, DEMO_TREE_CLEAR_CHOSEN, "Clear chosen", 118);
    demo_appearance_add(
        view,
        demo_label_utf8(view, row, "Multiple: checks choose whole branches.", TKUI_FILL, TKUI_FILL),
        DEMO_MUTED);

    /* A separate row keeps the normal width of fields and radio buttons on a narrow window. */
    row = demo_layout(view, tkui_row_layout(page), TKUI_FILL, 32, 0, 6);
    demo_label_utf8(view, row, "After removal", 104, TKUI_FILL);
    view->tree_options[DEMO_TREE_AFTER_REMOVE] =
        demo_layout(view, tkui_combo_box(row), 180, TKUI_FILL, 0, 0);
    for (index = 0; index < 3; ++index)
    {
        demo_remember_status(
            view,
            tkui_combo_box_add_item_utf8(
                view->tree_options[DEMO_TREE_AFTER_REMOVE], removal_policies[index], NULL));
    }
    demo_remember_status(
        view, tkui_combo_box_set_current_index(view->tree_options[DEMO_TREE_AFTER_REMOVE], 0));
    demo_appearance_add(view,
                        demo_label_utf8(view,
                                        row,
                                        "Remove subtree applies this policy to the focused branch.",
                                        TKUI_FILL,
                                        TKUI_FILL),
                        DEMO_MUTED);

    body = demo_layout(view, tkui_row_layout(page), TKUI_FILL, TKUI_FILL, 0, 10);
    view->tree = demo_layout(view, tkui_tree_view(body), TKUI_FILL, TKUI_FILL, 4, 0);
    demo_remember_status(view, tkui_set_text_utf8(view->tree, "Unit hierarchy"));
    demo_remember_status(view, tkui_tree_view_set_checkboxes(view->tree, 1));
    demo_remember_status(view, tkui_tree_view_set_row_height(view->tree, 24));
    demo_remember_status(view, tkui_tree_view_set_indentation(view->tree, 16));
    demo_remember_status(view, tkui_tree_view_set_editable(view->tree, 1));
    demo_remember_status(
        view,
        tkui_set_tooltip_utf8(view->tree,
                              "Left / Right collapse or expand; Enter activates.\n"
                              "Space toggles a check; multiple mode chooses a branch.\n"
                              "F2 edits the label; Enter saves, Escape cancels.\n"
                              "Archive loads its children on first expansion."));
    inspector = demo_appearance_add(
        view, demo_layout(view, tkui_column_layout(body), 302, TKUI_FILL, 10, 6), DEMO_PANEL);
    demo_font(view, demo_label_utf8(view, inspector, "Focused node", TKUI_FILL, 22), 16);
    view->tree_details = demo_label_utf8(view, inspector, "", TKUI_FILL, 144);
    row = demo_layout(view, tkui_row_layout(inspector), TKUI_FILL, 32, 0, 4);
    demo_tree_button(view, row, DEMO_TREE_UNCHECKED, "Unchecked", TKUI_FILL);
    demo_tree_button(view, row, DEMO_TREE_CHECKED, "Checked", TKUI_FILL);
    demo_tree_button(view, row, DEMO_TREE_MIXED, "Mixed", TKUI_FILL);
    row = demo_layout(view, tkui_row_layout(inspector), TKUI_FILL, 32, 0, 4);
    demo_tree_button(view, row, DEMO_TREE_PARENT, "Parent", TKUI_FILL);
    demo_tree_button(view, row, DEMO_TREE_FIRST_CHILD, "First child", TKUI_FILL);
    demo_tree_button(view, row, DEMO_TREE_NEXT_SIBLING, "Next sibling", TKUI_FILL);
    row = demo_layout(view, tkui_row_layout(inspector), TKUI_FILL, 32, 0, 4);
    demo_tree_button(view, row, DEMO_TREE_TOGGLE_EXPANDED, "Toggle branch", TKUI_FILL);
    demo_tree_button(view, row, DEMO_TREE_SET_DATA, "Node data +1", TKUI_FILL);
    row = demo_layout(view, tkui_row_layout(inspector), TKUI_FILL, 32, 0, 4);
    demo_tree_button(view, row, DEMO_TREE_EDIT_LABEL, "Edit label (F2)", TKUI_FILL);

    editor = demo_appearance_add(
        view, demo_layout(view, tkui_column_layout(page), TKUI_FILL, TKUI_AUTO, 10, 6), DEMO_PANEL);
    row = demo_layout(view, tkui_row_layout(editor), TKUI_FILL, 32, 0, 6);
    demo_label_utf8(view, row, "Text", 36, TKUI_FILL);
    view->tree_text =
        demo_layout(view, tkui_edit_line_utf8(row, "Alpha-1"), TKUI_FILL, TKUI_FILL, 0, 0);
    demo_remember_status(view, tkui_edit_line_set_max_length(view->tree_text, 95));
    demo_remember_status(
        view, tkui_edit_line_set_placeholder_utf8(view->tree_text, "Node label or exact search"));
    demo_tree_button(view, row, DEMO_TREE_RENAME, "Rename node", 118);
    demo_tree_button(view, row, DEMO_TREE_FIND, "Find node", 96);
    demo_tree_button(view, row, DEMO_TREE_ENSURE_VISIBLE, "Ensure node visible", 152);
    row = demo_layout(view, tkui_row_layout(editor), TKUI_FILL, 32, 0, 6);
    demo_tree_button(view, row, DEMO_TREE_ADD_ROOT, "Add root", TKUI_FILL);
    demo_tree_button(view, row, DEMO_TREE_ADD_CHILD, "Add child", TKUI_FILL);
    demo_tree_button(view, row, DEMO_TREE_INSERT, "Insert before", TKUI_FILL);
    demo_tree_button(view, row, DEMO_TREE_REMOVE, "Remove subtree", TKUI_FILL);
    demo_tree_button(view, row, DEMO_TREE_CLEAR, "Clear tree", TKUI_FILL);
    demo_tree_button(view, row, DEMO_TREE_RESET, "Reset tree", TKUI_FILL);
    row = demo_layout(view, tkui_row_layout(editor), TKUI_FILL, 32, 0, 6);
    demo_tree_button(view, row, DEMO_TREE_MOVE_UP, "Move subtree up", TKUI_FILL);
    demo_tree_button(view, row, DEMO_TREE_MOVE_DOWN, "Move subtree down", TKUI_FILL);
    demo_tree_button(view, row, DEMO_TREE_OUTDENT, "Move out of parent", TKUI_FILL);
    row = demo_layout(view, tkui_row_layout(page), TKUI_FILL, 40, 0, 8);
    demo_tree_button(view, row, DEMO_TREE_READ_STATE, "Read TreeView state", 164);
    view->tree_status = demo_appearance_add(
        view,
        demo_label_utf8(view,
                        row,
                        "Select a node, edit its text or expand the lazy archive.",
                        TKUI_FILL,
                        TKUI_FILL),
        DEMO_MUTED);
    demo_tree_seed(view);
    demo_remember_status(view, tkui_on_event_utf8(view->tree, demo_tree_event, view, NULL));
    for (index = 0; index < DEMO_TREE_OPTION_COUNT; ++index)
    {
        demo_remember_status(
            view,
            tkui_on_event_utf8(view->tree_options[index], demo_tree_option_event, view, NULL));
    }
}

#endif
