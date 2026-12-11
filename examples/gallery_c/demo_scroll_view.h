/**
 * @file
 * @brief Scrolling through forms and components in the C99 gallery.
 */
#ifndef TACTIK_DEMO_SCROLL_VIEW_H
#define TACTIK_DEMO_SCROLL_VIEW_H
#include "tactik/tkui_system.h"

/** @brief The number of rows and nodes that show smooth scrolling. */
enum demo_scroll_dimensions
{
    DEMO_SCROLL_ROWS = 144,
    DEMO_SCROLL_OPTIONS = 96,
    DEMO_SCROLL_BRANCHES = 24,
    DEMO_SCROLL_LEVELS = 6
};

/**
 * @brief Displays the UTF-8 state of the selection immediately, also during scrolling.
 * @param view Non-null, caller-owned state of the demo window.
 * @return No return value.
 */
static void demo_scroll_page_refresh(demo_view *view)
{
    char text[160];

    demo_utf8_format(text,
                     sizeof(text) / sizeof(text[0]),
                     "Scroll selection: list=%d | details=%d | tree=%d | combo=%d | styled=%d",
                     tkui_list_view_get_current_index(view->scroll_lists[0]),
                     tkui_list_view_get_current_index(view->scroll_lists[1]),
                     tkui_tree_view_get_current_item(view->scroll_tree),
                     tkui_combo_box_get_current_index(view->scroll_combos[0]),
                     tkui_combo_box_get_current_index(view->scroll_combos[1]));
    demo_remember_status(view, tkui_set_text_utf8(view->scroll_status, text));
}

/**
 * @brief Changes the selection to a distant item without rebuilding the lists and tree.
 * @param view Non-null, caller-owned state of the demo window.
 * @param last A non-zero value selects the last element instead of the first.
 * @return No return value.
 */
static void demo_scroll_page_select(demo_view *view, int last)
{
    int index;

    for (index = 0; index < 2; ++index)
    {
        demo_remember_status(view,
                             tkui_list_view_set_current_index(view->scroll_lists[index],
                                                              last ? DEMO_SCROLL_ROWS - 1 : 0));
        demo_remember_status(view,
                             tkui_combo_box_set_current_index(view->scroll_combos[index],
                                                              last ? DEMO_SCROLL_OPTIONS - 1 : 0));
    }
    demo_remember_status(
        view,
        tkui_tree_view_set_current_item(view->scroll_tree, last ? view->scroll_tree_last : 0));
    demo_scroll_page_refresh(view);
}

/**
 * @brief Updates the selection and manages the transitions of the form without changing its contents.
 * @param event UTF-8 event of the current call; not NULL, belongs to the library and is not saved.
 * @param context Non-null scenario state borrowed for the duration of the call.
 * @return No return value.
 */
static void demo_scroll_page_event(tkui_event_utf8 *event, void *context)
{
    demo_view *view = (demo_view *)context;

    if (event->type == TKUI_CLICK)
    {
        if (event->source == view->scroll_first || event->source == view->scroll_last)
        {
            demo_scroll_page_select(view, event->source == view->scroll_last);
        }
        else if (event->source == view->scroll_form_top)
        {
            demo_remember_status(view, tkui_scroll_view_set_offset(view->scroll_form, 0, 0));
        }
        else if (event->source == view->scroll_form_bottom)
        {
            demo_remember_status(
                view, tkui_scroll_view_scroll_into_view(view->scroll_form, view->scroll_form_save));
        }
        else if (event->source == view->scroll_form_focus)
        {
            /* The focus itself unfolds the field in all scroll areas containing it. */
            tkui_focus(view->scroll_form_last);
        }
        else if (event->source == view->scroll_form_save)
        {
            demo_remember_status(
                view,
                tkui_set_text_utf8(view->scroll_status,
                                   "Form action reached: fields stay accessible."));
        }
    }
    else if (event->type == TKUI_CHANGE)
    {
        demo_scroll_page_refresh(view);
    }
}

/**
 * @brief Creates a long form with a nested list and a wide string for both axes.
 * @param view Non-null, caller-owned state of the demo window.
 * @param page Page script component; not NULL, ownership remains with the application.
 * @return No return value.
 */
