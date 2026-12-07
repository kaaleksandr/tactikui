/**
 * @file
 * @brief Working with ListView table in C99 gallery.
 * @note String capacity is bytes; a 4 * previous size reserve preserves all Unicode scalars.
 */
#ifndef TACTIK_DEMO_LIST_VIEW_H
#define TACTIK_DEMO_LIST_VIEW_H
#include "tactik/tkui_unicode.h"
#include "../../src/core/tkui_case_fold_internal.h"

/** @brief Indexes of table property switches on the example page. */
enum demo_list_option
{
    DEMO_LIST_DETAILS,
    DEMO_LIST_MULTIPLE,
    DEMO_LIST_SORTABLE,
    DEMO_LIST_NUMERIC,
    DEMO_LIST_ENABLED,
    DEMO_LIST_HEIGHT,
    DEMO_LIST_ALIGNMENT,
    DEMO_LIST_AFTER_REMOVE,
    DEMO_LIST_OPTION_COUNT
};

/** @brief Indexes of operations on rows, columns and table selection. */
enum demo_list_action
{
    DEMO_LIST_ADD,
    DEMO_LIST_INSERT,
    DEMO_LIST_EDIT,
    DEMO_LIST_REMOVE,
    DEMO_LIST_CLEAR,
    DEMO_LIST_RESET,
    DEMO_LIST_DATA,
    DEMO_LIST_SELECT_ALL,
    DEMO_LIST_SELECT_NONE,
    DEMO_LIST_ADD_COLUMN,
    DEMO_LIST_CLEAR_COLUMNS,
    DEMO_LIST_RESTORE_COLUMNS,
    DEMO_LIST_HEADER,
    DEMO_LIST_WIDTH,
    DEMO_LIST_FIND,
    DEMO_LIST_VISIBLE,
    DEMO_LIST_ASCENDING,
    DEMO_LIST_DESCENDING,
    DEMO_LIST_READ,
    DEMO_LIST_AUTOSIZE,
    DEMO_LIST_BEGIN_EDIT,
    DEMO_LIST_ACTION_COUNT
};

/**
 * @brief Reads small decimal number without standard C library.
 * @param text Input text; non-NULL, string with null ending, ownership not passed.
 * @return The number read; -1 for non-decimal character; 16001 for exceeding the internal threshold.
 */
static int demo_list_page_number(const char *text)
{
    int value = 0;
    int index = 0;

    while (text[index] >= '0' && text[index] <= '9')
    {
        if (value > 16000)
        {
            return 16001;
        }
        value = value * 10 + (text[index] - '0');
        ++index;
    }
    if (text[index])
    {
        return -1;
    }
    return value;
}

/**
 * @brief Compares the strength by number, the other cells by common Unicode simple fold.
 * @param widget The component to be tested or customised; not NULL, ownership remains with the application.
 * @param left_index The index of the left row of the comparison in the current model, starting from zero.
 * @param right_index The index of the right row of the comparison in the current model, starting from zero.
 * @param column The model column index, starting from zero.
 * @param context An unused handler context; assume NULL.
 * @return A negative number, 0, or a positive number with a key less, equal, or greater than.
 */
static int demo_list_page_compare(
    const tkui_widget *widget, int left_index, int right_index, int column, void *context)
{
    char left[4 * 128] = { 0 };
    char right[4 * 128] = { 0 };

    (void)context;
    tkui_list_view_get_item_text_utf8(widget, left_index, column, left, sizeof(left));
    tkui_list_view_get_item_text_utf8(widget, right_index, column, right, sizeof(right));
    if (column == 4)
    {
        int left_value = demo_list_page_number(left);
        int right_value = demo_list_page_number(right);
        return (left_value > right_value) - (left_value < right_value);
    }
    /* Getter already returns strict UTF-8: the comparison is not dependent on the platform wchar_t size. */
    return tkui_core_utf8_case_compare(left, right);
}

/**
 * @brief Returns the selected column; without headers, the name column is available.
 * @param view Non-null, caller-owned state of the demo window.
 * @return The index of the selected column of the demo table.
 */
static int demo_list_page_column(const demo_view *view)
{
    int column = tkui_combo_box_get_current_index(view->list_column);
    return column >= 0 ? column : 0;
}

/**
 * @brief Displays the current row, data, and delete rule without changing the table selection.
 * @param view Non-null, caller-owned state of the demo window.
 * @param read_editor A non-zero value reads changes from the string editor fields.
 * @return No return value.
 */
