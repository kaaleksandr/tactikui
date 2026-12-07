/** @file @brief TreeView object page with lazy archive loading and node editor. */
#ifndef TACTIK_CPP_GALLERY_MODELS_TREE_HPP
#define TACTIK_CPP_GALLERY_MODELS_TREE_HPP
#include "cpp_gallery_models_controls.hpp"

namespace gallery
{
/** @brief Invalid references to the hierarchy and inspector fields. */
struct tree_inspector
{
    tactik::window &window;
    tactik::tree_view tree;
    tactik::edit_line name;
    tactik::label details;
    tactik::checkbox block;
    tactik::combo_box scope;

    enum command
    {
        sort_up,
        sort_down,
        expand,
        collapse,
        select_all,
        deselect,
        uncheck,
        check,
        mix,
        parent,
        child,
        sibling,
        edit,
        rename,
        add_root,
        add_child,
        insert,
        remove,
        reset,
        up,
        down,
        out,
        find,
        reveal,
        clear,
        toggle_branch,
        item_tag,
        read_state
    };

    /**
     * @brief Fills the tree with the source nodes in a single transaction.
     * @return true if the source branch and lazy archive are created.
     */
    bool seed() const noexcept
    {
        tree.begin_update();
        tree.clear_items();
        tree.reserve_items(64);
        const int active = tree.add_item(tactik::tree_items::root, L"Active units");
        const int first = tree.add_item(active, L"Alpha-1");
        tree.add_item(active, L"Bravo-2");
        tree.add_item(active, L"Charlie-3");
        const int archive = tree.add_item(tactik::tree_items::root, L"Archive (lazy)");
        tree.children_hint(archive, true);
        tree.check_state(active, tactik::tree_check_states::mixed);
        tree.check_state(first, tactik::tree_check_states::checked);
        tree.expanded(active).current_item(first);
        tree.end_update();
        return first >= 0 && archive >= 0 && tree.status() == tactik::status_codes::ok;
    }

    /**
     * @brief Displays the position of the current node and the number of selected items.
     * @return Returns nothing, updates the inspector.
     */
    void inspect() const noexcept
    {
        wchar_t text[160] = {};
        const int item = tree.current_item();
        std::swprintf(text,
                      160,
                      L"Node %d   |   %d nodes   |   %d visible   |   %d selected",
                      item,
                      tree.count(),
                      tree.visible_count(),
                      tree.selected_count());
        details.text(text);
    }

    /**
     * @brief Loads the archive before first unpacking and checks for caption changes.
     * @param event The borrowed tree event before return.
     * @return Does not return anything, if failed, mark the event as cancelled.
     */
    void handle(tactik::event &event) const noexcept
    {
        using namespace tactik::event_types;
        const int item = event.value();
        if (event.type() == expanding)
        {
            if (block.is_checked())
            {
                event.cancel();
                details.text(L"Expansion blocked");
                return;
            }
            if (tree.first_child(item) < 0 && tree.can_expand(item))
            {
                // The tree group defers the construction of rows, the window group defers the measurement of the entire gallery.
                window.clear_status();
                if (window.begin_update().status() != tactik::status_codes::ok)
                {
                    event.cancel();
                    return;
                }
                auto branch = tree;
                branch.clear_status();
                if (branch.begin_update().status() == tactik::status_codes::ok)
                {
                    branch.reserve_items(branch.count() + 24);
                    for (int index = 1; index <= 24 && branch.status() == tactik::status_codes::ok;
                         ++index)
                    {
                        wchar_t text[24] = {};
                        std::swprintf(text, 24, L"Reserve-%02d", index);
                        if (branch.add_item(item, text) < 0)
                        {
                            break;
                        }
                    }
                    if (branch.status() == tactik::status_codes::ok)
                    {
                        branch.children_hint(item, false);
                    }
                    else
                    {
                        // An incomplete archive can be re-expanded after memory is released.
                        event.cancel();
                        branch.clear_status();
                        for (int child = branch.first_child(item); child >= 0;
                             child = branch.first_child(item))
                        {
                            if (branch.remove_item(child).status() != tactik::status_codes::ok)
                            {
                                break;
                            }
                        }
                    }
                    branch.end_update();
                }
                window.end_update();
                if (window.status() != tactik::status_codes::ok ||
                    branch.status() != tactik::status_codes::ok)
                {
                    event.cancel();
                }
            }
        }
        else if (event.type() == tree_validating)
        {
            event.cancel(!model_text_fits(event.text(), 95));
        }
        else if (event.type() == change || event.type() == tree_edit_finished ||
                 event.type() == activate || event.type() == item_check ||
                 event.type() == expanded || event.type() == collapsed)
        {
            if (item >= 0 && (event.type() == change || event.type() == tree_edit_finished))
            {
                const auto text = tree.item_text(item);
                if (text.status() == tactik::status_codes::ok)
                {
                    name.text(text.c_str());
                }
            }
            inspect();
        }
    }