static void demo_scroll_page_build_form(demo_view *view, tkui_widget *page)
{
    static const char *titles[] = { "Display name", "Team", "Location", "Final note" };
    tkui_widget *panel;
    tkui_widget *row;
    tkui_widget *field;
    tkui_widget *input;
    char text[64];
    int index;

    panel = demo_appearance_add(
        view, demo_layout(view, tkui_column_layout(page), TKUI_FILL, 246, 10, 6), DEMO_PANEL);
    demo_label_utf8(view, panel, "ScrollView · a form that stays reachable", TKUI_FILL, 22);
    demo_appearance_add(
        view,
        demo_label_utf8(
            view,
            panel,
            "Resize the window; Tab reveals each field. The nested list keeps its wheel. "
            "A wide row at the bottom exercises horizontal scrolling.",
            TKUI_FILL,
            34),
        DEMO_MUTED);
    row = demo_layout(view, tkui_row_layout(panel), TKUI_FILL, 28, 0, 8);
    view->scroll_form_top =
        demo_layout(view, tkui_button_utf8(row, "Form start"), 108, TKUI_FILL, 0, 0);
    view->scroll_form_bottom =
        demo_layout(view, tkui_button_utf8(row, "Show form action"), 148, TKUI_FILL, 0, 0);
    view->scroll_form_focus =
        demo_layout(view, tkui_button_utf8(row, "Focus final field"), 148, TKUI_FILL, 0, 0);
    demo_remember_status(
        view, tkui_on_event_utf8(view->scroll_form_top, demo_scroll_page_event, view, NULL));
    demo_remember_status(
        view, tkui_on_event_utf8(view->scroll_form_bottom, demo_scroll_page_event, view, NULL));
    demo_remember_status(
        view, tkui_on_event_utf8(view->scroll_form_focus, demo_scroll_page_event, view, NULL));

    view->scroll_form = demo_layout(view, tkui_scroll_view(panel), TKUI_FILL, TKUI_FILL, 8, 8);
    demo_remember_status(view, tkui_scroll_view_set_axes(view->scroll_form, 1, 1));
    demo_remember_status(view, tkui_set_text_utf8(view->scroll_form, "Scrollable settings form"));
    for (index = 0; index < 4; ++index)
    {
        /* The moderate width of the field allows to unfold it entirely next to the wide line below. */
        field = demo_field_utf8(view, view->scroll_form, titles[index], 360);
        input = demo_layout(view,
                            tkui_edit_line_utf8(field, index == 3 ? "Ready for review" : ""),
                            TKUI_FILL,
                            32,
                            4,
                            0);
        demo_remember_status(view, tkui_edit_line_set_placeholder_utf8(input, titles[index]));
        if (index == 3)
        {
            view->scroll_form_last = input;
        }
    }
    demo_label_utf8(
        view, view->scroll_form, "Nested ListBox · wheel scrolls these rows", TKUI_FILL, 22);
    view->scroll_form_list = demo_layout(view, tkui_list_box(view->scroll_form), 560, 88, 4, 0);
    demo_remember_status(view, tkui_set_text_utf8(view->scroll_form_list, "Nested form list"));
    for (index = 0; index < 24; ++index)
    {
        demo_utf8_format(text, sizeof(text) / sizeof(text[0]), "Setting %02d", index + 1);
        demo_remember_status(view, tkui_list_box_add_item_utf8(view->scroll_form_list, text, NULL));
    }
    row = demo_layout(view, tkui_row_layout(view->scroll_form), 1120, 32, 0, 8);
    demo_label_utf8(
        view, row, "Wide form row · scroll right to reveal the endpoint", 880, TKUI_FILL);
    demo_label_utf8(view, row, "Horizontal endpoint", 224, TKUI_FILL);
    view->scroll_form_save = demo_layout(
        view, tkui_button_utf8(view->scroll_form, "Save scrollable form"), 200, 34, 0, 0);
    demo_remember_status(
        view, tkui_on_event_utf8(view->scroll_form_save, demo_scroll_page_event, view, NULL));
}

/**
 * @brief Returns the number of projects in both scroll lists.
 * @param context Not used, NULL is allowed.
 * @return The constant number of rows DEMO_SCROLL_ROWS.
 */
static int demo_scroll_list_count(void *context)
{
    (void)context;
    return DEMO_SCROLL_ROWS;
}

/**
 * @brief Returns a fixed project number by its position.
 * @param index The string index from zero.
 * @param context Not used, NULL is allowed.
 * @return A number from 1 to DEMO_SCROLL_ROWS or 0 out of the list.
 */
static tkui_list_view_item_id demo_scroll_list_id(int index, void *context)
{
    (void)context;
    return index >= 0 && index < DEMO_SCROLL_ROWS ? (tkui_list_view_item_id)(index + 1) : 0;
}

