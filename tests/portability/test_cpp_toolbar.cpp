/** @file test_cpp_toolbar.cpp @brief Tests of the C++14/C++17 typed command panel. */
#include "tactik/tui.hpp"
#include <cstdio>
#include <cwchar>
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#endif

/** @brief A general case of type equality checking without a standard execution library. */
template <class First, class Second>
struct same_type
{
    static constexpr bool value = false;
};

/** @brief Matching types select the true check variant. */
template <class Type>
struct same_type<Type, Type>
{
    static constexpr bool value = true;
};

/* Expressions are not executed: factories and configurations are required to preserve a specific type. */
static_assert(
    same_type<decltype(tactik::widget().tool_bar()), tactik::tool_bar>::value &&
        same_type<decltype(tactik::column_layout().tool_bar()), tactik::tool_bar>::value &&
        same_type<decltype(tactik::row_layout().tool_bar()), tactik::tool_bar>::value &&
        same_type<decltype(tactik::tool_bar().fill_width().padding(4).gap(2)),
                  tactik::tool_bar>::value,
    "Toolbar factories and fluent setup preserve the concrete component type");
static_assert(
    same_type<decltype(tactik::tool_bar().button(L"Command")), tactik::button>::value &&
        same_type<decltype(tactik::tool_bar().menu()), tactik::menu>::value &&
        same_type<decltype(tactik::tool_bar().overflow_button()), tactik::button>::value &&
        same_type<decltype(tactik::tool_bar().add_separator()), tactik::widget>::value &&
        same_type<decltype(tactik::tool_bar().show_overflow()), tactik::tool_bar>::value,
    "Toolbar factories expose typed commands, flyouts and a borrowed overflow button");
static_assert(noexcept(tactik::widget().tool_bar()) &&
                  noexcept(tactik::tool_bar().add_separator()) &&
                  noexcept(tactik::tool_bar().show_overflow()) &&
                  noexcept(tactik::button().overflow(tactik::tool_bar_overflows::always)),
              "Toolbar operations do not require exceptions");

/** @brief The number of conditions broken determines the test completion code. */
static int failures;

/**
 * @brief Registers the condition violation and prints the explanation by means of CRT.
 * @param condition Expected condition; false increases the number of errors.
 * @param message Not NULL; borrowed ASCII string with a zero at the end.
 * @return The value is not returned; failure increases failures.
 */
static void require(bool condition, const char *message) noexcept
{
    if (!condition)
    {
        ++failures;
        std::fprintf(stderr, "FAIL: %s\n", message);
    }
}

/**
 * @brief Checks the general transport rules and the error independence of the copies of a specific button.
 * @tparam Button Button type with general overflow configuration and custom chain typing.
 * @param button A non-proprietary reference to the direct child of the active panel of the current thread.
 * @return The value is not returned; contract violations increase failures.
 */
template <class Button>
static void check_button_overflow(Button button) noexcept
{
    static_assert(
        same_type<decltype(button.overflow(TKUI_TOOL_BAR_OVERFLOW_ALWAYS)), Button>::value,
        "Overflow configuration preserves each concrete button type");
    static_assert(noexcept(button.overflow()), "Reading overflow policy does not throw");

    require(button && button.overflow() == tactik::tool_bar_overflows::as_needed,
            "Every command begins with the as-needed overflow policy");
    button.overflow(tactik::tool_bar_overflows::never);
    require(button.status() == TKUI_OK && button.overflow() == tactik::tool_bar_overflows::never,
            "Typed commands round trip the never-overflow policy");
    button.overflow(tactik::tool_bar_overflows::always);
    require(button.status() == TKUI_OK && button.overflow() == tactik::tool_bar_overflows::always,
            "Typed commands round trip the always-overflow policy");

    const auto clean = button;
    const auto invalid = button.overflow(static_cast<tkui_tool_bar_overflow>(99))
                             .overflow(tactik::tool_bar_overflows::as_needed);
    require(button.status() == TKUI_ERROR_ARGUMENT && invalid.status() == TKUI_ERROR_ARGUMENT &&
                clean.status() == TKUI_OK &&
                button.overflow() == tactik::tool_bar_overflows::as_needed,
            "A failed policy survives successful configuration without changing clean copies");
    button.clear_status();
    require(button.status() == TKUI_OK,
            "Clearing the remembered error permits further typed command setup");
}

/**
 * @brief Checks panel factories, command family, menus, and universal link compatibility.
 * @param app The active application of the current thread; ownership is not transferred.
 * @return The value is not returned; contract violations increase failures.
 */
