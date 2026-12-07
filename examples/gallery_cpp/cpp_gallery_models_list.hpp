/** @file @brief Custom ListView rows, cell editor, headers and numeric order. */
#ifndef TACTIK_CPP_GALLERY_MODELS_LIST_HPP
#define TACTIK_CPP_GALLERY_MODELS_LIST_HPP
#include "cpp_gallery_models_controls.hpp"
#include <tactik/tkui_utf8.hpp>
#include <algorithm>
#include <cstdlib>

namespace gallery
{
/** @brief Inspector of the own table of units. */
struct list_inspector
{
    tactik::list_view list;
    tactik::combo_box column;
    tactik::edit_line value;
    tactik::label details;

    enum command
    {
        ascending,
        descending,
        all,
        none,
        edit,
        save,
        find,
        reveal,
        add,
        insert,
        remove,
        clear,
        reset,
        add_column,
        clear_columns,
        restore_columns,
        rename_column,
        fit,
        swap,
        read,
        item_tag
    };

    /**
     * @brief Compares Strength by number, the rest by text, case insensitive.
     * @param rows Sortable table for reading, borrowed before return.
     * @param left Index of the first line before repositioning.
     * @param right Index of the second line before the reposition.
     * @param column The logical column number, Strength has the number 4.
     * @param context Not used, say nullptr.
     * @return Sign of ascending order.
     */
    static int compare(
        const tactik::list_view &rows, int left, int right, int column, void *context) noexcept
    {
        (void)context;
        // The editor allows no more than 96 UTF-16 units, including the additional plane.
        char a[4 * 96 + 1] = {};
        char b[4 * 96 + 1] = {};
        tactik::utf8::get_item_text(rows, left, column, a, sizeof(a));
        tactik::utf8::get_item_text(rows, right, column, b, sizeof(b));
        if (column == 4)
        {
            const long first = std::strtol(a, nullptr, 10);
            const long second = std::strtol(b, nullptr, 10);
            return (first > second) - (first < second);
        }
        int order = 0;
        tactik::utf8::compare_folded(a, b, order);
        return order;
    }

    /**
     * @brief Updates the list of logical columns in the inspector.
     * @return Returns nothing, restores the valid current index.
     */
    void update_columns() const noexcept
    {
        const int chosen = std::max(column.current_index(), 0);
        column.clear_items();
        for (int i = 0; i < list.column_count(); ++i)
        {
            const auto name = list.column_text(i);
            column.add_item(name.c_str());
        }
        if (!column.count())
        {
            column.add_item(L"Name");
        }
        column.current_index(std::min(column.count() - 1, chosen));
    }

    /**
     * @brief Restores the columns and widths of the demo table.
     * @return Returns nothing, synchronizes column selection.
     */
    void columns() const noexcept
    {
        list.clear_columns();
        list.add_column(L"Name", 148);
        list.add_column(L"Type", 115);
        list.add_column(L"State", 120);
        list.add_column(L"Location", 176);
        list.add_column(L"Strength", 106, tactik::text_alignments::right);
        update_columns();
    }

    /**
     * @brief Creates sample strings and fills each cell with text.
     * @return true if all rows and columns are created.
     */
    bool seed() const noexcept
    {
        const wchar_t *names[] = { L"Alpha-1", L"Bravo-2", L"Charlie-3" };
        const wchar_t *types[] = { L"Infantry", L"Support", L"Recon" };
        const wchar_t *states[] = { L"Ready", L"Moving", L"Holding" };
        const wchar_t *places[] = { L"North gate", L"West ridge", L"East outpost" };
        const int strengths[] = { 8, 24, 100 };
        list.clear_items();
        columns();
        for (int i = 0; i < 18; ++i)
        {
            wchar_t reserve[40] = {};
            wchar_t sector[40] = {};
            wchar_t strength[16] = {};
            std::swprintf(reserve, 40, L"Reserve-%02d", i + 1);
            std::swprintf(sector, 40, L"Sector %02d", i + 1);
            std::swprintf(strength, 16, L"%d", i < 3 ? strengths[i] : (i + 1) * 7);
            list.add_item(i < 3 ? names[i] : reserve);
            list.item_text(i, 1, i < 3 ? types[i] : L"Support");
            list.item_text(i, 2, states[i % 3]);
            list.item_text(i, 3, i < 3 ? places[i] : sector);
            list.item_text(i, 4, strength);
        }
        column.current_index(2);
        list.current_index(0).ensure_visible(0);
        return list.count() == 18 && list.status() == tactik::status_codes::ok &&
               column.status() == tactik::status_codes::ok;
    }

