/** @file @brief Cross-site scripting of model pages in the compiled C++ gallery. */
#ifndef TACTIK_CPP_GALLERY_MODELS_SMOKE_HPP
#define TACTIK_CPP_GALLERY_MODELS_SMOKE_HPP
#include "cpp_gallery_models_source.hpp"
#include "cpp_gallery_models_list.hpp"

namespace gallery
{
/**
 * @brief Finds the tab of the actual component and displays it before entering.
 * @param tabs Tabs of the main window, borrowed for the time of the check.
 * @param component A component of a page; a non-empty non-proprietary link.
 * @return true if tab is found and switched.
 */
inline bool select_model_page(tactik::tab_view tabs, tactik::widget component) noexcept
{
    const auto id = component.id();
    for (int i = 0; i < tabs.count(); ++i)
    {
        if (tabs.item(i).find(id))
        {
            return tabs.current_index(i).status() == tactik::status_codes::ok;
        }
    }
    return false;
}

/**
 * @brief Expand the lazy archive and check that the inspector has updated its host selection.
 * @param tree The tree of the already displayed page belongs to the window.
 * @param name Borrowed caption field in the inspector of the same page.
 * @return true when loading exactly 24 nodes and delivering the name to the input field.
 */
inline bool exercise_tree_page(tactik::tree_view tree, tactik::edit_line name) noexcept
{
    const int selected = tree.current_item();
    const int archive = tree.find_child(tactik::tree_items::root, L"Archive (lazy)");
    const int count = tree.count();
    if (archive < 0 || !tree.can_expand(archive) || tree.first_child(archive) >= 0)
    {
        return false;
    }
    tree.expanded(archive);
    const int target = tree.find_child(archive, L"Reserve-24");
    tree.current_item(target);
    const bool loaded = target >= 0 && tree.count() == count + 24 &&
                        std::wcscmp(name.text().c_str(), L"Reserve-24") == 0;
    // Again, let the user open the archive for the first time.
    tree.begin_update();
    tree.current_item(selected);
    tree.expanded(archive, false);
    for (int item = tree.first_child(archive); item >= 0; item = tree.first_child(archive))
    {
        if (tree.remove_item(item).status() != tactik::status_codes::ok)
        {
            break;
        }
    }
    tree.children_hint(archive, true);
    tree.end_update();
    return loaded && tree.status() == tactik::status_codes::ok && tree.count() == count;
}

/**
 * @brief Checks the change of the logical column and rows through the inspector's linked fields.
 * @param table Borrowing table on the visible page.
 * @param column The list of column names owned by the selection handler.
 * @param text The field of the current cell borrowed from the page.
 * @return true if changing the column and row returned the expected values to the inspector.
 */
inline bool exercise_list_page(tactik::list_view table,
                               tactik::combo_box column,
                               tactik::edit_line text) noexcept
{
    const int row = table.current_index();
    const int initial = column.current_index();
    table.current_index(0);
    column.current_index(4);
    const bool first = std::wcscmp(text.text().c_str(), L"8") == 0;
    table.current_index(1);
    const bool second = std::wcscmp(text.text().c_str(), L"24") == 0;
    const auto left = table.item_text(0, 0);
    const auto right = table.item_text(1, 0);
    table.item_text(0, 0, L"ЯБЛОКО 🚀");
    table.item_text(1, 0, L"яблоко 🚀");
    const bool folded = list_inspector::compare(table, 0, 1, 0, nullptr) == 0;
    table.item_text(0, 0, left.c_str());
    table.item_text(1, 0, right.c_str());
    column.current_index(initial);
    table.current_index(row);
    return first && second && folded && table.status() == tactik::status_codes::ok &&
           column.status() == tactik::status_codes::ok;
}

/**
 * @brief Checks virtual table selection, header options, editing and the compact list update.
 * @param list Borrowing table opened in external source tab.
 * @param compact Second presentation of the same records.
 * @param source Scene model; modified record restored after verification.
 * @return true when refusing space text and saving Unicode by stable ID.
 */
inline bool exercise_source_page(tactik::list_view list,
                                 tactik::list_view compact,
                                 record_source &source) noexcept
{
    const int row = list.current_index();
    const auto id = list.item_id(row);
    auto slot = source.edit_slot(id, 1);
    if (!slot || !id || list.selection_mode() != tactik::list_view_selection_modes::extended ||
        !list.columns_resizable() || !list.columns_reorderable() ||
        list.ensure_visible(row).begin_edit(row, 1).status() != tactik::status_codes::ok)
    {
        return false;
    }
    const auto saved = *slot;
    const auto editor = list.edit_control();
    editor.text(L"   ");
    const bool rejected =
        list.commit_edit().status() == tactik::status_codes::error_validation && list.edit_cell();
    list.clear_status();
    const wchar_t value[] = L"Запись 🚀";
    editor.text(value);
    const auto result = list.commit_edit().status();
    const bool accepted = result == tactik::status_codes::ok && !list.edit_cell() &&
                          list.item_id(row) == id &&
                          std::wcscmp(compact.item_text(row, 0).c_str(), value) == 0;
    if (list.edit_cell())
    {
        list.cancel_edit();
    }
    *slot = saved;
    list.invalidate_rows(row, 1);
    compact.invalidate_rows(row, 1);
    return rejected && accepted && editor.status() == tactik::status_codes::ok;
}

/** @copydoc model_examples::exercise */
inline bool model_examples::exercise(tactik::window &window,
                                     tactik::tab_view tabs,
                                     record_source &source) const noexcept
{
    const int saved = tabs.current_index();
    window.clear_status();
    if (window.begin_update().status() != tactik::status_codes::ok)
    {
        return false;
    }
    const bool tree_ok = select_model_page(tabs, tree) && exercise_tree_page(tree, node_name);
    const bool list_ok =
        select_model_page(tabs, table) && exercise_list_page(table, column, cell_text);
    bool calendar_ok = select_model_page(tabs, calendar);
    if (calendar_ok)
    {
        const int before = week_start.current_index();
        week_start.current_index(2);
        calendar_ok = calendar.first_day_of_week() == 6;
        week_start.current_index(1);
        calendar_ok = calendar_ok && calendar.first_day_of_week() == 0;
        week_start.current_index(before);
    }
    const bool source_visible = select_model_page(tabs, records);
    // To open the editor, the cell coordinates must match the already placed window.
    const bool arranged = window.end_update().status() == tactik::status_codes::ok;
    const bool source_ok =
        arranged && source_visible && exercise_source_page(records, compact, source);
    tabs.current_index(saved);
    return tree_ok && list_ok && calendar_ok && source_ok &&
           tabs.status() == tactik::status_codes::ok;
}
}
#endif
