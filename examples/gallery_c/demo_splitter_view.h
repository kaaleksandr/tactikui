/**
 * @file
 * @brief Nested separators and saving of input in the C99 gallery.
 */
#ifndef TACTIK_DEMO_SPLITTER_VIEW_H
#define TACTIK_DEMO_SPLITTER_VIEW_H

/**
 * @brief Creates and configures a separator via the API of the current example language.
 * @param view Window state; not NULL, borrowed at call time.
 * @param parent Parent of the application; not NULL, ownership is not passed.
 * @param orientation TKUI_HORIZONTAL for left-to-right areas, TKUI_VERTICAL for top-to-bottom areas.
 * @param height Height in DIP or TKUI_FILL to fill the parent area.
 * @param first The minimum size of the first area is 0..32767 DIP along the split axis.
 * @param second The minimum size of the second area is 0..32767 DIP along the split axis.
 * @param thickness Thickness of interactive divider 1..64 DIP.
 * @return Borrowed container or NULL on creation error.
 */
static tkui_widget *demo_splitter_container(demo_view *view,
                                            tkui_widget *parent,
                                            tkui_orientation orientation,
                                            int height,
                                            int first,
                                            int second,
                                            int thickness)
{
    tkui_widget *splitter;
    splitter = tkui_splitter(parent, orientation);
    demo_remember_status(view, tkui_splitter_set_minimum_sizes(splitter, first, second));
    demo_remember_status(view, tkui_splitter_set_thickness(splitter, thickness));
    return demo_layout(view, splitter, TKUI_FILL, height, 0, 0);
}

/**
 * @brief Shows the previously applied panel sizes of both dividers and the last action.
 * @param view Window state; not NULL, all references are borrowed from the application.
 * @param action UTF-8 string with a terminating NUL; not NULL, not saved.
 * @return No value is returned; the size and state caption is updated.
 */
static void demo_splitter_read_position(demo_view *view, const char *action)
{
    char message[256];

    demo_utf8_format(message,
                     sizeof(message) / sizeof(message[0]),
                     "Split position: %d DIP | Details: %d DIP | %s",
                     tkui_splitter_get_actual_position(view->splitter_workspace),
                     tkui_splitter_get_actual_position(view->splitter_details),
                     action);
    demo_remember_status(view, tkui_set_text_utf8(view->splitter_status, message));
}

/**
 * @brief Handles separators, inspector hidden and program reset position.
 * @param event UTF-8 library event; not NULL, available only at call time.
 * @param context Window state; not NULL, ownership is not passed to the handler.
 * @return No value is returned; size, availability, and caption are updated immediately.
 */
static void demo_splitter_page_event(tkui_event_utf8 *event, void *context)
{
    demo_view *view = (demo_view *)context;

    if (event->type == TKUI_CLICK && event->source == view->splitter_reset)
    {
        demo_remember_status(view, tkui_splitter_set_position(view->splitter_workspace, TKUI_AUTO));
        demo_remember_status(view, tkui_splitter_set_position(view->splitter_details, TKUI_AUTO));
        demo_splitter_read_position(view, "Centered");
    }
    else if (event->type == TKUI_CLICK && event->source == view->splitter_read)
    {
        demo_splitter_read_position(view, "Current sizes");
    }
    else if (event->type == TKUI_CHANGE && event->source == view->splitter_hide)
    {
        tkui_set_visible(view->splitter_details, !tkui_get_checked(view->splitter_hide));
        demo_splitter_read_position(view, "Inspector visibility changed");
    }
    else if (event->type == TKUI_CHANGE && event->source == view->splitter_disable)
    {
        tkui_set_enabled(view->splitter_workspace, !tkui_get_checked(view->splitter_disable));
        demo_splitter_read_position(view, "Workspace availability changed");
    }
    else if (event->source == view->splitter_workspace || event->source == view->splitter_details)
    {
        if (event->type == TKUI_SPLITTER_DRAG_STARTED)
        {
            demo_splitter_read_position(view, "Dragging");
        }
        else if (event->type == TKUI_SPLITTER_DRAG_COMPLETED)
        {
            demo_splitter_read_position(view, event->cancel ? "Cancelled" : "Drag completed");
        }
        else if (event->type == TKUI_CHANGE)
        {
            demo_splitter_read_position(view, "Position changed");
        }
    }
}

/**
 * @brief Builds nested areas, compact text, native fields, and disabled sample.
 * @param view Window state; not NULL, borrowed at call time.
 * @param page The scroll area of the page; not NULL, ownership remains with the application.
 * @return No value returned; a Splitter page with nested panels is created.
 */
