/**
 * @file
 * @brief ToggleSwitch samples with immediate application of the setting in C99.
 */
#ifndef TACTIK_DEMO_TOGGLE_VIEW_H
#define TACTIK_DEMO_TOGGLE_VIEW_H

/**
 * @brief Shows the result of Auto-save without additional confirmation button.
 * @param view Non-null, caller-owned state of the demo window.
 * @return No return value.
 */
static void demo_toggle_refresh(demo_view *view)
{
    char message[128];
    int is_on = tkui_toggle_switch_get_is_on(view->toggle_auto_save);

    demo_remember_status(view,
                         tkui_set_text_utf8(view->toggle_result,
                                            is_on ? "Changes are saved immediately."
                                                  : "Changes stay local until you save."));
    demo_utf8_format(message,
                     sizeof(message) / sizeof(message[0]),
                     "Auto-save: %s   |   User changes: %d",
                     is_on ? "On" : "Off",
                     view->toggle_changes);
    demo_remember_status(view, tkui_set_text_utf8(view->toggle_status, message));
}

/**
 * @brief Apply the setting immediately after a user switch with the mouse or Space.
 * @param event UTF-8 event of the current call; not NULL, belongs to the library and is not saved.
 * @param context Non-null scenario state borrowed for the duration of the call.
 * @return No return value.
 */
static void demo_toggle_page_event(tkui_event_utf8 *event, void *context)
{
    demo_view *view = (demo_view *)context;

    if (event->type == TKUI_CHANGE && event->source == view->toggle_auto_save)
    {
        if (view->toggle_changes < 99999)
        {
            ++view->toggle_changes;
        }
        demo_toggle_refresh(view);
    }
}

/**
 * @brief Configures the UTF-8 caption of the switch and the properties of the corresponding language.
 * @param view Non-null, caller-owned state of the demo window.
 * @param parent Parent container; not NULL, ownership remains with the application.
 * @param header The UTF-8 header to be copied with a null; not NULL, an empty string is allowed.
 * @param is_on A non-zero value specifies the switch's on state.
 * @param on_content Copyable UTF-8 inclusion caption with zero or NULL for default library.
 * @param off_content Copyable UTF-8 disable caption with zero or NULL for default library.
 * @return Borrowed application component; NULL if creation or configuration fails.
 */
static tkui_widget *demo_toggle_create(demo_view *view,
                                       tkui_widget *parent,
                                       const char *header,
                                       int is_on,
                                       const char *on_content,
                                       const char *off_content)
{
    tkui_widget *widget;
    widget = tkui_toggle_switch_utf8(parent, header);
    demo_remember_status(view, tkui_toggle_switch_set_is_on(widget, is_on));
    /* The switch copies the captions of both states. */
    if (on_content)
    {
        demo_remember_status(view, tkui_toggle_switch_set_on_content_utf8(widget, on_content));
    }
    if (off_content)
    {
        demo_remember_status(view, tkui_toggle_switch_set_off_content_utf8(widget, off_content));
    }
    /* The header takes up a separate line; samples without a header have a compact height. */
    return demo_layout(view, widget, TKUI_FILL, header[0] ? 58 : 28, 0, 0);
}

/**
 * @brief Creates a card with the common application colors and caption.
 * @param view Non-null, caller-owned state of the demo window.
 * @param parent Parent container; not NULL, ownership remains with the application.
 * @param title The UTF-8 header to be copied with a null; not NULL.
 * @param height The height in logical units 96 DPI or the special value layout.
 * @return Borrowed application component; NULL if creation or configuration fails.
 */
static tkui_widget *demo_toggle_panel(demo_view *view,
                                      tkui_widget *parent,
                                      const char *title,
                                      int height)
{
    tkui_widget *panel = demo_appearance_add(
        view, demo_layout(view, tkui_column_layout(parent), TKUI_FILL, height, 12, 8), DEMO_PANEL);
    demo_label_utf8(view, panel, title, TKUI_FILL, 22);
    return panel;
}

/**
 * @brief It holds configuration, common states, its captions and compact samples.
 * @param view Non-null, caller-owned state of the demo window.
 * @param page Page script component; not NULL, ownership remains with the application.
 * @return No return value.
 */
