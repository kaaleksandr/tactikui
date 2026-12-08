/** @file cpp_gallery_controls_common.hpp @brief Common operations of interactive C++14 examples. */
#ifndef TACTIK_CPP_GALLERY_CONTROLS_COMMON_HPP
#define TACTIK_CPP_GALLERY_CONTROLS_COMMON_HPP

#include "tactik/tui.hpp"
#include <algorithm>
#include <cwchar>
#include <initializer_list>
#include <iterator>

namespace gallery
{
namespace controls
{
/** @brief Synchronizes the two path lanes and the caption of the current folder. */
struct breadcrumb_location
{
    tactik::breadcrumb_bar full, compact;
    tactik::label status;
    const tactik::breadcrumb_item *items;
    int total;

    /**
     * @brief Goes to the parent or restores the full path.
     * @param length The number of visible levels, from 1 to total inclusive.
     * @return Returns nothing. Indexes outside the path are ignored.
     */
    void show(int length) const noexcept
    {
        if (length > 0 && length <= total)
        {
            full.items(items, length);
            compact.items(items, length);
            status.text(items[length - 1].text);
        }
    }
};

/**
 * @brief Checks for widget creation and accumulated configuration chain errors.
 * @param widgets Incorrect links to created elements of the current window.
 * @return true if the references are valid and all operations were successful.
 */
inline bool ready(std::initializer_list<tactik::widget> widgets) noexcept
{
    for (const auto &widget : widgets)
    {
        if (!widget || widget.status() != tactik::status_codes::ok)
        {
            return false;
        }
    }
    return true;
}

/**
 * @brief Returns the compact field style for checking outlined font elements.
 * @return Style with enlarged font and internal indent in DIP.
 */
inline tactik::style compact_style() noexcept
{
    tactik::style result{};
    result.override_mask = tactik::style_flags::font_size | tactik::style_flags::padding;
    result.font_size = 18;
    result.padding = 12;
    return result;
}

/**
 * @brief Signs the component to one type of event and passes the object to the handler.
 * @tparam Action Copyable action without exceptions.
 * @param widget Borrowing source of events.
 * @param type The only type of event that the action responds to.
 * @param action The handler; a copy of it is owned by the widget.
 * @return true if subscription and previous source configuration are successful.
 */
template <class Action>
bool bind(tactik::widget widget, tactik::event_type type, Action action) noexcept
{
    return ready({ widget.on(
        /**
         * @brief Calls an action only for the expected event type.
         * @param event Borrowed event valid for the duration of the call.
         * @return No return value.
         */
        [type, action](tactik::event &event) noexcept
        {
            if (event.type() == type)
            {
                action(event);
            }
        }) });
}

/**
 * @brief Displays the caption of the pressed button in the status bar.
 * @param button Borrowed example button.
 * @param status Borrowing the caption from the same window.
 * @return true if the handler is successfully assigned.
 */
inline bool report_click(tactik::widget button, tactik::label status) noexcept
{
    return bind(button,
                tactik::event_types::click,
                /**
                 * @brief Copy the button caption to the status bar.
                 * @param event Borrowed event valid for the duration of the call.
                 * @return No return value.
                 */
                [status](tactik::event &event) noexcept
                {
                    const auto caption = event.source().text();
                    if (caption)
                    {
                        status.text(caption.c_str());
                    }
                });
}

/**
 * @brief Fills the commands of the button with a drop-down menu.
 * @tparam Button The button type with add_command support.
 * @param button Invalid button reference.
 * @param captions The copied command captions in order of addition.
 * @return true if all commands are successfully added.
 */
template <class Button>
bool commands(Button button, std::initializer_list<const wchar_t *> captions) noexcept
{
    for (auto caption : captions)
    {
        if (button.add_command(caption) < 0)
        {
            return false;
        }
    }
    return true;
}
}

/** @brief In the test build, borrows elements from the gallery until the script is completed. */
struct control_checks
{
#ifdef TACTIK_EXAMPLE_SMOKE
    controls::breadcrumb_location location{};
    tactik::menu context;
    tactik::edit_line menu_input, name;
    tactik::label menu_status, toolbar_status, combo_preview, form_status, font_preview,
        font_details;
    tactik::drop_down_button toolbar_view;
    tactik::combo_box sizes, email, list_mode;
    tactik::list_box list_sample;
    tactik::tab_view combo_tabs;
    tactik::number_box quantity;

    /**
     * @brief Checks the dependencies between elements of fully built pages.
     * @return true if the navigation, menu, editor, and field check commands changed the expected components.
     */
    bool exercise() noexcept;
#endif
};
}
#endif
