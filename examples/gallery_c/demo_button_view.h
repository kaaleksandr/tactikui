/**
 * @file
 * @brief Interactive page of the button family in the C99 gallery.
 */
#ifndef TACTIK_DEMO_BUTTON_VIEW_H
#define TACTIK_DEMO_BUTTON_VIEW_H

/** @brief The button sample indexes used by the page event handler. */
enum demo_button_sample
{
    DEMO_BUTTON_PRIMARY,
    DEMO_BUTTON_SECONDARY,
    DEMO_BUTTON_SUBTLE,
    DEMO_BUTTON_RELEASE,
    DEMO_BUTTON_PRESS,
    DEMO_BUTTON_HOVER,
    DEMO_BUTTON_INCREASE,
    DEMO_BUTTON_DECREASE,
    DEMO_BUTTON_LINK,
    DEMO_BUTTON_DROPDOWN,
    DEMO_BUTTON_SPLIT,
    DEMO_BUTTON_TOGGLE_SPLIT,
    DEMO_BUTTON_TOGGLE,
    DEMO_BUTTON_THREE_STATE,
    DEMO_BUTTON_COMPACT,
    DEMO_BUTTON_DISABLED
};

/**
 * @brief Displays the stored state of the common and composite switches.
 * @param view Non-null, caller-owned state of the demo window.
 * @return No return value.
 */
static void demo_button_toggle_refresh(demo_view *view)
{
    static const char *const states[] = { "Off", "On", "Mixed" };
    static const char *const list_styles[] = { "Bullets", "Numbers", "Letters" };
    char text[4 * 192] = { 0 };

    demo_utf8_format(
        text,
        sizeof(text) / sizeof(text[0]),
        "Toggle: %s  |  Three-state: %s  |  List: %s (%s)",
        tkui_get_checked(view->button_samples[DEMO_BUTTON_TOGGLE]) ? "On" : "Off",
        states[tkui_toggle_button_get_state(view->button_samples[DEMO_BUTTON_THREE_STATE])],
        tkui_get_checked(view->button_samples[DEMO_BUTTON_TOGGLE_SPLIT]) ? "On" : "Off",
        list_styles[view->button_list_style]);
    demo_remember_status(view, tkui_set_text_utf8(view->button_toggle_status, text));
}

/**
 * @brief Handles repeats, menus, and switches, keeping their states on the page.
 * @param event The current call event; non-NULL, library-specific, not saved.
 * @param context Non-null scenario state borrowed for the duration of the call.
 * @return No return value.
 */
