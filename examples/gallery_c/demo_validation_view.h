/**
 * @file
 * @brief Checking input fields and samples of font properties in the C99 gallery.
 */
#ifndef TACTIK_DEMO_VALIDATION_VIEW_H
#define TACTIK_DEMO_VALIDATION_VIEW_H

/**
 * @brief Returns a form rule message for the current text and field value.
 * @param view Demo window state; not NULL, borrowed for the time of call.
 * @param index Field number: 0 – name, 1 – email, 2 – quantity.
 * @return A persistent UTF-8 string with an error or NULL on acceptance; it does not need to be released.
 */
static const char *demo_validation_message(demo_view *view, int index)
{
    char text[4 * 256] = { 0 };
    int character;
    int has_at = 0;
    int has_text = 0;

    if (index == 2)
    {
        double value = tkui_number_box_get_value(view->validation_fields[index]);
        return value > 0.0 ? NULL : "Enter a quantity greater than zero.";
    }

    memset(text, 0, sizeof(text));
    tkui_get_text_utf8(view->validation_fields[index], text, sizeof(text));
    for (character = 0; text[character]; ++character)
    {
        if (text[character] != ' ' && text[character] != '\t')
        {
            has_text = 1;
        }
        if (text[character] == '@' && character > 0 && text[character + 1])
        {
            has_at = 1;
        }
    }
    if (!has_text)
    {
        return index == 0 ? "Enter your name." : "Enter an email address.";
    }
    return index == 1 && !has_at ? "The address must include a name and domain around @." : NULL;
}

/**
 * @brief Displays rule errors, the reason for completion, and the result of the form validation.
 * @param event A modifiable library event; not NULL, available only during call.
 * @param context Demo window state; not NULL, ownership is not passed.
 * @return The value is not returned; the error does not prevent the field from being left.
 */
static void demo_validation_page_event(tkui_event_utf8 *event, void *context)
{
    demo_view *view = (demo_view *)context;
    int index;

    if (event->type == TKUI_VALIDATING)
    {
        for (index = 0; index < 3; ++index)
        {
            if (event->source == view->validation_fields[index])
            {
                const char *message = demo_validation_message(view, index);
                demo_remember_status(view, tkui_set_validation_error_utf8(event->source, message));
                demo_remember_status(
                    view,
                    tkui_set_text_utf8(view->validation_errors[index], message ? message : ""));
                /* An empty message does not leave a decorative error label. */
                tkui_set_visible(view->validation_errors[index], message != NULL);
                event->cancel = message != NULL;
                return;
            }
        }
    }
    else if (event->type == TKUI_EDITING_FINISHED)
    {
        char text[4 * 160] = { 0 };
        if (view->validation_finishes < 99999)
        {
            ++view->validation_finishes;
        }
        demo_utf8_format(text,
                         sizeof(text) / sizeof(text[0]),
                         "Completed edits: %d | Last reason: %s",
                         view->validation_finishes,
                         event->value == TKUI_EDIT_FINISH_ENTER ? "Enter" : "Focus lost");
        demo_remember_status(view, tkui_set_text_utf8(view->validation_status, text));
    }
    else if (event->type == TKUI_CLICK && event->source == view->validation_submit)
    {
        tkui_widget *first_invalid = NULL;
        tkui_status result;
        result = tkui_validate_form(view->validation_form, &first_invalid);
        if (result == TKUI_ERROR_VALIDATION)
        {
            /* Focus shift is the solution of the form itself; the normal loss of focus does not block it. */
            tkui_focus(first_invalid);
            demo_remember_status(
                view,
                tkui_set_text_utf8(view->validation_status,
                                   "Check the highlighted fields before submitting."));
        }
        else
        {
            demo_remember_status(view, result);
            demo_remember_status(view,
                                 tkui_set_text_utf8(view->validation_status,
                                                    result == TKUI_OK
                                                        ? "All fields accepted."
                                                        : "Validation could not run."));
        }
    }
}

/**
 * @brief Apply the confirmed font by checking the logical window after the nested dialog.
 * @param event The current call button event; not NULL, not saved after the handler.
 * @param context Demo window state; not NULL, ownership is not passed.
 * @return The value is not returned; undo retains the properties and drawing of the previous sample.
 */
