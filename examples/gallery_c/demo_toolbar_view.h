/**
 * @file
 * @brief Command bar with overflow menu in C99 gallery.
 */
#ifndef TACTIK_DEMO_TOOLBAR_VIEW_H
#define TACTIK_DEMO_TOOLBAR_VIEW_H

/** @brief Positions of commands in the main panel; the array does not include separators. */
enum demo_toolbar_command
{
    DEMO_TOOLBAR_NEW,
    DEMO_TOOLBAR_OPEN,
    DEMO_TOOLBAR_SAVE,
    DEMO_TOOLBAR_UNDO,
    DEMO_TOOLBAR_GRID,
    DEMO_TOOLBAR_VIEW,
    DEMO_TOOLBAR_EXPORT,
    DEMO_TOOLBAR_MORE,
    DEMO_TOOLBAR_COMMAND_COUNT
};

/**
 * @brief Updates the menu counters without changing the user command states.
 * @param view Window state; not NULL, lives longer than all page handlers.
 * @return No value is returned; the page caption is updated.
 */
static void demo_toolbar_refresh(demo_view *view)
{
    char text[4 * 192] = { 0 };

    demo_utf8_format(
        text,
        sizeof(text) / sizeof(text[0]),
        "Toolbar state: grid=%s | compact grid=%s | main overflow=%d | compact overflow=%d",
        tkui_get_checked(view->toolbar_commands[DEMO_TOOLBAR_GRID]) ? "On" : "Off",
        tkui_get_checked(view->toolbar_compact_grid) ? "On" : "Off",
        tkui_tool_bar_get_overflow_count(view->toolbar_main),
        tkui_tool_bar_get_overflow_count(view->toolbar_compact));
    demo_remember_status(view, tkui_set_text_utf8(view->toolbar_state, text));
}

/**
 * @brief Handles common commands, menu selection, and panel resizing.
 * @param event The current call event; not NULL, borrowed only for the call time.
 * @param context Window state; not NULL, ownership is not passed to the handler.
 * @return No value is returned; the action is reflected in the page status.
 */
static void demo_toolbar_page_event(tkui_event_utf8 *event, void *context)
{
    demo_view *view = (demo_view *)context;
    char text[4 * 192] = { 0 };
    char caption[4 * 96] = { 0 };
    const char *command;

    if (event->type == TKUI_CHANGE && event->source == view->toolbar_enabled)
    {
        tkui_set_enabled(view->toolbar_main, event->value);
        tkui_set_enabled(view->toolbar_compact, event->value);
        return;
    }
    if (event->type == TKUI_CHANGE && event->source == view->toolbar_narrow)
    {
        tkui_layout layout = tkui_get_layout(view->toolbar_main);
        layout.width = event->value ? 280 : TKUI_FILL;
        demo_remember_status(view, tkui_set_layout(view->toolbar_main, &layout));
        demo_toolbar_refresh(view);
        return;
    }
    if (event->type == TKUI_CLICK && event->source == view->toolbar_reset)
    {
        tkui_set_checked(view->toolbar_commands[DEMO_TOOLBAR_GRID], 0);
        tkui_set_checked(view->toolbar_compact_grid, 1);
        demo_remember_status(view, tkui_set_text_utf8(view->toolbar_status, "Toolbar: ready."));
        demo_toolbar_refresh(view);
        return;
    }
    if (event->type == TKUI_CLICK && event->source == view->toolbar_read)
    {
        demo_toolbar_refresh(view);
        return;
    }
    if (event->type == TKUI_MENU)
    {
        /* The hidden command preserves the source and index of its own menu. */
        command = (const char *)tkui_button_get_command_data(event->source, event->value);
        if (command)
        {
            demo_utf8_format(text, sizeof(text) / sizeof(text[0]), "Toolbar menu: %s.", command);
            demo_remember_status(view, tkui_set_text_utf8(view->toolbar_status, text));
        }
        return;
    }
    if (event->type == TKUI_CHANGE)
    {
        demo_toolbar_refresh(view);
        return;
    }
    if (event->type != TKUI_CLICK)
    {
        return;
    }

    tkui_get_text_utf8(event->source, caption, sizeof(caption) / sizeof(caption[0]));
    if (event->source == view->toolbar_commands[DEMO_TOOLBAR_UNDO])
    {
        demo_utf8_copy(caption, sizeof(caption) / sizeof(caption[0]), "Undo action");
    }
    demo_utf8_format(text, sizeof(text) / sizeof(text[0]), "Toolbar command: %s.", caption);
    demo_remember_status(view, tkui_set_text_utf8(view->toolbar_status, text));
    demo_toolbar_refresh(view);
}

