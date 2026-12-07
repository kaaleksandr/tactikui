/**
 * @file
 * @brief Grid and form with common caption columns in C99 gallery.
 */
#ifndef TACTIK_DEMO_LAYOUT_VIEW_H
#define TACTIK_DEMO_LAYOUT_VIEW_H

/**
 * @brief Creates a grid or two-column form via the API of the current example language.
 * @param view Window state; not NULL, borrowed at call time.
 * @param parent Parent of the application; not NULL, ownership is not passed.
 * @param rows A positive number of container rows.
 * @param columns A positive number of grid columns or 0 for a shape.
 * @return Borrowing application container; NULL if creation fails.
 */
static tkui_widget *demo_layout_container(demo_view *view,
                                          tkui_widget *parent,
                                          int rows,
                                          int columns)
{
    tkui_widget *container;
    container = columns ? tkui_grid_layout(parent, rows, columns) : tkui_form_layout(parent, rows);
    return demo_layout(view, container, TKUI_FILL, TKUI_AUTO, 0, 8);
}

/**
 * @brief Specifies the mode, minimum and weight of a single row or column of the grid.
 * @param view Window state; not NULL, borrowed at call time.
 * @param grid The grid or form of the application; not NULL, ownership is not transferred.
 * @param row A non-zero value selects a row, a zero value selects a column.
 * @param index The index of an existing row or column, starting from zero.
 * @param size TKUI_AUTO, TKUI_FILL or a non-negative DIP size.
 * @param minimum Non-negative minimum size in DIP.
 * @param weight The fill weight for TKUI_FILL; for other modes is zero.
 * @return No value is returned; the first error is stored in the window state.
 */
static void demo_layout_track(
    demo_view *view, tkui_widget *grid, int row, int index, int size, int minimum, int weight)
{
    tkui_grid_track track = tkui_grid_track_default();
    track.size = size;
    track.min_size = minimum;
    track.weight = weight;
    demo_remember_status(view,
                         row ? tkui_grid_set_row(grid, index, &track)
                             : tkui_grid_set_column(grid, index, &track));
}

/**
 * @brief Creates a cell-filling pattern with explicit position and cell merger.
 * @param view Window state; not NULL, borrowed at call time.
 * @param grid The parent grid of the application; not NULL, ownership is not transferred.
 * @param text The copyable caption is UTF-8; not NULL, ends with a zero.
 * @param row The initial row of the grid, starting from zero.
 * @param column The initial column of the grid, starting from zero.
 * @param row_span A positive number of rows occupied within the grid.
 * @param column_span A positive number of occupied columns within the grid.
 * @param role Semantic layout that is updated when the theme is changed.
 * @return Borrowed sample; NULL on creation error.
 */
static tkui_widget *demo_layout_cell(demo_view *view,
                                     tkui_widget *grid,
                                     const char *text,
                                     int row,
                                     int column,
                                     int row_span,
                                     int column_span,
                                     demo_role role)
{
    tkui_widget *widget =
        demo_appearance_add(view, demo_badge_utf8(view, grid, text, TKUI_FILL, TKUI_FILL), role);
    demo_remember_status(view, tkui_grid_set_cell(widget, row, column, row_span, column_span));
    return widget;
}

/**
 * @brief Binds a caption and a single-line field to a common two-column form.
 * @param view Window state; not NULL, borrowed at call time.
 * @param form Application form; not NULL, ownership is not transferred.
 * @param row An existing form string, starting from zero.
 * @param label Signature is the direct child of the form; not NULL, ownership is not passed.
 * @param field Field is another direct child of the form; not NULL, ownership is not passed.
 * @return The value is not returned; the pair configuration result is saved.
 */
static void demo_layout_form_row(
    demo_view *view, tkui_widget *form, int row, tkui_widget *label, tkui_widget *field)
{
    demo_remember_status(view, tkui_form_set_row(form, row, label, field));
}

/**
 * @brief Shows the actual size after recalculation of the window position.
 * @param view Window state; not NULL, borrowed at call time.
 * @return No value is returned; the DIP size string is updated.
 */
static void demo_layout_read_bounds(demo_view *view)
{
    char message[224];
    tkui_rect first;
    tkui_rect second;
    tkui_rect span;

    tkui_window_update_layout(view->window);
    first = tkui_get_bounds(view->layout_cells[0]);
    second = tkui_get_bounds(view->layout_cells[1]);
    span = tkui_get_bounds(view->layout_cells[3]);
    demo_utf8_format(message,
                     sizeof(message) / sizeof(message[0]),
                     "Fill widths: %d / %d DIP | Column span: %d x %d DIP | Weights: %s",
                     first.width,
                     second.width,
                     span.width,
                     span.height,
                     view->layout_weighted ? "1:2" : "1:1");
    demo_remember_status(view, tkui_set_text_utf8(view->layout_status, message));
}