/**
 * @brief Restores the project position by a fixed number.
 * @param id Project number from 1 to DEMO_SCROLL_ROWS.
 * @param context Not used, NULL is allowed.
 * @return Index from zero or -1 for unknown number.
 */
static int demo_scroll_list_find_id(tkui_list_view_item_id id, void *context)
{
    (void)context;
    return id >= 1 && id <= DEMO_SCROLL_ROWS ? (int)id - 1 : -1;
}

/**
 * @brief Forms the project or sector name only for the requested cell.
 * @param index The string index from zero.
 * @param column A logical column, 0 to 2.
 * @param context The borrowed state of the caption buffer window, not NULL.
 * @return Borrowed UTF-8 string until next reference to the source or NULL outside the table.
 */
static const char *demo_scroll_list_text(int index, int column, void *context)
{
    demo_view *view = (demo_view *)context;
    if (index < 0 || index >= DEMO_SCROLL_ROWS || column < 0 || column > 2)
    {
        return NULL;
    }
    if (column == 1)
    {
        return "Project files and scheduled updates";
    }
    demo_utf8_format(view->scroll_list_text,
                     sizeof(view->scroll_list_text),
                     column == 0 ? "Project %03d" : "North sector %03d",
                     index + 1);
    return view->scroll_list_text;
}

/**
 * @brief Finds the cell text or keyboard prefix bypassing the end of the list.
 * @param column A logical column from 0 to 2.
 * @param text Borrowing UTF-8 request with a terminating NUL, not NULL.
 * @param start The first row to be checked from 0 to DEMO_SCROLL_ROWS - 1.
 * @param prefix Zero requires an exact match, otherwise the prefix is compared case-insensitively.
 * @param context The borrowed state of the caption buffer window, not NULL.
 * @return The index of the first matching row, or -1 if it is not.
 */
static int demo_scroll_list_find_text(
    int column, const char *text, int start, int prefix, void *context)
{
    size_t length = strlen(text);
    int offset;
    for (offset = 0; offset < DEMO_SCROLL_ROWS; ++offset)
    {
        int index = (start + offset) % DEMO_SCROLL_ROWS;
        const char *cell = demo_scroll_list_text(index, column, context);
        if (cell &&
            (prefix ? tkui_utf8_case_compare_n(cell, text, length) == 0 : strcmp(cell, text) == 0))
        {
            return index;
        }
    }
    return -1;
}

/**
 * @brief Creates columns and connects the common row source to the compact and detailed lists.
 * @param view The borrowed state of the demo window, not NULL, lives until it is closed.
 * @return The value is not returned, the first configuration error is stored in the window state.
 */
static void demo_scroll_page_seed_lists(demo_view *view)
{
    static const char *headers[] = { "Name", "Description", "Location" };
    static const int widths[] = { 190, 330, 220 };
    tkui_list_view_data_source_utf8 source;
    int index;
    int column;

    demo_remember_status(view, tkui_list_view_set_row_height(view->scroll_lists[0], 24));
    demo_remember_status(view,
                         tkui_list_view_set_view(view->scroll_lists[1], TKUI_LIST_VIEW_DETAILS));
    for (column = 0; column < 3; ++column)
    {
        demo_remember_status(
            view,
            tkui_list_view_add_column_utf8(
                view->scroll_lists[1], headers[column], widths[column], TKUI_TEXT_LEFT));
    }
    /* ListView copies the source description. Persistent numbers keep the selection while scrolling. */
    memset(&source, 0, sizeof(source));
    source.context = view;
    source.get_count = demo_scroll_list_count;
    source.get_id = demo_scroll_list_id;
    source.find_id = demo_scroll_list_find_id;
    source.get_text = demo_scroll_list_text;
    source.find_text = demo_scroll_list_find_text;
    for (index = 0; index < 2; ++index)
    {
        demo_remember_status(
            view, tkui_list_view_set_data_source_utf8(view->scroll_lists[index], &source));
    }
}

/**
 * @brief Fills the scroll tree and uncovers the roots after preparing nested levels.
 * @param view Non-null, caller-owned state of the demo window.
 * @return No return value.
 */
