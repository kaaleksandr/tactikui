/** @file @brief Object pages of grids, forms, scrolls and nested separators. */
#ifndef TACTIK_CPP_GALLERY_MODELS_LAYOUT_HPP
#define TACTIK_CPP_GALLERY_MODELS_LAYOUT_HPP
#include "cpp_gallery_models_controls.hpp"
#include <algorithm>
#include <array>
#include <cwctype>
#include <iterator>

namespace gallery
{
/**
 * @brief Creates a grid with joined cells, different weighted paths and a common shape.
 * @param page Borrowed page container.
 * @return true if the placement and commands are successfully configured.
 */
inline bool build_layouts(tactik::widget page) noexcept
{
    model_controls ui;
    ui.keep(page.label(L"Grid · natural, fixed and weighted tracks").fill_width());
    const auto grid = page.grid_layout(3, 4).fill_width().height(192).gap(8).padding(6);
    constexpr int fill = tactik::sizes::fill;
    grid.column(0, { tactik::sizes::automatic, 64, 0 });
    grid.column(1, { 112, 80, 0 });
    grid.column(2, { fill, 68, 1 });
    grid.column(3, { fill, 68, 2 });
    grid.row(0, { 32, 24, 0 });
    grid.row(1, { fill, 28, 1 });
    grid.row(2, { fill, 28, 2 });
    ui.keep(grid);
    const wchar_t *names[] = { L"Auto", L"112 DIP", L"Fill / 1", L"Fill / 2" };
    for (int i = 0; i < 4; ++i)
    {
        ui.keep(grid.label(names[i]).fill().grid_cell(0, i));
    }
    ui.keep(grid.badge(L"Row span: 2").fill().grid_cell(1, 0, 2, 1));
    ui.keep(grid.badge(L"Fixed").fill().grid_cell(1, 1));
    ui.keep(grid.badge(L"Disabled").fill().grid_cell(2, 1).enabled(false));
    const auto a = ui.keep(grid.badge(L"Fill / 1").fill().grid_cell(1, 2));
    const auto b = ui.keep(grid.badge(L"Weighted fill").fill().grid_cell(1, 3));
    ui.keep(grid.badge(L"Column span: 2").fill().grid_cell(2, 2, 1, 2));
    const auto details =
        ui.keep(page.label(L"Resize the window, then read the measured widths.").fill_width());
    ui.commands(page,
                { L"Toggle equal columns", L"Read bounds" },
                0,
                /**
                 * @brief Changes the weight of the last column and reports the measured widths to the DIP.
                 * @param action The number of the group team, starting from zero.
                 * @return No return value. Applies the changes on the UI thread.
                 */
                [grid, a, b, details](int action) noexcept
                {
                    if (action == 0)
                    {
                        tactik::grid_track track{};
                        if (grid.get_column(3, track) == tactik::status_codes::ok)
                        {
                            track.weight = track.weight == 2 ? 1 : 2;
                            grid.column(3, track);
                        }
                    }
                    wchar_t text[96] = {};
                    std::swprintf(text,
                                  96,
                                  L"Column 3: %d DIP   |   Column 4: %d DIP",
                                  a.bounds().width,
                                  b.bounds().width);
                    details.text(text);
                });
    ui.keep(page.label(L"Form · one shared label column and expanding fields").fill_width());
    const auto form = page.form_layout(4).fill_width().height(168).gap(8);
    auto name = ui.keep(form.edit_line(L"Alpha-1").fill_width());
    form.row(0, ui.keep(form.label(L"Name")), name);
    form.row(1,
             ui.keep(form.label(L"Notification email")),
             ui.keep(form.edit_line(L"alpha@example.org").fill_width()));
    form.row(2,
             ui.keep(form.label(L"Delivery")),
             ui.keep(form.combo_box().add_item(L"Unavailable").current_index(0).enabled(false)));
    auto compact = ui.keep(form.edit_line(L"Display settings").fill_width().height(28));
    form.row(3, ui.keep(form.label(L"Compact field")), compact);
    ui.keep(form);
    ui.toggle(page,
              L"Disable form",
              false,
              /**
               * @brief Toggles the availability of the form along with its child fields.
               * @param enabled New flag state.
               * @return No return value. Applies the changes on the UI thread.
               */
              [form](bool enabled) noexcept
              {
                  form.enabled(!enabled);
              });
    return ui.valid;
}

/**
 * @brief Builds a workspace with two nested dividers and an inspector.
 * @param page Borrowed page container.
 * @return true if both the scope, disabled sample, and handlers are available.
 */
inline bool build_splitter(tactik::widget page) noexcept
{
    model_controls ui;
    ui.keep(page.label(L"Splitter · drag a divider or use the arrow keys to resize").fill_width());
    const auto space =
        ui.keep(page.splitter().fill_width().height(300).minimum_sizes(180, 180).thickness(8));
    auto editor = ui.keep(space.column_layout().fill().padding(10).gap(8));
    ui.keep(editor.label(L"Editor"));
    tactik::style style{};
    style.override_mask = tactik::style_flags::font_family | tactik::style_flags::font_size |
                          tactik::style_flags::padding | tactik::style_flags::radius;
    const wchar_t family[] = L"Georgia";
    std::copy(std::begin(family), std::end(family), style.font_family);
    style.font_size = 18;
    style.padding = 14;
    style.radius = 6;
    ui.keep(editor.edit_line(L"Edit and select").fill_width().height(28).style(style));
    ui.keep(editor.label(L"Compact display").fill_width().height(28).style(style));
    const auto details = ui.keep(space.as_widget()
                                     .splitter(tactik::orientations::vertical)
                                     .fill()
                                     .minimum_sizes(76, 76)
                                     .thickness(10));
    auto inspector = ui.keep(details.column_layout().fill().gap(6).padding(10));
    ui.keep(inspector.label(L"Inspector"));
    ui.keep(inspector.edit_line(L"Inspector value").fill_width());
    auto activity = ui.keep(details.column_layout().fill().gap(6).padding(10));
    ui.keep(activity.label(L"Activity"));
    ui.keep(activity.label(L"Nested panes resize independently.").fill_width());
    auto status = ui.keep(page.label(L"Drag a divider to inspect its position").fill_width());
    const auto read =
        /**
         * @brief Shows the actual positions of both splitters in the DIP.
         * @return No return value. Applies the changes on the UI thread.
         */
        [space, details, status]() noexcept
    {
        wchar_t text[96] = {};
        std::swprintf(text,
                      96,
                      L"Workspace %d DIP   |   Inspector %d DIP",
                      space.actual_position(),
                      details.actual_position());
        status.text(text);
    };
    const auto changed =
        /**
         * @brief Shows the result of moving or undoing a drag.
         * @param event A component borrowing event that is available only when called.
         * @return No return value. Applies the changes on the UI thread.
         */
        [read](tactik::event &event) noexcept
    {
        if (event.type() == tactik::event_types::change ||
            event.type() == tactik::event_types::splitter_drag_completed)
        {
            read();
        }
    };
    ui.keep(space.on_event(changed));
    ui.keep(details.on_event(changed));
    ui.commands(page,
                { L"Center splitters", L"Read position" },
                0,
                /**
                 * @brief Centers both areas or only updates the displayed positions.
                 * @param action The number of the group team, starting from zero.
                 * @return No return value. Applies the changes on the UI thread.
                 */
                [space, details, read](int action) noexcept
                {
                    if (action == 0)
                    {
                        space.position(tactik::sizes::automatic);
                        details.position(tactik::sizes::automatic);
                    }
                    read();
                });
    auto options = ui.keep(page.row_layout().height(32).fill_width().gap(8));
    ui.toggle(options,
              L"Hide inspector",
              false,
              /**
               * @brief Hides the first area of the nested separator.
               * @param enabled New flag state.
               * @return No return value. Applies the changes on the UI thread.
               */
              [inspector](bool enabled) noexcept
              {
                  inspector.visible(!enabled);
              });
    ui.toggle(options,
              L"Disable workspace",
              false,
              /**
               * @brief Toggles the entry of the entire workspace.
               * @param enabled New flag state.
               * @return No return value. Applies the changes on the UI thread.
               */
              [space](bool enabled) noexcept
              {
                  space.enabled(!enabled);
              });
    ui.keep(page.label(L"Disabled divider"));
    auto disabled = ui.keep(page.splitter().fill_width().height(60).enabled(false));
    ui.keep(disabled.label(L"First pane").fill());
    ui.keep(disabled.label(L"Second pane").fill());
    return ui.valid;
}

/** @brief Unchangeable common string captions for two virtual scroll views. */
struct scroll_projects
{
    static constexpr int length = 144;
    std::array<std::array<wchar_t, 16>, length> names{};