/**
 * @brief Changes the fill weights and form availability while preserving field data.
 * @param event UTF-8 library event; not NULL, available only during call.
 * @param context Window state; not NULL, ownership is not passed to the handler.
 * @return The value is not returned; the input and dimensions are updated immediately.
 */
static void demo_layout_page_event(tkui_event_utf8 *event, void *context)
{
    demo_view *view = (demo_view *)context;

    if (event->type == TKUI_CLICK && event->source == view->layout_weights)
    {
        view->layout_weighted = !view->layout_weighted;
        demo_layout_track(
            view, view->layout_grid, 0, 3, TKUI_FILL, 64, view->layout_weighted ? 2 : 1);
        demo_remember_status(view,
                             tkui_set_text_utf8(view->layout_weight_header,
                                                view->layout_weighted ? "Fill / 2" : "Fill / 1"));
        demo_remember_status(view,
                             tkui_set_text_utf8(view->layout_cells[1],
                                                view->layout_weighted ? "Fill / 2" : "Fill / 1"));
        demo_remember_status(
            view,
            tkui_set_text_utf8(view->layout_weights,
                               view->layout_weighted ? "Use equal columns" : "Use weights 1:2"));
        demo_layout_read_bounds(view);
    }
    else if (event->type == TKUI_CLICK && event->source == view->layout_read)
    {
        demo_layout_read_bounds(view);
    }
    else if (event->type == TKUI_CHANGE && event->source == view->layout_disable)
    {
        tkui_set_enabled(view->layout_form, !tkui_get_checked(view->layout_disable));
    }
}

/**
 * @brief Builds an auto/fixed/fill grid and a form with general alignment of captions and fields.
 * @param view Window state; not NULL, borrowed at call time.
 * @param page The scroll area of the page; not NULL, ownership remains with the application.
 * @return No value is returned; grid and form components are created.
 */
