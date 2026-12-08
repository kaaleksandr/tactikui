/**
 * @file
 * @brief Selecting and entering text in ComboBox and working with ListBox on C99. The capacity
 * of local strings is measured in bytes with reserve for UTF-8.
 */
#ifndef TACTIK_DEMO_COMBO_VIEW_H
#define TACTIK_DEMO_COMBO_VIEW_H

/** @brief Common colors for the initial lines and the selection list; components copy captions. */
static const char *const demo_combo_colors[] = { "Blue",   "Green",  "Red",
                                                 "Yellow", "Orange", "Purple" };

/**
 * @brief Creates a ComboBox sample through the corresponding language factory.
 * @param view Demo state with an array of created samples.
 * @param parent The parent scope for the new choice list.
 * @param index The sample index in the combo_samples array, from 0 to 5.
 * @return Created component or NULL if creation fails.
 */
static tkui_widget *demo_combo_create(demo_view *view, tkui_widget *parent, int index)
{
    tkui_widget *widget;
    widget = tkui_combo_box(parent);
    view->combo_samples[index] = demo_layout(view, widget, TKUI_FILL, 36, 0, 0);
    return widget;
}

/**
 * @brief Restores the six colors and an initial selection suited to the active selection mode.
 * @param view Live demo state with combo_lists created; not NULL, ownership does not change.
 * @param index The index of the recovered ListBox, from 0 to 1.
 * @return Returns nothing; replaces strings and writes configuration errors to the demo state.
 */
static void demo_combo_list_reset(demo_view *view, int index)
{
    tkui_widget *list = view->combo_lists[index];
    tkui_list_view_selection_mode mode = tkui_list_box_get_selection_mode(list);
    int color;

    demo_remember_status(view, tkui_list_box_clear(list));
    for (color = 0; color < (int)(sizeof(demo_combo_colors) / sizeof(demo_combo_colors[0]));
         ++color)
    {
        demo_remember_status(view,
                             tkui_list_box_add_item_utf8(list, demo_combo_colors[color], NULL));
    }
    demo_remember_status(view, tkui_list_box_set_current_index(list, 0));
    if (mode == TKUI_LIST_VIEW_EXTENDED_SELECTION || mode == TKUI_LIST_VIEW_MULTIPLE_SELECTION)
    {
        demo_remember_status(view, tkui_list_box_set_item_selected(list, 2, 1));
    }
}

/**
 * @brief Shows the focused row and selection size for one persistent list.
 * @param view Borrowed non-null gallery state with both the list and its label.
 * @param index Sample index, zero or one.
 * @return No return value.
 */
static void demo_combo_list_refresh(demo_view *view, int index)
{
    tkui_widget *list = view->combo_lists[index];
    char message[96];
    demo_utf8_format(message,
                     sizeof(message),
                     "Current index: %d   |   Selected rows: %d",
                     tkui_list_box_get_current_index(list),
                     tkui_list_box_selected_count(list));
    demo_remember_status(view, tkui_set_text_utf8(view->list_box_status[index], message));
}

/**
 * @brief Parses positive font size by integer array rules.
 * @param text An UTF-8 string of decimal digits with an optional plus; NULL is rejected.
 * @return Size from 8 to 48 or zero if not valid.
 */
static int demo_combo_font_size(const char *text)
{
    int value = 0;
    int index;

    if (!text)
    {
        return 0;
    }
    if (*text == '+')
    {
        ++text;
    }
    for (index = 0; text && text[index]; ++index)
    {
        if (text[index] < '0' || text[index] > '9')
        {
            return 0;
        }
        /* The early constraint preserves leading zeros and prevents int overflow. */
        value = value * 10 + text[index] - '0';
        if (value > 48)
        {
            return 0;
        }
    }
    return value >= 8 && value <= 48 ? value : 0;
}

/**
 * @brief Applies independent selection and deletion settings to the originating ListBox sample.
 * @param event Borrowed non-null event from a list or its controls.
 * @param context Borrowed non-null gallery state.
 * @return No return value.
 */
