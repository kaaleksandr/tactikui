/**
 * @file
 * @brief A ListView with a million calculated rows without a text array.
 */
#ifndef TACTIK_DEMO_LIST_SOURCE_VIEW_H
#define TACTIK_DEMO_LIST_SOURCE_VIEW_H

/** @brief The number of records and indexes of the external source commands. */
enum demo_list_source_action
{
    DEMO_LIST_SOURCE_COUNT = 1000000,
    DEMO_LIST_SOURCE_ASCENDING = 0,
    DEMO_LIST_SOURCE_DESCENDING,
    DEMO_LIST_SOURCE_FILTER,
    DEMO_LIST_SOURCE_PATCH,
    DEMO_LIST_SOURCE_MIDDLE,
    DEMO_LIST_SOURCE_RESET,
    DEMO_LIST_SOURCE_READ,
    DEMO_LIST_SOURCE_EDIT
};

/**
 * @brief Counts the number of rows in the current set without creating records.
 * @param context demo_view state; not NULL, borrowed before window destruction.
 * @return The number of records from 100000 to 1000000 depending on the selection.
 */
static int demo_list_source_count(void *context)
{
    const demo_view *view = (const demo_view *)context;
    return (DEMO_LIST_SOURCE_COUNT - view->list_source_first) / view->list_source_stride + 1;
}

/**
 * @brief Converts the current index to a fixed number of the calculated record.
 * @param index Index from zero to the number of rows minus one.
 * @param context demo_view state; not NULL, borrowed before window destruction.
 * @return A unique number from 1 to 1000000 or 0 for an error index.
 */
static tkui_list_view_item_id demo_list_source_id(int index, void *context)
{
    const demo_view *view = (const demo_view *)context;
    int count = demo_list_source_count(context);

    if (index < 0 || index >= count)
    {
        return 0;
    }
    if (view->list_source_descending)
    {
        index = count - index - 1;
    }
    return (tkui_list_view_item_id)view->list_source_first +
           (tkui_list_view_item_id)index * (tkui_list_view_item_id)view->list_source_stride;
}

/**
 * @brief Finds the current record index arithmetically, including sorting and selection.
 * @param id A permanent non-zero record number; ownership is not transferred.
 * @param context demo_view state; not NULL, borrowed before window destruction.
 * @return The current index or -1 if the record is not in the current set.
 */
static int demo_list_source_find_id(tkui_list_view_item_id id, void *context)
{
    const demo_view *view = (const demo_view *)context;
    int offset;
    int index;

    if (id < (tkui_list_view_item_id)view->list_source_first || id > DEMO_LIST_SOURCE_COUNT)
    {
        return -1;
    }
    offset = (int)id - view->list_source_first;
    if (offset % view->list_source_stride != 0)
    {
        return -1;
    }
    index = offset / view->list_source_stride;
    if (view->list_source_descending)
    {
        index = demo_list_source_count(context) - index - 1;
    }
    return index;
}

/**
 * @brief Returns the stored value of a cell or forms calculated text on request.
 * @param index Index from zero to the number of rows minus one.
 * @param column A logical column from 0 to 2; other columns return an empty row.
 * @param context demo_view state; not NULL, borrowed before window destruction.
 * @return Borrowed UTF-8 until next source call; NULL for empty cell.
 */
static const char *demo_list_source_cell(int index, int column, void *context)
{
    demo_view *view = (demo_view *)context;
    tkui_list_view_item_id id = demo_list_source_id(index, context);
    unsigned revision = 0;
    int patch;

    ++view->list_source_text_calls;
    if (!id || column < 0 || column > 2)
    {
        return NULL;
    }
    for (patch = 0; patch < view->list_source_edit_count; ++patch)
    {
        if (view->list_source_edit_ids[patch] == id &&
            view->list_source_edit_columns[patch] == column)
        {
            return view->list_source_edit_texts[patch];
        }
    }
    for (patch = 0; patch < 3; ++patch)
    {
        if (view->list_source_patched[patch] == id)
        {
            revision = view->list_source_revision;
        }
    }
    if (column == 0)
    {
        demo_utf8_format(view->list_source_text,
                         sizeof(view->list_source_text) / sizeof(view->list_source_text[0]),
                         "%07u",
                         (unsigned)id);
    }
    else if (column == 1)
    {
        /* The readable record name preserves uppercase and lowercase elements of letters. */
        demo_utf8_format(view->list_source_text,
                         sizeof(view->list_source_text) / sizeof(view->list_source_text[0]),
                         "%07u / Entry",
                         (unsigned)id);
    }
    else
    {
        demo_utf8_format(view->list_source_text,
                         sizeof(view->list_source_text) / sizeof(view->list_source_text[0]),
                         "%07u / revision %u",
                         (unsigned)id,
                         revision);
    }
    return view->list_source_text;
}

