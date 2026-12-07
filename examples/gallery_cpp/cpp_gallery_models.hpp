/** @file @brief Object pages of data models, selection and layout of the main gallery. */
#ifndef TACTIK_CPP_GALLERY_MODELS_HPP
#define TACTIK_CPP_GALLERY_MODELS_HPP
#include "cpp_gallery_models_tree.hpp"
#include "cpp_gallery_models_list.hpp"
#include "cpp_gallery_models_source.hpp"
#include "cpp_gallery_models_dates.hpp"
#include "cpp_gallery_models_layout.hpp"
#ifdef TACTIK_EXAMPLE_SMOKE
#include "cpp_gallery_models_smoke.hpp"
#endif

namespace gallery
{
/**
 * @brief Creates three transfer sources of the selection and a receiver that copies the entire packet.
 * @param page Borrowed page container, belongs to the gallery window.
 * @return true if sources, recipient, and handlers are available.
 */
inline bool build_drag(tactik::widget page) noexcept
{
    using namespace tactik::event_types;
    model_controls ui;
    ui.keep(page.label(L"Drag selected rows to Received copies. Escape cancels.").fill_width());
    const auto row = ui.keep(page.row_layout().fill_width().height(192).gap(8));
    auto left = ui.keep(row.column_layout().fill().gap(6));
    auto center = ui.keep(row.column_layout().fill().gap(6));
    auto right = ui.keep(row.column_layout().fill().gap(6));
    ui.keep(left.label(L"ListBox"));
    ui.keep(center.label(L"ListView"));
    ui.keep(right.label(L"TreeView"));
    auto box = ui.keep(left.list_box()
                           .fill()
                           .add_item(L"Report")
                           .add_item(L"Settings")
                           .selection_mode(tactik::list_box_selection_modes::extended)
                           .item_selected(0)
                           .item_selected(1));
    auto list = ui.keep(center.list_view()
                            .fill()
                            .view(tactik::list_view_modes::list)
                            .add_item(L"ListView record")
                            .add_item(L"Another record")
                            .selection_mode(tactik::list_view_selection_modes::extended)
                            .item_selected(0)
                            .item_selected(1));
    auto tree = right.tree_view().fill();
    const int root = tree.add_item(tactik::tree_items::root, L"Documents");
    tree.add_item(root, L"Project notes");
    ui.keep(tree.expanded(root)
                .selection_mode(tactik::tree_view_selection_modes::multiple)
                .item_selected(root));
    ui.keep(page.label(L"Received copies").fill_width());
    auto receiver = ui.keep(page.list_box().fill_width().height(156).drop_enabled(true));
    auto status = ui.keep(page.label(L"Ready to copy selected rows").fill_width());
    for (auto source : { box.as_widget(), list.as_widget(), tree.as_widget() })
    {
        ui.keep(source.drag_enabled(true).drag_selection_enabled(true).on_event(
            /**
             * @brief Shows the start and end of the move of the selected rows.
             * @param event A component borrowing event that is available only when called.
             * @return No return value. Applies the changes on the UI thread.
             */
            [status](tactik::event &event) noexcept
            {
                if (event.type() == data_drag_starting)
                {
                    status.text(L"Drag to Received copies; Escape cancels");
                }
                else if (event.type() == data_drag_completed)
                {
                    status.text(event.is_cancelled() ? L"Copy cancelled" : L"Selection copied");
                }
            }));
    }
    ui.keep(receiver.on_event(
        /**
         * @brief Confirms the transfer after the entire packet has been successfully copied to the receiver.
         * @param event A component borrowing event that is available only when called.
         * @return No return value. Applies the changes on the UI thread.
         */
        [receiver, status](tactik::event &event) noexcept
        {
            if (event.type() == data_drag_enter || event.type() == data_drag_over)
            {
                event.handled();
                status.text(L"Release to copy the selection");
            }
            else if (event.type() == data_drop)
            {
                const int initial = receiver.count();
                for (int index = 0; index < event.drag_item_count(); ++index)
                {
                    if (receiver.add_item(event.drag_items()[index].text).status() !=
                        tactik::status_codes::ok)
                    {
                        // If it fails, we remove the partial recording, leaving the source package at the source.
                        auto rollback = receiver;
                        rollback.clear_status();
                        while (rollback.count() > initial)
                        {
                            if (rollback.remove_item(rollback.count() - 1).status() !=
                                tactik::status_codes::ok)
                            {
                                break;
                            }
                        }
                        receiver.clear_status();
                        event.handled(false);
                        return;
                    }
                }
                event.handled();
            }
        }));
    return ui.valid;
}
}
#endif