static void demo_validation_font_dialog_event(tkui_event_utf8 *event, void *context)
{
    demo_view *view = (demo_view *)context;
    tkui_dialog_result result;
    tkui_status status;
    tkui_style_utf8 style;
    char message[4 * 256] = { 0 };

    if (event->type != TKUI_CLICK)
    {
        return;
    }

    result = tkui_font_dialog_show_utf8(view->app, view->window, &view->font_dialog_options);
    status = tkui_app_last_status(view->app);
    demo_remember_status(view, status);
    /* A nested system dialog loop can close the demo window. */
    if (tkui_get_kind((tkui_widget *)view->window) != TKUI_WINDOW)
    {
        return;
    }

    if (result == TKUI_DIALOG_OK)
    {
        memset(&style, 0, sizeof(style));
        style.override_mask = TKUI_STYLE_FONT | TKUI_STYLE_TEXT;
        demo_utf8_copy(style.font_family,
                       sizeof(style.font_family) / sizeof(style.font_family[0]),
                       view->font_dialog_options.font_family);
        style.font_size = view->font_dialog_options.font_size;
        style.font_weight = view->font_dialog_options.font_weight;
        style.font_italic = view->font_dialog_options.font_italic;
        style.font_underline = view->font_dialog_options.font_underline;
        style.font_strikeout = view->font_dialog_options.font_strikeout;
        style.text = view->font_dialog_options.color;
        demo_remember_status(view, tkui_set_style_utf8(view->font_dialog_preview, &style));
        /* The height grows with the font, keeping the upper and lower bounds. */
        demo_layout(view, view->font_dialog_preview, TKUI_FILL, style.font_size * 2 + 24, 0, 0);
        demo_utf8_format(message,
                         sizeof(message) / sizeof(message[0]),
                         "%s / %d DIP / weight %d\n"
                         "Italic: %s | Underline: %s | Strikeout: %s | Color: #%06X",
                         style.font_family,
                         style.font_size,
                         style.font_weight,
                         style.font_italic ? "yes" : "no",
                         style.font_underline ? "yes" : "no",
                         style.font_strikeout ? "yes" : "no",
                         (unsigned)style.text);
        demo_remember_status(view, tkui_set_text_utf8(view->font_dialog_details, message));
        demo_remember_status(view,
                             tkui_set_text_utf8(view->font_dialog_status,
                                                "Font dialog: OK. Accepted settings applied."));
    }
    else if (result == TKUI_DIALOG_CANCEL)
    {
        demo_remember_status(
            view,
            tkui_set_text_utf8(view->font_dialog_status,
                               "Font dialog: Cancel. Previous font and preview preserved."));
    }
    else
    {
        demo_utf8_format(message,
                         sizeof(message) / sizeof(message[0]),
                         "Font dialog: error %d. Previous font preserved.",
                         (int)status);
        demo_remember_status(view, tkui_set_text_utf8(view->font_dialog_status, message));
    }
}

/**
 * @brief Creates an example of a font selection. Undoing preserves the previous layout.
 * @param view Demo window state; not NULL, borrowed for the time of call.
 * @param page A page container; not NULL, belongs to the application.
 * @return No value is returned; a panel with the button, properties and sample text is created.
 */
static void demo_build_font_dialog(demo_view *view, tkui_widget *page)
{
    tkui_theme_utf8 theme = tkui_app_theme_utf8(view->app);
    tkui_widget *panel = demo_appearance_add(
        view, demo_layout(view, tkui_column_layout(page), TKUI_FILL, TKUI_AUTO, 12, 6), DEMO_PANEL);
    tkui_widget *row;

    demo_label_utf8(
        view, panel, "System font dialog: family, size, style and color", TKUI_FILL, 22);
    row = demo_layout(view, tkui_row_layout(panel), TKUI_FILL, 38, 0, 8);
    view->font_dialog_button = demo_button_utf8(view, row, "Choose font", 154);
    demo_remember_status(
        view,
        tkui_on_event_utf8(
            view->font_dialog_button, demo_validation_font_dialog_event, view, NULL));
    view->font_dialog_options.color = theme.text;
    view->font_dialog_details = demo_label_utf8(
        view, panel, "Choose a font to see its accepted properties.", TKUI_FILL, 48);
    /* Until the first choice, the clear pattern inherits the font and color of the current theme. */
    view->font_dialog_preview =
        demo_label_utf8(view, panel, "Typography: Project settings", TKUI_FILL, 60);
    view->font_dialog_status = demo_appearance_add(
        view,
        demo_label_utf8(view,
                        panel,
                        "Cancel keeps the previous settings and the preview unchanged.",
                        TKUI_FILL,
                        24),
        DEMO_MUTED);
}

/**
 * @brief Apply font properties to the sample using common metrics and rendering.
 * @param view Demo window state; not NULL, borrowed for the time of call.
 * @param parent Sample container; not NULL, belongs to the application.
 * @param text Copyable UTF-8 caption with null completion; not NULL.
 * @param weight Thickness from 1 to 1000; 400 is normal, 700 is semi-bold.
 * @param italic A non-zero value includes italics.
 * @param underline A non-zero value includes underline.
 * @param strikeout A non-zero value includes underline.
 * @return Borrowed application sample; NULL if creation fails.
 */
static tkui_widget *demo_validation_font(demo_view *view,
                                         tkui_widget *parent,
                                         const char *text,
                                         int weight,
                                         int italic,
                                         int underline,
                                         int strikeout)
{
    /* Badge uses a common single-line path with vertical indentation adaptation. */
    tkui_widget *widget = demo_layout(view, tkui_badge_utf8(parent, text), TKUI_FILL, 30, 0, 0);
    tkui_style_utf8 style;
    memset(&style, 0, sizeof(style));
    style.override_mask = TKUI_STYLE_FONT | TKUI_STYLE_PADDING;
    demo_utf8_copy(
        style.font_family, sizeof(style.font_family) / sizeof(style.font_family[0]), "Georgia");
    style.font_size = 18;
    style.font_weight = weight;
    style.font_italic = italic;
    style.font_underline = underline;
    style.font_strikeout = strikeout;
    /* Large padding should not cut out the protruding elements in a compact pattern. */
    style.padding = 14;
    demo_remember_status(view, tkui_set_style_utf8(widget, &style));
    return widget;
}