/**
 * @brief Writes the outer cell to a limited thin model without entering the ListView.
 * @param id A permanent ID from 1 to a million; the number, order, and ID of records do not change.
 * @param column Logical column 1 or 2; column 0 with ID is not available for modification.
 * @param text Copyable non-empty UTF-8 with NUL up to 96 UTF-16 units; NULL is not allowed.
 * @param context Borrowed demo_view; is not NULL and lives until the handler is shut down.
 * @return TKUI_OK when saving, check error or TKUI_ERROR_MEMORY after 32 different cells.
 */
static tkui_status demo_list_source_write(tkui_list_view_item_id id,
                                          int column,
                                          const char *text,
                                          void *context)
{
    demo_view *view = (demo_view *)context;
    int slot;

    if (!id || id > DEMO_LIST_SOURCE_COUNT || column < 1 || column > 2)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    if (!demo_list_edit_text_valid(text))
    {
        return TKUI_ERROR_VALIDATION;
    }
    for (slot = 0; slot < view->list_source_edit_count; ++slot)
    {
        if (view->list_source_edit_ids[slot] == id &&
            view->list_source_edit_columns[slot] == column)
        {
            break;
        }
    }
    if (slot == 32)
    {
        /* The confirmed values are not overwritten when filling the demo model. */
        return TKUI_ERROR_MEMORY;
    }
    if (slot == view->list_source_edit_count)
    {
        ++view->list_source_edit_count;
    }
    view->list_source_edit_ids[slot] = id;
    view->list_source_edit_columns[slot] = column;
    demo_utf8_copy(view->list_source_edit_texts[slot],
                   sizeof(view->list_source_edit_texts[slot]) /
                       sizeof(view->list_source_edit_texts[slot][0]),
                   text);
    return TKUI_OK;
}

/**
 * @brief Displays the readable caption of the record in a compact list without a header.
 * @param index Index from zero to the number of rows minus one.
 * @param column Compact list logical column; 0 expected.
 * @param context demo_view state; not NULL, borrowed before window destruction.
 * @return The borrowed string until the next call to the source or NULL for a foreign column.
 */
static const char *demo_list_source_compact_cell(int index, int column, void *context)
{
    if (column != 0)
    {
        return NULL;
    }
    return demo_list_source_cell(index, 1, context);
}

/**
 * @brief Changes the order of indexes without rearranging a million objects.
 * @param column A logical column from 0 to 2; the model sorts by ID regardless of the cell text.
 * @param order Increase or decrease; other values are rejected without changing the model.
 * @param context demo_view state; not NULL, borrowed before window destruction.
 * @return TKUI_OK when changing the display or TKUI_ERROR_ARGUMENT when the request is invalid.
 */
static tkui_status demo_list_source_sort(int column, tkui_list_view_sort_order order, void *context)
{
    demo_view *view = (demo_view *)context;

    if (column < 0 || column > 2 ||
        (order != TKUI_LIST_VIEW_SORT_ASCENDING && order != TKUI_LIST_VIEW_SORT_DESCENDING))
    {
        return TKUI_ERROR_ARGUMENT;
    }
    /* The order is set by the constant IDs and is independent of the saved Record and Value revisions. */
    view->list_source_descending = order == TKUI_LIST_VIEW_SORT_DESCENDING;
    return TKUI_OK;
}

/**
 * @brief Displays the number of lines, the constant number of choices, and the actual text requests.
 * @param view Window state; not NULL, borrowed until the handler exits.
 * @return No value is returned; the table caption is updated.
 */