static void demo_button_page_event(tkui_event_utf8 *event, void *context)
{
    demo_view *view = (demo_view *)context;
    char text[4 * 192] = { 0 };
    const char *item;
    int index;

    if (event->type == TKUI_MENU)
    {
        /* Button menu uses the command index in value; this is a different contract than MenuFlyout. */
        item = (const char *)tkui_button_get_command_data(event->source, event->value);
        if (!item)
        {
            return;
        }
        if (event->source == view->button_samples[DEMO_BUTTON_DROPDOWN])
        {
            demo_remember_status(
                view, tkui_set_text_align(view->button_alignment, (tkui_text_align)event->value));
            demo_utf8_format(text,
                             sizeof(text) / sizeof(text[0]),
                             "DropDownButton: alignment changed to %s.",
                             item);
        }
        else if (event->source == view->button_samples[DEMO_BUTTON_SPLIT])
        {
            view->button_format = event->value;
            demo_utf8_format(text, sizeof(text) / sizeof(text[0]), "Export %s", item);
            demo_remember_status(view, tkui_set_text_utf8(event->source, text));
            demo_utf8_format(text,
                             sizeof(text) / sizeof(text[0]),
                             "SplitButton: export %s requested (demo only).",
                             item);
        }
        else if (event->source == view->button_samples[DEMO_BUTTON_TOGGLE_SPLIT])
        {
            view->button_list_style = event->value;
            demo_utf8_format(text, sizeof(text) / sizeof(text[0]), "List: %s", item);
            demo_remember_status(view, tkui_set_text_utf8(event->source, text));
            demo_button_toggle_refresh(view);
            demo_utf8_format(text,
                             sizeof(text) / sizeof(text[0]),
                             "ToggleSplitButton: %s selected; the On/Off state is preserved.",
                             item);
        }
        else
        {
            return;
        }
        demo_remember_status(view, tkui_set_text_utf8(view->button_status, text));
        return;
    }
    if (event->type == TKUI_CHANGE)
    {
        demo_button_toggle_refresh(view);
        demo_remember_status(
            view,
            tkui_set_text_utf8(view->button_status,
                               "TKUI_CHANGE: the saved toggle state changed immediately."));
        return;
    }
    if (event->type != TKUI_CLICK)
    {
        return;
    }
    if (event->source == view->button_samples[DEMO_BUTTON_INCREASE] ||
        event->source == view->button_samples[DEMO_BUTTON_DECREASE])
    {
        view->button_counter +=
            event->source == view->button_samples[DEMO_BUTTON_INCREASE] ? 1 : -1;
        if (view->button_counter > 99999)
        {
            view->button_counter = 99999;
        }
        else if (view->button_counter < -99999)
        {
            view->button_counter = -99999;
        }
        demo_utf8_format(text, sizeof(text) / sizeof(text[0]), "Counter: %d", view->button_counter);
        demo_remember_status(view, tkui_set_text_utf8(view->button_repeat_value, text));
        demo_remember_status(
            view,
            tkui_set_text_utf8(view->button_status,
                               "RepeatButton: hold the mouse button or Space to keep counting."));
    }
    else if (event->source == view->button_samples[DEMO_BUTTON_LINK])
    {
        demo_remember_status(
            view, tkui_tab_view_set_current_index(view->pages_parent, DEMO_CALENDAR_PAGE));
        demo_remember_status(
            view,
            tkui_set_text_utf8(view->status_label, "HyperlinkButton opened the Calendar page."));
    }
    else if (event->source == view->button_samples[DEMO_BUTTON_SPLIT])
    {
        item = (const char *)tkui_button_get_command_data(event->source, view->button_format);
        demo_utf8_format(text,
                         sizeof(text) / sizeof(text[0]),
                         "SplitButton: export %s requested (demo only).",
                         item);
        demo_remember_status(view, tkui_set_text_utf8(view->button_status, text));
    }
    else
    {
        for (index = DEMO_BUTTON_PRIMARY; index <= DEMO_BUTTON_HOVER; ++index)
        {
            if (event->source == view->button_samples[index])
            {
                tkui_get_text_utf8(event->source, text, sizeof(text) / sizeof(text[0]));
                demo_remember_status(view, tkui_set_text_utf8(view->button_status, text));
                return;
            }
        }
    }
}

/**
 * @brief Creates a sample button with its own image via the common UTF-8 factory.
 * @param view Non-null, caller-owned state of the demo window.
 * @param parent Parent container; not NULL, ownership remains with the application.
 * @param kind One of seven button types; defines the factory and pattern behavior.
 * @param text Input text; non-NULL, string with null ending, ownership not passed.
 * @param index The index of the item to be checked or added, starting from zero.
 * @return Borrowed application component; NULL if creation or configuration fails.
 */
