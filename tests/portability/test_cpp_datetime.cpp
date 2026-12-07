/** @file @brief Checks for optional dates and times in the C++14 typed interface. */
#include "tactik/tui.hpp"
#include <cstdio>
#include <cwchar>
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#endif

template <class First, class Second>
struct same_type
{
    static constexpr bool value = false;
};

template <class Type>
struct same_type<Type, Type>
{
    static constexpr bool value = true;
};

/* Decltype expressions are not executed: nullptr is only needed to check available methods. */
/**
 * @brief Selects a reboot to test the availability of the operation at the compile stage.
 * @param <unnamed> An unnamed overload priority flag; the value is not used.
 * @return The char marker of the available operation; uses sizeof, does not call.
 */
template <class Type>
static auto supports_date(int)
    -> decltype(static_cast<Type *>(nullptr)->date(tactik::date{ 2024, 2, 29 }), char());

/**
 * @brief Selects a reboot to test the availability of the operation at the compile stage.
 * @param ... Unnamed failover arguments; values are not used.
 * @return Missing operation long marker; uses sizeof, call is not executed.
 */
template <class>
static long supports_date(...);

/**
 * @brief Selects a reboot to test the availability of the operation at the compile stage.
 * @param <unnamed> An unnamed overload priority flag; the value is not used.
 * @return The char marker of the available operation; uses sizeof, does not call.
 */
template <class Type>
static auto supports_clock_format(int)
    -> decltype(static_cast<Type *>(nullptr)->clock_format(TKUI_CLOCK_24_HOUR), char());

/**
 * @brief Selects a reboot to test the availability of the operation at the compile stage.
 * @param ... Unnamed failover arguments; values are not used.
 * @return Missing operation long marker; uses sizeof, call is not executed.
 */
template <class>
static long supports_clock_format(...);

static_assert(same_type<decltype(static_cast<tactik::widget *>(nullptr)->calendar_date_picker()),
                        tactik::calendar_date_picker>::value &&
                  same_type<decltype(static_cast<tactik::column_layout *>(nullptr)->date_picker()),
                            tactik::date_picker>::value &&
                  same_type<decltype(static_cast<tactik::row_layout *>(nullptr)->time_picker()),
                            tactik::time_picker>::value,
              "Generic and typed containers return their concrete picker types");
static_assert(same_type<decltype(static_cast<tactik::calendar_date_picker *>(nullptr)
                                     ->width(240)
                                     .date(tactik::date{ 2024, 2, 29 })
                                     .placeholder(L"Date")
                                     .locale(L"en-US")
                                     .first_day_of_week(0)
                                     .today_visible(false)
                                     .clear()
                                     .open(false)),
                        tactik::calendar_date_picker>::value &&
                  same_type<decltype(static_cast<tactik::date_picker *>(nullptr)
                                         ->height(36)
                                         .date(nullptr)
                                         .fields(tactik::date_field_flags::month |
                                                 tactik::date_field_flags::year)
                                         .text_align(TKUI_TEXT_RIGHT)),
                            tactik::date_picker>::value &&
                  same_type<decltype(static_cast<tactik::time_picker *>(nullptr)
                                         ->time(tactik::time{ 23, 45 })
                                         .clock_format(tactik::clock_formats::twenty_four_hour)
                                         .minute_increment(15)
                                         .clear()),
                            tactik::time_picker>::value,
              "Picker configuration preserves the concrete component type");
static_assert(sizeof(supports_date<tactik::calendar_date_picker>(0)) == sizeof(char) &&
                  sizeof(supports_date<tactik::date_picker>(0)) == sizeof(char) &&
                  sizeof(supports_date<tactik::time_picker>(0)) == sizeof(long) &&
                  sizeof(supports_clock_format<tactik::time_picker>(0)) == sizeof(char) &&
                  sizeof(supports_clock_format<tactik::date_picker>(0)) == sizeof(long),
              "Each picker exposes only its supported value and options");

static int failures;

/**
 * @brief Writes a diagnostic string to standard output.
 * @param text Input text; non-NULL, string with null ending, ownership not passed.
 * @return No return value.
 */
static void write_text(const char *text) noexcept
{
    std::fputs(text, stdout);
}

