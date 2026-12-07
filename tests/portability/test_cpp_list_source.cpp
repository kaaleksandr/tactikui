/** @file test_cpp_list_source.cpp @brief Checks the ListView string external model C++14 API. */
#include "tactik/tui.hpp"
#include <cstdio>
#include <cwchar>
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#endif
#include <type_traits>

static_assert(std::is_same<tactik::list_view_item_id, uint64_t>::value,
              "External row identifiers preserve all 64 bits");
static_assert(std::is_same<tactik::list_view_data_source, tkui_list_view_data_source>::value,
              "C and C++ models share the same callback contract");
static_assert(std::is_same<decltype(static_cast<tactik::list_view *>(nullptr)
                                        ->data_source(nullptr)
                                        .refresh_data()
                                        .invalidate_rows(0, 0)),
                           tactik::list_view>::value,
              "Model setup preserves the typed fluent ListView");
static_assert(std::is_same<decltype(static_cast<tactik::widget *>(nullptr)
                                        ->data_source(nullptr)
                                        .refresh_data()
                                        .invalidate_rows(0, 0)),
                           tactik::widget>::value,
              "Generic model setup preserves the widget view");
static_assert(noexcept(static_cast<tactik::list_view *>(nullptr)->data_source(nullptr)) &&
                  noexcept(static_cast<tactik::list_view *>(nullptr)->refresh_data()) &&
                  noexcept(static_cast<tactik::list_view *>(nullptr)->invalidate_rows(0, 0)) &&
                  noexcept(static_cast<tactik::list_view *>(nullptr)->has_data_source()) &&
                  noexcept(static_cast<tactik::list_view *>(nullptr)->item_id(0)) &&
                  noexcept(static_cast<tactik::list_view *>(nullptr)->find_item_id(1)),
              "External model access does not require exceptions");

/** @brief The number of conditions that were violated; specifies the process exit code. */
static int failures;

/** @brief A small external model; the list does not possess its memory. */
struct source_model
{
    tactik::list_view_item_id ids[3]; /**< Persistent keys in the current order of display. */
    int count;                        /**< The number of available records is 0 to 3. */
    int count_reads;                  /**< The number of row count requests. */
};

/**
 * @brief Prints a diagnostic message for a broken condition without a CRT dependency.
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
 * @brief Returns the number of records and counts the requests to check for partial updates.
 * @param context Borrowed source_model; NULL is not allowed.
 * @return The number of available records is 0 to 3.
 */
static int source_count(void *context) noexcept
{
    auto &model = *static_cast<source_model *>(context);
    ++model.count_reads;
    return model.count;
}

/**
 * @brief Reads the permanent key of the record in the current order of the model.
 * @param index The active index from 0 to count minus one.
 * @param context Borrowed source_model; NULL is not allowed.
 * @return Non-zero persistent record key.
 */
static tactik::list_view_item_id source_id(int index, void *context) noexcept
{
    return static_cast<source_model *>(context)->ids[index];
}

/**
 * @brief Finds the active key index in the small test model.
 * @param id Non-zero persistent record key.
 * @param context Borrowed source_model; NULL is not allowed.
 * @return The current record index or -1 if no record index.
 */
static int source_find_id(tactik::list_view_item_id id, void *context) noexcept
{
    const auto &model = *static_cast<source_model *>(context);
    for (int index = 0; index < model.count; ++index)
    {
        if (model.ids[index] == id)
        {
            return index;
        }
    }
    return -1;
}

/**
 * @brief Reads the static caption of the record, keeping it when changing keys.
 * @param index The active index from 0 to count minus one.
 * @param column A logical column from zero; the test creates only a null column.
 * @param context Borrowed source_model; NULL is not allowed.
 * @return Borrowing UTF-16 text with zero or NULL for the missing column.
 */
static const wchar_t *source_text(int index, int column, void *context) noexcept
{
    if (column != 0)
    {
        return nullptr;
    }
    const auto id = source_id(index, context);
    if (id == 101)
    {
        return L"Alpha";
    }
    if (id == 202)
    {
        return L"Beta";
    }
    return L"Gamma";
}

/**
 * @brief Provides the borrowed address of the record key in the test model.
 * @param index The active index from 0 to count minus one.
 * @param context Borrowed source_model; NULL is not allowed.
 * @return The address of the key in the model's memory; ownership is not transferred.
 */
static void *source_data(int index, void *context) noexcept
{
    return &static_cast<source_model *>(context)->ids[index];
}

