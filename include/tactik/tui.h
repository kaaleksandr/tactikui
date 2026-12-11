/**
 * @file tui.h
 * @brief Common types and functions for creating windows and elements in C.
 *
 * Wide strings use NUL-terminated wchar_t elements: UTF-16 on platforms with 16-bit
 * wchar_t, and Unicode scalar values with 32-bit wchar_t. Selection indices in the
 * classic API count UTF-16 code units. For UTF-8 entry points, include tkui_utf8.h.
 * Wide-text functions report sizes in wchar_t elements including the terminator.
 * An undersized destination buffer remains unchanged.
 *
 * Dimensions use device-independent pixels. At 96 DPI, one unit is one pixel.
 * Colors use 0x00RRGGBB. Use the UI from the thread that created the application.
 * The application must outlive its windows and their event-handler data.
 */
#ifndef TACTIK_TKUI_H
#define TACTIK_TKUI_H

#include <stddef.h>
#include <stdint.h>
#include <tactik/version.h>

#ifdef __cplusplus
extern "C"
{
#endif

#define TKUI_AUTO (-1) /**< Size to content along the layout axis. */
#define TKUI_FILL (-2) /**< Share of remaining space along the layout axis. */
#define TKUI_FONT_FAMILY_CAPACITY                                                                  \
    64 /**< The number of wchar_t elements for the font name, including zero. */
#define TKUI_WIDGET_ID_NONE ((tkui_widget_id)0) /**< Missing component identifier. */

/** @brief An application that stores windows, layout, and event handling status. */
typedef struct tkui_app tkui_app;
/**
 * @brief An interface element that belongs to its window tree.
 * @note The pointer to the child is invalid after the window is deleted.
 */
typedef struct tkui_widget tkui_widget;
/**
 * @brief A top-level window, represented by the same type as the rest of the elements.
 * @note The record of the deleted window is kept until the application is deleted.
 */
typedef struct tkui_widget tkui_window;

/**
 * @brief A fixed identifier for a component within a single application.
 * @note Each component created, including the window and the root area, is assigned a non-zero
 * identifier. The identifiers are not reused during the lifetime of the application. Different
 * applications may have the same numerical values; store the identifier with its application.
 * Running out of available identifiers returns TKUI_ERROR_MEMORY when creating the component.
 */
typedef uint64_t tkui_widget_id;

/** @brief Color: one byte for each of the red, green and blue components, 0x00RRGGBB. */
typedef uint32_t tkui_color;

/** @brief Operation result: success or reason for failure. */
typedef enum tkui_status
{
    TKUI_OK,             /**< The operation succeeded. */
    TKUI_ERROR_ARGUMENT, /**< Invalid pointer or argument value. */
    TKUI_ERROR_MEMORY,   /**< Memory allocation failed. */
    TKUI_ERROR_WIN32,    /**< Legacy name for a platform error. */
    TKUI_ERROR_PLATFORM =
        TKUI_ERROR_WIN32, /**< Platform error. Shares its value with the legacy name. */
    TKUI_ERROR_THREAD,    /**< The operation was called from the wrong thread. */
    TKUI_ERROR_VALIDATION, /**< A validation handler rejected the value or a field has a stored error. */
    TKUI_ERROR_IO,         /**< Could not read or write data. */
    TKUI_ERROR_FORMAT,     /**< Data is corrupted or exceeds the documented limit. */
    TKUI_ERROR_UNSUPPORTED /**< The format or feature is not supported. */
} tkui_status;

/** @brief Dialog result values compatible with Windows Forms. */
typedef enum tkui_dialog_result
{
    TKUI_DIALOG_NONE,   /**< The dialog is still open or has no result. */
    TKUI_DIALOG_OK,     /**< Action confirmed. */
    TKUI_DIALOG_CANCEL, /**< Action canceled. */
    TKUI_DIALOG_ABORT,  /**< Action aborted. */
    TKUI_DIALOG_RETRY,  /**< Retry requested. */
    TKUI_DIALOG_IGNORE, /**< Requested to skip error. */
    TKUI_DIALOG_YES,    /**< The answer is “Yes”. */
    TKUI_DIALOG_NO      /**< The answer is “No”. */
} tkui_dialog_result;

/** @brief Action taken in a themed dialog. NONE denotes dismissal. */
typedef enum tkui_content_dialog_result
{
    TKUI_CONTENT_DIALOG_NONE = 0, /**< Closing without action or display error. */
    TKUI_CONTENT_DIALOG_PRIMARY,  /**< The main action is selected. */
    TKUI_CONTENT_DIALOG_SECONDARY /**< An additional action is selected. */
} tkui_content_dialog_result;

/** @brief Default button; NONE does not assign an action to the Enter key. */
typedef enum tkui_content_dialog_button
{
    TKUI_CONTENT_DIALOG_BUTTON_NONE =
        0, /**< Enter outside the buttons does not perform an action. */
    TKUI_CONTENT_DIALOG_BUTTON_PRIMARY,   /**< The default main button; must be present. */
    TKUI_CONTENT_DIALOG_BUTTON_SECONDARY, /**< Additional button by default; must be present. */
    TKUI_CONTENT_DIALOG_BUTTON_CLOSE      /**< Use the close button as the default. */
} tkui_content_dialog_button;

/** @brief Dialog text and actions; content and close_button_text must be non-empty. */
typedef struct tkui_content_dialog_options
{
    /** @brief Borrowed wide-string title. A null or empty string hides the title. */
    const wchar_t *title;
    /** @brief Required, nonempty wide-string message, borrowed for the duration of the call. */
    const wchar_t *content;
    /** @brief Primary button label. A null or empty string hides the button. */
    const wchar_t *primary_button_text;
    /** @brief Secondary button label. A null or empty string hides the button. */
    const wchar_t *secondary_button_text;
    /** @brief Required, nonempty close button label, borrowed for the duration of the call. */
    const wchar_t *close_button_text;
    /** @brief Button highlighted and activated by Enter when no button has focus. */
    tkui_content_dialog_button default_button;
} tkui_content_dialog_options;

/** @brief Available buttons of the standard system message. */
typedef enum tkui_message_box_buttons
{
    TKUI_MESSAGE_OK,                /**< One confirmation button. */
    TKUI_MESSAGE_OK_CANCEL,         /**< Confirm and Cancel buttons. */
    TKUI_MESSAGE_YES_NO,            /**< Yes and No buttons. */
    TKUI_MESSAGE_YES_NO_CANCEL,     /**< Yes, No and Cancel buttons. */
    TKUI_MESSAGE_RETRY_CANCEL,      /**< Retry and Undo buttons. */
    TKUI_MESSAGE_ABORT_RETRY_IGNORE /**< Cancel, Retry and Skip buttons. */
} tkui_message_box_buttons;

/** @brief System message icon; layout is chosen by SDL/platform. */
typedef enum tkui_message_box_icon
{
    TKUI_MESSAGE_ICON_NONE,        /**< Message without a badge. */
    TKUI_MESSAGE_ICON_INFORMATION, /**< The icon of a normal message. */
    TKUI_MESSAGE_ICON_WARNING,     /**< Warning icon. */
    TKUI_MESSAGE_ICON_ERROR,       /**< Error icon. */
    TKUI_MESSAGE_ICON_QUESTION     /**< A question mark. */
} tkui_message_box_icon;

/** @brief System dialog mode for selecting path via SDL. */
typedef enum tkui_file_dialog_mode
{
    TKUI_FILE_DIALOG_OPEN,  /**< Select an existing file. */
    TKUI_FILE_DIALOG_SAVE,  /**< Select the path to save the file. */
    TKUI_FILE_DIALOG_FOLDER /**< Select a folder. */
} tkui_file_dialog_mode;

/** @brief Advanced settings for the system path selection dialog. */
typedef enum tkui_file_dialog_flag
{
    /**
     * Multiple files; allowed only when opening files.
     */
    TKUI_FILE_DIALOG_MULTI_SELECT = 1,
    TKUI_FILE_DIALOG_SHOW_HIDDEN = 2, /**< Show hidden and system items. */
    TKUI_FILE_DIALOG_NO_DEREFERENCE_LINKS =
        4 /**< Return the path of the label instead of its destination. */
} tkui_file_dialog_flag;

/** @brief Signature and masks of one filter, for example L"Images", L"*.png;*.jpg". */
typedef struct tkui_file_dialog_filter
{
    /** @brief The filter caption in the list of available file types. */
    const wchar_t *name;
    /** @brief Name masks separated by semicolon. */
    const wchar_t *pattern;
} tkui_file_dialog_filter;

/**
 * @brief Path selection parameters; a null structure means opening a single file.
 * @note All strings are borrowed before return. NULL leaves the system value. filter_index is
 * counted from zero; filters are not allowed when selecting a directory. Opening requires an
 * existing file; saving prompts for overwriting. default_extension is set without the period.
 * initial_directory must be an existing directory.
 */
typedef struct tkui_file_dialog_options
{
    /** @brief Select a file, save path, or folder. */
    tkui_file_dialog_mode mode;
    /** @brief The title of the selection window. */
    const wchar_t *title;
    /** @brief The folder to open when starting the selection. */
    const wchar_t *initial_directory;
    /** @brief The initial contents of the filename field. */
    const wchar_t *initial_file_name;
    /** @brief Extension to save without a starting point. */
    const wchar_t *default_extension;
    /** @brief The caption of the confirmation button. */
    const wchar_t *accept_label;
    /** @brief Borrowed filter array; NULL allowed if filter_count == 0. */
    const tkui_file_dialog_filter *filters;
    /** @brief The number of filters is 0 to 128; only 0 if a folder is selected. */
    size_t filter_count;
    /** @brief The initial filter index from zero; if the array is empty, only 0. */
    unsigned filter_index;
    /** @brief The bit combination tkui_file_dialog_flag; unknown bits are not allowed. */
    unsigned flags;
} tkui_file_dialog_options;

/**
 * @brief The result of choosing absolute paths in wchar_t.
 * @note Initialize with zeros; release via tkui_file_selection_clear. Successful re-selection
 * overrides the previous result. Undo and error save it.
 */
typedef struct tkui_file_selection
{
    /** @brief An array of selected absolute paths belonging to the result. */
    wchar_t **paths;
    /** @brief The number of paths selected. */
    size_t path_count;
    /** @brief The number of the filter used from zero. */
    unsigned filter_index;
} tkui_file_selection;

/** @brief Color selection: initial color, saved custom colors and expanded palette. */
typedef struct tkui_color_dialog_options
{
    /** @brief Initial color; after confirmation contains the selected color. */
    tkui_color color;
    /** @brief Custom palette colors, updated after confirmation. */
    tkui_color custom_colors[16];
    /** @brief A non-zero value opens the detailed palette. */
    int show_full_palette;
} tkui_color_dialog_options;

/** @brief Gradient geometry used when exporting the edited stops. */
typedef enum tkui_gradient_kind
{
    TKUI_GRADIENT_LINEAR,
    TKUI_GRADIENT_RADIAL,
    TKUI_GRADIENT_CONIC
} tkui_gradient_kind;

enum
{
    TKUI_GRADIENT_MAX_STOPS = 8
};

/** @brief One sRGB gradient stop. */
typedef struct tkui_gradient_stop
{
    tkui_color color; /**< RGB 0x00RRGGBB. */
    int opacity;      /**< Opacity from 0 to 100 percent. */
    int position;     /**< Position from 0 to 100 percent. */
} tkui_gradient_stop;

/** @brief Initial and confirmed values of the color and gradient editor. */
typedef struct tkui_color_editor_options
{
    tkui_color_dialog_options solid; /**< Solid color and shared custom palette. */
    int opacity;                     /**< Solid opacity from 0 to 100 percent. */
    int edit_gradient; /**< Nonzero to start in gradient mode; on confirmation, the chosen mode. */
    tkui_gradient_kind gradient_kind; /**< Gradient geometry. */
    int angle; /**< CSS angle in degrees from 0 to 360, used by linear and conic gradients. */
    int stop_count; /**< Zero to seed a gradient from the solid color, or 2 to TKUI_GRADIENT_MAX_STOPS. */
    tkui_gradient_stop
        stops[TKUI_GRADIENT_MAX_STOPS]; /**< Stops in nondecreasing position order. */
} tkui_color_editor_options;

/**
 * @brief The default settings and the confirmed result of the font selection.
 * @note Initializing with zeros selects the family and size of the theme, normal drawing and
 * black color. The structure does not own external resources; undo and error keep it entire.
 */
typedef struct tkui_font_dialog_options
{
    /**
     * @brief The wchar_t family with zero ending; an empty name selects the theme family. The
     * dialog allows no more than 31 non-zero UTF-16 units after conversion.
     */
    wchar_t font_family[TKUI_FONT_FAMILY_CAPACITY];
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
} tkui_font_dialog_options;

/** @brief Independent settings of frame and window position. */
typedef enum tkui_window_flag
{
    TKUI_WINDOW_RESIZABLE = 1,       /**< Allows you to resize the window with the mouse. */
    TKUI_WINDOW_MINIMIZE_BUTTON = 2, /**< Displays the window collapse button. */
    TKUI_WINDOW_MAXIMIZE_BUTTON = 4, /**< Displays the window expand button. */
    TKUI_WINDOW_TOPMOST = 8          /**< Places the window on top of the normal windows. */
} tkui_window_flag;

/** @brief The purpose of the interface element. */
typedef enum tkui_widget_kind
{
    TKUI_WINDOW,        /**< Owns a top-level SDL window and its widget tree. */
    TKUI_COLUMN_LAYOUT, /**< Stacks its children vertically. */
    TKUI_ROW_LAYOUT,    /**< Places children side by side. */
    TKUI_LABEL,         /**< Displays text, with optional selection, alignment and ellipsis. */
    TKUI_BUTTON,        /**< Runs a command when activated. */
    TKUI_CHECKBOX,      /**< Represents a checked, unchecked or mixed state. */
    TKUI_EDIT_LINE, /**< Edits one line of text with a caret, selection, clipboard, undo and IME composition. */
    TKUI_SLIDER,       /**< Selects a value by moving a thumb. Initial range is 0 to 100. */
    TKUI_PROGRESS_BAR, /**< Fills a track to show completion. Initial range is 0 to 100. */
    TKUI_SPACER,       /**< Absorbs available space along the layout axis. */
    TKUI_RADIO_BUTTON, /**< Selects one option within a group. */
    TKUI_COMBO_BOX,    /**< Opens a list of choices. */
    TKUI_PICTURE_BOX, /**< Displays a decoded image from memory or a file. Also supports Windows resources. */
    TKUI_GIF_ANIMATION, /**< Advances GIF frames according to their delays and supports playback controls. */
    TKUI_BADGE,     /**< Shows a short status such as Success or Warning. */
    TKUI_LIST_VIEW, /**< Displays selectable rows in columns. */
    TKUI_TREE_VIEW, /**< Displays hierarchical nodes with stable IDs, expansion, selection and inline editing. */
    TKUI_PROGRESS_SPINNER, /**< Shows circular progress or an indeterminate activity indicator. */
    TKUI_CALENDAR,         /**< Selects a Gregorian date in a month grid. */
    TKUI_REPEAT_BUTTON,    /**< Repeats a command while held. */
    TKUI_HYPERLINK_BUTTON, /**< Displays a navigation action as a link. */
    TKUI_DROP_DOWN_BUTTON, /**< Opens a command menu. */
    TKUI_SPLIT_BUTTON,     /**< Offers a primary command and a separate menu arrow. */
    TKUI_TOGGLE_SPLIT_BUTTON, /**< Combines a persistent checked state with a menu. */
    TKUI_TOGGLE_BUTTON,       /**< Keeps its pressed state until the next activation. */
    TKUI_LIST_BOX, /**< Keeps a list of text items visible and supports selection and keyboard search. */
    TKUI_RATING_CONTROL, /**< Accepts a star rating and displays fractional values. */
    TKUI_TOGGLE_SWITCH,  /**< Changes an on/off setting and displays the current state. */
    TKUI_NUMBER_BOX, /**< Edits a bounded number with step buttons and optional expression evaluation. */
    TKUI_TAB_VIEW,      /**< Hosts a tab strip and switches its visible page. */
    TKUI_TAB_VIEW_ITEM, /**< Pairs a tab header with a page of child widgets. */
    TKUI_MENU_FLYOUT, /**< Displays an anchored popup with commands, separators and checked or radio items. */
    TKUI_MENU_BAR,       /**< Presents top-level commands and submenus with keyboard navigation. */
    TKUI_BREADCRUMB_BAR, /**< Displays a path as selectable segments. */
    TKUI_CALENDAR_DATE_PICKER, /**< Opens a calendar from a compact date field. */
    TKUI_DATE_PICKER,          /**< Edits a date through separate fields. */
    TKUI_TIME_PICKER,          /**< Edits a time of day to the nearest minute. */
    TKUI_SCROLL_VIEW,          /**< Clips oversized content and scrolls it on either axis. */
    TKUI_GRID_LAYOUT, /**< Arranges children in explicit rows and columns, including spanned cells. */
    TKUI_FORM_LAYOUT, /**< Aligns labels in a shared column beside their fields. */
    TKUI_SPLITTER,    /**< Separates two panes with a draggable, keyboard-adjustable divider. */
    TKUI_TOOL_BAR, /**< Groups buttons and separators and moves eligible commands into an overflow menu. */
    TKUI_CODE_EDITOR, /**< Edits a multiline UTF-8 document with syntax highlighting, multiple carets, folding, diagnostics and search. */
    TKUI_CHART,       /**< Draws lines, areas and columns on shared categorical and numeric axes. */
    TKUI_KIND_INVALID = -1 /**< Missing or invalid element. */
} tkui_widget_kind;

/** @brief A rule to move a toolbar command to the overflow menu. */
typedef enum tkui_tool_bar_overflow
{
    TKUI_TOOL_BAR_OVERFLOW_AS_NEEDED, /**< Moves the command when the panel width is short. */
    TKUI_TOOL_BAR_OVERFLOW_NEVER, /**< Keeps the command on the panel; the narrow area trims it. */
    TKUI_TOOL_BAR_OVERFLOW_ALWAYS /**< Always displays the command in the overflow menu. */
} tkui_tool_bar_overflow;

/** @brief The menu item's assignment; the submenu contains child items. */
typedef enum tkui_menu_item_kind
{
    TKUI_MENU_COMMAND,   /**< A common command that creates the TKUI_MENU event. */
    TKUI_MENU_SEPARATOR, /**< Separator without selection and event. */
    TKUI_MENU_SUBMENU,   /**< The title of the child items without their own command event. */
    TKUI_MENU_CHECK,     /**< A command to switch the custom check mark before an event. */
    TKUI_MENU_RADIO      /**< A team selecting one variant of its group before the event. */
} tkui_menu_item_kind;

/**
 * @brief Description of the menu item; add/set copy strings and borrow data.
 * @note Initial settings with enabled = 1 returns tkui_menu_item_default. shortcut_text — only
 * the caption of the combination; the handling of the combination itself is specified by the
 * application. Radios with the same radio_group are mutually exclusive among children of the
 * same parent.
 */
typedef struct tkui_menu_item
{
    /** @brief Item designation; the type cannot be changed after addition. */
    tkui_menu_item_kind kind;
    /** @brief The copyable caption wchar_t with a terminating NUL; NULL means an empty string. */
    const wchar_t *text;
    /** @brief The copyable icon text wchar_t; NULL means no icon. */
    const wchar_t *icon_text;
    /** @brief The copyable caption of wchar_t; NULL means no caption. */
    const wchar_t *shortcut_text;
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
} tkui_menu_item;

/** @brief The way the width of tab headers is distributed. */
typedef enum tkui_tab_width_mode
{
    TKUI_TAB_WIDTH_EQUAL,           /**< Equal width headers. */
    TKUI_TAB_WIDTH_SIZE_TO_CONTENT, /**< Width of text and icon of each tab. */
    TKUI_TAB_WIDTH_COMPACT          /**< Shortened titles of unselected tabs. */
} tkui_tab_width_mode;

/** @brief Text check when confirming numeric input. */
typedef enum tkui_number_validation_mode
{
    TKUI_NUMBER_VALIDATION_OVERWRITE, /**< Correct the incorrect input and limit the number to a range. */
    TKUI_NUMBER_VALIDATION_DISABLED /**< Keeps the incorrect text and does not limit the number. */
} tkui_number_validation_mode;

/** @brief How to display the buttons to change the numeric value. */
typedef enum tkui_number_spin_button_placement
{
    TKUI_NUMBER_SPIN_HIDDEN, /**< The number change buttons are hidden. */
    TKUI_NUMBER_SPIN_INLINE, /**< The buttons are located next to the field. */
    TKUI_NUMBER_SPIN_COMPACT /**< The buttons open in a pop-up area. */
} tkui_number_spin_button_placement;

/** @brief The orientation of the scale or the axis of the partition panels. */
typedef enum tkui_orientation
{
    TKUI_HORIZONTAL, /**< The scale increases from left to right; the panels are located from left to right. */
    TKUI_VERTICAL /**< The scale increases from bottom to top; the panels are located from top to bottom. */
} tkui_orientation;

/** @brief Sides of the cut-offs: before the track - top or left, after - bottom or right. */
typedef enum tkui_slider_tick_placement
{
    TKUI_SLIDER_TICKS_NONE, /**< Traces and captions are hidden. */
    TKUI_SLIDER_TICKS_BEFORE, /**< At the top of the horizontal track or to the left of the vertical. */
    TKUI_SLIDER_TICKS_AFTER, /**< Bottom of the horizontal path or right of the vertical path. */
    TKUI_SLIDER_TICKS_BOTH   /**< On both sides of the path. */
} tkui_slider_tick_placement;

/** @brief The position of the interpolation and optional wchar_t caption, which is copied by the slider. */
typedef struct tkui_slider_tick
{
    /** @brief Position in units of the slider value; no intersection is drawn outside the range. */
    int value;
    /** @brief The copy caption wchar_t; NULL or empty string leaves only a hash. */
    const wchar_t *label;
} tkui_slider_tick;

/** @brief Ring or strip mode: numerical progress or waiting. */
typedef enum tkui_progress_mode
{
    TKUI_PROGRESS_DETERMINATE,  /**< Percentage of current range; initial range 0..100. */
    TKUI_PROGRESS_INDETERMINATE /**< Moving arc or segment; value is retained. */
} tkui_progress_mode;

/**
 * @brief Methods of automatic receiving keyboard input; explicit tkui_focus is allowed separately.
 */
typedef enum tkui_focus_policy
{
    TKUI_FOCUS_NONE = 0,  /**< Only explicit call to tkui_focus. */
    TKUI_FOCUS_TAB = 1,   /**< Navigate with Tab and Shift+Tab. */
    TKUI_FOCUS_CLICK = 2, /**< Mouse click. */
    TKUI_FOCUS_STRONG = 3 /**< Keystroke navigation and mouse clicking. */
} tkui_focus_policy;

/** @brief Horizontal alignment of text inside the element. */
typedef enum tkui_text_align
{
    TKUI_TEXT_LEFT,   /**< On the left edge. */
    TKUI_TEXT_CENTER, /**< Center. */
    TKUI_TEXT_RIGHT   /**< Right edge. */
} tkui_text_align;

/** @brief Position of the image relative to the text of any button; default is LEFT. */
typedef enum tkui_button_image_placement
{
    TKUI_BUTTON_IMAGE_LEFT,  /**< Image to the left of the text. */
    TKUI_BUTTON_IMAGE_RIGHT, /**< Image to the right of the text. */
    TKUI_BUTTON_IMAGE_TOP,   /**< Image over text. */
    TKUI_BUTTON_IMAGE_BOTTOM /**< Image below text. */
} tkui_button_image_placement;

/** @brief A list presentation; by default, a single-column list is used. */
typedef enum tkui_list_view_mode
{
    TKUI_LIST_VIEW_LIST,   /**< Row labels without column headers. */
    TKUI_LIST_VIEW_DETAILS /**< A table with headers, width and column alignment. */
} tkui_list_view_mode;

/** @brief The list selection mode; by default, no more than one row is selected. */
typedef enum tkui_list_view_selection_mode
{
    TKUI_LIST_VIEW_SINGLE_SELECTION,   /**< Single line; empty selection allowed. */
    TKUI_LIST_VIEW_EXTENDED_SELECTION, /**< Several lines with Ctrl, Shift and Ctrl+A. */
    TKUI_LIST_VIEW_NO_SELECTION,       /**< Only the current line, no selection. */
    TKUI_LIST_VIEW_MULTIPLE_SELECTION  /**< Click and space switches lines without Ctrl. */
} tkui_list_view_selection_mode;

/** @brief The visible area of the list under the pointer; borders are in client pixels. */
typedef enum tkui_list_view_hit_part
{
    TKUI_LIST_VIEW_HIT_NONE,  /**< Outside the content, on the frame or below the last line. */
    TKUI_LIST_VIEW_HIT_ROW,   /**< The row to the right of the last column; column is -1. */
    TKUI_LIST_VIEW_HIT_CELL,  /**< A row cell; in LIST mode, this is column 0. */
    TKUI_LIST_VIEW_HIT_HEADER /**< The header of the logical column; index is -1. */
} tkui_list_view_hit_part;

/** @brief Snapshot of impact to visible content; does not have model data. */
typedef struct tkui_list_view_hit_result
{
    /** @brief The string index from zero; -1 for header, empty range or error. */
    int index;
    /** @brief Logical column from zero; -1 outside cell/header. */
    int column;
    /** @brief Area type; NONE when no hit or error. */
    tkui_list_view_hit_part part;
} tkui_list_view_hit_result;

/** @brief Selecting nodes in the tree; initial mode saves the selection of one node. */
typedef enum tkui_tree_view_selection_mode
{
    TKUI_TREE_VIEW_SINGLE_SELECTION,  /**< One host selected; the current host sets the choice. */
    TKUI_TREE_VIEW_NONE_SELECTION,    /**< Only navigation and call action, no selection. */
    TKUI_TREE_VIEW_MULTIPLE_SELECTION /**< Select branches with flags with partial parent check. */
} tkui_tree_view_selection_mode;

/** @brief The area of the tree row under the pointer; the coordinates are specified in physical pixels. */
typedef enum tkui_tree_hit_part
{
    TKUI_TREE_HIT_NONE,     /**< The cursor is outside the lines, above a frame or scrollbar. */
    TKUI_TREE_HIT_ROW,      /**< Signature or free part of the string. */
    TKUI_TREE_HIT_EXPANDER, /**< The area of the branch expander arrow. */
    TKUI_TREE_HIT_CHECKBOX  /**< Independent checkbox or multiple-choice box. */
} tkui_tree_hit_part;

/** @brief The behavior of the current list item or tree after it is deleted. */
typedef enum tkui_selection_after_remove
{
    TKUI_SELECTION_AFTER_REMOVE_DEFAULT, /**< Preserves the previous behavior of the specific component. */
    TKUI_SELECTION_AFTER_REMOVE_CLEAR, /**< Clears the current item without selecting a replacement. */
    TKUI_SELECTION_AFTER_REMOVE_NEXT /**< Selects the next or previous item at the end. */
} tkui_selection_after_remove;

/** @brief Independent state of the tree flag; children do not change automatically. */
typedef enum tkui_tree_check_state
{
    TKUI_TREE_UNCHECKED, /**< Checked out. */
    TKUI_TREE_CHECKED,   /**< Mark set. */
    TKUI_TREE_MIXED      /**< Partial mark. */
} tkui_tree_check_state;

/** @brief The direction of the last sorting of the list. */
typedef enum tkui_list_view_sort_order
{
    TKUI_LIST_VIEW_SORT_NONE, /**< Sorting has not been performed yet or the order has been changed. */
    TKUI_LIST_VIEW_SORT_ASCENDING, /**< By increasing value of column according to comparison. */
    TKUI_LIST_VIEW_SORT_DESCENDING /**< Descending column value according to comparison. */
} tkui_list_view_sort_order;

/** @brief The width source when selecting the size of a ListView logical column. */
typedef enum tkui_list_view_column_autosize
{
    TKUI_LIST_VIEW_AUTOSIZE_HEADER,  /**< Title and location for the sorting arrow. */
    TKUI_LIST_VIEW_AUTOSIZE_CONTENT, /**< Data; the external source has only visible rows. */
    TKUI_LIST_VIEW_AUTOSIZE_HEADER_AND_CONTENT /**< Maximum header and data. */
} tkui_list_view_column_autosize;

/** @brief A persistently identified string of the external source; 0 means no string. */
typedef uint64_t tkui_list_view_item_id;

/**
 * @brief Writes the confirmed text of a single cell of an external ListView source.
 * @param id A non-zero persistent identifier of the editable string.
 * @param column The column's logical index from zero.
 * @param text Borrowing wchar_t with zero; not NULL, valid until return.
 * @param context Borrowing handler context; NULL is allowed.
 * @return TKUI_OK after writing or error; in case of error the previous value is retained.
 * @note Called synchronously in the UI thread. Cannot change the number, order, and ID of rows,
 *     recall the list, or issue C++ exceptions. refresh_data is not needed.
 */
typedef tkui_status (*tkui_list_view_write_text_fn)(tkui_list_view_item_id id,
                                                    int column,
                                                    const wchar_t *text,
                                                    void *context);

/**
 * @brief Borrowed ListView row model with synchronous callbacks.
 * @note The structure is copied on connection, context and returned data remain with the
 * application. context must exist until the source is disconnected or the list is deleted. The
 * first four functions are required, the rest allow NULL. All functions are called only in the
 * application thread, must terminate quickly, do not throw C++ exceptions, and do not modify
 * the list. Nested references to the source via the list API are prohibited. The model must
 * remain stable during reading; its changes are performed between UI calls followed by
 * refresh_data(). The library does not copy all strings and does not check all identifiers on
 * connection.
 */
typedef struct tkui_list_view_data_source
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
     * @return Borrowing wchar_t with a zero, valid until the next call of any function from the
     *     source; NULL indicates an empty cell. Ownership is not passed.
     */
    const wchar_t *(*get_text)(int index, int column, void *context);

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
     * @param text Borrowing search text wchar_t with zero; NULL is not allowed.
     * @param start Starting search index inclusive; after the end of the search, the search
     *     continues from zero.
     * @param prefix 0 requires an exact case-sensitive match; a non-zero value searches for a
     *     case-insensitive prefix.
     * @param context Borrowing context from the source; can be NULL.
     * @return The first matching index when bypassing start or -1 if not. Without this function
     *     the library does not scan the source and returns -1.
     */
    int (*find_text)(int column, const wchar_t *text, int start, int prefix, void *context);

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
} tkui_list_view_data_source;

/**
 * @brief Compares two rows of a list for ascending order.
 * @param widget A sortable list; its rows are accessible through read functions.
 * @param left_index The index of the first row before the repositioning starts.
 * @param right_index Index of the second line before the repositioning starts.
 * @param column Column passed to sort() or selected by clicking on the header.
 * @param context Borrowing data passed when assigning a comparison handler.
 * @return Negative if first row is less; positive if greater; 0 for equals.
 * @note Called in the application thread; descending order is applied by the library. Do not
 * modify the sort list or comparison data, do not remove the application, and do not issue C++
 * exceptions. Functions to modify rows, columns, selections, and list settings, including
 * nested sorting, are rejected with TKUI_ERROR_ARGUMENT.
 */
typedef int (*tkui_list_view_compare_fn)(
    const tkui_widget *widget, int left_index, int right_index, int column, void *context);

/** @brief Semantic design of the button with independent states. */
typedef enum tkui_button_variant
{
    TKUI_BUTTON_PRIMARY,   /**< The accent button; the initial version of the normal Button. */
    TKUI_BUTTON_SECONDARY, /**< Neutral button with contrasting frame. */
    TKUI_BUTTON_SUBTLE     /**< Quiet button without frame in normal state. */
} tkui_button_variant;

/** @brief The moment the button is activated; default is when released. */
typedef enum tkui_click_mode
{
    TKUI_CLICK_RELEASE, /**< The action when you release the mouse or key. */
    TKUI_CLICK_PRESS,   /**< Action when a mouse or key is clicked. */
    TKUI_CLICK_HOVER    /**< Mouse action. */
} tkui_click_mode;

/** @brief A CheckBox or ToggleButton state; partial state requires three_state. */
typedef enum tkui_check_state
{
    TKUI_UNCHECKED,    /**< Checked out. */
    TKUI_CHECKED,      /**< Mark set. */
    TKUI_INDETERMINATE /**< Partial mark in three-position mode. */
} tkui_check_state;

/**
 * @brief The position of the image inside the element; by default it is centered and
 * proportional.
 */
typedef enum tkui_picture_size_mode
{
    TKUI_PICTURE_NORMAL,    /**< The original size at the upper left edge with the cut-off. */
    TKUI_PICTURE_STRETCH,   /**< Stretching over the entire area without maintaining proportions. */
    TKUI_PICTURE_AUTO_SIZE, /**< The size of the component by image, frame and indentation. */
    TKUI_PICTURE_CENTER,    /**< Reference size at the centre with cut-off. */
    TKUI_PICTURE_ZOOM,      /**< Centered insertion with proportions. */
    TKUI_PICTURE_FILL       /**< Center fill with proportions and edges trim. */
} tkui_picture_size_mode;

/** @brief The requested state of the GIF animation; temporarily hiding it does not change it. */
typedef enum tkui_animation_state
{
    TKUI_ANIMATION_STOPPED, /**< Stopped; the last frame remains after completion. */
    TKUI_ANIMATION_PLAYING, /**< Playing or waiting for system configuration resolution. */
    TKUI_ANIMATION_PAUSED   /**< A clear pause with the frame and remaining delay preserved. */
} tkui_animation_state;

/** @brief Surface lighting for compatible controls and panels. */
typedef enum tkui_surface_effect
{
    TKUI_SURFACE_EFFECT_NONE,      /**< Standard surface rendering. */
    TKUI_SURFACE_EFFECT_NEUMORPHIC /**< Soft raised and inset surfaces. */
} tkui_surface_effect;

/**
 * @brief Common colors, fonts and sizes of application elements.
 * @note The structure, including the font name, is copied when assigning the layout. font_size
 * can be 1 to 96, font_weight 1 to 1000 or 0 for normal drawing (400), spacing 0 to 256,
 * control_height 1 to 256, radius 0 to 64. The sizes are in point values.
 */
typedef struct tkui_theme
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
    /** @brief A non-empty wchar_t font name with a zero inside the array; copied with the theme. */
    wchar_t font_family[TKUI_FONT_FAMILY_CAPACITY];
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
} tkui_theme;

/** @brief Pre-made palettes, each with a light and dark variant. */
typedef enum tkui_theme_preset
{
    TKUI_THEME_GOLD,       /**< Warm neutral colors with golden accents. */
    TKUI_THEME_BLUE,       /**< Cool neutral colors with blue accents. */
    TKUI_THEME_TURQUOISE,  /**< Grey-blue colors with turquoise accents. */
    TKUI_THEME_OLIVE,      /**< Neutral colors with olive accents. */
    TKUI_THEME_RED,        /**< Warm neutral colors with red accents. */
    TKUI_THEME_TACTICAL,   /**< Slate surfaces with orange accents. */
    TKUI_THEME_NEUMORPHIC, /**< Soft neutral surfaces with teal accents. */
    TKUI_THEME_PRESET_COUNT, /**< The number of available pre-set palettes; the value itself does not specify a palette. */

    /* Backward compatible interface names. */
    TKUI_THEME_FIELD_GOLD = TKUI_THEME_GOLD,
    TKUI_THEME_FLUENT_TACTICAL = TKUI_THEME_BLUE,
    TKUI_THEME_PRECISION = TKUI_THEME_TURQUOISE,
    TKUI_THEME_FIELD = TKUI_THEME_OLIVE,
    TKUI_THEME_FIELD_RED = TKUI_THEME_RED
} tkui_theme_preset;

/** @brief Choose a light or dark palette. */
typedef enum tkui_theme_mode
{
    /**
     * The current Windows application theme; light if not configured.
     */
    TKUI_THEME_MODE_SYSTEM,
    TKUI_THEME_MODE_LIGHT, /**< Light version. */
    TKUI_THEME_MODE_DARK   /**< The dark one. */
} tkui_theme_mode;

/** @brief Bits that specify which layout properties of the element to replace. */
typedef enum tkui_style_flag
{
    TKUI_STYLE_BACKGROUND = 1,        /**< Replaces the background color. */
    TKUI_STYLE_TEXT = 2,              /**< Replaces the text color. */
    TKUI_STYLE_BORDER = 4,            /**< Replaces the color of the border. */
    TKUI_STYLE_PADDING = 8,           /**< Replaces internal indent. */
    TKUI_STYLE_FONT_SIZE = 16,        /**< Overrides the font size. */
    TKUI_STYLE_RADIUS = 32,           /**< Replaces the rounding radius. */
    TKUI_STYLE_FONT_FAMILY = 64,      /**< Replaces the font family. */
    TKUI_STYLE_FONT_WEIGHT = 128,     /**< Overrides the font saturation. */
    TKUI_STYLE_FONT_ITALIC = 256,     /**< Overrides the italic setting. */
    TKUI_STYLE_FONT_UNDERLINE = 512,  /**< Overrides the highlighting setting. */
    TKUI_STYLE_FONT_STRIKEOUT = 1024, /**< Overrides the highlighting setting. */
    /** @brief All custom font properties at once. */
    TKUI_STYLE_FONT = TKUI_STYLE_FONT_SIZE | TKUI_STYLE_FONT_FAMILY | TKUI_STYLE_FONT_WEIGHT |
                      TKUI_STYLE_FONT_ITALIC | TKUI_STYLE_FONT_UNDERLINE |
                      TKUI_STYLE_FONT_STRIKEOUT,
    /** @brief All custom layout properties at once. */
    TKUI_STYLE_ALL = TKUI_STYLE_BACKGROUND | TKUI_STYLE_TEXT | TKUI_STYLE_BORDER |
                     TKUI_STYLE_PADDING | TKUI_STYLE_FONT | TKUI_STYLE_RADIUS
} tkui_style_flag;

/**
 * @brief Custom layout of the item that takes precedence over the general layout.
 *
 * Only the fields marked in override_mask are used. A zero mask removes all overrides. System
 * high contrast mode has priority in color selection. padding accepts values from 0 to 1024,
 * font_size from 1 to 96, font_weight from 1 to 1000 or 0 for normal drawing (400).
 * font_italic, font_underline and font_strikeout accept only 0 and 1. radius is from 0 to 64.
 * Sizes are in point.
 */
typedef struct tkui_style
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
     * @brief The wchar_t family with zero inside the array at TKUI_STYLE_FONT_FAMILY; an empty
     * string preserves the theme family. The array is copied along with the style.
     */
    wchar_t font_family[TKUI_FONT_FAMILY_CAPACITY];
    /** @brief Saturation from 1 to 1000 or 0 for 400 with TKUI_STYLE_FONT_WEIGHT. */
    int font_weight;
    /** @brief Italic 0 or 1 for TKUI_STYLE_FONT_ITALIC. */
    int font_italic;
    /** @brief Underline 0 or 1 for TKUI_STYLE_FONT_UNDERLINE. */
    int font_underline;
    /** @brief Underline 0 or 1 for TKUI_STYLE_FONT_STRIKEOUT. */
    int font_strikeout;
} tkui_style;

/**
 * @brief Rules for choosing sizes, indentations and distances between child elements.
 *
 * TKUI_AUTO selects the size of the content along the placement direction, and TKUI_FILL uses
 * the percentage of the remaining space. Both values stretch the element across this direction.
 * grow specifies the weight when allocating free space; min_width and min_height limit the
 * decrease, padding specifies the internal indentation, gap specifies the distance between
 * child elements. Sizes are in point values. Normal and minimum sizes are between 0 and 16000,
 * grow, padding and gap are between 0 and 1024.
 */
typedef struct tkui_layout
{
    /** @brief The width in the conditional points from 0 to 16000 is either TKUI_AUTO or TKUI_FILL. */
    int width;
    /** @brief The height at the point of reference from 0 to 16000 is either TKUI_AUTO or TKUI_FILL. */
    int height;
    /** @brief Minimum width at points from 0 to 16000. */
    int min_width;
    /** @brief Minimum altitude at the points from 0 to 16000. */
    int min_height;
    /** @brief The weight of the free space allocation from 0 to 1024; 0 does not request a share. */
    int grow;
    /** @brief The internal indentation on each side at points from 0 to 1024. */
    int padding;
    /** @brief The space between the child elements at points 0 to 1024. */
    int gap;
} tkui_layout;

/**
 * @brief The size of the grid row or column at DPI-independent points.
 * @note AUTO takes into account natural content, including children with FILL size. The FILL
 * track takes into account the normal requested size of the child (for FILL, its minimum) and
 * additionally divides the free space by weight. The fixed size does not increase with the
 * content; min_size has priority. If space is insufficient, the tracks retain their natural
 * size and are trimmed by the container.
 */
typedef struct tkui_grid_track
{
    /** @brief Size from 0 to 16000 DIP either TKUI_AUTO or TKUI_FILL. */
    int size;
    /** @brief Minimum size from 0 to 16000 DIP. */
    int min_size;
    /** @brief FILL weight from 0 to 1024; 0 is equal to 1; 0 is required for other sizes. */
    int weight;
} tkui_grid_track;

/** @brief Position of the upper left corner and dimensions of the rectangle in the given points. */
typedef struct tkui_rect
{
    /** @brief The horizontal coordinate of the left edge in the given points. */
    int x;
    /** @brief The vertical coordinate of the upper edge in the given points. */
    int y;
    /** @brief The width of the rectangle in the given points. */
    int width;
    /** @brief The height of the rectangle in the given points. */
    int height;
} tkui_rect;

/** @brief Rectangle in physical pixels, without DIP conversion. */
typedef struct tkui_pixel_rect
{
    /** @brief The client coordinate of the left edge in pixels. */
    int x;
    /** @brief The client coordinate of the top edge in pixels. */
    int y;
    /** @brief A non-negative width in pixels; 0 for an empty rectangle. */
    int width;
    /** @brief Non-negative height in pixels; 0 for an empty rectangle. */
    int height;
} tkui_pixel_rect;

/** @brief The drawn part to replace with an atlas sprite. */
typedef enum tkui_sprite_part
{
    TKUI_SPRITE_BODY,     /**< Button, badge, field, label or layout surface. */
    TKUI_SPRITE_TRACK,    /**< Slider, progress bar or toggle switch track. */
    TKUI_SPRITE_THUMB,    /**< Slider or toggle switch handle. */
    TKUI_SPRITE_FILL,     /**< Slider or progress bar value fill. */
    TKUI_SPRITE_INDICATOR /**< Checkbox or radio indicator, including its check mark. */
} tkui_sprite_part;

/** @brief Visual state flags for selecting an atlas region. */
typedef enum tkui_sprite_state
{
    TKUI_SPRITE_NORMAL = 0,        /**< Resting, enabled and unchecked. */
    TKUI_SPRITE_CHECKED = 1,       /**< Checked choice, toggle button or switch. */
    TKUI_SPRITE_INDETERMINATE = 2, /**< Mixed checkbox or indeterminate progress bar. */
    TKUI_SPRITE_DISABLED = 4, /**< Disabled, optionally combined with the checked or mixed flag. */
    TKUI_SPRITE_HOVER = 8,    /**< Hovered, optionally combined with the checked or mixed flag. */
    TKUI_SPRITE_PRESSED = 16  /**< Pressed, optionally combined with the checked or mixed flag. */
} tkui_sprite_state;

/** @brief One sprite mapped to a component part and visual state. */
typedef struct tkui_sprite_region
{
    tkui_widget_kind kind;  /**< Exact component kind, such as TKUI_BUTTON or TKUI_REPEAT_BUTTON. */
    tkui_sprite_part part;  /**< The affected layer; see tkui_sprite_part. */
    unsigned state;         /**< Valid combination of tkui_sprite_state flags. */
    tkui_pixel_rect source; /**< Nonempty source rectangle within the atlas, in pixels. */
    int left;               /**< Left nine-slice inset, in atlas pixels. */
    int top;                /**< Top nine-slice inset, in atlas pixels. */
    int right;              /**< Right nine-slice inset, in atlas pixels. */
    int bottom;             /**< Bottom nine-slice inset, in atlas pixels. */
} tkui_sprite_region;

/** @brief Application-wide appearance supplied by an encoded sprite atlas and its region map. */
typedef struct tkui_sprite_theme
{
    const void *atlas;                 /**< Borrowed encoded PNG, JPEG, BMP or GIF bytes. */
    size_t atlas_size;                 /**< Encoded byte count from 1 to INT_MAX. */
    const tkui_sprite_region *regions; /**< Borrowed array with unique kind, part and state keys. */
    size_t region_count;               /**< Number of regions; at least one. */
    int atlas_dpi;                     /**< Source density in dots per inch; 0 means 96 DPI. */
} tkui_sprite_theme;

/** @brief The type of event passed to the item handler. */
typedef enum tkui_event_type
{
    TKUI_CLICK, /**< The user has pressed a button. */
    TKUI_CHANGE, /**< The entry or selection of the list or tree has changed, including by programming. */
    TKUI_CLOSE, /**< A request to close a window has been received, which can be cancelled. */
    TKUI_THEME_CHANGE, /**< Window layout updated; value contains either LIGHT or DARK. */
    /** @brief The list item is confirmed by Enter/double-click, the tree node by Enter/click. */
    TKUI_ACTIVATE,
    TKUI_COLUMN_CLICK, /**< Click the list header; value contains the column index. */
    /**
     * Expand the tree node; value contains the identifier, cancel cancels the action.
     */
    TKUI_EXPANDING,
    TKUI_EXPANDED,   /**< Tree node unfolded; value contains an identifier. */
    TKUI_COLLAPSED,  /**< Tree node collapsed; value contains an identifier. */
    TKUI_ITEM_CHECK, /**< Changed the tree node checkbox; value contains an identifier. */
    TKUI_MENU, /**< A menu command is selected; value contains command_id or the menu index of the button. */
    /** @brief The text of the list is confirmed; text contains a string before the item is selected. */
    TKUI_TEXT_SUBMITTED,
    TKUI_TAB_ADD_REQUESTED, /**< A new tab is requested; the application is creating it. */
    TKUI_TAB_CLOSE_REQUESTED, /**< A tab is requested to be closed; index and value contain the tab number. */
    TKUI_TAB_REORDERED, /**< Tab moved: index contains new, value contains old number. */
    /** @brief Click on the path point; index and value contain its source number, text and data – data. */
    TKUI_BREADCRUMB_ITEM_CLICKED,
    /** @brief Asynchronous modal display completed; value contains tkui_dialog_result. */
    TKUI_DIALOG_FINISHED,
    /** @brief The field is being checked; cancel rejects the check, text contains a snapshot of its text. */
    TKUI_VALIDATING,
    /** @brief The entry is completed after successful verification; the value contains tkui_edit_finish_reason. */
    TKUI_EDITING_FINISHED,
    /** @brief Started mouse capture; value contains the initial position. */
    TKUI_SLIDER_DRAG_STARTED,
    /** @brief The position of the captured slider has changed; value contains the initial value. */
    TKUI_SLIDER_DRAG_DELTA,
    /** @brief Capture completed; value contains the last position, cancel cancels. */
    TKUI_SLIDER_DRAG_COMPLETED,
    /** @brief The separator is moved; value contains the initial position in the DIP. */
    TKUI_SPLITTER_DRAG_STARTED,
    /** @brief Moved the separator; value contains the actual position in the DIP. */
    TKUI_SPLITTER_DRAG_DELTA,
    /** @brief Move completed; value is the position in the DIP, cancel is the bounce. */
    TKUI_SPLITTER_DRAG_COMPLETED,
    /** @brief The ListView cell editor is requested; cancel prevents the start. */
    TKUI_CELL_EDIT_STARTING,
    /** @brief Checks for new text in the ListView cell; cancel rejects the entry. */
    TKUI_CELL_VALIDATING,
    /** @brief The cell editor is finished; cancel is 1 for explicit cancellation, 0 after writing. */
    TKUI_CELL_EDIT_FINISHED,
    /** @brief Starts the copy transfer of the text; cancel prevents the transfer. */
    TKUI_DATA_DRAG_STARTING = 32, /**< Preserves the previously published event number. */
    /** @brief The pointer entered the recipient; handled allows the text to be received. */
    TKUI_DATA_DRAG_ENTER,
    /** @brief The pointer is moved over the recipient; handled allows text to be received. */
    TKUI_DATA_DRAG_OVER,
    /** @brief The pointer has left the recipient; the response fields are not used. */
    TKUI_DATA_DRAG_LEAVE,
    /** @brief A text write requested; handled confirms successful write. */
    TKUI_DATA_DROP,
    /** @brief Transfer completed at source; cancel equals 1 without a commit record. */
    TKUI_DATA_DRAG_COMPLETED,
    /** @brief Requested to edit tree caption; value/index is the node ID, cancel prevents start. */
    TKUI_TREE_EDIT_STARTING,
    /** @brief Checks the snapshot of the new caption; value/index is the host ID, cancel rejects the entry. */
    TKUI_TREE_VALIDATING,
    /** @brief Signature editing completed; text is the accepted text or the source if cancel=1. */
    TKUI_TREE_EDIT_FINISHED,
    TKUI_CODE_CURSOR_MOVED, /**< Changed the selection; the exact offsets are available in the document. */
    TKUI_CODE_SAVE,         /**< The user requested to save the document. */
    TKUI_CODE_GUTTER_CLICK, /**< Click on a field; value contains the row number from zero. */
    TKUI_CODE_HOVER, /**< The pointer has changed grapheme; offset is available through the editor API. */
    TKUI_CODE_FIND,     /**< Requesting the focus of the search bar. */
    TKUI_CODE_REPLACE,  /**< Request replacement panel. */
    TKUI_CODE_COMPLETE, /**< Requesting the autocomplete list from the cart. */
    TKUI_CODE_COMMAND, /**< The application command from keymap; value contains its number 2000..65535. */
    TKUI_CODE_OVERWRITE_CHANGED, /**< Replacement mode changed; value contains 0 or 1. */
    TKUI_CODE_TAB_FOCUS_CHANGED  /**< Changed Tab behavior; value contains 0 or 1. */
} tkui_event_type;

/** @brief The reason for the text field editing to be successful. */
typedef enum tkui_edit_finish_reason
{
    TKUI_EDIT_FINISH_ENTER,     /**< The user has confirmed by pressing Enter. */
    TKUI_EDIT_FINISH_FOCUS_LOST /**< The modified field has lost keyboard focus. */
} tkui_edit_finish_reason;

/** @brief Navigation path item: the caption to be copied and the data to be borrowed. */
typedef struct tkui_breadcrumb_item
{
    /** @brief wchar_t caption with a terminating NUL; NULL is not allowed. */
    const wchar_t *text;
    /** @brief User data; the library does not release it. */
    void *data;
} tkui_breadcrumb_item;

/** @brief Gregorian date without time and time zone; years from 1 to 9999. */
typedef struct tkui_date
{
    /** @brief Year from 1 to 9999; 0 occurs only in the empty event date. */
    int year;
    /** @brief Month 1 to 12. */
    int month;
    /** @brief Day from 1 to the number of days of the selected month, taking into account the leap year. */
    int day;
} tkui_date;

/** @brief Local time without time zone and seconds. */
typedef struct tkui_time
{
    int hour;   /**< Hour from 0 to 23. */
    int minute; /**< Minutes from 0 to 59. */
} tkui_time;

/** @brief The display mode of the clock; the time value is always stored in the format 0..23. */
typedef enum tkui_clock_format
{
    TKUI_CLOCK_12_HOUR, /**< Clock 1..12 and separate AM/PM field; default. */
    TKUI_CLOCK_24_HOUR  /**< 0.23 o'clock. */
} tkui_clock_format;

/** @brief Visible DatePicker fields; at least one field must remain visible. */
typedef enum tkui_date_fields
{
    TKUI_DATE_FIELD_DAY = 1,
    TKUI_DATE_FIELD_MONTH = 2,
    TKUI_DATE_FIELD_YEAR = 4,
    TKUI_DATE_FIELD_ALL = 7
} tkui_date_fields;

/** @brief Calendar level: days of month, months of year or years of decade. */
typedef enum tkui_calendar_view
{
    TKUI_CALENDAR_DAYS,   /**< Grid of days of the month shown. */
    TKUI_CALENDAR_MONTHS, /**< Select the month of the year shown. */
    TKUI_CALENDAR_YEARS   /**< Select the year of the decade shown. */
} tkui_calendar_view;

/** @brief A single item of a non-changeable transfer package; available only during handler time. */
typedef struct tkui_drag_item
{
    /** @brief A snapshot of wchar_t with zero; not NULL, ownership remains with the transfer session. */
    const wchar_t *text;
    /** @brief The source string index or the permanent node ID; does not update after model change. */
    int index;
    /** @brief The permanent ID of the external ListView record; its own rows and nodes have 0. */
    tkui_list_view_item_id item_id;
} tkui_drag_item;

/**
 * @brief Event payload borrowed for the duration of a callback.
 *
 * source identifies the originating widget. For a checkbox or toggle button, value holds its
 * state. It is 1 for a selected radio button, the position for a slider, the current index for
 * a list, and a stable node ID for a tree. Lists and trees use -1 for no selection.
 * A calendar supplies its selected date in date for TKUI_CHANGE and TKUI_ACTIVATE, with value 0.
 *
 * For TKUI_COLUMN_CLICK, value is the list column index. A TKUI_MENU event from a MenuFlyout or
 * MenuBar carries the command ID in value, the item ID in index, its caption in text and its
 * user data in data. Legacy button menus put the command index in value. For TKUI_CODE_COMMAND,
 * value is the editor or EditLine keymap command number (2000–65535). The application performs
 * edits itself and must respect read-only state.
 *
 * For TKUI_BREADCRUMB_ITEM_CLICKED, index and value hold the original path-item index. text is
 * an independent caption snapshot for the duration of the callback, and data is borrowed.
 * For TKUI_THEME_CHANGE, value is TKUI_THEME_MODE_LIGHT or TKUI_THEME_MODE_DARK, determined
 * from the actual background brightness.
 *
 * For TKUI_VALIDATING, text is a snapshot taken before validation. Set cancel to reject it.
 * For TKUI_EDITING_FINISHED, value is a tkui_edit_finish_reason and text is the accepted input.
 * Enter explicitly finishes editing. Losing focus finishes editing only if the input has changed
 * since the last successful submission. Validation failure allows focus to move. Programmatic
 * text changes do not finish editing.
 *
 * TKUI_SLIDER_DRAG_* events carry the thumb position in value. With tracking disabled it may
 * differ from tkui_get_value(). For DRAG_COMPLETED, cancel is 1 if capture was canceled. This
 * field reports the outcome and changing it in the handler has no effect.
 *
 * For TKUI_CELL_* events, index is the row, column and value are the logical column, and item_id
 * is the stable external row ID or 0. text is a snapshot of the original text at STARTING or on
 * cancellation, and of the proposed text at VALIDATING or successful FINISHED. Set cancel at
 * STARTING or VALIDATING to reject the edit. At FINISHED it reports cancellation. Internal
 * cancellation during a model change, hiding, disabling or destruction emits no event.
 */
typedef struct tkui_event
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
    const wchar_t *text;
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
    const tkui_drag_item *drag_items;
    /** @brief Number of drag_items; not less than 1 in TKUI_DATA_*, 0 in other events. */
    int drag_item_count;
} tkui_event;

/**
 * @brief Allows you to drag a copy of the text of a ListBox/ListView or TreeView node.
 * @param widget Borrowed component of the current UI thread; not NULL.
 * @param enabled A non-zero value allows carry-over; it is disabled by default.
 * @return TKUI_OK or component/stream error; disconnecting cancels the current port.
 * @note By default, a single row is passed, ListView has a logical column of 0. The selection
 *     mode includes the package; the source model is not changed.
 */
tkui_status tkui_set_drag_enabled(tkui_widget *widget, int enabled);
/**
 * @brief Allows to move the entire selection when you click on the already selected row/node.
 * @param widget Borrowed ListBox/ListView/TreeView of current UI thread; not NULL.
 * @param enabled A non-zero value includes a bundle; by default, one line is moved.
 * @return TKUI_OK or argument/stream error; changing mode cancels the current port.
 * @note The tkui_set_drag_enabled option is enabled separately. Ctrl/Shift and an unselected
 *     row pass one item. Lists preserve the row order; the tree is the depth order, including
 *     fully selected descendants of collapsed branches. The model and selection are not
 *     deleted.
 */
tkui_status tkui_set_drag_selection_enabled(tkui_widget *widget, int enabled);
/**
 * @brief Allows the component to accept a copy of text within the same application.
 * @param widget Borrowed UI thread component; not NULL except MenuFlyout.
 * @param enabled A non-zero value allows reception events; disabled by default.
 * @return TKUI_OK or component/stream error; disconnecting cancels the current port to it.
 * @note ENTER/OVER requires handled=1 and cancel=0; DROP confirms the entry of all drag_items
 *     with the same response. The handler rolls back the partial entry on error. text —
 *     snapshot of the pressed string wchar_t only for the handler time. index — the string/ID
 *     of the node under the pointer or -1, at the source the source string/ID of the node. The
 *     DROP handler changes the model itself. System OLE and inter-application transfer are not
 *     supported.
 */
tkui_status tkui_set_drop_enabled(tkui_widget *widget, int enabled);

/**
 * @brief A function that is called when an item in an application stream occurs.
 * @param event Required data for the call time; cancel and handled control the action of the
 *     event. The pointer cannot be saved.
 * @param context Data passed when assigning a handler; can be NULL, ownership does not change.
 * @note The handler should not remove the application or throw C++ exceptions. API calls from
 * the handler can synchronously generate nested events: the context data that is being changed
 * must be negotiated before such a call, not just before returning.
 * @return No return value.
 */
typedef void (*tkui_event_fn)(tkui_event *event, void *context);
/**
 * @brief Data release function of a removed or replaced processor.
 * @param context Data previously passed when assigning the handler, including NULL; release it
 *     according to your allocation method.
 * @note Called after the active handlers are completed; should not remove the application.
 * @return No return value.
 */
typedef void (*tkui_context_destroy_fn)(void *context);

/**
 * @brief Fills the structure with light finishing and standard sizes.
 * @param theme Structure to write to; NULL does not affect.
 * @return No return value.
 */
void tkui_theme_light(tkui_theme *theme);
/**
 * @brief Fills the structure with dark design and standard sizes.
 * @param theme Structure to write to; NULL does not affect.
 * @return No return value.
 */
void tkui_theme_dark(tkui_theme *theme);
/**
 * @brief Fills the structure with light or dark design based on the system application theme.
 * @param theme Structure to write to; NULL does not affect.
 * @note Reads the configuration on call. If it is not available, including in Windows 7,
 * chooses a light theme. System high contrast is taken into account by the application
 * separately. SDL on Linux reads the theme in the UI thread after creating the application;
 * before choosing a light one.
 * @return No return value.
 */
void tkui_theme_system(tkui_theme *theme);
/**
 * @brief Fills the layout with the pre-set palette in the selected light or dark mode.
 * @param theme The structure to write.
 * @param preset The palette of the design.
 * @param mode Palette option; system mode uses the available application theme configuration.
 * @return TKUI_OK or TKUI_ERROR_ARGUMENT when NULL or invalid enumeration value.
 * @note The preset supplies its own metrics and surface lighting. System high contrast is applied
 * separately by the application.
 */
tkui_status tkui_theme_from_preset(tkui_theme *theme,
                                   tkui_theme_preset preset,
                                   tkui_theme_mode mode);
/**
 * @brief Returns the name of the ready palette.
 * @param preset The palette of the design.
 * @return A constant wchar_t or NULL with an invalid palette; no need to free the string.
 */
const wchar_t *tkui_theme_preset_name(tkui_theme_preset preset);
/**
 * @brief Fills the structure with a high-contrast system color-based layout.
 * @param theme Structure to write to; NULL does not affect.
 * @return No return value.
 */
void tkui_theme_high_contrast(tkui_theme *theme);
/**
 * @brief Calculates the contrast ratio of two colors by relative brightness sRGB.
 * @param first First color.
 * @param second Second color.
 * @return Ratio from 1 to 21; the older byte of colors is ignored.
 */
double tkui_color_contrast(tkui_color first, tkui_color second);
/**
 * @brief Creates an application with system layout mode and binds it to the current thread.
 * @return An application pointer or NULL in case of memory shortage or system error.
 * @note The blue palette follows changes to the system theme of the applications. Without
 * system configuration, including in Windows 7, a light theme is used.
 */
tkui_app *tkui_app_create(void);
/**
 * @brief Removes the application, all its windows, and all associated resources.
 * @param app Application; NULL is allowed.
 * @note Call only in the application thread and after all handlers have finished. Active
 * asynchronous dialogs end with CANCEL and TKUI_DIALOG_FINISHED before the windows are deleted.
 * After the deletion, all pointers to the application, its windows and elements are invalid.
 * @return No return value.
 */
void tkui_app_destroy(tkui_app *app);
/**
 * @brief Returns the saved result of the last application operation.
 * @param app The application whose result is to be found.
 * @return The saved result or TKUI_ERROR_ARGUMENT if the app is NULL.
 */
tkui_status tkui_app_last_status(const tkui_app *app);
/**
 * @brief Copy the overall layout and update the fonts, sizes and image of the windows.
 * @param app The application that you want to redesign.
 * @param theme New layout with non-empty font name and allowed sizes.
 * @return TKUI_OK on success or reason for failure.
 * @note Disables following the system theme. In case of error the previous theme is retained.
 * When changing the theme or mode the windows receive TKUI_THEME_CHANGE after the resources are
 * updated.
 */
tkui_status tkui_app_set_theme(tkui_app *app, const tkui_theme *theme);

/**
 * @brief Returns the built-in Sample sprite atlas for repeat buttons, toggle buttons and progress.
 * @return Descriptor by value. Its immutable 96-DPI PNG bytes and regions are borrowed for
 *     the lifetime of the program.
 */
tkui_sprite_theme tkui_sprite_theme_sample(void);

/**
 * @brief Returns the built-in Classic sprite atlas for the requested appearance.
 * @param dark Nonzero selects the dark atlas; zero selects the light atlas.
 * @return Descriptor by value. Its immutable 192-DPI PNG bytes and regions are borrowed for
 *     the lifetime of the program.
 */
tkui_sprite_theme tkui_sprite_theme_classic(int dark);

/**
 * @brief Sets or clears the sprite atlas used to draw parts of components in all app windows.
 * @param app Borrowed application of the current UI thread; not NULL.
 * @param theme Borrowed configuration and input buffers, needed only until return; NULL clears it.
 * @return TKUI_OK on success or an error code. Invalid data or allocation failure retains the
 *     previous atlas. A backend without component rendering returns TKUI_ERROR_UNSUPPORTED.
 * @note The palette, layouts, focus and text still come from the code theme. High contrast and
 *     explicit background, border or radius styles take precedence over sprite drawing, as do
 *     validation error borders. Disabled and checked/mixed states without a rest sprite use the
 *     code theme. Hover and press sprites require a rest sprite for their check state.
 * @note Insets must be non-negative and leave a nonempty center in both axes. With zero insets,
 *     the entire region stretches. The decoded atlas is limited to 16,777,216 pixels.
 */
tkui_status tkui_app_set_sprite_theme(tkui_app *app, const tkui_sprite_theme *theme);

/**
 * @brief Loads a sprite atlas and its plain-text region map into the application.
 * @param app Borrowed application of the current UI thread; not NULL.
 * @param atlas_path Borrowed non-empty UTF-8 path to the encoded image.
 * @param map_path Borrowed non-empty UTF-8 path to a `TactikUI Sprites 1` map.
 * @return TKUI_OK on success or an error code. Failure retains the previous sprite theme.
 * @note Map rows give the kind, part, state, source x/y/width/height and left/top/right/bottom
 *     insets. An optional `dpi` directive sets the source density. The atlas and map are read
 *     during this call, and the renderer retains their decoded and parsed data.
 */
tkui_status tkui_app_load_sprite_theme_file_utf8(tkui_app *app,
                                                 const char *atlas_path,
                                                 const char *map_path);

/**
 * @brief Apply a predefined palette and keeps the mode of selecting its light or dark variant.
 * @param app Amendable annex.
 * @param preset The palette is ready.
 * @param mode Light, dark or system mode with a response to changing the Windows theme.
 * @return TKUI_OK on success or cause of error; on failure, the previous settings are retained.
 * @note Windows High Contrast has priority in all modes. When changing the theme or mode
 * windows get TKUI_THEME_CHANGE after refreshing resources.
 */
tkui_status tkui_app_set_preset(tkui_app *app, tkui_theme_preset preset, tkui_theme_mode mode);
/**
 * @brief Returns a copy of the designated application.
 * @param app Application; NULL means standard light layout.
 * @return Designated layout without substituting high contrast system colors.
 */
tkui_theme tkui_app_theme(const tkui_app *app);

/**
 * @brief Reads the palette used when rendering after applying system settings.
 * @param app Borrowing application of the current UI thread or NULL.
 * @param high_contrast Optional output: 1 with system high contrast active.
 * @return An independent copy of the current theme. For NULL or a foreign stream, returns a
 *     light palette and discards the high contrast attribute.
 */
tkui_theme tkui_app_effective_theme(const tkui_app *app, int *high_contrast);
/**
 * @brief Processes system messages until all windows are closed or the exit request is received.
 * @param app The application for which you want to run the processing cycle.
 * @return Exit code; -1 for error or restart of already running cycle.
 * @note Hidden dialogs do not hold a message processing cycle.
 */
int tkui_app_run(tkui_app *app);
/**
 * @brief Requests the completion of the running message processing cycle.
 * @param app An application with a running loop or active asynchronous dialog.
 * @param exit_code The code that tkui_app_run will return.
 * @note Windows remain until they are explicitly deleted or the application is deleted.
 * Asynchronous modal displays end with CANCEL; launching from their termination events at exit
 * is rejected. Out-of-loop and active displays do not save the request.
 * @return No return value.
 */
void tkui_app_quit(tkui_app *app, int exit_code);

/**
 * @brief Creates a hidden window with the root placement area from top to bottom.
 * @param app The application that owns the window.
 * @param title A header in wchar_t with a terminating NUL; NULL is not allowed.
 * @param width The width of the inner area in notional points, from 1 to 16000.
 * @param height The height of the inner region at the point, from 1 to 16000.
 * @return Window pointer or NULL on error; the cause is stored in the application.
 */
tkui_window *tkui_window_create(tkui_app *app, const wchar_t *title, int width, int height);
/**
 * @brief Creates a hidden dialog with a fixed frame and regular theme elements.
 * @param app The active application of the current thread; NULL is not allowed.
 * @param owner A window of the same application or NULL for a dialog without an owner.
 * @param title The header to be copied in wchar_t with a terminating NUL; NULL is not allowed.
 * @param width The width of the inner area at the points 1 to 16000.
 * @param height Height of the inner region at points 1 to 16000.
 * @note tkui_window_show displays non-modally; tkui_window_show_dialog is modal. The owner is
 * located below the dialog and destroys its own windows when deleted.
 * @return New window belonging to the app, or NULL when creating fails.
 */
tkui_window *tkui_dialog_create(
    tkui_app *app, tkui_window *owner, const wchar_t *title, int width, int height);
/**
 * @brief Assigns the owner of the same application; NULL disconnects. Loops are not allowed.
 * @param window The current thread window; NULL is not allowed.
 * @param owner Window of the same application or NULL to take ownership; loops are not allowed.
 * @return TKUI_OK on success, or an error code.
 */
tkui_status tkui_window_set_owner(tkui_window *window, tkui_window *owner);
/**
 * @brief Returns the current owner or NULL.
 * @param window The current thread window; NULL is not allowed.
 * @return Borrowing current owner either NULL without owner or in error.
 */
tkui_window *tkui_window_get_owner(const tkui_window *window);
/**
 * @brief Changes the frame, title bar buttons, and position above normal windows while
 * maintaining the size of the inner area.
 * @param window The current thread window; NULL is not allowed.
 * @param flags The bit combination tkui_window_flag or 0; unknown bits are not allowed.
 * @return TKUI_OK on success, or an error code.
 * @note The frame and size settings are applied to the window in its normal state. SDL outside
 * of Windows does not support changing individual title buttons: such a query returns
 * TKUI_ERROR_UNSUPPORTED until the frame is changed. TOPMOST depends on the window driver.
 */
tkui_status tkui_window_set_flags(tkui_window *window, unsigned flags);
/**
 * @brief Returns the window flags; a normal window has the first three, a Windows dialog has zero.
 * @param window The current thread window; NULL is not allowed.
 * @return The combination tkui_window_flag; 0 for a window without flags or in case of error.
 * @note In SDL outside of Windows, MINIMIZE_BUTTON/MAXIMIZE_BUTTON indicate system layout
 * policy, not guaranteed button availability; the dialog does not have RESIZABLE.
 */
unsigned tkui_window_get_flags(const tkui_window *window);
/**
 * @brief Specifies the size of the inner area in terms of points (1..16000) for the window in
 * its normal state.
 * @param window The current thread window; NULL is not allowed.
 * @param width The width of the inner area at the points 1 to 16000.
 * @param height Height of the inner region at points 1 to 16000.
 * @return TKUI_OK on success, or an error code.
 * @note The size is limited by the set size_limits. In SDL, the request is confirmed by the OS
 * asynchronously; the getter reads the actual size.
 */
tkui_status tkui_window_set_client_size(tkui_window *window, int width, int height);
/**
 * @brief Reads the size of the inner area at the given points; both output pointers are required.
 * @param window The current thread window; NULL is not allowed.
 * @param[out] width Mandatory address for the size of the inner area at the point.
 * @param[out] height Mandatory address for the size of the inner area at the point.
 * @return TKUI_OK on success, or an error code.
 */
tkui_status tkui_window_get_client_size(const tkui_window *window, int *width, int *height);

/**
 * @brief Read the current client size and the display's usable area for window placement.
 * @param window Borrowed live window on the UI thread.
 * @param client_size Optional client rectangle with origin zero.
 * @param work_area Optional usable display rectangle in desktop coordinates.
 * @return OK, ARGUMENT, THREAD or PLATFORM. At least one output is required. All measurements
 *     use window-system coordinates, as accepted by tkui_window_set_position.
 */
tkui_status tkui_window_get_screen_geometry(const tkui_window *window,
                                            tkui_rect *client_size,
                                            tkui_rect *work_area);

/**
 * @brief Request a window position in the window system's desktop coordinate space.
 * @param window Borrowed live window on the UI thread.
 * @param x Horizontal desktop coordinate.
 * @param y Vertical desktop coordinate.
 * @return OK on submission, ARGUMENT, THREAD or PLATFORM if placement is unavailable.
 */
tkui_status tkui_window_set_position(tkui_window *window, int x, int y);

/**
 * @brief Ask the window system to raise and activate a shown window.
 * @param window Borrowed live window on the UI thread.
 * @return OK on submission, ARGUMENT, THREAD or PLATFORM on failure.
 */
tkui_status tkui_window_raise(tkui_window *window);

/**
 * @brief Request entering or leaving desktop fullscreen.
 * @param window Borrowed live window on the UI thread.
 * @param fullscreen Nonzero to enter fullscreen, zero to restore the previous window state.
 * @return OK on submission, ARGUMENT, THREAD or PLATFORM on failure. The request can be asynchronous.
 */
tkui_status tkui_window_set_fullscreen(tkui_window *window, int fullscreen);

/**
 * @brief Read the window system's current fullscreen state.
 * @param window Borrowed live window on the UI thread.
 * @param fullscreen Required output, assigned one in fullscreen or zero otherwise.
 * @return OK, ARGUMENT, THREAD or PLATFORM on failure. Output changes on success.
 */
tkui_status tkui_window_get_fullscreen(const tkui_window *window, int *fullscreen);
/**
 * @brief Limits the size of the inner area at the given points; zero means no limit.
 * @param window The current thread window; NULL is not allowed.
 * @param min_width Minimum width of the inner area at the points 0 to 16000; 0 removes the
 *     restriction.
 * @param min_height Minimum height of the inner area at points between 0 and 16000; 0 removes
 *     the restriction.
 * @param max_width The maximum width of the inner area at the points 0 to 16000; 0 removes the
 *     restriction.
 * @param max_height The maximum height of the inner area at the points 0 to 16000; 0 removes
 *     the restriction.
 * @return TKUI_OK on success, or an error code.
 * @note Values 0..16000; non-zero maximum not less than minimum. Also works when resized with
 * the mouse. The window must be in normal state. In SDL, the SDK adoption publishes new DIP
 * borders; a late resource preparation error does not cancel them, a repeated update_layout
 * finishes the preparation.
 */
tkui_status tkui_window_set_size_limits(
    tkui_window *window, int min_width, int min_height, int max_width, int max_height);
/**
 * @brief Reads size limits; all four output pointers are required.
 * @param window The current thread window; NULL is not allowed.
 * @param[out] min_width Required address for the "minimum width" of the inner area at the
 *     point; 0 means no limit for the borders.
 * @param[out] min_height Required address for the "minimum height" of the inner area at the
 *     point; 0 means no limit for the borders.
 * @param[out] max_width Required address for the "maximum width" of the inner area at the
 *     point; 0 means no limit for the borders.
 * @param[out] max_height Required address for the "maximum height" of the inner area at the
 *     point; 0 means no limit for the borders.
 * @return TKUI_OK on success, or an error code.
 */
tkui_status tkui_window_get_size_limits(
    const tkui_window *window, int *min_width, int *min_height, int *max_width, int *max_height);
/**
 * @brief Returns the root area to which the window elements are added.
 * @param window An existing window.
 * @return A pointer to the root area, or NULL if the window is not available.
 */
tkui_widget *tkui_window_root(tkui_window *window);
/**
 * @brief Displays a window, refreshes its image, and selects the first available item.
 * @param window The window to display.
 * @return No return value.
 */
void tkui_window_show(tkui_window *window);
/**
 * @brief Starts a change group with a deferred window recalculation.
 * @param window The active window of the current thread.
 * @note Nested changesets are allowed. Text, input, events, visibility, and keyboard input are
 * changed immediately; sizes and coordinates are updated after the last end_update. Complete
 * the changeset before displaying a window, opening a modal dialog, or returning to the message
 * loop. SDL rejects displaying the window with the active package and entering the common queue
 * with an unfinished package of any live window, including windows of another application in
 * the same UI thread.
 * @return TKUI_OK on success, or an error code.
 */
tkui_status tkui_window_begin_update(tkui_window *window);
/**
 * @brief Ends the change group; the last call recalculates the window once if there are
 * changes.
 * @param window Window with unfinished begin_update.
 * @return TKUI_OK on success; TKUI_ERROR_ARGUMENT on lack of corresponding begin_update or
 * other validation/placement error. If placement fails, the SDL package is already completed,
 * accumulated properties are preserved; update_layout repeats the preparation.
 */
tkui_status tkui_window_end_update(tkui_window *window);
/**
 * @brief Shows the hidden accessible window modally and returns the result after completion.
 * @param window The current thread window; NULL is not allowed.
 * @param owner Owner; NULL uses the assigned owner or the active application window.
 * @note The nested loop processes messages by temporarily disabling available visible stream
 * and owner windows. The original state of disabled windows is retained. Exit hides the dialog
 * and saves the items for reading and re-display. Crosshair and Escape without the cancel
 * button give CANCEL. Each display discards the result. After use call tkui_window_destroy. If
 * error returns TKUI_DIALOG_NONE, the reason is available through tkui_app_last_status. When
 * the application exits, it returns CANCEL.
 * @return Result of closure; CANCEL when exiting the application, NONE when display error; reason
 *     in
 *     tkui_app_last_status.
 */
tkui_dialog_result tkui_window_show_dialog(tkui_window *window, tkui_window *owner);
/**
 * @brief Starts a mode display without nested message loop and waiting for result.
 * @param window The hidden accessible window of the current thread; NULL is not allowed.
 * @param owner The window of the same application or NULL for the assigned or active owner.
 * @return TKUI_OK after the display starts or error code; if error, no event is created.
 * @note Blocks a snapshot of available visible windows of the stream and owner as show_dialog.
 * Messages are handled by tkui_app_run or the host application loop. After the windows and
 * focus are restored, an irreversible TKUI_DIALOG_FINISHED is passed with the result in value.
 * Windows held by another modal display of this stream remain inaccessible. Normal exit hides
 * the dialog for re-display; hide, destroy and exit the loop end the display with CANCEL. When
 * source is destroyed, it is a resourceless entry; its result is still available via
 * tkui_window_get_dialog_result, the child elements are not available. The handler may
 * re-display the saved window, replace the handler, or delete the window. If the system handler
 * finishes the display when it starts, the event is possible before re
 */
tkui_status tkui_window_show_dialog_async(tkui_window *window, tkui_window *owner);

/**
 * @brief Shows the theme dialog, blocking only the owner window.
 * @param app The active application of the current thread; NULL is not allowed.
 * @param owner The active accessible app window to be locked for display; NULL is not allowed.
 * @param options Required settings and strings borrowed before return; content and
 *     close_button_text are not empty.
 * @note The owner is required; one such dialog per owner is allowed at a time. The title and
 * two action buttons are optional. The close button is located on the right, Escape always
 * performs a safe close. Only the explicitly selected button is accented by default and gets
 * Enter off the buttons. Long content scrolls. In SDL content uses the common ScrollView; Page
 * Up/Down and Home/End scroll text, bottom buttons remain visible. Without common text enabled
 * returns UNSUPPORTED. SDL lines are limited to 65536 bytes UTF-8 each; overrun returns FORMAT
 * without display.
 * @return The selected action or TKUI_CONTENT_DIALOG_NONE when closing and error. The error
 * cause is available through tkui_app_last_status; normal closing preserves TKUI_OK.
 */
tkui_content_dialog_result tkui_content_dialog_show(tkui_app *app,
                                                    tkui_window *owner,
                                                    const tkui_content_dialog_options *options);
/**
 * @brief Requests TKUI_CLOSE: the modal dialog is hidden, the non-modal is deleted.
 * @param window The current thread window; NULL is not allowed.
 * @return TKUI_OK on success, or an error code.
 */
tkui_status tkui_window_close(tkui_window *window);
/**
 * @brief Specifies the result; different from TKUI_DIALOG_NONE terminates the active modal dialog.
 * @param window The current thread window; NULL is not allowed.
 * @param result Output from tkui_dialog_result; NONE leaves the modal dialog open.
 * @return TKUI_OK on success, or an error code.
 * @note Exit calls TKUI_CLOSE; undo calls TKUI_DIALOG_NONE.
 */
tkui_status tkui_window_set_dialog_result(tkui_window *window, tkui_dialog_result result);
/**
 * @brief Returns the result of the window; the closed window record is available until the
 *     application is deleted.
 * @param window Writes the current thread window, including the closed window before the app is
 *     deleted; NULL returns NONE.
 * @return The last output of the window; TKUI_DIALOG_NONE if no output is specified or window is
 *     equal to
 *     NULL.
 */
tkui_dialog_result tkui_window_get_dialog_result(const tkui_window *window);
/**
 * @brief Specifies the button result passed to the modal window before TKUI_CLICK.
 * @param button A button for the supported type of current thread; NULL is considered an error.
 * @param result The result from tkui_dialog_result assigned to the modal window when the button is
 *     pressed.
 * @return TKUI_OK on success, or an error code.
 * @note The handler can reset the window output to TKUI_DIALOG_NONE to check the input. In a
 * non-modal window, the button output does not close the window automatically.
 */
tkui_status tkui_button_set_dialog_result(tkui_widget *button, tkui_dialog_result result);
/**
 * @brief Returns the result assigned to the button or TKUI_DIALOG_NONE.
 * @param button A button for the supported type of current thread; NULL is considered an error.
 * @return The designated output of the button is either TKUI_DIALOG_NONE without output or in case
 *     of error.
 */
tkui_dialog_result tkui_button_get_dialog_result(const tkui_widget *button);
/**
 * @brief Assigns the same window button to Enter; NULL unassignes.
 * @param window The current thread window; NULL is not allowed.
 * @param button The same window button or NULL to cancel the Enter action; ownership does not
 *     change.
 * @return TKUI_OK on success, or an error code.
 */
tkui_status tkui_window_set_accept_button(tkui_window *window, tkui_widget *button);
/**
 * @brief Returns the assigned button for Enter or NULL.
 * @param window The current thread window; NULL is not allowed.
 * @return Borrowed button Enter or NULL without assignment or error.
 */
tkui_widget *tkui_window_get_accept_button(const tkui_window *window);
/**
 * @brief Assigns the button of the same window to Escape; NULL unassignes.
 * @param window The current thread window; NULL is not allowed.
 * @param button Button of the same window or NULL to cancel Escape; ownership does not change.
 * @return TKUI_OK on success, or an error code.
 * @note If the button output is TKUI_DIALOG_NONE, it is replaced with TKUI_DIALOG_CANCEL.
 */
tkui_status tkui_window_set_cancel_button(tkui_window *window, tkui_widget *button);
/**
 * @brief Returns the assigned button for Escape or NULL.
 * @param window The current thread window; NULL is not allowed.
 * @return Borrowed Escape button or NULL without assignment or error.
 */
tkui_widget *tkui_window_get_cancel_button(const tkui_window *window);
/**
 * @brief Displays a system message and returns the selected button.
 * @param app The active application of the current thread; NULL is not allowed.
 * @param owner Window of the same application or NULL for display without owner; borrowed until
 *     returned.
 * @param title Borrowed header with zero before return; wchar_t when wchar_t=2, Unicode scalars
 *     when wchar_t=4; NULL is not allowed.
 * @param text Non-null text in the same encoding as title, borrowed for the duration of the call.
 * @param buttons Set of system buttons from tkui_message_box_buttons.
 * @param icon System icon from tkui_message_box_icon.
 * @param default_button The default button index, starting from zero, in enumerative order.
 * @note owner — the active accessible window app or NULL. Only the owner is blocked. In SDL,
 * synchronous display blocks the UI thread and runner until the response. Accumulated owner
 * input is excluded before return; lifecycle events and other windows are kept in queue. Before
 * display, gestures are cancelled and the owner popup is closed. If the undo handler has
 * closed/disabled the owner, started an update package or requested quit, the dialog is not
 * displayed and NONE is returned. TKUI_DIALOG_NONE means an error; the reason is available via
 * tkui_app_last_status. System layout and accessibility are determined by the OS backend;
 * Windows uses system accessibility tools, including high contrast. Linux accessibility is
 * tested separately.
 * @return The selected button or TKUI_DIALOG_NONE when error; cause in tkui_app_last_status.
 */
tkui_dialog_result tkui_message_box(tkui_app *app,
                                    tkui_window *owner,
                                    const wchar_t *title,
                                    const wchar_t *text,
                                    tkui_message_box_buttons buttons,
                                    tkui_message_box_icon icon,
                                    int default_button);
/**
 * @brief Displays the system dialog for selecting a file, save path, or folder, and replaces
 * selection entirely on success.
 * @param app The active application of the current thread; NULL is not allowed.
 * @param owner Window of the same application or NULL for display without owner; borrowed until
 *     returned.
 * @param options Required settings; structure, filters, and strings are borrowed only during
 *     call.
 * @param[in,out] selection Mandatory possessive result, initially reset; successful selection
 *     frees old paths and passes new ones.
 * @return TKUI_DIALOG_OK when selected, TKUI_DIALOG_CANCEL when canceled, TKUI_DIALOG_NONE when
 *     error with
 * tkui_app_last_status.
 * @note The dialog does not open or write files. owner of the same app or NULL. The
 * experimental SDL backend so far returns UNSUPPORTED for SHOW_HIDDEN, NO_DEREFERENCE_LINKS,
 * non-zero filter_index, non-empty default_extension, and masks not represented by the SDL
 * extension list. If the SDK does not report the selected filter, the index is 0. In SDL,
 * synchronous waiting handles frames and new events from other windows/applications. Owner
 * input during display is excluded; other owner events, previous queue, and QUIT are postponed
 * until the SDK responds. Other window handlers can change the tree; owner resources are held
 * until the SDK responds. Closing the owner returns CANCEL, runner error is NONE, previous
 */
tkui_dialog_result tkui_file_dialog_show(tkui_app *app,
                                         tkui_window *owner,
                                         const tkui_file_dialog_options *options,
                                         tkui_file_selection *selection);
/**
 * @brief Frees paths and reset the result; NULL and recall are allowed.
 * @param selection The previously reset result or the result of a selection; NULL is allowed.
 *     All paths belonging to it are released.
 * @return No return value.
 */
void tkui_file_selection_clear(tkui_file_selection *selection);
/**
 * @brief Selects a color; updates color and custom_colors only if OK, otherwise preserves options.
 * @param app The active application of the current thread; NULL is not allowed.
 * @param owner Window of the same application or NULL for display without owner; borrowed until
 *     returned.
 * @param[in,out] options Required source color and palette; if confirmed contain selected
 *     colors 0x00RRGGBB.
 * @return TKUI_DIALOG_OK when selected, TKUI_DIALOG_CANCEL when canceled or TKUI_DIALOG_NONE
 *     when error; caused by tkui_app_last_status.
 */
tkui_dialog_result tkui_color_dialog_show(tkui_app *app,
                                          tkui_window *owner,
                                          tkui_color_dialog_options *options);

/**
 * @brief Receives a valid working color from the dialog on the UI thread.
 * @param color Working RGB color in 0x00RRGGBB format.
 * @param context Borrowed caller data, which may be NULL.
 * @return No return value. The caller restores any temporary preview after cancel or error.
 */
typedef void (*tkui_color_preview_fn)(tkui_color color, void *context);

/**
 * @brief Displays the color dialog and reports changes before confirmation.
 * @param app Live application on the UI thread, not NULL.
 * @param owner Borrowed window of the same application, or NULL for no owner.
 * @param options Borrowed initial color and custom palette, updated only on OK, not NULL.
 * @param preview Optional callback invoked when the valid working RGB color changes.
 * @param context Borrowed callback data, which may be NULL.
 * @return OK, CANCEL, or NONE on error with details in tkui_app_last_status.
 */
tkui_dialog_result tkui_color_dialog_show_preview(tkui_app *app,
                                                  tkui_window *owner,
                                                  tkui_color_dialog_options *options,
                                                  tkui_color_preview_fn preview,
                                                  void *context);

/**
 * @brief Opens the shared editor with solid color, opacity and gradient modes.
 * @param app Borrowed application on its UI thread, not NULL.
 * @param owner Borrowed window of the same application, or NULL.
 * @param options Initial and confirmed values, not NULL. Cancel and errors preserve them.
 * @return OK on Apply, CANCEL on dismissal, or NONE with details in tkui_app_last_status.
 */
tkui_dialog_result tkui_color_editor_show(tkui_app *app,
                                          tkui_window *owner,
                                          tkui_color_editor_options *options);
/**
 * @brief Selects the font and color of the text; updates options only after confirmation.
 * @param app The active application of the current thread; NULL is not allowed.
 * @param owner Window of the same application or NULL for display without owner; borrowed until
 *     returned, temporarily locked and returned to focus after closing the dialog.
 * @param[in,out] options Mandatory structure, available until returned; does not transfer
 *     ownership. Empty family and zero size are taken from the topic; other restrictions are
 *     described in the type.
 * @return TKUI_DIALOG_OK after selection, TKUI_DIALOG_CANCEL when canceling or closing the
 *     owner, TKUI_DIALOG_NONE when error; the reason for the error is in tkui_app_last_status.
 * @note The general dialog shows the size in DIP (1/96 inch). The result is rounded to an
 *     integer DIP in the range 1..96. SDL uses the general text stack, local family directory
 *     and theme contrast; without text/directory returns NONE with the status
 *     TKUI_ERROR_UNSUPPORTED. The high contrast layout is taken from the system adapter; HFONT
 *     is not created.
 */
tkui_dialog_result tkui_font_dialog_show(tkui_app *app,
                                         tkui_window *owner,
                                         tkui_font_dialog_options *options);
/**
 * @brief Closes the window and releases its child elements.
 * @param window Window; NULL and reclosing of a deleted window is allowed.
 * @note Can be called from the handler. System windows are deleted immediately, and the memory
 * of the elements and the handler data are released after the active processing is completed.
 * The window entry is kept until the application is deleted, the child pointers lose effect
 * after the removal is completed. The TKUI_CLOSE event is not created when the direct call is
 * made.
 * @return No return value.
 */
void tkui_window_destroy(tkui_window *window);
/**
 * @brief Borrows the window object from the current backend without transferring ownership.
 * @param widget A live UI thread element, not NULL.
 * @return SDL_Window* only for TKUI_WINDOW; virtual components return NULL with UNSUPPORTED.
 * Error/NULL also returns NULL.
 * @note The recipient must not destroy the object; it lives until the window is removed by the
 *     library.
 */
void *tkui_native_handle(const tkui_widget *widget);

/**
 * @brief Create a child widget and recalculate the window layout.
 * @param parent Non-null window, layout container or TKUI_TAB_VIEW_ITEM. A window uses its root.
 *     A TKUI_TAB_VIEW accepts only TKUI_TAB_VIEW_ITEM children. A TKUI_TOOL_BAR accepts buttons,
 *     TKUI_SPACER separators and hidden TKUI_MENU_FLYOUT children.
 * @param kind Child widget kind. TKUI_WINDOW is invalid here. Create TKUI_TAB_VIEW_ITEM only
 *     inside TKUI_TAB_VIEW. A new TKUI_GRID_LAYOUT starts at 1 × 1 and TKUI_FORM_LAYOUT at 1 × 2.
 * @param text Non-null, NUL-terminated wide-string text copied by the widget. TKUI_COMBO_BOX uses
 *     it as the empty-selection prompt. TKUI_LIST_VIEW, TKUI_LIST_BOX and TKUI_TREE_VIEW display
 *     it when there are no rows. TKUI_NUMBER_BOX treats it as uncommitted input. TKUI_PROGRESS_BAR
 *     and TKUI_RATING_CONTROL use it as a caption. TKUI_PROGRESS_SPINNER exposes it as a
 *     description through its getter.
 * @return A widget owned by the window, or NULL on error.
 * @note A grid or form needs a free cell. A menu occupies no cell. An empty string is valid.
 *     The SDL backend reports TKUI_ERROR_UNSUPPORTED for a nonempty caption on kinds without
 *     their own text model.
 */
tkui_widget *tkui_create(tkui_widget *parent, tkui_widget_kind kind, const wchar_t *text);

/**
 * @brief Creates a horizontal toolbar with automatic overflow.
 * @param parent Borrowing container of current thread; not NULL, owns result.
 * @return New panel in the tree ownership or NULL on argument, memory or platform error.
 * @note Commands are created by regular button factories with this panel as parent. Subtle
 * buttons are initialized; explicit styles are preserved. Arrows and Home/End move the focus
 * within the panel, Tab moves the panel one stop. Size and gap are set by tkui_layout. Initial
 * width = TKUI_FILL, height = TKUI_AUTO, padding = 4 DIP, gap = 2 DIP.
 */
tkui_widget *tkui_tool_bar(tkui_widget *parent);
/**
 * @brief Adds a decorative separator between the panel command groups.
 * @param widget Borrowed TKUI_TOOL_BAR from current thread; not NULL, owns result.
 * @return Borrowed separator or NULL on error; empty outer groups are hidden.
 * @note The divider does not take focus, maintains general order and scales by DPI.
 */
tkui_widget *tkui_tool_bar_add_separator(tkui_widget *widget);
/**
 * @brief Specifies a rule to move the immediate child command to the overflow menu.
 * @param item Borrowed button from the Button family within TKUI_TOOL_BAR; not NULL. Overflow
 *     utility button and separators are not allowed.
 * @param overflow AS_NEEDED, NEVER or ALWAYS; initial value AS_NEEDED.
 * @return TKUI_OK either argument or thread error; if error, the previous rule is retained.
 * @note The port saves the command's visibility setting, its handler, the bookmark, and the
 * attached menu. While the button is hidden on the panel due to overflow,
 * tkui_get_visible(item) returns 0.
 */
tkui_status tkui_tool_bar_set_item_overflow(tkui_widget *item, tkui_tool_bar_overflow overflow);
/**
 * @brief Returns the move rule of the immediate child command of the panel.
 * @param item Borrowed button from the current thread panel; not NULL, service button is disabled.
 * @return Current rule or AS_NEEDED on error; cause in tkui_app_last_status.
 */
tkui_tool_bar_overflow tkui_tool_bar_get_item_overflow(const tkui_widget *item);
/**
 * @brief Returns the number of user-visible commands moved to the overflow.
 * @param widget Borrowed from the current thread's TKUI_TOOL_BAR; not NULL.
 * @return The number of commands without separators or 0 if no overflow or error.
 */
int tkui_tool_bar_get_overflow_count(const tkui_widget *widget);
/**
 * @brief Returns a utility open overflow button for tooltip and accessibility settings.
 * @param widget Borrowed from the current thread's TKUI_TOOL_BAR; not NULL.
 * @return The borrowed button is owned by the panel or NULL on error.
 * @note The button is visible when there is an overflow; its handler belongs to the panel and is
 *     not replaced.
 */
tkui_widget *tkui_tool_bar_get_overflow_button(const tkui_widget *widget);
/**
 * @brief Opens the current snapshot of the overflow commands under the service button.
 * @param widget Borrowed visible and accessible TKUI_TOOL_BAR of current thread; not NULL.
 * @return TKUI_OK when opening either argument, memory or platform error; empty panel is
 *     prohibited.
 * @note The command calls the button's source handler. Nested menus retain their own TKUI_MENU,
 * CHECK, and RADIO. SplitButton receives a separate command of the main action in the submenu.
 */
tkui_status tkui_tool_bar_show_overflow(tkui_widget *widget);

/**
 * @brief Creates a container of two panels with accessible mouse and keyboard separator.
 * @param parent Borrowing parent of current thread; not NULL, owns container.
 * @param orientation TKUI_HORIZONTAL positions the panels from left to right, TKUI_VERTICAL from
 *     top to bottom.
 * @return Container in tree ownership or NULL on error; cause in tkui_app_last_status.
 * @note The first two direct children, except the menu, form panels; the third is disabled. The
 * hidden panel does not take up space. Default position TKUI_AUTO, thickness 8 DIP.
 */
tkui_widget *tkui_splitter(tkui_widget *parent, tkui_orientation orientation);
/**
 * @brief Changes the axis of the panels without user events and cancels an incomplete capture.
 * @param widget Borrowed TKUI_SPLITTER of current thread; not NULL.
 * @param orientation TKUI_HORIZONTAL — from left to right, TKUI_VERTICAL — from top to bottom.
 * @return TKUI_OK either argument or thread error; failure preserves settings.
 */
tkui_status tkui_splitter_set_orientation(tkui_widget *widget, tkui_orientation orientation);
/**
 * @brief Returns the axis of the panels.
 * @param widget Borrowed TKUI_SPLITTER from current thread; NULL returns error.
 * @return Current axis or TKUI_HORIZONTAL if error.
 */
tkui_orientation tkui_splitter_get_orientation(const tkui_widget *widget);
/**
 * @brief Specifies the desired length of the first panel without user events.
 * @param widget Borrowed TKUI_SPLITTER of current thread; not NULL.
 * @param position Length in DIP, 0..32767; TKUI_AUTO keeps center when resize.
 * @return TKUI_OK either argument or thread error; active grab is dropped.
 * @note The actual length takes into account the restrictions of the panels and the available
 * area. Container indentation and divider thickness are not included in the position. Resize
 * retains the desired position.
 */
tkui_status tkui_splitter_set_position(tkui_widget *widget, int position);
/**
 * @brief Returns the stored desired length of the first panel.
 * @param widget Borrowed TKUI_SPLITTER from current thread; NULL returns error.
 * @return Length in DIP or TKUI_AUTO for centering and error.
 */
int tkui_splitter_get_position(const tkui_widget *widget);
/**
 * @brief Returns the actual length of the first visible panel rounded to the integer DIP.
 * @param widget Borrowed TKUI_SPLITTER from current thread; NULL returns error.
 * @return Non-negative length in DIP; 0 if no visible panels or error.
 */
int tkui_splitter_get_actual_position(const tkui_widget *widget);
/**
 * @brief Specifies the minimum length of panels without user events.
 * @param widget Borrowed TKUI_SPLITTER of current thread; not NULL.
 * @param first Minimum of the first panel in DIP, 0..32767; also takes into account its
 *     layout.min_*.
 * @param second Minimum of the second panel in DIP, 0..32767; also considers its layout.min_*.
 * @return TKUI_OK either argument or thread error; active grab is dropped.
 * @note In case of space constraints, the minimums are proportionally reduced without intersecting
 *     the panels.
 */
tkui_status tkui_splitter_set_minimum_sizes(tkui_widget *widget, int first, int second);
/**
 * @brief Returns the explicitly specified minimum length of the panel.
 * @param widget Borrowed TKUI_SPLITTER from current thread; NULL returns error.
 * @param pane Direct panel number: 0 or 1, including hidden panels.
 * @return Minimum length in DIP or 0 on error; layout.min_* is not included in the result.
 */
int tkui_splitter_get_minimum_size(const tkui_widget *widget, int pane);
/**
 * @brief Changes the thickness of the separator capture area without user events.
 * @param widget Borrowed TKUI_SPLITTER of current thread; not NULL.
 * @param thickness The thickness of the DIP is 1 to 64; the default is 8.
 * @return TKUI_OK either argument or thread error; active grab is dropped.
 */
tkui_status tkui_splitter_set_thickness(tkui_widget *widget, int thickness);
/**
 * @brief Returns the thickness of the separator grab area.
 * @param widget Borrowed TKUI_SPLITTER from current thread; NULL returns error.
 * @return Thickness in DIP or 0 in case of error.
 */
int tkui_splitter_get_thickness(const tkui_widget *widget);

/**
 * @brief Creates a document area with a tab bar and an add button.
 * @param parent Existing window, layout container or tab page. Must be non-null. The window
 *     owns the new widget.
 * @return A new widget owned by the window tree, or NULL on error. Get the error using
 *     tkui_app_last_status.
 */
tkui_widget *tkui_tab_view(tkui_widget *parent);
/**
 * @brief Adds a tab; the returned element places the child elements vertically.
 * @param view The TKUI_TAB_VIEW tab area of the current thread that owns the new tab; NULL is
 *     not allowed.
 * @param header The tab header to be copied to wchar_t with a terminating NUL; NULL is not allowed.
 * @return New tab owned by view or NULL on creation error.
 */
tkui_widget *tkui_tab_view_add_item(tkui_widget *view, const wchar_t *header);
/**
 * @brief Delete the tab and its contents; the numbers start from zero.
 * @param view TKUI_TAB_VIEW tab area of current thread; NULL is not allowed.
 * @param index Tab number from 0 to the number of items minus one.
 * @return TKUI_OK on success, or an error code.
 */
tkui_status tkui_tab_view_remove_item(tkui_widget *view, int index);
/**
 * @brief Returns the number of tabs or 0 on error.
 * @param view TKUI_TAB_VIEW tab area of current thread; NULL is not allowed.
 * @return The number of tabs or 0 if error.
 */
int tkui_tab_view_get_count(const tkui_widget *view);
/**
 * @brief Returns a tab by number or NULL on error.
 * @param view TKUI_TAB_VIEW tab area of current thread; NULL is not allowed.
 * @param index Tab number from 0 to the number of items minus one.
 * @return Borrowed tab by index or NULL on error.
 */
tkui_widget *tkui_tab_view_get_item(const tkui_widget *view, int index);
/**
 * @brief Selects a tab; -1 hides the contents. Change is created by TKUI_CHANGE.
 * @param view TKUI_TAB_VIEW tab area of current thread; NULL is not allowed.
 * @param index Item number from zero; -1 deselects.
 * @return TKUI_OK on success, or an error code.
 */
tkui_status tkui_tab_view_set_current_index(tkui_widget *view, int index);
/**
 * @brief Returns the selected tab number or -1 without selection.
 * @param view TKUI_TAB_VIEW tab area of current thread; NULL is not allowed.
 * @return The number of the selected tab or -1 without selection.
 */
int tkui_tab_view_get_current_index(const tkui_widget *view);
/**
 * @brief Moves the tab and creates TKUI_TAB_REORDERED, saving the selected document.
 * @param view TKUI_TAB_VIEW tab area of current thread; NULL is not allowed.
 * @param from The base tab number from 0 to the number of tabs minus one.
 * @param to New tab number after moving within the same range.
 * @return TKUI_OK on success, or an error code.
 */
tkui_status tkui_tab_view_move_item(tkui_widget *view, int from, int to);
/**
 * @brief Specifies the width distribution of tab headers.
 * @param view TKUI_TAB_VIEW tab area of current thread; NULL is not allowed.
 * @param mode EQUAL, SIZE_TO_CONTENT or COMPACT from tkui_tab_width_mode.
 * @return TKUI_OK on success, or an error code.
 */
tkui_status tkui_tab_view_set_tab_width_mode(tkui_widget *view, tkui_tab_width_mode mode);
/**
 * @brief Returns the width distribution of headers; on error EQUAL.
 * @param view TKUI_TAB_VIEW tab area of current thread; NULL is not allowed.
 * @return Distribution of header width; if EQUAL is not set.
 */
tkui_tab_width_mode tkui_tab_view_get_tab_width_mode(const tkui_widget *view);
/**
 * @brief Shows or hides the New Tab Request button.
 * @param view TKUI_TAB_VIEW tab area of current thread; NULL is not allowed.
 * @param visible Zero hides the corresponding element, non-zero shows.
 * @return TKUI_OK on success, or an error code.
 */
tkui_status tkui_tab_view_set_add_button_visible(tkui_widget *view, int visible);
/**
 * @brief Returns the visibility of the add button; on error 0.
 * @param view TKUI_TAB_VIEW tab area of current thread; NULL is not allowed.
 * @return Indicates the visibility of the add button; 0 for error.
 */
int tkui_tab_view_get_add_button_visible(const tkui_widget *view);
/**
 * @brief Allows the user to drag and drop tabs.
 * @param view TKUI_TAB_VIEW tab area of current thread; NULL is not allowed.
 * @param enabled Zero disables the setting, non-zero enables.
 * @return TKUI_OK on success, or an error code.
 */
tkui_status tkui_tab_view_set_can_reorder(tkui_widget *view, int enabled);
/**
 * @brief Returns the permission to drag tabs; 0 on error.
 * @param view TKUI_TAB_VIEW tab area of current thread; NULL is not allowed.
 * @return Allow tab drag; 0 if error.
 */
int tkui_tab_view_get_can_reorder(const tkui_widget *view);
/**
 * @brief Controls the close button and Ctrl+F4; by default, closing is enabled.
 * @param item TKUI_TAB_VIEW_ITEM tab of current thread; NULL is not allowed.
 * @param closable Zero prohibits user closure, non-zero allows.
 * @return TKUI_OK on success, or an error code.
 */
tkui_status tkui_tab_view_item_set_closable(tkui_widget *item, int closable);
/**
 * @brief Returns the permission to close the tab; 0 on error.
 * @param item TKUI_TAB_VIEW_ITEM tab of current thread; NULL is not allowed.
 * @return Allow tab closure; 0 on error.
 */
int tkui_tab_view_item_get_closable(const tkui_widget *item);
/**
 * @brief Copy the icon text; an empty string hides the icon. NULL is not allowed.
 * @param item TKUI_TAB_VIEW_ITEM tab of current thread; NULL is not allowed.
 * @param icon_text The icon text to be copied into wchar_t; empty string hides the icon, NULL is
 *     not allowed.
 * @return TKUI_OK on success, or an error code.
 */
tkui_status tkui_tab_view_item_set_icon_text(tkui_widget *item, const wchar_t *icon_text);
/**
 * @brief Copies the entire icon; the result includes a terminating NUL.
 * @param item TKUI_TAB_VIEW_ITEM tab of current thread; NULL is not allowed.
 * @param[out] buffer A full-text area with a terminating NUL or NULL for requesting the
 *     required capacity; ownership remains with the caller.
 * @param capacity The buffer capacity of wchar_t elements, including the terminating NUL; if
 *     NULL, no buffer is used.
 * @return Required number of wchar_t elements, including the terminator, or 0 on error.
 * @note Leaves buffer unchanged if its capacity is insufficient.
 */
size_t tkui_tab_view_item_get_icon_text(const tkui_widget *item, wchar_t *buffer, size_t capacity);
/**
 * @brief Creates a top-down child area.
 * @param parent An existing window, placement, or tab content; NULL is not allowed. The window
 *     takes ownership of the new item.
 * @return A pointer to a new area or NULL on error.
 */
tkui_widget *tkui_column_layout(tkui_widget *parent);
/**
 * @brief Creates a left-to-right child area.
 * @param parent An existing window, placement, or tab content; NULL is not allowed. The window
 *     takes ownership of the new item.
 * @return A pointer to a new area or NULL on error.
 */
tkui_widget *tkui_row_layout(tkui_widget *parent);

/**
 * @brief Returns the AUTO track without minimum and extra weight.
 * @return Initial track description; no memory is allocated.
 */
tkui_grid_track tkui_grid_track_default(void);
/**
 * @brief Creates a grid; rows and columns are initially AUTO sized.
 * @param parent The valid container of the current thread; not NULL, owns the result.
 * @param rows Number of rows from 1 to 1024; the product of rows and columns is no more than 65536.
 * @param columns Number of columns from 1 to 1024.
 * @note Children without an explicit cell occupy the empty cells in the order they are created.
 * Hidden children preserve space but do not affect the size of the tracks. Overflow is not
 * allowed. gap sets both spaces, padding sets indents; AUTO preserves the child's size, FILL
 * stretches it in the cell. The height of AUTO is centered vertically.
 * @return New grid or NULL; error is available via tkui_app_last_status.
 */
tkui_widget *tkui_grid_layout(tkui_widget *parent, int rows, int columns);
/**
 * @brief Creates a form with two common columns: the AUTO caption and the FILL field.
 * @param parent The valid container of the current thread; not NULL, owns the result.
 * @param rows Number of rows from 1 to 1024; rows are initially AUTO.
 * @return New form or NULL on error; ownership is in parent tree.
 */
tkui_widget *tkui_form_layout(tkui_widget *parent, int rows);
/**
 * @brief Atomically resizes the grid, keeping the existing track descriptions.
 * @param grid The valid grid or form of the current thread; not NULL.
 * @param rows The number of rows from 1 to 1024.
 * @param columns Number of columns from 1 to 1024; for form only 2; up to 65536 cells.
 * @return TKUI_OK or error; if memory or space is not enough, the previous grid is retained.
 */
tkui_status tkui_grid_set_dimensions(tkui_widget *grid, int rows, int columns);
/**
 * @brief Returns the number of rows in the active grid or form.
 * @param grid Borrowing grid of current thread; NULL allowed.
 * @return Number of rows or 0 for a non-working component.
 */
int tkui_grid_get_rows(const tkui_widget *grid);
/**
 * @brief Returns the number of columns of the active grid or form.
 * @param grid Borrowing grid of current thread; NULL allowed.
 * @return Number of columns or 0 for a non-active component.
 */
int tkui_grid_get_columns(const tkui_widget *grid);
/**
 * @brief Replaces the description of a single row of the grid or form.
 * @param grid The valid grid or form of the current thread; not NULL.
 * @param row The row index from zero, less than the number of rows.
 * @param track Borrowed valid description; not NULL, copied before return.
 * @return TKUI_OK or error; if error, the state is retained.
 */
tkui_status tkui_grid_set_row(tkui_widget *grid, int row, const tkui_grid_track *track);
/**
 * @brief Replaces the description of a single column of the grid or form.
 * @param grid The valid grid or form of the current thread; not NULL.
 * @param column Column index from zero, less than the number of columns.
 * @param track Borrowed valid description; not NULL, copied before return.
 * @return TKUI_OK or error; if error, the state is retained.
 */
tkui_status tkui_grid_set_column(tkui_widget *grid, int column, const tkui_grid_track *track);
/**
 * @brief Copy the description of a grid or form row.
 * @param grid Borrowing active grid of current thread; not NULL.
 * @param row The row index from zero, less than the number of rows.
 * @param track Host buffer; not NULL, saved on error.
 * @return TKUI_OK either argument or thread error.
 */
tkui_status tkui_grid_get_row(const tkui_widget *grid, int row, tkui_grid_track *track);
/**
 * @brief Copy the description of a grid or form column.
 * @param grid Borrowing active grid of current thread; not NULL.
 * @param column Column index from zero, less than the number of columns.
 * @param track Host buffer; not NULL, saved on error.
 * @return TKUI_OK either argument or thread error.
 */
tkui_status tkui_grid_get_column(const tkui_widget *grid, int column, tkui_grid_track *track);
/**
 * @brief Atomarly assigns a child to an explicit cell, rearranging automatic neighbors.
 * @param child The immediate child of the grid or shape of the current thread; not NULL.
 * @param row The first row index from zero.
 * @param column The index of the first column from zero.
 * @param row_span The number of joined rows, not less than 1; the range must fit.
 * @param column_span The number of joined columns, not less than 1.
 * @return TKUI_OK or error; intersection of explicit cells and lack of space are prohibited.
 */
tkui_status tkui_grid_set_cell(
    tkui_widget *child, int row, int column, int row_span, int column_span);
/**
 * @brief Returns the child to the automatic placement in the order of creation.
 * @param child The immediate child of the grid or shape of the current thread; not NULL.
 * @return TKUI_OK or error; ownership of child does not change.
 */
tkui_status tkui_grid_clear_cell(tkui_widget *child);
/**
 * @brief Returns the assigned cell, without allowing auto-placement.
 * @param child The immediate child of the grid or shape of the current thread; not NULL.
 * @param row Output string index; non-NULL; -1 for auto-placement.
 * @param column Output column index; not NULL; -1 for auto-placement.
 * @param row_span Default number of rows; not NULL; 1 for automatic placement.
 * @param column_span Default number of columns; not NULL; 1 for automatic placement.
 * @return TKUI_OK or error; all output values are saved in case of error.
 */
tkui_status tkui_grid_get_cell(
    const tkui_widget *child, int *row, int *column, int *row_span, int *column_span);
/**
 * @brief Atomically links two existing components to a form string.
 * @param form The valid form of the current thread; not NULL.
 * @param row The row index from zero, less than the number of rows.
 * @param label Signature is the immediate child of form; not NULL, different from field.
 * @param field Field is the immediate child of form; not NULL, ownership does not change.
 * @note Preserves text alignment; AUTO height is centered in the total string.
 * @return TKUI_OK or error; both assignments are saved on failure.
 */
tkui_status tkui_form_set_row(tkui_widget *form, int row, tkui_widget *label, tkui_widget *field);
/**
 * @brief Creates a vertical container with scrolling contents along both axes.
 * @param parent Existing container of current thread; NULL is not allowed. The window takes
 *     ownership of the new item.
 * @return A pointer to a new container or NULL on error.
 * @note Child elements are arranged from top to bottom with gap and padding. Nested rows and
 * columns are supported. Scroll bars appear automatically when overflow.
 */
tkui_widget *tkui_scroll_view(tkui_widget *parent);
/**
 * @brief Allows scrolling along the selected axes and immediately updates the layout without
 *     TKUI_CHANGE.
 * @param view The TKUI_SCROLL_VIEW container of the current thread; NULL is not allowed.
 * @param horizontal Zero prohibits horizontal scrolling, non-zero allows.
 * @param vertical Zero prohibits vertical scrolling, non-zero allows.
 * @return TKUI_OK on success, or an error code.
 * @note The disabled axis has zero offset; the content along this axis follows the size of the
 * visible area. The apparent fixed and minimum children's dimensions can result in cropping.
 */
tkui_status tkui_scroll_view_set_axes(tkui_widget *view, int horizontal, int vertical);
/**
 * @brief Reads the allowed scroll axes.
 * @param view The TKUI_SCROLL_VIEW container of the current thread; NULL is not allowed.
 * @param[out] horizontal Address of the horizontal scroll attribute: 0 or 1; NULL skips the axis.
 * @param[out] vertical Address of the vertical scroll attribute: 0 or 1; NULL skips the axis.
 * @return TKUI_OK on success or error code; at least one output address must be non-zero.
 */
tkui_status tkui_scroll_view_get_axes(const tkui_widget *view, int *horizontal, int *vertical);
/**
 * @brief Changes the scroll offset immediately, limiting it to a range, without TKUI_CHANGE.
 * @param view The TKUI_SCROLL_VIEW container of the current thread; NULL is not allowed.
 * @param x Horizontal displacement at the points of reference; negative values are not allowed.
 * @param y Vertical displacement at the points of reference; negative values are not allowed.
 * @return TKUI_OK on success or error code; offset remains zero on disabled axis.
 */
tkui_status tkui_scroll_view_set_offset(tkui_widget *view, int x, int y);
/**
 * @brief Reads the current offset relative to the beginning of the content.
 * @param view The TKUI_SCROLL_VIEW container of the current thread; NULL is not allowed.
 * @param[out] x Address of the horizontal offset at the conditional points; NULL omits the value.
 * @param[out] y The vertical offset address at the conditional points; NULL omits the value.
 * @return TKUI_OK on success or error code; at least one output address must be non-zero.
 */
tkui_status tkui_scroll_view_get_offset(const tkui_widget *view, int *x, int *y);
/**
 * @brief Reads the size of the placed content together with internal indents.
 * @param view The TKUI_SCROLL_VIEW container of the current thread; NULL is not allowed.
 * @param[out] width Address of the content width in conditional points; NULL omits the value.
 * @param[out] height The height of the contents in the given points; NULL omits the value.
 * @return TKUI_OK on success or error code; at least one output address must be non-zero.
 */
tkui_status tkui_scroll_view_get_content_size(const tkui_widget *view, int *width, int *height);
/**
 * @brief Minimally scrolls the container, immediately opening the child area without TKUI_CHANGE.
 * @param view The TKUI_SCROLL_VIEW container of the current thread; NULL is not allowed.
 * @param child Borrowing a visible and placed child of a view in the same tree; NULL and the
 *     view itself are not allowed. Ownership of the element does not change.
 * @return TKUI_OK on success or error code; disabled axes do not scroll.
 */
tkui_status tkui_scroll_view_scroll_into_view(tkui_widget *view, tkui_widget *child);
/**
 * @brief Creates a text label.
 * @param parent An existing window, placement, or tab content; NULL is not allowed. The window
 *     takes ownership of the new item.
 * @param text Text in wchar_t with a terminating NUL; NULL is not allowed.
 * @return Pointer to record or NULL on error.
 */
tkui_widget *tkui_label(tkui_widget *parent, const wchar_t *text);
/**
 * @brief Allows mouse and keyboard selection of the label; disabled by default.
 * @param widget The TKUI_LABEL of the current thread; NULL is not allowed, ownership does not
 *     change.
 * @param selectable Zero prohibits selection, non-zero allows.
 * @return TKUI_OK or argument, thread, system style, or placement error.
 * @note On sets TKUI_FOCUS_STRONG, off sets TKUI_FOCUS_NONE and removes focus. Switching mode
 * and tkui_set_text clear the selection without events. Shift+arrows, Home/End, Ctrl+Home/End,
 * Ctrl+A/C and Ctrl+Insert are supported. Text remains unavailable for editing.
 */
tkui_status tkui_label_set_selectable(tkui_widget *widget, int selectable);

/**
 * @brief Link the feature to a record in the system accessibility tree.
 * @param widget A live component of the UI thread, not NULL.
 * @param label Borrowing Label of the same window, different from the widget, or NULL to unlink.
 * @return OK or argument, thread, or lifetime error. Deleting the label breaks the connection.
 */
tkui_status tkui_set_labelled_by(tkui_widget *widget, tkui_widget *label);
/**
 * @brief Reads the permission to highlight the caption text.
 * @param widget The TKUI_LABEL of the current thread; NULL is not allowed, is borrowed.
 * @return 1 for allowed allocation; 0 for denied or error.
 */
int tkui_label_get_selectable(const tkui_widget *widget);
/**
 * @brief Specifies a directional selection without events; end is the active end.
 * @param widget Selectable TKUI_LABEL of the current thread; NULL is not allowed.
 * @param start The non-negative anchor index in UTF-16 code units without a terminating NUL.
 * @param end Non-negative non-exclusive UTF-16 ending; end less than start is allowed.
 * @return TKUI_OK either argument or thread error.
 * @note Indexes are limited to the length of the text; the selection extends to integer
 * surrogate pairs. At start == end, the carriage inside the pair moves before the pair. The
 * ownership of the text does not change. The SDL backend extends the boundaries to integer
 * Unicode graphs, including combining/ZWJ and CRLF.
 */
tkui_status tkui_label_set_selection(tkui_widget *widget, int start, int end);
/**
 * @brief Reads UTF-16 ordered selection boundaries without a terminating NUL.
 * @param widget Selectable TKUI_LABEL of the current thread; NULL is not allowed.
 * @param[out] start The output start of the range; not NULL, not changed on error.
 * @param[out] end Output non-exclusive end of range; not NULL, not changed on error.
 * @return TKUI_OK either argument or thread error; ownership of the label is not changed.
 */
tkui_status tkui_label_get_selection(const tkui_widget *widget, int *start, int *end);
/**
 * @brief Reads the selected text entirely, leaving the insufficient buffer unchanged.
 * @param widget Selectable TKUI_LABEL of the current thread; NULL is not allowed.
 * @param[out] buffer A wchar_t or NULL buffer for requesting size; owned by the caller. Windows
 * uses UTF-16; SDL on Linux uses Unicode scalars with wchar_t=4.
 * @param capacity The buffer capacity in wchar_t with zero; NULL is ignored.
 * @return The required number of wchar_t with a terminating NUL; 1 for empty selection, 0 for
 *     error.
 */
size_t tkui_label_get_selected_text(const tkui_widget *widget, wchar_t *buffer, size_t capacity);
/**
 * @brief Copy the selected text to the system clipboard without changing the selection and events.
 * @param widget Selectable TKUI_LABEL of the current thread; NULL is not allowed.
 * @return TKUI_OK or argument, thread, memory, or clipboard access error.
 * @note An empty selection preserves the clipboard. The title retains ownership of the text;
 * the system gets an independent copy. Software copying is available even with the title
 * disabled.
 */
tkui_status tkui_label_copy_selection(tkui_widget *widget);
/**
 * @brief Creates a single-line rounded status or importance label.
 * @param parent An existing window, placement, or tab content; NULL is not allowed. The window
 *     takes ownership of the new item.
 * @param text Text in wchar_t with a terminating NUL; NULL is not allowed.
 * @return Pointer to a tag or NULL on error.
 * @note Text is centered on both axes by default; long text ends with a colon. Horizontal
 * alignment is changed via tkui_set_text_align. Auto-size takes into account the selected font
 * and internal indents; the initial indents are equal to 4 points. Colors, radius, font and
 * indents can be redefined via tkui_style. The tag does not accept input and does not receive
 * keyboard input automatically.
 */
tkui_widget *tkui_badge(tkui_widget *parent, const wchar_t *text);
/**
 * @brief Creates an image area with centered, proportional insertion and a decorative rounded
 * border.
 * @param parent Existing window, layout container or tab page. Must be non-null. The window
 *     owns the new widget.
 * @note Without an image, the automatic size is 160 x 120 pixels plus border and indentation.
 * The component does not receive keyboard input automatically and does not generate events when
 * it is loaded.
 * @return A new widget owned by the window tree, or NULL on error. Get the error using
 *     tkui_app_last_status.
 */
tkui_widget *tkui_picture_box(tkui_widget *parent);
/**
 * @brief Loads the first BMP, PNG, JPEG or GIF frame from a file with the wchar_t path.
 * @param widget The TKUI_PICTURE_BOX image area of the current thread; NULL is considered an error.
 * @param path The path to a file in wchar_t with a terminating NUL; borrowed before return,
 *     NULL is not allowed.
 * @return TKUI_OK on success, or an error code.
 * @note Format is determined by the content via stb_image; GIF is not animated. ICO, TIFF and
 * HD Photo return TKUI_ERROR_UNSUPPORTED without replacing the previous image. The file is
 * closed before returning. In case of error, the previous image is preserved. The decoded image
 * limit is 16,777,216 pixels (64 MiB). File errors return TKUI_ERROR_IO, format errors
 * TKUI_ERROR_FORMAT, memory errors TKUI_ERROR_MEMORY.
 */
tkui_status tkui_picture_box_load_file(tkui_widget *widget, const wchar_t *path);
/**
 * @brief Loads the same formats from the encoded bytes in memory.
 * @param widget The TKUI_PICTURE_BOX image area of the current thread; NULL is considered an error.
 * @param data Mandatory encoded bytes of the image; borrowed only until return.
 * @param size The number of available bytes in data, from 1 to INT_MAX.
 * @return TKUI_OK on success, or an error code.
 * @note The data is only needed before returning; the component owns the decoded image. NULL
 * data, zero size and size greater than INT_MAX return TKUI_ERROR_ARGUMENT. If an error occurs,
 * the previous image is retained; the limitations are the same as load_file.
 */
tkui_status tkui_picture_box_load_memory(tkui_widget *widget, const void *data, size_t size);
/**
 * @brief Loads encoded resource or RT_BITMAP; RT_GROUP_ICON is not supported.
 * @param widget The TKUI_PICTURE_BOX image area of the current thread; NULL is considered an error.
 * @param module HMODULE of the module with the resource; NULL selects the executable of the
 *     application.
 * @param name The wchar_t name or MAKEINTRESOURCEW identifier.
 * @param type Type wchar_t or MAKEINTRESOURCEW; NULL means RT_RCDATA.
 * @return TKUI_OK on success, or an error code.
 * @note For all supported formats, use RCDATA with full bytes of the file. In case of error,
 * the previous image is saved. The module is only needed until return.
 */
tkui_status tkui_picture_box_load_resource(tkui_widget *widget,
                                           void *module,
                                           const wchar_t *name,
                                           const wchar_t *type);
/**
 * @brief Releases the image and updates the placement without changing mode and style.
 * @param widget The TKUI_PICTURE_BOX image area of the current thread; NULL is considered an error.
 * @return TKUI_OK on success, or an error code.
 */
tkui_status tkui_picture_box_clear(tkui_widget *widget);
/**
 * @brief Writes the original image size in pixels; no image is 0 x 0.
 * @param widget The TKUI_PICTURE_BOX image area of the current thread; NULL is considered an error.
 * @param[out] width Required address for the source image width in pixels; no image
 *     0.
 * @param[out] height Required address for the source image height in pixels; without image 0.
 * @return TKUI_OK on success, or an error code.
 * @note Both pointers are mandatory; errors do not affect the output values.
 */
tkui_status tkui_picture_box_get_image_size(const tkui_widget *widget, int *width, int *height);
/**
 * @brief Changes the image placement mode and updates the component.
 * @param widget The TKUI_PICTURE_BOX image area of the current thread; NULL is considered an error.
 * @param mode Image size from tkui_picture_size_mode.
 * @return TKUI_OK on success, or an error code.
 * @note The default size, centering and image size are based on a single pixel at 96 dpi. The
 * image size mode applies the image size with a frame width of 1 pixel and indentations on both
 * axes, taking into account min_width/min_height and ignoring width/height/grow until the mode
 * is changed. Saved layout settings are not changed. The image size is limited to 16000 pixels
 * per axis.
 */
tkui_status tkui_picture_box_set_size_mode(tkui_widget *widget, tkui_picture_size_mode mode);
/**
 * @brief Reads mode; if the element is not active, returns TKUI_PICTURE_ZOOM.
 * @param widget The TKUI_PICTURE_BOX image area of the current thread; NULL is considered an error.
 * @return Mode; returns TKUI_PICTURE_ZOOM if the element is not active.
 */
tkui_picture_size_mode tkui_picture_box_get_size_mode(const tkui_widget *widget);
/**
 * @brief Creates a separate GIF animation component with center insertion and preserving the aspect
 *     ratio.
 * @param parent Existing window, layout container or tab page. Must be non-null. The window
 *     owns the new widget.
 * @note The image area keeps a static display of the first frame of the GIF. The component does
 * not receive keyboard input automatically. Frame changes do not create events.
 * @return A new widget owned by the window tree, or NULL on error. Get the error using
 *     tkui_app_last_status.
 */
tkui_widget *tkui_gif_animation(tkui_widget *parent);
/**
 * @brief Loads a GIF from a file and automatically starts a multiframe image. The path to the
 * file is passed to wchar_t.
 * @param widget The GIF animation component TKUI_GIF_ANIMATION of the current thread; NULL is
 *     considered an error.
 * @param path The path to a file in wchar_t with a terminating NUL; borrowed before return,
 *     NULL is not allowed.
 * @return TKUI_OK on success, or an error code.
 * @note Uses the common stb_image decoder, takes into account transparency, frame positions,
 * previous frame deletion and number of replays. File is closed before return; COM is not used.
 * Frames are pre-decoded: up to 4096 frames, up to 64 MiB together with temporary memory areas.
 * Delays less than 20 ms are replaced by 100 ms. GIF without replay extension plays once. In
 * case of error the previous animation and its state are retained. Other formats are not
 * accepted.
 */
tkui_status tkui_gif_animation_load_file(tkui_widget *widget, const wchar_t *path);
/**
 * @brief Loads GIF from encoded bytes; the source memory is only needed until return.
 * @param widget The GIF animation component TKUI_GIF_ANIMATION of the current thread; NULL is
 *     considered an error.
 * @param data Mandatory encoded bytes of the image; borrowed only until return.
 * @param size The number of available bytes in data, from 1 to INT_MAX.
 * @return TKUI_OK on success, or an error code.
 */
tkui_status tkui_gif_animation_load_memory(tkui_widget *widget, const void *data, size_t size);
/**
 * @brief Loads GIF from resource; NULL module means EXE, NULL type — RT_RCDATA.
 * @param widget The GIF animation component TKUI_GIF_ANIMATION of the current thread; NULL is
 *     considered an error.
 * @param module Borrowed HMODULE with resource; NULL selects the application executable.
 * @param name The resource name wchar_t or MAKEINTRESOURCEW; NULL is not allowed.
 * @param type The resource type wchar_t or MAKEINTRESOURCEW; NULL selects RT_RCDATA.
 * @return TKUI_OK on success, or an error code.
 * @note name/type accepts wchar_t or MAKEINTRESOURCEW; module is only needed before return.
 */
tkui_status tkui_gif_animation_load_resource(tkui_widget *widget,
                                             void *module,
                                             const wchar_t *name,
                                             const wchar_t *type);
/**
 * @brief Releases frames and timer while preserving speed, display mode and style.
 * @param widget The GIF animation component TKUI_GIF_ANIMATION of the current thread; NULL is
 *     considered an error.
 * @return TKUI_OK on success, or an error code.
 */
tkui_status tkui_gif_animation_clear(tkui_widget *widget);
/**
 * @brief Starts or continues the GIF; an empty component returns TKUI_ERROR_ARGUMENT.
 * @param widget The GIF animation component TKUI_GIF_ANIMATION of the current thread; NULL is
 *     considered an error.
 * @return TKUI_OK on success, or an error code.
 * @note After stop or natural end, starts from the first frame. Explicit frame selection via
 * set_frame_index sets a new start position, including the stopped GIF. A single GIF remains
 * static; repeat play of a running animation preserves the delay. Hide, disable, collapse, high
 * contrast, and disabled Windows animation temporarily pause the timer, preserving PLAYING and
 * the remaining delay.
 */
tkui_status tkui_gif_animation_play(tkui_widget *widget);
/**
 * @brief Pauses playback, preserving the current frame and the remaining delay.
 * @param widget The GIF animation component TKUI_GIF_ANIMATION of the current thread; NULL is
 *     considered an error.
 * @return TKUI_OK on success, or an error code.
 */
tkui_status tkui_gif_animation_pause(tkui_widget *widget);
/**
 * @brief Stops playback and returns the first frame; an empty component is allowed.
 * @param widget The GIF animation component TKUI_GIF_ANIMATION of the current thread; NULL is
 *     considered an error.
 * @return TKUI_OK on success, or an error code.
 */
tkui_status tkui_gif_animation_stop(tkui_widget *widget);
/**
 * @brief Reads the requested state; for an invalid element returns STOPPED.
 * @param widget The GIF animation component TKUI_GIF_ANIMATION of the current thread; NULL is
 *     considered an error.
 * @return Requested state; returns STOPPED for an inactive element.
 */
tkui_animation_state tkui_gif_animation_get_requested_playback_state(const tkui_widget *widget);
/**
 * @brief Returns 1 only if the timer is active and playback is allowed.
 * @param widget The GIF animation component TKUI_GIF_ANIMATION of the current thread; NULL is
 *     considered an error.
 * @return 1 only with active timer and allowed playback.
 */
int tkui_gif_animation_is_playing(const tkui_widget *widget);
/**
 * @brief Returns the number of frames, including a single GIF; no image and 0 on error.
 * @param widget The GIF animation component TKUI_GIF_ANIMATION of the current thread; NULL is
 *     considered an error.
 * @return Number of frames, including single GIF; no image and error is 0.
 */
int tkui_gif_animation_get_frame_count(const tkui_widget *widget);
/**
 * @brief Returns the current frame index from zero; no image and error -1.
 * @param widget The GIF animation component TKUI_GIF_ANIMATION of the current thread; NULL is
 *     considered an error.
 * @return Index of the current frame from zero; no image and error -1.
 */
int tkui_gif_animation_get_frame_index(const tkui_widget *widget);

/**
 * @brief Selects the frame, saving the requested playback and starting the countdown again.
 * @param widget GIF of the current thread with loaded frames; NULL is not allowed, ownership is
 *     retained.
 * @param index Index from 0 to the number of frames minus one; the frame gets a full delay.
 * @return TKUI_OK on success or argument, thread, or unsupported build error. The requested
 *     playback state is retained; no separate OS timer is created.
 */
tkui_status tkui_gif_animation_set_frame_index(tkui_widget *widget, int index);

/**
 * @brief Changes the GIF speed without changing the frame, state, and remaining logical time.
 * @param widget GIF of current thread, including no image; NULL is not allowed.
 * @param percent The speed in whole percentages from 1 to 10000, 100 representing the reference
 *     speed.
 * @return TKUI_OK on success or argument, thread, or unsupported build error. The setting is
 *     retained after cleaning and loading another GIF.
 */
tkui_status tkui_gif_animation_set_speed(tkui_widget *widget, int percent);

/**
 * @brief Reads GIF speed in percentage regardless of image availability.
 * @param widget current thread GIF; NULL is not allowed, ownership is retained.
 * @return Rate from 1 to 10000, default 100; 0 for component or stream error.
 */
int tkui_gif_animation_get_speed(const tkui_widget *widget);
/**
 * @brief Reads the size of the total canvas in pixels; both pointers are required, blank GIF —
 * 0 x 0.
 * @param widget The GIF animation component TKUI_GIF_ANIMATION of the current thread; NULL is
 *     considered an error.
 * @param[out] width Required address for the source image width in pixels; no image
 *     0.
 * @param[out] height Required address for the source image height in pixels; without image 0.
 * @return TKUI_OK on success, or an error code.
 */
tkui_status tkui_gif_animation_get_image_size(const tkui_widget *widget, int *width, int *height);
/**
 * @brief Selects an image mode with the same geometry rules as the image areas.
 * @param widget The GIF animation component TKUI_GIF_ANIMATION of the current thread; NULL is
 *     considered an error.
 * @param mode Image size from tkui_picture_size_mode.
 * @return TKUI_OK on success, or an error code.
 */
tkui_status tkui_gif_animation_set_size_mode(tkui_widget *widget, tkui_picture_size_mode mode);
/**
 * @brief Reads mode; if the element is not active, returns center write mode.
 * @param widget The GIF animation component TKUI_GIF_ANIMATION of the current thread; NULL is
 *     considered an error.
 * @return Mode; returns the centered mode for non-active elements.
 */
tkui_picture_size_mode tkui_gif_animation_get_size_mode(const tkui_widget *widget);
/**
 * @brief Creates a button with the specified caption.
 * @param parent An existing window, placement, or tab content; NULL is not allowed. The window
 *     takes ownership of the new item.
 * @param text Signature in wchar_t with a terminating NUL; NULL is not allowed.
 * @return Pointer to button or NULL on error.
 */
tkui_widget *tkui_button(tkui_widget *parent, const wchar_t *text);
/**
 * @brief Assigns the button an accent or neutral layout of its states.
 * @param widget An existing button.
 * @param variant PRIMARY, SECONDARY or SUBTLE.
 * @return TKUI_OK on success or cause of error.
 */
tkui_status tkui_button_set_variant(tkui_widget *widget, tkui_button_variant variant);
/**
 * @brief Reads the button layout option; on error returns PRIMARY.
 * @param widget A button for the supported type of current thread; NULL is considered an error.
 * @return The button layout option; returns PRIMARY on error.
 */
tkui_button_variant tkui_button_get_variant(const tkui_widget *widget);

/**
 * @brief Synchronously loads the first frame of the image; the previous one is saved in case of
 *     error.
 * @param widget Any button of the current thread; NULL is not allowed, button owns pixels.
 * @param path Non-empty path wchar_t; file is closed before return.
 * @return TKUI_OK or argument, thread, memory, file, or format error.
 */
tkui_status tkui_button_load_file(tkui_widget *widget, const wchar_t *path);
/**
 * @brief Decodes the first frame without saving the pointer to the source data.
 * @param widget Any button of the current thread; NULL is not allowed, button owns pixels.
 * @param data Encoded data; not NULL, borrowed only until returned.
 * @param size Size of data in bytes, 1..INT_MAX.
 * @return TKUI_OK or error; the previous image is saved in case of error.
 */
tkui_status tkui_button_load_memory(tkui_widget *widget, const void *data, size_t size);
/**
 * @brief Loads PE image from RCDATA, named type or RT_BITMAP; Linux does not support.
 * @param widget Any button of the current thread; NULL is not allowed, button owns pixels.
 * @param module Borrowed HMODULE; NULL selects the application executable.
 * @param name The wchar_t or MAKEINTRESOURCEW name; NULL and empty string are not allowed.
 * @param type Type wchar_t or MAKEINTRESOURCEW; NULL selects RT_RCDATA.
 * @return OK or error; Linux returns UNSUPPORTED after checking arguments/stream. Resource is
 * not saved, previous image is saved on error; ICO is not supported.
 */
tkui_status tkui_button_load_resource(tkui_widget *widget,
                                      void *module,
                                      const wchar_t *name,
                                      const wchar_t *type);
/**
 * @brief Releases the image and updates the button size while preserving the placement settings.
 * @param widget Any button in the current thread; NULL is not allowed.
 * @return TKUI_OK either argument or thread error; no image is acceptable.
 */
tkui_status tkui_button_clear_image(tkui_widget *widget);
/**
 * @brief Returns the original image sizes; on error, the output values are preserved.
 * @param widget Any button in the current thread; NULL is not allowed.
 * @param width Not NULL; width address in source pixels, 0 without image.
 * @param height Not NULL; height address in source pixels, 0 without image.
 * @return TKUI_OK either argument or thread error.
 */
tkui_status tkui_button_get_image_size(const tkui_widget *widget, int *width, int *height);
/**
 * @brief Selects the position of the image relative to the text and updates the button size.
 * @param widget Any button in the current thread; NULL is not allowed.
 * @param placement LEFT, RIGHT, TOP or BOTTOM; starting position LEFT.
 * @return TKUI_OK or error; the previous position is retained with the wrong argument.
 */
tkui_status tkui_button_set_image_placement(tkui_widget *widget,
                                            tkui_button_image_placement placement);
/**
 * @brief Reads the position of the image relative to the text.
 * @param widget Any button in the current thread; NULL is not allowed.
 * @return Position of the image; if error LEFT.
 */
tkui_button_image_placement tkui_button_get_image_placement(const tkui_widget *widget);
/**
 * @brief Specifies the image size in DIP; 0.0 uses the base size as DIP.
 * @param widget Any button in the current thread; NULL is not allowed.
 * @param width Width in DIP, 1..4096; 0 is only allowed with zero height.
 * @param height Height in DIP, 1..4096; 0 is only allowed with zero width.
 * @return TKUI_OK or error; previous sizes are retained with incorrect arguments.
 * @note Sizes scale with DPI; image stretches to the specified rectangle.
 */
tkui_status tkui_button_set_image_extent(tkui_widget *widget, int width, int height);
/**
 * @brief Reads the specified dimensions in DIP; if error, the output values are saved.
 * @param widget Any button in the current thread; NULL is not allowed.
 * @param width Not NULL; address of specified width, 0 for base size.
 * @param height Not NULL; address of specified height, 0 for base size.
 * @return TKUI_OK either argument or thread error.
 */
tkui_status tkui_button_get_image_extent(const tkui_widget *widget, int *width, int *height);
/**
 * @brief Specifies the spacing between the image and non-empty text; default is 6 DIP.
 * @param widget Any button in the current thread; NULL is not allowed.
 * @param gap Space in DIP, 0..256; without text, space is no space.
 * @return TKUI_OK or error; the previous space is retained with the wrong argument.
 */
tkui_status tkui_button_set_image_gap(tkui_widget *widget, int gap);
/**
 * @brief Reads the space between the image and the text.
 * @param widget Any button in the current thread; NULL is not allowed.
 * @return Space in DIP; 0 for error.
 */
int tkui_button_get_image_gap(const tkui_widget *widget);
/**
 * @brief Selects whether to run on release, press, or hover.
 * @param widget A button for the supported type of current thread; NULL is considered an error.
 * @param mode The time of the tkui_click_mode; is not set for RepeatButton.
 * @return TKUI_OK on success, or an error code.
 * @note HOVER only responds to the mouse. RepeatButton always responds to click and hold;
 * click_mode changes are rejected.
 */
tkui_status tkui_button_set_click_mode(tkui_widget *widget, tkui_click_mode mode);
/**
 * @brief Reads the execution mode of the action; on error returns RELEASE.
 * @param widget A button for the supported type of current thread; NULL is considered an error.
 * @return The mode of execution of the action; on failure returns RELEASE.
 */
tkui_click_mode tkui_button_get_click_mode(const tkui_widget *widget);
/**
 * @brief Creates a button with TKUI_CLICK repeat; delay 500ms, interval 100ms.
 * @param parent Existing window, layout container or tab page. Must be non-null. The window
 *     owns the new widget.
 * @param text Non-null, NUL-terminated wchar_t text. The library copies the text.
 * @return A new widget owned by the window tree, or NULL on error. Get the error using
 *     tkui_app_last_status.
 */
tkui_widget *tkui_repeat_button(tkui_widget *parent, const wchar_t *text);
/**
 * @brief Specifies the repeat delay in milliseconds; zero is allowed.
 * @param widget TKUI_REPEAT_BUTTON Repeat button of the current thread; NULL is considered an
 *     error.
 * @param milliseconds The non-negative delay before the first iteration, in milliseconds.
 * @return TKUI_OK on success, or an error code.
 */
tkui_status tkui_repeat_button_set_initial_delay_ms(tkui_widget *widget, int milliseconds);
/**
 * @brief Reads the replay delay in milliseconds.
 * @param widget TKUI_REPEAT_BUTTON Repeat button of the current thread; NULL is considered an
 *     error.
 * @return The delay of the first retry in milliseconds or 0 if there is an error.
 */
int tkui_repeat_button_get_initial_delay_ms(const tkui_widget *widget);
/**
 * @brief Specifies a positive repeat interval in milliseconds.
 * @param widget TKUI_REPEAT_BUTTON Repeat button of the current thread; NULL is considered an
 *     error.
 * @param milliseconds The positive repeat interval in milliseconds.
 * @return TKUI_OK on success, or an error code.
 */
tkui_status tkui_repeat_button_set_interval_ms(tkui_widget *widget, int milliseconds);
/**
 * @brief Reads the repeat interval in milliseconds.
 * @param widget TKUI_REPEAT_BUTTON Repeat button of the current thread; NULL is considered an
 *     error.
 * @return Repeat interval in milliseconds or 0 if error.
 */
int tkui_repeat_button_get_interval_ms(const tkui_widget *widget);
/**
 * @brief Creates a button-link; the transition is performed by the TKUI_CLICK user handler.
 * @param parent Existing window, layout container or tab page. Must be non-null. The window
 *     owns the new widget.
 * @param text Non-null, NUL-terminated wchar_t text. The library copies the text.
 * @return A new widget owned by the window tree, or NULL on error. Get the error using
 *     tkui_app_last_status.
 */
tkui_widget *tkui_hyperlink_button(tkui_widget *parent, const wchar_t *text);
/**
 * @brief Creates a chevron button that opens the command menu.
 * @param parent Existing window, layout container or tab page. Must be non-null. The window
 *     owns the new widget.
 * @param text Non-null, NUL-terminated wchar_t text. The library copies the text.
 * @return A new widget owned by the window tree, or NULL on error. Get the error using
 *     tkui_app_last_status.
 */
tkui_widget *tkui_drop_down_button(tkui_widget *parent, const wchar_t *text);
/**
 * @brief Creates a button with the basic action TKUI_CLICK and a separate menu area.
 * @param parent Existing window, layout container or tab page. Must be non-null. The window
 *     owns the new widget.
 * @param text Non-null, NUL-terminated wchar_t text. The library copies the text.
 * @return A new widget owned by the window tree, or NULL on error. Get the error using
 *     tkui_app_last_status.
 */
tkui_widget *tkui_split_button(tkui_widget *parent, const wchar_t *text);
/**
 * @brief Creates a two-position switch with a separate menu area.
 * @param parent Existing window, layout container or tab page. Must be non-null. The window
 *     owns the new widget.
 * @param text Non-null, NUL-terminated wchar_t text. The library copies the text.
 * @note The basic action updates the bookmark, creates TKUI_CHANGE, then TKUI_CLICK. Selecting
 * a menu command creates only TKUI_MENU and saves the bookmark.
 * @return A new widget owned by the window tree, or NULL on error. Get the error using
 *     tkui_app_last_status.
 */
tkui_widget *tkui_toggle_split_button(tkui_widget *parent, const wchar_t *text);
/**
 * @brief Creates a switch button that is initially disabled.
 * @param parent Existing window, layout container or tab page. Must be non-null. The window
 *     owns the new widget.
 * @param text Non-null, NUL-terminated wchar_t text. The library copies the text.
 * @note The user action updates the state, creates TKUI_CHANGE with tkui_check_state as value,
 * then TKUI_CLICK. The software setting does not create the event state.
 * @return A new widget owned by the window tree, or NULL on error. Get the error using
 *     tkui_app_last_status.
 */
tkui_widget *tkui_toggle_button(tkui_widget *parent, const wchar_t *text);
/**
 * @brief Adds a DropDownButton, SplitButton, or ToggleSplitButton menu command.
 * @param widget A button for the supported type of current thread; NULL is considered an error.
 * @param text Non-null, NUL-terminated wchar_t text. The library copies the text.
 * @param data Optional item data. The library stores the pointer, and the caller retains
 *     ownership.
 * @return The index of the command or -1 on error; text is copied, data is borrowed.
 * @note The selection creates TKUI_MENU with the index in value, preserving the text and the button
 *     checkmark.
 */
int tkui_button_add_command(tkui_widget *widget, const wchar_t *text, void *data);
/**
 * @brief Removes all menu commands and closes the expanded menu.
 * @param widget A button for the supported type of current thread; NULL is considered an error.
 * @return TKUI_OK on success, or an error code.
 */
tkui_status tkui_button_clear_commands(tkui_widget *widget);
/**
 * @brief Returns the number of menu commands or zero on error.
 * @param widget A button for the supported type of current thread; NULL is considered an error.
 * @return The number of menu commands or zero on error.
 */
int tkui_button_get_command_count(const tkui_widget *widget);
/**
 * @brief Copy the command caption and return the required capacity with a terminating NUL.
 * @param widget A button for the supported type of current thread; NULL is considered an error.
 * @param index The command number from 0 to the number of elements minus one.
 * @param[out] buffer A full-text area with a terminating NUL or NULL for requesting the
 *     required capacity; ownership remains with the caller.
 * @param capacity The buffer capacity of wchar_t elements, including the terminating NUL; if
 *     NULL, no buffer is used.
 * @return Required number of wchar_t elements, including the terminator, or 0 on error.
 * @note Leaves buffer unchanged if its capacity is insufficient.
 */
size_t tkui_button_get_command_text(const tkui_widget *widget,
                                    int index,
                                    wchar_t *buffer,
                                    size_t capacity);
/**
 * @brief Returns the command's borrowed data or NULL on error.
 * @param widget A button for the supported type of current thread; NULL is considered an error.
 * @param index The command number from 0 to the number of elements minus one.
 * @return The command's borrowed data or NULL on error.
 */
void *tkui_button_get_command_data(const tkui_widget *widget, int index);
/**
 * @brief Opens the command menu under the button; Alt+Down and F4 perform the same action.
 * @param widget A button for the supported type of current thread; NULL is considered an error.
 * @return TKUI_OK on success, or an error code.
 */
tkui_status tkui_button_show_menu(tkui_widget *widget);
/**
 * @brief Enables the UNCHECKED → CHECKED → INDETERMINATE loop for ToggleButton.
 * @param widget TKUI_TOGGLE_BUTTON is the switch button of the current thread; NULL is considered
 *     an error.
 * @param enabled Zero disables the setting, non-zero enables.
 * @return TKUI_OK on success, or an error code.
 */
tkui_status tkui_toggle_button_set_three_state(tkui_widget *widget, int enabled);
/**
 * @brief Reads the partial state resolution of ToggleButton.
 * @param widget TKUI_TOGGLE_BUTTON is the switch button of the current thread; NULL is considered
 *     an error.
 * @return 1 if partial state is allowed, otherwise 0; 0 if error.
 */
int tkui_toggle_button_get_three_state(const tkui_widget *widget);
/**
 * @brief Specifies a state without TKUI_CHANGE; partial state requires three_state.
 * @param widget TKUI_TOGGLE_BUTTON is the switch button of the current thread; NULL is considered
 *     an error.
 * @param state UNCHECKED, CHECKED or INDETERMINATE; the latter requires three_state enabled.
 * @return TKUI_OK on success, or an error code.
 */
tkui_status tkui_toggle_button_set_state(tkui_widget *widget, tkui_check_state state);
/**
 * @brief Reads the ToggleButton state; on error returns UNCHECKED.
 * @param widget TKUI_TOGGLE_BUTTON is the switch button of the current thread; NULL is considered
 *     an error.
 * @return ToggleButton state; returns UNCHECKED on failure.
 */
tkui_check_state tkui_toggle_button_get_state(const tkui_widget *widget);
/**
 * @brief Creates the initially unflagged caption flag.
 * @param parent An existing window, placement, or tab content; NULL is not allowed. The window
 *     takes ownership of the new item.
 * @param text Signature in wchar_t with a terminating NUL; NULL is not allowed.
 * @return A checkbox pointer or NULL on error.
 * @note By default, the checkbox is binary. With three_state, the user loop is: UNCHECKED →
 * CHECKED → INDETERMINATE → UNCHECKED. TKUI_CHANGE passes the new tkui_check_state to value.
 * The software setup does not create the event state.
 */
tkui_widget *tkui_checkbox(tkui_widget *parent, const wchar_t *text);
/**
 * @brief Silently allows partial checkBox in the user loop.
 * @param widget TKUI_CHECKBOX checkbox of the current thread; NULL is not allowed, ownership does
 *     not change.
 * @param enabled Zero disables the partial mark, a non-zero value enables it.
 * @return TKUI_OK on success; TKUI_ERROR_ARGUMENT or TKUI_ERROR_THREAD on failure.
 * @note Disable partial check switches INDETERMINATE to UNCHECKED without an event.
 */
tkui_status tkui_checkbox_set_three_state(tkui_widget *widget, int enabled);
/**
 * @brief Reads the resolution of a partial CheckBox.
 * @param widget TKUI_CHECKBOX checkbox of the current thread; NULL is not allowed, ownership does
 *     not change.
 * @return 1 if partial check is allowed; 0 if it is forbidden or error.
 */
int tkui_checkbox_get_three_state(const tkui_widget *widget);
/**
 * @brief It silently assigns the full state of the CheckBox.
 * @param widget TKUI_CHECKBOX checkbox of the current thread; NULL is not allowed, ownership does
 *     not change.
 * @param state UNCHECKED, CHECKED or INDETERMINATE; the latter requires three_state.
 * @return TKUI_OK on success; TKUI_ERROR_ARGUMENT or TKUI_ERROR_THREAD on failure.
 * @note Invalid state keeps the previous checkmark. TKUI_CHANGE is not created.
 */
tkui_status tkui_checkbox_set_state(tkui_widget *widget, tkui_check_state state);
/**
 * @brief Reads the full state of the CheckBox, including partial check.
 * @param widget TKUI_CHECKBOX checkbox of the current thread; NULL is not allowed, ownership does
 *     not change.
 * @return Check box status or TKUI_UNCHECKED when error.
 */
tkui_check_state tkui_checkbox_get_state(const tkui_widget *widget);
/**
 * @brief Creates an initially disabled switch with a header and On/Off captions.
 * @param parent An existing window, placement, or tab content; NULL is not allowed. The window
 *     takes ownership of the new item.
 * @param header wchar_t header; empty string hides the header string, NULL is not allowed.
 * @return A switch pointer or NULL on error.
 * @note tkui_set_text sets the title. Empty status caption hides the text on the right. Mouse
 * and release of Space switches the status to TKUI_CHANGE and value equal to 0 or 1. Program
 * settings and tkui_set_checked do not create events.
 */
tkui_widget *tkui_toggle_switch(tkui_widget *parent, const wchar_t *header);
/**
 * @brief Silently sets the switch state: zero turns off, another value turns on.
 * @param widget The TKUI_TOGGLE_SWITCH switch of the current thread; NULL is considered an error.
 * @param is_on Zero disables the setting, non-zero enables.
 * @return TKUI_OK on success, or an error code.
 */
tkui_status tkui_toggle_switch_set_is_on(tkui_widget *widget, int is_on);
/**
 * @brief Reads the switch state; returns 0 on error.
 * @param widget The TKUI_TOGGLE_SWITCH switch of the current thread; NULL is considered an error.
 * @return The state of the switch; returns 0 on failure.
 */
int tkui_toggle_switch_get_is_on(const tkui_widget *widget);
/**
 * @brief Copy the caption of the enabled state; empty string hides the caption, NULL is not
 *     allowed.
 * @param widget The TKUI_TOGGLE_SWITCH switch of the current thread; NULL is considered an error.
 * @param content The state caption to be copied in wchar_t with a terminating NUL; NULL is not
 *     allowed.
 * @return TKUI_OK on success, or an error code.
 */
tkui_status tkui_toggle_switch_set_on_content(tkui_widget *widget, const wchar_t *content);
/**
 * @brief Copy the caption of the disabled state; empty string hides the caption, NULL is not
 *     allowed.
 * @param widget The TKUI_TOGGLE_SWITCH switch of the current thread; NULL is considered an error.
 * @param content The state caption to be copied in wchar_t with a terminating NUL; NULL is not
 *     allowed.
 * @return TKUI_OK on success, or an error code.
 */
tkui_status tkui_toggle_switch_set_off_content(tkui_widget *widget, const wchar_t *content);
/**
 * @brief Reads the caption of the on state and returns the required capacity with zero.
 * @param widget The TKUI_TOGGLE_SWITCH switch of the current thread; NULL is considered an error.
 * @param[out] buffer A full-text area with a terminating NUL or NULL for requesting the
 *     required capacity; ownership remains with the caller.
 * @param capacity The buffer capacity of wchar_t elements, including the terminating NUL; if
 *     NULL, no buffer is used.
 * @return Required number of wchar_t elements, including the terminator, or 0 on error.
 * @note Leaves buffer unchanged if its capacity is insufficient.
 */
size_t tkui_toggle_switch_get_on_content(const tkui_widget *widget,
                                         wchar_t *buffer,
                                         size_t capacity);
/**
 * @brief Reads the off state caption and returns the required capacity with zero.
 * @param widget The TKUI_TOGGLE_SWITCH switch of the current thread; NULL is considered an error.
 * @param[out] buffer A full-text area with a terminating NUL or NULL for requesting the
 *     required capacity; ownership remains with the caller.
 * @param capacity The buffer capacity of wchar_t elements, including the terminating NUL; if
 *     NULL, no buffer is used.
 * @return Required number of wchar_t elements, including the terminator, or 0 on error.
 * @note Leaves buffer unchanged if its capacity is insufficient.
 */
size_t tkui_toggle_switch_get_off_content(const tkui_widget *widget,
                                          wchar_t *buffer,
                                          size_t capacity);
/**
 * @brief Creates an initially unselected radio button with a caption.
 * @param parent An existing window, placement, or tab content; NULL is not allowed. The window
 *     takes ownership of the new item.
 * @param text Signature in wchar_t with a terminating NUL; NULL is not allowed.
 * @return Radio button pointer or NULL on error.
 * @note By default, group 0 associates radio buttons with one immediate parent. A positive
 * identifier associates radio buttons of a single window regardless of nesting. Selecting
 * unchecks the other radio buttons in the group, including hidden and disabled radio buttons.
 * Mouse and space select an option; arrows switch between available visible options in a
 * circle. Tab visits the selected available option or the first available option if there is no
 * such option. TKUI_CHANGE with a value of 1 only takes the radio button newly selected by the
 * user; re-selecting and unchecking the other options does not create events.
 */
tkui_widget *tkui_radio_button(tkui_widget *parent, const wchar_t *text);
/**
 * @brief Silently assigns an independent radio button group.
 * @param widget TKUI_RADIO_BUTTON radio button of the current thread; NULL is not allowed.
 * @param group_id Non-negative identifier; 0 sets the group to the immediate parent, a positive
 *     value unites only identical identifiers in one window.
 * @return TKUI_OK on success; TKUI_ERROR_ARGUMENT or TKUI_ERROR_THREAD on failure.
 * @note If a moveable radio button is selected, it deselects the others in the new group,
 * including the hidden and disabled ones. A negative identifier keeps the previous group. Group
 * 0 is independent of all explicit groups; the configuration does not create TKUI_CHANGE.
 */
tkui_status tkui_radio_button_set_group(tkui_widget *widget, int group_id);
/**
 * @brief Reads the radio button group identifier.
 * @param widget TKUI_RADIO_BUTTON radio button of the current thread; NULL is not allowed.
 * @return Non-negative group identifier or 0 on error.
 */
int tkui_radio_button_get_group(const tkui_widget *widget);
/**
 * @brief Creates a drop-down list without editing the text, with a single item selected.
 * @param parent An existing window, placement, or tab content; NULL is not allowed. The window
 *     takes ownership of the new item.
 * @return New empty list or NULL on error.
 * @note The first item added is automatically selected. Index -1 means no selection.
 * TKUI_CHANGE passes the index when the selection is changed, including by program operations.
 * TKUI_ACTIVATE passes the index only when the user selects, even if it has not changed.
 * Arrows, Home/End and search by input change the selection; Space/F4/Alt+Down opens the list.
 * Enter confirms the item, Escape deselects the open list.
 */
tkui_widget *tkui_combo_box(tkui_widget *parent);

/** @brief Method of completing the free entry by existing list items. */
typedef enum tkui_combo_completion
{
    TKUI_COMBO_COMPLETION_NONE = 0,
    TKUI_COMBO_COMPLETION_INLINE
} tkui_combo_completion;

/** @brief Where to add the confirmed text that is missing from the list items. */
typedef enum tkui_combo_insert_policy
{
    TKUI_COMBO_INSERT_NONE = 0,
    TKUI_COMBO_INSERT_TOP,
    TKUI_COMBO_INSERT_BOTTOM,
    TKUI_COMBO_INSERT_BEFORE_CURRENT,
    TKUI_COMBO_INSERT_AFTER_CURRENT,
    TKUI_COMBO_INSERT_REPLACE_CURRENT,
    TKUI_COMBO_INSERT_ALPHABETICAL
} tkui_combo_insert_policy;

/**
 * @brief Configures the editable list add-in; it is disabled by default.
 * @param widget TKUI_COMBO_BOX list of current thread; NULL is not allowed.
 * @param completion NONE disables the extension, INLINE highlights the last letter of the first
 *     match case-insensitively when printed at the end of the line.
 * @return TKUI_OK on success; argument or thread error saves the configuration.
 * @note This setting is effective with editable != 0 regardless of text_search_enabled. Insert,
 * delete, undo and compose IMEs preserve native editing without completion. Escape removes the
 * still selected tail. The plugin does not select an item until you confirm the entry.
 */
tkui_status tkui_combo_box_set_completion(tkui_widget *widget, tkui_combo_completion completion);
/**
 * @brief Reads the configuration of the add-on of the editable list.
 * @param widget TKUI_COMBO_BOX list of current thread; NULL is not allowed.
 * @return Current mode; NONE on error.
 */
tkui_combo_completion tkui_combo_box_get_completion(const tkui_widget *widget);
/**
 * @brief Configures the custom string to be added after successful commit and verification.
 * @param widget TKUI_COMBO_BOX list of current thread; NULL is not allowed.
 * @param policy Insert policy; NONE by default saves string with index -1.
 * @return TKUI_OK on success; argument or thread error saves the configuration.
 * @note A case-insensitive match selects an existing item without inserting. Cancel and handled
 * in TKUI_TEXT_SUBMITTED override the policy. New item gets data == NULL; replacement preserves
 * the data of the current item. Without a current selection, BEFORE/AFTER/REPLACE are added at
 * the end. ALPHABETICAL inserts before the first large item in a case-insensitive
 * order-by-order comparison and does not overwrite existing items. Memory error preserves the
 * pattern and the text entered.
 */
tkui_status tkui_combo_box_set_insert_policy(tkui_widget *widget, tkui_combo_insert_policy policy);
/**
 * @brief Reads the custom string add policy.
 * @param widget TKUI_COMBO_BOX list of current thread; NULL is not allowed.
 * @return Current policy; NONE on error.
 */
tkui_combo_insert_policy tkui_combo_box_get_insert_policy(const tkui_widget *widget);
/**
 * @brief Switches the ComboBox between selecting an item and entering your own string.
 * @param widget A non-null TKUI_COMBO_BOX owned by the current thread.
 * @param editable Zero forbids the entry of a string, non-zero value allows.
 * @return TKUI_OK on success or error code. Failure on initialization keeps the previous mode.
 * @note Enter and exiting the focus confirms the modified string. Case-insensitive match
 * selects an item; custom string calls TKUI_TEXT_SUBMITTED. By default, custom string is saved
 * with the index -1. handled suppresses auto-selection; cancel returns the last submitted
 * string. tkui_set_text and tkui_get_text set and read input. Disable clears custom string and
 * previously rejected built-in rules. Manual message, handler undo and rules are saved.
 */
tkui_status tkui_combo_box_set_editable(tkui_widget *widget, int editable);
/**
 * @brief Returns the permission to enter a custom string.
 * @param widget A non-null TKUI_COMBO_BOX owned by the current thread.
 * @return 1 if custom text is allowed, otherwise 0; 0 if error.
 */
int tkui_combo_box_get_editable(const tkui_widget *widget);
/**
 * @brief Enables searching by the initial digit of the caption; enabled by default.
 * @param widget A non-null TKUI_COMBO_BOX owned by the current thread.
 * @param enabled Zero disables the setting, non-zero enables.
 * @return TKUI_OK on success, or an error code.
 */
tkui_status tkui_combo_box_set_text_search_enabled(tkui_widget *widget, int enabled);
/**
 * @brief Returns the permission to search by the beginning of the caption.
 * @param widget A non-null TKUI_COMBO_BOX owned by the current thread.
 * @return 1 if searching by the beginning of the caption is allowed, otherwise 0; 0 if error.
 */
int tkui_combo_box_get_text_search_enabled(const tkui_widget *widget);
/**
 * @brief Adds a copy of wchar_t; data is retained without transferring ownership.
 * @param widget A non-null TKUI_COMBO_BOX owned by the current thread.
 * @param text Non-null, NUL-terminated wchar_t text. The library copies the text.
 * @param data Optional item data. The library stores the pointer, and the caller retains
 *     ownership.
 * @return TKUI_OK on success, or an error code.
 */
tkui_status tkui_combo_box_add_item(tkui_widget *widget, const wchar_t *text, void *data);
/**
 * @brief Inserts a point; an index less than zero means start, and one greater than count means
 *     end.
 * @param widget A non-null TKUI_COMBO_BOX owned by the current thread.
 * @param index Insert point from zero; out-of-range values are limited to 0 and the current
 *     number of points.
 * @param text Non-null, NUL-terminated wchar_t text. The library copies the text.
 * @param data Optional item data. The library stores the pointer, and the caller retains
 *     ownership.
 * @return TKUI_OK on success, or an error code.
 */
tkui_status tkui_combo_box_insert_item(tkui_widget *widget,
                                       int index,
                                       const wchar_t *text,
                                       void *data);
/**
 * @brief Removes an item; when removing a selected item, the adjacent item or index -1 is selected.
 * @param widget A non-null TKUI_COMBO_BOX owned by the current thread.
 * @param index Zero-based item index. Must be less than the item count.
 * @return TKUI_OK on success, or an error code.
 */
tkui_status tkui_combo_box_remove_item(tkui_widget *widget, int index);
/**
 * @brief Removes all items and sets the current index to -1; data is not released.
 * @param widget A non-null TKUI_COMBO_BOX owned by the current thread.
 * @return TKUI_OK on success, or an error code.
 */
tkui_status tkui_combo_box_clear(tkui_widget *widget);
/**
 * @brief Returns the number of items; returns 0 for an invalid list.
 * @param widget A non-null TKUI_COMBO_BOX owned by the current thread.
 * @return Number of items; returns 0 for invalid list.
 */
int tkui_combo_box_count(const tkui_widget *widget);
/**
 * @brief Reads the text of the item in wchar_t; returns the number of elements in wchar_t with
 * zero or 0 on error.
 * @param widget A non-null TKUI_COMBO_BOX owned by the current thread.
 * @param index Zero-based item index. Must be less than the item count.
 * @param[out] buffer A full-text area with a terminating NUL or NULL for requesting the
 *     required capacity; ownership remains with the caller.
 * @param capacity The buffer capacity of wchar_t elements, including the terminating NUL; if
 *     NULL, no buffer is used.
 * @note An empty pointer indicates the size; if space is short, the write area remains unchanged.
 * @return Required number of wchar_t elements, including the terminator, or 0 on error.
 * @note Leaves buffer unchanged if its capacity is insufficient.
 */
size_t tkui_combo_box_get_item_text(const tkui_widget *widget,
                                    int index,
                                    wchar_t *buffer,
                                    size_t capacity);
/**
 * @brief Replaces the copied text of the item without changing the index and TKUI_CHANGE event.
 * @param widget A non-null TKUI_COMBO_BOX owned by the current thread.
 * @param index Zero-based item index. Must be less than the item count.
 * @param text Non-null, NUL-terminated wchar_t text. The library copies the text.
 * @return TKUI_OK on success, or an error code.
 */
tkui_status tkui_combo_box_set_item_text(tkui_widget *widget, int index, const wchar_t *text);
/**
 * @brief Returns the item data or NULL if the index or type of the item is incorrect.
 * @param widget A non-null TKUI_COMBO_BOX owned by the current thread.
 * @param index Zero-based item index. Must be less than the item count.
 * @return Item data is either NULL if the index or type of the element is incorrect.
 */
void *tkui_combo_box_get_item_data(const tkui_widget *widget, int index);
/**
 * @brief Overrides the data of the item; the previous data remains the property of the caller.
 * @param widget A non-null TKUI_COMBO_BOX owned by the current thread.
 * @param index Zero-based item index. Must be less than the item count.
 * @param data Optional item data. The library stores the pointer, and the caller retains
 *     ownership.
 * @return TKUI_OK on success, or an error code.
 */
tkui_status tkui_combo_box_set_item_data(tkui_widget *widget, int index, void *data);
/**
 * @brief Returns the index of the first exact match of the text, case sensitive or -1.
 * @param widget A non-null TKUI_COMBO_BOX owned by the current thread.
 * @param text A complete wchar_t string with a terminating NUL is required; NULL is not allowed.
 * @return The index of the first exact match of the text is case sensitive or -1.
 */
int tkui_combo_box_find_text(const tkui_widget *widget, const wchar_t *text);
/**
 * @brief Returns the current index either -1 if no selection or inactive list.
 * @param widget A non-null TKUI_COMBO_BOX owned by the current thread.
 * @return The current index is either -1 if no selection or inactive list.
 */
int tkui_combo_box_get_current_index(const tkui_widget *widget);
/**
 * @brief Selects an index from 0 to count-1 or -1; if changed, creates TKUI_CHANGE.
 * @param widget A non-null TKUI_COMBO_BOX owned by the current thread.
 * @param index Item number from zero; -1 deselects.
 * @return TKUI_OK on success, or an error code.
 */
tkui_status tkui_combo_box_set_current_index(tkui_widget *widget, int index);
/**
 * @brief Specifies the wchar_t tooltip displayed at index -1.
 * @param widget A non-null TKUI_COMBO_BOX owned by the current thread.
 * @param text Copyable hint of empty field in wchar_t with a terminating NUL; NULL is not allowed.
 * @return TKUI_OK on success, or an error code.
 */
tkui_status tkui_combo_box_set_placeholder(tkui_widget *widget, const wchar_t *text);
/**
 * @brief Reads the wchar_t hint; the text writing rules match get_item_text.
 * @param widget A non-null TKUI_COMBO_BOX owned by the current thread.
 * @param[out] buffer A full-text area with a terminating NUL or NULL for requesting the
 *     required capacity; ownership remains with the caller.
 * @param capacity The buffer capacity of wchar_t elements, including the terminating NUL; if
 *     NULL, no buffer is used.
 * @return Required number of wchar_t elements, including the terminator, or 0 on error.
 * @note Leaves buffer unchanged if its capacity is insufficient.
 */
size_t tkui_combo_box_get_placeholder(const tkui_widget *widget, wchar_t *buffer, size_t capacity);
/**
 * @brief Specifies the number of visible rows from 1 to 1000; the rest are accessible by scrolling.
 * @param widget A non-null TKUI_COMBO_BOX owned by the current thread.
 * @param count The maximum number of rows in the expanded list is 1 to 1000.
 * @return TKUI_OK on success, or an error code.
 */
tkui_status tkui_combo_box_set_max_visible_items(tkui_widget *widget, int count);
/**
 * @brief Returns the limit of visible strings (default 10) or 0 for an invalid element.
 * @param widget A non-null TKUI_COMBO_BOX owned by the current thread.
 * @return The limit of visible rows (default 10) or 0 for invalid element.
 */
int tkui_combo_box_get_max_visible_items(const tkui_widget *widget);
/**
 * @brief Displays the list for the visible available item; an empty list is not displayed.
 * @param widget A non-null TKUI_COMBO_BOX owned by the current thread.
 * @return TKUI_OK on success, or an error code.
 */
tkui_status tkui_combo_box_show_popup(tkui_widget *widget);
/**
 * @brief Closes the list without changing the selection or without events.
 * @param widget A non-null TKUI_COMBO_BOX owned by the current thread.
 * @return TKUI_OK on success, or an error code.
 */
tkui_status tkui_combo_box_hide_popup(tkui_widget *widget);

/**
 * @brief Creates an empty, permanently visible list of single-column text items.
 * @param parent Non-null window, layout container or tab page on its owning thread.
 * @note A ListBox starts in single-selection mode. Multiple mode toggles individual items
 * with a click or Space. Extended mode supports Ctrl, Shift and Ctrl+A. In no-selection mode,
 * the current row can move without selecting it. TKUI_CHANGE reports the current index.
 * Enter and double-click send TKUI_ACTIVATE.
 * @return ListBox owned by the window tree, or NULL on failure. See tkui_app_last_status.
 */
tkui_widget *tkui_list_box(tkui_widget *parent);
/**
 * @brief Adds a text paragraph and a borrowed data index.
 * @param widget A non-null TKUI_LIST_BOX owned by the current thread.
 * @param text Non-null, NUL-terminated wchar_t text. The library copies the text.
 * @param data Optional item data. The library stores the pointer, and the caller retains
 *     ownership.
 * @return TKUI_OK on success, or an error code.
 */
tkui_status tkui_list_box_add_item(tkui_widget *widget, const wchar_t *text, void *data);
/**
 * @brief Inserts an item; the index is limited to the range 0 to count.
 * @param widget A non-null TKUI_LIST_BOX owned by the current thread.
 * @param index Insert point from zero; out-of-range values are limited to 0 and the current
 *     number of points.
 * @param text Non-null, NUL-terminated wchar_t text. The library copies the text.
 * @param data Optional item data. The library stores the pointer, and the caller retains
 *     ownership.
 * @return TKUI_OK on success, or an error code.
 */
tkui_status tkui_list_box_insert_item(tkui_widget *widget,
                                      int index,
                                      const wchar_t *text,
                                      void *data);
/**
 * @brief Removes the item and keeps the selection of the remaining items according to the deletion
 *     policy.
 * @param widget A non-null TKUI_LIST_BOX owned by the current thread.
 * @param index Zero-based item index. Must be less than the item count.
 * @return TKUI_OK on success, or an error code.
 */
tkui_status tkui_list_box_remove_item(tkui_widget *widget, int index);
/**
 * @brief Removes all items and deselects them.
 * @param widget A non-null TKUI_LIST_BOX owned by the current thread.
 * @return TKUI_OK on success, or an error code.
 */
tkui_status tkui_list_box_clear(tkui_widget *widget);
/**
 * @brief Returns the number of points or 0 for an invalid element.
 * @param widget A non-null TKUI_LIST_BOX owned by the current thread.
 * @return Number of points or 0 for invalid element.
 */
int tkui_list_box_count(const tkui_widget *widget);
/**
 * @brief Copy the caption; returns the required capacity with a terminating NUL.
 * @param widget A non-null TKUI_LIST_BOX owned by the current thread.
 * @param index Zero-based item index. Must be less than the item count.
 * @param[out] buffer A full-text area with a terminating NUL or NULL for requesting the
 *     required capacity; ownership remains with the caller.
 * @param capacity The buffer capacity of wchar_t elements, including the terminating NUL; if
 *     NULL, no buffer is used.
 * @return Required number of wchar_t elements, including the terminator, or 0 on error.
 * @note Leaves buffer unchanged if its capacity is insufficient.
 */
size_t tkui_list_box_get_item_text(const tkui_widget *widget,
                                   int index,
                                   wchar_t *buffer,
                                   size_t capacity);
/**
 * @brief Replaces the copied paragraph caption.
 * @param widget A non-null TKUI_LIST_BOX owned by the current thread.
 * @param index Zero-based item index. Must be less than the item count.
 * @param text Non-null, NUL-terminated wchar_t text. The library copies the text.
 * @return TKUI_OK on success, or an error code.
 */
tkui_status tkui_list_box_set_item_text(tkui_widget *widget, int index, const wchar_t *text);
/**
 * @brief Returns the borrowed data of the item or NULL.
 * @param widget A non-null TKUI_LIST_BOX owned by the current thread.
 * @param index Zero-based item index. Must be less than the item count.
 * @return The borrowed item data is either NULL.
 */
void *tkui_list_box_get_item_data(const tkui_widget *widget, int index);
/**
 * @brief Changes data without transferring ownership of memory.
 * @param widget A non-null TKUI_LIST_BOX owned by the current thread.
 * @param index Zero-based item index. Must be less than the item count.
 * @param data Optional item data. The library stores the pointer, and the caller retains
 *     ownership.
 * @return TKUI_OK on success, or an error code.
 */
tkui_status tkui_list_box_set_item_data(tkui_widget *widget, int index, void *data);
/**
 * @brief Looks for the exact caption; returns the first index or -1.
 * @param widget A non-null TKUI_LIST_BOX owned by the current thread.
 * @param text A complete wchar_t string with a terminating NUL is required; NULL is not allowed.
 * @return The index of the first exact match is either -1 without match or with error.
 */
int tkui_list_box_find_text(const tkui_widget *widget, const wchar_t *text);
/**
 * @brief Returns the current index or -1 if no current item.
 * @param widget A non-null TKUI_LIST_BOX owned by the current thread.
 * @return The current index or -1 if there is no current item.
 */
int tkui_list_box_get_current_index(const tkui_widget *widget);
/**
 * @brief Selects an item; -1 deselects. Change creates TKUI_CHANGE.
 * @param widget A non-null TKUI_LIST_BOX owned by the current thread.
 * @param index Item number from zero; -1 deselects.
 * @return TKUI_OK on success, or an error code.
 */
tkui_status tkui_list_box_set_current_index(tkui_widget *widget, int index);
/**
 * @brief Selects a single or extended selection; the change creates TKUI_CHANGE.
 * @param widget A non-null TKUI_LIST_BOX owned by the current thread.
 * @param mode The allowed selection mode from tkui_list_view_selection_mode.
 * @return TKUI_OK on success, or an error code.
 */
tkui_status tkui_list_box_set_selection_mode(tkui_widget *widget,
                                             tkui_list_view_selection_mode mode);
/**
 * @brief Returns the selection mode.
 * @param widget A non-null TKUI_LIST_BOX owned by the current thread.
 * @return Select mode or TKUI_LIST_VIEW_SINGLE_SELECTION when error.
 */
tkui_list_view_selection_mode tkui_list_box_get_selection_mode(const tkui_widget *widget);
/**
 * @brief Selects or deselects an item; the change creates TKUI_CHANGE.
 * @param widget A non-null TKUI_LIST_BOX owned by the current thread.
 * @param index Zero-based item index. Must be less than the item count.
 * @param selected Zero deselects, non-zero selects.
 * @return TKUI_OK on success, or an error code.
 */
tkui_status tkui_list_box_set_item_selected(tkui_widget *widget, int index, int selected);
/**
 * @brief Returns a non-zero value for the selected item.
 * @param widget A non-null TKUI_LIST_BOX owned by the current thread.
 * @param index Zero-based item index. Must be less than the item count.
 * @return A non-zero value for the selected item.
 */
int tkui_list_box_is_item_selected(const tkui_widget *widget, int index);
/**
 * @brief Returns the number of selected items.
 * @param widget A non-null TKUI_LIST_BOX owned by the current thread.
 * @return Number of items selected or 0 if error.
 */
int tkui_list_box_selected_count(const tkui_widget *widget);
/**
 * @brief Scrolls the list to the specified item.
 * @param widget A non-null TKUI_LIST_BOX owned by the current thread.
 * @param index Zero-based item index. Must be less than the item count.
 * @return TKUI_OK on success, or an error code.
 */
tkui_status tkui_list_box_ensure_visible(tkui_widget *widget, int index);
/**
 * @brief Specifies the height of the line in points; 0 calculates it from the font.
 * @param widget A non-null TKUI_LIST_BOX owned by the current thread.
 * @param height The height of the line in points from 0 to 256; 0 selects the size by font and
 *     subject.
 * @return TKUI_OK on success, or an error code.
 */
tkui_status tkui_list_box_set_row_height(tkui_widget *widget, int height);
/**
 * @brief Returns the row height setting; 0 means automatic calculation.
 * @param widget A non-null TKUI_LIST_BOX owned by the current thread.
 * @return Set the row height; 0 means automatic calculation.
 */
int tkui_list_box_get_row_height(const tkui_widget *widget);

/**
 * @brief Creates an empty navigation path; the last entry is the current page.
 * @param parent Existing window, layout container or tab page. Must be non-null. The window
 *     owns the new widget.
 * @return New element or NULL on error; the cause is returned by tkui_app_last_status.
 * @note Clicking on any item, including the last one, creates TKUI_BREADCRUMB_ITEM_CLICKED. The
 * application changes the content and path itself. When width is limited, the initial items are
 * accessible via the ellipse button. Arrow keys and Home/End move the focus, Enter/Space
 * activate the item.
 */
tkui_widget *tkui_breadcrumb_bar(tkui_widget *parent);
/**
 * @brief Atomically replaces the path without sending events; captions are copied, data is
 *     borrowed.
 * @param widget The TKUI_BREADCRUMB_BAR path of the current thread; NULL is considered an error.
 * @param items An array of items with non-zero text; NULL is allowed if count == 0.
 * @param count Number of points from zero; zero clears the path.
 * @return TKUI_OK or error code. In case of error, the previous path is retained.
 */
tkui_status tkui_breadcrumb_bar_set_items(tkui_widget *widget,
                                          const tkui_breadcrumb_item *items,
                                          int count);
/**
 * @brief Returns the number of path points or 0 on error.
 * @param widget The TKUI_BREADCRUMB_BAR path of the current thread; NULL is considered an error.
 * @return The number of path points or 0 if error.
 */
int tkui_breadcrumb_bar_get_count(const tkui_widget *widget);
/**
 * @brief Reads the caption according to the rules of tkui_get_text(); error returns 0.
 * @param widget The TKUI_BREADCRUMB_BAR path of the current thread; NULL is considered an error.
 * @param index The base index of the item from zero, including hidden items.
 * @param buffer The wchar_t; NULL buffer requests the required capacity without copying.
 * @param capacity Capacity in wchar_t elements with a terminating NUL; the small buffer is not
 *     changed.
 * @return Required capacity with a terminating NUL or 0 in case of error.
 */
size_t tkui_breadcrumb_bar_get_item_text(const tkui_widget *widget,
                                         int index,
                                         wchar_t *buffer,
                                         size_t capacity);
/**
 * @brief Returns the borrowed data of the item or NULL on error or empty data.
 * @param widget The TKUI_BREADCRUMB_BAR path of the current thread; NULL is considered an error.
 * @param index The base index of the item from zero, including hidden items.
 * @return The borrowed data of the item is either NULL on error or empty data.
 */
void *tkui_breadcrumb_bar_get_item_data(const tkui_widget *widget, int index);

/**
 * @brief Creates an empty ListView in list mode with single selection.
 * @param parent Non-null window, layout container or tab page on its owning thread.
 * @note The widget copies row and header text and borrows item data. Column zero holds
 * the row caption. Use details mode for a table, or attach a data source for virtual rows.
 * TKUI_CHANGE reports the current index when the current row or selection changes, including
 * programmatic changes. An index of -1 means there is no current row. Enter activates the
 * current row. Double-click activates a row or starts inline editing when enabled. Clicking
 * a header sends TKUI_COLUMN_CLICK.
 * Arrow keys, Home, End, Page Up, Page Down and prefix search navigate the rows. Extended
 * selection supports Ctrl+click to toggle, Shift to select a range, Ctrl+Shift to add a range,
 * Ctrl+arrows to move the current row, and Ctrl+A to select all. Multiple mode toggles rows
 * with a click or Space.
 * @return ListView owned by the window tree, or NULL on failure. See tkui_app_last_status.
 */
tkui_widget *tkui_list_view(tkui_widget *parent);

/**
 * @brief Creates a calendar with the selected current date and system locale.
 * @param parent Existing window, layout container or tab page. Must be non-null. The window
 *     owns the new widget.
 * @return A new widget owned by the window tree, or NULL on error. Get the error using
 *     tkui_app_last_status.
 */
tkui_widget *tkui_calendar(tkui_widget *parent);
/**
 * @brief Selects a valid date and displays the days of the month; events are not sent.
 * @param widget The TKUI_CALENDAR of the current thread; NULL is considered an error.
 * @param date An existing Gregorian date with the year 1..9999 within the allowed range.
 * @return TKUI_OK on success, or an error code.
 */
tkui_status tkui_calendar_set_date(tkui_widget *widget, tkui_date date);
/**
 * @brief Saves the selected date; the output is saved in case of error.
 * @param widget The TKUI_CALENDAR of the current thread; NULL is considered an error.
 * @param[out] date Required address for the selected date.
 * @return TKUI_OK on success, or an error code.
 */
tkui_status tkui_calendar_get_date(const tkui_widget *widget, tkui_date *date);
/**
 * @brief Specifies the inclusion limits; NULL removes the corresponding limit.
 * @param widget The TKUI_CALENDAR of the current thread; NULL is considered an error.
 * @param minimum The lower inclusive limit of the date or NULL to remove the restriction;
 *     borrowed until return.
 * @param maximum The upper inclusive limit of the date or NULL to remove the restriction;
 *     borrowed until returned.
 * @return TKUI_OK on success, or an error code.
 * @note The selected date is limited to a new range without events. Permitted years are 1..9999.
 */
tkui_status tkui_calendar_set_range(tkui_widget *widget,
                                    const tkui_date *minimum,
                                    const tkui_date *maximum);
/**
 * @brief Writes borders; returns 01.01.0001 and 31.12.9999 without limitation.
 * @param widget The TKUI_CALENDAR of the current thread; NULL is considered an error.
 * @param minimum Required address for the lower inclusive date limit.
 * @param maximum Required address for the upper inclusive date limit.
 * @return TKUI_OK on success, or an error code.
 */
tkui_status tkui_calendar_get_range(const tkui_widget *widget,
                                    tkui_date *minimum,
                                    tkui_date *maximum);
/**
 * @brief Displays the days of the valid month without changing the selected date.
 * @param widget The TKUI_CALENDAR of the current thread; NULL is considered an error.
 * @param year The year of the month displayed from 1 to 9999.
 * @param month The number of the month displayed from 1 to 12.
 * @return TKUI_OK on success, or an error code.
 */
tkui_status tkui_calendar_set_displayed_month(tkui_widget *widget, int year, int month);
/**
 * @brief Writes the month shown; day is always 1.
 * @param widget The TKUI_CALENDAR of the current thread; NULL is considered an error.
 * @param[out] month Required address for year and month; day field is set to 1.
 * @return TKUI_OK on success, or an error code.
 */
tkui_status tkui_calendar_get_displayed_month(const tkui_widget *widget, tkui_date *month);
/**
 * @brief Changes the calendar level without changing the selected date and without events.
 * @param widget The TKUI_CALENDAR of the current thread; NULL is considered an error.
 * @param view The level of days, months or years from tkui_calendar_view.
 * @return TKUI_OK on success, or an error code.
 */
tkui_status tkui_calendar_set_view(tkui_widget *widget, tkui_calendar_view view);
/**
 * @brief Returns the calendar level or TKUI_CALENDAR_DAYS for an invalid element.
 * @param widget The TKUI_CALENDAR of the current thread; NULL is considered an error.
 * @return Calendar level or TKUI_CALENDAR_DAYS for invalid item.
 */
tkui_calendar_view tkui_calendar_get_view(const tkui_widget *widget);
/**
 * @brief Sets the start of the week: -1 from local, 0 Monday, ..., 6 Sunday.
 * @param widget The TKUI_CALENDAR of the current thread; NULL is considered an error.
 * @param day -1 selects locale, 0 means Monday, 6 means Sunday.
 * @return TKUI_OK on success, or an error code.
 */
tkui_status tkui_calendar_set_first_day_of_week(tkui_widget *widget, int day);
/**
 * @brief Returns the week start setting or -1 for the system locale.
 * @param widget The TKUI_CALENDAR of the current thread; NULL is considered an error.
 * @return Set the start of the week or -1 for the system locale.
 */
int tkui_calendar_get_first_day_of_week(const tkui_widget *widget);
/**
 * @brief Shows or hides the current date slider; displayed by default.
 * @param widget The TKUI_CALENDAR of the current thread; NULL is considered an error.
 * @param visible Zero hides the corresponding element, non-zero shows.
 * @return TKUI_OK on success, or an error code.
 */
tkui_status tkui_calendar_set_today_visible(tkui_widget *widget, int visible);
/**
 * @brief Returns the visibility of the transition to today's date.
 * @param widget The TKUI_CALENDAR of the current thread; NULL is considered an error.
 * @return 1 for visible transition to today, otherwise 0; 0 for error.
 */
int tkui_calendar_get_today_visible(const tkui_widget *widget);
/**
 * @brief Specifies the locale name, e.g. L"ru-RU"; NULL selects the system locale.
 * @param widget The TKUI_CALENDAR of the current thread; NULL is considered an error.
 * @param locale The locale name to be copied in wchar_t, e.g. L"ru-RU"; NULL selects the system
 *     locale.
 * @return TKUI_OK on success, or an error code.
 */
tkui_status tkui_calendar_set_locale(tkui_widget *widget, const wchar_t *locale);
/**
 * @brief Copy the locale name; an empty string indicates system configuration.
 * @param widget The TKUI_CALENDAR of the current thread; NULL is considered an error.
 * @param[out] buffer A full-text area with a terminating NUL or NULL for requesting the
 *     required capacity; ownership remains with the caller.
 * @param capacity The buffer capacity of wchar_t elements, including the terminating NUL; if
 *     NULL, no buffer is used.
 * @return Required number of wchar_t elements, including the terminator, or 0 on error.
 * @note Leaves buffer unchanged if its capacity is insufficient.
 */
size_t tkui_calendar_get_locale(const tkui_widget *widget, wchar_t *buffer, size_t capacity);

/**
 * @brief Creates an empty date field with a calendar; the default range is 01.01.0001..31.12.9999.
 * @param parent Existing window or container of the current thread; NULL is not allowed. The
 *     window tree owns the new component.
 * @return A new widget owned by the window tree, or NULL on error. Get the error using
 *     tkui_app_last_status.
 */
tkui_widget *tkui_calendar_date_picker(tkui_widget *parent);
/**
 * @brief Creates an empty date selection by fields; default range is current year +/-100 years.
 * @param parent Existing window or container of the current thread; NULL is not allowed. The
 *     window tree owns the new component.
 * @return A new widget owned by the window tree, or NULL on error. Get the error using
 *     tkui_app_last_status.
 */
tkui_widget *tkui_date_picker(tkui_widget *parent);
/**
 * @brief Creates an empty time selection; default is 12 hours and minute step 1.
 * @param parent Existing window or container of the current thread; NULL is not allowed. The
 *     window tree owns the new component.
 * @return A new widget owned by the window tree, or NULL on error. Get the error using
 *     tkui_app_last_status.
 */
tkui_widget *tkui_time_picker(tkui_widget *parent);

/**
 * @brief Selects a date in CalendarDatePicker or DatePicker; NULL clears the selection.
 * @note The existing date is limited by the range. Events are not sent.
 * @param widget The CalendarDatePicker or DatePicker component of the current thread; NULL is
 *     not allowed, ownership does not change.
 * @param date A borrowed Gregorian date before return with a year 1..9999 or NULL for cleanup;
 *     the value is limited by the range.
 * @return TKUI_OK on success, or a tkui_status error code.
 */
tkui_status tkui_date_picker_set_date(tkui_widget *widget, const tkui_date *date);
/**
 * @brief Record the date and the availability indicator; without selection the date is reset. Both
 *     addresses are required.
 * @param widget The CalendarDatePicker or DatePicker component of the current thread; NULL is
 *     not allowed, ownership does not change.
 * @param date Mandatory address of the selected date; without selection zeros are written, on
 *     error does not change.
 * @param has_date Mandatory address of date feature: 1 if selected, 0 without it; if error, it
 *     does not change.
 * @return TKUI_OK on success, or a tkui_status error code.
 */
tkui_status tkui_date_picker_get_date(const tkui_widget *widget, tkui_date *date, int *has_date);
/**
 * @brief Specifies the inclusive range of both date pickers; NULL removes the corresponding
 *     boundary.
 * @note The selected date is limited to the new range without events; the incorrect range is
 *     rejected.
 * @param widget The CalendarDatePicker or DatePicker component of the current thread; NULL is
 *     not allowed, ownership does not change.
 * @param minimum Lower inclusion limit with year 1..9999 or NULL to remove the limitation;
 *     borrowed until return, minimum no greater than maximum.
 * @param maximum Upper inclusion limit with year 1..9999 or NULL to remove the limitation;
 *     borrowed until return, minimum no greater than maximum.
 * @return TKUI_OK on success, or a tkui_status error code.
 */
tkui_status tkui_date_picker_set_range(tkui_widget *widget,
                                       const tkui_date *minimum,
                                       const tkui_date *maximum);
/**
 * @brief Writes date boundaries; both addresses are required.
 * @param widget The CalendarDatePicker or DatePicker component of the current thread; NULL is
 *     not allowed, ownership does not change.
 * @param minimum Mandatory address for the range boundary (lower); not changed on error.
 * @param maximum Mandatory address for the range boundary (top); not changed on error.
 * @return TKUI_OK on success, or a tkui_status error code.
 */
tkui_status tkui_date_picker_get_range(const tkui_widget *widget,
                                       tkui_date *minimum,
                                       tkui_date *maximum);
/**
 * @brief Sets the Windows locale of the date; NULL selects the user locale. Gregorian calendar.
 * @param widget The CalendarDatePicker or DatePicker component of the current thread; NULL is
 *     not allowed, ownership does not change.
 * @param locale The locale name to be copied wchar_t with a zero at the end, e.g. L"ru-RU";
 *     NULL selects the user locale.
 * @return TKUI_OK on success, or a tkui_status error code.
 */
tkui_status tkui_date_picker_set_locale(tkui_widget *widget, const wchar_t *locale);
/**
 * @brief Copies the locale name; size includes zero, NULL/0 requests size.
 * @param widget The CalendarDatePicker or DatePicker component of the current thread; NULL is
 *     not allowed, ownership does not change.
 * @param buffer Borrowing buffer wchar_t or NULL to request the required capacity; the
 *     insufficient buffer is not changed.
 * @param capacity The buffer capacity in wchar_t elements with a space for zero; if NULL the
 *     buffer is ignored.
 * @return The required number of wchar_t elements with a terminating NUL or 0 on error; the
 *     insufficient buffer is not changed.
 */
size_t tkui_date_picker_get_locale(const tkui_widget *widget, wchar_t *buffer, size_t capacity);
/**
 * @brief Sets the CalendarDatePicker week start: -1 from local, 0 Monday..6 Sunday.
 * @param widget The CalendarDatePicker of the current thread; NULL is not allowed, ownership
 *     does not change.
 * @param day Start of week: -1 from local, 0 Monday, ..., 6 Sunday.
 * @return TKUI_OK on success, or a tkui_status error code.
 */
tkui_status tkui_calendar_date_picker_set_first_day_of_week(tkui_widget *widget, int day);
/**
 * @brief Returns the beginning of the week or -1 on error.
 * @param widget The CalendarDatePicker of the current thread; NULL is not allowed, ownership
 *     does not change.
 * @return Start of week or -1 on error.
 */
int tkui_calendar_date_picker_get_first_day_of_week(const tkui_widget *widget);
/**
 * @brief Shows the CalendarDatePicker to go to today's date; enabled by default.
 * @param widget The CalendarDatePicker of the current thread; NULL is not allowed, ownership
 *     does not change.
 * @param visible Zero hides the transition to today's date, non-zero shows.
 * @return TKUI_OK on success, or a tkui_status error code.
 */
tkui_status tkui_calendar_date_picker_set_today_visible(tkui_widget *widget, int visible);
/**
 * @brief Returns the visibility of the transition to today's date.
 * @param widget The CalendarDatePicker of the current thread; NULL is not allowed, ownership
 *     does not change.
 * @return 1 for visible transition to today, otherwise 0; 0 for error.
 */
int tkui_calendar_date_picker_get_today_visible(const tkui_widget *widget);
/**
 * @brief Sets a non-empty tkui_date_fields mask for DatePicker only. Events are not sent.
 * @param widget The CalendarDatePicker or DatePicker component of the current thread; NULL is
 *     not allowed, ownership does not change.
 * @param fields Non-empty tkui_date_fields mask; only day, month and year bits are allowed.
 * @return TKUI_OK on success, or a tkui_status error code.
 */
tkui_status tkui_date_picker_set_fields(tkui_widget *widget, unsigned fields);
/**
 * @brief Returns the mask of the visible DatePicker fields or 0 on error.
 * @param widget The CalendarDatePicker or DatePicker component of the current thread; NULL is
 *     not allowed, ownership does not change.
 * @return The mask of the visible DatePicker fields or 0 on error.
 */
unsigned tkui_date_picker_get_fields(const tkui_widget *widget);

/**
 * @brief Sets the time or clears it to NULL; minutes are rounded down to the next step. No events.
 * @param widget The TimePicker component of the current thread; NULL is not allowed, ownership does
 *     not change.
 * @param time Borrowing time before return: hours 0..23, minutes 0..59; NULL clears the
 *     selection. Minutes are rounded down to the set step.
 * @return TKUI_OK on success, or a tkui_status error code.
 */
tkui_status tkui_time_picker_set_time(tkui_widget *widget, const tkui_time *time);
/**
 * @brief Record the time and the presence sign; if not selected, the time is reset. Addresses are
 *     required.
 * @param widget The TimePicker component of the current thread; NULL is not allowed, ownership does
 *     not change.
 * @param time Mandatory address of the selected time; without selection zeros are written, on
 *     error does not change.
 * @param has_time Mandatory address of time signature: 1 if selected, 0 without it; not changed
 *     on error.
 * @return TKUI_OK on success, or a tkui_status error code.
 */
tkui_status tkui_time_picker_get_time(const tkui_widget *widget, tkui_time *time, int *has_time);
/**
 * @brief Changes the display to 12/24 hours, keeping the selected time.
 * @param widget The TimePicker component of the current thread; NULL is not allowed, ownership does
 *     not change.
 * @param format The clock format of TKUI_CLOCK_12_HOUR or TKUI_CLOCK_24_HOUR.
 * @return TKUI_OK on success, or a tkui_status error code.
 */
tkui_status tkui_time_picker_set_clock_format(tkui_widget *widget, tkui_clock_format format);
/**
 * @brief Returns the clock format or TKUI_CLOCK_12_HOUR on error.
 * @param widget The TimePicker component of the current thread; NULL is not allowed, ownership does
 *     not change.
 * @return The clock format or TKUI_CLOCK_12_HOUR if error.
 */
tkui_clock_format tkui_time_picker_get_clock_format(const tkui_widget *widget);
/**
 * @brief Specifies a minute step of 1..59; existing minutes are rounded down without events.
 * @param widget The TimePicker component of the current thread; NULL is not allowed, ownership does
 *     not change.
 * @param increment Minute step from 1 to 59; existing minutes are rounded down to multiple step.
 * @return TKUI_OK on success, or a tkui_status error code.
 */
tkui_status tkui_time_picker_set_minute_increment(tkui_widget *widget, int increment);
/**
 * @brief Returns a minute step or 0 on error.
 * @param widget The TimePicker component of the current thread; NULL is not allowed, ownership does
 *     not change.
 * @return Step minutes or 0 if error.
 */
int tkui_time_picker_get_minute_increment(const tkui_widget *widget);

/**
 * @brief Specifies the copyable hint of the empty picker; NULL restores the default.
 * @param widget The CalendarDatePicker, DatePicker, or TimePicker component of the current
 *     thread; NULL is not allowed, ownership does not change.
 * @param text The copyable hint of the empty wchar_t field with a terminating NUL; NULL
 *     restores the default hint.
 * @return TKUI_OK on success, or a tkui_status error code.
 */
tkui_status tkui_picker_set_placeholder(tkui_widget *widget, const wchar_t *text);
/**
 * @brief Copies the picker hint; size includes zero, NULL/0 requests size.
 * @param widget The CalendarDatePicker, DatePicker, or TimePicker component of the current
 *     thread; NULL is not allowed, ownership does not change.
 * @param buffer Borrowing buffer wchar_t or NULL to request the required capacity; the
 *     insufficient buffer is not changed.
 * @param capacity The buffer capacity in wchar_t elements with a space for zero; if NULL the
 *     buffer is ignored.
 * @return The required number of wchar_t elements with a terminating NUL or 0 on error; the
 *     insufficient buffer is not changed.
 */
size_t tkui_picker_get_placeholder(const tkui_widget *widget, wchar_t *buffer, size_t capacity);
/**
 * @brief Opens or closes the picker. Opening requires a visible available component.
 * @note CalendarDatePicker confirms the day selection immediately; DatePicker and TimePicker
 * confirm with the Apply button. Escape, undo, lose focus, hide and disable retain the previous
 * value. User selection sends TKUI_CHANGE when changed, then TKUI_ACTIVATE.
 * @param widget The CalendarDatePicker, DatePicker, or TimePicker component of the current
 *     thread; NULL is not allowed, ownership does not change.
 * @param open Zero closes the panel, non-zero opens the visible available component.
 * @return TKUI_OK on success, or a tkui_status error code.
 */
tkui_status tkui_picker_set_open(tkui_widget *widget, int open);
/**
 * @brief Returns the existence of an expanded picker.
 * @param widget The CalendarDatePicker, DatePicker, or TimePicker component of the current
 *     thread; NULL is not allowed, ownership does not change.
 * @return 1 if the selection pane is expanded, otherwise 0; 0 if error.
 */
int tkui_picker_get_open(const tkui_widget *widget);

/**
 * @brief Connects or disconnects an external row source and clears the list.
 * @param widget ListView of the current thread; NULL is not allowed, ownership is not passed.
 * @param source A copyable source description with required get_count, get_id, find_id and
 *     get_text; NULL disables the source and removes strings. context remains borrowed.
 * @return TKUI_OK either argument, thread, or memory error; connection error saves previous
 *     strings and source.
 * @note Successful connection replaces custom rows, rejects selection and sort, and preserves
 * columns and settings. Row, text, and data editing functions return TKUI_ERROR_ARGUMENT while
 * the source is connected. After disconnecting, you can add custom rows. The number of rows is
 * remembered on connection and can only be changed by refresh_data() or sort(). After changing
 * the model, the application should call refresh_data() before next calls to the list.
 */
tkui_status tkui_list_view_set_data_source(tkui_widget *widget,
                                           const tkui_list_view_data_source *source);

/**
 * @brief Checks whether an external string source is connected.
 * @param widget ListView of the current thread; NULL is not allowed, ownership is not passed.
 * @return 1 for connected source, 0 for own strings or error.
 */
int tkui_list_view_has_data_source(const tkui_widget *widget);

/**
 * @brief Updates the number and order of rows in the external source after the model changes.
 * @param widget ListView with the current thread source connected; NULL is not allowed.
 * @return TKUI_OK either argument, thread, or memory error; custom strings are not supported.
 * @note Requeres the number of lines and matches the saved selection, current line, beginning
 * of selection range, and top visible line identifiers to the new indexes. Deleted entries lose
 * the selection; texts are updated on the next rendering. Error saves previous snapshots:
 * before processing messages, retry the update successfully or restore the previous model.
 * Changing the indexes or selection composition creates TKUI_CHANGE.
 */
tkui_status tkui_list_view_refresh_data(tkui_widget *widget);

/**
 * @brief Marks the external source lines for redrawing without changing the number or order.
 * @param widget ListView with the current thread source connected; NULL is not allowed.
 * @param first The first index, from 0 to the number of memorized rows inclusive.
 * @param count Number of rows, from 0 to the number of rows saved minus first; 0 does not draw
 *     anything.
 * @return TKUI_OK either argument, stream, or snapshot preparation error; custom strings are
 * not supported. Preparation error preserves the previous drawing.
 * @note Does not call get_count() and does not change the selection or scroll. After changing
 * the order, identifiers, or row count, refresh_data() is required.
 */
tkui_status tkui_list_view_invalidate_rows(tkui_widget *widget, int first, int count);

/**
 * @brief Reads the persistent string identifier of the connected external source.
 * @param widget ListView with the current thread source connected; NULL is not allowed.
 * @param index Index from 0 to the number of memorized rows minus one.
 * @return A non-zero identifier or 0 on error, including custom string mode.
 */
tkui_list_view_item_id tkui_list_view_get_item_id(const tkui_widget *widget, int index);

/**
 * @brief Looks for the current index of a persistent identifier in an external source.
 * @param widget ListView with the current thread source connected; NULL is not allowed.
 * @param id The non-zero record identifier in this source.
 * @return Index either -1 for no record or error, including custom string mode. No record is
 *     saved by TKUI_OK; the reason for the error is available via tkui_app_last_status().
 */
int tkui_list_view_find_item_id(const tkui_widget *widget, tkui_list_view_item_id id);

/**
 * @brief Adds a line with the copied caption and borrowed data.
 * @param widget A non-null TKUI_LIST_VIEW owned by the current thread.
 * @param text Non-null, NUL-terminated wchar_t text. The library copies the text.
 * @param data Optional item data. The library stores the pointer, and the caller retains
 *     ownership.
 * @return TKUI_OK on success, or an error code.
 */
tkui_status tkui_list_view_add_item(tkui_widget *widget, const wchar_t *text, void *data);
/**
 * @brief Inserts a string; the index is limited to the range 0 to count.
 * @param widget A non-null TKUI_LIST_VIEW owned by the current thread.
 * @param index Insert point from zero; out-of-range values are limited to 0 and the current
 *     number of points.
 * @param text Non-null, NUL-terminated wchar_t text. The library copies the text.
 * @param data Optional item data. The library stores the pointer, and the caller retains
 *     ownership.
 * @return TKUI_OK on success, or an error code.
 */
tkui_status tkui_list_view_insert_item(tkui_widget *widget,
                                       int index,
                                       const wchar_t *text,
                                       void *data);
/**
 * @brief Delete a string; the deleted current string is replaced according to the component's
 *     configuration.
 * @param widget A non-null TKUI_LIST_VIEW owned by the current thread.
 * @param index Zero-based item index. Must be less than the item count.
 * @return TKUI_OK on success, or an error code.
 * @see tkui_set_selection_after_remove
 */
tkui_status tkui_list_view_remove_item(tkui_widget *widget, int index);
/**
 * @brief Removes all rows, but retains columns and modes.
 * @param widget A non-null TKUI_LIST_VIEW owned by the current thread.
 * @return TKUI_OK on success, or an error code.
 */
tkui_status tkui_list_view_clear(tkui_widget *widget);
/**
 * @brief Returns the number of rows; returns 0 on error.
 * @param widget A non-null TKUI_LIST_VIEW owned by the current thread.
 * @return Number of rows; returns 0 on error.
 */
int tkui_list_view_count(const tkui_widget *widget);
/**
 * @brief Copy the text of the cell or return the required capacity with a terminating NUL.
 * @param widget A non-null TKUI_LIST_VIEW owned by the current thread.
 * @param index Zero-based item index. Must be less than the item count.
 * @param column Column number from zero; column 0 is available without added headers.
 * @param[out] buffer A full-text area with a terminating NUL or NULL for requesting the
 *     required capacity; ownership remains with the caller.
 * @param capacity The buffer capacity of wchar_t elements, including the terminating NUL; if
 *     NULL, no buffer is used.
 * @note If buffer == NULL, the required capacity is returned; the missing cell is empty. Column
 * 0 is always available, the rest are available after adding the appropriate columns.
 * @return Required number of wchar_t elements, including the terminator, or 0 on error.
 * @note Leaves buffer unchanged if its capacity is insufficient.
 */
size_t tkui_list_view_get_item_text(
    const tkui_widget *widget, int index, int column, wchar_t *buffer, size_t capacity);
/**
 * @brief Atomically replaces the copied cell text without the TKUI_CHANGE event.
 * @param widget A non-null TKUI_LIST_VIEW owned by the current thread.
 * @param index Zero-based item index. Must be less than the item count.
 * @param column Column number from zero; column 0 is available without added headers.
 * @param text Non-null, NUL-terminated wchar_t text. The library copies the text.
 * @return TKUI_OK on success, or an error code.
 */
tkui_status tkui_list_view_set_item_text(tkui_widget *widget,
                                         int index,
                                         int column,
                                         const wchar_t *text);
/**
 * @brief Finds the first string with an exact match of the text in wchar_t case sensitively.
 * @param widget A non-null TKUI_LIST_VIEW owned by the current thread.
 * @param column Column number from zero; column 0 is available without added headers.
 * @param text A complete wchar_t string with a terminating NUL is required; NULL is not allowed.
 * @note Column 0 is always available; the rest are available after adding headers. Missing
 * cells are considered empty. Returns either an index or -1; no match is saved by TKUI_OK,
 * error can be read by tkui_app_last_status. The selection is unchanged. The external source
 * uses its own find_text; without it returns -1 with TKUI_OK without bypassing lines.
 * @return The index of the first matched row or -1 if no match or error.
 */
int tkui_list_view_find_text(const tkui_widget *widget, int column, const wchar_t *text);
/**
 * @brief Returns the borrowed string or NULL on error.
 * @param widget A non-null TKUI_LIST_VIEW owned by the current thread.
 * @param index Zero-based item index. Must be less than the item count.
 * @return The borrowed data is a string or NULL on error.
 */
void *tkui_list_view_get_item_data(const tkui_widget *widget, int index);
/**
 * @brief Replaces the borrowed string data without the TKUI_CHANGE event.
 * @param widget A non-null TKUI_LIST_VIEW owned by the current thread.
 * @param index Zero-based item index. Must be less than the item count.
 * @param data Optional item data. The library stores the pointer, and the caller retains
 *     ownership.
 * @return TKUI_OK on success, or an error code.
 */
tkui_status tkui_list_view_set_item_data(tkui_widget *widget, int index, void *data);
/**
 * @brief Adds a column; width from 1 to 16000 dot, text is copied.
 * @param widget A non-null TKUI_LIST_VIEW owned by the current thread.
 * @param text Non-null, NUL-terminated wchar_t text. The library copies the text.
 * @param width Column width at points from 1 to 16000.
 * @param alignment Horizontal alignment of the heading and cells from tkui_text_align.
 * @return TKUI_OK on success, or an error code.
 */
tkui_status tkui_list_view_add_column(tkui_widget *widget,
                                      const wchar_t *text,
                                      int width,
                                      tkui_text_align alignment);
/**
 * @brief Returns the number of columns; returns 0 on error.
 * @param widget A non-null TKUI_LIST_VIEW owned by the current thread.
 * @return Number of columns; returns 0 on error.
 */
int tkui_list_view_column_count(const tkui_widget *widget);
/**
 * @brief Reads the column header; returns the required number of wchar_t elements with a
 * terminating NUL or 0 on error.
 * @param widget A non-null TKUI_LIST_VIEW owned by the current thread.
 * @param column Column number from zero; column 0 is available without added headers.
 * @param[out] buffer A full-text area with a terminating NUL or NULL for requesting the
 *     required capacity; ownership remains with the caller.
 * @param capacity The buffer capacity of wchar_t elements, including the terminating NUL; if
 *     NULL, no buffer is used.
 * @note An empty pointer indicates the size; if space is short, the write area remains unchanged.
 * @return Required number of wchar_t elements, including the terminator, or 0 on error.
 * @note Leaves buffer unchanged if its capacity is insufficient.
 */
size_t tkui_list_view_get_column_text(const tkui_widget *widget,
                                      int column,
                                      wchar_t *buffer,
                                      size_t capacity);
/**
 * @brief Atomically replaces the header without changing the rows, selection, and sorting.
 * @param widget A non-null TKUI_LIST_VIEW owned by the current thread.
 * @param column Column number from zero; column 0 is available without added headers.
 * @param text Non-null, NUL-terminated wchar_t text. The library copies the text.
 * @return TKUI_OK on success, or an error code.
 */
tkui_status tkui_list_view_set_column_text(tkui_widget *widget, int column, const wchar_t *text);
/**
 * @brief Returns the alignment of the header and column cells; on error, TKUI_TEXT_LEFT.
 * @param widget A non-null TKUI_LIST_VIEW owned by the current thread.
 * @param column Column number from zero; column 0 is available without added headers.
 * @return Align the heading and column cells; if not, TKUI_TEXT_LEFT.
 */
tkui_text_align tkui_list_view_get_column_alignment(const tkui_widget *widget, int column);
/**
 * @brief Changes the alignment of the header and column cells without events and changes the
 *     sorting.
 * @param widget A non-null TKUI_LIST_VIEW owned by the current thread.
 * @param column Column number from zero; column 0 is available without added headers.
 * @param alignment Horizontal alignment of the heading and cells from tkui_text_align.
 * @return TKUI_OK on success, or an error code.
 */
tkui_status tkui_list_view_set_column_alignment(tkui_widget *widget,
                                                int column,
                                                tkui_text_align alignment);
/**
 * @brief Returns the width of the column at the given points or 0 on error.
 * @param widget A non-null TKUI_LIST_VIEW owned by the current thread.
 * @param column Column number from zero; column 0 is available without added headers.
 * @return Column width in points or 0 in case of error.
 */
int tkui_list_view_get_column_width(const tkui_widget *widget, int column);
/**
 * @brief Changes the column width from 1 to 16000 point values.
 * @param widget A non-null TKUI_LIST_VIEW owned by the current thread.
 * @param column Column number from zero; column 0 is available without added headers.
 * @param width Column width at points from 1 to 16000.
 * @return TKUI_OK on success, or an error code.
 */
tkui_status tkui_list_view_set_column_width(tkui_widget *widget, int column, int width);

/**
 * @brief Sets the column width by actual font, DPI and horizontal indentation.
 * @param widget ListView of the current thread; NULL is not allowed, ownership is not passed.
 * @param column The logical index of the column created from zero, independent of the order of
 *     display.
 * @param mode The size source from tkui_list_view_column_autosize.
 * @return TKUI_OK either argument, stream, or memory error; width limited to 1..16000 DIP.
 * @note For the own data, all rows are measured, for the external source, only the visible
 * ones. An empty column of data is given a width of 1 DIP. The header reserves the sort arrow.
 */
tkui_status tkui_list_view_autosize_column(tkui_widget *widget,
                                           int column,
                                           tkui_list_view_column_autosize mode);

/**
 * @brief Specifies the order of displaying columns without changing the logical cell indices and
 *     sorting.
 * @param widget ListView of the current thread; NULL is not allowed, ownership is not passed.
 * @param order Borrowing array of logical indexes from left to right; NULL allowed at count=0.
 * @param count The exact number of columns created; each index must occur exactly once.
 * @return TKUI_OK or error; incorrect rearrangement leaves the order unchanged.
 */
tkui_status tkui_list_view_set_column_order(tkui_widget *widget, const int *order, int count);

/**
 * @brief Copy the logical column indices in the order of display from left to right.
 * @param widget ListView of the current thread; NULL is not allowed, ownership is not passed.
 * @param order Output array on count elements; NULL is allowed only if count=0.
 * @param count The exact number of columns created; if error occurs, the array is not changed.
 * @return TKUI_OK either argument or thread error.
 */
tkui_status tkui_list_view_get_column_order(const tkui_widget *widget, int *order, int count);

/**
 * @brief Finds the logical index by the header position from left to right.
 * @param widget ListView of the current thread; NULL is not allowed, ownership is not passed.
 * @param position The position of the display from zero to the number of columns minus one.
 * @return The column's logical index or -1 on error.
 */
int tkui_list_view_get_column_at(const tkui_widget *widget, int position);

/**
 * @brief Finds the display position of a logical column.
 * @param widget ListView of the current thread; NULL is not allowed, ownership is not passed.
 * @param column The logical index of the column created from zero.
 * @return Position left to right from zero or -1 in case of error.
 */
int tkui_list_view_get_column_position(const tkui_widget *widget, int column);

/**
 * @brief Allows mouse width change and auto-select by double-clicking on the separator.
 * @param widget ListView of the current thread; NULL is not allowed, ownership is not passed.
 * @param enabled A non-zero value enables the mode; it is disabled by default.
 * @return TKUI_OK either argument or thread error; disable cancels the current gesture.
 */
tkui_status tkui_list_view_set_columns_resizable(tkui_widget *widget, int enabled);

/**
 * @brief Reads the mouse column width change permission.
 * @param widget ListView of the current thread; NULL is not allowed, ownership is not passed.
 * @return Non-zero value when enabled; 0 when disabled or error.
 */
int tkui_list_view_is_columns_resizable(const tkui_widget *widget);

/**
 * @brief Allows mouse-clicking of headers without changing the logical indexes.
 * @param widget ListView of the current thread; NULL is not allowed, ownership is not passed.
 * @param enabled A non-zero value enables the mode; it is disabled by default.
 * @return TKUI_OK either argument or thread error; disable cancels the current gesture.
 * @note The order changes when the mouse is released; Escape and loss of capture cancel the
 *     gesture.
 */
tkui_status tkui_list_view_set_columns_reorderable(tkui_widget *widget, int enabled);

/**
 * @brief Reads the permission to rearrange columns with the mouse.
 * @param widget ListView of the current thread; NULL is not allowed, ownership is not passed.
 * @return Non-zero value when enabled; 0 when disabled or error.
 */
int tkui_list_view_is_columns_reorderable(const tkui_widget *widget);
/**
 * @brief Removes headers and extra cells, while preserving captions and row selections.
 * @param widget A non-null TKUI_LIST_VIEW owned by the current thread.
 * @return TKUI_OK on success, or an error code.
 */
tkui_status tkui_list_view_clear_columns(tkui_widget *widget);
/**
 * @brief Sort complete rows by the selected column, preserving the order of equal rows in the built-in model.
 * @param widget Non-null TKUI_LIST_VIEW on its owning thread.
 * @param column Column index. Zero is valid even when there are no headers.
 * @param order Ascending or descending. A direction is required.
 * @return TKUI_OK on success, or an error code.
 * @note By default the built-in model compares wchar_t text case-insensitively. Missing cells
 *     compare as empty strings and numbers compare as text. Row data, selection and the current
 *     row are preserved. TKUI_CHANGE is emitted if the current or selected row changes index.
 *     Sorting is a one-time operation. Insertion or editing the sorted column clears the indicator.
 *     With a custom comparator, changes to row data or text in any column also clear it.
 *     An allocation failure preserves the previous order and state.
 * @note An external data source supplies its own sort operation and defines comparison and
 *     stability. The list restores selection by stable ID afterwards. A missing sort callback
 *     returns TKUI_ERROR_ARGUMENT. An external model does not use tkui_list_view_compare_fn.
 */
tkui_status tkui_list_view_sort(tkui_widget *widget, int column, tkui_list_view_sort_order order);
/**
 * @brief Specifies a custom comparison handler for sort() and header sorting.
 * @param widget A non-null TKUI_LIST_VIEW owned by the current thread.
 * @param compare A comparison function; NULL with NULL context returns a text comparison.
 * @param context Borrowing data; must live until the comparison handler is replaced or the list
 *     is deleted.
 * @return TKUI_OK on success, or an error code.
 * @note Does not rearrange rows or create TKUI_CHANGE; unchecks sorting. The comparator should
 * set a concordant order for any rows and columns. When an external source is connected, the
 * comparator assignment returns TKUI_ERROR_ARGUMENT.
 */
tkui_status tkui_list_view_set_sort_compare(tkui_widget *widget,
                                            tkui_list_view_compare_fn compare,
                                            void *context);
/**
 * @brief Returns the last sorted column either -1 without sorting or on error.
 * @param widget A non-null TKUI_LIST_VIEW owned by the current thread.
 * @return The last sort column is either -1 without sorting or with error.
 */
int tkui_list_view_get_sort_column(const tkui_widget *widget);
/**
 * @brief Returns the last sort direction or TKUI_LIST_VIEW_SORT_NONE if missing or error.
 * @param widget A non-null TKUI_LIST_VIEW owned by the current thread.
 * @return The last sort path or TKUI_LIST_VIEW_SORT_NONE if missing or in error.
 */
tkui_list_view_sort_order tkui_list_view_get_sort_order(const tkui_widget *widget);
/**
 * @brief Enables click-to-sort by heading; disabled by default.
 * @param widget A non-null TKUI_LIST_VIEW owned by the current thread.
 * @param enabled Zero disables the setting, non-zero enables.
 * @return TKUI_OK on success, or an error code.
 * @note The first click sorts in ascending order, the second click changes the direction.
 * TKUI_COLUMN_CLICK is passed after sorting; disable retains the current order.
 */
tkui_status tkui_list_view_set_sortable(tkui_widget *widget, int enabled);
/**
 * @brief Returns 1 if click-to-sort is enabled, otherwise 0.
 * @param widget A non-null TKUI_LIST_VIEW owned by the current thread.
 * @return 1 if click-to-sort is enabled, otherwise 0.
 */
int tkui_list_view_is_sortable(const tkui_widget *widget);
/**
 * @brief Changes the view, preserving rows, columns, and selection.
 * @param widget A non-null TKUI_LIST_VIEW owned by the current thread.
 * @param view A regular list or table from tkui_list_view_mode.
 * @return TKUI_OK on success, or an error code.
 */
tkui_status tkui_list_view_set_view(tkui_widget *widget, tkui_list_view_mode view);
/**
 * @brief Returns a view; on error returns a regular list.
 * @param widget A non-null TKUI_LIST_VIEW owned by the current thread.
 * @return Presentation; returns a regular list on error.
 */
tkui_list_view_mode tkui_list_view_get_view(const tkui_widget *widget);
/**
 * @brief Changes the selection mode; SINGLE keeps a single mark, NONE removes marks without
 *     changing the focus.
 * @param widget A non-null TKUI_LIST_VIEW owned by the current thread.
 * @param mode The allowed selection mode from tkui_list_view_selection_mode.
 * @return TKUI_OK on success, or an error code.
 */
tkui_status tkui_list_view_set_selection_mode(tkui_widget *widget,
                                              tkui_list_view_selection_mode mode);
/**
 * @brief Returns the selection mode; on error returns a single selection.
 * @param widget A non-null TKUI_LIST_VIEW owned by the current thread.
 * @return Selection mode; returns a single selection on error.
 */
tkui_list_view_selection_mode tkui_list_view_get_selection_mode(const tkui_widget *widget);
/**
 * @brief Returns the current row or -1; it may not be selected by Ctrl+arrows.
 * @param widget A non-null TKUI_LIST_VIEW owned by the current thread.
 * @return The current row or -1; it may not be selected by Ctrl+arrow keys.
 */
int tkui_list_view_get_current_index(const tkui_widget *widget);
/**
 * @brief Selects a string; NONE only changes the current string, -1 clears the current string and
 *     the selection.
 * @param widget A non-null TKUI_LIST_VIEW owned by the current thread.
 * @param index Item number from zero; -1 deselects.
 * @return TKUI_OK on success, or an error code.
 */
tkui_status tkui_list_view_set_current_index(tkui_widget *widget, int index);
/**
 * @brief Changes the selection of a row; single selection deselects other rows.
 * @param widget A non-null TKUI_LIST_VIEW owned by the current thread.
 * @param index Zero-based item index. Must be less than the item count.
 * @param selected Zero unselects; non-zero is forbidden in NO_SELECTION.
 * @return TKUI_OK on success, or an error code.
 */
tkui_status tkui_list_view_set_item_selected(tkui_widget *widget, int index, int selected);
/**
 * @brief Returns 1 for the selected row, otherwise 0.
 * @param widget A non-null TKUI_LIST_VIEW owned by the current thread.
 * @param index Zero-based item index. Must be less than the item count.
 * @return 1 for the selected row, otherwise 0.
 */
int tkui_list_view_is_item_selected(const tkui_widget *widget, int index);
/**
 * @brief Returns the number of selected rows; returns 0 on error.
 * @param widget A non-null TKUI_LIST_VIEW owned by the current thread.
 * @return Number of selected rows; returns 0 on error.
 */
int tkui_list_view_selected_count(const tkui_widget *widget);
/**
 * @brief Extends all rows in EXTENDED and MULTIPLE with one operation; otherwise nothing changes.
 * @param widget Live ListView or ListBox of the current thread; NULL is not allowed.
 * @return TKUI_OK or error; when memory fails, the external source retains the previous selection.
 */
tkui_status tkui_list_view_select_all(tkui_widget *widget);
/**
 * @brief Unchecks all checkboxes, keeping the current line, anchor, and scrollbar.
 * @param widget Live ListView or ListBox of the current thread; NULL is not allowed.
 * @return TKUI_OK or error; creates one TKUI_CHANGE only when a selection is changed.
 */
tkui_status tkui_list_view_clear_selection(tkui_widget *widget);
/**
 * @brief Copy the indexes of the selected strings in ascending order without querying the source.
 * @param widget Live ListView or ListBox of the current thread; NULL is not allowed.
 * @param indices Borrowed buffer; NULL is allowed only with capacity=0.
 * @param capacity Capacity in elements, non-negative; no more than capacity indices are copied.
 * @return The total number of selected rows, including those that did not fit; -1 on error.
 */
int tkui_list_view_get_selected_indices(const tkui_widget *widget, int *indices, int capacity);
/**
 * @brief Determines the visible string, cell, or header without querying the model and changing the
 *     selection.
 * @param widget Live ListView or ListBox of the current thread; NULL is not allowed.
 * @param x The client X coordinate in physical pixels; negative values are allowed.
 * @param y The client Y coordinate in physical pixels; negative values are allowed.
 * @param result Required borrowed output; returns {-1, -1, NONE} on error.
 * @return TKUI_OK, including empty range; otherwise argument or thread error.
 * @note The current image of the smooth scroll is used, not its final position.
 */
tkui_status tkui_list_view_hit_test(const tkui_widget *widget,
                                    int x,
                                    int y,
                                    tkui_list_view_hit_result *result);
/**
 * @brief Returns the visible part of the entire row, including the right of the last cells.
 * @param widget Live ListView or ListBox of the current thread; NULL is not allowed.
 * @param index Index an existing string from zero.
 * @param bounds Mandatory borrowed output in client pixels; reset on error.
 * @return TKUI_OK; a completely hidden string returns a null rectangle. Otherwise error code.
 * @note Does not scroll the list; excludes the frame, header, and system tray.
 */
tkui_status tkui_list_view_get_item_rect(const tkui_widget *widget,
                                         int index,
                                         tkui_pixel_rect *bounds);
/**
 * @brief Returns the visible part of the cell by logical column, including DPI and scroll.
 * @param widget Live ListView or ListBox of the current thread; NULL is not allowed.
 * @param index Index an existing string from zero.
 * @param column Logical column; in LIST and DETAILS without headers only 0 is allowed.
 * @param bounds Mandatory borrowed output in client pixels; reset on error.
 * @return TKUI_OK, including a completely hidden cell with a zero rectangle; otherwise error code.
 */
tkui_status tkui_list_view_get_cell_rect(const tkui_widget *widget,
                                         int index,
                                         int column,
                                         tkui_pixel_rect *bounds);
/**
 * @brief Returns the visible part of the header for a logical column without changing the state.
 * @param widget Live ListView in DETAILS with created columns; NULL is not allowed.
 * @param column The logical index of an existing column starting from zero.
 * @param bounds Mandatory borrowed output in client pixels; reset on error.
 * @return TKUI_OK, including a completely hidden header with a null rectangle; otherwise error.
 */
tkui_status tkui_list_view_get_header_rect(const tkui_widget *widget,
                                           int column,
                                           tkui_pixel_rect *bounds);
/**
 * @brief Scrolls to a line without changing the current line and selection.
 * @param widget A non-null TKUI_LIST_VIEW owned by the current thread.
 * @param index Zero-based item index. Must be less than the item count.
 * @return TKUI_OK on success, or an error code.
 */
tkui_status tkui_list_view_ensure_visible(tkui_widget *widget, int index);
/**
 * @brief Sets the line height: 0 to the selected font size, otherwise from 1 to 256 dot.
 * @param widget A non-null TKUI_LIST_VIEW owned by the current thread.
 * @param height The height of the line in points from 0 to 256; 0 selects the size by font and
 *     subject.
 * @return TKUI_OK on success, or an error code.
 */
tkui_status tkui_list_view_set_row_height(tkui_widget *widget, int height);
/**
 * @brief Returns the custom row height in terms of points; 0 means automatic.
 * @param widget A non-null TKUI_LIST_VIEW owned by the current thread.
 * @return The custom row height in points; 0 means automatic.
 */
int tkui_list_view_get_row_height(const tkui_widget *widget);

/**
 * @brief Enables editing of cells by F2, double-click and begin_edit; initially disabled.
 * @param widget The valid ListView of the current thread; NULL is not allowed.
 * @param enabled A non-zero value allows input; a zero value cancels the current input.
 * @return TKUI_OK either argument, thread, or re-entry error.
 */
tkui_status tkui_list_view_set_editable(tkui_widget *widget, int enabled);

/**
 * @brief Checks permission to edit list cells.
 * @param widget The valid ListView of the current thread; NULL is not allowed.
 * @return 1 for allowed editing; 0 for forbidden or error.
 */
int tkui_list_view_is_editable(const tkui_widget *widget);

/**
 * @brief Assigns the entry of the external source text without changing its read descriptor.
 * @param widget The valid ListView of the current thread; NULL is not allowed.
 * @param writer Record handler; NULL disables editing of external strings.
 * @param context Borrowing context before the handler is replaced or the list is deleted; NULL is
 *     allowed.
 * @return TKUI_OK or error; current input is cancelled before replacing the processor.
 */
tkui_status tkui_list_view_set_edit_writer(tkui_widget *widget,
                                           tkui_list_view_write_text_fn writer,
                                           void *context);

/**
 * @brief Opens the single-line editor of the visible cell, expanding the line by scrolling.
 * @param widget The valid available and visible ListView of the current thread; NULL is not
 *     allowed.
 * @param index Index of existing string from zero.
 * @param column A logical column from zero; in list mode only column 0 is allowed.
 * @return TKUI_OK, TKUI_ERROR_VALIDATION when STARTING is forbidden or argument/memory/platform
 *     error.
 * @note Requires editable and entry handler for external strings. STARTING allows you to
 *     disable a single cell. Active input must be completed beforehand. Source text longer than
 *     32767 UTF-16 units is rejected without truncation; ownership of the source is not
 *     changed.
 */
tkui_status tkui_list_view_begin_edit(tkui_widget *widget, int index, int column);

/**
 * @brief Checks and saves the current text, then hides the editor.
 * @param widget The valid ListView of the current thread with active input; NULL is not allowed.
 * @return TKUI_OK after writing, TKUI_ERROR_VALIDATION when rejected or write/memory error.
 * @note The error saves the editor text and the previous model value. EditLine is checked
 *     first, then CELL_VALIDATING. CELL_EDIT_FINISHED reports success after writing;
 *     TKUI_CHANGE is not created. Enter and focus loss use this operation; failure does not
 *     capture focus.
 */
tkui_status tkui_list_view_commit_edit(tkui_widget *widget);

/**
 * @brief Cancels the cell entry without changing the model and reports CELL_EDIT_FINISHED.cancel=1.
 * @param widget The valid ListView of the current thread; NULL is not allowed.
 * @return TKUI_OK, including no active input, or argument or thread error.
 * @note Esc cancels the input. Model changes, hide, disable, and destroy cancel the input
 *     without user events, excluding re-entry from unfinished changes.
 */
tkui_status tkui_list_view_cancel_edit(tkui_widget *widget);

/**
 * @brief Gets the address of the current cell without transferring ownership.
 * @param widget The valid ListView of the current thread; NULL is not allowed.
 * @param index String index acceptor; NULL is allowed.
 * @param column Bool column acceptor; NULL is allowed.
 * @return 1 if input is active, otherwise 0; if no input, receivers receive -1.
 */
int tkui_list_view_get_edit_cell(const tkui_widget *widget, int *index, int *column);

/**
 * @brief Returns a cell field for setting the rules for validating and reading/modifying text.
 * @param widget The valid ListView of the current thread; NULL is not allowed.
 * @return Borrowed EditLine after first entry start or NULL; belongs to the list.
 * @note The field is reused until the list is destroyed; do not destroy or move it. User
 *     validation rules are retained between sessions. Visibility is controlled by the list.
 */
tkui_widget *tkui_list_view_get_edit_control(const tkui_widget *widget);

/**
 * @brief Creates a single-choice tree with fixed row heights.
 * @param parent Existing window, layout container or tab page. Must be non-null. The window
 *     owns the new widget.
 * @note The host identifiers are not reused after the tree is deleted and cleared; -1 means
 * root or no. TKUI_CHANGE and TKUI_ACTIVATE pass the host identifier. The host data belongs to
 * the calling code.
 * @return A new widget owned by the window tree, or NULL on error. Get the error using
 *     tkui_app_last_status.
 */
tkui_widget *tkui_tree_view(tkui_widget *parent);
/**
 * @brief Adds the last child node; returns an identifier or -1 on error.
 * @param widget A non-null TKUI_TREE_VIEW owned by the current thread.
 * @param parent_item_id The identifier of the parent node; -1 indicates the invisible root of the
 *     tree.
 * @param text Non-null, NUL-terminated wchar_t text. The library copies the text.
 * @param data Optional item data. The library stores the pointer, and the caller retains
 *     ownership.
 * @return Persistent identifier of the new host or -1 on error.
 */
int tkui_tree_view_add_item(tkui_widget *widget,
                            int parent_item_id,
                            const wchar_t *text,
                            void *data);
/**
 * @brief Inserts a node before the neighbor before_item_id; before_item_id == -1 adds to the end.
 * @param widget A non-null TKUI_TREE_VIEW owned by the current thread.
 * @param parent_item_id The identifier of the parent node; -1 indicates the invisible root of the
 *     tree.
 * @param before_item_id The identifier of the neighboring node of the same parent before the
 *     new node; -1 adds to the end.
 * @param text Non-null, NUL-terminated wchar_t text. The library copies the text.
 * @param data Optional item data. The library stores the pointer, and the caller retains
 *     ownership.
 * @return The permanent identifier of the inserted host or -1 on error.
 */
int tkui_tree_view_insert_item(
    tkui_widget *widget, int parent_item_id, int before_item_id, const wchar_t *text, void *data);
/**
 * @brief Removes a node and all its children without recursive calls.
 * @param widget A non-null TKUI_TREE_VIEW owned by the current thread.
 * @param item_id A non-changeable host identifier; must belong to this tree.
 * @return TKUI_OK on success, or an error code.
 */
tkui_status tkui_tree_view_remove_item(tkui_widget *widget, int item_id);
/**
 * @brief Removes all nodes in the tree and deselects them; the previous identifiers are not reused.
 * @param widget A non-null TKUI_TREE_VIEW owned by the current thread.
 * @return TKUI_OK on success, or an error code.
 */
tkui_status tkui_tree_view_clear(tkui_widget *widget);
/**
 * @brief Returns the number of active nodes, including nodes in collapsed branches.
 * @param widget A non-null TKUI_TREE_VIEW owned by the current thread.
 * @return The number of active nodes, including hidden ones, or 0 if it fails.
 */
int tkui_tree_view_count(const tkui_widget *widget);
/**
 * @brief Pre-reserve space at least for the capacity of active nodes.
 * @param widget A non-null TKUI_TREE_VIEW owned by the current thread.
 * @param capacity The non-negative number of active nodes for which you want to pre-allocate
 *     space.
 * @return TKUI_OK on success, or an error code.
 */
tkui_status tkui_tree_view_reserve(tkui_widget *widget, int capacity);
/**
 * @brief Reads the text of the node; returns the number of wchar_t elements with a terminating NUL.
 * @param widget A non-null TKUI_TREE_VIEW owned by the current thread.
 * @param item_id A non-changeable host identifier; must belong to this tree.
 * @param[out] buffer A full-text area with a terminating NUL or NULL for requesting the
 *     required capacity; ownership remains with the caller.
 * @param capacity The buffer capacity of wchar_t elements, including the terminating NUL; if
 *     NULL, no buffer is used.
 * @return Required number of wchar_t elements, including the terminator, or 0 on error.
 * @note Leaves buffer unchanged if its capacity is insufficient.
 */
size_t tkui_tree_view_get_item_text(const tkui_widget *widget,
                                    int item_id,
                                    wchar_t *buffer,
                                    size_t capacity);
/**
 * @brief Copy the new node caption and update its image.
 * @param widget A non-null TKUI_TREE_VIEW owned by the current thread.
 * @param item_id A non-changeable host identifier; must belong to this tree.
 * @param text Non-null, NUL-terminated wchar_t text. The library copies the text.
 * @return TKUI_OK on success, or an error code.
 */
tkui_status tkui_tree_view_set_item_text(tkui_widget *widget, int item_id, const wchar_t *text);
/**
 * @brief Returns the stored pointer of the host data without transferring ownership.
 * @param widget A non-null TKUI_TREE_VIEW owned by the current thread.
 * @param item_id A non-changeable host identifier; must belong to this tree.
 * @return The borrowed data pointer of the host is either NULL without data or on error.
 */
void *tkui_tree_view_get_item_data(const tkui_widget *widget, int item_id);
/**
 * @brief Stores the host data pointer; the caller code is responsible for releasing it.
 * @param widget A non-null TKUI_TREE_VIEW owned by the current thread.
 * @param item_id A non-changeable host identifier; must belong to this tree.
 * @param data Optional item data. The library stores the pointer, and the caller retains
 *     ownership.
 * @return TKUI_OK on success, or an error code.
 */
tkui_status tkui_tree_view_set_item_data(tkui_widget *widget, int item_id, void *data);
/**
 * @brief Returns the parent identifier; root or error returns -1.
 * @param widget A non-null TKUI_TREE_VIEW owned by the current thread.
 * @param item_id A non-changeable host identifier; must belong to this tree.
 * @return The parent identifier; root node or error returns -1.
 */
int tkui_tree_view_get_parent(const tkui_widget *widget, int item_id);
/**
 * @brief Returns the first child; parent_item_id == -1 selects the root, no parent returns -1.
 * @param widget A non-null TKUI_TREE_VIEW owned by the current thread.
 * @param parent_item_id The identifier of the parent node; -1 indicates the invisible root of the
 *     tree.
 * @return First child; parent_item_id == -1 selects the root, absence returns -1.
 */
int tkui_tree_view_get_first_child(const tkui_widget *widget, int parent_item_id);
/**
 * @brief Returns the next node with the same parent or -1 if not.
 * @param widget A non-null TKUI_TREE_VIEW owned by the current thread.
 * @param item_id A non-changeable host identifier; must belong to this tree.
 * @return Next node with the same parent or -1 if not.
 */
int tkui_tree_view_get_next_sibling(const tkui_widget *widget, int item_id);

/**
 * @brief Returns the previous neighbor of the node without changing the tree.
 * @param widget The live tree of the current thread; NULL is not allowed, ownership is not
 *     transferred.
 * @param item_id A persistent ID of an existing host.
 * @return The ID of the previous neighbor; -1 if it is missing or last_status is incorrect.
 */
int tkui_tree_view_get_previous_sibling(const tkui_widget *widget, int item_id);

/**
 * @brief Reads the depth of a node regardless of its ancestors being discovered.
 * @param widget The live tree of the current thread; NULL is not allowed, ownership is not
 *     transferred.
 * @param item_id A persistent ID of an existing host.
 * @return Number of ancestors, from zero for root; -1 for last_status error.
 */
int tkui_tree_view_get_item_depth(const tkui_widget *widget, int item_id);

/**
 * @brief Counts the rows in the expanded hierarchy, including rows outside the scroll area.
 * @param widget The live tree of the current thread; NULL is not allowed, ownership is not
 *     transferred.
 * @return Number of rows visible in the structure; 0 for an empty tree or an error in last_status.
 */
int tkui_tree_view_get_visible_count(const tkui_widget *widget);

/**
 * @brief Returns the node in order in the expanded hierarchy, including rows outside the screen.
 * @param widget The live tree of the current thread; NULL is not allowed, ownership is not
 *     transferred.
 * @param index The string index of zero, less than get_visible_count; not a permanent ID.
 * @return Persistent host ID; -1 if index is incorrect or other error in last_status.
 */
int tkui_tree_view_get_visible_item(const tkui_widget *widget, int index);

/**
 * @brief Returns the position of a node in an unfolded hierarchy without unfolding ancestors.
 * @param widget The live tree of the current thread; NULL is not allowed, ownership is not
 *     transferred.
 * @param item_id A persistent ID of an existing host.
 * @return The string index from zero; -1 for hidden node or error in last_status.
 */
int tkui_tree_view_get_visible_index(const tkui_widget *widget, int item_id);

/**
 * @brief Finds a string and its part in the current image, including smooth scrolling.
 * @param widget The live tree of the current thread; NULL is not allowed, ownership is not
 *     transferred.
 * @param x The X coordinate in the client tree area, in physical pixels; can be negative.
 * @param y The Y coordinate in the client tree area, in physical pixels; can be negative.
 * @param part Optional output of the string range; NULL is accepted, ownership is not passed.
 * @return Row ID; -1 out of rows or if last_status is wrong; part then NONE.
 */
int tkui_tree_view_hit_test(const tkui_widget *widget, int x, int y, tkui_tree_hit_part *part);

/**
 * @brief Moves a branch without allocating memory, preserving the ID, data, tags, and node
 *     discovery.
 * @param widget The live tree of the current thread; NULL is not allowed, ownership is not
 *     transferred.
 * @param item_id The persistent ID of the portable branch.
 * @param parent_item_id New parent or -1 for root level; child item_id is forbidden.
 * @param before_item_id The neighbor of the destination or -1 for the end of the list; item_id
 *     itself means no change only to the previous parent. The node must belong to the new
 *     parent.
 * @return TKUI_OK on success; error code without model change on incorrect arguments or depth.
 *     Parents are not revealed. Hidden current node moves to the nearest visible parent. In
 *     MULTIPLE the selection of children is retained, parent markers are recounted. Changing
 *     the current node or markers creates TKUI_CHANGE, with a merge inside
 *     begin_update/end_update.
 */
tkui_status tkui_tree_view_move_item(tkui_widget *widget,
                                     int item_id,
                                     int parent_item_id,
                                     int before_item_id);
/**
 * @brief Finds an exact match of the text among the immediate children of parent_item_id.
 * @param widget A non-null TKUI_TREE_VIEW owned by the current thread.
 * @param parent_item_id The identifier of the parent node; -1 indicates the invisible root of the
 *     tree.
 * @param text A complete wchar_t string with a terminating NUL is required; NULL is not allowed.
 * @return The identifier of the first matched child is either -1 without a match or an error.
 */
int tkui_tree_view_find_text(const tkui_widget *widget, int parent_item_id, const wchar_t *text);
/**
 * @brief Returns the current navigation node; in single mode it is also selected.
 * @param widget A non-null TKUI_TREE_VIEW owned by the current thread.
 * @return The current navigation node identifier either -1 without the current node or in case of
 *     error.
 */
int tkui_tree_view_get_current_item(const tkui_widget *widget);
/**
 * @brief Changes the current node; -1 removes it. Closed ancestors are expanded with
 *     TKUI_EXPANDING.
 * @param widget A non-null TKUI_TREE_VIEW owned by the current thread.
 * @param item_id Fixed host identifier; -1 removes the current host.
 * @return TKUI_OK on success, or an error code.
 * @note In NONE and MULTIPLE modes, the current node does not change the selection.
 */
tkui_status tkui_tree_view_set_current_item(tkui_widget *widget, int item_id);
/**
 * @brief Returns the selection mode; on error returns SINGLE.
 * @param widget A non-null TKUI_TREE_VIEW owned by the current thread.
 * @return Selection mode; returns SINGLE on error.
 */
tkui_tree_view_selection_mode tkui_tree_view_get_selection_mode(const tkui_widget *widget);
/**
 * @brief Changes the selection mode and creates TKUI_CHANGE; the current navigation node is
 *     retained.
 * @param widget A non-null TKUI_TREE_VIEW owned by the current thread.
 * @param mode The permitted selection mode from tkui_tree_view_selection_mode.
 * @return TKUI_OK on success, or an error code.
 * @note When entering MULTIPLE, the current branch is selected; the previous multiple selection
 * is discarded. Independent check_state checks are retained in all modes.
 */
tkui_status tkui_tree_view_set_selection_mode(tkui_widget *widget,
                                              tkui_tree_view_selection_mode mode);
/**
 * @brief Checks the node selection; a partially selected branch is not considered selected.
 * @param widget A non-null TKUI_TREE_VIEW owned by the current thread.
 * @param item_id A non-changeable host identifier; must belong to this tree.
 * @return 1 for the selected node, otherwise 0; partial branch selection and error return 0.
 */
int tkui_tree_view_is_item_selected(const tkui_widget *widget, int item_id);
/**
 * @brief Changes the node selection; in MULTIPLE also changes the created descendants and ancestor
 *     markers.
 * @param widget A non-null TKUI_TREE_VIEW owned by the current thread.
 * @param item_id A non-changeable host identifier; must belong to this tree.
 * @param selected Zero deselects, non-zero selects.
 * @return TKUI_OK on success, or an error code.
 * @note In NONE returns TKUI_ERROR_ARGUMENT. Children added to the selected branch inherit the
 * selection. The selection is updated entirely to TKUI_CHANGE; value contains the current
 * navigation node.
 */
tkui_status tkui_tree_view_set_item_selected(tkui_widget *widget, int item_id, int selected);
/**
 * @brief Counts the selected nodes, including the nodes of the collapsed branches; NONE returns 0.
 * @param widget A non-null TKUI_TREE_VIEW owned by the current thread.
 * @return The number of selected nodes, including hidden ones, or 0 without selection or error.
 */
int tkui_tree_view_get_selected_count(const tkui_widget *widget);
/**
 * @brief Lists selected nodes in ascending order of identifiers; out of range returns -1.
 * @param widget A non-null TKUI_TREE_VIEW owned by the current thread.
 * @param index A sequence number in the sample from 0 to the number of selected nodes minus
 *     one; not a node identifier.
 * @return The identifier of the selected host by serial number or -1 in case of error.
 */
int tkui_tree_view_get_selected_item(const tkui_widget *widget, int index);
/**
 * @brief Selects all created nodes; available only in MULTIPLE.
 * @param widget A non-null TKUI_TREE_VIEW owned by the current thread.
 * @return TKUI_OK on success, or an error code.
 */
tkui_status tkui_tree_view_select_all(tkui_widget *widget);
/**
 * @brief Deselect; in MULTIPLE and NONE keeps the current navigation node.
 * @param widget A non-null TKUI_TREE_VIEW owned by the current thread.
 * @return TKUI_OK on success, or an error code.
 */
tkui_status tkui_tree_view_clear_selection(tkui_widget *widget);
/**
 * @brief Expand ancestors and scroll the node to the view area.
 * @param widget A non-null TKUI_TREE_VIEW owned by the current thread.
 * @param item_id A non-changeable host identifier; must belong to this tree.
 * @return TKUI_OK on success, or an error code.
 */
tkui_status tkui_tree_view_ensure_visible(tkui_widget *widget, int item_id);
/**
 * @brief Tests the branch unfolding; no node or error returns 0.
 * @param widget A non-null TKUI_TREE_VIEW owned by the current thread.
 * @param item_id A non-changeable host identifier; must belong to this tree.
 * @return 1 for open branch, otherwise 0; no node and error return 0.
 */
int tkui_tree_view_is_expanded(const tkui_widget *widget, int item_id);
/**
 * @brief Expand or collapse a branch; the TKUI_EXPANDING event allows you to unexpand.
 * @param widget A non-null TKUI_TREE_VIEW owned by the current thread.
 * @param item_id A non-changeable host identifier; must belong to this tree.
 * @param expanded Zero collapses the branch, non-zero requests unfolding.
 * @return TKUI_OK on success, or an error code.
 */
tkui_status tkui_tree_view_set_expanded(tkui_widget *widget, int item_id, int expanded);
/**
 * @brief Exhibits the original hosts; new hosts created by handlers are not included in the pass.
 * @param widget A non-null TKUI_TREE_VIEW owned by the current thread.
 * @return TKUI_OK on success, or an error code.
 */
tkui_status tkui_tree_view_expand_all(tkui_widget *widget);
/**
 * @brief Collapses all exposed branches of the tree.
 * @param widget A non-null TKUI_TREE_VIEW owned by the current thread.
 * @return TKUI_OK on success, or an error code.
 */
tkui_status tkui_tree_view_collapse_all(tkui_widget *widget);
/**
 * @brief Returns the presence of children or a set prompt to load when a branch is expanded.
 * @param widget A non-null TKUI_TREE_VIEW owned by the current thread.
 * @param item_id A non-changeable host identifier; must belong to this tree.
 * @return 1 if there are children or a deferred load prompt, otherwise 0; 0 if there is an error.
 */
int tkui_tree_view_can_expand(const tkui_widget *widget, int item_id);
/**
 * @brief Shows the unload for children not yet loaded; load is done in the handler
 * TKUI_EXPANDING.
 * @param widget A non-null TKUI_TREE_VIEW owned by the current thread.
 * @param item_id A non-changeable host identifier; must belong to this tree.
 * @param has_children_hint A non-zero value indicates that the child can be unfolded before
 *     loading; 0 disables the tooltip.
 * @return TKUI_OK on success, or an error code.
 */
tkui_status tkui_tree_view_set_children_hint(tkui_widget *widget,
                                             int item_id,
                                             int has_children_hint);
/**
 * @brief Returns the state of a node check; if it is not checked, it is considered unchecked.
 * @param widget A non-null TKUI_TREE_VIEW owned by the current thread.
 * @param item_id A non-changeable host identifier; must belong to this tree.
 * @return The status of the node check; if it is not checked, it is considered unchecked.
 */
tkui_tree_check_state tkui_tree_view_get_check_state(const tkui_widget *widget, int item_id);
/**
 * @brief Changes the checkmark of a node with TKUI_ITEM_CHECK; the checkmarks of its children are
 *     preserved.
 * @param widget A non-null TKUI_TREE_VIEW owned by the current thread.
 * @param item_id A non-changeable host identifier; must belong to this tree.
 * @param state The status of the checkmark from tkui_tree_check_state.
 * @return TKUI_OK on success, or an error code.
 */
tkui_status tkui_tree_view_set_check_state(tkui_widget *widget,
                                           int item_id,
                                           tkui_tree_check_state state);
/**
 * @brief Returns the configuration of independent checkboxes; MULTIPLE always shows checkboxes.
 * @param widget A non-null TKUI_TREE_VIEW owned by the current thread.
 * @return Indicates whether independent flags are explicitly enabled or 0 on error.
 */
int tkui_tree_view_get_checkboxes(const tkui_widget *widget);
/**
 * @brief Shows or hides independent check boxes for nodes, while keeping them checked.
 * @param widget A non-null TKUI_TREE_VIEW owned by the current thread.
 * @param enabled Zero disables the setting, non-zero enables.
 * @return TKUI_OK on success, or an error code.
 * @note MULTIPLE always shows checkboxes; check_state does not affect them.
 */
tkui_status tkui_tree_view_set_checkboxes(tkui_widget *widget, int enabled);
/**
 * @brief Returns the row height setting; 0 means the font and theme height.
 * @param widget A non-null TKUI_TREE_VIEW owned by the current thread.
 * @return Set the line height; 0 means the font and theme height.
 */
int tkui_tree_view_get_row_height(const tkui_widget *widget);
/**
 * @brief Row height in points: 0 selects the height by font and subject, allowed 0..256.
 * @param widget A non-null TKUI_TREE_VIEW owned by the current thread.
 * @param height The height of the line in points from 0 to 256; 0 selects the size by font and
 *     subject.
 * @return TKUI_OK on success, or an error code.
 */
tkui_status tkui_tree_view_set_row_height(tkui_widget *widget, int height);
/**
 * @brief Returns the nesting step at the conditional points; returns 0 on error.
 * @param widget A non-null TKUI_TREE_VIEW owned by the current thread.
 * @return The nesting step in the pointer; returns 0 on error.
 */
int tkui_tree_view_get_indentation(const tkui_widget *widget);
/**
 * @brief Nesting step in the point points, allowed 1..256; default 20.
 * @param widget A non-null TKUI_TREE_VIEW owned by the current thread.
 * @param indentation Increment of indentation by the indent level at points from 1 to 256.
 * @return TKUI_OK on success, or an error code.
 */
tkui_status tkui_tree_view_set_indentation(tkui_widget *widget, int indentation);
/**
 * @brief Stable sorts children of parent_item_id; recursive includes children, descending changes
 *     order.
 * @param widget A non-null TKUI_TREE_VIEW owned by the current thread.
 * @param parent_item_id The identifier of the parent node; -1 indicates the invisible root of the
 *     tree.
 * @param recursive A non-zero value also sorts all nested branches; 0 only immediate children.
 * @param descending A non-zero value sets decrease, 0 increase.
 * @return TKUI_OK on success, or an error code.
 */
tkui_status tkui_tree_view_sort(tkui_widget *widget,
                                int parent_item_id,
                                int recursive,
                                int descending);
/**
 * @brief Nested change groups suppress redrawing and merge selection events.
 * @param widget A non-null TKUI_TREE_VIEW owned by the current thread.
 * @return TKUI_OK on success, or an error code.
 * @note The last end_update creates TKUI_CHANGE when the current node, mode, or selection is
 * changed. The unfold and flag events are still passed immediately for loading when the data
 * branch is unfolded.
 */
tkui_status tkui_tree_view_begin_update(tkui_widget *widget);
/**
 * @brief Ends the change group; the last group updates the rows and the selection event.
 * @param widget A non-null TKUI_TREE_VIEW owned by the current thread.
 * @return TKUI_OK on success, or an error code.
 */
tkui_status tkui_tree_view_end_update(tkui_widget *widget);

/**
 * @brief Enables editing captions via F2 and begin_edit; initially disabled.
 * @param widget The live tree of the current thread; NULL is not allowed, ownership is not
 *     transferred.
 * @param editable A non-zero value allows entry; zero cancels the current edit with notification.
 * @return TKUI_OK either an argument, thread, or re-entry error from a commit event.
 */
tkui_status tkui_tree_view_set_editable(tkui_widget *widget, int editable);

/**
 * @brief Reads permission to edit host captions.
 * @param widget The live tree of the current thread; NULL is not allowed, ownership is not
 *     transferred.
 * @return 1 for allowed input, 0 for forbidden or last_status error.
 */
int tkui_tree_view_is_editable(const tkui_widget *widget);

/**
 * @brief Shows a single-line caption editor, expanding ancestors and scrolling to the node.
 * @param widget A live visible accessible tree with allowed input; NULL is not allowed.
 * @param item_id A persistent ID of an existing host; the caption is no longer than 32767 UTF-16
 *     units.
 * @return TKUI_OK or error; undoing TREE_EDIT_STARTING results in TKUI_ERROR_VALIDATION.
 * @note Single session is not allowed within begin_update/end_update. The host selection is not
 *     changed. The event contains an independent snapshot of text and value/index is the host
 *     ID. The initial text is selected. Double-clicking retains the previous
 *     activation/unactivation; F2 is used for input.
 */
tkui_status tkui_tree_view_begin_edit(tkui_widget *widget, int item_id);

/**
 * @brief Verifies and writes the caption, keeping the ID, data, selection and node markers.
 * @param widget Live tree of the current thread with active revision; NULL is not allowed.
 * @return TKUI_OK after writing, TKUI_ERROR_VALIDATION after veto or memory/argument error.
 * @note Changes to the editor text from the callback require a new commit. After writing comes
 *     TREE_EDIT_FINISHED.cancel=0, without TKUI_CHANGE. Enter and loss of focus triggers
 *     commit; failure when focus is lost does not capture focus. IME composition is not
 *     validated as a caption.
 */
tkui_status tkui_tree_view_commit_edit(tkui_widget *widget);

/**
 * @brief Cancels the entry without changing the model by sending TREE_EDIT_FINISHED.cancel=1.
 * @param widget The live tree of the current thread; NULL is not allowed, ownership is not
 *     transferred.
 * @return TKUI_OK, including no session, or argument, thread, or re-entry error.
 * @note Escape cancels input. Change of model/selection, start of package, scroll, hide,
 *     disconnect, and destroy cancel the session without events, excluding callbacks from
 *     partial operations.
 */
tkui_status tkui_tree_view_cancel_edit(tkui_widget *widget);

/**
 * @brief Reads the permanent ID of the editable node without changing the tree.
 * @param widget The live tree of the current thread; NULL is not allowed, ownership is not
 *     transferred.
 * @return Host ID; -1 without active editor or if last_status is incorrect.
 */
int tkui_tree_view_get_edit_item(const tkui_widget *widget);

/**
 * @brief Returns a child EditLine for setting restrictions, validation, and caption text.
 * @param widget The live tree of the current thread; NULL is not allowed, ownership is not
 *     transferred.
 * @return Borrowed EditLine in the tree's possession; NULL until first opened or on error.
 * @note The field is hidden between sessions and retains validation rules; do not delete or
 *     move it. Style, placement and visibility are controlled by the tree; text and
 *     highlighting are available via the API.
 */
tkui_widget *tkui_tree_view_get_edit_control(const tkui_widget *widget);
/**
 * @brief Creates a single-line system text field.
 * @param parent An existing window, placement, or tab content; NULL is not allowed. The window
 *     takes ownership of the new item.
 * @param text Starting text in wchar_t with a terminating NUL; NULL is not allowed.
 * @return Pointer to input field or NULL on error.
 */
tkui_widget *tkui_edit_line(tkui_widget *parent, const wchar_t *text);

/**
 * @brief Creates a multi-line source code editor with built-in C/C++ highlighting.
 * @param parent A borrowed UI thread container that takes ownership of a component.
 * @param text Valid wchar_t with a terminating NUL, copied; NULL is not allowed.
 * @return Borrowed editor or NULL; error is available via tkui_app_last_status.
 */
tkui_widget *tkui_code_editor(tkui_widget *parent, const wchar_t *text);
/**
 * @brief Creates a numeric array; NaN means an empty value.
 * @param parent Existing window, layout container or tab page. Must be non-null. The window
 *     owns the new widget.
 * @param value The initial finite number, or NaN for an empty array; infinities are not allowed.
 * @note By default step 1, big step 10, buttons hidden, expressions disabled. TKUI_CHANGE is
 * passed when the user confirms the change; the value is read through
 * tkui_number_box_get_value.
 * @return A new widget owned by the window tree, or NULL on error. Get the error using
 *     tkui_app_last_status.
 */
tkui_widget *tkui_number_box(tkui_widget *parent, double value);
/**
 * @brief Assigns a finite number or NaN in silence; the value to be tested is limited by a range.
 * @param widget A non-null TKUI_NUMBER_BOX owned by the current thread.
 * @param value A finite number or NaN to clean; in OVERWRITE mode is limited by range.
 * @return TKUI_OK on success, or an error code.
 */
tkui_status tkui_number_box_set_value(tkui_widget *widget, double value);
/**
 * @brief Returns a value; NaN means an empty field or an access error.
 * @param widget A non-null TKUI_NUMBER_BOX owned by the current thread.
 * @return A value; NaN means an empty field or an access error.
 */
double tkui_number_box_get_value(const tkui_widget *widget);
/**
 * @brief Silently clears the value to NaN and the field text.
 * @param widget A non-null TKUI_NUMBER_BOX owned by the current thread.
 * @return TKUI_OK on success, or an error code.
 */
tkui_status tkui_number_box_clear(tkui_widget *widget);
/**
 * @brief Specifies the end limits minimum <= maximum; all double is available by default.
 * @param widget A non-null TKUI_NUMBER_BOX owned by the current thread.
 * @param minimum Lower inclusive limit of the number range; end number, not greater than
 *     maximum.
 * @param maximum Upper inclusive limit of the number range; end number, not less than
 *     minimum.
 * @return TKUI_OK on success, or an error code.
 */
tkui_status tkui_number_box_set_range(tkui_widget *widget, double minimum, double maximum);
/**
 * @brief Returns the lower limit of the numeric input; 0 on error.
 * @param widget A non-null TKUI_NUMBER_BOX owned by the current thread.
 * @return Lower limit of numeric input; 0 for error.
 */
double tkui_number_box_get_minimum(const tkui_widget *widget);
/**
 * @brief Returns the upper limit of the numeric input; 0 on error.
 * @param widget A non-null TKUI_NUMBER_BOX owned by the current thread.
 * @return Upper limit of numeric input; 0 for error.
 */
double tkui_number_box_get_maximum(const tkui_widget *widget);
/**
 * @brief Designates the positive end pitch of the arrows and wheels.
 * @param widget A non-null TKUI_NUMBER_BOX owned by the current thread.
 * @param change Positive end increment in units of numerical value.
 * @return TKUI_OK on success, or an error code.
 */
tkui_status tkui_number_box_set_small_change(tkui_widget *widget, double change);
/**
 * @brief Returns the pitch of the arrows and wheels; 0 on error.
 * @param widget A non-null TKUI_NUMBER_BOX owned by the current thread.
 * @return Step of arrow and wheel; if error 0.
 */
double tkui_number_box_get_small_change(const tkui_widget *widget);
/**
 * @brief Assigns a positive end step PageUp and PageDown.
 * @param widget A non-null TKUI_NUMBER_BOX owned by the current thread.
 * @param change Positive end increment in units of numerical value.
 * @return TKUI_OK on success, or an error code.
 */
tkui_status tkui_number_box_set_large_change(tkui_widget *widget, double change);
/**
 * @brief Returns the PageUp and PageDown steps; on error 0.
 * @param widget A non-null TKUI_NUMBER_BOX owned by the current thread.
 * @return Step PageUp and PageDown; if error 0.
 */
double tkui_number_box_get_large_change(const tkui_widget *widget);
/**
 * @brief Allows +, -, *, /, ^, brackets and unary characters on confirmation.
 * @param widget A non-null TKUI_NUMBER_BOX owned by the current thread.
 * @param accepts A non-zero value allows arithmetic expressions; 0 only accepts a number.
 * @return TKUI_OK on success, or an error code.
 */
tkui_status tkui_number_box_set_accepts_expression(tkui_widget *widget, int accepts);
/**
 * @brief Returns the resolution of arithmetic expressions; 0 on error.
 * @param widget A non-null TKUI_NUMBER_BOX owned by the current thread.
 * @return Resolve arithmetic expressions; if error 0.
 */
int tkui_number_box_get_accepts_expression(const tkui_widget *widget);
/**
 * @brief OVERWRITE recovers the incorrect text and limits the number to a range.
 * @param widget A non-null TKUI_NUMBER_BOX owned by the current thread.
 * @param mode OVERWRITE corrects the incorrect text and restricts the number; DISABLED
 *     preserves the input without correction.
 * @return TKUI_OK on success, or an error code.
 */
tkui_status tkui_number_box_set_validation_mode(tkui_widget *widget,
                                                tkui_number_validation_mode mode);
/**
 * @brief Returns the validation mode; on OVERWRITE error.
 * @param widget A non-null TKUI_NUMBER_BOX owned by the current thread.
 * @return Verification mode; if OVERWRITE error.
 */
tkui_number_validation_mode tkui_number_box_get_validation_mode(const tkui_widget *widget);
/**
 * @brief Specifies how the number change buttons are displayed.
 * @param widget A non-null TKUI_NUMBER_BOX owned by the current thread.
 * @param placement HIDDEN hides buttons, INLINE shows them in a row, COMPACT displays them in a
 *     pop-up area.
 * @return TKUI_OK on success, or an error code.
 */
tkui_status tkui_number_box_set_spin_button_placement(tkui_widget *widget,
                                                      tkui_number_spin_button_placement placement);
/**
 * @brief Returns the display mode of the buttons; on error, HIDDEN.
 * @param widget A non-null TKUI_NUMBER_BOX owned by the current thread.
 * @return The way buttons are displayed; if not, HIDDEN.
 */
tkui_number_spin_button_placement tkui_number_box_get_spin_button_placement(
    const tkui_widget *widget);
/**
 * @brief Assigns a hint to an empty system field without changing the value.
 * @param widget A non-null TKUI_NUMBER_BOX owned by the current thread.
 * @param text Copyable hint of empty field in wchar_t with a terminating NUL; NULL is not allowed.
 * @return TKUI_OK on success, or an error code.
 */
tkui_status tkui_number_box_set_placeholder(tkui_widget *widget, const wchar_t *text);
/**
 * @brief Copy the hint of an empty number field.
 * @param widget A non-null TKUI_NUMBER_BOX owned by the current thread.
 * @param[out] buffer A full-text area with a terminating NUL or NULL for requesting the
 *     required capacity; ownership remains with the caller.
 * @param capacity The buffer capacity of wchar_t elements, including the terminating NUL; if
 *     NULL, no buffer is used.
 * @return Required number of wchar_t elements, including the terminator, or 0 on error.
 * @note Leaves buffer unchanged if its capacity is insufficient.
 */
size_t tkui_number_box_get_placeholder(const tkui_widget *widget, wchar_t *buffer, size_t capacity);
/**
 * @brief Allows read-only, retaining the program change of the number.
 * @param widget A non-null TKUI_NUMBER_BOX owned by the current thread.
 * @param read_only A non-zero value prohibits user modification; 0 allows.
 * @return TKUI_OK on success, or an error code.
 */
tkui_status tkui_number_box_set_read_only(tkui_widget *widget, int read_only);
/**
 * @brief Returns the read-only mode of the numeric field; 0 on error.
 * @param widget A non-null TKUI_NUMBER_BOX owned by the current thread.
 * @return Read-only mode of the number field; 0 on error.
 */
int tkui_number_box_get_read_only(const tkui_widget *widget);
/**
 * @brief Confirms text as Enter; TKUI_CHANGE occurs only when changing double.
 * @param widget A non-null TKUI_NUMBER_BOX owned by the current thread.
 * @return TKUI_OK on success, or an error code.
 */
tkui_status tkui_number_box_commit(tkui_widget *widget);
/**
 * @brief Assigns a hint to an empty field in wchar_t without changing its text and events.
 * @param widget A non-null TKUI_EDIT_LINE owned by the current thread.
 * @param text Copyable hint of empty field in wchar_t with a terminating NUL; NULL is not allowed.
 * @return TKUI_OK on success, or an error code.
 */
tkui_status tkui_edit_line_set_placeholder(tkui_widget *widget, const wchar_t *text);
/**
 * @brief Reads the hint in wchar_t; returns the number of wchar_t elements with zero or 0 on error.
 * @param widget A non-null TKUI_EDIT_LINE owned by the current thread.
 * @param[out] buffer A full-text area with a terminating NUL or NULL for requesting the
 *     required capacity; ownership remains with the caller.
 * @param capacity The buffer capacity of wchar_t elements, including the terminating NUL; if
 *     NULL, no buffer is used.
 * @note An empty pointer indicates the size; if space is short, the write area remains unchanged.
 * @return Required number of wchar_t elements, including the terminator, or 0 on error.
 * @note Leaves buffer unchanged if its capacity is insufficient.
 */
size_t tkui_edit_line_get_placeholder(const tkui_widget *widget, wchar_t *buffer, size_t capacity);
/**
 * @brief Allows read and copy only; programmatic modification of text is preserved.
 * @param widget A non-null TKUI_EDIT_LINE owned by the current thread.
 * @param read_only A non-zero value prohibits user modification; 0 allows.
 * @return TKUI_OK on success, or an error code.
 */
tkui_status tkui_edit_line_set_read_only(tkui_widget *widget, int read_only);
/**
 * @brief Returns 1 for a read-only field, otherwise 0, including NULL and other types.
 * @param widget A non-null TKUI_EDIT_LINE owned by the current thread.
 * @return 1 for read-only field, otherwise 0, including NULL and other types.
 */
int tkui_edit_line_get_read_only(const tkui_widget *widget);
/**
 * @brief Enables the text of the field to be hidden by password characters without changing the
 *     text itself.
 * @param widget A non-null TKUI_EDIT_LINE owned by the current thread.
 * @param password A non-zero value hides the password symbols; 0 displays the source text.
 * @return TKUI_OK on success, or an error code.
 */
tkui_status tkui_edit_line_set_password(tkui_widget *widget, int password);
/**
 * @brief Returns 1 for the password display field, otherwise 0.
 * @param widget A non-null TKUI_EDIT_LINE owned by the current thread.
 * @return 1 for the password field, otherwise 0.
 */
int tkui_edit_line_get_password(const tkui_widget *widget);
/**
 * @brief Limits the field length to a number of UTF-16 units from 0 to 32767; the default is 32767.
 * @param widget A non-null TKUI_EDIT_LINE owned by the current thread.
 * @param length The maximum number of UTF-16 units without a terminating NUL, from 0 to 32767.
 * @return TKUI_OK on success, or an error code.
 * @note Truncates the current text without TKUI_CHANGE and clears the truncation undo history.
 * The restriction applies to input and tkui_set_text; the surrogate pair is not separated when
 * truncated.
 */
tkui_status tkui_edit_line_set_max_length(tkui_widget *widget, int length);
/**
 * @brief Returns the length limit of the array; NULL and other types return 0.
 * @param widget A non-null TKUI_EDIT_LINE owned by the current thread.
 * @return The limit of the array length; NULL and other types return 0.
 */
int tkui_edit_line_get_max_length(const tkui_widget *widget);
/**
 * @brief Selects all text of the field without changing the text and TKUI_CHANGE.
 * @param widget A non-null TKUI_EDIT_LINE owned by the current thread.
 * @return TKUI_OK on success, or an error code.
 */
tkui_status tkui_edit_line_select_all(tkui_widget *widget);
/**
 * @brief Sets the range in UTF-16 units; zero length sets the cart.
 * @param widget A non-null TKUI_EDIT_LINE owned by the current thread.
 * @param start Non-negative start position in UTF-16 units from the beginning of the text.
 * @param length A non-negative number of UTF-16 units; 0 moves the cart without selecting.
 * @return TKUI_OK on success, or an error code.
 * @note start and length are non-negative; the range is limited to the length of the text.
 * Non-empty selections are expanded to the whole surrogate pairs; the cart inside the pair is
 * moved to the beginning of the pair. The text and TKUI_CHANGE are not changed.
 */
tkui_status tkui_edit_line_set_selection(tkui_widget *widget, int start, int length);
/**
 * @brief Reads the start and length of the selection in UTF-16; if start is zero, a carriage is
 *     read.
 * @param widget A non-null TKUI_EDIT_LINE owned by the current thread.
 * @param[out] start The address for the start position in UTF-16 units, or NULL if only length is
 *     needed.
 * @param[out] length The length address in UTF-16 or NULL if only the start is needed; at least
 *     one output is required.
 * @return TKUI_OK on success, or an error code.
 * @note One of the output pointers can be NULL; if an error occurs, the outputs are not changed.
 */
tkui_status tkui_edit_line_get_selection(const tkui_widget *widget, int *start, int *length);
/**
 * @brief Reads the selected text; returns the required number of wchar_t elements with a
 * terminating NUL or 0 on error.
 * @param widget A non-null TKUI_EDIT_LINE owned by the current thread.
 * @param[out] buffer A full-text area with a terminating NUL or NULL for requesting the
 *     required capacity; ownership remains with the caller.
 * @param capacity The buffer capacity of wchar_t elements, including the terminating NUL; if
 *     NULL, no buffer is used.
 * @note An empty pointer gives the size; if the write area is full, it does not change. If no
 * selection is made, it returns an empty string. Enable password mode, this is a program read
 * of the source text, like tkui_get_text.
 * @return Required number of wchar_t elements, including the terminator, or 0 on error.
 * @note Leaves buffer unchanged if its capacity is insufficient.
 */
size_t tkui_edit_line_get_selected_text(const tkui_widget *widget,
                                        wchar_t *buffer,
                                        size_t capacity);
/**
 * @brief Replaces the selection or inserts text at the cart with the ability to undo the change.
 * @param widget A non-null TKUI_EDIT_LINE owned by the current thread.
 * @param text Non-null, NUL-terminated wchar_t text. The library copies the text.
 * @return TKUI_OK on success, or an error code.
 * @note The edit command creates TKUI_CHANGE; respects max_length, read_only, and disabled
 * state. NULL text is not allowed. Empty text deletes the selection.
 */
tkui_status tkui_edit_line_replace_selection(tkui_widget *widget, const wchar_t *text);
/**
 * @brief Copy selection to Windows clipboard; available in read_only.
 * @param widget A non-null TKUI_EDIT_LINE owned by the current thread.
 * @return TKUI_OK on success, or an error code.
 * @note In password mode and without selection, the command does not change anything.
 */
tkui_status tkui_edit_line_copy(tkui_widget *widget);
/**
 * @brief Cuts the selection to the Windows clipboard with TKUI_CHANGE and the ability to undo the
 *     change.
 * @param widget A non-null TKUI_EDIT_LINE owned by the current thread.
 * @return TKUI_OK on success, or an error code.
 * @note In password, read_only and disabled mode, the command does not change anything.
 */
tkui_status tkui_edit_line_cut(tkui_widget *widget);
/**
 * @brief Inserts the first line from the Windows clipboard with TKUI_CHANGE and the ability to
 * undo the change.
 * @param widget A non-null TKUI_EDIT_LINE owned by the current thread.
 * @return TKUI_OK on success, or an error code.
 * @note Enforces max_length, UTF-16 integrity, read_only, and disabled state. No text in the
 * clipboard leaves the selection unchanged.
 */
tkui_status tkui_edit_line_paste(tkui_widget *widget);
/**
 * @brief Checks for a system undo operation; returns 0 on failure.
 * @param widget A non-null TKUI_EDIT_LINE owned by the current thread.
 * @return Non-zero if undo operation, otherwise 0; 0 if error.
 */
int tkui_edit_line_can_undo(const tkui_widget *widget);
/**
 * @brief Performs a system undo of a change with TKUI_CHANGE; without an operation does not change
 *     anything.
 * @param widget A non-null TKUI_EDIT_LINE owned by the current thread.
 * @return TKUI_OK on success, or an error code.
 * @note Respects read_only and disabled state. Standard EDIT stores one operation; repeated
 * undo can restore the undone change.
 */
tkui_status tkui_edit_line_undo(tkui_widget *widget);
/**
 * @brief Clears the system undo history without changing the text and TKUI_CHANGE.
 * @param widget A non-null TKUI_EDIT_LINE owned by the current thread.
 * @return TKUI_OK on success, or an error code.
 */
tkui_status tkui_edit_line_clear_undo(tkui_widget *widget);
/**
 * @brief Sets the mark of modified text without changing the text and TKUI_CHANGE.
 * @param widget A non-null TKUI_EDIT_LINE owned by the current thread.
 * @param modified A non-zero value marks the text as modified; 0 removes the mark.
 * @return TKUI_OK on success, or an error code.
 */
tkui_status tkui_edit_line_set_modified(tkui_widget *widget, int modified);
/**
 * @brief Reads the text change sign; returns 0 on error.
 * @param widget A non-null TKUI_EDIT_LINE owned by the current thread.
 * @note Input and edit commands set the attribute; tkui_set_text reset it.
 * @return Marks text change; returns 0 on error.
 */
int tkui_edit_line_get_modified(const tkui_widget *widget);
/**
 * @brief Creates a slider with an initial value from 0 to 100.
 * @param parent An existing window, placement, or tab content; NULL is not allowed. The window
 *     takes ownership of the new item.
 * @param value Initial value; Outside is replaced by the nearest boundary.
 * @return Slider pointer or NULL on error.
 */
tkui_widget *tkui_slider(tkui_widget *parent, int value);
/**
 * @brief Creates a five-star rating; -1 means no rating, otherwise 0 < value <= 5.
 * @param parent Existing window, layout container or tab page. Must be non-null. The window
 *     owns the new widget.
 * @param value Baseline: -1 without assessment or final number greater than 0 and not greater than
 *     5.
 * @note Fractional values fill part of the star. Input selects integer values. Clicking on the
 * current rating again clears it if clear_enabled is enabled. Arrow keys change the rating to
 * one; Home/End selects 1/maximum; Delete/Backspace clears. Space/Enter selects 1 if no rating
 * or clears the set rating. Only user input sends TKUI_CHANGE with an integer event.value,
 * including -1. The caption is set via tkui_set_text. TEXT changes the color of stars and
 * captions, BORDER is the outline.
 * @return A new widget owned by the window tree, or NULL on error. Get the error using
 *     tkui_app_last_status.
 */
tkui_widget *tkui_rating_control(tkui_widget *parent, double value);
/**
 * @brief Default value is -1 or the final value is greater than zero and not greater than
 *     max_rating.
 * @param widget TKUI_RATING_CONTROL star rating of the current thread; NULL is considered an error.
 * @param value -1 removes the rating; otherwise the final number is greater than 0 and not greater
 *     than the current max_rating.
 * @return TKUI_OK on success, or an error code.
 */
tkui_status tkui_rating_control_set_value(tkui_widget *widget, double value);
/**
 * @brief Reads the exact value of the evaluation; -1 means no evaluation or error.
 * @param widget TKUI_RATING_CONTROL star rating of the current thread; NULL is considered an error.
 * @return The exact value of the evaluation; -1 means no evaluation or error.
 */
double tkui_rating_control_get_value(const tkui_widget *widget);
/**
 * @brief Sets a number of stars from 1 to 100, silently limiting the rating and fill.
 * @param widget TKUI_RATING_CONTROL star rating of the current thread; NULL is considered an error.
 * @param maximum Number of stars from 1 to 100; the current rating and filler are limited to it.
 * @return TKUI_OK on success, or an error code.
 */
tkui_status tkui_rating_control_set_max_rating(tkui_widget *widget, int maximum);
/**
 * @brief Reads the number of stars; returns 0 on error.
 * @param widget TKUI_RATING_CONTROL star rating of the current thread; NULL is considered an error.
 * @return Number of stars; returns 0 on error.
 */
int tkui_rating_control_get_max_rating(const tkui_widget *widget);
/**
 * @brief Sets the average rating (-1 hides), visible only when you have no rating.
 * @param widget TKUI_RATING_CONTROL star rating of the current thread; NULL is considered an error.
 * @param value Average rating: -1 hides it, otherwise the final number is greater than 0 and not
 *     greater than max_rating.
 * @return TKUI_OK on success, or an error code.
 */
tkui_status tkui_rating_control_set_placeholder_value(tkui_widget *widget, double value);
/**
 * @brief Reads the average score; -1 means no value or error.
 * @param widget TKUI_RATING_CONTROL star rating of the current thread; NULL is considered an error.
 * @return Average score; -1 means no value or error.
 */
double tkui_rating_control_get_placeholder_value(const tkui_widget *widget);
/**
 * @brief Prevents user modification while maintaining software control.
 * @param widget TKUI_RATING_CONTROL star rating of the current thread; NULL is considered an error.
 * @param read_only A non-zero value prohibits user modification; 0 allows.
 * @return TKUI_OK on success, or an error code.
 */
tkui_status tkui_rating_control_set_read_only(tkui_widget *widget, int read_only);
/**
 * @brief Reads read-only mode; returns 0 on error.
 * @param widget TKUI_RATING_CONTROL star rating of the current thread; NULL is considered an error.
 * @return Read-only mode; returns 0 on error.
 */
int tkui_rating_control_get_read_only(const tkui_widget *widget);
/**
 * @brief Allow user-reset; enabled by default. Software -1 is always allowed.
 * @param widget TKUI_RATING_CONTROL star rating of the current thread; NULL is considered an error.
 * @param enabled Zero disables the setting, non-zero enables.
 * @return TKUI_OK on success, or an error code.
 */
tkui_status tkui_rating_control_set_clear_enabled(tkui_widget *widget, int enabled);
/**
 * @brief Reads the reset permission; returns 0 on error.
 * @param widget TKUI_RATING_CONTROL star rating of the current thread; NULL is considered an error.
 * @return Allows reset; returns 0 on failure.
 */
int tkui_rating_control_get_clear_enabled(const tkui_widget *widget);
/**
 * @brief Specifies the distance between stars from 0 to 100 DIP; default is 4 DIP.
 * @param widget TKUI_RATING_CONTROL star rating of the current thread; NULL is considered an error.
 * @param spacing The distance between the stars in the points from 0 to 100.
 * @return TKUI_OK on success, or an error code.
 */
tkui_status tkui_rating_control_set_spacing(tkui_widget *widget, int spacing);
/**
 * @brief Reads the distance between stars in DIP; returns 0 on error.
 * @param widget TKUI_RATING_CONTROL star rating of the current thread; NULL is considered an error.
 * @return The distance between stars in DIP; returns 0 on error.
 */
int tkui_rating_control_get_spacing(const tkui_widget *widget);
/**
 * @brief Creates a runtime with an initial value from 0 to 100.
 * @param parent An existing window, placement, or tab content; NULL is not allowed. The window
 *     takes ownership of the new item.
 * @param value Initial value; Outside is replaced by the nearest boundary.
 * @return A pointer to the runtime bar or NULL on error.
 */
tkui_widget *tkui_progress_bar(tkui_widget *parent, int value);
/**
 * @brief Changes the mode of the band without changing the range, value, and TKUI_CHANGE events.
 * @param widget TKUI_PROGRESS_BAR bar of current thread; NULL is not allowed, ownership does not
 *     change.
 * @param mode A numerical progress or expectation from tkui_progress_mode.
 * @note Motion stops when the window is hidden, disabled, collapsed, system animation is
 * disabled, and high contrast is enabled; then resumes from the saved phase.
 * @return TKUI_OK on success or argument, thread, or resource preparation error.
 */
tkui_status tkui_progress_bar_set_mode(tkui_widget *widget, tkui_progress_mode mode);
/**
 * @brief Reads the current runtime mode.
 * @param widget TKUI_PROGRESS_BAR bar of current thread; NULL is not allowed, ownership does not
 *     change.
 * @return Track mode; TKUI_PROGRESS_DETERMINATE when error, cause in tkui_app_last_status.
 */
tkui_progress_mode tkui_progress_bar_get_mode(const tkui_widget *widget);
/**
 * @brief Includes text inside the bar; by default, text is hidden.
 * @param widget TKUI_PROGRESS_BAR bar of current thread; NULL is not allowed, ownership does not
 *     change.
 * @param show_text Zero hides text; any non-zero value shows it.
 * @note Non-empty tkui_set_text sets the caption. Otherwise, the output is a rounded percentage
 * of the range, and in standby mode, a colon. Empty range is equal to 0%. Center alignment is
 * changed by default via tkui_set_text_align. Automatic height is font-sensitive.
 * @return TKUI_OK on success or error code of argument, thread, or relocation.
 */
tkui_status tkui_progress_bar_set_show_text(tkui_widget *widget, int show_text);
/**
 * @brief Reads the permission to draw a caption inside the lane.
 * @param widget TKUI_PROGRESS_BAR bar of current thread; NULL is not allowed, ownership does not
 *     change.
 * @return 1 if text is shown; 0 if text is hidden or an error occurred.
 */
int tkui_progress_bar_get_show_text(const tkui_widget *widget);
/**
 * @brief Creates a circular indicator with a specified value from 0 to 100.
 * @param parent Existing window, layout container or tab page. Must be non-null. The window
 *     owns the new widget.
 * @param value Initial value from 0 to 100; out of range is replaced by the nearest limit.
 * @note The initial diameter is 40 DIP; the size is changed via tkui_set_layout. The arc runs
 * clockwise from the top point; empty range is not filled. TKUI_STYLE_TEXT sets the arc color,
 * BACKGROUND is the surface, BORDER is the background ring. The text of the element is a
 * description and is not drawn inside the ring.
 * @return A new widget owned by the window tree, or NULL on error. Get the error using
 *     tkui_app_last_status.
 */
tkui_widget *tkui_progress_spinner(tkui_widget *parent, int value);

/** @brief Rendering modes for an individual chart series. */
typedef enum tkui_chart_series_type
{
    TKUI_CHART_LINE, /**< Connects neighboring values with straight segments and marks each sample. */
    TKUI_CHART_BAR, /**< Draws a standalone or stacked column segment in each category. */
    TKUI_CHART_AREA /**< Draws a line with markers and fills to zero between adjacent samples. */
} tkui_chart_series_type;

/** @brief Visual treatment of the active chart category. */
typedef enum tkui_chart_axis_highlight
{
    TKUI_CHART_HIGHLIGHT_LINE, /**< Draws a vertical line at the category center. This is the default. */
    TKUI_CHART_HIGHLIGHT_BAND, /**< Highlights the full category width behind the plot marks. */
    TKUI_CHART_HIGHLIGHT_NONE  /**< Hides the axis highlight while keeping category details. */
} tkui_chart_axis_highlight;

/** @brief A borrowed series descriptor used when replacing a chart's data. */
typedef struct tkui_chart_series
{
    tkui_chart_series_type type;
    const char *label;    /**< Optional single-line UTF-8 legend entry, at most 256 bytes. */
    const double *values; /**< One value per category, in axis units; NaN leaves a gap. */
    tkui_color color;     /**< Overrides the theme series color when use_color is nonzero. */
    int use_color;        /**< Nonzero selects the explicit color in normal enabled mode. */
} tkui_chart_series;

/**
 * @brief Creates a chart with automatic numeric scaling, initially empty.
 * @param parent Live container on the UI thread; required, owns the chart.
 * @param description UTF-8 accessible name, copied; use an empty string to omit it.
 * @return Borrowed widget, or NULL with the error recorded in the application.
 */
tkui_widget *tkui_chart_utf8(tkui_widget *parent, const char *description);

/**
 * @brief Replaces all series and category labels, keeping the previous chart on failure.
 * @param widget Live chart on the UI thread; required.
 * @param categories Optional array of category labels in display order. Each entry is either
 *     NULL or single-line UTF-8 of at most 256 bytes. A NULL array omits all category labels.
 * @param category_count Number of evenly spaced categories, from 1 to 1024, or 0 to clear.
 * @param series Borrowed array with one value per category in every series, or NULL to clear.
 * @param series_count Number of series, from 1 to 16, or 0 when category_count is 0.
 * @return OK, or an argument, text, allocation or platform error. The chart copies all inputs.
 */
tkui_status tkui_chart_set_data(tkui_widget *widget,
                                const char *const *categories,
                                size_t category_count,
                                const tkui_chart_series *series,
                                size_t series_count);

/**
 * @brief Replaces chart data with optional column stacks, keeping the previous chart on failure.
 * @param widget Live chart on the UI thread; required.
 * @param categories Optional borrowed labels as in tkui_chart_set_data.
 * @param category_count Number of evenly spaced categories from 1 to 1024, or 0 to clear.
 * @param series Borrowed descriptors with one value per category, or NULL to clear.
 * @param series_count Number of series from 1 to 16, or 0 to clear.
 * @param stack_ids Optional borrowed array of series_count IDs. Zero gives a column its own
 *     slot and is required for line and area series. Columns with the same nonzero ID share a slot,
 *     in the order of its first appearance. Positive and negative values accumulate separately
 *     in series order. NaN contributes nothing. Pass NULL when clearing.
 * @return OK, or an argument, text, allocation or platform error. A nonfinite stack total
 *     returns TKUI_ERROR_ARGUMENT. All inputs are copied or resolved before returning.
 */
tkui_status tkui_chart_set_data_with_stacks(tkui_widget *widget,
                                            const char *const *categories,
                                            size_t category_count,
                                            const tkui_chart_series *series,
                                            size_t series_count,
                                            const unsigned int *stack_ids);

/**
 * @brief Changes the axis highlight used for hovered, pinned and keyboard-selected categories.
 * @param widget Live chart on the UI thread; required.
 * @param highlight Display mode, retained across data changes.
 * @return OK, or an argument or platform error. The previous mode is kept on failure.
 */
tkui_status tkui_chart_set_axis_highlight(tkui_widget *widget, tkui_chart_axis_highlight highlight);

/**
 * @brief Pins category details without moving keyboard focus or the pointer.
 * @param widget Live chart on the UI thread; required.
 * @param index Zero-based category index, or -1 to unpin. Hover details can still appear after
 *     unpinning. Disabled or hidden charts can store a pin until they are shown and enabled.
 * @return OK, or an argument or platform error. The previous pin is kept on failure.
 * @note Successful data replacement clears the pin, just as it clears a pin made by clicking.
 */
tkui_status tkui_chart_set_pinned_category(tkui_widget *widget, int index);

/**
 * @brief Reads the category pinned by a click, keyboard navigation or application code.
 * @param widget Borrowed chart on the UI thread, possibly NULL.
 * @return Zero-based category index, or -1 if there is no pin or the widget is invalid.
 */
int tkui_chart_get_pinned_category(const tkui_widget *widget);

/** @brief A contiguous range of categories in chart data order. */
typedef struct tkui_chart_category_range
{
    size_t first; /**< Zero-based first category in the full data set. */
    size_t count; /**< Number of categories in the range. */
} tkui_chart_category_range;

/**
 * @brief Restricts the horizontal view without changing the data or numeric Y range.
 * @param widget Live chart on the UI thread; required.
 * @param first Zero-based first category. Pass zero with a count of zero to reset the view.
 * @param count Positive number of visible categories, or zero to show the full data set.
 * @return OK, or an argument or platform error. The previous range is kept on failure.
 * @note Pinned indices still refer to the full data set. Replacing the data resets the view.
 */
tkui_status tkui_chart_set_visible_categories(tkui_widget *widget, size_t first, size_t count);

/**
 * @brief Reads the resolved visible category range.
 * @param widget Borrowed chart on the UI thread, possibly NULL.
 * @return First index and visible count, both zero for an empty or invalid chart.
 */
tkui_chart_category_range tkui_chart_get_visible_categories(const tkui_widget *widget);

/** @brief A horizontal range to shade behind the chart data. */
typedef struct tkui_chart_reference_band
{
    double lower;     /**< Finite lower bound in numeric axis units. */
    double upper;     /**< Finite upper bound in axis units, strictly greater than lower. */
    tkui_color color; /**< RGB tint when use_color is nonzero. */
    int use_color;    /**< Nonzero to use the explicit tint in normal enabled mode. */
} tkui_chart_reference_band;

/**
 * @brief Replaces the reference bands without changing the automatic numeric range.
 * @param widget Live chart on the UI thread; required.
 * @param bands Borrowed array in paint order, copied. Pass NULL to clear all bands.
 * @param count Number of bands from 1 to 8, or 0 to clear.
 * @return OK, or an argument or platform error. The previous bands are kept on failure.
 * @note Bands persist across data changes and are clipped to the visible numeric domain.
 */
tkui_status tkui_chart_set_reference_bands(tkui_widget *widget,
                                           const tkui_chart_reference_band *bands,
                                           size_t count);

/**
 * @brief Sets a horizontal reference line without changing the automatic numeric range.
 * @param widget Live chart on the UI thread; required.
 * @param value Finite position in axis units, or NaN to clear the line. The line appears when
 *     the chart has data and the value is within the domain.
 * @param label Optional single-line UTF-8 annotation of up to 256 bytes, copied. Pass NULL
 *     when clearing. The annotation is omitted when it cannot fit inside the plot.
 * @return OK, or an argument, text, allocation or platform error. The previous line is kept
 *     on failure. The reference is retained across data changes.
 */
tkui_status tkui_chart_set_reference_line(tkui_widget *widget, double value, const char *label);
/**
 * @brief Creates a circular indicator in TKUI_PROGRESS_INDETERMINATE standby mode.
 * @param parent Existing window, layout container or tab page. Must be non-null. The window
 *     owns the new widget.
 * @return A new widget owned by the window tree, or NULL on error. Get the error using
 *     tkui_app_last_status.
 */
tkui_widget *tkui_spinner(tkui_widget *parent);
/**
 * @brief Changes mode without changing value and range, without TKUI_CHANGE events.
 * @param widget The TKUI_PROGRESS_SPINNER indicator of the current thread; NULL is considered an
 *     error.
 * @param mode A numerical progress or expectation from tkui_progress_mode.
 * @return TKUI_OK on success, or an error code.
 * @note The animation stops when the window is hidden, disabled, collapsed, system animation is
 * disabled, and high contrast is enabled; then resumes.
 */
tkui_status tkui_progress_spinner_set_mode(tkui_widget *widget, tkui_progress_mode mode);
/**
 * @brief Reads mode; on error returns TKUI_PROGRESS_DETERMINATE.
 * @param widget The TKUI_PROGRESS_SPINNER indicator of the current thread; NULL is considered an
 *     error.
 * @return Mode; returns TKUI_PROGRESS_DETERMINATE on failure.
 */
tkui_progress_mode tkui_progress_spinner_get_mode(const tkui_widget *widget);
/**
 * @brief Specifies the ring thickness in DIP from 0 to 16000; 0 selects 1/10 of the diameter.
 * @param widget The TKUI_PROGRESS_SPINNER indicator of the current thread; NULL is considered an
 *     error.
 * @param width The thickness of the ring at the points 0 to 16000; 0 calculates it from the
 *     diameter.
 * @return TKUI_OK on success, or an error code.
 * @note When drawing, the thickness is limited by size, keeping the empty center. The ring is
 * centered in the accessible area.
 */
tkui_status tkui_progress_spinner_set_stroke_width(tkui_widget *widget, int width);
/**
 * @brief Reads the specified thickness from the DIP; 0 means automatic thickness or error.
 * @param widget The TKUI_PROGRESS_SPINNER indicator of the current thread; NULL is considered an
 *     error.
 * @return The specified thickness in DIP; 0 means automatic thickness or error.
 */
int tkui_progress_spinner_get_stroke_width(const tkui_widget *widget);
/**
 * @brief Creates an empty element with weight 1 to allocate free space.
 * @param parent An existing window, placement, or tab content; NULL is not allowed. The window
 *     takes ownership of the new item.
 * @return Pointer to an empty element or NULL on error.
 */
tkui_widget *tkui_spacer(tkui_widget *parent);

/**
 * @brief Creates standard placement rules with automatic sizes.
 * @return Structure with width and height equal to TKUI_AUTO, and the remaining fields equal to
 *     zero.
 */
tkui_layout tkui_layout_default(void);
/**
 * @brief Copy the element placement rules and recalculate the entire window.
 * @param widget The item whose rules you want to change.
 * @param layout New rules with permissible sizes, indentations and weights.
 * @return TKUI_OK on success or reason for failure.
 */
tkui_status tkui_set_layout(tkui_widget *widget, const tkui_layout *layout);
/**
 * @brief Returns a copy of the item's placement rules.
 * @param widget Element; NULL means default rules.
 * @return The rules of the element or the result of tkui_layout_default for NULL.
 */
tkui_layout tkui_get_layout(const tkui_widget *widget);
/**
 * @brief Overrides the element's own layout and updates its image.
 * @param widget The item that you want to redesign.
 * @param style New layout; only the fields marked in override_mask are considered.
 * @return TKUI_OK on success or reason for failure.
 */
tkui_status tkui_set_style(tkui_widget *widget, const tkui_style *style);
/**
 * @brief Returns a copy of the custom layout; for NULL returns a null structure.
 * @param widget The element to be checked is either NULL; missing an element returns the value
 *     specified in the result description.
 * @return Saved style; for missing or deleted item, Reset style.
 */
tkui_style tkui_get_style(const tkui_widget *widget);
/**
 * @brief Returns the type of the element either TKUI_KIND_INVALID when NULL or inactive window.
 * @param widget The element to be checked is either NULL; missing an element returns the value
 *     specified in the result description.
 * @return Widget kind, or TKUI_KIND_INVALID for a missing or deleted widget.
 */
tkui_widget_kind tkui_get_kind(const tkui_widget *widget);
/**
 * @brief Returns the non-changeable identifier of the active component.
 * @param widget The element to be checked is either NULL; missing an element returns the value
 *     specified in the result description.
 * @return The identifier or TKUI_WIDGET_ID_NONE if NULL, closed component or foreign thread.
 * @note Saves TKUI_OK on success; TKUI_ERROR_ARGUMENT for closed component, TKUI_ERROR_THREAD
 * for foreign thread. The pointer must remain valid.
 */
tkui_widget_id tkui_get_id(const tkui_widget *widget);
/**
 * @brief Finds the active component by its ID among all the applications and their children.
 * @param app The application that owns the identifier.
 * @param id A non-zero identifier for the component.
 * @return Component either NULL if missing or error.
 * @note A non-zero identifier not found stores TKUI_OK; a zero identifier stores
 * TKUI_ERROR_ARGUMENT. Closed windows and destroyed components are not included in the search.
 * The call is allowed only in the application thread. The returned pointer is borrowed from the
 * window tree.
 */
tkui_widget *tkui_app_find_widget(tkui_app *app, tkui_widget_id id);
/**
 * @brief Finds the active component in root and its descendants, including root itself.
 * @param root An active component that limits the search scope; a window is allowed.
 * @param id A non-zero identifier for the component.
 * @return Component either NULL if missing or error.
 * @note No non-zero identifier found, TKUI_OK is saved; null identifier or closed
 * root —
 * TKUI_ERROR_ARGUMENT. Call allowed only in the application thread. The search excludes parent,
 * neighboring branches and individual dialogs belonging to the window.
 */
tkui_widget *tkui_find_widget(tkui_widget *root, tkui_widget_id id);
/**
 * @brief Copy new element text and update window size.
 * @param widget The item whose text you want to change.
 * @param text Text in wchar_t with a terminating NUL; NULL is not allowed.
 * @return TKUI_OK on success or reason for failure.
 * @note For a drop-down list, selects the first item with exactly the same text and creates
 * TKUI_CHANGE when changing the selection; if no match is found, returns TKUI_ERROR_ARGUMENT.
 * For an editable list, compares case-insensitively; keeps its string with an index of -1. For
 * the remaining items, no TKUI_CHANGE event is created.
 */
tkui_status tkui_set_text(tkui_widget *widget, const wchar_t *text);
/**
 * @brief Copy the current text to wchar_t or specify the required memory.
 * @param widget An item; for the input field, the current text of the system window is read.
 *     For a normal list, the text of the current item or an empty string with index -1 is read.
 *     For an editable list, the current string of the system field is read, including its own
 *     string.
 * @param buffer The area to write to; NULL only gives the size.
 * @param capacity The area capacity in wchar_t elements; zero only gives the size.
 * @return The number of wchar_t elements required with a terminating NUL or 0 in case of error.
 * @note If there is not enough space, the contents of the area remain unchanged.
 */
size_t tkui_get_text(const tkui_widget *widget, wchar_t *buffer, size_t capacity);

/**
 * @brief Saves or clears the field's general validation message.
 * @param widget The active component of the current thread; NULL is not allowed.
 * @param message The copied string wchar_t; NULL and an empty string resolve the error.
 * @return TKUI_OK on success or argument, thread, or memory error; fail preserves.
 * @note The message is kept until explicit clearing, including subsequent checks and changes to
 * the text. A non-empty message rejects tkui_validate even when event.cancel == 0. Clearing
 * also cancels the previous reject with cancel. The built-in reject is removed by the next
 * successful check or resetting of the rules. Change and check events are not created.
 */
tkui_status tkui_set_validation_error(tkui_widget *widget, const wchar_t *message);

/** @brief Built-in non-empty text checking without changing the source string. */
typedef enum tkui_text_validation_kind
{
    TKUI_TEXT_VALIDATION_TEXT,   /**< Only binding, Unicode correctness and length. */
    TKUI_TEXT_VALIDATION_INTEGER /**< A strict decimal integer signed int32, without spaces. */
} tkui_text_validation_kind;

/**
 * @brief Copyable EditLine rules and editable ComboBox; no pointers inside.
 * @note Initialize via tkui_text_validation_rules_init. Length is counted in Unicode scalar
 * values: the surrogate pair is counted once, the combination character separately. Empty
 * optional input skips length and number checks. Spaces are not removed.
 */
typedef struct tkui_text_validation_rules
{
    int required;                   /**< A non-zero value prohibits an empty string. */
    size_t minimum_length;          /**< Minimum length of non-empty string, 0 without limit. */
    size_t maximum_length;          /**< Maximum length, 0 without limitation. */
    tkui_text_validation_kind kind; /**< The type of non-empty text check. */
    int32_t integer_minimum;        /**< Inclusive lower limit for INTEGER. */
    int32_t integer_maximum;        /**< Inclusive upper limit for INTEGER. */
} tkui_text_validation_rules;

/** @brief The reason for the last failure of the built-in rules; the manual message is counted separately. */
typedef enum tkui_text_validation_error
{
    TKUI_TEXT_VALIDATION_ERROR_NONE,      /**< The built-in rules did not reject the input. */
    TKUI_TEXT_VALIDATION_ERROR_REQUIRED,  /**< Required string is empty. */
    TKUI_TEXT_VALIDATION_ERROR_UTF16,     /**< There is an odd surrogate in the row. */
    TKUI_TEXT_VALIDATION_ERROR_TOO_SHORT, /**< A non-empty string is shorter than the lower limit. */
    TKUI_TEXT_VALIDATION_ERROR_TOO_LONG,  /**< The string is longer than the upper limit. */
    TKUI_TEXT_VALIDATION_ERROR_INTEGER,   /**< The format is different from [+-]?[0-9]+. */
    TKUI_TEXT_VALIDATION_ERROR_INTEGER_RANGE, /**< The number does not fit in int32 or the specified range. */
    TKUI_TEXT_VALIDATION_ERROR_UTF8           /**< The string has an invalid UTF-8 sequence. */
} tkui_text_validation_error;

/**
 * @brief Fills rules without limits with the full range of signed int32.
 * @param rules The caller code configuration receiver; NULL is allowed and does not change
 *     anything.
 * @return No value returned; no memory allocated.
 */
void tkui_text_validation_rules_init(tkui_text_validation_rules *rules);

/**
 * @brief Copy the built-in rules, keeping the manual message and the user handler.
 * @param widget Borrowed EditLine, NumberBox or ComboBox from current thread; NULL is not allowed.
 * @param rules Copiable settings; NULL removes rules. Non-zero maximum_length must be at least
 *     minimum_length, for INTEGER integer_minimum <= integer_maximum is required.
 * @return TKUI_OK or argument/stream error; if failed, the previous rules are retained.
 * @note The setting does not run the validation and only clears the previous built-in failure.
 * Changes within TKUI_VALIDATING are applied to the next call. In normal ComboBox mode, the
 * rules are saved and not verified until you return to editable mode.
 */
tkui_status tkui_set_text_validation_rules(tkui_widget *widget,
                                           const tkui_text_validation_rules *rules);

/**
 * @brief Copy saved rules or settings without restrictions if they are not.
 * @param widget Borrowed EditLine, NumberBox or ComboBox from current thread; NULL is not allowed.
 * @param rules Copy receiver; NULL is not allowed, does not change on error.
 * @return TKUI_OK or argument/stream error.
 */
tkui_status tkui_get_text_validation_rules(const tkui_widget *widget,
                                           tkui_text_validation_rules *rules);

/**
 * @brief Reads the reason for the last built-in failure without re-checking.
 * @param widget Borrowed EditLine, NumberBox or ComboBox from current thread; NULL is not allowed.
 * @return The reason for failure is either NONE without failure or argument/stream error.
 */
tkui_text_validation_error tkui_get_text_validation_error(const tkui_widget *widget);

/**
 * @brief Reads a manual message or a built-in refusal message according to the tkui_get_text rules.
 * @param widget The active component of the current thread; NULL is not allowed.
 * @param buffer Caller code buffer; NULL only allows to find the required capacity.
 * @param capacity Capacity in wchar_t elements with a terminating NUL; the insufficient buffer is
 *     not changed.
 * @return The required capacity with zero, 1 without message or 0 if argument or thread fails.
 */
size_t tkui_get_validation_error(const tkui_widget *widget, wchar_t *buffer, size_t capacity);

/**
 * @brief Checks for manual error, last built-in failure, or cancellation.
 * @param widget The active component of the current thread; NULL is not allowed.
 * @return 1 if validation fails, otherwise 0; an invalid argument or thread saves the error code.
 */
int tkui_has_validation_error(const tkui_widget *widget);

/**
 * @brief Synchronously checks built-in rules and TKUI_VALIDATING without changing focus.
 * @param widget Any active component of the current thread; NULL is not allowed.
 * @return TKUI_OK on success, TKUI_ERROR_VALIDATION on built-in failure, cancel or message;
 *     argument, thread or memory error if validation is not possible.
 * @note The text snapshot is only live during the handler. A cancell-only refusal is
 * recalculated on the next call, and the saved message must be cleared explicitly. Repeating
 * the same component from its handler is prohibited. Destroying a component by the handler
 * returns TKUI_ERROR_ARGUMENT; you cannot remove the application from the handler. Built-in
 * rules and events use a single text snapshot and rules at the start of the call. The handler
 * is also called on a built-in refusal and cannot be removed by changing cancel. If the
 * snapshot memory is out before the handler is called, the previous result is retained.
 */
tkui_status tkui_validate(tkui_widget *widget);

/**
 * @brief Checks the available and visible fields of the subtree in order of placement, including
 *     the root-field.
 * @param root The active field, container, or window of the current thread; NULL is not allowed.
 * @param first_invalid Location for the borrowed pointer to the first error field; NULL is
 *     allowed. NULL is written before checking; the field destroyed by the handlers is also
 *     returned as NULL.
 * @return TKUI_OK if successful, TKUI_ERROR_VALIDATION if at least one field is wrong or the
 *     validation is not possible.
 * @note The following are checked: EditLine, NumberBox, ComboBox, CheckBox, RadioButton,
 * ToggleButton, ToggleSplitButton, ToggleSwitch, Slider, Rating, Calendar, Date/Time fields,
 * ListBox, ListView, and TreeView. Hidden tabs and children of hidden or disabled containers
 * are skipped. Fields are locked before sending events: new fields are checked on the next
 * call; destroyed, hidden, and disabled by handlers are skipped. The focus does not change.
 * Repeated checks of the same subtree from its handler are prohibited. Root destruction returns
 * TKUI_ERROR_ARGUMENT; the application cannot be removed from the handler.
 */
tkui_status tkui_validate_form(tkui_widget *root, tkui_widget **first_invalid);
/**
 * @brief Specifies the popup tooltip that appears when the pointer is held over an item.
 * @param widget Any active interface element, including a placement area or window.
 * @param text Copy text in wchar_t; NULL or empty string removes the hint.
 * @return TKUI_OK on success or reason for failure; on failure, the previous hint is retained.
 * @note The text of the element, the placement and TKUI_CHANGE are not changed.
 */
tkui_status tkui_set_tooltip(tkui_widget *widget, const wchar_t *text);
/**
 * @brief Reads the wchar_t tooltip or informs the required memory.
 * @param widget The active interface element.
 * @param buffer The area to write to; NULL only gives the size.
 * @param capacity The area capacity in wchar_t elements; zero only gives the size.
 * @return The number of wchar_t elements with a terminating NUL, 1 for no hint or 0 for error.
 * @note If there is not enough space, the contents of the area remain unchanged.
 */
size_t tkui_get_tooltip(const tkui_widget *widget, wchar_t *buffer, size_t capacity);
/**
 * @brief Changes the horizontal alignment of the text without changing the size of the element.
 * @param widget A heading, rounded label, button, checkbox, radio button, input box or dropdown
 *     list, ListView, ListBox, TreeView, calendar, RatingControl, ToggleSwitch, NumberBox, tab,
 *     MenuFlyout, MenuBar, BreadcrumbBar, or ProgressBar.
 * @param align Align to the left, center or right edge.
 * @return TKUI_OK on success or reason for failure; other types give TKUI_ERROR_ARGUMENT.
 * @note For labels, each line is aligned to take into account the break and internal
 * indentation. For flags and radio buttons, the label is aligned in the area to the right of
 * the check mark. For calendars, the month header is aligned; date cells are centered. For
 * menus, the labels of all levels are aligned in the common text column. Marks and check marks
 * remain in their position, keystroke labels remain centered. For navigation paths, each label
 * is aligned; the ellipse button remains centered. The TKUI_CHANGE event is not created.
 */
tkui_status tkui_set_text_align(tkui_widget *widget, tkui_text_align align);
/**
 * @brief Reads the horizontal alignment of the element's text.
 * @param widget Element; NULL means left edge alignment.
 * @return Current alignment; buttons, tags, calendar, and bars use TKUI_TEXT_CENTER, other
 * elements use TKUI_TEXT_LEFT.
 */
tkui_text_align tkui_get_text_align(const tkui_widget *widget);
/**
 * @brief Specifies the behavior when the current list row or tree node is deleted.
 * @param widget ListView, ListBox or TreeView of the current UI thread; NULL is not allowed,
 *     ownership remains with the window.
 * @param mode DEFAULT preserves the previous behavior of the component, CLEAR discards the
 *     current element, NEXT selects the next element or the previous one if there is no next
 *     one. In an empty component, the current element is discarded in all modes.
 * @return TKUI_OK for success, TKUI_ERROR_ARGUMENT for another type, mode or invalid component
 *     or entry from the callback list, TKUI_ERROR_THREAD from another thread.
 * @note The setting itself does not change the selection and does not create TKUI_CHANGE. By
 * default, lists drop the current row, the tree moves to the parent or neighbor. NEXT uses the
 * current order of the list, in the tree the next visible node after the entire deleted branch
 * or the previous visible node before it. In the external ListView model, when refresh_data,
 * the missing current ID is replaced by the string at the previous position or the last
 * remaining row. The remaining multiple-choice checks are preserved; deleting a non-current
 * item does not move the current item. If the deleted row or branch did not contain checks, in
 * multiple mode NEXT only moves the keyboard position. Clearing the component always drops the
 * selection. ComboBox and tabs do not support this property.
 */
tkui_status tkui_set_selection_after_remove(tkui_widget *widget, tkui_selection_after_remove mode);
/**
 * @brief Returns the configuration of the behavior after the current item is deleted.
 * @param widget ListView, ListBox or TreeView of the current UI thread; NULL is not allowed,
 *     pointer is borrowed at call time.
 * @return Saved mode, initially DEFAULT; DEFAULT on error, cause available through the
 *     last_status of the application if widget is not NULL.
 */
tkui_selection_after_remove tkui_get_selection_after_remove(const tkui_widget *widget);
/**
 * @brief Allows or denies interaction with the element and its children.
 * @param widget The item that you want to change availability for.
 * @param enabled Zero prohibits interaction; any other value allows.
 * @note The parental element's prohibition also applies to all its descendants.
 * @return No return value.
 */
void tkui_set_enabled(tkui_widget *widget, int enabled);
/**
 * @brief Checks the accessibility of the element with regard to its parents; NULL returns 0.
 * @param widget The element to be checked is either NULL; missing an element returns the value
 *     specified in the result description.
 * @return 1 if the element and all parents are available, otherwise 0; NULL returns 0.
 */
int tkui_get_enabled(const tkui_widget *widget);
/**
 * @brief Shows or hides an item.
 * @param widget The item whose visibility you want to change.
 * @param visible Zero hides the element; any other value shows.
 * @note The child item is recalculated for the entire window. Hidden child items do not take up
 * space when positioned.
 * @return No return value.
 */
void tkui_set_visible(tkui_widget *widget, int visible);
/**
 * @brief Checks the actual visibility of the window and its parents; NULL returns 0.
 * @param widget The element to be checked is either NULL; missing an element returns the value
 *     specified in the result description.
 * @return 1 if the element and all parents are actually visible, otherwise 0; NULL returns 0.
 */
int tkui_get_visible(const tkui_widget *widget);
/**
 * @brief Changes the checkbox, radio button or switch check without TKUI_CHANGE.
 * @param widget A checkbox, radio button, ToggleButton, ToggleSplitButton, or ToggleSwitch.
 * @param checked Zero unchecks; any other value sets.
 * @note Selecting a radio button unchecks the other radio buttons in its group. Group 0 is used
 * for the immediate parent; positive identifiers are used within a single window regardless of
 * nesting. Partial checks are replaced by binary states: zero sets UNCHECKED, non-zero sets
 * CHECKED. Zero leaves the group unchecked.
 * @return No return value.
 */
void tkui_set_checked(tkui_widget *widget, int checked);
/**
 * @brief Reads the check mark of a flag, radio button, or switch.
 * @param widget A checkbox, radio button, ToggleButton, ToggleSplitButton, or ToggleSwitch.
 * @return 1 if marked, otherwise 0; for INDETERMINATE also 0.
 */
int tkui_get_checked(const tkui_widget *widget);
/**
 * @brief Changes the value of a slider, bar, or circle indicator without the TKUI_CHANGE event.
 * @param widget A numeric element; elements of other types are ignored.
 * @param value A value; out of the current range is replaced by the nearest limit.
 * @return No return value.
 */
void tkui_set_value(tkui_widget *widget, int value);
/**
 * @brief Reads the value of a slider, bar, or circle indicator.
 * @param widget The element whose value you want to find.
 * @return A value within the specified range; 0 for NULL and other types of elements.
 */
int tkui_get_value(const tkui_widget *widget);
/**
 * @brief Specifies the range of the slider, bar or circle indicator; initial range 0..100.
 * @param widget The interface element of the current thread; NULL is considered an error.
 * @param minimum Lower inclusive limit of the numerical range; minimum shall not exceed
 *     maximum.
 * @param maximum Upper inclusive limit of the numerical range; minimum shall not exceed
 *     maximum.
 * @return TKUI_OK on success, or an error code.
 * @note minimum <= maximum; otherwise TKUI_ERROR_ARGUMENT and the previous state is retained.
 * The current value is limited by the new limits without TKUI_CHANGE. Equal limits are allowed
 * and do not include standby.
 */
tkui_status tkui_set_range(tkui_widget *widget, int minimum, int maximum);
/**
 * @brief Returns the lower limit of a range; 0 for NULL and other types.
 * @param widget The interface element of the current thread; NULL is considered an error.
 * @return The lower limit of the range; 0 for NULL and other types.
 */
int tkui_get_minimum(const tkui_widget *widget);
/**
 * @brief Returns the upper limit of a range; 0 for NULL and other types.
 * @param widget The interface element of the current thread; NULL is considered an error.
 * @return The upper limit of the range; 0 for NULL and other types.
 */
int tkui_get_maximum(const tkui_widget *widget);
/**
 * @brief Sets the positive steps of the arrows and PageUp/PageDown; defaults are 1 and 10.
 * @param widget The TKUI_SLIDER of the current thread; NULL is considered an error.
 * @param single_step The positive step of the arrow keys in units of the slider value.
 * @param page_step The positive PageUp/PageDown step in units of the slider value.
 * @return TKUI_OK on success, or an error code.
 */
tkui_status tkui_slider_set_steps(tkui_widget *widget, int single_step, int page_step);
/**
 * @brief Returns the slider arrow step; 0 for NULL and other types.
 * @param widget The TKUI_SLIDER of the current thread; NULL is considered an error.
 * @return The slider arrow step; for NULL and other types, 0.
 */
int tkui_slider_get_single_step(const tkui_widget *widget);
/**
 * @brief Returns the PageUp/PageDown step; for NULL and other types, 0.
 * @param widget The TKUI_SLIDER of the current thread; NULL is considered an error.
 * @return PageUp/PageDown step; for NULL and other types - 0.
 */
int tkui_slider_get_page_step(const tkui_widget *widget);
/**
 * @brief Specifies whether to transfer values when dragging; enabled by default.
 * @param widget The current thread slider; NULL and other types are not allowed.
 * @param enabled Zero defers TKUI_CHANGE and value until release, non-zero enables tracking.
 * @note Changing the silent mode reset the previous position to the accepted value. The
 * keyboard accepts the value immediately. Canceling the capture rejects the not accepted
 * position.
 * @return TKUI_OK on success or error code; value and events are not programmatically changed.
 */
tkui_status tkui_slider_set_tracking(tkui_widget *widget, int enabled);
/**
 * @brief Reads the value transfer mode during drag.
 * @param widget The current thread slider; NULL and other types are not allowed.
 * @return 1 when tracking is enabled; 0 when it is disabled or error.
 */
int tkui_slider_get_tracking(const tkui_widget *widget);
/**
 * @brief Turns the scale, fill, indentation and direction of the arrows/PageUp/PageDown.
 * @param widget The current thread slider; NULL and other types are not allowed.
 * @param reversed A non-zero value moves the minimum to the right or up; the default is 0.
 * @note Home/End always selects a numeric minimum/maximum. The value is retained without events.
 * @return TKUI_OK on success, or an error code.
 */
tkui_status tkui_slider_set_reversed(tkui_widget *widget, int reversed);
/**
 * @brief Reads the reversed direction of the scale.
 * @param widget The current thread slider; NULL and other types are not allowed.
 * @return 1 for reversed direction; 0 for normal direction or error.
 */
int tkui_slider_get_reversed(const tkui_widget *widget);
/**
 * @brief Returns the position of the runner, including the drag not yet accepted.
 * @param widget The current thread slider; NULL and other types are not allowed.
 * @return Position in the current range; out of range is tkui_get_value(), 0 on error.
 */
int tkui_slider_get_position(const tkui_widget *widget);
/**
 * @brief Tests active mouse drag.
 * @param widget The current thread slider; NULL and other types are not allowed.
 * @return 1 between DRAG_STARTED and capture end; otherwise 0, including error.
 */
int tkui_slider_get_dragging(const tkui_widget *widget);
/**
 * @brief Changes the orientation; default is horizontal, maximum vertical scale at the top.
 * @param widget The TKUI_SLIDER of the current thread; NULL is considered an error.
 * @param orientation HORIZONTAL or VERTICAL; the vertical scale increases from bottom to top.
 * @return TKUI_OK on success, or an error code.
 */
tkui_status tkui_slider_set_orientation(tkui_widget *widget, tkui_orientation orientation);
/**
 * @brief Returns the orientation; for NULL and other types, TKUI_HORIZONTAL.
 * @param widget The TKUI_SLIDER of the current thread; NULL is considered an error.
 * @return The orientation; for NULL and other types, TKUI_HORIZONTAL.
 */
tkui_orientation tkui_slider_get_orientation(const tkui_widget *widget);
/**
 * @brief Changes the sides of the hatches and captions; by default, the hatches are hidden.
 * @param widget The TKUI_SLIDER of the current thread; NULL is considered an error.
 * @param placement Sides of the ticks from tkui_slider_tick_placement; NONE hides the ticks.
 * @return TKUI_OK on success, or an error code.
 */
tkui_status tkui_slider_set_tick_placement(tkui_widget *widget,
                                           tkui_slider_tick_placement placement);
/**
 * @brief Returns the sides of the ticks; for NULL and other types, TKUI_SLIDER_TICKS_NONE.
 * @param widget The TKUI_SLIDER of the current thread; NULL is considered an error.
 * @return Sides of the ticks; for NULL and other types, TKUI_SLIDER_TICKS_NONE.
 */
tkui_slider_tick_placement tkui_slider_get_tick_placement(const tkui_widget *widget);
/**
 * @brief Sets the interval of regular snippets from minimum; 0 disables them, default is 10.
 * @param widget The TKUI_SLIDER of the current thread; NULL is considered an error.
 * @param interval The non-negative interval of interpolation in units of the value of the
 *     minimum; 0 disables normal interpolation.
 * @return TKUI_OK on success, or an error code.
 */
tkui_status tkui_slider_set_tick_interval(tkui_widget *widget, int interval);
/**
 * @brief Returns the interval of hits; 0 for NULL and other types.
 * @param widget The TKUI_SLIDER of the current thread; NULL is considered an error.
 * @return The interval of intercepts; for NULL and other types, 0.
 */
int tkui_slider_get_tick_interval(const tkui_widget *widget);
/**
 * @brief Copy its own marks and captions, replacing the normal ones; NULL and count=0 clear the
 *     list.
 * @param widget The TKUI_SLIDER of the current thread; NULL is considered an error.
 * @param ticks Strict ascending hits and copied captions; NULL is allowed only with count == 0.
 * @param count The number of matches, non-negative; 0 deletes the custom list.
 * @return TKUI_OK on success, or an error code.
 * @note Values must be strictly incremental; positions outside the range are preserved but not
 * drawn. NULL or empty captions leave only a mark. Errors preserve the previous list. For a
 * non-linear scale, use range indices and captions of the corresponding values.
 */
tkui_status tkui_slider_set_ticks(tkui_widget *widget, const tkui_slider_tick *ticks, int count);
/**
 * @brief Returns the number of own hits; for NULL and other types, 0.
 * @param widget The TKUI_SLIDER of the current thread; NULL is considered an error.
 * @return The number of own hits; for NULL and other types, 0.
 */
int tkui_slider_get_tick_count(const tkui_widget *widget);
/**
 * @brief Returns the value of its own intercept; 0 if the element or index is invalid.
 * @param widget The TKUI_SLIDER of the current thread; NULL is considered an error.
 * @param index The hitch number from 0 to the number of elements minus one.
 * @return The value of the own intercept; 0 if the element or index is incorrect.
 */
int tkui_slider_get_tick_value(const tkui_widget *widget, int index);
/**
 * @brief Copy the caption of the intercept; the result includes zero, returns 0 if the index is
 *     incorrect.
 * @param widget The TKUI_SLIDER of the current thread; NULL is considered an error.
 * @param index The hitch number from 0 to the number of elements minus one.
 * @param[out] buffer A full-text area with a terminating NUL or NULL for requesting the
 *     required capacity; ownership remains with the caller.
 * @param capacity The buffer capacity of wchar_t elements, including the terminating NUL; if
 *     NULL, no buffer is used.
 * @return Required number of wchar_t elements, including the terminator, or 0 on error.
 * @note Leaves buffer unchanged if its capacity is insufficient.
 */
size_t tkui_slider_get_tick_label(const tkui_widget *widget,
                                  int index,
                                  wchar_t *buffer,
                                  size_t capacity);
/**
 * @brief Enables input binding to traps; disabled by default.
 * @param widget The TKUI_SLIDER of the current thread; NULL is considered an error.
 * @param enabled Zero disables the setting, non-zero enables.
 * @return TKUI_OK on success, or an error code.
 * @note Uses its own positions in the range, otherwise normal stops and borders. The arrows
 * select the next stop, PageUp/PageDown the closest to the target step, Home/End the first and
 * last available positions. The visibility of stops does not affect the binding. The
 * tkui_set_value only limits the range.
 */
tkui_status tkui_slider_set_snap_to_ticks(tkui_widget *widget, int enabled);
/**
 * @brief Returns the state of the binding; 0 for NULL and other types.
 * @param widget The TKUI_SLIDER of the current thread; NULL is considered an error.
 * @return The binding state; 0 for NULL and other types.
 */
int tkui_slider_get_snap_to_ticks(const tkui_widget *widget);
/**
 * @brief Configures how keyboard input is received without changing the current keyboard input.
 * @param widget The interface element of the current thread; NULL is considered an error.
 * @param policy A combination of allowed ways to get focus from tkui_focus_policy.
 * @return TKUI_OK on success, or an error code.
 * @note Input-accepting elements accept mouse and keyboard input; the rest only explicitly. For
 * non-input-accepting elements, automatic input transmission is disabled. Explicit tkui_focus
 * is not restricted.
 */
tkui_status tkui_set_focus_policy(tkui_widget *widget, tkui_focus_policy policy);
/**
 * @brief Returns the method of receiving keyboard input; for NULL, automatic input transmission
 * is disabled.
 * @param widget The element to be checked is either NULL; missing an element returns the value
 *     specified in the result description.
 * @return The focus policy of the element or TKUI_FOCUS_NONE for NULL.
 */
tkui_focus_policy tkui_get_focus_policy(const tkui_widget *widget);
/**
 * @brief Checks whether the keyboard input belongs to the element itself; NULL returns 0.
 * @param widget The element to be checked is either NULL; missing an element returns the value
 *     specified in the result description.
 * @return 1 if the keyboard focus belongs to the element itself, otherwise 0; NULL returns 0.
 */
int tkui_has_focus(const tkui_widget *widget);
/**
 * @brief Passes keyboard input to a visible and accessible control.
 * @param widget A button, check box, radio button, input box, or slider.
 * @return No return value.
 */
void tkui_focus(tkui_widget *widget);
/**
 * @brief Returns the published position and size of the element in the DIP.
 * @param widget The element whose boundaries are to be determined.
 * @return In SDL, a rectangle relative to the logical parent; for the top window, the client
 * area with x=y=0, regardless of the availability of the screen coordinates in Wayland. In case
 * of error or missing element, all fields are zero.
 */
tkui_rect tkui_get_bounds(const tkui_widget *widget);
/**
 * @brief Remeasures and repositions all elements in the inner area of the window.
 * @param window The window whose location you want to update.
 * @return No return value.
 */
void tkui_window_update_layout(tkui_window *window);

/**
 * @brief Assigns, replaces, or removes the event handler for the item.
 * @param widget The item whose handler you want to change.
 * @param handler A handling function; NULL removes the handler.
 * @param context Handler data; must be NULL when removing the handler.
 * @param destroy_context Data release function; must be NULL when deleted.
 * @return TKUI_OK on success or reason for failure.
 * @note If the destroy_context is NULL, the caller will replace the handler within the context
 * itself, and the previous data will be released after the call is completed. If the
 * destroy_context is NULL, the caller will replace the context itself, including nested events
 * and the deferred window destruction within the handler.
 */
tkui_status tkui_on_event(tkui_widget *widget,
                          tkui_event_fn handler,
                          void *context,
                          tkui_context_destroy_fn destroy_context);

/**
 * @brief Returns the description of the available command with empty lines and command_id = 0.
 * @return COMMAND item with enabled = 1, checked = 0, radio_group = 0 and data = NULL.
 */
tkui_menu_item tkui_menu_item_default(void);
/**
 * @brief Creates a menu that is owned by the parent and is not part of the placement.
 * @param parent An existing window, placement area, or tab content of the current thread; owns
 *     the new menu. NULL is not allowed.
 * @return New menu or NULL on error; the cause is returned by tkui_app_last_status.
 * @note Items and submenus are stored in the same component. The TKUI_MENU handler is assigned
 * to the menu. Programmatic changes to items do not create events. Themes and tkui_style are
 * supported. Text is left-aligned by default; the setting is changed via tkui_set_text_align.
 */
tkui_widget *tkui_menu(tkui_widget *parent);
/**
 * @brief Creates a menu bar; only SUBMENU items are allowed at the top level.
 * @param parent An existing window, placement area, or tab content of the current thread; owns
 *     a new menu line. NULL is not allowed.
 * @return New menu string or NULL on error; the cause is returned by tkui_app_last_status.
 * @note The line captions and expanded menus are aligned to the left by default.
 * tkui_set_text_align changes the alignment of all levels, including already expanded panels.
 */
tkui_widget *tkui_menu_bar(tkui_widget *parent);
/**
 * @brief Copy the item and return a permanent identifier or -1 on error.
 * @param menu MenuFlyout or MenuBar of the current thread; NULL is considered an error.
 * @param parent_item_id A permanent identifier of an existing SUBMENU or -1 for the top level.
 * @param item Item description; NULL is not allowed. The strings are copied, the data is kept by
 *     the application.
 * @return New identifier from zero or -1 on error; caused by tkui_app_last_status.
 * @note Removed identifiers are not re-expired, even after clear, and are not necessarily equal
 * to command_id. On the top level of the MenuBar, only SUBMENU is allowed; the tree contains no
 * more than 32 levels of items. Successful addition closes the displayed panels without an
 * event.
 */
int tkui_menu_add_item(tkui_widget *menu, int parent_item_id, const tkui_menu_item *item);
/**
 * @brief Overwrites the properties of the item, preserving its type, parent, and identifier.
 * @param menu MenuFlyout or MenuBar of the current thread; NULL is considered an error.
 * @param item_id The persistent identifier of an existing item returned by add_item.
 * @param item New properties with old kind; NULL are not allowed. Strings are copied, data is
 *     borrowed.
 * @return TKUI_OK on success or error code; on failure, the previous properties are retained.
 * @note Closes the displayed panels without an event. A checked RADIO unchecks other radios in
 * the same group and parent.
 */
tkui_status tkui_menu_set_item(tkui_widget *menu, int item_id, const tkui_menu_item *item);
/**
 * @brief Returns the description of the item; the lines are borrowed until the menu is changed or
 *     deleted.
 * @param menu MenuFlyout or MenuBar of the current thread; NULL is considered an error.
 * @param item_id The persistent identifier of an existing item returned by add_item.
 * @param item Property acceptor with strings and data without ownership transfer; NULL is not
 *     allowed.
 * @return TKUI_OK on success or error code; on failure item is not changed.
 * @note To save after menu change, copy text, icon_text and shortcut_text separately.
 */
tkui_status tkui_menu_get_item(const tkui_widget *menu, int item_id, tkui_menu_item *item);
/**
 * @brief Returns the parent of the item; -1 means top level or error.
 * @param menu MenuFlyout or MenuBar of the current thread; NULL is considered an error.
 * @param item_id The persistent identifier of an existing item returned by add_item.
 * @return The parent SUBMENU identifier or -1; the error is distinguished by tkui_app_last_status.
 */
int tkui_menu_get_parent_item_id(const tkui_widget *menu, int item_id);
/**
 * @brief Returns the number of active items, including submenu and separators.
 * @param menu MenuFlyout or MenuBar of the current thread; NULL is considered an error.
 * @return Number of items of all levels or 0 on error; identifiers may have gaps.
 */
int tkui_menu_get_item_count(const tkui_widget *menu);
/**
 * @brief Removes the item with all its children and closes the expanded menu without an event.
 * @param menu MenuFlyout or MenuBar of the current thread; NULL is considered an error.
 * @param item_id The persistent identifier of an existing item returned by add_item.
 * @return TKUI_OK on success, or an error code.
 * @note Releases the copies of the strings; data remains with the application. The other IDs are
 *     preserved.
 */
tkui_status tkui_menu_remove_item(tkui_widget *menu, int item_id);
/**
 * @brief Removes all items and closes the expanded menu without an event.
 * @param menu MenuFlyout or MenuBar of the current thread; NULL is considered an error.
 * @return TKUI_OK on success, or an error code.
 * @note Releases the copies of the strings; data remains with the application. The ID sequence is
 *     not dropped.
 */
tkui_status tkui_menu_clear(tkui_widget *menu);
/**
 * @brief Opens MenuFlyout under anchor; if space is limited, uses the available area of the screen.
 * @param menu MenuFlyout of the current thread; NULL and MenuBar are not allowed.
 * @param anchor A borrowed tree element of the same window to which the menu is bound; NULL and
 *     MenuFlyout are not allowed.
 * @return TKUI_OK on success or error code. A hidden or disabled item does not open the menu.
 * @note The menu and anchor must belong to the same main window. Mouse and keyboard input
 * switches between available items; Escape and external click closes the menu without a
 * command.
 */
tkui_status tkui_menu_show(tkui_widget *menu, tkui_widget *anchor);
/**
 * @brief Opens MenuFlyout at the x/y point of the anchor client area specified in the DIP.
 * @param menu MenuFlyout of the current thread; NULL and MenuBar are not allowed.
 * @param anchor A borrowed tree element of the same window to which the menu is bound; NULL and
 *     MenuFlyout are not allowed.
 * @param x The horizontal coordinate relative to the left edge of the client area in the DIP.
 * @param y The vertical coordinate relative to the top edge of the client area in the DIP.
 * @return TKUI_OK on success or error code. A hidden or disabled item does not open the menu.
 * @note The input behavior and the screen area limitation are the same as tkui_menu_show.
 */
tkui_status tkui_menu_show_at(tkui_widget *menu, tkui_widget *anchor, int x, int y);
/**
 * @brief Closes the menu and all its submenus without executing the command.
 * @param menu MenuFlyout or MenuBar of the current thread; NULL is considered an error.
 * @return TKUI_OK on success, including already closed menu, or error code.
 */
tkui_status tkui_menu_hide(tkui_widget *menu);
/**
 * @brief Returns 1 while a menu or submenu of a menu bar is open.
 * @param menu MenuFlyout or MenuBar of the current thread; NULL is considered an error.
 * @return 1 for expanded menu, 0 for closed menu or error.
 */
int tkui_menu_is_open(const tkui_widget *menu);
/**
 * @brief Assigns a contextual MenuFlyout from the same window; NULL unassignes.
 * @param widget An existing element of the current thread; NULL is considered an error.
 * @param menu MenuFlyout of the same main window or NULL to unset the assignment.
 * @return TKUI_OK on success, or an error code.
 * @note Opened by right-clicking, menu key or Shift+F10. Ownership of the menu is not
 * transferred. Deleting the menu automatically un-assigns it.
 */
tkui_status tkui_set_context_menu(tkui_widget *widget, tkui_widget *menu);
/**
 * @brief Returns the specified context menu or NULL.
 * @param widget An existing element of the current thread; NULL is considered an error.
 * @return Borrowed from MenuFlyout or NULL if no assignment or error.
 * @note Reads only its own assignment; does not search for parent menus.
 */
tkui_widget *tkui_get_context_menu(const tkui_widget *widget);
/**
 * @brief Assigns MenuFlyout to the button; NULL returns the normal behavior of the button.
 * @param button The normal button, RepeatButton, HyperlinkButton, ToggleButton, DropDownButton,
 *     SplitButton, or ToggleSplitButton of the current thread; NULL is considered an error.
 * @param menu MenuFlyout of the same main window or NULL to unset the assignment.
 * @return TKUI_OK on success, or an error code.
 * @note For SplitButton, it is opened by an arrow; for other buttons, by the main action. The
 * previous tkui_button_add_command items are retained and used after the menu is unassigned.
 * Ownership of the menu is not transferred; deleting the menu automatically unassignes the
 * menu.
 */
tkui_status tkui_button_set_menu(tkui_widget *button, tkui_widget *menu);
/**
 * @brief Returns the assigned button menu or NULL.
 * @param button A button of one of the types allowed for tkui_button_set_menu of the current
 *     thread; NULL is considered an error.
 * @return Borrowed from MenuFlyout or NULL if no assignment or error.
 */
tkui_widget *tkui_button_get_menu(const tkui_widget *button);

/**
 * @brief Allocates memory using Windows without the standard runtime library.
 * @param bytes The number of bytes required; one byte is allocated for zero.
 * @return A pointer to reset memory or NULL if memory is out.
 * @note The resulting memory should be freed by the tkui_free function.
 */
void *tkui_alloc(size_t bytes);
/**
 * @brief Frees up memory allocated by tkui_alloc.
 * @param memory Pointer to the allocated memory; NULL is allowed.
 * @return No return value.
 */
void tkui_free(void *memory);

#ifdef __cplusplus
}
#endif
#endif
