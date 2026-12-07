/**
 * @file
 * @brief C++14 checks for general field checks, error snapshots, and input completion reasons.
 */
#include "tactik/tui.hpp"
#include <cstdio>
#include <cwchar>
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#endif

static_assert(noexcept(static_cast<tactik::edit_line *>(nullptr)->validate()),
              "Validation does not require exceptions");
static_assert(noexcept(static_cast<tactik::column_layout *>(nullptr)->validate_form()),
              "Form validation does not require exceptions");
static_assert(noexcept(static_cast<tactik::edit_line *>(nullptr)->text_validation_rules()),
              "Copied validation rules do not require exceptions");

/** @brief Number of conditions not met during the verification. */
static int failures;

/**
 * @brief Writes a diagnostic message for a broken test condition.
 * @param condition Condition to be tested; false increases the number of errors.
 * @param message ASCII string with zero; not NULL, ownership remains with the calling code.
 * @return The value is not returned; the failures counter is changed.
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
 * @brief Checks for field and checkbox failures, message copying, and mixed form order.
 * @param app current thread application; active, ownership is not transferred.
 * @return No value is returned; violations of the conditions increase failures.
 */
static void test_validation(tactik::application &app) noexcept
{
    auto window = app.create_window(L"C++ validation", 360, 220);
    auto form = window.root().column_layout();
    auto first = form.edit_line(L"");
    auto second = form.checkbox(L"Согласие");
    require(window && form && first && second, "create the form and typed fields");
    if (!window || !form || !first || !second)
    {
        return;
    }
    int checks = 0;
    first.on(
        /**
         * @brief Rejects an empty name and explicitly deletes the message after correction.
         * @param event Borrowing event of the current call; not saved by the handler.
         * @return The value is not returned; the source field error is updated.
         */
        [&checks](const tactik::event &event) noexcept
        {
            if (event.type() == tactik::event_types::validating)
            {
                ++checks;
                event.source().set_validation_error(event.text()[0] ? nullptr : L"Required");
            }
        });
    require(first.validate() == tactik::status_codes::error_validation && checks == 1 &&
                first.has_validation_error() && first.status() == tactik::status_codes::ok,
            "validation rejection does not poison fluent setup status");
    auto previous = first.validation_error();
    wchar_t small[2] = { L'x', L'y' };
    require(previous && std::wcscmp(previous.c_str(), L"Required") == 0 &&
                first.get_validation_error(small, 2) == 9 && small[0] == L'x' && small[1] == L'y',
            "error snapshots own the text and bounded getters preserve small buffers");
    first.text(L"Accepted");
    require(first.has_validation_error(), "programmatic text setters preserve explicit errors");
    require(first.validate() == tactik::status_codes::ok && !first.has_validation_error() &&
                std::wcscmp(previous.c_str(), L"Required") == 0,
            "a later successful validation clears the field while retaining the old snapshot");
    wchar_t copied[32] = L"Copied message";
    second.set_validation_error(copied);
    copied[0] = L'X';
    require(std::wcscmp(second.validation_error().c_str(), L"Copied message") == 0,
            "setting an error copies its input text");
    bool received_label = false;
    second.on(
        /**
         * @brief Changes the caption of the check mark during verification and reconciles the original snapshot of the event.
         * @param event Borrowing event of the current call; not used after return.
         * @return Returns nothing; remembers the delivery of the first check flag.
         */
        [&received_label](const tactik::event &event) noexcept
        {
            if (event.type() == tactik::event_types::validating && !received_label)
            {
                received_label = true;
                require(event.source().text(L"Изменено").status() == tactik::status_codes::ok,
                        "checkbox caption changes during validation");
                require(event.text() && std::wcscmp(event.text(), L"Согласие") == 0,
                        "checkbox validation keeps its caption snapshot after a caption change");
            }
        });

    window.show();
    tactik::widget invalid = first;
    require(form.validate_form(invalid) == tactik::status_codes::error_validation &&
                invalid.get() == second.get() && received_label,
            "typed containers report the rejected checkbox and deliver its validating event");
    second.enabled(false);
    require(form.validate_form(&invalid) == tactik::status_codes::ok && !invalid,
            "form validation skips disabled fields and clears the first-invalid output");
    second.enabled().visible(false);
    require(form.validate_form() == tactik::status_codes::ok,
            "the optional first-invalid output can be omitted and hidden fields are skipped");
    second.visible().set_validation_error(nullptr);
    require(form.validate_form(invalid) == tactik::status_codes::ok && !invalid,
            "clearing an error restores form acceptance");
    window.destroy();
    require(std::wcscmp(previous.c_str(), L"Required") == 0,
            "error snapshots survive destruction of their original field");
}

/**
 * @brief Checks the object representation of the reason for the end of editing without owning the event.
 * @return No value is returned; violations of the conditions increase failures.
 */