/**
 * @brief Logs the condition violation and outputs the check note.
 * @param value Condition to be tested; false records an error with the passed explanation.
 * @param message Diagnostic message; non-NULL, null-complete string, ownership not passed.
 * @return No return value.
 */
static void require(bool value, const char *message) noexcept
{
    if (!value)
    {
        ++failures;
        std::fprintf(stderr, "FAIL: %s\n", message);
    }
}

/**
 * @brief Compares two lines of the platform wchar_t without transferring ownership.
 * @param first First string to compare; non-NULL, string with null ending, ownership not
 *     passed.
 * @param second The second string to compare; non-NULL, string with zero ending, ownership is
 *     not passed.
 * @return Non-zero if the data to be compared match; otherwise 0.
 */
static bool equal_text(const wchar_t *first, const wchar_t *second) noexcept
{
    while (*first && *first == *second)
    {
        ++first;
        ++second;
    }

    return *first == *second;
}

/**
 * @brief Tests the read and write of the date through the typed object.
 * @param picker A typed date picker object; the component belongs to the application.
 * @return No value is returned; violations of the conditions increase the error counter of the test.
 */
template <class Picker>
static void test_date_value(Picker picker) noexcept
{
    tactik::date value = {};
    bool present = true;
    require(picker.get_date(value, present) == TKUI_OK && !present && !picker.has_date(),
            "date pickers start empty and report absence explicitly");

    const tactik::date minimum = { 2024, 1, 1 };
    const tactik::date maximum = { 2025, 12, 31 };
    picker.range(&minimum, &maximum).date(tactik::date{ 2024, 2, 29 }).locale(L"en-US");
    tactik::date lower = {};
    tactik::date upper = {};
    require(picker.status() == TKUI_OK && picker.get_date(value, present) == TKUI_OK && present &&
                picker.has_date() && value.year == 2024 && value.month == 2 && value.day == 29 &&
                picker.get_range(lower, upper) == TKUI_OK && lower.year == 2024 &&
                upper.year == 2025 && equal_text(picker.locale().c_str(), L"en-US"),
            "date, range and locale round trip through the typed wrapper");

    /* The value error is retained in the chain, but does not block subsequent valid settings. */
    auto rejected = picker.date(tactik::date{ 2024, 2, 30 }).width(260).open(false);
    require(rejected.status() == TKUI_ERROR_ARGUMENT && rejected.date().day == 29 &&
                rejected.layout().width == 260,
            "a rejected date preserves the value and the first fluent configuration error");
    rejected.clear_status();
    rejected.date(nullptr).range(nullptr, nullptr).locale(nullptr);
    require(rejected.status() == TKUI_OK && !rejected.has_date() &&
                rejected.get_range(lower, upper) == TKUI_OK && lower.year == 1 &&
                upper.year == 9999 && equal_text(rejected.locale().c_str(), L""),
            "null date and optional settings restore empty and unrestricted state");
}

/**
 * @brief Tests the typed date and time picker components.
 * @param app Script application; active object in current thread, no ownership transfer.
 * @return No value is returned; violations of the conditions increase the error counter of the test.
 */