static tkui_widget *demo_button_sample_create(
    demo_view *view, tkui_widget *parent, tkui_widget_kind kind, const char *text, int index)
{
    tkui_widget *button;
    switch (kind)
    {
        case TKUI_REPEAT_BUTTON:
            button = tkui_repeat_button_utf8(parent, text);
            break;
        case TKUI_HYPERLINK_BUTTON:
            button = tkui_hyperlink_button_utf8(parent, text);
            break;
        case TKUI_DROP_DOWN_BUTTON:
            button = tkui_drop_down_button_utf8(parent, text);
            break;
        case TKUI_SPLIT_BUTTON:
            button = tkui_split_button_utf8(parent, text);
            break;
        case TKUI_TOGGLE_SPLIT_BUTTON:
            button = tkui_toggle_split_button_utf8(parent, text);
            break;
        case TKUI_TOGGLE_BUTTON:
            button = tkui_toggle_button_utf8(parent, text);
            break;
        default:
            button = tkui_button_utf8(parent, text);
            break;
    }

    /* Vertical positions require space for full font and separate drawing area. */
    view->button_samples[index] =
        demo_layout(view, button, TKUI_FILL, index <= DEMO_BUTTON_HOVER ? 52 : 36, 0, 0);
    /* Each type of button uses a common decoder and owns the read pixels. */
    demo_remember_status(view,
                         tkui_button_load_memory(button, demo_picture_bytes, demo_picture_size));
    demo_remember_status(view, tkui_button_set_image_extent(button, 18, 12));
    demo_remember_status(view, tkui_button_set_image_gap(button, 4));
    if (index >= DEMO_BUTTON_SECONDARY && index <= DEMO_BUTTON_RELEASE)
    {
        demo_remember_status(
            view, tkui_button_set_image_placement(button, (tkui_button_image_placement)index));
        if (index >= DEMO_BUTTON_SUBTLE)
        {
            demo_remember_status(view, tkui_button_set_image_extent(button, 12, 8));
            demo_remember_status(view, tkui_button_set_image_gap(button, 0));
        }
    }
    demo_remember_status(view, tkui_on_event_utf8(button, demo_button_page_event, view, NULL));
    return button;
}

/**
 * @brief Adds signed commands and static data to the button menu.
 * @param view Non-null, caller-owned state of the demo window.
 * @param button The button script component; not NULL, ownership remains with the application.
 * @param items An array of UTF-8 captions from count elements; not NULL, strings are borrowed.
 * @param count The number of elements in the array.
 * @return No return value.
 */
static void demo_button_menu_items(demo_view *view,
                                   tkui_widget *button,
                                   const char *const *items,
                                   int count)
{
    int index;

    for (index = 0; index < count; ++index)
    {
        if (tkui_button_add_command_utf8(button, items[index], (void *)items[index]) < 0)
        {
            demo_remember_status(view, tkui_app_last_status(view->app));
        }
    }
}

/**
 * @brief Creates a page tab with a general layout and caption.
 * @param view Non-null, caller-owned state of the demo window.
 * @param parent Parent container; not NULL, ownership remains with the application.
 * @param title Component header; non-NULL, null-ending string, ownership is not passed.
 * @param height The height in logical units 96 DPI or the special value layout.
 * @return Borrowed application component; NULL if creation or configuration fails.
 */
static tkui_widget *demo_button_panel(demo_view *view,
                                      tkui_widget *parent,
                                      const char *title,
                                      int height)
{
    tkui_widget *panel = demo_appearance_add(
        view, demo_layout(view, tkui_column_layout(parent), TKUI_FILL, height, 12, 6), DEMO_PANEL);
    demo_label_utf8(view, panel, title, TKUI_FILL, 20);
    return panel;
}

/**
 * @brief Shows seven types of buttons, four image positions and a highlightable caption.
 * @param view Non-null, caller-owned state of the demo window.
 * @param page Page script component; not NULL, ownership remains with the application.
 * @return No return value.
 */
