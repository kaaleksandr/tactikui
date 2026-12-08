/** @file @brief A million ListView rows without a display array and with stable numbers. */
#ifndef TACTIK_CPP_GALLERY_MODELS_SOURCE_HPP
#define TACTIK_CPP_GALLERY_MODELS_SOURCE_HPP
#include "cpp_gallery_models_controls.hpp"
#include <algorithm>
#include <array>

namespace gallery
{
/** @brief The external model data that the calling code has before the window is destroyed. */
struct record_source
{
    static constexpr int total = 1000000;
    int first = 1;
    int stride = 1;
    bool descending = false;
    unsigned revision = 0;
    unsigned reads = 0;
    wchar_t buffer[96] = {};
    std::array<tactik::list_view_item_id, 3> patched{};

    struct change
    {
        tactik::list_view_item_id id = 0;
        int column = 0;
        wchar_t value[97] = {};
    };

    std::array<change, 32> changes{};

    /**
     * @brief Returns the number of visible records with the filter applied.
     * @param context Window model, not nullptr; ownership remains with the demo.
     * @return The number of available rows.
     */
    static int count(void *context) noexcept
    {
        const auto &self = *static_cast<record_source *>(context);
        return (total - self.first) / self.stride + 1;
    }

    /**
     * @brief Calculates the stable record ID for a row of the current projection.
     * @param index Starting from zero.
     * @param context Window model, not nullptr.
     * @return The record number is in the range 1..1000000, or zero for an invalid string.
     */
    static tactik::list_view_item_id key(int index, void *context) noexcept
    {
        const auto &self = *static_cast<record_source *>(context);
        const int length = count(context);
        if (index < 0 || index >= length)
        {
            return 0;
        }
        const int position = self.descending ? length - 1 - index : index;
        const auto row = static_cast<tactik::list_view_item_id>(position);
        return self.first + self.stride * row;
    }

    /**
     * @brief Looks for ID in current projection arithmetically.
     * @param id A persistent record ID.
     * @param context Window model, not nullptr.
     * @return The position of the record from zero or -1 if it is not after filtering.
     */
    static int position(tactik::list_view_item_id id, void *context) noexcept
    {
        const auto &self = *static_cast<record_source *>(context);
        if (id < static_cast<unsigned>(self.first) || id > total)
        {
            return -1;
        }
        const int offset = static_cast<int>(id) - self.first;
        if (offset % self.stride != 0)
        {
            return -1;
        }
        const int index = offset / self.stride;
        return self.descending ? count(context) - 1 - index : index;
    }

    /**
     * @brief Returns the stored or calculated text of a single requested cell.
     * @param index Starting from zero.
     * @param column A logical column of ID, Record or Value, starting from zero.
     * @param context Window model, not nullptr.
     * @return Borrowing string before the next request or nullptr outside the model.
     */
    static const wchar_t *cell(int index, int column, void *context) noexcept
    {
        auto &self = *static_cast<record_source *>(context);
        const auto id = key(index, context);
        ++self.reads;
        if (id == 0 || column < 0 || column > 2)
        {
            return nullptr;
        }
        for (const auto &item : self.changes)
        {
            if (item.id == id && item.column == column)
            {
                return item.value;
            }
        }
        const unsigned number = static_cast<unsigned>(id);
        if (column == 2)
        {
            const bool patched =
                std::find(self.patched.begin(), self.patched.end(), id) != self.patched.end();
            std::swprintf(
                self.buffer, 96, L"Value %07u · revision %u", number, patched ? self.revision : 0U);
        }
        else
        {
            std::swprintf(self.buffer, 96, column == 0 ? L"%07u" : L"%07u / Entry", number);
        }
        return self.buffer;
    }

    /**
     * @brief Returns the name of the record for a compact representation of the same model.
     * @param index Record position from zero.
     * @param column Zero for the only visible column.
     * @param context Window model, not nullptr.
     * @return The string before the next query or nullptr outside the first column.
     */
    static const wchar_t *compact_cell(int index, int column, void *context) noexcept
    {
        return column == 0 ? cell(index, 1, context) : nullptr;
    }

    /**
     * @brief Applies the ID order direction without moving rows in memory.
     * @param column Pressed column index 0..2.
     * @param order Sorting direction.
     * @param context Window model, not nullptr.
     * @return ok when order is changed, error_argument when request is invalid.
     */
    static tactik::status sort(int column,
                               tactik::list_view_sort_order order,
                               void *context) noexcept
    {
        if (column < 0 || column > 2 ||
            (order != tactik::list_view_sort_orders::ascending &&
             order != tactik::list_view_sort_orders::descending))
        {
            return tactik::status_codes::error_argument;
        }
        static_cast<record_source *>(context)->descending =
            order == tactik::list_view_sort_orders::descending;
        return tactik::status_codes::ok;
    }