static void test_finish_reason() noexcept
{
    tkui_event native = {};
    native.type = TKUI_EDITING_FINISHED;
    native.value = TKUI_EDIT_FINISH_FOCUS_LOST;
    native.text = L"Accepted";
    tactik::event event(native);
    require(event.type() == tactik::event_types::editing_finished &&
                event.edit_finish_reason() == tactik::edit_finish_reasons::focus_lost &&
                std::wcscmp(event.text(), L"Accepted") == 0,
            "object events expose the finish reason and accepted text");
    native.value = TKUI_EDIT_FINISH_ENTER;
    require(event.edit_finish_reason() == tactik::edit_finish_reasons::enter,
            "Enter has its own typed finish reason");
}

/**
 * @brief Checks C++ references, field rules, and rules pause when changing ComboBox mode.
 * @param app The active application of the current thread; ownership is not transferred.
 * @return Returns nothing; violations of conditions increase failures.
 */
static void test_text_rules(tactik::application &app) noexcept
{
    auto window = app.create_window(L"C++ text rules", 360, 220);
    auto form = window.root().column_layout();
    auto first = form.edit_line(L"");
    auto combo = form.combo_box().editable(true);
    require(window && form && first && combo, "create fields for copied text rules");
    if (!window || !form || !first || !combo)
    {
        return;
    }
    tactik::text_validation_rules rules;
    tkui_text_validation_rules_init(&rules);
    rules.required = 1;
    rules.minimum_length = 2;
    rules.maximum_length = 4;
    auto typed = first.text_validation_rules(rules);
    rules.minimum_length = 3;
    require(typed.get() == first.get() && first.text_validation_rules().minimum_length == 2,
            "typed fluent rules preserve the reference and copy their settings");
    require(first.validate() == tactik::status_codes::error_validation &&
                first.text_validation_error() == TKUI_TEXT_VALIDATION_ERROR_REQUIRED &&
                first.status() == tactik::status_codes::ok,
            "built-in rejection preserves the setup status and exposes its reason");
    auto message = first.validation_error();
    first.text(L"Valid");
    require(first.validate() == tactik::status_codes::error_validation &&
                first.text_validation_error() == TKUI_TEXT_VALIDATION_ERROR_TOO_LONG && message &&
                message.size() > 0,
            "error snapshots remain independent when a different rule rejects the next text");
    first.text(L"OK");
    require(first.validate() == tactik::status_codes::ok && !first.has_validation_error(),
            "successful revalidation clears only the previous built-in refusal");
    tactik::widget base = combo;
    rules.kind = TKUI_TEXT_VALIDATION_INTEGER;
    rules.minimum_length = 0;
    rules.maximum_length = 0;
    rules.integer_minimum = 1;
    rules.integer_maximum = 12;
    base.text_validation_rules(&rules).text(L"13");
    require(combo.validate() == tactik::status_codes::error_validation &&
                base.text_validation_error() == TKUI_TEXT_VALIDATION_ERROR_INTEGER_RANGE &&
                combo.text_validation_rules().integer_maximum == 12,
            "generic references share the integer range rules of typed editable combos");
    tactik::widget invalid;
    /* General form validation only bypasses visible windows and available fields. */
    window.show();
    require(form.validate_form(invalid) == tactik::status_codes::error_validation &&
                invalid.get() == combo.get(),
            "form validation reports a built-in failure without a user handler");

    /* Rules are retained between modes, and the regular list allows an empty selection. */
    combo.editable(false);
    require(combo.status() == TKUI_OK && form.validate_form(invalid) == tactik::status_codes::ok &&
                !invalid && !combo.has_validation_error() &&
                combo.text_validation_rules().integer_maximum == 12,
            "form validation keeps inactive combo rules without rejecting the selection");
    combo.editable(true).text(L"");
    require(form.validate_form(invalid) == tactik::status_codes::error_validation &&
                invalid.get() == combo.get() &&
                combo.text_validation_error() == TKUI_TEXT_VALIDATION_ERROR_REQUIRED,
            "the same rule becomes active when the combo is editable again");
    combo.text_validation_rules(nullptr);
    require(combo.validate() == tactik::status_codes::ok &&
                combo.text_validation_error() == TKUI_TEXT_VALIDATION_ERROR_NONE,
            "clearing the copied settings removes their last rejection");
    window.destroy();
}

/**
 * @brief Performs C++14 checks and exits the process with the resulting code.
 * @return Exit code: 0 for success, non-zero for failure.
 */
int main(void)
{
    tactik::application app;
    require(static_cast<bool>(app), "create the application");
    if (app)
    {
        test_validation(app);
        test_finish_reason();
        test_text_rules(app);
    }
    return failures ? 1 : 0;
}
