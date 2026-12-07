/**
 * @file
 * @brief Three CheckBox states and choice in radio groups on C99.
 */
#ifndef TACTIK_DEMO_CHOICE_VIEW_H
#define TACTIK_DEMO_CHOICE_VIEW_H

/**
 * @brief Displays the current flag state and independent selection in two radio groups.
 * @param view Window state; not NULL, borrowed at call time.
 * @return No value is returned; the general page status line is updated.
 */
static void demo_choice_refresh(demo_view *view)
{
    static const char *states[] = { "Unchecked", "Checked", "Partial" };
    char text[128];
    int selected[2] = { 0, 0 };
    int index;

    for (index = 0; index < 6; ++index)
    {
        if (tkui_get_checked(view->choice_radios[index]))
        {
            selected[index % 2] = index / 2 + 1;
        }
    }

    demo_utf8_format(text,
                     sizeof(text) / sizeof(text[0]),
                     "Choices: %s | A: %d | B: %d | Changes: %d",
                     states[tkui_checkbox_get_state(view->choice_checkbox)],
                     selected[0],
                     selected[1],
                     view->choice_changes);
    demo_remember_status(view, tkui_set_text_utf8(view->choice_status, text));
}

/**
 * @brief Reflects the user change without re-software selection.
 * @param event UTF-8 library event; not NULL, only active during call.
 * @param context Window state; not NULL, ownership is not passed to the handler.
 * @return No value is returned; the counter and status bar are updated.
 */
static void demo_choice_page_event(tkui_event_utf8 *event, void *context)
{
    demo_view *view = (demo_view *)context;

    if (event->type == TKUI_CHANGE)
    {
        if (view->choice_changes < 99999)
        {
            ++view->choice_changes;
        }
        demo_choice_refresh(view);
    }
    else if (event->type == TKUI_CLICK && event->source == view->choice_reset)
    {
        /* The software installation does not create any user events and discards the example. */
        demo_remember_status(view,
                             tkui_checkbox_set_state(view->choice_checkbox, TKUI_INDETERMINATE));
        tkui_set_checked(view->choice_radios[0], 1);
        tkui_set_checked(view->choice_radios[1], 1);
        view->choice_changes = 0;
        demo_choice_refresh(view);
    }
}

/**
 * @brief Creates a three-position checkbox via the API of the corresponding example language.
 * @param view Window state; not NULL, borrowed at call time.
 * @param parent Application container; non-NULL, ownership is not transferred.
 * @param text The copyable caption is UTF-8; not NULL, ends with a zero.
 * @param state The initial mark is UNCHECKED, CHECKED or INDETERMINATE.
 * @param height Height in logical units 96 DPI; positive value.
 * @return Borrowed application component; NULL if creation fails.
 */
static tkui_widget *demo_choice_checkbox(
    demo_view *view, tkui_widget *parent, const char *text, tkui_check_state state, int height)
{
    tkui_widget *widget;
    widget = tkui_checkbox_utf8(parent, text);
    demo_remember_status(view, tkui_checkbox_set_three_state(widget, 1));
    demo_remember_status(view, tkui_checkbox_set_state(widget, state));
    return demo_layout(view, widget, TKUI_FILL, height, 0, 0);
}

/**
 * @brief Creates a switch with an explicit group common to different window containers.
 * @param view Window state; not NULL, borrowed at call time.
 * @param parent Application container; non-NULL, ownership is not transferred.
 * @param text The copyable caption is UTF-8; not NULL, ends with a zero.
 * @param group The positive number of the group within this top-level window.
 * @return Borrowed application component; NULL if creation fails.
 */
static tkui_widget *demo_choice_radio(demo_view *view,
                                      tkui_widget *parent,
                                      const char *text,
                                      int group)
{
    tkui_widget *widget;
    widget = tkui_radio_button_utf8(parent, text);
    demo_remember_status(view, tkui_radio_button_set_group(widget, group));
    demo_remember_status(view, tkui_on_event_utf8(widget, demo_choice_page_event, view, NULL));
    return demo_layout(view, widget, TKUI_FILL, 34, 0, 0);
}

/**
 * @brief Places partial markup, independent groups, and compact sample text.
 * @param view Window state; not NULL, borrowed at call time.
 * @param page A page container; not NULL, ownership remains with the application.
 * @return No value is returned; child components of the page are created.
 */
