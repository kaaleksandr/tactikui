/** @file test_cpp_list_edit.cpp @brief C++14 tests of the editor of own and external cells. */
#include "tactik/tui.hpp"
#include <cstdio>
#include <cwchar>
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#endif
#include <type_traits>

static_assert(std::is_same<tactik::list_view_write_text_fn, tkui_list_view_write_text_fn>::value,
              "External writers preserve the C callback ABI");
static_assert(std::is_same<decltype(static_cast<tactik::list_view *>(nullptr)
                                        ->editable(true)
                                        .edit_writer(nullptr)
                                        .begin_edit(0, 0)
                                        .cancel_edit()),
                           tactik::list_view>::value,
              "Editing preserves the fluent typed ListView");
static_assert(std::is_same<decltype(static_cast<tactik::list_view *>(nullptr)->edit_control()),
                           tactik::edit_line>::value,
              "Typed ListView exposes a typed borrowed editor");
static_assert(std::is_same<decltype(static_cast<tactik::widget *>(nullptr)
                                        ->editable(true)
                                        .edit_writer(nullptr)
                                        .begin_edit(0)
                                        .commit_edit()),
                           tactik::widget>::value,
              "Generic editing preserves the widget view");
static_assert(noexcept(static_cast<tactik::list_view *>(nullptr)->commit_edit()) &&
                  noexcept(static_cast<tactik::list_view *>(nullptr)->edit_cell()) &&
                  noexcept(static_cast<tactik::list_view *>(nullptr)->edit_control()) &&
                  noexcept(static_cast<tactik::widget *>(nullptr)->cancel_edit()),
              "Cell editing does not require exceptions");

/** @brief The number of conditions that were violated; specifies the process exit code. */
static int failures;

/**
 * @brief Prints a diagnostic message for a condition that is broken by CRT.
 * @param condition Condition to be tested; false increases failures.
 * @param message Borrowed ASCII string with zero; NULL is not allowed.
 * @return Returns nothing; outputs a message on error and increases failures.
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
 * @brief Checks typed and common references, checks, cancels, and saves the editor.
 * @param app The active application of the current thread; ownership is not transferred.
 * @return Nothing returns; failures increase failures.
 */
static void test_owned_edit(tactik::application &app) noexcept
{
    auto window = app.create_window(L"C++ ListView cell editor", 400, 240);
    auto list = window.root().list_view().fill();
    require(window && list, "create the window and typed ListView");
    if (!window || !list)
    {
        return;
    }
    list.view(tactik::list_view_modes::details)
        .add_column(L"Name", 140)
        .add_column(L"Value", 140)
        .add_item(L"Owned")
        .item_text(0, 1, L"Original");
    int row = 99;
    int column = 99;
    require(!list.editable() && !list.edit_cell(&row, &column) && row == -1 && column == -1 &&
                !list.edit_control(),
            "editing is opt-in and inactive coordinates have deterministic values");
    int validated = 0;
    int saved = 0;
    int cancelled = 0;
    list.on(
        /**
         * @brief Rejects an empty value and checks addressing and event snapshots.
         * @param event Borrowed event of current call; not saved.
         * @return Returns nothing; changes the counters and the check-off flag.
         */
        [&validated, &saved, &cancelled](const tactik::event &event) noexcept
        {
            if (event.type() == tactik::event_types::cell_validating)
            {
                ++validated;
                require(event.index() == 0 && event.column() == 1 && event.value() == 1 &&
                            event.item_id() == 0 && event.text() != nullptr,
                        "validation events preserve logical coordinates and borrowed text");
                event.cancel(!event.text()[0]);
            }
            if (event.type() == tactik::event_types::cell_edit_finished)
            {
                if (event.is_cancelled())
                {
                    ++cancelled;
                    require(std::wcscmp(event.text(), L"Accepted") == 0,
                            "cancellation events expose the original cell text");
                }
                else
                {
                    ++saved;
                    require(std::wcscmp(event.text(), L"Accepted") == 0,
                            "successful completion exposes the accepted text");
                }
            }
        });
    window.show();
    list.editable(true).begin_edit(0, 1);
    require(list.status() == TKUI_OK && list.editable() && list.edit_cell(&row, &column) &&
                row == 0 && column == 1,
            "typed editing opens the requested logical cell");
    auto editor = list.edit_control();
    require(editor && editor.kind() == TKUI_EDIT_LINE,
            "cell editing exposes the native EditLine through its typed wrapper");
    if (!editor)
    {
        window.destroy();
        return;
    }
    editor.max_length(40).text(L"");
    auto rejected = list.commit_edit();
    require(rejected.status() == TKUI_ERROR_VALIDATION && list.edit_cell() && saved == 0 &&
                validated == 1 && std::wcscmp(list.item_text(0, 1).c_str(), L"Original") == 0,
            "a rejected fluent commit preserves the model and active editor");
    list.clear_status();
    auto generic = list.as_widget();
    generic.edit_control().text(L"Accepted");
    generic.commit_edit();
    require(generic.status() == TKUI_OK && !list.edit_cell() && saved == 1 &&
                std::wcscmp(list.item_text(0, 1).c_str(), L"Accepted") == 0,
            "generic commit validates and updates the same typed model");
    require(list.edit_control().get() == editor.get() && editor.max_length() == 40,
            "the borrowed editor and its settings survive successful completion");
    generic.begin_edit(0, 1).edit_control().text(L"Discarded");
    generic.cancel_edit();
    require(generic.status() == TKUI_OK && !list.edit_cell() && cancelled == 1 &&
                std::wcscmp(list.item_text(0, 1).c_str(), L"Accepted") == 0,
            "generic cancellation preserves the original cell and emits cancellation");
    generic.editable(false);
    require(!list.editable(), "generic editable dispatch updates ListView rather than ComboBox");
    window.destroy();
}