static void demo_build_button_page(demo_view *view, tkui_widget *page)
{
    static const char *const variants[] = { "Primary", "Secondary", "Subtle" };
    static const char *const modes[] = { "Release", "Press", "Hover" };
    static const char *const alignment[] = { "Left", "Center", "Right" };
    static const char *const formats[] = { "PDF", "CSV", "JSON" };
    static const char *const list_styles[] = { "Bullets", "Numbers", "Letters" };
    tkui_widget *row, *panel, *buttons, *button;
    tkui_style_utf8 style;
    int index;

    demo_font(
        view,
        demo_label_utf8(view, page, "Buttons: actions, menus and saved states", TKUI_FILL, 28),
        18);
    demo_appearance_add(
        view,
        demo_label_utf8(
            view,
            page,
            "Explore all seven button types. Tab selects a control; Space and Enter invoke it.\n"
            "Images: left / right / top / bottom. Select the alignment label and press Ctrl+C.",
            TKUI_FILL,
            40),
        DEMO_MUTED);

    row = demo_layout(view, tkui_row_layout(page), TKUI_FILL, 116, 0, 12);
    panel = demo_button_panel(view, row, "Button variants", TKUI_FILL);
    buttons = demo_layout(view, tkui_row_layout(panel), TKUI_FILL, 52, 0, 8);
    for (index = 0; index < 3; ++index)
    {
        button = demo_button_sample_create(view, buttons, TKUI_BUTTON, variants[index], index);
        demo_remember_status(view, tkui_button_set_variant(button, (tkui_button_variant)index));
    }
    panel = demo_button_panel(view, row, "ClickMode: when the action runs", TKUI_FILL);
    buttons = demo_layout(view, tkui_row_layout(panel), TKUI_FILL, 52, 0, 8);
    for (index = 0; index < 3; ++index)
    {
        button = demo_button_sample_create(
            view, buttons, TKUI_BUTTON, modes[index], DEMO_BUTTON_RELEASE + index);
        demo_remember_status(view, tkui_button_set_variant(button, TKUI_BUTTON_SECONDARY));
        demo_remember_status(view, tkui_button_set_click_mode(button, (tkui_click_mode)index));
    }

    row = demo_layout(view, tkui_row_layout(page), TKUI_FILL, 122, 0, 12);
    panel = demo_button_panel(view, row, "RepeatButton: delay 500 ms, interval 100 ms", TKUI_FILL);
    buttons = demo_layout(view, tkui_row_layout(panel), TKUI_FILL, 36, 0, 8);
    demo_button_sample_create(
        view, buttons, TKUI_REPEAT_BUTTON, "Increase +", DEMO_BUTTON_INCREASE);
    demo_button_sample_create(
        view, buttons, TKUI_REPEAT_BUTTON, "Decrease −", DEMO_BUTTON_DECREASE);
    for (index = DEMO_BUTTON_INCREASE; index <= DEMO_BUTTON_DECREASE; ++index)
    {
        demo_remember_status(
            view, tkui_repeat_button_set_initial_delay_ms(view->button_samples[index], 500));
        demo_remember_status(view,
                             tkui_repeat_button_set_interval_ms(view->button_samples[index], 100));
    }
    view->button_repeat_value = demo_label_utf8(view, panel, "Counter: 0", TKUI_FILL, 20);
    panel = demo_button_panel(view, row, "HyperlinkButton: navigate to a page", TKUI_FILL);
    demo_button_sample_create(
        view, panel, TKUI_HYPERLINK_BUTTON, "Open Calendar", DEMO_BUTTON_LINK);
    demo_appearance_add(
        view,
        demo_label_utf8(
            view, panel, "The application chooses the navigation target.", TKUI_FILL, 20),
        DEMO_MUTED);

    row = demo_layout(view, tkui_row_layout(page), TKUI_FILL, 128, 0, 12);
    panel = demo_button_panel(view, row, "DropDownButton", TKUI_FILL);
    button = demo_button_sample_create(
        view, panel, TKUI_DROP_DOWN_BUTTON, "Alignment", DEMO_BUTTON_DROPDOWN);
    demo_button_menu_items(view, button, alignment, 3);
    demo_remember_status(view, tkui_button_set_variant(button, TKUI_BUTTON_SECONDARY));
    /* The first word of the clear caption is highlighted for example copying text. */
    view->button_alignment = demo_label_utf8(view, panel, "Try text alignment", TKUI_FILL, 24);
    demo_remember_status(view, tkui_label_set_selectable(view->button_alignment, 1));
    demo_remember_status(view, tkui_label_set_selection(view->button_alignment, 0, 3));
    panel = demo_button_panel(view, row, "SplitButton", TKUI_FILL);
    button =
        demo_button_sample_create(view, panel, TKUI_SPLIT_BUTTON, "Export PDF", DEMO_BUTTON_SPLIT);
    demo_remember_status(view, tkui_button_set_variant(button, TKUI_BUTTON_PRIMARY));
    demo_button_menu_items(view, button, formats, 3);
    demo_appearance_add(
        view,
        demo_label_utf8(view, panel, "Main action + independent menu", TKUI_FILL, 24),
        DEMO_MUTED);
    panel = demo_button_panel(view, row, "ToggleSplitButton", TKUI_FILL);
    button = demo_button_sample_create(
        view, panel, TKUI_TOGGLE_SPLIT_BUTTON, "List: Bullets", DEMO_BUTTON_TOGGLE_SPLIT);
    demo_button_menu_items(view, button, list_styles, 3);
    demo_remember_status(view, tkui_button_set_variant(button, TKUI_BUTTON_SECONDARY));
    demo_appearance_add(
        view,
        demo_label_utf8(view, panel, "Menu selection preserves On/Off", TKUI_FILL, 24),
        DEMO_MUTED);

    panel = demo_button_panel(view, page, "ToggleButton: two or three saved states", 122);
    buttons = demo_layout(view, tkui_row_layout(panel), TKUI_FILL, 36, 0, 8);
    button = demo_button_sample_create(
        view, buttons, TKUI_TOGGLE_BUTTON, "Two states", DEMO_BUTTON_TOGGLE);
    demo_remember_status(view, tkui_button_set_variant(button, TKUI_BUTTON_SECONDARY));
    button = demo_button_sample_create(
        view, buttons, TKUI_TOGGLE_BUTTON, "Three states", DEMO_BUTTON_THREE_STATE);
    demo_remember_status(view, tkui_button_set_variant(button, TKUI_BUTTON_SECONDARY));
    demo_remember_status(view, tkui_toggle_button_set_three_state(button, 1));
    demo_remember_status(view, tkui_toggle_button_set_state(button, TKUI_INDETERMINATE));
    view->button_toggle_status = demo_label_utf8(view, panel, "", TKUI_FILL, 24);
    demo_button_toggle_refresh(view);

    row = demo_appearance_add(
        view, demo_layout(view, tkui_row_layout(page), TKUI_FILL, 60, 12, 12), DEMO_PANEL);
    demo_label_utf8(view, row, "Compact custom style", 164, TKUI_FILL);
    /* A plain caption preserves the prominent elements of letters in a compact pattern. */
    button =
        demo_button_sample_create(view, row, TKUI_BUTTON, "Apply changes", DEMO_BUTTON_COMPACT);
    demo_layout(view, button, TKUI_FILL, 28, 0, 0);
    memset(&style, 0, sizeof(style));
    style.override_mask = TKUI_STYLE_FONT_SIZE | TKUI_STYLE_PADDING | TKUI_STYLE_RADIUS;
    style.font_size = 14;
    style.padding = 12;
    style.radius = 6;
    demo_remember_status(view, tkui_set_style_utf8(button, &style));
    demo_remember_status(view, tkui_button_set_variant(button, TKUI_BUTTON_SECONDARY));
    button = demo_button_sample_create(
        view, row, TKUI_TOGGLE_BUTTON, "Disabled / On", DEMO_BUTTON_DISABLED);
    tkui_set_checked(button, 1);
    tkui_set_enabled(button, 0);
    view->button_status = demo_appearance_add(
        view,
        demo_label_utf8(view,
                        page,
                        "Choose a button, hold a RepeatButton or select a menu command.",
                        TKUI_FILL,
                        28),
        DEMO_MUTED);
}

#endif