/**
 * @brief Creates a panel through the public factory of the corresponding demo language.
 * @param view Window state; not NULL, not taking ownership.
 * @param parent The parent of the panel; not NULL, belongs to the window.
 * @param name Panel name UTF-8; not NULL, copied by the library.
 * @param width The width in DIP or TKUI_FILL; the value must be positive or special.
 * @param height Height in DIP; positive value.
 * @return Borrowing window pane; NULL on creation error.
 */
static tkui_widget *demo_toolbar_create(
    demo_view *view, tkui_widget *parent, const char *name, int width, int height)
{
    tkui_widget *bar;
    bar = tkui_tool_bar(parent);
    demo_layout(view, bar, width, height, 4, 2);
    demo_remember_status(view, tkui_set_text_utf8(bar, name));
    return bar;
}

/**
 * @brief Adds a decorative delimiter via the API of the appropriate language.
 * @param view Window state; not NULL, not taking ownership.
 * @param bar Command bar; not NULL, belongs to the window.
 * @return No value returned; the separator belongs to the panel.
 */
static void demo_toolbar_separator(demo_view *view, tkui_widget *bar)
{
    if (!tkui_tool_bar_add_separator(bar))
    {
        demo_remember_status(view, tkui_app_last_status(view->app));
    }
}

/**
 * @brief Creates a command of the desired type, preserving the normal button API events.
 * @param view Window state; not NULL, lives longer than the command handler.
 * @param bar Parent panel; not NULL, owns the created component.
 * @param kind Button type: ordinary, switch, drop-down or composite.
 * @param text UTF-8 caption; not NULL, copied by the library.
 * @param width Positive width in DIP.
 * @return Borrowed window button; NULL if creation or configuration error.
 */
static tkui_widget *demo_toolbar_button(
    demo_view *view, tkui_widget *bar, tkui_widget_kind kind, const char *text, int width)
{
    tkui_widget *button;
    switch (kind)
    {
        case TKUI_TOGGLE_BUTTON:
            button = tkui_toggle_button_utf8(bar, text);
            break;
        case TKUI_DROP_DOWN_BUTTON:
            button = tkui_drop_down_button_utf8(bar, text);
            break;
        case TKUI_SPLIT_BUTTON:
            button = tkui_split_button_utf8(bar, text);
            break;
        default:
            button = tkui_button_utf8(bar, text);
            break;
    }

    demo_layout(view, button, width, 34, 0, 0);
    demo_remember_status(view, tkui_button_set_variant(button, TKUI_BUTTON_SUBTLE));
    demo_remember_status(view, tkui_on_event_utf8(button, demo_toolbar_page_event, view, NULL));
    return button;
}

/**
 * @brief Creates a work panel, compact menu, and font and disable samples.
 * @param view Non-null, caller-owned state of the demo window.
 * @param page Page container; not NULL, belongs to the window.
 * @return No value is returned; configuration errors are retained in the window state.
 */
