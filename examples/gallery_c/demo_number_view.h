/**
 * @file
 * @brief Common UTF-8 NumberBox samples: fractions, expressions, steps, and states.
 */
#ifndef TACTIK_DEMO_NUMBER_VIEW_H
#define TACTIK_DEMO_NUMBER_VIEW_H

/**
 * @brief Displays the UTF-8 value confirmed by text and the number of user changes.
 * @param view Non-null, caller-owned state of the demo window.
 * @param source The event or data source; not NULL, ownership remains with the application.
 * @return No return value.
 */
static void demo_number_refresh_status(demo_view *view, tkui_widget *source)
{
    char value_text[96];
    char message[192];
    double value = tkui_number_box_get_value(source);

    /* NaN indicates no number; the check works without the CRT function isnan. */
    if (value != value)
    {
        demo_utf8_copy(value_text, sizeof(value_text) / sizeof(value_text[0]), "(empty)");
    }
    else
    {
        size_t required = tkui_get_text_utf8(source, value_text, sizeof(value_text));
        if (!required || required > sizeof(value_text))
        {
            tkui_status status = tkui_app_last_status(view->app);
            /* Getter keeps a short buffer; do not pass uninitialized bytes to formatter. */
            demo_utf8_copy(value_text, sizeof(value_text), "(unavailable)");
            demo_remember_status(view, status == TKUI_OK ? TKUI_ERROR_FORMAT : status);
        }
    }
    demo_utf8_format(message,
                     sizeof(message) / sizeof(message[0]),
                     "Last committed: %s   |   User changes: %d   |   Setters are silent.",
                     value_text,
                     view->number_changes);
    demo_remember_status(view, tkui_set_text_utf8(view->number_status, message));
}

/**
 * @brief Reads double through getter: integer event.value does not contain a number.
 * @param event UTF-8 event of the current call; not NULL, belongs to the library and is not saved.
 * @param context Non-null scenario state borrowed for the duration of the call.
 * @return No return value.
 */
static void demo_number_page_event(tkui_event_utf8 *event, void *context)
{
    demo_view *view = (demo_view *)context;

    if (event->type == TKUI_CHANGE)
    {
        if (view->number_changes < 99999)
        {
            ++view->number_changes;
        }
        demo_number_refresh_status(view, event->source);
    }
}

/**
 * @brief Creates a numeric array via the API of the current demo language.
 * @param view Non-null, caller-owned state of the demo window.
 * @param parent Parent container; not NULL, ownership remains with the application.
 * @param index The index of the item to be checked or added, starting from zero.
 * @param value The value used by the operation or action of the component being tested.
 * @param placement The position of the number or division buttons according to the type of parameter.
 * @return Borrowed application component; NULL if creation or configuration fails.
 */
static tkui_widget *demo_number_create(demo_view *view,
                                       tkui_widget *parent,
                                       int index,
                                       double value,
                                       tkui_number_spin_button_placement placement)
{
    tkui_widget *widget;
    widget = tkui_number_box(parent, value);
    demo_remember_status(view, tkui_number_box_set_range(widget, -100.0, 100.0));
    demo_remember_status(view, tkui_number_box_set_small_change(widget, 0.25));
    demo_remember_status(view, tkui_number_box_set_large_change(widget, 5.0));
    demo_remember_status(view, tkui_number_box_set_spin_button_placement(widget, placement));
    view->number_samples[index] = demo_layout(view, widget, TKUI_FILL, 36, 0, 0);
    demo_remember_status(view, tkui_on_event_utf8(widget, demo_number_page_event, view, NULL));
    return widget;
}

/**
 * @brief Creates a signed card for one number field mode.
 * @param view Non-null, caller-owned state of the demo window.
 * @param parent Parent container; not NULL, ownership remains with the application.
 * @param title The UTF-8 header to be copied with a null; not NULL.
 * @param description Copyable UTF-8 explanation with zero; not NULL.
 * @return Borrowed application component; NULL if creation or configuration fails.
 */
static tkui_widget *demo_number_panel(demo_view *view,
                                      tkui_widget *parent,
                                      const char *title,
                                      const char *description)
{
    tkui_widget *panel = demo_appearance_add(
        view,
        demo_layout(view, tkui_column_layout(parent), TKUI_FILL, TKUI_FILL, 12, 7),
        DEMO_PANEL);

    demo_label_utf8(view, panel, title, TKUI_FILL, 22);
    demo_appearance_add(view, demo_label_utf8(view, panel, description, TKUI_FILL, 20), DEMO_MUTED);
    return panel;
}

/**
 * @brief Places input methods, buttons, blank fields, and unavailable states.
 * @param view Non-null, caller-owned state of the demo window.
 * @param page Page script component; not NULL, ownership remains with the application.
 * @return No return value.
 */