/**
 * @brief Tests the connection, read, save selection, and errors of both C++ wrappers.
 * @param app The active application of the current thread; ownership is not transferred.
 * @return Nothing returns; failures increase failures.
 */
static void test_source(tactik::application &app) noexcept
{
    source_model model = { { 101, 202, 303 }, 3, 0 };
    auto window = app.create_window(L"C++ ListView source", 440, 260);
    auto list = window.root().list_view();
    require(window && list, "create the window and typed ListView");
    if (!window || !list)
    {
        return;
    }

    list.add_item(L"Owned row");
    tactik::list_view_data_source invalid = {};
    auto rejected = list.data_source(invalid);
    require(rejected.status() == TKUI_ERROR_ARGUMENT && !list.has_data_source() &&
                list.count() == 1,
            "incomplete callbacks reject binding and preserve owned rows");
    list.clear_status();

    tactik::list_view_data_source source = {};
    source.context = &model;
    source.get_count = source_count;
    source.get_id = source_id;
    source.find_id = source_find_id;
    source.get_text = source_text;
    source.get_data = source_data;
    list.data_source(source).invalidate_rows(0, 3);
    require(list.status() == TKUI_OK && list.has_data_source() && list.count() == 3 &&
                list.item_id(1) == 202 && list.find_item_id(303) == 2 &&
                list.find_item_id(999) == -1,
            "typed source setup replaces owned rows and exposes stable identifiers");

    /* The description should be copied: subsequent changes to the local structure do not affect the list. */
    source.get_text = nullptr;
    wchar_t text[16] = {};
    require(list.get_item_text(1, 0, text, 16) == 5 && std::wcscmp(text, L"Beta") == 0 &&
                list.item_data(1) == &model.ids[1],
            "copied callback descriptors retain text and borrowed row data");
    auto snapshot = list.item_text(1, 0);
    require(snapshot.status() == TKUI_OK && std::wcscmp(snapshot.c_str(), L"Beta") == 0,
            "C++ text snapshots also read external cells");

    auto generic = list.as_widget();
    require(generic.has_data_source() && generic.item_id(0) == 101 &&
                generic.find_item_id(202) == 1 && generic.find_text(L"Beta", 0) == -1,
            "generic accessors share the external model and preserve optional search semantics");
    const int count_reads = model.count_reads;
    generic.invalidate_rows(0, 1).invalidate_rows(3, 0);
    require(generic.status() == TKUI_OK && model.count_reads == count_reads,
            "invalidating rows does not query model count");

    list.selection_mode(tactik::list_view_selection_modes::extended)
        .current_index(1)
        .item_selected(1);
    model.ids[0] = 202;
    model.ids[1] = 303;
    model.ids[2] = 101;
    generic.refresh_data();
    require(generic.status() == TKUI_OK && list.current_index() == 0 && list.is_item_selected(0) &&
                list.item_id(0) == 202,
            "generic refresh remaps typed current row and selection by stable identity");

    auto failed = list.invalidate_rows(-1, 1).refresh_data().invalidate_rows(0, 1);
    require(failed.status() == TKUI_ERROR_ARGUMENT && list.has_data_source(),
            "typed fluent operations preserve their first error after successful refresh");
    generic.invalidate_rows(0, 4).refresh_data();
    require(generic.status() == TKUI_ERROR_ARGUMENT && generic.count() == 3,
            "generic fluent operations preserve their first error independently");

    list.clear_status();
    list.data_source(nullptr).add_item(L"Owned again");
    require(list.status() == TKUI_OK && !list.has_data_source() && list.count() == 1,
            "typed detach restores owned row mutations");
    generic.clear_status();
    source.get_text = source_text;
    generic.data_source(&source).refresh_data().invalidate_rows(0, 3);
    require(generic.status() == TKUI_OK && generic.has_data_source() && list.count() == 3,
            "generic pointer binding and refresh retain the same typed model");
    generic.data_source(nullptr);
    require(generic.status() == TKUI_OK && !generic.has_data_source() && list.count() == 0,
            "generic detach clears external rows");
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
        require(static_cast<bool>(app), "create the application");
        if (app)
        {
            test_source(app);
        }
    }
#ifdef _WIN32
    /* Advanced system stack checking is available only for Windows. */
    require(HeapValidate(GetProcessHeap(), 0, nullptr) != FALSE, "source setup preserves the heap");
#endif
    return failures ? 1U : 0U;
}
