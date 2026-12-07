/** @file @brief Transfer copy of text between C99 gallery components. */
#ifndef TACTIK_DEMO_DATA_DRAG_VIEW_H
#define TACTIK_DEMO_DATA_DRAG_VIEW_H

/**
 * @brief Writes the entire packet by the recipient and rolls back the added strings on error.
 * @param event The borrowed event of the current UI thread at the time of call; not NULL.
 * @param context Borrowed demo_view state, lasting longer than the handler; not NULL.
 * @return Returns nothing; handled only confirms a successful write.
 */
static void demo_data_drag_event(tkui_event_utf8 *event, void *context)
{
    demo_view *view = (demo_view *)context;
    if (event->source == view->data_drag_target)
    {
        if (event->type == TKUI_DATA_DRAG_ENTER || event->type == TKUI_DATA_DRAG_OVER)
        {
            event->handled = 1;
            demo_remember_status(view,
                                 tkui_set_text_utf8(view->data_drag_status,
                                                    event->drag_item_count > 1
                                                        ? "Release to copy selected rows"
                                                        : "Release to copy this row"));
        }
        else if (event->type == TKUI_DATA_DROP)
        {
            int initial_count = tkui_list_box_count(event->source);
            int index;
            tkui_status result = TKUI_OK;
            for (index = 0; index < event->drag_item_count; ++index)
            {
                result =
                    tkui_list_box_add_item_utf8(event->source, event->drag_items[index].text, NULL);
                if (result != TKUI_OK)
                {
                    break;
                }
            }
            if (result != TKUI_OK)
            {
                /* The confirmation applies to the whole package, so partial record is unrolled. */
                while (tkui_list_box_count(event->source) > initial_count)
                {
                    int last = tkui_list_box_count(event->source) - 1;
                    if (tkui_list_box_remove_item(event->source, last) != TKUI_OK)
                    {
                        break;
                    }
                }
            }
            demo_remember_status(view, result);
            event->handled = result == TKUI_OK;
        }
    }
    if (event->type == TKUI_DATA_DRAG_STARTING)
    {
        demo_remember_status(
            view,
            tkui_set_text_utf8(view->data_drag_status, "Drag to Received copies; Escape cancels"));
    }
    else if (event->type == TKUI_DATA_DRAG_COMPLETED)
    {
        demo_remember_status(view,
                             tkui_set_text_utf8(view->data_drag_status,
                                                event->cancel                ? "Copy cancelled"
                                                : event->drag_item_count > 1 ? "Rows copied"
                                                                             : "Row copied"));
    }
}

/**
 * @brief Creates three allocation sources and a recipient with a full packet confirmation.
 * @param view Borrowed state from C99 gallery; not NULL.
 * @param page Borrowed page container; not NULL, ownership is retained.
 * @return Returns nothing; the created components belong to the demo window.
 */
static void demo_build_data_drag_page(demo_view *view, tkui_widget *page)
{
    tkui_widget *row;
    tkui_widget *column;
    int index;
    static const char *const titles[] = { "ListBox", "ListView", "TreeView" };
    static const char *const source_names[] = { "Drag ListBox row",
                                                "Drag ListView row",
                                                "Drag TreeView node" };
    demo_font(view,
              demo_label_utf8(view, page, "Copy selected rows between components", TKUI_FILL, 30),
              20);
    demo_label_utf8(
        view,
        page,
        "Drag selected rows to Received copies. Escape cancels. Ctrl/Shift selects list rows; "
        "tree checkboxes select nodes. Original rows stay in place.",
        TKUI_FILL,
        44);
    row = demo_layout(view, tkui_row_layout(page), TKUI_FILL, 190, 0, 12);
    for (index = 0; index < 3; ++index)
    {
        tkui_widget *source;
        column = demo_layout(view, tkui_column_layout(row), TKUI_FILL, TKUI_FILL, 0, 8);
        demo_label_utf8(view, column, titles[index], TKUI_FILL, 24);
        source = index == 0   ? tkui_list_box(column)
                 : index == 1 ? tkui_list_view(column)
                              : tkui_tree_view(column);
        view->data_drag_sources[index] = demo_layout(view, source, TKUI_FILL, TKUI_FILL, 0, 0);
        demo_remember_status(view, tkui_set_text_utf8(source, source_names[index]));
        if (index == 0)
        {
            demo_remember_status(view, tkui_list_box_add_item_utf8(source, "Report", NULL));
            demo_remember_status(view, tkui_list_box_add_item_utf8(source, "Settings", NULL));
            demo_remember_status(
                view, tkui_list_box_set_selection_mode(source, TKUI_LIST_VIEW_EXTENDED_SELECTION));
            demo_remember_status(view, tkui_list_box_set_item_selected(source, 0, 1));
            demo_remember_status(view, tkui_list_box_set_item_selected(source, 1, 1));
        }
        else if (index == 1)
        {
            demo_remember_status(view, tkui_list_view_set_view(source, TKUI_LIST_VIEW_LIST));
            tkui_list_view_add_item_utf8(source, "ListView record", NULL);
            tkui_list_view_add_item_utf8(source, "Another record", NULL);
            demo_remember_status(
                view, tkui_list_view_set_selection_mode(source, TKUI_LIST_VIEW_EXTENDED_SELECTION));
            demo_remember_status(view, tkui_list_view_set_item_selected(source, 0, 1));
            demo_remember_status(view, tkui_list_view_set_item_selected(source, 1, 1));
        }
        else
        {
            int root = tkui_tree_view_add_item_utf8(source, -1, "Documents", NULL);
            tkui_tree_view_add_item_utf8(source, root, "Project notes", NULL);
            demo_remember_status(view, tkui_tree_view_set_expanded(source, root, 1));
            demo_remember_status(
                view, tkui_tree_view_set_selection_mode(source, TKUI_TREE_VIEW_MULTIPLE_SELECTION));
            demo_remember_status(view, tkui_tree_view_set_item_selected(source, root, 1));
        }
        demo_remember_status(view, tkui_set_drag_enabled(source, 1));
        demo_remember_status(view, tkui_set_drag_selection_enabled(source, 1));
        demo_remember_status(view, tkui_on_event_utf8(source, demo_data_drag_event, view, NULL));
    }
    demo_label_utf8(view, page, "Received copies", TKUI_FILL, 28);
    view->data_drag_target = demo_layout(view, tkui_list_box(page), TKUI_FILL, 180, 0, 0);
    demo_remember_status(view, tkui_set_text_utf8(view->data_drag_target, "Drop receiver"));
    demo_remember_status(view, tkui_set_drop_enabled(view->data_drag_target, 1));
    demo_remember_status(
        view, tkui_on_event_utf8(view->data_drag_target, demo_data_drag_event, view, NULL));
    view->data_drag_status =
        demo_label_utf8(view, page, "Ready to copy selected rows", TKUI_FILL, 36);
}

#endif