static void demo_list_page_refresh(demo_view *view, int read_editor)
{
    static const char *alignments[] = { "Left", "Center", "Right" };
    static const char *removal_policies[] = { "Default", "Clear", "Next" };
    char header[4 * 128] = { 0 };
    char text[4 * 128] = { 0 };
    char detail[4 * 320] = { 0 };
    char status[4 * 320] = { 0 };
    char sort[4 * 48] = { 0 };
    char width_text[4 * 24] = { 0 };
    int index = tkui_list_view_get_current_index(view->units);
    int column = demo_list_page_column(view);
    int columns = tkui_list_view_column_count(view->units);
    int width = 0;
    int alignment = TKUI_TEXT_LEFT;
    intptr_t data = 0;
    tkui_list_view_sort_order order = tkui_list_view_get_sort_order(view->units);
    tkui_selection_after_remove removal_policy = tkui_get_selection_after_remove(view->units);

    if (columns > column)
    {
        tkui_list_view_get_column_text_utf8(view->units, column, header, sizeof(header));
        width = tkui_list_view_get_column_width(view->units, column);
        alignment = tkui_list_view_get_column_alignment(view->units, column);
    }
    else
    {
        demo_utf8_copy(header, sizeof(header) / sizeof(header[0]), "no header");
    }
    if (index >= 0)
    {
        data = (intptr_t)tkui_list_view_get_item_data(view->units, index);
        tkui_list_view_get_item_text_utf8(view->units, index, column, text, sizeof(text));
    }
    demo_utf8_format(detail,
                     sizeof(detail) / sizeof(detail[0]),
                     "Row: %d | data: %d | selected: %d\nColumn: %d | %s | width: %d | align: %s",
                     index,
                     (int)data,
                     index >= 0 ? tkui_list_view_is_item_selected(view->units, index) : 0,
                     column,
                     header,
                     width,
                     alignments[alignment]);
    demo_remember_status(view, tkui_set_text_utf8(view->list_details, detail));
    if (read_editor)
    {
        demo_remember_status(view, tkui_set_text_utf8(view->list_text, text));
        demo_utf8_format(width_text, sizeof(width_text) / sizeof(width_text[0]), "%d", width);
        demo_remember_status(view, tkui_set_text_utf8(view->list_width, width_text));
        /* The program choice also creates a CHANGE; equality breaks the inspector's feedback. */
        if (tkui_combo_box_get_current_index(view->list_options[DEMO_LIST_ALIGNMENT]) != alignment)
        {
            demo_remember_status(view,
                                 tkui_combo_box_set_current_index(
                                     view->list_options[DEMO_LIST_ALIGNMENT], alignment));
        }
    }
    if (order == TKUI_LIST_VIEW_SORT_NONE)
    {
        demo_utf8_copy(sort, sizeof(sort) / sizeof(sort[0]), "none");
    }
    else
    {
        demo_utf8_format(sort,
                         sizeof(sort) / sizeof(sort[0]),
                         "%d/%s",
                         tkui_list_view_get_sort_column(view->units),
                         order == TKUI_LIST_VIEW_SORT_ASCENDING ? "ascending" : "descending");
    }
    demo_utf8_format(
        status,
        sizeof(status) / sizeof(status[0]),
        "Rows: %d | columns: %d | current: %d | selected: %d | after removal: %s\n"
        "View: %s | selection: %s | sort: %s | row height: %d | enabled: %d",
        tkui_list_view_count(view->units),
        columns,
        index,
        tkui_list_view_selected_count(view->units),
        removal_policies[removal_policy],
        tkui_list_view_get_view(view->units) == TKUI_LIST_VIEW_DETAILS ? "Details" : "List",
        tkui_list_view_get_selection_mode(view->units) == TKUI_LIST_VIEW_EXTENDED_SELECTION
            ? "Extended"
            : "Single",
        sort,
        tkui_list_view_get_row_height(view->units),
        tkui_get_enabled(view->units));
    demo_remember_status(view, tkui_set_text_utf8(view->list_status, status));
}

/**
 * @brief Updates the column selection after you add, remove, or restore headers.
 * @param view Non-null, caller-owned state of the demo window.
 * @return No return value.
 */
static void demo_list_page_columns(demo_view *view)
{
    char text[4 * 128] = { 0 };
    int index;
    int count = tkui_list_view_column_count(view->units);

    demo_remember_status(view, tkui_combo_box_clear(view->list_column));
    if (!count)
    {
        demo_remember_status(
            view, tkui_combo_box_add_item_utf8(view->list_column, "Name (no header)", NULL));
    }
    for (index = 0; index < count; ++index)
    {
        tkui_list_view_get_column_text_utf8(view->units, index, text, sizeof(text));
        demo_remember_status(view, tkui_combo_box_add_item_utf8(view->list_column, text, NULL));
    }
    demo_remember_status(view, tkui_combo_box_set_current_index(view->list_column, 0));
}

/**
 * @brief Restores five headers, preserving row names and selection.
 * @param view Non-null, caller-owned state of the demo window.
 * @return No return value.
 */
static void demo_list_page_restore_columns(demo_view *view)
{
    static const char *headers[] = { "Name", "Type", "Status", "Location", "Strength" };
    static const int widths[] = { 128, 100, 92, 140, 78 };
    int index;

    demo_remember_status(view, tkui_list_view_clear_columns(view->units));
    for (index = 0; index < 5; ++index)
    {
        demo_remember_status(
            view,
            tkui_list_view_add_column_utf8(view->units,
                                           headers[index],
                                           widths[index],
                                           index == 4 ? TKUI_TEXT_RIGHT : TKUI_TEXT_LEFT));
    }
    demo_list_page_columns(view);
}

