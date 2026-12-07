/** @file tkui_utf8.hpp @brief C++14 UTF-8 helpers and owning result types. */
#ifndef TACTIK_TKUI_UTF8_HPP
#define TACTIK_TKUI_UTF8_HPP
#include "tui.hpp"
#include "tkui_utf8.h"
#include "tkui_utf8_types.h"

namespace tactik
{
/** @brief The explicit namespace eliminates the ambiguity of the previous wchar_t overloads. */
namespace utf8
{
using event = tkui_event_utf8;
using theme = tkui_theme_utf8;
using style = tkui_style_utf8;
using menu_item = tkui_menu_item_utf8;
using slider_tick = tkui_slider_tick_utf8;
using breadcrumb_item = tkui_breadcrumb_item_utf8;
using list_source = tkui_list_view_data_source_utf8;
using list_edit_writer = tkui_list_view_write_text_fn_utf8;
using file_dialog_filter = tkui_file_dialog_filter_utf8;
using content_dialog_options = tkui_content_dialog_options_utf8;
using file_dialog_options = tkui_file_dialog_options_utf8;
using font_dialog_options = tkui_font_dialog_options_utf8;

/**
 * @brief Checks the string for strict UTF-8 encoding without allocating memory.
 * @param text A borrowed string with a zero at the end or nullptr.
 * @return true for a valid string, including empty, otherwise false.
 */
inline bool valid(const char *text) noexcept
{
    return tkui_utf8_validate(text) != 0;
}

/**
 * @brief Compares UTF-8 strings to Unicode simple fold regardless of the current locale.
 * @param left First borrowed string with zero, nullptr not allowed.
 * @param right Second borrowed string with zero, nullptr not allowed.
 * @param order Default order -1, 0 or 1; retains value on error.
 * @return true if valid strings are compared, otherwise false.
 */
inline bool compare_folded(const char *left, const char *right, int &order) noexcept
{
    return tkui_utf8_compare_folded(left, right, &order) != 0;
}

/**
 * @brief Converts UTF-8 to platform-specific wchar_t, including full-string verification.
 * @param text Borrowing strict UTF-8 string with zero, nullptr not allowed.
 * @param buffer Non-intersecting output or nullptr for size request.
 * @param capacity Available capacity in wchar_t elements with zero, ignored with nullptr.
 * @return Required capacity with zero or 0 on error. The small buffer remains unchanged.
 */
inline size_t to_wide(const char *text, wchar_t *buffer, size_t capacity) noexcept
{
    return tkui_utf8_to_wide(text, buffer, capacity);
}

/**
 * @brief Owns the result of the C API without STL and automatically releases its strings.
 * @tparam Value The null structure of the C API result.
 * @tparam Clear A cleanup function that allows a null structure and recall.
 */
template <class Value, void (*Clear)(Value *)>
class owned_result
{
    Value value_;

public:
    /**
     * @brief Creates an empty result for the first C API call.
     * @return Does not return anything; does not allocate memory.
     */
    owned_result() noexcept
        : value_{}
    {
    }

    /**
     * @brief Releases the result strings.
     * @return Does not return anything; does not remove borrowed components and data.
     */
    ~owned_result() noexcept
    {
        Clear(&value_);
    }

    /**
     * @brief Forbids implicit duplicate of the sole owner.
     * @param other Original owner; operation unavailable.
     * @return Returns nothing; constructor removed.
     */
    owned_result(const owned_result &other) = delete;

    /**
     * @brief Forbids superficial copying of owner pointers.
     * @param other Original owner; operation unavailable.
     * @return Operation not available.
     */
    owned_result &operator=(const owned_result &other) = delete;

    /**
     * @brief Transfers ownership and reset the original result.
     * @param other Ownership changing; empty after transfer.
     * @return Does not return anything; does not allocate memory.
     */
    owned_result(owned_result &&other) noexcept
        : value_(other.value_)
    {
        other.value_ = Value{};
    }

    /**
     * @brief Replaces the result by moving, freeing up the previous rows.
     * @param other Transferable owner; transfer to oneself allowed.
     * @return A link to the current owner.
     */
    owned_result &operator=(owned_result &&other) noexcept
    {
        if (this != &other)
        {
            Clear(&value_);
            value_ = other.value_;
            other.value_ = Value{};
        }
        return *this;
    }

    /**
     * @brief Provides a framework for atomic filling with C API functions.
     * @return Borrowed non-zero pointer; ownership is not transferred.
     */
    Value *get() noexcept
    {
        return &value_;
    }

    /**
     * @brief Provides a filled-in result for reading.
     * @return The borrowed non-null pointer before the owner is changed or removed.
     */
    const Value *get() const noexcept
    {
        return &value_;
    }

