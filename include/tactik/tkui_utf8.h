/**
 * @file tkui_utf8.h
 * @brief UTF-8 string APIs with the same ownership rules as their wide-string counterparts.
 */
#ifndef TACTIK_TKUI_UTF8_H
#define TACTIK_TKUI_UTF8_H
#include "tui.h"
#include "tkui_unicode.h"
#include "tkui_code_editor.h"
#ifdef __cplusplus
extern "C"
{
#endif

/**
 * @brief Returns the persistent name of the predefined palette in UTF-8.
 * @param preset Palette from TKUI_THEME_GOLD to TKUI_THEME_PRESET_COUNT, excluding the last one.
 * @return Library lifetime string or NULL if preset incorrect; cannot be released.
 */
const char *tkui_theme_preset_name_utf8(tkui_theme_preset preset);

/**
 * @brief Creates a hidden window with the root placement area from top to bottom.
 * @param app The application that owns the window.
 * @param title The header is in UTF-8 with a terminating NUL; NULL is not allowed.
 * @param width The width of the inner area in notional points, from 1 to 16000.
 * @param height The height of the inner region at the point, from 1 to 16000.
 * @return Window pointer or NULL on error; the cause is stored in the application.
 * @note UTF-8 adapter tkui_window_create; incorrect encoding returns an error argument.
 */
tkui_window *tkui_window_create_utf8(tkui_app *app, const char *title, int width, int height);

/**
 * @brief Creates a hidden dialog with a fixed frame and regular theme elements.
 * @param app The active application of the current thread; NULL is not allowed.
 * @param owner A window of the same application or NULL for a dialog without an owner.
 * @param title The header to be copied in UTF-8 with a terminating NUL; NULL is not allowed.
 * @param width The width of the inner area at the points 1 to 16000.
 * @param height Height of the inner region at points 1 to 16000.
 * @note tkui_window_show displays non-modally; tkui_window_show_dialog is modal. The owner is
 * located below the dialog and destroys its own windows when deleted.
 * @return New window belonging to the app, or NULL when creating fails.
 * @note UTF-8 adapter tkui_dialog_create; incorrect encoding returns an error argument.
 */
tkui_window *tkui_dialog_create_utf8(
    tkui_app *app, tkui_window *owner, const char *title, int width, int height);

/**
 * @brief Displays a system message and returns the selected button.
 * @param app The active application of the current thread; NULL is not allowed.
 * @param owner Window of the same application or NULL for display without owner; borrowed until
 *     returned.
 * @param title Borrowing header in UTF-8 with a terminating NUL before returning; NULL is not
 *     allowed.
 * @param text Borrowing text in UTF-8 with a terminating NUL before returning; NULL is not allowed.
 * @param buttons Set of system buttons from tkui_message_box_buttons.
 * @param icon System icon from tkui_message_box_icon.
 * @param default_button The default button index, starting from zero, in enumerative order.
 * @note owner — the active accessible app window or NULL. Only the owner is blocked.
 * TKUI_DIALOG_NONE means an error; the reason is available through tkui_app_last_status. System
 * dialogs use Windows layout and accessibility features, including high contrast.
 * @return The selected button or TKUI_DIALOG_NONE when error; cause in tkui_app_last_status.
 * @note UTF-8 adapter tkui_message_box; incorrect encoding returns an argument error.
 */
tkui_dialog_result tkui_message_box_utf8(tkui_app *app,
                                         tkui_window *owner,
                                         const char *title,
                                         const char *text,
                                         tkui_message_box_buttons buttons,
                                         tkui_message_box_icon icon,
                                         int default_button);

/**
 * @brief Create a child widget and recalculate the window layout.
 * @param parent Non-null window, layout container or TKUI_TAB_VIEW_ITEM. A window uses its root.
 *     A TKUI_TAB_VIEW accepts only TKUI_TAB_VIEW_ITEM children. A TKUI_TOOL_BAR accepts buttons,
 *     TKUI_SPACER separators and hidden TKUI_MENU_FLYOUT children.
 * @param kind Child widget kind. TKUI_WINDOW is invalid here. Create TKUI_TAB_VIEW_ITEM only
 *     inside TKUI_TAB_VIEW. A new TKUI_GRID_LAYOUT starts at 1 × 1 and TKUI_FORM_LAYOUT at 1 × 2.
 * @param text Non-null, NUL-terminated UTF-8 text copied by the widget. TKUI_COMBO_BOX uses
 *     it as the empty-selection prompt. TKUI_LIST_VIEW, TKUI_LIST_BOX and TKUI_TREE_VIEW display
 *     it when there are no rows. TKUI_NUMBER_BOX treats it as uncommitted input. TKUI_PROGRESS_BAR
 *     and TKUI_RATING_CONTROL use it as a caption. TKUI_PROGRESS_SPINNER exposes it as a
 *     description through its getter.
 * @return A widget owned by the window, or NULL on error.
 * @note A grid or form needs a free cell. A menu occupies no cell. An empty string is valid.
 *     The SDL backend reports TKUI_ERROR_UNSUPPORTED for a nonempty caption on kinds without
 *     their own text model.
 * @note UTF-8 counterpart to tkui_create. Invalid encoding produces an argument error.
 */
tkui_widget *tkui_create_utf8(tkui_widget *parent, tkui_widget_kind kind, const char *text);

/**
 * @brief Adds a tab; the returned element places the child elements vertically.
 * @param view The TKUI_TAB_VIEW tab area of the current thread that owns the new tab; NULL is
 *     not allowed.
 * @param header The tab title to be copied in UTF-8 with a terminating NUL; NULL is not allowed.
 * @return New tab owned by view or NULL on creation error.
 * @note UTF-8 adapter tkui_tab_view_add_item; incorrect encoding returns an argument error.
 */
tkui_widget *tkui_tab_view_add_item_utf8(tkui_widget *view, const char *header);

/**
 * @brief Copy the icon text; an empty string hides the icon. NULL is not allowed.
 * @param item TKUI_TAB_VIEW_ITEM tab of current thread; NULL is not allowed.
 * @param icon_text The text of the icon to be copied in UTF-8; an empty string hides the icon, NULL
 *     is not allowed.
 * @return TKUI_OK on success, or an error code.
 * @note UTF-8 adapter tkui_tab_view_item_set_icon_text; incorrect encoding returns an argument
 *     error.
 */
tkui_status tkui_tab_view_item_set_icon_text_utf8(tkui_widget *item, const char *icon_text);

/**
 * @brief Copies the entire icon; the result includes a terminating NUL.
 * @param item TKUI_TAB_VIEW_ITEM tab of current thread; NULL is not allowed.
 * @param buffer Caller-owned UTF-8 output buffer, or NULL to query the required size.
 * @param capacity Buffer capacity in bytes, including the terminating NUL. Ignored when buffer is
 *     NULL.
 * @return Required size in bytes, including the terminating NUL, or 0 on error. An undersized
 *     buffer is left unchanged.
  * @note Leaves buffer unchanged if its capacity is insufficient.
 * @note UTF-8 adapter tkui_tab_view_item_get_icon_text; incorrect encoding returns an argument
 *     error.
 */
size_t tkui_tab_view_item_get_icon_text_utf8(const tkui_widget *item,
                                             char *buffer,
                                             size_t capacity);

/**
 * @brief Creates a text label.
 * @param parent An existing window, placement, or tab content; NULL is not allowed. The window
 *     takes ownership of the new item.
 * @param text Text in UTF-8 with a terminating NUL; NULL is not allowed.
 * @return Pointer to record or NULL on error.
 * @note UTF-8 adapter tkui_label; incorrect encoding returns an argument error.
 */
tkui_widget *tkui_label_utf8(tkui_widget *parent, const char *text);

/**
 * @brief Reads the selected text entirely, leaving the insufficient buffer unchanged.
 * @param widget Selectable TKUI_LABEL of the current thread; NULL is not allowed.
 * @param buffer Caller-owned UTF-8 output buffer, or NULL to query the required size.
 * @param capacity Buffer capacity in bytes, including the terminating NUL. Ignored when buffer is
 *     NULL.
 * @return Required size in bytes, including the terminating NUL, or 0 on error. An undersized
 *     buffer is left unchanged.
 * @note UTF-8 adapter tkui_label_get_selected_text; incorrect encoding returns an argument error.
 */
size_t tkui_label_get_selected_text_utf8(const tkui_widget *widget, char *buffer, size_t capacity);

/**
 * @brief Creates a single-line rounded status or importance label.
 * @param parent An existing window, placement, or tab content; NULL is not allowed. The window
 *     takes ownership of the new item.
 * @param text Text in UTF-8 with a terminating NUL; NULL is not allowed.
 * @return Pointer to a tag or NULL on error.
 * @note Text is centered on both axes by default; long text ends with a colon. Horizontal
 * alignment is changed via tkui_set_text_align. Auto-size takes into account the selected font
 * and internal indents; the initial indents are equal to 4 points. Colors, radius, font and
 * indents can be redefined via tkui_style. The tag does not accept input and does not receive
 * keyboard input automatically.
 * @note UTF-8 adapter tkui_badge; incorrect encoding returns an argument error.
 */
tkui_widget *tkui_badge_utf8(tkui_widget *parent, const char *text);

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
 * @note UTF-8 adapter tkui_picture_box_load_file; incorrect encoding returns an argument error.
 */
tkui_status tkui_picture_box_load_file_utf8(tkui_widget *widget, const char *path);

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
 * @note UTF-8 adapter tkui_gif_animation_load_file; incorrect encoding returns an argument error.
 */
tkui_status tkui_gif_animation_load_file_utf8(tkui_widget *widget, const char *path);

/**
 * @brief Creates a button with the specified caption.
 * @param parent An existing window, placement, or tab content; NULL is not allowed. The window
 *     takes ownership of the new item.
 * @param text Signature in UTF-8 with a terminating NUL; NULL is not allowed.
 * @return Pointer to button or NULL on error.
 * @note UTF-8 adapter tkui_button; incorrect encoding returns an argument error.
 */
tkui_widget *tkui_button_utf8(tkui_widget *parent, const char *text);

/**
 * @brief Synchronously loads the first frame of the image; the previous one is saved in case of
 *     error.
 * @param widget Any button of the current thread; NULL is not allowed, button owns pixels.
 * @param path A non-empty UTF-8 path; the file is closed before return.
 * @return TKUI_OK or argument, thread, memory, file, or format error.
 * @note UTF-8 adapter tkui_button_load_file; incorrect encoding returns an argument error.
 */
tkui_status tkui_button_load_file_utf8(tkui_widget *widget, const char *path);

/**
 * @brief Creates a button with TKUI_CLICK repeat; delay 500ms, interval 100ms.
 * @param parent Existing window, layout container or tab page. Must be non-null. The window
 *     owns the new widget.
 * @param text Non-null, NUL-terminated UTF-8 text. The library copies the text.
 * @return A new widget owned by the window tree, or NULL on error. Get the error using
 *     tkui_app_last_status.
 * @note UTF-8 adapter tkui_repeat_button; incorrect encoding returns an argument error.
 */
tkui_widget *tkui_repeat_button_utf8(tkui_widget *parent, const char *text);

/**
 * @brief Creates a button-link; the transition is performed by the TKUI_CLICK user handler.
 * @param parent Existing window, layout container or tab page. Must be non-null. The window
 *     owns the new widget.
 * @param text Non-null, NUL-terminated UTF-8 text. The library copies the text.
 * @return A new widget owned by the window tree, or NULL on error. Get the error using
 *     tkui_app_last_status.
 * @note UTF-8 adapter tkui_hyperlink_button; incorrect encoding returns an argument error.
 */
tkui_widget *tkui_hyperlink_button_utf8(tkui_widget *parent, const char *text);

/**
 * @brief Creates a chevron button that opens the command menu.
 * @param parent Existing window, layout container or tab page. Must be non-null. The window
 *     owns the new widget.
 * @param text Non-null, NUL-terminated UTF-8 text. The library copies the text.
 * @return A new widget owned by the window tree, or NULL on error. Get the error using
 *     tkui_app_last_status.
 * @note UTF-8 adapter tkui_drop_down_button; incorrect encoding returns an error argument.
 */
tkui_widget *tkui_drop_down_button_utf8(tkui_widget *parent, const char *text);

/**
 * @brief Creates a button with the basic action TKUI_CLICK and a separate menu area.
 * @param parent Existing window, layout container or tab page. Must be non-null. The window
 *     owns the new widget.
 * @param text Non-null, NUL-terminated UTF-8 text. The library copies the text.
 * @return A new widget owned by the window tree, or NULL on error. Get the error using
 *     tkui_app_last_status.
 * @note UTF-8 adapter tkui_split_button; incorrect encoding returns an argument error.
 */
tkui_widget *tkui_split_button_utf8(tkui_widget *parent, const char *text);

/**
 * @brief Creates a two-position switch with a separate menu area.
 * @param parent Existing window, layout container or tab page. Must be non-null. The window
 *     owns the new widget.
 * @param text Non-null, NUL-terminated UTF-8 text. The library copies the text.
 * @note The basic action updates the bookmark, creates TKUI_CHANGE, then TKUI_CLICK. Selecting
 * a menu command creates only TKUI_MENU and saves the bookmark.
 * @return A new widget owned by the window tree, or NULL on error. Get the error using
 *     tkui_app_last_status.
 * @note UTF-8 adapter tkui_toggle_split_button; incorrect encoding returns an argument error.
 */
tkui_widget *tkui_toggle_split_button_utf8(tkui_widget *parent, const char *text);

/**
 * @brief Creates a switch button that is initially disabled.
 * @param parent Existing window, layout container or tab page. Must be non-null. The window
 *     owns the new widget.
 * @param text Non-null, NUL-terminated UTF-8 text. The library copies the text.
 * @note The user action updates the state, creates TKUI_CHANGE with tkui_check_state as value,
 * then TKUI_CLICK. The software setting does not create the event state.
 * @return A new widget owned by the window tree, or NULL on error. Get the error using
 *     tkui_app_last_status.
 * @note UTF-8 adapter tkui_toggle_button; incorrect encoding returns an argument error.
 */
tkui_widget *tkui_toggle_button_utf8(tkui_widget *parent, const char *text);

/**
 * @brief Adds a DropDownButton, SplitButton, or ToggleSplitButton menu command.
 * @param widget A button for the supported type of current thread; NULL is considered an error.
 * @param text Non-null, NUL-terminated UTF-8 text. The library copies the text.
 * @param data Optional item data. The library stores the pointer, and the caller retains
 *     ownership.
 * @return The index of the command or -1 on error; text is copied, data is borrowed.
 * @note The selection creates TKUI_MENU with the index in value, preserving the text and the button
 *     checkmark.
 * @note UTF-8 adapter tkui_button_add_command; incorrect encoding returns an argument error.
 */
int tkui_button_add_command_utf8(tkui_widget *widget, const char *text, void *data);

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
 * @note UTF-8 adapter tkui_button_get_command_text; incorrect encoding returns an argument error.
 */
size_t tkui_button_get_command_text_utf8(const tkui_widget *widget,
                                         int index,
                                         char *buffer,
                                         size_t capacity);

/**
 * @brief Creates the initially unflagged caption flag.
 * @param parent An existing window, placement, or tab content; NULL is not allowed. The window
 *     takes ownership of the new item.
 * @param text Signature in UTF-8 with a terminating NUL; NULL is not allowed.
 * @return A checkbox pointer or NULL on error.
 * @note By default, the checkbox is binary. With three_state, the user loop is: UNCHECKED →
 * CHECKED → INDETERMINATE → UNCHECKED. TKUI_CHANGE passes the new tkui_check_state to value.
 * The software setup does not create the event state.
 * @note UTF-8 adapter tkui_checkbox; incorrect encoding returns an argument error.
 */
tkui_widget *tkui_checkbox_utf8(tkui_widget *parent, const char *text);

/**
 * @brief Creates an initially disabled switch with a header and On/Off captions.
 * @param parent An existing window, placement, or tab content; NULL is not allowed. The window
 *     takes ownership of the new item.
 * @param header UTF-8 header; empty string hides the header line, NULL is not allowed.
 * @return A switch pointer or NULL on error.
 * @note tkui_set_text sets the title. Empty status caption hides the text on the right. Mouse
 * and release of Space switches the status to TKUI_CHANGE and value equal to 0 or 1. Program
 * settings and tkui_set_checked do not create events.
 * @note UTF-8 adapter tkui_toggle_switch; incorrect encoding returns an argument error.
 */
tkui_widget *tkui_toggle_switch_utf8(tkui_widget *parent, const char *header);

/**
 * @brief Copy the caption of the enabled state; empty string hides the caption, NULL is not
 *     allowed.
 * @param widget The TKUI_TOGGLE_SWITCH switch of the current thread; NULL is considered an error.
 * @param content The state caption to be copied in UTF-8 with a terminating NUL; NULL is not
 *     allowed.
 * @return TKUI_OK on success, or an error code.
 * @note UTF-8 adapter tkui_toggle_switch_set_on_content; incorrect encoding returns an argument
 *     error.
 */
tkui_status tkui_toggle_switch_set_on_content_utf8(tkui_widget *widget, const char *content);

/**
 * @brief Copy the caption of the disabled state; empty string hides the caption, NULL is not
 *     allowed.
 * @param widget The TKUI_TOGGLE_SWITCH switch of the current thread; NULL is considered an error.
 * @param content The state caption to be copied in UTF-8 with a terminating NUL; NULL is not
 *     allowed.
 * @return TKUI_OK on success, or an error code.
 * @note UTF-8 adapter tkui_toggle_switch_set_off_content; incorrect encoding returns an argument
 *     error.
 */
tkui_status tkui_toggle_switch_set_off_content_utf8(tkui_widget *widget, const char *content);

/**
 * @brief Reads the caption of the on state and returns the required capacity with zero.
 * @param widget The TKUI_TOGGLE_SWITCH switch of the current thread; NULL is considered an error.
 * @param buffer Caller-owned UTF-8 output buffer, or NULL to query the required size.
 * @param capacity Buffer capacity in bytes, including the terminating NUL. Ignored when buffer is
 *     NULL.
 * @return Required size in bytes, including the terminating NUL, or 0 on error. An undersized
 *     buffer is left unchanged.
  * @note Leaves buffer unchanged if its capacity is insufficient.
 * @note UTF-8 adapter tkui_toggle_switch_get_on_content; incorrect encoding returns an argument
 *     error.
 */
size_t tkui_toggle_switch_get_on_content_utf8(const tkui_widget *widget,
                                              char *buffer,
                                              size_t capacity);

/**
 * @brief Reads the off state caption and returns the required capacity with zero.
 * @param widget The TKUI_TOGGLE_SWITCH switch of the current thread; NULL is considered an error.
 * @param buffer Caller-owned UTF-8 output buffer, or NULL to query the required size.
 * @param capacity Buffer capacity in bytes, including the terminating NUL. Ignored when buffer is
 *     NULL.
 * @return Required size in bytes, including the terminating NUL, or 0 on error. An undersized
 *     buffer is left unchanged.
  * @note Leaves buffer unchanged if its capacity is insufficient.
 * @note UTF-8 adapter tkui_toggle_switch_get_off_content; incorrect encoding returns an argument
 *     error.
 */
size_t tkui_toggle_switch_get_off_content_utf8(const tkui_widget *widget,
                                               char *buffer,
                                               size_t capacity);

/**
 * @brief Creates an initially unselected radio button with a caption.
 * @param parent An existing window, placement, or tab content; NULL is not allowed. The window
 *     takes ownership of the new item.
 * @param text Signature in UTF-8 with a terminating NUL; NULL is not allowed.
 * @return Radio button pointer or NULL on error.
 * @note By default, group 0 associates radio buttons with one immediate parent. A positive
 * identifier associates radio buttons of a single window regardless of nesting. Selecting
 * unchecks the other radio buttons in the group, including hidden and disabled radio buttons.
 * Mouse and space select an option; arrows switch between available visible options in a
 * circle. Tab visits the selected available option or the first available option if there is no
 * such option. TKUI_CHANGE with a value of 1 only takes the radio button newly selected by the
 * user; re-selecting and unchecking the other options does not create events.
 * @note UTF-8 adapter tkui_radio_button; incorrect encoding returns an argument error.
 */
tkui_widget *tkui_radio_button_utf8(tkui_widget *parent, const char *text);

/**
 * @brief Adds a copy of the UTF-8 text; data is retained without transferring ownership.
 * @param widget A non-null TKUI_COMBO_BOX owned by the current thread.
 * @param text Non-null, NUL-terminated UTF-8 text. The library copies the text.
 * @param data Optional item data. The library stores the pointer, and the caller retains
 *     ownership.
 * @return TKUI_OK on success, or an error code.
 * @note UTF-8 adapter tkui_combo_box_add_item; incorrect encoding returns an argument error.
 */
tkui_status tkui_combo_box_add_item_utf8(tkui_widget *widget, const char *text, void *data);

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
 * @note UTF-8 adapter tkui_combo_box_insert_item; incorrect encoding returns an argument error.
 */
tkui_status tkui_combo_box_insert_item_utf8(tkui_widget *widget,
                                            int index,
                                            const char *text,
                                            void *data);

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
 * @note UTF-8 adapter tkui_combo_box_get_item_text; incorrect encoding returns an argument error.
 */
size_t tkui_combo_box_get_item_text_utf8(const tkui_widget *widget,
                                         int index,
                                         char *buffer,
                                         size_t capacity);

/**
 * @brief Replaces the copied text of the item without changing the index and TKUI_CHANGE event.
 * @param widget A non-null TKUI_COMBO_BOX owned by the current thread.
 * @param index Zero-based item index. Must be less than the item count.
 * @param text Non-null, NUL-terminated UTF-8 text. The library copies the text.
 * @return TKUI_OK on success, or an error code.
 * @note UTF-8 adapter tkui_combo_box_set_item_text; incorrect encoding returns an argument error.
 */
tkui_status tkui_combo_box_set_item_text_utf8(tkui_widget *widget, int index, const char *text);

/**
 * @brief Returns the index of the first exact UTF-8 match, case sensitive or -1.
 * @param widget A non-null TKUI_COMBO_BOX owned by the current thread.
 * @param text A complete UTF-8 string with a terminating NUL is required; NULL is not allowed.
 * @return The index of the first exact match is either case-sensitive UTF-8 or -1.
 * @note UTF-8 adapter tkui_combo_box_find_text; incorrect encoding returns an argument error.
 */
int tkui_combo_box_find_text_utf8(const tkui_widget *widget, const char *text);

/**
 * @brief Specifies the UTF-8 tooltip displayed at index -1.
 * @param widget A non-null TKUI_COMBO_BOX owned by the current thread.
 * @param text Copyable hint of empty field in UTF-8 with a terminating NUL; NULL is not allowed.
 * @return TKUI_OK on success, or an error code.
 * @note UTF-8 adapter tkui_combo_box_set_placeholder; incorrect encoding returns an argument error.
 */
tkui_status tkui_combo_box_set_placeholder_utf8(tkui_widget *widget, const char *text);

/**
 * @brief Reads the UTF-8 text hint; the text writing rules match get_item_text.
 * @param widget A non-null TKUI_COMBO_BOX owned by the current thread.
 * @param buffer Caller-owned UTF-8 output buffer, or NULL to query the required size.
 * @param capacity Buffer capacity in bytes, including the terminating NUL. Ignored when buffer is
 *     NULL.
 * @return Required size in bytes, including the terminating NUL, or 0 on error. An undersized
 *     buffer is left unchanged.
  * @note Leaves buffer unchanged if its capacity is insufficient.
 * @note UTF-8 adapter tkui_combo_box_get_placeholder; incorrect encoding returns an argument error.
 */
size_t tkui_combo_box_get_placeholder_utf8(const tkui_widget *widget,
                                           char *buffer,
                                           size_t capacity);

/**
 * @brief Adds a text paragraph and a borrowed data index.
 * @param widget A non-null TKUI_LIST_BOX owned by the current thread.
 * @param text Non-null, NUL-terminated UTF-8 text. The library copies the text.
 * @param data Optional item data. The library stores the pointer, and the caller retains
 *     ownership.
 * @return TKUI_OK on success, or an error code.
 * @note UTF-8 adapter tkui_list_box_add_item; incorrect encoding returns an argument error.
 */
tkui_status tkui_list_box_add_item_utf8(tkui_widget *widget, const char *text, void *data);

/**
 * @brief Inserts an item; the index is limited to the range 0 to count.
 * @param widget A non-null TKUI_LIST_BOX owned by the current thread.
 * @param index Insert point from zero; out-of-range values are limited to 0 and the current
 *     number of points.
 * @param text Non-null, NUL-terminated UTF-8 text. The library copies the text.
 * @param data Optional item data. The library stores the pointer, and the caller retains
 *     ownership.
 * @return TKUI_OK on success, or an error code.
 * @note UTF-8 adapter tkui_list_box_insert_item; incorrect encoding returns an argument error.
 */
tkui_status tkui_list_box_insert_item_utf8(tkui_widget *widget,
                                           int index,
                                           const char *text,
                                           void *data);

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
 * @note UTF-8 adapter tkui_list_box_get_item_text; incorrect encoding returns an argument error.
 */
size_t tkui_list_box_get_item_text_utf8(const tkui_widget *widget,
                                        int index,
                                        char *buffer,
                                        size_t capacity);

/**
 * @brief Replaces the copied paragraph caption.
 * @param widget A non-null TKUI_LIST_BOX owned by the current thread.
 * @param index Zero-based item index. Must be less than the item count.
 * @param text Non-null, NUL-terminated UTF-8 text. The library copies the text.
 * @return TKUI_OK on success, or an error code.
 * @note UTF-8 adapter tkui_list_box_set_item_text; incorrect encoding returns an argument error.
 */
tkui_status tkui_list_box_set_item_text_utf8(tkui_widget *widget, int index, const char *text);

/**
 * @brief Looks for the exact caption; returns the first index or -1.
 * @param widget A non-null TKUI_LIST_BOX owned by the current thread.
 * @param text A complete UTF-8 string with a terminating NUL is required; NULL is not allowed.
 * @return The index of the first exact match is either -1 without match or with error.
 * @note UTF-8 adapter tkui_list_box_find_text; incorrect encoding returns an argument error.
 */
int tkui_list_box_find_text_utf8(const tkui_widget *widget, const char *text);

/**
 * @brief Reads the caption according to the rules of tkui_get_text(); error returns 0.
 * @param widget The TKUI_BREADCRUMB_BAR path of the current thread; NULL is considered an error.
 * @param index The base index of the item from zero, including hidden items.
 * @param buffer Caller-owned UTF-8 output buffer, or NULL to query the required size.
 * @param capacity Buffer capacity in bytes, including the terminating NUL. Ignored when buffer is
 *     NULL.
 * @return Required size in bytes, including the terminating NUL, or 0 on error. An undersized
 *     buffer is left unchanged.
 * @note UTF-8 adapter tkui_breadcrumb_bar_get_item_text; incorrect encoding returns an argument
 *     error.
 */
size_t tkui_breadcrumb_bar_get_item_text_utf8(const tkui_widget *widget,
                                              int index,
                                              char *buffer,
                                              size_t capacity);

/**
 * @brief Specifies the Windows locale name, for example L"ru-RU"; NULL selects the system locale.
 * @param widget The TKUI_CALENDAR of the current thread; NULL is considered an error.
 * @param locale The Windows locale name to be copied in UTF-8, for example L"ru-RU"; NULL
 *     selects the system locale.
 * @return TKUI_OK on success, or an error code.
 * @note UTF-8 adapter tkui_calendar_set_locale; incorrect encoding returns an argument error.
 */
tkui_status tkui_calendar_set_locale_utf8(tkui_widget *widget, const char *locale);

/**
 * @brief Copy the locale name; an empty string indicates system configuration.
 * @param widget The TKUI_CALENDAR of the current thread; NULL is considered an error.
 * @param buffer Caller-owned UTF-8 output buffer, or NULL to query the required size.
 * @param capacity Buffer capacity in bytes, including the terminating NUL. Ignored when buffer is
 *     NULL.
 * @return Required size in bytes, including the terminating NUL, or 0 on error. An undersized
 *     buffer is left unchanged.
  * @note Leaves buffer unchanged if its capacity is insufficient.
 * @note UTF-8 adapter tkui_calendar_get_locale; incorrect encoding returns an error argument.
 */
size_t tkui_calendar_get_locale_utf8(const tkui_widget *widget, char *buffer, size_t capacity);

/**
 * @brief Sets the Windows locale of the date; NULL selects the user locale. Gregorian calendar.
 * @param widget The CalendarDatePicker or DatePicker component of the current thread; NULL is
 *     not allowed, ownership does not change.
 * @param locale The Windows locale name to be copied, UTF-8 with a terminating NUL, e.g.
 *     L"ru-RU"; NULL selects the user locale.
 * @return TKUI_OK on success, or a tkui_status error code.
 * @note UTF-8 adapter tkui_date_picker_set_locale; incorrect encoding returns an argument error.
 */
tkui_status tkui_date_picker_set_locale_utf8(tkui_widget *widget, const char *locale);

/**
 * @brief Copies the locale name; size includes zero, NULL/0 requests size.
 * @param widget The CalendarDatePicker or DatePicker component of the current thread; NULL is
 *     not allowed, ownership does not change.
 * @param buffer Caller-owned UTF-8 output buffer, or NULL to query the required size.
 * @param capacity Buffer capacity in bytes, including the terminating NUL. Ignored when buffer is
 *     NULL.
 * @return Required size in bytes, including the terminating NUL, or 0 on error. An undersized
 *     buffer is left unchanged.
 * @note UTF-8 adapter tkui_date_picker_get_locale; incorrect encoding returns an argument error.
 */
size_t tkui_date_picker_get_locale_utf8(const tkui_widget *widget, char *buffer, size_t capacity);

/**
 * @brief Specifies the copyable hint of the empty picker; NULL restores the default.
 * @param widget The CalendarDatePicker, DatePicker, or TimePicker component of the current
 *     thread; NULL is not allowed, ownership does not change.
 * @param text The copyable hint of an empty UTF-8 field with a terminating NUL; NULL restores
 *     the default hint.
 * @return TKUI_OK on success, or a tkui_status error code.
 * @note UTF-8 adapter tkui_picker_set_placeholder; incorrect encoding returns an argument error.
 */
tkui_status tkui_picker_set_placeholder_utf8(tkui_widget *widget, const char *text);

/**
 * @brief Copies the picker hint; size includes zero, NULL/0 requests size.
 * @param widget The CalendarDatePicker, DatePicker, or TimePicker component of the current
 *     thread; NULL is not allowed, ownership does not change.
 * @param buffer Caller-owned UTF-8 output buffer, or NULL to query the required size.
 * @param capacity Buffer capacity in bytes, including the terminating NUL. Ignored when buffer is
 *     NULL.
 * @return Required size in bytes, including the terminating NUL, or 0 on error. An undersized
 *     buffer is left unchanged.
 * @note UTF-8 adapter tkui_picker_get_placeholder; incorrect encoding returns an argument error.
 */
size_t tkui_picker_get_placeholder_utf8(const tkui_widget *widget, char *buffer, size_t capacity);

/**
 * @brief Adds a line with the copied caption and borrowed data.
 * @param widget A non-null TKUI_LIST_VIEW owned by the current thread.
 * @param text Non-null, NUL-terminated UTF-8 text. The library copies the text.
 * @param data Optional item data. The library stores the pointer, and the caller retains
 *     ownership.
 * @return TKUI_OK on success, or an error code.
 * @note UTF-8 adapter tkui_list_view_add_item; incorrect encoding returns an argument error.
 */
tkui_status tkui_list_view_add_item_utf8(tkui_widget *widget, const char *text, void *data);

/**
 * @brief Inserts a string; the index is limited to the range 0 to count.
 * @param widget A non-null TKUI_LIST_VIEW owned by the current thread.
 * @param index Insert point from zero; out-of-range values are limited to 0 and the current
 *     number of points.
 * @param text Non-null, NUL-terminated UTF-8 text. The library copies the text.
 * @param data Optional item data. The library stores the pointer, and the caller retains
 *     ownership.
 * @return TKUI_OK on success, or an error code.
 * @note UTF-8 adapter tkui_list_view_insert_item; incorrect encoding returns an argument error.
 */
tkui_status tkui_list_view_insert_item_utf8(tkui_widget *widget,
                                            int index,
                                            const char *text,
                                            void *data);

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
 * @note UTF-8 adapter tkui_list_view_get_item_text; incorrect encoding returns an argument error.
 */
size_t tkui_list_view_get_item_text_utf8(
    const tkui_widget *widget, int index, int column, char *buffer, size_t capacity);

/**
 * @brief Atomically replaces the copied cell text without the TKUI_CHANGE event.
 * @param widget A non-null TKUI_LIST_VIEW owned by the current thread.
 * @param index Zero-based item index. Must be less than the item count.
 * @param column Column number from zero; column 0 is available without added headers.
 * @param text Non-null, NUL-terminated UTF-8 text. The library copies the text.
 * @return TKUI_OK on success, or an error code.
 * @note UTF-8 adapter tkui_list_view_set_item_text; incorrect encoding returns an argument error.
 */
tkui_status tkui_list_view_set_item_text_utf8(tkui_widget *widget,
                                              int index,
                                              int column,
                                              const char *text);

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
 * @note UTF-8 adapter tkui_list_view_find_text; incorrect encoding returns an argument error.
 */
int tkui_list_view_find_text_utf8(const tkui_widget *widget, int column, const char *text);

/**
 * @brief Adds a column; width from 1 to 16000 dot, text is copied.
 * @param widget A non-null TKUI_LIST_VIEW owned by the current thread.
 * @param text Non-null, NUL-terminated UTF-8 text. The library copies the text.
 * @param width Column width at points from 1 to 16000.
 * @param alignment Horizontal alignment of the heading and cells from tkui_text_align.
 * @return TKUI_OK on success, or an error code.
 * @note UTF-8 adapter tkui_list_view_add_column; incorrect encoding returns an argument error.
 */
tkui_status tkui_list_view_add_column_utf8(tkui_widget *widget,
                                           const char *text,
                                           int width,
                                           tkui_text_align alignment);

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
 * @note UTF-8 adapter tkui_list_view_get_column_text; incorrect encoding returns an argument error.
 */
size_t tkui_list_view_get_column_text_utf8(const tkui_widget *widget,
                                           int column,
                                           char *buffer,
                                           size_t capacity);

/**
 * @brief Atomically replaces the header without changing the rows, selection, and sorting.
 * @param widget A non-null TKUI_LIST_VIEW owned by the current thread.
 * @param column Column number from zero; column 0 is available without added headers.
 * @param text Non-null, NUL-terminated UTF-8 text. The library copies the text.
 * @return TKUI_OK on success, or an error code.
 * @note UTF-8 adapter tkui_list_view_set_column_text; incorrect encoding returns an argument error.
 */
tkui_status tkui_list_view_set_column_text_utf8(tkui_widget *widget, int column, const char *text);

/**
 * @brief Adds the last child node; returns an identifier or -1 on error.
 * @param widget A non-null TKUI_TREE_VIEW owned by the current thread.
 * @param parent_item_id The identifier of the parent node; -1 indicates the invisible root of the
 *     tree.
 * @param text Non-null, NUL-terminated UTF-8 text. The library copies the text.
 * @param data Optional item data. The library stores the pointer, and the caller retains
 *     ownership.
 * @return Persistent identifier of the new host or -1 on error.
 * @note UTF-8 adapter tkui_tree_view_add_item; incorrect encoding returns an argument error.
 */
int tkui_tree_view_add_item_utf8(tkui_widget *widget,
                                 int parent_item_id,
                                 const char *text,
                                 void *data);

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
 * @note UTF-8 adapter tkui_tree_view_insert_item; incorrect encoding returns an argument error.
 */
int tkui_tree_view_insert_item_utf8(
    tkui_widget *widget, int parent_item_id, int before_item_id, const char *text, void *data);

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
 * @note UTF-8 adapter tkui_tree_view_get_item_text; incorrect encoding returns an argument error.
 */
size_t tkui_tree_view_get_item_text_utf8(const tkui_widget *widget,
                                         int item_id,
                                         char *buffer,
                                         size_t capacity);

/**
 * @brief Copy the new node caption and update its image.
 * @param widget A non-null TKUI_TREE_VIEW owned by the current thread.
 * @param item_id A non-changeable host identifier; must belong to this tree.
 * @param text Non-null, NUL-terminated UTF-8 text. The library copies the text.
 * @return TKUI_OK on success, or an error code.
 * @note UTF-8 adapter tkui_tree_view_set_item_text; incorrect encoding returns an argument error.
 */
tkui_status tkui_tree_view_set_item_text_utf8(tkui_widget *widget, int item_id, const char *text);

/**
 * @brief Finds an exact match of the text among the immediate children of parent_item_id.
 * @param widget A non-null TKUI_TREE_VIEW owned by the current thread.
 * @param parent_item_id The identifier of the parent node; -1 indicates the invisible root of the
 *     tree.
 * @param text A complete UTF-8 string with a terminating NUL is required; NULL is not allowed.
 * @return The identifier of the first matched child is either -1 without a match or an error.
 * @note UTF-8 adapter tkui_tree_view_find_text; incorrect encoding returns an argument error.
 */
int tkui_tree_view_find_text_utf8(const tkui_widget *widget, int parent_item_id, const char *text);

/**
 * @brief Creates a single-line system text field.
 * @param parent An existing window, placement, or tab content; NULL is not allowed. The window
 *     takes ownership of the new item.
 * @param text Starting text in UTF-8 with a terminating NUL; NULL is not allowed.
 * @return Pointer to input field or NULL on error.
 * @note UTF-8 adapter tkui_edit_line; incorrect encoding returns an argument error.
 */
tkui_widget *tkui_edit_line_utf8(tkui_widget *parent, const char *text);

/**
 * @brief Assigns a hint to an empty system field without changing the value.
 * @param widget A non-null TKUI_NUMBER_BOX owned by the current thread.
 * @param text Copyable hint of empty field in UTF-8 with a terminating NUL; NULL is not allowed.
 * @return TKUI_OK on success, or an error code.
 * @note UTF-8 adapter tkui_number_box_set_placeholder; incorrect encoding returns an argument
 *     error.
 */
tkui_status tkui_number_box_set_placeholder_utf8(tkui_widget *widget, const char *text);

/**
 * @brief Copy the hint of an empty number field.
 * @param widget A non-null TKUI_NUMBER_BOX owned by the current thread.
 * @param buffer Caller-owned UTF-8 output buffer, or NULL to query the required size.
 * @param capacity Buffer capacity in bytes, including the terminating NUL. Ignored when buffer is
 *     NULL.
 * @return Required size in bytes, including the terminating NUL, or 0 on error. An undersized
 *     buffer is left unchanged.
  * @note Leaves buffer unchanged if its capacity is insufficient.
 * @note UTF-8 adapter tkui_number_box_get_placeholder; incorrect encoding returns an argument
 *     error.
 */
size_t tkui_number_box_get_placeholder_utf8(const tkui_widget *widget,
                                            char *buffer,
                                            size_t capacity);

/**
 * @brief Assigns the hint of an empty field in UTF-8 without changing its text and events.
 * @param widget A non-null TKUI_EDIT_LINE owned by the current thread.
 * @param text Copyable hint of empty field in UTF-8 with a terminating NUL; NULL is not allowed.
 * @return TKUI_OK on success, or an error code.
 * @note UTF-8 adapter tkui_edit_line_set_placeholder; incorrect encoding returns an argument error.
 */
tkui_status tkui_edit_line_set_placeholder_utf8(tkui_widget *widget, const char *text);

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
 * @note UTF-8 adapter tkui_edit_line_get_placeholder; incorrect encoding returns an argument error.
 */
size_t tkui_edit_line_get_placeholder_utf8(const tkui_widget *widget,
                                           char *buffer,
                                           size_t capacity);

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
 * @note UTF-8 adapter tkui_edit_line_get_selected_text; incorrect encoding returns an argument
 *     error.
 */
size_t tkui_edit_line_get_selected_text_utf8(const tkui_widget *widget,
                                             char *buffer,
                                             size_t capacity);

/**
 * @brief Replaces the selection or inserts text at the cart with the ability to undo the change.
 * @param widget A non-null TKUI_EDIT_LINE owned by the current thread.
 * @param text Non-null, NUL-terminated UTF-8 text. The library copies the text.
 * @return TKUI_OK on success, or an error code.
 * @note The edit command creates TKUI_CHANGE; respects max_length, read_only, and disabled
 * state. NULL text is not allowed. Empty text deletes the selection.
 * @note UTF-8 adapter tkui_edit_line_replace_selection; incorrect encoding returns an argument
 *     error.
 */
tkui_status tkui_edit_line_replace_selection_utf8(tkui_widget *widget, const char *text);

/**
 * @brief Copy new element text and update window size.
 * @param widget The item whose text you want to change.
 * @param text Text in UTF-8 with a terminating NUL; NULL is not allowed.
 * @return TKUI_OK on success or reason for failure.
 * @note For a drop-down list, selects the first item with exactly the same text and creates
 * TKUI_CHANGE when changing the selection; if no match is found, returns TKUI_ERROR_ARGUMENT.
 * For an editable list, compares case-insensitively; keeps its string with an index of -1. For
 * the remaining items, no TKUI_CHANGE event is created.
 * @note UTF-8 adapter tkui_set_text; incorrect encoding returns an argument error.
 */
tkui_status tkui_set_text_utf8(tkui_widget *widget, const char *text);

/**
 * @brief Copy the current text to UTF-8 or specify the required memory.
 * @param widget An item; for the input field, the current text of the system window is read.
 *     For a normal list, the text of the current item or an empty string with index -1 is read.
 *     For an editable list, the current string of the system field is read, including its own
 *     string.
 * @param buffer Caller-owned UTF-8 output buffer, or NULL to query the required size.
 * @param capacity Buffer capacity in bytes, including the terminating NUL. Ignored when buffer is
 *     NULL.
 * @return Required size in bytes, including the terminating NUL, or 0 on error. An undersized
 *     buffer is left unchanged.
  * @note If there is not enough space, the contents of the area remain unchanged.
 * @note UTF-8 adapter tkui_get_text; incorrect encoding returns an argument error.
 */
size_t tkui_get_text_utf8(const tkui_widget *widget, char *buffer, size_t capacity);

/**
 * @brief Saves or clears the field's general validation message.
 * @param widget The active component of the current thread; NULL is not allowed.
 * @param message The copy string is UTF-8; NULL and empty strings solve the error.
 * @return TKUI_OK on success or argument, thread, or memory error; fail preserves.
 * @note The message is kept until explicit clearing, including subsequent checks and changes to
 * the text. A non-empty message rejects tkui_validate even when event.cancel == 0. Clearing
 * also cancels the previous reject with cancel. The built-in reject is removed by the next
 * successful check or resetting of the rules. Change and check events are not created.
 * @note UTF-8 adapter tkui_set_validation_error; incorrect encoding returns an argument error.
 */
tkui_status tkui_set_validation_error_utf8(tkui_widget *widget, const char *message);

/**
 * @brief Reads a manual message or a built-in refusal message according to the tkui_get_text rules.
 * @param widget The active component of the current thread; NULL is not allowed.
 * @param buffer Caller-owned UTF-8 output buffer, or NULL to query the required size.
 * @param capacity Buffer capacity in bytes, including the terminating NUL. Ignored when buffer is
 *     NULL.
 * @return Required size in bytes, including the terminating NUL, or 0 on error. An undersized
 *     buffer is left unchanged.
 * @note UTF-8 adapter tkui_get_validation_error; incorrect encoding returns an argument error.
 */
size_t tkui_get_validation_error_utf8(const tkui_widget *widget, char *buffer, size_t capacity);

/**
 * @brief Specifies the popup tooltip that appears when the pointer is held over an item.
 * @param widget Any active interface element, including a placement area or window.
 * @param text Copy text in UTF-8; NULL or empty string removes the hint.
 * @return TKUI_OK on success or reason for failure; on failure, the previous hint is retained.
 * @note The text of the element, the placement and TKUI_CHANGE are not changed.
 * @note UTF-8 adapter tkui_set_tooltip; incorrect encoding returns an argument error.
 */
tkui_status tkui_set_tooltip_utf8(tkui_widget *widget, const char *text);

/**
 * @brief Reads the UTF-8 pop-up tooltip or informs the required memory.
 * @param widget The active interface element.
 * @param buffer Caller-owned UTF-8 output buffer, or NULL to query the required size.
 * @param capacity Buffer capacity in bytes, including the terminating NUL. Ignored when buffer is
 *     NULL.
 * @return Required size in bytes, including the terminating NUL, or 0 on error. An undersized
 *     buffer is left unchanged.
  * @note If there is not enough space, the contents of the area remain unchanged.
 * @note UTF-8 adapter tkui_get_tooltip; incorrect encoding returns an argument error.
 */
size_t tkui_get_tooltip_utf8(const tkui_widget *widget, char *buffer, size_t capacity);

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
 * @note UTF-8 adapter tkui_slider_get_tick_label; incorrect encoding returns an argument error.
 */
size_t tkui_slider_get_tick_label_utf8(const tkui_widget *widget,
                                       int index,
                                       char *buffer,
                                       size_t capacity);

#ifdef __cplusplus
}
#endif
#include "tkui_utf8_types.h"
#endif