static void demo_list_box_event(tkui_event_utf8 *event, void *context)
{
    demo_view *view = (demo_view *)context;
    int list;

    for (list = 0; list < 2; ++list)
    {
        if (event->type == TKUI_CLICK && event->source == view->combo_remove[list])
        {
            int current = tkui_list_box_get_current_index(view->combo_lists[list]);
            if (current >= 0)
            {
                demo_remember_status(view,
                                     tkui_list_box_remove_item(view->combo_lists[list], current));
            }
        }
        else if (event->type == TKUI_CLICK && event->source == view->combo_reset[list])
        {
            demo_combo_list_reset(view, list);
        }
        else if (event->type == TKUI_CHANGE && event->source == view->list_box_modes[list])
        {
            int mode = tkui_combo_box_get_current_index(event->source);
            if (mode >= TKUI_LIST_VIEW_SINGLE_SELECTION &&
                mode <= TKUI_LIST_VIEW_MULTIPLE_SELECTION)
            {
                demo_remember_status(
                    view,
                    tkui_list_box_set_selection_mode(view->combo_lists[list],
                                                     (tkui_list_view_selection_mode)mode));
            }
        }
        else if (event->type == TKUI_CHANGE && event->source == view->combo_removal_modes[list])
        {
            int policy = tkui_combo_box_get_current_index(event->source);
            if (policy >= TKUI_SELECTION_AFTER_REMOVE_DEFAULT &&
                policy <= TKUI_SELECTION_AFTER_REMOVE_NEXT)
            {
                demo_remember_status(
                    view,
                    tkui_set_selection_after_remove(view->combo_lists[list],
                                                    (tkui_selection_after_remove)policy));
            }
        }
        else if (event->type == TKUI_CHANGE && event->source == view->combo_lists[list])
        {
            demo_combo_list_refresh(view, list);
        }
        else
        {
            continue;
        }
        return;
    }
}

/**
 * @brief Updates the ComboBox status and applies validated font sizes.
 * @param event Borrowed non-null event. Invalid submitted sizes are marked handled.
 * @param context Borrowed non-null gallery state.
 * @return No return value.
 */
static void demo_combo_page_event(tkui_event_utf8 *event, void *context)
{
    demo_view *view = (demo_view *)context;
    char text[4 * 64] = { 0 };
    char message[4 * 192] = { 0 };
    int size;

    if (event->type == TKUI_TEXT_SUBMITTED)
    {
        if (event->source == view->combo_samples[3])
        {
            size = demo_combo_font_size(event->text);
            if (!size)
            {
                /* Rejecting leaves the input for correction and disables automatic acceptance. */
                event->handled = 1;
                demo_remember_status(
                    view,
                    tkui_set_text_utf8(
                        view->combo_status,
                        "Enter a font size from 8 to 48. The input stays editable."));
                return;
            }
            demo_font(view, view->combo_preview, size);
            demo_utf8_format(message,
                             sizeof(message) / sizeof(message[0]),
                             "Custom font size accepted: %d. The list stays unchanged.",
                             size);
        }
        else
        {
            tkui_get_text_utf8(event->source, text, sizeof(text) / sizeof(text[0]));
            demo_utf8_format(
                message, sizeof(message) / sizeof(message[0]), "Custom name submitted: %s.", text);
        }
        demo_remember_status(view, tkui_set_text_utf8(view->combo_status, message));
        return;
    }
    if (event->type != TKUI_CHANGE)
    {
        return;
    }
    tkui_get_text_utf8(event->source, text, sizeof(text) / sizeof(text[0]));
    if (event->source == view->combo_samples[3])
    {
        size = demo_combo_font_size(text);
        if (size && tkui_combo_box_get_current_index(event->source) >= 0)
        {
            demo_font(view, view->combo_preview, size);
        }
    }
    demo_utf8_format(message,
                     sizeof(message) / sizeof(message[0]),
                     "ComboBox: selected=%d | text=%s",
                     tkui_combo_box_get_current_index(event->source),
                     text);
    demo_remember_status(view, tkui_set_text_utf8(view->combo_status, message));
}

