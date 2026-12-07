/** @file @brief Checks of typed separator and C++14/C++17 configuration chains. */
#include "tactik/tui.hpp"
#include <cstdio>
#include <cwchar>
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#endif

/** @brief General type matching without dependence on the standard library. */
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

/* Type expressions are not executed: factories and chains must retain the component type. */
static_assert(
    same_type<decltype(static_cast<tactik::widget *>(nullptr)->splitter()),
              tactik::splitter>::value &&
        same_type<decltype(static_cast<tactik::column_layout *>(nullptr)->splitter(TKUI_VERTICAL)),
                  tactik::splitter>::value &&
        same_type<decltype(static_cast<tactik::splitter *>(nullptr)
                               ->fill()
                               .padding(4)
                               .orientation(TKUI_VERTICAL)
                               .position(90)
                               .minimum_sizes(20, 30)
                               .thickness(9)),
                  tactik::splitter>::value,
    "Splitter factories and setup preserve the concrete component type");
static_assert(noexcept(static_cast<tactik::splitter *>(nullptr)->position(50)) &&
                  noexcept(static_cast<tactik::splitter *>(nullptr)->minimum_sizes(1, 2)) &&
                  noexcept(static_cast<tactik::widget *>(nullptr)->splitter()),
              "Splitter setup and factories do not require exceptions");

/** @brief The number of conditions violated determines the process exit code. */
static int failures;

/**
 * @brief Registers the condition violation and prints the explanation by means of CRT.
 * @param condition Expected condition; false increases the number of errors.
 * @param message Not NULL; borrowed ASCII string with a zero at the end.
 * @return Returns nothing; error increases failures.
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
 * @brief Checks typed factories, error retention and actual panel breakdown.
 * @param app The active application of the current thread; ownership is not transferred.
 * @return Nothing returns; breaches of contract increase failures.
 */
static void test_splitter(tactik::application &app) noexcept
{
    auto window = app.create_window(L"C++ splitter", 500, 320);
    auto splitter = window.root().splitter().width(300).height(120).padding(0);
    auto first = splitter.column_layout().fill().padding(0);
    auto second = splitter.column_layout().fill().padding(0);
    auto editor = first.edit_line(L"Editable native field").fill_width();
    auto action = second.button(L"Inspector action");
    require(window && splitter && first && second && editor && action,
            "create a typed splitter and two independent content panels");
    if (!window || !splitter || !first || !second || !editor || !action)
    {
        return;
    }
    require(splitter.orientation() == TKUI_HORIZONTAL && splitter.position() == TKUI_AUTO &&
                splitter.thickness() == 8 && splitter.minimum_size(0) == 0 &&
                splitter.minimum_size(1) == 0,
            "default splitter settings round trip through typed getters");
    splitter.position(85).minimum_sizes(20, 30).thickness(10);
    require(splitter.status() == TKUI_OK && splitter.position() == 85 &&
                splitter.minimum_size(0) == 20 && splitter.minimum_size(1) == 30 &&
                splitter.thickness() == 10,
            "typed setup preserves independent position, minima and handle thickness");
    window.show();
    const auto a = first.bounds();
    const auto b = second.bounds();
    require(a.width == 85 && b.x == a.x + a.width + 10 && a.y == b.y && a.height == b.height &&
                splitter.actual_position() == 85,
            "actual panel bounds agree with the configured split in DIP");

    auto clean = splitter;
    auto invalid = splitter.thickness(0).position(92);
    require(invalid.status() == TKUI_ERROR_ARGUMENT && splitter.status() == TKUI_ERROR_ARGUMENT &&
                clean.status() == TKUI_OK && splitter.thickness() == 10 &&
                splitter.position() == 92,
            "failed setup preserves the setting and each copied wrapper remembers its own error");
    splitter.clear_status();
    splitter.minimum_sizes(-1, 50);
    require(splitter.status() == TKUI_ERROR_ARGUMENT && splitter.minimum_size(0) == 20 &&
                splitter.minimum_size(1) == 30,
            "invalid minimum sizes reject both values atomically");
    splitter.clear_status();

    tactik::widget generic = splitter;
    generic.splitter_orientation(TKUI_VERTICAL)
        .splitter_position(40)
        .splitter_minimum_sizes(10, 15)
        .splitter_thickness(7);
    require(generic.status() == TKUI_OK && generic.splitter_orientation() == TKUI_VERTICAL &&
                generic.splitter_position() == 40 && generic.splitter_actual_position() == 40 &&
                generic.splitter_minimum_size(0) == 10 && generic.splitter_minimum_size(1) == 15 &&
                generic.splitter_thickness() == 7,
            "the generic facade configures and reads the same splitter state");
    require(app.find<tactik::splitter>(splitter.id()) && generic.as<tactik::splitter>() &&
                !generic.as<tactik::grid_layout>(),
            "typed lookup and checked casts preserve the splitter kind");
    auto third = splitter.button(L"Third pane");
    require(!third && third.status() == TKUI_ERROR_ARGUMENT,
            "the typed container rejects a third direct content child");
    auto inherited = generic.splitter_position(-9).column_layout();
    require(!inherited && inherited.status() == TKUI_ERROR_ARGUMENT,
            "child creation preserves the first error and enforces the two-pane limit");
    first.visible(false);
    require(second.bounds().height == splitter.bounds().height && splitter.position() == 40,
            "hiding a pane expands its sibling while retaining the requested position");
    first.visible(true);
    require(first.bounds().height == 40 && second.bounds().y == first.bounds().y + 47,
            "showing the pane restores the configured vertical split");
}

/**
 * @brief Checks for empty references and runs separator wrapping checks.
 * @return Exit code: 0 for success, non-zero for failure.
 */
int main(void)
{
    tactik::splitter missing;
    require(!missing && missing.status() == TKUI_ERROR_ARGUMENT &&
                missing.orientation() == TKUI_HORIZONTAL && missing.position() == TKUI_AUTO &&
                missing.actual_position() == 0 && missing.minimum_size(0) == 0 &&
                missing.thickness() == 0 && !tactik::widget().splitter(),
            "empty generic and typed references fail without creating a splitter");
    tactik::application app;
    require(static_cast<bool>(app), "create the application for C++ splitter checks");
    if (app)
    {
        test_splitter(app);
    }
#ifdef _WIN32
    /* Advanced system stack checking is available only for Windows. */
    require(HeapValidate(GetProcessHeap(), 0, nullptr) != FALSE,
            "splitter wrappers preserve the process heap");
#endif
    return static_cast<int>(failures);
}
