/** @file test_cpp_combo.cpp @brief Checks C++14 API extensions and ComboBox insertion policies. */
#include "tactik/tui.hpp"
#include <cstdio>
#include <cwchar>
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#endif
#include <type_traits>

static_assert(noexcept(static_cast<tactik::combo_box *>(nullptr)->completion()),
              "Reading combo completion does not throw");
static_assert(noexcept(static_cast<tactik::combo_box *>(nullptr)->insert_policy()),
              "Reading combo insert policy does not throw");
static_assert(std::is_same<decltype(static_cast<tactik::combo_box *>(nullptr)->completion(
                               tactik::combo_completions::inline_text)),
                           tactik::combo_box>::value,
              "Completion preserves the typed fluent view");
static_assert(std::is_same<decltype(static_cast<tactik::combo_box *>(nullptr)->insert_policy(
                               tactik::combo_insert_policies::bottom)),
                           tactik::combo_box>::value,
              "Insertion preserves the typed fluent view");

/** @brief Number of verification conditions breached. */
static int failures;

/**
 * @brief Deduces the CRT explanation of the broken condition.
 * @param condition Condition of verification; false increases the number of errors.
 * @param message ASCII string with zero; not NULL, ownership is not passed.
 * @return Returns nothing; writes a message on error and increases failures.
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
 * @brief Checks for typed and common references, default values, and error saving.
 * @param app The active application of the current thread; ownership is not transferred.
 * @return Nothing returns; failures increase failures.
 */
static void test_combo(tactik::application &app) noexcept
{
    auto window = app.create_window(L"C++ combo", 320, 180);
    auto combo = window.root().combo_box();
    require(window && combo, "create combo window");
    if (!window || !combo)
    {
        return;
    }
    require(combo.completion() == tactik::combo_completions::none &&
                combo.insert_policy() == tactik::combo_insert_policies::none,
            "new completion and insertion are disabled");
    auto configured = combo.editable(true)
                          .completion(tactik::combo_completions::inline_text)
                          .insert_policy(tactik::combo_insert_policies::alphabetical);
    require(configured && configured.completion() == tactik::combo_completions::inline_text &&
                configured.insert_policy() == tactik::combo_insert_policies::alphabetical,
            "typed fluent setters preserve their values");
    tactik::widget generic = combo;
    generic.combo_completion(tactik::combo_completions::none)
        .combo_insert_policy(tactik::combo_insert_policies::replace_current);
    require(generic.combo_completion() == tactik::combo_completions::none &&
                combo.insert_policy() == tactik::combo_insert_policies::replace_current,
            "generic and typed views share combo settings");
    combo.completion(static_cast<tactik::combo_completion>(99));
    require(combo.status() == tactik::status_codes::error_argument &&
                combo.completion() == tactik::combo_completions::none,
            "invalid completion preserves configuration and fluent error");
    combo.insert_policy(tactik::combo_insert_policies::bottom);
    require(combo.status() == tactik::status_codes::error_argument &&
                combo.insert_policy() == tactik::combo_insert_policies::bottom,
            "a successful setter preserves the first fluent error");
    window.destroy();
}

/**
 * @brief Runs C++14 checks and finishes the process using CRT.
 * @return Exit code: 0 for success, non-zero for failure.
 */
int main(void)
{
    {
        tactik::application app;
        require(static_cast<bool>(app), "create application");
        if (app)
        {
            test_combo(app);
        }
    }
#ifdef _WIN32
    /* Advanced system stack checking is available only for Windows. */
    require(HeapValidate(GetProcessHeap(), 0, nullptr) != FALSE, "heap remains valid");
#endif
    return failures ? 1U : 0U;
}
