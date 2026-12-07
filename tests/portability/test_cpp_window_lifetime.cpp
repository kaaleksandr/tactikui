/**
 * @file
 * @brief Checks window ownership, sequence configuration, and C++ handler lifetime.
 */
#include "tactik/tui.hpp"
#include <cstdio>
#include "../tkui_test_hooks.h"

/**
 * @brief Selects a short result if the type allows copying.
 * @param <unnamed> An unnamed overload priority flag; the value is not used.
 * @return The char type is used to indicate the available copy constructor.
 * @tparam Type The type of which the copyability is being tested.
 * @note The check uses C++14 substitution rules without the standard library.
 */
template <class Type>
static auto copy_constructible(int) -> decltype(Type(*static_cast<const Type *>(nullptr)), char());
/**
 * @brief Selects a long result if the type being tested cannot be duplicated.
 * @param ... Unnamed failover arguments; values are not used.
 * @return The long type is used to indicate a missing copy constructor.
 */
template <class>
static long copy_constructible(...);
/**
 * @brief Selects a short result if the type allows copy assignment.
 * @param <unnamed> An unnamed overload priority flag; the value is not used.
 * @return The char type is used to indicate that the copy assignment is available.
 * @tparam Type The type that is being tested for assignment.
 */
template <class Type>
static auto copy_assignable(int)
    -> decltype(*static_cast<Type *>(nullptr) = *static_cast<const Type *>(nullptr), char());
/**
 * @brief Selects a long result if copy mapping of the type being tested is not available.
 * @param ... Unnamed failover arguments; values are not used.
 * @return The long type indicates that the copy is not assigned.
 */
template <class>
static long copy_assignable(...);
static_assert(sizeof(copy_constructible<tactik::window>(0)) == sizeof(long),
              "A window must have one owner");
static_assert(sizeof(copy_assignable<tactik::window>(0)) == sizeof(long),
              "Window ownership cannot be copied");
static_assert(noexcept(tactik::window(
                  static_cast<tactik::window &&>(*static_cast<tactik::window *>(nullptr)))),
              "Window ownership transfer cannot throw");

/** @brief The number of conditions violated regardless of the assembly mode. */
static int failures;

/**
 * @brief It takes into account the violation and outputs the diagnostics by means of CRT.
 * @param condition Condition to be tested; false increases failures.
 * @param message Borrowing ASCII string with zero, not NULL.
 * @return Returns nothing; updates the counter and stderr on failure.
 */
static void require(bool condition, const char *message) noexcept
{
    if (!condition)
    {
        ++failures;
        std::fprintf(stderr, "FAIL: %s\n", message);
    }
}

/** @brief Results of re-assignation of owner from the handler data shredder. */
struct window_cleanup_state
{
    tactik::application *app;
    tactik::window *owner;
    tactik::window *source;
    tkui_window *observed_owner;
    tkui_window *observed_source;
    tkui_window *replacement;
    int destroyed;
};

/** @brief Creates a new window with the same owner when the handler data is released. */
struct replacing_window_cleanup
{
    window_cleanup_state *state;

    /**
     * @brief Preserves results and ownership that live longer than the handler.
     * @param value The state and counters of the script; not NULL, belong to the calling code.
     * @return The value is not returned; an object is created with the state and ownership specified.
     */
    explicit replacing_window_cleanup(window_cleanup_state *value) noexcept
        : state(value)
    {
    }

    /**
     * @brief Assigns the task of replacing the window to exactly one instance of the handler.
     * @param other The original object of the move; its ownership is transferred to the current object.
     * @return The value is not returned; an object is created with the state and ownership specified.
     */
    replacing_window_cleanup(replacing_window_cleanup &&other) noexcept
        : state(other.state)
    {
        other.state = nullptr;
    }

    /**
     * @brief Reads the published state of the owners and assigns a window instead of a closed one.
     * @return The value is not returned; the state of the object is released.
     */
    ~replacing_window_cleanup() noexcept
    {
        if (state)
        {
            ++state->destroyed;
            state->observed_owner = state->owner->get();
            state->observed_source = state->source ? state->source->get() : nullptr;
            auto replacement = state->app->create_window(L"cleanup replacement", 320, 240);
            state->replacement = replacement.get();
            *state->owner = static_cast<tactik::window &&>(replacement);
        }
    }

    /**
     * @brief Does not change the event: only the release of its own data is checked.
     * @param <unnamed> The current call event; data is not used by the handler.
     * @return No return value.
     */
    void operator()(tkui_event &) noexcept
    {
    }
};

/**
 * @brief Checks the transfer of the window without copying and the destruction of the previous window when assigning.
 * @param app The application in which the tested windows are created.
 * @return No value is returned; violations of the conditions increase the error counter of the test.
 */
static void test_move(tactik::application &app) noexcept
{
    tkui_window *surviving_handle = nullptr;
    {
        auto first = app.create_window(L"move target", 320, 240);
        auto second = app.create_window(L"move source", 320, 240);
        require(first && second, "create windows for move ownership");
        if (!first || !second)
        {
            return;
        }
        tkui_window *retired_handle = first.get();
        surviving_handle = second.get();
        require(!first.is_visible() && !second.is_visible(), "tests never show native windows");
        first = static_cast<tactik::window &&>(second);
        require(tkui_window_root(retired_handle) == nullptr,
                "move assignment closes the previous window");
        require(first.get() == surviving_handle && tkui_window_root(surviving_handle) != nullptr,
                "move assignment preserves the transferred window");
        require(!second && second.get() == nullptr, "move assignment empties its source");
        tactik::window third(static_cast<tactik::window &&>(first));
        require(!first && first.get() == nullptr, "move construction empties its source");
        require(third.get() == surviving_handle, "move construction preserves identity");
    }
    require(tkui_window_root(surviving_handle) == nullptr,
            "only the final owner destroys the transferred window");
}