/**
 * @brief Fills sample cells only in existing columns.
 * @param view Non-null, caller-owned state of the demo window.
 * @param index The index of the item to be checked or added, starting from zero.
 * @param type Column text of type; non-NULL, string with null ending, ownership not passed.
 * @param status The text of the status column; non-NULL, string with null ending, ownership is
 *     not passed.
 * @param location Location column text; non-NULL, string with null ending, ownership is not
 *     passed.
 * @param strength Numerical evaluation of a demonstration table row.
 * @return No return value.
 */
static void demo_list_page_cells(demo_view *view,
                                 int index,
                                 const char *type,
                                 const char *status,
                                 const char *location,
                                 int strength)
{
    char value[4 * 24] = { 0 };
    const char *cells[4];
    int column;
    int count = tkui_list_view_column_count(view->units);

    demo_utf8_format(value, sizeof(value) / sizeof(value[0]), "%d", strength);
    cells[0] = type;
    cells[1] = status;
    cells[2] = location;
    cells[3] = value;
    for (column = 1; column < count && column <= 4; ++column)
    {
        demo_remember_status(
            view, tkui_list_view_set_item_text_utf8(view->units, index, column, cells[column - 1]));
    }
}

/**
 * @brief Restores the string samples, keeping the configured selection rule after deletion.
 * @param view Non-null, caller-owned state of the demo window.
 * @return No return value.
 */
static void demo_list_page_reset(demo_view *view)
{
    static const char *names[] = { "Alpha-1", "Bravo-2", "Charlie-3" };
    static const char *types[] = { "Infantry", "Support", "Recon" };
    static const char *states[] = { "Ready", "Moving", "Holding" };
    static const char *locations[] = { "North gate", "West ridge", "East outpost" };
    static const int strengths[] = { 8, 24, 100 };
    char name[4 * 48] = { 0 };
    char location[4 * 48] = { 0 };
    int index;

    demo_remember_status(view, tkui_list_view_clear(view->units));
    demo_list_page_restore_columns(view);
    for (index = 0; index < 18; ++index)
    {
        demo_utf8_format(name, sizeof(name) / sizeof(name[0]), "Reserve-%02d", index + 1);
        demo_utf8_format(
            location, sizeof(location) / sizeof(location[0]), "Sector %02d", index + 1);
        demo_remember_status(view,
                             tkui_list_view_add_item_utf8(view->units,
                                                          index < 3 ? names[index] : name,
                                                          (void *)(intptr_t)(1001 + index)));
        demo_list_page_cells(view,
                             index,
                             index < 3 ? types[index] : "Support",
                             states[index % 3],
                             index < 3 ? locations[index] : location,
                             index < 3 ? strengths[index] : (index + 1) * 7);
    }
    view->list_serial = 18;
    demo_remember_status(view, tkui_combo_box_set_current_index(view->list_column, 2));
    demo_remember_status(view, tkui_list_view_set_current_index(view->units, 0));
    demo_remember_status(view, tkui_list_view_ensure_visible(view->units, 0));
}

/**
 * @brief Handles row, selection, geometry reading, sorting and cell editor.
 * @param event UTF-8 event of the current call; not NULL, belongs to the library and is not saved.
 * @param context Non-null scenario state borrowed for the duration of the call.
 * @return No return value.
 */
