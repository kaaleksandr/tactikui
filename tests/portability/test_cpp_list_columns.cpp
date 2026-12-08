/** @file test_cpp_list_columns.cpp @brief C++14 checks for column management in ListView. */
#include "tactik/tui.hpp"
#include <cstdio>
#include <cwchar>
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#endif

static_assert(noexcept(static_cast<tactik::list_view *>(nullptr)->columns_resizable(true)),
              "Column setup does not require exceptions");
static_assert(noexcept(static_cast<tactik::list_view *>(nullptr)->autosize_column(
                  0, tactik::list_view_column_autosizes::header_and_content)),
              "Column measurement does not require exceptions");

/** @brief The number of conditions that were violated; specifies the process exit code. */
static int failures;

/**
 * @brief Writes a diagnostic message for a failed condition.
 * @param condition Condition to be tested; false increases failures.
 * @param message Borrowed ASCII string with zero; NULL is not allowed.
 * @return Does not return anything; writes to standard output on error.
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
 * @brief Checks the configuration of the typed and common views, indexes and first error.
 * @param app The active application of the current thread; ownership is not transferred.
 * @return Nothing is returned; state failure increases failures.
 */
static void test_columns(tactik::application &app) noexcept
{
    auto window = app.create_window(L"C++ ListView columns", 500, 320);
    auto list = window.root().list_view();
    require(window && list, "create the window and typed ListView");
    if (!window || !list)
    {
        return;
    }
    const int order[] = { 2, 0, 1 };
    int output[] = { -1, -1, -1 };
    list.add_column(L"First", 100)
        .add_column(L"Second", 120)
        .add_column(L"Third", 140)
        .add_item(L"Agjpqy")
        .view(tactik::list_view_modes::details)
        .columns_resizable(true)
        .columns_reorderable(true)
        .column_order(order, 3)
        .autosize_column(0, tactik::list_view_column_autosizes::header_and_content);
    require(list.status() == TKUI_OK && list.columns_resizable() && list.columns_reorderable(),
            "typed fluent settings preserve success and enable both gestures");
    require(list.get_column_order(output, 3) == TKUI_OK && output[0] == 2 && output[1] == 0 &&
                output[2] == 1 && list.column_at(0) == 2 && list.column_position(0) == 1,
            "typed order accessors preserve stable logical indices");
    require(list.column_width(0) > 1 && list.column_width(1) == 120 && list.column_width(2) == 140,
            "measurement changes the selected logical column");
    auto generic = list.as_widget();
    generic.columns_resizable(false)
        .columns_reorderable(false)
        .autosize_column(1, tactik::list_view_column_autosizes::header)
        .autosize_column(2, tactik::list_view_column_autosizes::content);
    require(generic.status() == TKUI_OK && !generic.columns_resizable() &&
                !generic.columns_reorderable() && generic.column_at(0) == 2 &&
                generic.column_position(1) == 2 && generic.get_column_order(output, 3) == TKUI_OK,
            "generic and typed views share settings and mapping");
    int invalid[] = { 0, 0, 1 };
    auto rejected = list.column_order(invalid, 3).columns_resizable(true);
    require(rejected.status() == TKUI_ERROR_ARGUMENT && list.column_at(0) == 2,
            "invalid permutations preserve the original model and fluent first error");
    auto wrong = tactik::list_view(window.root().label(L"Wrong type").as_widget());
    require(!wrong && wrong.status() == TKUI_ERROR_ARGUMENT,
            "typed column setup rejects other component kinds");
}

/**
 * @brief Tests package selection and new modes of the typed and common API.
 * @param app Live application of the current thread; ownership is not transferred.
 * @return Returns nothing; C++14 API violations increase failures.
 */