static void demo_scroll_page_seed_tree(demo_view *view)
{
    char text[128];
    int branch;
    int level;
    int parent;
    int item;

    demo_remember_status(view, tkui_tree_view_begin_update(view->scroll_tree));
    /* reserve specifies the storage capacity; the nodes themselves appear only in the add_item loop. */
    demo_remember_status(view, tkui_tree_view_reserve(view->scroll_tree, DEMO_SCROLL_ROWS));
    demo_remember_status(view, tkui_tree_view_set_indentation(view->scroll_tree, 24));
    for (branch = 0; branch < DEMO_SCROLL_BRANCHES; ++branch)
    {
        parent = -1;
        for (level = 0; level < DEMO_SCROLL_LEVELS; ++level)
        {
            if (!level)
            {
                demo_utf8_format(
                    text, sizeof(text) / sizeof(text[0]), "Project group %02d", branch + 1);
            }
            else
            {
                demo_utf8_format(text,
                                 sizeof(text) / sizeof(text[0]),
                                 "Level %d · Shared project files and archived reports",
                                 level);
            }
            item = tkui_tree_view_add_item_utf8(view->scroll_tree, parent, text, NULL);
            if (item < 0)
            {
                demo_remember_status(view, tkui_app_last_status(view->app));
                break;
            }
            if (level > 1)
            {
                /* Until the root is collapsed, expanding the parent does not increase the number of visible rows. */
                demo_remember_status(view,
                                     tkui_tree_view_set_expanded(view->scroll_tree, parent, 1));
            }
            parent = item;
            view->scroll_tree_last = item;
        }
    }
    demo_remember_status(view, tkui_tree_view_expand_all(view->scroll_tree));
    demo_remember_status(view, tkui_tree_view_end_update(view->scroll_tree));
}

/**
 * @brief Creates a card in the theme colors with a list or tree under the title.
 * @param view Non-null, caller-owned state of the demo window.
 * @param parent Parent container; not NULL, ownership remains with the application.
 * @param title UTF-8 header; non-NULL, ends with zero, copied by library.
 * @param description UTF-8 panel explanation; not NULL, string with null ending, ownership is
 *     not passed.
 * @return Borrowed application component; NULL if creation or configuration fails.
 */
static tkui_widget *demo_scroll_page_card(demo_view *view,
                                          tkui_widget *parent,
                                          const char *title,
                                          const char *description)
{
    tkui_widget *card = demo_appearance_add(
        view,
        demo_layout(view, tkui_column_layout(parent), TKUI_FILL, TKUI_FILL, 8, 6),
        DEMO_PANEL);

    demo_label_utf8(view, card, title, TKUI_FILL, 22);
    demo_appearance_add(view, demo_label_utf8(view, card, description, TKUI_FILL, 36), DEMO_MUTED);
    return card;
}

/**
 * @brief Creates a scroll form, lists and a tree to compare input behavior.
 * @param view Non-null, caller-owned state of the demo window.
 * @param page Page script component; not NULL, ownership remains with the application.
 * @return No return value.
 */