    /**
     * @brief Displays the current row, column position and actual cell geometry.
     * @param copy true moves the cell text to the editor field.
     * @return Does not return anything, updates page fields.
     */
    void inspect(bool copy) const noexcept
    {
        const int row = list.current_index();
        const int col = std::max(column.current_index(), 0);
        tactik::pixel_rect bounds{};
        if (row >= 0)
        {
            list.get_cell_rect(row, col, bounds);
            if (copy)
            {
                const auto text = list.item_text(row, col);
                value.text(text.c_str());
            }
        }
        wchar_t text[160] = {};
        std::swprintf(text,
                      160,
                      L"Row %d / %d   |   column %d   |   %d selected   |   %d × %d px",
                      row,
                      list.count(),
                      col,
                      list.selected_count(),
                      bounds.width,
                      bounds.height);
        details.text(text);
    }

    /**
     * @brief Runs a command for the current row and logical column.
     * @param action The inspector's command code.
     * @return Returns nothing, the choice and state are reflected in the caption.
     */
    void run(int action) const noexcept
    {
        const int col = std::max(column.current_index(), 0);
        const int row = list.current_index();
        const auto text = value.text();
        switch (action)
        {
            case ascending:
            case descending:
                list.sort(col,
                          action == ascending ? tactik::list_view_sort_orders::ascending
                                              : tactik::list_view_sort_orders::descending);
                break;
            case all:
                list.select_all();
                break;
            case none:
                list.clear_selection();
                break;
            case edit:
                if (row >= 0)
                {
                    list.begin_edit(row, col);
                }
                break;
            case save:
                if (row >= 0 && model_text_fits(text.c_str(), 96))
                {
                    list.item_text(row, col, text.c_str());
                }
                break;
            case find:
            {
                const int match = list.find_text(text.c_str(), col);
                if (match >= 0)
                {
                    list.current_index(match).ensure_visible(match);
                }
                break;
            }
            case reveal:
                if (row >= 0)
                {
                    list.ensure_visible(row);
                }
                break;
            case add:
                list.add_item(text.c_str());
                list.current_index(list.count() - 1);
                break;
            case insert:
                list.insert_item(std::max(row, 0), text.c_str());
                list.current_index(std::max(row, 0));
                break;
            case remove:
                if (row >= 0)
                {
                    list.remove_item(row);
                }
                break;
            case clear:
                list.clear_items();
                break;
            case reset:
                seed();
                break;
            case add_column:
                list.add_column(text.c_str(), 120);
                update_columns();
                break;
            case clear_columns:
                list.clear_columns();
                update_columns();
                break;
            case restore_columns:
                columns();
                for (int i = 0; i < list.count(); ++i)
                {
                    list.item_text(i, 1, L"Support");
                    list.item_text(i, 2, L"Ready");
                    list.item_text(i, 3, L"Restored sector");
                    list.item_text(i, 4, L"16");
                }
                break;
            case rename_column:
                if (list.column_count())
                {
                    list.column_text(col, text.c_str());
                    update_columns();
                }
                break;
            case fit:
                if (list.column_count())
                {
                    list.autosize_column(col,
                                         tactik::list_view_column_autosizes::header_and_content);
                }
                break;
            case swap:
                if (list.column_count() == 5)
                {
                    int order[5]{};
                    if (list.get_column_order(order, 5) == tactik::status_codes::ok)
                    {
                        std::swap(order[0], order[1]);
                        list.column_order(order, 5);
                    }
                }
                break;
            case item_tag:
                if (row >= 0)
                {
                    const auto tag = increment_item_tag(list, row);
                    wchar_t info[64] = {};
                    std::swprintf(info,
                                  64,
                                  L"Row %d   |   data %llu",
                                  row,
                                  static_cast<unsigned long long>(tag));
                    details.text(info);
                    return;
                }
                break;
        }
        inspect(action != edit);
    }
};

/**
 * @brief Builds a custom table with sorting, editing and rearranging columns.
 * @param page A borrowed page container in the UI thread.
 * @param examples If the pointer is non-zero, gets references to the table and inspector fields.
 * @return true if the initial data and handlers are available.
 */
inline bool build_list(tactik::widget page, model_examples *examples = nullptr) noexcept
{
    model_controls ui;
    ui.keep(page.label(L"ListView · rows, columns and selection").fill_width());
    ui.keep(page.label(L"Drag a header or divider to reorder or resize. F2 edits the current cell.")
                .fill_width());
    auto list = ui.keep(page.list_view()
                            .fill_width()
                            .height(238)
                            .view(tactik::list_view_modes::details)
                            .selection_mode(tactik::list_view_selection_modes::extended)
                            .sortable(true)
                            .editable(true)
                            .columns_resizable(true)
                            .columns_reorderable(true)
                            .sort_compare<list_inspector::compare>());
    const auto editor = ui.keep(page.row_layout().fill_width().height(34).gap(8));
    auto column = ui.keep(editor.combo_box().width(150));
    auto text = ui.keep(editor.edit_line(L"Ready").fill_width().max_length(96));
    auto details = ui.keep(page.label(L"").fill_width().height(30));
    const list_inspector scene{ list, column, text, details };
    if (examples)
    {
        examples->table = list;
        examples->column = column;
        examples->cell_text = text;
    }
    if (!scene.seed())
    {
        return false;
    }
    scene.inspect(true);
    ui.keep(column.on_event(
        /**
         * @brief Displays the data in the current logical column.
         * @param event A component borrowing event that is available only when called.
         * @return No return value. Applies the changes on the UI thread.
         */
        [scene](tactik::event &event) noexcept
        {
            if (event.type() == tactik::event_types::change)
            {
                scene.inspect(true);
            }
        }));
    ui.keep(list.on_event(
        /**
         * @brief Checks the cell editor and shows the new selection.
         * @param event A component borrowing event that is available only when called.
         * @return No return value. Applies the changes on the UI thread.
         */
        [scene](tactik::event &event) noexcept
        {
            if (event.type() == tactik::event_types::cell_validating)
            {
                event.cancel(!model_text_fits(event.text(), 96));
            }
            else if (event.type() == tactik::event_types::change ||
                     event.type() == tactik::event_types::cell_edit_finished ||
                     event.type() == tactik::event_types::activate)
            {
                scene.inspect(true);
            }
        }));
    const auto run =
        /**
         * @brief Executes the page command of a custom table.
         * @param action The number of the group team, starting from zero.
         * @return No return value. Applies the changes on the UI thread.
         */
        [scene](int action) noexcept
    {
        scene.run(action);
    };
    ui.commands(page,
                { L"Sort ascending", L"Sort descending", L"Select all", L"Clear selection" },
                list_inspector::ascending,
                run);
    ui.commands(page,
                { L"Edit cell", L"Set cell", L"Find text", L"Ensure visible" },
                list_inspector::edit,
                run);
    ui.commands(page,
                { L"Add row", L"Insert row", L"Remove row", L"Clear rows", L"Reset rows" },
                list_inspector::add,
                run);
    ui.commands(page,
                { L"Add column", L"Clear columns", L"Restore columns", L"Rename header" },
                list_inspector::add_column,
                run);
    ui.commands(page,
                { L"Autosize column", L"Swap headers", L"Read ListView state", L"Set data +1" },
                list_inspector::fit,
                run);
    auto row = ui.keep(page.row_layout().height(62).fill_width().gap(8));
    ui.choice(row,
              L"Presentation",
              { L"Details", L"List" },
              0,
              /**
               * @brief Switches between tabular and compact view.
               * @param index The index of the selected string, starting from zero.
               * @return No return value. Applies the changes on the UI thread.
               */
              [list](int index) noexcept
              {
                  list.view(index == 0 ? tactik::list_view_modes::details
                                       : tactik::list_view_modes::list);
              });
    ui.choice(row,
              L"Selection",
              { L"Extended", L"Single", L"Multiple", L"None" },
              0,
              /**
               * @brief Sets the mode of string selection.
               * @param index The index of the selected string, starting from zero.
               * @return No return value. Applies the changes on the UI thread.
               */
              [list](int index) noexcept
              {
                  constexpr tactik::list_view_selection_mode modes[] = {
                      tactik::list_view_selection_modes::extended,
                      tactik::list_view_selection_modes::single,
                      tactik::list_view_selection_modes::multiple,
                      tactik::list_view_selection_modes::none
                  };
                  list.selection_mode(modes[index]);
              });
    ui.choice(row,
              L"Row height",
              { L"Auto", L"Compact", L"Tall" },
              0,
              /**
               * @brief Selects the height of the row in DIP.
               * @param index The index of the selected string, starting from zero.
               * @return No return value. Applies the changes on the UI thread.
               */
              [list](int index) noexcept
              {
                  constexpr int heights[] = { 0, 24, 44 };
                  list.row_height(heights[index]);
              });
    ui.choice(row,
              L"After removal",
              { L"Default", L"Clear", L"Next" },
              0,
              /**
               * @brief Specifies the selection after a row is deleted.
               * @param index The index of the selected string, starting from zero.
               * @return No return value. Applies the changes on the UI thread.
               */
              [list](int index) noexcept
              {
                  list.selection_after_remove(static_cast<tactik::selection_after_remove>(index));
              });
    auto options = ui.keep(page.row_layout().fill_width().height(34).gap(8));
    ui.toggle(options,
              L"Sortable headers",
              true,
              /**
               * @brief Enables sorting by clicking on the heading.
               * @param enabled New flag state.
               * @return Returns nothing, changes the action of headers.
               */
              [list](bool enabled) noexcept
              {
                  list.sortable(enabled);
              });
    ui.toggle(options,
              L"Numeric order",
              true,
              /**
               * @brief Toggles the numerical comparison Strength.
               * @param enabled New flag state.
               * @return Returns nothing, selects a comparator for the next sorting.
               */
              [list](bool enabled) noexcept
              {
                  if (enabled)
                  {
                      list.sort_compare<list_inspector::compare>();
                  }
                  else
                  {
                      list.sort_compare(nullptr);
                  }
              });
    ui.toggle(options,
              L"Enabled",
              true,
              /**
               * @brief Changes the table's availability.
               * @param enabled New flag state.
               * @return Returns nothing, passes the state to the table.
               */
              [list](bool enabled) noexcept
              {
                  list.enabled(enabled);
              });
    auto column_options = ui.keep(page.row_layout().fill_width().height(62).gap(8));
    ui.choice(column_options,
              L"Column alignment",
              { L"Left", L"Center", L"Right" },
              0,
              /**
               * @brief Aligns the cells of the selected logical column.
               * @param index The index of the alignment option from zero.
               * @return Returns nothing, changes the view of an existing column.
               */
              [list, column](int index) noexcept
              {
                  if (list.column_count() && column.current_index() >= 0)
                  {
                      constexpr tactik::text_align values[] = { tactik::text_alignments::left,
                                                                tactik::text_alignments::center,
                                                                tactik::text_alignments::right };
                      list.column_alignment(column.current_index(), values[index]);
                  }
              });
    auto width_group = ui.keep(column_options.column_layout().fill().gap(3));
    ui.keep(width_group.label(L"Column width in DIP").height(24));
    auto width_row = ui.keep(width_group.row_layout().fill_width().height(32).gap(6));
    const auto width = ui.keep(width_row.edit_line(L"92").max_length(5).width(92));
    ui.keep(width_row.button(L"Set width")
                .fill_width()
                .on_event(
                    /**
                     * @brief Assigns the specified size to the selected column.
                     * @param event Borrowed button event before return.
                     * @return Returns nothing, accepts integers from 1 to 16000 DIP.
                     */
                    [list, column, width](tactik::event &event) noexcept
                    {
                        if (event.type() == tactik::event_types::click && list.column_count() &&
                            column.current_index() >= 0)
                        {
                            const auto input = width.text();
                            wchar_t *end = nullptr;
                            const long value = std::wcstol(input.c_str(), &end, 10);
                            if (!*end && value > 0 && value <= 16000)
                            {
                                list.column_width(column.current_index(), static_cast<int>(value));
                            }
                        }
                    }));
    return ui.valid;
}
}
#endif
