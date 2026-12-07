/**
 * @file
 * @brief Select date in the C99 gallery calendar.
 */
#ifndef TACTIK_DEMO_CALENDAR_VIEW_H
#define TACTIK_DEMO_CALENDAR_VIEW_H
#include <time.h>

/**
 * @brief Returns local date via CRT without dependence on Win32.
 * @return The current date is either 2000-01-01 if the hour or year is outside 0001..9999.
 */
static tkui_date demo_calendar_today(void)
{
    time_t now = time(NULL);
    struct tm local_time;
    tkui_date date = { 2000, 1, 1 };
    if (now == (time_t)-1)
    {
        return date;
    }
#ifdef _WIN32
    if (localtime_s(&local_time, &now))
    {
        return date;
    }
#else
    {
        struct tm *value = localtime(&now);
        if (!value)
        {
            return date;
        }
        /* CRT has a temporary snapshot; save it until the next date request. */
        local_time = *value;
    }
#endif
    if (local_time.tm_year < -1899 || local_time.tm_year > 8099)
    {
        return date;
    }
    date.year = local_time.tm_year + 1900;
    date.month = local_time.tm_mon + 1;
    date.day = local_time.tm_mday;
    return date;
}

/**
 * @brief Displays the selected date as a UTF-8 string in ISO 8601 format.
 * @param view Non-null, caller-owned state of the demo window.
 * @param confirmed A non-zero value indicates a confirmed user selection.
 * @return No return value.
 */
static void demo_calendar_page_refresh(demo_view *view, int confirmed)
{
    tkui_date date;
    char text[160];

    if (tkui_calendar_get_date(view->calendar, &date) != TKUI_OK)
    {
        demo_remember_status(view, tkui_app_last_status(view->app));
        return;
    }
    demo_utf8_format(text,
                     sizeof(text) / sizeof(text[0]),
                     "%s: %04d-%02d-%02d | The date contains no time or time zone.",
                     confirmed ? "Confirmed date" : "Selected date",
                     date.year,
                     date.month,
                     date.day);
    demo_remember_status(view, tkui_set_text_utf8(view->calendar_status, text));
}

/**
 * @brief Apply the current year's boundaries and restore them without losing the selected date.
 * @param view Non-null, caller-owned state of the demo window.
 * @return No return value.
 */
static void demo_calendar_page_range(demo_view *view)
{
    tkui_date today = demo_calendar_today();
    tkui_date minimum = { today.year, 1, 1 };
    tkui_date maximum = { today.year, 12, 31 };
    int limited = tkui_get_checked(view->calendar_options[0]);

    demo_remember_status(view,
                         tkui_calendar_set_range(
                             view->calendar, limited ? &minimum : NULL, limited ? &maximum : NULL));
    demo_calendar_page_refresh(view, 0);
}

/**
 * @brief Handles the selection, confirmation of the date and calendar settings.
 * @param event UTF-8 event of the current call; not NULL, belongs to the library and is not saved.
 * @param context Non-null scenario state borrowed for the duration of the call.
 * @return No return value.
 */
static void demo_calendar_page_event(tkui_event_utf8 *event, void *context)
{
    demo_view *view = (demo_view *)context;
    tkui_date date;
    int index;

    if (event->source == view->calendar &&
        (event->type == TKUI_CHANGE || event->type == TKUI_ACTIVATE))
    {
        demo_calendar_page_refresh(view, event->type == TKUI_ACTIVATE);
    }
    else if (event->type == TKUI_CLICK)
    {
        if (event->source == view->calendar_today)
        {
            demo_remember_status(view,
                                 tkui_calendar_set_date(view->calendar, demo_calendar_today()));
            demo_calendar_page_refresh(view, 0);
        }
        else if (event->source == view->calendar_selected)
        {
            /* The month and the date are independent: only the overview area is returned. */
            if (tkui_calendar_get_date(view->calendar, &date) == TKUI_OK)
            {
                demo_remember_status(
                    view, tkui_calendar_set_displayed_month(view->calendar, date.year, date.month));
            }
        }
        else if (event->source == view->calendar_month || event->source == view->calendar_year)
        {
            demo_remember_status(view,
                                 tkui_calendar_set_view(view->calendar,
                                                        event->source == view->calendar_month
                                                            ? TKUI_CALENDAR_MONTHS
                                                            : TKUI_CALENDAR_YEARS));
            tkui_focus(view->calendar);
        }
    }
    else if (event->type == TKUI_CHANGE)
    {
        if (event->source == view->calendar_options[0])
        {
            demo_calendar_page_range(view);
        }
        else if (event->source == view->calendar_options[1])
        {
            demo_remember_status(view,
                                 tkui_calendar_set_today_visible(view->calendar, event->value));
        }
        else if (event->source == view->calendar_options[2])
        {
            tkui_set_enabled(view->calendar, event->value);
        }
        else if (event->source == view->calendar_week_start)
        {
            index = tkui_combo_box_get_current_index(view->calendar_week_start);
            demo_remember_status(view,
                                 tkui_calendar_set_first_day_of_week(
                                     view->calendar, index == 0 ? -1 : (index == 1 ? 0 : 6)));
        }
        else if (event->source == view->calendar_locale)
        {
            index = tkui_combo_box_get_current_index(view->calendar_locale);
            demo_remember_status(
                view,
                tkui_calendar_set_locale_utf8(
                    view->calendar, index == 0 ? NULL : (index == 1 ? "en-US" : "ru-RU")));
        }
    }
}

