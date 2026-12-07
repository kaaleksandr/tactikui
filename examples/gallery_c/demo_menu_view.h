/** @file @brief Menu bar, menu buttons and context commands on C99. */
#ifndef TACTIK_DEMO_MENU_VIEW_H
#define TACTIK_DEMO_MENU_VIEW_H

/**
 * @brief Executes input field commands and displays the selected command of any menu.
 * @param event The current call event; non-NULL, library-specific, not saved.
 * @param context Non-null scenario state borrowed for the duration of the call.
 * @return No return value.
 */
static void demo_menu_page_event(tkui_event_utf8 *event, void *context)
{
    demo_view *view = (demo_view *)context;
    char message[4 * 256] = { 0 };
    tkui_menu_item_snapshot_utf8 snapshot;
    memset(&snapshot, 0, sizeof(snapshot));
    if (event->type != TKUI_MENU)
    {
        return;
    }
    switch (event->value)
    {
        case 201:
            demo_remember_status(view, tkui_edit_line_cut(view->menu_input));
            break;
        case 202:
            demo_remember_status(view, tkui_edit_line_copy(view->menu_input));
            break;
        case 203:
            demo_remember_status(view, tkui_edit_line_paste(view->menu_input));
            break;
        case 204:
            demo_remember_status(view, tkui_edit_line_select_all(view->menu_input));
            break;
        default:
            break;
    }
    /* value — the application command, index — the constant ID of the item, not its position in the menu. */
    demo_remember_status(view, tkui_menu_get_item_utf8(event->source, event->index, &snapshot));
    demo_utf8_format(message,
                     sizeof(message) / sizeof(message[0]),
                     "Menu: %s (command %d)%s",
                     event->text ? event->text : "",
                     event->value,
                     snapshot.item.kind == TKUI_MENU_CHECK || snapshot.item.kind == TKUI_MENU_RADIO
                         ? (snapshot.item.checked ? " - selected" : " - cleared")
                         : "");
    /* The snapshot has copies of the strings; the command data remains borrowed. */
    tkui_menu_item_snapshot_clear_utf8(&snapshot);
    demo_remember_status(view, tkui_set_text_utf8(view->menu_status, message));
}

/**
 * @brief Creates a menu through the language interface of the specific demo.
 * @param view Non-null, caller-owned state of the demo window.
 * @param parent Parent container; not NULL, ownership remains with the application.
 * @param bar A non-zero value creates a menu bar instead of a pop-up menu.
 * @return Borrowed application component; NULL if creation or configuration fails.
 */
static tkui_widget *demo_menu_create(demo_view *view, tkui_widget *parent, int bar)
{
    tkui_widget *widget;
    widget = bar ? tkui_menu_bar(parent) : tkui_menu(parent);
    demo_remember_status(view, tkui_on_event_utf8(widget, demo_menu_page_event, view, NULL));
    return widget;
}

/**
 * @brief Adds a copy string entry and saves the corresponding API error.
 * @param view Non-null, caller-owned state of the demo window.
 * @param menu A menu script component; not NULL, ownership remains with the application.
 * @param parent The index of the parent node; -1 means the root of the model.
 * @param item Description of the menu item to be added; the strings are copied to the API when added.
 * @return The index of the added item or a negative value in case of an API error.
 */
static int demo_menu_add(demo_view *view, tkui_widget *menu, int parent, tkui_menu_item_utf8 item)
{
    int index;
    index = tkui_menu_add_item_utf8(menu, parent, &item);
    if (index < 0)
    {
        demo_remember_status(view, tkui_app_last_status(view->app));
    }
    return index;
}

/**
 * @brief Prepares an available command with an optional key caption.
 * @param text Input text; non-NULL, string with null ending, ownership not passed.
 * @param command The identifier of a menu command or native dialog.
 * @param shortcut The caption of the key combination; not NULL, string with null ending,
 *     ownership not passed.
 * @return Description of a menu command with borrowed caption and combination strings.
 */
static tkui_menu_item_utf8 demo_menu_command(const char *text, int command, const char *shortcut)
{
    tkui_menu_item_utf8 item = tkui_menu_item_default_utf8();
    item.text = text;
    item.command_id = command;
    item.shortcut_text = shortcut;
    return item;
}