static void demo_list_page_event(tkui_event_utf8 *event, void *context)
{
    demo_view *view = (demo_view *)context;
    tkui_widget *source = event->source;
    char text[4 * 128] = { 0 };
    char message[4 * 256] = { 0 };
    int index = tkui_list_view_get_current_index(view->units);
    int column = demo_list_page_column(view);
    int count = tkui_list_view_count(view->units);
    int action;
    int read_editor = 0;

    if (source == view->units)
    {
        if (event->type == TKUI_CELL_EDIT_STARTING)
        {
            demo_remember_status(
                view,
                tkui_set_text_utf8(view->list_edit_status,
                                   "Enter saves the value; Esc cancels this edit."));
            return;
        }
        if (event->type == TKUI_CELL_VALIDATING)
        {
            if (!demo_list_edit_text_valid(event->text))
            {
                event->cancel = 1;
                demo_remember_status(
                    view,
                    tkui_set_text_utf8(
                        view->list_edit_status,
                        "Invalid value: enter nonblank text, up to 96 UTF-16 units."));
            }
            return;
        }
        if (event->type == TKUI_CELL_EDIT_FINISHED)
        {
            demo_remember_status(
                view,
                tkui_set_text_utf8(view->list_edit_status,
                                   event->cancel ? "Cell edit cancelled." : "Cell value saved."));
            demo_list_page_refresh(view, !event->cancel);
            return;
        }
        if (event->type == TKUI_CHANGE || event->type == TKUI_ACTIVATE)
        {
            if (index >= 0)
            {
                tkui_list_view_get_item_text_utf8(view->units, index, 0, text, sizeof(text));
                demo_utf8_format(message,
                                 sizeof(message) / sizeof(message[0]),
                                 "%s: %s (%d selected).",
                                 event->type == TKUI_ACTIVATE ? "Activated" : "Unit",
                                 text,
                                 tkui_list_view_selected_count(view->units));
            }
            else
            {
                demo_utf8_copy(message, sizeof(message) / sizeof(message[0]), "No unit selected.");
            }
            read_editor = 1;
        }
        else if (event->type == TKUI_COLUMN_CLICK)
        {
            tkui_list_view_get_column_text_utf8(view->units, event->value, text, sizeof(text));
            demo_utf8_format(message,
                             sizeof(message) / sizeof(message[0]),
                             "Sorted by %s (%s).",
                             text,
                             tkui_list_view_get_sort_order(view->units) ==
                                     TKUI_LIST_VIEW_SORT_DESCENDING
                                 ? "descending"
                                 : "ascending");
        }
        else
        {
            return;
        }
        if (view->status_label)
        {
            demo_remember_status(view, tkui_set_text_utf8(view->status_label, message));
        }
        demo_list_page_refresh(view, read_editor);
        return;
    }
    if (event->type == TKUI_CHANGE)
    {
        if (source == view->list_column)
        {
            demo_list_page_refresh(view, 1);
            return;
        }
        if (source == view->list_options[DEMO_LIST_DETAILS])
        {
            demo_remember_status(view,
                                 tkui_list_view_set_view(view->units,
                                                         tkui_get_checked(source)
                                                             ? TKUI_LIST_VIEW_DETAILS
                                                             : TKUI_LIST_VIEW_LIST));
        }
        else if (source == view->list_options[DEMO_LIST_MULTIPLE])
        {
            demo_remember_status(view,
                                 tkui_list_view_set_selection_mode(
                                     view->units,
                                     tkui_get_checked(source) ? TKUI_LIST_VIEW_EXTENDED_SELECTION
                                                              : TKUI_LIST_VIEW_SINGLE_SELECTION));
        }
        else if (source == view->list_options[DEMO_LIST_SORTABLE])
        {
            demo_remember_status(
                view, tkui_list_view_set_sortable(view->units, tkui_get_checked(source)));
        }
        else if (source == view->list_options[DEMO_LIST_NUMERIC])
        {
            demo_remember_status(
                view,
                tkui_list_view_set_sort_compare(
                    view->units, tkui_get_checked(source) ? demo_list_page_compare : NULL, NULL));
        }
        else if (source == view->list_options[DEMO_LIST_ENABLED])
        {
            tkui_set_enabled(view->units, tkui_get_checked(source));
        }
        else if (source == view->list_options[DEMO_LIST_HEIGHT])
        {
            static const int heights[] = { 0, 24, 40 };
            int selected = tkui_combo_box_get_current_index(source);
            if (selected >= 0 && selected < 3)
            {
                demo_remember_status(view,
                                     tkui_list_view_set_row_height(view->units, heights[selected]));
            }
        }
        else if (source == view->list_options[DEMO_LIST_ALIGNMENT])
        {
            int alignment = tkui_combo_box_get_current_index(source);
            if (tkui_list_view_column_count(view->units) > column && alignment >= 0)
            {
                demo_remember_status(view,
                                     tkui_list_view_set_column_alignment(
                                         view->units, column, (tkui_text_align)alignment));
            }
        }
        else if (source == view->list_options[DEMO_LIST_AFTER_REMOVE])
        {
            int selected = tkui_combo_box_get_current_index(source);
            if (selected >= TKUI_SELECTION_AFTER_REMOVE_DEFAULT &&
                selected <= TKUI_SELECTION_AFTER_REMOVE_NEXT)
            {
                /* The setting applies to the next deletion and does not override the selection. */
                demo_remember_status(view,
                                     tkui_set_selection_after_remove(
                                         view->units, (tkui_selection_after_remove)selected));
            }
        }
        else
        {
            return;
        }
        demo_list_page_refresh(view, 0);
        return;
    }
    if (event->type != TKUI_CLICK)
    {
        return;
    }
    for (action = 0; action < DEMO_LIST_ACTION_COUNT; ++action)
    {
        if (source == view->list_actions[action])
        {
            break;
        }
    }
    if (action == DEMO_LIST_ACTION_COUNT)
    {
        return;
    }
    tkui_get_text_utf8(view->list_text, text, sizeof(text));
    switch (action)
    {
        case DEMO_LIST_BEGIN_EDIT:
        {
            if (index >= 0)
            {
                demo_remember_status(view, tkui_list_view_begin_edit(view->units, index, column));
            }
            break;
        }
        case DEMO_LIST_ADD:
        case DEMO_LIST_INSERT:
        {
            int inserted = action == DEMO_LIST_INSERT && index >= 0 ? index : count;
            char name[4 * 48] = { 0 };
            ++view->list_serial;
            demo_utf8_format(name, sizeof(name) / sizeof(name[0]), "Unit-%02d", view->list_serial);
            if (action == DEMO_LIST_ADD)
            {
                demo_remember_status(
                    view,
                    tkui_list_view_add_item_utf8(view->units,
                                                 column == 0 && text[0] ? text : name,
                                                 (void *)(intptr_t)(1000 + view->list_serial)));
            }
            else
            {
                demo_remember_status(
                    view,
                    tkui_list_view_insert_item_utf8(view->units,
                                                    inserted,
                                                    column == 0 && text[0] ? text : name,
                                                    (void *)(intptr_t)(1000 + view->list_serial)));
            }
            demo_list_page_cells(view, inserted, "Support", "Ready", "New sector", 16);
            demo_remember_status(view, tkui_list_view_set_current_index(view->units, inserted));
            demo_remember_status(view, tkui_list_view_ensure_visible(view->units, inserted));
            read_editor = 1;
            break;
        }
        case DEMO_LIST_EDIT:
        {
            if (index >= 0)
            {
                demo_remember_status(
                    view, tkui_list_view_set_item_text_utf8(view->units, index, column, text));
            }
            break;
        }
        case DEMO_LIST_REMOVE:
        {
            if (index >= 0)
            {
                demo_remember_status(view, tkui_list_view_remove_item(view->units, index));
            }
            read_editor = 1;
            break;
        }
        case DEMO_LIST_CLEAR:
        {
            demo_remember_status(view, tkui_list_view_clear(view->units));
            read_editor = 1;
            break;
        }
        case DEMO_LIST_RESET:
        {
            demo_list_page_reset(view);
            read_editor = 1;
            break;
        }
        case DEMO_LIST_DATA:
        {
            if (index >= 0)
            {
                intptr_t data = (intptr_t)tkui_list_view_get_item_data(view->units, index);
                demo_remember_status(
                    view, tkui_list_view_set_item_data(view->units, index, (void *)(data + 1)));
            }
            break;
        }
        case DEMO_LIST_SELECT_ALL:
        {
            /* A single call creates one event and saves the current string. */
            demo_remember_status(view, tkui_list_view_select_all(view->units));
            break;
        }
        case DEMO_LIST_SELECT_NONE:
        {
            demo_remember_status(view, tkui_list_view_clear_selection(view->units));
            break;
        }
        case DEMO_LIST_ADD_COLUMN:
        {
            int columns = tkui_list_view_column_count(view->units);
            demo_utf8_format(
                message, sizeof(message) / sizeof(message[0]), "Extra %d", columns + 1);
            demo_remember_status(
                view, tkui_list_view_add_column_utf8(view->units, message, 100, TKUI_TEXT_LEFT));
            demo_list_page_columns(view);
            demo_remember_status(view,
                                 tkui_combo_box_set_current_index(view->list_column, columns));
            read_editor = 1;
            break;
        }
        case DEMO_LIST_CLEAR_COLUMNS:
        {
            demo_remember_status(view, tkui_list_view_clear_columns(view->units));
            demo_list_page_columns(view);
            read_editor = 1;
            break;
        }
        case DEMO_LIST_RESTORE_COLUMNS:
        {
            demo_list_page_restore_columns(view);
            for (index = 0; index < count; ++index)
            {
                demo_list_page_cells(view, index, "Support", "Ready", "Restored sector", 16);
            }
            read_editor = 1;
            break;
        }
        case DEMO_LIST_HEADER:
        {
            if (tkui_list_view_column_count(view->units) > column)
            {
                demo_remember_status(
                    view, tkui_list_view_set_column_text_utf8(view->units, column, text));
                demo_remember_status(
                    view, tkui_combo_box_set_item_text_utf8(view->list_column, column, text));
            }
            break;
        }
        case DEMO_LIST_WIDTH:
        {
            int width;
            tkui_get_text_utf8(view->list_width, text, sizeof(text));
            width = demo_list_page_number(text);
            if (tkui_list_view_column_count(view->units) > column && width >= 1 && width <= 16000)
            {
                demo_remember_status(view,
                                     tkui_list_view_set_column_width(view->units, column, width));
            }
            else
            {
                demo_remember_status(
                    view,
                    tkui_set_text_utf8(view->list_status,
                                       "Choose a column and enter a width from 1 to 16000 DIP."));
                return;
            }
            break;
        }
        case DEMO_LIST_FIND:
        {
            int found = tkui_list_view_find_text_utf8(view->units, column, text);
            if (found < 0)
            {
                demo_utf8_format(message,
                                 sizeof(message) / sizeof(message[0]),
                                 "No exact match in column %d.",
                                 column);
                demo_remember_status(view, tkui_set_text_utf8(view->list_status, message));
                return;
            }
            demo_remember_status(view, tkui_list_view_set_current_index(view->units, found));
            demo_remember_status(view, tkui_list_view_ensure_visible(view->units, found));
            read_editor = 1;
            break;
        }
        case DEMO_LIST_VISIBLE:
        {
            if (index >= 0)
            {
                demo_remember_status(view, tkui_list_view_ensure_visible(view->units, index));
            }
            break;
        }
        case DEMO_LIST_ASCENDING:
        case DEMO_LIST_DESCENDING:
        {
            demo_remember_status(view,
                                 tkui_list_view_sort(view->units,
                                                     column,
                                                     action == DEMO_LIST_ASCENDING
                                                         ? TKUI_LIST_VIEW_SORT_ASCENDING
                                                         : TKUI_LIST_VIEW_SORT_DESCENDING));
            read_editor = 1;
            break;
        }
        case DEMO_LIST_READ:
        {
            tkui_pixel_rect bounds = { 0, 0, 0, 0 };
            tkui_list_view_hit_result hit;
            int geometry_column = tkui_list_view_get_view(view->units) == TKUI_LIST_VIEW_LIST ||
                                          !tkui_list_view_column_count(view->units)
                                      ? 0
                                      : column;
            demo_utf8_copy(
                message, sizeof(message) / sizeof(message[0]), "Cell bounds: no current row.");
            if (index >= 0)
            {
                demo_remember_status(
                    view,
                    tkui_list_view_get_cell_rect(view->units, index, geometry_column, &bounds));
                if (bounds.width && bounds.height)
                {
                    /* Client coordinates are not recalculated in DIP before hit check. */
                    demo_remember_status(view,
                                         tkui_list_view_hit_test(view->units,
                                                                 bounds.x + bounds.width / 2,
                                                                 bounds.y + bounds.height / 2,
                                                                 &hit));
                    demo_utf8_format(message,
                                     sizeof(message) / sizeof(message[0]),
                                     "Visible cell: %d, %d; %d x %d px | hit row: %d, column: %d",
                                     bounds.x,
                                     bounds.y,
                                     bounds.width,
                                     bounds.height,
                                     hit.index,
                                     hit.column);
                }
                else
                {
                    demo_utf8_copy(message,
                                   sizeof(message) / sizeof(message[0]),
                                   "Current cell is outside the visible area.");
                }
            }
            if (view->status_label)
            {
                demo_remember_status(view, tkui_set_text_utf8(view->status_label, message));
            }
            read_editor = 1;
            break;
        }
        case DEMO_LIST_AUTOSIZE:
        {
            if (tkui_list_view_column_count(view->units) > column)
            {
                /* The total size includes both the heading and the widest cell. */
                demo_remember_status(
                    view,
                    tkui_list_view_autosize_column(
                        view->units, column, TKUI_LIST_VIEW_AUTOSIZE_HEADER_AND_CONTENT));
                read_editor = 1;
            }
            break;
        }
    }
    demo_list_page_refresh(view, read_editor);
}