/** @brief A small external model with IDs beyond 32 bits and a controlled write failure. */
struct edit_model
{
    tactik::list_view_item_id id; /**< A persistent ID for a single record. */
    wchar_t text[40];             /**< The stored value belonging to the model. */
    bool reject;                  /**< true disables writing without changing the model. */
    int writes;                   /**< The number of actual record handler calls. */
};

/**
 * @brief Returns the number of records in the external test model.
 * @param context Borrowed edit_model; not NULL, not changed.
 * @return 1: The model always contains one record.
 */
static int model_count(void *context) noexcept
{
    (void)context;
    return 1;
}

/**
 * @brief Returns the persistent ID of a single record.
 * @param index Index from zero; let's only say 0.
 * @param context Borrowed edit_model; not NULL.
 * @return A permanent 64-bit ID or 0 for an invalid index.
 */
static tactik::list_view_item_id model_id(int index, void *context) noexcept
{
    return index == 0 ? static_cast<edit_model *>(context)->id : 0;
}

/**
 * @brief Finds the index of a single record by its persistent ID.
 * @param id A non-zero 64-bit key; ownership is not transferred.
 * @param context Borrowed edit_model; not NULL.
 * @return 0 for existing key, otherwise -1.
 */
static int model_find(tactik::list_view_item_id id, void *context) noexcept
{
    return static_cast<edit_model *>(context)->id == id ? 0 : -1;
}

/**
 * @brief Reads the value of the single outer cell without copying.
 * @param index Let's assume only 0.
 * @param column Let only the logical column be 0.
 * @param context Borrowed edit_model; not NULL.
 * @return Borrowing text until the next model entry or NULL if the cell is invalid.
 */
static const wchar_t *model_text(int index, int column, void *context) noexcept
{
    return index == 0 && column == 0 ? static_cast<edit_model *>(context)->text : nullptr;
}

/**
 * @brief Saves the text by ID or atomically fails without re-entering the ListView.
 * @param id Persistent ID of an existing record; checked without shrinking.
 * @param column Bool column 0.
 * @param text Borrowed UTF-16 with zero; not NULL, copied before return.
 * @param context Borrowed edit_model; not NULL.
 * @return TKUI_OK after writing, validation error or argument without model change.
 */
