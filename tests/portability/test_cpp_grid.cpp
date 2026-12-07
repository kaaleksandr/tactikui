/** @file test_cpp_grid.cpp @brief Grid and form checks in C++14 and C++17 interfaces. */
#include "tactik/tui.hpp"
#include <cstdio>
#include <cwchar>
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#endif

/** @brief A general case of type matching without dependency on a standard library. */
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

/* Type checks do not execute expressions with nullptr and retain the contract of the configuration strings. */
static_assert(
    same_type<decltype(static_cast<tactik::widget *>(nullptr)->grid_layout(2, 3)),
              tactik::grid_layout>::value &&
        same_type<decltype(static_cast<tactik::column_layout *>(nullptr)->form_layout(3)),
                  tactik::form_layout>::value &&
        same_type<decltype(static_cast<tactik::form_layout *>(nullptr)->grid_layout(1, 2)),
                  tactik::grid_layout>::value &&
        same_type<decltype(static_cast<tactik::grid_layout *>(nullptr)->form_layout(2)),
                  tactik::form_layout>::value,
    "Both generic and typed containers create the concrete grid and form types");
static_assert(same_type<decltype(static_cast<tactik::grid_layout *>(nullptr)
                                     ->fill_width()
                                     .padding(8)
                                     .gap(6)
                                     .dimensions(2, 3)
                                     .row(0, tactik::default_grid_track())
                                     .column(1, tactik::default_grid_track())),
                        tactik::grid_layout>::value &&
                  same_type<decltype(static_cast<tactik::form_layout *>(nullptr)
                                         ->fill_width()
                                         .rows(3)
                                         .row(0, tactik::default_grid_track())
                                         .row(1, tactik::widget(), tactik::widget())
                                         .column(1, tactik::default_grid_track())),
                            tactik::form_layout>::value &&
                  same_type<decltype(static_cast<tactik::edit_line *>(nullptr)
                                         ->grid_cell(1, 1)
                                         .clear_grid_cell()
                                         .text(L"Value")),
                            tactik::edit_line>::value,
              "Grid rules, form rows and child placement preserve concrete fluent types");
static_assert(noexcept(static_cast<tactik::grid_layout *>(nullptr)->dimensions(2, 3)) &&
                  noexcept(static_cast<tactik::form_layout *>(nullptr)->row(0,
                                                                            tactik::widget(),
                                                                            tactik::widget())) &&
                  noexcept(static_cast<tactik::button *>(nullptr)->grid_cell(0, 0)),
              "Grid and form setup does not require exceptions");

/** @brief Number of outstanding audits. */
static int failures;

/**
 * @brief Logs the condition violation and prints a note.
 * @param condition Expected condition; false increases the number of errors.
 * @param message Non-empty ASCII text with zero; borrowed until return.
 * @return The value is not returned; a broken condition increases failures.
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
 * @brief Checks the placement of the direct child without changing its parameters.
 * @param child An invalid reference to the child of the active grid or current thread shape.
 * @param row The expected string index or -1 for automatic selection.
 * @param column The expected column index or -1 for automatic selection.
 * @param row_span The expected positive number of lines occupied.
 * @param column_span The expected positive number of occupied columns.
 * @return true if read successful and placement is a complete match, otherwise false.
 */
static bool has_cell(
    tactik::widget child, int row, int column, int row_span = 1, int column_span = 1) noexcept
{
    int actual_row = -2;
    int actual_column = -2;
    int actual_row_span = 0;
    int actual_column_span = 0;
    return child.get_grid_cell(actual_row, actual_column, actual_row_span, actual_column_span) ==
               TKUI_OK &&
           actual_row == row && actual_column == column && actual_row_span == row_span &&
           actual_column_span == column_span;
}

/**
 * @brief Checks for grid rules, explicit unions, and saving the first configuration error.
 * @param app The active application of the current thread; ownership is not transferred.
 * @return No value is returned; violations of the conditions increase failures.
 */