/**
 * @brief Creates a form with built-in and custom rules and font samples.
 * @param view Demo window state; not NULL, borrowed for the time of call.
 * @param page A page container; not NULL, belongs to the application.
 * @return No value is returned; child components of the page are created.
 */
static void demo_build_validation_page(demo_view *view, tkui_widget *page)
{
    static const char *captions[3] = { "Name (required)",
                                       "Email (editable ComboBox)",
                                       "Quantity (greater than zero)" };
    tkui_widget *panel;
    tkui_widget *row;
    tkui_widget *widget;
    tkui_text_validation_rules rules;
    int index;

    demo_font(
        view,
        demo_label_utf8(view, page, "Validation, editing completion and fonts", TKUI_FILL, 28),
        20);
    demo_appearance_add(
        view,
        demo_label_utf8(view,
                        page,
                        "Enter checks the field. Leaving a changed field checks it once.\n"
                        "Submit checks the whole form and focuses the first rejected field.",
                        TKUI_FILL,
                        40),
        DEMO_MUTED);

    demo_build_font_dialog(view, page);

    panel = demo_appearance_add(
        view, demo_layout(view, tkui_column_layout(page), TKUI_FILL, 346, 12, 4), DEMO_PANEL);
    view->validation_form = panel;
    for (index = 0; index < 3; ++index)
    {
        demo_label_utf8(view, panel, captions[index], TKUI_FILL, 22);
        if (index == 0)
        {
            widget = tkui_edit_line_utf8(panel, "");
            demo_remember_status(view, tkui_edit_line_set_placeholder_utf8(widget, "Your name"));
            demo_remember_status(view, tkui_edit_line_set_max_length(widget, 96));
            /* The built-in length counts Unicode characters; the handler adds the space rule. */
            tkui_text_validation_rules_init(&rules);
            rules.required = 1;
            rules.maximum_length = 96;
            demo_remember_status(view, tkui_set_text_validation_rules(widget, &rules));
        }
        else if (index == 1)
        {
            widget = tkui_combo_box(panel);
            demo_remember_status(view, tkui_combo_box_set_editable(widget, 1));
            demo_remember_status(view,
                                 tkui_combo_box_add_item_utf8(widget, "reader@example.com", NULL));
            demo_remember_status(view,
                                 tkui_combo_box_set_placeholder_utf8(widget, "name@example.com"));
        }
        else
        {
            widget = tkui_number_box(panel, 1.0);
            demo_remember_status(view, tkui_number_box_set_range(widget, 0.0, 999.0));
        }
        view->validation_fields[index] = demo_layout(view, widget, TKUI_FILL, 36, 0, 0);
        demo_remember_status(view,
                             tkui_on_event_utf8(widget, demo_validation_page_event, view, NULL));
        /* A single-line plaque preserves the full height of the letters with a compact error string. */
        view->validation_errors[index] = demo_appearance_add(
            view, demo_layout(view, tkui_badge_utf8(panel, ""), TKUI_FILL, 22, 0, 0), DEMO_ERROR);
        demo_remember_status(view,
                             tkui_set_text_align(view->validation_errors[index], TKUI_TEXT_LEFT));
        tkui_set_visible(view->validation_errors[index], 0);
    }
    /* The standard 38 DIP button fits fully in the action bar. */
    row = demo_layout(view, tkui_row_layout(panel), TKUI_FILL, 40, 0, 0);
    view->validation_submit = demo_button_utf8(view, row, "Submit form", 152);
    demo_remember_status(
        view, tkui_on_event_utf8(view->validation_submit, demo_validation_page_event, view, NULL));
    view->validation_status = demo_appearance_add(
        view,
        demo_label_utf8(
            view, page, "Completed edits: 0 | Fill in the required fields.", TKUI_FILL, 26),
        DEMO_MUTED);

    panel = demo_appearance_add(
        view, demo_layout(view, tkui_column_layout(page), TKUI_FILL, 234, 12, 6), DEMO_PANEL);
    demo_label_utf8(
        view, panel, "Georgia / 18 DIP / compact rows with 14 DIP padding", TKUI_FILL, 22);
    /* Word Typography preserves the prominent elements in the understandable captions of the drawings. */
    demo_validation_font(view, panel, "Regular: Typography", 400, 0, 0, 0);
    demo_validation_font(view, panel, "Bold: Typography", 700, 0, 0, 0);
    demo_validation_font(view, panel, "Italic: Typography", 400, 1, 0, 0);
    demo_validation_font(view, panel, "Underline: Typography", 400, 0, 1, 0);
    widget = demo_validation_font(view, panel, "Strikeout (disabled): Typography", 400, 0, 0, 1);
    tkui_set_enabled(widget, 0);
}

#endif
