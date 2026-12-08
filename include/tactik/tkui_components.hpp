/**
 * @file tkui_components.hpp
 * @brief Typed, non-owning widget references for C++14.
 * @note Include tui.hpp for ordinary use. Configuration methods retain the concrete widget type.
 * as_widget() and implicit conversion expose the generic widget interface. A typed reference
 * checks the widget kind at construction and borrows the widget for its existing lifetime.
 */
#ifndef TACTIK_TKUI_COMPONENTS_HPP
#define TACTIK_TKUI_COMPONENTS_HPP

#include "tui.hpp"
#include "tkui_code_editor.h"
#include "tkui_code_document.hpp"

namespace tactik
{

namespace detail
{

/**
 * @brief Common operations without methods of other component types.
 * @tparam Derived Concrete widget type returned by the fluent configuration methods.
 * @tparam Kind Expected widget kind. A mismatch produces an empty reference carrying an error.
 */
template <class Derived, tkui_widget_kind Kind>
class component_view
{
protected:
    /** @brief A universal reference that stores the item and the first configuration error. */
    widget view_;

    /**
     * @brief Saves the result of a dedicated C command without the general runtime-dispatch widget.
     * @param operation_status The output of a specific component type command.
     * @return Returns nothing; the first view_ error is retained.
     */
    void remember_status(tkui_status operation_status) const noexcept
    {
        view_.remember_status(operation_status);
    }

    /**
     * @brief Returns a copy of the reference of the specified type with the saved configuration
     *     result.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    Derived self() const noexcept
    {
        /* Return the entire representation so that the first error is also kept in the call chain. */
        return static_cast<const Derived &>(*this);
    }

public:
    /**
     * @brief Checks the type of reference; a mismatch returns an empty reference with an argument
     *     error.
     * @param value Non-owning widget reference. A kind mismatch sets an error on the result.
     * @return No return value.
     */
    explicit component_view(widget value = widget()) noexcept
        : view_(value.checked(Kind))
    {
    }

    /** @brief The type of element that this wrapper allows. */
    static constexpr tkui_widget_kind component_kind = Kind;

    /**
     * @brief Checks for the existence of an element pointer; the lifetime is not checked
     *     separately.
     * @return true if the component reference is not empty, otherwise false; the lifetime is
     *     not checked separately.
     */
    explicit operator bool() const noexcept
    {
        return static_cast<bool>(view_);
    }

    /**
     * @brief Returns a universal reference, keeping the configuration result.
     * @return A generic non-owning reference to the same widget, retaining the configuration
     *     result.
     */
    widget as_widget() const noexcept
    {
        return view_;
    }

    /**
     * @brief Gives a universal reference to the same element with the same configuration result.
     * @return A generic non-owning reference to the same widget, retaining the configuration
     *     result.
     */
    operator widget() const noexcept
    {
        return as_widget();
    }

    /**
     * @brief Returns the identifier of the element; it operates within the application.
     * @return The identifier is either TKUI_WIDGET_ID_NONE when nullptr, closed component or
     *     foreign stream.
     */
    widget_id id() const noexcept
    {
        return view_.id();
    }

    /**
     * @brief Looks for itself or a child by identifier; absence returns an empty link.
     * @param id An unchangeable identifier of an item within the application.
     * @return A non-owning reference to the matching widget, or an empty reference if no match
     *     exists.
     */
    widget find(widget_id id) const noexcept
    {
        return view_.find(id);
    }

    /**
     * @brief Searches for itself or a child by an identifier and checks the type for the given
     *     wrapper.
     * @tparam Component Target component type with component_kind constant and element type
     *     check.
     * @param id An unchangeable identifier of an item within the application.
     * @return A non-owning reference of the requested kind. Returns an empty reference with an
     *     error if the widget is missing or has a different kind.
     */
    template <class Component>
    Component find(widget_id id) const noexcept
    {
        return view_.template find<Component>(id);
    }

    /**
     * @brief Returns the borrowed pointer to the element for the C function.
     * @return A pointer to an item without transferring ownership.
     */
    tkui_widget *get() const noexcept
    {
        return this->view_.get();
    }

    /**
     * @brief Borrows the top-level SDL window without transferring ownership.
     * @return SDL_Window* for a window or nullptr for a virtual component/error.
     */
    void *native_handle() const noexcept
    {
        return this->view_.native_handle();
    }

    /**
     * @brief Returns the type of the element or TKUI_KIND_INVALID for an empty reference.
     * @return Widget kind, or TKUI_KIND_INVALID for a missing or deleted widget.
     */
    tkui_widget_kind kind() const noexcept
    {
        return this->view_.kind();
    }

    /**
     * @brief Returns the first error stored.
     * @return TKUI_OK on success, or a tkui_status error code.
     */
    tkui_status status() const noexcept
    {
        return this->view_.status();
    }

    /**
     * @brief Discards the saved error.
     * @return No return value.
     */
    void clear_status() const noexcept
    {
        this->view_.clear_status();
    }

    /**
     * @brief Reads the size and placement rules of the element.
     * @return The current settings or the default settings for an empty link.
     */
    tkui_layout layout() const noexcept
    {
        return this->view_.layout();
    }

    /**
     * @brief Changes the size and placement rules of the item.
     * @param settings The rules for the size and placement of the item to be copied.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    Derived layout(const tkui_layout &settings) const noexcept
    {
        this->view_.layout(settings);
        return this->self();
    }

    /**
     * @brief Explicit placement of the component in a free area of the parent grid or form.
     * @param row Index of the first row from zero in the parent grid.
     * @param column The index of the first column from zero in the parent grid.
     * @param row_span A positive number of rows; the area must be entirely in the grid.
     * @param column_span A positive number of columns without intersection with other explicit
     *     areas.
     * @return Specific type link with first error; previous placement lives on failure.
     */
    Derived grid_cell(int row, int column, int row_span = 1, int column_span = 1) const noexcept
    {
        this->view_.grid_cell(row, column, row_span, column_span);
        return this->self();
    }

    /**
     * @brief Returns the component to automatically select the free parent cell.
     * @return A reference of a specific type with the first error; the parent must be a grid or
     *     form.
     */
    Derived clear_grid_cell() const noexcept
    {
        this->view_.clear_grid_cell();
        return this->self();
    }

    /**
     * @brief Reads the explicit location of the component without changing the outputs on error.
     * @param row The output string index or -1 if auto-selected.
     * @param column The output column index or -1 if auto-selected.
     * @param row_span Default number of rows; 1 if auto-selected.
     * @param column_span Default number of columns; 1 if auto-selected.
     * @return TKUI_OK or error, also saved in status().
     */
    tkui_status get_grid_cell(int &row, int &column, int &row_span, int &column_span) const noexcept
    {
        return this->view_.get_grid_cell(row, column, row_span, column_span);
    }

    /**
     * @brief Changes the width of the element.
     * @param value The width in the conditional points is either sizes::automatic or sizes::fill.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    Derived width(int value) const noexcept
    {
        this->view_.width(value);
        return this->self();
    }

    /**
     * @brief Changes the height of the element.
     * @param value The height in the conditional points is either sizes::automatic or sizes::fill.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    Derived height(int value) const noexcept
    {
        this->view_.height(value);
        return this->self();
    }

    /**
     * @brief Specifies the width and height of the available space.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    Derived fill() const noexcept
    {
        this->view_.fill();
        return this->self();
    }

    /**
     * @brief Specifies the width of the available space.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    Derived fill_width() const noexcept
    {
        this->view_.fill_width();
        return this->self();
    }

    /**
     * @brief Specifies the height of the available space.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    Derived fill_height() const noexcept
    {
        this->view_.fill_height();
        return this->self();
    }

    /**
     * @brief Specifies the percentage of the element when allocating free space.
     * @param value Non-negative weight of the free space distribution along the main axis.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    Derived grow(int value = 1) const noexcept
    {
        this->view_.grow(value);
        return this->self();
    }

    /**
     * @brief Changes the internal indentation of the item.
     * @param value Internal indentation in the points.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    Derived padding(int value) const noexcept
    {
        this->view_.padding(value);
        return this->self();
    }

    /**
     * @brief Changes the minimum size of the element.
     * @param width Width in dot: one dot equals a pixel at 96 DPI.
     * @param height Height in dot: one dot equals a pixel at DPI 96.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    Derived minimum_size(int width, int height) const noexcept
    {
        this->view_.minimum_size(width, height);
        return this->self();
    }

    /**
     * @brief Changes explicitly specified colors, indentations, fonts and rounding.
     * @param settings Copyable layout properties; only override_mask bits are applied to style.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    Derived style(const tkui_style &settings) const noexcept
    {
        this->view_.style(settings);
        return this->self();
    }

    /**
     * @brief Returns a copy of the custom layout.
     * @return Saved style; for missing or deleted item, Reset style.
     */
    tkui_style style() const noexcept
    {
        return this->view_.style();
    }

    /**
     * @brief Assigns a pop-up tooltip to any interface element.
     * @param text NUL-terminated wchar_t text, copied by the widget. An empty string clears the
     *     caption.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    Derived tooltip(const wchar_t *text) const noexcept
    {
        this->view_.tooltip(text);
        return this->self();
    }

    /**
     * @brief Reads the popup tooltip; returns the required number of wchar_t elements with zero.
     * @param buffer Destination wchar_t buffer, or nullptr to query the required capacity.
     * @param capacity Buffer capacity in wchar_t elements, including room for the terminator.
     * @return The number of wchar_t elements with a terminating NUL, 1 for no hint or 0 for
     *     error.
     */
    size_t get_tooltip(wchar_t *buffer = nullptr, size_t capacity = 0) const noexcept
    {
        return this->view_.get_tooltip(buffer, capacity);
    }

    /**
     * @brief Reads an independent snapshot of the tooltip.
     * @return An owning text snapshot. On failure, returns an empty snapshot with details in
     *     status().
     */
    tactik::text_snapshot tooltip() const noexcept
    {
        return this->view_.tooltip();
    }

    /**
     * @brief Assigns an error message, keeping the specific type of reference to the component.
     * @param message The copied string wchar_t; nullptr or an empty string clears the error.
     * @return A link of the same type with the first technical error of configuration.
     */
    Derived set_validation_error(const wchar_t *message) const noexcept
    {
        this->view_.set_validation_error(message);
        return this->self();
    }

    /**
     * @brief Copy the built-in rules of the text, keeping the specific type of reference.
     * @param rules Configuration created by tkui_text_validation_rules_init; nullptr removes rules.
     * @return A link of the same type with the first technical error of configuration.
     */
    Derived text_validation_rules(const tkui_text_validation_rules *rules) const noexcept
    {
        this->view_.text_validation_rules(rules);
        return this->self();
    }

    /**
     * @brief Copy the built-in text rules from a reference without transferring ownership.
     * @param rules The settings created by tkui_text_validation_rules_init; are copied in full.
     * @return A link of the same type with the first technical error of configuration.
     */
    Derived text_validation_rules(const tkui_text_validation_rules &rules) const noexcept
    {
        return text_validation_rules(&rules);
    }

    /**
     * @brief Returns an independent copy of the text validation settings.
     * @return Field rules or settings without restrictions on no access or access failure.
     */
    tkui_text_validation_rules text_validation_rules() const noexcept
    {
        return this->view_.text_validation_rules();
    }

    /**
     * @brief Reads the last failure cause of built-in rules without re-checking.
     * @return The reason for the failure is either NONE without failure or if access is failed.
     */
    tkui_text_validation_error text_validation_error() const noexcept
    {
        return this->view_.text_validation_error();
    }

    /**
     * @brief Checks the saved message or the last check failed with cancel.
     * @return true if validation fails; false if it is missing or the link is unavailable.
     */
    bool has_validation_error() const noexcept
    {
        return this->view_.has_validation_error();
    }

    /**
     * @brief Reads the error message from the wchar_t buffer without changing the insufficient
     *     buffer.
     * @param buffer Text receiver; nullptr only requests capacity.
     * @param capacity Capacity in wchar_t with space for zero.
     * @return Required capacity with zero, 1 for no message or 0 for error.
     */
    size_t get_validation_error(wchar_t *buffer = nullptr, size_t capacity = 0) const noexcept
    {
        return this->view_.get_validation_error(buffer, capacity);
    }

    /**
     * @brief Creates an independent owner snapshot of the error message.
     * @return A snapshot of wchar_t; in case of a technical error, its code is available in
     *     status().
     */
    tactik::text_snapshot validation_error() const noexcept
    {
        return this->view_.validation_error();
    }

    /**
     * @brief Starts the general component validation and TKUI_VALIDATING handler.
     * @return TKUI_OK, TKUI_ERROR_VALIDATION when failed or technical API error code.
     */
    tkui_status validate() const noexcept
    {
        return this->view_.validate();
    }

    /**
     * @brief Checks the visible available fields of the subtree without forcing the focus.
     * @param first_invalid Optional output for a non-owning reference to the first invalid field.
     *     Pass nullptr to skip it. The reference is cleared on success.
     * @return TKUI_OK, TKUI_ERROR_VALIDATION when failed or technical API error code.
     */
    tkui_status validate_form(widget *first_invalid = nullptr) const noexcept
    {
        return this->view_.validate_form(first_invalid);
    }

    /**
     * @brief Checks the form and fills the reference to the first error field.
     * @param first_invalid Receives a non-owning reference to the first invalid field. Cleared on
     *     success.
     * @return TKUI_OK, TKUI_ERROR_VALIDATION when failed or technical API error code.
     */
    tkui_status validate_form(widget &first_invalid) const noexcept
    {
        return this->view_.validate_form(first_invalid);
    }

    /**
     * @brief Assigns a context menu without transferring ownership.
     * @param menu MenuFlyout of the same main window; empty link unrecognizes.
     * @return A link of a specific view with the result of the configuration.
     */
    Derived context_menu(widget menu) const noexcept
    {
        this->view_.context_menu(menu);
        return this->self();
    }

    /**
     * @brief Returns the borrowed context menu.
     * @return A custom MenuFlyout or an empty reference when no assignment or error.
     * @note The menu does not look for parents.
     */
    tactik::menu context_menu() const noexcept;

    /**
     * @brief Allows or denies user action on the item.
     * @param enabled true allows interaction with the element, false disables it.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    Derived enabled(bool enabled = true) const noexcept
    {
        this->view_.enabled(enabled);
        return this->self();
    }

    /**
     * @brief Checks the availability of the item with regard to its parents.
     * @return true if the element and all parents are available, otherwise false; nullptr returns
     *     false.
     */
    bool is_enabled() const noexcept
    {
        return this->view_.is_enabled();
    }

    /**
     * @brief Shows or hides an item.
     * @param visible true shows the element, false hides it.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    Derived visible(bool visible = true) const noexcept
    {
        this->view_.visible(visible);
        return this->self();
    }

    /**
     * @brief Checks the actual visibility of the element and its parents.
     * @return true if the element and all parents are actually visible, otherwise false; nullptr
     *     returns false.
     */
    bool is_visible() const noexcept
    {
        return this->view_.is_visible();
    }

    /**
     * @brief Reads the position and size relative to the parent element.
     * @return Rectangle in terms of units.
     */
    tkui_rect bounds() const noexcept
    {
        return this->view_.bounds();
    }

    /**
     * @brief Sets the event handler and passes its data to the element.
     * @tparam Callback Handler type; port, call, and destroy should not throw exceptions.
     * @param callback An exception-free handler; when assigned, its state is transferred to the
     *     item store.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    template <class Callback>
    Derived on(Callback callback) const noexcept
    {
        this->view_.on(static_cast<Callback &&>(callback));
        return this->self();
    }

    /**
     * @brief Explicit selection of object event, including for handlers with generalized or
     * overloaded call.
     * @tparam Callback Handler type; port, call, and destroy should not throw exceptions.
     * @param callback An exception-free handler; when assigned, its state is transferred to the
     *     item store.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    template <class Callback>
    Derived on_event(Callback callback) const noexcept
    {
        this->view_.on_event(static_cast<Callback &&>(callback));
        return this->self();
    }

    /**
     * @brief Removes the event handler and releases its data.
     * @note If the handler is still running, its data is released after the calls are completed.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    Derived off() const noexcept
    {
        this->view_.off();
        return this->self();
    }

    /**
     * @brief Enables drag and drop of a copy of the string or node text.
     * @param enabled true allows port from ListBox/ListView/TreeView.
     * @return Copy of the link to the component with the saved configuration result.
     */
    Derived drag_enabled(bool enabled) const noexcept
    {
        this->view_.drag_enabled(enabled);
        return this->self();
    }

    /**
     * @brief Allows you to move the entire selection when you click on the selected row or node.
     * @param enabled true enables packet, false leaves single-line port.
     * @return Copy of the link with the saved result; changing the mode cancels the current
     *     transfer.
     */
    Derived drag_selection_enabled(bool enabled) const noexcept
    {
        this->view_.drag_selection_enabled(enabled);
        return this->self();
    }

    /**
     * @brief Includes events that accept a copy of text within the application.
     * @param enabled true allows reception; ENTER/OVER/DROP requires explicit confirmation.
     * @return Copy of the link to the component with the saved configuration result.
     */
    Derived drop_enabled(bool enabled) const noexcept
    {
        this->view_.drop_enabled(enabled);
        return this->self();
    }
};

/* A separate definition is required in C++14 if the program takes the address of this constant. */
template <class Derived, tkui_widget_kind Kind>
constexpr tkui_widget_kind component_view<Derived, Kind>::component_kind;

/**
 * @brief Adds reading and setting of horizontal text alignment.
 * @tparam Derived Concrete widget type returned by the fluent configuration methods.
 * @tparam Base A basic wrapper that provides an element reference and common operations.
 */
template <class Derived, class Base>
class aligned_component : public Base
{
public:
    /** @brief Inherits the creation of a validated reference from the base class. */
    using Base::Base;

    /**
     * @brief Returns the horizontal alignment of the element's text.
     * @return Alignment of text; for empty reference returns TKUI_TEXT_LEFT.
     */
    tkui_text_align text_align() const noexcept
    {
        return this->view_.text_align();
    }

    /**
     * @brief Changes the alignment of the text of an item, including a menu, submenu, and
     *     navigation path.
     * @param alignment Horizontal alignment of text: left, center or right.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    Derived text_align(tkui_text_align alignment) const noexcept
    {
        this->view_.text_align(alignment);
        return this->self();
    }
};

/**
 * @brief Adds the ability to modify text and get an independent copy of it.
 * @tparam Derived Concrete widget type returned by the fluent configuration methods.
 * @tparam Base A basic wrapper that provides an element reference and common operations.
 */
template <class Derived, class Base>
class text_component : public Base
{
public:
    /** @brief Inherits the creation of a validated reference from the base class. */
    using Base::Base;

    /**
     * @brief Changes the text of the item or selects an existing drop-down list item.
     * @param text NUL-terminated wchar_t text, copied by the widget. An empty string clears the
     *     caption.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    Derived text(const wchar_t *text) const noexcept
    {
        this->view_.text(text);
        return this->self();
    }

    /**
     * @brief Reads an independent snapshot of the text, automatically freeing memory.
     * @return An owning text snapshot. On failure, returns an empty snapshot with details in
     *     status().
     */
    tactik::text_snapshot text() const noexcept
    {
        return this->view_.text();
    }

    /**
     * @brief Reads Unicode (wchar_t) encoding text or finds the memory size for it.
     * @param buffer Destination wchar_t buffer, or nullptr to query the required capacity.
     * @param capacity Buffer capacity in wchar_t elements, including room for the terminator.
     * @return The required number of wchar_t elements with a terminating NUL or zero in case of
     *     error.
     */
    size_t get_text(wchar_t *buffer = nullptr, size_t capacity = 0) const noexcept
    {
        return this->view_.get_text(buffer, capacity);
    }
};

/**
 * @brief Adds the ability to receive keyboard input and choose how it is transmitted.
 * @tparam Derived Concrete widget type returned by the fluent configuration methods.
 * @tparam Base A basic wrapper that provides an element reference and common operations.
 */
template <class Derived, class Base>
class focus_component : public Base
{
public:
    /** @brief Inherits the creation of a validated reference from the base class. */
    using Base::Base;

    /**
     * @brief Changes the way keyboard input is automatically received.
     * @param policy The policy for an item to receive keyboard focus.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    Derived focus_policy(tkui_focus_policy policy) const noexcept
    {
        this->view_.focus_policy(policy);
        return this->self();
    }

    /**
     * @brief Returns methods for automatically receiving keyboard input.
     * @return The focus policy of the element or TKUI_FOCUS_NONE for nullptr.
     */
    tkui_focus_policy focus_policy() const noexcept
    {
        return this->view_.focus_policy();
    }

    /**
     * @brief Checks that the keyboard input belongs to the item itself.
     * @return true if the keyboard focus is on the element itself, otherwise false; nullptr returns
     *     false.
     */
    bool has_focus() const noexcept
    {
        return this->view_.has_focus();
    }

    /**
     * @brief Passes keyboard input to the item if allowed.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    Derived focus() const noexcept
    {
        this->view_.focus();
        return this->self();
    }
};

/**
 * @brief Adds reading and modifying the check box or radio button.
 * @tparam Derived Concrete widget type returned by the fluent configuration methods.
 * @tparam Base A basic wrapper that provides an element reference and common operations.
 */
template <class Derived, class Base>
class checked_component : public Base
{
public:
    /** @brief Inherits the creation of a validated reference from the base class. */
    using Base::Base;

    /**
     * @brief Sets or unsees a check mark without a change event.
     * @param checked true sets CHECKED, false sets UNCHECKED; partial state is overridden.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    Derived checked(bool checked = true) const noexcept
    {
        this->view_.checked(checked);
        return this->self();
    }

    /**
     * @brief Checks for a check mark.
     * @return true if checked; false for unchecked, partial or error.
     */
    bool is_checked() const noexcept
    {
        return this->view_.is_checked();
    }
};

/**
 * @brief Common image operations for all typed buttons.
 * @tparam Derived Concrete non-owning reference type returned by configuration methods.
 * @tparam Base A basic reference with access to view_ and self().
 */
template <class Derived, class Base>
class button_image_component : public Base
{
public:
    using Base::Base;

    /**
     * @brief Synchronously loads the first frame of the button image from the file.
     * @param path Non-empty Unicode path wchar_t (wchar_t Windows, scalars Linux); not nullptr.
     * @return A link of a specific type with the first error; the previous image lives on the read
     *     error.
     */
    Derived image_file(const wchar_t *path) const noexcept
    {
        this->view_.button_image_file(path);
        return this->self();
    }

    /**
     * @brief Decodes the first frame without saving the pointer to the source data.
     * @param data Not nullptr; encoded data borrowed before return.
     * @param size Size of data in bytes, 1..INT_MAX; the source buffer is only needed before
     *     return.
     * @return A link to a specific type with the first configuration error saved.
     */
    Derived image_memory(const void *data, size_t size) const noexcept
    {
        this->view_.button_image_memory(data, size);
        return this->self();
    }

    /**
     * @brief Loads the first frame of the PE resource; Linux returns UNSUPPORTED.
     * @param module Borrowed HMODULE; nullptr selects an executable.
     * @param name A non-empty wchar_t or MAKEINTRESOURCEW name; nullptr is not allowed.
     * @param type Non-empty type wchar_t or MAKEINTRESOURCEW; nullptr selects RT_RCDATA.
     * @note ICO, TIFF and HD Photo/WDP are not supported; the previous image is retained.
     * @return A link to a specific type with the first configuration error saved.
     */
    Derived image_resource(void *module,
                           const wchar_t *name,
                           const wchar_t *type = nullptr) const noexcept
    {
        this->view_.button_image_resource(module, name, type);
        return this->self();
    }

    /**
     * @brief Releases the image, preserving its placement settings.
     * @return Specific species reference with first error; no image allowed.
     */
    Derived clear_image() const noexcept
    {
        this->view_.clear_button_image();
        return this->self();
    }

    /**
     * @brief Reads the original image sizes without changing the outputs in case of error.
     * @param width Output width in source pixels, 0 without image.
     * @param height Output height in source pixels, 0 without image.
     * @return TKUI_OK or error; error is also stored in the reference.
     */
    tkui_status image_size(int &width, int &height) const noexcept
    {
        return this->view_.button_image_size(width, height);
    }

    /**
     * @brief Specifies the position of the image relative to the text.
     * @param placement LEFT, RIGHT, TOP or BOTTOM; default is LEFT.
     * @return A link to a specific type with the first configuration error saved.
     */
    Derived image_placement(tkui_button_image_placement placement) const noexcept
    {
        this->view_.button_image_placement(placement);
        return this->self();
    }

    /**
     * @brief Reads the position of the image relative to the text.
     * @return Image position; LEFT if error.
     */
    tkui_button_image_placement image_placement() const noexcept
    {
        return this->view_.button_image_placement();
    }

    /**
     * @brief Specifies the image size in DIP; 0.0 selects the default size.
     * @param width Width 1..4096 DIP or 0 with zero height.
     * @param height Height 1..4096 DIP or 0 with zero width.
     * @return A link to a specific type with the first configuration error saved.
     */
    Derived image_extent(int width, int height) const noexcept
    {
        this->view_.button_image_extent(width, height);
        return this->self();
    }

    /**
     * @brief Reads the explicitly specified image size in the DIP.
     * @param width Output width in DIP, 0 for the source size.
     * @param height Output height in DIP, 0 for the source size.
     * @return TKUI_OK or error; output values are saved in case of error.
     */
    tkui_status get_image_extent(int &width, int &height) const noexcept
    {
        return this->view_.get_button_image_extent(width, height);
    }

    /**
     * @brief Specifies the spacing between the image and non-empty text.
     * @param gap Range 0..256 DIP; default 6.
     * @return A link to a specific type with the first configuration error saved.
     */
    Derived image_gap(int gap) const noexcept
    {
        this->view_.button_image_gap(gap);
        return this->self();
    }