static void demo_build_toggle_page(demo_view *view, tkui_widget *page)
{
    tkui_widget *panel;
    tkui_widget *row;
    tkui_widget *samples;
    tkui_widget *widget;
    tkui_style_utf8 style;

    demo_font(
        view,
        demo_label_utf8(view, page, "ToggleSwitch: settings that apply immediately", TKUI_FILL, 28),
        20);
    demo_appearance_add(
        view,
        demo_label_utf8(
            view,
            page,
            "Tab selects a switch; Space or a mouse click changes its state.\n"
            "Use the header to name a setting and On/Off to describe its current state.",
            TKUI_FILL,
            40),
        DEMO_MUTED);

    panel = demo_toggle_panel(view, page, "An immediate setting", 182);
    view->toggle_auto_save = demo_toggle_create(view, panel, "Auto-save", 1, NULL, NULL);
    demo_remember_status(
        view,
        tkui_set_tooltip_utf8(view->toggle_auto_save,
                              "Apply Auto-save immediately. No confirmation is required."));
    view->toggle_result = demo_label_utf8(view, panel, "", TKUI_FILL, 26);
    view->toggle_status =
        demo_appearance_add(view, demo_label_utf8(view, panel, "", TKUI_FILL, 22), DEMO_MUTED);
    demo_remember_status(
        view, tkui_on_event_utf8(view->toggle_auto_save, demo_toggle_page_event, view, NULL));
    demo_toggle_refresh(view);

    row = demo_layout(view, tkui_row_layout(page), TKUI_FILL, 122, 0, 12);
    panel = demo_toggle_panel(view, row, "On and Off", TKUI_FILL);
    samples = demo_layout(view, tkui_row_layout(panel), TKUI_FILL, 58, 0, 12);
    demo_toggle_create(view, samples, "Wi-Fi", 1, NULL, NULL);
    demo_toggle_create(view, samples, "Bluetooth", 0, NULL, NULL);
    panel = demo_toggle_panel(view, row, "Unavailable settings", TKUI_FILL);
    samples = demo_layout(view, tkui_row_layout(panel), TKUI_FILL, 58, 0, 12);
    widget = demo_toggle_create(view, samples, "Disabled / Off", 0, NULL, NULL);
    tkui_set_enabled(widget, 0);
    widget = demo_toggle_create(view, samples, "Disabled / On", 1, NULL, NULL);
    tkui_set_enabled(widget, 0);

    row = demo_layout(view, tkui_row_layout(page), TKUI_FILL, 122, 0, 12);
    panel = demo_toggle_panel(view, row, "Custom status content", TKUI_FILL);
    demo_toggle_create(view, panel, "Night light", 1, "Warm colors", "Natural colors");
    panel = demo_toggle_panel(view, row, "Status content can be hidden", TKUI_FILL);
    demo_toggle_create(view, panel, "Quiet mode", 0, "", "");

    panel = demo_toggle_panel(view, page, "Compact rows: text, padding and custom style", 138);
    row = demo_layout(view, tkui_row_layout(panel), TKUI_FILL, 26, 0, 12);
    demo_label_utf8(view, row, "26 DIP, font 14", 162, TKUI_FILL);
    /* Compact captions describe the state of a switch without test prefixes. */
    widget = demo_toggle_create(view, row, "", 0, "On", "Off");
    demo_layout(view, widget, TKUI_FILL, 26, 0, 0);
    memset(&style, 0, sizeof(style));
    style.override_mask = TKUI_STYLE_FONT_SIZE | TKUI_STYLE_PADDING | TKUI_STYLE_RADIUS;
    style.font_size = 14;
    style.padding = 12;
    style.radius = 6;
    demo_remember_status(view, tkui_set_style_utf8(widget, &style));
    row = demo_layout(view, tkui_row_layout(panel), TKUI_FILL, 34, 0, 12);
    demo_label_utf8(view, row, "34 DIP, font 18", 162, TKUI_FILL);
    widget = demo_toggle_create(view, row, "", 1, "Custom On", "Custom Off");
    demo_layout(view, widget, TKUI_FILL, 34, 0, 0);
    style.override_mask |= TKUI_STYLE_BACKGROUND | TKUI_STYLE_BORDER;
    style.background = 0xECFDF9;
    style.border = 0x176B64;
    style.font_size = 18;
    style.padding = 16;
    style.radius = 10;
    demo_remember_status(view, tkui_set_style_utf8(widget, &style));
}

#endif