static void demo_build_scroll_page(demo_view *view, tkui_widget *page)
{
    static const char *combo_titles[] = { "ComboBox · 96 options",
                                          "Compact styled ComboBox",
                                          "Disabled ComboBox" };
    tkui_widget *row;
    tkui_widget *field;
    tkui_widget *card;
    tkui_style_utf8 style;
    char text[64];
    int index;
    int option;

    demo_font(
        view,
        demo_label_utf8(view, page, "Scrolling: forms, lists, tree and popups", TKUI_FILL, 28),
        22);
    demo_appearance_add(
        view,
        demo_label_utf8(view,
                        page,
                        "Use the wheel, then quickly reverse direction; repeat with Page Up / Down "
                        "and Home / End.\n"
                        "Use a horizontal wheel on Details and TreeView; click a scrollbar track "
                        "or drag its thumb.",
                        TKUI_FILL,
                        40),
        DEMO_MUTED);
    row = demo_layout(view, tkui_row_layout(page), TKUI_FILL, 62, 0, 10);
    for (index = 0; index < 3; ++index)
    {
        field = demo_field_utf8(view, row, combo_titles[index], TKUI_FILL);
        view->scroll_combos[index] =
            demo_layout(view, tkui_combo_box(field), TKUI_FILL, index == 1 ? 28 : 36, 4, 0);
        demo_remember_status(view,
                             tkui_combo_box_set_max_visible_items(view->scroll_combos[index], 7));
        for (option = 0; option < DEMO_SCROLL_OPTIONS; ++option)
        {
            demo_utf8_format(
                text, sizeof(text) / sizeof(text[0]), "Option %03d · Project settings", option + 1);
            demo_remember_status(
                view, tkui_combo_box_add_item_utf8(view->scroll_combos[index], text, NULL));
        }
        demo_remember_status(view, tkui_combo_box_set_current_index(view->scroll_combos[index], 0));
        demo_remember_status(
            view,
            tkui_set_tooltip_utf8(view->scroll_combos[index],
                                  "Open with F4 or a click; scroll the popup with the wheel.\n"
                                  "Page Up / Down and Home / End move the highlight; "
                                  "Enter selects, Escape closes."));
    }
    memset(&style, 0, sizeof(style));
    style.override_mask = TKUI_STYLE_FONT_SIZE | TKUI_STYLE_PADDING | TKUI_STYLE_RADIUS;
    style.font_size = 16;
    style.padding = 12;
    style.radius = 8;
    demo_remember_status(view, tkui_set_style_utf8(view->scroll_combos[1], &style));
    tkui_set_enabled(view->scroll_combos[2], 0);

    demo_scroll_page_build_form(view, page);

    row = demo_layout(view, tkui_row_layout(page), TKUI_FILL, TKUI_FILL, 0, 10);
    card =
        demo_scroll_page_card(view,
                              row,
                              "ListView · compact",
                              "144 rows, custom font and padding.\nWheel and keyboard scrolling.");
    view->scroll_lists[0] = demo_layout(view, tkui_list_view(card), TKUI_FILL, TKUI_FILL, 4, 0);
    demo_remember_status(view, tkui_set_text_utf8(view->scroll_lists[0], "Smooth compact list"));
    demo_remember_status(view, tkui_set_style_utf8(view->scroll_lists[0], &style));
    card = demo_scroll_page_card(
        view,
        row,
        "ListView · Details",
        "144 rows and three wide columns.\nVertical and horizontal scrolling.");
    view->scroll_lists[1] = demo_layout(view, tkui_list_view(card), TKUI_FILL, TKUI_FILL, 4, 0);
    demo_remember_status(view, tkui_set_text_utf8(view->scroll_lists[1], "Smooth details list"));
    card = demo_scroll_page_card(
        view,
        row,
        "TreeView · expanded",
        "144 nodes, six levels, wide labels.\nVertical and horizontal scrolling.");
    view->scroll_tree = demo_layout(view, tkui_tree_view(card), TKUI_FILL, TKUI_FILL, 4, 0);
    demo_remember_status(view, tkui_set_text_utf8(view->scroll_tree, "Smooth expanded tree"));
    demo_scroll_page_seed_lists(view);
    demo_scroll_page_seed_tree(view);

    row = demo_layout(view, tkui_row_layout(page), TKUI_FILL, 30, 0, 8);
    view->scroll_first =
        demo_layout(view, tkui_button_utf8(row, "Select first rows"), 148, 30, 0, 0);
    view->scroll_last = demo_layout(view, tkui_button_utf8(row, "Select last rows"), 148, 30, 0, 0);
    demo_remember_status(view, tkui_button_set_variant(view->scroll_first, TKUI_BUTTON_SECONDARY));
    demo_remember_status(view, tkui_button_set_variant(view->scroll_last, TKUI_BUTTON_SECONDARY));
    demo_appearance_add(
        view,
        demo_label_utf8(view,
                        row,
                        "Switch themes above; selection feedback updates immediately.",
                        TKUI_FILL,
                        TKUI_FILL),
        DEMO_MUTED);
    view->scroll_status =
        demo_appearance_add(view, demo_label_utf8(view, page, "", TKUI_FILL, 24), DEMO_MUTED);
    demo_font(view, view->scroll_status, 13);
    demo_scroll_page_select(view, 0);
    demo_remember_status(view,
                         tkui_on_event_utf8(view->scroll_tree, demo_scroll_page_event, view, NULL));
    demo_remember_status(
        view, tkui_on_event_utf8(view->scroll_first, demo_scroll_page_event, view, NULL));
    demo_remember_status(view,
                         tkui_on_event_utf8(view->scroll_last, demo_scroll_page_event, view, NULL));
    for (index = 0; index < 2; ++index)
    {
        demo_remember_status(
            view,
            tkui_on_event_utf8(view->scroll_lists[index], demo_scroll_page_event, view, NULL));
        demo_remember_status(
            view,
            tkui_on_event_utf8(view->scroll_combos[index], demo_scroll_page_event, view, NULL));
    }
}

#endif
