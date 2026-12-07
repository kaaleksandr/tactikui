/** @file @brief Building groups of commands and parameters of the object demonstration pages. */
#ifndef TACTIK_CPP_GALLERY_MODELS_CONTROLS_HPP
#define TACTIK_CPP_GALLERY_MODELS_CONTROLS_HPP

#include <tactik/tui.hpp>
#include <cwchar>
#include <cstdint>
#include <initializer_list>

namespace gallery
{
struct record_source;

/** @brief Borrowing components for cross-site testing of actions on collected pages. */
struct model_examples
{
    tactik::tree_view tree;
    tactik::edit_line node_name;
    tactik::list_view table;
    tactik::combo_box column;
    tactik::edit_line cell_text;
    tactik::calendar calendar;
    tactik::combo_box week_start;
    tactik::list_view records;
    tactik::list_view compact;

#ifdef TACTIK_EXAMPLE_SMOKE
    /**
     * @brief Tests the interaction of real components through registered handlers.
     * @param window Page window, borrowed from the recalculation packaging scene.
     * @param tabs Tabs of existing window, current page restored after checking.
     * @param source The model of both external representations, belongs to the stage.
     * @return true if the results of the selection and edit appear in the related views.
     */
    bool exercise(tactik::window &window,
                  tactik::tab_view tabs,
                  record_source &source) const noexcept;
#endif
};

/** @brief Collects errors in creating components and registering single-page handlers. */
struct model_controls
{
    bool valid = true;

    /**
     * @brief Tests the created link and saves the first failure for the builder.
     * @tparam Component The type of reference to the component.
     * @param control Borrowing component after all properties are applied.
     * @return Same link with the original configuration result.
     */
    template <class Component>
    Component keep(Component control) noexcept
    {
        if (!control || control.status() != tactik::status_codes::ok)
        {
            valid = false;
        }
        return control;
    }

    /**
     * @brief Places buttons with the same width and attaches an index to each command.
     * @tparam Action The callable handler of the command number without exceptions.
     * @param page The parent of the string borrowed before the window was closed.
     * @param names Copying non-empty captions in numerical order.
     * @param first The number of the first command in the line.
     * @param action Copyable handler, state stored in buttons.
     * @return Returns nothing, registration errors remain in valid.
     */
    template <class Action>
    void commands(tactik::widget page,
                  std::initializer_list<const wchar_t *> names,
                  int first,
                  Action action) noexcept
    {
        const auto row = keep(page.row_layout().fill_width().height(34).gap(6));
        for (const auto name : names)
        {
            const int command = first++;
            keep(row.button(name)
                     .fill()
                     .variant(tactik::button_variants::secondary)
                     .on_event(
                         /**
                          * @brief Passes the click to the page manager.
                          * @param event Borrowed button event before return.
                          * @return It does not return anything, only causes the action of clicking.
                          */
                         [command, action](tactik::event &event) noexcept
                         {
                             if (event.type() == tactik::event_types::click)
                             {
                                 action(command);
                             }
                         }));
        }
    }

    /**
     * @brief Creates a checkbox and passes each new value to the handler.
     * @tparam Action The callable boolean handler without exceptions.
     * @param row Borrowed container in the UI thread.
     * @param name The copyable caption of the flag with zero.
     * @param initial Initial state before the processor is installed.
     * @param action The change handler to be copied to the component.
     * @return Returns nothing, saves the result of the construction in valid.
     */
    template <class Action>
    void toggle(tactik::widget row, const wchar_t *name, bool initial, Action action) noexcept
    {
        keep(row.checkbox(name).fill_width().checked(initial).on_event(
            /**
             * @brief Apply the new value of the custom setting.
             * @param event Borrowing flag event before return.
             * @return Returns nothing, skips events without changing them.
             */
            [action](tactik::event &event) noexcept
            {
                if (event.type() == tactik::event_types::change)
                {
                    action(event.value() != 0);
                }
            }));
    }

    /**
     * @brief Creates a signed list of parameters that passes the selected index.
     * @tparam Action The index handler that is called without exceptions.
     * @param row A field container, belongs to a window.
     * @param title Group caption, copying.
     * @param names Options with zero completion are copied.
     * @param selected The starting index within the list.
     * @param action The selection handler to be copied to the component.
     * @return Borrowed reference to the created list, configuration errors remain in valid.
     */
    template <class Action>
    tactik::combo_box choice(tactik::widget row,
                             const wchar_t *title,
                             std::initializer_list<const wchar_t *> names,
                             int selected,
                             Action action) noexcept
    {
        auto group = keep(row.column_layout().fill().gap(3));
        keep(group.label(title).fill_width().height(24));
        auto combo = group.combo_box().fill_width().height(32);
        for (const auto name : names)
        {
            combo.add_item(name);
        }
        return keep(combo.current_index(selected).on_event(
            /**
             * @brief Apply the new user selection.
             * @param event An event with an index value, borrowed before returning.
             * @return Returns nothing, no choice is skipped.
             */
            [action](tactik::event &event) noexcept
            {
                if (event.type() == tactik::event_types::change && event.value() >= 0)
                {
                    action(event.value());
                }
            }));
    }
};

/**
 * @brief Verifies the editor caption in UTF-16 units on both platforms.
 * @param text Borrowing text with zero or nullptr for missing caption.
 * @param limit Maximum UTF-16 units without a terminating NUL.
 * @return true if the length is allowed and the caption contains a non-space character.
 */
inline bool model_text_fits(const wchar_t *text, int limit) noexcept
{
    bool nonblank = false;
    int units = 0;
    if (text)
    {
        for (; *text; ++text)
        {
            units += static_cast<unsigned long>(*text) > 0xffffUL ? 2 : 1;
            if (units > limit || *text == L'\r' || *text == L'\n')
            {
                return false;
            }
            if (*text != L' ' && *text != L'\t')
            {
                nonblank = true;
            }
        }
    }
    return nonblank;
}

/**
 * @brief Increases the numeric label of a row or node in the user data display.
 * @tparam Component A tree or table with access to the element data.
 * @param control Borrowing reference to the model.
 * @param index The actual string index or tree node ID.
 * @return New tag. The demonstration stores the number in an opaque field and does not rename it.
 */
template <class Component>
std::uintptr_t increment_item_tag(Component control, int index) noexcept
{
    const auto tag = reinterpret_cast<std::uintptr_t>(control.item_data(index)) + 1U;
    control.item_data(index, reinterpret_cast<void *>(tag));
    return tag;
}
}
#endif