/**
 * @brief Checks whether to save the window assigned to the owner from the destructor when close().
 * @param app The application that creates the closing window and its replacement.
 * @return No value is returned; violations of the conditions increase the error counter of the test.
 */
static void test_reentrant_close(tactik::application &app) noexcept
{
    window_cleanup_state state = {};
    auto owner = app.create_window(L"reentrant close", 320, 240);
    require(static_cast<bool>(owner), "create window for reentrant close");
    if (!owner)
    {
        return;
    }
    tkui_window *retired = owner.get();
    state.app = &app;
    state.owner = &owner;
    owner.on(replacing_window_cleanup(&state));
    require(owner.status() == TKUI_OK && state.destroyed == 0,
            "register the reentrant close cleanup");
    if (owner.status() != TKUI_OK || state.destroyed != 0)
    {
        return;
    }

    owner.close();
    require(state.destroyed == 1 && state.observed_owner == nullptr,
            "close empties its owner before running the capture destructor");
    require(tkui_native_handle(retired) == nullptr,
            "reentrant close destroys the original native window");
    require(state.replacement && tkui_window_root(state.replacement) != nullptr &&
                owner.get() == state.replacement,
            "close preserves ownership assigned by the capture destructor");

    owner.close();
    require(!owner && owner.get() == nullptr && tkui_window_root(state.replacement) == nullptr,
            "the replacement remains reachable and can be closed by its owner");
    require(state.destroyed == 1, "reentrant close destroys the original capture once");
}

/**
 * @brief Checks the state of owners and the retention of substitution when assignment is
 *     recalled from the handler.
 * @param app The application in which the previous, transferred, and new windows are created.
 * @return No value is returned; violations of the conditions increase the error counter of the test.
 */
static void test_reentrant_move_assignment(tactik::application &app) noexcept
{
    window_cleanup_state state = {};
    {
        auto owner = app.create_window(L"reentrant move target", 320, 240);
        auto source = app.create_window(L"reentrant move source", 320, 240);
        require(owner && source, "create windows for reentrant move assignment");
        if (!owner || !source)
        {
            return;
        }
        tkui_window *retired = owner.get();
        tkui_window *incoming = source.get();
        state.app = &app;
        state.owner = &owner;
        state.source = &source;
        owner.on(replacing_window_cleanup(&state));
        require(owner.status() == TKUI_OK && state.destroyed == 0,
                "register the reentrant move cleanup");
        if (owner.status() != TKUI_OK || state.destroyed != 0)
        {
            return;
        }

        /* Clearing the old window will re-assign owner; the external call must retain this substitution. */
        owner = static_cast<tactik::window &&>(source);
        require(state.destroyed == 1 && state.observed_owner == incoming &&
                    state.observed_source == nullptr && source.get() == nullptr,
                "move assignment publishes the transfer before running capture destructors");
        require(
            tkui_native_handle(retired) == nullptr && tkui_native_handle(incoming) == nullptr,
            "cleanup can replace the transferred window without leaving either old window alive");
        require(state.replacement && tkui_window_root(state.replacement) != nullptr &&
                    owner.get() == state.replacement,
                "move assignment preserves ownership assigned by the capture destructor");
    }
    require(state.destroyed == 1 && state.replacement &&
                tkui_window_root(state.replacement) == nullptr,
            "RAII destruction closes the window assigned during move cleanup");
}

/**
 * @brief The owner destroyer closes the substitution created when the handler is released.
 * @param app Script application; active object in current thread, no ownership transfer.
 * @return No value is returned; violations of the conditions increase the error counter of the test.
 */
static void test_reentrant_destruction(tactik::application &app) noexcept
{
    window_cleanup_state state = {};
    tkui_window *retired = nullptr;
    {
        auto owner = app.create_window(L"reentrant destruction", 320, 240);
        require(static_cast<bool>(owner), "create window for reentrant destruction");
        if (!owner)
        {
            return;
        }
        retired = owner.get();
        state.app = &app;
        state.owner = &owner;
        owner.on(replacing_window_cleanup(&state));
        require(owner.status() == TKUI_OK && state.destroyed == 0,
                "register the reentrant destruction cleanup");
        if (owner.status() != TKUI_OK || state.destroyed != 0)
        {
            return;
        }
    }
    require(state.destroyed == 1 && state.observed_owner == nullptr,
            "destruction empties its owner before running the capture destructor");
    require(tkui_native_handle(retired) == nullptr,
            "destruction closes the original native window");
    require(state.replacement && tkui_window_root(state.replacement) == nullptr,
            "destruction closes the replacement without waiting for application destruction");
}

/**
 * @brief Checks move/reentry of owners and release of all tracked C resources.
 * @return 0 on success, otherwise 1; the attachment is destroyed before the allocation balance is checked.
 */
int main()
{
    const std::size_t before = tkui_test_live_allocations();
    {
        tactik::application app;
        require(static_cast<bool>(app), "create lifetime test application");
        if (app)
        {
            test_move(app);
            test_reentrant_close(app);
            test_reentrant_move_assignment(app);
            test_reentrant_destruction(app);
        }
    }
    require(tkui_test_live_allocations() == before, "C++ reentrant owners release all C resources");
    return failures ? 1 : 0;
}