    /**
     * @brief Releases the current result and makes it empty.
     * @return Returns nothing; re-cleaning is allowed.
     */
    void clear() noexcept
    {
        Clear(&value_);
    }
};

using menu_snapshot =
    owned_result<tkui_menu_item_snapshot_utf8, tkui_menu_item_snapshot_clear_utf8>;
using event_snapshot = owned_result<tkui_event_snapshot_utf8, tkui_event_snapshot_clear_utf8>;
using file_selection = owned_result<tkui_file_selection_utf8, tkui_file_selection_clear_utf8>;

/**
 * @brief Creates a light theme with UTF-8 font name.
 * @return Independent palette and sizes of components in DIP.
 */
inline theme light_theme() noexcept
{
    theme value{};
    tkui_theme_light_utf8(&value);
    return value;
}

/**
 * @brief Creates a dark theme with UTF-8 font name.
 * @return Independent palette and sizes of components in DIP.
 */
inline theme dark_theme() noexcept
{
    theme value{};
    tkui_theme_dark_utf8(&value);
    return value;
}

/**
 * @brief Creates a system theme with UTF-8 font name.
 * @return Independent palette and sizes of components in DIP.
 */
inline theme system_theme() noexcept
{
    theme value{};
    tkui_theme_system_utf8(&value);
    return value;
}

/**
 * @brief Creates a high contrast theme with UTF-8 font name.
 * @return Independent palette and sizes of components in DIP.
 */
inline theme high_contrast_theme() noexcept
{
    theme value{};
    tkui_theme_high_contrast_utf8(&value);
    return value;
}

/**
 * @brief Creates a UTF-8 theme from a preset.
 * @param value Requires exit; error retains previous contents.
 * @param preset Permitted preset.
 * @param mode Light, dark or system mode.
 * @return TKUI_OK or argument error.
 */
inline tactik::status theme_from_preset(theme &value,
                                        tactik::theme_preset preset,
                                        tactik::theme_mode mode = theme_modes::system) noexcept
{
    return tkui_theme_from_preset_utf8(&value, preset, mode);
}

/**
 * @brief Apply a theme with UTF-8 font name without changing the old layout on error.
 * @param app A required application of the current UI thread.
 * @param value Required copyable subject; name not longer than 63 UTF-16 units.
 * @return TKUI_OK either argument, thread, or memory error.
 */
inline tactik::status set_theme(tactik::application &app, const theme &value) noexcept
{
    return tkui_app_set_theme_utf8(app.get(), &value);
}

/**
 * @brief Returns an independent copy of the assigned UTF-8 theme.
 * @param app Borrowed application of the current UI thread.
 * @return Copy of the theme; with incorrect classic wchar_t, the structure is null and the app
 *     fails.
 */
inline theme get_theme(const tactik::application &app) noexcept
{
    return tkui_app_theme_utf8(app.get());
}

/**
 * @brief Reads the UTF-8 palette name.
 * @param preset The permissible theme preset.
 * @return A library string or nullptr if the preset is unknown.
 */
inline const char *preset_name(tactik::theme_preset preset) noexcept
{
    return tkui_theme_preset_name_utf8(preset);
}

/**
 * @brief Returns a custom UTF-8 style with an independent value.
 * @param widget Component or NULL for a null style.
 * @return Copy of style; if access or encoding errors, the structure and application status are
 *     null.
 */
inline style get_style(tactik::widget widget) noexcept
{
    return tkui_get_style_utf8(widget.get());
}

/**
 * @brief Creates an accessible command with empty UTF-8 captions.
 * @return Initial description; no memory allocated.
 */
inline menu_item make_menu_item() noexcept
{
    return tkui_menu_item_default_utf8();
}

/**
 * @brief Copy the UTF-8 caption of the menu item with atomic saving on error.
 * @param menu A mandatory menu of the current UI thread.
 * @param parent_item_id The parent ID or -1 for the root item.
 * @param item Description required; strings are copied, data is borrowed.
 * @return New item ID or -1 on error.
 */
inline int add_item(tactik::widget menu, int parent_item_id, const menu_item &item) noexcept
{
    return tkui_menu_add_item_utf8(menu.get(), parent_item_id, &item);
}

/**
 * @brief Copy the UTF-8 caption of the menu item with atomic saving on error.
 * @param menu A mandatory menu of the current UI thread.
 * @param item_id The ID of an existing item.
 * @param item Description required; strings are copied, data is borrowed.
 * @return TKUI_OK or error saving the previous item.
 */
inline tactik::status set_item(tactik::widget menu, int item_id, const menu_item &item) noexcept
{
    return tkui_menu_set_item_utf8(menu.get(), item_id, &item);
}

/**
 * @brief Gets an independent UTF-8 snapshot of the menu item.
 * @param menu Required UI thread menu; ownership is retained.
 * @param item_id The persistent ID of an existing item.
 * @param snapshot Requires a zero or previous snapshot; error preserves it.
 * @return TKUI_OK or error; the snapshot owner releases strings automatically.
 */
inline tactik::status get_item(tactik::widget menu, int item_id, menu_snapshot &snapshot) noexcept
{
    return tkui_menu_get_item_utf8(menu.get(), item_id, snapshot.get());
}

/**
 * @brief Atomically replaces an array of elements with UTF-8 captions.
 * @param widget A required component of the appropriate type of current UI thread.
 * @param items Borrowed array; NULL allowed if count == 0.
 * @param count A non-negative number of elements; the rest of the constraints of the source
 *     function are preserved.
 * @return TKUI_OK or error; if error, the previous items are not changed.
 */
inline tactik::status set_ticks(tactik::slider widget, const slider_tick *items, int count) noexcept
{
    return tkui_slider_set_ticks_utf8(widget.get(), items, count);
}

/**
 * @brief Atomically replaces an array of elements with UTF-8 captions.
 * @param widget A required component of the appropriate type of current UI thread.
 * @param items Borrowed array; NULL allowed if count == 0.
 * @param count A non-negative number of elements; the rest of the constraints of the source
 *     function are preserved.
 * @return TKUI_OK or error; if error, the previous items are not changed.
 */
inline tactik::status set_items(tactik::breadcrumb_bar widget,
                                const breadcrumb_item *items,
                                int count) noexcept
{
    return tkui_breadcrumb_bar_set_items_utf8(widget.get(), items, count);
}

/**
 * @brief Shows the topic dialog with UTF-8 captions.
 * @param app A required UI thread application.
 * @param owner Borrowing window of the same application or NULL.
 * @param options Required settings; strings are borrowed before return, content/close are required.
 * @return The selected action is either NONE when closing or error; cause in the app.
 */
inline tactik::content_dialog_result content_dialog(tactik::application &app,
                                                    const content_dialog_options &options,
                                                    const tactik::window *owner = nullptr) noexcept
{
    return tkui_content_dialog_show_utf8(app.get(), owner ? owner->get() : nullptr, &options);
}

/**
 * @brief Displays the font selection with the UTF-8 family name.
 * @param app A required UI thread application.
 * @param owner Borrowing owner of the same application or NULL.
 * @param options Required input/output; cancel and error save all fields.
 * @return OK when selected, CANCEL when canceled, NONE when error with app status.
 */
inline tactik::dialog_result font_dialog(tactik::application &app,
                                         font_dialog_options &options,
                                         const tactik::window *owner = nullptr) noexcept
{
    return tkui_font_dialog_show_utf8(app.get(), owner ? owner->get() : nullptr, &options);
}

/**
 * @brief Selects paths and returns independent UTF-8 strings.
 * @note The limitations of the experimental SDL backend are the same as tkui_file_dialog_show:
 *     unsupported settings return UNSUPPORTED; waiting serves frames and new events from other
 *     windows. Owner input is excluded; other events, previous queue and QUIT are postponed
 *     until the SDK responds. Nested system dialogs are disabled. Closing the owner returns
 *     CANCEL, runner error returns NONE with selection saved; the system UI's modality and
 *     layout is determined by SDL desktop.
 * @param app A required UI thread application.
 * @param owner Borrowing owner of the same application or NULL.
 * @param options Required settings; lines are borrowed before returning.
 * @param selection Mandatory zero or previous result; undo/error preserves it.
 * @return OK on selection, CANCEL on cancellation, NONE on error; paths are released by the
 *     selection owner.
 */
inline tactik::dialog_result file_dialog(tactik::application &app,
                                         const file_dialog_options &options,
                                         file_selection &selection,
                                         const tactik::window *owner = nullptr) noexcept
{
    return tkui_file_dialog_show_utf8(
        app.get(), owner ? owner->get() : nullptr, &options, selection.get());
}

/**
 * @brief Copy the wchar_t event strings and the entire migration package to an independent UTF-8
 *     snapshot.
 * @param value Required event; strings live until return, UTF-16 at sizeof(wchar_t)=2, Unicode
 *     scalars at sizeof(wchar_t)=4; NULL text is saved.
 * @param snapshot Requires a zero or previous snapshot; error preserves it.
 * @return TKUI_OK or encoding/memory error; source/data remains borrowed. All Unicode is
 *     checked before highlighting; functionality available in independent kernel.
 */
inline tactik::status copy_event(const tactik::event &value, event_snapshot &snapshot) noexcept
{
    return tkui_event_snapshot_copy_utf8(value.get(), snapshot.get());
}

/**
 * @brief Saves the UTF-8 event after completion of the callback with an independent copy of all
 *     strings.
 * @param value Required borrowed event; strings are checked as strict UTF-8.
 * @param snapshot Zero or previous snapshot; error saves previous data.
 * @return TKUI_OK or argument/memory error; source/data remains borrowed. All Unicode is
 *     checked before selections; value can point to snapshot->event.
 */
inline tactik::status copy_event(const event &value, event_snapshot &snapshot) noexcept
{
    return tkui_event_snapshot_clone_utf8(&value, snapshot.get());
}

/**
 * @brief Connects UTF-8 model with automatic controlled converter.
 * @param widget Required ListView UI thread; nested model call is prohibited.
 * @param source Description to be copied; NULL disables the source. context/data remains with the
 *     application.
 * @return TKUI_OK or error; failure to connect preserves the previous model.
 * @note The converter is released when any API replaces it and the list is deleted; the callback
 *     does not delete the application.
 */
inline tactik::status set_data_source(tactik::list_view widget, const list_source *source) noexcept
{
    return tkui_list_view_set_data_source_utf8(widget.get(), source);
}

/**
 * @brief Assigns the UTF-8 entry handler for external cells.
 * @param widget Required ListView UI thread.
 * @param writer Callback or NULL to disable; nested substitution is not allowed.
 * @param context Borrowing data before shutdown; with writer == NULL also NULL.
 * @return TKUI_OK or error; internal adapter is released automatically.
 */
inline tactik::status set_edit_writer(tactik::list_view widget,
                                      list_edit_writer writer,
                                      void *context = nullptr) noexcept
{
    return tkui_list_view_set_edit_writer_utf8(widget.get(), writer, context);
}

/**
 * @brief Displays a system message with UTF-8 header and text.
 * @param app Borrowed application of the current UI thread.
 * @param title Required UTF-8 string with zero before return.
 * @param text Required UTF-8 message with zero before return.
 * @param buttons Set of system message buttons.
 * @param icon System icon or TKUI_MESSAGE_ICON_NONE.
 * @param default_button The default button index is zero.
 * @param owner A borrowed window of the same application or a nullptr for display without owner.
 * @return The selected button or NONE when there is an error with the application status.
 */
inline tactik::dialog_result message_box(tactik::application &app,
                                         const char *title,
                                         const char *text,
                                         tactik::message_box_buttons buttons = TKUI_MESSAGE_OK,
                                         tactik::message_box_icon icon = TKUI_MESSAGE_ICON_NONE,
                                         int default_button = 0,
                                         const tactik::window *owner = nullptr) noexcept
{
    return tkui_message_box_utf8(
        app.get(), owner ? owner->get() : nullptr, title, text, buttons, icon, default_button);
}

/**
 * @brief Creates a button with an UTF-8 caption in an existing C++ container.
 * @param parent Borrowed UI thread container.
 * @param text The UTF-8 string to be copied with zero; NULL is not allowed.
 * @return Borrowed reference to child component or empty reference in case of error.
 */
inline tactik::widget button(tactik::widget parent, const char *text) noexcept
{
    return parent.create_utf8(TKUI_BUTTON, text);
}

/**
 * @brief Creates a record with UTF-8 content.
 * @param parent Borrowed UI thread container.
 * @param text The UTF-8 string to be copied with zero; NULL is not allowed.
 * @return Borrowed reference to child component or empty reference in case of error.
 */
inline tactik::widget label(tactik::widget parent, const char *text) noexcept
{
    return parent.create_utf8(TKUI_LABEL, text);
}

/**
 * @brief Creates a single-line field with UTF-8 contents.
 * @param parent Borrowed UI thread container.
 * @param text The UTF-8 string to be copied with zero; NULL is not allowed.
 * @return Borrowed reference to child component or empty reference in case of error.
 */
inline tactik::widget edit_line(tactik::widget parent, const char *text) noexcept
{
    return parent.create_utf8(TKUI_EDIT_LINE, text);
}

/**
 * @brief Creates a multiline code editor in the parent tree.
 * @param parent Borrowed UI thread container.
 * @param text Source UTF-8 string with zero, copied.
 * @return A typed, non-owning reference, or an empty reference on error.
 */
inline tactik::code_editor code_editor(tactik::widget parent, const char *text) noexcept
{
    return parent.create_utf8<tactik::code_editor>(text);
}

/**
 * @brief Replaces the text of the existing component with UTF-8 string.
 * @param widget Borrowed reference to the UI thread component.
 * @param text The UTF-8 string to be copied with zero; NULL handles the component contract.
 * @return TKUI_OK or error; incorrect UTF-8 does not change the previous text.
 */
inline tkui_status set_text(tactik::widget widget, const char *text) noexcept
{
    return tkui_set_text_utf8(widget.get(), text);
}

/**
 * @brief Reads text without truncation and without dependency on std::string.
 * @param widget Borrowed reference to the UI thread component.
 * @param buffer The output array of bytes or NULL for the size request.
 * @param capacity The array capacity in bytes with zero; if NULL the buffer is ignored.
 * @return The number of bytes required with zero; 0 on error. The small buffer is not changed.
 */
inline size_t get_text(tactik::widget widget, char *buffer, size_t capacity) noexcept
{
    return tkui_get_text_utf8(widget.get(), buffer, capacity);
}

/**
 * @brief Designates the C++ style of the component with UTF-8 font name.
 * @param widget Borrowed reference to the UI thread component.
 * @param value The style to be copied; the font name is checked with override_mask set.
 * @return TKUI_OK or error; if error, the old style is retained.
 */
inline tkui_status set_style(tactik::widget widget, const style &value) noexcept
{
    return tkui_set_style_utf8(widget.get(), &value);
}

/**
 * @brief Copy the icon text; an empty string hides the icon. NULL is not allowed.
 * @param item TKUI_TAB_VIEW_ITEM tab of current thread; NULL is not allowed.
 * @param icon_text The text of the icon to be copied in UTF-8; an empty string hides the icon, NULL
 *     is not allowed.
 * @return TKUI_OK on success, or an error code.
 */
inline tactik::status set_icon_text(tactik::tab_view_item item, const char *icon_text) noexcept
{
    return tkui_tab_view_item_set_icon_text_utf8(item.get(), icon_text);
}

/**
 * @brief Copies the entire icon; the result includes a terminating NUL.
 * @param item TKUI_TAB_VIEW_ITEM tab of current thread; NULL is not allowed.
 * @param buffer Caller-owned UTF-8 output buffer, or NULL to query the required size.
 * @param capacity Buffer capacity in bytes, including the terminating NUL. Ignored when buffer is
 *     NULL.
 * @return Required size in bytes, including the terminating NUL, or 0 on error. An undersized
 *     buffer is left unchanged.
  * @note Leaves buffer unchanged if its capacity is insufficient.
 */
inline size_t get_icon_text(tactik::tab_view_item item, char *buffer, size_t capacity) noexcept
{
    return tkui_tab_view_item_get_icon_text_utf8(item.get(), buffer, capacity);
}

/**
 * @brief Reads the selected text entirely, leaving the insufficient buffer unchanged.
 * @param widget Selectable TKUI_LABEL of the current thread; NULL is not allowed.
 * @param buffer Caller-owned UTF-8 output buffer, or NULL to query the required size.
 * @param capacity Buffer capacity in bytes, including the terminating NUL. Ignored when buffer is
 *     NULL.
 * @return Required size in bytes, including the terminating NUL, or 0 on error. An undersized
 *     buffer is left unchanged.
 */
inline size_t get_selected_text(tactik::label widget, char *buffer, size_t capacity) noexcept
{
    return tkui_label_get_selected_text_utf8(widget.get(), buffer, capacity);
}

/**
 * @brief Loads the first frame of a BMP, PNG, JPEG or GIF file with an UTF-8 path.
 * @param widget The TKUI_PICTURE_BOX image area of the current thread; NULL is considered an error.
 * @param path The path to the file in UTF-8 with a terminating NUL; borrowed before return,
 *     NULL is not allowed.
 * @return TKUI_OK on success, or an error code.
 * @note Format is determined by the content via stb_image; GIF is not animated. ICO, TIFF and
 * HD Photo return TKUI_ERROR_UNSUPPORTED without replacing the previous image. The file is
 * closed before returning. In case of error, the previous image is preserved. The decoded image
 * limit is 16,777,216 pixels (64 MiB). File errors return TKUI_ERROR_IO, format errors
 * TKUI_ERROR_FORMAT, memory errors TKUI_ERROR_MEMORY.
 */
inline tactik::status load_file(tactik::picture_box widget, const char *path) noexcept
{
    return tkui_picture_box_load_file_utf8(widget.get(), path);
}

/**
 * @brief Loads a GIF from a file and automatically starts a multiframe image. The path to the
 * file is passed in UTF-8.
 * @param widget The GIF animation component TKUI_GIF_ANIMATION of the current thread; NULL is
 *     considered an error.
 * @param path The path to the file in UTF-8 with a terminating NUL; borrowed before return,
 *     NULL is not allowed.
 * @return TKUI_OK on success, or an error code.
 * @note Uses the common stb_image decoder, takes into account transparency, frame positions,
 * previous frame deletion and number of replays. File is closed before return; COM is not used.
 * Frames are pre-decoded: up to 4096 frames, up to 64 MiB together with temporary memory areas.
 * Delays less than 20 ms are replaced by 100 ms. GIF without replay extension plays once. In
 * case of error the previous animation and its state are retained. Other formats are not
 * accepted.
 */
inline tactik::status load_file(tactik::gif_animation widget, const char *path) noexcept
{
    return tkui_gif_animation_load_file_utf8(widget.get(), path);
}

/**
 * @brief Synchronously loads the first frame of the image; the previous one is saved in case of
 *     error.
 * @param widget Any button of the current thread; NULL is not allowed, button owns pixels.
 * @param path A non-empty UTF-8 path; the file is closed before return.
 * @return TKUI_OK or argument, thread, memory, file, or format error.
 */
inline tactik::status load_button_image(tactik::widget widget, const char *path) noexcept
{
    return tkui_button_load_file_utf8(widget.get(), path);
}

/**
 * @brief Adds a DropDownButton, SplitButton, or ToggleSplitButton menu command.
 * @param widget A button for the supported type of current thread; NULL is considered an error.
 * @param text Non-null, NUL-terminated UTF-8 text. The library copies the text.
 * @param data Optional item data. The library stores the pointer, and the caller retains
 *     ownership.
 * @return The index of the command or -1 on error; text is copied, data is borrowed.
 * @note The selection creates TKUI_MENU with the index in value, preserving the text and the button
 *     checkmark.
 */
inline int add_command(tactik::widget widget, const char *text, void *data = nullptr) noexcept
{
    return tkui_button_add_command_utf8(widget.get(), text, data);
}

/**
 * @brief Copy the command caption and return the required capacity with a terminating NUL.
 * @param widget A button for the supported type of current thread; NULL is considered an error.
 * @param index The command number from 0 to the number of elements minus one.
 * @param buffer Caller-owned UTF-8 output buffer, or NULL to query the required size.
 * @param capacity Buffer capacity in bytes, including the terminating NUL. Ignored when buffer is
 *     NULL.
 * @return Required size in bytes, including the terminating NUL, or 0 on error. An undersized
 *     buffer is left unchanged.
  * @note Leaves buffer unchanged if its capacity is insufficient.
 */
inline size_t get_command_text(tactik::widget widget,
                               int index,
                               char *buffer,
                               size_t capacity) noexcept
{
    return tkui_button_get_command_text_utf8(widget.get(), index, buffer, capacity);
}

/**
 * @brief Copy the caption of the enabled state; empty string hides the caption, NULL is not
 *     allowed.
 * @param widget The TKUI_TOGGLE_SWITCH switch of the current thread; NULL is considered an error.
 * @param content The state caption to be copied in UTF-8 with a terminating NUL; NULL is not
 *     allowed.
 * @return TKUI_OK on success, or an error code.
 */
inline tactik::status set_on_content(tactik::toggle_switch widget, const char *content) noexcept
{
    return tkui_toggle_switch_set_on_content_utf8(widget.get(), content);
}

/**
 * @brief Copy the caption of the disabled state; empty string hides the caption, NULL is not
 *     allowed.
 * @param widget The TKUI_TOGGLE_SWITCH switch of the current thread; NULL is considered an error.
 * @param content The state caption to be copied in UTF-8 with a terminating NUL; NULL is not
 *     allowed.
 * @return TKUI_OK on success, or an error code.
 */
inline tactik::status set_off_content(tactik::toggle_switch widget, const char *content) noexcept
{
    return tkui_toggle_switch_set_off_content_utf8(widget.get(), content);
}

/**
 * @brief Reads the caption of the on state and returns the required capacity with zero.
 * @param widget The TKUI_TOGGLE_SWITCH switch of the current thread; NULL is considered an error.
 * @param buffer Caller-owned UTF-8 output buffer, or NULL to query the required size.
 * @param capacity Buffer capacity in bytes, including the terminating NUL. Ignored when buffer is
 *     NULL.
 * @return Required size in bytes, including the terminating NUL, or 0 on error. An undersized
 *     buffer is left unchanged.
  * @note Leaves buffer unchanged if its capacity is insufficient.
 */
inline size_t get_on_content(tactik::toggle_switch widget, char *buffer, size_t capacity) noexcept
{
    return tkui_toggle_switch_get_on_content_utf8(widget.get(), buffer, capacity);
}

/**
 * @brief Reads the off state caption and returns the required capacity with zero.
 * @param widget The TKUI_TOGGLE_SWITCH switch of the current thread; NULL is considered an error.
 * @param buffer Caller-owned UTF-8 output buffer, or NULL to query the required size.
 * @param capacity Buffer capacity in bytes, including the terminating NUL. Ignored when buffer is
 *     NULL.
 * @return Required size in bytes, including the terminating NUL, or 0 on error. An undersized
 *     buffer is left unchanged.
  * @note Leaves buffer unchanged if its capacity is insufficient.
 */
inline size_t get_off_content(tactik::toggle_switch widget, char *buffer, size_t capacity) noexcept
{
    return tkui_toggle_switch_get_off_content_utf8(widget.get(), buffer, capacity);
}

/**
 * @brief Adds a copy of the UTF-8 text; data is retained without transferring ownership.
 * @param widget A non-null TKUI_COMBO_BOX owned by the current thread.
 * @param text Non-null, NUL-terminated UTF-8 text. The library copies the text.
 * @param data Optional item data. The library stores the pointer, and the caller retains
 *     ownership.
 * @return TKUI_OK on success, or an error code.
 */
inline tactik::status add_item(tactik::combo_box widget,
                               const char *text,
                               void *data = nullptr) noexcept
{
    return tkui_combo_box_add_item_utf8(widget.get(), text, data);
}

/**
 * @brief Inserts a point; an index less than zero means start, and one greater than count means
 *     end.
 * @param widget A non-null TKUI_COMBO_BOX owned by the current thread.
 * @param index Insert point from zero; out-of-range values are limited to 0 and the current
 *     number of points.
 * @param text Non-null, NUL-terminated UTF-8 text. The library copies the text.
 * @param data Optional item data. The library stores the pointer, and the caller retains
 *     ownership.
 * @return TKUI_OK on success, or an error code.
 */
inline tactik::status insert_item(tactik::combo_box widget,
                                  int index,
                                  const char *text,
                                  void *data = nullptr) noexcept
{
    return tkui_combo_box_insert_item_utf8(widget.get(), index, text, data);
}

/**
 * @brief Reads the text of the item in UTF-8; returns the number of elements char with zero or
 * 0 on error.
 * @param widget A non-null TKUI_COMBO_BOX owned by the current thread.
 * @param index Zero-based item index. Must be less than the item count.
 * @param buffer Caller-owned UTF-8 output buffer, or NULL to query the required size.
 * @param capacity Buffer capacity in bytes, including the terminating NUL. Ignored when buffer is
 *     NULL.
 * @note An empty pointer indicates the size; if space is short, the write area remains unchanged.
 * @return Required size in bytes, including the terminating NUL, or 0 on error. An undersized
 *     buffer is left unchanged.
  * @note Leaves buffer unchanged if its capacity is insufficient.
 */
inline size_t get_item_text(tactik::combo_box widget,
                            int index,
                            char *buffer,
                            size_t capacity) noexcept
{
    return tkui_combo_box_get_item_text_utf8(widget.get(), index, buffer, capacity);
}

/**
 * @brief Replaces the copied text of the item without changing the index and TKUI_CHANGE event.
 * @param widget A non-null TKUI_COMBO_BOX owned by the current thread.
 * @param index Zero-based item index. Must be less than the item count.
 * @param text Non-null, NUL-terminated UTF-8 text. The library copies the text.
 * @return TKUI_OK on success, or an error code.
 */
inline tactik::status set_item_text(tactik::combo_box widget, int index, const char *text) noexcept
{
    return tkui_combo_box_set_item_text_utf8(widget.get(), index, text);
}

/**
 * @brief Returns the index of the first exact UTF-8 match, case sensitive or -1.
 * @param widget A non-null TKUI_COMBO_BOX owned by the current thread.
 * @param text A complete UTF-8 string with a terminating NUL is required; NULL is not allowed.
 * @return The index of the first exact match is either case-sensitive UTF-8 or -1.
 */
inline int find_text(tactik::combo_box widget, const char *text) noexcept
{
    return tkui_combo_box_find_text_utf8(widget.get(), text);
}

/**
 * @brief Specifies the UTF-8 tooltip displayed at index -1.
 * @param widget A non-null TKUI_COMBO_BOX owned by the current thread.
 * @param text Copyable hint of empty field in UTF-8 with a terminating NUL; NULL is not allowed.
 * @return TKUI_OK on success, or an error code.
 */
inline tactik::status set_placeholder(tactik::combo_box widget, const char *text) noexcept
{
    return tkui_combo_box_set_placeholder_utf8(widget.get(), text);
}

/**
 * @brief Reads the UTF-8 text hint; the text writing rules match get_item_text.
 * @param widget A non-null TKUI_COMBO_BOX owned by the current thread.
 * @param buffer Caller-owned UTF-8 output buffer, or NULL to query the required size.
 * @param capacity Buffer capacity in bytes, including the terminating NUL. Ignored when buffer is
 *     NULL.
 * @return Required size in bytes, including the terminating NUL, or 0 on error. An undersized
 *     buffer is left unchanged.
  * @note Leaves buffer unchanged if its capacity is insufficient.
 */
inline size_t get_placeholder(tactik::combo_box widget, char *buffer, size_t capacity) noexcept
{
    return tkui_combo_box_get_placeholder_utf8(widget.get(), buffer, capacity);
}

/**
 * @brief Adds a text paragraph and a borrowed data index.
 * @param widget A non-null TKUI_LIST_BOX owned by the current thread.
 * @param text Non-null, NUL-terminated UTF-8 text. The library copies the text.
 * @param data Optional item data. The library stores the pointer, and the caller retains
 *     ownership.
 * @return TKUI_OK on success, or an error code.
 */
inline tactik::status add_item(tactik::list_box widget,
                               const char *text,
                               void *data = nullptr) noexcept
{
    return tkui_list_box_add_item_utf8(widget.get(), text, data);
}

/**
 * @brief Inserts an item; the index is limited to the range 0 to count.
 * @param widget A non-null TKUI_LIST_BOX owned by the current thread.
 * @param index Insert point from zero; out-of-range values are limited to 0 and the current
 *     number of points.
 * @param text Non-null, NUL-terminated UTF-8 text. The library copies the text.
 * @param data Optional item data. The library stores the pointer, and the caller retains
 *     ownership.
 * @return TKUI_OK on success, or an error code.
 */
inline tactik::status insert_item(tactik::list_box widget,
                                  int index,
                                  const char *text,
                                  void *data = nullptr) noexcept
{
    return tkui_list_box_insert_item_utf8(widget.get(), index, text, data);
}

/**
 * @brief Copy the caption; returns the required capacity with a terminating NUL.
 * @param widget A non-null TKUI_LIST_BOX owned by the current thread.
 * @param index Zero-based item index. Must be less than the item count.
 * @param buffer Caller-owned UTF-8 output buffer, or NULL to query the required size.
 * @param capacity Buffer capacity in bytes, including the terminating NUL. Ignored when buffer is
 *     NULL.
 * @return Required size in bytes, including the terminating NUL, or 0 on error. An undersized
 *     buffer is left unchanged.
  * @note Leaves buffer unchanged if its capacity is insufficient.
 */
inline size_t get_item_text(tactik::list_box widget,
                            int index,
                            char *buffer,
                            size_t capacity) noexcept
{
    return tkui_list_box_get_item_text_utf8(widget.get(), index, buffer, capacity);
}

/**
 * @brief Replaces the copied paragraph caption.
 * @param widget A non-null TKUI_LIST_BOX owned by the current thread.
 * @param index Zero-based item index. Must be less than the item count.
 * @param text Non-null, NUL-terminated UTF-8 text. The library copies the text.
 * @return TKUI_OK on success, or an error code.
 */
inline tactik::status set_item_text(tactik::list_box widget, int index, const char *text) noexcept
{
    return tkui_list_box_set_item_text_utf8(widget.get(), index, text);
}

/**
 * @brief Looks for the exact caption; returns the first index or -1.
 * @param widget A non-null TKUI_LIST_BOX owned by the current thread.
 * @param text A complete UTF-8 string with a terminating NUL is required; NULL is not allowed.
 * @return The index of the first exact match is either -1 without match or with error.
 */
inline int find_text(tactik::list_box widget, const char *text) noexcept
{
    return tkui_list_box_find_text_utf8(widget.get(), text);
}

/**
 * @brief Reads the caption according to the rules of tkui_get_text(); error returns 0.
 * @param widget The TKUI_BREADCRUMB_BAR path of the current thread; NULL is considered an error.
 * @param index The base index of the item from zero, including hidden items.
 * @param buffer Caller-owned UTF-8 output buffer, or NULL to query the required size.
 * @param capacity Buffer capacity in bytes, including the terminating NUL. Ignored when buffer is
 *     NULL.
 * @return Required size in bytes, including the terminating NUL, or 0 on error. An undersized
 *     buffer is left unchanged.
 */
inline size_t get_item_text(tactik::breadcrumb_bar widget,
                            int index,
                            char *buffer,
                            size_t capacity) noexcept
{
    return tkui_breadcrumb_bar_get_item_text_utf8(widget.get(), index, buffer, capacity);
}

/**
 * @brief Specifies the Windows locale name, for example L"ru-RU"; NULL selects the system locale.
 * @param widget The TKUI_CALENDAR of the current thread; NULL is considered an error.
 * @param locale The Windows locale name to be copied in UTF-8, for example L"ru-RU"; NULL
 *     selects the system locale.
 * @return TKUI_OK on success, or an error code.
 */
inline tactik::status set_locale(tactik::calendar widget, const char *locale) noexcept
{
    return tkui_calendar_set_locale_utf8(widget.get(), locale);
}

/**
 * @brief Copy the locale name; an empty string indicates system configuration.
 * @param widget The TKUI_CALENDAR of the current thread; NULL is considered an error.
 * @param buffer Caller-owned UTF-8 output buffer, or NULL to query the required size.
 * @param capacity Buffer capacity in bytes, including the terminating NUL. Ignored when buffer is
 *     NULL.
 * @return Required size in bytes, including the terminating NUL, or 0 on error. An undersized
 *     buffer is left unchanged.
  * @note Leaves buffer unchanged if its capacity is insufficient.
 */
inline size_t get_locale(tactik::calendar widget, char *buffer, size_t capacity) noexcept
{
    return tkui_calendar_get_locale_utf8(widget.get(), buffer, capacity);
}

/**
 * @brief Sets the Windows locale of the date; NULL selects the user locale. Gregorian calendar.
 * @tparam Derived A specific type of date or time selector field.
 * @tparam Kind The type of component specified by the typed wrapper.
 * @param widget The CalendarDatePicker or DatePicker component of the current thread; NULL is
 *     not allowed, ownership does not change.
 * @param locale The Windows locale name to be copied, UTF-8 with a terminating NUL, for example
 *     "ru-RU"; NULL selects the user locale.
 * @return TKUI_OK on success, or a tkui_status error code.
 */
template <class Derived, tkui_widget_kind Kind>
inline tactik::status set_locale(const tactik::detail::date_picker_component<Derived, Kind> &widget,
                                 const char *locale) noexcept
{
    return tkui_date_picker_set_locale_utf8(widget.get(), locale);
}

/**
 * @brief Copies the locale name; size includes zero, NULL/0 requests size.
 * @tparam Derived A specific type of date or time selector field.
 * @tparam Kind The type of component specified by the typed wrapper.
 * @param widget The CalendarDatePicker or DatePicker component of the current thread; NULL is
 *     not allowed, ownership does not change.
 * @param buffer Caller-owned UTF-8 output buffer, or NULL to query the required size.
 * @param capacity Buffer capacity in bytes, including the terminating NUL. Ignored when buffer is
 *     NULL.
 * @return Required size in bytes, including the terminating NUL, or 0 on error. An undersized
 *     buffer is left unchanged.
 */
template <class Derived, tkui_widget_kind Kind>
inline size_t get_locale(const tactik::detail::date_picker_component<Derived, Kind> &widget,
                         char *buffer,
                         size_t capacity) noexcept
{
    return tkui_date_picker_get_locale_utf8(widget.get(), buffer, capacity);
}

/**
 * @brief Specifies the copyable hint of the empty picker; NULL restores the default.
 * @tparam Derived A specific type of date or time selector field.
 * @tparam Kind The type of component specified by the typed wrapper.
 * @param widget The CalendarDatePicker, DatePicker, or TimePicker component of the current
 *     thread; NULL is not allowed, ownership does not change.
 * @param text The copyable hint of an empty UTF-8 field with a terminating NUL; NULL restores
 *     the default hint.
 * @return TKUI_OK on success, or a tkui_status error code.
 */
template <class Derived, tkui_widget_kind Kind>
inline tactik::status set_placeholder(const tactik::detail::picker_component<Derived, Kind> &widget,
                                      const char *text) noexcept
{
    return tkui_picker_set_placeholder_utf8(widget.get(), text);
}

/**
 * @brief Copies the picker hint; size includes zero, NULL/0 requests size.
 * @tparam Derived A specific type of date or time selector field.
 * @tparam Kind The type of component specified by the typed wrapper.
 * @param widget The CalendarDatePicker, DatePicker, or TimePicker component of the current
 *     thread; NULL is not allowed, ownership does not change.
 * @param buffer Caller-owned UTF-8 output buffer, or NULL to query the required size.
 * @param capacity Buffer capacity in bytes, including the terminating NUL. Ignored when buffer is
 *     NULL.
 * @return Required size in bytes, including the terminating NUL, or 0 on error. An undersized
 *     buffer is left unchanged.
 */
template <class Derived, tkui_widget_kind Kind>
inline size_t get_placeholder(const tactik::detail::picker_component<Derived, Kind> &widget,
                              char *buffer,
                              size_t capacity) noexcept
{
    return tkui_picker_get_placeholder_utf8(widget.get(), buffer, capacity);
}

/**
 * @brief Adds a line with the copied caption and borrowed data.
 * @param widget A non-null TKUI_LIST_VIEW owned by the current thread.
 * @param text Non-null, NUL-terminated UTF-8 text. The library copies the text.
 * @param data Optional item data. The library stores the pointer, and the caller retains
 *     ownership.
 * @return TKUI_OK on success, or an error code.
 */
inline tactik::status add_item(tactik::list_view widget,
                               const char *text,
                               void *data = nullptr) noexcept
{
    return tkui_list_view_add_item_utf8(widget.get(), text, data);
}

/**
 * @brief Inserts a string; the index is limited to the range 0 to count.
 * @param widget A non-null TKUI_LIST_VIEW owned by the current thread.
 * @param index Insert point from zero; out-of-range values are limited to 0 and the current
 *     number of points.
 * @param text Non-null, NUL-terminated UTF-8 text. The library copies the text.
 * @param data Optional item data. The library stores the pointer, and the caller retains
 *     ownership.
 * @return TKUI_OK on success, or an error code.
 */
inline tactik::status insert_item(tactik::list_view widget,
                                  int index,
                                  const char *text,
                                  void *data = nullptr) noexcept
{
    return tkui_list_view_insert_item_utf8(widget.get(), index, text, data);
}

/**
 * @brief Copy the text of the cell or return the required capacity with a terminating NUL.
 * @param widget A non-null TKUI_LIST_VIEW owned by the current thread.
 * @param index Zero-based item index. Must be less than the item count.
 * @param column Column number from zero; column 0 is available without added headers.
 * @param buffer Caller-owned UTF-8 output buffer, or NULL to query the required size.
 * @param capacity Buffer capacity in bytes, including the terminating NUL. Ignored when buffer is
 *     NULL.
 * @note If buffer == NULL, the required capacity is returned; the missing cell is empty. Column
 * 0 is always available, the rest are available after adding the appropriate columns.
 * @return Required size in bytes, including the terminating NUL, or 0 on error. An undersized
 *     buffer is left unchanged.
  * @note Leaves buffer unchanged if its capacity is insufficient.
 */
inline size_t get_item_text(
    tactik::list_view widget, int index, int column, char *buffer, size_t capacity) noexcept
{
    return tkui_list_view_get_item_text_utf8(widget.get(), index, column, buffer, capacity);
}

/**
 * @brief Atomically replaces the copied cell text without the TKUI_CHANGE event.
 * @param widget A non-null TKUI_LIST_VIEW owned by the current thread.
 * @param index Zero-based item index. Must be less than the item count.
 * @param column Column number from zero; column 0 is available without added headers.
 * @param text Non-null, NUL-terminated UTF-8 text. The library copies the text.
 * @return TKUI_OK on success, or an error code.
 */
inline tactik::status set_item_text(tactik::list_view widget,
                                    int index,
                                    int column,
                                    const char *text) noexcept
{
    return tkui_list_view_set_item_text_utf8(widget.get(), index, column, text);
}

/**
 * @brief Finds the first string with an exact match of the text in a case-sensitive UTF-8 cell.
 * @param widget A non-null TKUI_LIST_VIEW owned by the current thread.
 * @param column Column number from zero; column 0 is available without added headers.
 * @param text A complete UTF-8 string with a terminating NUL is required; NULL is not allowed.
 * @note Column 0 is always available; the rest are available after adding headers. Missing
 * cells are considered empty. Returns either an index or -1; no match is saved by TKUI_OK,
 * error can be read by tkui_app_last_status. The selection is unchanged. The external source
 * uses its own find_text; without it returns -1 with TKUI_OK without bypassing lines.
 * @return The index of the first matched row or -1 if no match or error.
 */
inline int find_text(tactik::list_view widget, int column, const char *text) noexcept
{
    return tkui_list_view_find_text_utf8(widget.get(), column, text);
}

/**
 * @brief Adds a column; width from 1 to 16000 dot, text is copied.
 * @param widget A non-null TKUI_LIST_VIEW owned by the current thread.
 * @param text Non-null, NUL-terminated UTF-8 text. The library copies the text.
 * @param width Column width at points from 1 to 16000.
 * @param alignment Horizontal alignment of the heading and cells from tkui_text_align.
 * @return TKUI_OK on success, or an error code.
 */
inline tactik::status add_column(tactik::list_view widget,
                                 const char *text,
                                 int width,
                                 tactik::text_align alignment) noexcept
{
    return tkui_list_view_add_column_utf8(widget.get(), text, width, alignment);
}

/**
 * @brief Reads the column header; returns the required number of char elements with a
 * terminating NUL or 0 on error.
 * @param widget A non-null TKUI_LIST_VIEW owned by the current thread.
 * @param column Column number from zero; column 0 is available without added headers.
 * @param buffer Caller-owned UTF-8 output buffer, or NULL to query the required size.
 * @param capacity Buffer capacity in bytes, including the terminating NUL. Ignored when buffer is
 *     NULL.
 * @note An empty pointer indicates the size; if space is short, the write area remains unchanged.
 * @return Required size in bytes, including the terminating NUL, or 0 on error. An undersized
 *     buffer is left unchanged.
  * @note Leaves buffer unchanged if its capacity is insufficient.
 */
inline size_t get_column_text(tactik::list_view widget,
                              int column,
                              char *buffer,
                              size_t capacity) noexcept
{
    return tkui_list_view_get_column_text_utf8(widget.get(), column, buffer, capacity);
}

/**
 * @brief Atomically replaces the header without changing the rows, selection, and sorting.
 * @param widget A non-null TKUI_LIST_VIEW owned by the current thread.
 * @param column Column number from zero; column 0 is available without added headers.
 * @param text Non-null, NUL-terminated UTF-8 text. The library copies the text.
 * @return TKUI_OK on success, or an error code.
 */
inline tactik::status set_column_text(tactik::list_view widget,
                                      int column,
                                      const char *text) noexcept
{
    return tkui_list_view_set_column_text_utf8(widget.get(), column, text);
}

/**
 * @brief Adds the last child node; returns an identifier or -1 on error.
 * @param widget A non-null TKUI_TREE_VIEW owned by the current thread.
 * @param parent_item_id The identifier of the parent node; -1 indicates the invisible root of the
 *     tree.
 * @param text Non-null, NUL-terminated UTF-8 text. The library copies the text.
 * @param data Optional item data. The library stores the pointer, and the caller retains
 *     ownership.
 * @return Persistent identifier of the new host or -1 on error.
 */
inline int add_item(tactik::tree_view widget,
                    int parent_item_id,
                    const char *text,
                    void *data = nullptr) noexcept
{
    return tkui_tree_view_add_item_utf8(widget.get(), parent_item_id, text, data);
}

/**
 * @brief Inserts a node before the neighbor before_item_id; before_item_id == -1 adds to the end.
 * @param widget A non-null TKUI_TREE_VIEW owned by the current thread.
 * @param parent_item_id The identifier of the parent node; -1 indicates the invisible root of the
 *     tree.
 * @param before_item_id The identifier of the neighboring node of the same parent before the
 *     new node; -1 adds to the end.
 * @param text Non-null, NUL-terminated UTF-8 text. The library copies the text.
 * @param data Optional item data. The library stores the pointer, and the caller retains
 *     ownership.
 * @return The permanent identifier of the inserted host or -1 on error.
 */
inline int insert_item(tactik::tree_view widget,
                       int parent_item_id,
                       int before_item_id,
                       const char *text,
                       void *data = nullptr) noexcept
{
    return tkui_tree_view_insert_item_utf8(
        widget.get(), parent_item_id, before_item_id, text, data);
}

/**
 * @brief Reads the text of the node; returns the number of char elements with a terminating NUL.
 * @param widget A non-null TKUI_TREE_VIEW owned by the current thread.
 * @param item_id A non-changeable host identifier; must belong to this tree.
 * @param buffer Caller-owned UTF-8 output buffer, or NULL to query the required size.
 * @param capacity Buffer capacity in bytes, including the terminating NUL. Ignored when buffer is
 *     NULL.
 * @return Required size in bytes, including the terminating NUL, or 0 on error. An undersized
 *     buffer is left unchanged.
  * @note Leaves buffer unchanged if its capacity is insufficient.
 */
inline size_t get_item_text(tactik::tree_view widget,
                            int item_id,
                            char *buffer,
                            size_t capacity) noexcept
{
    return tkui_tree_view_get_item_text_utf8(widget.get(), item_id, buffer, capacity);
}

/**
 * @brief Copy the new node caption and update its image.
 * @param widget A non-null TKUI_TREE_VIEW owned by the current thread.
 * @param item_id A non-changeable host identifier; must belong to this tree.
 * @param text Non-null, NUL-terminated UTF-8 text. The library copies the text.
 * @return TKUI_OK on success, or an error code.
 */
inline tactik::status set_item_text(tactik::tree_view widget,
                                    int item_id,
                                    const char *text) noexcept
{
    return tkui_tree_view_set_item_text_utf8(widget.get(), item_id, text);
}

/**
 * @brief Finds an exact match of the text among the immediate children of parent_item_id.
 * @param widget A non-null TKUI_TREE_VIEW owned by the current thread.
 * @param parent_item_id The identifier of the parent node; -1 indicates the invisible root of the
 *     tree.
 * @param text A complete UTF-8 string with a terminating NUL is required; NULL is not allowed.
 * @return The identifier of the first matched child is either -1 without a match or an error.
 */
inline int find_text(tactik::tree_view widget, int parent_item_id, const char *text) noexcept
{
    return tkui_tree_view_find_text_utf8(widget.get(), parent_item_id, text);
}

/**
 * @brief Assigns a hint to an empty system field without changing the value.
 * @param widget A non-null TKUI_NUMBER_BOX owned by the current thread.
 * @param text Copyable hint of empty field in UTF-8 with a terminating NUL; NULL is not allowed.
 * @return TKUI_OK on success, or an error code.
 */
inline tactik::status set_placeholder(tactik::number_box widget, const char *text) noexcept
{
    return tkui_number_box_set_placeholder_utf8(widget.get(), text);
}

/**
 * @brief Copy the hint of an empty number field.
 * @param widget A non-null TKUI_NUMBER_BOX owned by the current thread.
 * @param buffer Caller-owned UTF-8 output buffer, or NULL to query the required size.
 * @param capacity Buffer capacity in bytes, including the terminating NUL. Ignored when buffer is
 *     NULL.
 * @return Required size in bytes, including the terminating NUL, or 0 on error. An undersized
 *     buffer is left unchanged.
  * @note Leaves buffer unchanged if its capacity is insufficient.
 */
inline size_t get_placeholder(tactik::number_box widget, char *buffer, size_t capacity) noexcept
{
    return tkui_number_box_get_placeholder_utf8(widget.get(), buffer, capacity);
}

/**
 * @brief Assigns the hint of an empty field in UTF-8 without changing its text and events.
 * @param widget A non-null TKUI_EDIT_LINE owned by the current thread.
 * @param text Copyable hint of empty field in UTF-8 with a terminating NUL; NULL is not allowed.
 * @return TKUI_OK on success, or an error code.
 */
inline tactik::status set_placeholder(tactik::edit_line widget, const char *text) noexcept
{
    return tkui_edit_line_set_placeholder_utf8(widget.get(), text);
}

/**
 * @brief Reads the hint in UTF-8; returns the number of char elements with zero or 0 on error.
 * @param widget A non-null TKUI_EDIT_LINE owned by the current thread.
 * @param buffer Caller-owned UTF-8 output buffer, or NULL to query the required size.
 * @param capacity Buffer capacity in bytes, including the terminating NUL. Ignored when buffer is
 *     NULL.
 * @note An empty pointer indicates the size; if space is short, the write area remains unchanged.
 * @return Required size in bytes, including the terminating NUL, or 0 on error. An undersized
 *     buffer is left unchanged.
  * @note Leaves buffer unchanged if its capacity is insufficient.
 */
inline size_t get_placeholder(tactik::edit_line widget, char *buffer, size_t capacity) noexcept
{
    return tkui_edit_line_get_placeholder_utf8(widget.get(), buffer, capacity);
}

/**
 * @brief Reads the selected text; returns the required number of char elements with a
 * terminating NUL or 0 on error.
 * @param widget A non-null TKUI_EDIT_LINE owned by the current thread.
 * @param buffer Caller-owned UTF-8 output buffer, or NULL to query the required size.
 * @param capacity Buffer capacity in bytes, including the terminating NUL. Ignored when buffer is
 *     NULL.
 * @note An empty pointer gives the size; if the write area is full, it does not change. If no
 * selection is made, it returns an empty string. Enable password mode, this is a program read
 * of the source text, like tkui_get_text.
 * @return Required size in bytes, including the terminating NUL, or 0 on error. An undersized
 *     buffer is left unchanged.
  * @note Leaves buffer unchanged if its capacity is insufficient.
 */
inline size_t get_selected_text(tactik::edit_line widget, char *buffer, size_t capacity) noexcept
{
    return tkui_edit_line_get_selected_text_utf8(widget.get(), buffer, capacity);
}

/**
 * @brief Replaces the selection or inserts text at the cart with the ability to undo the change.
 * @param widget A non-null TKUI_EDIT_LINE owned by the current thread.
 * @param text Non-null, NUL-terminated UTF-8 text. The library copies the text.
 * @return TKUI_OK on success, or an error code.
 * @note The edit command creates TKUI_CHANGE; respects max_length, read_only, and disabled
 * state. NULL text is not allowed. Empty text deletes the selection.
 */
inline tactik::status replace_selection(tactik::edit_line widget, const char *text) noexcept
{
    return tkui_edit_line_replace_selection_utf8(widget.get(), text);
}

/**
 * @brief Saves or clears the field's general validation message.
 * @param widget The active component of the current thread; NULL is not allowed.
 * @param message The copy string is UTF-8; NULL and empty strings solve the error.
 * @return TKUI_OK on success or argument, thread, or memory error; fail preserves.
 * @note The message is kept until explicit clearing, including subsequent checks and changes to
 * the text. A non-empty message rejects tkui_validate even when event.cancel == 0. Clearing
 * also cancels the previous reject with cancel. The built-in reject is removed by the next
 * successful check or resetting of the rules. Change and check events are not created.
 */
inline tactik::status set_validation_error(tactik::widget widget, const char *message) noexcept
{
    return tkui_set_validation_error_utf8(widget.get(), message);
}

/**
 * @brief Reads a manual message or a built-in refusal message according to the tkui_get_text rules.
 * @param widget The active component of the current thread; NULL is not allowed.
 * @param buffer Caller-owned UTF-8 output buffer, or NULL to query the required size.
 * @param capacity Buffer capacity in bytes, including the terminating NUL. Ignored when buffer is
 *     NULL.
 * @return Required size in bytes, including the terminating NUL, or 0 on error. An undersized
 *     buffer is left unchanged.
 */
inline size_t get_validation_error(tactik::widget widget, char *buffer, size_t capacity) noexcept
{
    return tkui_get_validation_error_utf8(widget.get(), buffer, capacity);
}

/**
 * @brief Specifies the popup tooltip that appears when the pointer is held over an item.
 * @param widget Any active interface element, including a placement area or window.
 * @param text Copy text in UTF-8; NULL or empty string removes the hint.
 * @return TKUI_OK on success or reason for failure; on failure, the previous hint is retained.
 * @note The text of the element, the placement and TKUI_CHANGE are not changed.
 */
inline tactik::status set_tooltip(tactik::widget widget, const char *text) noexcept
{
    return tkui_set_tooltip_utf8(widget.get(), text);
}

/**
 * @brief Reads the UTF-8 pop-up tooltip or informs the required memory.
 * @param widget The active interface element.
 * @param buffer Caller-owned UTF-8 output buffer, or NULL to query the required size.
 * @param capacity Buffer capacity in bytes, including the terminating NUL. Ignored when buffer is
 *     NULL.
 * @return Required size in bytes, including the terminating NUL, or 0 on error. An undersized
 *     buffer is left unchanged.
  * @note If there is not enough space, the contents of the area remain unchanged.
 */
inline size_t get_tooltip(tactik::widget widget, char *buffer, size_t capacity) noexcept
{
    return tkui_get_tooltip_utf8(widget.get(), buffer, capacity);
}

/**
 * @brief Copy the caption of the intercept; the result includes zero, returns 0 if the index is
 *     incorrect.
 * @param widget The TKUI_SLIDER of the current thread; NULL is considered an error.
 * @param index The hitch number from 0 to the number of elements minus one.
 * @param buffer Caller-owned UTF-8 output buffer, or NULL to query the required size.
 * @param capacity Buffer capacity in bytes, including the terminating NUL. Ignored when buffer is
 *     NULL.
 * @return Required size in bytes, including the terminating NUL, or 0 on error. An undersized
 *     buffer is left unchanged.
  * @note Leaves buffer unchanged if its capacity is insufficient.
 */
inline size_t get_tick_label(tactik::slider widget,
                             int index,
                             char *buffer,
                             size_t capacity) noexcept
{
    return tkui_slider_get_tick_label_utf8(widget.get(), index, buffer, capacity);
}

namespace detail
{
/**
 * @brief Stores the callback object without std::function until all active calls are completed.
 * @tparam Callback Movable and invoked without exceptions.
 */
template <class Callback>
struct callback_holder
{
    Callback callback;