static void demo_build_layout_page(demo_view *view, tkui_widget *page)
{
    /* Signatures and values display the normal form, while retaining a compact font example. */
    static const char *captions[] = { "Name", "Notification email", "Delivery", "Compact field" };
    static const char *values[] = { "Alpha-1", "alpha@example.org", "", "Display settings" };
    tkui_widget *panel;
    tkui_widget *grid;
    tkui_widget *form;
    tkui_widget *label;
    tkui_widget *field;
    tkui_widget *actions;
    tkui_style_utf8 compact_style;
    int index;

    demo_font(view,
              demo_label_utf8(view, page, "Layouts: a grid and an aligned form", TKUI_FILL, 28),
              20);
    demo_appearance_add(
        view,
        demo_label_utf8(view,
                        page,
                        "Resize the window to compare natural, fixed and weighted tracks.\n"
                        "Minimum sizes stay readable; this page scrolls when space is limited.",
                        TKUI_FILL,
                        42),
        DEMO_MUTED);

    panel = demo_appearance_add(
        view, demo_layout(view, tkui_column_layout(page), TKUI_FILL, TKUI_AUTO, 12, 8), DEMO_PANEL);
    demo_label_utf8(
        view, panel, "Grid: auto + 112 DIP + weighted fill; rows fill (1:2)", TKUI_FILL, 24);
    grid = demo_layout_container(view, panel, 3, 4);
    view->layout_grid = grid;
    demo_layout(view, grid, TKUI_FILL, 220, 0, 8);
    demo_layout_track(view, grid, 0, 1, 112, 0, 0);
    demo_layout_track(view, grid, 0, 2, TKUI_FILL, 64, 1);
    demo_layout_track(view, grid, 0, 3, TKUI_FILL, 64, 2);
    demo_layout_track(view, grid, 1, 0, 30, 0, 0);
    demo_layout_track(view, grid, 1, 1, TKUI_FILL, 40, 1);
    demo_layout_track(view, grid, 1, 2, TKUI_FILL, 40, 2);
    demo_layout_cell(view, grid, "Auto", 0, 0, 1, 1, DEMO_NEUTRAL);
    demo_layout_cell(view, grid, "112 DIP", 0, 1, 1, 1, DEMO_NEUTRAL);
    demo_layout_cell(view, grid, "Fill / 1", 0, 2, 1, 1, DEMO_NEUTRAL);
    view->layout_weight_header = demo_layout_cell(view, grid, "Fill / 2", 0, 3, 1, 1, DEMO_NEUTRAL);
    view->layout_cells[2] = demo_layout_cell(view, grid, "Row span: 2", 1, 0, 2, 1, DEMO_INFO);
    demo_layout_cell(view, grid, "Fixed", 1, 1, 1, 1, DEMO_NEUTRAL);
    field = demo_layout_cell(view, grid, "Disabled", 2, 1, 1, 1, DEMO_NEUTRAL);
    tkui_set_enabled(field, 0);
    view->layout_cells[0] = demo_layout_cell(view, grid, "Fill / 1", 1, 2, 1, 1, DEMO_SUCCESS);
    view->layout_cells[1] = demo_layout_cell(view, grid, "Fill / 2", 1, 3, 1, 1, DEMO_SUCCESS);
    view->layout_cells[3] = demo_layout_cell(view, grid, "Column span: 2", 2, 2, 1, 2, DEMO_INFO);
    view->layout_weighted = 1;

    actions = demo_layout(view, tkui_row_layout(page), TKUI_FILL, 38, 0, 8);
    view->layout_weights = demo_button_utf8(view, actions, "Use equal columns", 170);
    view->layout_read = demo_button_utf8(view, actions, "Read bounds", 126);
    demo_remember_status(
        view, tkui_on_event_utf8(view->layout_weights, demo_layout_page_event, view, NULL));
    demo_remember_status(view,
                         tkui_on_event_utf8(view->layout_read, demo_layout_page_event, view, NULL));
    view->layout_status = demo_appearance_add(
        view,
        demo_label_utf8(view,
                        page,
                        "Read bounds after resizing to inspect the actual DIP sizes.",
                        TKUI_FILL,
                        26),
        DEMO_MUTED);

    panel = demo_appearance_add(
        view, demo_layout(view, tkui_column_layout(page), TKUI_FILL, TKUI_AUTO, 12, 8), DEMO_PANEL);
    demo_label_utf8(view, panel, "Form: one shared label column, expanding fields", TKUI_FILL, 24);
    form = demo_layout_container(view, panel, 4, 0);
    view->layout_form = form;
    memset(&compact_style, 0, sizeof(compact_style));
    compact_style.override_mask =
        TKUI_STYLE_FONT_SIZE | TKUI_STYLE_FONT_FAMILY | TKUI_STYLE_PADDING | TKUI_STYLE_RADIUS;
    demo_utf8_copy(compact_style.font_family,
                   sizeof(compact_style.font_family) / sizeof(compact_style.font_family[0]),
                   "Georgia");
    compact_style.font_size = 18;
    compact_style.padding = 14;
    compact_style.radius = 6;

    for (index = 0; index < 4; ++index)
    {
        label = demo_label_utf8(view, form, captions[index], TKUI_AUTO, TKUI_AUTO);
        demo_remember_status(view, tkui_set_text_align(label, TKUI_TEXT_RIGHT));
        if (index == 2)
        {
            field = demo_layout(view, tkui_combo_box(form), TKUI_FILL, TKUI_AUTO, 0, 0);
            demo_remember_status(view, tkui_combo_box_add_item_utf8(field, "Unavailable", NULL));
            tkui_set_enabled(field, 0);
        }
        else
        {
            field = demo_layout(view,
                                tkui_edit_line_utf8(form, values[index]),
                                TKUI_FILL,
                                index == 3 ? 28 : TKUI_AUTO,
                                0,
                                0);
        }
        if (index == 3)
        {
            /* Compact size preserves system cart and native EDIT selection. */
            demo_layout(view, label, TKUI_AUTO, 28, 0, 0);
            demo_remember_status(view, tkui_set_style_utf8(label, &compact_style));
            demo_remember_status(view, tkui_set_style_utf8(field, &compact_style));
        }
        demo_layout_form_row(view, form, index, label, field);
    }

    view->layout_disable =
        demo_layout(view, tkui_checkbox_utf8(page, "Disable form"), TKUI_FILL, 30, 0, 0);
    demo_remember_status(
        view, tkui_on_event_utf8(view->layout_disable, demo_layout_page_event, view, NULL));
    demo_appearance_add(
        view,
        demo_label_utf8(view,
                        page,
                        "The form keeps one label width across rows. Tab follows the child order.\n"
                        "The disabled selector and compact field share the usual input controls.",
                        TKUI_FILL,
                        42),
        DEMO_MUTED);
}

#endif