/**
 * @brief Adds a submenu and returns its persistent identifier.
 * @param view Non-null, caller-owned state of the demo window.
 * @param menu A menu script component; not NULL, ownership remains with the application.
 * @param parent The index of the parent node; -1 means the root of the model.
 * @param text Input text; non-NULL, string with null ending, ownership not passed.
 * @return The index of the added submenu or a negative value in case of API error.
 */
static int demo_menu_submenu(demo_view *view, tkui_widget *menu, int parent, const char *text)
{
    tkui_menu_item_utf8 item = tkui_menu_item_default_utf8();
    item.kind = TKUI_MENU_SUBMENU;
    item.text = text;
    return demo_menu_add(view, menu, parent, item);
}

/**
 * @brief Adds a separator for command groups.
 * @param view Non-null, caller-owned state of the demo window.
 * @param menu A menu script component; not NULL, ownership remains with the application.
 * @param parent The index of the parent node; -1 means the root of the model.
 * @return No return value.
 */
static void demo_menu_separator(demo_view *view, tkui_widget *menu, int parent)
{
    tkui_menu_item_utf8 item = tkui_menu_item_default_utf8();
    item.kind = TKUI_MENU_SEPARATOR;
    demo_menu_add(view, menu, parent, item);
}

/**
 * @brief Fills the File menu with icons, shortcuts, a submenu, and an unavailable command.
 * @param view Non-null, caller-owned state of the demo window.
 * @param menu A menu script component; not NULL, ownership remains with the application.
 * @param parent The index of the parent node; -1 means the root of the model.
 * @return No return value.
 */
static void demo_menu_file_items(demo_view *view, tkui_widget *menu, int parent)
{
    /* shortcut_text draws a tooltip; the actual demonstration actions come through TKUI_MENU. */
    tkui_menu_item_utf8 item = demo_menu_command("New document", 101, "Ctrl+N");
    int recent;
    item.icon_text = "+";
    demo_menu_add(view, menu, parent, item);
    item = demo_menu_command("Open document", 102, "Ctrl+O");
    item.icon_text = "↗";
    demo_menu_add(view, menu, parent, item);
    recent = demo_menu_submenu(view, menu, parent, "Recent documents");
    demo_menu_add(view, menu, recent, demo_menu_command("Project notes", 103, ""));
    demo_menu_add(view, menu, recent, demo_menu_command("Design review", 104, ""));
    demo_menu_separator(view, menu, parent);
    item = demo_menu_command("Save (unavailable)", 105, "Ctrl+S");
    item.enabled = 0;
    demo_menu_add(view, menu, parent, item);
}

/**
 * @brief Adds real commands to the native input field.
 * @param view Non-null, caller-owned state of the demo window.
 * @param menu A menu script component; not NULL, ownership remains with the application.
 * @param parent The index of the parent node; -1 means the root of the model.
 * @return No return value.
 */
static void demo_menu_edit_items(demo_view *view, tkui_widget *menu, int parent)
{
    demo_menu_add(view, menu, parent, demo_menu_command("Cut", 201, "Ctrl+X"));
    demo_menu_add(view, menu, parent, demo_menu_command("Copy", 202, "Ctrl+C"));
    demo_menu_add(view, menu, parent, demo_menu_command("Paste", 203, "Ctrl+V"));
    demo_menu_separator(view, menu, parent);
    demo_menu_add(view, menu, parent, demo_menu_command("Select all", 204, "Ctrl+A"));
}

/**
 * @brief Adds an independent check box and a group of mutually exclusive options.
 * @param view Non-null, caller-owned state of the demo window.
 * @param menu A menu script component; not NULL, ownership remains with the application.
 * @param parent The index of the parent node; -1 means the root of the model.
 * @return No return value.
 */
static void demo_menu_view_items(demo_view *view, tkui_widget *menu, int parent)
{
    tkui_menu_item_utf8 item = demo_menu_command("Show details", 301, "");
    item.kind = TKUI_MENU_CHECK;
    item.checked = 1;
    demo_menu_add(view, menu, parent, item);
    demo_menu_separator(view, menu, parent);
    item = demo_menu_command("Compact", 302, "");
    item.kind = TKUI_MENU_RADIO;
    item.radio_group = 1;
    item.checked = 1;
    demo_menu_add(view, menu, parent, item);
    item.text = "Comfortable";
    item.command_id = 303;
    item.checked = 0;
    demo_menu_add(view, menu, parent, item);
}