    /**
     * @brief Passes the callback to the corresponding registry entry.
     * @param value A portable object of the processor.
     * @return Returns nothing; memory allocation is controlled by on_event.
     */
    explicit callback_holder(Callback &&value) noexcept
        : callback(static_cast<Callback &&>(value))
    {
    }

    /**
     * @brief Passes the event snapshot to a C++ object.
     * @param value Obligatory borrowed photo before return.
     * @param context Required callback_holder entry.
     * @return No returns; exceptions are prohibited by contract.
     */
    static void invoke(tkui_event_utf8 *value, void *context) noexcept
    {
        static_cast<callback_holder *>(context)->callback(*value);
    }

    /**
     * @brief Destroys the callback after the last active call and releases the record.
     * @param context A required entry assigned by tkui_alloc.
     * @return Nothing returns; possession is completely terminated.
     */
    static void destroy(void *context) noexcept
    {
        callback_holder *holder = static_cast<callback_holder *>(context);
        holder->~callback_holder();
        tkui_free(holder);
    }
};
}

/**
 * @brief Assigns a C++ callback for UTF-8 events with automatic ownership of its state.
 * @tparam Callback Movable event& handler without exceptions.
 * @param widget Borrowed reference to the UI thread component.
 * @param callback A portable object or non-empty pointer to a function. In C++14, the caller
 *     code guarantees that the function has no exceptions, because the pointer type loses
 *     noexcept.
 * @return TKUI_OK or error; failure keeps the previous handler.
 */
template <class Callback>
tkui_status on_event(tactik::widget widget, Callback callback) noexcept
{
    using holder = detail::callback_holder<Callback>;
    static_assert(noexcept(Callback(static_cast<Callback &&>(callback))),
                  "UTF-8 callbacks must be nothrow movable");
    static_assert(noexcept(callback.~Callback()), "UTF-8 callbacks must have nothrow destructors");
    static_assert(noexcept(callback(*static_cast<event *>(nullptr))) ||
                      tactik::detail::callback_pointer<Callback>::unchecked_noexcept,
                  "UTF-8 callbacks must not throw");
    static_assert(alignof(holder) <= tactik::detail::heap_alignment,
                  "UTF-8 callback alignment exceeds allocator alignment");
    if (!tactik::detail::callback_pointer<Callback>::valid(callback))
    {
        return TKUI_ERROR_ARGUMENT;
    }
    void *memory = tkui_alloc(sizeof(holder));
    if (!memory)
    {
        return TKUI_ERROR_MEMORY;
    }
    holder *binding = new (memory) holder(static_cast<Callback &&>(callback));
    tkui_status status =
        tkui_on_event_utf8(widget.get(), &holder::invoke, binding, &holder::destroy);
    if (status != TKUI_OK)
    {
        holder::destroy(binding);
    }
    return status;
}
}
}
#endif
