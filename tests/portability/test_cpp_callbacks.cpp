/** @file @brief Checks of Windows headers and event handlers in C++14/C++17. */
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
/* NOMINMAX is not set intentionally: check the C++ API after the normal windows.h. */
#include <windows.h>
#endif
#include "tactik/tui.hpp"
#include "tactik/tkui_utf8.hpp"
#include <cstdio>
#define SDL_MAIN_HANDLED
#include <SDL3/SDL.h>

#ifdef _WIN32
#ifndef min
#error "The C++ header must preserve the Windows min macro."
#endif

static_assert(min(9, 4) == 4, "Including the C++ header preserves the Windows min macro");
#endif

/** @brief The number of unmet conditions that determines the check completion code. */
static int failures;

/**
 * @brief Writes the explanation of the check to the standard output using CRT.
 * @param message Diagnostic message; non-NULL, null-complete string, ownership not passed.
 * @return No return value.
 */
static void write_text(const char *message) noexcept
{
    std::fputs(message, stdout);
}

/**
 * @brief Considers the unmet condition and deduces its explanation.
 * @param condition Condition to be tested; false records an error with the passed explanation.
 * @param message Diagnostic message; non-NULL, null-complete string, ownership not passed.
 * @return No return value.
 */
static void require(bool condition, const char *message) noexcept
{
    if (!condition)
    {
        ++failures;
        write_text("FAIL: ");
        write_text(message);
        write_text("\r\n");
    }
}

/** @brief The expected event source and type along with the results of the handler check. */
struct callback_state
{
    tkui_widget *source;
    /** @brief One set of results is used for clicking a button and closing a window. */
    tkui_event_type expected_type;
    int calls;
    bool source_matches;
    bool type_matches;
};

static callback_state *active_state;
/** @brief Borrowing owners only work within test_callbacks in the UI thread. */
static tactik::application *callback_app;
static tactik::window *callback_window;

/**
 * @brief Activates the button by a synthetic Space pair through a common SDL loop.
 * @param button Live borrowed callback_window button; ownership remains with the tree.
 * @return Returns nothing; checks the queue and run result without calling Win32 controls.
 * @note This is a callback delivery check, and the actual OS focus is checked separately.
 */
static void invoke_button(tactik::widget button) noexcept
{
    SDL_Event event = {};
    SDL_Window *native = static_cast<SDL_Window *>(callback_window->native_handle());
    require(native != nullptr, "the callback owner has an SDL window");
    if (!native)
    {
        return;
    }
    /* Deferred OS focus loss should not erase the set synthetic focus of the button. */
    SDL_PumpEvents();
    SDL_FlushEvent(SDL_EVENT_WINDOW_FOCUS_LOST);
    button.focus();
    event.type = SDL_EVENT_WINDOW_FOCUS_GAINED;
    event.window.windowID = SDL_GetWindowID(native);
    require(SDL_PushEvent(&event), "queue synthetic focus for callback delivery");
    event.type = SDL_EVENT_KEY_DOWN;
    event.key.windowID = SDL_GetWindowID(native);
    event.key.key = SDLK_SPACE;
    event.key.scancode = SDL_SCANCODE_SPACE;
    require(SDL_PushEvent(&event), "queue callback button key down");
    event.type = SDL_EVENT_KEY_UP;
    require(SDL_PushEvent(&event), "queue callback button key up");
    event.type = SDL_EVENT_QUIT;
    require(SDL_PushEvent(&event), "queue callback test loop completion");
    require(callback_app->run() == 0, "dispatch callback through the public event loop");
}

/**
 * @brief Considers the call and reconciles the event source and type for different forms of the handler.
 * @param source The event or data source; not NULL, ownership remains with the application.
 * @param type The type of event of the current call that is being compared to the expected value.
 * @return No return value.
 */
static void record_event(tkui_widget *source, tkui_event_type type) noexcept
{
    ++active_state->calls;
    active_state->source_matches = source == active_state->source;
    active_state->type_matches = type == active_state->expected_type;
}

/**
 * @brief Accepts the modifiable wrapper of a C++ event and passes it for verification.
 * @param event A borrowed reference to the current call event; not retained after the handler.
 * @return No return value.
 */
static void receive_object_event(tactik::event &event) noexcept
{
    record_event(event.source().get(), event.type());
    if (event.type() == tactik::event_types::close)
    {
        event.cancel();
    }
}