static tkui_status model_write(tactik::list_view_item_id id,
                               int column,
                               const wchar_t *text,
                               void *context) noexcept
{
    auto &model = *static_cast<edit_model *>(context);
    ++model.writes;
    if (model.id != id || column != 0 || !text || std::wcslen(text) >= 40)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    if (model.reject)
    {
        return TKUI_ERROR_VALIDATION;
    }
    /* The previous check guarantees a string space with a terminating NUL. */
    for (std::size_t index = 0; index <= std::wcslen(text); ++index)
    {
        model.text[index] = text[index];
    }
    return TKUI_OK;
}

/**
 * @brief Tests external value writing, failover, and event ID transmission.
 * @param app The active application of the current thread; ownership is not transferred.
 * @return Nothing returns; failures increase failures.
 */
static void test_external_edit(tactik::application &app) noexcept
{
    edit_model model = { UINT64_C(0x123456789ABCDEF0), L"External", true, 0 };
    tactik::list_view_data_source source = {};
    source.context = &model;
    source.get_count = model_count;
    source.get_id = model_id;
    source.find_id = model_find;
    source.get_text = model_text;
    auto window = app.create_window(L"C++ external cell editor", 400, 240);
    auto list = window.root().list_view().fill().data_source(source).editable(true);
    require(window && list, "create the external cell editor fixture");
    if (!window || !list)
    {
        return;
    }
    int finished = 0;
    list.on(
        /**
         * @brief Checks the full ID for invariance when an external record is completed.
         * @param event Borrowed event for handler time; not saved.
         * @return Returns nothing; increases finished after successful writing.
         */
        [&model, &finished](const tactik::event &event) noexcept
        {
            if (event.type() == tactik::event_types::cell_edit_finished && !event.is_cancelled())
            {
                ++finished;
                require(event.item_id() == model.id && event.column() == 0 && event.index() == 0,
                        "external events preserve all identifier bits and logical coordinates");
            }
        });
    window.show();
    auto missing_writer = list.begin_edit(0);
    require(missing_writer.status() == TKUI_ERROR_ARGUMENT && !list.edit_cell(),
            "external rows require an explicit write callback");
    list.clear_status();
    list.edit_writer(model_write, &model).begin_edit(0);
    auto editor = list.edit_control();
    require(list.status() == TKUI_OK && editor, "typed writer opens the external editor");
    if (!editor)
    {
        window.destroy();
        return;
    }
    editor.text(L"Saved by ID");
    auto rejected = list.commit_edit();
    require(rejected.status() == TKUI_ERROR_VALIDATION && list.edit_cell() && model.writes == 1 &&
                finished == 0 && std::wcscmp(model.text, L"External") == 0,
            "writer failure preserves the proposed editor text and old external value");
    list.clear_status();
    model.reject = false;
    auto generic = list.as_widget();
    generic.commit_edit();
    require(generic.status() == TKUI_OK && !list.edit_cell() && model.writes == 2 &&
                finished == 1 && list.item_id(0) == model.id &&
                std::wcscmp(model.text, L"Saved by ID") == 0,
            "retry through generic wrapper saves exactly once by permanent identifier");
    generic.edit_writer(nullptr);
    auto unavailable = generic.begin_edit(0);
    require(unavailable.status() == TKUI_ERROR_ARGUMENT && !list.edit_cell(),
            "removing the generic writer restores read-only external editing");
    window.destroy();
}

/**
 * @brief Runs C++14 checks and terminates the process without the CRT dependency.
 * @return Exit code: 0 for success, non-zero for failure.
 */
int main(void)
{
    {
        tactik::application app;
        require(static_cast<bool>(app), "create the application");
        if (app)
        {
            test_owned_edit(app);
            test_external_edit(app);
        }
    }
#ifdef _WIN32
    /* Advanced system stack checking is available only for Windows. */
    require(HeapValidate(GetProcessHeap(), 0, nullptr) != FALSE, "cell editing preserves the heap");
#endif
    return failures ? 1U : 0U;
}