static void test_pickers(tactik::application &app) noexcept
{
    auto window = app.create_window(L"C++ date and time pickers", 720, 480);
    auto root = window.root();
    auto column = root.column_layout();
    auto row = root.row_layout();
    auto calendar = root.calendar_date_picker().first_day_of_week(0).today_visible(false);
    auto date = column.date_picker().fields(tactik::date_field_flags::all);
    auto time = row.time_picker();
    require(window && calendar && date && time && calendar.status() == TKUI_OK &&
                date.status() == TKUI_OK && time.status() == TKUI_OK,
            "generic, column and row factories create usable pickers");
    if (!window || !calendar || !date || !time)
    {
        return;
    }

    test_date_value(calendar);
    test_date_value(date);
    require(calendar.kind() == tactik::widget_kinds::calendar_date_picker &&
                calendar.first_day_of_week() == 0 && !calendar.today_visible() &&
                date.kind() == tactik::widget_kinds::date_picker &&
                date.fields() == tactik::date_field_flags::all,
            "calendar and segmented date options remain distinct");

    date.fields(tactik::date_field_flags::month | tactik::date_field_flags::year);
    require(date.fields() == (TKUI_DATE_FIELD_MONTH | TKUI_DATE_FIELD_YEAR),
            "date field visibility round trips through the typed wrapper");
    wchar_t hint[] = L"Choose a date";
    calendar.placeholder(hint);
    hint[0] = L'X';
    auto snapshot = calendar.placeholder();
    calendar.placeholder(L"New prompt");
    require(equal_text(snapshot.c_str(), L"Choose a date") &&
                equal_text(calendar.placeholder().c_str(), L"New prompt"),
            "picker prompts are copied and snapshots own their original text");

    tactik::time selected = {};
    bool present = true;
    require(time.get_time(selected, present) == TKUI_OK && !present && !time.has_time(),
            "the time picker starts without a selected time");
    time.clock_format(tactik::clock_formats::twenty_four_hour)
        .minute_increment(15)
        .time(tactik::time{ 23, 45 })
        .placeholder(L"Choose a time");
    require(time.status() == TKUI_OK && time.has_time() &&
                time.get_time(selected, present) == TKUI_OK && present && selected.hour == 23 &&
                selected.minute == 45 && time.clock_format() == TKUI_CLOCK_24_HOUR &&
                time.minute_increment() == 15 &&
                equal_text(time.placeholder().c_str(), L"Choose a time"),
            "time values, clock format, minute increment and prompt round trip");
    auto invalid_time = time.time(tactik::time{ 24, 0 }).width(240);
    require(invalid_time.status() == TKUI_ERROR_ARGUMENT && invalid_time.time().hour == 23 &&
                invalid_time.time().minute == 45 && invalid_time.layout().width == 240,
            "invalid time preserves the previous time and the first configuration error");
    invalid_time.clear_status();
    invalid_time.time(tactik::time{ 0, 0 });
    require(invalid_time.has_time() && invalid_time.time().hour == 0 &&
                invalid_time.time().minute == 0,
            "midnight is a selected value distinct from an empty time picker");
    invalid_time.clear().open(false);
    require(!invalid_time.has_time() && !invalid_time.open() && invalid_time.status() == TKUI_OK,
            "clearing the time picker restores its empty state");

    require(app.find<tactik::calendar_date_picker>(calendar.id()).get() == calendar.get() &&
                app.find<tactik::date_picker>(date.id()).get() == date.get() &&
                app.find<tactik::time_picker>(time.id()).get() == time.get(),
            "typed lookup preserves each picker identity");
    require(!calendar.as_widget().as<tactik::date_picker>() &&
                !date.as_widget().as<tactik::time_picker>() &&
                !time.as_widget().as<tactik::calendar_date_picker>(),
            "checked casts reject the other picker kinds");

    tkui_event native = {};
    native.type = TKUI_CHANGE;
    native.source = time.get();
    native.time.hour = 13;
    native.time.minute = 30;
    native.has_value = 1;
    tactik::event event(native, app.get());
    require(event.has_value() && event.time().hour == 13 && event.time().minute == 30 &&
                event.source().as<tactik::time_picker>().get() == time.get(),
            "object events expose optional time and a checked typed source");
    native.has_value = 0;
    require(!event.has_value(), "object events distinguish an explicitly cleared picker value");
}

/**
 * @brief Performs a set of checks and generates a process termination code.
 * @return 0 if all checks are successful; 1 if errors have been recorded.
 */
static int run_tests() noexcept
{
    tactik::application app;
    require(static_cast<bool>(app), "create the application for C++ picker checks");
    if (app)
    {
        test_pickers(app);
    }

#ifdef _WIN32
    /* Advanced system stack checking is available only for Windows. */
    require(HeapValidate(GetProcessHeap(), 0, nullptr) != FALSE,
            "picker wrappers and snapshots preserve the process heap");
#endif
    if (!failures)
    {
        write_text("C++ date and time picker checks passed.\r\n");
    }

    return failures ? 1 : 0;
}

/**
 * @brief Runs scripts and exits the process with the resulting code.
 * @return Exit code: 0 for success, non-zero for failure.
 */
int main(void)
{
    return static_cast<int>(run_tests());
}