/**
 * @brief Accepts the unchangeable wrapper of a C++ event and passes it for verification.
 * @param event A borrowed reference to the current call event; not retained after the handler.
 * @return No return value.
 */
static void receive_const_object_event(const tactik::event &event) noexcept
{
    record_event(event.source().get(), event.type());
}

/**
 * @brief Accepts a C variable event through the C++ wrapper.
 * @param event A borrowed reference to the current call event; not retained after the handler.
 * @return No return value.
 */
static void receive_native_event(tkui_event &event) noexcept
{
    record_event(event.source, event.type);
}

/**
 * @brief Accepts a C unchangeable event through the C++ wrapper.
 * @param event A borrowed reference to the current call event; not retained after the handler.
 * @return No return value.
 */
static void receive_const_native_event(const tkui_event &event) noexcept
{
    record_event(event.source, event.type);
}

/**
 * @brief Compares the source and type of the event delivered to the free function via the UTF-8 API.
 * @param event The borrowed reference to the button event before returning from the handler.
 * @return Returns nothing; writes the result to the current check state.
 */
static void receive_utf8_event(const tactik::utf8::event &event) noexcept
{
    record_event(event.source, event.type);
}

/** @brief A callable object with a C++ variable event to check the validity of the handler form. */
struct object_functor
{
    /**
     * @brief Passes the changing event to the general validation function.
     * @param event A borrowed reference to the current call event; not retained after the
     *     handler.
     * @return No return value.
     */
    void operator()(tactik::event &event) noexcept
    {
        receive_object_event(event);
    }
};

/** @brief An invariant callable with an invariant C++ event. */
struct const_object_functor
{
    /**
     * @brief Passes an unchangeable event from an unchangeable object.
     * @param event A borrowed reference to the current call event; not retained after the
     *     handler.
     * @return No return value.
     */
    void operator()(const tactik::event &event) const noexcept
    {
        receive_const_object_event(event);
    }
};

/** @brief A handler that allows invocation only through a modifiable reference to an existing object. */
struct lvalue_object_functor
{
    /**
     * @brief Accepts the event only when called through a reference to an existing object.
     * @param event A borrowed reference to the current call event; not retained after the
     *     handler.
     * @return No return value.
     */
    void operator()(tactik::event &event) & noexcept
    {
        receive_object_event(event);
    }
};

/** @brief A handler that allows invocation only through a non-modifiable reference to an existing object. */
struct const_lvalue_object_functor
{
    /**
     * @brief Accepts the event only when called through a fixed object reference.
     * @param event A borrowed reference to the current call event; not retained after the
     *     handler.
     * @return No return value.
     */
    void operator()(const tactik::event &event) const & noexcept
    {
        receive_const_object_event(event);
    }
};

/** @brief Causes a click and checks the number of events after the next handler is installed. */
/**
 * @brief Causes a click and checks the number of events after the next handler is installed.
 * @param button A live borrowed callback_window button; belongs to the logical tree.
 * @param callback The invoked object of the checked type; copied or moved on registration.
 * @param message Diagnostic message; non-NULL, null-complete string, ownership not passed.
 * @return No value is returned; violations of the conditions increase the error counter of the test.
 */
template <class Callback>
static void check_button_callback(tactik::widget button,
                                  Callback callback,
                                  const char *message) noexcept
{
    active_state->calls = 0;
    active_state->source_matches = false;
    active_state->type_matches = false;
    button.clear_status();
    /* The temporary handler is stored as an object, which is then called via lvalue. */
    button.on(static_cast<Callback &&>(callback));
    require(button.status() == TKUI_OK, "register a compatible callback");
    invoke_button(button);
    require(active_state->calls == 1 && active_state->source_matches && active_state->type_matches,
            message);
    require(button.off().status() == TKUI_OK, "remove a compatible callback");
}

/**
 * @brief Checks functions, unnamed functions, and objects with different acceptable call forms.
 * @param app Script application; active object in current thread, no ownership transfer.
 * @return No value is returned; violations of the conditions increase the error counter of the test.
 */