    /**
     * @brief Finds a loaded node by exact match even in a collapsed branch.
     * @param text The string you are looking for with zero, cannot be nullptr.
     * @return The host's permanent ID, or -1 if no matches.
     */
    int lookup(const wchar_t *text) const noexcept
    {
        int item = tree.first_child();
        while (item >= 0)
        {
            const int match = tree.find_child(tree.item_parent(item), text);
            if (match >= 0)
            {
                return match;
            }
            int next = tree.first_child(item);
            while (next < 0 && item >= 0)
            {
                next = tree.next_sibling(item);
                item = tree.item_parent(item);
            }
            item = next;
        }
        return tactik::tree_items::none;
    }

    /**
     * @brief Changes the structure, selection, or view as the user commands.
     * @param action The number of one of the inspector's teams.
     * @return Does not return anything, reflects the new selection in the inspector.
     */
    void run(int action) const noexcept
    {
        const int item = tree.current_item();
        const int owner = item >= 0 ? tree.item_parent(item) : tactik::tree_items::root;
        const auto text = name.text();
        int target = -1;
        switch (action)
        {
            case sort_up:
            case sort_down:
                tree.sort_children(scope.current_index() == 0 ? -1 : item,
                                   scope.current_index() != 1,
                                   action == sort_down);
                break;
            case expand:
                tree.expand_all();
                break;
            case collapse:
                tree.collapse_all();
                break;
            case select_all:
                if (tree.selection_mode() != tactik::tree_view_selection_modes::multiple)
                {
                    details.text(L"Choose Multiple selection to select all nodes");
                    return;
                }
                tree.select_all();
                break;
            case deselect:
                tree.clear_selection();
                tree.current_item(-1);
                break;
            case reset:
                seed();
                break;
            case clear:
                tree.clear_items();
                break;
            case read_state:
                break;
            case add_root:
            case add_child:
            case insert:
                if (model_text_fits(text.c_str(), 95))
                {
                    target = action == insert
                                 ? tree.insert_item(owner, item, text.c_str())
                                 : tree.add_item(action == add_root ? -1 : item, text.c_str());
                }
                break;
            case find:
                target = lookup(text.c_str());
                break;
            default:
                if (item < 0)
                {
                    details.text(L"Select a node first");
                    return;
                }
                switch (action)
                {
                    case uncheck:
                    case check:
                    case mix:
                        tree.check_state(item,
                                         static_cast<tactik::tree_check_state>(action - uncheck));
                        break;
                    case parent:
                        target = owner;
                        break;
                    case child:
                        target = tree.first_child(item);
                        break;
                    case sibling:
                        target = tree.next_sibling(item);
                        break;
                    case edit:
                        tree.begin_edit(item);
                        break;
                    case rename:
                        if (model_text_fits(text.c_str(), 95))
                        {
                            tree.item_text(item, text.c_str());
                        }
                        break;
                    case remove:
                        tree.remove_item(item);
                        break;
                    case up:
                        if (tree.previous_sibling(item) >= 0)
                        {
                            tree.move_item(item, owner, tree.previous_sibling(item));
                        }
                        break;
                    case down:
                        if (tree.next_sibling(item) >= 0)
                        {
                            tree.move_item(item, owner, tree.next_sibling(tree.next_sibling(item)));
                        }
                        break;
                    case out:
                        if (owner >= 0)
                        {
                            tree.move_item(item, tree.item_parent(owner), tree.next_sibling(owner));
                        }
                        break;
                    case reveal:
                        target = item;
                        break;
                    case toggle_branch:
                        if (tree.can_expand(item))
                        {
                            tree.expanded(item, !tree.is_expanded(item));
                        }
                        break;
                    case item_tag:
                    {
                        const auto tag = increment_item_tag(tree, item);
                        wchar_t info[64] = {};
                        std::swprintf(info,
                                      64,
                                      L"Node %d   |   data %llu",
                                      item,
                                      static_cast<unsigned long long>(tag));
                        details.text(info);
                        return;
                    }
                }
        }
        if (target >= 0)
        {
            tree.ensure_visible(target).current_item(target);
        }
        inspect();
    }
};

/**
 * @brief Creates an interactive tree of units, selection, sorting and editor.
 * @param page A page container borrowed from a window.
 * @param window Page owner, link is valid until tree handlers are removed.
 * @param examples If the pointer is non-zero, it gets references to the tree and its inspector.
 * @return true if all components, initial data, and handlers are created.
 */
inline bool build_tree(tactik::widget page,
                       tactik::window &window,
                       model_examples *examples = nullptr) noexcept
{
    model_controls ui;
    ui.keep(page.label(L"TreeView · hierarchy and node states").fill_width());
    auto options = ui.keep(page.row_layout().height(34).fill_width().gap(8));
    auto enabled = ui.keep(options.checkbox(L"Tree enabled").checked());
    auto checks = ui.keep(options.checkbox(L"Show checks").checked());
    auto block = ui.keep(options.checkbox(L"Block expansion"));
    auto row = ui.keep(page.row_layout().height(60).fill_width().gap(8));
    const auto body = ui.keep(page.row_layout().fill_width().height(256).gap(10));
    auto tree = ui.keep(
        body.tree_view().fill().editable(true).checkboxes(true).row_height(24).indentation(16));
    auto inspector = ui.keep(body.column_layout().width(260).fill_height().gap(8));
    ui.keep(inspector.label(L"Focused node"));
    auto name = ui.keep(inspector.edit_line(L"Alpha-1").max_length(95).fill_width());
    auto details = ui.keep(inspector.label(L"").fill_width().height(64));
    ui.keep(inspector.label(L"Sort scope"));
    auto scope = ui.keep(inspector.combo_box()
                             .add_item(L"All branches")
                             .add_item(L"Selected children")
                             .add_item(L"Selected subtree")
                             .current_index(0));
    const tree_inspector scene{ window, tree, name, details, block, scope };
    if (examples)
    {
        examples->tree = tree;
        examples->node_name = name;
    }
    if (!scene.seed())
    {
        return false;
    }
    scene.inspect();
    ui.keep(tree.on_event(
        /**
         * @brief Handles caption discovery, selection, and editing.
         * @param event A component borrowing event that is available only when called.
         * @return No return value. Applies the changes on the UI thread.
         */
        [scene](tactik::event &event) noexcept
        {
            scene.handle(event);
        }));
    ui.keep(enabled.on_event(
        /**
         * @brief Toggles the availability of the entire tree.
         * @param event A component borrowing event that is available only when called.
         * @return No return value. Applies the changes on the UI thread.
         */
        [tree](tactik::event &event) noexcept
        {
            if (event.type() == tactik::event_types::change)
            {
                tree.enabled(event.value() != 0);
            }
        }));
    ui.keep(checks.on_event(
        /**
         * @brief Shows or hides the flags of the nodes.
         * @param event A component borrowing event that is available only when called.
         * @return No return value. Applies the changes on the UI thread.
         */
        [tree](tactik::event &event) noexcept
        {
            if (event.type() == tactik::event_types::change)
            {
                tree.checkboxes(event.value() != 0);
            }
        }));
    ui.choice(row,
              L"Selection",
              { L"Single", L"None", L"Multiple" },
              0,
              /**
               * @brief Changes the way tree nodes are selected.
               * @param index The index of the selected string, starting from zero.
               * @return No return value. Applies the changes on the UI thread.
               */
              [tree](int index) noexcept
              {
                  const tactik::tree_view_selection_mode modes[] = {
                      tactik::tree_view_selection_modes::single,
                      tactik::tree_view_selection_modes::none,
                      tactik::tree_view_selection_modes::multiple
                  };
                  tree.selection_mode(modes[index]);
              });
    ui.choice(row,
              L"Row height",
              { L"Auto", L"24 DIP", L"32 DIP", L"44 DIP" },
              1,
              /**
               * @brief Sets the height of the row in DIP.
               * @param index The index of the selected string, starting from zero.
               * @return No return value. Applies the changes on the UI thread.
               */
              [tree](int index) noexcept
              {
                  constexpr int heights[] = { 0, 24, 32, 44 };
                  tree.row_height(heights[index]);
              });
    ui.choice(row,
              L"Indentation",
              { L"16 DIP", L"24 DIP", L"32 DIP" },
              0,
              /**
               * @brief Specifies the nesting pitch.
               * @param index The index of the selected string, starting from zero.
               * @return No return value. Applies the changes on the UI thread.
               */
              [tree](int index) noexcept
              {
                  tree.indentation(16 + 8 * index);
              });
    ui.choice(row,
              L"After removal",
              { L"Default", L"Clear selection", L"Select next" },
              0,
              /**
               * @brief Sets the selection policy after the tree is deleted.
               * @param index The index of the selected string, starting from zero.
               * @return No return value. Applies the changes on the UI thread.
               */
              [tree](int index) noexcept
              {
                  tree.selection_after_remove(static_cast<tactik::selection_after_remove>(index));
              });
    const auto run =
        /**
         * @brief Executes the selected inspector command.
         * @param action The number of the group team, starting from zero.
         * @return No return value. Applies the changes on the UI thread.
         */
        [scene](int action) noexcept
    {
        scene.run(action);
    };
    ui.commands(page,
                { L"TreeView: sort A-Z", L"TreeView: sort Z-A", L"Expand", L"Collapse" },
                tree_inspector::sort_up,
                run);
    ui.commands(page,
                { L"Select all", L"Clear selection", L"Unchecked", L"Checked", L"Mixed" },
                tree_inspector::select_all,
                run);
    ui.commands(page,
                { L"Parent", L"First child", L"Next sibling", L"Edit label", L"Rename" },
                tree_inspector::parent,
                run);
    ui.commands(page,
                { L"Add root", L"Add child", L"Insert before", L"Remove subtree", L"Reset tree" },
                tree_inspector::add_root,
                run);
    ui.commands(page,
                { L"Move up", L"Move down", L"Outdent", L"Find", L"Ensure visible", L"Clear tree" },
                tree_inspector::up,
                run);
    ui.commands(page,
                { L"Toggle branch", L"Node data +1", L"Read TreeView state" },
                tree_inspector::toggle_branch,
                run);
    return ui.valid;
}
}
#endif