    /**
     * @brief Prepares short names that both presentations use.
     * @return Returns nothing, fills the name table.
     */
    scroll_projects() noexcept
    {
        for (int i = 0; i < length; ++i)
        {
            std::swprintf(names[i].data(), names[i].size(), L"Project %03d", i + 1);
        }
    }

    /**
     * @brief Returns the number of projects in a fixed set.
     * @param context Not used, say nullptr.
     * @return Number of rows in compact and table views.
     */
    static int count(void *context) noexcept
    {
        (void)context;
        return length;
    }

    /**
     * @brief Converts the string index to a persistent key.
     * @param index Starting from zero.
     * @param context Not used, say nullptr.
     * @return A non-zero key or a zero outside the list.
     */
    static tactik::list_view_item_id key(int index, void *context) noexcept
    {
        (void)context;
        return index >= 0 && index < length ? static_cast<unsigned>(index + 1) : 0;
    }

    /**
     * @brief Finds the project by stable key.
     * @param id A fixed project number from the unit.
     * @param context Not used, say nullptr.
     * @return Index from zero or -1 for a missing record.
     */
    static int find(tactik::list_view_item_id id, void *context) noexcept
    {
        (void)context;
        return id && id <= length ? static_cast<int>(id - 1) : -1;
    }

    /**
     * @brief Returns static text of only the requested cell.
     * @param index The line number starting from zero.
     * @param column Logical column number 0..2.
     * @param context Not used, say nullptr.
     * @return An unchangeable string or a nullptr outside the table.
     */
    static const wchar_t *cell(int index, int column, void *context) noexcept
    {
        (void)context;
        static const scroll_projects projects;
        if (index < 0 || index >= length || column < 0 || column > 2)
        {
            return nullptr;
        }
        const wchar_t *values[] = { projects.names[index].data(),
                                    L"Operations",
                                    L"Project settings" };
        return values[column];
    }

