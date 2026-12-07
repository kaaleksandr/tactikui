/**
 * @file
 * @brief Optional date and time fields in the C99 gallery. The capacity of local strings is
 * measured in bytes with a margin for UTF-8.
 */
#ifndef TACTIK_DEMO_DATE_TIME_VIEW_H
#define TACTIK_DEMO_DATE_TIME_VIEW_H

/**
 * @brief Displays field values independently of the localized display.
 * @param view Non-null, caller-owned state of the demo window.
 * @param action The name of the executed action; non-NULL, null-completed string, ownership is
 *     not passed.
 * @return No return value.
 */
static void demo_date_time_refresh(demo_view *view, const char *action)
{
    tkui_date date;
    tkui_time time;
    char dates[2][4 * 32] = { { 0 } };
    char time_text[4 * 32] = { 0 };
    char text[4 * 256] = { 0 };
    int has_value;
    int index;

    for (index = 0; index < 2; ++index)
    {
        has_value = 0;
        demo_remember_status(
            view, tkui_date_picker_get_date(view->date_time_pickers[index], &date, &has_value));
        /* A null structure does not indicate an empty date: the existence of a value is reported by has_value. */
        if (has_value)
        {
            demo_utf8_format(dates[index],
                             sizeof(dates[index]) / sizeof(dates[index][0]),
                             "%04d-%02d-%02d",
                             date.year,
                             date.month,
                             date.day);
        }
        else
        {
            demo_utf8_copy(
                dates[index], sizeof(dates[index]) / sizeof(dates[index][0]), "not selected");
        }
    }
    has_value = 0;
    demo_remember_status(view,
                         tkui_time_picker_get_time(view->date_time_pickers[2], &time, &has_value));
    if (has_value)
    {
        demo_utf8_format(time_text,
                         sizeof(time_text) / sizeof(time_text[0]),
                         "%02d:%02d",
                         time.hour,
                         time.minute);
    }
    else
    {
        demo_utf8_copy(time_text, sizeof(time_text) / sizeof(time_text[0]), "not selected");
    }
    demo_utf8_format(text,
                     sizeof(text) / sizeof(text[0]),
                     "%s | CalendarDatePicker: %s\nDatePicker: %s | TimePicker: %s\n"
                     "Values contain no UTC offset or time zone.",
                     action,
                     dates[0],
                     dates[1],
                     time_text);
    demo_remember_status(view, tkui_set_text_utf8(view->date_time_status, text));
}

/**
 * @brief Apply the same inclusion borders to both date fields.
 * @param view Non-null, caller-owned state of the demo window.
 * @return No return value.
 */
static void demo_date_time_range(demo_view *view)
{
    tkui_date today = demo_calendar_today();
    tkui_date minimum = { today.year, 1, 1 };
    tkui_date maximum = { today.year, 12, 31 };
    int limited = tkui_get_checked(view->date_time_options[0]);
    int index;

    for (index = 0; index < 2; ++index)
    {
        demo_remember_status(view,
                             tkui_date_picker_set_range(view->date_time_pickers[index],
                                                        limited ? &minimum : NULL,
                                                        limited ? &maximum : NULL));
    }
}

/**
 * @brief Handles selection, clearing, and changing settings without losing the empty value.
 * @param event The current call event; non-NULL, library-specific, not saved.
 * @param context Non-null scenario state borrowed for the duration of the call.
 * @return No return value.
 */