/**
 * @brief Contains a menu bar, a button, and two context command invocation areas.
 * @param view Non-null, caller-owned state of the demo window.
 * @param page Page script component; not NULL, ownership remains with the application.
 * @return No return value.
 */
static void demo_build_menu_page(demo_view *view, tkui_widget *page)
{
    tkui_widget *panel;
    tkui_widget *row;
    tkui_widget *disabled;
    tkui_style_utf8 style;
    int file;
    int edit;
    int options;
    demo_font(view,
              demo_label_utf8(view, page, "Menus: commands and context actions", TKUI_FILL, 28),
              22);
    demo_appearance_add(
        view,
        demo_label_utf8(view,
                        page,
                        "Open File, Edit or View. Use arrow keys, Enter and Escape.\n"
                        "Right-click a target, or focus the text field and press Shift+F10 / Menu.",
                        TKUI_FILL,
                        46),
        DEMO_MUTED);

    view->menu_bar = demo_layout(view, demo_menu_create(view, page, 1), TKUI_FILL, 36, 0, 0);
    file = demo_menu_submenu(view, view->menu_bar, -1, "File");
    edit = demo_menu_submenu(view, view->menu_bar, -1, "Edit");
    options = demo_menu_submenu(view, view->menu_bar, -1, "View");
    demo_menu_file_items(view, view->menu_bar, file);
    demo_menu_edit_items(view, view->menu_bar, edit);
    demo_menu_view_items(view, view->menu_bar, options);

    panel = demo_appearance_add(
        view, demo_layout(view, tkui_column_layout(page), TKUI_FILL, 130, 14, 10), DEMO_PANEL);
    demo_label_utf8(view, panel, "A menu attached to a button", TKUI_FILL, 24);
    row = demo_layout(view, tkui_row_layout(panel), TKUI_FILL, 38, 0, 10);
    view->menu_button = demo_button_utf8(view, row, "Show menu", 150);
    disabled = demo_button_utf8(view, row, "Unavailable", 150);
    tkui_set_enabled(disabled, 0);
    view->menu_file = demo_menu_create(view, page, 0);
    demo_menu_file_items(view, view->menu_file, -1);
    memset(&style, 0, sizeof(style));
    style.override_mask = TKUI_STYLE_FONT_SIZE | TKUI_STYLE_PADDING | TKUI_STYLE_RADIUS;
    style.font_size = 15;
    style.padding = 8;
    style.radius = 8;
    demo_remember_status(view, tkui_set_style_utf8(view->menu_file, &style));

    panel = demo_appearance_add(
        view, demo_layout(view, tkui_column_layout(page), TKUI_FILL, 204, 14, 10), DEMO_PANEL);
    demo_label_utf8(view, panel, "Context menus on a component and a native edit", TKUI_FILL, 24);
    view->menu_target = demo_appearance_add(
        view,
        demo_label_utf8(view, panel, "Right-click here for contextual commands", TKUI_FILL, 60),
        DEMO_RAISED_PANEL);
    view->menu_input =
        demo_layout(view,
                    tkui_edit_line_utf8(panel, "Select text and open the context menu"),
                    TKUI_FILL,
                    36,
                    0,
                    0);
    demo_label_utf8(
        view, panel, "Cut, Copy, Paste and Select all act on this field.", TKUI_FILL, 22);
    view->menu_context = demo_menu_create(view, page, 0);
    demo_menu_edit_items(view, view->menu_context, -1);
    options = demo_menu_submenu(view, view->menu_context, -1, "Options");
    demo_menu_view_items(view, view->menu_context, options);
    demo_remember_status(view, tkui_button_set_menu(view->menu_button, view->menu_file));
    demo_remember_status(view, tkui_set_context_menu(view->menu_target, view->menu_context));
    demo_remember_status(view, tkui_set_context_menu(view->menu_input, view->menu_context));
    view->menu_status = demo_appearance_add(
        view, demo_label_utf8(view, page, "Menu: choose a command", TKUI_FILL, 28), DEMO_MUTED);
    demo_appearance_add(
        view,
        demo_label_utf8(
            view,
            page,
            "Shortcut labels describe commands; application shortcuts are registered "
            "separately.\nCheck items toggle, and radio items select one option in their group.",
            TKUI_FILL,
            46),
        DEMO_MUTED);
}

#endif