static void demo_build_number_page(demo_view *view, tkui_widget *page)
{
    tkui_widget *row;
    tkui_widget *panel;
    tkui_widget *widget;
    tkui_style_utf8 style;

    demo_font(
        view,
        demo_label_utf8(view, page, "NumberBox: numbers, expressions and steps", TKUI_FILL, 28),
        22);
    demo_appearance_add(
        view,
        demo_label_utf8(view,
                        page,
                        "Enter or leave the field to commit. Up/Down use the small "
                        "step; PageUp/PageDown use the large step.\n"
                        "Mouse wheel changes a focused field. Invalid input restores "
                        "the last value unless validation is disabled.",
                        TKUI_FILL,
                        42),
        DEMO_MUTED);

    row = demo_layout(view, tkui_row_layout(page), TKUI_FILL, 126, 0, 12);
    panel = demo_number_panel(
        view, row, "Decimal value with inline buttons", "Range -100..100; steps 0.25 and 5");
    widget = demo_number_create(view, panel, 0, 12.5, TKUI_NUMBER_SPIN_INLINE);
    demo_remember_status(view, tkui_set_text_align(widget, TKUI_TEXT_RIGHT));
    panel = demo_number_panel(
        view, row, "Arithmetic expressions", "Try (10 + 2) * 3 or 2^3, then Enter");
    widget = demo_number_create(view, panel, 1, 36.0, TKUI_NUMBER_SPIN_INLINE);
    demo_remember_status(view, tkui_number_box_set_accepts_expression(widget, 1));

    row = demo_layout(view, tkui_row_layout(page), TKUI_FILL, 126, 0, 12);
    panel = demo_number_panel(
        view, row, "Hidden buttons", "Keyboard and focused mouse wheel remain available");
    demo_number_create(view, panel, 2, -8.25, TKUI_NUMBER_SPIN_HIDDEN);
    panel = demo_number_panel(
        view, row, "Compact buttons", "Click the right button to open the step flyout");
    demo_number_create(view, panel, 3, 64.0, TKUI_NUMBER_SPIN_COMPACT);

    row = demo_layout(view, tkui_row_layout(page), TKUI_FILL, 126, 0, 12);
    panel = demo_number_panel(view,
                              row,
                              "Empty value and compact text",
                              "26 DIP, font 18, padding 12; no clipped glyphs");
    widget = demo_number_create(view, panel, 4, 0.0, TKUI_NUMBER_SPIN_HIDDEN);
    /* The tooltip describes the expected value. */
    demo_remember_status(view, tkui_number_box_clear(widget));
    demo_remember_status(view, tkui_number_box_set_placeholder_utf8(widget, "Enter an amount"));
    demo_layout(view, widget, TKUI_FILL, 26, 0, 0);
    memset(&style, 0, sizeof(style));
    style.override_mask = TKUI_STYLE_FONT_SIZE | TKUI_STYLE_PADDING | TKUI_STYLE_RADIUS;
    style.font_size = 18;
    style.padding = 12;
    style.radius = 6;
    demo_remember_status(view, tkui_set_style_utf8(widget, &style));
    panel = demo_number_panel(view, row, "Read only", "Text can be selected and copied");
    widget = demo_number_create(view, panel, 5, 42.5, TKUI_NUMBER_SPIN_INLINE);
    demo_remember_status(view, tkui_number_box_set_read_only(widget, 1));

    row = demo_layout(view, tkui_row_layout(page), TKUI_FILL, 126, 0, 12);
    panel = demo_number_panel(view, row, "Disabled", "The value and buttons cannot be changed");
    widget = demo_number_create(view, panel, 6, 7.75, TKUI_NUMBER_SPIN_COMPACT);
    tkui_set_enabled(widget, 0);
    panel = demo_number_panel(view,
                              row,
                              "Validation disabled and custom style",
                              "Invalid text stays; finite values may exceed the range");
    widget = demo_number_create(view, panel, 7, 10.0, TKUI_NUMBER_SPIN_INLINE);
    demo_remember_status(
        view, tkui_number_box_set_validation_mode(widget, TKUI_NUMBER_VALIDATION_DISABLED));
    memset(&style, 0, sizeof(style));
    style.override_mask = TKUI_STYLE_BACKGROUND | TKUI_STYLE_TEXT | TKUI_STYLE_BORDER |
                          TKUI_STYLE_PADDING | TKUI_STYLE_RADIUS;
    style.background = 0xECFDF9;
    style.text = 0x134E4A;
    style.border = 0x176B64;
    style.padding = 8;
    style.radius = 10;
    demo_remember_status(view, tkui_set_style_utf8(widget, &style));

    view->number_status =
        demo_appearance_add(view, demo_label_utf8(view, page, "", TKUI_FILL, 28), DEMO_MUTED);
    demo_number_refresh_status(view, view->number_samples[0]);
}

#endif