static void demo_date_time_event(tkui_event_utf8 *event, void *context)
{
    static const int increments[] = { 1, 5, 15, 30 };
    static const int fields[] = { TKUI_DATE_FIELD_ALL,
                                  TKUI_DATE_FIELD_MONTH | TKUI_DATE_FIELD_YEAR,
                                  TKUI_DATE_FIELD_YEAR };
    demo_view *view = (demo_view *)context;
    tkui_date today;
    tkui_time time = { 9, 30 };
    const char *locale;
    int index;
    int selection;

    for (index = 0; index < 3; ++index)
    {
        if (event->source == view->date_time_pickers[index] &&
            (event->type == TKUI_CHANGE || event->type == TKUI_ACTIVATE))
        {
            demo_date_time_refresh(view, event->type == TKUI_ACTIVATE ? "Confirmed" : "Changed");
            return;
        }
    }
    if (event->type == TKUI_CLICK)
    {
        if (event->source == view->date_time_clear)
        {
            demo_remember_status(view, tkui_date_picker_set_date(view->date_time_pickers[0], NULL));
            demo_remember_status(view, tkui_date_picker_set_date(view->date_time_pickers[1], NULL));
            demo_remember_status(view, tkui_time_picker_set_time(view->date_time_pickers[2], NULL));
            demo_date_time_refresh(view, "Cleared");
        }
        else if (event->source == view->date_time_today)
        {
            today = demo_calendar_today();
            for (index = 0; index < 2; ++index)
            {
                demo_remember_status(
                    view, tkui_date_picker_set_date(view->date_time_pickers[index], &today));
            }
            demo_remember_status(view,
                                 tkui_time_picker_set_time(view->date_time_pickers[2], &time));
            demo_date_time_refresh(view, "Set in code");
        }
        else if (event->source == view->date_time_open)
        {
            demo_remember_status(view, tkui_picker_set_open(view->date_time_pickers[0], 1));
        }
        return;
    }
    if (event->type != TKUI_CHANGE)
    {
        return;
    }
    if (event->source == view->date_time_options[0])
    {
        demo_date_time_range(view);
    }
    else if (event->source == view->date_time_options[1])
    {
        demo_remember_status(view,
                             tkui_time_picker_set_clock_format(view->date_time_pickers[2],
                                                               event->value ? TKUI_CLOCK_24_HOUR
                                                                            : TKUI_CLOCK_12_HOUR));
    }
    else if (event->source == view->date_time_options[2])
    {
        for (index = 0; index < 3; ++index)
        {
            tkui_set_enabled(view->date_time_pickers[index], event->value);
        }
        tkui_set_enabled(view->date_time_open, event->value);
    }
    else if (event->source == view->date_time_locale)
    {
        selection = tkui_combo_box_get_current_index(view->date_time_locale);
        locale = selection == 0 ? NULL : (selection == 1 ? "en-US" : "ru-RU");
        for (index = 0; index < 2; ++index)
        {
            demo_remember_status(
                view, tkui_date_picker_set_locale_utf8(view->date_time_pickers[index], locale));
        }
    }
    else if (event->source == view->date_time_fields)
    {
        /* The visible fields change the view, not make the date a separate type of year. */
        selection = tkui_combo_box_get_current_index(view->date_time_fields);
        if (selection >= 0 && selection < 3)
        {
            demo_remember_status(
                view, tkui_date_picker_set_fields(view->date_time_pickers[1], fields[selection]));
        }
    }
    else if (event->source == view->date_time_minutes)
    {
        selection = tkui_combo_box_get_current_index(view->date_time_minutes);
        if (selection >= 0 && selection < 4)
        {
            demo_remember_status(view,
                                 tkui_time_picker_set_minute_increment(view->date_time_pickers[2],
                                                                       increments[selection]));
        }
    }
    demo_date_time_refresh(view, "Settings updated");
}

/**
 * @brief Creates three different selection methods and their configured disabled samples.
 * @param view Non-null, caller-owned state of the demo window.
 * @param page Page script component; not NULL, ownership remains with the application.
 * @return No return value.
 */
