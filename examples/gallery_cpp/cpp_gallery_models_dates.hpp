/** @file @brief Object examples of calendar and date or time selection. */
#ifndef TACTIK_CPP_GALLERY_MODELS_DATES_HPP
#define TACTIK_CPP_GALLERY_MODELS_DATES_HPP
#include "cpp_gallery_models_controls.hpp"
#include <ctime>

namespace gallery
{
/**
 * @brief Reads the current local date for a deadline appointment.
 * @return Gregorian date or 1 January 2000 if clock is not working.
 */
inline tactik::date local_date() noexcept
{
    const std::time_t now = std::time(nullptr);
    std::tm local{};
    if (now != static_cast<std::time_t>(-1))
    {
#ifdef _WIN32
        const bool available = localtime_s(&local, &now) == 0;
#else
        const bool available = localtime_r(&now, &local) != nullptr;
#endif
        if (available && local.tm_year >= -1899 && local.tm_year <= 8099)
        {
            return { local.tm_year + 1900, local.tm_mon + 1, local.tm_mday };
        }
    }
    return { 2000, 1, 1 };
}

/**
 * @brief Limits the selection to the current calendar year or allows the entire range.
 * @tparam Picker A calendar or date picker.
 * @param picker Borrowed component with date range support.
 * @param enabled true sets the current year's borders, false removes both borders.
 * @return Returns nothing, changes the available dates of the component.
 */
template <class Picker>
void limit_year(Picker picker, bool enabled) noexcept
{
    const auto year = local_date().year;
    const tactik::date minimum{ year, 1, 1 };
    const tactik::date maximum{ year, 12, 31 };
    picker.range(enabled ? &minimum : nullptr, enabled ? &maximum : nullptr);
}

/**
 * @brief Returns the name of the selected language of the date fields.
 * @param index Version number: system, English or Russian.
 * @return A permanent locale name or nullptr for the system locale.
 */
inline const wchar_t *date_locale(int index) noexcept
{
    const wchar_t *const locales[] = { nullptr, L"en-US", L"ru-RU" };
    return locales[index];
}

/**
 * @brief Sets the style of compact and disabled date instances.
 * @return A copyable style with its own font size, radius and indent.
 */
inline tactik::style date_sample_style() noexcept
{
    tactik::style style{};
    style.override_mask =
        tactik::style_flags::font_size | tactik::style_flags::padding | tactik::style_flags::radius;
    style.font_size = 16;
    style.padding = 12;
    style.radius = 8;
    return style;
}

/**
 * @brief Creates a date picker calendar and a disabled template with a custom style.
 * @param page A borrowed page container in the UI thread.
 * @param examples If the pointer is non-zero, gets the calendar and the start of the week list.
 * @return true if both calendars and their configuration handlers are created.
 */
inline bool build_calendar(tactik::widget page, model_examples *examples = nullptr) noexcept
{
    model_controls ui;
    ui.keep(page.label(L"Calendar · choose an appointment date").fill_width());
    ui.keep(page.label(L"Click the header to choose a month or year. Enter confirms the date.")
                .fill_width());
    auto row = ui.keep(page.row_layout().height(324).fill_width().gap(12));
    auto left = ui.keep(row.column_layout().fill().gap(6));
    auto right = ui.keep(row.column_layout().fill().gap(6));
    ui.keep(left.label(L"Appointment date"));
    ui.keep(right.label(L"Disabled calendar · custom style"));
    const auto calendar = ui.keep(left.calendar().fill().date(local_date()));
    ui.keep(right.calendar()
                .fill()
                .style(date_sample_style())
                .first_day_of_week(0)
                .today_visible(false)
                .enabled(false));
    auto status = ui.keep(page.label(L"").fill_width().height(30));
    const auto display =
        /**
         * @brief Displays the current date of the selection in ISO format.
         * @return No return value. Applies the changes on the UI thread.
         */
        [calendar, status]() noexcept
    {
        const auto date = calendar.date();
        const auto month = calendar.displayed_month();
        wchar_t text[100] = {};
        std::swprintf(text,
                      100,
                      L"Selected %04d-%02d-%02d   |   displaying %04d-%02d",
                      date.year,
                      date.month,
                      date.day,
                      month.year,
                      month.month);
        status.text(text);
    };
    ui.keep(calendar.on_event(
        /**
         * @brief Reflects the selection and confirmation of the date.
         * @param event A component borrowing event that is available only when called.
         * @return No return value. Applies the changes on the UI thread.
         */
        [display](tactik::event &event) noexcept
        {
            if (event.type() == tactik::event_types::activate ||
                event.type() == tactik::event_types::change)
            {
                display();
            }
        }));
    display();
    auto options = ui.keep(page.row_layout().fill_width().height(34).gap(8));
    ui.toggle(options,
              L"Current year only",
              false,
              /**
               * @brief Limits the calendar to the current year.
               * @param enabled New flag state.
               * @return No return value. Applies the changes on the UI thread.
               */
              [calendar, display](bool enabled) noexcept
              {
                  limit_year(calendar, enabled);
                  display();
              });
    ui.toggle(options,
              L"Show today",
              true,
              /**
               * @brief Toggles the today's marker.
               * @param enabled New flag state.
               * @return No return value. Applies the changes on the UI thread.
               */
              [calendar](bool enabled) noexcept
              {
                  calendar.today_visible(enabled);
              });
    ui.toggle(options,
              L"Enabled",
              true,
              /**
               * @brief Toggles calendar input.
               * @param enabled New flag state.
               * @return No return value. Applies the changes on the UI thread.
               */
              [calendar](bool enabled) noexcept
              {
                  calendar.enabled(enabled);
              });
    const auto selectors = ui.keep(page.row_layout().fill_width().height(64).gap(10));
    const auto week_start = ui.choice(selectors,
                                      L"First day of week",
                                      { L"System", L"Monday", L"Sunday" },
                                      0,
                                      /**
                                       * @brief Changes the starting day of the week.
                                       * @param index The index of the selected string, starting from zero.
                                       * @return No return value. Applies the changes on the UI thread.
                                       */
                                      [calendar](int index) noexcept
                                      {
                                          constexpr int days[] = { -1, 0, 6 };
                                          calendar.first_day_of_week(days[index]);
                                      });
    ui.choice(selectors,
              L"Language",
              { L"System", L"English (US)", L"Russian" },
              0,
              /**
               * @brief Changes the language of calendar captions.
               * @param index The index of the selected string, starting from zero.
               * @return No return value. Applies the changes on the UI thread.
               */
              [calendar](int index) noexcept
              {
                  calendar.locale(date_locale(index));
              });
    ui.commands(
        page,
        { L"Select today", L"Show selected month", L"Choose month", L"Choose year" },
        0,
        /**
         * @brief Returns to a date or selects a calendar grid level.
         * @param action The number of the group team, starting from zero.
         * @return No return value. Applies the changes on the UI thread.
         */
        [calendar, display](int action) noexcept
        {
            if (action == 0)
            {
                calendar.date(local_date());
            }
            if (action <= 1)
            {
                const auto date = calendar.date();
                calendar.displayed_month(date.year, date.month).view(tactik::calendar_views::days);
            }
            else
            {
                calendar.view(action == 2 ? tactik::calendar_views::months
                                          : tactik::calendar_views::years);
            }
            calendar.focus();
            display();
        });
    if (examples)
    {
        examples->calendar = calendar;
        examples->week_start = week_start;
    }
    return ui.valid;
}

/**
 * @brief Creates three different appointment date and time fields.
 * @param page A borrowed page container in the UI thread.
 * @return true if fields, their settings and commands are available.
 */
inline bool build_dates(tactik::widget page) noexcept
{
    model_controls ui;
    ui.keep(page.label(L"Dates and times for an appointment").fill_width());
    const auto row = ui.keep(page.row_layout().fill_width().height(72).gap(10));
    auto first = ui.keep(row.column_layout().fill().gap(4));
    auto second = ui.keep(row.column_layout().fill().gap(4));
    auto third = ui.keep(row.column_layout().fill().gap(4));
    ui.keep(first.label(L"CalendarDatePicker"));
    ui.keep(second.label(L"DatePicker"));
    ui.keep(third.label(L"TimePicker"));
    const auto calendar = ui.keep(
        first.calendar_date_picker().placeholder(L"Choose appointment date").fill_width().clear());
    const auto date =
        ui.keep(second.date_picker().placeholder(L"Choose a known date").fill_width().clear());
    const auto time = ui.keep(third.time_picker()
                                  .placeholder(L"Choose appointment time")
                                  .fill_width()
                                  .clock_format(tactik::clock_formats::twenty_four_hour)
                                  .clear());
    const auto status = ui.keep(page.label(L"").fill_width().height(32));
    const auto read =
        /**
         * @brief Shows independent values of three fields and no choice.
         * @return No return value. Applies the changes on the UI thread.
         */
        [calendar, date, time, status]() noexcept
    {
        wchar_t first[24] = L"—", second[24] = L"—", clock[24] = L"—";
        if (calendar.has_date())
        {
            const auto d = calendar.date();
            std::swprintf(first, 24, L"%04d-%02d-%02d", d.year, d.month, d.day);
        }
        if (date.has_date())
        {
            const auto d = date.date();
            std::swprintf(second, 24, L"%04d-%02d-%02d", d.year, d.month, d.day);
        }
        if (time.has_time())
        {
            const auto t = time.time();
            std::swprintf(clock, 24, L"%02d:%02d", t.hour, t.minute);
        }
        wchar_t text[128] = {};
        std::swprintf(
            text, 128, L"Calendar %ls   |   Date %ls   |   Time %ls", first, second, clock);
        status.text(text);
    };
    const auto changed =
        /**
         * @brief Updates the status bar after selecting and confirming a value.
         * @param event A component borrowing event that is available only when called.
         * @return No return value. Applies the changes on the UI thread.
         */
        [read](tactik::event &event) noexcept
    {
        if (event.type() == tactik::event_types::change ||
            event.type() == tactik::event_types::activate)
        {
            read();
        }
    };
    ui.keep(calendar.on_event(changed));
    ui.keep(date.on_event(changed));
    ui.keep(time.on_event(changed));
    read();
    ui.commands(page,
                { L"Use today + 09:30", L"Clear all", L"Open calendar" },
                0,
                /**
                 * @brief Schedules an appointment, clears all values, or opens the calendar.
                 * @param action The number of the group team, starting from zero.
                 * @return No return value. Applies the changes on the UI thread.
                 */
                [calendar, date, time, read](int action) noexcept
                {
                    if (action == 0)
                    {
                        const auto today = local_date();
                        calendar.date(today);
                        date.date(today);
                        time.time({ 9, 30 });
                    }
                    else if (action == 1)
                    {
                        calendar.clear();
                        date.clear();
                        time.clear();
                    }
                    else if (calendar.is_enabled())
                    {
                        calendar.open(true);
                    }
                    read();
                });
    auto options = ui.keep(page.row_layout().fill_width().height(34).gap(8));
    ui.toggle(options,
              L"Current year only",
              false,
              /**
               * @brief Limits the range of both date fields.
               * @param enabled New flag state.
               * @return No return value. Applies the changes on the UI thread.
               */
              [calendar, date, read](bool enabled) noexcept
              {
                  limit_year(calendar, enabled);
                  limit_year(date, enabled);
                  read();
              });
    ui.toggle(options,
              L"24-hour clock",
              true,
              /**
               * @brief Selects the time display method.
               * @param enabled New flag state.
               * @return No return value. Applies the changes on the UI thread.
               */
              [time](bool enabled) noexcept
              {
                  time.clock_format(enabled ? tactik::clock_formats::twenty_four_hour
                                            : tactik::clock_formats::twelve_hour);
              });
    ui.toggle(options,
              L"Enabled",
              true,
              /**
               * @brief Changes the availability of three fields.
               * @param enabled New flag state.
               * @return No return value. Applies the changes on the UI thread.
               */
              [calendar, date, time](bool enabled) noexcept
              {
                  calendar.enabled(enabled);
                  date.enabled(enabled);
                  time.enabled(enabled);
              });
    auto selectors = ui.keep(page.row_layout().fill_width().height(64).gap(10));
    ui.choice(selectors,
              L"Date language",
              { L"System", L"English (US)", L"Russian" },
              0,
              /**
               * @brief Apply the selected language to both date fields.
               * @param index The index of the selected string, starting from zero.
               * @return No return value. Applies the changes on the UI thread.
               */
              [calendar, date](int index) noexcept
              {
                  calendar.locale(date_locale(index));
                  date.locale(date_locale(index));
              });
    ui.choice(selectors,
              L"Visible fields",
              { L"Day, month, year", L"Month and year", L"Year" },
              0,
              /**
               * @brief Leaves the selected parts of the date on the screen.
               * @param index The index of the selected string, starting from zero.
               * @return No return value. Applies the changes on the UI thread.
               */
              [date](int index) noexcept
              {
                  constexpr unsigned modes[] = { tactik::date_field_flags::all,
                                                 tactik::date_field_flags::month |
                                                     tactik::date_field_flags::year,
                                                 tactik::date_field_flags::year };
                  date.fields(modes[index]);
              });
    ui.choice(selectors,
              L"Minute increment",
              { L"1 minute", L"5 minutes", L"15 minutes", L"30 minutes" },
              0,
              /**
               * @brief Specifies the minute selection step.
               * @param index The index of the selected string, starting from zero.
               * @return No return value. Applies the changes on the UI thread.
               */
              [time](int index) noexcept
              {
                  constexpr int minutes[] = { 1, 5, 15, 30 };
                  time.minute_increment(minutes[index]);
              });
    ui.keep(page.label(L"Disabled fields with a custom font, padding and radius").fill_width());
    const auto disabled = ui.keep(page.row_layout().fill_width().height(38).gap(10));
    const auto style = date_sample_style();
    const auto today = local_date();
    ui.keep(disabled.calendar_date_picker().fill().date(today).style(style).enabled(false));
    ui.keep(disabled.date_picker().fill().date(today).style(style).enabled(false));
    ui.keep(disabled.time_picker().fill().time({ 9, 30 }).style(style).enabled(false));
    return ui.valid;
}
}
#endif