static void test_selection(tactik::application &app) noexcept
{
    auto window = app.create_window(L"C++ ListView selection", 400, 240);
    auto list = window.root()
                    .list_view()
                    .add_item(L"First")
                    .add_item(L"Second")
                    .selection_mode(tactik::list_view_selection_modes::multiple)
                    .select_all();
    int indices[2] = { -1, -1 };
    require(list.status() == TKUI_OK && list.selected_count() == 2,
            "typed multiple selection supports one batch operation");
    require(list.get_selected_indices(indices, 2) == 2 && indices[0] == 0 && indices[1] == 1,
            "typed snapshots preserve visual row order");
    auto generic = list.as_widget().clear_selection();
    require(generic.status() == TKUI_OK && generic.selected_count() == 0 &&
                generic.current_index() == 0,
            "generic clearing preserves the current row");
    generic.select_all();
    require(generic.get_selected_indices() == 2, "generic selection routes to ListView");
    list.selection_mode(tactik::list_view_selection_modes::none).current_index(1);
    require(list.selected_count() == 0 && list.current_index() == 1,
            "none allows navigation without selecting");
    auto box = window.root()
                   .list_box()
                   .add_item(L"First")
                   .add_item(L"Second")
                   .selection_mode(tactik::list_box_selection_modes::multiple)
                   .select_all();
    require(box.status() == TKUI_OK && box.get_selected_indices() == 2,
            "ListBox shares the batch selection path");
    box.clear_selection().selection_mode(tactik::list_box_selection_modes::none).current_index(1);
    require(box.status() == TKUI_OK && box.selected_count() == 0 && box.current_index() == 1,
            "ListBox none preserves keyboard navigation");
    auto rejected = list.item_selected(0);
    require(rejected.status() == TKUI_ERROR_ARGUMENT && list.selected_count() == 0,
            "none rejects programmatic marks and preserves the first error");
}

/**
 * @brief Converges pixel geometry and hits of typed and common C++14 API.
 * @param app Live application of the current thread; ownership is not transferred.
 * @return Returns nothing; mismatched logical columns and boundaries increase failures.
 */
static void test_geometry(tactik::application &app) noexcept
{
    auto window = app.create_window(L"C++ ListView geometry", 400, 240);
    auto list =
        window.root().list_view().add_column(L"A", 80).add_column(L"B", 120).add_item(L"Row").view(
            tactik::list_view_modes::details);
    const int order[] = { 1, 0 };
    list.column_order(order, 2);
    /* The geometry of the virtual list is determined by the public layout in the DIP, not by the size of the HWND. */
    list.width(320).height(180);
    window.show();
    require(list.status() == TKUI_OK, "set client size for geometry queries");
    tactik::pixel_rect cell = {}, header = {}, row = {};
    require(list.get_cell_rect(0, 1, cell) == TKUI_OK && cell.width > 0 && cell.height > 0,
            "typed geometry returns visible physical pixel bounds");
    auto hit = list.hit_test(cell.x + cell.width / 2, cell.y + cell.height / 2);
    require(hit.index == 0 && hit.column == 1 && hit.part == TKUI_LIST_VIEW_HIT_CELL,
            "typed hit testing returns logical columns after reorder");
    auto generic = list.as_widget();
    require(generic.get_header_rect(1, header) == TKUI_OK && header.width == cell.width &&
                generic.get_item_rect(0, row) == TKUI_OK && row.width > cell.width,
            "generic header and row geometry share typed coordinates");
    hit = generic.list_hit_test(header.x, header.y);
    require(hit.index == -1 && hit.column == 1 && hit.part == TKUI_LIST_VIEW_HIT_HEADER,
            "generic hit testing identifies a header separately from rows");
    require(list.get_cell_rect(-1, 1, cell) == TKUI_ERROR_ARGUMENT && cell.width == 0 &&
                cell.height == 0,
            "invalid row resets output and returns an explicit status");
    require(list.get_header_rect(-1, header) == TKUI_ERROR_ARGUMENT,
            "typed header queries reject invalid logical columns");
}

/**
 * @brief Checks typed ListBox geometry against the published single-column row.
 * @param app Borrowed application on the UI thread.
 * @return No return value. A failed geometry or selection check increases failures.
 */