/**
 * @brief Adds text options, leaving the selection blank if a tooltip is available.
 * @param view The demo state in which the configuration result is saved.
 * @param widget A choice list that accepts new items.
 * @param items An array of UTF-8 strings; the strings are copied by the component.
 * @param count The number of rows in the items array.
 * @param placeholder Empty UTF-8 selection hint or NULL if no hint is required.
 * @return No return value.
 */
static void demo_combo_items(demo_view *view,
                             tkui_widget *widget,
                             const char *const *items,
                             int count,
                             const char *placeholder)
{
    int index;

    for (index = 0; index < count; ++index)
    {
        demo_remember_status(view, tkui_combo_box_add_item_utf8(widget, items[index], NULL));
    }
    if (placeholder)
    {
        demo_remember_status(view, tkui_combo_box_set_placeholder_utf8(widget, placeholder));
        demo_remember_status(view, tkui_combo_box_set_current_index(widget, -1));
    }
}

/**
 * @brief Creates a persistent list with selectable interaction and deletion policies.
 * @param view Borrowed non-null gallery state that records setup errors.
 * @param panel Borrowed non-null parent column for the sample.
 * @param index Sample index, zero for single selection and one for extended selection initially.
 * @return No return value.
 */
static void demo_build_list_box_sample(demo_view *view, tkui_widget *panel, int index)
{
    /* The menu order matches tkui_list_view_selection_mode. */
    static const char *const modes[] = {
        "Single", "Extended (Ctrl / Shift)", "None (focus only)", "Multiple (click to toggle)"
    };
    static const char *const policies[] = { "Default behavior", "Clear selection", "Select next" };
    tkui_widget *row = demo_layout(view, tkui_row_layout(panel), TKUI_FILL, 32, 0, 4);
    tkui_list_view_selection_mode mode =
        index == 0 ? TKUI_LIST_VIEW_SINGLE_SELECTION : TKUI_LIST_VIEW_EXTENDED_SELECTION;

    demo_label_utf8(view, row, "Selection", 84, TKUI_FILL);
    view->list_box_modes[index] =
        demo_layout(view, tkui_combo_box(row), TKUI_FILL, TKUI_FILL, 4, 0);
    demo_combo_items(view, view->list_box_modes[index], modes, 4, NULL);
    demo_remember_status(view, tkui_combo_box_set_current_index(view->list_box_modes[index], mode));
    view->combo_lists[index] = demo_layout(view, tkui_list_box(panel), TKUI_FILL, 154, 0, 0);
    demo_remember_status(view, tkui_list_box_set_row_height(view->combo_lists[index], 24));
    demo_remember_status(view, tkui_list_box_set_selection_mode(view->combo_lists[index], mode));
    demo_combo_list_reset(view, index);
    row = demo_layout(view, tkui_row_layout(panel), TKUI_FILL, 32, 0, 4);
    demo_label_utf8(view, row, "After removal", 84, TKUI_FILL);
    view->combo_removal_modes[index] =
        demo_layout(view, tkui_combo_box(row), TKUI_FILL, TKUI_FILL, 4, 0);
    demo_combo_items(view, view->combo_removal_modes[index], policies, 3, NULL);
    demo_remember_status(view,
                         tkui_combo_box_set_current_index(view->combo_removal_modes[index],
                                                          TKUI_SELECTION_AFTER_REMOVE_DEFAULT));
    row = demo_layout(view, tkui_row_layout(panel), TKUI_FILL, 32, 0, 4);
    view->combo_remove[index] =
        demo_layout(view, tkui_button_utf8(row, "Remove current"), TKUI_FILL, TKUI_FILL, 0, 0);
    view->combo_reset[index] =
        demo_layout(view, tkui_button_utf8(row, "Reset list"), TKUI_FILL, TKUI_FILL, 0, 0);
    view->list_box_status[index] = demo_label_utf8(view, panel, "", TKUI_FILL, 28);
    demo_combo_list_refresh(view, index);
    demo_remember_status(view,
                         tkui_button_set_variant(view->combo_remove[index], TKUI_BUTTON_SECONDARY));
    demo_remember_status(view,
                         tkui_button_set_variant(view->combo_reset[index], TKUI_BUTTON_SECONDARY));
    demo_remember_status(
        view,
        tkui_set_tooltip_utf8(view->combo_removal_modes[index],
                              "Choose what happens after removing the current item.\n"
                              "Select next selects the previous item when there is no successor."));
    demo_remember_status(
        view,
        tkui_set_tooltip_utf8(view->combo_remove[index],
                              "Remove the current item using the selected removal policy."));
    demo_remember_status(
        view,
        tkui_set_tooltip_utf8(
            view->combo_reset[index],
            "Restore the six colors and initial selection; keep the removal policy."));
    demo_remember_status(
        view, tkui_on_event_utf8(view->list_box_modes[index], demo_list_box_event, view, NULL));
    demo_remember_status(
        view,
        tkui_on_event_utf8(view->combo_removal_modes[index], demo_list_box_event, view, NULL));
    demo_remember_status(
        view, tkui_on_event_utf8(view->combo_remove[index], demo_list_box_event, view, NULL));
    demo_remember_status(
        view, tkui_on_event_utf8(view->combo_reset[index], demo_list_box_event, view, NULL));
    demo_remember_status(
        view, tkui_on_event_utf8(view->combo_lists[index], demo_list_box_event, view, NULL));
}