static void demo_build_toolbar_page(demo_view *view, tkui_widget *page)
{
    static const char *const view_commands[] = { "Details", "Large icons", "Compact list" };
    static const char *const export_commands[] = { "Export PDF", "Export CSV" };
    tkui_widget *panel;
    tkui_widget *row;
    tkui_widget *bar;
    tkui_widget *button;
    tkui_style_utf8 style;

    demo_font(
        view,
        demo_label_utf8(view, page, "Toolbar: commands that fit your workspace", TKUI_FILL, 28),
        22);
    demo_appearance_add(
        view,
        demo_label_utf8(
            view,
            page,
            "Keep everyday actions close to your content. Resize the bar to move commands "
            "into its menu.\n"
            "Buttons, toggles and their menus keep the same state and events in either place.",
            TKUI_FILL,
            44),
        DEMO_MUTED);

    panel = demo_button_panel(view, page, "Workspace commands · responsive overflow", 112);
    view->toolbar_main = demo_toolbar_create(view, panel, "Workspace toolbar", TKUI_FILL, 44);
    bar = view->toolbar_main;
    view->toolbar_commands[DEMO_TOOLBAR_NEW] =
        demo_toolbar_button(view, bar, TKUI_BUTTON, "New file", 94);
    button = view->toolbar_commands[DEMO_TOOLBAR_NEW];
    demo_remember_status(view,
                         tkui_button_load_memory(button, demo_picture_bytes, demo_picture_size));
    demo_remember_status(view, tkui_button_set_image_extent(button, 18, 12));
    view->toolbar_commands[DEMO_TOOLBAR_OPEN] =
        demo_toolbar_button(view, bar, TKUI_BUTTON, "Open file", 90);
    view->toolbar_commands[DEMO_TOOLBAR_SAVE] =
        demo_toolbar_button(view, bar, TKUI_BUTTON, "Save file", 88);
    demo_toolbar_separator(view, bar);
    view->toolbar_commands[DEMO_TOOLBAR_UNDO] = demo_toolbar_button(view, bar, TKUI_BUTTON, "", 38);
    button = view->toolbar_commands[DEMO_TOOLBAR_UNDO];
    demo_remember_status(view,
                         tkui_button_load_memory(button, demo_picture_bytes, demo_picture_size));
    demo_remember_status(view, tkui_button_set_image_extent(button, 18, 12));
    demo_remember_status(view, tkui_set_tooltip_utf8(button, "Undo the last action"));
    view->toolbar_commands[DEMO_TOOLBAR_GRID] =
        demo_toolbar_button(view, bar, TKUI_TOGGLE_BUTTON, "Grid", 64);
    demo_toolbar_separator(view, bar);
    view->toolbar_commands[DEMO_TOOLBAR_VIEW] =
        demo_toolbar_button(view, bar, TKUI_DROP_DOWN_BUTTON, "View", 86);
    demo_button_menu_items(view, view->toolbar_commands[DEMO_TOOLBAR_VIEW], view_commands, 3);
    view->toolbar_commands[DEMO_TOOLBAR_EXPORT] =
        demo_toolbar_button(view, bar, TKUI_SPLIT_BUTTON, "Export", 102);
    demo_button_menu_items(view, view->toolbar_commands[DEMO_TOOLBAR_EXPORT], export_commands, 2);
    view->toolbar_commands[DEMO_TOOLBAR_MORE] =
        demo_toolbar_button(view, bar, TKUI_BUTTON, "Toolbar settings", 130);
    demo_remember_status(view,
                         tkui_tool_bar_set_item_overflow(view->toolbar_commands[DEMO_TOOLBAR_NEW],
                                                         TKUI_TOOL_BAR_OVERFLOW_NEVER));
    demo_remember_status(view,
                         tkui_tool_bar_set_item_overflow(view->toolbar_commands[DEMO_TOOLBAR_MORE],
                                                         TKUI_TOOL_BAR_OVERFLOW_ALWAYS));

    panel = demo_button_panel(view, page, "Compact toolbar · commands in the overflow menu", 112);
    view->toolbar_compact = demo_toolbar_create(view, panel, "Compact toolbar", 280, 44);
    bar = view->toolbar_compact;
    demo_toolbar_button(view, bar, TKUI_BUTTON, "Compact new", 104);
    demo_toolbar_button(view, bar, TKUI_BUTTON, "Compact open", 108);
    demo_toolbar_separator(view, bar);
    button = demo_toolbar_button(view, bar, TKUI_TOGGLE_BUTTON, "Compact grid", 108);
    view->toolbar_compact_grid = button;
    tkui_set_checked(button, 1);
    button = demo_toolbar_button(view, bar, TKUI_DROP_DOWN_BUTTON, "Compact view", 118);
    demo_button_menu_items(view, button, view_commands, 3);
    button = demo_toolbar_button(view, bar, TKUI_SPLIT_BUTTON, "Compact export", 132);
    demo_button_menu_items(view, button, export_commands, 2);

    panel = demo_button_panel(view, page, "Compact text · custom style · disabled commands", 122);
    row = demo_layout(view, tkui_row_layout(panel), TKUI_FILL, 54, 0, 16);
    bar = demo_toolbar_create(view, row, "Styled toolbar", 300, 44);
    /* A short command remains readable with large font and large padding. */
    button = demo_toolbar_button(view, bar, TKUI_BUTTON, "Quick action", 156);
    demo_layout(view, button, 156, 26, 0, 0);
    memset(&style, 0, sizeof(style));
    style.override_mask =
        TKUI_STYLE_FONT_FAMILY | TKUI_STYLE_FONT_SIZE | TKUI_STYLE_PADDING | TKUI_STYLE_RADIUS;
    demo_utf8_copy(
        style.font_family, sizeof(style.font_family) / sizeof(style.font_family[0]), "Georgia");
    style.font_size = 19;
    style.padding = 18;
    style.radius = 7;
    demo_remember_status(view, tkui_set_style_utf8(button, &style));
    button = demo_toolbar_button(view, bar, TKUI_BUTTON, "Unavailable", 116);
    tkui_set_enabled(button, 0);
    bar = demo_toolbar_create(view, row, "Disabled toolbar", 260, 44);
    demo_toolbar_button(view, bar, TKUI_BUTTON, "Disabled new", 110);
    demo_toolbar_button(view, bar, TKUI_TOGGLE_BUTTON, "Disabled grid", 114);
    tkui_set_enabled(bar, 0);

    row = demo_layout(view, tkui_row_layout(page), TKUI_FILL, 34, 0, 12);
    view->toolbar_narrow =
        demo_layout(view, tkui_checkbox_utf8(row, "Narrow workspace toolbar"), 224, 34, 0, 0);
    view->toolbar_enabled =
        demo_layout(view, tkui_checkbox_utf8(row, "Toolbar commands enabled"), TKUI_FILL, 34, 0, 0);
    tkui_set_checked(view->toolbar_enabled, 1);
    row = demo_layout(view, tkui_row_layout(page), TKUI_FILL, 34, 0, 12);
    view->toolbar_reset = demo_layout(view, tkui_button_utf8(row, "Reset toolbar"), 140, 34, 0, 0);
    view->toolbar_read =
        demo_layout(view, tkui_button_utf8(row, "Read toolbar state"), 170, 34, 0, 0);
    view->toolbar_status = demo_label_utf8(view, page, "Toolbar: ready.", TKUI_FILL, 26);
    view->toolbar_state =
        demo_label_utf8(view, page, "Toolbar state: waiting for layout.", TKUI_FILL, 26);
    demo_appearance_add(
        view,
        demo_label_utf8(
            view,
            page,
            "Tab enters the toolbar. Left / Right and Home / End move between commands.\n"
            "Enter / Space activates a command. Down opens its menu; Escape closes it.",
            TKUI_FILL,
            44),
        DEMO_MUTED);
    demo_remember_status(
        view, tkui_on_event_utf8(view->toolbar_narrow, demo_toolbar_page_event, view, NULL));
    demo_remember_status(
        view, tkui_on_event_utf8(view->toolbar_enabled, demo_toolbar_page_event, view, NULL));
    demo_remember_status(
        view, tkui_on_event_utf8(view->toolbar_reset, demo_toolbar_page_event, view, NULL));
    demo_remember_status(
        view, tkui_on_event_utf8(view->toolbar_read, demo_toolbar_page_event, view, NULL));
}

#endif