static void test_list_box_geometry(tactik::application &app) noexcept
{
    auto window = app.create_window(L"C++ ListBox geometry", 320, 180);
    auto box = window.root().list_box().fill().add_item(L"First").add_item(L"Second");
    box.current_index(0);
    window.show();

    tactik::pixel_rect row = {};
    tactik::pixel_rect cell = {};
    require(box.get_item_rect(1, row) == TKUI_OK && row.width > 0 && row.height > 0 &&
                box.get_cell_rect(1, 0, cell) == TKUI_OK && cell.x == row.x && cell.y == row.y &&
                cell.width == row.width && cell.height == row.height,
            "ListBox exposes the visible row and its single cell in client pixels");

    const auto hit = box.hit_test(row.x + row.width / 2, row.y + row.height / 2);
    const auto miss = box.hit_test(-1, -1);
    require(hit.index == 1 && hit.column == 0 && hit.part == tactik::list_view_hit_parts::cell &&
                miss.index == -1 && miss.column == -1 &&
                miss.part == tactik::list_view_hit_parts::none && box.current_index() == 0 &&
                box.is_item_selected(0),
            "ListBox hit testing returns the cell or a miss and preserves selection");
    require(box.get_cell_rect(1, 1, cell) == TKUI_ERROR_ARGUMENT && cell.width == 0 &&
                cell.height == 0,
            "ListBox rejects additional logical columns and clears the output");
}

/**
 * @brief Compares the values of a numeric column through an object representation of the source rows.
 * @param list Borrowed table is read-only for the duration of sorting.
 * @param left Index of the first line before repositioning.
 * @param right Index of the second line before the reposition.
 * @param column A logical column passed to sort().
 * @param context Borrowed call counter, not nullptr.
 * @return Sign of ascending numerical order.
 */
static int compare_numbers(
    const tactik::list_view &list, int left, int right, int column, void *context) noexcept
{
    ++*static_cast<int *>(context);
    const auto first = list.item_text(left, column);
    const auto second = list.item_text(right, column);
    const long a = std::wcstol(first.c_str(), nullptr, 10);
    const long b = std::wcstol(second.c_str(), nullptr, 10);
    return (a > b) - (a < b);
}

/**
 * @brief Tests the context transfer and the restoration of text sorting.
 * @param app Active app, ownership is not transferred.
 * @return Nothing returns, discrepancies increase failures.
 */
static void test_object_comparator(tactik::application &app) noexcept
{
    int calls = 0;
    auto window = app.create_window(L"C++ ListView comparator", 320, 180);
    auto list = window.root().list_view().add_column(L"Value", 100).add_item(L"10").add_item(L"2");
    list.sort_compare<compare_numbers>(&calls).sort(0, tactik::list_view_sort_orders::ascending);
    require(list.status() == TKUI_OK && calls > 0 &&
                std::wcscmp(list.item_text(0, 0).c_str(), L"2") == 0,
            "object comparator receives the logical rows and its borrowed context");
    const int compared = calls;
    list.sort_compare(nullptr).sort(0, tactik::list_view_sort_orders::ascending);
    require(list.status() == TKUI_OK && calls == compared &&
                std::wcscmp(list.item_text(0, 0).c_str(), L"10") == 0,
            "removing the object comparator restores default text comparison");
}

/**
 * @brief Creates an application, performs C++ API checks, and checks heap integrity.
 * @return 0 for successful checks; 1 for error creation or condition violation.
 */
static int run_tests() noexcept
{
    tactik::application app;
    require(static_cast<bool>(app), "create the application for C++ column checks");
    if (!app)
    {
        return 1;
    }
    test_columns(app);
    test_selection(app);
    test_geometry(app);
    test_list_box_geometry(app);
    test_object_comparator(app);
#ifdef _WIN32
    /* Advanced system stack checking is available only for Windows. */
    require(HeapValidate(GetProcessHeap(), 0, nullptr) != FALSE,
            "column settings preserve the heap");
#endif
    return failures ? 1 : 0;
}

/**
 * @brief Ends the process with the result of the checks without dependence on the CRT.
 * @return Exit code: 0 for success, non-zero for failure.
 */
int main(void)
{
    return static_cast<int>(run_tests());
}