    /**
     * @brief Performs an exact or prefixed circle search from the specified position.
     * @param column Column number from zero.
     * @param text Borrowed search string with zero, not nullptr.
     * @param start The actual starting index of the string.
     * @param prefix A non-zero value selects a case-insensitive prefix.
     * @param context Not used, say nullptr.
     * @return The string found starting at zero or -1 if no matches.
     */
    static int search(
        int column, const wchar_t *text, int start, int prefix, void *context) noexcept
    {
        for (int i = 0; i < length; ++i)
        {
            const int index = (i + start) % length;
            const auto value = cell(index, column, context);
            if (value)
            {
                if (!prefix && std::wcscmp(value, text) == 0)
                {
                    return index;
                }
                if (prefix)
                {
                    size_t pos = 0;
                    while (text[pos] && std::towlower(value[pos]) == std::towlower(text[pos]))
                    {
                        ++pos;
                    }
                    if (!text[pos])
                    {
                        return index;
                    }
                }
            }
        }
        return -1;
    }
};

/**
 * @brief Fills the scroll form, long lists, expanded tree, and drop-down lists.
 * @param page Borrowed page container.
 * @return true if navigation commands are successfully filled and connected.
 */
inline bool build_scroll(tactik::widget page) noexcept
{
    model_controls ui;
    ui.keep(page.label(L"Scrolling · forms, lists, trees and popups").fill_width());
    auto status = ui.keep(
        page.label(L"Use the wheel, reverse direction, or drag the scrollbar.").fill_width());
    auto form =
        ui.keep(page.scroll_view().axes(true, true).fill_width().height(164).padding(6).gap(6));
    const wchar_t *captions[] = { L"Project", L"Owner", L"Location", L"Final field" };
    tactik::edit_line last;
    for (const auto caption : captions)
    {
        ui.keep(form.label(caption));
        last = ui.keep(form.edit_line().placeholder(caption).width(360));
    }
    auto nested = form.list_box().width(560).height(88);
    for (int index = 1; index <= 24; ++index)
    {
        wchar_t text[32] = {};
        std::swprintf(text, 32, L"Setting %02d", index);
        nested.add_item(text);
    }
    ui.keep(nested);
    auto wide = ui.keep(form.row_layout().width(1120).height(32).gap(8));
    ui.keep(wide.label(L"Wide form row").width(880));
    ui.keep(wide.label(L"Horizontal endpoint"));
    auto save = ui.keep(form.button(L"Save scrollable form")
                            .width(200)
                            .on_event(
                                /**
                                 * @brief Confirms the action at the end of the scroll form.
                                 * @param event A component borrowing event that is available only when called.
                                 * @return No return value. Applies the changes on the UI thread.
                                 */
                                [status](tactik::event &event) noexcept
                                {
                                    if (event.type() == tactik::event_types::click)
                                    {
                                        status.text(L"Scrollable form saved");
                                    }
                                }));
    ui.commands(page,
                { L"Form start", L"Show form action", L"Focus final field" },
                0,
                /**
                 * @brief Moves both axes to the start, button, or focus field.
                 * @param action The number of the group team, starting from zero.
                 * @return No return value. Applies the changes on the UI thread.
                 */
                [form, save, last](int action) noexcept
                {
                    if (action == 0)
                    {
                        form.offset(0, 0);
                    }
                    else if (action == 1)
                    {
                        form.scroll_into_view(save);
                    }
                    else
                    {
                        last.focus();
                        form.scroll_into_view(last);
                    }
                });
    auto controls = ui.keep(page.row_layout().fill_width().height(36).gap(6));
    for (int i = 0; i < 3; ++i)
    {
        auto combo = controls.combo_box().fill();
        for (int index = 1; index <= 96; ++index)
        {
            wchar_t text[56] = {};
            std::swprintf(text, 56, L"Option %03d · Project settings", index);
            combo.add_item(text);
        }
        if (i == 1)
        {
            combo.padding(2).height(28);
        }
        ui.keep(combo.current_index(0).enabled(i != 2));
    }
    auto cards = ui.keep(page.row_layout().fill_width().height(234).gap(8));
    tactik::list_view_data_source projects{};
    projects.get_count = scroll_projects::count;
    projects.get_id = scroll_projects::key;
    projects.find_id = scroll_projects::find;
    projects.get_text = scroll_projects::cell;
    projects.find_text = scroll_projects::search;
    const auto compact =
        cards.list_view().fill().view(tactik::list_view_modes::list).data_source(projects);
    const auto table = cards.list_view()
                           .fill()
                           .view(tactik::list_view_modes::details)
                           .add_column(L"Project", 185)
                           .add_column(L"Owner", 145)
                           .add_column(L"Activity", 240)
                           .data_source(projects);
    const auto tree = cards.tree_view().fill();
    tree.begin_update();
    int node = -1;
    int first_node = -1;
    tree.reserve_items(scroll_projects::length);
    for (int i = 0; i < scroll_projects::length; ++i)
    {
        wchar_t text[88] = {};
        std::swprintf(text, 88, L"Project %03d · deployment and monitoring", i + 1);
        node = tree.add_item(i % 6 == 0 ? tactik::tree_items::root : node, text);
        if (i == 0)
        {
            first_node = node;
        }
    }
    tree.expand_all();
    tree.end_update();
    ui.keep(tree);
    ui.keep(table);
    ui.keep(compact);
    ui.commands(page,
                { L"Select first rows", L"Select last rows" },
                0,
                /**
                 * @brief Synchronously moves the selection and the visible area of three views.
                 * @param action The number of the group team, starting from zero.
                 * @return No return value. Applies the changes on the UI thread.
                 */
                [compact, table, tree, first_node, node, status](int action) noexcept
                {
                    const int index = action == 0 ? 0 : table.count() - 1;
                    const int item = action == 0 ? first_node : node;
                    compact.current_index(index).ensure_visible(index);
                    table.current_index(index).ensure_visible(index);
                    tree.current_item(item).ensure_visible(item);
                    status.text(action == 0 ? L"First rows selected" : L"Last rows selected");
                });
    return ui.valid && tree.count() == scroll_projects::length;
}
}
#endif