static void test_callbacks(tactik::application &app) noexcept
{
    auto window = app.create_window(L"C++ callback compatibility", 320, 200);
    auto button = window.root().button(L"Invoke callback");
    require(window && button, "create a window and button for callback compatibility");
    if (!window || !button)
    {
        return;
    }

    callback_app = &app;
    callback_window = &window;
    window.show();
    callback_state state = { button.get(), TKUI_CLICK, 0, false, false };
    active_state = &state;
    check_button_callback(
        button, receive_object_event, "a free function receives the object event");
    check_button_callback(
        button, receive_const_object_event, "a free function receives the const object event");
    check_button_callback(
        button, receive_native_event, "a free function receives the native event");
    check_button_callback(
        button, receive_const_native_event, "a free function receives the const native event");

    auto object_pointer = &receive_object_event;
    auto native_pointer = &receive_native_event;
    check_button_callback(button, object_pointer, "an object event function pointer is callable");
    check_button_callback(button, native_pointer, "a native event function pointer is callable");
    check_button_callback(button, object_functor(), "a mutable object functor is callable");
    check_button_callback(button, const_object_functor(), "a const object functor is callable");
    check_button_callback(button, lvalue_object_functor(), "an lvalue object functor is callable");
    check_button_callback(
        button, const_lvalue_object_functor(), "a const lvalue object functor is callable");

    check_button_callback(
        button,
        /**
         * @brief Processes the event and checks the status of the components and counters of the test.
         * @param event A borrowed reference to the current call event; not retained after the
         *     handler.
         * @return No return value.
         */
        [](tactik::event &event) noexcept
        {
            /* Check the transmission of the variable event C++ unnamed function. */
            receive_object_event(event);
        },
        "a noexcept lambda receives the object event");
    check_button_callback(
        button,
        /**
         * @brief Processes the event and checks the status of the components and counters of the test.
         * @param event A borrowed reference to the current call event; not retained after the
         *     handler.
         * @return No return value.
         */
        [](const tactik::event &event) noexcept
        {
            /* Check the transmission of the unchangeable C++ event of an unnamed function. */
            receive_const_object_event(event);
        },
        "a noexcept lambda receives the const object event");
    check_button_callback(
        button,
        /**
         * @brief Processes the event and checks the status of the components and counters of the test.
         * @param event A borrowed reference to the current call event; not retained after the
         *     handler.
         * @return No return value.
         */
        [](tkui_event &event) noexcept
        {
            /* Check the transmission of the variable event C of the nameless function. */
            receive_native_event(event);
        },
        "a noexcept lambda receives the native event");
    check_button_callback(
        button,
        /**
         * @brief Processes the event and checks the status of the components and counters of the test.
         * @param event A borrowed reference to the current call event; not retained after the
         *     handler.
         * @return No return value.
         */
        [](const tkui_event &event) noexcept
        {
            /* Check the transmission of the unchangeable event C of the nameless function. */
            receive_const_native_event(event);
        },
        "a noexcept lambda receives the const native event");

    button.on(receive_native_event);
    decltype(&receive_native_event) null_callback = nullptr;
    require(button.on(null_callback).status() == TKUI_ERROR_ARGUMENT,
            "a null function pointer reports an argument error");
    state.calls = 0;
    invoke_button(button);
    require(state.calls == 1, "a null function pointer preserves the registered callback");
    button.clear_status();
    require(button.off().status() == TKUI_OK, "remove the callback after a rejected null pointer");

    button.on_event(receive_object_event);
    require(button.status() == TKUI_OK, "explicit object binding accepts a free function");
    state.calls = 0;
    invoke_button(button);
    require(state.calls == 1 && state.source_matches && state.type_matches,
            "explicit object binding dispatches a free function");
    button.off();

    require(tactik::utf8::on_event(button, receive_utf8_event) == TKUI_OK,
            "UTF-8 binding accepts a free function");
    decltype(&receive_utf8_event) null_utf8_callback = nullptr;
    require(tactik::utf8::on_event(button, null_utf8_callback) == TKUI_ERROR_ARGUMENT,
            "UTF-8 binding rejects a null function pointer");
    state.calls = 0;
    invoke_button(button);
    require(state.calls == 1 && state.source_matches && state.type_matches,
            "rejecting a null UTF-8 callback preserves delivery to the free function");
    require(button.off().status() == TKUI_OK, "remove the UTF-8 callback");

    state.source = window.get();
    state.expected_type = TKUI_CLOSE;
    state.calls = 0;
    window.on(receive_object_event);
    require(window.status() == TKUI_OK, "a window accepts a free object callback");
    window.close();
    require(state.calls == 1 && state.source_matches && state.type_matches && window,
            "a free object callback cancels window closure");
    window.off();
    active_state = nullptr;
    callback_app = nullptr;
    callback_window = nullptr;
}