    /**
     * @brief Finds an existing revision or a free cell without displacement of data.
     * @param id A persistent ID of an existing record, greater than zero.
     * @param column The index of the Record or Value column.
     * @return Borrowed cell of the model before reset or nullptr after 32 revisions.
     */
    change *edit_slot(tactik::list_view_item_id id, int column) noexcept
    {
        for (auto &item : changes)
        {
            if (!item.id || (item.id == id && item.column == column))
            {
                return &item;
            }
        }
        return nullptr;
    }

    /**
     * @brief Saves the committed Record or Value by stable ID.
     * @param id Permanent record number 1..1000000.
     * @param column Column 1 or 2 is changeable.
     * @param text Borrowing text up to 96 UTF-16 units with zero.
     * @param context Window model, not nullptr.
     * @return ok when writing, error_validation for invalid caption, error_memory when filling.
     */
    static tactik::status write(tactik::list_view_item_id id,
                                int column,
                                const wchar_t *text,
                                void *context) noexcept
    {
        if (!id || id > total || column < 1 || column > 2)
        {
            return tactik::status_codes::error_argument;
        }
        if (!model_text_fits(text, 96))
        {
            return tactik::status_codes::error_validation;
        }
        auto slot = static_cast<record_source *>(context)->edit_slot(id, column);
        if (!slot)
        {
            return tactik::status_codes::error_memory;
        }
        slot->id = id;
        slot->column = column;
        std::copy_n(text, std::wcslen(text) + 1, slot->value);
        return tactik::status_codes::ok;
    }