    /**
     * @brief Reads the space between the image and non-empty text.
     * @return Space in DIP; 0 for error.
     */
    int image_gap() const noexcept
    {
        return this->view_.button_image_gap();
    }
};

/**
 * @brief General layout and action settings for the button family.
 * @tparam Derived Concrete widget type returned by the fluent configuration methods.
 * @tparam Kind Expected widget kind. A mismatch produces an empty reference carrying an error.
 */
template <class Derived, tkui_widget_kind Kind>
class button_component
    : public button_image_component<
          Derived,
          focus_component<
              Derived,
              text_component<Derived, aligned_component<Derived, component_view<Derived, Kind>>>>>
{
    using base = button_image_component<
        Derived,
        focus_component<
            Derived,
            text_component<Derived, aligned_component<Derived, component_view<Derived, Kind>>>>>;

public:
    using base::base;

    /**
     * @brief Selects a rule to move this button to the parent toolbar menu.
     * @param value AS_NEEDED, NEVER or ALWAYS; the button must be a direct child of the ToolBar.
     * @return Specific type reference with first saved error; no foreign parent allowed.
     */
    Derived overflow(tkui_tool_bar_overflow value) const noexcept
    {
        this->view_.tool_bar_item_overflow(value);
        return this->self();
    }

    /**
     * @brief Reads the rule to move this button to the parent toolbar menu.
     * @return AS_NEEDED, NEVER or ALWAYS; AS_NEEDED when the parent is wrong or there is a thread
     *     error.
     */
    tkui_tool_bar_overflow overflow() const noexcept
    {
        return this->view_.tool_bar_item_overflow();
    }

    /**
     * @brief Choose accent, neutral or calm design.
     * @param value Accent, neutral or calm button design.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    Derived variant(tkui_button_variant value) const noexcept
    {
        this->view_.button_variant(value);
        return this->self();
    }

    /**
     * @brief Reads the button layout option.
     * @return The button layout option; returns PRIMARY on error.
     */
    tkui_button_variant variant() const noexcept
    {
        return this->view_.button_variant();
    }

    /**
     * @brief A compatible name for the layout setting.
     * @param value Accent, neutral or calm button design.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    Derived button_variant(tkui_button_variant value) const noexcept
    {
        return variant(value);
    }

    /**
     * @brief Reads the layout through a compatible property name.
     * @return Design through a compatible property name.
     */
    tkui_button_variant button_variant() const noexcept
    {
        return variant();
    }

    /**
     * @brief Selects when the action is performed.
     * @param value Moment of action: release, press or point.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    Derived click_mode(tkui_click_mode value) const noexcept
    {
        this->view_.click_mode(value);
        return this->self();
    }

    /**
     * @brief Reads the moment the action is performed.
     * @return The mode of execution of the action; on failure returns RELEASE.
     */
    tkui_click_mode click_mode() const noexcept
    {
        return this->view_.click_mode();
    }

    /**
     * @brief Assigns a pop-up menu to a button without transferring ownership.
     * @param value MenuFlyout of the same main window; empty link unrecognizes.
     * @return A link of a specific view with the result of the configuration.
     * @note For SplitButton and ToggleSplitButton the menu is opened by the arrow, for the
     * other buttons by the main action.
     */
    Derived menu(widget value) const noexcept
    {
        this->view_.button_menu(value);
        return this->self();
    }

    /**
     * @brief Returns the assigned menu of the button.
     * @return Borrowed MenuFlyout or empty reference when no assignment or error.
     */
    tactik::menu menu() const noexcept;

    /**
     * @brief Opens the assigned button menu.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    Derived show_menu() const noexcept
    {
        this->view_.show_menu();
        return this->self();
    }
};

/**
 * @brief Specialized button menu commands.
 * @tparam Derived Concrete widget type returned by the fluent configuration methods.
 * @tparam Kind Expected widget kind. A mismatch produces an empty reference carrying an error.
 */
template <class Derived, tkui_widget_kind Kind>
class menu_button_component : public button_component<Derived, Kind>
{
    using base = button_component<Derived, Kind>;

public:
    using base::base;

    /**
     * @brief Adds a command; text is copied, data is borrowed.
     * @param text NUL-terminated wchar_t text, copied by the widget. An empty string clears the
     *     caption.
     * @param data Borrowing data of the item; the library does not release it.
     * @return The index of the command or -1 on error; text is copied, data is borrowed.
     */
    int add_command(const wchar_t *text, void *data = nullptr) const noexcept
    {
        return this->view_.button_add_command(text, data);
    }

    /**
     * @brief Closes the menu and removes all commands.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    Derived clear_commands() const noexcept
    {
        this->view_.button_clear_commands();
        return this->self();
    }

    /**
     * @brief Reads the number of commands.
     * @return The number of menu commands or zero on error.
     */
    int command_count() const noexcept
    {
        return this->view_.button_command_count();
    }

    /**
     * @brief Copy the command caption or request the required capacity with zero.
     * @param index Index the command from zero.
     * @param buffer The wchar_t; nullptr buffer requests the size without copying.
     * @param capacity The buffer capacity in wchar_t elements with a terminating NUL.
     * @return Required capacity with a terminating NUL or 0 in case of error.
     */
    size_t get_command_text(int index,
                            wchar_t *buffer = nullptr,
                            size_t capacity = 0) const noexcept
    {
        return this->view_.get_button_command_text(index, buffer, capacity);
    }

    /**
     * @brief Reads an independent snapshot of the team caption.
     * @param index Index the command from zero.
     * @return An owning text snapshot. On failure, returns an empty snapshot with details in
     *     status().
     */
    tactik::text_snapshot command_text(int index) const noexcept
    {
        return this->view_.button_command_text(index);
    }

    /**
     * @brief Reads the borrowed data of the command.
     * @param index Index the command from zero.
     * @return A pointer without ownership transfer or nullptr on error.
     */
    void *command_data(int index) const noexcept
    {
        return this->view_.button_command_data(index);
    }
};

/**
 * @brief Adds a numeric value and its limiting range.
 * @tparam Derived Concrete widget type returned by the fluent configuration methods.
 * @tparam Base A basic wrapper that provides an element reference and common operations.
 */
template <class Derived, class Base>
class range_component : public Base
{
public:
    /** @brief Inherits the creation of a validated reference from the base class. */
    using Base::Base;

    /**
     * @brief Changes a numeric value without a change event.
     * @param value A numeric value limited by the current range of the item.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    Derived value(int value) const noexcept
    {
        this->view_.value(value);
        return this->self();
    }

    /**
     * @brief Reads the current numeric value of the element.
     * @return A value within the specified range, or zero for an empty reference and other types.
     */
    int value() const noexcept
    {
        return this->view_.value();
    }

    /**
     * @brief Changes the number range of a component without a change event.
     * @param minimum Lower inclusion limit; minimum shall not exceed maximum.
     * @param maximum Upper inclusion limit; minimum shall not exceed maximum.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    Derived range(int minimum, int maximum) const noexcept
    {
        this->view_.range(minimum, maximum);
        return this->self();
    }

    /**
     * @brief Returns the lower limit of a range.
     * @return The lower limit of the range; 0 for nullptr and other types.
     */
    int minimum() const noexcept
    {
        return this->view_.minimum();
    }

    /**
     * @brief Returns the upper limit of a range.
     * @return The upper limit of the range; 0 for nullptr and other types.
     */
    int maximum() const noexcept
    {
        return this->view_.maximum();
    }
};

/**
 * @brief Adds common actions with list items, rows, and tree nodes.
 * @tparam Derived Concrete widget type returned by the fluent configuration methods.
 * @tparam Base A basic wrapper that provides an element reference and common operations.
 */
template <class Derived, class Base>
class item_component : public Base
{
public:
    /** @brief Inherits the creation of a validated reference from the base class. */
    using Base::Base;

    /**
     * @brief Removes an item, row, or node with children; changing the selection creates
     *     TKUI_CHANGE.
     * @param index Zero-based item or row index, or the stable node ID for a tree.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    Derived remove_item(int index) const noexcept
    {
        this->view_.remove_item(index);
        return this->self();
    }

    /**
     * @brief Removes all items, rows, or nodes in the tree and deselects them.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    Derived clear_items() const noexcept
    {
        this->view_.clear_items();
        return this->self();
    }

    /**
     * @brief Returns the number of active list items, table rows, or tree nodes.
     * @return Widget kind, or TKUI_KIND_INVALID for a missing or deleted widget.
     */
    int count() const noexcept
    {
        return this->view_.count();
    }

    /**
     * @brief Reads the text of the item; returns the number of Unicode wchar_t elements
     * (wchar_t) with a terminating NUL.
     * @param index Zero-based item or row index, or the stable node ID for a tree.
     * @param buffer Destination wchar_t buffer, or nullptr to query the required capacity.
     * @param capacity Buffer capacity in wchar_t elements, including room for the terminator.
     * @return Required capacity with a terminating NUL or 0 in case of error.
     */
    size_t get_item_text(int index, wchar_t *buffer = nullptr, size_t capacity = 0) const noexcept
    {
        return this->view_.get_item_text(index, buffer, capacity);
    }

    /**
     * @brief Returns an independent copy of the text of a paragraph, first column of a row, or tree
     *     node.
     * @param index Zero-based item or row index, or the stable node ID for a tree.
     * @return An owning text snapshot. On failure, returns an empty snapshot with details in
     *     status().
     */
    tactik::text_snapshot item_text(int index) const noexcept
    {
        return this->view_.item_text(index);
    }

    /**
     * @brief Changes the text of a list item, first column of a table, or tree node.
     * @param index Zero-based item or row index, or the stable node ID for a tree.
     * @param text NUL-terminated wchar_t text, copied by the widget. An empty string clears the
     *     caption.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    Derived item_text(int index, const wchar_t *text) const noexcept
    {
        this->view_.item_text(index, text);
        return this->self();
    }

    /**
     * @brief Return the item's borrowed data pointer.
     * @param index Zero-based item or row index, or the stable node ID for a tree.
     * @return Borrowing data or nullptr if no data or error.
     */
    void *item_data(int index) const noexcept
    {
        return this->view_.item_data(index);
    }

    /**
     * @brief Changes the pointer of the item without transferring memory ownership.
     * @param index Zero-based item or row index, or the stable node ID for a tree.
     * @param data Borrowing data of the item; the library does not release it.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    Derived item_data(int index, void *data) const noexcept
    {
        this->view_.item_data(index, data);
        return this->self();
    }

    /**
     * @brief Finds the first item with an exact match of the text; returns -1 if it is not.
     * @param text The searched wchar_t with a terminating NUL; is compared without ownership
     *     transfer.
     * @return Widget kind, or TKUI_KIND_INVALID for a missing or deleted widget.
     */
    int find_text(const wchar_t *text) const noexcept
    {
        return this->view_.find_text(text);
    }
};

/**
 * @brief Adds items with sequence numbers and the selection of the current item.
 * @tparam Derived Concrete widget type returned by the fluent configuration methods.
 * @tparam Base A basic wrapper that provides an element reference and common operations.
 */
template <class Derived, class Base>
class indexed_component : public Base
{
public:
    /** @brief Inherits the creation of a validated reference from the base class. */
    using Base::Base;

    /**
     * @brief Add an item with copied wide-string text and a borrowed data pointer.
     * @param text NUL-terminated wchar_t text, copied by the widget. An empty string clears the
     *     caption.
     * @param data Borrowing data of the item; the library does not release it.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    Derived add_item(const wchar_t *text, void *data = nullptr) const noexcept
    {
        this->view_.add_item(text, data);
        return this->self();
    }

    /**
     * @brief Inserts a list row or drop-down list item under the specified index.
     * @param index Zero-based item or row index, or the stable node ID for a tree.
     * @param text NUL-terminated wchar_t text, copied by the widget. An empty string clears the
     *     caption.
     * @param data Borrowing data of the item; the library does not release it.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    Derived insert_item(int index, const wchar_t *text, void *data = nullptr) const noexcept
    {
        this->view_.insert_item(index, text, data);
        return this->self();
    }

    /**
     * @brief Returns the current list row or the selected drop-down list item, otherwise -1.
     * @return Widget kind, or TKUI_KIND_INVALID for a missing or deleted widget.
     */
    int current_index() const noexcept
    {
        return this->view_.current_index();
    }

    /**
     * @brief Selects a string or item; -1 deselects. Changes are created by TKUI_CHANGE.
     * @param index Zero-based item or row index, or the stable node ID for a tree.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    Derived current_index(int index) const noexcept
    {
        this->view_.current_index(index);
        return this->self();
    }
};

/**
 * @brief The placement areas provide methods for creating child elements.
 * @tparam Derived Concrete widget type returned by the fluent configuration methods.
 * @tparam Kind Expected widget kind. A mismatch produces an empty reference carrying an error.
 */
template <class Derived, tkui_widget_kind Kind>
class container_component : public component_view<Derived, Kind>
{
    /** @brief Groups only actions that are supported by this element type. */
    using base = component_view<Derived, Kind>;

public:
    /** @brief Inherit the constructor that checks the widget kind. */
    using base::base;

    /**
     * @brief Creates a child of the selected type without referring to the C interface.
     * @param kind The type of child to create.
     * @param text NUL-terminated wchar_t text, copied by the widget. An empty string clears the
     *     caption.
     * @return A non-owning reference to the new child, or an empty reference with the error
     *     available from status().
     */
    widget create(tkui_widget_kind kind, const wchar_t *text = L"") const noexcept
    {
        return this->view_.create(kind, text);
    }

    /**
     * @brief Creates a child component with UTF-8 text in the container.
     * @param kind The type of component allowed for this container.
     * @param text The UTF-8 string to be copied with a terminating NUL; nullptr is not allowed.
     * @return Borrowed link with first configuration or creation error, empty on failure.
     */
    widget create_utf8(tkui_widget_kind kind, const char *text = "") const noexcept
    {
        return this->view_.create_utf8(kind, text);
    }

    /**
     * @brief Creates a child component of the selected type with UTF-8 text.
     * @tparam Component Wraps the child component with the component_kind constant.
     * @param text The UTF-8 string to be copied with a terminating NUL; nullptr is not allowed.
     * @return A borrowed reference of the selected type with a result of creation, empty on
     *     failure.
     */
    template <class Component>
    Component create_utf8(const char *text = "") const noexcept
    {
        return this->view_.template create_utf8<Component>(text);
    }

    /**
     * @brief Changes the spacing between child elements.
     * @param value The space between the child elements at the given points.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    Derived gap(int value) const noexcept
    {
        this->view_.gap(value);
        return this->self();
    }

    /**
     * @brief Creates a child area that places items from top to bottom.
     * @return A non-owning reference to the new child, or an empty reference with the error
     *     available from
     *     status().
     */
    tactik::column_layout column_layout() const noexcept;

    /**
     * @brief Creates a child area that places items from left to right.
     * @return A non-owning reference to the new child, or an empty reference with the error
     *     available from
     *     status().
     */
    tactik::row_layout row_layout() const noexcept;

    /**
     * @brief Creates a child horizontal command bar with an overflow menu.
     * @return A non-owning reference to the new panel, or an empty reference with the error
     *     available from status().
     */
    tactik::tool_bar tool_bar() const noexcept;

    /**
     * @brief Creates a child grid with rows and columns by content.
     * @param rows Number of rows 1..1024; product of rows and columns not more than 65536.
     * @param columns Number of columns 1..1024; product of rows and columns not more than 65536.
     * @return A non-owning reference to the grid, or an empty reference with the error available
     *     from status().
     */
    tactik::grid_layout grid_layout(int rows, int columns) const noexcept;

    /**
     * @brief Creates a child form with a common caption column and expandable fields.
     * @param rows Number of rows 1..1024; ownership of the created form remains with the parent.
     * @return A non-owning reference to the form, or an empty reference with the error available
     *     from status().
     */
    tactik::form_layout form_layout(int rows) const noexcept;

    /**
     * @brief Creates a child container for two variable-separator areas.
     * @param value TKUI_HORIZONTAL positions the areas from left to right, TKUI_VERTICAL from top
     *     to bottom.
     * @return A non-owning reference to the container, or an empty reference with the error
     *     available from status().
     */
    tactik::splitter splitter(tkui_orientation value = TKUI_HORIZONTAL) const noexcept;

    /**
     * @brief Creates a child vertical container with scroll along both axes.
     * @return A non-owning reference to the new container, or an empty reference with the error
     *     available from status().
     */
    tactik::scroll_view scroll_view() const noexcept;

    /**
     * @brief Creates a child tab area.
     * @return A non-owning reference to the new child, or an empty reference with the error
     *     available from
     *     status().
     */
    tactik::tab_view tab_view() const noexcept;

    /**
     * @brief Creates a child text entry.
     * @param text NUL-terminated wchar_t text, copied by the widget. An empty string clears the
     *     caption.
     * @return A non-owning reference to the new child, or an empty reference with the error
     *     available from
     *     status().
     */
    tactik::label label(const wchar_t *text) const noexcept;

    /**
     * @brief Creates a child rounded tag with a single line of text centered.
     * @param text NUL-terminated wchar_t text, copied by the widget. An empty string clears the
     *     caption.
     * @return A non-owning reference to the new child, or an empty reference with the error
     *     available from
     *     status().
     */
    tactik::badge badge(const wchar_t *text) const noexcept;

    /**
     * @brief Creates a child button.
     * @param text NUL-terminated wchar_t text, copied by the widget. An empty string clears the
     *     caption.
     * @return A non-owning reference to the new child, or an empty reference with the error
     *     available from
     *     status().
     */
    tactik::button button(const wchar_t *text) const noexcept;

    /**
     * @brief Creates a repeat_button child component.
     * @param text NUL-terminated wchar_t text, copied by the widget. An empty string clears the
     *     caption.
     * @return A non-owning reference to the new child, or an empty reference with the error
     *     available from
     *     status().
     */
    tactik::repeat_button repeat_button(const wchar_t *text) const noexcept;

    /**
     * @brief Creates a child component hyperlink_button.
     * @param text NUL-terminated wchar_t text, copied by the widget. An empty string clears the
     *     caption.
     * @return A non-owning reference to the new child, or an empty reference with the error
     *     available from
     *     status().
     */
    tactik::hyperlink_button hyperlink_button(const wchar_t *text) const noexcept;

    /**
     * @brief Creates a drop_down_button child component.
     * @param text NUL-terminated wchar_t text, copied by the widget. An empty string clears the
     *     caption.
     * @return A non-owning reference to the new child, or an empty reference with the error
     *     available from
     *     status().
     */
    tactik::drop_down_button drop_down_button(const wchar_t *text) const noexcept;

    /**
     * @brief Creates a split_button child component.
     * @param text NUL-terminated wchar_t text, copied by the widget. An empty string clears the
     *     caption.
     * @return A non-owning reference to the new child, or an empty reference with the error
     *     available from
     *     status().
     */
    tactik::split_button split_button(const wchar_t *text) const noexcept;

    /**
     * @brief Creates a child component toggle_split_button.
     * @param text NUL-terminated wchar_t text, copied by the widget. An empty string clears the
     *     caption.
     * @return A non-owning reference to the new child, or an empty reference with the error
     *     available from
     *     status().
     */
    tactik::toggle_split_button toggle_split_button(const wchar_t *text) const noexcept;

    /**
     * @brief Creates a child component toggle_button.
     * @param text NUL-terminated wchar_t text, copied by the widget. An empty string clears the
     *     caption.
     * @return A non-owning reference to the new child, or an empty reference with the error
     *     available from
     *     status().
     */
    tactik::toggle_button toggle_button(const wchar_t *text) const noexcept;

    /**
     * @brief Creates a child flag with a caption that was originally removed.
     * @param text NUL-terminated wchar_t text, copied by the widget. An empty string clears the
     *     caption.
     * @return A non-owning reference to the new child, or an empty reference with the error
     *     available from
     *     status().
     */
    tactik::checkbox checkbox(const wchar_t *text) const noexcept;

    /**
     * @brief Creates a disabled switch for immediately applied settings.
     * @param header The copyable wchar_t header with a terminating NUL.
     * @return A non-owning reference to the new child, or an empty reference with the error
     *     available from
     *     status().
     */
    tactik::toggle_switch toggle_switch(const wchar_t *header = L"") const noexcept;

    /**
     * @brief Creates an initially unselected child radio button with a caption.
     * @param text NUL-terminated wchar_t text, copied by the widget. An empty string clears the
     *     caption.
     * @return A non-owning reference to the new child, or an empty reference with the error
     *     available from
     *     status().
     */
    tactik::radio_button radio_button(const wchar_t *text) const noexcept;

    /**
     * @brief Creates a child single-line text field.
     * @param text NUL-terminated wchar_t text, copied by the widget. An empty string clears the
     *     caption.
     * @return A non-owning reference to the new child, or an empty reference with the error
     *     available from
     *     status().
     */
    tactik::edit_line edit_line(const wchar_t *text = L"") const noexcept;

    /**
     * @brief Creates an empty child number field.
     * @return A non-owning reference to the new child, or an empty reference with the error
     *     available from
     *     status().
     */
    tactik::number_box number_box() const noexcept;

    /**
     * @brief Creates a child number field with a fractional value.
     * @param value The initial finite number or NaN for an empty array.
     * @return A non-owning reference to the new child, or an empty reference with the error
     *     available from
     *     status().
     */
    tactik::number_box number_box(double value) const noexcept;

    /**
     * @brief Creates a child drop-down list without editing the text.
     * @return A non-owning reference to the new child, or an empty reference with the error
     *     available from
     *     status().
     */
    tactik::combo_box combo_box() const noexcept;

    /**
     * @brief Creates a single-choice child list of strings.
     * @return A non-owning reference to the new child, or an empty reference with the error
     *     available from
     *     status().
     */
    tactik::list_view list_view() const noexcept;

    /**
     * @brief Creates a child permanently visible list of items without columns.
     * @return A non-owning reference to the new child, or an empty reference with the error
     *     available from
     *     status().
     */
    tactik::list_box list_box() const noexcept;

    /**
     * @brief Creates a child tree with stable node identifiers.
     * @return A non-owning reference to the new child, or an empty reference with the error
     *     available from
     *     status().
     */
    tactik::tree_view tree_view() const noexcept;

    /**
     * @brief Creates a child calendar with the selected current date.
     * @return A non-owning reference to the new child, or an empty reference with the error
     *     available from
     *     status().
     */
    tactik::calendar calendar() const noexcept;

    /**
     * @brief Creates an empty date selector with a drop-down calendar.
     * @return A non-owning reference to the new child, or an empty reference with the error
     *     available from
     *     status().
     */
    tactik::calendar_date_picker calendar_date_picker() const noexcept;

    /**
     * @brief Creates an empty day, month, and year composite field.
     * @return A non-owning reference to the new child, or an empty reference with the error
     *     available from
     *     status().
     */
    tactik::date_picker date_picker() const noexcept;

    /**
     * @brief Creates an empty hour and minute selector.
     * @return A non-owning reference to the new child, or an empty reference with the error
     *     available from
     *     status().
     */
    tactik::time_picker time_picker() const noexcept;

    /**
     * @brief Creates an empty child navigation path.
     * @return A non-owning reference to the new breadcrumb bar, or an empty reference carrying the
     *     error.
     */
    tactik::breadcrumb_bar breadcrumb_bar() const noexcept;

    /**
     * @brief Creates a popup menu that belongs to the container and does not take up space.
     * @return A non-owning reference to the new menu, or an empty reference carrying the error.
     */
    tactik::menu menu() const noexcept;

    /**
     * @brief Creates a menu bar in the container location.
     * @return A non-owning reference to the new menu bar, or an empty reference carrying the error.
     */
    tactik::menu_bar menu_bar() const noexcept;

    /**
     * @brief Creates a child crawler.
     * @param value Initial value; limited to the standard range of the item.
     * @return A non-owning reference to the new child, or an empty reference with the error
     *     available from
     *     status().
     */
    tactik::slider slider(int value = 0) const noexcept;

    /**
     * @brief Creates a star rating; -1 means no user rating.
     * @param value The initial rating is greater than zero and no greater than max_rating; -1
     *     leaves the rating empty.
     * @return A non-owning reference to the new child, or an empty reference with the error
     *     available from
     *     status().
     */
    tactik::rating_control rating_control(double value = -1.0) const noexcept;

    /**
     * @brief Creates a child runtime.
     * @param value Initial value; limited to the standard range of the item.
     * @return A non-owning reference to the new child, or an empty reference with the error
     *     available from
     *     status().
     */
    tactik::progress_bar progress_bar(int value = 0) const noexcept;

    /**
     * @brief Creates a child runtime indicator.
     * @param value Initial value; limited to the standard range of the item.
     * @return A non-owning reference to the new child, or an empty reference with the error
     *     available from
     *     status().
     */
    tactik::progress_spinner progress_spinner(int value = 0) const noexcept;

    /**
     * @brief Creates a circular indicator of waiting for a task with an unknown volume.
     * @return A non-owning reference to the new child, or an empty reference with the error
     *     available from
     *     status().
     */
    tactik::progress_spinner spinner() const noexcept;

    /**
     * @brief Creates a chart owned by this container.
     * @param description Copied UTF-8 accessible name, empty to omit.
     * @return A borrowed chart reference carrying any construction error.
     */
    tactik::chart chart(const char *description = "") const noexcept;

    /**
     * @brief Creates an image area with centered insertion and preserving the aspect ratio.
     * @return A non-owning reference to the new child, or an empty reference with the error
     *     available from
     *     status().
     */
    tactik::picture_box picture_box() const noexcept;

    /**
     * @brief Creates a separate GIF animation component with center insertion and preserving
     * the aspect ratio.
     * @return A non-owning reference to the new child, or an empty reference with the error
     *     available from
     *     status().
     */
    tactik::gif_animation gif_animation() const noexcept;

    /**
     * @brief Creates an empty child element to separate other elements.
     * @return A non-owning reference to the new child, or an empty reference with the error
     *     available from
     *     status().
     */
    tactik::spacer spacer() const noexcept;
};

/**
 * @brief General sizes and settings of grid and form rows and columns.
 * @tparam Derived Concrete non-owning reference returned by configuration methods.
 * @tparam Kind The allowed container type is TKUI_GRID_LAYOUT or TKUI_FORM_LAYOUT.
 */
template <class Derived, tkui_widget_kind Kind>
class grid_component : public container_component<Derived, Kind>
{
    /** @brief Adds grid rules to common child component factories. */
    using base = container_component<Derived, Kind>;

public:
    /** @brief Inherit the constructor that checks the container kind. */
    using base::base;

    /**
     * @brief Changes the number of rows and columns while maintaining the allowed sizes and
     *     placements.
     * @param rows Number of rows 1..1024; product of rows and columns not more than 65536.
     * @param columns Number of columns 1..1024; 2 is required for the form.
     * @return Specific type reference with first error; incompatible reduction rejected.
     */
    Derived dimensions(int rows, int columns) const noexcept
    {
        this->view_.grid_dimensions(rows, columns);
        return this->self();
    }

    /**
     * @brief Reads the number of rows in the container.
     * @return The number of rows or 0 for a broken link or thread error.
     */
    int rows() const noexcept
    {
        return this->view_.grid_rows();
    }

    /**
     * @brief Reads the number of columns in the container.
     * @return The number of columns or 0 for a broken link or thread error.
     */
    int columns() const noexcept
    {
        return this->view_.grid_columns();
    }

    /**
     * @brief Specifies the row height rule.
     * @param row Index an existing string from zero.
     * @param track Copy rule: size 0..16000 DIP, TKUI_AUTO or TKUI_FILL, min_size 0..16000 DIP;
     *     weight 0..1024 only for TKUI_FILL, otherwise 0.
     * @return A reference of a specific type with the first error; failure retains the previous
     *     height.
     */
    Derived row(int row, const tkui_grid_track &track) const noexcept
    {
        this->view_.grid_row(row, track);
        return this->self();
    }

    /**
     * @brief Reads an independent copy of the row height rule.
     * @param row Index an existing string from zero.
     * @param track The output structure; the previous value is retained in case of error.
     * @return TKUI_OK or error, also saved in status().
     */
    tkui_status get_row(int row, tkui_grid_track &track) const noexcept
    {
        return this->view_.get_grid_row(row, track);
    }

    /**
     * @brief Specifies the column width rule.
     * @param column Index an existing column from zero.
     * @param track Copy rule: size 0..16000 DIP, TKUI_AUTO or TKUI_FILL, min_size 0..16000 DIP;
     *     weight 0..1024 only for TKUI_FILL, otherwise 0.
     * @return A specific type link with the first error; rejecting retains the previous width.
     */
    Derived column(int column, const tkui_grid_track &track) const noexcept
    {
        this->view_.grid_column(column, track);
        return this->self();
    }

    /**
     * @brief Reads an independent copy of the column width rule.
     * @param column Index an existing column from zero.
     * @param track The output structure; the previous value is retained in case of error.
     * @return TKUI_OK or error, also saved in status().
     */
    tkui_status get_column(int column, tkui_grid_track &track) const noexcept
    {
        return this->view_.get_grid_column(column, track);
    }
};

} /* The namespace detail. */

namespace detail
{

/**
 * @brief General operations on the MenuFlyout and MenuBar tree.
 * @tparam Derived The specific menu type returned by sequential configuration methods.
 * @tparam Kind Type of menu: TKUI_MENU_FLYOUT or TKUI_MENU_BAR.
 */
template <class Derived, tkui_widget_kind Kind>
class menu_component : public component_view<Derived, Kind>
{
    /** @brief Common configuration for non-owning menu references with widget-kind validation. */
    using base = component_view<Derived, Kind>;

public:
    /** @brief Inherit the constructor that checks the widget kind. */
    using base::base;

    /**
     * @brief Copy the item description and close the expanded panes without an event.
     * @param parent_item_id A permanent identifier of an existing SUBMENU or -1 for the top level.
     * @param item Item description; strings are copied, data is borrowed.
     * @return New permanent identifier from zero or -1 on error.
     * @note The top level MenuBar only allows SUBMENU. Removed IDs are not re-issued, including
     * menu clearing; the identifier does not have to match command_id.
     */
    int add_item(int parent_item_id, const tkui_menu_item &item) const noexcept
    {
        return this->view_.menu_add_item(parent_item_id, item);
    }

    /**
     * @brief Adds the top-level item and closes the expanded panes without an event.
     * @param item Item description; for MenuBar only SUBMENU is allowed. The strings are
     *     copied, data is borrowed.
     * @return New permanent identifier from zero or -1 on error.
     */
    int add_item(const tkui_menu_item &item) const noexcept
    {
        return add_item(-1, item);
    }

    /**
     * @brief Copy the new properties of the item, keeping its type, parent, and identifier.
     * @param item_id The persistent identifier of an existing item returned by add_item.
     * @param item New properties with the old kind; strings are copied, data is borrowed.
     * @return A link of a specific view with the result of the configuration; properties are
     *     preserved if errors occur.
     * @note Closes the expanded panels without an event; the checked RADIO unchecks the group
     * among items with the same parent.
     */
    Derived set_item(int item_id, const tkui_menu_item &item) const noexcept
    {
        this->view_.menu_set_item(item_id, item);
        return this->self();
    }

    /**
     * @brief Reads the item; lines are borrowed until menu is changed or deleted.
     * @param item_id The persistent identifier of an existing item returned by add_item.
     * @param item Description receiver with strings and data without transfer of ownership.
     * @return TKUI_OK on success or error code; on failure item is not changed.
     */
    tkui_status get_item(int item_id, tkui_menu_item &item) const noexcept
    {
        return this->view_.menu_get_item(item_id, item);
    }

    /**
     * @brief Returns the permanent identifier of the parent submenu.
     * @param item_id The persistent identifier of an existing item returned by add_item.
     * @return SUBMENU identifier either -1 for top level or in case of error.
     */
    int parent_item_id(int item_id) const noexcept
    {
        return this->view_.menu_parent_item_id(item_id);
    }

    /**
     * @brief Reads the number of active items in the entire tree.
     * @return The number of items, including submenu and separators, or 0 if error.
     * @note The number does not specify the ID range: after deletion, the ID range will be empty.
     */
    int item_count() const noexcept
    {
        return this->view_.menu_item_count();
    }

    /**
     * @brief Removes the item with all its children and closes the menu without an event.
     * @param item_id The persistent identifier of an existing item returned by add_item.
     * @return A link of a specific type with the result of the removal.
     * @note The data remains with the annex; the identifiers of the remaining items are retained.
     */
    Derived remove_item(int item_id) const noexcept
    {
        this->view_.menu_remove_item(item_id);
        return this->self();
    }

    /**
     * @brief Removes all items and closes the menu without an event.
     * @return A link of a specific type with the cleanup result.
     * @note The data remains with the application; the sequence of issued IDs is preserved.
     */
    Derived clear() const noexcept
    {
        this->view_.menu_clear();
        return this->self();
    }

    /**
     * @brief Closes the menu and all its submenus without executing the command.
     * @return A link to a specific view with the result of closing; a menu that has already been
     *     closed is allowed.
     */
    Derived hide() const noexcept
    {
        this->view_.menu_hide();
        return this->self();
    }

    /**
     * @brief Checks whether a menu or one of its submenus is expanded.
     * @return true for expanded menu, false for closed menu or in case of error.
     */
    bool is_open() const noexcept
    {
        return this->view_.menu_is_open();
    }
};

}

/**
 * @brief Typed, non-owning reference to a command flyout or context menu.
 * @note The TKUI_MENU handler is assigned to the menu itself; the event value contains
 * command_id, index — the constant ID of the item, text and data — its caption and data.
 */
class menu : public detail::aligned_component<menu, detail::menu_component<menu, TKUI_MENU_FLYOUT>>
{
    /** @brief Combines the alignment settings and the pop-up menu command tree. */
    using base = detail::aligned_component<menu, detail::menu_component<menu, TKUI_MENU_FLYOUT>>;

public:
    /** @brief Inherit the constructor that checks the widget kind. */
    using base::base;

    /**
     * @brief Opens the menu under the item in the same main window.
     * @param anchor An item with a system window other than MenuFlyout.
     * @return This link with the result of the opening.
     * @note A hidden or disabled item does not open the menu; the coordinates are limited to
     * the screen. Escape and clicking outside close the menu without a command.
     */
    menu show(widget anchor) const noexcept
    {
        this->view_.menu_show(anchor);
        return this->self();
    }

    /**
     * @brief Opens a menu in the client coordinates of the element expressed in DIP.
     * @param anchor An element of the same main window as the system window, except MenuFlyout.
     * @param x The horizontal coordinate relative to the left edge of the client area in the DIP.
     * @param y The vertical coordinate relative to the top edge of the client area in the DIP.
     * @return This link with the result of the opening.
     */
    menu show_at(widget anchor, int x, int y) const noexcept
    {
        this->view_.menu_show_at(anchor, x, y);
        return this->self();
    }
};

/**
 * @brief Typed, non-owning reference to a horizontal menu bar.
 * @note At the top level, only SUBMENU is allowed; the other types are added to the submenu.
 * The TKUI_MENU event is received by the menu line; the event properties are the same as the
 * menu.
 */
class menu_bar
    : public detail::aligned_component<
          menu_bar,
          detail::focus_component<menu_bar, detail::menu_component<menu_bar, TKUI_MENU_BAR>>>
{
    /** @brief Combines alignment, keyboard focus, and menu bar command tree. */
    using base = detail::aligned_component<
        menu_bar,
        detail::focus_component<menu_bar, detail::menu_component<menu_bar, TKUI_MENU_BAR>>>;

public:
    /** @brief Inherit the constructor that checks the widget kind. */
    using base::base;
};

/**
 * @brief Returns a context menu with the configuration result saved.
 * @tparam Derived The specific type of component to which the menu is assigned.
 * @tparam Kind Permitted type of component.
 * @return Borrowed MenuFlyout or empty reference when no assignment or error.
 */
template <class Derived, tkui_widget_kind Kind>
inline tactik::menu detail::component_view<Derived, Kind>::context_menu() const noexcept
{
    return this->view_.context_menu();
}

/**
 * @brief Returns the assigned menu of the button.
 * @tparam Derived Specific type of button.
 * @tparam Kind The permitted button type.
 * @return Borrowed MenuFlyout or empty reference when no assignment or error.
 */
template <class Derived, tkui_widget_kind Kind>
inline tactik::menu detail::button_component<Derived, Kind>::menu() const noexcept
{
    return this->view_.button_menu();
}

/** @brief Vertical placement area with methods for creating child elements. */
class column_layout : public detail::container_component<column_layout, TKUI_COLUMN_LAYOUT>
{
    /** @brief Groups only actions that are supported by this element type. */
    using base = detail::container_component<column_layout, TKUI_COLUMN_LAYOUT>;

public:
    /** @brief Inherit the constructor that checks the widget kind. */
    using base::base;
};

/** @brief Horizontal placement area with methods for creating child elements. */
class row_layout : public detail::container_component<row_layout, TKUI_ROW_LAYOUT>
{
    /** @brief Groups only actions that are supported by this element type. */
    using base = detail::container_component<row_layout, TKUI_ROW_LAYOUT>;

public:
    /** @brief Inherit the constructor that checks the widget kind. */
    using base::base;
};

/** @brief A grid with row and column sizes and rectangular area merge. */
class grid_layout : public detail::grid_component<grid_layout, TKUI_GRID_LAYOUT>
{
    /** @brief Common methods of grid and daughter component factory. */
    using base = detail::grid_component<grid_layout, TKUI_GRID_LAYOUT>;

public:
    /** @brief Inherit the constructor that checks the container kind. */
    using base::base;
};

/** @brief Two-column form with full caption width and stretchable fields. */
class form_layout : public detail::grid_component<form_layout, TKUI_FORM_LAYOUT>
{
    /** @brief Common methods of grid and daughter component factory. */
    using base = detail::grid_component<form_layout, TKUI_FORM_LAYOUT>;

public:
    /** @brief Inherit the constructor that checks the container kind. */
    using base::base;
    /** @brief Preserves access to the row height setting along with the row pair assignment. */
    using base::row;
    /** @brief Keeps reading the row count along with the form size change. */
    using base::rows;

    /**
     * @brief Changes the number of rows while keeping two columns of the form.
     * @param rows Number of rows 1..1024; decrease allowed if all children are preserved.
     * @return A reference to the same form with the first error; a refusal preserves the previous
     *     number of rows.
     */
    form_layout rows(int rows) const noexcept
    {
        this->view_.grid_dimensions(rows, 2);
        return this->self();
    }

    /**
     * @brief Assigns a caption and field to two columns of a form row simultaneously.
     * @param row Index an existing form string from zero.
     * @param label Nonempty, non-owning reference to a direct child of this form.
     * @param field A non-empty reference to another direct descendant of the form; ownership is not
     *     transferred.
     * @return Link to the same form with the first error; rejecting retains both previous
     *     placements.
     */
    form_layout row(int row, widget label, widget field) const noexcept
    {
        this->view_.form_row(row, label, field);
        return this->self();
    }
};

/** @brief Container of two areas with a variable separator and keyboard focus. */
class splitter
    : public detail::focus_component<splitter, detail::container_component<splitter, TKUI_SPLITTER>>
{
    /** @brief Common descendant factories and keyboard focus actions. */
    using base =
        detail::focus_component<splitter, detail::container_component<splitter, TKUI_SPLITTER>>;

public:
    /** @brief Inherit the constructor that borrows a widget and checks its container kind. */
    using base::base;

    /**
     * @brief Changes the axis of the areas without the TKUI_CHANGE event.
     * @param value TKUI_HORIZONTAL or TKUI_VERTICAL; other values are ignored.
     * @return A reference to the same container with the first saved configuration error.
     */
    tactik::splitter orientation(tkui_orientation value) const noexcept
    {
        this->view_.splitter_orientation(value);
        return this->self();
    }

    /**
     * @brief Reads the axis of the areas.
     * @return TKUI_HORIZONTAL or TKUI_VERTICAL; if error TKUI_HORIZONTAL.
     */
    tkui_orientation orientation() const noexcept
    {
        return this->view_.splitter_orientation();
    }

    /**
     * @brief Specifies the size of the first area without user events.
     * @param value Size 0..32767 DIP or TKUI_AUTO for equally dividing the available space.
     * @return A reference to the same container with the first saved configuration error.
     */
    tactik::splitter position(int value) const noexcept
    {
        this->view_.splitter_position(value);
        return this->self();
    }

    /**
     * @brief Reads the requested size of the first area up to the layout limits.
     * @return Size 0..32767 DIP or TKUI_AUTO; if error TKUI_AUTO.
     */
    int position() const noexcept
    {
        return this->view_.splitter_position();
    }

    /**
     * @brief Reads the actual size of the first visible area after layout constraints.
     * @return Non-negative size in DIP or 0 in case of access error.
     */
    int actual_position() const noexcept
    {
        return this->view_.splitter_actual_position();
    }

    /**
     * @brief Atomarly specifies the minimum size of two regions along the split axis.
     * @param first The minimum of the first region is 0..32767 DIP, complementing the minimum of
     *     its component.
     * @param second The minimum of the second region is 0..32767 DIP, complementing the minimum of
     *     its component.
     * @return A reference to the same container with the first saved configuration error.
     */
    tactik::splitter minimum_sizes(int first, int second) const noexcept
    {
        this->view_.splitter_minimum_sizes(first, second);
        return this->self();
    }

    /**
     * @brief Reads the saved minimum of one area without the minimum of its component.
     * @param pane Range index: 0 for the first, 1 for the second; other values are not allowed.
     * @return Non-negative minimum in DIP or 0 in case of access error.
     */
    int minimum_size(int pane) const noexcept
    {
        return this->view_.splitter_minimum_size(pane);
    }

    /**
     * @brief Changes the thickness of the interactive separator without user events.
     * @param value Thickness 1..64 DIP; initial value equals 8 DIP.
     * @return A reference to the same container with the first saved configuration error.
     */
    tactik::splitter thickness(int value) const noexcept
    {
        this->view_.splitter_thickness(value);
        return this->self();
    }

    /**
     * @brief Reads the thickness of the interactive separator.
     * @return Thickness 1..64 DIP or 0 in case of access error.
     */
    int thickness() const noexcept
    {
        return this->view_.splitter_thickness();
    }
};

/** @brief Vertical container with automatic scroll bars. */
class scroll_view : public detail::container_component<scroll_view, TKUI_SCROLL_VIEW>
{
    /** @brief Adds scroll configuration to the container's common methods. */
    using base = detail::container_component<scroll_view, TKUI_SCROLL_VIEW>;

public:
    /** @brief Inherit the constructor that checks the widget kind. */
    using base::base;

    /**
     * @brief Enables the selected scroll axes without the TKUI_CHANGE event.
     * @param horizontal true allows horizontal scrolling, false disables it.
     * @param vertical true allows vertical scrolling, false disables it.
     * @return A copy of the reference to the same container with the first saved configuration
     *     error.
     */
    tactik::scroll_view axes(bool horizontal, bool vertical) const noexcept
    {
        this->view_.scroll_axes(horizontal, vertical);
        return this->self();
    }

    /**
     * @brief Reads the allowed scroll axes; if error occurs, the output values are saved.
     * @param[out] horizontal The link to the horizontal scroll attribute.
     * @param[out] vertical A reference to the vertical scroll attribute.
     * @return TKUI_OK on success or error code, also stored in status().
     */
    tkui_status get_axes(bool &horizontal, bool &vertical) const noexcept
    {
        return this->view_.get_scroll_axes(horizontal, vertical);
    }

    /**
     * @brief Changes the scroll offset immediately without the TKUI_CHANGE event.
     * @param x Non-negative horizontal displacement at the points, limited by a range.
     * @param y Non-negative vertical displacement at the points, limited by a range.
     * @return A copy of the reference to the same container with the first saved configuration
     *     error.
     */
    tactik::scroll_view offset(int x, int y) const noexcept
    {
        this->view_.scroll_offset(x, y);
        return this->self();
    }

    /**
     * @brief Reads the current offset relative to the beginning of the content at the given points.
     * @param[out] x Horizontal offset link.
     * @param[out] y Vertical offset reference.
     * @return TKUI_OK on success or error code, also stored in status().
     */
    tkui_status get_offset(int &x, int &y) const noexcept
    {
        return this->view_.get_scroll_offset(x, y);
    }

    /**
     * @brief Reads the size of the content with internal indents in the pointer points.
     * @param[out] width A reference to the width of the content.
     * @param[out] height The height of the content.
     * @return TKUI_OK on success or error code, also stored in status().
     */
    tkui_status content_size(int &width, int &height) const noexcept
    {
        return this->view_.scroll_content_size(width, height);
    }

    /**
     * @brief Minimally scrolls the container, immediately showing the child without TKUI_CHANGE.
     * @param child Non-owning reference to a visible descendant in the layout. The container itself
     *     is invalid here.
     * @return A copy of the reference to the same container with the first saved configuration
     *     error.
     */
    tactik::scroll_view scroll_into_view(widget child) const noexcept
    {
        this->view_.scroll_into_view(child);
        return this->self();
    }
};

/** @brief The title of the tab and the container of its vertical contents. */
class tab_view_item
    : public detail::text_component<
          tab_view_item,
          detail::aligned_component<tab_view_item,
                                    detail::container_component<tab_view_item, TKUI_TAB_VIEW_ITEM>>>
{
    /** @brief Adds header text to the container's common methods. */
    using base = detail::text_component<
        tab_view_item,
        detail::aligned_component<tab_view_item,
                                  detail::container_component<tab_view_item, TKUI_TAB_VIEW_ITEM>>>;

public:
    /** @brief Inherit the constructor that checks the widget kind. */
    using base::base;

    /**
     * @brief Displays a request button to close the tab.
     * @param enabled true allows closing tabs with the button and Ctrl+F4, false disables.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    tab_view_item closable(bool enabled) const noexcept
    {
        this->view_.closable(enabled);
        return this->self();
    }

    /**
     * @brief Checks for a button to request the closure of the tab.
     * @return Allow tab closure; false on error.
     */
    bool closable() const noexcept
    {
        return this->view_.closable();
    }

    /**
     * @brief Specifies the character to copy before the tab title.
     * @param value The wchar_t string to be copied with a terminating NUL; an empty string removes
     *     the caption.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    tab_view_item icon_text(const wchar_t *value) const noexcept
    {
        this->view_.icon_text(value);
        return this->self();
    }

    /**
     * @brief Reads a tab character; size includes a terminating NUL.
     * @param buffer Destination wchar_t buffer, or nullptr to query the required capacity.
     * @param capacity Buffer capacity in wchar_t elements, including room for the terminator.
     * @return Required number of wchar_t elements, including the terminator, or 0 on error.
     */
    size_t get_icon_text(wchar_t *buffer = nullptr, size_t capacity = 0) const noexcept
    {
        return this->view_.get_icon_text(buffer, capacity);
    }

    /**
     * @brief Returns an independent snapshot of the tab symbol.
     * @return An owning text snapshot. On failure, returns an empty snapshot with details in
     *     status().
     */
    tactik::text_snapshot icon_text() const noexcept
    {
        return this->view_.icon_text();
    }
};

/** @brief Tab area with selection, open and close requests, and drag and drop. */
class tab_view
    : public detail::focus_component<tab_view, detail::component_view<tab_view, TKUI_TAB_VIEW>>
{
    /** @brief Adds keyboard focus to the global tab area link. */
    using base = detail::focus_component<tab_view, detail::component_view<tab_view, TKUI_TAB_VIEW>>;

public:
    /** @brief Inherit the constructor that checks the widget kind. */
    using base::base;

    /**
     * @brief Creates a tab with the title to be copied and returns its container.
     * @param header The copyable wchar_t header with a terminating NUL.
     * @return A non-owning reference to the new child, or an empty reference with the error
     *     available from
     *     status().
     */
    tab_view_item add_item(const wchar_t *header) const noexcept
    {
        return this->view_.add_tab(header);
    }

    /**
     * @brief Creates a tab and copies its UTF-8 header.
     * @param header Permitted UTF-8 string with zero, nullptr not allowed.
     * @return A non-owning reference to the tab, or an empty reference with the error available
     *     from status().
     */
    tab_view_item add_item_utf8(const char *header) const noexcept
    {
        return this->view_.add_tab_utf8(header);
    }

    /**
     * @brief Returns a tab by its current index.
     * @param index Tab index from zero.
     * @return A non-owning reference of the corresponding kind, or an empty reference if the widget
     *     is missing or an error occurs.
     */
    tab_view_item item(int index) const noexcept
    {
        return this->view_.tab_item(index);
    }

    /**
     * @brief Delete the tab and its contents.
     * @param index Tab index from zero.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    tab_view remove_item(int index) const noexcept
    {
        this->view_.remove_item(index);
        return this->self();
    }

    /**
     * @brief Returns the number of tabs.
     * @return Widget kind, or TKUI_KIND_INVALID for a missing or deleted widget.
     */
    int count() const noexcept
    {
        return this->view_.count();
    }

    /**
     * @brief Selects a tab; the change creates TKUI_CHANGE.
     * @param index Tab index from zero.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    tab_view current_index(int index) const noexcept
    {
        this->view_.current_index(index);
        return this->self();
    }

    /**
     * @brief Returns the index of the selected tab or -1 for an empty area.
     * @return Widget kind, or TKUI_KIND_INVALID for a missing or deleted widget.
     */
    int current_index() const noexcept
    {
        return this->view_.current_index();
    }

    /**
     * @brief Moves the tab with its contents.
     * @param from The initial tab index from zero.
     * @param to The end index of the tab from zero.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    tab_view move_item(int from, int to) const noexcept
    {
        this->view_.move_item(from, to);
        return this->self();
    }

    /**
     * @brief Selects the width mode for tab headers.
     * @param mode The way the width of tab headers is distributed.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    tab_view tab_width_mode(tkui_tab_width_mode mode) const noexcept
    {
        this->view_.tab_width_mode(mode);
        return this->self();
    }

    /**
     * @brief Returns the width mode of the tab headers.
     * @return Distribution of header width; if EQUAL is not set.
     */
    tkui_tab_width_mode tab_width_mode() const noexcept
    {
        return this->view_.tab_width_mode();
    }

    /**
     * @brief Displays the New Tab Request button.
     * @param visible true shows the add tab button, false hides it.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    tab_view add_button_visible(bool visible) const noexcept
    {
        this->view_.add_button_visible(visible);
        return this->self();
    }

    /**
     * @brief Checks the visibility of the New Tab Request button.
     * @return Indicates the visibility of the add button; false if error.
     */
    bool add_button_visible() const noexcept
    {
        return this->view_.add_button_visible();
    }

    /**
     * @brief Allows the user to drag tabs to change their order.
     * @param enabled true allows tab switching with the mouse, false disables it.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    tab_view can_reorder(bool enabled) const noexcept
    {
        this->view_.can_reorder(enabled);
        return this->self();
    }

    /**
     * @brief Tests the ability to drag tabs.
     * @return Allow tab drag; false if not set.
     */
    bool can_reorder() const noexcept
    {
        return this->view_.can_reorder();
    }
};

/** @brief Inscription: text, alignment and optional selection with copying. */
class label : public detail::focus_component<
                  label,
                  detail::text_component<
                      label,
                      detail::aligned_component<label, detail::component_view<label, TKUI_LABEL>>>>
{
    /** @brief Groups only actions that are supported by this element type. */
    using base = detail::focus_component<
        label,
        detail::text_component<
            label,
            detail::aligned_component<label, detail::component_view<label, TKUI_LABEL>>>>;

public:
    /** @brief Inherit the constructor that checks the widget kind. */
    using base::base;

    /**
     * @brief Allows text selection and auto focus with Tab/mouse.
     * @param enabled true enables the selection, false clears it and disables the focus.
     * @return Copy of the link to the first saved configuration error entry.
     */
    label selectable(bool enabled) const noexcept
    {
        this->view_.label_selectable(enabled);
        return this->self();
    }

    /**
     * @brief Tests whether text can be selected.
     * @return true if selection is allowed; false if denied or error.
     */
    bool selectable() const noexcept
    {
        return this->view_.label_selectable();
    }

    /**
     * @brief Designates a directed selection without events.
     * @param start A non-negative UTF-16 anchor, limited by text length.
     * @param end A non-negative UTF-16 active end, limited by text length.
     * @return Copy of the link to the first saved configuration error entry.
     */
    label selection(int start, int end) const noexcept
    {
        this->view_.label_selection(start, end);
        return this->self();
    }

    /**
     * @brief Reads the ordered range wchar_t.
     * @param start The starting point of the range; nullptr is not allowed, not changed on error.
     * @param end Output non-inclusive end; nullptr is not allowed, not changed on error.
     * @return TKUI_OK or failure reason; the error is retained in the reference.
     */
    tkui_status get_selection(int *start, int *end) const noexcept
    {
        return this->view_.label_get_selection(start, end);
    }

    /**
     * @brief Reads all selected text or requests size without copying.
     * @param buffer Buffer wchar_t or nullptr for capacity request; caller ownership.
     * @param capacity The buffer capacity in wchar_t with a space for zero; ignored with nullptr.
     * @return Required capacity with zero; 1 for empty allocation, 0 for error.
     */
    size_t get_selected_text(wchar_t *buffer = nullptr, size_t capacity = 0) const noexcept
    {
        return this->view_.label_get_selected_text(buffer, capacity);
    }

    /**
     * @brief Reads an independent master snapshot of the selected text.
     * @return wchar_t snapshot with automatic release; status contains the reason for the error.
     */
    tactik::text_snapshot selected_text() const noexcept
    {
        return this->view_.label_selected_text();
    }

    /**
     * @brief Copy the selected text to the system clipboard without events.
     * @return TKUI_OK on success or empty selection, otherwise the reason for failure.
     */
    tkui_status copy_selection() const noexcept
    {
        return this->view_.label_copy_selection();
    }
};

/** @brief Rounded mark: text and its alignment. */
class badge : public detail::text_component<
                  badge,
                  detail::aligned_component<badge, detail::component_view<badge, TKUI_BADGE>>>
{
    /** @brief Groups only actions that are supported by this element type. */
    using base = detail::text_component<
        badge,
        detail::aligned_component<badge, detail::component_view<badge, TKUI_BADGE>>>;

public:
    /** @brief Inherit the constructor that checks the widget kind. */
    using base::base;
};

/** @brief Button: Text, layout option and dialog output. */
class button
    : public detail::button_image_component<
          button,
          detail::focus_component<
              button,
              detail::text_component<
                  button,
                  detail::aligned_component<button, detail::component_view<button, TKUI_BUTTON>>>>>
{
    /** @brief Groups only actions that are supported by this element type. */
    using base = detail::button_image_component<
        button,
        detail::focus_component<
            button,
            detail::text_component<
                button,
                detail::aligned_component<button, detail::component_view<button, TKUI_BUTTON>>>>>;

public:
    /** @brief Inherit the constructor that checks the widget kind. */
    using base::base;

    /**
     * @brief Selects a rule to move this button to the parent toolbar menu.
     * @param value AS_NEEDED, NEVER or ALWAYS; the button must be a direct child of the ToolBar.
     * @return Link to the same button with the first saved error; no parent is allowed.
     */
    button overflow(tkui_tool_bar_overflow value) const noexcept
    {
        this->view_.tool_bar_item_overflow(value);
        return this->self();
    }

    /**
     * @brief Reads the rule to move this button to the parent toolbar menu.
     * @return AS_NEEDED, NEVER or ALWAYS; AS_NEEDED when the parent is wrong or there is a thread
     *     error.
     */
    tkui_tool_bar_overflow overflow() const noexcept
    {
        return this->view_.tool_bar_item_overflow();
    }

    /**
     * @brief Selects whether the button is accented or neutral.
     * @param variant Accent, neutral or calm button design.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    button button_variant(tkui_button_variant variant) const noexcept
    {
        this->view_.button_variant(variant);
        return this->self();
    }

    /**
     * @brief Reads the button layout option.
     * @return The button layout option; returns PRIMARY on error.
     */
    tkui_button_variant button_variant() const noexcept
    {
        return this->view_.button_variant();
    }

    /**
     * @brief Specifies the result with which the button closes the modal dialog.
     * @param value The output that the dialog ends with when the action is performed.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    button dialog_result(tkui_dialog_result value) const noexcept
    {
        this->view_.dialog_result(value);
        return this->self();
    }

    /**
     * @brief Reads the output of the modal dialog assigned to the button.
     * @return The designated output of the button is either TKUI_DIALOG_NONE without output or in
     *     case of error.
     */
    tkui_dialog_result dialog_result() const noexcept
    {
        return this->view_.dialog_result();
    }

    /**
     * @brief Selects whether the button is accented or neutral.
     * @param variant Accent, neutral or calm button design.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    button variant(tkui_button_variant variant) const noexcept
    {
        this->view_.button_variant(variant);
        return this->self();
    }

    /**
     * @brief Reads the layout version.
     * @return The button layout option; returns PRIMARY on error.
     */
    tkui_button_variant variant() const noexcept
    {
        return this->view_.button_variant();
    }

    /**
     * @brief Selects when the action is performed.
     * @param value Moment of action: release, press or point.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    button click_mode(tkui_click_mode value) const noexcept
    {
        this->view_.click_mode(value);
        return this->self();
    }

    /**
     * @brief Reads the moment the action is performed.
     * @return The mode of execution of the action; on failure returns RELEASE.
     */
    tkui_click_mode click_mode() const noexcept
    {
        return this->view_.click_mode();
    }

    /**
     * @brief Assigns the pop-up menu to a regular button without passing ownership.
     * @param value MenuFlyout of the same main window; empty link unrecognizes.
     * @return This is a link with the configuration result.
     * @note The menu is opened by the main action; previous button items are retained.
     */
    button menu(widget value) const noexcept
    {
        this->view_.button_menu(value);
        return this->self();
    }

    /**
     * @brief Returns the assigned menu of the normal button.
     * @return Borrowed MenuFlyout or empty reference when no assignment or error.
     */
    tactik::menu menu() const noexcept
    {
        return this->view_.button_menu();
    }

    /**
     * @brief Opens the assigned button menu.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    button show_menu() const noexcept
    {
        this->view_.show_menu();
        return this->self();
    }
};

/** @brief A typified reference to repeat_button. */
class repeat_button : public detail::button_component<repeat_button, TKUI_REPEAT_BUTTON>
{
    using base = detail::button_component<repeat_button, TKUI_REPEAT_BUTTON>;

public:
    using base::base;

    /**
     * @brief Specifies the delay before the first retry, in milliseconds.
     * @param milliseconds The non-negative delay before the first iteration, in milliseconds.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    repeat_button initial_repeat_delay_ms(int milliseconds) const noexcept
    {
        this->view_.initial_repeat_delay_ms(milliseconds);
        return this->self();
    }

    /**
     * @brief Reads the delay before the first retry in milliseconds.
     * @return The delay of the first retry in milliseconds or 0 if there is an error.
     */
    int initial_repeat_delay_ms() const noexcept
    {
        return this->view_.initial_repeat_delay_ms();
    }

    /**
     * @brief Specifies the interval between iterations in milliseconds.
     * @param milliseconds The positive interval between repetitions in milliseconds.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    repeat_button repeat_interval_ms(int milliseconds) const noexcept
    {
        this->view_.repeat_interval_ms(milliseconds);
        return this->self();
    }

    /**
     * @brief Reads the interval between iterations in milliseconds.
     * @return Repeat interval in milliseconds or 0 if error.
     */
    int repeat_interval_ms() const noexcept
    {
        return this->view_.repeat_interval_ms();
    }
};

/** @brief A typified link to the hyperlink_button. */
class hyperlink_button : public detail::button_component<hyperlink_button, TKUI_HYPERLINK_BUTTON>
{
    using base = detail::button_component<hyperlink_button, TKUI_HYPERLINK_BUTTON>;

public:
    using base::base;
};

/** @brief A typified link to a drop_down_button. */
class drop_down_button
    : public detail::menu_button_component<drop_down_button, TKUI_DROP_DOWN_BUTTON>
{
    using base = detail::menu_button_component<drop_down_button, TKUI_DROP_DOWN_BUTTON>;

public:
    using base::base;
};

/** @brief A typified reference to split_button. */
class split_button : public detail::menu_button_component<split_button, TKUI_SPLIT_BUTTON>
{
    using base = detail::menu_button_component<split_button, TKUI_SPLIT_BUTTON>;

public:
    using base::base;
};

/** @brief A typified link to toggle_split_button. */
class toggle_split_button
    : public detail::checked_component<
          toggle_split_button,
          detail::menu_button_component<toggle_split_button, TKUI_TOGGLE_SPLIT_BUTTON>>
{
    using base = detail::checked_component<
        toggle_split_button,
        detail::menu_button_component<toggle_split_button, TKUI_TOGGLE_SPLIT_BUTTON>>;

public:
    using base::base;
};

/** @brief A typified link to the toggle_button. */
class toggle_button
    : public detail::checked_component<toggle_button,
                                       detail::button_component<toggle_button, TKUI_TOGGLE_BUTTON>>
{
    using base =
        detail::checked_component<toggle_button,
                                  detail::button_component<toggle_button, TKUI_TOGGLE_BUTTON>>;

public:
    using base::base;

    /**
     * @brief Allows partial state in the user loop.
     * @param enabled true adds a partial check to the switch loop, false removes it.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    toggle_button three_state(bool enabled) const noexcept
    {
        /* A Typed reference refers to its C API without dependency on the implementation of the CheckBox. */
        this->remember_status(tkui_toggle_button_set_three_state(this->get(), enabled ? 1 : 0));
        return this->self();
    }

    /**
     * @brief Reads the partial state resolution.
     * @return true if partial state is allowed, otherwise false; false if error occurs.
     */
    bool three_state() const noexcept
    {
        return tkui_toggle_button_get_three_state(this->get()) != 0;
    }

    /**
     * @brief Designates a state without a change event.
     * @param value Switch is unchecked, checked or partially checked.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    toggle_button state(tkui_check_state value) const noexcept
    {
        this->remember_status(tkui_toggle_button_set_state(this->get(), value));
        return this->self();
    }

    /**
     * @brief Reads the status, including partial mark.
     * @return ToggleButton state; returns UNCHECKED on failure.
     */
    tkui_check_state state() const noexcept
    {
        return tkui_toggle_button_get_state(this->get());
    }
};

/** @brief A checkbox with text, binary or allowed partial check. */
class checkbox
    : public detail::checked_component<
          checkbox,
          detail::focus_component<
              checkbox,
              detail::text_component<
                  checkbox,
                  detail::aligned_component<checkbox,
                                            detail::component_view<checkbox, TKUI_CHECKBOX>>>>>
{
    /** @brief Groups only actions that are supported by this element type. */
    using base = detail::checked_component<
        checkbox,
        detail::focus_component<
            checkbox,
            detail::text_component<
                checkbox,
                detail::aligned_component<checkbox,
                                          detail::component_view<checkbox, TKUI_CHECKBOX>>>>>;

public:
    /** @brief Inherit the constructor that checks the widget kind. */
    using base::base;

    /**
     * @brief Allows partial check in the CheckBox user loop.
     * @param enabled true allows a three-state loop, false leaves the binary loop.
     * @return A reference to the same widget, retaining the first configuration error.
     * @note Partial check prohibition reset INDETERMINATE to UNCHECKED without an event.
     */
    checkbox three_state(bool enabled) const noexcept
    {
        this->view_.three_state(enabled);
        return this->self();
    }

    /**
     * @brief Reads the resolution of a partial CheckBox.
     * @return true if partial check is allowed; false if it is denied or error.
     */
    bool three_state() const noexcept
    {
        return this->view_.three_state();
    }

    /**
     * @brief It silently assigns the full state of the CheckBox.
     * @param value UNCHECKED, CHECKED or INDETERMINATE; the latter requires three_state.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    checkbox state(tkui_check_state value) const noexcept
    {
        this->view_.check_state(value);
        return this->self();
    }

    /**
     * @brief Reads the full state of the CheckBox.
     * @return Checkbox state, including INDETERMINATE; TKUI_UNCHECKED on error.
     */
    tkui_check_state state() const noexcept
    {
        return this->view_.check_state();
    }
};

/** @brief An immediately applied setting switch with header and state captions. */
class toggle_switch : public detail::checked_component<
                          toggle_switch,
                          detail::focus_component<
                              toggle_switch,
                              detail::text_component<
                                  toggle_switch,
                                  detail::aligned_component<
                                      toggle_switch,
                                      detail::component_view<toggle_switch, TKUI_TOGGLE_SWITCH>>>>>
{
    /** @brief Combines the header, alignment, focus, and binary state of the switch. */
    using base = detail::checked_component<
        toggle_switch,
        detail::focus_component<
            toggle_switch,
            detail::text_component<
                toggle_switch,
                detail::aligned_component<
                    toggle_switch,
                    detail::component_view<toggle_switch, TKUI_TOGGLE_SWITCH>>>>>;

public:
    /** @brief Inherit the constructor that checks the widget kind. */
    using base::base;

    /**
     * @brief Silently turns the switch on or off.
     * @param value true enables the switch, false disables it.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    toggle_switch is_on(bool value) const noexcept
    {
        this->view_.toggle_is_on(value);
        return this->self();
    }

    /**
     * @brief Checks the switch's on state.
     * @return The state of the switch; returns false on failure.
     */
    bool is_on() const noexcept
    {
        return this->view_.toggle_is_on();
    }

    /**
     * @brief Changes the heading above the switch; an empty line hides it.
     * @param value The wchar_t string to be copied with a terminating NUL; an empty string removes
     *     the caption.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    toggle_switch header(const wchar_t *value) const noexcept
    {
        return this->text(value);
    }

    /**
     * @brief Reads the independent header snapshot.
     * @return An owning text snapshot. On failure, returns an empty snapshot with details in
     *     status().
     */
    tactik::text_snapshot header() const noexcept
    {
        return this->text();
    }

    /**
     * @brief Copy the enabled state caption; an empty line hides it.
     * @param content NUL-terminated wchar_t text, copied by the widget. An empty string clears
     *     the caption.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    toggle_switch on_content(const wchar_t *content) const noexcept
    {
        this->view_.toggle_on_content(content);
        return this->self();
    }

    /**
     * @brief Reads the caption of the on state and the required capacity with a terminating NUL.
     * @param buffer Destination wchar_t buffer, or nullptr to query the required capacity.
     * @param capacity Buffer capacity in wchar_t elements, including room for the terminator.
     * @return Required number of wchar_t elements, including the terminator, or 0 on error.
     */
    size_t get_on_content(wchar_t *buffer = nullptr, size_t capacity = 0) const noexcept
    {
        return this->view_.get_toggle_on_content(buffer, capacity);
    }

    /**
     * @brief Reads an independent snapshot of the enabled state caption.
     * @return An owning text snapshot. On failure, returns an empty snapshot with details in
     *     status().
     */
    tactik::text_snapshot on_content() const noexcept
    {
        return this->view_.toggle_on_content();
    }

    /**
     * @brief Copy the disabled state caption; an empty line hides it.
     * @param content NUL-terminated wchar_t text, copied by the widget. An empty string clears
     *     the caption.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    toggle_switch off_content(const wchar_t *content) const noexcept
    {
        this->view_.toggle_off_content(content);
        return this->self();
    }

    /**
     * @brief Reads the off state caption and the required capacity with a terminating NUL.
     * @param buffer Destination wchar_t buffer, or nullptr to query the required capacity.
     * @param capacity Buffer capacity in wchar_t elements, including room for the terminator.
     * @return Required number of wchar_t elements, including the terminator, or 0 on error.
     */
    size_t get_off_content(wchar_t *buffer = nullptr, size_t capacity = 0) const noexcept
    {
        return this->view_.get_toggle_off_content(buffer, capacity);
    }

    /**
     * @brief Reads an independent snapshot of the disabled state caption.
     * @return An owning text snapshot. On failure, returns an empty snapshot with details in
     *     status().
     */
    tactik::text_snapshot off_content() const noexcept
    {
        return this->view_.toggle_off_content();
    }
};

/** @brief Radio button with default parent group or explicit independent window group. */
class radio_button
    : public detail::checked_component<
          radio_button,
          detail::focus_component<
              radio_button,
              detail::text_component<radio_button,
                                     detail::aligned_component<
                                         radio_button,
                                         detail::component_view<radio_button, TKUI_RADIO_BUTTON>>>>>
{
    /** @brief Groups only actions that are supported by this element type. */
    using base = detail::checked_component<
        radio_button,
        detail::focus_component<
            radio_button,
            detail::text_component<radio_button,
                                   detail::aligned_component<
                                       radio_button,
                                       detail::component_view<radio_button, TKUI_RADIO_BUTTON>>>>>;

public:
    /** @brief Inherit the constructor that checks the widget kind. */
    using base::base;

    /**
     * @brief Silently assigns an independent radio button group.
     * @param group_id 0 for the immediate parent group; positive identifier for the common
     *     group of a single window regardless of nesting; negative is not allowed.
     * @return A reference to the same widget, retaining the first configuration error.
     * @note The selected drag radio button deselects the other radio buttons in the new group.
     */
    radio_button group(int group_id) const noexcept
    {
        this->view_.radio_group(group_id);
        return this->self();
    }

    /**
     * @brief Reads the radio button independent group identifier.
     * @return Non-negative identifier; 0 for parent group or error.
     */
    int group() const noexcept
    {
        return this->view_.radio_group();
    }
};

/** @brief Editor descriptions that are compatible with public ABI data. */
using code_annotation = tkui_code_annotation;
using code_diagnostic = tkui_code_diagnostic;
using code_language = tkui_code_language;
using code_syntax_rule = tkui_code_syntax_rule;
using code_token_kind = tkui_code_token_kind;
using code_token_style_entry = tkui_code_token_style_entry;
using code_theme = tkui_code_theme;

/**
 * @brief Selects the syntax palette for the window theme and high contrast mode.
 * @param result The output palette, belongs to the calling code and is saved on error.
 * @param window_theme The current application theme, used only during the call.
 * @param high_contrast true restricts the layout to system semantic colors.
 * @return OK on success or ARGUMENT for invalid subject.
 */
inline status make_code_theme(code_theme &result,
                              const theme &window_theme,
                              bool high_contrast) noexcept
{
    return tkui_code_theme_init(&result, &window_theme, high_contrast);
}

/** @brief Non-owning reference to a multiline source editor. */
class code_editor
    : public detail::focus_component<
          code_editor,
          detail::text_component<code_editor,
                                 detail::component_view<code_editor, TKUI_CODE_EDITOR>>>
{
    using base = detail::focus_component<
        code_editor,
        detail::text_component<code_editor, detail::component_view<code_editor, TKUI_CODE_EDITOR>>>;

public:
    using base::base;
    /** @brief Saves the search for the component by ID along with the text search. */
    using base::find;

    /** @brief Reads the strings and selections of the model.
     * @return Borrowing document before widget removal or nullptr in case of error.
     */
    const tkui_code_document *document() const noexcept
    {
        return tkui_code_editor_document(this->view_.get());
    }

    /**
     * @brief Opens the current document for text, coordinates, selection, and search queries.
     * @return A non-owning view valid until the editor is destroyed, or an empty reference on
     *     error.
     */
    code_document_view document_view() const noexcept
    {
        return code_document_view(document());
    }

    /**
     * @brief Toggles the deactivation of user editing without disabling viewing.
     * @param read_only true enables mode; false reverts editing.
     * @return OK or access/platform error; software changes via API remain available.
     */
    tkui_status set_read_only(bool read_only) const noexcept
    {
        return tkui_code_editor_set_read_only(this->view_.get(), read_only ? 1 : 0);
    }

    /**
     * @brief Reads the user-edit-prohibited mode.
     * @return true in read-only mode, false in normal mode or when access is failed.
     */
    bool read_only() const noexcept
    {
        return tkui_code_editor_get_read_only(this->view_.get()) != 0;
    }

    /**
     * @brief Toggles the replacement of normal keyboard input.
     * @param overwrite true enables substitution, false returns normal insertion.
     * @return OK or a check or mode switch event handler error.
     */
    tkui_status set_overwrite(bool overwrite) const noexcept
    {
        return tkui_code_editor_set_overwrite(this->view_.get(), overwrite ? 1 : 0);
    }

    /**
     * @brief Reads the editor's specified substitution mode.
     * @return true in replacement mode, false in normal insertion or access error.
     */
    bool overwrite() const noexcept
    {
        return tkui_code_editor_get_overwrite(this->view_.get()) != 0;
    }

    /**
     * @brief Specifies the method of inserting the clipboard over multiple selections.
     * @param spread true distributes an equal number of lines, false inserts full text.
     * @return OK or access check failed.
     */
    tkui_status set_paste_spread(bool spread) const noexcept
    {
        return tkui_code_editor_set_paste_spread(this->view_.get(), spread ? 1 : 0);
    }

    /**
     * @brief Reads the buffer string allocation mode.
     * @return true in distribution mode, false in full insertion or access error.
     */
    bool paste_spread() const noexcept
    {
        return tkui_code_editor_get_paste_spread(this->view_.get()) != 0;
    }

    /** @brief Executes model commands in the UI thread.
     * @param operation A function that modifies a borrowed document; not a nullptr.
     * @param context User data before return; nullptr enabled.
     * @return Transaction status and publishing changes.
     */
    tkui_status apply(tkui_code_operation_fn operation, void *context = nullptr) const noexcept
    {
        return tkui_code_editor_apply(this->view_.get(), operation, context);
    }

    /**
     * @brief Performs a single model command with event and view updates.
     * @param value The tkui_code_command command, without the TKUI_CODE_ACTION_* UI action.
     * @param extend true expands the selection when navigating; ignored when editing.
     * @return Model status or access error; program commands are allowed in read-only.
     */
    tkui_status command(tkui_code_command value, bool extend = false) const noexcept
    {
        return tkui_code_editor_command(this->view_.get(), value, extend);
    }

    /**
     * @brief Apply a batch of replacements with a single undo operation, preserving the selections.
     * @param edits Borrowed array before return by contract document_apply_edits; nullptr is
     *     allowed only at count=0.
     * @param count Number of substitutions in the base coordinates, arbitrary order.
     * @param expected_revision Expected revision of the text or 0 without obsolete check.
     * @return OK or error; fails to save document and history.
     */
    tkui_status apply_edits(const tkui_code_text_edit *edits,
                            size_t count,
                            uint64_t expected_revision = 0) const noexcept
    {
        return tkui_code_editor_apply_edits(this->view_.get(), edits, count, expected_revision);
    }

    /**
     * @brief Assigns the editor palette and token styles.
     * @param theme The palette to be copied or nullptr for the current theme colors.
     * @return TKUI_OK on success or error accessing the editor.
     */
    tkui_status set_theme(const tkui_code_theme *theme) const noexcept
    {
        return tkui_code_editor_set_theme(this->view_.get(), theme);
    }

    /**
     * @brief Controls the display of indents, spaces, and tabs.
     * @param guides true enables vertical indentation guides.
     * @param whitespace true displays invisible characters.
     * @return TKUI_OK on success or error accessing the editor.
     */
    tkui_status set_guides(bool guides, bool whitespace) const noexcept
    {
        return tkui_code_editor_set_guides(this->view_.get(), guides, whitespace);
    }

    /**
     * @brief Replaces the annotations of the current revision of the document.
     * @param items Copyable ranges on the boundaries of graphs with single-line UTF-8 captions.
     *     Let's say nullptr with zero count.
     * @param count The number of annotations. Zero clears all annotations.
     * @return TKUI_OK or error. If failed, the previous annotations are retained.
     */
    tkui_status set_annotations(const tkui_code_annotation *items, size_t count) const noexcept
    {
        return tkui_code_editor_set_annotations(this->view_.get(), items, count);
    }

    /**
     * @brief Reads active annotations, including the state of the packages.
     * @param count Gets the number of annotations or zero on error.
     * @return Borrowing array before editing the document, replacing annotations, or removing
     *     the editor. For an empty array and on error, returns nullptr.
     */
    const tkui_code_annotation *annotations(size_t &count) const noexcept
    {
        return tkui_code_editor_annotations(this->view_.get(), &count);
    }

    /**
     * @brief Copy the layout of custom highlight categories.
     * @param items Unique entries for the tkui_code_token_style_entry contract; nullptr is
     *     allowed only with count=0. The order is arbitrary.
     * @param count Number of categories; zero clears the table without changing the text and
     *     parser.
     * @return OK or error; failure saves the previous table.
     */
    tkui_status set_token_styles(const tkui_code_token_style_entry *items,
                                 size_t count) const noexcept
    {
        return tkui_code_editor_set_token_styles(this->view_.get(), items, count);
    }

    /**
     * @brief Copy an independent collection of errors and warnings with messages.
     * @param items UTF-8 records and strings by C API contract; nullptr only when count=0.
     * @param count Record count, zero clears the diagnostics, keeping the normal annotations.
     * @param expected_revision Expected revision of text; 0 disables verification.
     * @return OK or error; failure preserves the previous collection.
     */
    tkui_status set_diagnostics(const tkui_code_diagnostic *items,
                                size_t count,
                                uint64_t expected_revision = 0) const noexcept
    {
        return tkui_code_editor_set_diagnostics(this->view_.get(), items, count, expected_revision);
    }

    /**
     * @brief Reads the current diagnostics collection.
     * @param count Required output of the number of records; returns zero on error.
     * @return Borrowing array before replacing, editing, or deleting; nullptr for empty.
     */
    const tkui_code_diagnostic *diagnostics(size_t &count) const noexcept
    {
        return tkui_code_editor_diagnostics(this->view_.get(), &count);
    }

    /**
     * @brief Finds an error or warning in the guide or cart position.
     * @param byte UTF-8 offset; end of non-empty range omitted.
     * @return Borrowing record before replacing, editing, or deleting; nullptr if not.
     */
    const tkui_code_diagnostic *diagnostic_at(size_t byte) const noexcept
    {
        return tkui_code_editor_diagnostic_at(this->view_.get(), byte);
    }

    /**
     * @brief Highlights the nearest diagnostics with cyclic transition and unwrap.
     * @param previous true selects the previous position, false selects the next position from the
     *     cart.
     * @return 1 for transition, 0 without diagnostics, -1 for error; does not change text and
     *     history.
     */
    int goto_diagnostic(bool previous = false) const noexcept
    {
        return tkui_code_editor_goto_diagnostic(this->view_.get(), previous ? 1 : 0);
    }

    /**
     * @brief Moves the carts to the pair brackets, excluding lines and comments.
     * @param extend true preserves the anchor of the selections; false collapses the found
     *     selections.
     * @return 1 for transition, 0 without pair or ready to be illuminated, -1 for error.
     */
    int goto_bracket(bool extend = false) const noexcept
    {
        return tkui_code_editor_goto_bracket(this->view_.get(), extend ? 1 : 0);
    }

    /**
     * @brief Rewinds the nearest block of the main cart.
     * @param action FOLD, UNFOLD, TOGGLE_FOLD, FOLD_RECURSIVELY or UNFOLD_RECURSIVELY from the
     *     tkui_code_action enumeration.
     * @return TKUI_OK, including no block, or access, argument, or memory error.
     */
    tkui_status fold_at_caret(tkui_code_action action) const noexcept
    {
        return tkui_code_editor_fold_at_caret(this->view_.get(), action);
    }

    /**
     * @brief Collapses blocks by annotations and indents or expands all the folds.
     * @param collapsed true collapses blocks, false expands them.
     * @return TKUI_OK either access or memory error; read-only mode allowed.
     */
    tkui_status fold_all(bool collapsed) const noexcept
    {
        return tkui_code_editor_fold_all(this->view_.get(), collapsed ? 1 : 0);
    }

    /**
     * @brief Collapses blocks of the specified level outside the main cart.
     * @param level The nesting level, starting at 1 for outer units.
     * @return TKUI_OK either access, argument, or memory error; read-only mode enabled.
     */
    tkui_status fold_level(unsigned level) const noexcept
    {
        return tkui_code_editor_fold_level(this->view_.get(), level);
    }

    /**
     * @brief Moves the cart to the block header, even in read-only mode.
     * @param action One of the actions of TKUI_CODE_ACTION_GOTO_*_FOLD.
     * @return OK, including no target, or access, argument, or memory error.
     */
    tkui_status goto_fold(tkui_code_action action) const noexcept
    {
        return tkui_code_editor_goto_fold(this->view_.get(), action);
    }

    /**
     * @brief Changes the wrappings outside the blocks at the beginning of the selections, their
     *     ancestors and attachments.
     * @param collapsed true collapses the remaining blocks, false expands them.
     * @return OK or access or memory error.
     */
    tkui_status fold_all_except(bool collapsed) const noexcept
    {
        return tkui_code_editor_fold_all_except(this->view_.get(), collapsed ? 1 : 0);
    }

    /**
     * @brief Designates the background illumination analyzer.
     * @param parser Workflow function or nullptr for built-in C/C++ reader. Exceptions should
     *     not leave the handler.
     * @param context Borrowing data before the parser is replaced or the editor is removed.
     *     Let's say nullptr.
     * @return TKUI_OK or error. If failed, the previous parser is retained.
     */
    tkui_status set_parser(tkui_code_parse_fn parser, void *context = nullptr) const noexcept
    {
        return tkui_code_editor_set_parser(this->view_.get(), parser, context);
    }

    /**
     * @brief It agrees on the pre-set highlighting and language input rules.
     * @param language The allowed language from TKUI_CODE_LANGUAGE_* to COUNT.
     * @return OK or error; failure preserves the previous rules and parser.
     */
    tkui_status set_language(tkui_code_language language) const noexcept
    {
        return tkui_code_editor_set_language(this->view_.get(), language);
    }

    /**
     * @brief Copy comments and autopair rules regardless of highlighting.
     * @param rules Borrowing rules before returning; nullptr returns standard C/C++.
     * @return OK or error; text, history, and indentation policies are preserved.
     */
    tkui_status set_editing_rules(const tkui_code_editing_rules *rules) const noexcept
    {
        return tkui_code_editor_set_editing_rules(this->view_.get(), rules);
    }

    /**
     * @brief Copy custom highlighting rules to the editor.
     * @param rules An array of rules and strings; nullptr is only allowed with count=0.
     * @param count Number of rules; zero disables coloring.
     * @return OK or check/memory error; if error, the previous scheme is retained.
     */
    tkui_status set_syntax_rules(const tkui_code_syntax_rule *rules, size_t count) const noexcept
    {
        return tkui_code_editor_set_syntax_rules(this->view_.get(), rules, count);
    }

    /**
     * @brief Scrolls through the editor with the selections saved.
     * @param line The index of the first visible logical string from zero, is limited to the last
     *     string.
     * @param column Index of the first visible grapheme from zero.
     * @return TKUI_OK on success or error accessing the editor.
     */
    tkui_status scroll(size_t line, size_t column) const noexcept
    {
        return tkui_code_editor_scroll(this->view_.get(), line, column);
    }

    /**
     * @brief Displays the range without changing the selections and focus on the next frame.
     * @param first The initial boundary of the grapheme in UTF-8 bytes.
     * @param last Excluded end boundary of grapheme, not less than first; EOF supposed.
     * @param type Display strategy; default is minimum scroll.
     * @return OK or access/ARGUMENT error; C API reveal_range contract is valid.
     */
    tkui_status reveal_range(size_t first,
                             size_t last,
                             tkui_code_reveal_type type = TKUI_CODE_REVEAL_DEFAULT) const noexcept
    {
        return tkui_code_editor_reveal_range(this->view_.get(), first, last, type);
    }

    /**
     * @brief Specifies the position of the text position in the client area of the window.
     * @param byte The offset from the beginning of the current document in UTF-8 bytes.
     * @param rect Gets a rectangle in physical pixels on success.
     * @return true for visible position, false for out of visible area or error.
     */
    bool anchor(size_t byte, tkui_pixel_rect &rect) const noexcept
    {
        return tkui_code_editor_anchor(this->view_.get(), byte, &rect) != 0;
    }

    /**
     * @brief Reads the position of the last pointing or clicking on the field.
     * @return The shift in UTF-8 bytes or SIZE_MAX if the position is missing or an error occurred.
     */
    size_t hover() const noexcept
    {
        return tkui_code_editor_hover(this->view_.get());
    }

    /**
     * @brief Determines the editor field where the pointer has landed.
     * @return The field type or TKUI_CODE_GUTTER_NONE for text, no hit or error.
     */
    tkui_code_gutter gutter() const noexcept
    {
        return tkui_code_editor_gutter(this->view_.get());
    }

    /**
     * @brief Overrides the custom keymap with priority over standard shortcuts.
     * @param items The array of combinations to be copied. Let's say nullptr with zero count.
     * @param count Number of combinations. Zero returns the default layout.
     * @return TKUI_OK or error. Failure preserves active bindings.
     */
    tkui_status set_keymap(const tkui_code_binding *items, size_t count) const noexcept
    {
        return tkui_code_editor_set_keymap(this->view_.get(), items, count);
    }

    /**
     * @brief Highlights the next match with a jump to the beginning after the end of the document.
     * @param pattern UTF-8 pattern with a terminating NUL, not a nullptr.
     * @param flags A combination of TKUI_CODE_SEARCH_* flags or zero for a normal search.
     * @return 1 for match, 0 for no match, -1 for error.
     */
    int find(const char *pattern, unsigned flags) const noexcept
    {
        return tkui_code_editor_find(this->view_.get(), pattern, flags);
    }

    /**
     * @brief Highlights the previous match with a jump to the beginning of the document.
     * @param pattern Borrowed UTF-8 pattern with a terminating NUL, not nullptr.
     * @param flags A combination of TKUI_CODE_SEARCH_* flags or zero for a normal search.
     * @return 1 for match, 0 for no match, -1 for error.
     */
    int find_previous(const char *pattern, unsigned flags) const noexcept
    {
        return tkui_code_editor_find_previous(this->view_.get(), pattern, flags);
    }

    /**
     * @brief Highlights the closest match to a loop transition within the range.
     * @param pattern Borrowed UTF-8 template with zero, not nullptr.
     * @param flags TKUI_CODE_SEARCH_* bits.
     * @param range The ordered area in UTF-8 bytes at the boundaries of the graph.
     * @param reverse Looks backward if true, forward if false.
     * @return 1 for match, 0 for absence, -1 for error.
     */
    int find_in_range(const char *pattern,
                      unsigned flags,
                      const tkui_code_selection &range,
                      bool reverse = false) const noexcept
    {
        return tkui_code_editor_find_in_range(this->view_.get(), pattern, flags, &range, reverse);
    }

    /**
     * @brief Selects all non-empty matches on the boundaries of the graph.
     * @param pattern Borrowed UTF-8 template with zero, not nullptr.
     * @param flags TKUI_CODE_SEARCH_* bits.
     * @param count Gets the number of created allocations; saved if error occurs.
     * @return TKUI_OK or error. Zero matches keep the selections.
     */
    tkui_status select_matches(const char *pattern, unsigned flags, size_t &count) const noexcept
    {
        return tkui_code_editor_select_matches(this->view_.get(), pattern, flags, &count);
    }

    /**
     * @brief Selects non-empty matches on the boundaries of graphs within the domain.
     * @param pattern Borrowed UTF-8 template with zero, not nullptr.
     * @param flags TKUI_CODE_SEARCH_* bits.
     * @param range The ordered area in UTF-8 bytes at the boundaries of the graph.
     * @param count Gets the number of allocations on success.
     * @return TKUI_OK or error. Zero matches keep the selections.
     */
    tkui_status select_matches_in_range(const char *pattern,
                                        unsigned flags,
                                        const tkui_code_selection &range,
                                        size_t &count) const noexcept
    {
        return tkui_code_editor_select_matches_in_range(
            this->view_.get(), pattern, flags, &range, &count);
    }

    /**
     * @brief Replaces all matches in the document with a single undo history entry.
     * @param pattern UTF-8 pattern with a terminating NUL, not a nullptr.
     * @param replacement The UTF-8 substitution string with a terminating NUL, can be empty, not
     *     nullptr.
     * @param flags A combination of TKUI_CODE_SEARCH_* flags or zero for a normal search.
     * @param count Gets the number of substitutions on success, including zero on no matches.
     * @return TKUI_OK on success or error of accessing the editor or handling the replacement.
     */
    tkui_status replace_all(const char *pattern,
                            const char *replacement,
                            unsigned flags,
                            size_t &count) const noexcept
    {
        return tkui_code_editor_replace_all(this->view_.get(), pattern, replacement, flags, &count);
    }

    /**
     * @brief Replaces matches within the range with a single entry in the undo history.
     * @param pattern Borrowed UTF-8 template with zero, not nullptr.
     * @param replacement Borrowed UTF-8 substitution string with zero, not nullptr.
     * @param flags TKUI_CODE_SEARCH_* bits.
     * @param range The ordered area in UTF-8 bytes at the boundaries of the graph.
     * @param count Gets the number of replacements on success.
     * @return TKUI_OK or error accessing the editor or handling the override.
     */
    tkui_status replace_all_in_range(const char *pattern,
                                     const char *replacement,
                                     unsigned flags,
                                     const tkui_code_selection &range,
                                     size_t &count) const noexcept
    {
        return tkui_code_editor_replace_all_in_range(
            this->view_.get(), pattern, replacement, flags, &range, &count);
    }

    /**
     * @brief Replaces one nearest match to the right with a loop search within the range.
     * @param pattern Borrowed UTF-8 template with zero, not nullptr.
     * @param replacement Borrowed UTF-8 string with zero; syntax as in replace_all.
     * @param flags TKUI_CODE_SEARCH_* bits.
     * @param range The borrowed area in UTF-8 bytes or nullptr for the entire document.
     * @param count Gets the number of matches processed (0 or 1) on success.
     * @return TKUI_OK or error accessing the editor or handling the override.
     */
    tkui_status replace_next_in_range(const char *pattern,
                                      const char *replacement,
                                      unsigned flags,
                                      const tkui_code_selection *range,
                                      size_t &count) const noexcept
    {
        return tkui_code_editor_replace_next_in_range(
            this->view_.get(), pattern, replacement, flags, range, &count);
    }
};

/** @brief Input field: text, carriage, selection, clipboard and undo. */
class edit_line
    : public detail::focus_component<
          edit_line,
          detail::text_component<
              edit_line,
              detail::aligned_component<edit_line,
                                        detail::component_view<edit_line, TKUI_EDIT_LINE>>>>
{
    /** @brief Groups only actions that are supported by this element type. */
    using base = detail::focus_component<
        edit_line,
        detail::text_component<
            edit_line,
            detail::aligned_component<edit_line,
                                      detail::component_view<edit_line, TKUI_EDIT_LINE>>>>;

public:
    /** @brief Inherit the constructor that checks the widget kind. */
    using base::base;

    /**
     * @brief Sets the hint of the empty input field in Unicode (wchar_t).
     * @param text NUL-terminated wchar_t text, copied by the widget. An empty string clears the
     *     caption.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    edit_line placeholder(const wchar_t *text) const noexcept
    {
        this->view_.placeholder(text);
        return this->self();
    }

    /**
     * @brief Reads the tooltip; returns the required number of wchar_t elements with zero.
     * @param buffer Destination wchar_t buffer, or nullptr to query the required capacity.
     * @param capacity Buffer capacity in wchar_t elements, including room for the terminator.
     * @return Required number of wchar_t elements, including the terminator, or 0 on error.
     */
    size_t get_placeholder(wchar_t *buffer = nullptr, size_t capacity = 0) const noexcept
    {
        return this->view_.get_placeholder(buffer, capacity);
    }

    /**
     * @brief Reads an independent snapshot of the input field tooltip.
     * @return An owning text snapshot. On failure, returns an empty snapshot with details in
     *     status().
     */
    tactik::text_snapshot placeholder() const noexcept
    {
        return this->view_.placeholder();
    }

    /**
     * @brief Allows read-only access to the field, while maintaining the programmatic writeability.
     * @param read_only true disables user editing, false allows it.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    edit_line read_only(bool read_only = true) const noexcept
    {
        this->view_.read_only(read_only);
        return this->self();
    }

    /**
     * @brief Checks whether the field is read-only.
     * @return true for read-only fields, otherwise false, including access error.
     */
    bool is_read_only() const noexcept
    {
        return this->view_.is_read_only();
    }

    /**
     * @brief Enables the field text to be hidden by password characters.
     * @param password true hides the input characters, false displays the source text.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    edit_line password(bool password = true) const noexcept
    {
        this->view_.password(password);
        return this->self();
    }

    /**
     * @brief Checks whether the field hides the displayed text.
     * @return true for the password field, otherwise false.
     */
    bool is_password() const noexcept
    {
        return this->view_.is_password();
    }

    /**
     * @brief Specifies the field length limit in UTF-16 units, from 0 to 32767.
     * @param length The maximum number of UTF-16 units without a terminating NUL, from 0 to 32767.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    edit_line max_length(int length) const noexcept
    {
        this->view_.max_length(length);
        return this->self();
    }

    /**
     * @brief Returns the field length limit.
     * @return The limit of the array length; nullptr and other types return 0.
     */
    int max_length() const noexcept
    {
        return this->view_.max_length();
    }

    /**
     * @brief Selects all text in the input field.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    edit_line select_all() const noexcept
    {
        /* Typed EditLine does not require linking to commands in not yet-ported lists/tree. */
        this->remember_status(tkui_edit_line_select_all(this->get()));
        return this->self();
    }

    /**
     * @brief Selects a UTF-16 range; zero length sets the cart.
     * @param start Start the selection in UTF-16 units, starting from zero.
     * @param length Non-negative length of selection in UTF-16 units; limited by text length.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    edit_line select(int start, int length) const noexcept
    {
        this->view_.select(start, length);
        return this->self();
    }

    /**
     * @brief Reads the start and length of the selection; allows one nullptr.
     * @param start Starts the selection in UTF-16 units; nullptr skips reading.
     * @param length The length of the selection in UTF-16 units; nullptr skips reading.
     * @return TKUI_OK on success, or a tkui_status error code.
     */
    tkui_status get_selection(int *start, int *length) const noexcept
    {
        return this->view_.get_selection(start, length);
    }

    /**
     * @brief Returns the start of the selection or the position of the cart.
     * @return Starts the selection in UTF-16 elements from zero; no selection of the cart position.
     */
    int selection_start() const noexcept
    {
        return this->view_.selection_start();
    }

    /**
     * @brief Returns the length of the selection in UTF-16 units.
     * @return The length of the selection in UTF-16 elements is either 0 without selection or in
     *     case of error.
     */
    int selection_length() const noexcept
    {
        return this->view_.selection_length();
    }

    /**
     * @brief Checks for the existence of selected text.
     * @return true if the selection length is non-zero, otherwise false, including read error.
     */
    bool has_selection() const noexcept
    {
        return this->view_.has_selection();
    }

    /**
     * @brief Reads the selected text; returns the required number of wchar_t elements with a
     * terminating NUL.
     * @param buffer Destination wchar_t buffer, or nullptr to query the required capacity.
     * @param capacity Buffer capacity in wchar_t elements, including room for the terminator.
     * @return Required number of wchar_t elements, including the terminator, or 0 on error.
     */
    size_t get_selected_text(wchar_t *buffer = nullptr, size_t capacity = 0) const noexcept
    {
        return this->view_.get_selected_text(buffer, capacity);
    }

    /**
     * @brief Reads an independent snapshot of the selected text.
     * @return An owning text snapshot. On failure, returns an empty snapshot with details in
     *     status().
     */
    tactik::text_snapshot selected_text() const noexcept
    {
        return this->view_.selected_text();
    }

    /**
     * @brief Replaces the selection with a change event and the ability to undo the change.
     * @param text NUL-terminated wchar_t text, copied by the widget. An empty string clears the
     *     caption.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    edit_line replace_selection(const wchar_t *text) const noexcept
    {
        this->view_.replace_selection(text);
        return this->self();
    }

    /**
     * @brief Copy the selection to the Windows clipboard; password mode prevents copying.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    edit_line copy() const noexcept
    {
        this->view_.copy();
        return this->self();
    }

    /**
     * @brief Cuts the selection with a change event and the option to undo the change.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    edit_line cut() const noexcept
    {
        this->view_.cut();
        return this->self();
    }

    /**
     * @brief Inserts the first row from the Windows clipboard with the ability to undo the change.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    edit_line paste() const noexcept
    {
        this->view_.paste();
        return this->self();
    }

    /**
     * @brief Checks for a system undo operation.
     * @return true if there is an undo operation, otherwise false; false if there is an error.
     */
    bool can_undo() const noexcept
    {
        return this->view_.can_undo();
    }

    /**
     * @brief Performs a system undo operation with a change event.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    edit_line undo() const noexcept
    {
        this->view_.undo();
        return this->self();
    }

    /**
     * @brief Clears the system undo history.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    edit_line clear_undo() const noexcept
    {
        this->view_.clear_undo();
        return this->self();
    }

    /**
     * @brief Specifies a change sign for text without a change event.
     * @param value true sets the text change mark, false reset.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    edit_line modified(bool value) const noexcept
    {
        this->view_.modified(value);
        return this->self();
    }

    /**
     * @brief Checks for text changes since the last tkui_set_text or attribute reset.
     * @return A sign of text modification; returns false on error.
     */
    bool is_modified() const noexcept
    {
        return this->view_.is_modified();
    }
};

/** @brief Number field: Fractional value, range, steps and expressions. */
class number_box
    : public detail::focus_component<
          number_box,
          detail::text_component<
              number_box,
              detail::aligned_component<number_box,
                                        detail::component_view<number_box, TKUI_NUMBER_BOX>>>>
{
    /** @brief Combines text, alignment, focus, and numeric properties. */
    using base = detail::focus_component<
        number_box,
        detail::text_component<
            number_box,
            detail::aligned_component<number_box,
                                      detail::component_view<number_box, TKUI_NUMBER_BOX>>>>;

public:
    /** @brief Inherit the constructor that checks the widget kind. */
    using base::base;

    /**
     * @brief Specifies a number without an event; NaN clears the field.
     * @param value A finite number in the specified range; NaN clears the number field.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    number_box value(double value) const noexcept
    {
        this->view_.number_value(value);
        return this->self();
    }

    /**
     * @brief Reads the confirmed number; NaN means an empty field.
     * @return A value; NaN means an empty field or an access error.
     */
    double value() const noexcept
    {
        return this->view_.number_value();
    }

    /**
     * @brief Clears the number and text without an event.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    number_box clear() const noexcept
    {
        this->view_.number_clear();
        return this->self();
    }

    /**
     * @brief Specifies the inclusion boundaries of the range without the event.
     * @param minimum Lower inclusion limit; minimum shall not exceed maximum.
     * @param maximum Upper inclusion limit; minimum shall not exceed maximum.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    number_box range(double minimum, double maximum) const noexcept
    {
        this->view_.number_range(minimum, maximum);
        return this->self();
    }

    /**
     * @brief Reads the lower limit of the range.
     * @return Lower limit of numeric input; 0 for error.
     */
    double minimum() const noexcept
    {
        return this->view_.number_minimum();
    }

    /**
     * @brief Reads the upper limit of the range.
     * @return Upper limit of numeric input; 0 for error.
     */
    double maximum() const noexcept
    {
        return this->view_.number_maximum();
    }

    /**
     * @brief Sets the positive pitch of buttons and arrows.
     * @param value Positive end step of arrows and mouse wheel.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    number_box small_change(double value) const noexcept
    {
        this->view_.number_small_change(value);
        return this->self();
    }

    /**
     * @brief Reads small step.
     * @return Step of arrow and wheel; if error 0.
     */
    double small_change() const noexcept
    {
        return this->view_.number_small_change();
    }

    /**
     * @brief Sets the positive step PageUp and PageDown.
     * @param value Positive end step PageUp and PageDown.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    number_box large_change(double value) const noexcept
    {
        this->view_.number_large_change(value);
        return this->self();
    }

    /**
     * @brief He reads a big step.
     * @return Step PageUp and PageDown; if error 0.
     */
    double large_change() const noexcept
    {
        return this->view_.number_large_change();
    }

    /**
     * @brief Allows arithmetic expressions in the field text.
     * @param value true allows arithmetic expressions, false only accepts numbers.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    number_box accepts_expression(bool value) const noexcept
    {
        this->view_.number_accepts_expression(value);
        return this->self();
    }

    /**
     * @brief Checks the resolution of arithmetic expressions.
     * @return Resolve arithmetic expressions; false on error.
     */
    bool accepts_expression() const noexcept
    {
        return this->view_.number_accepts_expression();
    }

    /**
     * @brief Selects whether to handle invalid text on confirmation.
     * @param value Rule for handling incorrect text when confirming input.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    number_box validation_mode(tkui_number_validation_mode value) const noexcept
    {
        this->view_.number_validation_mode(value);
        return this->self();
    }

    /**
     * @brief Reads the input validation mode.
     * @return Verification mode; if OVERWRITE error.
     */
    tkui_number_validation_mode validation_mode() const noexcept
    {
        return this->view_.number_validation_mode();
    }

    /**
     * @brief Selects the hidden, line, or pop-up number change buttons.
     * @param value Position of the buttons to change the numeric value.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    number_box spin_button_placement(tkui_number_spin_button_placement value) const noexcept
    {
        this->view_.number_spin_button_placement(value);
        return this->self();
    }

    /**
     * @brief Reads the position of the number change buttons.
     * @return The way buttons are displayed; if not, HIDDEN.
     */
    tkui_number_spin_button_placement spin_button_placement() const noexcept
    {
        return this->view_.number_spin_button_placement();
    }

    /**
     * @brief Sets the hint of the empty field in wchar_t.
     * @param text NUL-terminated wchar_t text, copied by the widget. An empty string clears the
     *     caption.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    number_box placeholder(const wchar_t *text) const noexcept
    {
        this->view_.number_placeholder(text);
        return this->self();
    }

    /**
     * @brief Reads the tooltip; returns the required capacity with zero.
     * @param buffer Destination wchar_t buffer, or nullptr to query the required capacity.
     * @param capacity Buffer capacity in wchar_t elements, including room for the terminator.
     * @return Required number of wchar_t elements, including the terminator, or 0 on error.
     */
    size_t get_placeholder(wchar_t *buffer = nullptr, size_t capacity = 0) const noexcept
    {
        return this->view_.get_number_placeholder(buffer, capacity);
    }

    /**
     * @brief Reads the independent snapshot of the hint.
     * @return An owning text snapshot. On failure, returns an empty snapshot with details in
     *     status().
     */
    tactik::text_snapshot placeholder() const noexcept
    {
        return this->view_.number_placeholder();
    }

    /**
     * @brief Allows read-only, retaining the program change of the number.
     * @param value true disables user editing, false allows it.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    number_box read_only(bool value) const noexcept
    {
        this->view_.number_read_only(value);
        return this->self();
    }

    /**
     * @brief Checks the read-only mode.
     * @return Read-only mode of the numeric field; false on error.
     */
    bool read_only() const noexcept
    {
        return this->view_.number_read_only();
    }

    /**
     * @brief A compatible name for a read-only mode check.
     * @return true for read-only fields, otherwise false, including access error.
     */
    bool is_read_only() const noexcept
    {
        return read_only();
    }

    /**
     * @brief Confirms text with an event when a numeric value changes.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    number_box commit() const noexcept
    {
        this->view_.number_commit();
        return this->self();
    }
};

/** @brief Dropdown list: Items, Current Index, Tooltip, and Expand. */
class combo_box
    : public detail::indexed_component<
          combo_box,
          detail::item_component<
              combo_box,
              detail::focus_component<
                  combo_box,
                  detail::text_component<combo_box,
                                         detail::aligned_component<
                                             combo_box,
                                             detail::component_view<combo_box, TKUI_COMBO_BOX>>>>>>
{
    /** @brief Groups only actions that are supported by this element type. */
    using base = detail::indexed_component<
        combo_box,
        detail::item_component<
            combo_box,
            detail::focus_component<
                combo_box,
                detail::text_component<combo_box,
                                       detail::aligned_component<
                                           combo_box,
                                           detail::component_view<combo_box, TKUI_COMBO_BOX>>>>>>;

public:
    /** @brief Inherit the constructor that checks the widget kind. */
    using base::base;

    /**
     * @brief Sets the drop-down list tooltip when there is no selected item.
     * @param text NUL-terminated wchar_t text, copied by the widget. An empty string clears the
     *     caption.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    combo_box combo_placeholder(const wchar_t *text) const noexcept
    {
        this->view_.combo_placeholder(text);
        return this->self();
    }

    /**
     * @brief Reads the list hint; returns the number of Unicode wchar_t elements (wchar_t) with
     * a terminating NUL.
     * @param buffer Destination wchar_t buffer, or nullptr to query the required capacity.
     * @param capacity Buffer capacity in wchar_t elements, including room for the terminator.
     * @return Required number of wchar_t elements, including the terminator, or 0 on error.
     */
    size_t get_combo_placeholder(wchar_t *buffer = nullptr, size_t capacity = 0) const noexcept
    {
        return this->view_.get_combo_placeholder(buffer, capacity);
    }

    /**
     * @brief Reads the independent snapshot of the drop-down list tooltip.
     * @return An owning text snapshot. On failure, returns an empty snapshot with details in
     *     status().
     */
    tactik::text_snapshot combo_placeholder() const noexcept
    {
        return this->view_.combo_placeholder();
    }

    /**
     * @brief Specifies the maximum number of visible rows in the expanded list, from 1 to 1000.
     * @param count The maximum number of items that can be displayed in the expanded list, from 1
     *     to 1000.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    combo_box max_visible_items(int count) const noexcept
    {
        this->view_.max_visible_items(count);
        return this->self();
    }

    /**
     * @brief Returns the maximum number of visible rows in a expanded list.
     * @return The limit of visible rows (default 10) or 0 for invalid element.
     */
    int max_visible_items() const noexcept
    {
        return this->view_.max_visible_items();
    }

    /**
     * @brief Allows you to enter your own text in the ComboBox.
     * @param enabled true allows custom text in the ComboBox, false leaves the selection of items.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    combo_box editable(bool enabled) const noexcept
    {
        this->view_.editable(enabled);
        return this->self();
    }

    /**
     * @brief Checks the availability of custom text input.
     * @return true if custom text is allowed, otherwise false; false if error.
     */
    bool editable() const noexcept
    {
        return this->view_.editable();
    }

    /**
     * @brief Configures the free entry extension for existing items.
     * @param mode NONE disables the extension, INLINE highlights the ending of the string.
     * @return A copy of the link to the same list with the first saved configuration error.
     */
    combo_box completion(tactik::combo_completion mode) const noexcept
    {
        this->view_.combo_completion(mode);
        return this->self();
    }

    /**
     * @brief Reads the configuration of the free input plugin.
     * @return Complement mode; NONE on error.
     */
    tactik::combo_completion completion() const noexcept
    {
        return this->view_.combo_completion();
    }

    /**
     * @brief Configures the adding of a committed custom string.
     * @param policy Add policy; NONE keeps its own string out of the list.
     * @return A copy of the link to the same list with the first saved configuration error.
     */
    combo_box insert_policy(tactik::combo_insert_policy policy) const noexcept
    {
        this->view_.combo_insert_policy(policy);
        return this->self();
    }

    /**
     * @brief Reads the custom string add policy.
     * @return Add policy; NONE on error.
     */
    tactik::combo_insert_policy insert_policy() const noexcept
    {
        return this->view_.combo_insert_policy();
    }

    /**
     * @brief Includes searching for items by typed text.
     * @param enabled true enables searching for an item by typed text, false disables.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    combo_box text_search_enabled(bool enabled) const noexcept
    {
        this->view_.text_search_enabled(enabled);
        return this->self();
    }

    /**
     * @brief Tests the search for items by typed text.
     * @return true if search by beginning of caption is allowed, otherwise false; false if error.
     */
    bool text_search_enabled() const noexcept
    {
        return this->view_.text_search_enabled();
    }

    /**
     * @brief Expands the items of the visible and accessible drop-down list.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    combo_box show_popup() const noexcept
    {
        this->view_.show_popup();
        return this->self();
    }

    /**
     * @brief Closes the expanded list without making a new selection.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    combo_box hide_popup() const noexcept
    {
        this->view_.hide_popup();
        return this->self();
    }

    /**
     * @brief Sets the drop-down list tooltip when there is no selected item.
     * @param text NUL-terminated wchar_t text, copied by the widget. An empty string clears the
     *     caption.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    combo_box placeholder(const wchar_t *text) const noexcept
    {
        this->view_.combo_placeholder(text);
        return this->self();
    }

    /**
     * @brief Reads the list hint; returns the number of Unicode wchar_t elements (wchar_t) with
     * a terminating NUL.
     * @param buffer Destination wchar_t buffer, or nullptr to query the required capacity.
     * @param capacity Buffer capacity in wchar_t elements, including room for the terminator.
     * @return Required number of wchar_t elements, including the terminator, or 0 on error.
     */
    size_t get_placeholder(wchar_t *buffer = nullptr, size_t capacity = 0) const noexcept
    {
        return this->view_.get_combo_placeholder(buffer, capacity);
    }

    /**
     * @brief Reads the independent snapshot of the drop-down list tooltip.
     * @return An owning text snapshot. On failure, returns an empty snapshot with details in
     *     status().
     */
    tactik::text_snapshot placeholder() const noexcept
    {
        return this->view_.combo_placeholder();
    }
};

/** @brief An always-visible list of captions with row selection and keyboard navigation. */
class list_box
    : public detail::indexed_component<
          list_box,
          detail::item_component<
              list_box,
              detail::focus_component<
                  list_box,
                  detail::aligned_component<list_box,
                                            detail::component_view<list_box, TKUI_LIST_BOX>>>>>
{
    /** @brief Combines actions with paragraphs and selection without table columns. */
    using base = detail::indexed_component<
        list_box,
        detail::item_component<
            list_box,
            detail::focus_component<
                list_box,
                detail::aligned_component<list_box,
                                          detail::component_view<list_box, TKUI_LIST_BOX>>>>>;

public:
    /** @brief Inherit the constructor that checks the widget kind. */
    using base::base;

    /**
     * @brief Reads the selection behavior after the current item is deleted.
     * @return The default mode or component_default for an inaccessible link.
     */
    tactik::selection_after_remove selection_after_remove() const noexcept
    {
        return this->view_.selection_after_remove();
    }

    /**
     * @brief Specifies the selection behavior after the current item is deleted.
     * @param mode The default behavior, deselect or next item with previous item at the end;
     *     empty list discards current item.
     * @return A copy of the link to the same list with the first saved configuration error.
     * @note In multiple mode, deleting only the selected but not the current item does not move
     *     the current position.
     */
    list_box selection_after_remove(tactik::selection_after_remove mode) const noexcept
    {
        this->view_.selection_after_remove(mode);
        return this->self();
    }

    /**
     * @brief Reads the highlight mode.
     * @return Selection mode; returns a single selection on error.
     */
    tkui_list_view_selection_mode selection_mode() const noexcept
    {
        return this->view_.selection_mode();
    }

    /**
     * @brief Specifies the mode of selecting items, including none and multiple.
     * @param mode A valid list_view_selection_mode value, including none and multiple.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    list_box selection_mode(tkui_list_view_selection_mode mode) const noexcept
    {
        this->view_.selection_mode(mode);
        return this->self();
    }

    /**
     * @brief Selects or deselects an item.
     * @param index Zero-based item or row index, or the stable node ID for a tree.
     * @param selected true selects an item or node, false deselects.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    list_box item_selected(int index, bool selected = true) const noexcept
    {
        this->view_.item_selected(index, selected);
        return this->self();
    }

    /**
     * @brief Checks the item selection.
     * @param index Zero-based item or row index, or the stable node ID for a tree.
     * @return Widget kind, or TKUI_KIND_INVALID for a missing or deleted widget.
     */
    bool is_item_selected(int index) const noexcept
    {
        return this->view_.is_item_selected(index);
    }

    /**
     * @brief Returns the number of selected items.
     * @return Widget kind, or TKUI_KIND_INVALID for a missing or deleted widget.
     */
    int selected_count() const noexcept
    {
        return this->view_.selected_count();
    }

    /**
     * @brief Selects all rows in both multiple modes; otherwise preserves the selection.
     * @return A link to the same list with the first saved configuration error.
     */
    list_box select_all() const noexcept
    {
        this->view_.select_all();
        return this->self();
    }

    /**
     * @brief Unchecks, keeping the current line and scroll.
     * @return A link to the same list with the first saved configuration error.
     */
    list_box clear_selection() const noexcept
    {
        this->view_.clear_selection();
        return this->self();
    }

    /**
     * @brief Copy selected indexes in ascending order without querying the source.
     * @param indices Borrowing buffer or nullptr at capacity=0.
     * @param capacity A non-negative number of places in the buffer; redundant indexes are not
     *     copied.
     * @return The number of selected rows or -1 if error.
     */
    int get_selected_indices(int *indices = nullptr, int capacity = 0) const noexcept
    {
        return this->view_.get_selected_indices(indices, capacity);
    }

    /**
     * @brief Identifies the visible ListBox cell under a point.
     * @param x Horizontal coordinate in client pixels.
     * @param y Vertical coordinate in client pixels.
     * @return The row index and column zero, or part NONE and indices -1 on a miss or error.
     */
    list_view_hit_result hit_test(int x, int y) const noexcept
    {
        return this->view_.list_hit_test(x, y);
    }

    /**
     * @brief Reads the visible bounds of a ListBox row without scrolling.
     * @param index Zero-based index of an existing row.
     * @param bounds Borrowed output in client pixels, empty for an offscreen row or on error.
     * @return TKUI_OK for any existing row, or an error code.
     */
    tkui_status get_item_rect(int index, pixel_rect &bounds) const noexcept
    {
        return this->view_.get_item_rect(index, bounds);
    }

    /**
     * @brief Reads the visible bounds of the ListBox caption cell without scrolling.
     * @param index Zero-based index of an existing row.
     * @param column Logical column index. A ListBox accepts only zero.
     * @param bounds Borrowed output in client pixels, empty for an offscreen cell or on error.
     * @return TKUI_OK for any existing cell, or an error code.
     */
    tkui_status get_cell_rect(int index, int column, pixel_rect &bounds) const noexcept
    {
        return this->view_.get_cell_rect(index, column, bounds);
    }

    /**
     * @brief Scrolls the list to the specified item.
     * @param index Zero-based item or row index, or the stable node ID for a tree.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    list_box ensure_visible(int index) const noexcept
    {
        this->view_.ensure_visible(index);
        return this->self();
    }

    /**
     * @brief Specifies the height of the line; 0 calculates it from the selected font.
     * @param height The height of the line in points; zero selects the font size.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    list_box row_height(int height) const noexcept
    {
        this->view_.row_height(height);
        return this->self();
    }

    /**
     * @brief Returns the row height setting in the given points.
     * @return Widget kind, or TKUI_KIND_INVALID for a missing or deleted widget.
     */
    int row_height() const noexcept
    {
        return this->view_.row_height();
    }
};

/** @brief List and table: Rows, columns, sorting, selection and cell editor. */
class list_view
    : public detail::indexed_component<
          list_view,
          detail::item_component<
              list_view,
              detail::focus_component<
                  list_view,
                  detail::aligned_component<list_view,
                                            detail::component_view<list_view, TKUI_LIST_VIEW>>>>>
{
    /** @brief Groups only actions that are supported by this element type. */
    using base = detail::indexed_component<
        list_view,
        detail::item_component<
            list_view,
            detail::focus_component<
                list_view,
                detail::aligned_component<list_view,
                                          detail::component_view<list_view, TKUI_LIST_VIEW>>>>>;

public:
    /** @brief Inherit the constructor that checks the widget kind. */
    using base::base;

    /** @brief Saves the first column without explicitly specifying its number. */
    using base::get_item_text;
    using base::item_text;
    using base::find_text;

    /**
     * @brief Enables cell editing; by default, it is disabled.
     * @param enabled true allows F2, double-click and begin_edit; false cancels the editor.
     * @return ListView reference with the first saved configuration error.
     */
    list_view editable(bool enabled) const noexcept
    {
        this->view_.editable(enabled);
        return this->self();
    }

    /**
     * @brief Reads the cell editing configuration.
     * @return true if editing is allowed, false if it is denied or error.
     */
    bool editable() const noexcept
    {
        return this->view_.editable();
    }

    /**
     * @brief Designates a synchronous entry of external text by ID without re-entering the list.
     * @param writer The handler that stores the number, order and ID of the rows; nullptr removes
     *     it.
     * @param context Borrowing context before replacing writer or deleting list; nullptr is
     *     allowed.
     * @return ListView reference with the first saved configuration error.
     */
    list_view edit_writer(list_view_write_text_fn writer, void *context = nullptr) const noexcept
    {
        this->view_.edit_writer(writer, context);
        return this->self();
    }

    /**
     * @brief Opens the native text editor of the available cell.
     * @param index Index of existing string from zero.
     * @param column The logical column from zero; for a list without columns only 0.
     * @return A link with the result of opening; the event disable leaves the cell closed.
     */
    list_view begin_edit(int index, int column = 0) const noexcept
    {
        this->view_.begin_edit(index, column);
        return this->self();
    }

    /**
     * @brief Checks and saves the cell text.
     * @return A link to the result; the validation error saves the open editor.
     */
    list_view commit_edit() const noexcept
    {
        this->view_.commit_edit();
        return this->self();
    }

    /**
     * @brief Closes the cell editor, cancelling the text entered.
     * @return A reference with a revocation effect; the model remains unchanged.
     */
    list_view cancel_edit() const noexcept
    {
        this->view_.cancel_edit();
        return this->self();
    }

    /**
     * @brief Reads the coordinates of the open cell editor.
     * @param index The string index acceptor from zero; nullptr skips the entry.
     * @param column Logical column receiver; nullptr skips the write.
     * @return true if the editor is open, false if it is not open or there is an error.
     */
    bool edit_cell(int *index = nullptr, int *column = nullptr) const noexcept
    {
        return this->view_.edit_cell(index, column);
    }

    /**
     * @brief Returns the native EditLine of the cell for setting rules and input restrictions.
     * @return Borrowing link before list destruction; empty until first open.
     * @note The editor is hidden between sessions; the rules settings are preserved.
     */
    tactik::edit_line edit_control() const noexcept
    {
        return tactik::edit_line(this->view_.edit_control());
    }

    /**
     * @brief Enables or disables the external ListView model with row cleanup.
     * @param source Copyable description with required get_count, get_id, find_id and get_text;
     *     nullptr disables the model. context is borrowed before the list is disabled or
     *     deleted.
     * @return ListView reference with the first saved configuration error.
     */
    list_view data_source(const list_view_data_source *source) const noexcept
    {
        this->view_.data_source(source);
        return this->self();
    }

    /**
     * @brief Attaches the copyable description of the ListView external model.
     * @param source Model description; context borrowed before the list is disabled or deleted.
     * @return ListView reference with the first saved configuration error.
     */
    list_view data_source(const list_view_data_source &source) const noexcept
    {
        this->view_.data_source(source);
        return this->self();
    }

    /**
     * @brief Checks for a connected external ListView model.
     * @return true if the model is connected, false if the model is owned or error.
     */
    bool has_data_source() const noexcept
    {
        return this->view_.has_data_source();
    }

    /**
     * @brief Updates the number and order of outer rows, maintaining the status by identifiers.
     * @return ListView reference with the first saved configuration error; custom strings give
     *     TKUI_ERROR_ARGUMENT.
     */
    list_view refresh_data() const noexcept
    {
        this->view_.refresh_data();
        return this->self();
    }

    /**
     * @brief Redraws the range of outer strings without re-requiring the count.
     * @param first The first index from 0 to the number of memorized rows inclusive.
     * @param count Number of rows from 0 to the number of rows remembered minus first; 0 is
     *     acceptable.
     * @return ListView reference with the first saved configuration error.
     */
    list_view invalidate_rows(int first, int count) const noexcept
    {
        this->view_.invalidate_rows(first, count);
        return this->self();
    }

    /**
     * @brief Reads the persistent identifier of the external ListView string.
     * @param index Index from 0 to the number of memorized rows minus one.
     * @return Non-zero identifier or 0 for error or custom strings.
     */
    list_view_item_id item_id(int index) const noexcept
    {
        return this->view_.item_id(index);
    }

    /**
     * @brief Looks for the external index of ListView by a persistent identifier.
     * @param id The non-zero record identifier of the connected source.
     * @return Index either -1 for no record or error, including own strings.
     */
    int find_item_id(list_view_item_id id) const noexcept
    {
        return this->view_.find_item_id(id);
    }

    /**
     * @brief Reads a list cell according to the tkui_get_text() text writing rules.
     * @param index Zero-based item or row index, or the stable node ID for a tree.
     * @param column Zero-based column index.
     * @param buffer Destination wchar_t buffer, or nullptr to query the required capacity.
     * @param capacity Buffer capacity in wchar_t elements, including room for the terminator.
     * @return Required number of wchar_t elements, including the terminator, or 0 on error.
     */
    size_t get_item_text(int index,
                         int column,
                         wchar_t *buffer = nullptr,
                         size_t capacity = 0) const noexcept
    {
        return this->view_.get_item_text(index, column, buffer, capacity);
    }

    /**
     * @brief Reads an independent snapshot of the list cell text.
     * @param index Zero-based item or row index, or the stable node ID for a tree.
     * @param column Zero-based column index.
     * @return An owning text snapshot. On failure, returns an empty snapshot with details in
     *     status().
     */
    tactik::text_snapshot item_text(int index, int column) const noexcept
    {
        return this->view_.item_text(index, column);
    }

    /**
     * @brief Changes the text of the copying list cell.
     * @param index Zero-based item or row index, or the stable node ID for a tree.
     * @param column Zero-based column index.
     * @param text NUL-terminated wchar_t text, copied by the widget. An empty string clears the
     *     caption.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    list_view item_text(int index, int column, const wchar_t *text) const noexcept
    {
        this->view_.item_text(index, column, text);
        return this->self();
    }

    /**
     * @brief Finds the first row of a list by exact match of the text in the specified cell.
     * @param text The searched wchar_t with a terminating NUL; is compared without ownership
     *     transfer.
     * @param column Zero-based column index.
     * @return The index of the first matched row or -1 if no match or error.
     */
    int find_text(const wchar_t *text, int column) const noexcept
    {
        return this->view_.find_text(text, column);
    }

    /**
     * @brief Adds a list column with width in points and text alignment.
     * @param text NUL-terminated wchar_t text, copied by the widget. An empty string clears the
     *     caption.
     * @param width The width of the column in points.
     * @param align Horizontal alignment of text: left, center or right.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    list_view add_column(const wchar_t *text,
                         int width,
                         tkui_text_align align = TKUI_TEXT_LEFT) const noexcept
    {
        this->view_.add_column(text, width, align);
        return this->self();
    }

    /**
     * @brief Returns the number of columns in a list.
     * @return Number of columns; returns 0 on error.
     */
    int column_count() const noexcept
    {
        return this->view_.column_count();
    }

    /**
     * @brief Reads the column header; returns the required number of wchar_t elements with a
     * terminating NUL.
     * @param column Zero-based column index.
     * @param buffer Destination wchar_t buffer, or nullptr to query the required capacity.
     * @param capacity Buffer capacity in wchar_t elements, including room for the terminator.
     * @return Required number of wchar_t elements, including the terminator, or 0 on error.
     */
    size_t get_column_text(int column,
                           wchar_t *buffer = nullptr,
                           size_t capacity = 0) const noexcept
    {
        return this->view_.get_column_text(column, buffer, capacity);
    }

    /**
     * @brief Reads the independent snapshot of the column header.
     * @param column Zero-based column index.
     * @return An owning text snapshot. On failure, returns an empty snapshot with details in
     *     status().
     */
    tactik::text_snapshot column_text(int column) const noexcept
    {
        return this->view_.column_text(column);
    }

    /**
     * @brief Replaces the column header, preserving rows, selection, and sorting.
     * @param column Zero-based column index.
     * @param text NUL-terminated wchar_t text, copied by the widget. An empty string clears the
     *     caption.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    list_view column_text(int column, const wchar_t *text) const noexcept
    {
        this->view_.column_text(column, text);
        return this->self();
    }

    /**
     * @brief Returns the alignment of the header text and column cells.
     * @param column Zero-based column index.
     * @return Align the heading and column cells; if not, TKUI_TEXT_LEFT.
     */
    tkui_text_align column_alignment(int column) const noexcept
    {
        return this->view_.column_alignment(column);
    }

    /**
     * @brief Specifies the alignment of the header text and column cells.
     * @param column Zero-based column index.
     * @param alignment Horizontal alignment of text: left, center or right.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    list_view column_alignment(int column, tkui_text_align alignment) const noexcept
    {
        this->view_.column_alignment(column, alignment);
        return this->self();
    }

    /**
     * @brief Reads the width of a list column at the given points.
     * @param column Zero-based column index.
     * @return Column width in points or 0 in case of error.
     */
    int column_width(int column) const noexcept
    {
        return this->view_.column_width(column);
    }

    /**
     * @brief Changes the width of the list column at the pointer points.
     * @param column Zero-based column index.
     * @param width The width of the column in points.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    list_view column_width(int column, int width) const noexcept
    {
        this->view_.column_width(column, width);
        return this->self();
    }

    /**
     * @brief Sets the width by the current font, DPI and table indentation.
     * @param column The logical index of the column created from zero.
     * @param mode Title, data or maximum of both sources.
     * @return A reference to the same component with the first saved configuration error.
     */
    list_view autosize_column(int column, tkui_list_view_column_autosize mode) const noexcept
    {
        this->view_.autosize_column(column, mode);
        return this->self();
    }

    /**
     * @brief Changes the display order, while preserving the logical cell indexes and sorting.
     * @param order Borrowing index rearrangement; NULL is allowed at count=0.
     * @param count The exact number of columns created.
     * @return A reference to the same component with the first saved configuration error.
     */
    list_view column_order(const int *order, int count) const noexcept
    {
        this->view_.column_order(order, count);
        return this->self();
    }

    /**
     * @brief Copy the logical column indexes from left to right.
     * @param order Output array on count elements; NULL is allowed if count=0.
     * @param count The exact number of columns created; if error occurs, the array is not changed.
     * @return TKUI_OK either argument or thread error.
     */
    tkui_status get_column_order(int *order, int count) const noexcept
    {
        return this->view_.get_column_order(order, count);
    }

    /**
     * @brief Finds the column index by display position.
     * @param position Position left to right from zero.
     * @return Boolean index or -1 on error.
     */
    int column_at(int position) const noexcept
    {
        return this->view_.column_at(position);
    }

    /**
     * @brief Finds the display position of a logical column.
     * @param column The logical index of the column created from zero.
     * @return Position left to right from zero or -1 in case of error.
     */
    int column_position(int column) const noexcept
    {
        return this->view_.column_position(column);
    }

    /**
     * @brief Enables mouse width change; disabling cancels the current gesture.
     * @param enabled true enables the mode that is disabled by default.
     * @return A reference to the same component with the first saved configuration error.
     */
    list_view columns_resizable(bool enabled) const noexcept
    {
        this->view_.columns_resizable(enabled);
        return this->self();
    }

    /**
     * @brief Reads the resolution of mouse width change.
     * @return true if enabled; false if disabled or error.
     */
    bool columns_resizable() const noexcept
    {
        return this->view_.columns_resizable();
    }

    /**
     * @brief Allows mouse column repositioning; disabling cancels the current gesture.
     * @param enabled true enables the mode that is disabled by default.
     * @return A reference to the same component with the first saved configuration error.
     */
    list_view columns_reorderable(bool enabled) const noexcept
    {
        this->view_.columns_reorderable(enabled);
        return this->self();
    }

    /**
     * @brief Reads the permission to rearrange columns with the mouse.
     * @return true if enabled; false if disabled or error.
     */
    bool columns_reorderable() const noexcept
    {
        return this->view_.columns_reorderable();
    }

    /**
     * @brief Removes all columns in the list.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    list_view clear_columns() const noexcept
    {
        this->view_.clear_columns();
        return this->self();
    }

    /**
     * @brief Stable sorts rows by selected comparison in ascending or descending order.
     * @param column Zero-based column index.
     * @param order The direction of sorting the rows: ascending or descending.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    list_view sort(int column, tkui_list_view_sort_order order) const noexcept
    {
        this->view_.sort(column, order);
        return this->self();
    }

    /**
     * @brief Specifies a string comparison and the comparison data without transferring
     * ownership; nullptr returns a text comparison.
     * @param compare A string comparison function; returns a negative number, zero, or positive
     *     number.
     * @param context Borrowing data; must live until the comparator is replaced or the list is
     *     deleted.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    list_view sort_compare(list_view_compare_fn compare, void *context = nullptr) const noexcept
    {
        this->view_.sort_compare(compare, context);
        return this->self();
    }

    /**
     * @brief Sets object-based string comparison without allocating memory to the adapter.
     * @tparam Compare A non-null function that must not throw. Gets a read-only borrowed list,
     *     two row indexes, a logical column, and context. Returns a sign of order.
     * @param context Borrowing data, or nullptr, is valid until the comparator is changed or
     *     the list is destroyed.
     * @return A link to the same list with the configuration result.
     */
    template <int (*Compare)(const list_view &, int, int, int, void *)>
    list_view sort_compare(void *context = nullptr) const noexcept
    {
        return sort_compare(
            /**
             * @brief Transmits the starting positions to the typed comparator.
             * @param native Existing list, borrowed before return.
             * @param left Index of the first line before repositioning.
             * @param right Index of the second line before the reposition.
             * @param column The logical number of the column starting from zero.
             * @param data Borrowed registration context, nullptr allowed.
             * @return The comparison mark, the descending direction will apply the list itself.
             */
            [](const tkui_widget *native, int left, int right, int column, void *data) noexcept
            {
                // The reference does not own the list; the model forbids changes during comparison.
                const list_view rows{ widget(const_cast<tkui_widget *>(native)) };
                return Compare(rows, left, right, column, data);
            },
            context);
    }

    /**
     * @brief Returns the index of the sorted column or -1 without a sort mark.
     * @return The last sort column is either -1 without sorting or with error.
     */
    int sort_column() const noexcept
    {
        return this->view_.sort_column();
    }

    /**
     * @brief Reads the sorting direction; none means no check mark.
     * @return The last sort path or TKUI_LIST_VIEW_SORT_NONE if missing or in error.
     */
    tkui_list_view_sort_order sort_order() const noexcept
    {
        return this->view_.sort_order();
    }

    /**
     * @brief Enables sorting by header click; initial value false.
     * @param enabled true allows click-to-sort, false disables.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    list_view sortable(bool enabled) const noexcept
    {
        this->view_.sortable(enabled);
        return this->self();
    }

    /**
     * @brief Checks whether the header click sort is enabled.
     * @return true if click-to-sort is enabled, otherwise false.
     */
    bool sortable() const noexcept
    {
        return this->view_.sortable();
    }

    /**
     * @brief Reads the list view mode.
     * @return Presentation; returns a regular list on error.
     */
    tkui_list_view_mode view() const noexcept
    {
        return this->view_.view();
    }

    /**
     * @brief Selects a caption list or a table with column headers.
     * @param mode Display the list as simple rows or a table.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    list_view view(tkui_list_view_mode mode) const noexcept
    {
        this->view_.view(mode);
        return this->self();
    }

    /**
     * @brief Reads the selection behavior after deleting the current row.
     * @return The default mode or component_default for an inaccessible link.
     */
    tactik::selection_after_remove selection_after_remove() const noexcept
    {
        return this->view_.selection_after_remove();
    }

    /**
     * @brief Specifies the selection behavior after deleting the current row.
     * @param mode The default behavior, deselect or next line with a previous line at the end;
     *     an empty list discards the current line.
     * @return A copy of the reference to the same table with the first saved configuration error.
     * @note In multiple mode, deleting only the selected but not the current row does not move
     *     the current position.
     */
    list_view selection_after_remove(tactik::selection_after_remove mode) const noexcept
    {
        this->view_.selection_after_remove(mode);
        return this->self();
    }

    /**
     * @brief Reads the row selection mode of the list.
     * @return Selection mode; returns a single selection on error.
     */
    tkui_list_view_selection_mode selection_mode() const noexcept
    {
        return this->view_.selection_mode();
    }

    /**
     * @brief Specifies the mode of string selection, including none and multiple.
     * @param mode A valid list_view_selection_mode value, including none and multiple.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    list_view selection_mode(tkui_list_view_selection_mode mode) const noexcept
    {
        this->view_.selection_mode(mode);
        return this->self();
    }

    /**
     * @brief Selects or deselects a row in the list.
     * @param index Zero-based item or row index, or the stable node ID for a tree.
     * @param selected true selects an item or node, false deselects.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    list_view item_selected(int index, bool selected = true) const noexcept
    {
        this->view_.item_selected(index, selected);
        return this->self();
    }

    /**
     * @brief Tests the selection of a list row.
     * @param index Zero-based item or row index, or the stable node ID for a tree.
     * @return Widget kind, or TKUI_KIND_INVALID for a missing or deleted widget.
     */
    bool is_item_selected(int index) const noexcept
    {
        return this->view_.is_item_selected(index);
    }

    /**
     * @brief Returns the number of selected rows in a list.
     * @return Widget kind, or TKUI_KIND_INVALID for a missing or deleted widget.
     */
    int selected_count() const noexcept
    {
        return this->view_.selected_count();
    }

    /**
     * @brief Selects all rows in both multiple modes; otherwise preserves the selection.
     * @return A link to the same list with the first saved configuration error.
     */
    list_view select_all() const noexcept
    {
        this->view_.select_all();
        return this->self();
    }

    /**
     * @brief Unchecks, keeping the current line and scroll.
     * @return A link to the same list with the first saved configuration error.
     */
    list_view clear_selection() const noexcept
    {
        this->view_.clear_selection();
        return this->self();
    }

    /**
     * @brief Copy selected indexes in ascending order without querying the source.
     * @param indices Borrowing buffer or nullptr at capacity=0.
     * @param capacity A non-negative number of places in the buffer; redundant indexes are not
     *     copied.
     * @return The number of selected rows or -1 if error.
     */
    int get_selected_indices(int *indices = nullptr, int capacity = 0) const noexcept
    {
        return this->view_.get_selected_indices(indices, capacity);
    }

    /**
     * @brief Finds a row, cell or heading from the current image of the list.
     * @param x The client X coordinate in physical pixels; can be negative.
     * @param y The client Y coordinate in physical pixels; can be negative.
     * @return A snapshot with a logical column; NONE for missed or error.
     */
    tkui_list_view_hit_result hit_test(int x, int y) const noexcept
    {
        return this->view_.list_hit_test(x, y);
    }

    /**
     * @brief Reads the visible part of the entire string, keeping scroll and selection.
     * @param index Index an existing string from zero.
     * @param bounds Borrowing output in client pixels; reset on error.
     * @return TKUI_OK, including a hidden string with empty borders; otherwise error code.
     */
    tkui_status get_item_rect(int index, tkui_pixel_rect &bounds) const noexcept
    {
        return this->view_.get_item_rect(index, bounds);
    }

    /**
     * @brief Reads the visible part of the cell by the logical column.
     * @param index Index an existing string from zero.
     * @param column A logical column; in LIST or without headers only 0 is allowed.
     * @param bounds Borrowing output in client pixels; reset on error.
     * @return TKUI_OK, including hidden cell with empty borders; otherwise error code.
     */
    tkui_status get_cell_rect(int index, int column, tkui_pixel_rect &bounds) const noexcept
    {
        return this->view_.get_cell_rect(index, column, bounds);
    }

    /**
     * @brief Reads the visible part of the logical column header in DETAILS.
     * @param column The logical index of an existing column starting from zero.
     * @param bounds Borrowing output in client pixels; reset on error.
     * @return TKUI_OK, including hidden header with empty borders; otherwise error code.
     */
    tkui_status get_header_rect(int column, tkui_pixel_rect &bounds) const noexcept
    {
        return this->view_.get_header_rect(column, bounds);
    }

    /**
     * @brief Scrolls the list to the specified line.
     * @param index Zero-based item or row index, or the stable node ID for a tree.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    list_view ensure_visible(int index) const noexcept
    {
        this->view_.ensure_visible(index);
        return this->self();
    }

    /**
     * @brief Specifies the height of the list rows in points; 0 selects the height by font.
     * @param height The height of the line in points; zero selects the font size.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    list_view row_height(int height) const noexcept
    {
        this->view_.row_height(height);
        return this->self();
    }

    /**
     * @brief Reads the height setting for the list rows; 0 means automatic height.
     * @return Widget kind, or TKUI_KIND_INVALID for a missing or deleted widget.
     */
    int row_height() const noexcept
    {
        return this->view_.row_height();
    }
};

/**
 * @brief Rejects a null typed comparator at compile time. Use sort_compare(nullptr) to reset it.
 * @param context Unused.
 * @return No return value because this specialization is deleted.
 */
template <>
inline list_view list_view::sort_compare<nullptr>(void *context) const noexcept = delete;

/** @brief Tree: stable nodes, branches, unfolding, tags, and change groups. */
class tree_view
    : public detail::item_component<
          tree_view,
          detail::focus_component<
              tree_view,
              detail::aligned_component<tree_view,
                                        detail::component_view<tree_view, TKUI_TREE_VIEW>>>>
{
    /** @brief Groups only actions that are supported by this element type. */
    using base = detail::item_component<
        tree_view,
        detail::focus_component<
            tree_view,
            detail::aligned_component<tree_view,
                                      detail::component_view<tree_view, TKUI_TREE_VIEW>>>>;

public:
    /** @brief Inherit the constructor that checks the widget kind. */
    using base::base;

    /**
     * @brief Adds a tree node; parent_item_id=-1 means root, error returns -1.
     * @param parent_item_id A permanent parent identifier; tree_items::root (-1) indicates the
     *     root.
     * @param text NUL-terminated wchar_t text, copied by the widget. An empty string clears the
     *     caption.
     * @param data Borrowing data of the item; the library does not release it.
     * @return Persistent identifier of the new host or -1 on error.
     */
    int add_item(int parent_item_id, const wchar_t *text, void *data = nullptr) const noexcept
    {
        return this->view_.add_item(parent_item_id, text, data);
    }

    /**
     * @brief Inserts a node before the neighboring node; before_item_id=-1 adds to the end of the
     *     branch.
     * @param parent_item_id A permanent parent identifier; tree_items::root (-1) indicates the
     *     root.
     * @param before_item_id The identifier of the neighboring node; -1 inserts at the end of the
     *     branch.
     * @param text NUL-terminated wchar_t text, copied by the widget. An empty string clears the
     *     caption.
     * @param data Borrowing data of the item; the library does not release it.
     * @return The permanent identifier of the inserted host or -1 on error.
     */
    int insert_item(int parent_item_id,
                    int before_item_id,
                    const wchar_t *text,
                    void *data = nullptr) const noexcept
    {
        return this->view_.insert_item(parent_item_id, before_item_id, text, data);
    }

    /**
     * @brief Exhibits the ancestors of a tree node and scrolls it to the visible area.
     * @param item_id A persistent identifier of an existing tree node.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    tree_view ensure_visible(int item_id) const noexcept
    {
        this->view_.ensure_visible(item_id);
        return this->self();
    }

    /**
     * @brief Specifies the height of the tree rows in terms of points; 0 selects the height by
     *     font.
     * @param height The height of the line in points; zero selects the font size.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    tree_view row_height(int height) const noexcept
    {
        this->view_.row_height(height);
        return this->self();
    }

    /**
     * @brief Reads the height setting for the tree rows; 0 means automatic height.
     * @return Widget kind, or TKUI_KIND_INVALID for a missing or deleted widget.
     */
    int row_height() const noexcept
    {
        return this->view_.row_height();
    }

    /**
     * @brief Enables F2 and begin_edit caption editing; disabled by default.
     * @param enabled true allows input, false cancels edit with resulting event.
     * @return A reference to the same tree with the first configuration error.
     */
    tree_view editable(bool enabled) const noexcept
    {
        this->view_.editable(enabled);
        return this->self();
    }

    /**
     * @brief Reads the permission to edit captions.
     * @return true if allowed; false if denied or error.
     */
    bool editable() const noexcept
    {
        return this->view_.editable();
    }

    /**
     * @brief Opens the caption editor and highlights the source text; the host selection remains
     *     unchanged.
     * @param item_id Persistent ID of the existing host; closed ancestors are uncovered.
     * @return A resulting link; unstart gives TKUI_ERROR_VALIDATION.
     */
    tree_view begin_edit(int item_id) const noexcept
    {
        this->view_.begin_edit(item_id);
        return this->self();
    }

    /**
     * @brief Verifies and writes the caption, saving the ID, data, and host selection.
     * @return Link to result; reject preserves editor and previous model text.
     */
    tree_view commit_edit() const noexcept
    {
        this->view_.commit_edit();
        return this->self();
    }

    /**
     * @brief Cancels the caption edit without writing to the model and reports the cancellation.
     * @return A link with a result; no session is not considered an error.
     */
    tree_view cancel_edit() const noexcept
    {
        this->view_.cancel_edit();
        return this->self();
    }

    /**
     * @brief Reads the permanent ID of the editable host.
     * @return Host ID; -1 without active editing or error.
     */
    int edit_item() const noexcept
    {
        return this->view_.edit_item();
    }

    /**
     * @brief Returns the native EditLine caption for the validation, text, and highlighting rules.
     * @return Borrowed field in the tree's possession; empty reference until first discovery.
     */
    tactik::edit_line edit_control() const noexcept
    {
        return tactik::edit_line(this->view_.edit_control());
    }

    /**
     * @brief Reserves space for nodes without creating items.
     * @param capacity The number of hosts for which memory is reserved; no hosts are created.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    tree_view reserve_items(int capacity) const noexcept
    {
        this->view_.reserve_items(capacity);
        return this->self();
    }

    /**
     * @brief Reads the parent node; root nodes return -1.
     * @param item_id A persistent identifier of an existing tree node.
     * @return The parent identifier; root node or error returns -1.
     */
    int item_parent(int item_id) const noexcept
    {
        return this->view_.item_parent(item_id);
    }

    /**
     * @brief Returns the next node with the same parent or -1 if not.
     * @param item_id A persistent identifier of an existing tree node.
     * @return Next node with the same parent or -1 if not.
     */
    int next_sibling(int item_id) const noexcept
    {
        return this->view_.next_sibling(item_id);
    }

    /**
     * @brief Reads the previous neighbor of the node.
     * @param item_id A persistent ID of an existing host.
     * @return Neighbor ID; -1 if missing or in error.
     */
    int previous_sibling(int item_id) const noexcept
    {
        return this->view_.previous_sibling(item_id);
    }

    /**
     * @brief Reads the depth of the node regardless of the discovery.
     * @param item_id A persistent ID of an existing host.
     * @return Number of ancestors from zero; -1 on error.
     */
    int item_depth(int item_id) const noexcept
    {
        return this->view_.item_depth(item_id);
    }

    /**
     * @brief Counts the rows of the expanded hierarchy, including the off-screen rows.
     * @return Number of rows; 0 for an empty tree or error.
     */
    int visible_count() const noexcept
    {
        return this->view_.visible_count();
    }

    /**
     * @brief Reads the persistent ID by row in the expanded hierarchy.
     * @param index The string index of zero, less than visible_count(); not a permanent ID.
     * @return Host ID; -1 on error.
     */
    int visible_item(int index) const noexcept
    {
        return this->view_.visible_item(index);
    }

    /**
     * @brief Reads the string index without unfolding ancestors and scrolling.
     * @param item_id A persistent ID of an existing host.
     * @return The string index from zero; -1 for a hidden node or error.
     */
    int visible_index(int item_id) const noexcept
    {
        return this->view_.visible_index(item_id);
    }

    /**
     * @brief Finds a node in the current image, taking into account smooth scrolling.
     * @param x The client X coordinate in physical pixels; can be negative.
     * @param y The client Y coordinate in physical pixels; can be negative.
     * @param part Optional output of part of the string; NULL is accepted, ownership is not passed.
     * @return string ID; -1 out of strings or error; part then equals TKUI_TREE_HIT_NONE.
     */
    int hit_test(int x, int y, tkui_tree_hit_part *part = nullptr) const noexcept
    {
        return this->view_.hit_test(x, y, part);
    }

    /**
     * @brief Moves a branch with ID, data, tags, and discovery.
     * @param item_id The persistent ID of the portable branch.
     * @param parent New parent or tree_items::root; loops are not allowed.
     * @param before The neighbor of the destination or tree_items::root for the end of the list.
     * @return Copy the link with the first error; the hidden current node moves to the visible
     *     parent.
     */
    tree_view move_item(int item_id,
                        int parent = tree_items::root,
                        int before = tree_items::root) const noexcept
    {
        this->view_.move_tree_item(item_id, parent, before);
        return this->self();
    }

    /**
     * @brief Returns the current navigation node; SINGLE also uses it for selection.
     * @return The current navigation node identifier either -1 without the current node or in case
     *     of error.
     */
    int current_item() const noexcept
    {
        return this->view_.current_item();
    }

    /**
     * @brief Changes the current node; in SINGLE changes the selection, in NONE/MULTIPLE only the
     *     navigation.
     * @param item_id A persistent identifier of an existing tree node.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    tree_view current_item(int item_id) const noexcept
    {
        this->view_.current_item(item_id);
        return this->self();
    }

    /**
     * @brief Reads the selection behavior after the current host is deleted.
     * @return The default mode or component_default for an inaccessible link.
     */
    tactik::selection_after_remove selection_after_remove() const noexcept
    {
        return this->view_.selection_after_remove();
    }

    /**
     * @brief Specifies the selection behavior after the current node or branch that contains it is
     *     deleted.
     * @param mode The default behavior, deselect or next visible node with a jump to the
     *     previous one at the end; an empty tree drops the current node.
     * @return A copy of the reference to the same tree with the first saved configuration error.
     * @note In multiple mode, deleting only the selected node or branch without the current
     *     node does not move the current position.
     */
    tree_view selection_after_remove(tactik::selection_after_remove mode) const noexcept
    {
        this->view_.selection_after_remove(mode);
        return this->self();
    }

    /**
     * @brief Reads the tree node selection mode.
     * @return Selection mode; returns SINGLE on error.
     */
    tree_view_selection_mode selection_mode() const noexcept
    {
        return this->view_.tree_selection_mode();
    }

    /**
     * @brief Specifies single, multiple choice or only navigation.
     * @param mode Single choice, multiple choice or navigation only.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    tree_view selection_mode(tree_view_selection_mode mode) const noexcept
    {
        this->view_.selection_mode(mode);
        return this->self();
    }

    /**
     * @brief Selects a node; in MULTIPLE also changes the descendants and ancestor markers.
     * @param item_id A persistent identifier of an existing tree node.
     * @param selected true selects an item or node, false deselects.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    tree_view item_selected(int item_id, bool selected = true) const noexcept
    {
        this->view_.item_selected(item_id, selected);
        return this->self();
    }

    /**
     * @brief Checks for complete selection of host; partial check returns false.
     * @param item_id A persistent identifier of an existing tree node.
     * @return Widget kind, or TKUI_KIND_INVALID for a missing or deleted widget.
     */
    bool is_item_selected(int item_id) const noexcept
    {
        return this->view_.is_item_selected(item_id);
    }

    /**
     * @brief Counts the selected nodes, including the nodes of collapsed branches.
     * @return Widget kind, or TKUI_KIND_INVALID for a missing or deleted widget.
     */
    int selected_count() const noexcept
    {
        return this->view_.selected_count();
    }

    /**
     * @brief Lists the selected hosts in ascending order of their persistent identifiers.
     * @param selection_index The sequence number in the set of selected nodes starting from zero.
     * @return The identifier of the selected host by serial number or -1 in case of error.
     */
    int selected_item(int selection_index) const noexcept
    {
        return this->view_.selected_item(selection_index);
    }

    /**
     * @brief Selects all nodes created in MULTIPLE mode.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    tree_view select_all() const noexcept
    {
        this->view_.select_all();
        return this->self();
    }

    /**
     * @brief Deselect; in NONE/MULTIPLE keeps the current navigation node.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    tree_view clear_selection() const noexcept
    {
        this->view_.clear_selection();
        return this->self();
    }

    /**
     * @brief Checks whether the branch of the specified host is expanded.
     * @param item_id A persistent identifier of an existing tree node.
     * @return true for the branch unfolded, otherwise false; no node and error return false.
     */
    bool is_expanded(int item_id) const noexcept
    {
        return this->view_.is_expanded(item_id);
    }

    /**
     * @brief Changes the branch unfolding with the TKUI_EXPANDING undo event.
     * @param item_id A persistent identifier of an existing tree node.
     * @param expanded true expands the branch, false collapses it.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    tree_view expanded(int item_id, bool expanded = true) const noexcept
    {
        this->view_.expanded(item_id, expanded);
        return this->self();
    }

    /**
     * @brief Expand the source branches; nodes added by the handler are not included in this path.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    tree_view expand_all() const noexcept
    {
        this->view_.expand_all();
        return this->self();
    }

    /**
     * @brief It wraps up the open branches of the tree.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    tree_view collapse_all() const noexcept
    {
        this->view_.collapse_all();
        return this->self();
    }

    /**
     * @brief Checks for children or a trait of a branch that has not yet been loaded.
     * @param item_id A persistent identifier of an existing tree node.
     * @return true if children or deferred-loading hints are present, otherwise false; if error
     *     false.
     */
    bool can_expand(int item_id) const noexcept
    {
        return this->view_.can_expand(item_id);
    }

    /**
     * @brief Marks a branch that has not yet been loaded for deferred child addition.
     * @param item_id A persistent identifier of an existing tree node.
     * @param value true shows the deferred branch flag, false removes it.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    tree_view children_hint(int item_id, bool value) const noexcept
    {
        this->view_.children_hint(item_id, value);
        return this->self();
    }

    /**
     * @brief Returns the unchecked, checked, or partial check of a node.
     * @param item_id A persistent identifier of an existing tree node.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    tree_check_state check_state(int item_id) const noexcept
    {
        return this->view_.check_state(item_id);
    }

    /**
     * @brief Changes the check mark of the node with the TKUI_ITEM_CHECK event without changing the
     *     check mark of the children.
     * @param item_id A persistent identifier of an existing tree node.
     * @param state Node mark removed, set or partially marked.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    tree_view check_state(int item_id, tree_check_state state) const noexcept
    {
        this->view_.check_state(item_id, state);
        return this->self();
    }

    /**
     * @brief Reads the configuration of independent checkboxes; MULTIPLE always shows checkboxes.
     * @return Flags explicitly enabled independent flags or false on error.
     */
    bool checkboxes() const noexcept
    {
        return this->view_.checkboxes();
    }

    /**
     * @brief Shows independent checkboxes; in MULTIPLE only checkboxes are visible.
     * @param enabled true shows independent node checkboxes, false hides them.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    tree_view checkboxes(bool enabled) const noexcept
    {
        this->view_.checkboxes(enabled);
        return this->self();
    }

    /**
     * @brief Returns the indentation step between the levels of the tree at the given points.
     * @return The nesting step in the pointer; returns 0 on error.
     */
    int indentation() const noexcept
    {
        return this->view_.indentation();
    }

    /**
     * @brief Specifies the step of indentation between the levels of the tree at the given points.
     * @param width The spacing between the levels of the tree at the given points.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    tree_view indentation(int width) const noexcept
    {
        this->view_.indentation(width);
        return this->self();
    }

    /**
     * @brief Sorts the children of the parent, keeping the identifiers and the selected node.
     * @param parent_item_id A permanent parent identifier; tree_items::root (-1) indicates the
     *     root.
     * @param recursive true also sorts all nested branches, false only immediate descendants.
     * @param descending true selects decreasing text, false selects increasing text.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    tree_view sort_children(int parent_item_id = tree_items::root,
                            bool recursive = false,
                            bool descending = false) const noexcept
    {
        this->view_.sort_children(parent_item_id, recursive, descending);
        return this->self();
    }

    /**
     * @brief Postpones rebuilding of visible strings until the end of the external change group.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    tree_view begin_update() const noexcept
    {
        this->view_.begin_update();
        return this->self();
    }

    /**
     * @brief Completes the tree changes group; the last group updates the rows and the selection
     *     event.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    tree_view end_update() const noexcept
    {
        this->view_.end_update();
        return this->self();
    }

    /**
     * @brief Returns the first child; parent_item_id=-1 lists the root nodes.
     * @param parent_item_id A permanent parent identifier; tree_items::root (-1) indicates the
     *     root.
     * @return First child; parent_item_id == -1 selects the root, absence returns -1.
     */
    int first_child(int parent_item_id = tree_items::root) const noexcept
    {
        return this->view_.first_child(parent_item_id);
    }

    /**
     * @brief Finds an exact match of the text among immediate descendants.
     * @param parent_item_id A permanent parent identifier; tree_items::root (-1) indicates the
     *     root.
     * @param text The searched wchar_t with a terminating NUL; is compared without ownership
     *     transfer.
     * @return The identifier of the first matched child is either -1 without a match or an error.
     */
    int find_child(int parent_item_id, const wchar_t *text) const noexcept
    {
        return this->view_.find_child(parent_item_id, text);
    }

    /**
     * @brief Add an item with copied wide-string text and a borrowed data pointer.
     * @param text NUL-terminated wchar_t text, copied by the widget. An empty string clears the
     *     caption.
     * @param data Borrowing data of the item; the library does not release it.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    tree_view add_item(const wchar_t *text, void *data = nullptr) const noexcept
    {
        this->view_.add_item(text, data);
        return this->self();
    }
};

/**
 * @brief Navigation path with access to hidden ancestors via the ellipse button.
 * @note The last item is the current page. Clicking on any item creates
 * TKUI_BREADCRUMB_ITEM_CLICKED; the application changes the content and path itself. The index
 * and value events contain the item's source number, text is a processor-time caption snapshot,
 * data is data.
 */
class breadcrumb_bar
    : public detail::focus_component<
          breadcrumb_bar,
          detail::aligned_component<breadcrumb_bar,
                                    detail::component_view<breadcrumb_bar, TKUI_BREADCRUMB_BAR>>>
{
    /** @brief General settings and keyboard focus of the navigation path. */
    using base = detail::focus_component<
        breadcrumb_bar,
        detail::aligned_component<breadcrumb_bar,
                                  detail::component_view<breadcrumb_bar, TKUI_BREADCRUMB_BAR>>>;

public:
    /** @brief Inherit the constructor that checks the widget kind. */
    using base::base;

    /**
     * @brief Atomically replaces the path without an event; captions are copied, data is borrowed.
     * @param values Non-zero path points text; nullptr is allowed with count == 0.
     * @param count Number of points from zero; zero clears the path.
     * @return This is a reference with a replacement result; in case of error, the previous path is
     *     retained.
     */
    breadcrumb_bar items(const tactik::breadcrumb_item *values, int count) const noexcept
    {
        this->view_.breadcrumb_items(values, count);
        return this->self();
    }

    /**
     * @brief Clears the path without sending an event.
     * @return This is a link with the result of the cleaning.
     */
    breadcrumb_bar clear_items() const noexcept
    {
        this->view_.clear_items();
        return this->self();
    }

    /**
     * @brief Returns the number of items, including hidden ones.
     * @return Number of points from zero or 0 in case of error.
     */
    int count() const noexcept
    {
        return this->view_.count();
    }

    /**
     * @brief Reads the caption from the source index without partial copying.
     * @param index The base index of the item from zero, including hidden items.
     * @param buffer The wchar_t; nullptr buffer requests capacity without copying.
     * @param capacity Capacity in wchar_t elements with a terminating NUL; the small buffer is not
     *     changed.
     * @return Required capacity with a terminating NUL or 0 in case of error.
     */
    size_t get_item_text(int index, wchar_t *buffer = nullptr, size_t capacity = 0) const noexcept
    {
        return this->view_.get_item_text(index, buffer, capacity);
    }

    /**
     * @brief Returns an independent snapshot of the paragraph caption.
     * @param index The base index of the item from zero, including hidden items.
     * @return A snapshot of the text with its own reading result.
     */
    tactik::text_snapshot item_text(int index) const noexcept
    {
        return this->view_.item_text(index);
    }

    /**
     * @brief Returns the borrowed data of the item.
     * @param index The base index of the item from zero, including hidden items.
     * @return The data of the item or nullptr if no data or error.
     */
    void *item_data(int index) const noexcept
    {
        return this->view_.item_data(index);
    }
};

/** @brief Calendar: single Gregorian date, restrictions and localized month display. */
class calendar
    : public detail::focus_component<
          calendar,
          detail::aligned_component<calendar, detail::component_view<calendar, TKUI_CALENDAR>>>
{
    /** @brief Only combines actions that are supported by the calendar. */
    using base = detail::focus_component<
        calendar,
        detail::aligned_component<calendar, detail::component_view<calendar, TKUI_CALENDAR>>>;

public:
    /** @brief Inherit the constructor that checks the widget kind. */
    using base::base;

    /**
     * @brief Reads the selected date; saves the error as a result of the reference.
     * @param value The selected Gregorian date; output parameter.
     * @return TKUI_OK on success, or a tkui_status error code.
     */
    tactik::status get_date(tactik::date &value) const noexcept
    {
        return this->view_.get_date(value);
    }

    /**
     * @brief Returns the selected date or zero on error.
     * @return A copy of the selected date or time; zeros if no selection or error, the reason
     *     for the status() error.
     */
    tactik::date date() const noexcept
    {
        return this->view_.date();
    }

    /**
     * @brief Selects a valid date without a TKUI_CHANGE event.
     * @param value The Gregorian date to select in the current allowed range.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    calendar date(tactik::date value) const noexcept
    {
        this->view_.date(value);
        return this->self();
    }

    /**
     * @brief Sets the inclusion limits; nullptr removes the corresponding limit.
     * @param minimum Lower inclusive date; nullptr removes the limit.
     * @param maximum Upper inclusive date; nullptr removes the limit.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    calendar range(const tactik::date *minimum, const tactik::date *maximum) const noexcept
    {
        this->view_.range(minimum, maximum);
        return this->self();
    }

    /**
     * @brief Reads limits; unlimited range is 01.01.0001–31.12.9999.
     * @param minimum Lower incl. date; output parameter.
     * @param maximum Upper inclined date; output parameter.
     * @return TKUI_OK on success, or a tkui_status error code.
     */
    tactik::status get_range(tactik::date &minimum, tactik::date &maximum) const noexcept
    {
        return this->view_.get_range(minimum, maximum);
    }

    /**
     * @brief Returns the first day of the month displayed or zeros on error.
     * @return Copy of the month displayed with day == 1 or zero on error.
     */
    tactik::date displayed_month() const noexcept
    {
        return this->view_.displayed_month();
    }

    /**
     * @brief Displays the month, keeping the selected date.
     * @param year Gregorian year from 1 to 9999.
     * @param month Month number from 1 (January) to 12 (December).
     * @return A reference to the same widget, retaining the first configuration error.
     */
    calendar displayed_month(int year, int month) const noexcept
    {
        this->view_.displayed_month(year, month);
        return this->self();
    }

    /**
     * @brief Reads the current grid: days, months or years.
     * @return Calendar level or TKUI_CALENDAR_DAYS for invalid item.
     */
    tactik::calendar_view view() const noexcept
    {
        return this->view_.calendar_view();
    }

    /**
     * @brief Switches the grid, keeping the selected date without events.
     * @param value Calendar grid: days, months or years.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    calendar view(tactik::calendar_view value) const noexcept
    {
        this->view_.calendar_view(value);
        return this->self();
    }

    /**
     * @brief Reads the week start setting: -1 for Windows, 0 for Monday, 6 for Sunday.
     * @return Set the start of the week or -1 for the system locale.
     */
    int first_day_of_week() const noexcept
    {
        return this->view_.first_day_of_week();
    }

    /**
     * @brief Sets the start of the week: -1 for Windows, 0 Monday, 6 Sunday.
     * @param day First day of the week: -1 by Windows configuration, 0 Monday, 6 Sunday.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    calendar first_day_of_week(int day) const noexcept
    {
        this->view_.first_day_of_week(day);
        return this->self();
    }

    /**
     * @brief Checks the visibility of the transition to today.
     * @return true for visible transition to today's date, otherwise false; false on error.
     */
    bool today_visible() const noexcept
    {
        return this->view_.today_visible();
    }

    /**
     * @brief Shows or hides the navigation to today's date.
     * @param visible true shows the transition to today's date, false hides it.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    calendar today_visible(bool visible) const noexcept
    {
        this->view_.today_visible(visible);
        return this->self();
    }

    /**
     * @brief Sets the Windows locale; nullptr selects the system locale.
     * @param name Windows locale name wchar_t; nullptr selects the system locale.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    calendar locale(const wchar_t *name) const noexcept
    {
        this->view_.locale(name);
        return this->self();
    }

    /**
     * @brief Reads the Windows locale; an empty string indicates system locale.
     * @param buffer Destination wchar_t buffer, or nullptr to query the required capacity.
     * @param capacity Buffer capacity in wchar_t elements, including room for the terminator.
     * @return Required number of wchar_t elements, including the terminator, or 0 on error.
     */
    size_t get_locale(wchar_t *buffer = nullptr, size_t capacity = 0) const noexcept
    {
        return this->view_.get_locale(buffer, capacity);
    }

    /**
     * @brief Returns an independent snapshot of the Windows locale.
     * @return An owning text snapshot. On failure, returns an empty snapshot with details in
     *     status().
     */
    tactik::text_snapshot locale() const noexcept
    {
        return this->view_.locale();
    }
};

namespace detail
{

/** @brief General settings for date and time selector fields with specific type retention. */
template <class Derived, tkui_widget_kind Kind>
class picker_component
    : public focus_component<Derived, aligned_component<Derived, component_view<Derived, Kind>>>
{
    using base =
        focus_component<Derived, aligned_component<Derived, component_view<Derived, Kind>>>;

public:
    using base::base;

    /**
     * @brief Specifies the copyable hint of the empty field.
     * @param text The wchar_t hint to be copied with zero; nullptr restores the default hint.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    Derived placeholder(const wchar_t *text) const noexcept
    {
        this->view_.picker_placeholder(text);
        return this->self();
    }

    /**
     * @brief Reads the tooltip; returns the required capacity with a terminating NUL.
     * @param buffer Borrowing the wchar_t or nullptr buffer to request the required capacity;
     *     the insufficient buffer is not changed.
     * @param capacity The buffer capacity in wchar_t elements with a space for zero; with
     *     nullptr the buffer is ignored.
     * @return The required number of wchar_t elements with a terminating NUL or 0 on error; the
     *     insufficient buffer is not changed.
     */
    size_t get_placeholder(wchar_t *buffer = nullptr, size_t capacity = 0) const noexcept
    {
        return this->view_.get_picker_placeholder(buffer, capacity);
    }

    /**
     * @brief Returns an independent tooltip snapshot of an empty field.
     * @return An owning text snapshot. On failure, returns an empty snapshot with details in
     *     status().
     */
    tactik::text_snapshot placeholder() const noexcept
    {
        return this->view_.picker_placeholder();
    }

    /**
     * @brief Opens or closes the selection pop-up.
     * @param value true opens the panel of the visible available component; false closes it.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    Derived open(bool value) const noexcept
    {
        this->view_.picker_open(value);
        return this->self();
    }

    /**
     * @brief Checks whether the selection pop-up is open.
     * @return true if the selection pane is expanded, otherwise false; false if error occurs.
     */
    bool open() const noexcept
    {
        return this->view_.picker_open();
    }
};

/** @brief Common operations of two date pickers; value may be omitted. */
template <class Derived, tkui_widget_kind Kind>
class date_picker_component : public picker_component<Derived, Kind>
{
    using base = picker_component<Derived, Kind>;

public:
    using base::base;

    /**
     * @brief Reads the selected date and the value sign.
     * @param value Location for the selected date; zeros are written without selection, not changed
     *     on error.
     * @param has_value Place for the date or time attribute; true if selected, false if not
     *     selected.
     * @return TKUI_OK on success, or a tkui_status error code.
     */
    tactik::status get_date(tactik::date &value, bool &has_value) const noexcept
    {
        return this->view_.get_picker_date(value, has_value);
    }

    /**
     * @brief Returns the selected date; empty fields return zeros.
     * @return A copy of the selected date or time; zeros if no selection or error, the reason
     *     for the status() error.
     */
    tactik::date date() const noexcept
    {
        tactik::date value = {};
        bool present = false;
        get_date(value, present);
        return value;
    }

    /**
     * @brief Checks the existence of the selected date.
     * @return true if the selected value is present, otherwise false, including read error.
     */
    bool has_date() const noexcept
    {
        tactik::date value = {};
        bool present = false;
        get_date(value, present);
        return present;
    }

    /**
     * @brief Selects a date without a change event.
     * @param value Gregorian date with year 1..9999; copied and limited to range.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    Derived date(tactik::date value) const noexcept
    {
        this->view_.picker_date(&value);
        return this->self();
    }

    /**
     * @brief Selects a date; nullptr clears the value without a change event.
     * @param value Gregorian date with year 1..9999; value is limited by range, pointer is
     *     borrowed before return, nullptr clears selection.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    Derived date(const tactik::date *value) const noexcept
    {
        this->view_.picker_date(value);
        return this->self();
    }

    /**
     * @brief Clears the selected date without a change event.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    Derived clear() const noexcept
    {
        return date(nullptr);
    }

    /**
     * @brief Sets the inclusion limits; nullptr removes the corresponding limit.
     * @param minimum Lower inclusive date with year 1..9999 or nullptr for boundary removal;
     *     not retained.
     * @param maximum Top inclusive date with year 1..9999 or nullptr for boundary removal; not
     *     retained.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    Derived range(const tactik::date *minimum, const tactik::date *maximum) const noexcept
    {
        this->view_.picker_range(minimum, maximum);
        return this->self();
    }

    /**
     * @brief Reads the inclusive limits of the allowed dates.
     * @param minimum Location for the lower limit of the date range; not changed on error.
     * @param maximum Location for the upper limit of the date range; not changed on error.
     * @return TKUI_OK on success, or a tkui_status error code.
     */
    tactik::status get_range(tactik::date &minimum, tactik::date &maximum) const noexcept
    {
        return this->view_.get_picker_range(minimum, maximum);
    }

    /**
     * @brief Sets the Windows locale; nullptr restores the system configuration.
     * @param name The locale name to be copied wchar_t with zero, e.g. L"ru-RU"; nullptr
     *     selects the user locale.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    Derived locale(const wchar_t *name) const noexcept
    {
        this->view_.picker_locale(name);
        return this->self();
    }

    /**
     * @brief Reads the locale name; returns the required capacity with a terminating NUL.
     * @param buffer Borrowing the wchar_t or nullptr buffer to request the required capacity;
     *     the insufficient buffer is not changed.
     * @param capacity The buffer capacity in wchar_t elements with a space for zero; with
     *     nullptr the buffer is ignored.
     * @return The required number of wchar_t elements with a terminating NUL or 0 on error; the
     *     insufficient buffer is not changed.
     */
    size_t get_locale(wchar_t *buffer = nullptr, size_t capacity = 0) const noexcept
    {
        return this->view_.get_picker_locale(buffer, capacity);
    }

    /**
     * @brief Returns an independent snapshot of the Windows locale.
     * @return An owning text snapshot. On failure, returns an empty snapshot with details in
     *     status().
     */
    tactik::text_snapshot locale() const noexcept
    {
        return this->view_.picker_locale();
    }
};

}

/** @brief Optional date selection box with drop-down calendar. */
class calendar_date_picker
    : public detail::date_picker_component<calendar_date_picker, TKUI_CALENDAR_DATE_PICKER>
{
    using base = detail::date_picker_component<calendar_date_picker, TKUI_CALENDAR_DATE_PICKER>;

public:
    using base::base;

    /**
     * @brief Sets the start of the week: -1 for Windows, 0 Monday, 6 Sunday.
     * @param day Start of week: -1 from local, 0 Monday, ..., 6 Sunday.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    calendar_date_picker first_day_of_week(int day) const noexcept
    {
        this->view_.picker_first_day_of_week(day);
        return this->self();
    }

    /**
     * @brief Reads the drop-down calendar week start configuration.
     * @return Start of week or -1 on error.
     */
    int first_day_of_week() const noexcept
    {
        return this->view_.picker_first_day_of_week();
    }

    /**
     * @brief Shows or hides the navigation to today's date.
     * @param value true shows the transition to today's date, false hides it.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    calendar_date_picker today_visible(bool value) const noexcept
    {
        this->view_.picker_today_visible(value);
        return this->self();
    }

    /**
     * @brief Checks the visibility of the transition to today.
     * @return true for visible transition to today's date, otherwise false; false on error.
     */
    bool today_visible() const noexcept
    {
        return this->view_.picker_today_visible();
    }
};

/** @brief Composite optional date selection with customizable field visibility. */
class date_picker : public detail::date_picker_component<date_picker, TKUI_DATE_PICKER>
{
    using base = detail::date_picker_component<date_picker, TKUI_DATE_PICKER>;

public:
    using base::base;

    /**
     * @brief Specifies the visible fields for day, month and year.
     * @param value A non-empty tkui_date_fields mask with only the day, month and year bits.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    date_picker fields(unsigned value) const noexcept
    {
        this->view_.picker_fields(value);
        return this->self();
    }

    /**
     * @brief Reads the signs of the visible fields of day, month and year.
     * @return The mask of the visible DatePicker fields or 0 on error.
     */
    unsigned fields() const noexcept
    {
        return this->view_.picker_fields();
    }
};

/** @brief Select optional time of day with accuracy to the minute. */
class time_picker : public detail::picker_component<time_picker, TKUI_TIME_PICKER>
{
    using base = detail::picker_component<time_picker, TKUI_TIME_PICKER>;

public:
    using base::base;

    /**
     * @brief Reads the selected time and value attribute.
     * @param value The location for the selected time; zeros are written without selection, not
     *     changed on error.
     * @param has_value Place for the date or time attribute; true if selected, false if not
     *     selected.
     * @return TKUI_OK on success, or a tkui_status error code.
     */
    tactik::status get_time(tactik::time &value, bool &has_value) const noexcept
    {
        return this->view_.get_picker_time(value, has_value);
    }

    /**
     * @brief Returns the selected time; empty fields return zeros.
     * @return A copy of the selected date or time; zeros if no selection or error, the reason
     *     for the status() error.
     */
    tactik::time time() const noexcept
    {
        tactik::time value = {};
        bool present = false;
        get_time(value, present);
        return value;
    }

    /**
     * @brief Checks for the selected time, including midnight.
     * @return true if the selected value is present, otherwise false, including read error.
     */
    bool has_time() const noexcept
    {
        tactik::time value = {};
        bool present = false;
        get_time(value, present);
        return present;
    }

    /**
     * @brief Selects the time without the change event.
     * @param value Time: hours 0..23, minutes 0..59; copied, minutes rounded down to step.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    time_picker time(tactik::time value) const noexcept
    {
        this->view_.picker_time(&value);
        return this->self();
    }

    /**
     * @brief Selects the time; nullptr clears the value without a change event.
     * @param value Time: hours 0..23, minutes 0..59; minutes rounded down to step. Pointer
     *     borrowed before return, nullptr clears selection.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    time_picker time(const tactik::time *value) const noexcept
    {
        this->view_.picker_time(value);
        return this->self();
    }

    /**
     * @brief Clears the selected time without changing the event.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    time_picker clear() const noexcept
    {
        return time(nullptr);
    }

    /**
     * @brief Specifies a twelve-hour or twenty-four-hour display.
     * @param value The clock format of TKUI_CLOCK_12_HOUR or TKUI_CLOCK_24_HOUR.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    time_picker clock_format(tactik::clock_format value) const noexcept
    {
        this->view_.picker_clock_format(value);
        return this->self();
    }

    /**
     * @brief Reads the clock display format.
     * @return The clock format or TKUI_CLOCK_12_HOUR if error.
     */
    tactik::clock_format clock_format() const noexcept
    {
        return this->view_.picker_clock_format();
    }

    /**
     * @brief Specifies a minute selection step from 1 to 59.
     * @param value Minute increment from 1 to 59; selected minutes are rounded down to multiple
     *     increment.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    time_picker minute_increment(int value) const noexcept
    {
        this->view_.picker_minute_increment(value);
        return this->self();
    }

    /**
     * @brief Reads the minute selection step.
     * @return Step minutes or 0 if error.
     */
    int minute_increment() const noexcept
    {
        return this->view_.picker_minute_increment();
    }
};

/** @brief A slider with horizontal or vertical scale, indentations and captions. */
class slider : public detail::range_component<
                   slider,
                   detail::focus_component<slider, detail::component_view<slider, TKUI_SLIDER>>>
{
    /** @brief Groups only actions that are supported by this element type. */
    using base = detail::range_component<
        slider,
        detail::focus_component<slider, detail::component_view<slider, TKUI_SLIDER>>>;

public:
    /** @brief Inherit the constructor that checks the widget kind. */
    using base::base;

    /**
     * @brief Changes the positive steps of the arrows and the PageUp/PageDown slider.
     * @param single_step The positive step of the arrow keys in units of the slider value.
     * @param page_step The positive step of PageUp and PageDown in units of the slider value.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    slider slider_steps(int single_step, int page_step) const noexcept
    {
        this->view_.slider_steps(single_step, page_step);
        return this->self();
    }

    /**
     * @brief Returns the slider arrow step.
     * @return The slider arrow step; for nullptr and other types, 0.
     */
    int single_step() const noexcept
    {
        return this->view_.single_step();
    }

    /**
     * @brief Returns the PageUp/PageDown step of the slider.
     * @return PageUp/PageDown step; for nullptr and other types - 0.
     */
    int page_step() const noexcept
    {
        return this->view_.page_step();
    }

    /**
     * @brief Changes the positive steps of the arrows and the PageUp/PageDown slider.
     * @param single_step The positive step of the arrow keys in units of the slider value.
     * @param page_step The positive step of PageUp and PageDown in units of the slider value.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    slider steps(int single_step, int page_step) const noexcept
    {
        this->view_.slider_steps(single_step, page_step);
        return this->self();
    }

    /**
     * @brief Selects whether to apply when moving or only when releasing the mouse.
     * @param enabled true applies the changes immediately; false leaves the pre-position.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    slider tracking(bool enabled) const noexcept
    {
        this->view_.slider_tracking(enabled);
        return this->self();
    }

    /**
     * @brief Checks for immediate application of mouse movement.
     * @return true if tracking is enabled; false if disabled or error.
     */
    bool tracking() const noexcept
    {
        return this->view_.slider_tracking();
    }

    /**
     * @brief Reverses the direction of the scale and slider keys.
     * @param enabled true enables reverse direction; false returns normal.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    slider reversed(bool enabled) const noexcept
    {
        this->view_.slider_reversed(enabled);
        return this->self();
    }

    /**
     * @brief Checks the reverse direction of the scale.
     * @return true for reverse direction; false for normal direction or error.
     */
    bool reversed() const noexcept
    {
        return this->view_.slider_reversed();
    }

    /**
     * @brief Reads the preliminary position of the runner without confirming the value.
     * @return Current position in the slider range; 0 if error.
     */
    int position() const noexcept
    {
        return this->view_.slider_position();
    }

    /**
     * @brief Checks the active mouse drag of the cursor.
     * @return true when dragged; false after completion or error.
     */
    bool dragging() const noexcept
    {
        return this->view_.slider_dragging();
    }

    /**
     * @brief Changes the direction of the scale; the vertical value increases from the bottom up.
     * @param value Horizontal or vertical direction of the scale.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    slider orientation(tkui_orientation value) const noexcept
    {
        this->view_.slider_orientation(value);
        return this->self();
    }

    /**
     * @brief Reads the direction of the scale.
     * @return The orientation; for nullptr and other types, TKUI_HORIZONTAL.
     */
    tkui_orientation orientation() const noexcept
    {
        return this->view_.slider_orientation();
    }

    /**
     * @brief Specifies the side of the interpolations and captions.
     * @param value Side of the scale marks and captions.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    slider tick_placement(tkui_slider_tick_placement value) const noexcept
    {
        this->view_.slider_tick_placement(value);
        return this->self();
    }

    /**
     * @brief Reads the side of the interpolation and captions.
     * @return Sides of the ticks; for nullptr and other types, TKUI_SLIDER_TICKS_NONE.
     */
    tkui_slider_tick_placement tick_placement() const noexcept
    {
        return this->view_.slider_tick_placement();
    }

    /**
     * @brief Specifies the interval of regular stops; zero disables regular scale.
     * @param interval The interval of the snippets in units of value; zero disables regular
     *     snippets.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    slider tick_interval(int interval) const noexcept
    {
        this->view_.slider_tick_interval(interval);
        return this->self();
    }

    /**
     * @brief Reads the regular intercept interval.
     * @return The interval of intercepts; for nullptr and other types, 0.
     */
    int tick_interval() const noexcept
    {
        return this->view_.slider_tick_interval();
    }

    /**
     * @brief Copy the orderly user marks and captions.
     * @param values Strictly increasing captions; array and strings are copied.
     * @param count The number of hits; zero clears the set.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    slider ticks(const tkui_slider_tick *values, int count) const noexcept
    {
        this->view_.slider_ticks(values, count);
        return this->self();
    }

    /**
     * @brief Copy the entire array of user snippets.
     * @tparam Count The number of custom intercepts in the array, determined at compilation.
     * @param values Strictly increasing captions; array and strings are copied.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    template <size_t Count>
    slider ticks(const tkui_slider_tick (&values)[Count]) const noexcept
    {
        return ticks(values, static_cast<int>(Count));
    }

    /**
     * @brief Reads the number of user hits, including out-of-range values.
     * @return The number of own hits; 0 for nullptr and other types.
     */
    int tick_count() const noexcept
    {
        return this->view_.slider_tick_count();
    }

    /**
     * @brief Reads the value of a user hitch.
     * @param index The user hit index from zero.
     * @return The value of the own intercept; 0 if the element or index is incorrect.
     */
    int tick_value(int index) const noexcept
    {
        return this->view_.slider_tick_value(index);
    }

    /**
     * @brief Reads the caption of the snippet according to the rules of tkui_get_text().
     * @param index The user hit index from zero.
     * @param buffer Destination wchar_t buffer, or nullptr to query the required capacity.
     * @param capacity Buffer capacity in wchar_t elements, including room for the terminator.
     * @return Required number of wchar_t elements, including the terminator, or 0 on error.
     */
    size_t get_tick_label(int index, wchar_t *buffer = nullptr, size_t capacity = 0) const noexcept
    {
        return this->view_.get_slider_tick_label(index, buffer, capacity);
    }

    /**
     * @brief Reads an independent copy of the catch caption.
     * @param index The user hit index from zero.
     * @return An owning text snapshot. On failure, returns an empty snapshot with details in
     *     status().
     */
    tactik::text_snapshot tick_label(int index) const noexcept
    {
        return this->view_.slider_tick_label(index);
    }

    /**
     * @brief Limits user input to the values of the interpolation.
     * @param value true binds user input to traps, false allows all values.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    slider snap_to_ticks(bool value) const noexcept
    {
        this->view_.slider_snap_to_ticks(value);
        return this->self();
    }

    /**
     * @brief Tests the binding of user input to traps.
     * @return The binding state; false for nullptr and other types.
     */
    bool snap_to_ticks() const noexcept
    {
        return this->view_.slider_snap_to_ticks();
    }
};

/** @brief Star rating with fractional value, preliminary rating and caption. */
class rating_control
    : public detail::text_component<
          rating_control,
          detail::focus_component<rating_control,
                                  detail::component_view<rating_control, TKUI_RATING_CONTROL>>>
{
    /** @brief Combines caption text, focus control, and rating properties. */
    using base = detail::text_component<
        rating_control,
        detail::focus_component<rating_control,
                                detail::component_view<rating_control, TKUI_RATING_CONTROL>>>;

public:
    /** @brief Inherit the constructor that checks the widget kind. */
    using base::base;

    /**
     * @brief Sets a rating; -1 removes the user rating.
     * @param value The final rating is greater than zero and no greater than max_rating; -1 cancels
     *     the rating.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    rating_control value(double value) const noexcept
    {
        this->view_.rating_value(value);
        return this->self();
    }

    /**
     * @brief Reads the rating; -1 means no user rating.
     * @return The exact value of the evaluation; -1 means no evaluation or error.
     */
    double value() const noexcept
    {
        return this->view_.rating_value();
    }

    /**
     * @brief Changes the horizontal alignment of the caption to the right of the stars.
     * @param alignment Horizontal alignment of text: left, center or right.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    rating_control text_align(tkui_text_align alignment) const noexcept
    {
        this->view_.text_align(alignment);
        return this->self();
    }

    /**
     * @brief Reads the horizontal alignment of the caption.
     * @return Alignment of text; for empty reference returns TKUI_TEXT_LEFT.
     */
    tkui_text_align text_align() const noexcept
    {
        return this->view_.text_align();
    }

    /**
     * @brief Sets the number of stars from 1 to 100.
     * @param value Number of stars from 1 to 100.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    rating_control max_rating(int value) const noexcept
    {
        this->view_.rating_max_rating(value);
        return this->self();
    }

    /**
     * @brief Reads the number of stars.
     * @return Number of stars; returns 0 on error.
     */
    int max_rating() const noexcept
    {
        return this->view_.rating_max_rating();
    }

    /**
     * @brief Sets a pre-evaluation for a state without a user evaluation.
     * @param value Average rating within max_rating; -1 hides the fill.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    rating_control placeholder_value(double value) const noexcept
    {
        this->view_.rating_placeholder_value(value);
        return this->self();
    }

    /**
     * @brief Reads the preliminary assessment.
     * @return Average score; -1 means no value or error.
     */
    double placeholder_value() const noexcept
    {
        return this->view_.rating_placeholder_value();
    }

    /**
     * @brief Switches the rating to view mode.
     * @param value true disables user editing, false allows it.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    rating_control read_only(bool value) const noexcept
    {
        this->view_.rating_read_only(value);
        return this->self();
    }

    /**
     * @brief Checks the view mode.
     * @return Read-only mode; returns false on error.
     */
    bool read_only() const noexcept
    {
        return this->view_.rating_read_only();
    }

    /**
     * @brief Allows user to clean the assessment.
     * @param value true allows the user to reset the rating, false forbids.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    rating_control clear_enabled(bool value) const noexcept
    {
        this->view_.rating_clear_enabled(value);
        return this->self();
    }

    /**
     * @brief Checks the permission of user wipe.
     * @return Allows reset; returns false on failure.
     */
    bool clear_enabled() const noexcept
    {
        return this->view_.rating_clear_enabled();
    }

    /**
     * @brief Specifies the distance between stars in the DIP from 0 to 100.
     * @param value The distance between the stars at the given points.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    rating_control spacing(int value) const noexcept
    {
        this->view_.rating_spacing(value);
        return this->self();
    }

    /**
     * @brief Reads the space between stars in the DIP.
     * @return The distance between stars in DIP; returns 0 on error.
     */
    int spacing() const noexcept
    {
        return this->view_.rating_spacing();
    }
};

/** @brief Tracking: numerical progress, waiting and text caption. */
class progress_bar
    : public detail::text_component<
          progress_bar,
          detail::aligned_component<
              progress_bar,
              detail::range_component<progress_bar,
                                      detail::component_view<progress_bar, TKUI_PROGRESS_BAR>>>>
{
    /** @brief Groups only actions that are supported by this element type. */
    using base = detail::text_component<
        progress_bar,
        detail::aligned_component<
            progress_bar,
            detail::range_component<progress_bar,
                                    detail::component_view<progress_bar, TKUI_PROGRESS_BAR>>>>;

public:
    /** @brief Inherit the constructor that checks the widget kind. */
    using base::base;

    /**
     * @brief Selects a numeric progression or expectation, preserving the range and value.
     * @param value TKUI_PROGRESS_DETERMINATE or TKUI_PROGRESS_INDETERMINATE mode.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    progress_bar mode(tkui_progress_mode value) const noexcept
    {
        this->view_.progress_bar_mode(value);
        return this->self();
    }

    /**
     * @brief Reads the runway mode.
     * @return Current mode; TKUI_PROGRESS_DETERMINATE on error.
     */
    tkui_progress_mode mode() const noexcept
    {
        return this->view_.progress_bar_mode();
    }

    /**
     * @brief Includes your text or percentage if the caption is empty.
     * @param visible true displays the caption; false leaves only the execution bar.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    progress_bar show_text(bool visible) const noexcept
    {
        this->view_.progress_bar_show_text(visible);
        return this->self();
    }

    /**
     * @brief Checks the display of the runtime caption.
     * @return true if caption is enabled; false if disabled or error.
     */
    bool show_text() const noexcept
    {
        return this->view_.progress_bar_show_text();
    }
};

/** @brief Categorical chart with a shared numeric scale for lines, areas and columns. */
class chart : public detail::component_view<chart, TKUI_CHART>
{
    using base = detail::component_view<chart, TKUI_CHART>;

public:
    /** @brief Inherit the constructor that checks the widget kind. */
    using base::base;

    /**
     * @brief Copies and replaces the complete chart data set.
     * @param categories Optional borrowed array of UTF-8 labels, or nullptr.
     * @param category_count Number of evenly spaced categories from 1 to 1024, or 0 to clear.
     * @param series Borrowed descriptors with one value per category, or nullptr to clear.
     * @param series_count Number of series from 1 to 16, or 0 to clear.
     * @return This chart reference with the first configuration error retained.
     */
    chart data(const char *const *categories,
               size_t category_count,
               const tkui_chart_series *series,
               size_t series_count) const noexcept
    {
        this->remember_status(
            tkui_chart_set_data(this->get(), categories, category_count, series, series_count));
        return this->self();
    }

    /**
     * @brief Copies and replaces chart data with optional column stacks.
     * @param categories Optional borrowed array of UTF-8 labels, or nullptr.
     * @param category_count Number of evenly spaced categories from 1 to 1024, or 0 to clear.
     * @param series Borrowed descriptors with one value per category, or nullptr to clear.
     * @param series_count Number of series from 1 to 16, or 0 to clear.
     * @param stack_ids Optional borrowed array of series_count IDs as in
     *     tkui_chart_set_data_with_stacks, or nullptr for individual columns or to clear.
     * @return This chart reference with the first configuration error retained.
     */
    chart data_with_stacks(const char *const *categories,
                           size_t category_count,
                           const tkui_chart_series *series,
                           size_t series_count,
                           const unsigned int *stack_ids) const noexcept
    {
        this->remember_status(tkui_chart_set_data_with_stacks(
            this->get(), categories, category_count, series, series_count, stack_ids));
        return this->self();
    }

    /**
     * @brief Changes how the active category is highlighted.
     * @param highlight Display mode, retained across data changes.
     * @return This chart reference with the first configuration error retained.
     */
    chart axis_highlight(tkui_chart_axis_highlight highlight) const noexcept
    {
        this->remember_status(tkui_chart_set_axis_highlight(this->get(), highlight));
        return this->self();
    }

    /**
     * @brief Pins a category's details without changing focus.
     * @param index Zero-based category index, or -1 to unpin.
     * @return This chart reference with the first configuration error retained.
     */
    chart pinned_category(int index) const noexcept
    {
        this->remember_status(tkui_chart_set_pinned_category(this->get(), index));
        return this->self();
    }

    /**
     * @brief Reads the currently pinned category.
     * @return Zero-based category index, or -1 when no category is pinned or the chart is invalid.
     */
    int pinned_category() const noexcept
    {
        return tkui_chart_get_pinned_category(this->get());
    }

    /**
     * @brief Restricts the view to a contiguous category range.
     * @param first Zero-based first category in the full data set.
     * @param count Number of categories. Pass zero for both arguments to reset the view.
     * @return This chart reference with the first configuration error retained.
     */
    chart visible_categories(size_t first, size_t count) const noexcept
    {
        this->remember_status(tkui_chart_set_visible_categories(this->get(), first, count));
        return this->self();
    }

    /**
     * @brief Reads the categories visible on the horizontal axis.
     * @return Zero-based first index and count, both zero for an empty or invalid chart.
     */
    tkui_chart_category_range visible_categories() const noexcept
    {
        return tkui_chart_get_visible_categories(this->get());
    }

    /**
     * @brief Replaces the horizontal bands behind the chart data.
     * @param bands Borrowed array of ranges in paint order, copied, or nullptr to clear.
     * @param count Number of ranges from 1 to 8, or 0 to clear.
     * @return This chart reference with the first configuration error retained.
     */
    chart reference_bands(const tkui_chart_reference_band *bands, size_t count) const noexcept
    {
        this->remember_status(tkui_chart_set_reference_bands(this->get(), bands, count));
        return this->self();
    }

    /**
     * @brief Sets a horizontal reference line on the current numeric axis.
     * @param value Finite position in axis units, or NaN to clear.
     * @param label Optional copied single-line UTF-8 annotation of up to 256 bytes.
     *     Pass nullptr to omit the annotation or when clearing.
     * @return This chart reference with the first configuration error retained.
     */
    chart reference_line(double value, const char *label = nullptr) const noexcept
    {
        this->remember_status(tkui_chart_set_reference_line(this->get(), value, label));
        return this->self();
    }
};

/** @brief Ring indicator: numerical progress, waiting and ring thickness. */
class progress_spinner : public detail::range_component<
                             progress_spinner,
                             detail::component_view<progress_spinner, TKUI_PROGRESS_SPINNER>>
{
    /** @brief Groups only actions that are supported by this element type. */
    using base =
        detail::range_component<progress_spinner,
                                detail::component_view<progress_spinner, TKUI_PROGRESS_SPINNER>>;

public:
    /** @brief Inherit the constructor that checks the widget kind. */
    using base::base;

    /**
     * @brief Toggles between displaying values and waiting, while maintaining numerical
     *     progression.
     * @param value Display mode of value or waiting for unknown volume.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    progress_spinner mode(tkui_progress_mode value) const noexcept
    {
        this->view_.progress_mode(value);
        return this->self();
    }

    /**
     * @brief Returns the display mode of the circle indicator.
     * @return Mode; returns TKUI_PROGRESS_DETERMINATE on failure.
     */
    tkui_progress_mode mode() const noexcept
    {
        return this->view_.progress_mode();
    }

    /**
     * @brief Specifies the thickness of the ring in the DIP; zero selects it by diameter.
     * @param width The thickness of the line at the given points; zero calculates it by diameter.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    progress_spinner stroke_width(int width) const noexcept
    {
        this->view_.stroke_width(width);
        return this->self();
    }

    /**
     * @brief Reads the specified thickness in the DIP; zero means automatic selection.
     * @return The specified thickness in DIP; 0 means automatic thickness or error.
     */
    int stroke_width() const noexcept
    {
        return this->view_.stroke_width();
    }
};

/** @brief Image: loading and display mode. */
class picture_box : public detail::component_view<picture_box, TKUI_PICTURE_BOX>
{
    /** @brief Groups only actions that are supported by this element type. */
    using base = detail::component_view<picture_box, TKUI_PICTURE_BOX>;

public:
    /** @brief Inherit the constructor that checks the widget kind. */
    using base::base;

    /**
     * @brief Loads the first BMP, PNG, JPEG or GIF frame from the file via stb_image.
     * @param path The path to the wchar_t file with a terminating NUL; used only when loading.
     * @note The path to the file is passed to wchar_t; ICO, TIFF and HD Photo/WDP are not
     *     supported.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    picture_box load_file(const wchar_t *path) const noexcept
    {
        this->view_.load_file(path);
        return this->self();
    }

    /**
     * @brief Loads the encoded image; memory can be freed after the call.
     * @param data Encoded image; copied on load, ownership of source memory retained.
     * @param size The size of the encoded image in bytes.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    picture_box load_memory(const void *data, size_t size) const noexcept
    {
        this->view_.load_memory(data, size);
        return this->self();
    }

    /**
     * @brief Loads an image resource from the specified or current module.
     * @param name The wchar_t resource name or MAKEINTRESOURCE identifier; the resource is
     *     copied when loaded.
     * @param type The resource type is either wchar_t or MAKEINTRESOURCE; nullptr selects
     *     RT_RCDATA.
     * @param module Borrowed from HMODULE; nullptr selects the module of the executable.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    picture_box load_resource(const wchar_t *name,
                              const wchar_t *type = nullptr,
                              void *module = nullptr) const noexcept
    {
        this->view_.load_resource(name, type, module);
        return this->self();
    }

    /**
     * @brief Releases the image, preserving the display mode and the element settings.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    picture_box clear_image() const noexcept
    {
        this->view_.clear_image();
        return this->self();
    }

    /**
     * @brief Reads the original image sizes in the image points and remembers the error.
     * @param width The width of the source image in pixels; output parameter.
     * @param height The height of the source image in pixels; output parameter.
     * @return TKUI_OK on success, or a tkui_status error code.
     */
    tkui_status image_size(int &width, int &height) const noexcept
    {
        return this->view_.image_size(width, height);
    }

    /**
     * @brief Specifies the base size, stretch, image size, center, fit, or center fill with
     * edges cropped.
     * @param mode The image scaling and alignment mode.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    picture_box size_mode(picture_size_mode mode) const noexcept
    {
        this->view_.size_mode(mode);
        return this->self();
    }

    /**
     * @brief Returns the current display mode of the image.
     * @return Mode; returns TKUI_PICTURE_ZOOM if the element is not active.
     */
    picture_size_mode size_mode() const noexcept
    {
        return this->view_.size_mode();
    }
};

/** @brief GIF: upload, frame, playback and display mode. */
class gif_animation : public detail::component_view<gif_animation, TKUI_GIF_ANIMATION>
{
    /** @brief Groups only actions that are supported by this element type. */
    using base = detail::component_view<gif_animation, TKUI_GIF_ANIMATION>;

public:
    /** @brief Inherit the constructor that checks the widget kind. */
    using base::base;

    /**
     * @brief Loads GIF from file and starts multiframe image.
     * @param path The path to the wchar_t file with a terminating NUL; used only when loading.
     * @note The path to the file is passed to wchar_t.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    gif_animation gif_load_file(const wchar_t *path) const noexcept
    {
        this->view_.gif_load_file(path);
        return this->self();
    }

    /**
     * @brief Loads full bytes of GIF; memory can be freed after call.
     * @param data Encoded image; copied on load, ownership of source memory retained.
     * @param size The size of the encoded image in bytes.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    gif_animation gif_load_memory(const void *data, size_t size) const noexcept
    {
        this->view_.gif_load_memory(data, size);
        return this->self();
    }

    /**
     * @brief Loads GIF from Windows resource.
     * @param name The wchar_t resource name or MAKEINTRESOURCE identifier; the resource is
     *     copied when loaded.
     * @param type The resource type is either wchar_t or MAKEINTRESOURCE; nullptr selects
     *     RT_RCDATA.
     * @param module Borrowed from HMODULE; nullptr selects the module of the executable.
     * @note Empty type selects RT_RCDATA; empty module is the current executable.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    gif_animation gif_load_resource(const wchar_t *name,
                                    const wchar_t *type = nullptr,
                                    void *module = nullptr) const noexcept
    {
        this->view_.gif_load_resource(name, type, module);
        return this->self();
    }

    /**
     * @brief Frees up frames while preserving speed, display mode and style.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    gif_animation gif_clear() const noexcept
    {
        this->view_.gif_clear();
        return this->self();
    }

    /**
     * @brief Continues the current or explicitly selected frame; starts from the first frame when
     *     finished.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    gif_animation gif_play() const noexcept
    {
        this->view_.gif_play();
        return this->self();
    }

    /**
     * @brief Preserves the current frame and the remaining delay.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    gif_animation gif_pause() const noexcept
    {
        this->view_.gif_pause();
        return this->self();
    }

    /**
     * @brief Stops playback and returns the first frame.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    gif_animation gif_stop() const noexcept
    {
        this->view_.gif_stop();
        return this->self();
    }

    /**
     * @brief Considers visibility, accessibility and system settings of the animation.
     * @return true only with active timer and playback allowed.
     */
    bool gif_is_playing() const noexcept
    {
        return this->view_.gif_is_playing();
    }

    /**
     * @brief Returns the number of frames; without GIF, zero.
     * @return Number of frames, including single GIF; no image and error is 0.
     */
    int gif_frame_count() const noexcept
    {
        return this->view_.gif_frame_count();
    }

    /**
     * @brief Returns the current frame index from zero; without GIF, -1.
     * @return Index of the current frame from zero; no image and error -1.
     */
    int gif_frame_index() const noexcept
    {
        return this->view_.gif_frame_index();
    }

    /**
     * @brief Selects a frame with full delay, while retaining the playback request.
     * @param index Index from 0 to the number of frames minus one; the GIF should be loaded.
     * @return Link to the same GIF with the first error; reset the repeat counter.
     */
    gif_animation gif_frame_index(int index) const noexcept
    {
        this->view_.gif_frame_index(index);
        return this->self();
    }

    /**
     * @brief Changes the speed without changing the frame, state, and logical delay residue.
     * @param percent Integer percentages from 1 to 10000; 100 is the base GIF speed.
     * @return A link to the same GIF with the first saved configuration error.
     */
    gif_animation gif_speed(int percent) const noexcept
    {
        this->view_.gif_speed(percent);
        return this->self();
    }

    /**
     * @brief Reads the GIF speed saved when cleaning and loading the image.
     * @return Percentages from 1 to 10000, default 100; 0 for component or stream error.
     */
    int gif_speed() const noexcept
    {
        return this->view_.gif_speed();
    }

    /**
     * @brief Reads the size of the GIF logical canvas in pixels of the image.
     * @param width The width of the source image in pixels; output parameter.
     * @param height The height of the source image in pixels; output parameter.
     * @return TKUI_OK on success, or a tkui_status error code.
     */
    tkui_status gif_image_size(int &width, int &height) const noexcept
    {
        return this->view_.gif_image_size(width, height);
    }

    /**
     * @brief Specifies the base size, stretch, image size, center, fit, or center fill with
     * edges cropped.
     * @param mode The image scaling and alignment mode.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    gif_animation gif_size_mode(picture_size_mode mode) const noexcept
    {
        this->view_.gif_size_mode(mode);
        return this->self();
    }

    /**
     * @brief Returns the current GIF display mode.
     * @return Mode; returns the centered mode for non-active elements.
     */
    picture_size_mode gif_size_mode() const noexcept
    {
        return this->view_.gif_size_mode();
    }

    /**
     * @brief Loads GIF from file and starts multiframe image.
     * @param path The path to the wchar_t file with a terminating NUL; used only when loading.
     * @note The path to the file is passed to wchar_t.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    gif_animation load_file(const wchar_t *path) const noexcept
    {
        this->view_.gif_load_file(path);
        return this->self();
    }

    /**
     * @brief Loads full bytes of GIF; memory can be freed after call.
     * @param data Encoded image; copied on load, ownership of source memory retained.
     * @param size The size of the encoded image in bytes.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    gif_animation load_memory(const void *data, size_t size) const noexcept
    {
        this->view_.gif_load_memory(data, size);
        return this->self();
    }

    /**
     * @brief Loads GIF from Windows resource.
     * @param name The wchar_t resource name or MAKEINTRESOURCE identifier; the resource is
     *     copied when loaded.
     * @param type The resource type is either wchar_t or MAKEINTRESOURCE; nullptr selects
     *     RT_RCDATA.
     * @param module Borrowed from HMODULE; nullptr selects the module of the executable.
     * @note Empty type selects RT_RCDATA; empty module is the current executable.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    gif_animation load_resource(const wchar_t *name,
                                const wchar_t *type = nullptr,
                                void *module = nullptr) const noexcept
    {
        this->view_.gif_load_resource(name, type, module);
        return this->self();
    }

    /**
     * @brief Frees up frames while preserving speed, display mode and style.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    gif_animation clear_image() const noexcept
    {
        this->view_.gif_clear();
        return this->self();
    }

    /**
     * @brief Continues the current or explicitly selected frame; starts from the first frame when
     *     finished.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    gif_animation play() const noexcept
    {
        this->view_.gif_play();
        return this->self();
    }

    /**
     * @brief Preserves the current frame and the remaining delay.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    gif_animation pause() const noexcept
    {
        this->view_.gif_pause();
        return this->self();
    }

    /**
     * @brief Stops playback and returns the first frame.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    gif_animation stop() const noexcept
    {
        this->view_.gif_stop();
        return this->self();
    }

    /**
     * @brief Returns the requested state: stop, play, or pause.
     * @return Requested state; returns STOPPED for an inactive element.
     */
    animation_state requested_playback_state() const noexcept
    {
        return this->view_.requested_playback_state();
    }

    /**
     * @brief Considers visibility, accessibility and system settings of the animation.
     * @return true only with active timer and playback allowed.
     */
    bool is_playing() const noexcept
    {
        return this->view_.gif_is_playing();
    }

    /**
     * @brief Returns the number of frames; without GIF, zero.
     * @return Number of frames, including single GIF; no image and error is 0.
     */
    int frame_count() const noexcept
    {
        return this->view_.gif_frame_count();
    }

    /**
     * @brief Returns the current frame index from zero; without GIF, -1.
     * @return Index of the current frame from zero; no image and error -1.
     */
    int frame_index() const noexcept
    {
        return this->view_.gif_frame_index();
    }

    /**
     * @brief Selects a frame with full delay, while retaining the playback request.
     * @param index Index from 0 to the number of frames minus one; the GIF should be loaded.
     * @return Link to the same GIF with the first error; reset the repeat counter.
     */
    gif_animation frame_index(int index) const noexcept
    {
        return gif_frame_index(index);
    }

    /**
     * @brief Changes the speed without changing the frame, state, and logical delay residue.
     * @param percent Integer percentages from 1 to 10000; 100 is the base GIF speed.
     * @return A link to the same GIF with the first saved configuration error.
     */
    gif_animation speed(int percent) const noexcept
    {
        return gif_speed(percent);
    }

    /**
     * @brief Reads the GIF speed saved when cleaning and loading the image.
     * @return Percentages from 1 to 10000, default 100; 0 for component or stream error.
     */
    int speed() const noexcept
    {
        return gif_speed();
    }

    /**
     * @brief Reads the size of the GIF logical canvas in pixels of the image.
     * @param width The width of the source image in pixels; output parameter.
     * @param height The height of the source image in pixels; output parameter.
     * @return TKUI_OK on success, or a tkui_status error code.
     */
    tkui_status image_size(int &width, int &height) const noexcept
    {
        return this->view_.gif_image_size(width, height);
    }

    /**
     * @brief Specifies the base size, stretch, image size, center, fit, or center fill with
     * edges cropped.
     * @param mode The image scaling and alignment mode.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    gif_animation size_mode(picture_size_mode mode) const noexcept
    {
        this->view_.gif_size_mode(mode);
        return this->self();
    }

    /**
     * @brief Returns the current GIF display mode.
     * @return Mode; returns the centered mode for non-active elements.
     */
    picture_size_mode size_mode() const noexcept
    {
        return this->view_.gif_size_mode();
    }
};

/** @brief An empty element for space allocation. */
class spacer : public detail::component_view<spacer, TKUI_SPACER>
{
    /** @brief Groups only actions that are supported by this element type. */
    using base = detail::component_view<spacer, TKUI_SPACER>;

public:
    /** @brief Inherit the constructor that checks the widget kind. */
    using base::base;
};

/**
 * @brief Non-owning reference to a command bar with typed buttons and an overflow menu.
 * @note The child commands retain the normal events and properties of the button family. The
 * panel owns the dividers, buttons and menus created in it until it is destroyed.
 */
class tool_bar
    : public detail::focus_component<tool_bar, detail::component_view<tool_bar, TKUI_TOOL_BAR>>
{
    /** @brief Combines general component settings and keyboard focus control. */
    using base = detail::focus_component<tool_bar, detail::component_view<tool_bar, TKUI_TOOL_BAR>>;

public:
    /** @brief Inherit the constructor that borrows a widget and checks its kind. */
    using base::base;

    /**
     * @brief Changes the spacing between toolbar commands.
     * @param value Non-negative space in the screen at 96 DPI.
     * @return A link to the same panel with the first saved configuration error.
     */
    tool_bar gap(int value) const noexcept
    {
        this->view_.gap(value);
        return this->self();
    }

    /**
     * @brief Creates a child command button in the quiet panel layout.
     * @param text Copyable caption wchar_t with null completion; nullptr is not allowed.
     * @return A non-owning reference to the new button, or an empty reference carrying the error.
     */
    tactik::button button(const wchar_t *text) const noexcept
    {
        return this->view_.button(text);
    }

    /**
     * @brief Creates a child button with a hold-repeat action.
     * @param text Copyable caption wchar_t with null completion; nullptr is not allowed.
     * @return A non-owning reference to the new button, or an empty reference carrying the error.
     */
    tactik::repeat_button repeat_button(const wchar_t *text) const noexcept
    {
        return this->view_.repeat_button(text);
    }

    /**
     * @brief Creates a child button link with the usual trigger events.
     * @param text Copyable caption wchar_t with null completion; nullptr is not allowed.
     * @return A non-owning reference to the new button, or an empty reference carrying the error.
     */
    tactik::hyperlink_button hyperlink_button(const wchar_t *text) const noexcept
    {
        return this->view_.hyperlink_button(text);
    }

    /**
     * @brief Creates a child menu expand button.
     * @param text Copyable caption wchar_t with null completion; nullptr is not allowed.
     * @return A non-owning reference to the new button, or an empty reference carrying the error.
     */
    tactik::drop_down_button drop_down_button(const wchar_t *text) const noexcept
    {
        return this->view_.drop_down_button(text);
    }

    /**
     * @brief Creates a child button with separate parent command and menu expander.
     * @param text Copyable caption wchar_t with null completion; nullptr is not allowed.
     * @return A non-owning reference to the new button, or an empty reference carrying the error.
     */
    tactik::split_button split_button(const wchar_t *text) const noexcept
    {
        return this->view_.split_button(text);
    }

    /**
     * @brief Creates a child switch button with a separate menu expander.
     * @param text Copyable caption wchar_t with null completion; nullptr is not allowed.
     * @return A non-owning reference to the new button, or an empty reference carrying the error.
     */
    tactik::toggle_split_button toggle_split_button(const wchar_t *text) const noexcept
    {
        return this->view_.toggle_split_button(text);
    }

    /**
     * @brief Creates a child button with a saved bookmark.
     * @param text Copyable caption wchar_t with null completion; nullptr is not allowed.
     * @return A non-owning reference to the new button, or an empty reference carrying the error.
     */
    tactik::toggle_button toggle_button(const wchar_t *text) const noexcept
    {
        return this->view_.toggle_button(text);
    }

    /**
     * @brief Creates a panel-specific pop-up menu outside the command placement.
     * @return A non-owning reference to the new menu, or an empty reference carrying the error.
     */
    tactik::menu menu() const noexcept
    {
        return this->view_.menu();
    }

    /**
     * @brief Adds a decorative separator between the panel commands.
     * @return A non-owning reference to the TKUI_SPACER separator, or an empty reference carrying
     *     the error.
     */
    widget add_separator() const noexcept
    {
        return this->view_.tool_bar_add_separator();
    }

    /**
     * @brief Reads the number of commands moved to the menu when last placed.
     * @return A non-negative number of commands without separators; 0 for empty panel or error.
     */
    int overflow_count() const noexcept
    {
        return this->view_.tool_bar_overflow_count();
    }

    /**
     * @brief Returns a utility button to open the overflow menu.
     * @return A borrowed button link or an empty link with an error reason.
     * @note The visibility and position of the button is controlled by the panel; ownership is
     * not transferred. The handler is reserved by the panel; the link is for hint and
     * accessibility.
     */
    tactik::button overflow_button() const noexcept
    {
        return this->view_.tool_bar_overflow_button();
    }

    /**
     * @brief Opens the overflow menu of the visible available toolbar.
     * @return Link to the same panel with the first saved menu opening error.
     */
    tool_bar show_overflow() const noexcept
    {
        this->view_.tool_bar_show_overflow();
        return this->self();
    }
};

/**
 * @brief Transforms a reference with type check; mismatch returns an argument error.
 * @tparam Component Target component type with component_kind constant and element type check.
 * @return A non-owning reference of the requested kind. Returns an empty reference with an error if
 *     the widget is missing or has a different kind.
 */
template <class Component>
inline Component widget::as() const noexcept
{
    return Component(*this);
}

/**
 * @brief Checks the type of the found element and returns the specific component.
 * @tparam Component Target component type with component_kind constant and element type check.
 * @param id An unchangeable identifier of an item within the application.
 * @return A non-owning reference of the requested kind. Returns an empty reference with an error if
 *     the widget is missing or has a different kind.
 */
template <class Component>
inline Component widget::find(widget_id id) const noexcept
{
    return find(id).template as<Component>();
}

/**
 * @brief Checks the type of the found element and returns the specific component.
 * @tparam Component Target component type with component_kind constant and element type check.
 * @param id An unchangeable identifier of an item within the application.
 * @return A non-owning reference of the requested kind. Returns an empty reference with an error if
 *     the widget is missing or has a different kind.
 */
template <class Component>
inline Component application::find(widget_id id) const noexcept
{
    return find(id).template as<Component>();
}

/**
 * @brief Checks the type of the found element and returns the specific component.
 * @tparam Component Target component type with component_kind constant and element type check.
 * @param id An unchangeable identifier of an item within the application.
 * @return A non-owning reference of the requested kind. Returns an empty reference with an error if
 *     the widget is missing or has a different kind.
 */
template <class Component>
inline Component window::find(widget_id id) const noexcept
{
    return find(id).template as<Component>();
}

/**
 * @brief Creates a child area that places items from top to bottom.
 * @return A pointer to a new area or nullptr on error.
 */
inline tactik::column_layout widget::column_layout() const noexcept
{
    return tactik::column_layout(child(tkui_column_layout(handle_)));
}

/**
 * @brief Creates a child area that places items from left to right.
 * @return A pointer to a new area or nullptr on error.
 */
inline tactik::row_layout widget::row_layout() const noexcept
{
    return tactik::row_layout(child(tkui_row_layout(handle_)));
}

/**
 * @brief Creates a child horizontal command bar with an overflow menu.
 * @return A non-owning reference to the new panel, or an empty reference with the error available
 *     from status().
 */
inline tactik::tool_bar widget::tool_bar() const noexcept
{
    return tactik::tool_bar(child(tkui_tool_bar(handle_)));
}

/**
 * @brief Returns a service button of the overflow menu without transferring ownership.
 * @return A borrowed button link or an empty link with an error reason.
 */
inline tactik::button widget::tool_bar_overflow_button() const noexcept
{
    return tactik::button(child(tkui_tool_bar_get_overflow_button(handle_)));
}

/**
 * @brief Creates a child horizontal command bar with an overflow menu.
 * @tparam Derived The specific type of parent scope.
 * @tparam Kind The permitted type of parent scope.
 * @return A non-owning reference to the new panel, or an empty reference with the error available
 *     from status().
 */
template <class Derived, tkui_widget_kind Kind>
inline tactik::tool_bar detail::container_component<Derived, Kind>::tool_bar() const noexcept
{
    return this->view_.tool_bar();
}

/**
 * @brief Creates a child grid with rows and columns by content.
 * @param rows Number of rows 1..1024; product of rows and columns not more than 65536.
 * @param columns Number of columns 1..1024; product of rows and columns not more than 65536.
 * @return A non-owning reference to the grid, or an empty reference with the error available from
 *     status().
 */
inline tactik::grid_layout widget::grid_layout(int rows, int columns) const noexcept
{
    return tactik::grid_layout(child(tkui_grid_layout(handle_, rows, columns)));
}

/**
 * @brief Creates a form with a caption column by content and a stretchable field column.
 * @param rows Number of rows 1..1024; ownership of form remains with parent.
 * @return A non-owning reference to the form, or an empty reference with the error available from
 *     status().
 */
inline tactik::form_layout widget::form_layout(int rows) const noexcept
{
    return tactik::form_layout(child(tkui_form_layout(handle_, rows)));
}

/**
 * @brief Creates a child container for two variable-separator areas.
 * @param value TKUI_HORIZONTAL positions the areas from left to right, TKUI_VERTICAL from top to
 *     bottom.
 * @return A non-owning reference to the container, or an empty reference with the error available
 *     from status().
 */
inline tactik::splitter widget::splitter(tkui_orientation value) const noexcept
{
    return tactik::splitter(child(tkui_splitter(handle_, value)));
}

/**
 * @brief Creates a child vertical container with scroll along both axes.
 * @return A non-owning reference to the new container, or an empty reference with the error
 *     available from status().
 */
inline tactik::scroll_view widget::scroll_view() const noexcept
{
    return tactik::scroll_view(child(tkui_scroll_view(handle_)));
}

/**
 * @brief Creates a child text entry.
 * @param text NUL-terminated wchar_t text, copied by the widget. An empty string clears the
 *     caption.
 * @return The pointer to the record or nullptr on error.
 */
inline tactik::label widget::label(const wchar_t *text) const noexcept
{
    return tactik::label(child(tkui_label(handle_, text)));
}

/**
 * @brief Creates a child rounded tag with a single line of text centered.
 * @param text NUL-terminated wchar_t text, copied by the widget. An empty string clears the
 *     caption.
 * @return Pointer to a tag or nullptr on error.
 */
inline tactik::badge widget::badge(const wchar_t *text) const noexcept
{
    return tactik::badge(child(tkui_badge(handle_, text)));
}

/**
 * @brief Creates a child button with a repeat action.
 * @param text Copyable caption wchar_t with a terminating NUL; nullptr is not allowed.
 * @return New component belonging to the window tree, or nullptr on error; reason available
 *     through tkui_app_last_status.
 */
inline tactik::repeat_button widget::repeat_button(const wchar_t *text) const noexcept
{
    return tactik::repeat_button(child(tkui_repeat_button(handle_, text)));
}

/**
 * @brief Creates a repeat_button child component.
 * @tparam Derived Concrete widget type returned by the fluent configuration methods.
 * @tparam Kind Expected widget kind. A mismatch produces an empty reference carrying an error.
 * @param text NUL-terminated wchar_t text, copied by the widget. An empty string clears the
 *     caption.
 * @return A non-owning reference to the new child, or an empty reference with the error available
 *     from
 *     status().
 */
template <class Derived, tkui_widget_kind Kind>
inline tactik::repeat_button detail::container_component<Derived, Kind>::repeat_button(
    const wchar_t *text) const noexcept
{
    return this->view_.repeat_button(text);
}

/**
 * @brief Creates a child component hyperlink_button.
 * @param text NUL-terminated wchar_t text, copied by the widget. An empty string clears the
 *     caption.
 * @return New component belonging to the window tree, or nullptr on error; reason available
 *     through tkui_app_last_status.
 */
inline tactik::hyperlink_button widget::hyperlink_button(const wchar_t *text) const noexcept
{
    return tactik::hyperlink_button(child(tkui_hyperlink_button(handle_, text)));
}

/**
 * @brief Creates a child component hyperlink_button.
 * @tparam Derived Concrete widget type returned by the fluent configuration methods.
 * @tparam Kind Expected widget kind. A mismatch produces an empty reference carrying an error.
 * @param text NUL-terminated wchar_t text, copied by the widget. An empty string clears the
 *     caption.
 * @return A non-owning reference to the new child, or an empty reference with the error available
 *     from
 *     status().
 */
template <class Derived, tkui_widget_kind Kind>
inline tactik::hyperlink_button detail::container_component<Derived, Kind>::hyperlink_button(
    const wchar_t *text) const noexcept
{
    return this->view_.hyperlink_button(text);
}

/**
 * @brief Creates a drop_down_button child component.
 * @param text NUL-terminated wchar_t text, copied by the widget. An empty string clears the
 *     caption.
 * @return New component belonging to the window tree, or nullptr on error; reason available
 *     through tkui_app_last_status.
 */
inline tactik::drop_down_button widget::drop_down_button(const wchar_t *text) const noexcept
{
    return tactik::drop_down_button(child(tkui_drop_down_button(handle_, text)));
}

/**
 * @brief Creates a drop_down_button child component.
 * @tparam Derived Concrete widget type returned by the fluent configuration methods.
 * @tparam Kind Expected widget kind. A mismatch produces an empty reference carrying an error.
 * @param text NUL-terminated wchar_t text, copied by the widget. An empty string clears the
 *     caption.
 * @return A non-owning reference to the new child, or an empty reference with the error available
 *     from
 *     status().
 */
template <class Derived, tkui_widget_kind Kind>
inline tactik::drop_down_button detail::container_component<Derived, Kind>::drop_down_button(
    const wchar_t *text) const noexcept
{
    return this->view_.drop_down_button(text);
}

/**
 * @brief Creates a split_button child component.
 * @param text NUL-terminated wchar_t text, copied by the widget. An empty string clears the
 *     caption.
 * @return New component belonging to the window tree, or nullptr on error; reason available
 *     through tkui_app_last_status.
 */
inline tactik::split_button widget::split_button(const wchar_t *text) const noexcept
{
    return tactik::split_button(child(tkui_split_button(handle_, text)));
}

/**
 * @brief Creates a split_button child component.
 * @tparam Derived Concrete widget type returned by the fluent configuration methods.
 * @tparam Kind Expected widget kind. A mismatch produces an empty reference carrying an error.
 * @param text NUL-terminated wchar_t text, copied by the widget. An empty string clears the
 *     caption.
 * @return A non-owning reference to the new child, or an empty reference with the error available
 *     from
 *     status().
 */
template <class Derived, tkui_widget_kind Kind>
inline tactik::split_button detail::container_component<Derived, Kind>::split_button(
    const wchar_t *text) const noexcept
{
    return this->view_.split_button(text);
}

/**
 * @brief Creates a child component toggle_split_button.
 * @param text NUL-terminated wchar_t text, copied by the widget. An empty string clears the
 *     caption.
 * @return New component belonging to the window tree, or nullptr on error; reason available
 *     through tkui_app_last_status.
 */
inline tactik::toggle_split_button widget::toggle_split_button(const wchar_t *text) const noexcept
{
    return tactik::toggle_split_button(child(tkui_toggle_split_button(handle_, text)));
}

/**
 * @brief Creates a child component toggle_split_button.
 * @tparam Derived Concrete widget type returned by the fluent configuration methods.
 * @tparam Kind Expected widget kind. A mismatch produces an empty reference carrying an error.
 * @param text NUL-terminated wchar_t text, copied by the widget. An empty string clears the
 *     caption.
 * @return A non-owning reference to the new child, or an empty reference with the error available
 *     from
 *     status().
 */
template <class Derived, tkui_widget_kind Kind>
inline tactik::toggle_split_button detail::container_component<Derived, Kind>::toggle_split_button(
    const wchar_t *text) const noexcept
{
    return this->view_.toggle_split_button(text);
}

/**
 * @brief Creates a child component toggle_button.
 * @param text NUL-terminated wchar_t text, copied by the widget. An empty string clears the
 *     caption.
 * @return New component belonging to the window tree, or nullptr on error; reason available
 *     through tkui_app_last_status.
 */
inline tactik::toggle_button widget::toggle_button(const wchar_t *text) const noexcept
{
    return tactik::toggle_button(child(tkui_toggle_button(handle_, text)));
}

/**
 * @brief Creates a child component toggle_button.
 * @tparam Derived Concrete widget type returned by the fluent configuration methods.
 * @tparam Kind Expected widget kind. A mismatch produces an empty reference carrying an error.
 * @param text NUL-terminated wchar_t text, copied by the widget. An empty string clears the
 *     caption.
 * @return A non-owning reference to the new child, or an empty reference with the error available
 *     from
 *     status().
 */
template <class Derived, tkui_widget_kind Kind>
inline tactik::toggle_button detail::container_component<Derived, Kind>::toggle_button(
    const wchar_t *text) const noexcept
{
    return this->view_.toggle_button(text);
}

/**
 * @brief Creates a child button.
 * @param text NUL-terminated wchar_t text, copied by the widget. An empty string clears the
 *     caption.
 * @return Pointer to button or nullptr on error.
 */
inline tactik::button widget::button(const wchar_t *text) const noexcept
{
    return tactik::button(child(tkui_button(handle_, text)));
}

/**
 * @brief Creates a child flag with a caption that was originally removed.
 * @param text NUL-terminated wchar_t text, copied by the widget. An empty string clears the
 *     caption.
 * @return Checkbox pointer or nullptr on error.
 */
inline tactik::checkbox widget::checkbox(const wchar_t *text) const noexcept
{
    return tactik::checkbox(child(tkui_checkbox(handle_, text)));
}

/**
 * @brief Creates a disabled switch for immediately applied settings.
 * @param header The copyable wchar_t header with a terminating NUL.
 * @return A pointer to a switch or nullptr on error.
 */
inline tactik::toggle_switch widget::toggle_switch(const wchar_t *header) const noexcept
{
    return tactik::toggle_switch(child(tkui_toggle_switch(handle_, header)));
}

/**
 * @brief Creates an initially unselected child radio button with a caption.
 * @param text NUL-terminated wchar_t text, copied by the widget. An empty string clears the
 *     caption.
 * @return Radio button pointer or nullptr on error.
 */
inline tactik::radio_button widget::radio_button(const wchar_t *text) const noexcept
{
    return tactik::radio_button(child(tkui_radio_button(handle_, text)));
}

/**
 * @brief Creates a child single-line text field.
 * @param text NUL-terminated wchar_t text, copied by the widget. An empty string clears the
 *     caption.
 * @return Pointer to input field or nullptr on error.
 */
inline tactik::edit_line widget::edit_line(const wchar_t *text) const noexcept
{
    return tactik::edit_line(child(tkui_edit_line(handle_, text)));
}

/**
 * @brief Creates a child drop-down list without editing the text.
 * @return New empty list or nullptr on error.
 */
inline tactik::combo_box widget::combo_box() const noexcept
{
    return tactik::combo_box(child(tkui_combo_box(handle_)));
}

/**
 * @brief Creates a single-choice child list of strings.
 * @return New component belonging to the window tree, or nullptr on error; reason available
 *     through tkui_app_last_status.
 */
inline tactik::list_view widget::list_view() const noexcept
{
    return tactik::list_view(child(tkui_list_view(handle_)));
}

/**
 * @brief Creates a permanently visible list of items without columns.
 * @return New component belonging to the window tree, or nullptr on error; reason available
 *     through tkui_app_last_status.
 */
inline tactik::list_box widget::list_box() const noexcept
{
    return tactik::list_box(child(tkui_list_box(handle_)));
}

/**
 * @brief Creates a child tree with stable node identifiers.
 * @return New component belonging to the window tree, or nullptr on error; reason available
 *     through tkui_app_last_status.
 */
inline tactik::tree_view widget::tree_view() const noexcept
{
    return tactik::tree_view(child(tkui_tree_view(handle_)));
}

/**
 * @brief Creates a calendar with the result of the creation saved in a typed reference.
 * @return New component belonging to the window tree, or nullptr on error; reason available
 *     through tkui_app_last_status.
 */
inline tactik::calendar widget::calendar() const noexcept
{
    return tactik::calendar(child(tkui_calendar(handle_)));
}

/**
 * @brief Creates an empty date selector with a drop-down calendar.
 * @return New component belonging to the window tree, or nullptr on error; reason available
 *     through tkui_app_last_status.
 */
inline tactik::calendar_date_picker widget::calendar_date_picker() const noexcept
{
    return tactik::calendar_date_picker(child(tkui_calendar_date_picker(handle_)));
}

/**
 * @brief Creates an empty date selector compound field.
 * @return New component belonging to the window tree, or nullptr on error; reason available
 *     through tkui_app_last_status.
 */
inline tactik::date_picker widget::date_picker() const noexcept
{
    return tactik::date_picker(child(tkui_date_picker(handle_)));
}

/**
 * @brief Creates an empty time selection field.
 * @return New component belonging to the window tree, or nullptr on error; reason available
 *     through tkui_app_last_status.
 */
inline tactik::time_picker widget::time_picker() const noexcept
{
    return tactik::time_picker(child(tkui_time_picker(handle_)));
}

/**
 * @brief Creates an empty navigation path with the result of the creation.
 * @return A non-owning reference to the new breadcrumb bar, or an empty reference carrying the
 *     error.
 */
inline tactik::breadcrumb_bar widget::breadcrumb_bar() const noexcept
{
    return tactik::breadcrumb_bar(child(tkui_breadcrumb_bar(handle_)));
}

/**
 * @brief Creates a container-specific pop-up menu outside the placement.
 * @return A non-owning reference to the new menu, or an empty reference carrying the error.
 */
inline tactik::menu widget::menu() const noexcept
{
    return tactik::menu(child(tkui_menu(handle_)));
}

/**
 * @brief Creates a menu bar in the container location.
 * @return A non-owning reference to the new menu bar, or an empty reference carrying the error.
 */
inline tactik::menu_bar widget::menu_bar() const noexcept
{
    return tactik::menu_bar(child(tkui_menu_bar(handle_)));
}

/**
 * @brief Returns the borrowed context menu.
 * @return A custom MenuFlyout or an empty reference when no assignment or error.
 */
inline tactik::menu widget::context_menu() const noexcept
{
    return tactik::menu(child(tkui_get_context_menu(handle_)));
}

/**
 * @brief Returns the borrowed menu of the button.
 * @return MenuFlyout is either an empty reference when there is no assignment or error.
 */
inline tactik::menu widget::button_menu() const noexcept
{
    return tactik::menu(child(tkui_button_get_menu(handle_)));
}

/**
 * @brief Creates a container-specific pop-up menu outside the placement.
 * @tparam Derived The specific type of the placement component.
 * @tparam Kind The permitted type of location.
 * @return A non-owning reference to the new menu, or an empty reference carrying the error.
 */
template <class Derived, tkui_widget_kind Kind>
inline tactik::menu detail::container_component<Derived, Kind>::menu() const noexcept
{
    return this->view_.menu();
}

/**
 * @brief Creates a menu bar in the container location.
 * @tparam Derived The specific type of the placement component.
 * @tparam Kind The permitted type of location.
 * @return A non-owning reference to the new menu bar, or an empty reference carrying the error.
 */
template <class Derived, tkui_widget_kind Kind>
inline tactik::menu_bar detail::container_component<Derived, Kind>::menu_bar() const noexcept
{
    return this->view_.menu_bar();
}

/**
 * @brief Creates a child crawler.
 * @param value Initial value; limited to the standard range of the item.
 * @return Slider pointer or nullptr on error.
 */
inline tactik::slider widget::slider(int value) const noexcept
{
    return tactik::slider(child(tkui_slider(handle_, value)));
}

/**
 * @brief Creates an empty child number field.
 * @return The pointer that is active until the window is deleted, or nullptr on error.
 */
inline tactik::number_box widget::number_box() const noexcept
{
    return tactik::number_box(child(tkui_create(handle_, TKUI_NUMBER_BOX, L"")));
}

/**
 * @brief Creates a child number field with a fractional value.
 * @param value The initial finite number or NaN for an empty array.
 * @return New component belonging to the window tree, or nullptr on error; reason available
 *     through tkui_app_last_status.
 */
inline tactik::number_box widget::number_box(double value) const noexcept
{
    return tactik::number_box(child(tkui_number_box(handle_, value)));
}

/**
 * @brief Creates a star rating with the result saved in a typed reference.
 * @param value The initial rating is greater than zero and no greater than max_rating; -1 leaves
 *     the rating empty.
 * @return New component belonging to the window tree, or nullptr on error; reason available
 *     through tkui_app_last_status.
 */
inline tactik::rating_control widget::rating_control(double value) const noexcept
{
    return tactik::rating_control(child(tkui_rating_control(handle_, value)));
}

/**
 * @brief Creates a child runtime.
 * @param value Initial value; limited to the standard range of the item.
 * @return A pointer to the run lane or nullptr on error.
 */
inline tactik::progress_bar widget::progress_bar(int value) const noexcept
{
    return tactik::progress_bar(child(tkui_progress_bar(handle_, value)));
}

/**
 * @brief Creates a child runtime indicator.
 * @param value Initial value; limited to the standard range of the item.
 * @return New component belonging to the window tree, or nullptr on error; reason available
 *     through tkui_app_last_status.
 */
inline tactik::progress_spinner widget::progress_spinner(int value) const noexcept
{
    return tactik::progress_spinner(child(tkui_progress_spinner(handle_, value)));
}

/**
 * @brief Creates a circular indicator of waiting for a task with an unknown volume.
 * @return New component belonging to the window tree, or nullptr on error; reason available
 *     through tkui_app_last_status.
 */
inline tactik::progress_spinner widget::spinner() const noexcept
{
    return tactik::progress_spinner(child(tkui_spinner(handle_)));
}

inline tactik::chart widget::chart(const char *description) const noexcept
{
    return tactik::chart(child(tkui_chart_utf8(handle_, description)));
}

/**
 * @brief Creates an image area with centered insertion and preserving the aspect ratio.
 * @return New component belonging to the window tree, or nullptr on error; reason available
 *     through tkui_app_last_status.
 */
inline tactik::picture_box widget::picture_box() const noexcept
{
    return tactik::picture_box(child(tkui_picture_box(handle_)));
}

/**
 * @brief Creates a separate GIF animation component with center insertion and preserving the aspect
 *     ratio.
 * @return New component belonging to the window tree, or nullptr on error; reason available
 *     through tkui_app_last_status.
 */
inline tactik::gif_animation widget::gif_animation() const noexcept
{
    return tactik::gif_animation(child(tkui_gif_animation(handle_)));
}

/**
 * @brief Creates an empty child element to separate other elements.
 * @return Pointer to empty element or nullptr on error.
 */
inline tactik::spacer widget::spacer() const noexcept
{
    return tactik::spacer(child(tkui_spacer(handle_)));
}

/**
 * @brief Creates a child area that places items from top to bottom.
 * @tparam Derived Concrete widget type returned by the fluent configuration methods.
 * @tparam Kind Expected widget kind. A mismatch produces an empty reference carrying an error.
 * @return A reference to the created scope with the result of the action.
 */
template <class Derived, tkui_widget_kind Kind>
inline tactik::column_layout detail::container_component<Derived, Kind>::column_layout()
    const noexcept
{
    return this->view_.column_layout();
}

/**
 * @brief Creates a child area that places items from left to right.
 * @tparam Derived Concrete widget type returned by the fluent configuration methods.
 * @tparam Kind Expected widget kind. A mismatch produces an empty reference carrying an error.
 * @return A reference to the created scope with the result of the action.
 */
template <class Derived, tkui_widget_kind Kind>
inline tactik::row_layout detail::container_component<Derived, Kind>::row_layout() const noexcept
{
    return this->view_.row_layout();
}

/**
 * @brief Creates a child grid with rows and columns by content.
 * @tparam Derived The specific type of parent container.
 * @tparam Kind The permitted type of parent container.
 * @param rows Number of rows 1..1024; product of rows and columns not more than 65536.
 * @param columns Number of columns 1..1024; product of rows and columns not more than 65536.
 * @return A non-owning reference to the grid, or an empty reference with the error available from
 *     status().
 */
template <class Derived, tkui_widget_kind Kind>
inline tactik::grid_layout detail::container_component<Derived, Kind>::grid_layout(
    int rows, int columns) const noexcept
{
    return this->view_.grid_layout(rows, columns);
}

/**
 * @brief Creates a form with a common width of captions and stretchable fields.
 * @tparam Derived The specific type of parent container.
 * @tparam Kind The permitted type of parent container.
 * @param rows Number of rows 1..1024; ownership of form remains with parent.
 * @return A non-owning reference to the form, or an empty reference with the error available from
 *     status().
 */
template <class Derived, tkui_widget_kind Kind>
inline tactik::form_layout detail::container_component<Derived, Kind>::form_layout(
    int rows) const noexcept
{
    return this->view_.form_layout(rows);
}

/**
 * @brief Creates a child vertical container with scroll along both axes.
 * @tparam Derived The specific container type that creates the child element.
 * @tparam Kind A valid container type; a type mismatch returns an empty error link.
 * @return A non-owning reference to the new container, or an empty reference with the error
 *     available from status().
 */
template <class Derived, tkui_widget_kind Kind>
inline tactik::scroll_view detail::container_component<Derived, Kind>::scroll_view() const noexcept
{
    return this->view_.scroll_view();
}

/**
 * @brief Creates a child container for two variable-separator areas.
 * @tparam Derived The specific type of parent container.
 * @tparam Kind The permitted type of parent container.
 * @param value TKUI_HORIZONTAL positions the areas from left to right, TKUI_VERTICAL from top to
 *     bottom.
 * @return A non-owning reference to the container, or an empty reference with the error available
 *     from status().
 */
template <class Derived, tkui_widget_kind Kind>
inline tactik::splitter detail::container_component<Derived, Kind>::splitter(
    tkui_orientation value) const noexcept
{
    return this->view_.splitter(value);
}

/**
 * @brief Creates a child text entry.
 * @tparam Derived Concrete widget type returned by the fluent configuration methods.
 * @tparam Kind Expected widget kind. A mismatch produces an empty reference carrying an error.
 * @param text NUL-terminated wchar_t text, copied by the widget. An empty string clears the
 *     caption.
 * @return A link to the result of the creation.
 */
template <class Derived, tkui_widget_kind Kind>
inline tactik::label detail::container_component<Derived, Kind>::label(
    const wchar_t *text) const noexcept
{
    return this->view_.label(text);
}

/**
 * @brief Creates a child rounded tag with a single line of text centered.
 * @tparam Derived Concrete widget type returned by the fluent configuration methods.
 * @tparam Kind Expected widget kind. A mismatch produces an empty reference carrying an error.
 * @param text NUL-terminated wchar_t text, copied by the widget. An empty string clears the
 *     caption.
 * @return A link to the result tag.
 */
template <class Derived, tkui_widget_kind Kind>
inline tactik::badge detail::container_component<Derived, Kind>::badge(
    const wchar_t *text) const noexcept
{
    return this->view_.badge(text);
}

/**
 * @brief Creates a child button.
 * @tparam Derived Concrete widget type returned by the fluent configuration methods.
 * @tparam Kind Expected widget kind. A mismatch produces an empty reference carrying an error.
 * @param text NUL-terminated wchar_t text, copied by the widget. An empty string clears the
 *     caption.
 * @return A link to the button with the result of the creation.
 */
template <class Derived, tkui_widget_kind Kind>
inline tactik::button detail::container_component<Derived, Kind>::button(
    const wchar_t *text) const noexcept
{
    return this->view_.button(text);
}

/**
 * @brief Creates a child flag with a caption that was originally removed.
 * @tparam Derived Concrete widget type returned by the fluent configuration methods.
 * @tparam Kind Expected widget kind. A mismatch produces an empty reference carrying an error.
 * @param text NUL-terminated wchar_t text, copied by the widget. An empty string clears the
 *     caption.
 * @return Link to the checkbox with the result of creation.
 */
template <class Derived, tkui_widget_kind Kind>
inline tactik::checkbox detail::container_component<Derived, Kind>::checkbox(
    const wchar_t *text) const noexcept
{
    return this->view_.checkbox(text);
}

/**
 * @brief Creates a disabled switch for immediately applied settings.
 * @tparam Derived Concrete widget type returned by the fluent configuration methods.
 * @tparam Kind Expected widget kind. A mismatch produces an empty reference carrying an error.
 * @param header The copyable wchar_t header with a terminating NUL.
 * @return A non-owning reference to the new child, or an empty reference with the error available
 *     from
 *     status().
 */
template <class Derived, tkui_widget_kind Kind>
inline tactik::toggle_switch detail::container_component<Derived, Kind>::toggle_switch(
    const wchar_t *header) const noexcept
{
    return this->view_.toggle_switch(header);
}

/**
 * @brief Creates an initially unselected child radio button with a caption.
 * @tparam Derived Concrete widget type returned by the fluent configuration methods.
 * @tparam Kind Expected widget kind. A mismatch produces an empty reference carrying an error.
 * @param text NUL-terminated wchar_t text, copied by the widget. An empty string clears the
 *     caption.
 * @return A link to the radio button with the result of the creation.
 */
template <class Derived, tkui_widget_kind Kind>
inline tactik::radio_button detail::container_component<Derived, Kind>::radio_button(
    const wchar_t *text) const noexcept
{
    return this->view_.radio_button(text);
}

/**
 * @brief Creates a child single-line text field.
 * @tparam Derived Concrete widget type returned by the fluent configuration methods.
 * @tparam Kind Expected widget kind. A mismatch produces an empty reference carrying an error.
 * @param text NUL-terminated wchar_t text, copied by the widget. An empty string clears the
 *     caption.
 * @return A link to the input field with the result of the creation.
 */
template <class Derived, tkui_widget_kind Kind>
inline tactik::edit_line detail::container_component<Derived, Kind>::edit_line(
    const wchar_t *text) const noexcept
{
    return this->view_.edit_line(text);
}

/**
 * @brief Creates a child drop-down list without editing the text.
 * @tparam Derived Concrete widget type returned by the fluent configuration methods.
 * @tparam Kind Expected widget kind. A mismatch produces an empty reference carrying an error.
 * @return A non-owning reference to the new child, or an empty reference with the error available
 *     from
 *     status().
 */
template <class Derived, tkui_widget_kind Kind>
inline tactik::combo_box detail::container_component<Derived, Kind>::combo_box() const noexcept
{
    return this->view_.combo_box();
}

/**
 * @brief Creates a single-choice child list of strings.
 * @tparam Derived Concrete widget type returned by the fluent configuration methods.
 * @tparam Kind Expected widget kind. A mismatch produces an empty reference carrying an error.
 * @return A non-owning reference to the new child, or an empty reference with the error available
 *     from
 *     status().
 */
template <class Derived, tkui_widget_kind Kind>
inline tactik::list_view detail::container_component<Derived, Kind>::list_view() const noexcept
{
    return this->view_.list_view();
}

/**
 * @brief Creates a permanently visible list of items in the current placement area.
 * @tparam Derived Concrete widget type returned by the fluent configuration methods.
 * @tparam Kind Expected widget kind. A mismatch produces an empty reference carrying an error.
 * @return A non-owning reference to the new child, or an empty reference with the error available
 *     from
 *     status().
 */
template <class Derived, tkui_widget_kind Kind>
inline tactik::list_box detail::container_component<Derived, Kind>::list_box() const noexcept
{
    return this->view_.list_box();
}

/**
 * @brief Creates a child tree with stable node identifiers.
 * @tparam Derived Concrete widget type returned by the fluent configuration methods.
 * @tparam Kind Expected widget kind. A mismatch produces an empty reference carrying an error.
 * @return A non-owning reference to the new child, or an empty reference with the error available
 *     from
 *     status().
 */
template <class Derived, tkui_widget_kind Kind>
inline tactik::tree_view detail::container_component<Derived, Kind>::tree_view() const noexcept
{
    return this->view_.tree_view();
}

/**
 * @brief Creates a child calendar via a universal link of the placement area.
 * @tparam Derived Concrete widget type returned by the fluent configuration methods.
 * @tparam Kind Expected widget kind. A mismatch produces an empty reference carrying an error.
 * @return A non-owning reference to the new child, or an empty reference with the error available
 *     from
 *     status().
 */
template <class Derived, tkui_widget_kind Kind>
inline tactik::calendar detail::container_component<Derived, Kind>::calendar() const noexcept
{
    return this->view_.calendar();
}

/**
 * @brief Creates an empty child date picker with a calendar.
 * @return A non-owning reference to the new child, or an empty reference with the error available
 *     from
 *     status().
 */
template <class Derived, tkui_widget_kind Kind>
inline tactik::calendar_date_picker detail::container_component<Derived,
                                                                Kind>::calendar_date_picker()
    const noexcept
{
    return this->view_.calendar_date_picker();
}

/**
 * @brief Creates an empty child date picker compound field.
 * @return A non-owning reference to the new child, or an empty reference with the error available
 *     from
 *     status().
 */
template <class Derived, tkui_widget_kind Kind>
inline tactik::date_picker detail::container_component<Derived, Kind>::date_picker() const noexcept
{
    return this->view_.date_picker();
}

/**
 * @brief Creates an empty child time pick field.
 * @return A non-owning reference to the new child, or an empty reference with the error available
 *     from
 *     status().
 */
template <class Derived, tkui_widget_kind Kind>
inline tactik::time_picker detail::container_component<Derived, Kind>::time_picker() const noexcept
{
    return this->view_.time_picker();
}

/**
 * @brief Creates an empty child navigation path.
 * @tparam Derived The specific type of the placement component.
 * @tparam Kind The permitted type of location.
 * @return A non-owning reference to the new breadcrumb bar, or an empty reference carrying the
 *     error.
 */
template <class Derived, tkui_widget_kind Kind>
inline tactik::breadcrumb_bar detail::container_component<Derived, Kind>::breadcrumb_bar()
    const noexcept
{
    return this->view_.breadcrumb_bar();
}

/**
 * @brief Creates a child crawler.
 * @tparam Derived Concrete widget type returned by the fluent configuration methods.
 * @tparam Kind Expected widget kind. A mismatch produces an empty reference carrying an error.
 * @param value Initial value; limited to the standard range of the item.
 * @return Link to the slider with the result of the creation.
 */
template <class Derived, tkui_widget_kind Kind>
inline tactik::slider detail::container_component<Derived, Kind>::slider(int value) const noexcept
{
    return this->view_.slider(value);
}

/**
 * @brief Creates an empty child number field.
 * @tparam Derived Concrete widget type returned by the fluent configuration methods.
 * @tparam Kind Expected widget kind. A mismatch produces an empty reference carrying an error.
 * @return A non-owning reference to the new child, or an empty reference with the error available
 *     from
 *     status().
 */
template <class Derived, tkui_widget_kind Kind>
inline tactik::number_box detail::container_component<Derived, Kind>::number_box() const noexcept
{
    return this->view_.number_box();
}

/**
 * @brief Creates a child number field with a fractional value.
 * @tparam Derived Concrete widget type returned by the fluent configuration methods.
 * @tparam Kind Expected widget kind. A mismatch produces an empty reference carrying an error.
 * @param value The initial finite number or NaN for an empty array.
 * @return A non-owning reference to the new child, or an empty reference with the error available
 *     from
 *     status().
 */
template <class Derived, tkui_widget_kind Kind>
inline tactik::number_box detail::container_component<Derived, Kind>::number_box(
    double value) const noexcept
{
    return this->view_.number_box(value);
}

/**
 * @brief Creates a child star rating.
 * @tparam Derived Concrete widget type returned by the fluent configuration methods.
 * @tparam Kind Expected widget kind. A mismatch produces an empty reference carrying an error.
 * @param value The initial rating is greater than zero and no greater than max_rating; -1 leaves
 *     the rating empty.
 * @return A non-owning reference to the new child, or an empty reference with the error available
 *     from
 *     status().
 */
template <class Derived, tkui_widget_kind Kind>
inline tactik::rating_control detail::container_component<Derived, Kind>::rating_control(
    double value) const noexcept
{
    return this->view_.rating_control(value);
}

/**
 * @brief Creates a child runtime.
 * @tparam Derived Concrete widget type returned by the fluent configuration methods.
 * @tparam Kind Expected widget kind. A mismatch produces an empty reference carrying an error.
 * @param value Initial value; limited to the standard range of the item.
 * @return Link to the result bar.
 */
template <class Derived, tkui_widget_kind Kind>
inline tactik::progress_bar detail::container_component<Derived, Kind>::progress_bar(
    int value) const noexcept
{
    return this->view_.progress_bar(value);
}

/**
 * @brief Creates a child runtime indicator.
 * @tparam Derived Concrete widget type returned by the fluent configuration methods.
 * @tparam Kind Expected widget kind. A mismatch produces an empty reference carrying an error.
 * @param value Initial value; limited to the standard range of the item.
 * @return A non-owning reference to the new child, or an empty reference with the error available
 *     from
 *     status().
 */
template <class Derived, tkui_widget_kind Kind>
inline tactik::progress_spinner detail::container_component<Derived, Kind>::progress_spinner(
    int value) const noexcept
{
    return this->view_.progress_spinner(value);
}

/**
 * @brief Creates a circular indicator of waiting for a task with an unknown volume.
 * @tparam Derived Concrete widget type returned by the fluent configuration methods.
 * @tparam Kind Expected widget kind. A mismatch produces an empty reference carrying an error.
 * @return A non-owning reference to the new child, or an empty reference with the error available
 *     from
 *     status().
 */
template <class Derived, tkui_widget_kind Kind>
inline tactik::progress_spinner detail::container_component<Derived, Kind>::spinner() const noexcept
{
    return this->view_.spinner();
}

template <class Derived, tkui_widget_kind Kind>
inline tactik::chart detail::container_component<Derived, Kind>::chart(
    const char *description) const noexcept
{
    return this->view_.chart(description);
}

/**
 * @brief Creates an image area with centered insertion and preserving the aspect ratio.
 * @tparam Derived Concrete widget type returned by the fluent configuration methods.
 * @tparam Kind Expected widget kind. A mismatch produces an empty reference carrying an error.
 * @return A non-owning reference to the new child, or an empty reference with the error available
 *     from
 *     status().
 */
template <class Derived, tkui_widget_kind Kind>
inline tactik::picture_box detail::container_component<Derived, Kind>::picture_box() const noexcept
{
    return this->view_.picture_box();
}

/**
 * @brief Creates a separate GIF animation component with center insertion and preserving the aspect
 *     ratio.
 * @tparam Derived Concrete widget type returned by the fluent configuration methods.
 * @tparam Kind Expected widget kind. A mismatch produces an empty reference carrying an error.
 * @return A non-owning reference to the new child, or an empty reference with the error available
 *     from
 *     status().
 */
template <class Derived, tkui_widget_kind Kind>
inline tactik::gif_animation detail::container_component<Derived, Kind>::gif_animation()
    const noexcept
{
    return this->view_.gif_animation();
}

/**
 * @brief Creates an empty child element to separate other elements.
 * @tparam Derived Concrete widget type returned by the fluent configuration methods.
 * @tparam Kind Expected widget kind. A mismatch produces an empty reference carrying an error.
 * @return A reference to the created item with the result of the action.
 */
template <class Derived, tkui_widget_kind Kind>
inline tactik::spacer detail::container_component<Derived, Kind>::spacer() const noexcept
{
    return this->view_.spacer();
}

/**
 * @brief Creates a child tab area.
 * @return New component belonging to the window tree, or nullptr on error; reason available
 *     through tkui_app_last_status.
 */
inline tactik::tab_view widget::tab_view() const noexcept
{
    return tactik::tab_view(child(tkui_tab_view(handle_)));
}

/**
 * @brief Adds a tab and returns its content container.
 * @param header The copyable wchar_t header with a terminating NUL.
 * @return New tab owned by view or nullptr when creation fails.
 */
inline tactik::tab_view_item widget::add_tab(const wchar_t *header) const noexcept
{
    return tactik::tab_view_item(child(tkui_tab_view_add_item(handle_, header)));
}

/** @copydoc widget::add_tab_utf8 */
inline tactik::tab_view_item widget::add_tab_utf8(const char *header) const noexcept
{
    return tactik::tab_view_item(child(tkui_tab_view_add_item_utf8(handle_, header)));
}

/**
 * @brief Returns a tab by its current index.
 * @param index Tab index from zero.
 * @return Borrowed tab by index or nullptr on error.
 */
inline tactik::tab_view_item widget::tab_item(int index) const noexcept
{
    return tactik::tab_view_item(child(tkui_tab_view_get_item(handle_, index)));
}

/**
 * @brief Creates a child tab area.
 * @tparam Derived Concrete widget type returned by the fluent configuration methods.
 * @tparam Kind Expected widget kind. A mismatch produces an empty reference carrying an error.
 * @return A non-owning reference to the new child, or an empty reference with the error available
 *     from
 *     status().
 */
template <class Derived, tkui_widget_kind Kind>
inline tactik::tab_view detail::container_component<Derived, Kind>::tab_view() const noexcept
{
    return this->view_.tab_view();
}

} /* The tactik namespace. */
#endif