static void test_tool_bar_views(tactik::application &app) noexcept
{
    auto window = app.create_window(L"C++ toolbar", 600, 260);
    auto root = window.root().column_layout().fill().padding(8).gap(6);
    auto bar = root.tool_bar().fill_width().height(40).padding(4).gap(2);
    auto button = bar.button(L"Command");
    auto repeat = bar.repeat_button(L"Repeat");
    auto hyperlink = bar.hyperlink_button(L"Link");
    auto drop_down = bar.drop_down_button(L"Menu");
    auto split = bar.split_button(L"Split");
    auto toggle_split = bar.toggle_split_button(L"Toggle menu");
    auto toggle = bar.toggle_button(L"Toggle");
    auto separator = bar.add_separator();
    auto menu = bar.menu();
    require(window && root && bar && button && repeat && hyperlink && drop_down && split &&
                toggle_split && toggle && separator && menu,
            "Typed toolbar creates each supported command, separator and attached flyout");
    if (!window || !root || !bar || !button || !repeat || !hyperlink || !drop_down || !split ||
        !toggle_split || !toggle || !separator || !menu)
    {
        return;
    }

    require(bar.kind() == tactik::widget_kinds::tool_bar &&
                separator.kind() == tactik::widget_kinds::spacer &&
                root.find<tactik::tool_bar>(bar.id()).get() == bar.get() &&
                app.find<tactik::tool_bar>(bar.id()).get() == bar.get(),
            "Typed kind checks and stable-ID lookup retain toolbar identity");
    const auto wrong = tactik::tool_bar(button.as_widget());
    require(!wrong && wrong.status() == TKUI_ERROR_ARGUMENT,
            "The toolbar view rejects a button of the wrong component kind");

    check_button_overflow(button);
    check_button_overflow(repeat);
    check_button_overflow(hyperlink);
    check_button_overflow(drop_down);
    check_button_overflow(split);
    check_button_overflow(toggle_split);
    check_button_overflow(toggle);

    auto item = tactik::make_menu_item();
    item.text = L"Nested action";
    item.command_id = 7;
    require(menu.add_item(item) >= 0, "Toolbar owns flyouts without treating them as commands");
    drop_down.menu(menu);
    require(drop_down.menu().get() == menu.get() && drop_down.status() == TKUI_OK,
            "A typed toolbar command accepts the toolbar-owned flyout");

    tactik::widget generic = bar;
    auto second_separator = generic.tool_bar_add_separator();
    tactik::widget generic_button = button;
    generic_button.tool_bar_item_overflow(tactik::tool_bar_overflows::never);
    require(second_separator && second_separator.kind() == TKUI_SPACER &&
                generic_button.tool_bar_item_overflow() == tactik::tool_bar_overflows::never &&
                button.overflow() == tactik::tool_bar_overflows::never,
            "Generic toolbar operations share state with typed command views");

    auto standalone = root.button(L"Outside toolbar");
    standalone.overflow(tactik::tool_bar_overflows::always);
    separator.tool_bar_item_overflow(tactik::tool_bar_overflows::always);
    require(standalone.status() == TKUI_ERROR_ARGUMENT && separator.status() == TKUI_ERROR_ARGUMENT,
            "Overflow configuration rejects foreign buttons and decorative separators");

    const auto missing = tactik::widget().tool_bar();
    const auto missing_separator = tactik::tool_bar().add_separator();
    require(!missing && missing.status() == TKUI_ERROR_ARGUMENT && !missing_separator &&
                missing_separator.status() == TKUI_ERROR_ARGUMENT,
            "Factories preserve argument errors on empty non-owning parent views");
}

/**
 * @brief Tests the actual overflow reading, service button and error saving panel.
 * @param app The active application of the current thread; ownership is not transferred.
 * @return The value is not returned; contract violations increase failures.
 */
static void test_tool_bar_overflow(tactik::application &app) noexcept
{
    auto window = app.create_window(L"C++ toolbar overflow", 500, 180);
    auto bar = window.root().tool_bar().width(440).height(40).padding(4).gap(4);
    auto pinned = bar.button(L"Pinned").width(90).overflow(tactik::tool_bar_overflows::never);
    auto automatic = bar.button(L"Automatic").width(110);
    auto secondary =
        bar.toggle_button(L"Secondary").width(110).overflow(tactik::tool_bar_overflows::always);
    require(window && bar && pinned && automatic && secondary,
            "Create typed toolbar commands with independent overflow rules");
    if (!window || !bar || !pinned || !automatic || !secondary)
    {
        return;
    }

    /* The visibility of the child button takes into account the parent window that is hidden before being displayed. */
    window.show();
    window.update_layout();
    auto more = bar.overflow_button();
    require(more && more.kind() == TKUI_BUTTON && more.is_visible() && bar.overflow_count() == 1 &&
                bar.as_widget().tool_bar_overflow_count() == 1 &&
                bar.as_widget().tool_bar_overflow_button().get() == more.get(),
            "Typed overflow readback exposes the borrowed button and always-overflow command");

    bar.width(180);
    window.update_layout();
    require(bar.overflow_count() == 2 && pinned.bounds().width > 0,
            "Narrowing the toolbar moves automatic commands while preserving pinned commands");
    bar.width(440);
    window.update_layout();
    require(bar.overflow_count() == 1 && automatic.bounds().width > 0,
            "Widening the toolbar restores automatic commands without changing their policy");

    const auto opened = bar.show_overflow();
    require(opened.get() == bar.get() && opened.status() == TKUI_OK && bar.status() == TKUI_OK,
            "Opening overflow through the typed toolbar preserves its component type and status");

    /* Hiding the panel closes the menu; a subsequent error should survive the panel's display. */
    bar.visible(false);
    auto hidden = bar.show_overflow().visible(true);
    require(hidden.status() == TKUI_ERROR_ARGUMENT && bar.status() == TKUI_ERROR_ARGUMENT,
            "A failed overflow opening remains recorded after successful visibility changes");
    bar.clear_status();
    require(bar.status() == TKUI_OK, "Toolbar status can be cleared after a rejected opening");
}

/**
 * @brief Performs typed checks and terminates the process without the standard library.
 * @return Exit code: 0 for success, non-zero for failure.
 */
int main(void)
{
    {
        tactik::application app;
        require(static_cast<bool>(app), "Create application");
        if (app)
        {
            test_tool_bar_views(app);
            test_tool_bar_overflow(app);
        }
    }
#ifdef _WIN32
    /* Advanced system stack checking is available only for Windows. */
    require(HeapValidate(GetProcessHeap(), 0, nullptr) != FALSE,
            "Non-owning toolbar views preserve heap integrity");
#endif
    return failures ? 1 : 0;
}