/**
 * @brief Checks for compatibility of previous method names of the component's minimum size.
 * @param app Script application; active object in current thread, no ownership transfer.
 * @return No value is returned; violations of the conditions increase the error counter of the test.
 */
static void test_minimum_sizes(tactik::application &app) noexcept
{
    auto window = app.create_window(L"Windows min macro compatibility", 320, 200);
    auto label = window.root().label(L"Minimum size");
    require(window && label, "create a label while the Windows min macro remains defined");
    if (!window || !label)
    {
        return;
    }

    const auto configured = label.minimum_size(100, 30);
    const auto settings = label.layout();
    require(configured.status() == TKUI_OK && settings.min_width == 100 &&
                settings.min_height == 30,
            "the minimum_size method configures minimum sizes beside the Windows macro");
#ifdef _WIN32
    require(min(9, 4) == 4, "the Windows min macro still works after configuring a widget");
#endif
}

/**
 * @brief Checks dates and fluent calendar after Windows headers in C++14 and C++17.
 * @param app Script application; active object in current thread, no ownership transfer.
 * @return No value is returned; violations of the conditions increase the error counter of the test.
 */
static void test_calendar_header_compatibility(tactik::application &app) noexcept
{
    auto window = app.create_window(L"Calendar header compatibility", 300, 320);
    tactik::date selected = { 2024, 2, 29 };
    auto calendar = window.root()
                        .calendar()
                        .range(nullptr, nullptr)
                        .date(selected)
                        .first_day_of_week(0)
                        .today_visible(false)
                        .view(tactik::calendar_views::years)
                        .locale(L"en-US");
    require(window && calendar && calendar.status() == TKUI_OK && calendar.date().year == 2024 &&
                calendar.date().month == 2 && calendar.date().day == 29 &&
                calendar.view() == tactik::calendar_views::years,
            "calendar setters compile and keep dates with Windows macros in C++14 and C++17");
#ifdef _WIN32
    require(min(9, 4) == 4, "the Windows min macro still works after configuring a calendar");
#endif
}

/**
 * @brief Checks the fluent switch after Windows headers in C++14 and C++17.
 * @param app Script application; active object in current thread, no ownership transfer.
 * @return No value is returned; violations of the conditions increase the error counter of the test.
 */
static void test_toggle_switch_header_compatibility(tactik::application &app) noexcept
{
    auto window = app.create_window(L"Toggle switch header compatibility", 320, 220);
    auto toggle = window.root()
                      .toggle_switch(L"Notifications")
                      .header(L"Alerts")
                      .is_on(true)
                      .on_content(L"Enabled")
                      .off_content(L"Disabled")
                      .text_align(TKUI_TEXT_LEFT)
                      .checked(false)
                      .focus_policy(TKUI_FOCUS_STRONG);
    require(window && toggle && toggle.status() == TKUI_OK && !toggle.is_on() &&
                !toggle.is_checked() && toggle.on_content().size() == 7 &&
                toggle.off_content().size() == 8 && toggle.header().size() == 6,
            "switch setters and getters work beside Windows macros in C++14 and C++17");
#ifdef _WIN32
    require(min(9, 4) == 4, "the Windows min macro still works after configuring a toggle switch");
#endif
}

/**
 * @brief Creates the application, performs checks, and returns the completion code.
 * @return 0 if all checks are successful; 1 if errors have been recorded.
 */
static int run_tests() noexcept
{
    tactik::application app;
    require(static_cast<bool>(app), "create an application for C++ compatibility checks");
    if (!app)
    {
        return 1;
    }

    test_callbacks(app);
    test_minimum_sizes(app);
    test_calendar_header_compatibility(app);
    test_toggle_switch_header_compatibility(app);
#ifdef _WIN32
    require(HeapValidate(GetProcessHeap(), 0, nullptr) != FALSE,
            "callback compatibility checks preserve the process heap");
#endif
    if (!failures)
    {
        write_text("C++ callback and Windows header compatibility checks passed.\r\n");
    }
    return failures ? 1 : 0;
}

/**
 * @brief Performs checks and exits the process with code that reflects the results of the checks.
 * @return Exit code: 0 for success, non-zero for failure.
 */
int main(void)
{
    return static_cast<int>(run_tests());
}