static void test_grid(tactik::application &app) noexcept
{
    auto window = app.create_window(L"C++ grid layout", 460, 260);
    auto grid = window.root().grid_layout(3, 3).fill().padding(8).gap(6);
    auto title = grid.label(L"Grid heading").grid_cell(0, 0, 1, 3).fill_width();
    auto editor = grid.edit_line(L"Editable value").grid_cell(1, 1).fill_width();
    auto action = grid.button(L"Apply").grid_cell(2, 2);
    require(window && grid && title && editor && action, "create a typed grid and native editor");
    if (!window || !grid || !title || !editor || !action)
    {
        return;
    }

    tactik::grid_track track = tactik::default_grid_track();
    require(track.size == TKUI_AUTO && track.min_size == 0 && track.weight == 0 &&
                grid.rows() == 3 && grid.columns() == 3,
            "default tracks and dimensions round trip through typed getters");
    track.size = TKUI_FILL;
    track.min_size = 80;
    track.weight = 2;
    grid.column(1, track);
    track.min_size = 12;
    track.weight = 1;
    grid.row(1, track);
    tactik::grid_track copied = {};
    require(grid.get_column(1, copied) == TKUI_OK && copied.size == TKUI_FILL &&
                copied.min_size == 80 && copied.weight == 2 && grid.get_row(1, copied) == TKUI_OK &&
                copied.min_size == 12 && copied.weight == 1,
            "column and row settings copy their independent track values");
    require(has_cell(title, 0, 0, 1, 3) && has_cell(editor, 1, 1) && has_cell(action, 2, 2),
            "typed child placement preserves row and column spans");

    auto invalid = action.grid_cell(0, 1).width(96);
    require(invalid.status() == TKUI_ERROR_ARGUMENT && has_cell(action, 2, 2) &&
                action.layout().width == 96 && action.status() == TKUI_ERROR_ARGUMENT,
            "overlap rejects placement and preserves the first error across a fluent chain");
    action.clear_status();
    auto original = grid;
    auto bad_grid = grid.dimensions(1, 1).gap(9);
    require(bad_grid.status() == TKUI_ERROR_ARGUMENT && grid.rows() == 3 && grid.columns() == 3 &&
                grid.layout().gap == 9 && original.status() == TKUI_OK,
            "failed shrink preserves dimensions and each copied wrapper owns its status");
    grid.clear_status();

    copied.size = 77;
    copied.min_size = 7;
    copied.weight = 0;
    require(grid.get_row(99, copied) == TKUI_ERROR_ARGUMENT && copied.size == 77 &&
                copied.min_size == 7 && copied.weight == 0 && grid.status() == TKUI_ERROR_ARGUMENT,
            "failed track getter preserves outputs and remembers its error");
    grid.clear_status();
    action.clear_grid_cell();
    require(action.status() == TKUI_OK && has_cell(action, -1, -1),
            "clearing an explicit cell restores automatic placement");

    tactik::widget generic = grid;
    generic.grid_dimensions(4, 3).grid_row(3, tactik::default_grid_track());
    require(generic.status() == TKUI_OK && generic.grid_rows() == 4 &&
                generic.grid_columns() == 3 && app.find<tactik::grid_layout>(grid.id()) &&
                !generic.as<tactik::form_layout>(),
            "the generic facade configures grids and checked casts distinguish forms");
    auto inherited_error = generic.grid_dimensions(0, 3).form_layout(1);
    require(inherited_error && inherited_error.status() == TKUI_ERROR_ARGUMENT,
            "child factories carry a previously remembered setup error");

    window.show();
    require(title.bounds().width > editor.bounds().width && editor.bounds().height > 0,
            "a spanning caption and an editor receive actual grid bounds");
}

/**
 * @brief Checks form pairs, common caption column, and atomicity of mis-assigned.
 * @param app The active application of the current thread; ownership is not transferred.
 * @return No value is returned; violations of the conditions increase failures.
 */
static void test_form(tactik::application &app) noexcept
{
    auto window = app.create_window(L"C++ form layout", 440, 240);
    auto form = window.root().column_layout().form_layout(2).fill_width().gap(8).padding(8);
    auto first_label = form.label(L"ID").fill_width();
    auto first_field = form.edit_line(L"42").height(36).fill_width();
    auto second_label = form.label(L"Display name").fill_width();
    auto second_field = form.edit_line(L"Production user").height(36).fill_width();
    auto foreign = window.root().button(L"Outside form");
    require(window && form && first_label && first_field && second_label && second_field && foreign,
            "create a typed form with two label and editor pairs");
    if (!window || !form || !first_label || !first_field || !second_label || !second_field ||
        !foreign)
    {
        return;
    }

    form.row(0, first_label, first_field).row(1, second_label, second_field);
    tactik::grid_track track = {};
    require(form.status() == TKUI_OK && form.rows() == 2 && form.columns() == 2 &&
                form.get_column(0, track) == TKUI_OK && track.size == TKUI_AUTO &&
                form.get_column(1, track) == TKUI_OK && track.size == TKUI_FILL &&
                has_cell(first_label, 0, 0) && has_cell(first_field, 0, 1) &&
                has_cell(second_label, 1, 0) && has_cell(second_field, 1, 1),
            "form defaults and typed row assignment define two aligned columns");
    auto failed = form.row(1, first_label, foreign).rows(3);
    require(failed.status() == TKUI_ERROR_ARGUMENT && form.rows() == 3 &&
                has_cell(first_label, 0, 0) && has_cell(first_field, 0, 1) &&
                has_cell(second_label, 1, 0) && has_cell(second_field, 1, 1),
            "a foreign field rejects both assignments and retains the first error on resize");
    form.clear_status();
    tactik::widget generic = form;
    generic.form_row(0, first_label, first_field);
    require(generic.status() == TKUI_OK && app.find<tactik::form_layout>(form.id()) &&
                !generic.as<tactik::grid_layout>(),
            "the generic form facade and checked typed lookup preserve form identity");

    window.show();
    const tactik::rect first = first_field.bounds();
    const tactik::rect second = second_field.bounds();
    const tactik::rect label = first_label.bounds();
    require(first.x == second.x && first.width == second.width && first.width > 0 &&
                label.y > first.y && label.y + label.height < first.y + first.height,
            "real form bounds align editors and vertically center shorter captions");
}

/**
 * @brief Checks for empty links and runs grid and form scripts.
 * @return Exit code: 0 for success, non-zero for failure.
 */
int main(void)
{
    tactik::grid_layout missing;
    require(!missing && missing.status() == TKUI_ERROR_ARGUMENT && missing.rows() == 0 &&
                missing.columns() == 0 && !tactik::widget().grid_layout(1, 1) &&
                !tactik::widget().form_layout(1),
            "empty typed and generic references fail without creating components");
    tactik::application app;
    require(static_cast<bool>(app), "create the application for C++ grid checks");
    if (app)
    {
        test_grid(app);
        test_form(app);
    }
#ifdef _WIN32
    /* Advanced system stack checking is available only for Windows. */
    require(HeapValidate(GetProcessHeap(), 0, nullptr) != FALSE,
            "grid and form wrappers preserve the process heap");
#endif
    return static_cast<int>(failures);
}