static void demo_build_date_time_page(demo_view *view, tkui_widget *page)
{
    static const char *names[] = { "CalendarDatePicker", "DatePicker", "TimePicker" };
    static const char *descriptions[] = {
        "Appointment date with a calendar\nfor weekday and month context.",
        "A known date: choose day, month\nand year independently.",
        "An appointment time, with a\n12-hour or 24-hour clock."
    };
    static const char *placeholders[] = { "Choose appointment date",
                                          "Choose a known date",
                                          "Choose appointment time" };
    static const char *options[] = { "Current year only", "24-hour clock", "Enabled" };
    static const char *locales[] = { "System", "English (US)", "Russian" };
    static const char *fields[] = { "Day, month, year", "Month and year", "Year only" };
    static const char *minutes[] = { "1 minute", "5 minutes", "15 minutes", "30 minutes" };
    tkui_date today = demo_calendar_today();
    tkui_time time = { 9, 30 };
    tkui_widget *row;
    tkui_widget *card;
    tkui_widget *field;
    tkui_style_utf8 style;
    int index;

    demo_font(
        view, demo_label_utf8(view, page, "Dates and times for an appointment", TKUI_FILL, 28), 22);
    demo_appearance_add(
        view,
        demo_label_utf8(
            view,
            page,
            "Choose a calendar date, a known date or a time. Each field can stay empty.\n"
            "Open a picker to choose a value; Clear restores its placeholder.",
            TKUI_FILL,
            44),
        DEMO_MUTED);

    row = demo_layout(view, tkui_row_layout(page), TKUI_FILL, 136, 0, 12);
    for (index = 0; index < 3; ++index)
    {
        card = demo_appearance_add(
            view,
            demo_layout(view, tkui_column_layout(row), TKUI_FILL, TKUI_FILL, 12, 6),
            DEMO_PANEL);
        demo_font(view, demo_label_utf8(view, card, names[index], TKUI_FILL, 22), 16);
        if (index == 0)
        {
            view->date_time_pickers[index] = tkui_calendar_date_picker(card);
        }
        else if (index == 1)
        {
            view->date_time_pickers[index] = tkui_date_picker(card);
        }
        else
        {
            view->date_time_pickers[index] = tkui_time_picker(card);
        }
        demo_layout(view, view->date_time_pickers[index], TKUI_FILL, 36, 0, 0);
        demo_remember_status(
            view,
            tkui_picker_set_placeholder_utf8(view->date_time_pickers[index], placeholders[index]));
        demo_remember_status(
            view, tkui_set_tooltip_utf8(view->date_time_pickers[index], descriptions[index]));
        demo_appearance_add(
            view, demo_label_utf8(view, card, descriptions[index], TKUI_FILL, 38), DEMO_MUTED);
        demo_remember_status(
            view,
            tkui_on_event_utf8(view->date_time_pickers[index], demo_date_time_event, view, NULL));
    }
    demo_remember_status(view, tkui_date_picker_set_date(view->date_time_pickers[0], NULL));
    demo_remember_status(view, tkui_date_picker_set_date(view->date_time_pickers[1], NULL));
    demo_remember_status(view, tkui_time_picker_set_time(view->date_time_pickers[2], NULL));
    demo_remember_status(
        view, tkui_time_picker_set_clock_format(view->date_time_pickers[2], TKUI_CLOCK_24_HOUR));

    view->date_time_status =
        demo_appearance_add(view, demo_label_utf8(view, page, "", TKUI_FILL, 66), DEMO_MUTED);
    row = demo_layout(view, tkui_row_layout(page), TKUI_FILL, 32, 0, 10);
    view->date_time_today =
        demo_layout(view, tkui_button_utf8(row, "Use today + 09:30"), 176, 32, 0, 0);
    view->date_time_clear = demo_layout(view, tkui_button_utf8(row, "Clear all"), 112, 32, 0, 0);
    view->date_time_open = demo_layout(view, tkui_button_utf8(row, "Open calendar"), 144, 32, 0, 0);
    demo_remember_status(view,
                         tkui_button_set_variant(view->date_time_clear, TKUI_BUTTON_SECONDARY));
    demo_remember_status(view,
                         tkui_button_set_variant(view->date_time_open, TKUI_BUTTON_SECONDARY));
    demo_remember_status(
        view, tkui_on_event_utf8(view->date_time_today, demo_date_time_event, view, NULL));
    demo_remember_status(
        view, tkui_on_event_utf8(view->date_time_clear, demo_date_time_event, view, NULL));
    demo_remember_status(
        view, tkui_on_event_utf8(view->date_time_open, demo_date_time_event, view, NULL));

    row = demo_layout(view, tkui_row_layout(page), TKUI_FILL, 30, 0, 12);
    for (index = 0; index < 3; ++index)
    {
        view->date_time_options[index] =
            demo_layout(view, tkui_checkbox_utf8(row, options[index]), TKUI_FILL, 30, 0, 0);
        tkui_set_checked(view->date_time_options[index], index != 0);
        demo_remember_status(
            view,
            tkui_on_event_utf8(view->date_time_options[index], demo_date_time_event, view, NULL));
    }

    row = demo_layout(view, tkui_row_layout(page), TKUI_FILL, 62, 0, 12);
    field = demo_field_utf8(view, row, "Date language", TKUI_FILL);
    view->date_time_locale = demo_layout(view, tkui_combo_box(field), TKUI_FILL, 34, 0, 0);
    field = demo_field_utf8(view, row, "Visible DatePicker fields", TKUI_FILL);
    view->date_time_fields = demo_layout(view, tkui_combo_box(field), TKUI_FILL, 34, 0, 0);
    field = demo_field_utf8(view, row, "Time minute increment", TKUI_FILL);
    view->date_time_minutes = demo_layout(view, tkui_combo_box(field), TKUI_FILL, 34, 0, 0);
    for (index = 0; index < 3; ++index)
    {
        demo_remember_status(
            view, tkui_combo_box_add_item_utf8(view->date_time_locale, locales[index], NULL));
        demo_remember_status(
            view, tkui_combo_box_add_item_utf8(view->date_time_fields, fields[index], NULL));
    }
    for (index = 0; index < 4; ++index)
    {
        demo_remember_status(
            view, tkui_combo_box_add_item_utf8(view->date_time_minutes, minutes[index], NULL));
    }
    demo_remember_status(view, tkui_combo_box_set_current_index(view->date_time_locale, 0));
    demo_remember_status(view, tkui_combo_box_set_current_index(view->date_time_fields, 0));
    demo_remember_status(view, tkui_combo_box_set_current_index(view->date_time_minutes, 0));
    demo_remember_status(
        view, tkui_on_event_utf8(view->date_time_locale, demo_date_time_event, view, NULL));
    demo_remember_status(
        view, tkui_on_event_utf8(view->date_time_fields, demo_date_time_event, view, NULL));
    demo_remember_status(
        view, tkui_on_event_utf8(view->date_time_minutes, demo_date_time_event, view, NULL));

    demo_label_utf8(
        view, page, "Disabled fields with a custom font, padding and radius", TKUI_FILL, 22);
    row = demo_layout(view, tkui_row_layout(page), TKUI_FILL, 94, 0, 12);
    memset(&style, 0, sizeof(style));
    style.override_mask = TKUI_STYLE_FONT_SIZE | TKUI_STYLE_PADDING | TKUI_STYLE_RADIUS;
    style.font_size = 16;
    style.padding = 12;
    style.radius = 8;
    for (index = 0; index < 3; ++index)
    {
        card = demo_appearance_add(
            view,
            demo_layout(view, tkui_column_layout(row), TKUI_FILL, TKUI_FILL, 12, 6),
            DEMO_PANEL);
        demo_label_utf8(view, card, names[index], TKUI_FILL, 22);
        if (index == 0)
        {
            view->date_time_disabled[index] = tkui_calendar_date_picker(card);
        }
        else if (index == 1)
        {
            view->date_time_disabled[index] = tkui_date_picker(card);
        }
        else
        {
            view->date_time_disabled[index] = tkui_time_picker(card);
        }
        demo_layout(view, view->date_time_disabled[index], TKUI_FILL, 36, 0, 0);
        demo_remember_status(view, tkui_set_style_utf8(view->date_time_disabled[index], &style));
        if (index < 2)
        {
            demo_remember_status(
                view, tkui_date_picker_set_date(view->date_time_disabled[index], &today));
        }
        else
        {
            demo_remember_status(view,
                                 tkui_time_picker_set_time(view->date_time_disabled[index], &time));
        }
        tkui_set_enabled(view->date_time_disabled[index], 0);
    }
    demo_date_time_refresh(view, "Ready");
}

#endif
