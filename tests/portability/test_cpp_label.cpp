/** @file test_cpp_label.cpp @brief Checks typed Label C++14 and independent snapshot selection. */
#include "tactik/tui.hpp"
#include <cstdio>
#include <cwchar>
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#endif

static_assert(noexcept(static_cast<tactik::label *>(nullptr)->selectable(true)),
              "Label selection works without exceptions");
static_assert(noexcept(static_cast<tactik::label *>(nullptr)->selected_text()),
              "Label snapshots work without exceptions");

/** @brief Number of outstanding audits. */
static int failures;

/**
 * @brief Logs a violation of the condition being tested.
 * @param condition Expected condition; false increases the number of errors.
 * @param message Diagnostic string with zero; not nullptr, borrowed.
 * @return Returns nothing; writes the error explanation to the standard output.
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
 * @brief Checks the typed and common shell and snapshot lifetime of the selection.
 * @return Exit code: 0 for success, non-zero for failure.
 */
int main(void)
{
    tactik::application app;
    auto window = app.create_window(L"C++ selectable label", 320, 180);
    auto label = window.root().label(L"a\U0001f600"
                                     L"bc");
    require(window && label, "create label");
    if (!window || !label)
    {
        return 1;
    }
    require(!label.selectable(), "selection is disabled by default");
    label.selectable(true).selection(2, 3).focus_policy(TKUI_FOCUS_STRONG);
    require(label.status() == TKUI_OK && label.selectable(), "typed fluent selection");
    int start = -1;
    int end = -1;
    require(label.get_selection(&start, &end) == TKUI_OK && start == 1 && end == 3,
            "surrogate-safe selection");
    wchar_t small[1] = { L'x' };
    require(label.get_selected_text(small, 1) == std::wcslen(L"\U0001f600") + 1 && small[0] == L'x',
            "small buffer remains unchanged");
    auto snapshot = label.selected_text();
    require(snapshot && std::wcscmp(snapshot.c_str(), L"\U0001f600") == 0,
            "selected text snapshot owns platform wchar_t");
    tactik::widget generic = label;
    generic.label_selection(4, 1);
    require(generic.label_get_selection(&start, &end) == TKUI_OK && start == 1 && end == 4 &&
                generic.label_selectable(),
            "generic widget label selection");
    auto second = generic.label_selected_text();
    label.text(L"new").selectable(false);
    require(!label.selectable() && snapshot && second &&
                std::wcscmp(snapshot.c_str(), L"\U0001f600") == 0,
            "snapshots survive text and mode changes");
    window.destroy();
    require(snapshot && second &&
                std::wcscmp(second.c_str(),
                            L"\U0001f600"
                            L"b") == 0,
            "snapshots survive destruction");
    tactik::widget missing;
    auto failed = missing.label_selected_text();
    require(!failed && failed.status() == TKUI_ERROR_ARGUMENT, "missing label snapshot error");
    return static_cast<int>(failures);
}