    /**
     * @brief Returns the functions copied by the library that borrow from this model.
     * @param compact true selects the record name as the only column.
     * @return Description of the source, the model must survive the component using it.
     */
    tactik::list_view_data_source descriptor(bool compact) noexcept
    {
        tactik::list_view_data_source descriptor{};
        descriptor.context = this;
        descriptor.get_count = count;
        descriptor.get_id = key;
        descriptor.find_id = position;
        descriptor.get_text = compact ? compact_cell : cell;
        descriptor.sort = sort;
        return descriptor;
    }
};

/**
 * @brief Shows one virtual model as an editable table with extended selection and a compact list.
 * @param page Borrowed page container.
 * @param source The model belonging to the calling code before the page is destroyed.
 * @param examples With a non-zero pointer, gets both connected views.
 * @return true if register handlers, source and reverse lookup IDs are working.
 */
inline bool build_source(tactik::widget page,
                         record_source &source,
                         model_examples *examples = nullptr) noexcept
{
    model_controls ui;
    ui.keep(page.label(L"ListView source · one million generated rows").fill_width());
    const auto list = ui.keep(page.list_view()
                                  .height(246)
                                  .fill_width()
                                  .view(tactik::list_view_modes::details)
                                  .selection_mode(tactik::list_view_selection_modes::extended)
                                  .add_column(L"ID", 120, tactik::text_alignments::right)
                                  .add_column(L"Record", 200)
                                  .add_column(L"Value", 270)
                                  .sortable(true)
                                  .columns_resizable(true)
                                  .columns_reorderable(true)
                                  .editable(true)
                                  .data_source(source.descriptor(false))
                                  .edit_writer(record_source::write, &source)
                                  .current_index(record_source::total / 2)
                                  .ensure_visible(record_source::total / 2));
    const auto details = ui.keep(page.label(L"").fill_width().height(28));
    ui.keep(page.label(L"Compact Georgia · disabled view of the same records"));
    tactik::style compact_style{};
    compact_style.override_mask = tactik::style_flags::font_family |
                                  tactik::style_flags::font_size | tactik::style_flags::padding;
    const wchar_t family[] = L"Georgia";
    std::copy_n(family, sizeof(family) / sizeof(*family), compact_style.font_family);
    compact_style.font_size = 16;
    compact_style.padding = 8;
    const auto compact = ui.keep(page.list_view()
                                     .fill_width()
                                     .height(92)
                                     .view(tactik::list_view_modes::list)
                                     .style(compact_style)
                                     .data_source(source.descriptor(true))
                                     .enabled(false));
    if (examples)
    {
        examples->records = list;
        examples->compact = compact;
    }
    const auto read =
        /**
         * @brief Displays the number of rows, the stable key, and the actual number of text requests.
         * @return No return value. Applies the changes on the UI thread.
         */
        [list, details, &source]() noexcept
    {
        wchar_t text[140] = {};
        const int index = list.current_index();
        const auto key = index >= 0 ? list.item_id(index) : 0;
        std::swprintf(text,
                      140,
                      L"%d rows   |   index %d   |   record %u   |   %u cell reads",
                      list.count(),
                      index,
                      static_cast<unsigned>(key),
                      source.reads);
        details.text(text);
    };
    const auto command =
        /**
         * @brief Performs sorting, filtering, partial refresh, and record hopping.
         * @param action The number of the group team, starting from zero.
         * @return No return value. Applies the changes on the UI thread.
         */
        [list, compact, read, &source](int action) noexcept
    {
        const int current = std::max(list.current_index(), 0);
        switch (action)
        {
            case 0:
            case 1:
                list.sort(0,
                          action == 0 ? tactik::list_view_sort_orders::ascending
                                      : tactik::list_view_sort_orders::descending);
                compact.refresh_data();
                break;
            case 2:
            {
                const auto selected = list.item_id(current);
                source.stride = source.stride == 1 ? 10 : 1;
                source.first = (static_cast<int>(selected) - 1) % source.stride + 1;
                list.refresh_data();
                compact.refresh_data();
                break;
            }
            case 3:
            {
                const int first = std::min(current, list.count() - 3);
                ++source.revision;
                for (int index = 0; index < 3; ++index)
                {
                    const int previous = record_source::position(source.patched[index], &source);
                    if (previous >= 0)
                    {
                        list.invalidate_rows(previous, 1);
                        compact.invalidate_rows(previous, 1);
                    }
                    source.patched[index] = list.item_id(first + index);
                }
                list.invalidate_rows(first, 3);
                compact.invalidate_rows(first, 3);
                break;
            }
            case 4:
                list.current_index(list.count() / 2).ensure_visible(list.count() / 2);
                break;
            case 5:
                source = record_source{};
                list.refresh_data()
                    .sort(0, tactik::list_view_sort_orders::ascending)
                    .current_index(record_source::total / 2)
                    .ensure_visible(record_source::total / 2);
                compact.refresh_data();
                break;
            case 7:
                list.begin_edit(current, 2);
                break;
        }
        read();
    };
    ui.commands(page,
                { L"Source ascending",
                  L"Source descending",
                  L"Filter source 1/10",
                  L"Patch 3 source rows" },
                0,
                command);
    ui.commands(
        page,
        { L"Jump source middle", L"Reset source", L"Read source state", L"Edit source value" },
        4,
        command);
    ui.keep(page.checkbox(L"Source enabled")
                .checked()
                .on_event(
                    /**
                     * @brief Toggles the input of the main table.
                     * @param event A component borrowing event that is available only when called.
                     * @return No return value. Applies the changes on the UI thread.
                     */
                    [list](tactik::event &event) noexcept
                    {
                        if (event.type() == tactik::event_types::change)
                        {
                            list.enabled(event.value() != 0);
                        }
                    }));
    ui.keep(list.on_event(
        /**
         * @brief Protects the ID, checks the editor value, and updates the second view.
         * @param event A component borrowing event that is available only when called.
         * @return No return value. Applies the changes on the UI thread.
         */
        [read, compact, details, &source](tactik::event &event) noexcept
        {
            if (event.type() == tactik::event_types::cell_edit_starting && event.column() == 0)
            {
                event.cancel();
                details.text(L"ID is read-only. Edit Record or Value.");
            }
            else if (event.type() == tactik::event_types::cell_validating)
            {
                if (!source.edit_slot(event.item_id(), event.column()))
                {
                    event.cancel();
                    details.text(L"32 cells saved. Edit a saved cell or choose Reset source.");
                }
                else if (!model_text_fits(event.text(), 96))
                {
                    event.cancel();
                    details.text(L"Enter nonblank single-line text up to 96 UTF-16 units.");
                }
            }
            else if (event.type() == tactik::event_types::column_click)
            {
                compact.refresh_data();
                read();
            }
            else if (event.type() == tactik::event_types::cell_edit_finished &&
                     !event.is_cancelled())
            {
                const int index = compact.find_item_id(event.item_id());
                if (index >= 0)
                {
                    compact.invalidate_rows(index, 1);
                }
                read();
            }
            else if (event.type() == tactik::event_types::change)
            {
                read();
            }
        }));
    read();
    return ui.valid && list.count() == record_source::total &&
           list.find_item_id(list.item_id(500000)) == 500000;
}
}
#endif