static void demo_list_source_read(demo_view *view)
{
    int index = tkui_list_view_get_current_index(view->list_source);
    tkui_list_view_item_id id = 0;
    char text[4 * 256] = { 0 };

    if (index >= 0)
    {
        id = tkui_list_view_get_item_id(view->list_source, index);
    }
    demo_utf8_format(text,
                     sizeof(text) / sizeof(text[0]),
                     "Source rows: %d | current: %d | ID: %u | selected: %d\n"
                     "Order: %s | stride: %d | revision: %u | text callbacks: %u",
                     tkui_list_view_count(view->list_source),
                     index,
                     (unsigned)id,
                     tkui_list_view_selected_count(view->list_source),
                     view->list_source_descending ? "descending" : "ascending",
                     view->list_source_stride,
                     view->list_source_revision,
                     view->list_source_text_calls);
    demo_remember_status(view, tkui_set_text_utf8(view->list_source_status, text));
}

/**
 * @brief Updates both tables when the number or order of the source records changes.
 * @param view Window state; not NULL, model is already stable and belongs to the application.
 * @return No value is returned; the first update error is retained.
 */
static void demo_list_source_refresh(demo_view *view)
{
    demo_remember_status(view, tkui_list_view_refresh_data(view->list_source));
    demo_remember_status(view, tkui_list_view_refresh_data(view->list_source_compact));
}

/**
 * @brief Selects a record from the middle of the current set and unfolds it by scrolling.
 * @param view Window state; non-NULL, borrowed until call ends.
 * @return No value is returned; the current string, selection, and scroll are changed.
 */
static void demo_list_source_middle(demo_view *view)
{
    int index = tkui_list_view_count(view->list_source) / 2;
    demo_remember_status(view, tkui_list_view_set_current_index(view->list_source, index));
    demo_remember_status(view, tkui_list_view_ensure_visible(view->list_source, index));
}

/**
 * @brief Changes the values of three adjacent records and redraws only the affected rows.
 * @param view Window state; non-NULL, borrowed until call ends.
 * @return No value is returned; the persistent numbers and order of the records are preserved.
 */
static void demo_list_source_patch(demo_view *view)
{
    int first = tkui_list_view_get_current_index(view->list_source);
    int count = tkui_list_view_count(view->list_source);
    int patch;

    if (first < 0)
    {
        first = 0;
    }
    if (first > count - 3)
    {
        first = count - 3;
    }
    /* The old three changes are also removed from the model and require local redraw. */
    for (patch = 0; patch < 3; ++patch)
    {
        int previous = demo_list_source_find_id(view->list_source_patched[patch], view);

        if (previous >= 0)
        {
            demo_remember_status(view,
                                 tkui_list_view_invalidate_rows(view->list_source, previous, 1));
            demo_remember_status(
                view, tkui_list_view_invalidate_rows(view->list_source_compact, previous, 1));
        }
        view->list_source_patched[patch] = demo_list_source_id(first + patch, view);
    }
    ++view->list_source_revision;
    demo_remember_status(view, tkui_list_view_invalidate_rows(view->list_source, first, 3));
    demo_remember_status(view, tkui_list_view_invalidate_rows(view->list_source_compact, first, 3));
}

/**
 * @brief Handles commands, cell validation and saving the external source selection by ID.
 * @param event Library event; not NULL, borrowed only for the time of call.
 * @param context demo_view state; not NULL, lives until window is destroyed.
 * @return No value returned; model or table state changed.
 */