/**
 * @brief Groups drop-down inputs and persistent selection into separate tabs.
 * @param view A demo state that stores the created components and the configuration results.
 * @param page Parent page for the ComboBox and ListBox example list.
 * @return No return value.
 */
static void demo_build_combo_page(demo_view *view, tkui_widget *page)
{
    static const char *const fonts[] = { "Segoe UI",        "Arial",  "Courier New",
                                         "Times New Roman", "Tahoma", "Verdana" };
    static const char *const names[] = { "Alpha", "Bravo", "Charlie", "Delta", "Echo" };
    static const char *const sizes[] = { "8", "12", "14", "18", "24", "36", "48" };
    tkui_widget *row;
    tkui_widget *panel;
    tkui_widget *field;
    tkui_widget *widget;
    tkui_style_utf8 style;
    tkui_text_validation_rules rules;
    int index;
    tkui_widget *tabs = demo_layout(view, tkui_tab_view(page), TKUI_FILL, TKUI_FILL, 0, 0);
    tkui_widget *combo_tab = tkui_tab_view_add_item_utf8(tabs, "ComboBox");
    tkui_widget *list_tab = tkui_tab_view_add_item_utf8(tabs, "ListBox");
    view->combo_tabs = tabs;
    demo_remember_status(view, tkui_tab_view_item_set_closable(combo_tab, 0));
    demo_remember_status(view, tkui_tab_view_item_set_closable(list_tab, 0));
    demo_remember_status(view, tkui_tab_view_set_add_button_visible(tabs, 0));
    demo_remember_status(view, tkui_tab_view_set_can_reorder(tabs, 0));
    page = demo_layout(view, tkui_scroll_view(combo_tab), TKUI_FILL, TKUI_FILL, 8, 8);

    panel = demo_button_panel(view, page, "ComboBox: headers, placeholder and text search", 112);
    row = demo_layout(view, tkui_row_layout(panel), TKUI_FILL, TKUI_AUTO, 0, 14);
    field = demo_field_utf8(view, row, "Colors", TKUI_FILL);
    widget = demo_combo_create(view, field, 0);
    demo_combo_items(view, widget, demo_combo_colors, 6, "Pick a color");
    demo_remember_status(view, tkui_combo_box_set_max_visible_items(widget, 4));
    field = demo_field_utf8(view, row, "Fonts", TKUI_FILL);
    widget = demo_combo_create(view, field, 1);
    demo_combo_items(view, widget, fonts, 6, NULL);
    demo_remember_status(view, tkui_combo_box_set_max_visible_items(widget, 4));

    panel = demo_button_panel(view, page, "Editable ComboBox: choose or submit custom text", 186);
    row = demo_layout(view, tkui_row_layout(panel), TKUI_FILL, TKUI_AUTO, 0, 14);
    field = demo_field_utf8(view, row, "Recently used names", TKUI_FILL);
    widget = demo_combo_create(view, field, 2);
    demo_combo_items(view, widget, names, 5, "Enter or choose a name");
    demo_remember_status(view, tkui_combo_box_set_editable(widget, 1));
    /* The hint tail is highlighted and the new name is added only after confirmation. */
    demo_remember_status(view, tkui_combo_box_set_completion(widget, TKUI_COMBO_COMPLETION_INLINE));
    demo_remember_status(view, tkui_combo_box_set_insert_policy(widget, TKUI_COMBO_INSERT_BOTTOM));
    demo_remember_status(
        view,
        tkui_set_tooltip_utf8(widget,
                              "Type Al to complete Alpha. Enter accepts; a new name is appended.\n"
                              "Escape cancels a choice while the list is open."));
    field = demo_field_utf8(view, row, "Font size (8–48)", 210);
    widget = demo_combo_create(view, field, 3);
    demo_combo_items(view, widget, sizes, 7, NULL);
    demo_remember_status(view, tkui_combo_box_set_editable(widget, 1));
    /* The range is checked before text is adopted, without restricting intermediate input. */
    tkui_text_validation_rules_init(&rules);
    rules.required = 1;
    rules.kind = TKUI_TEXT_VALIDATION_INTEGER;
    rules.integer_minimum = 8;
    rules.integer_maximum = 48;
    demo_remember_status(view, tkui_set_text_validation_rules(widget, &rules));
    demo_remember_status(view, tkui_combo_box_set_current_index(widget, 2));
    /* The understandable phrase shows the selected font and contains the letters' exponent elements. */
    view->combo_preview = demo_label_utf8(view, panel, "Font preview: Typography", TKUI_FILL, 68);

    panel = demo_button_panel(view, page, "Compact custom style and disabled state", 88);
    row = demo_layout(view, tkui_row_layout(panel), TKUI_FILL, 36, 0, 14);
    widget = demo_combo_create(view, row, 4);
    demo_combo_items(view, widget, fonts, 6, NULL);
    demo_layout(view, widget, TKUI_FILL, 28, 0, 0);
    memset(&style, 0, sizeof(style));
    style.override_mask = TKUI_STYLE_FONT_SIZE | TKUI_STYLE_PADDING | TKUI_STYLE_RADIUS;
    style.font_size = 14;
    style.padding = 12;
    style.radius = 6;
    demo_remember_status(view, tkui_set_style_utf8(widget, &style));
    demo_remember_status(view, tkui_combo_box_set_text_search_enabled(widget, 0));
    widget = demo_combo_create(view, row, 5);
    demo_combo_items(view, widget, names, 5, NULL);
    tkui_set_enabled(widget, 0);

    view->combo_status = demo_appearance_add(
        view,
        demo_label_utf8(view, page, "Choose a value or submit custom text.", TKUI_FILL, 28),
        DEMO_MUTED);
    for (index = 0; index < 6; ++index)
    {
        demo_remember_status(
            view,
            tkui_on_event_utf8(view->combo_samples[index], demo_combo_page_event, view, NULL));
    }
    page = demo_layout(view, tkui_scroll_view(list_tab), TKUI_FILL, TKUI_FILL, 8, 8);
    row = demo_layout(view, tkui_row_layout(page), TKUI_FILL, TKUI_AUTO, 0, 14);
    panel = demo_layout(view, tkui_column_layout(row), TKUI_FILL, TKUI_AUTO, 0, 6);
    demo_build_list_box_sample(view, panel, 0);
    panel = demo_layout(view, tkui_column_layout(row), TKUI_FILL, TKUI_AUTO, 0, 6);
    demo_build_list_box_sample(view, panel, 1);
}

#endif