static void demo_build_splitter_page(demo_view *view, tkui_widget *page)
{
    tkui_widget *workspace;
    tkui_widget *details;
    tkui_widget *pane;
    tkui_widget *field;
    tkui_widget *actions;
    tkui_widget *disabled;
    tkui_style_utf8 style;
    int index;

    demo_font(
        view, demo_label_utf8(view, page, "Splitter: resize your workspace", TKUI_FILL, 28), 20);
    demo_appearance_add(
        view,
        demo_label_utf8(view,
                        page,
                        "Drag either divider to resize the panes. Press Escape to cancel a drag.\n"
                        "Tab focuses a divider; use its arrow keys or Home / End to resize.",
                        TKUI_FILL,
                        42),
        DEMO_MUTED);

    workspace = demo_splitter_container(view, page, TKUI_HORIZONTAL, 300, 180, 180, 8);
    view->splitter_workspace = workspace;
    demo_remember_status(view, tkui_set_text_utf8(workspace, "Splitter workspace"));
    pane = demo_appearance_add(
        view,
        demo_layout(view, tkui_column_layout(workspace), TKUI_FILL, TKUI_FILL, 12, 8),
        DEMO_PANEL);
    demo_label_utf8(view, pane, "Editor", TKUI_FILL, 26);
    /* The read text shows the field's assignment and remains available for editing. */
    field = demo_layout(view, tkui_edit_line_utf8(pane, "Edit and select"), TKUI_FILL, 28, 0, 0);
    view->splitter_editor = field;
    memset(&style, 0, sizeof(style));
    style.override_mask =
        TKUI_STYLE_FONT_FAMILY | TKUI_STYLE_FONT_SIZE | TKUI_STYLE_PADDING | TKUI_STYLE_RADIUS;
    demo_utf8_copy(
        style.font_family, sizeof(style.font_family) / sizeof(style.font_family[0]), "Georgia");
    style.font_size = 18;
    style.padding = 14;
    style.radius = 6;
    /* The compact native field preserves the cart and selection when changing panels. */
    demo_remember_status(view, tkui_set_style_utf8(field, &style));
    field = demo_label_utf8(view, pane, "Compact display", TKUI_FILL, 28);
    demo_remember_status(view, tkui_set_style_utf8(field, &style));
    demo_label_utf8(view,
                    pane,
                    "Type and select text here.\nThe divider keeps each pane within the workspace.",
                    TKUI_FILL,
                    48);

    details = demo_splitter_container(view, workspace, TKUI_VERTICAL, TKUI_FILL, 76, 76, 10);
    view->splitter_details = details;
    demo_remember_status(view, tkui_set_text_utf8(details, "Splitter details"));
    memset(&style, 0, sizeof(style));
    style.override_mask = TKUI_STYLE_RADIUS;
    style.radius = 5;
    demo_remember_status(view, tkui_set_style_utf8(details, &style));
    pane = demo_appearance_add(
        view,
        demo_layout(view, tkui_column_layout(details), TKUI_FILL, TKUI_FILL, 12, 6),
        DEMO_PANEL);
    demo_label_utf8(view, pane, "Inspector", TKUI_FILL, 26);
    demo_layout(view, tkui_edit_line_utf8(pane, "Inspector value"), TKUI_FILL, 30, 0, 0);
    pane = demo_appearance_add(
        view,
        demo_layout(view, tkui_column_layout(details), TKUI_FILL, TKUI_FILL, 12, 6),
        DEMO_PANEL);
    demo_label_utf8(view, pane, "Activity", TKUI_FILL, 26);
    demo_label_utf8(view, pane, "Nested panes resize independently.", TKUI_FILL, 28);

    actions = demo_layout(view, tkui_row_layout(page), TKUI_FILL, 38, 0, 8);
    view->splitter_reset = demo_button_utf8(view, actions, "Center splitters", 146);
    view->splitter_read = demo_button_utf8(view, actions, "Read position", 126);
    view->splitter_hide =
        demo_layout(view, tkui_checkbox_utf8(actions, "Hide inspector"), 158, TKUI_FILL, 0, 0);
    view->splitter_disable = demo_layout(
        view, tkui_checkbox_utf8(actions, "Disable workspace"), TKUI_FILL, TKUI_FILL, 0, 0);
    view->splitter_status = demo_appearance_add(
        view,
        demo_label_utf8(
            view, page, "Split position: center | Drag or read the current sizes.", TKUI_FILL, 26),
        DEMO_MUTED);
    demo_remember_status(view, tkui_on_event_utf8(workspace, demo_splitter_page_event, view, NULL));
    demo_remember_status(view, tkui_on_event_utf8(details, demo_splitter_page_event, view, NULL));
    demo_remember_status(
        view, tkui_on_event_utf8(view->splitter_reset, demo_splitter_page_event, view, NULL));
    demo_remember_status(
        view, tkui_on_event_utf8(view->splitter_read, demo_splitter_page_event, view, NULL));
    demo_remember_status(
        view, tkui_on_event_utf8(view->splitter_hide, demo_splitter_page_event, view, NULL));
    demo_remember_status(
        view, tkui_on_event_utf8(view->splitter_disable, demo_splitter_page_event, view, NULL));

    demo_label_utf8(view, page, "Disabled divider", TKUI_FILL, 24);
    disabled = demo_splitter_container(view, page, TKUI_HORIZONTAL, 78, 64, 64, 8);
    view->splitter_disabled = disabled;
    demo_remember_status(view, tkui_set_text_utf8(disabled, "Splitter disabled"));
    for (index = 0; index < 2; ++index)
    {
        pane = demo_appearance_add(
            view,
            demo_layout(view, tkui_column_layout(disabled), TKUI_FILL, TKUI_FILL, 12, 0),
            DEMO_PANEL);
        demo_label_utf8(view, pane, index ? "Second pane" : "First pane", TKUI_FILL, 28);
    }
    tkui_set_enabled(disabled, 0);
}

#endif