static void demo_list_source_event(tkui_event_utf8 *event, void *context)
{
    demo_view *view = (demo_view *)context;
    tkui_widget *source = event->source;

    if (source == view->list_source && event->type == TKUI_CELL_EDIT_STARTING)
    {
        event->cancel = event->column == 0;
        demo_remember_status(
            view,
            tkui_set_text_utf8(view->list_source_edit_status,
                               event->cancel
                                   ? "ID is read-only. Edit Record or Value."
                                   : "Enter saves; Esc cancels. The permanent ID is preserved."));
        return;
    }
    if (source == view->list_source && event->type == TKUI_CELL_VALIDATING)
    {
        int slot;
        int can_store = view->list_source_edit_count < 32;

        for (slot = 0; slot < view->list_source_edit_count; ++slot)
        {
            if (view->list_source_edit_ids[slot] == event->item_id &&
                view->list_source_edit_columns[slot] == event->column)
            {
                can_store = 1;
            }
        }
        event->cancel = !demo_list_edit_text_valid(event->text) || !can_store;
        if (event->cancel)
        {
            demo_remember_status(
                view,
                tkui_set_text_utf8(
                    view->list_source_edit_status,
                    can_store ? "Invalid value: enter nonblank text, up to 96 UTF-16 units."
                              : "32 cells saved. Edit a saved cell or choose Reset source."));
        }
        return;
    }
    if (source == view->list_source && event->type == TKUI_CELL_EDIT_FINISHED)
    {
        demo_remember_status(
            view,
            tkui_set_text_utf8(view->list_source_edit_status,
                               event->cancel
                                   ? "Source cell edit cancelled."
                                   : "Source value saved; permanent ID and order preserved."));
        if (!event->cancel)
        {
            demo_remember_status(
                view, tkui_list_view_invalidate_rows(view->list_source_compact, event->index, 1));
        }
        demo_list_source_read(view);
        return;
    }
    if (event->type == TKUI_CLICK)
    {
        if (source == view->list_source_actions[DEMO_LIST_SOURCE_ASCENDING] ||
            source == view->list_source_actions[DEMO_LIST_SOURCE_DESCENDING])
        {
            tkui_list_view_sort_order order =
                source == view->list_source_actions[DEMO_LIST_SOURCE_ASCENDING]
                    ? TKUI_LIST_VIEW_SORT_ASCENDING
                    : TKUI_LIST_VIEW_SORT_DESCENDING;
            demo_remember_status(view, tkui_list_view_sort(view->list_source, 0, order));
            demo_remember_status(view, tkui_list_view_refresh_data(view->list_source_compact));
        }
        else if (source == view->list_source_actions[DEMO_LIST_SOURCE_FILTER])
        {
            int index = tkui_list_view_get_current_index(view->list_source);
            tkui_list_view_item_id id =
                index >= 0 ? tkui_list_view_get_item_id(view->list_source, index) : 1;

            /* The remainder of the selected record determines the set: it undergoes a tenfold shrinkage. */
            view->list_source_stride = view->list_source_stride == 1 ? 10 : 1;
            view->list_source_first = view->list_source_stride == 1 ? 1 : (int)((id - 1) % 10) + 1;
            demo_list_source_refresh(view);
            demo_remember_status(view,
                                 tkui_set_text_utf8(source,
                                                    view->list_source_stride == 1
                                                        ? "Filter source 1/10"
                                                        : "Show all source rows"));
        }
        else if (source == view->list_source_actions[DEMO_LIST_SOURCE_PATCH])
        {
            demo_list_source_patch(view);
        }
        else if (source == view->list_source_actions[DEMO_LIST_SOURCE_MIDDLE])
        {
            demo_list_source_middle(view);
        }
        else if (source == view->list_source_actions[DEMO_LIST_SOURCE_RESET])
        {
            view->list_source_first = 1;
            view->list_source_stride = 1;
            view->list_source_revision = 0;
            view->list_source_edit_count = 0;
            memset(view->list_source_patched, 0, sizeof(view->list_source_patched));
            demo_list_source_refresh(view);
            demo_remember_status(
                view, tkui_list_view_sort(view->list_source, 0, TKUI_LIST_VIEW_SORT_ASCENDING));
            demo_remember_status(view, tkui_list_view_refresh_data(view->list_source_compact));
            demo_remember_status(
                view,
                tkui_set_text_utf8(view->list_source_actions[DEMO_LIST_SOURCE_FILTER],
                                   "Filter source 1/10"));
            demo_list_source_middle(view);
        }
        else if (source == view->list_source_actions[DEMO_LIST_SOURCE_EDIT])
        {
            int index = tkui_list_view_get_current_index(view->list_source);

            if (index >= 0)
            {
                demo_remember_status(view, tkui_list_view_begin_edit(view->list_source, index, 2));
            }
        }
    }
    else if (event->type == TKUI_CHANGE && source == view->list_source_enabled)
    {
        tkui_set_enabled(view->list_source, tkui_get_checked(source));
    }
    if (event->type == TKUI_CLICK || event->type == TKUI_CHANGE ||
        event->type == TKUI_COLUMN_CLICK || event->type == TKUI_ACTIVATE)
    {
        if (event->type == TKUI_COLUMN_CLICK)
        {
            demo_remember_status(view, tkui_list_view_refresh_data(view->list_source_compact));
        }
        demo_list_source_read(view);
    }
}

