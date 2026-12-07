/**
 * @file @brief Checks C++14 input commands, list column modifications and ownership of text snapshots.
 */
#include "tactik/tui.hpp"
#include <cstdio>
#include <cwchar>
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#endif

static_assert(noexcept(static_cast<tactik::widget *>(nullptr)->selected_text()),
              "Selected text snapshots remain usable without exceptions");
static_assert(noexcept(static_cast<tactik::widget *>(nullptr)->replace_selection(L"")),
              "Edit commands remain usable without exceptions");

/** @brief The number of unmet conditions that determines the check completion code. */
static int failures;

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
        std::fprintf(stderr, "FAIL: %s\n", message);
    }
}

/**
 * @brief Checks for UTF-16 integer selection, input commands, and selection snapshot independence.
 * @param app Script application; active object in current thread, no ownership transfer.
 * @return No value is returned; violations of the conditions increase the error counter of the test.
 */
static void test_commands(tactik::application &app) noexcept
{
    auto window = app.create_window(L"C++ edit commands", 320, 180);
    auto edit = window.root().edit_line(L"a\U0001f600"
                                        L"bc");
    require(window && edit, "create the edit control");
    if (!window || !edit)
    {
        return;
    }
    int changes = 0;
    edit.on(
        /**
         * @brief Processes the event and checks the status of the components and counters of the test.
         * @param event A borrowed reference to the current call event; not retained after the
         *     handler.
         * @return No return value.
         */
        [&changes](const tactik::event &event) noexcept
        {
            /* Only text changes are taken into account, while the number of other actions is retained. */
            if (event.type() == tactik::event_types::change)
            {
                ++changes;
            }
        });
    /* The beginning of the highlighting is intentionally placed on the lower part of the UTF-16 character. */
    edit.select(2, 1);
    require(edit.selection_start() == 1 && edit.selection_length() == 2 && edit.has_selection(),
            "selection getters expose the whole UTF-16 surrogate pair");
    int start = -1, length = -1;
    require(edit.get_selection(&start, &length) == tactik::status_codes::ok && start == 1 &&
                length == 2,
            "selection can be read through explicit outputs");
    /* The output contains a platform-specific wchar_t: one element is not enough even on Linux. */
    wchar_t sentinel[1] = { L'x' };
    require(edit.get_selected_text(sentinel, 1) == std::wcslen(L"\U0001f600") + 1 &&
                sentinel[0] == L'x',
            "the bounded selected text reader leaves an undersized buffer unchanged");
    auto selected = edit.selected_text();
    require(selected && selected.size() == std::wcslen(L"\U0001f600") &&
                std::wcscmp(selected.c_str(), L"\U0001f600") == 0,
            "selected text snapshots contain the original Unicode text");
    require(!edit.is_modified() && !edit.can_undo() && changes == 0,
            "selection leaves modification state and event count unchanged");
    edit.replace_selection(L"XY");
    require(edit.status() == tactik::status_codes::ok &&
                std::wcscmp(edit.text().c_str(), L"aXYbc") == 0 && edit.can_undo() &&
                edit.is_modified() && changes == 1,
            "replacement is undoable and produces one change event");
    edit.undo().clear_undo().modified(false);
    require(std::wcscmp(edit.text().c_str(),
                        L"a\U0001f600"
                        L"bc") == 0 &&
                !edit.can_undo() && !edit.is_modified() && changes == 2,
            "undo restores the text and explicit state resets do not emit changes");
    edit.select_all().read_only().replace_selection(L"blocked").cut().paste().undo();
    require(std::wcscmp(edit.text().c_str(),
                        L"a\U0001f600"
                        L"bc") == 0 &&
                changes == 2,
            "read-only edit commands preserve the text and selection");
    edit.read_only(false).password().copy().cut();
    require(edit.status() == tactik::status_codes::ok && changes == 2,
            "password copy and cut are safe no-op commands");
    edit.select(2, 0);
    require(!edit.has_selection() && edit.selection_start() == 1 && edit.selected_text().empty(),
            "a caret inside a surrogate pair is normalized and has an empty snapshot");
    edit.text(L"new");
    require(!edit.is_modified() && !edit.can_undo(),
            "setting the whole text resets the editing state");
    window.destroy();
    require(selected && std::wcscmp(selected.c_str(), L"\U0001f600") == 0,
            "selected text snapshots remain valid after control destruction");

    tactik::widget missing;
    auto failed = missing.selected_text();
    require(!failed && failed.status() == tactik::status_codes::error_argument,
            "a missing widget produces an error snapshot");
}

/**
 * @brief Checks for changes to headings, searches for cells and saves old snapshots of text.
 * @param app Script application; active object in current thread, no ownership transfer.
 * @return No value is returned; violations of the conditions increase the error counter of the test.
 */
static void test_list_properties(tactik::application &app) noexcept
{
    auto window = app.create_window(L"C++ list column properties", 360, 200);
    auto list = window.root().list_view();
    auto combo = window.root().combo_box().add_item(L"Bravo");
    require(window && list && combo, "create the item controls");
    if (!window || !list || !combo)
    {
        return;
    }
    list.add_column(L"Name", 140)
        .add_column(L"Data", 120)
        .add_item(L"Bravo")
        .add_item(L"Alpha")
        .item_text(1, 1, L"\x65e5\U0001f600")
        .current_index(1)
        .sort(0, tactik::list_view_sort_orders::ascending);
    auto previous = list.column_text(0);
    list.column_text(0, L"Updated \U0001f600").column_alignment(0, tactik::text_alignments::right);
    auto updated = list.column_text(0);
    require(list.status() == tactik::status_codes::ok && previous && updated &&
                std::wcscmp(previous.c_str(), L"Name") == 0 &&
                std::wcscmp(updated.c_str(), L"Updated \U0001f600") == 0,
            "column setters and owned snapshots preserve the old header text");
    require(list.column_alignment(0) == tactik::text_alignments::right &&
                list.current_index() == 0 && list.sort_column() == 0,
            "changing column display properties preserves selection and sorting");
    require(list.find_text(L"Bravo") == 1 && list.find_text(L"\x65e5\U0001f600", 1) == 0 &&
                list.find_text(L"bravo") == -1 && combo.find_text(L"Bravo") == 0,
            "find_text dispatches to lists and combos and supports exact subitem search");
    wchar_t sentinel[2] = { L'x', L'y' };
    require(list.get_column_text(0, sentinel, 2) == std::wcslen(L"Updated \U0001f600") + 1 &&
                sentinel[0] == L'x' && sentinel[1] == L'y',
            "a small column text buffer remains unchanged");
    window.destroy();
    require(std::wcscmp(previous.c_str(), L"Name") == 0 &&
                std::wcscmp(updated.c_str(), L"Updated \U0001f600") == 0,
            "column snapshots remain valid after list destruction");
}

/**
 * @brief Creates the application, performs checks, and returns the completion code.
 * @return 0 if all checks are successful; 1 if errors have been recorded.
 */
static int run_tests() noexcept
{
    tactik::application app;
    require(static_cast<bool>(app), "create the application");
    if (!app)
    {
        return 1;
    }
    test_commands(app);
    test_list_properties(app);
#ifdef _WIN32
    /* Advanced system stack checking is available only for Windows. */
    require(HeapValidate(GetProcessHeap(), 0, nullptr) != FALSE,
            "snapshot ownership and edit callbacks leave the heap valid");
#endif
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