/**
 * @brief Creates a small additional button and immediately assigns its handler.
 * @param view Non-null, caller-owned state of the demo window.
 * @param parent Parent container; not NULL, ownership remains with the application.
 * @param action A demonstration action associated with a component event.
 * @param text Input text; non-NULL, string with null ending, ownership not passed.
 * @param width Width in logical units 96 DPI or the special value layout.
 * @return Borrowed application component; NULL if creation or configuration fails.
 */
static tkui_widget *demo_list_page_button(
    demo_view *view, tkui_widget *parent, int action, const char *text, int width)
{
    tkui_widget *button = demo_button_utf8(view, parent, text, width);
    demo_layout(view, button, width, 30, 0, 0);
    demo_remember_status(view, tkui_button_set_variant(button, TKUI_BUTTON_SECONDARY));
    demo_remember_status(view, tkui_on_event_utf8(button, demo_list_page_event, view, NULL));
    view->list_actions[action] = button;
    return button;
}

/**
 * @brief Creates a table with a selection of the deletion policy, row editor and column configuration.
 * @param view Non-null, caller-owned state of the demo window.
 * @param page Page script component; not NULL, ownership remains with the application.
 * @return No return value.
 */
static void demo_build_list_page(demo_view *view, tkui_widget *page)
{
    static const char *options[] = {
        "Details", "Multiple selection", "Sortable headers", "Numeric order", "Enabled"
    };
    static const char *heights[] = { "Auto", "Compact", "Tall" };
    static const char *alignments[] = { "Left", "Center", "Right" };
    static const char *removal_policies[] = { "Default behavior",
                                              "Clear selection",
                                              "Select next" };
    tkui_widget *title;
    tkui_widget *row;
    tkui_widget *body;
    tkui_widget *editor;
    tkui_widget *label;
    int index;

    title = demo_label_utf8(view, page, "ListView: rows, columns and selection", TKUI_FILL, 28);
    demo_font(view, title, 22);
    demo_appearance_add(
        view,
        demo_label_utf8(
            view,
            page,
            "Inspect rows and columns, edit cells and compare text with numeric sorting.\n"
            "F2 or double-click edits a cell; Enter saves, Esc cancels. Empty values are rejected.",
            TKUI_FILL,
            36),
        DEMO_MUTED);
    row = demo_layout(view, tkui_row_layout(page), TKUI_FILL, 30, 0, 6);
    for (index = 0; index < 5; ++index)
    {
        view->list_options[index] =
            demo_layout(view, tkui_checkbox_utf8(row, options[index]), TKUI_FILL, 30, 0, 0);
        tkui_set_checked(view->list_options[index], 1);
    }
    row = demo_layout(view, tkui_row_layout(page), TKUI_FILL, 30, 0, 6);
    demo_label_utf8(view, row, "Row height", 76, TKUI_FILL);
    view->list_options[DEMO_LIST_HEIGHT] =
        demo_layout(view, tkui_combo_box(row), 110, TKUI_FILL, 4, 0);
    for (index = 0; index < 3; ++index)
    {
        demo_remember_status(view,
                             tkui_combo_box_add_item_utf8(
                                 view->list_options[DEMO_LIST_HEIGHT], heights[index], NULL));
    }
    demo_remember_status(view,
                         tkui_combo_box_set_current_index(view->list_options[DEMO_LIST_HEIGHT], 0));
    demo_list_page_button(view, row, DEMO_LIST_ASCENDING, "Sort ascending", TKUI_FILL);
    demo_list_page_button(view, row, DEMO_LIST_DESCENDING, "Sort descending", TKUI_FILL);
    demo_list_page_button(view, row, DEMO_LIST_SELECT_ALL, "Select all", 92);
    demo_list_page_button(view, row, DEMO_LIST_SELECT_NONE, "Clear selection", 124);

    body = demo_layout(view, tkui_row_layout(page), TKUI_FILL, TKUI_FILL, 0, 10);
    view->units = demo_layout(view, tkui_list_view(body), TKUI_FILL, TKUI_FILL, 4, 0);
    demo_remember_status(view, tkui_set_text_utf8(view->units, "Unit table"));
    demo_remember_status(view, tkui_list_view_set_view(view->units, TKUI_LIST_VIEW_DETAILS));
    demo_remember_status(
        view, tkui_list_view_set_selection_mode(view->units, TKUI_LIST_VIEW_EXTENDED_SELECTION));
    demo_remember_status(view, tkui_list_view_set_sortable(view->units, 1));
    demo_remember_status(view, tkui_list_view_set_editable(view->units, 1));
    /* The logical numbers of the cells remain the same when changing the visual order. */
    demo_remember_status(view, tkui_list_view_set_columns_resizable(view->units, 1));
    demo_remember_status(view, tkui_list_view_set_columns_reorderable(view->units, 1));
    demo_remember_status(
        view, tkui_list_view_set_sort_compare(view->units, demo_list_page_compare, NULL));
    demo_remember_status(
        view,
        tkui_set_tooltip_utf8(view->units,
                              "Click a header to sort. Strength uses numeric comparison.\n"
                              "Drag a divider to resize; double-click it to fit the column.\n"
                              "Drag a header to reorder columns; Escape cancels the drag.\n"
                              "Ctrl / Shift extend selection; Ctrl+A selects all.\n"
                              "Arrow keys navigate; Enter activates a row.\n"
                              "F2 or double-click edits a cell; Enter saves and Esc cancels."));
    editor = demo_appearance_add(
        view, demo_layout(view, tkui_column_layout(body), 276, TKUI_FILL, 8, 6), DEMO_PANEL);
    demo_label_utf8(view, editor, "Row & column editor", TKUI_FILL, 22);
    view->list_details = demo_label_utf8(view, editor, "", TKUI_FILL, 56);
    demo_font(view, view->list_details, 12);
    row = demo_layout(view, tkui_row_layout(editor), TKUI_FILL, 28, 0, 6);
    demo_label_utf8(view, row, "Column", 54, TKUI_FILL);
    view->list_column = demo_layout(view, tkui_combo_box(row), TKUI_FILL, TKUI_FILL, 4, 0);
    view->list_text = demo_layout(view, tkui_edit_line_utf8(editor, "Ready"), TKUI_FILL, 30, 4, 0);
    demo_remember_status(view, tkui_edit_line_set_max_length(view->list_text, 96));
    demo_remember_status(
        view, tkui_edit_line_set_placeholder_utf8(view->list_text, "Cell, header or exact search"));
    demo_remember_status(
        view,
        tkui_set_tooltip_utf8(view->list_text,
                              "Apply cell changes this row and column.\n"
                              "Rename header uses this text for the chosen column.\n"
                              "Find text matches exactly, including case."));
    row = demo_layout(view, tkui_row_layout(editor), TKUI_FILL, 30, 0, 6);
    demo_list_page_button(view, row, DEMO_LIST_EDIT, "Apply cell", TKUI_FILL);
    demo_list_page_button(view, row, DEMO_LIST_DATA, "Set data +1", TKUI_FILL);
    demo_list_page_button(view, editor, DEMO_LIST_BEGIN_EDIT, "Edit cell in place", TKUI_FILL);
    row = demo_layout(view, tkui_row_layout(editor), TKUI_FILL, 30, 0, 6);
    view->list_width = demo_layout(view, tkui_edit_line_utf8(row, "92"), 74, TKUI_FILL, 4, 0);
    demo_remember_status(view, tkui_edit_line_set_max_length(view->list_width, 5));
    demo_remember_status(
        view, tkui_set_tooltip_utf8(view->list_width, "Column width in DIP (1 to 16000)."));
    demo_list_page_button(view, row, DEMO_LIST_WIDTH, "Set width", TKUI_FILL);
    demo_list_page_button(view, row, DEMO_LIST_AUTOSIZE, "Fit", 58);
    row = demo_layout(view, tkui_row_layout(editor), TKUI_FILL, 28, 0, 6);
    demo_label_utf8(view, row, "Align", 54, TKUI_FILL);
    view->list_options[DEMO_LIST_ALIGNMENT] =
        demo_layout(view, tkui_combo_box(row), TKUI_FILL, TKUI_FILL, 4, 0);
    for (index = 0; index < 3; ++index)
    {
        demo_remember_status(view,
                             tkui_combo_box_add_item_utf8(
                                 view->list_options[DEMO_LIST_ALIGNMENT], alignments[index], NULL));
    }
    demo_remember_status(
        view, tkui_combo_box_set_current_index(view->list_options[DEMO_LIST_ALIGNMENT], 0));

    /* The separate inspector line retains the previous minimum page width. */
    row = demo_layout(view, tkui_row_layout(editor), TKUI_FILL, 28, 0, 6);
    demo_label_utf8(view, row, "After removal", 90, TKUI_FILL);
    view->list_options[DEMO_LIST_AFTER_REMOVE] =
        demo_layout(view, tkui_combo_box(row), TKUI_FILL, TKUI_FILL, 4, 0);
    for (index = 0; index < 3; ++index)
    {
        demo_remember_status(
            view,
            tkui_combo_box_add_item_utf8(
                view->list_options[DEMO_LIST_AFTER_REMOVE], removal_policies[index], NULL));
    }
    demo_remember_status(
        view,
        tkui_combo_box_set_current_index(view->list_options[DEMO_LIST_AFTER_REMOVE],
                                         TKUI_SELECTION_AFTER_REMOVE_DEFAULT));
    demo_remember_status(
        view,
        tkui_set_tooltip_utf8(view->list_options[DEMO_LIST_AFTER_REMOVE],
                              "Choose what happens when the current row is removed.\n"
                              "Select next selects the previous item when there is no successor.\n"
                              "Other selected rows keep their selection."));

    row = demo_layout(view, tkui_row_layout(page), TKUI_FILL, 30, 0, 6);
    demo_list_page_button(view, row, DEMO_LIST_ADD, "Add row", TKUI_FILL);
    demo_list_page_button(view, row, DEMO_LIST_INSERT, "Insert row", TKUI_FILL);
    demo_list_page_button(view, row, DEMO_LIST_REMOVE, "Remove row", TKUI_FILL);
    demo_list_page_button(view, row, DEMO_LIST_CLEAR, "Clear rows", TKUI_FILL);
    demo_list_page_button(view, row, DEMO_LIST_RESET, "Reset rows", TKUI_FILL);
    row = demo_layout(view, tkui_row_layout(page), TKUI_FILL, 30, 0, 6);
    demo_list_page_button(view, row, DEMO_LIST_ADD_COLUMN, "Add column", TKUI_FILL);
    demo_list_page_button(view, row, DEMO_LIST_CLEAR_COLUMNS, "Clear columns", TKUI_FILL);
    demo_list_page_button(view, row, DEMO_LIST_RESTORE_COLUMNS, "Restore columns", TKUI_FILL);
    demo_list_page_button(view, row, DEMO_LIST_HEADER, "Rename header", TKUI_FILL);
    row = demo_layout(view, tkui_row_layout(page), TKUI_FILL, 30, 0, 6);
    demo_list_page_button(view, row, DEMO_LIST_FIND, "Find text", 104);
    demo_list_page_button(view, row, DEMO_LIST_VISIBLE, "Ensure visible", 124);
    demo_list_page_button(view, row, DEMO_LIST_READ, "Read ListView state", 164);
    label = demo_label_utf8(
        view, row, "Clear columns keeps names; restore fills sample cells.", TKUI_FILL, TKUI_FILL);
    demo_font(view, label, 12);
    demo_appearance_add(view, label, DEMO_MUTED);
    view->list_status =
        demo_appearance_add(view, demo_label_utf8(view, page, "", TKUI_FILL, 56), DEMO_MUTED);
    demo_font(view, view->list_status, 13);
    view->list_edit_status = demo_appearance_add(
        view,
        demo_label_utf8(view,
                        page,
                        "F2 / double-click edits a cell; nonblank text, up to 96 UTF-16 units.",
                        TKUI_FILL,
                        28),
        DEMO_MUTED);
    demo_font(view, view->list_edit_status, 13);

    demo_list_page_reset(view);
    demo_list_page_refresh(view, 1);
    demo_remember_status(view, tkui_on_event_utf8(view->units, demo_list_page_event, view, NULL));
    demo_remember_status(view,
                         tkui_on_event_utf8(view->list_column, demo_list_page_event, view, NULL));
    for (index = 0; index < DEMO_LIST_OPTION_COUNT; ++index)
    {
        demo_remember_status(
            view, tkui_on_event_utf8(view->list_options[index], demo_list_page_event, view, NULL));
    }
}

#endif