/**
 * @brief Creates an UTF-8 page with localization, borders, and disabled template.
 * @param view Non-null, caller-owned state of the demo window.
 * @param page Page script component; not NULL, ownership remains with the application.
 * @return No return value.
 */
static void demo_build_calendar_page(demo_view *view, tkui_widget *page)
{
    static const char *options[] = { "Current year only", "Show today", "Enabled" };
    static const char *week_starts[] = { "System", "Monday", "Sunday" };
    static const char *locales[] = { "System", "English (US)", "Russian" };
    tkui_widget *row;
    tkui_widget *card;
    tkui_widget *field;
    tkui_style_utf8 style;
    int index;

    demo_font(view, demo_label_utf8(view, page, "Calendar: choose a date", TKUI_FILL, 28), 22);
    demo_appearance_add(
        view,
        demo_label_utf8(view,
                        page,
                        "Choose a date for a deadline or appointment. Click the calendar header to "
                        "choose a month, then a year.\n"
                        "Browsing keeps your selected date. Names follow your regional settings.",
                        TKUI_FILL,
                        44),
        DEMO_MUTED);

    row = demo_layout(view, tkui_row_layout(page), TKUI_FILL, 328, 0, 14);
    card = demo_appearance_add(
        view, demo_layout(view, tkui_column_layout(row), TKUI_FILL, TKUI_FILL, 10, 6), DEMO_PANEL);
    demo_label_utf8(view, card, "Appointment date", TKUI_FILL, 22);
    view->calendar = demo_layout(view, tkui_calendar(card), TKUI_FILL, TKUI_FILL, 6, 0);
    demo_remember_status(view, tkui_set_text_utf8(view->calendar, "Appointment date calendar"));
    demo_remember_status(
        view,
        tkui_set_tooltip_utf8(view->calendar,
                              "Click the header to choose a month, then a year.\n"
                              "Ctrl + Up opens the next level. Escape returns.\n"
                              "Arrows move focus. Enter chooses a period or confirms a date."));

    card = demo_appearance_add(
        view, demo_layout(view, tkui_column_layout(row), TKUI_FILL, TKUI_FILL, 10, 6), DEMO_PANEL);
    demo_label_utf8(view, card, "Disabled calendar · custom style", TKUI_FILL, 22);
    view->calendar_disabled = demo_layout(view, tkui_calendar(card), TKUI_FILL, TKUI_FILL, 12, 0);
    demo_remember_status(view,
                         tkui_set_text_utf8(view->calendar_disabled, "Disabled styled calendar"));
    memset(&style, 0, sizeof(style));
    style.override_mask = TKUI_STYLE_FONT_SIZE | TKUI_STYLE_PADDING | TKUI_STYLE_RADIUS;
    style.font_size = 16;
    style.padding = 12;
    style.radius = 8;
    demo_remember_status(view, tkui_set_style_utf8(view->calendar_disabled, &style));
    demo_remember_status(view, tkui_calendar_set_first_day_of_week(view->calendar_disabled, 0));
    demo_remember_status(view, tkui_calendar_set_today_visible(view->calendar_disabled, 0));
    tkui_set_enabled(view->calendar_disabled, 0);

    row = demo_layout(view, tkui_row_layout(page), TKUI_FILL, 30, 0, 12);
    for (index = 0; index < 3; ++index)
    {
        view->calendar_options[index] =
            demo_layout(view, tkui_checkbox_utf8(row, options[index]), TKUI_FILL, 30, 0, 0);
        tkui_set_checked(view->calendar_options[index], index != 0);
    }

    row = demo_layout(view, tkui_row_layout(page), TKUI_FILL, 62, 0, 12);
    field = demo_field_utf8(view, row, "First day of the week", TKUI_FILL);
    view->calendar_week_start = demo_layout(view, tkui_combo_box(field), TKUI_FILL, 34, 4, 0);
    field = demo_field_utf8(view, row, "Month and weekday names", TKUI_FILL);
    view->calendar_locale = demo_layout(view, tkui_combo_box(field), TKUI_FILL, 34, 4, 0);
    for (index = 0; index < 3; ++index)
    {
        demo_remember_status(
            view,
            tkui_combo_box_add_item_utf8(view->calendar_week_start, week_starts[index], NULL));
        demo_remember_status(
            view, tkui_combo_box_add_item_utf8(view->calendar_locale, locales[index], NULL));
    }
    demo_remember_status(view, tkui_combo_box_set_current_index(view->calendar_week_start, 0));
    demo_remember_status(view, tkui_combo_box_set_current_index(view->calendar_locale, 0));

    row = demo_layout(view, tkui_row_layout(page), TKUI_FILL, 32, 0, 10);
    view->calendar_today = demo_layout(view, tkui_button_utf8(row, "Select today"), 140, 32, 0, 0);
    view->calendar_selected =
        demo_layout(view, tkui_button_utf8(row, "Show selected month"), 184, 32, 0, 0);
    view->calendar_month = demo_layout(view, tkui_button_utf8(row, "Choose month"), 128, 32, 0, 0);
    view->calendar_year = demo_layout(view, tkui_button_utf8(row, "Choose year"), 120, 32, 0, 0);
    demo_remember_status(view,
                         tkui_button_set_variant(view->calendar_today, TKUI_BUTTON_SECONDARY));
    demo_remember_status(view,
                         tkui_button_set_variant(view->calendar_selected, TKUI_BUTTON_SECONDARY));
    demo_remember_status(view,
                         tkui_button_set_variant(view->calendar_month, TKUI_BUTTON_SECONDARY));
    demo_remember_status(view, tkui_button_set_variant(view->calendar_year, TKUI_BUTTON_SECONDARY));
    view->calendar_status =
        demo_appearance_add(view, demo_label_utf8(view, page, "", TKUI_FILL, 40), DEMO_MUTED);
    demo_calendar_page_refresh(view, 0);
    demo_appearance_add(
        view,
        demo_label_utf8(
            view,
            page,
            "Ctrl + Up: months / years; Ctrl + Down or Escape: return. "
            "Enter / Space: choose a period or confirm a date.\n"
            "Arrows: move focus; Home / End: period edges; Page Up / Down: "
            "month / year / decade.\n"
            "In days: Ctrl or Shift + Page Up / Down changes year; Ctrl + Home selects today.",
            TKUI_FILL,
            62),
        DEMO_MUTED);

    demo_remember_status(view,
                         tkui_on_event_utf8(view->calendar, demo_calendar_page_event, view, NULL));
    demo_remember_status(
        view, tkui_on_event_utf8(view->calendar_today, demo_calendar_page_event, view, NULL));
    demo_remember_status(
        view, tkui_on_event_utf8(view->calendar_selected, demo_calendar_page_event, view, NULL));
    demo_remember_status(
        view, tkui_on_event_utf8(view->calendar_month, demo_calendar_page_event, view, NULL));
    demo_remember_status(
        view, tkui_on_event_utf8(view->calendar_year, demo_calendar_page_event, view, NULL));
    demo_remember_status(
        view, tkui_on_event_utf8(view->calendar_week_start, demo_calendar_page_event, view, NULL));
    demo_remember_status(
        view, tkui_on_event_utf8(view->calendar_locale, demo_calendar_page_event, view, NULL));
    for (index = 0; index < 3; ++index)
    {
        demo_remember_status(
            view,
            tkui_on_event_utf8(
                view->calendar_options[index], demo_calendar_page_event, view, NULL));
    }
}

#endif