/**
 * @brief Creates an external source command button and assigns a common handler.
 * @param view Window state; non-NULL, borrowed until call ends.
 * @param parent Location string; not NULL, belongs to the window.
 * @param action The index of the command from DEMO_LIST_SOURCE_ASCENDING to DEMO_LIST_SOURCE_EDIT.
 * @param text Copyable UTF-8 caption with NUL; not NULL, ownership is not transferred.
 * @return The value is not returned; the button belongs to the window and is stored in the view.
 */
static void demo_list_source_button(demo_view *view,
                                    tkui_widget *parent,
                                    int action,
                                    const char *text)
{
    tkui_widget *button = demo_button_utf8(view, parent, text, TKUI_FILL);

    demo_layout(view, button, TKUI_FILL, 34, 0, 0);
    demo_remember_status(view, tkui_button_set_variant(button, TKUI_BUTTON_SECONDARY));
    demo_remember_status(view, tkui_on_event_utf8(button, demo_list_source_event, view, NULL));
    view->list_source_actions[action] = button;
}

/**
 * @brief Builds a calculated source, selection, sorting, and writing of outer cells example.
 * @param view Window state; not NULL, lives longer than the connected source context.
 * @param page The placement page; not NULL, belongs to the demo window.
 * @return The value is not returned; the list and data source controls are created.
 */
