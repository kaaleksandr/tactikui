/** @file tkui_utf8_types.h @brief Structures, events, and external UTF-8 models. */
#ifndef TACTIK_TKUI_UTF8_TYPES_H
#define TACTIK_TKUI_UTF8_TYPES_H
#include "tui.h"
#include "tkui_unicode.h"
#ifdef __cplusplus
extern "C"
{
#endif

/** @brief The size of the font name in bytes with zero; the backend allows up to 63 UTF-16 units. */
#define TKUI_FONT_FAMILY_UTF8_CAPACITY (TKUI_FONT_FAMILY_CAPACITY * 3)

/** @brief tkui_content_dialog_options with UTF-8 text; other restrictions are retained. */
typedef struct tkui_content_dialog_options_utf8
{
    /** @brief Borrowed UTF-8 header; NULL or empty string hide the header. */
    const char *title;
    /** @brief Required non-empty UTF-8 content borrowed before return. */
    const char *content;
    /** @brief The caption of the main action; NULL or an empty string hides the button. */
    const char *primary_button_text;
    /** @brief The caption of the additional action; NULL or an empty string hide the button. */
    const char *secondary_button_text;
    /** @brief Mandatory non-blank secure seal caption borrowed before return. */
    const char *close_button_text;
    /** @brief Button getting Enter outside buttons and accent layout. */
    tkui_content_dialog_button default_button;
} tkui_content_dialog_options_utf8;

/** @brief Variant of tkui_file_dialog_filter with UTF-8 text; other restrictions are retained. */
typedef struct tkui_file_dialog_filter_utf8
{
    /** @brief The filter caption in the list of available file types. */
    const char *name;
    /** @brief Name masks separated by semicolon. */
    const char *pattern;
} tkui_file_dialog_filter_utf8;

/** @brief The tkui_file_dialog_options option with UTF-8 text; other restrictions are retained. */
typedef struct tkui_file_dialog_options_utf8
{
    /** @brief Select a file, save path, or folder. */
    tkui_file_dialog_mode mode;
    /** @brief The title of the selection window. */
    const char *title;
    /** @brief The folder to open when starting the selection. */
    const char *initial_directory;
    /** @brief The initial contents of the filename field. */
    const char *initial_file_name;
    /** @brief Extension to save without a starting point. */
    const char *default_extension;
    /** @brief The caption of the confirmation button. */
    const char *accept_label;
    /** @brief Borrowed filter array; NULL allowed if filter_count == 0. */
    const tkui_file_dialog_filter_utf8 *filters;
    /** @brief The number of filters is 0 to 128; only 0 if a folder is selected. */
    size_t filter_count;
    /** @brief The initial filter index from zero; if the array is empty, only 0. */
    unsigned filter_index;
    /** @brief The bit combination tkui_file_dialog_flag; unknown bits are not allowed. */
    unsigned flags;
} tkui_file_dialog_options_utf8;

/** @brief Variant of tkui_file_selection with UTF-8 text; other restrictions are retained. */
typedef struct tkui_file_selection_utf8
{
    /** @brief An array of selected absolute paths belonging to the result. */
    char **paths;
    /** @brief The number of paths selected. */
    size_t path_count;
    /** @brief The number of the filter used from zero. */
    unsigned filter_index;
} tkui_file_selection_utf8;

/** @brief tkui_font_dialog_options option with UTF-8 text; other restrictions are retained. */
typedef struct tkui_font_dialog_options_utf8
{
    /**
     * @brief UTF-8 family with zero ending; empty name selects the theme family. The dialog
     * allows no more than 31 UTF-16 units after conversion without a zero ending.
     */
    char font_family[TKUI_FONT_FAMILY_UTF8_CAPACITY];
    /** @brief Size from 1 to 96 DIP; 0 selects the theme size. The result is rounded to the nearest whole DIP. */
    int font_size;
    /** @brief Saturation from 1 to 1000; 0 selects normal drawing (400). */
    int font_weight;
    /** @brief Italic: 0 or 1. */
    int font_italic;
    /** @brief Underline: 0 or 1. */
    int font_underline;
    /** @brief Highlight: 0 or 1. */
    int font_strikeout;
    /** @brief Text color 0x00RRGGBB, updated only after confirmation. */
    tkui_color color;
} tkui_font_dialog_options_utf8;

/** @brief Variant of tkui_menu_item with UTF-8 text; other restrictions are retained. */
typedef struct tkui_menu_item_utf8
{
    /** @brief Item designation; the type cannot be changed after addition. */
    tkui_menu_item_kind kind;
    /** @brief The UTF-8 caption to be copied with a terminating NUL; NULL means an empty string. */
    const char *text;
    /** @brief The UTF-8 icon text to be copied; NULL means no icon. */
    const char *icon_text;
    /** @brief The UTF-8 caption to be copied; NULL means no caption. */
    const char *shortcut_text;
    /** @brief The value of the TKUI_MENU event; does not have to be the item identifier. */
    int command_id;
    /** @brief A non-zero value allows the selection of an item; a separator cannot be selected. */
    int enabled;
    /** @brief A non-zero value is marked as CHECK or RADIO; for other types, it is ignored. */
    int checked;
    /** @brief A RADIO mutually exclusive group among points with one parent. */
    int radio_group;
    /** @brief Borrowing data from the command; the library does not release it. */
    void *data;
} tkui_menu_item_utf8;

/** @brief Variant of tkui_slider_tick with UTF-8 text; other restrictions are retained. */
typedef struct tkui_slider_tick_utf8
{
    /** @brief Position in units of the slider value; no intersection is drawn outside the range. */
    int value;
    /** @brief Copyable caption UTF-8; NULL or empty string leaves only a marks. */
    const char *label;
} tkui_slider_tick_utf8;

/** @brief Variant of tkui_theme with UTF-8 text; other restrictions are retained. */
typedef struct tkui_theme_utf8
{
    /** @brief The main background of the window is 0x00RRGGBB. */
    tkui_color background;
    /** @brief Background of controls and main surfaces. */
    tkui_color surface;
    /** @brief The primary color of the available text. */
    tkui_color text;
    /** @brief The color of secondary labels and tooltips. */
    tkui_color muted;
    /** @brief A decorative soft border; control_border is used for input. */
    tkui_color border;
    /** @brief The accent background of the main action, selection and active elements. */
    tkui_color accent;
    /** @brief Text and icons on accent background. */
    tkui_color accent_text;
    /** @brief The color of the guidance status. */
    tkui_color hover;
    /** @brief The color of the click status. */
    tkui_color pressed;
    /** @brief The color of disabled items. */
    tkui_color disabled;
    /** @brief The color of the keyboard focus marker. */
    tkui_color focus;
    /** @brief A non-empty UTF-8 font name with a zero inside the array; copied with the theme. */
    char font_family[TKUI_FONT_FAMILY_UTF8_CAPACITY];
    /** @brief Font size in dotted spaces from 1 to 96. */
    int font_size;
    /** @brief The standard spacing between elements at points from 0 to 256. */
    int spacing;
    /** @brief The normal height of the control element at the points 1 to 256. */
    int control_height;
    /** @brief The radius of rounding at the points 0 to 64. */
    int radius;
    /** @brief Surface of nested areas and pointing neutral buttons. */
    tkui_color surface_raised;
    /** @brief A distinct frame of the input element on its surface. */
    tkui_color control_border;
    /** @brief Saturation from 1 to 1000; 0 is compatible with normal drawing (400). */
    int font_weight;
    /** @brief Italic: 0 turns off, 1 turns on. */
    int font_italic;
    /** @brief Underscore: 0 turns off, 1 turns on. */
    int font_underline;
    /** @brief Highlighting: 0 turns off, 1 turns on. */
    int font_strikeout;
    /** @brief Field validation error color; in high contrast replaced by system color. */
    tkui_color error;
    /** @brief Optional success status color, zero uses the component default. */
    tkui_color success;
    /** @brief Optional panel outline composited on surface; zero uses the decorative border. */
    tkui_color panel_border;
    /** @brief Optional menu shortcut background, zero leaves the row background visible. */
    tkui_color shortcut_background;
    /** @brief Optional surface lighting, cleared in system high contrast. */
    tkui_surface_effect surface_effect;
} tkui_theme_utf8;

/** @brief tkui_style variant with UTF-8 text; other restrictions are retained. */
typedef struct tkui_style_utf8
{
    /** @brief The bit combination tkui_style_flag; only checked fields override the theme. */
    unsigned override_mask;
    /** @brief Custom background color for TKUI_STYLE_BACKGROUND. */
    tkui_color background;
    /** @brief Custom text color for TKUI_STYLE_TEXT. */
    tkui_color text;
    /** @brief Custom border color for TKUI_STYLE_BORDER. */
    tkui_color border;
    /** @brief The internal indentation in the conditional points from 0 to 1024 with TKUI_STYLE_PADDING. */
    int padding;
    /** @brief The font size in the dot range from 1 to 96 at TKUI_STYLE_FONT_SIZE. */
    int font_size;
    /** @brief The radius of rounding at the point of reference from 0 to 64 with TKUI_STYLE_RADIUS. */
    int radius;
    /**
     * @brief UTF-8 family with zero inside the array at TKUI_STYLE_FONT_FAMILY; an empty string
     * preserves the theme family. The array is copied along with the style.
     */
    char font_family[TKUI_FONT_FAMILY_UTF8_CAPACITY];
    /** @brief Saturation from 1 to 1000 or 0 for 400 with TKUI_STYLE_FONT_WEIGHT. */
    int font_weight;
    /** @brief Italic 0 or 1 for TKUI_STYLE_FONT_ITALIC. */
    int font_italic;
    /** @brief Underline 0 or 1 for TKUI_STYLE_FONT_UNDERLINE. */
    int font_underline;
    /** @brief Underline 0 or 1 for TKUI_STYLE_FONT_STRIKEOUT. */
    int font_strikeout;
} tkui_style_utf8;

/** @brief Variant of tkui_breadcrumb_item with UTF-8 text; other restrictions are retained. */
typedef struct tkui_breadcrumb_item_utf8
{
    /** @brief UTF-8 caption with a terminating NUL; NULL is not allowed. */
    const char *text;
    /** @brief User data; the library does not release it. */
    void *data;
} tkui_breadcrumb_item_utf8;

/** @brief Variant of tkui_drag_item with UTF-8 text; other restrictions are retained. */
typedef struct tkui_drag_item_utf8
{
    /** @brief A snapshot of UTF-8 text with zero; not NULL, ownership remains with the transfer session. */
    const char *text;
    /** @brief The source string index or the permanent node ID; does not update after model change. */
    int index;
    /** @brief The permanent ID of the external ListView record; its own rows and nodes have 0. */
    tkui_list_view_item_id item_id;
} tkui_drag_item_utf8;

/** @brief Variant of tkui_event with UTF-8 text; other restrictions are retained. */
typedef struct tkui_event_utf8
{
    /** @brief The action that calls the handler. */
    tkui_event_type type;
    /** @brief The element that created the event; the ownership remains with the window. */
    tkui_widget *source;
    /** @brief The value, number, ID or reason of TKUI_DIALOG_FINISHED/TKUI_EDITING_FINISHED. */
    int value;
    /** @brief Cancels the request; in the DRAG_COMPLETED events it reports the cancelled capture. */
    int cancel;
    /** @brief The selected calendar date if TKUI_CHANGE and TKUI_ACTIVATE; otherwise a null date. */
    tkui_date date;
    /** @brief The text of the input, command, or path point; available only during the handler. */
    const char *text;
    /** @brief Suppresses automatic selection of the item when TKUI_TEXT_SUBMITTED. */
    int handled;
    /** @brief The number of the line, tab, path item or menu/node ID when editing the tree; otherwise -1. */
    int index;
    /** @brief Borrowing data from a menu command or path item; for other events NULL. */
    void *data;
    /** @brief The TimePicker time selected when TKUI_CHANGE/TKUI_ACTIVATE; otherwise zero. */
    tkui_time time;
    /** @brief Availability of date/time in picker event; 0 for clearing and for other events. */
    int has_value;
    /** @brief Logical column for TKUI_CELL_*; not used for other events. */
    int column;
    /** @brief The constant external string ID for TKUI_CELL_* and TKUI_DATA_* source; otherwise 0. */
    tkui_list_view_item_id item_id;
    /** @brief TKUI_DATA_* source ID; 0 for other events; checked by find_widget. */
    tkui_widget_id drag_source_id;
    /** @brief The coordinates of TKUI_DATA_* in the client physical pixels of the source event. */
    int drag_x, drag_y;
    /** @brief The TKUI_DATA_* package is unchangeable for the entire processing time; the other events are NULL. */
    const tkui_drag_item_utf8 *drag_items;
    /** @brief Number of drag_items; not less than 1 in TKUI_DATA_*, 0 in other events. */
    int drag_item_count;
} tkui_event_utf8;

/** @brief Variant of tkui_list_view_data_source with UTF-8 text; other restrictions are retained. */
typedef struct tkui_list_view_data_source_utf8
{
    /** @brief Borrowing context of all functions; NULL supposed, library does not free it. */
    void *context;

    /**
     * @brief Returns the number of available rows without enumerating their contents.
     * @param context Borrowing context from the source; can be NULL.
     * @return Number of rows from 0 to INT_MAX; negative values violate the source contract.
     */
    int (*get_count)(void *context);

    /**
     * @brief Returns the persistent string identifier for the current index.
     * @param index Index from 0 to get_count() minus one.
     * @param context Borrowing context from the source; can be NULL.
     * @return A non-zero unique identifier; is retained when sorting and updating the record.
     */
    tkui_list_view_item_id (*get_id)(int index, void *context);

    /**
     * @brief Finds the current index of a persistent identifier without completely bypassing the
     *     ListView.
     * @param id The non-zero string identifier previously received from this source.
     * @param context Borrowing context from the source; can be NULL.
     * @return The index, the inverse of get_id(), or -1 if the record no longer exists.
     */
    int (*find_id)(tkui_list_view_item_id id, void *context);

    /**
     * @brief Provides the cell text for immediate reading or drawing.
     * @param index Index from 0 to get_count() minus one.
     * @param column Logical column from zero; 0 is available without added headers.
     * @param context Borrowing context from the source; can be NULL.
     * @return Borrowing UTF-8 text with a zero, valid until the next call of any function from
     *     the source; NULL indicates an empty cell. Ownership is not passed.
     */
    const char *(*get_text)(int index, int column, void *context);

    /**
     * @brief Provides optional user data strings.
     * @param index Index from 0 to get_count() minus one.
     * @param context Borrowing context from the source; can be NULL.
     * @return Borrowing data is either NULL; the library does not release it. Without function, it
     *     is NULL.
     */
    void *(*get_data)(int index, void *context);

    /**
     * @brief Performs optional text searches, including keyboard searches.
     * @param column Logical column from zero; 0 is available without added headers.
     * @param text Borrowing UTF-8 search text with zero; NULL is not allowed.
     * @param start Starting search index inclusive; after the end of the search, the search
     *     continues from zero.
     * @param prefix 0 requires an exact case-sensitive match; a non-zero value searches for a
     *     case-insensitive prefix.
     * @param context Borrowing context from the source; can be NULL.
     * @return The first matching index when bypassing start or -1 if not. Without this function
     *     the library does not scan the source and returns -1.
     */
    int (*find_text)(int column, const char *text, int start, int prefix, void *context);

    /**
     * @brief Optically rearranges the model in the order of the selected column.
     * @param column Logical column from zero; 0 is available without added headers.
     * @param order TKUI_LIST_VIEW_SORT_ASCENDING or TKUI_LIST_VIEW_SORT_DESCENDING.
     * @param context Borrowing context from the source; can be NULL.
     * @return TKUI_OK after successful sorting or error code; in case of error the model should
     *     retain the previous order and contents. Record IDs remain the same.
     * @note You can reset the model during this function, keeping it stable until returned. You
     *     cannot call refresh_data() from the function: ListView refreshes the state after
     *     return.
     */
    tkui_status (*sort)(int column, tkui_list_view_sort_order order, void *context);
} tkui_list_view_data_source_utf8;

/** @brief Owner snapshot of item; reset before first reading and clear. */
typedef struct tkui_menu_item_snapshot_utf8
{
    tkui_menu_item_utf8 item;
    void *storage;
} tkui_menu_item_snapshot_utf8;

/** @brief The owner snapshot of the event; the source components and data remain borrowed. */
typedef struct tkui_event_snapshot_utf8
{
    tkui_event_utf8 event;
    void *storage;
} tkui_event_snapshot_utf8;

/**
 * @brief Accepts an independent text snapshot of the event in the UI thread.
 * @param event Borrowed snapshot before return; cancel/handled controls the source event.
 * @param context Borrowed registration data; NULL is allowed.
 * @return Returns nothing; C++ exceptions and application removal are prohibited.
 */
typedef void (*tkui_event_fn_utf8)(tkui_event_utf8 *event, void *context);
/**
 * @brief Writes the confirmed cell of the external model.
 * @param id A non-zero string ID.
 * @param column A logical column from zero.
 * @param text Borrowed UTF-8 before return; not NULL.
 * @param context Borrowed context; NULL is allowed.
 * @return TKUI_OK after writing or error without model change.
 */
typedef tkui_status (*tkui_list_view_write_text_fn_utf8)(tkui_list_view_item_id id,
                                                         int column,
                                                         const char *text,
                                                         void *context);

/**
 * @brief Fills the UTF-8 theme with the standard layout.
 * @param theme Output structure; NULL is ignored.
 * @return Returns nothing; copies the colors, sizes and font name.
 */
void tkui_theme_light_utf8(tkui_theme_utf8 *theme);

/**
 * @brief Fills the UTF-8 theme with the standard layout.
 * @param theme Output structure; NULL is ignored.
 * @return Returns nothing; copies the colors, sizes and font name.
 */
void tkui_theme_dark_utf8(tkui_theme_utf8 *theme);

/**
 * @brief Fills the UTF-8 theme with the standard layout.
 * @param theme Output structure; NULL is ignored.
 * @return Returns nothing; copies the colors, sizes and font name.
 */
void tkui_theme_system_utf8(tkui_theme_utf8 *theme);

/**
 * @brief Fills the UTF-8 theme with the standard layout.
 * @param theme Output structure; NULL is ignored.
 * @return Returns nothing; copies the colors, sizes and font name.
 */
void tkui_theme_high_contrast_utf8(tkui_theme_utf8 *theme);

/**
 * @brief Creates a UTF-8 theme from a preset.
 * @param theme Requires exit; error retains previous contents.
 * @param preset Permitted preset.
 * @param mode Light, dark or system mode.
 * @return TKUI_OK or argument error.
 */
tkui_status tkui_theme_from_preset_utf8(tkui_theme_utf8 *theme,
                                        tkui_theme_preset preset,
                                        tkui_theme_mode mode);

/**
 * @brief Apply a theme with UTF-8 font name without changing the old layout on error.
 * @param app A required application of the current UI thread.
 * @param theme Required copyable subject; name not longer than 63 UTF-16 units.
 * @return TKUI_OK either argument, thread, or memory error.
 */
tkui_status tkui_app_set_theme_utf8(tkui_app *app, const tkui_theme_utf8 *theme);

/**
 * @brief Returns an independent copy of the assigned UTF-8 theme.
 * @param app Application or NULL for light theme.
 * @return Copy of the theme; with incorrect classic wchar_t, the structure is null and the app
 *     fails.
 */
tkui_theme_utf8 tkui_app_theme_utf8(const tkui_app *app);

/**
 * @brief Assigns a style with UTF-8 font name.
 * @param widget A required component of the UI thread; ownership is retained.
 * @param style Required copyable structure; unchecked font name is ignored.
 * @return TKUI_OK or error; the old style is retained.
 */
tkui_status tkui_set_style_utf8(tkui_widget *widget, const tkui_style_utf8 *style);

/**
 * @brief Returns a custom UTF-8 style with an independent value.
 * @param widget Component or NULL for a null style.
 * @return Copy of style; if access or encoding errors, the structure and application status are
 *     null.
 */
tkui_style_utf8 tkui_get_style_utf8(const tkui_widget *widget);

/**
 * @brief Creates an accessible command with empty UTF-8 captions.
 * @return Initial description; no memory allocated.
 */
tkui_menu_item_utf8 tkui_menu_item_default_utf8(void);

/**
 * @brief Copy the UTF-8 caption of the menu item with atomic saving on error.
 * @param menu A mandatory menu of the current UI thread.
 * @param parent_item_id Parent ID or -1 when adding; ID of existing item when replacing.
 * @param item Description required; strings are copied, data is borrowed.
 * @return New ID either -1 when added; TKUI_OK or error when replaced.
 */
int tkui_menu_add_item_utf8(tkui_widget *menu, int parent_item_id, const tkui_menu_item_utf8 *item);

/**
 * @brief Copy the UTF-8 caption of the menu item with atomic saving on error.
 * @param menu A mandatory menu of the current UI thread.
 * @param item_id Parent ID or -1 when adding; ID of existing item when replacing.
 * @param item Description required; strings are copied, data is borrowed.
 * @return New ID either -1 when added; TKUI_OK or error when replaced.
 */
tkui_status tkui_menu_set_item_utf8(tkui_widget *menu,
                                    int item_id,
                                    const tkui_menu_item_utf8 *item);

/**
 * @brief Releases the owner snapshot of the item and reset it.
 * @param snapshot Null or previously obtained snapshot; NULL and re-cleaning are allowed.
 * @return Returns nothing; the borrowed data is not released.
 */
void tkui_menu_item_snapshot_clear_utf8(tkui_menu_item_snapshot_utf8 *snapshot);

/**
 * @brief Gets an independent UTF-8 snapshot of the menu item.
 * @param menu Required UI thread menu; ownership is retained.
 * @param item_id The persistent ID of an existing item.
 * @param snapshot Requires a zero or previous snapshot; error preserves it.
 * @return TKUI_OK or error; successful result clear snapshot_clear.
 */
tkui_status tkui_menu_get_item_utf8(const tkui_widget *menu,
                                    int item_id,
                                    tkui_menu_item_snapshot_utf8 *snapshot);

/**
 * @brief Atomically replaces an array of elements with UTF-8 captions.
 * @param widget A required component of the appropriate type of current UI thread.
 * @param items Borrowed array; NULL allowed if count == 0.
 * @param count A non-negative number of elements; the rest of the constraints of the source
 *     function are preserved.
 * @return TKUI_OK or error; if error, the previous items are not changed.
 */
tkui_status tkui_slider_set_ticks_utf8(tkui_widget *widget,
                                       const tkui_slider_tick_utf8 *items,
                                       int count);

/**
 * @brief Atomically replaces an array of elements with UTF-8 captions.
 * @param widget A required component of the appropriate type of current UI thread.
 * @param items Borrowed array; NULL allowed if count == 0.
 * @param count A non-negative number of elements; the rest of the constraints of the source
 *     function are preserved.
 * @return TKUI_OK or error; if error, the previous items are not changed.
 */
tkui_status tkui_breadcrumb_bar_set_items_utf8(tkui_widget *widget,
                                               const tkui_breadcrumb_item_utf8 *items,
                                               int count);

/**
 * @brief Shows the topic dialog with UTF-8 captions.
 * @param app A required UI thread application.
 * @param owner Borrowing window of the same application or NULL.
 * @param options Required settings; strings are borrowed before return, content/close are required.
 * @return The selected action is either NONE when closing or error; cause in the app.
 */
tkui_content_dialog_result tkui_content_dialog_show_utf8(
    tkui_app *app, tkui_window *owner, const tkui_content_dialog_options_utf8 *options);

/**
 * @brief Displays the font selection with the UTF-8 family name.
 * @param app A required UI thread application.
 * @param owner Borrowing owner of the same application or NULL.
 * @param options Required input/output; cancel and error save all fields.
 * @return OK when selected, CANCEL when canceled, NONE when error with app status.
 */
tkui_dialog_result tkui_font_dialog_show_utf8(tkui_app *app,
                                              tkui_window *owner,
                                              tkui_font_dialog_options_utf8 *options);

/**
 * @brief Frees the UTF-8 path and reset the possessive result.
 * @param selection Null or previously obtained result; NULL and re-cleaning are allowed.
 * @return Returns nothing; releases only the data that belongs to the result.
 */
void tkui_file_selection_clear_utf8(tkui_file_selection_utf8 *selection);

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
 * @return OK on selection, CANCEL on cancellation, NONE on error; the result is cleared.
 */
tkui_dialog_result tkui_file_dialog_show_utf8(tkui_app *app,
                                              tkui_window *owner,
                                              const tkui_file_dialog_options_utf8 *options,
                                              tkui_file_selection_utf8 *selection);

/**
 * @brief Releases independent strings of the event snapshot.
 * @param snapshot Null or previously received snapshot; NULL is allowed.
 * @return Returns nothing; source/data does not release.
 */
void tkui_event_snapshot_clear_utf8(tkui_event_snapshot_utf8 *snapshot);

/**
 * @brief Copy the wchar_t event strings and the entire migration package to an independent UTF-8
 *     snapshot.
 * @param event Required event; strings live until return, UTF-16 at sizeof(wchar_t)=2, Unicode
 *     scalars at sizeof(wchar_t)=4; NULL text is saved.
 * @param snapshot Requires a zero or previous snapshot; error preserves it.
 * @return TKUI_OK or encoding/memory error; source/data remains borrowed. All Unicode is
 *     checked before highlighting; functionality available in independent kernel.
 */
tkui_status tkui_event_snapshot_copy_utf8(const tkui_event *event,
                                          tkui_event_snapshot_utf8 *snapshot);

/**
 * @brief Saves the UTF-8 event after completion of the callback with an independent copy of all
 *     strings.
 * @param event Required borrowed event; strings are checked as strict UTF-8.
 * @param snapshot Zero or previous snapshot; error saves previous data.
 * @return TKUI_OK or argument/memory error; source/data remains borrowed. All Unicode is
 *     checked before selections; event can point to snapshot->event.
 */
tkui_status tkui_event_snapshot_clone_utf8(const tkui_event_utf8 *event,
                                           tkui_event_snapshot_utf8 *snapshot);

/**
 * @brief Registers the UTF-8 handler with the previous deferred release rules.
 * @param widget A mandatory component of the UI thread.
 * @param handler Callback or NULL for deletion; then context/destroy is also NULL.
 * @param context Processor data; ownership is accepted only on success.
 * @param destroy_context Data Destroyer or NULL; after the last active call.
 * @return TKUI_OK or error; failure preserves the previous handler.
 */
tkui_status tkui_on_event_utf8(tkui_widget *widget,
                               tkui_event_fn_utf8 handler,
                               void *context,
                               tkui_context_destroy_fn destroy_context);

/**
 * @brief Connects UTF-8 model with automatic controlled converter.
 * @param widget Required ListView UI thread; nested model call is prohibited.
 * @param source Description to be copied; NULL disables the source. context/data remains with the
 *     application.
 * @return TKUI_OK or error; failure to connect preserves the previous model.
 * @note The converter is released when any API replaces it and the list is deleted; the callback
 *     does not delete the application.
 */
tkui_status tkui_list_view_set_data_source_utf8(tkui_widget *widget,
                                                const tkui_list_view_data_source_utf8 *source);

/**
 * @brief Assigns the UTF-8 entry handler for external cells.
 * @param widget Required ListView UI thread.
 * @param writer Callback or NULL to disable; nested substitution is not allowed.
 * @param context Borrowing data before shutdown; with writer == NULL also NULL.
 * @return TKUI_OK or error; internal adapter is released automatically.
 */
tkui_status tkui_list_view_set_edit_writer_utf8(tkui_widget *widget,
                                                tkui_list_view_write_text_fn_utf8 writer,
                                                void *context);

#ifdef __cplusplus
}
#endif
#endif