static void demo_build_choice_page(demo_view *view, tkui_widget *page)
{
    tkui_widget *panel;
    tkui_widget *row;
    tkui_widget *column;
    tkui_widget *widget;
    tkui_style_utf8 style;
    int index;

    demo_font(
        view,
        demo_label_utf8(view, page, "Choices: partial marks and independent groups", TKUI_FILL, 28),
        20);
    demo_appearance_add(
        view,
        demo_label_utf8(
            view,
            page,
            "A partial mark represents a setting shared by some selected objects.\n"
            "Space cycles Unchecked, Checked, Partial; arrows stay inside a radio group.",
            TKUI_FILL,
            40),
        DEMO_MUTED);

    panel = demo_appearance_add(
        view, demo_layout(view, tkui_column_layout(page), TKUI_FILL, 150, 12, 8), DEMO_PANEL);
    demo_label_utf8(view, panel, "One setting for several objects", TKUI_FILL, 22);
    view->choice_checkbox =
        demo_choice_checkbox(view, panel, "Shared setting", TKUI_INDETERMINATE, 30);
    demo_remember_status(
        view, tkui_on_event_utf8(view->choice_checkbox, demo_choice_page_event, view, NULL));
    row = demo_layout(view, tkui_row_layout(panel), TKUI_FILL, 30, 0, 12);
    widget = demo_choice_checkbox(view, row, "Disabled unchecked", TKUI_UNCHECKED, 30);
    tkui_set_enabled(widget, 0);
    widget = demo_choice_checkbox(view, row, "Disabled checked", TKUI_CHECKED, 30);
    tkui_set_enabled(widget, 0);
    widget = demo_choice_checkbox(view, row, "Disabled partial", TKUI_INDETERMINATE, 30);
    tkui_set_enabled(widget, 0);

    panel = demo_appearance_add(
        view, demo_layout(view, tkui_column_layout(page), TKUI_FILL, 210, 12, 8), DEMO_PANEL);
    demo_label_utf8(
        view, panel, "Two independent groups, mixed across rows and columns", TKUI_FILL, 22);
    row = demo_layout(view, tkui_row_layout(panel), TKUI_FILL, 34, 0, 12);
    view->choice_radios[0] = demo_choice_radio(view, row, "Group A: first", 101);
    view->choice_radios[1] = demo_choice_radio(view, row, "Group B: first", 202);
    view->choice_radios[2] = demo_choice_radio(view, row, "Group A: second", 101);
    view->choice_radios[3] = demo_choice_radio(view, row, "Group B: second", 202);
    row = demo_layout(view, tkui_row_layout(panel), TKUI_FILL, 68, 0, 12);
    column = demo_layout(view, tkui_column_layout(row), TKUI_FILL, TKUI_FILL, 0, 4);
    demo_label_utf8(view, column, "Another column, same group A", TKUI_FILL, 22);
    view->choice_radios[4] = demo_choice_radio(view, column, "Group A: third", 101);
    column = demo_layout(view, tkui_column_layout(row), TKUI_FILL, TKUI_FILL, 0, 4);
    demo_label_utf8(view, column, "Another column, same group B", TKUI_FILL, 22);
    view->choice_radios[5] = demo_choice_radio(view, column, "Group B: third", 202);
    /* The compact RadioButton uses the same text metrics with large padding. */
    memset(&style, 0, sizeof(style));
    style.override_mask = TKUI_STYLE_FONT_SIZE | TKUI_STYLE_PADDING;
    style.font_size = 18;
    style.padding = 16;
    demo_remember_status(view, tkui_set_style_utf8(view->choice_radios[5], &style));
    tkui_set_checked(view->choice_radios[0], 1);
    tkui_set_checked(view->choice_radios[1], 1);
    view->choice_status =
        demo_appearance_add(view, demo_label_utf8(view, panel, "", TKUI_FILL, 24), DEMO_MUTED);
    demo_choice_refresh(view);

    panel = demo_appearance_add(
        view, demo_layout(view, tkui_column_layout(page), TKUI_FILL, 154, 12, 8), DEMO_PANEL);
    demo_label_utf8(view, panel, "Compact rows: font, padding and custom style", TKUI_FILL, 22);
    row = demo_layout(view, tkui_row_layout(panel), TKUI_FILL, 26, 0, 12);
    demo_label_utf8(view, row, "26 DIP / font 14", 162, TKUI_FILL);
    /* The captions indicate the state of the samples and remain intelligible without the test symbols. */
    widget = demo_choice_checkbox(view, row, "Compact / partial", TKUI_INDETERMINATE, 26);
    memset(&style, 0, sizeof(style));
    style.override_mask = TKUI_STYLE_FONT_SIZE | TKUI_STYLE_PADDING | TKUI_STYLE_RADIUS;
    style.font_size = 14;
    style.padding = 12;
    style.radius = 6;
    demo_remember_status(view, tkui_set_style_utf8(widget, &style));
    row = demo_layout(view, tkui_row_layout(panel), TKUI_FILL, 34, 0, 12);
    demo_label_utf8(view, row, "34 DIP / font 18", 162, TKUI_FILL);
    widget = demo_choice_checkbox(view, row, "Styled / checked", TKUI_CHECKED, 34);
    style.override_mask |= TKUI_STYLE_BACKGROUND | TKUI_STYLE_TEXT | TKUI_STYLE_BORDER;
    style.background = 0xECFDF9;
    style.text = 0x173D36;
    style.border = 0x176B64;
    style.font_size = 18;
    style.padding = 16;
    style.radius = 10;
    demo_remember_status(view, tkui_set_style_utf8(widget, &style));

    view->choice_reset = demo_button_utf8(view, page, "Reset choices", 142);
    demo_remember_status(
        view, tkui_on_event_utf8(view->choice_reset, demo_choice_page_event, view, NULL));

    /* All groups on the page get their own handlers without affecting the review. */
    for (index = 0; index < 6; ++index)
    {
        demo_remember_status(
            view,
            tkui_set_tooltip_utf8(
                view->choice_radios[index],
                "The same positive group number works across layouts in this window."));
    }
}

#endif