static void demo_build_list_source_page(demo_view *view, tkui_widget *page)
{
    tkui_list_view_data_source_utf8 source;
    tkui_widget *row;
    tkui_widget *label;
    tkui_style_utf8 compact_style;

    view->list_source_first = 1;
    view->list_source_stride = 1;
    memset(&source, 0, sizeof(source));
    source.context = view;
    source.get_count = demo_list_source_count;
    source.get_id = demo_list_source_id;
    source.find_id = demo_list_source_find_id;
    source.get_text = demo_list_source_cell;
    source.sort = demo_list_source_sort;

    demo_font(
        view,
        demo_label_utf8(view, page, "ListView source: one million generated rows", TKUI_FILL, 28),
        20);
    demo_appearance_add(
        view,
        demo_label_utf8(
            view,
            page,
            "Rows belong to the application; text is generated only when requested.\n"
            "Double-click Record / Value to edit; Enter saves, Esc cancels. ID is read-only.",
            TKUI_FILL,
            42),
        DEMO_MUTED);
    row = demo_layout(view, tkui_row_layout(page), TKUI_FILL, 34, 0, 6);
    demo_list_source_button(view, row, DEMO_LIST_SOURCE_ASCENDING, "Source ascending");
    demo_list_source_button(view, row, DEMO_LIST_SOURCE_DESCENDING, "Source descending");
    demo_list_source_button(view, row, DEMO_LIST_SOURCE_FILTER, "Filter source 1/10");
    demo_list_source_button(view, row, DEMO_LIST_SOURCE_PATCH, "Patch 3 source rows");
    row = demo_layout(view, tkui_row_layout(page), TKUI_FILL, 34, 0, 6);
    demo_list_source_button(view, row, DEMO_LIST_SOURCE_MIDDLE, "Jump source middle");
    demo_list_source_button(view, row, DEMO_LIST_SOURCE_RESET, "Reset source");
    demo_list_source_button(view, row, DEMO_LIST_SOURCE_READ, "Read source state");
    demo_list_source_button(view, row, DEMO_LIST_SOURCE_EDIT, "Edit source value");
    view->list_source_enabled =
        demo_layout(view, tkui_checkbox_utf8(row, "Source enabled"), TKUI_FILL, 34, 0, 0);
    tkui_set_checked(view->list_source_enabled, 1);

    view->list_source = demo_layout(view, tkui_list_view(page), TKUI_FILL, TKUI_FILL, 4, 0);
    demo_remember_status(view, tkui_set_text_utf8(view->list_source, "External source table"));
    demo_remember_status(view, tkui_list_view_set_view(view->list_source, TKUI_LIST_VIEW_DETAILS));
    demo_remember_status(
        view,
        tkui_list_view_set_selection_mode(view->list_source, TKUI_LIST_VIEW_EXTENDED_SELECTION));
    demo_remember_status(
        view, tkui_list_view_add_column_utf8(view->list_source, "ID", 120, TKUI_TEXT_RIGHT));
    demo_remember_status(
        view, tkui_list_view_add_column_utf8(view->list_source, "Record", 200, TKUI_TEXT_LEFT));
    demo_remember_status(
        view, tkui_list_view_add_column_utf8(view->list_source, "Value", 270, TKUI_TEXT_LEFT));
    demo_remember_status(view, tkui_list_view_set_sortable(view->list_source, 1));
    demo_remember_status(view, tkui_list_view_set_columns_resizable(view->list_source, 1));
    demo_remember_status(view, tkui_list_view_set_columns_reorderable(view->list_source, 1));
    demo_remember_status(view, tkui_list_view_set_data_source_utf8(view->list_source, &source));
    demo_remember_status(
        view, tkui_list_view_set_edit_writer_utf8(view->list_source, demo_list_source_write, view));
    demo_remember_status(view, tkui_list_view_set_editable(view->list_source, 1));
    demo_remember_status(
        view,
        tkui_set_tooltip_utf8(view->list_source,
                              "One million records, one shared text buffer.\n"
                              "Headers delegate sorting to the source.\n"
                              "Filtering keeps one record in ten, including the current ID.\n"
                              "Patch changes three values without rebuilding the source.\n"
                              "Double-click Record / Value to edit; Enter saves and Esc cancels."));
    view->list_source_status =
        demo_appearance_add(view, demo_label_utf8(view, page, "", TKUI_FILL, 48), DEMO_MUTED);
    demo_font(view, view->list_source_status, 13);
    view->list_source_edit_status = demo_appearance_add(
        view,
        demo_label_utf8(
            view,
            page,
            "The model stores up to 32 edited cells. Nonblank text, up to 96 UTF-16 units.",
            TKUI_FILL,
            28),
        DEMO_MUTED);
    demo_font(view, view->list_source_edit_status, 13);

    /* The caption describes the font and state of the compact sample without the test set of characters. */
    label = demo_label_utf8(view, page, "Compact Georgia / disabled source", TKUI_FILL, 24);
    demo_appearance_add(view, label, DEMO_MUTED);
    view->list_source_compact = demo_layout(view, tkui_list_view(page), TKUI_FILL, 64, 0, 0);
    demo_remember_status(view,
                         tkui_set_text_utf8(view->list_source_compact, "Compact disabled source"));
    demo_remember_status(view, tkui_list_view_set_row_height(view->list_source_compact, 26));
    source.get_text = demo_list_source_compact_cell;
    demo_remember_status(view,
                         tkui_list_view_set_data_source_utf8(view->list_source_compact, &source));
    memset(&compact_style, 0, sizeof(compact_style));
    compact_style.override_mask =
        TKUI_STYLE_FONT_FAMILY | TKUI_STYLE_FONT_SIZE | TKUI_STYLE_PADDING | TKUI_STYLE_RADIUS;
    demo_utf8_copy(compact_style.font_family,
                   sizeof(compact_style.font_family) / sizeof(compact_style.font_family[0]),
                   "Georgia");
    compact_style.font_size = 18;
    compact_style.padding = 14;
    compact_style.radius = 6;
    demo_remember_status(view, tkui_set_style_utf8(view->list_source_compact, &compact_style));
    tkui_set_enabled(view->list_source_compact, 0);

    demo_list_source_middle(view);
    demo_list_source_read(view);
    demo_remember_status(view,
                         tkui_on_event_utf8(view->list_source, demo_list_source_event, view, NULL));
    demo_remember_status(
        view, tkui_on_event_utf8(view->list_source_enabled, demo_list_source_event, view, NULL));
}

#endif
