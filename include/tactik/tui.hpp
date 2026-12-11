/**
 * @file tui.hpp
 * @brief C++ wrappers for application, window, element, and event handlers.
 * @note Perform window operations on the thread that created the application. Dimensions use
 * device-independent pixels. One unit equals one screen pixel at 96 DPI.
 */
#ifndef TACTIK_TKUI_HPP
#define TACTIK_TKUI_HPP

#include "tui.h"
#include "tkui_utf8.h"
#include <new> /* Placement new constructs objects in existing storage. */

namespace tactik
{

/** @brief The result of the operation. */
using status = tkui_status;
/** @brief An unchangeable identifier of an item within the application. */
using widget_id = tkui_widget_id;
/** @brief Borrowed drag data item valid for the duration of the callback. */
using drag_item = tkui_drag_item;
/** @brief A color with red, green and blue components. */
using color = tkui_color;
/** @brief Common colors, fonts and sizes of the application. */
using theme = tkui_theme;
/** @brief Custom layout settings for the item. */
using style = tkui_style;
/** @brief Rules for size and placement of the element. */
using layout = tkui_layout;
/** @brief A rule for the size of a grid row or column at a given point. */
using grid_track = tkui_grid_track;
/** @brief Position and dimensions of the rectangle. */
using rect = tkui_rect;
/** @brief Client borders in physical pixels without DIP conversion. */
using pixel_rect = tkui_pixel_rect;
/** @brief The part of a list identified by a pointer hit. */
using list_view_hit_part = tkui_list_view_hit_part;
/** @brief A snapshot of a hit on a row, cell or list header. */
using list_view_hit_result = tkui_list_view_hit_result;
/** @brief Gregorian date without time and time zone. */
using date = tkui_date;
/** @brief Time of day to the minute, without date and time zone. */
using time = tkui_time;
/** @brief Clock format when selecting time. */
using clock_format = tkui_clock_format;
/** @brief Visible fields of the composite date picker. */
using date_fields = tkui_date_fields;
/** @brief Grid of calendar days, months or years. */
using calendar_view = tkui_calendar_view;
/** @brief A path point with the wchar_t caption being copied and the borrowed data. */
using breadcrumb_item = tkui_breadcrumb_item;
/** @brief The type of interface element. */
using widget_kind = tkui_widget_kind;
/** @brief Methods of transmitting keyboard input to an element. */
using focus_policy = tkui_focus_policy;
/** @brief Horizontal alignment of text. */
using text_align = tkui_text_align;
/** @brief The event type of the item. */
using event_type = tkui_event_type;
/** @brief The reason for the field editing being successful. */
using edit_finish_reason = tkui_edit_finish_reason;
/** @brief Signs of explicitly specified layout properties. */
using style_flag = tkui_style_flag;
/** @brief Ready palette of decoration. */
using theme_preset = tkui_theme_preset;
/** @brief Choose light, dark or system layout. */
using theme_mode = tkui_theme_mode;
/** @brief A highlighted or neutral button design. */
using button_variant = tkui_button_variant;
/** @brief The moment the button action is performed. */
using click_mode = tkui_click_mode;
/** @brief Position of the image relative to the button caption. */
using button_image_placement = tkui_button_image_placement;
/** @brief A rule to move a toolbar command to the overflow menu. */
using tool_bar_overflow = tkui_tool_bar_overflow;
/** @brief Add free entry by items of the editable list. */
using combo_completion = tkui_combo_completion;
/** @brief The policy for adding a custom row to list items. */
using combo_insert_policy = tkui_combo_insert_policy;
/** @brief The status of the switch button. */
using check_state = tkui_check_state;
/** @brief The way the image is placed. */
using picture_size_mode = tkui_picture_size_mode;
/** @brief The requested playback state. */
using animation_state = tkui_animation_state;
/** @brief Some progress or expectation of a task with an unknown scope. */
using progress_mode = tkui_progress_mode;
/** @brief Horizontal or vertical direction of the scale. */
using orientation = tkui_orientation;
/** @brief The side of the slider for the snippets and captions. */
using slider_tick_placement = tkui_slider_tick_placement;
/** @brief The value and optional caption of the user hitch. */
using slider_tick = tkui_slider_tick;
/** @brief Checking the text of a numeric field when confirming the input. */
using number_validation_mode = tkui_number_validation_mode;
/** @brief Copyable built-in restrictions of EditLine text and editable ComboBox. */
using text_validation_rules = tkui_text_validation_rules;
/** @brief The non-empty text format for the built-in validation. */
using text_validation_kind = tkui_text_validation_kind;
/** @brief The reason for the last failure of the built-in text rules. */
using text_validation_error = tkui_text_validation_error;
/** @brief Position of the buttons to change the value of the number field. */
using number_spin_button_placement = tkui_number_spin_button_placement;
/** @brief The action that ends the dialog. */
using dialog_result = tkui_dialog_result;
/** @brief Selected action of the thematic dialogue. */
using content_dialog_result = tkui_content_dialog_result;
/** @brief The default button for the theme dialog. */
using content_dialog_button = tkui_content_dialog_button;
/** @brief Content and captions of thematic dialog buttons. */
using content_dialog_options = tkui_content_dialog_options;
/** @brief Set of system message buttons. */
using message_box_buttons = tkui_message_box_buttons;
/** @brief System message icon. */
using message_box_icon = tkui_message_box_icon;
/** @brief Choose to open, save, or folder a file. */
using file_dialog_mode = tkui_file_dialog_mode;
/** @brief Advanced options for selecting files and folders. */
using file_dialog_flag = tkui_file_dialog_flag;
/** @brief File or folder selection options. */
using file_dialog_options = tkui_file_dialog_options;
/** @brief Name and masks of the same file type. */
using file_dialog_filter = tkui_file_dialog_filter;
/** @brief Parameters and color selection result. */
using color_dialog_options = tkui_color_dialog_options;
using color_editor_options = tkui_color_editor_options;
/** @brief The initial parameters and the result of the font and text color selection. */
using font_dialog_options = tkui_font_dialog_options;
/** @brief System capabilities of the frame and the window positioning. */
using window_flag = tkui_window_flag;
/** @brief Display rows as a list or table. */
using list_view_mode = tkui_list_view_mode;
/** @brief Select one or more lines. */
using list_view_selection_mode = tkui_list_view_selection_mode;
/** @brief Single or expanded selection mode of a simple list. */
using list_box_selection_mode = tkui_list_view_selection_mode;
/** @brief The selection behavior after deleting the current row or tree node. */
using selection_after_remove = tkui_selection_after_remove;
/** @brief The direction of the last row sorting. */
using list_view_sort_order = tkui_list_view_sort_order;
/** @brief The source of the size when selecting the table column width. */
using list_view_column_autosize = tkui_list_view_column_autosize;
/** @brief The two-row comparison handler. */
using list_view_compare_fn = tkui_list_view_compare_fn;
/** @brief A permanent external model string identifier; 0 means no record. */
using list_view_item_id = tkui_list_view_item_id;
/** @brief Copyable description of external model with borrowed context and read functions. */
using list_view_data_source = tkui_list_view_data_source;
/** @brief Synchronous writing of the text of the external cell by a permanent ID without changing the order. */
using list_view_write_text_fn = tkui_list_view_write_text_fn;
/** @brief Node mark removed, set or partially marked. */
using tree_check_state = tkui_tree_check_state;
/** @brief Selecting a single node, branches with flags or just navigation. */
using tree_view_selection_mode = tkui_tree_view_selection_mode;
using tree_hit_part = tkui_tree_hit_part;
/** @brief The way the width of tab headers is distributed. */
using tab_width_mode = tkui_tab_width_mode;
/** @brief The menu item's purpose: command, separator, submenu, checkbox or radio item. */
using menu_item_kind = tkui_menu_item_kind;
/** @brief Description of the item; the menu copies lines and borrows user data. */
using menu_item = tkui_menu_item;

/** @brief A command, a separator, a submenu, a checkbox, and a single option. */
namespace menu_item_kinds
{
constexpr menu_item_kind command = TKUI_MENU_COMMAND;
constexpr menu_item_kind separator = TKUI_MENU_SEPARATOR;
constexpr menu_item_kind submenu = TKUI_MENU_SUBMENU;
constexpr menu_item_kind check = TKUI_MENU_CHECK;
constexpr menu_item_kind radio = TKUI_MENU_RADIO;
}

/**
 * @brief Creates a description of the available command; add/set copies the strings.
 * @return COMMAND with empty strings, enabled = 1, command_id = checked = radio_group = 0 and
 * data = nullptr.
 */
inline menu_item make_menu_item() noexcept
{
    return tkui_menu_item_default();
}

/** @brief Same width, text-width, or compact unselected tabs. */
namespace tab_width_modes
{
constexpr tab_width_mode equal = TKUI_TAB_WIDTH_EQUAL;
constexpr tab_width_mode size_to_content = TKUI_TAB_WIDTH_SIZE_TO_CONTENT;
constexpr tab_width_mode compact = TKUI_TAB_WIDTH_COMPACT;
}

/** @brief A special value for a missing identifier. */
namespace widget_ids
{
constexpr widget_id none = TKUI_WIDGET_ID_NONE;
}

/** @brief Names of successful results and reasons for failure. */
namespace status_codes
{
constexpr status ok = TKUI_OK;
constexpr status error_argument = TKUI_ERROR_ARGUMENT;
constexpr status error_memory = TKUI_ERROR_MEMORY;
constexpr status error_win32 = TKUI_ERROR_WIN32;
constexpr status error_platform = TKUI_ERROR_WIN32;
constexpr status error_thread = TKUI_ERROR_THREAD;
constexpr status error_validation = TKUI_ERROR_VALIDATION;
/** @brief Could not read or write data. */
constexpr status error_io = TKUI_ERROR_IO;
/** @brief Data is corrupted or exceeds the documented limit. */
constexpr status error_format = TKUI_ERROR_FORMAT;
/** @brief The format or feature is not supported. */
constexpr status error_unsupported = TKUI_ERROR_UNSUPPORTED;
}

/** @brief Built-in themes, each with a light and dark variant. */
namespace theme_presets
{
constexpr theme_preset gold = TKUI_THEME_GOLD;
constexpr theme_preset blue = TKUI_THEME_BLUE;
constexpr theme_preset turquoise = TKUI_THEME_TURQUOISE;
constexpr theme_preset olive = TKUI_THEME_OLIVE;
constexpr theme_preset red = TKUI_THEME_RED;
constexpr theme_preset tactical = TKUI_THEME_TACTICAL;
constexpr theme_preset neumorphic = TKUI_THEME_NEUMORPHIC;
constexpr int count = TKUI_THEME_PRESET_COUNT;
}

/** @brief Choose the palette option: Windows, light or dark. */
namespace theme_modes
{
constexpr theme_mode system = TKUI_THEME_MODE_SYSTEM;
constexpr theme_mode light = TKUI_THEME_MODE_LIGHT;
constexpr theme_mode dark = TKUI_THEME_MODE_DARK;
}

/** @brief Highlighted action button and neutral button. */
namespace button_variants
{
constexpr button_variant primary = TKUI_BUTTON_PRIMARY;
constexpr button_variant secondary = TKUI_BUTTON_SECONDARY;
constexpr button_variant subtle = TKUI_BUTTON_SUBTLE;
}

/** @brief Performing when released, pressed or pointed. */
namespace click_modes
{
constexpr click_mode release = TKUI_CLICK_RELEASE;
constexpr click_mode press = TKUI_CLICK_PRESS;
constexpr click_mode hover = TKUI_CLICK_HOVER;
}

/** @brief Named positions of the image relative to the button caption. */
namespace button_image_placements
{
constexpr button_image_placement left = TKUI_BUTTON_IMAGE_LEFT;
constexpr button_image_placement right = TKUI_BUTTON_IMAGE_RIGHT;
constexpr button_image_placement top = TKUI_BUTTON_IMAGE_TOP;
constexpr button_image_placement bottom = TKUI_BUTTON_IMAGE_BOTTOM;
}

/** @brief Move when space is limited, permanent visibility or permanent menu. */
namespace tool_bar_overflows
{
constexpr tool_bar_overflow as_needed = TKUI_TOOL_BAR_OVERFLOW_AS_NEEDED;
constexpr tool_bar_overflow never = TKUI_TOOL_BAR_OVERFLOW_NEVER;
constexpr tool_bar_overflow always = TKUI_TOOL_BAR_OVERFLOW_ALWAYS;
}

/** @brief A button is unchecked, selected or partially selected. */
namespace check_states
{
constexpr check_state unchecked = TKUI_UNCHECKED;
constexpr check_state checked = TKUI_CHECKED;
constexpr check_state indeterminate = TKUI_INDETERMINATE;
}

/** @brief Results of confirmation, cancellation, repeat and answer to the question. */
namespace dialog_results
{
constexpr dialog_result none = TKUI_DIALOG_NONE;
constexpr dialog_result ok = TKUI_DIALOG_OK;
constexpr dialog_result cancel = TKUI_DIALOG_CANCEL;
constexpr dialog_result abort = TKUI_DIALOG_ABORT;
constexpr dialog_result retry = TKUI_DIALOG_RETRY;
constexpr dialog_result ignore = TKUI_DIALOG_IGNORE;
constexpr dialog_result yes = TKUI_DIALOG_YES;
constexpr dialog_result no = TKUI_DIALOG_NO;
}

/** @brief Safely close or one of two ContentDialog actions. */
namespace content_dialog_results
{
constexpr content_dialog_result none = TKUI_CONTENT_DIALOG_NONE;
constexpr content_dialog_result primary = TKUI_CONTENT_DIALOG_PRIMARY;
constexpr content_dialog_result secondary = TKUI_CONTENT_DIALOG_SECONDARY;
}

/** @brief Optional Enter button and ContentDialog accent layout. */
namespace content_dialog_buttons
{
constexpr content_dialog_button none = TKUI_CONTENT_DIALOG_BUTTON_NONE;
constexpr content_dialog_button primary = TKUI_CONTENT_DIALOG_BUTTON_PRIMARY;
constexpr content_dialog_button secondary = TKUI_CONTENT_DIALOG_BUTTON_SECONDARY;
constexpr content_dialog_button close = TKUI_CONTENT_DIALOG_BUTTON_CLOSE;
}

/** @brief Original size, stretch, image size, center, fit and fill. */
namespace picture_size_modes
{
constexpr picture_size_mode normal = TKUI_PICTURE_NORMAL;
constexpr picture_size_mode stretch = TKUI_PICTURE_STRETCH;
constexpr picture_size_mode auto_size = TKUI_PICTURE_AUTO_SIZE;
constexpr picture_size_mode center = TKUI_PICTURE_CENTER;
constexpr picture_size_mode zoom = TKUI_PICTURE_ZOOM;
/** @brief Fill the area from the center with proportions and edges cropped. */
constexpr picture_size_mode fill = TKUI_PICTURE_FILL;
}

/** @brief Stop, play and pause. */
namespace animation_states
{
constexpr animation_state stopped = TKUI_ANIMATION_STOPPED;
constexpr animation_state playing = TKUI_ANIMATION_PLAYING;
constexpr animation_state paused = TKUI_ANIMATION_PAUSED;
}

/** @brief Lane and circle indicator modes of execution. */
namespace progress_modes
{
constexpr progress_mode determinate = TKUI_PROGRESS_DETERMINATE;
constexpr progress_mode indeterminate = TKUI_PROGRESS_INDETERMINATE;
}

/** @brief The direction of the slider scale. */
namespace orientations
{
constexpr orientation horizontal = TKUI_HORIZONTAL;
constexpr orientation vertical = TKUI_VERTICAL;
}

/** @brief Top/left, bottom/right, both sides or no notches. */
namespace slider_tick_placements
{
constexpr slider_tick_placement none = TKUI_SLIDER_TICKS_NONE;
constexpr slider_tick_placement before = TKUI_SLIDER_TICKS_BEFORE;
constexpr slider_tick_placement after = TKUI_SLIDER_TICKS_AFTER;
constexpr slider_tick_placement both = TKUI_SLIDER_TICKS_BOTH;
}

/** @brief Restore the correct value or save the text. */
namespace number_validation_modes
{
constexpr number_validation_mode overwrite = TKUI_NUMBER_VALIDATION_OVERWRITE;
constexpr number_validation_mode disabled = TKUI_NUMBER_VALIDATION_DISABLED;
}

/** @brief Hidden buttons, buttons in a row or a compact pop-up bar. */
namespace number_spin_button_placements
{
constexpr number_spin_button_placement hidden = TKUI_NUMBER_SPIN_HIDDEN;
constexpr number_spin_button_placement inline_buttons = TKUI_NUMBER_SPIN_INLINE;
constexpr number_spin_button_placement compact = TKUI_NUMBER_SPIN_COMPACT;
}

/** @brief Calendar selection levels: day, month and year. */
namespace calendar_views
{
constexpr calendar_view days = TKUI_CALENDAR_DAYS;
constexpr calendar_view months = TKUI_CALENDAR_MONTHS;
constexpr calendar_view years = TKUI_CALENDAR_YEARS;
}

/** @brief Twelve-hour and twenty-four-hour time display. */
namespace clock_formats
{
constexpr clock_format twelve_hour = TKUI_CLOCK_12_HOUR;
constexpr clock_format twenty_four_hour = TKUI_CLOCK_24_HOUR;
}

/** @brief Independent signs of visibility of day, month and year. */
namespace date_field_flags
{
constexpr unsigned day = TKUI_DATE_FIELD_DAY;
constexpr unsigned month = TKUI_DATE_FIELD_MONTH;
constexpr unsigned year = TKUI_DATE_FIELD_YEAR;
constexpr unsigned all = TKUI_DATE_FIELD_ALL;
}

/** @brief A simple list and table with headers. */
namespace list_view_modes
{
constexpr list_view_mode list = TKUI_LIST_VIEW_LIST;
constexpr list_view_mode details = TKUI_LIST_VIEW_DETAILS;
}

/** @brief Parts reported by ListBox and ListView hit testing. */
namespace list_view_hit_parts
{
constexpr list_view_hit_part none = TKUI_LIST_VIEW_HIT_NONE;
constexpr list_view_hit_part row = TKUI_LIST_VIEW_HIT_ROW;
constexpr list_view_hit_part cell = TKUI_LIST_VIEW_HIT_CELL;
constexpr list_view_hit_part header = TKUI_LIST_VIEW_HIT_HEADER;
}

/** @brief Disabled the addition and highlighting of the subscribed tail of the line. */
namespace combo_completions
{
constexpr combo_completion none = TKUI_COMBO_COMPLETION_NONE;
constexpr combo_completion inline_text = TKUI_COMBO_COMPLETION_INLINE;
}

/** @brief Where to add a committed custom string to the list. */
namespace combo_insert_policies
{
constexpr combo_insert_policy none = TKUI_COMBO_INSERT_NONE;
constexpr combo_insert_policy top = TKUI_COMBO_INSERT_TOP;
constexpr combo_insert_policy bottom = TKUI_COMBO_INSERT_BOTTOM;
constexpr combo_insert_policy before_current = TKUI_COMBO_INSERT_BEFORE_CURRENT;
constexpr combo_insert_policy after_current = TKUI_COMBO_INSERT_AFTER_CURRENT;
constexpr combo_insert_policy replace_current = TKUI_COMBO_INSERT_REPLACE_CURRENT;
constexpr combo_insert_policy alphabetical = TKUI_COMBO_INSERT_ALPHABETICAL;
}

/** @brief Line selection modes: no checks, single line, independent checks and Ctrl/Shift. */
namespace list_view_selection_modes
{
constexpr list_view_selection_mode single = TKUI_LIST_VIEW_SINGLE_SELECTION;
constexpr list_view_selection_mode extended = TKUI_LIST_VIEW_EXTENDED_SELECTION;
constexpr list_view_selection_mode none = TKUI_LIST_VIEW_NO_SELECTION;
constexpr list_view_selection_mode multiple = TKUI_LIST_VIEW_MULTIPLE_SELECTION;
}

/** @brief Named selection modes of the always-on list. */
namespace list_box_selection_modes
{
constexpr list_box_selection_mode single = TKUI_LIST_VIEW_SINGLE_SELECTION;
constexpr list_box_selection_mode extended = TKUI_LIST_VIEW_EXTENDED_SELECTION;
constexpr list_box_selection_mode none = TKUI_LIST_VIEW_NO_SELECTION;
constexpr list_box_selection_mode multiple = TKUI_LIST_VIEW_MULTIPLE_SELECTION;
}

/** @brief The default behavior, revert or select next with a jump to previous at the end. */
namespace selection_after_remove_modes
{
constexpr selection_after_remove component_default = TKUI_SELECTION_AFTER_REMOVE_DEFAULT;
constexpr selection_after_remove clear = TKUI_SELECTION_AFTER_REMOVE_CLEAR;
constexpr selection_after_remove next = TKUI_SELECTION_AFTER_REMOVE_NEXT;
}

/** @brief No sorting, ascending and descending. */
namespace list_view_sort_orders
{
constexpr list_view_sort_order none = TKUI_LIST_VIEW_SORT_NONE;
constexpr list_view_sort_order ascending = TKUI_LIST_VIEW_SORT_ASCENDING;
constexpr list_view_sort_order descending = TKUI_LIST_VIEW_SORT_DESCENDING;
}

/** @brief Size sources for selecting the width of a table column. */
namespace list_view_column_autosizes
{
constexpr list_view_column_autosize header = TKUI_LIST_VIEW_AUTOSIZE_HEADER;
constexpr list_view_column_autosize content = TKUI_LIST_VIEW_AUTOSIZE_CONTENT;
constexpr list_view_column_autosize header_and_content = TKUI_LIST_VIEW_AUTOSIZE_HEADER_AND_CONTENT;
}

/** @brief Possible states of a tree node mark. */
namespace tree_check_states
{
constexpr tree_check_state unchecked = TKUI_TREE_UNCHECKED;
constexpr tree_check_state checked = TKUI_TREE_CHECKED;
constexpr tree_check_state mixed = TKUI_TREE_MIXED;
}

/** @brief Tree node selection modes. */
namespace tree_view_selection_modes
{
constexpr tree_view_selection_mode single = TKUI_TREE_VIEW_SINGLE_SELECTION;
constexpr tree_view_selection_mode none = TKUI_TREE_VIEW_NONE_SELECTION;
constexpr tree_view_selection_mode multiple = TKUI_TREE_VIEW_MULTIPLE_SELECTION;
}

/** @brief The value -1 indicates the root of the tree or no node found. */
namespace tree_items
{
constexpr int root = -1;
constexpr int none = -1;
}

/** @brief Names of all elements types and attribute of missing element. */
namespace widget_kinds
{
constexpr widget_kind window = TKUI_WINDOW;
constexpr widget_kind column_layout = TKUI_COLUMN_LAYOUT;
constexpr widget_kind row_layout = TKUI_ROW_LAYOUT;
/** @brief Horizontal command bar with overflow menu. */
constexpr widget_kind tool_bar = TKUI_TOOL_BAR;
/** @brief A grid with explicit rows, columns and cell mergers. */
constexpr widget_kind grid_layout = TKUI_GRID_LAYOUT;
/** @brief Two-column form with a total width of captions. */
constexpr widget_kind form_layout = TKUI_FORM_LAYOUT;
/** @brief Container with automatic scroll belts. */
constexpr widget_kind scroll_view = TKUI_SCROLL_VIEW;
/** @brief Two areas with a user-modifiable separator. */
constexpr widget_kind splitter = TKUI_SPLITTER;
constexpr widget_kind label = TKUI_LABEL;
constexpr widget_kind button = TKUI_BUTTON;
constexpr widget_kind repeat_button = TKUI_REPEAT_BUTTON;
constexpr widget_kind hyperlink_button = TKUI_HYPERLINK_BUTTON;
constexpr widget_kind drop_down_button = TKUI_DROP_DOWN_BUTTON;
constexpr widget_kind split_button = TKUI_SPLIT_BUTTON;
constexpr widget_kind toggle_split_button = TKUI_TOGGLE_SPLIT_BUTTON;
constexpr widget_kind toggle_button = TKUI_TOGGLE_BUTTON;
constexpr widget_kind checkbox = TKUI_CHECKBOX;
constexpr widget_kind toggle_switch = TKUI_TOGGLE_SWITCH;
constexpr widget_kind edit_line = TKUI_EDIT_LINE;
/** @brief Multi-line code editor with document model and highlighting. */
constexpr widget_kind code_editor = TKUI_CODE_EDITOR;
constexpr widget_kind number_box = TKUI_NUMBER_BOX;
constexpr widget_kind slider = TKUI_SLIDER;
constexpr widget_kind rating_control = TKUI_RATING_CONTROL;
constexpr widget_kind progress_bar = TKUI_PROGRESS_BAR;
constexpr widget_kind progress_spinner = TKUI_PROGRESS_SPINNER;
constexpr widget_kind chart = TKUI_CHART;
constexpr widget_kind spacer = TKUI_SPACER;
constexpr widget_kind radio_button = TKUI_RADIO_BUTTON;
constexpr widget_kind combo_box = TKUI_COMBO_BOX;
constexpr widget_kind picture_box = TKUI_PICTURE_BOX;
constexpr widget_kind gif_animation = TKUI_GIF_ANIMATION;
constexpr widget_kind badge = TKUI_BADGE;
constexpr widget_kind list_view = TKUI_LIST_VIEW;
/** @brief A permanently visible list of text items. */
constexpr widget_kind list_box = TKUI_LIST_BOX;
constexpr widget_kind tree_view = TKUI_TREE_VIEW;
constexpr widget_kind calendar = TKUI_CALENDAR;
constexpr widget_kind calendar_date_picker = TKUI_CALENDAR_DATE_PICKER;
constexpr widget_kind date_picker = TKUI_DATE_PICKER;
constexpr widget_kind time_picker = TKUI_TIME_PICKER;
constexpr widget_kind tab_view = TKUI_TAB_VIEW;
constexpr widget_kind tab_view_item = TKUI_TAB_VIEW_ITEM;
constexpr widget_kind menu = TKUI_MENU_FLYOUT;
constexpr widget_kind menu_bar = TKUI_MENU_BAR;
constexpr widget_kind breadcrumb_bar = TKUI_BREADCRUMB_BAR;
constexpr widget_kind invalid = TKUI_KIND_INVALID;
}

/** @brief Pass input explicitly, by Tab, by mouse, or both. */
namespace focus_policies
{
constexpr focus_policy none = TKUI_FOCUS_NONE;
constexpr focus_policy tab = TKUI_FOCUS_TAB;
constexpr focus_policy click = TKUI_FOCUS_CLICK;
constexpr focus_policy strong = TKUI_FOCUS_STRONG;
}

/** @brief Alignment on the left edge, center and right edge. */
namespace text_alignments
{
constexpr text_align left = TKUI_TEXT_LEFT;
constexpr text_align center = TKUI_TEXT_CENTER;
constexpr text_align right = TKUI_TEXT_RIGHT;
}

/** @brief User actions and state changes passed to the handler. */
namespace event_types
{
constexpr event_type click = TKUI_CLICK;
constexpr event_type change = TKUI_CHANGE;
constexpr event_type close = TKUI_CLOSE;
constexpr event_type theme_change = TKUI_THEME_CHANGE;
constexpr event_type activate = TKUI_ACTIVATE;
constexpr event_type column_click = TKUI_COLUMN_CLICK;
constexpr event_type expanding = TKUI_EXPANDING;
constexpr event_type expanded = TKUI_EXPANDED;
constexpr event_type collapsed = TKUI_COLLAPSED;
constexpr event_type item_check = TKUI_ITEM_CHECK;
constexpr event_type menu = TKUI_MENU;
constexpr event_type text_submitted = TKUI_TEXT_SUBMITTED;
constexpr event_type tab_add_requested = TKUI_TAB_ADD_REQUESTED;
constexpr event_type tab_close_requested = TKUI_TAB_CLOSE_REQUESTED;
constexpr event_type tab_reordered = TKUI_TAB_REORDERED;
constexpr event_type breadcrumb_item_clicked = TKUI_BREADCRUMB_ITEM_CLICKED;
constexpr event_type dialog_finished = TKUI_DIALOG_FINISHED;
constexpr event_type validating = TKUI_VALIDATING;
constexpr event_type editing_finished = TKUI_EDITING_FINISHED;
/** @brief Requests to start editing a cell; cancel prevents opening the editor. */
constexpr event_type cell_edit_starting = TKUI_CELL_EDIT_STARTING;
/** @brief Checks the new cell text; cancel saves the open editor. */
constexpr event_type cell_validating = TKUI_CELL_VALIDATING;
/** @brief Ends cell editing; cancel distinguishes between undo and save. */
constexpr event_type cell_edit_finished = TKUI_CELL_EDIT_FINISHED;
/** @brief Starts editing the tree caption; cancel forbids the editor. */
constexpr event_type tree_edit_starting = TKUI_TREE_EDIT_STARTING;
/** @brief Checks the caption snapshot before writing; cancel leaves the editor open. */
constexpr event_type tree_validating = TKUI_TREE_VALIDATING;
/** @brief Finish editing the caption; cancel cancels. */
constexpr event_type tree_edit_finished = TKUI_TREE_EDIT_FINISHED;
/** @brief Move a copy of text between application components events. */
constexpr event_type data_drag_starting = TKUI_DATA_DRAG_STARTING;
constexpr event_type data_drag_enter = TKUI_DATA_DRAG_ENTER;
constexpr event_type data_drag_over = TKUI_DATA_DRAG_OVER;
constexpr event_type data_drag_leave = TKUI_DATA_DRAG_LEAVE;
constexpr event_type data_drop = TKUI_DATA_DROP;
constexpr event_type data_drag_completed = TKUI_DATA_DRAG_COMPLETED;
constexpr event_type slider_drag_started = TKUI_SLIDER_DRAG_STARTED;
constexpr event_type slider_drag_delta = TKUI_SLIDER_DRAG_DELTA;
constexpr event_type slider_drag_completed = TKUI_SLIDER_DRAG_COMPLETED;
/** @brief Start of drag separator; value contains position in DIP. */
constexpr event_type splitter_drag_started = TKUI_SPLITTER_DRAG_STARTED;
/** @brief Change position when dragging the separator in DIP. */
constexpr event_type splitter_drag_delta = TKUI_SPLITTER_DRAG_DELTA;
/** @brief Ends drag; cancel indicates cancel and rebound. */
constexpr event_type splitter_drag_completed = TKUI_SPLITTER_DRAG_COMPLETED;
/** @brief Document events, string fields, search bar, and editor commands. */
constexpr event_type code_cursor_moved = TKUI_CODE_CURSOR_MOVED;
constexpr event_type code_save = TKUI_CODE_SAVE;
constexpr event_type code_gutter_click = TKUI_CODE_GUTTER_CLICK;
constexpr event_type code_hover = TKUI_CODE_HOVER;
constexpr event_type code_find = TKUI_CODE_FIND;
constexpr event_type code_replace = TKUI_CODE_REPLACE;
constexpr event_type code_complete = TKUI_CODE_COMPLETE;
constexpr event_type code_command = TKUI_CODE_COMMAND;
/** @brief Changes the editor replacement mode, event value is 0 or 1. */
constexpr event_type code_overwrite_changed = TKUI_CODE_OVERWRITE_CHANGED;
constexpr event_type code_tab_focus_changed = TKUI_CODE_TAB_FOCUS_CHANGED;
}

/** @brief Press Enter to confirm or exit the modified field. */
namespace edit_finish_reasons
{
constexpr edit_finish_reason enter = TKUI_EDIT_FINISH_ENTER;
constexpr edit_finish_reason focus_lost = TKUI_EDIT_FINISH_FOCUS_LOST;
}

/** @brief Properties that use custom layout values. */
namespace style_flags
{
constexpr style_flag background = TKUI_STYLE_BACKGROUND;
constexpr style_flag text = TKUI_STYLE_TEXT;
constexpr style_flag border = TKUI_STYLE_BORDER;
constexpr style_flag padding = TKUI_STYLE_PADDING;
constexpr style_flag font_size = TKUI_STYLE_FONT_SIZE;
constexpr style_flag radius = TKUI_STYLE_RADIUS;
constexpr style_flag font_family = TKUI_STYLE_FONT_FAMILY;
constexpr style_flag font_weight = TKUI_STYLE_FONT_WEIGHT;
constexpr style_flag font_italic = TKUI_STYLE_FONT_ITALIC;
constexpr style_flag font_underline = TKUI_STYLE_FONT_UNDERLINE;
constexpr style_flag font_strikeout = TKUI_STYLE_FONT_STRIKEOUT;
constexpr style_flag font = TKUI_STYLE_FONT;
constexpr style_flag all = TKUI_STYLE_ALL;
}

/** @brief Size by content and fill of the empty space. */
namespace sizes
{
constexpr int automatic = TKUI_AUTO;
constexpr int fill = TKUI_FILL;
}

/**
 * @brief Creates the default rules for the item's placement.
 * @return Structure with width and height equal to TKUI_AUTO, and the remaining fields equal to
 *     zero.
 */
inline layout default_layout() noexcept
{
    return tkui_layout_default();
}

/**
 * @brief Creates a row or column size by content without a minimum size.
 * @return Independent structure with size = TKUI_AUTO, min_size = 0 and weight = 0.
 */
inline grid_track default_grid_track() noexcept
{
    return tkui_grid_track_default();
}

/**
 * @brief Returns a constant name of the ready palette or nullptr for an invalid value.
 * @param preset A ready-made palette of themes from theme_presets.
 * @return A constant wchar_t or nullptr string with an invalid palette; no need to free the
 *     string.
 */
inline const wchar_t *preset_name(theme_preset preset) noexcept
{
    return tkui_theme_preset_name(preset);
}

/**
 * @brief Calculates the contrast ratio of two sRGB colors.
 * @param first The first sRGB color for the contrast ratio calculation.
 * @param second Second sRGB color for contrast ratio calculation.
 * @return Ratio from 1 to 21; the older byte of colors is ignored.
 */
inline double color_contrast(color first, color second) noexcept
{
    return tkui_color_contrast(first, second);
}

/**
 * @brief Creates a light theme.
 * @return Pre-set colors, sizes and font settings.
 */
inline theme light_theme() noexcept
{
    tkui_theme theme;
    tkui_theme_light(&theme);
    return theme;
}

/**
 * @brief Creates a dark design theme.
 * @return Pre-set colors, sizes and font settings.
 */
inline theme dark_theme() noexcept
{
    tkui_theme theme;
    tkui_theme_dark(&theme);
    return theme;
}

/**
 * @brief Creates a light or dark theme based on the current Windows application theme.
 * @return Pre-set colors, sizes and font settings.
 * @note If the setting is not available, including in Windows 7, chooses a light theme.
 */
inline theme system_theme() noexcept
{
    tkui_theme theme;
    tkui_theme_system(&theme);
    return theme;
}

/**
 * @brief Creates a ready-made palette in the selected light or dark mode.
 * @param preset The palette of the design.
 * @param mode A palette option; by default reads the current Windows application theme.
 * @param operation_status Optional space for the result of the argument check.
 * @return A ready-made theme; returns a light blue palette with invalid arguments.
 */
inline theme preset_theme(theme_preset preset,
                          theme_mode mode = theme_modes::system,
                          tactik::status *operation_status = nullptr) noexcept
{
    tkui_theme theme = light_theme();
    tkui_status preset_status = tkui_theme_from_preset(&theme, preset, mode);
    if (operation_status)
    {
        *operation_status = preset_status;
    }
    return theme;
}

/**
 * @brief Returns the built-in Sample sprite atlas for repeat buttons, toggle buttons and progress.
 * @return Descriptor by value with immutable 96-DPI PNG bytes and regions borrowed for the
 *     lifetime of the program.
 */
inline tkui_sprite_theme sample_sprite_theme() noexcept
{
    return tkui_sprite_theme_sample();
}

/**
 * @brief Returns the built-in Classic sprite atlas for the requested appearance.
 * @param dark True selects the dark atlas; false selects the light atlas.
 * @return Descriptor by value with immutable 192-DPI PNG bytes and regions borrowed for the
 *     lifetime of the program.
 */
inline tkui_sprite_theme classic_sprite_theme(bool dark) noexcept
{
    return tkui_sprite_theme_classic(dark);
}

/**
 * @brief Creates a high contrast theme based on system colors.
 * @return Pre-set colors, sizes and font settings.
 */
inline theme high_contrast_theme() noexcept
{
    tkui_theme theme;
    tkui_theme_high_contrast(&theme);
    return theme;
}

/* Wraps are declared in advance, as methods return references to other types of elements. */
class widget;
class event;
class column_layout;
class row_layout;
class tool_bar;
class grid_layout;
class form_layout;
class scroll_view;
class splitter;
class label;
class badge;
class button;
class repeat_button;
class hyperlink_button;
class drop_down_button;
class split_button;
class toggle_split_button;
class toggle_button;
class checkbox;
class toggle_switch;
class radio_button;
class edit_line;
class number_box;
class combo_box;
class list_view;
class list_box;
class tree_view;
class calendar;
class calendar_date_picker;
class date_picker;
class time_picker;
class breadcrumb_bar;
class tab_view;
class tab_view_item;
class slider;
class rating_control;
class progress_bar;
class progress_spinner;
class chart;
class picture_box;
class gif_animation;
class spacer;
class menu;
class menu_bar;

/**
 * @brief It has a snapshot of wchar_t text without dependency on the standard library.
 * @note size() does not include a terminating NUL. Empty text may be successful; bool and
 * status() distinguish it from an error. The screenshot lives independently of the window.
 */
class text_snapshot
{
    /** @brief The text's own memory; an empty snapshot may not allocate memory. */
    wchar_t *data_;
    /** @brief The number of wchar_t elements without a terminating NUL. */
    size_t size_;
    /** @brief Success of reading or reason for failure. */
    tkui_status status_;

    friend class widget;

    /**
     * @brief Clears the text and saves the reason for the failure.
     * @param operation_status The result code of the operation; TKUI_OK means success.
     * @return No return value.
     */
    void fail(tkui_status operation_status) noexcept
    {
        tkui_free(data_);
        data_ = nullptr;
        size_ = 0;
        status_ = operation_status;
    }

    /**
     * @brief First, it finds the text volume, then allocates memory and gets an independent copy.
     * @tparam Reader Read function size_t(wchar_t *, size_t), returning the capacity with a
     *     terminating NUL.
     * @param reader Function of requesting size and copying text; not saved after reading.
     * @param app Application to read error; nullptr leaves only the argument check.
     * @param widget Borrowing source text; nullptr means argument error.
     * @return An owning text snapshot. On failure, returns an empty snapshot with details in
     *     status().
     */
    template <class Reader>
    static text_snapshot read(Reader reader, tkui_app *app, tkui_widget *widget) noexcept
    {
        text_snapshot snapshot;
        if (!widget)
        {
            snapshot.fail(TKUI_ERROR_ARGUMENT);
            return snapshot;
        }
        const size_t required_capacity = reader(nullptr, 0);
        if (!required_capacity)
        {
            const tkui_status operation_status =
                app ? tkui_app_last_status(app) : TKUI_ERROR_ARGUMENT;
            snapshot.fail(operation_status == TKUI_OK ? TKUI_ERROR_ARGUMENT : operation_status);
            return snapshot;
        }
        /* Pre-multiplication check prevents byte overflow. */
        if (required_capacity > static_cast<size_t>(-1) / sizeof(wchar_t))
        {
            snapshot.fail(TKUI_ERROR_MEMORY);
            return snapshot;
        }
        snapshot.data_ = static_cast<wchar_t *>(tkui_alloc(required_capacity * sizeof(wchar_t)));
        if (!snapshot.data_)
        {
            snapshot.fail(TKUI_ERROR_MEMORY);
            return snapshot;
        }
        /* The second read receives the text after memory is allocated; the size is checked again. */
        const size_t reported_capacity = reader(snapshot.data_, required_capacity);
        if (!reported_capacity || reported_capacity > required_capacity)
        {
            const tkui_status operation_status =
                app ? tkui_app_last_status(app) : TKUI_ERROR_ARGUMENT;
            snapshot.fail(operation_status == TKUI_OK ? TKUI_ERROR_ARGUMENT : operation_status);
            return snapshot;
        }
        snapshot.size_ = reported_capacity - 1;
        return snapshot;
    }

public:
    /**
     * @brief Creates a successful blank text without allocating memory.
     * @return No return value.
     */
    text_snapshot() noexcept
        : data_(nullptr),
          size_(0),
          status_(TKUI_OK)
    {
    }

    /**
     * @brief Frees the memory associated with the snapshot.
     * @return No return value.
     */
    ~text_snapshot() noexcept
    {
        tkui_free(data_);
    }

    /**
     * @brief Forbids copying so that the same memory does not have two owners.
     * @param other Source of prohibited copying; the resource remains with the source object.
     * @return No value: operation is forbidden at compile.
     */
    text_snapshot(const text_snapshot &other) = delete;
    /**
     * @brief Forbids assigning a copy that would share ownership of the text memory.
     * @param other Source of prohibited copying; the resource remains with the source object.
     * @return No value: operation is forbidden at compile.
     */
    text_snapshot &operator=(const text_snapshot &other) = delete;

    /**
     * @brief Replaces text; the previous object becomes a successful blank snapshot.
     * @param other Source image; becomes a successful blank text after transfer.
     * @return No return value.
     */
    text_snapshot(text_snapshot &&other) noexcept
        : data_(other.data_),
          size_(other.size_),
          status_(other.status_)
    {
        other.data_ = nullptr;
        other.size_ = 0;
        other.status_ = TKUI_OK;
    }

    /**
     * @brief Releases the previous text and takes another snapshot memory.
     * @param other Source image; becomes a successful blank text after transfer.
     * @return Link to this object after transferring ownership; self-assertion preserves state.
     */
    text_snapshot &operator=(text_snapshot &&other) noexcept
    {
        if (this != &other)
        {
            tkui_free(data_);
            data_ = other.data_;
            size_ = other.size_;
            status_ = other.status_;
            other.data_ = nullptr;
            other.size_ = 0;
            other.status_ = TKUI_OK;
        }
        return *this;
    }

    /**
     * @brief Returns a string with a terminating NUL; an empty snapshot returns an empty string.
     * @return Borrowed string wchar_t with zero before the snapshot is modified or destroyed;
     *     for an empty snapshot L"".
     */
    const wchar_t *c_str() const noexcept
    {
        return data_ ? data_ : L"";
    }

    /**
     * @brief Returns the number of elements of wchar_t without a terminating NUL.
     * @return The number of wchar_t elements without a terminating NUL; 0 for an empty snapshot.
     */
    size_t size() const noexcept
    {
        return size_;
    }

    /**
     * @brief Checks for no text regardless of the reading result.
     * @return true if text is empty, otherwise false; read result is not checked.
     */
    bool empty() const noexcept
    {
        return size_ == 0;
    }

    /**
     * @brief Returns the result of a snapshot of text.
     * @return TKUI_OK on successful read or saved read or memory error code.
     */
    tkui_status status() const noexcept
    {
        return status_;
    }

    /**
     * @brief Tests for read success; a successful blank snapshot also returns true.
     * @return true if read successful, including empty text, otherwise false.
     */
    explicit operator bool() const noexcept
    {
        return status_ == TKUI_OK;
    }
};

namespace detail
{

/**
 * @brief Declares a basic representation of a component with its type verification.
 * @tparam Derived A specific component type for sequential configuration.
 * @tparam Kind The permitted type of the element.
 */
template <class Derived, tkui_widget_kind Kind>
class component_view;

/** @brief The width of the inner area of the new window in the given points. */
constexpr int default_window_width = 640;
/** @brief The height of the inner area of the new window in the given points. */
constexpr int default_window_height = 480;
/* HeapAlloc equalizes memory by 8 bytes on x86 and by 16 bytes on x64. */
constexpr size_t heap_alignment = 2 * sizeof(void *);

/*
 * A generalized handler is not tested for two types of events at once: its body may interfere with
 *     assembly.
 */
/**
 * @brief Selects the C event if the argument type does not point to an object event.
 * @tparam Argument The type of the single handler argument that determines the event
 *     representation.
 */
template <class Argument>
struct callback_argument
{
    /** @brief Event from the public C interface. */
    using type = tkui_event;
};

/** @brief Selects the object event for the event reference that is being modified. */
template <>
struct callback_argument<event &>
{
    /** @brief Presentation of the event with C++ methods. */
    using type = event;
};

/** @brief Selects an object event for the persistent reference to the event. */
template <>
struct callback_argument<const event &>
{
    /** @brief Presentation of the event with C++ methods. */
    using type = event;
};

/**
 * @brief Uses the C event when the handler type cannot be determined from a single function
 * declaration.
 * @tparam Signature The type of function or method that determines the event representation.
 */
template <class Signature>
struct callback_signature
{
    /** @brief Event from the public C interface. */
    using type = tkui_event;
};

/**
 * @brief Gets the event type from a single argument of a function or method.
 * @tparam Return The result type of the handler function; the result itself is not used when
 *     called.
 * @tparam Class The type of object that the handler call operator belongs to.
 * @tparam Argument The type of the single handler argument that determines the event
 *     representation.
 */
template <class Return, class Class, class Argument>
struct callback_signature<Return (Class::*)(Argument)> : callback_argument<Argument>
{
};

/**
 * @brief Gets the event type from a single argument of a function or method.
 * @tparam Return The result type of the handler function; the result itself is not used when
 *     called.
 * @tparam Class The type of object that the handler call operator belongs to.
 * @tparam Argument The type of the single handler argument that determines the event
 *     representation.
 */
template <class Return, class Class, class Argument>
struct callback_signature<Return (Class::*)(Argument) const> : callback_argument<Argument>
{
};

/**
 * @brief Gets the event type from a single argument of a function or method.
 * @tparam Return The result type of the handler function; the result itself is not used when
 *     called.
 * @tparam Class The type of object that the handler call operator belongs to.
 * @tparam Argument The type of the single handler argument that determines the event
 *     representation.
 */
template <class Return, class Class, class Argument>
struct callback_signature<Return (Class::*)(Argument) &> : callback_argument<Argument>
{
};

/**
 * @brief Gets the event type from a single argument of a function or method.
 * @tparam Return The result type of the handler function; the result itself is not used when
 *     called.
 * @tparam Class The type of object that the handler call operator belongs to.
 * @tparam Argument The type of the single handler argument that determines the event
 *     representation.
 */
template <class Return, class Class, class Argument>
struct callback_signature<Return (Class::*)(Argument) const &> : callback_argument<Argument>
{
};

/**
 * @brief Gets the event type from a single argument of a function or method.
 * @tparam Return The result type of the handler function; the result itself is not used when
 *     called.
 * @tparam Argument The type of the single handler argument that determines the event
 *     representation.
 */
template <class Return, class Argument>
struct callback_signature<Return (*)(Argument)> : callback_argument<Argument>
{
};

#if defined(__cpp_noexcept_function_type) && __cpp_noexcept_function_type >= 201510L
/**
 * @brief Gets the event type from a single argument of a function or method.
 * @tparam Return The result type of the handler function; the result itself is not used when
 *     called.
 * @tparam Class The type of object that the handler call operator belongs to.
 * @tparam Argument The type of the single handler argument that determines the event
 *     representation.
 */
template <class Return, class Class, class Argument>
struct callback_signature<Return (Class::*)(Argument) noexcept> : callback_argument<Argument>
{
};

/**
 * @brief Gets the event type from a single argument of a function or method.
 * @tparam Return The result type of the handler function; the result itself is not used when
 *     called.
 * @tparam Class The type of object that the handler call operator belongs to.
 * @tparam Argument The type of the single handler argument that determines the event
 *     representation.
 */
template <class Return, class Class, class Argument>
struct callback_signature<Return (Class::*)(Argument) const noexcept> : callback_argument<Argument>
{
};

/**
 * @brief Gets the event type from a single argument of a function or method.
 * @tparam Return The result type of the handler function; the result itself is not used when
 *     called.
 * @tparam Class The type of object that the handler call operator belongs to.
 * @tparam Argument The type of the single handler argument that determines the event
 *     representation.
 */
template <class Return, class Class, class Argument>
struct callback_signature<Return (Class::*)(Argument) & noexcept> : callback_argument<Argument>
{
};

/**
 * @brief Gets the event type from a single argument of a function or method.
 * @tparam Return The result type of the handler function; the result itself is not used when
 *     called.
 * @tparam Class The type of object that the handler call operator belongs to.
 * @tparam Argument The type of the single handler argument that determines the event
 *     representation.
 */
template <class Return, class Class, class Argument>
struct callback_signature<Return (Class::*)(Argument) const & noexcept>
    : callback_argument<Argument>
{
};

/**
 * @brief Gets the event type from a single argument of a function or method.
 * @tparam Return The result type of the handler function; the result itself is not used when
 *     called.
 * @tparam Argument The type of the single handler argument that determines the event
 *     representation.
 */
template <class Return, class Argument>
struct callback_signature<Return (*)(Argument) noexcept> : callback_argument<Argument>
{
};
#endif

/**
 * @brief Checks the object handler; checks for exceptions when called.
 * @tparam Callback Handler type; port, call, and destroy should not throw exceptions.
 */
template <class Callback>
struct callback_pointer
{
    /** @brief The exception prohibition is checked by the call expression. */
    static constexpr bool unchecked_noexcept = false;

    /**
     * @brief The object handler always exists after the store is created.
     * @param callback The handler to be audited; the object is borrowed unchanged and saved.
     * @return true for any created handler object.
     */
    static bool valid(const Callback &callback) noexcept
    {
        (void)callback;
        return true;
    }
};

/**
 * @brief Checks the pointer to the function and respects the noexcept rules of different versions
 *     of C++.
 * @tparam Return The result type of the handler function; the result itself is not used when
 *     called.
 * @tparam Argument The type of the single handler argument that determines the event
 *     representation.
 */
template <class Return, class Argument>
struct callback_pointer<Return (*)(Argument)>
{
    /* Before C++17 noexcept is lost in pointer type: caller code guarantee is in effect. */
#if defined(__cpp_noexcept_function_type) && __cpp_noexcept_function_type >= 201510L
    /** @brief The exception prohibition is checked by the call expression. */
    static constexpr bool unchecked_noexcept = false;
#else
    /** @brief In C++14, the exception prohibition for a function pointer is provided by the calling code. */
    static constexpr bool unchecked_noexcept = true;
#endif

    /**
     * @brief Rejects an empty pointer to a function.
     * @param callback The handler to be audited; the object is borrowed unchanged and saved.
     * @return true for a non-zero pointer to the function, otherwise false.
     */
    static bool valid(Return (*callback)(Argument)) noexcept
    {
        return callback != nullptr;
    }
};

#if defined(__cpp_noexcept_function_type) && __cpp_noexcept_function_type >= 201510L
/**
 * @brief Apply the same check to a pointer to a function that does not explicitly throw exceptions.
 * @tparam Return The result type of the handler function; the result itself is not used when
 *     called.
 * @tparam Argument The type of the single handler argument that determines the event
 *     representation.
 */
template <class Return, class Argument>
struct callback_pointer<Return (*)(Argument) noexcept> : callback_pointer<Return (*)(Argument)>
{
};
#endif

/**
 * @brief Gets the event type from the object handler call operator.
 * @tparam Callback Handler type; port, call, and destroy should not throw exceptions.
 * @param priority The overload priority label; zero selects the call operator check.
 * @return Service type with the selected event view; used only when outputting types.
 */
template <class Callback>
auto callback_type(int priority) -> callback_signature<decltype(&Callback::operator())>;

/**
 * @brief Gets the event type from the function pointer or selects the C event.
 * @tparam Callback Handler type; port, call, and destroy should not throw exceptions.
 * @param ... A backup tag that takes an argument if the main overload is unavailable.
 * @return Service type with the selected event view; used only when outputting types.
 */
template <class Callback>
auto callback_type(...) -> callback_signature<Callback>;

/**
 * @brief Checks for exception denial and passes the object representation of the event to the
 *     handler.
 * @tparam Callback Handler type; port, call, and destroy should not throw exceptions.
 * @param callback A saved handler without exceptions; called with the selected event view.
 * @param native The original modifiable event; available only until the handler is finished.
 * @param app Borrowed application; must exist longer than the link or handler being created.
 * @param event_tag Unused event type tag for override selection; nullptr is passed.
 * @return No return value.
 */
template <class Callback>
void invoke_callback(Callback &callback,
                     tkui_event *native,
                     tkui_app *app,
                     event *event_tag) noexcept;

/**
 * @brief Announces the transmission of the source event C to the handler.
 * @tparam Callback Handler type; port, call, and destroy should not throw exceptions.
 * @param callback A saved handler without exceptions; called with the selected event view.
 * @param native The original modifiable event; available only until the handler is finished.
 * @param app Borrowed application; must exist longer than the link or handler being created.
 * @param event_tag Unused event type tag for override selection; nullptr is passed.
 * @return No return value.
 */
template <class Callback>
void invoke_callback(Callback &callback,
                     tkui_event *native,
                     tkui_app *app,
                     tkui_event *event_tag) noexcept;

/**
 * @brief Stores the event handler with the data it captures.
 * @tparam Callback The type of handler that does not throw exceptions.
 * @tparam Event The type of the event to be passed: event or the source tkui_event.
 */
template <class Callback, class Event>
struct callback_holder
{
    /** @brief A saved handler with its own data. */
    Callback callback_function;
    /** @brief An application to refer to the event source. */
    tkui_app *application_handle;

    /**
     * @brief Frees processor memory through the operating system.
     * @param memory Memory allocated by tkui_alloc.
     * @note The MSVC compiler can call this function from its destroy code, even when destroy()
     * explicitly calls a destructor.
     * @return No return value.
     */
    static void operator delete(void *memory) noexcept
    {
        tkui_free(memory);
    }

    /**
     * @brief Moves the handler and its captured data to the repository.
     * @param function A handler that passes its state without exceptions.
     * @param application Borrowed application; must exist longer than the link or handler being
     *     created.
     * @return No return value.
     */
    explicit callback_holder(Callback &&function, tkui_app *application) noexcept
        : callback_function(static_cast<Callback &&>(function)),
          application_handle(application)
    {
    }

    /**
     * @brief Passes the event to the saved handler.
     * @param event An event that the handler can modify.
     * @param context A pointer to the handler store.
     * @return No return value.
     */
    static void invoke(tkui_event *event, void *context) noexcept
    {
        callback_holder *holder = static_cast<callback_holder *>(context);
        invoke_callback(holder->callback_function,
                        event,
                        holder->application_handle,
                        static_cast<Event *>(nullptr));
    }

    /**
     * @brief Destroys the processor, its data, and the memory they occupy.
     * @param context A pointer to a repository created in tkui_alloc.
     * @return No return value.
     */
    static void destroy(void *context) noexcept
    {
        callback_holder *holder = static_cast<callback_holder *>(context);
        holder->~callback_holder();
        tkui_free(holder);
    }
};

} /* The namespace detail. */

/**
 * @brief A reference to an element that does not own the element itself.
 * @note Copying preserves a reference to the same element. The reference is lost when the
 * window is destroyed. The handler data is released when it is replaced, deleted, or the window
 * is destroyed. A persistent reference allows the element to be modified. Configuration methods
 * return a reference by value, so the result of successive calls can be saved.
 */
class widget
{
    /** @brief Borrowed element; its lifetime is limited by the window. */
    tkui_widget *handle_;
    /** @brief An application for reading errors and reporting events. */
    tkui_app *app_;
    /** @brief The first error saved when setting up this link. */
    mutable tkui_status status_;

    template <class Derived, tkui_widget_kind Kind>
    friend class detail::component_view;
    friend class application;
    friend class window;

    /**
     * @brief Keeps the reference if the type matches; otherwise returns an empty reference with an
     *     error.
     * @param expected_kind The required element type for the reference being checked.
     * @return Copy of the source link when matching type or empty link with TKUI_ERROR_ARGUMENT.
     */
    widget checked(tkui_widget_kind expected_kind) const noexcept
    {
        const tkui_widget_kind actual_kind = tkui_get_kind(handle_);
        if (handle_ && actual_kind == expected_kind)
        {
            return *this;
        }

        widget checked_view(nullptr, app_);
        if (status_ != TKUI_OK)
        {
            checked_view.status_ = status_;
        }
        else if (handle_ && actual_kind == TKUI_KIND_INVALID && app_)
        {
            tkui_get_id(handle_);
            const tkui_status operation_status = tkui_app_last_status(app_);
            checked_view.status_ =
                operation_status == TKUI_OK ? TKUI_ERROR_ARGUMENT : operation_status;
        }
        return checked_view;
    }

    /**
     * @brief Checks whether the widget kind uses the shared list row API.
     * @param control_kind Kind returned by the lifetime and thread check for the current call.
     * @return True for ListBox or ListView.
     */
    static bool is_list_kind(tkui_widget_kind control_kind) noexcept
    {
        return control_kind == TKUI_LIST_BOX || control_kind == TKUI_LIST_VIEW;
    }

    /**
     * @brief Remembers the first error in the sequence.
     * @param operation_status The result of the next action.
     * @return No return value.
     */
    void remember_status(tkui_status operation_status) const noexcept
    {
        /* The error is for this copy of the wrapper; other references to the element have their own status_. */
        if (status_ == TKUI_OK)
        {
            status_ = operation_status;
        }
    }

    /**
     * @brief Creates a reference to a child element and transfers the error information to it.
     * @param handle The created element or nullptr on failure.
     * @return A link with the result of the creation or with a previously remembered error.
     */
    widget child(tkui_widget *handle) const noexcept
    {
        widget view(handle, app_);
        if (status_ != TKUI_OK)
        {
            view.status_ = status_;
        }
        else if (!handle && app_)
        {
            view.status_ = tkui_app_last_status(app_);
            if (view.status_ == TKUI_OK)
            {
                view.status_ = TKUI_ERROR_ARGUMENT;
            }
        }
        return view;
    }

    /**
     * @brief Creates a handler store and passes it to the element only after the assignment is
     * successful.
     * @tparam Callback Handler type; port, call, and destroy should not throw exceptions.
     * @tparam Event The type of the event to be passed: event or the source tkui_event.
     * @param callback An exception-free handler; when assigned, its state is transferred to the
     *     item store.
     * @param event_tag Unused event type tag for overload selection; passed
     *     nullptr.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    template <class Callback, class Event>
    widget bind(Callback callback, Event *event_tag) const noexcept
    {
        (void)event_tag;
        static_assert(noexcept(Callback(static_cast<Callback &&>(callback))),
                      "Tactik callback captures must be nothrow movable");
        static_assert(noexcept(callback.~Callback()),
                      "Tactik callback captures must have nothrow destructors");
        using holder = detail::callback_holder<Callback, Event>;
        static_assert(alignof(holder) <= detail::heap_alignment,
                      "Tactik callback captures exceed the OS heap alignment");
        if (!detail::callback_pointer<Callback>::valid(callback))
        {
            remember_status(TKUI_ERROR_ARGUMENT);
            return *this;
        }
        void *memory = tkui_alloc(sizeof(holder));
        if (!memory)
        {
            remember_status(TKUI_ERROR_MEMORY);
            return *this;
        }
        holder *binding = new (memory) holder(static_cast<Callback &&>(callback), app_);
        /* When successfully assigned, the element assumes the responsibility to release the handler. */
        tkui_status operation_status =
            tkui_on_event(handle_, &holder::invoke, binding, &holder::destroy);
        if (operation_status != TKUI_OK)
        {
            holder::destroy(binding);
        }
        remember_status(operation_status);
        return *this;
    }

public:
    /**
     * @brief Creates a reference to an existing element.
     * @param handle Element or nullptr for empty reference.
     * @param app An application to get errors in creating child items.
     * @return No return value.
     */
    explicit widget(tkui_widget *handle = nullptr, tkui_app *app = nullptr) noexcept
        : handle_(handle),
          app_(app),
          status_(handle ? TKUI_OK : TKUI_ERROR_ARGUMENT)
    {
    }

    /**
     * @brief Returns an element to call C functions.
     * @return A pointer to an item without transferring ownership.
     */
    tkui_widget *get() const noexcept
    {
        return handle_;
    }

    /**
     * @brief Borrows the top-level SDL window without transferring ownership.
     * @return SDL_Window* for a window or nullptr for a virtual component/error.
     */
    void *native_handle() const noexcept
    {
        return tkui_native_handle(handle_);
    }

    /**
     * @brief Returns the type of the element or TKUI_KIND_INVALID for an empty reference.
     * @return Widget kind, or TKUI_KIND_INVALID for a missing or deleted widget.
     */
    tkui_widget_kind kind() const noexcept
    {
        return tkui_get_kind(handle_);
    }

    /**
     * @brief Returns the identifier of the element; it operates within the application.
     * @return The identifier is either TKUI_WIDGET_ID_NONE when nullptr, closed component or
     *     foreign stream.
     */
    widget_id id() const noexcept
    {
        return tkui_get_id(handle_);
    }

    /**
     * @brief Looks for itself or a child by identifier; absence returns an empty link.
     * @param id An unchangeable identifier of an item within the application.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    widget find(widget_id id) const noexcept
    {
        return child(tkui_find_widget(handle_, id));
    }

    /**
     * @brief Checks the type of the found element and returns the specific component.
     * @tparam Component Target component type with component_kind constant and element type
     *     check.
     * @param id An unchangeable identifier of an item within the application.
     * @return A non-owning reference of the requested kind. Returns an empty reference with an
     *     error if the widget is missing or has a different kind.
     */
    template <class Component>
    Component find(widget_id id) const noexcept;

    /**
     * @brief Transforms a reference with type check; mismatch returns an argument error.
     * @tparam Component Target component type with component_kind constant and element type
     *     check.
     * @return A non-owning reference of the requested kind. Returns an empty reference with an
     *     error if the widget is missing or has a different kind.
     */
    template <class Component>
    Component as() const noexcept;

    /**
     * @brief Checks whether a reference contains a pointer to an element.
     * @return true for non-empty reference; the element lifetime is not checked separately.
     */
    explicit operator bool() const noexcept
    {
        return handle_ != nullptr;
    }

    /**
     * @brief Returns the first error stored.
     * @return Error code or TKUI_OK.
     * @note C functions without a returned result do not change this code.
     */
    tkui_status status() const noexcept
    {
        return status_;
    }

    /**
     * @brief Discards the saved error.
     * @note An empty reference stores the result TKUI_ERROR_ARGUMENT.
     * @return No return value.
     */
    void clear_status() const noexcept
    {
        status_ = handle_ ? TKUI_OK : TKUI_ERROR_ARGUMENT;
    }

    /**
     * @brief Creates a child of the selected type without referring to the C interface.
     * @param kind The type of child to create.
     * @param text NUL-terminated wchar_t text, copied by the widget. An empty string clears the
     *     caption.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    widget create(tkui_widget_kind kind, const wchar_t *text = L"") const noexcept
    {
        return child(tkui_create(handle_, kind, text));
    }

    /**
     * @brief Creates a child component with UTF-8 text in this container.
     * @param kind The type of child component allowed for this container.
     * @param text The UTF-8 string to be copied with a terminating NUL; nullptr is not allowed.
     * @return The borrowed reference is either empty on failure. status() preserves the first
     *     parent error or the factory failure cause if the parent knows the application.
     */
    widget create_utf8(tkui_widget_kind kind, const char *text = "") const noexcept
    {
        return child(tkui_create_utf8(handle_, kind, text));
    }

    /**
     * @brief Creates a component with UTF-8 text and returns a link of the selected type.
     * @tparam Component Wraps the child component with the component_kind constant.
     * @param text The UTF-8 string to be copied with a terminating NUL; nullptr is not allowed.
     * @return Borrowed typed reference with create_utf8 result or empty on failure.
     */
    template <class Component>
    Component create_utf8(const char *text = "") const noexcept
    {
        return Component(create_utf8(Component::component_kind, text));
    }

    /**
     * @brief Creates a child area that places items from top to bottom.
     * @return A reference to the created scope with the result of the action.
     */
    tactik::column_layout column_layout() const noexcept;

    /**
     * @brief Creates a child area that places items from left to right.
     * @return A reference to the created scope with the result of the action.
     */
    tactik::row_layout row_layout() const noexcept;

    /**
     * @brief Creates a child horizontal command bar with an overflow menu.
     * @return A non-owning reference to the new panel, or an empty reference with the error
     *     available from status().
     */
    tactik::tool_bar tool_bar() const noexcept;

    /**
     * @brief Adds a decorative separator between the commands on this toolbar.
     * @return A non-owning reference to the TKUI_SPACER separator, or an empty reference carrying
     *     the error.
     */
    widget tool_bar_add_separator() const noexcept
    {
        return child(tkui_tool_bar_add_separator(handle_));
    }

    /**
     * @brief Changes the move rule for a button that is directly associated with a toolbar.
     * @param value AS_NEEDED, NEVER or ALWAYS; not allowed for separator and external button.
     * @return Copy the link to the same button with the first saved configuration error.
     */
    widget tool_bar_item_overflow(tkui_tool_bar_overflow value) const noexcept
    {
        remember_status(tkui_tool_bar_set_item_overflow(handle_, value));
        return *this;
    }

    /**
     * @brief Reads the toolbar button direct move rule.
     * @return AS_NEEDED, NEVER or ALWAYS; AS_NEEDED on argument or thread error.
     */
    tkui_tool_bar_overflow tool_bar_item_overflow() const noexcept
    {
        return tkui_tool_bar_get_item_overflow(handle_);
    }

    /**
     * @brief Reads the number of panel commands moved to the menu when last placed.
     * @return A non-negative number of commands without separators; 0 for empty panel or error.
     */
    int tool_bar_overflow_count() const noexcept
    {
        return tkui_tool_bar_get_overflow_count(handle_);
    }

    /**
     * @brief Returns a service button of the overflow menu without transferring ownership.
     * @return A borrowed button link or an empty link with an error reason.
     * @note The button belongs to the panel; its visibility and positioning are controlled by
     * the panel itself. The handler is reserved by the panel; the link is for hint and
     * accessibility.
     */
    tactik::button tool_bar_overflow_button() const noexcept;

    /**
     * @brief Opens the overflow menu of the available visible toolbar.
     * @return Copy the link to the same panel with the first saved open error.
     */
    widget tool_bar_show_overflow() const noexcept
    {
        remember_status(tkui_tool_bar_show_overflow(handle_));
        return *this;
    }

    /**
     * @brief Creates a child grid with rows and columns by content.
     * @param rows Number of rows 1..1024; product of rows and columns not more than 65536.
     * @param columns Number of columns 1..1024; product of rows and columns not more than 65536.
     * @return A non-owning reference to the grid, or an empty reference with the error available
     *     from status().
     */
    tactik::grid_layout grid_layout(int rows, int columns) const noexcept;

    /**
     * @brief Creates a form with content caption columns and expandable fields.
     * @param rows Number of rows 1..1024; parent retains ownership of the created form.
     * @return A non-owning reference to the form, or an empty reference with the error available
     *     from status().
     */
    tactik::form_layout form_layout(int rows) const noexcept;

    /**
     * @brief Creates a container for two areas with a separator and keyboard focus.
     * @param value TKUI_HORIZONTAL positions the areas from left to right, TKUI_VERTICAL from top
     *     to bottom.
     * @return A non-owning reference to the container, or an empty reference with the error
     *     available from status().
     */
    tactik::splitter splitter(tkui_orientation value = TKUI_HORIZONTAL) const noexcept;

    /**
     * @brief Changes the axis of the areas without the TKUI_CHANGE event.
     * @param value TKUI_HORIZONTAL or TKUI_VERTICAL; other values are ignored.
     * @return This is the first error link; incorrect configuration does not change the state.
     */
    widget splitter_orientation(tkui_orientation value) const noexcept
    {
        remember_status(tkui_splitter_set_orientation(handle_, value));
        return *this;
    }

    /**
     * @brief Reads the axis of the areas.
     * @return TKUI_HORIZONTAL or TKUI_VERTICAL; if error TKUI_HORIZONTAL.
     */
    tkui_orientation splitter_orientation() const noexcept
    {
        return tkui_splitter_get_orientation(handle_);
    }

    /**
     * @brief Specifies the requested size of the first area without user events.
     * @param value Size 0..32767 DIP or TKUI_AUTO for equally dividing the available space.
     * @return This is the first error reference; an incorrect value retains the previous
     *     configuration.
     */
    widget splitter_position(int value) const noexcept
    {
        remember_status(tkui_splitter_set_position(handle_, value));
        return *this;
    }

    /**
     * @brief Reads the requested size of the first area up to the layout limits.
     * @return Size 0..32767 DIP or TKUI_AUTO; if error TKUI_AUTO.
     */
    int splitter_position() const noexcept
    {
        return tkui_splitter_get_position(handle_);
    }

    /**
     * @brief Reads the actual size of the first visible area after layout constraints.
     * @return Non-negative size in DIP or 0 in case of access error.
     */
    int splitter_actual_position() const noexcept
    {
        return tkui_splitter_get_actual_position(handle_);
    }

    /**
     * @brief Atomarly specifies the minimum size of two regions along the split axis.
     * @param first The minimum of the first region is 0..32767 DIP, complementing the minimum of
     *     its component.
     * @param second The minimum of the second region is 0..32767 DIP, complementing the minimum of
     *     its component.
     * @return This reference has the first error; unacceptable minimums do not change the state.
     */
    widget splitter_minimum_sizes(int first, int second) const noexcept
    {
        remember_status(tkui_splitter_set_minimum_sizes(handle_, first, second));
        return *this;
    }

    /**
     * @brief Reads the saved minimum of one area.
     * @param pane Range index: 0 for the first, 1 for the second; other values are not allowed.
     * @return Non-negative minimum in DIP or 0 in error; child minimum not included.
     */
    int splitter_minimum_size(int pane) const noexcept
    {
        return tkui_splitter_get_minimum_size(handle_, pane);
    }

    /**
     * @brief Changes the thickness of the interactive separator without user events.
     * @param value Thickness 1..64 DIP; initial value equals 8 DIP.
     * @return This is the first error reference; an invalid value does not change the width.
     */
    widget splitter_thickness(int value) const noexcept
    {
        remember_status(tkui_splitter_set_thickness(handle_, value));
        return *this;
    }

    /**
     * @brief Reads the thickness of the interactive separator.
     * @return Thickness 1..64 DIP or 0 in case of access error.
     */
    int splitter_thickness() const noexcept
    {
        return tkui_splitter_get_thickness(handle_);
    }

    /**
     * @brief Changes the number of rows and columns while maintaining the allowed spacing and
     *     sizes.
     * @param rows Number of rows 1..1024; product of rows and columns not more than 65536.
     * @param columns Number of columns 1..1024; form must have 2.
     * @return This is the first error reference; the incompatible reduction does not change the
     *     grid.
     */
    widget grid_dimensions(int rows, int columns) const noexcept
    {
        remember_status(tkui_grid_set_dimensions(handle_, rows, columns));
        return *this;
    }

    /**
     * @brief Reads the number of rows in a grid or form.
     * @return The number of rows is either 0 for a broken link, a foreign stream or an incorrect
     *     view.
     */
    int grid_rows() const noexcept
    {
        return tkui_grid_get_rows(handle_);
    }

    /**
     * @brief Reads the number of columns in a grid or form.
     * @return The number of columns or 0 for broken link, foreign thread or incorrect view.
     */
    int grid_columns() const noexcept
    {
        return tkui_grid_get_columns(handle_);
    }

    /**
     * @brief Specifies the height rule for the grid or form row.
     * @param row Index an existing string from zero.
     * @param track Copy rule: size 0..16000 DIP, TKUI_AUTO or TKUI_FILL, min_size 0..16000 DIP;
     *     weight 0..1024 only for TKUI_FILL, otherwise 0.
     * @return This is the first error reference; the error rule does not change the string.
     */
    widget grid_row(int row, const tkui_grid_track &track) const noexcept
    {
        remember_status(tkui_grid_set_row(handle_, row, &track));
        return *this;
    }

    /**
     * @brief Reads an independent copy of the row height rule.
     * @param row Index an existing string from zero.
     * @param track The output structure; the previous value is retained in case of error.
     * @return TKUI_OK or error, also saved in status().
     */
    tkui_status get_grid_row(int row, tkui_grid_track &track) const noexcept
    {
        const tkui_status operation_status = tkui_grid_get_row(handle_, row, &track);
        remember_status(operation_status);
        return operation_status;
    }

    /**
     * @brief Specifies the column width rule for the grid or form.
     * @param column Index an existing column from zero.
     * @param track Copy rule: size 0..16000 DIP, TKUI_AUTO or TKUI_FILL, min_size 0..16000 DIP;
     *     weight 0..1024 only for TKUI_FILL, otherwise 0.
     * @return This is the reference with the first error; the error rule does not change the
     *     column.
     */
    widget grid_column(int column, const tkui_grid_track &track) const noexcept
    {
        remember_status(tkui_grid_set_column(handle_, column, &track));
        return *this;
    }

    /**
     * @brief Reads an independent copy of the column width rule.
     * @param column Index an existing column from zero.
     * @param track The output structure; the previous value is retained in case of error.
     * @return TKUI_OK or error, also saved in status().
     */
    tkui_status get_grid_column(int column, tkui_grid_track &track) const noexcept
    {
        const tkui_status operation_status = tkui_grid_get_column(handle_, column, &track);
        remember_status(operation_status);
        return operation_status;
    }

    /**
     * @brief Explicit placement of the element in a free area of the parent grid or form.
     * @param row Index of the first row from zero within the parent grid.
     * @param column The index of the first column from zero within the parent grid.
     * @param row_span A positive number of rows to be used without going outside the grid.
     * @param column_span A positive number of columns to be occupied without going outside the
     *     grid.
     * @return This link has a first error; intersection of explicit areas is rejected.
     */
    widget grid_cell(int row, int column, int row_span = 1, int column_span = 1) const noexcept
    {
        remember_status(tkui_grid_set_cell(handle_, row, column, row_span, column_span));
        return *this;
    }

    /**
     * @brief Returns the item to the automatic selection of the free parent cell.
     * @return This is the reference with the first error; the element must be a direct child of the
     *     grid or form.
     */
    widget clear_grid_cell() const noexcept
    {
        remember_status(tkui_grid_clear_cell(handle_));
        return *this;
    }

    /**
     * @brief Reads the explicit placement of the element without changing the outputs on error.
     * @param row The output index of the first row or -1 if auto-selected.
     * @param column The output index of the first column or -1 if auto-selected.
     * @param row_span Default number of rows; 1 if auto-selected.
     * @param column_span Default number of columns; 1 if auto-selected.
     * @return TKUI_OK or error, also saved in status().
     */
    tkui_status get_grid_cell(int &row, int &column, int &row_span, int &column_span) const noexcept
    {
        const tkui_status operation_status =
            tkui_grid_get_cell(handle_, &row, &column, &row_span, &column_span);
        remember_status(operation_status);
        return operation_status;
    }

    /**
     * @brief Assigns a caption and field to two columns of a form row simultaneously.
     * @param row Index an existing form string from zero.
     * @param label Nonempty, non-owning reference to a direct child of this form.
     * @param field A non-empty reference to another direct descendant of the form; ownership is not
     *     transferred.
     * @return This is the first error link; if rejected, both previous placements are retained.
     */
    widget form_row(int row, widget label, widget field) const noexcept
    {
        remember_status(tkui_form_set_row(handle_, row, label.get(), field.get()));
        return *this;
    }

    /**
     * @brief Creates a child vertical container with scroll along both axes.
     * @return A non-owning reference to the new container, or an empty reference with the error
     *     available from status().
     */
    tactik::scroll_view scroll_view() const noexcept;

    /**
     * @brief Specifies the allowed scroll axes without the TKUI_CHANGE event.
     * @param horizontal true allows horizontal scrolling, false disables it.
     * @param vertical true allows vertical scrolling, false disables it.
     * @return A copy of the reference to the same container with the first saved configuration
     *     error.
     */
    widget scroll_axes(bool horizontal, bool vertical) const noexcept
    {
        remember_status(tkui_scroll_view_set_axes(handle_, horizontal ? 1 : 0, vertical ? 1 : 0));
        return *this;
    }

    /**
     * @brief Reads the allowed scroll axes; if error occurs, the output values are saved.
     * @param[out] horizontal The link to the horizontal scroll attribute.
     * @param[out] vertical A reference to the vertical scroll attribute.
     * @return TKUI_OK on success or error code, also stored in status().
     */
    tkui_status get_scroll_axes(bool &horizontal, bool &vertical) const noexcept
    {
        int horizontal_value = 0;
        int vertical_value = 0;
        const tkui_status operation_status =
            tkui_scroll_view_get_axes(handle_, &horizontal_value, &vertical_value);
        remember_status(operation_status);
        if (operation_status == TKUI_OK)
        {
            horizontal = horizontal_value != 0;
            vertical = vertical_value != 0;
        }
        return operation_status;
    }

    /**
     * @brief Changes the scroll offset immediately without the TKUI_CHANGE event.
     * @param x Non-negative horizontal displacement at the points, limited by a range.
     * @param y Non-negative vertical displacement at the points, limited by a range.
     * @return A copy of the reference to the same container with the first saved configuration
     *     error.
     */
    widget scroll_offset(int x, int y) const noexcept
    {
        remember_status(tkui_scroll_view_set_offset(handle_, x, y));
        return *this;
    }

    /**
     * @brief Reads the current scroll offset at the point.
     * @param[out] x A link to the horizontal offset from the beginning of the content.
     * @param[out] y A reference for the vertical offset from the beginning of the content.
     * @return TKUI_OK on success or error code, also stored in status().
     */
    tkui_status get_scroll_offset(int &x, int &y) const noexcept
    {
        const tkui_status operation_status = tkui_scroll_view_get_offset(handle_, &x, &y);
        remember_status(operation_status);
        return operation_status;
    }

    /**
     * @brief Reads the size of the contents together with the internal indents in the pointer
     *     points.
     * @param[out] width A reference to the width of the content.
     * @param[out] height The height of the content.
     * @return TKUI_OK on success or error code, also stored in status().
     */
    tkui_status scroll_content_size(int &width, int &height) const noexcept
    {
        const tkui_status operation_status =
            tkui_scroll_view_get_content_size(handle_, &width, &height);
        remember_status(operation_status);
        return operation_status;
    }

    /**
     * @brief Minimally scrolls the container, immediately showing the child without TKUI_CHANGE.
     * @param child Non-owning reference to a visible descendant in the layout. The container itself
     *     is invalid here.
     * @return A copy of the reference to the same container with the first saved configuration
     *     error.
     */
    widget scroll_into_view(widget child) const noexcept
    {
        remember_status(tkui_scroll_view_scroll_into_view(handle_, child.get()));
        return *this;
    }

    /**
     * @brief Creates a tab area with independent content.
     * @return A non-owning reference to the new child, or an empty reference with the error
     *     available from
     *     status().
     */
    tactik::tab_view tab_view() const noexcept;

    /**
     * @brief Adds a tab and returns its content container.
     * @param header The copyable wchar_t header with a terminating NUL.
     * @return A non-owning reference to the new child, or an empty reference with the error
     *     available from
     *     status().
     */
    tactik::tab_view_item add_tab(const wchar_t *header) const noexcept;

    /**
     * @brief Adds a tab with a UTF-8 title.
     * @param header The copy string is UTF-8 with zero, nullptr is not allowed.
     * @return A non-owning reference to the tab, or an empty reference with the error available
     *     from status().
     */
    tactik::tab_view_item add_tab_utf8(const char *header) const noexcept;

    /**
     * @brief Returns a tab by its current index.
     * @param index Tab index from zero.
     * @return A non-owning reference of the corresponding kind, or an empty reference if the widget
     *     is missing or an error occurs.
     */
    tactik::tab_view_item tab_item(int index) const noexcept;

    /**
     * @brief Moves the tab with its contents.
     * @param from The initial tab index from zero.
     * @param to The end index of the tab from zero.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    widget move_item(int from, int to) const noexcept
    {
        remember_status(tkui_tab_view_move_item(handle_, from, to));
        return *this;
    }

    /**
     * @brief Reads the width mode of tab headers.
     * @return Distribution of header width; if EQUAL is not set.
     */
    tkui_tab_width_mode tab_width_mode() const noexcept
    {
        return tkui_tab_view_get_tab_width_mode(handle_);
    }

    /**
     * @brief Selects the width mode for tab headers.
     * @param mode The way the width of tab headers is distributed.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    widget tab_width_mode(tkui_tab_width_mode mode) const noexcept
    {
        remember_status(tkui_tab_view_set_tab_width_mode(handle_, mode));
        return *this;
    }

    /**
     * @brief Displays the New Tab Request button.
     * @param visible true shows the add tab button, false hides it.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    widget add_button_visible(bool visible) const noexcept
    {
        remember_status(tkui_tab_view_set_add_button_visible(handle_, visible ? 1 : 0));
        return *this;
    }

    /**
     * @brief Checks the visibility of the New Tab Request button.
     * @return Indicates the visibility of the add button; false if error.
     */
    bool add_button_visible() const noexcept
    {
        return tkui_tab_view_get_add_button_visible(handle_) != 0;
    }

    /**
     * @brief Allows the user to drag tabs to change their order.
     * @param enabled true allows tab switching with the mouse, false disables it.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    widget can_reorder(bool enabled) const noexcept
    {
        remember_status(tkui_tab_view_set_can_reorder(handle_, enabled ? 1 : 0));
        return *this;
    }

    /**
     * @brief Tests the ability to drag tabs.
     * @return Allow tab drag; false if not set.
     */
    bool can_reorder() const noexcept
    {
        return tkui_tab_view_get_can_reorder(handle_) != 0;
    }

    /**
     * @brief Shows a button to close a separate tab.
     * @param enabled true allows closing tabs with the button and Ctrl+F4, false disables.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    widget closable(bool enabled) const noexcept
    {
        remember_status(tkui_tab_view_item_set_closable(handle_, enabled ? 1 : 0));
        return *this;
    }

    /**
     * @brief Checks for a button to close a separate tab.
     * @return Allow tab closure; false on error.
     */
    bool closable() const noexcept
    {
        return tkui_tab_view_item_get_closable(handle_) != 0;
    }

    /**
     * @brief Specifies the character to copy before the tab title.
     * @param value The wchar_t string to be copied with a terminating NUL; an empty string removes
     *     the caption.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    widget icon_text(const wchar_t *value) const noexcept
    {
        remember_status(tkui_tab_view_item_set_icon_text(handle_, value));
        return *this;
    }

    /**
     * @brief Reads a tab character; size includes a terminating NUL.
     * @param buffer Destination wchar_t buffer, or nullptr to query the required capacity.
     * @param capacity Buffer capacity in wchar_t elements, including room for the terminator.
     * @return Required number of wchar_t elements, including the terminator, or 0 on error.
     */
    size_t get_icon_text(wchar_t *buffer = nullptr, size_t capacity = 0) const noexcept
    {
        return tkui_tab_view_item_get_icon_text(handle_, buffer, capacity);
    }

    /**
     * @brief Reads an independent snapshot of the tab symbol.
     * @return An owning text snapshot. On failure, returns an empty snapshot with details in
     *     status().
     */
    tactik::text_snapshot icon_text() const noexcept
    {
        auto snapshot = tactik::text_snapshot::read(
            /**
             * @brief Adapts the reading of the tab symbol for an independent snapshot.
             * @param buffer The wchar_t; nullptr buffer requests the size without copying.
             * @param capacity The number of wchar_t elements in the buffer with space for the
             *     terminating NUL.
             * @return The required number of wchar_t elements with a terminating NUL or 0 on
             *     error; the insufficient buffer is not changed.
             */
            [this](wchar_t *buffer, size_t capacity) noexcept
            {
                return get_icon_text(buffer, capacity);
            },
            app_,
            handle_);
        remember_status(snapshot.status());
        return snapshot;
    }

    /**
     * @brief Creates a child text entry.
     * @param text Text in Unicode encoding (wchar_t).
     * @return A link to the result of the creation.
     */
    tactik::label label(const wchar_t *text) const noexcept;

    /**
     * @brief Creates a child rounded tag with a single line of text centered.
     * @param text Text in Unicode encoding (wchar_t).
     * @return A link to the result tag.
     * @note Colors and sizes are changed via style(); the tag does not accept input.
     */
    tactik::badge badge(const wchar_t *text) const noexcept;

    /**
     * @brief Creates a child button.
     * @param text The button text in Unicode (wchar_t).
     * @return A link to the button with the result of the creation.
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
     * @brief Selects whether the button is accented or neutral.
     * @param variant PRIMARY, SECONDARY or SUBTLE.
     * @return This is a link with the configuration result.
     */
    widget button_variant(tkui_button_variant variant) const noexcept
    {
        remember_status(tkui_button_set_variant(handle_, variant));
        return *this;
    }

    /**
     * @brief Reads the button layout.
     * @return The button layout option; returns PRIMARY on error.
     */
    tkui_button_variant button_variant() const noexcept
    {
        return tkui_button_get_variant(handle_);
    }

    /**
     * @brief Loads the first frame of the button image from the file.
     * @param path Non-empty path wchar_t; file is closed before return.
     * @return This is a link with the first error saved; the previous image lives on the read
     *     error.
     */
    widget button_image_file(const wchar_t *path) const noexcept
    {
        remember_status(tkui_button_load_file(handle_, path));
        return *this;
    }

    /**
     * @brief Decodes the first frame of the button image from memory.
     * @param data Not NULL; borrowed-to-return encoded data.
     * @param size Size of data in bytes, 1..INT_MAX.
     * @return This is a link with the first error saved; the original URL is not saved.
     */
    widget button_image_memory(const void *data, size_t size) const noexcept
    {
        remember_status(tkui_button_load_memory(handle_, data, size));
        return *this;
    }

    /**
     * @brief Loads the PE image of the button; Linux returns UNSUPPORTED, ICO not supported.
     * @param module Borrowed HMODULE; nullptr selects an executable.
     * @param name A non-empty wchar_t or MAKEINTRESOURCEW name; nullptr is not allowed.
     * @param type Non-empty type wchar_t or MAKEINTRESOURCEW; nullptr selects RT_RCDATA.
     * @return This is a link with a saved first error; the resource is not saved.
     */
    widget button_image_resource(void *module,
                                 const wchar_t *name,
                                 const wchar_t *type = nullptr) const noexcept
    {
        remember_status(tkui_button_load_resource(handle_, module, name, type));
        return *this;
    }

    /**
     * @brief Releases the button image, saving its placement settings.
     * @return This is a link with the first error saved; no image is allowed.
     */
    widget clear_button_image() const noexcept
    {
        remember_status(tkui_button_clear_image(handle_));
        return *this;
    }

    /**
     * @brief Reads the original size of the button image without changing the outputs in case of
     *     error.
     * @param width Output width in source pixels, 0 without image.
     * @param height Output height in source pixels, 0 without image.
     * @return TKUI_OK either argument or thread error; error is also retained in the reference.
     */
    tkui_status button_image_size(int &width, int &height) const noexcept
    {
        tkui_status result = tkui_button_get_image_size(handle_, &width, &height);
        remember_status(result);
        return result;
    }

    /**
     * @brief Specifies the position of the image relative to the button caption.
     * @param placement LEFT, RIGHT, TOP or BOTTOM; default is LEFT.
     * @return This is the link with the first error saved.
     */
    widget button_image_placement(tkui_button_image_placement placement) const noexcept
    {
        remember_status(tkui_button_set_image_placement(handle_, placement));
        return *this;
    }

    /**
     * @brief Reads the position of the image relative to the button caption.
     * @return Set position; LEFT if error.
     */
    tkui_button_image_placement button_image_placement() const noexcept
    {
        return tkui_button_get_image_placement(handle_);
    }

    /**
     * @brief Specifies the size of the button image in the DIP.
     * @param width Width 1..4096 DIP or 0 with zero height.
     * @param height Height 1..4096 DIP or 0 with zero width.
     * @return This is the reference with the first error saved; 0.0 selects the original size.
     */
    widget button_image_extent(int width, int height) const noexcept
    {
        remember_status(tkui_button_set_image_extent(handle_, width, height));
        return *this;
    }

    /**
     * @brief Reads the explicitly specified size of the button image in the DIP.
     * @param width Output width in DIP, 0 for the source size.
     * @param height Output height in DIP, 0 for the source size.
     * @return TKUI_OK or error; output values are saved in case of error.
     */
    tkui_status get_button_image_extent(int &width, int &height) const noexcept
    {
        tkui_status result = tkui_button_get_image_extent(handle_, &width, &height);
        remember_status(result);
        return result;
    }

    /**
     * @brief Specifies the space between the image and the non-empty button caption.
     * @param gap Range 0..256 DIP; initial value 6.
     * @return This is the link with the first error saved.
     */
    widget button_image_gap(int gap) const noexcept
    {
        remember_status(tkui_button_set_image_gap(handle_, gap));
        return *this;
    }

    /**
     * @brief Reads the space between the image and the button caption.
     * @return Space in DIP; 0 for error.
     */
    int button_image_gap() const noexcept
    {
        return tkui_button_get_image_gap(handle_);
    }

    /**
     * @brief Specifies the moment when the button action is performed.
     * @param mode Moment of action: release, press or point.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    widget click_mode(tkui_click_mode mode) const noexcept
    {
        remember_status(tkui_button_set_click_mode(handle_, mode));
        return *this;
    }

    /**
     * @brief Reads the moment the button action is performed.
     * @return The mode of execution of the action; on failure returns RELEASE.
     */
    tkui_click_mode click_mode() const noexcept
    {
        return tkui_button_get_click_mode(handle_);
    }

    /**
     * @brief Specifies the delay in milliseconds for the button to repeat.
     * @param milliseconds The non-negative delay before the first iteration, in milliseconds.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    widget initial_repeat_delay_ms(int milliseconds) const noexcept
    {
        remember_status(tkui_repeat_button_set_initial_delay_ms(handle_, milliseconds));
        return *this;
    }

    /**
     * @brief Reads the delay before the first button repeat in milliseconds.
     * @return The delay of the first retry in milliseconds or 0 if there is an error.
     */
    int initial_repeat_delay_ms() const noexcept
    {
        return tkui_repeat_button_get_initial_delay_ms(handle_);
    }

    /**
     * @brief Specifies the interval of the button repeat in milliseconds.
     * @param milliseconds The positive interval between repetitions in milliseconds.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    widget repeat_interval_ms(int milliseconds) const noexcept
    {
        remember_status(tkui_repeat_button_set_interval_ms(handle_, milliseconds));
        return *this;
    }

    /**
     * @brief Reads the interval between button repeats in milliseconds.
     * @return Repeat interval in milliseconds or 0 if error.
     */
    int repeat_interval_ms() const noexcept
    {
        return tkui_repeat_button_get_interval_ms(handle_);
    }

    /**
     * @brief Adds a menu command; returns an index or -1 on error.
     * @param text NUL-terminated wchar_t text, copied by the widget. An empty string clears the
     *     caption.
     * @param data Borrowing data of the item; the library does not release it.
     * @return The index of the command or -1 on error; text is copied, data is borrowed.
     */
    int button_add_command(const wchar_t *text, void *data = nullptr) const noexcept
    {
        const int index = tkui_button_add_command(handle_, text, data);
        if (index < 0)
        {
            remember_status(app_ ? tkui_app_last_status(app_) : TKUI_ERROR_ARGUMENT);
        }
        return index;
    }

    /**
     * @brief Clears the menu commands of the button.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    widget button_clear_commands() const noexcept
    {
        remember_status(tkui_button_clear_commands(handle_));
        return *this;
    }

    /**
     * @brief Returns the number of menu commands of the button.
     * @return The number of menu commands or zero on error.
     */
    int button_command_count() const noexcept
    {
        return tkui_button_get_command_count(handle_);
    }

    /**
     * @brief Reads the text of the button menu command; size includes a terminating NUL.
     * @param index Index the command from zero.
     * @param buffer Destination wchar_t buffer, or nullptr to query the required capacity.
     * @param capacity Buffer capacity in wchar_t elements, including room for the terminator.
     * @return Required capacity with a terminating NUL or 0 in case of error.
     */
    size_t get_button_command_text(int index,
                                   wchar_t *buffer = nullptr,
                                   size_t capacity = 0) const noexcept
    {
        return tkui_button_get_command_text(handle_, index, buffer, capacity);
    }

    /**
     * @brief Returns an independent copy of the button menu command text.
     * @param index Index the command from zero.
     * @return A snapshot of the text with its own reading result.
     */
    tactik::text_snapshot button_command_text(int index) const noexcept
    {
        auto value = tactik::text_snapshot::read(
            /**
             * @brief Adapts the reading of the button menu command text for an independent
             *     snapshot.
             * @param buffer The wchar_t; nullptr buffer requests the size without copying.
             * @param capacity The number of wchar_t elements in the buffer with space for the
             *     terminating NUL.
             * @return The required number of wchar_t elements with a terminating NUL or 0 on
             *     error; the insufficient buffer is not changed.
             */
            [this, index](wchar_t *buffer, size_t capacity) noexcept
            {
                return get_button_command_text(index, buffer, capacity);
            },
            app_,
            handle_);
        remember_status(value.status());
        return value;
    }

    /**
     * @brief Returns the borrowed data of the button menu command.
     * @param index Index the command from zero.
     * @return A pointer without ownership transfer or nullptr on error.
     */
    void *button_command_data(int index) const noexcept
    {
        return tkui_button_get_command_data(handle_, index);
    }

    /**
     * @brief Opens the button menu.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    widget show_menu() const noexcept
    {
        remember_status(tkui_button_show_menu(handle_));
        return *this;
    }

    /**
     * @brief Creates a popup menu belonging to this container outside the placement.
     * @return A non-owning reference to the new menu, or an empty reference carrying the error.
     */
    tactik::menu menu() const noexcept;

    /**
     * @brief Creates a child menu bar in the container placement.
     * @return A non-owning reference to the new menu bar, or an empty reference carrying the error.
     */
    tactik::menu_bar menu_bar() const noexcept;

    /**
     * @brief Assigns a context menu without transferring ownership.
     * @param menu MenuFlyout of the same main window; empty link unrecognizes.
     * @return This is a link with the configuration result.
     * @note The menu is opened by right-clicking, pressing the menu key or Shift+F10.
     */
    widget context_menu(widget menu) const noexcept
    {
        remember_status(tkui_set_context_menu(handle_, menu.get()));
        return *this;
    }

    /**
     * @brief Returns a borrowed link to the specified context menu.
     * @return A custom MenuFlyout or an empty reference when no assignment or error.
     * @note The menu does not look for parents.
     */
    tactik::menu context_menu() const noexcept;

    /**
     * @brief Assigns a pop-up menu to a button without transferring ownership.
     * @param menu MenuFlyout of the same main window; empty link unrecognizes.
     * @return This is a link with the configuration result.
     * @note For SplitButton and ToggleSplitButton the menu is opened by the arrow, for the
     * other buttons by the main action.
     */
    widget button_menu(widget menu) const noexcept
    {
        remember_status(tkui_button_set_menu(handle_, menu.get()));
        return *this;
    }

    /**
     * @brief Returns a borrowed reference to the assigned button menu.
     * @return MenuFlyout is either an empty reference when there is no assignment or error.
     */
    tactik::menu button_menu() const noexcept;

    /**
     * @brief Adds an item and closes the expanded panes without an event.
     * @param parent_item_id A permanent identifier of an existing SUBMENU or -1 for the top level.
     * @param item Item description; strings are copied, data is borrowed.
     * @return New permanent identifier from zero or -1 on error.
     * @note Only SUBMENU is allowed on the top level MenuBar. Removed IDs are not reused,
     * including menu clearing; the identifier does not have to match command_id.
     */
    int menu_add_item(int parent_item_id, const tkui_menu_item &item) const noexcept
    {
        const int item_id = tkui_menu_add_item(handle_, parent_item_id, &item);
        if (item_id < 0)
        {
            remember_status(app_ ? tkui_app_last_status(app_) : TKUI_ERROR_ARGUMENT);
        }
        return item_id;
    }

    /**
     * @brief Copy the item properties and close the expanded panes without an event.
     * @param item_id The persistent identifier of an existing item returned by menu_add_item.
     * @param item New properties with the old kind; strings are copied, data is borrowed.
     * @return This is a reference to the configuration result; if the properties fail, they are
     *     preserved.
     * @note Parent and ID are retained; a checked RADIO unchecks its group and level.
     */
    widget menu_set_item(int item_id, const tkui_menu_item &item) const noexcept
    {
        remember_status(tkui_menu_set_item(handle_, item_id, &item));
        return *this;
    }

    /**
     * @brief Reads the item; lines are borrowed until menu is changed or deleted.
     * @param item_id The persistent identifier of an existing item returned by menu_add_item.
     * @param item Description receiver with strings and data without transfer of ownership.
     * @return TKUI_OK on success or error code; on failure item is not changed.
     */
    tkui_status menu_get_item(int item_id, tkui_menu_item &item) const noexcept
    {
        const tkui_status status = tkui_menu_get_item(handle_, item_id, &item);
        remember_status(status);
        return status;
    }

    /**
     * @brief Returns the permanent identifier of the parent submenu.
     * @param item_id The persistent identifier of an existing item returned by menu_add_item.
     * @return SUBMENU identifier either -1 for top level or in case of error.
     */
    int menu_parent_item_id(int item_id) const noexcept
    {
        return tkui_menu_get_parent_item_id(handle_, item_id);
    }

    /**
     * @brief Returns the number of active items in the entire menu tree.
     * @return The number of items, including submenu and separators, or 0 if error.
     * @note The number does not specify the ID range: after deletion, the ID range will be empty.
     */
    int menu_item_count() const noexcept
    {
        return tkui_menu_get_item_count(handle_);
    }

    /**
     * @brief Removes the item with the children and closes the menu without an event.
     * @param item_id The persistent identifier of an existing item returned by menu_add_item.
     * @return This link has been removed.
     * @note Items remain in the annex; the identifiers of the remaining items are retained.
     */
    widget menu_remove_item(int item_id) const noexcept
    {
        remember_status(tkui_menu_remove_item(handle_, item_id));
        return *this;
    }

    /**
     * @brief Removes all menu items and closes expanded panes without an event.
     * @return This is a link with the result of the cleaning.
     * @note The item data remains with the application; the sequence of issued IDs is preserved.
     */
    widget menu_clear() const noexcept
    {
        remember_status(tkui_menu_clear(handle_));
        return *this;
    }

    /**
     * @brief Displays the MenuFlyout under the specified item.
     * @param anchor An element of the same main window as the system window, except MenuFlyout.
     * @return This link with the result of the opening.
     * @note A hidden or disabled item does not open the menu; the coordinates are limited to the
     *     screen.
     */
    widget menu_show(widget anchor) const noexcept
    {
        remember_status(tkui_menu_show(handle_, anchor.get()));
        return *this;
    }

    /**
     * @brief Displays MenuFlyout in the client coordinates of the element expressed in DIP.
     * @param anchor An element of the same main window as the system window, except MenuFlyout.
     * @param x The horizontal coordinate relative to the left edge of the client area in the DIP.
     * @param y The vertical coordinate relative to the top edge of the client area in the DIP.
     * @return This link with the result of the opening.
     */
    widget menu_show_at(widget anchor, int x, int y) const noexcept
    {
        remember_status(tkui_menu_show_at(handle_, anchor.get(), x, y));
        return *this;
    }

    /**
     * @brief Closes the MenuFlyout or MenuBar submenu without executing a command.
     * @return This is a link with a closing effect; a menu that has already been closed is allowed.
     */
    widget menu_hide() const noexcept
    {
        remember_status(tkui_menu_hide(handle_));
        return *this;
    }

    /**
     * @brief Checks whether a menu or one of its submenus is expanded.
     * @return true for expanded menu, false for closed menu or in case of error.
     */
    bool menu_is_open() const noexcept
    {
        return tkui_menu_is_open(handle_) != 0;
    }

    /**
     * @brief Allows partial state of CheckBox or ToggleButton.
     * @param enabled true adds a partial check to the switch loop, false removes it.
     * @return A reference to the same widget, retaining the first configuration error.
     * @note Disable the third state will reset the partial mark without an event.
     */
    widget three_state(bool enabled) const noexcept
    {
        remember_status(kind() == TKUI_CHECKBOX
                            ? tkui_checkbox_set_three_state(handle_, enabled ? 1 : 0)
                            : tkui_toggle_button_set_three_state(handle_, enabled ? 1 : 0));
        return *this;
    }

    /**
     * @brief Reads the partial state resolution of a CheckBox or ToggleButton.
     * @return true if partial state is allowed, otherwise false; false if error occurs.
     */
    bool three_state() const noexcept
    {
        return (kind() == TKUI_CHECKBOX ? tkui_checkbox_get_three_state(handle_)
                                        : tkui_toggle_button_get_three_state(handle_)) != 0;
    }

    /**
     * @brief Sets the state of a CheckBox or ToggleButton without an event.
     * @param state Unchecked, checked, or partial check; the latter requires three_state.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    widget check_state(tkui_check_state state) const noexcept
    {
        remember_status(kind() == TKUI_CHECKBOX ? tkui_checkbox_set_state(handle_, state)
                                                : tkui_toggle_button_set_state(handle_, state));
        return *this;
    }

    /**
     * @brief Reads the state of a CheckBox or ToggleButton, including partial check.
     * @return Full check state; returns UNCHECKED on error.
     */
    tkui_check_state check_state() const noexcept
    {
        return kind() == TKUI_CHECKBOX ? tkui_checkbox_get_state(handle_)
                                       : tkui_toggle_button_get_state(handle_);
    }

    /**
     * @brief Silently assigns an independent radio button group.
     * @param group_id 0 for the immediate parent group; positive for an explicit group in a
     *     single window regardless of nesting; negative is not allowed.
     * @return A reference to the same widget, retaining the first configuration error.
     * @note The selected drag radio button deselects the other radio buttons in the new group.
     */
    widget radio_group(int group_id) const noexcept
    {
        remember_status(tkui_radio_button_set_group(handle_, group_id));
        return *this;
    }

    /**
     * @brief Reads the radio button independent group identifier.
     * @return Non-negative identifier; 0 for parent group or error.
     */
    int radio_group() const noexcept
    {
        return tkui_radio_button_get_group(handle_);
    }

    /**
     * @brief Specifies the result with which the button closes the modal dialog.
     * @param value The output that the dialog ends with when the action is performed.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    widget dialog_result(tkui_dialog_result value) const noexcept
    {
        remember_status(tkui_button_set_dialog_result(handle_, value));
        return *this;
    }

    /**
     * @brief Reads the output of the modal dialog assigned to the button.
     * @return The designated output of the button is either TKUI_DIALOG_NONE without output or in
     *     case of error.
     */
    tkui_dialog_result dialog_result() const noexcept
    {
        return tkui_button_get_dialog_result(handle_);
    }

    /**
     * @brief Creates a child flag with a caption that was originally removed.
     * @param text The caption is in Unicode (wchar_t).
     * @return Link to the checkbox with the result of creation.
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
     * @param text The caption is in Unicode (wchar_t).
     * @return A link to the radio button with the result of the creation.
     * @note Radio buttons with one immediate parent form a group.
     */
    tactik::radio_button radio_button(const wchar_t *text) const noexcept;

    /**
     * @brief Creates a child single-line text field.
     * @param text The initial text in Unicode encoding (wchar_t).
     * @return A link to the input field with the result of the creation.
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
     * @brief Creates a child crawler.
     * @param value The initial value, limited to a range of 0 to 100.
     * @return Link to the slider with the result of the creation.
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
     * @param value The initial value, limited to a range of 0 to 100.
     * @return Link to the result bar.
     */
    tactik::progress_bar progress_bar(int value = 0) const noexcept;

    /**
     * @brief Creates a child runtime indicator.
     * @param value The initial value, limited to a range of 0 to 100.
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
     * @brief Loads the first BMP, PNG, JPEG or GIF frame from the file through the common decoder.
     * @param path The path to the wchar_t file with a terminating NUL; used only when loading.
     * @note The path to the file is passed to wchar_t.
     * @note stb_image is used; GIF is not animated, ICO/TIFF/HD Photo is not supported.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    widget load_file(const wchar_t *path) const noexcept
    {
        remember_status(tkui_picture_box_load_file(handle_, path));
        return *this;
    }

    /**
     * @brief Loads the encoded image; memory can be freed after the call.
     * @param data Encoded image; copied on load, ownership of source memory retained.
     * @param size The size of the encoded image in bytes.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    widget load_memory(const void *data, size_t size) const noexcept
    {
        remember_status(tkui_picture_box_load_memory(handle_, data, size));
        return *this;
    }

    /**
     * @brief Loads an image resource from the specified or current module.
     * @param name The name of wchar_t or MAKEINTRESOURCEW.
     * @param type The resource type; nullptr stands for RT_RCDATA.
     * @param module A resource module; nullptr is the current executable.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    widget load_resource(const wchar_t *name,
                         const wchar_t *type = nullptr,
                         void *module = nullptr) const noexcept
    {
        remember_status(tkui_picture_box_load_resource(handle_, module, name, type));
        return *this;
    }

    /**
     * @brief Releases the image, preserving the display mode and the element settings.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    widget clear_image() const noexcept
    {
        remember_status(tkui_picture_box_clear(handle_));
        return *this;
    }

    /**
     * @brief Reads the original image sizes in the image points and remembers the error.
     * @param width The width of the source image in pixels; output parameter.
     * @param height The height of the source image in pixels; output parameter.
     * @return TKUI_OK on success, or a tkui_status error code.
     */
    tkui_status image_size(int &width, int &height) const noexcept
    {
        tkui_status operation_status = tkui_picture_box_get_image_size(handle_, &width, &height);
        remember_status(operation_status);
        return operation_status;
    }

    /**
     * @brief Specifies the base size, stretch, image size, center, fit, or center fill with
     * edges cropped.
     * @param mode The image scaling and alignment mode.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    widget size_mode(picture_size_mode mode) const noexcept
    {
        remember_status(tkui_picture_box_set_size_mode(handle_, mode));
        return *this;
    }

    /**
     * @brief Returns the current display mode of the image.
     * @return Mode; returns TKUI_PICTURE_ZOOM if the element is not active.
     */
    picture_size_mode size_mode() const noexcept
    {
        return tkui_picture_box_get_size_mode(handle_);
    }

    /**
     * @brief Creates a separate GIF animation component with center insertion and preserving
     * the aspect ratio.
     * @return A non-owning reference to the new child, or an empty reference with the error
     *     available from
     *     status().
     */
    tactik::gif_animation gif_animation() const noexcept;

    /**
     * @brief Loads GIF from file and starts multiframe image.
     * @param path The path to the wchar_t file with a terminating NUL; used only when loading.
     * @note The path to the file is passed to wchar_t.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    widget gif_load_file(const wchar_t *path) const noexcept
    {
        remember_status(tkui_gif_animation_load_file(handle_, path));
        return *this;
    }

    /**
     * @brief Loads full bytes of GIF; memory can be freed after call.
     * @param data Encoded image; copied on load, ownership of source memory retained.
     * @param size The size of the encoded image in bytes.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    widget gif_load_memory(const void *data, size_t size) const noexcept
    {
        remember_status(tkui_gif_animation_load_memory(handle_, data, size));
        return *this;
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
    widget gif_load_resource(const wchar_t *name,
                             const wchar_t *type = nullptr,
                             void *module = nullptr) const noexcept
    {
        remember_status(tkui_gif_animation_load_resource(handle_, module, name, type));
        return *this;
    }

    /**
     * @brief Frees up frames while preserving speed, display mode and style.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    widget gif_clear() const noexcept
    {
        remember_status(tkui_gif_animation_clear(handle_));
        return *this;
    }

    /**
     * @brief Continues the current or explicitly selected frame; starts from the first frame when
     *     finished.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    widget gif_play() const noexcept
    {
        remember_status(tkui_gif_animation_play(handle_));
        return *this;
    }

    /**
     * @brief Preserves the current frame and the remaining delay.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    widget gif_pause() const noexcept
    {
        remember_status(tkui_gif_animation_pause(handle_));
        return *this;
    }

    /**
     * @brief Stops playback and returns the first frame.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    widget gif_stop() const noexcept
    {
        remember_status(tkui_gif_animation_stop(handle_));
        return *this;
    }

    /**
     * @brief Returns the requested state: stop, play, or pause.
     * @return Requested state; returns STOPPED for an inactive element.
     */
    animation_state requested_playback_state() const noexcept
    {
        return tkui_gif_animation_get_requested_playback_state(handle_);
    }

    /**
     * @brief Considers visibility, accessibility and system settings of the animation.
     * @return true only with active timer and playback allowed.
     */
    bool gif_is_playing() const noexcept
    {
        return tkui_gif_animation_is_playing(handle_) != 0;
    }

    /**
     * @brief Returns the number of frames; without GIF, zero.
     * @return Number of frames, including single GIF; no image and error is 0.
     */
    int gif_frame_count() const noexcept
    {
        return tkui_gif_animation_get_frame_count(handle_);
    }

    /**
     * @brief Returns the current frame index from zero; without GIF, -1.
     * @return Index of the current frame from zero; no image and error -1.
     */
    int gif_frame_index() const noexcept
    {
        return tkui_gif_animation_get_frame_index(handle_);
    }

    /**
     * @brief Selects a frame with full delay, while retaining the playback request.
     * @param index Index from 0 to the number of frames minus one; the GIF should be loaded.
     * @return Link to the same component with the first saved error; the retest counter is reset.
     */
    widget gif_frame_index(int index) const noexcept
    {
        remember_status(tkui_gif_animation_set_frame_index(handle_, index));
        return *this;
    }

    /**
     * @brief Changes the speed while preserving the frame, state, and logical delay residue.
     * @param percent Integer percentages from 1 to 10000; 100 is the base GIF speed.
     * @return A reference to the same component with the first saved configuration error.
     */
    widget gif_speed(int percent) const noexcept
    {
        remember_status(tkui_gif_animation_set_speed(handle_, percent));
        return *this;
    }

    /**
     * @brief Reads the speed saved after clearing or loading another GIF.
     * @return The rate in percent, default 100; 0 for component or stream error.
     */
    int gif_speed() const noexcept
    {
        return tkui_gif_animation_get_speed(handle_);
    }

    /**
     * @brief Reads the size of the GIF logical canvas in pixels of the image.
     * @param width The width of the source image in pixels; output parameter.
     * @param height The height of the source image in pixels; output parameter.
     * @return TKUI_OK on success, or a tkui_status error code.
     */
    tkui_status gif_image_size(int &width, int &height) const noexcept
    {
        tkui_status operation_status = tkui_gif_animation_get_image_size(handle_, &width, &height);
        remember_status(operation_status);
        return operation_status;
    }

    /**
     * @brief Specifies the base size, stretch, image size, center, fit, or center fill with
     * edges cropped.
     * @param mode The image scaling and alignment mode.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    widget gif_size_mode(picture_size_mode mode) const noexcept
    {
        remember_status(tkui_gif_animation_set_size_mode(handle_, mode));
        return *this;
    }

    /**
     * @brief Returns the current GIF display mode.
     * @return Mode; returns the centered mode for non-active elements.
     */
    picture_size_mode gif_size_mode() const noexcept
    {
        return tkui_gif_animation_get_size_mode(handle_);
    }

    /**
     * @brief Creates an empty child element to separate other elements.
     * @return A reference to the created item with the result of the action.
     */
    tactik::spacer spacer() const noexcept;

    /**
     * @brief Reads the size and placement rules of the element.
     * @return The current settings or the default settings for an empty link.
     */
    tkui_layout layout() const noexcept
    {
        return tkui_get_layout(handle_);
    }

    /**
     * @brief Changes the size and placement rules of the item.
     * @param settings New placement settings.
     * @return This is the link with the first error remembered.
     */
    widget layout(const tkui_layout &settings) const noexcept
    {
        remember_status(tkui_set_layout(handle_, &settings));
        return *this;
    }

    /**
     * @brief Changes the width of the element.
     * @param value The width in conditional units, TKUI_AUTO or TKUI_FILL.
     * @return This is a link with the configuration result.
     */
    widget width(int value) const noexcept
    {
        tkui_layout settings = layout();
        settings.width = value;
        return layout(settings);
    }

    /**
     * @brief Changes the height of the element.
     * @param value The height in conditional units, TKUI_AUTO or TKUI_FILL.
     * @return This is a link with the configuration result.
     */
    widget height(int value) const noexcept
    {
        tkui_layout settings = layout();
        settings.height = value;
        return layout(settings);
    }

    /**
     * @brief Specifies the width and height of the available space.
     * @return This is a link with the configuration result.
     */
    widget fill() const noexcept
    {
        tkui_layout settings = layout();
        settings.width = TKUI_FILL;
        settings.height = TKUI_FILL;
        return layout(settings);
    }

    /**
     * @brief Specifies the width of the available space.
     * @return This is a link with the configuration result.
     */
    widget fill_width() const noexcept
    {
        return width(TKUI_FILL);
    }

    /**
     * @brief Specifies the height of the available space.
     * @return This is a link with the configuration result.
     */
    widget fill_height() const noexcept
    {
        return height(TKUI_FILL);
    }

    /**
     * @brief Specifies the percentage of the element when allocating free space.
     * @param value Non-negative weight of the allocation of the vacant space.
     * @return This is a link with the configuration result.
     * @note At zero, the TKUI_FILL size rule stretch is still in effect.
     */
    widget grow(int value = 1) const noexcept
    {
        tkui_layout settings = layout();
        settings.grow = value;
        return layout(settings);
    }

    /**
     * @brief Changes the internal indentation of the item.
     * @param value Non-negative deviation in units of measure.
     * @return This is a link with the configuration result.
     */
    widget padding(int value) const noexcept
    {
        tkui_layout settings = layout();
        settings.padding = value;
        return layout(settings);
    }

    /**
     * @brief Changes the spacing between child elements.
     * @param value The non-negative interval in notional units.
     * @return This is a link with the configuration result.
     */
    widget gap(int value) const noexcept
    {
        tkui_layout settings = layout();
        settings.gap = value;
        return layout(settings);
    }

    /**
     * @brief Changes the minimum size of the element.
     * @param width The non-negative minimum width in terms.
     * @param height The non-negative minimum height in terms of units.
     * @return This is a link with the configuration result.
     */
    widget minimum_size(int width, int height) const noexcept
    {
        tkui_layout settings = layout();
        settings.min_width = width;
        settings.min_height = height;
        return layout(settings);
    }

    /**
     * @brief Changes explicitly specified colors, indentations, fonts and rounding.
     * @param settings Layout settings and attributes of specified fields.
     * @return This is a link with the configuration result.
     */
    widget style(const tkui_style &settings) const noexcept
    {
        remember_status(tkui_set_style(handle_, &settings));
        return *this;
    }

    /**
     * @brief Returns a copy of the custom layout.
     * @return Saved style; for missing or deleted item, Reset style.
     */
    tkui_style style() const noexcept
    {
        return tkui_get_style(handle_);
    }

    /**
     * @brief Changes the text of the item or selects an existing drop-down list item.
     * @param text New text in Unicode encoding (wchar_t).
     * @return This is a link with the configuration result.
     * @note The dropdown list creates TKUI_CHANGE when the index is changed; other items do
     * not.
     */
    widget text(const wchar_t *text) const noexcept
    {
        remember_status(tkui_set_text(handle_, text));
        return *this;
    }

    /**
     * @brief Reads an independent snapshot of the text, automatically freeing memory.
     * @return An owning text snapshot. On failure, returns an empty snapshot with details in
     *     status().
     */
    tactik::text_snapshot text() const noexcept
    {
        auto value = tactik::text_snapshot::read(
            /**
             * @brief Adapts the reading of the item text for an independent snapshot.
             * @param buffer The wchar_t; nullptr buffer requests the size without copying.
             * @param capacity The number of wchar_t elements in the buffer with space for the
             *     terminating NUL.
             * @return The required number of wchar_t elements with a terminating NUL or 0 on
             *     error; the insufficient buffer is not changed.
             */
            [this](wchar_t *buffer, size_t capacity) noexcept
            {
                return get_text(buffer, capacity);
            },
            app_,
            handle_);
        remember_status(value.status());
        return value;
    }

    /**
     * @brief Allows text highlighting and auto focus with Tab/mouse.
     * @param enabled true enables the selection, false clears it and disables the focus.
     * @return Copy of the link to the first saved configuration error entry.
     */
    widget label_selectable(bool enabled) const noexcept
    {
        remember_status(tkui_label_set_selectable(handle_, enabled ? 1 : 0));
        return *this;
    }

    /**
     * @brief Tests whether the text of the caption can be highlighted.
     * @return true if selection is allowed; false if denied or error.
     */
    bool label_selectable() const noexcept
    {
        return tkui_label_get_selectable(handle_) != 0;
    }

    /**
     * @brief Specifies a directional selection of the caption without events.
     * @param start A non-negative UTF-16 anchor index, limited by text length.
     * @param end A non-negative UTF-16 active end, limited by text length.
     * @return Copy of the link to the first saved configuration error entry.
     */
    widget label_selection(int start, int end) const noexcept
    {
        remember_status(tkui_label_set_selection(handle_, start, end));
        return *this;
    }

    /**
     * @brief Reads the normalized highlighting of the text in UTF-16 code units.
     * @param start The starting point of the range; nullptr is not allowed, not changed on error.
     * @param end Output non-inclusive end; nullptr is not allowed, not changed on error.
     * @return TKUI_OK or failure reason; the error is retained in the reference.
     */
    tkui_status label_get_selection(int *start, int *end) const noexcept
    {
        tkui_status operation_status = tkui_label_get_selection(handle_, start, end);
        remember_status(operation_status);
        return operation_status;
    }

    /**
     * @brief Reads the full text of the selected caption or requests the size.
     * @param buffer The wchar_t; nullptr buffer requests the size, ownership of the caller.
     * @param capacity The buffer capacity in wchar_t with a space for zero; ignored with nullptr.
     * @return Required capacity with zero; 1 for empty allocation, 0 for error.
     */
    size_t label_get_selected_text(wchar_t *buffer = nullptr, size_t capacity = 0) const noexcept
    {
        return tkui_label_get_selected_text(handle_, buffer, capacity);
    }

    /**
     * @brief Creates an independent owner snapshot of the selected caption text.
     * @return A wchar_t snapshot with automatic memory release; status contains the reason for the
     *     error.
     */
    tactik::text_snapshot label_selected_text() const noexcept
    {
        auto value = tactik::text_snapshot::read(
            /**
             * @brief Adapts the reading of the selected range for an independent snapshot.
             * @param buffer The wchar_t or nullptr buffer for requesting capacity; borrowed.
             * @param capacity The buffer capacity in wchar_t with space for zero.
             * @return Required capacity with zero or 0 on error; small buffer is not changed.
             */
            [this](wchar_t *buffer, size_t capacity) noexcept
            {
                return label_get_selected_text(buffer, capacity);
            },
            app_,
            handle_);
        remember_status(value.status());
        return value;
    }

    /**
     * @brief Copy the label selection to the system clipboard without events.
     * @return TKUI_OK on success or empty selection, otherwise error; keeps it in the reference.
     */
    tkui_status label_copy_selection() const noexcept
    {
        tkui_status operation_status = tkui_label_copy_selection(handle_);
        remember_status(operation_status);
        return operation_status;
    }

    /**
     * @brief Returns the horizontal alignment of the element's text.
     * @return Alignment of text; for empty reference returns TKUI_TEXT_LEFT.
     */
    tkui_text_align text_align() const noexcept
    {
        return tkui_get_text_align(handle_);
    }

    /**
     * @brief Changes the alignment of the text of an item, including a menu, submenu, and
     *     navigation path.
     * @param alignment Align to the left, center or right edge.
     * @return This is a link with the configuration result.
     */
    widget text_align(tkui_text_align alignment) const noexcept
    {
        remember_status(tkui_set_text_align(handle_, alignment));
        return *this;
    }

    /**
     * @brief Reads Unicode (wchar_t) encoding text or finds the memory size for it.
     * @param buffer Text receiver; nullptr only gets the size.
     * @param capacity The size of the receiver in wchar_t elements; zero only gives the size.
     * @return The required number of wchar_t elements with a terminating NUL or zero in case of
     *     error.
     * @note If there is no space, the receiver remains unchanged.
     */
    size_t get_text(wchar_t *buffer = nullptr, size_t capacity = 0) const noexcept
    {
        return tkui_get_text(handle_, buffer, capacity);
    }

    /**
     * @brief Assigns an error message; clearing explicitly returns the field to its normal state.
     * @param message The copied string wchar_t; nullptr or an empty string clears the error.
     * @return This is a link to the configuration result; ownership of the string is not passed.
     */
    widget set_validation_error(const wchar_t *message) const noexcept
    {
        remember_status(tkui_set_validation_error(handle_, message));
        return *this;
    }

    /**
     * @brief Copy the built-in text rules without changing the validation handler.
     * @param rules Configuration created by tkui_text_validation_rules_init; nullptr removes rules.
     * @return This link with the first technical error of configuration.
     */
    widget text_validation_rules(const tkui_text_validation_rules *rules) const noexcept
    {
        remember_status(tkui_set_text_validation_rules(handle_, rules));
        return *this;
    }

    /**
     * @brief Copy the built-in text rules from a reference without transferring ownership.
     * @param rules The settings created by tkui_text_validation_rules_init; are copied in full.
     * @return This link with the first technical error of configuration.
     */
    widget text_validation_rules(const tkui_text_validation_rules &rules) const noexcept
    {
        return text_validation_rules(&rules);
    }

    /**
     * @brief Reads a copy of the text settings, using the default values when access fails.
     * @return Field rules or settings without restrictions; error is stored in status().
     */
    tkui_text_validation_rules text_validation_rules() const noexcept
    {
        tkui_text_validation_rules rules;
        tkui_text_validation_rules_init(&rules);
        remember_status(tkui_get_text_validation_rules(handle_, &rules));
        return rules;
    }

    /**
     * @brief Reads the reason for the last built-in failure without running a test.
     * @return The reason for the failure is either NONE without failure or if access is failed.
     */
    tkui_text_validation_error text_validation_error() const noexcept
    {
        return tkui_get_text_validation_error(handle_);
    }

    /**
     * @brief Checks the saved message or the last check failed with cancel.
     * @return true if validation fails; false if validation fails or access fails.
     */
    bool has_validation_error() const noexcept
    {
        return tkui_has_validation_error(handle_) != 0;
    }

    /**
     * @brief Reads the saved error message according to the normal API buffer string rules.
     * @param buffer The wchar_t; nullptr buffer requests only the required capacity.
     * @param capacity Capacity in wchar_t with zero; the underbuffer is not changed.
     * @return Required capacity with zero, 1 for no message or 0 for error.
     */
    size_t get_validation_error(wchar_t *buffer = nullptr, size_t capacity = 0) const noexcept
    {
        return tkui_get_validation_error(handle_, buffer, capacity);
    }

    /**
     * @brief Creates an independent snapshot of the error message that is saved after a field is
     *     changed.
     * @return The owner snapshot wchar_t; on error an empty snapshot with a reason in status().
     */
    tactik::text_snapshot validation_error() const noexcept
    {
        auto value = tactik::text_snapshot::read(
            /**
             * @brief Passes an error string to the independent snapshot field.
             * @param buffer The wchar_t; nullptr buffer requests the size without copying.
             * @param capacity Capacity in wchar_t with space for a terminating NUL.
             * @return Required capacity with zero or 0 if access fails.
             */
            [this](wchar_t *buffer, size_t capacity) noexcept
            {
                return get_validation_error(buffer, capacity);
            },
            app_,
            handle_);
        remember_status(value.status());
        return value;
    }

    /**
     * @brief Runs TKUI_VALIDATING, keeping the expected failure separate from the configuration
     *     error.
     * @return TKUI_OK on acceptance; TKUI_ERROR_VALIDATION on cancellation or error; the rest
     *     of the code indicates an API error and is stored in status().
     */
    tkui_status validate() const noexcept
    {
        const auto result = tkui_validate(handle_);
        if (result != TKUI_ERROR_VALIDATION)
        {
            remember_status(result);
        }
        return result;
    }

    /**
     * @brief Checks available visible fields in the subtree without changing the focus
     *     automatically.
     * @param first_invalid Optional output for a non-owning reference to the first invalid field.
     *     Pass nullptr to skip it. The reference is cleared on success.
     * @return TKUI_OK or TKUI_ERROR_VALIDATION; technical errors are stored in status().
     */
    tkui_status validate_form(widget *first_invalid = nullptr) const noexcept
    {
        tkui_widget *invalid = nullptr;
        const auto result = tkui_validate_form(handle_, first_invalid ? &invalid : nullptr);
        if (first_invalid)
        {
            *first_invalid = widget(invalid, app_);
        }
        if (result != TKUI_ERROR_VALIDATION)
        {
            remember_status(result);
        }
        return result;
    }

    /**
     * @brief Checks the form and returns a reference to the first error field as a separate
     *     argument.
     * @param first_invalid Receives a non-owning reference to the first invalid field. Cleared on
     *     success.
     * @return TKUI_OK or TKUI_ERROR_VALIDATION; technical errors are stored in status().
     */
    tkui_status validate_form(widget &first_invalid) const noexcept
    {
        return validate_form(&first_invalid);
    }

    /**
     * @brief Assigns a pop-up tooltip to any interface element.
     * @param text The text to be copied is in Unicode (wchar_t); nullptr or an empty string removes
     *     the hint.
     * @return This is a link with the configuration result.
     */
    widget tooltip(const wchar_t *text) const noexcept
    {
        remember_status(tkui_set_tooltip(handle_, text));
        return *this;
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
        return tkui_get_tooltip(handle_, buffer, capacity);
    }

    /**
     * @brief Reads an independent snapshot of the tooltip.
     * @return An owning text snapshot. On failure, returns an empty snapshot with details in
     *     status().
     */
    tactik::text_snapshot tooltip() const noexcept
    {
        auto value = tactik::text_snapshot::read(
            /**
             * @brief Adapts the reading of the popup tooltip for the independent snapshot.
             * @param buffer The wchar_t; nullptr buffer requests the size without copying.
             * @param capacity The number of wchar_t elements in the buffer with space for the
             *     terminating NUL.
             * @return The required number of wchar_t elements with a terminating NUL or 0 on
             *     error; the insufficient buffer is not changed.
             */
            [this](wchar_t *buffer, size_t capacity) noexcept
            {
                return get_tooltip(buffer, capacity);
            },
            app_,
            handle_);
        remember_status(value.status());
        return value;
    }

    /**
     * @brief Sets the hint of the empty input field in Unicode (wchar_t).
     * @param text NUL-terminated wchar_t text, copied by the widget. An empty string clears the
     *     caption.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    widget placeholder(const wchar_t *text) const noexcept
    {
        remember_status(tkui_edit_line_set_placeholder(handle_, text));
        return *this;
    }

    /**
     * @brief Reads the tooltip; returns the required number of wchar_t elements with zero.
     * @param buffer Destination wchar_t buffer, or nullptr to query the required capacity.
     * @param capacity Buffer capacity in wchar_t elements, including room for the terminator.
     * @return Required number of wchar_t elements, including the terminator, or 0 on error.
     */
    size_t get_placeholder(wchar_t *buffer = nullptr, size_t capacity = 0) const noexcept
    {
        return tkui_edit_line_get_placeholder(handle_, buffer, capacity);
    }

    /**
     * @brief Reads an independent snapshot of the input field tooltip.
     * @return An owning text snapshot. On failure, returns an empty snapshot with details in
     *     status().
     */
    tactik::text_snapshot placeholder() const noexcept
    {
        auto value = tactik::text_snapshot::read(
            /**
             * @brief Adapts the reading of the blank field hint for an independent snapshot.
             * @param buffer The wchar_t; nullptr buffer requests the size without copying.
             * @param capacity The number of wchar_t elements in the buffer with space for the
             *     terminating NUL.
             * @return The required number of wchar_t elements with a terminating NUL or 0 on
             *     error; the insufficient buffer is not changed.
             */
            [this](wchar_t *buffer, size_t capacity) noexcept
            {
                return get_placeholder(buffer, capacity);
            },
            app_,
            handle_);
        remember_status(value.status());
        return value;
    }

    /**
     * @brief Allows read-only access to the field, while maintaining the programmatic writeability.
     * @param read_only true disables user editing, false allows it.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    widget read_only(bool read_only = true) const noexcept
    {
        remember_status(tkui_edit_line_set_read_only(handle_, read_only ? 1 : 0));
        return *this;
    }

    /**
     * @brief Checks whether the field is read-only.
     * @return true for read-only fields, otherwise false, including access error.
     */
    bool is_read_only() const noexcept
    {
        return tkui_edit_line_get_read_only(handle_) != 0;
    }

    /**
     * @brief Enables the field text to be hidden by password characters.
     * @param password true hides the input characters, false displays the source text.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    widget password(bool password = true) const noexcept
    {
        remember_status(tkui_edit_line_set_password(handle_, password ? 1 : 0));
        return *this;
    }

    /**
     * @brief Checks whether the field hides the displayed text.
     * @return true for the password field, otherwise false.
     */
    bool is_password() const noexcept
    {
        return tkui_edit_line_get_password(handle_) != 0;
    }

    /**
     * @brief Specifies the field length limit in UTF-16 units, from 0 to 32767.
     * @param length The maximum number of UTF-16 units without a terminating NUL, from 0 to 32767.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    widget max_length(int length) const noexcept
    {
        remember_status(tkui_edit_line_set_max_length(handle_, length));
        return *this;
    }

    /**
     * @brief Returns the field length limit.
     * @return The limit of the array length; nullptr and other types return 0.
     */
    int max_length() const noexcept
    {
        return tkui_edit_line_get_max_length(handle_);
    }

    /**
     * @brief Selects all text in the input field or all rows in the list or tree nodes.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    widget select_all() const noexcept
    {
        const auto control_kind = kind();
        if (is_list_kind(control_kind))
        {
            remember_status(tkui_list_view_select_all(handle_));
            return *this;
        }
        if (control_kind == TKUI_TREE_VIEW)
        {
            remember_status(tkui_tree_view_select_all(handle_));
            return *this;
        }
        remember_status(tkui_edit_line_select_all(handle_));
        return *this;
    }

    /**
     * @brief Selects a UTF-16 range; zero length sets the cart.
     * @param start Start the selection in UTF-16 units, starting from zero.
     * @param length Non-negative length of selection in UTF-16 units; limited by text length.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    widget select(int start, int length) const noexcept
    {
        remember_status(tkui_edit_line_set_selection(handle_, start, length));
        return *this;
    }

    /**
     * @brief Reads the start and length of the selection; allows one nullptr.
     * @param start Starts the selection in UTF-16 units; nullptr skips reading.
     * @param length The length of the selection in UTF-16 units; nullptr skips reading.
     * @return TKUI_OK on success, or a tkui_status error code.
     */
    tkui_status get_selection(int *start, int *length) const noexcept
    {
        const auto value = tkui_edit_line_get_selection(handle_, start, length);
        remember_status(value);
        return value;
    }

    /**
     * @brief Returns the start of the selection or the position of the cart.
     * @return Starts the selection in UTF-16 elements from zero; no selection of the cart position.
     */
    int selection_start() const noexcept
    {
        int value = 0;
        get_selection(&value, nullptr);
        return value;
    }

    /**
     * @brief Returns the length of the selection in UTF-16 units.
     * @return The length of the selection in UTF-16 elements is either 0 without selection or in
     *     case of error.
     */
    int selection_length() const noexcept
    {
        int value = 0;
        get_selection(nullptr, &value);
        return value;
    }

    /**
     * @brief Checks for the existence of selected text.
     * @return true if the selection length is non-zero, otherwise false, including read error.
     */
    bool has_selection() const noexcept
    {
        return selection_length() != 0;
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
        return tkui_edit_line_get_selected_text(handle_, buffer, capacity);
    }

    /**
     * @brief Reads an independent snapshot of the selected text.
     * @return An owning text snapshot. On failure, returns an empty snapshot with details in
     *     status().
     */
    tactik::text_snapshot selected_text() const noexcept
    {
        auto value = tactik::text_snapshot::read(
            /**
             * @brief Adapts the reading of the selected text for an independent snapshot.
             * @param buffer The wchar_t; nullptr buffer requests the size without copying.
             * @param capacity The number of wchar_t elements in the buffer with space for the
             *     terminating NUL.
             * @return The required number of wchar_t elements with a terminating NUL or 0 on
             *     error; the insufficient buffer is not changed.
             */
            [this](wchar_t *buffer, size_t capacity) noexcept
            {
                return get_selected_text(buffer, capacity);
            },
            app_,
            handle_);
        remember_status(value.status());
        return value;
    }

    /**
     * @brief Replaces the selection with a change event and the ability to undo the change.
     * @param text NUL-terminated wchar_t text, copied by the widget. An empty string clears the
     *     caption.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    widget replace_selection(const wchar_t *text) const noexcept
    {
        remember_status(tkui_edit_line_replace_selection(handle_, text));
        return *this;
    }

    /**
     * @brief Copy the selection to the Windows clipboard; password mode prevents copying.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    widget copy() const noexcept
    {
        remember_status(tkui_edit_line_copy(handle_));
        return *this;
    }

    /**
     * @brief Cuts the selection with a change event and the option to undo the change.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    widget cut() const noexcept
    {
        remember_status(tkui_edit_line_cut(handle_));
        return *this;
    }

    /**
     * @brief Inserts the first row from the Windows clipboard with the ability to undo the change.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    widget paste() const noexcept
    {
        remember_status(tkui_edit_line_paste(handle_));
        return *this;
    }

    /**
     * @brief Checks for a system undo operation.
     * @return true if there is an undo operation, otherwise false; false if there is an error.
     */
    bool can_undo() const noexcept
    {
        return tkui_edit_line_can_undo(handle_) != 0;
    }

    /**
     * @brief Performs a system undo operation with a change event.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    widget undo() const noexcept
    {
        remember_status(tkui_edit_line_undo(handle_));
        return *this;
    }

    /**
     * @brief Clears the system undo history.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    widget clear_undo() const noexcept
    {
        remember_status(tkui_edit_line_clear_undo(handle_));
        return *this;
    }

    /**
     * @brief Specifies a change sign for text without a change event.
     * @param value true sets the text change mark, false reset.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    widget modified(bool value) const noexcept
    {
        remember_status(tkui_edit_line_set_modified(handle_, value ? 1 : 0));
        return *this;
    }

    /**
     * @brief Checks for text changes since the last tkui_set_text or attribute reset.
     * @return A sign of text modification; returns false on error.
     */
    bool is_modified() const noexcept
    {
        return tkui_edit_line_get_modified(handle_) != 0;
    }

    /**
     * @brief Add an item with copied wide-string text and a borrowed data pointer.
     * @param text NUL-terminated wchar_t text, copied by the widget. An empty string clears the
     *     caption.
     * @param data Borrowing data of the item; the library does not release it.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    widget add_item(const wchar_t *text, void *data = nullptr) const noexcept
    {
        const auto control_kind = kind();
        if (control_kind == TKUI_TREE_VIEW)
        {
            add_item(tree_items::root, text, data);
            return *this;
        }
        remember_status(is_list_kind(control_kind) ? tkui_list_view_add_item(handle_, text, data)
                                                   : tkui_combo_box_add_item(handle_, text, data));
        return *this;
    }

    /**
     * @brief Adds a tree node; parent=-1 means root, error returns -1.
     * @param parent A permanent parent identifier; tree_items::root (-1) indicates the root.
     * @param text NUL-terminated wchar_t text, copied by the widget. An empty string clears the
     *     caption.
     * @param data Borrowing data of the item; the library does not release it.
     * @return Persistent identifier of the new host or -1 on error.
     */
    int add_item(int parent, const wchar_t *text, void *data = nullptr) const noexcept
    {
        const int item = tkui_tree_view_add_item(handle_, parent, text, data);
        if (item < 0)
        {
            remember_status(app_ ? tkui_app_last_status(app_) : TKUI_ERROR_ARGUMENT);
        }
        return item;
    }

    /**
     * @brief Inserts a node before the neighboring node; before=-1 adds to the end of the branch.
     * @param parent A permanent parent identifier; tree_items::root (-1) indicates the root.
     * @param before The identifier of the neighboring node; -1 inserts at the end of the branch.
     * @param text NUL-terminated wchar_t text, copied by the widget. An empty string clears the
     *     caption.
     * @param data Borrowing data of the item; the library does not release it.
     * @return The permanent identifier of the inserted host or -1 on error.
     */
    int insert_item(int parent,
                    int before,
                    const wchar_t *text,
                    void *data = nullptr) const noexcept
    {
        const int item = tkui_tree_view_insert_item(handle_, parent, before, text, data);
        if (item < 0)
        {
            remember_status(app_ ? tkui_app_last_status(app_) : TKUI_ERROR_ARGUMENT);
        }
        return item;
    }

    /**
     * @brief Inserts a list row or drop-down list item under the specified index.
     * @param index Zero-based item or row index, or the stable node ID for a tree.
     * @param text NUL-terminated wchar_t text, copied by the widget. An empty string clears the
     *     caption.
     * @param data Borrowing data of the item; the library does not release it.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    widget insert_item(int index, const wchar_t *text, void *data = nullptr) const noexcept
    {
        remember_status(is_list_kind(kind())
                            ? tkui_list_view_insert_item(handle_, index, text, data)
                            : tkui_combo_box_insert_item(handle_, index, text, data));
        return *this;
    }

    /**
     * @brief Removes an item, row, or node with children; changing the selection creates
     *     TKUI_CHANGE.
     * @param index Zero-based item or row index, or the stable node ID for a tree.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    widget remove_item(int index) const noexcept
    {
        const auto control_kind = kind();
        if (control_kind == TKUI_TAB_VIEW)
        {
            remember_status(tkui_tab_view_remove_item(handle_, index));
            return *this;
        }
        if (control_kind == TKUI_TREE_VIEW)
        {
            remember_status(tkui_tree_view_remove_item(handle_, index));
            return *this;
        }
        remember_status(is_list_kind(control_kind) ? tkui_list_view_remove_item(handle_, index)
                                                   : tkui_combo_box_remove_item(handle_, index));
        return *this;
    }

    /**
     * @brief Atomically replaces navigation path items without an event.
     * @param values Items with non-zero text; captions are copied, data is borrowed. nullptr is
     *     assumed with count == 0.
     * @param count Number of points from zero; zero clears the path.
     * @return This is a reference with a replacement result; in case of error, the previous path is
     *     retained.
     */
    widget breadcrumb_items(const tactik::breadcrumb_item *values, int count) const noexcept
    {
        remember_status(tkui_breadcrumb_bar_set_items(handle_, values, count));
        return *this;
    }

    /**
     * @brief Removes all path or list items, rows, or tree nodes, and deselects them.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    widget clear_items() const noexcept
    {
        const auto control_kind = kind();
        if (control_kind == TKUI_BREADCRUMB_BAR)
        {
            remember_status(tkui_breadcrumb_bar_set_items(handle_, nullptr, 0));
            return *this;
        }
        if (control_kind == TKUI_TREE_VIEW)
        {
            remember_status(tkui_tree_view_clear(handle_));
            return *this;
        }
        remember_status(is_list_kind(control_kind) ? tkui_list_view_clear(handle_)
                                                   : tkui_combo_box_clear(handle_));
        return *this;
    }

    /**
     * @brief Enables or disables the external ListView model with row cleanup.
     * @param source Copyable description with required get_count, get_id, find_id and get_text;
     *     nullptr disables the model. context is borrowed before the list is disabled or
     *     deleted.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    widget data_source(const list_view_data_source *source) const noexcept
    {
        remember_status(tkui_list_view_set_data_source(handle_, source));
        return *this;
    }

    /**
     * @brief Attaches the copyable description of the ListView external model.
     * @param source Model description; context borrowed before the list is disabled or deleted.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    widget data_source(const list_view_data_source &source) const noexcept
    {
        return data_source(&source);
    }

    /**
     * @brief Checks for a connected external ListView model.
     * @return true if the model is connected, false if the model is owned or error.
     */
    bool has_data_source() const noexcept
    {
        return tkui_list_view_has_data_source(handle_) != 0;
    }

    /**
     * @brief Specifies an external text entry without re-entering the source list API.
     * @param writer ID record handler; nullptr prevents editing external strings.
     * @param context Borrowing context that lives until writer is replaced or list is deleted;
     *     nullptr is allowed. The handler preserves the number, order, and ID of records.
     * @return A reference to the same component with the first saved configuration error.
     */
    widget edit_writer(list_view_write_text_fn writer, void *context = nullptr) const noexcept
    {
        remember_status(tkui_list_view_set_edit_writer(handle_, writer, context));
        return *this;
    }

    /**
     * @brief Opens the native editor of the cell or tree caption when editable is enabled.
     * @param index The ListView string index from zero or the TreeView node's permanent ID.
     * @param column The logical column from zero; for a tree and a list without columns only 0.
     * @return A link with the result of opening; an event prohibition or an inaccessible cell
     *     returns an error.
     */
    widget begin_edit(int index, int column = 0) const noexcept
    {
        remember_status(tkui_get_kind(handle_) == TKUI_TREE_VIEW && column == 0
                            ? tkui_tree_view_begin_edit(handle_, index)
                            : tkui_list_view_begin_edit(handle_, index, column));
        return *this;
    }

    /**
     * @brief Validates and saves the text of a cell or a node caption.
     * @return A link with the save result; a validation error leaves the editor open.
     */
    widget commit_edit() const noexcept
    {
        remember_status(tkui_get_kind(handle_) == TKUI_TREE_VIEW
                            ? tkui_tree_view_commit_edit(handle_)
                            : tkui_list_view_commit_edit(handle_));
        return *this;
    }

    /**
     * @brief Closes the cell or caption editor and cancels the text entered.
     * @return The link is undone; the saved model is not changed.
     */
    widget cancel_edit() const noexcept
    {
        remember_status(tkui_get_kind(handle_) == TKUI_TREE_VIEW
                            ? tkui_tree_view_cancel_edit(handle_)
                            : tkui_list_view_cancel_edit(handle_));
        return *this;
    }

    /**
     * @brief Reads the coordinates of the current ListView cell editor.
     * @param index The string index acceptor from zero; nullptr skips the entry.
     * @param column A logical column number receiver; nullptr skips the record.
     * @return true if the editor is open, false if it is not open or there is an error.
     */
    bool edit_cell(int *index = nullptr, int *column = nullptr) const noexcept
    {
        return tkui_list_view_get_edit_cell(handle_, index, column) != 0;
    }

    /**
     * @brief Returns a reusable EditLine of cells or captions for input configuration.
     * @return Borrowed reference until component is destroyed; empty until first discovery.
     * @note When you finish typing, the editor is hidden; its validation rules are preserved.
     */
    widget edit_control() const noexcept
    {
        return widget(tkui_get_kind(handle_) == TKUI_TREE_VIEW
                          ? tkui_tree_view_get_edit_control(handle_)
                          : tkui_list_view_get_edit_control(handle_),
                      app_);
    }

    /**
     * @brief Reads the permanent ID of the editable tree node.
     * @return Host ID; -1 without active session or in case of error.
     */
    int edit_item() const noexcept
    {
        return tkui_tree_view_get_edit_item(handle_);
    }

    /**
     * @brief Updates the number and order of outer rows, maintaining the status by identifiers.
     * @return Copy the reference to the same component with the first saved configuration
     *     error; own strings give TKUI_ERROR_ARGUMENT.
     */
    widget refresh_data() const noexcept
    {
        remember_status(tkui_list_view_refresh_data(handle_));
        return *this;
    }

    /**
     * @brief Redraws the range of outer strings without re-requiring the count.
     * @param first The first index from 0 to the number of memorized rows inclusive.
     * @param count Number of rows from 0 to the number of rows remembered minus first; 0 is
     *     acceptable.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    widget invalidate_rows(int first, int count) const noexcept
    {
        remember_status(tkui_list_view_invalidate_rows(handle_, first, count));
        return *this;
    }

    /**
     * @brief Reads the persistent identifier of the external ListView string.
     * @param index Index from 0 to the number of memorized rows minus one.
     * @return Non-zero identifier or 0 for error or custom strings.
     */
    list_view_item_id item_id(int index) const noexcept
    {
        return tkui_list_view_get_item_id(handle_, index);
    }

    /**
     * @brief Looks for the external index of ListView by a persistent identifier.
     * @param id The non-zero record identifier of the connected source.
     * @return Index either -1 for no record or error, including own strings.
     */
    int find_item_id(list_view_item_id id) const noexcept
    {
        return tkui_list_view_find_item_id(handle_, id);
    }

    /**
     * @brief Returns the number of path or list items, rows, tabs, or tree nodes.
     * @return Number of items, rows, tabs or tree nodes, or zero on error.
     */
    int count() const noexcept
    {
        const auto control_kind = kind();
        if (control_kind == TKUI_BREADCRUMB_BAR)
        {
            return tkui_breadcrumb_bar_get_count(handle_);
        }
        if (control_kind == TKUI_TAB_VIEW)
        {
            return tkui_tab_view_get_count(handle_);
        }
        if (control_kind == TKUI_TREE_VIEW)
        {
            return tkui_tree_view_count(handle_);
        }
        return is_list_kind(control_kind) ? tkui_list_view_count(handle_)
                                          : tkui_combo_box_count(handle_);
    }

    /**
     * @brief Reads the text of the item; returns the number of Unicode wchar_t elements
     * (wchar_t) with a terminating NUL.
     * @param index Zero-based item or row index, or the stable node ID for a tree.
     * @param buffer Destination wchar_t buffer, or nullptr to query the required capacity.
     * @param capacity Buffer capacity in wchar_t elements, including room for the terminator.
     * @note For the path, index specifies the source number, including hidden items. The small
     *     buffer is not changed.
     * @return Required capacity with a terminating NUL or 0 in case of error.
     */
    size_t get_item_text(int index, wchar_t *buffer = nullptr, size_t capacity = 0) const noexcept
    {
        const auto control_kind = kind();
        if (control_kind == TKUI_BREADCRUMB_BAR)
        {
            return tkui_breadcrumb_bar_get_item_text(handle_, index, buffer, capacity);
        }
        if (control_kind == TKUI_TREE_VIEW)
        {
            return tkui_tree_view_get_item_text(handle_, index, buffer, capacity);
        }
        return is_list_kind(control_kind)
                   ? tkui_list_view_get_item_text(handle_, index, 0, buffer, capacity)
                   : tkui_combo_box_get_item_text(handle_, index, buffer, capacity);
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
        return tkui_list_view_get_item_text(handle_, index, column, buffer, capacity);
    }

    /**
     * @brief Returns an independent copy of the caption of a path, item, first column, or tree
     *     node.
     * @param index Zero-based item or row index, or the stable node ID for a tree.
     * @return A snapshot of the text with its own reading result.
     * @note For the path, index specifies the source number, including hidden items.
     */
    tactik::text_snapshot item_text(int index) const noexcept
    {
        auto value = tactik::text_snapshot::read(
            /**
             * @brief Adapts the reading of paragraph or cell text for an independent snapshot.
             * @param buffer The wchar_t; nullptr buffer requests the size without copying.
             * @param capacity The number of wchar_t elements in the buffer with space for the
             *     terminating NUL.
             * @return The required number of wchar_t elements with a terminating NUL or 0 on
             *     error; the insufficient buffer is not changed.
             */
            [this, index](wchar_t *buffer, size_t capacity) noexcept
            {
                return get_item_text(index, buffer, capacity);
            },
            app_,
            handle_);
        remember_status(value.status());
        return value;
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
        auto value = tactik::text_snapshot::read(
            /**
             * @brief Adapts the reading of paragraph or cell text for an independent snapshot.
             * @param buffer The wchar_t; nullptr buffer requests the size without copying.
             * @param capacity The number of wchar_t elements in the buffer with space for the
             *     terminating NUL.
             * @return The required number of wchar_t elements with a terminating NUL or 0 on
             *     error; the insufficient buffer is not changed.
             */
            [this, index, column](wchar_t *buffer, size_t capacity) noexcept
            {
                return get_item_text(index, column, buffer, capacity);
            },
            app_,
            handle_);
        remember_status(value.status());
        return value;
    }

    /**
     * @brief Changes the text of a list item, first column of a table, or tree node.
     * @param index Zero-based item or row index, or the stable node ID for a tree.
     * @param text NUL-terminated wchar_t text, copied by the widget. An empty string clears the
     *     caption.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    widget item_text(int index, const wchar_t *text) const noexcept
    {
        const auto control_kind = kind();
        if (control_kind == TKUI_TREE_VIEW)
        {
            remember_status(tkui_tree_view_set_item_text(handle_, index, text));
            return *this;
        }
        remember_status(is_list_kind(control_kind)
                            ? tkui_list_view_set_item_text(handle_, index, 0, text)
                            : tkui_combo_box_set_item_text(handle_, index, text));
        return *this;
    }

    /**
     * @brief Changes the text of the copying list cell.
     * @param index Zero-based item or row index, or the stable node ID for a tree.
     * @param column Zero-based column index.
     * @param text NUL-terminated wchar_t text, copied by the widget. An empty string clears the
     *     caption.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    widget item_text(int index, int column, const wchar_t *text) const noexcept
    {
        remember_status(tkui_list_view_set_item_text(handle_, index, column, text));
        return *this;
    }

    /**
     * @brief Return the item's borrowed data pointer.
     * @param index Zero-based item or row index, or the stable node ID for a tree.
     * @return Borrowing data or nullptr if no data or error.
     * @note For the path, index specifies the source number, including hidden items.
     */
    void *item_data(int index) const noexcept
    {
        const auto control_kind = kind();
        if (control_kind == TKUI_BREADCRUMB_BAR)
        {
            return tkui_breadcrumb_bar_get_item_data(handle_, index);
        }
        if (control_kind == TKUI_TREE_VIEW)
        {
            return tkui_tree_view_get_item_data(handle_, index);
        }
        return is_list_kind(control_kind) ? tkui_list_view_get_item_data(handle_, index)
                                          : tkui_combo_box_get_item_data(handle_, index);
    }

    /**
     * @brief Changes the pointer of the item without transferring memory ownership.
     * @param index Zero-based item or row index, or the stable node ID for a tree.
     * @param data Borrowing data of the item; the library does not release it.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    widget item_data(int index, void *data) const noexcept
    {
        const auto control_kind = kind();
        if (control_kind == TKUI_TREE_VIEW)
        {
            remember_status(tkui_tree_view_set_item_data(handle_, index, data));
            return *this;
        }
        remember_status(is_list_kind(control_kind)
                            ? tkui_list_view_set_item_data(handle_, index, data)
                            : tkui_combo_box_set_item_data(handle_, index, data));
        return *this;
    }

    /**
     * @brief Finds the first item with an exact match of the text; returns -1 if it is not.
     * @param text The searched wchar_t with a terminating NUL; is compared without ownership
     *     transfer.
     * @return The matching index or tree node ID, or -1 on a miss or error.
     */
    int find_text(const wchar_t *text) const noexcept
    {
        const auto control_kind = kind();
        if (control_kind == TKUI_TREE_VIEW)
        {
            return tkui_tree_view_find_text(handle_, tree_items::root, text);
        }
        return is_list_kind(control_kind) ? tkui_list_view_find_text(handle_, 0, text)
                                          : tkui_combo_box_find_text(handle_, text);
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
        return tkui_list_view_find_text(handle_, column, text);
    }

    /**
     * @brief Returns the current list row or the selected drop-down list item, otherwise -1.
     * @return Zero-based current index, or -1 for no current item or on error.
     */
    int current_index() const noexcept
    {
        const auto control_kind = kind();
        if (control_kind == TKUI_TAB_VIEW)
        {
            return tkui_tab_view_get_current_index(handle_);
        }
        return is_list_kind(control_kind) ? tkui_list_view_get_current_index(handle_)
                                          : tkui_combo_box_get_current_index(handle_);
    }

    /**
     * @brief Selects a string or item; -1 deselects. Changes are created by TKUI_CHANGE.
     * @param index Zero-based item or row index, or the stable node ID for a tree.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    widget current_index(int index) const noexcept
    {
        const auto control_kind = kind();
        if (control_kind == TKUI_TAB_VIEW)
        {
            remember_status(tkui_tab_view_set_current_index(handle_, index));
            return *this;
        }
        remember_status(is_list_kind(control_kind)
                            ? tkui_list_view_set_current_index(handle_, index)
                            : tkui_combo_box_set_current_index(handle_, index));
        return *this;
    }

    /**
     * @brief Adds a list column with width in points and text alignment.
     * @param text NUL-terminated wchar_t text, copied by the widget. An empty string clears the
     *     caption.
     * @param width The width of the column in points.
     * @param align Horizontal alignment of text: left, center or right.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    widget add_column(const wchar_t *text,
                      int width,
                      tkui_text_align align = TKUI_TEXT_LEFT) const noexcept
    {
        remember_status(tkui_list_view_add_column(handle_, text, width, align));
        return *this;
    }

    /**
     * @brief Returns the number of columns in a list.
     * @return Number of columns; returns 0 on error.
     */
    int column_count() const noexcept
    {
        return tkui_list_view_column_count(handle_);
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
        return tkui_list_view_get_column_text(handle_, column, buffer, capacity);
    }

    /**
     * @brief Reads the independent snapshot of the column header.
     * @param column Zero-based column index.
     * @return An owning text snapshot. On failure, returns an empty snapshot with details in
     *     status().
     */
    tactik::text_snapshot column_text(int column) const noexcept
    {
        auto value = tactik::text_snapshot::read(
            /**
             * @brief Adapts the reading of the column header for an independent snapshot.
             * @param buffer The wchar_t; nullptr buffer requests the size without copying.
             * @param capacity The number of wchar_t elements in the buffer with space for the
             *     terminating NUL.
             * @return The required number of wchar_t elements with a terminating NUL or 0 on
             *     error; the insufficient buffer is not changed.
             */
            [this, column](wchar_t *buffer, size_t capacity) noexcept
            {
                return get_column_text(column, buffer, capacity);
            },
            app_,
            handle_);
        remember_status(value.status());
        return value;
    }

    /**
     * @brief Replaces the column header, preserving rows, selection, and sorting.
     * @param column Zero-based column index.
     * @param text NUL-terminated wchar_t text, copied by the widget. An empty string clears the
     *     caption.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    widget column_text(int column, const wchar_t *text) const noexcept
    {
        remember_status(tkui_list_view_set_column_text(handle_, column, text));
        return *this;
    }

    /**
     * @brief Returns the alignment of the header text and column cells.
     * @param column Zero-based column index.
     * @return Align the heading and column cells; if not, TKUI_TEXT_LEFT.
     */
    tkui_text_align column_alignment(int column) const noexcept
    {
        return tkui_list_view_get_column_alignment(handle_, column);
    }

    /**
     * @brief Specifies the alignment of the header text and column cells.
     * @param column Zero-based column index.
     * @param alignment Horizontal alignment of text: left, center or right.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    widget column_alignment(int column, tkui_text_align alignment) const noexcept
    {
        remember_status(tkui_list_view_set_column_alignment(handle_, column, alignment));
        return *this;
    }

    /**
     * @brief Reads the width of a list column at the given points.
     * @param column Zero-based column index.
     * @return Column width in points or 0 in case of error.
     */
    int column_width(int column) const noexcept
    {
        return tkui_list_view_get_column_width(handle_, column);
    }

    /**
     * @brief Changes the width of the list column at the pointer points.
     * @param column Zero-based column index.
     * @param width The width of the column in points.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    widget column_width(int column, int width) const noexcept
    {
        remember_status(tkui_list_view_set_column_width(handle_, column, width));
        return *this;
    }

    /**
     * @brief Sets the width by the current font, DPI and table indentation.
     * @param column The logical index of the column created from zero.
     * @param mode Title, data or maximum of both sources.
     * @return A reference to the same component with the first saved configuration error.
     */
    widget autosize_column(int column, tkui_list_view_column_autosize mode) const noexcept
    {
        remember_status(tkui_list_view_autosize_column(handle_, column, mode));
        return *this;
    }

    /**
     * @brief Changes only the order of displaying columns, while preserving the logical indexes of
     *     the data.
     * @param order Borrowing left-to-right index rearrangement; NULL is allowed at count=0.
     * @param count The exact number of columns created.
     * @return A reference to the same component with the first saved configuration error.
     */
    widget column_order(const int *order, int count) const noexcept
    {
        remember_status(tkui_list_view_set_column_order(handle_, order, count));
        return *this;
    }

    /**
     * @brief Copy the logical column indexes from left to right.
     * @param order Output array on count elements; NULL is allowed if count=0.
     * @param count The exact number of columns created; if error occurs, the array is not changed.
     * @return TKUI_OK either argument or thread error.
     */
    tkui_status get_column_order(int *order, int count) const noexcept
    {
        return tkui_list_view_get_column_order(handle_, order, count);
    }

    /**
     * @brief Finds the column index by display position.
     * @param position Position left to right from zero.
     * @return Boolean index or -1 on error.
     */
    int column_at(int position) const noexcept
    {
        return tkui_list_view_get_column_at(handle_, position);
    }

    /**
     * @brief Finds the display position of a logical column.
     * @param column The logical index of the column created from zero.
     * @return Position left to right from zero or -1 in case of error.
     */
    int column_position(int column) const noexcept
    {
        return tkui_list_view_get_column_position(handle_, column);
    }

    /**
     * @brief Enables mouse width change; disabling cancels the current gesture.
     * @param enabled true enables the mode that is disabled by default.
     * @return A reference to the same component with the first saved configuration error.
     */
    widget columns_resizable(bool enabled) const noexcept
    {
        remember_status(tkui_list_view_set_columns_resizable(handle_, enabled ? 1 : 0));
        return *this;
    }

    /**
     * @brief Reads the resolution of mouse width change.
     * @return true if enabled; false if disabled or error.
     */
    bool columns_resizable() const noexcept
    {
        return tkui_list_view_is_columns_resizable(handle_) != 0;
    }

    /**
     * @brief Allows mouse column repositioning; disabling cancels the current gesture.
     * @param enabled true enables the mode that is disabled by default.
     * @return A reference to the same component with the first saved configuration error.
     */
    widget columns_reorderable(bool enabled) const noexcept
    {
        remember_status(tkui_list_view_set_columns_reorderable(handle_, enabled ? 1 : 0));
        return *this;
    }

    /**
     * @brief Reads the permission to rearrange columns with the mouse.
     * @return true if enabled; false if disabled or error.
     */
    bool columns_reorderable() const noexcept
    {
        return tkui_list_view_is_columns_reorderable(handle_) != 0;
    }

    /**
     * @brief Removes all columns in the list.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    widget clear_columns() const noexcept
    {
        remember_status(tkui_list_view_clear_columns(handle_));
        return *this;
    }

    /**
     * @brief Stable sorts rows by selected comparison in ascending or descending order.
     * @param column Zero-based column index.
     * @param order The direction of sorting the rows: ascending or descending.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    widget sort(int column, tkui_list_view_sort_order order) const noexcept
    {
        remember_status(tkui_list_view_sort(handle_, column, order));
        return *this;
    }

    /**
     * @brief Specifies a string comparison and the comparison data without transferring
     * ownership; nullptr returns a text comparison.
     * @param compare A string comparison function; returns a negative number, zero, or positive
     *     number.
     * @param context Borrowing data; must live until the comparator is replaced or the list is
     *     deleted.
     * @note The handler gets the indexes before sorting and can only read the source list. A
     * negative, zero or positive result sets the order in ascending order. The library applies
     * the direction; the comparison data exists until the handler is replaced or the item is
     * deleted.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    widget sort_compare(list_view_compare_fn compare, void *context = nullptr) const noexcept
    {
        remember_status(tkui_list_view_set_sort_compare(handle_, compare, context));
        return *this;
    }

    /**
     * @brief Returns the index of the sorted column or -1 without a sort mark.
     * @return The last sort column is either -1 without sorting or with error.
     */
    int sort_column() const noexcept
    {
        return tkui_list_view_get_sort_column(handle_);
    }

    /**
     * @brief Reads the sorting direction; none means no check mark.
     * @return The last sort path or TKUI_LIST_VIEW_SORT_NONE if missing or in error.
     */
    tkui_list_view_sort_order sort_order() const noexcept
    {
        return tkui_list_view_get_sort_order(handle_);
    }

    /**
     * @brief Enables sorting by header click; initial value false.
     * @param enabled true allows click-to-sort, false disables.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    widget sortable(bool enabled) const noexcept
    {
        remember_status(tkui_list_view_set_sortable(handle_, enabled ? 1 : 0));
        return *this;
    }

    /**
     * @brief Checks whether the header click sort is enabled.
     * @return true if click-to-sort is enabled, otherwise false.
     */
    bool sortable() const noexcept
    {
        return tkui_list_view_is_sortable(handle_) != 0;
    }

    /**
     * @brief Reads the list view mode.
     * @return Presentation; returns a regular list on error.
     */
    tkui_list_view_mode view() const noexcept
    {
        return tkui_list_view_get_view(handle_);
    }

    /**
     * @brief Selects a caption list or a table with column headers.
     * @param mode Display the list as simple rows or a table.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    widget view(tkui_list_view_mode mode) const noexcept
    {
        remember_status(tkui_list_view_set_view(handle_, mode));
        return *this;
    }

    /**
     * @brief Reads the selection behavior after the current list or tree item is deleted.
     * @return The specified mode or component_default for inappropriate view or access error.
     */
    tactik::selection_after_remove selection_after_remove() const noexcept
    {
        return tkui_get_selection_after_remove(handle_);
    }

    /**
     * @brief Sets the selection after the current ListBox, ListView, or TreeView is deleted.
     * @param mode The default behavior, deselect or next item with a previous item at the end;
     *     an empty component discards the current item.
     * @return The link with the first saved error; another type or incorrect mode returns an error.
     * @note In multiple mode, deleting only the selected but not the current item does not move
     *     the current position.
     */
    widget selection_after_remove(tactik::selection_after_remove mode) const noexcept
    {
        remember_status(tkui_set_selection_after_remove(handle_, mode));
        return *this;
    }

    /**
     * @brief Reads the row selection mode of the list.
     * @return Selection mode; returns a single selection on error.
     */
    tkui_list_view_selection_mode selection_mode() const noexcept
    {
        return tkui_list_view_get_selection_mode(handle_);
    }

    /**
     * @brief Specifies the mode of highlighting the list rows, including none and multiple.
     * @param mode A valid list_view_selection_mode value; numeric values are preserved.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    widget selection_mode(tkui_list_view_selection_mode mode) const noexcept
    {
        remember_status(tkui_list_view_set_selection_mode(handle_, mode));
        return *this;
    }

    /**
     * @brief Selects a row in a list or a node in a tree, based on the selection mode.
     * @param index Zero-based item or row index, or the stable node ID for a tree.
     * @param selected true selects an item or node, false deselects.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    widget item_selected(int index, bool selected = true) const noexcept
    {
        if (tkui_get_kind(handle_) == TKUI_TREE_VIEW)
        {
            remember_status(tkui_tree_view_set_item_selected(handle_, index, selected ? 1 : 0));
            return *this;
        }
        remember_status(tkui_list_view_set_item_selected(handle_, index, selected ? 1 : 0));
        return *this;
    }

    /**
     * @brief Checks the selection of a list row or tree node.
     * @param index Zero-based item or row index, or the stable node ID for a tree.
     * @return Widget kind, or TKUI_KIND_INVALID for a missing or deleted widget.
     */
    bool is_item_selected(int index) const noexcept
    {
        if (tkui_get_kind(handle_) == TKUI_TREE_VIEW)
        {
            return tkui_tree_view_is_item_selected(handle_, index) != 0;
        }
        return tkui_list_view_is_item_selected(handle_, index) != 0;
    }

    /**
     * @brief Returns the number of selected rows in a list or tree node.
     * @return Widget kind, or TKUI_KIND_INVALID for a missing or deleted widget.
     */
    int selected_count() const noexcept
    {
        if (tkui_get_kind(handle_) == TKUI_TREE_VIEW)
        {
            return tkui_tree_view_get_selected_count(handle_);
        }
        return tkui_list_view_selected_count(handle_);
    }

    /**
     * @brief Shows a list row or tree node; for a tree, displays its ancestors.
     * @param index Zero-based item or row index, or the stable node ID for a tree.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    widget ensure_visible(int index) const noexcept
    {
        if (tkui_get_kind(handle_) == TKUI_TREE_VIEW)
        {
            remember_status(tkui_tree_view_ensure_visible(handle_, index));
            return *this;
        }
        remember_status(tkui_list_view_ensure_visible(handle_, index));
        return *this;
    }

    /**
     * @brief Specifies the height of the list or tree rows in terms of points; 0 selects the height
     *     by font.
     * @param height The height of the line in points; zero selects the font size.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    widget row_height(int height) const noexcept
    {
        if (tkui_get_kind(handle_) == TKUI_TREE_VIEW)
        {
            remember_status(tkui_tree_view_set_row_height(handle_, height));
            return *this;
        }
        remember_status(tkui_list_view_set_row_height(handle_, height));
        return *this;
    }

    /**
     * @brief Reads the height setting for list or tree rows; 0 means automatic height.
     * @return Widget kind, or TKUI_KIND_INVALID for a missing or deleted widget.
     */
    int row_height() const noexcept
    {
        if (tkui_get_kind(handle_) == TKUI_TREE_VIEW)
        {
            return tkui_tree_view_get_row_height(handle_);
        }
        return tkui_list_view_get_row_height(handle_);
    }

    /**
     * @brief Reserves space for nodes without creating items.
     * @param capacity The number of hosts for which memory is reserved; no hosts are created.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    widget reserve_items(int capacity) const noexcept
    {
        remember_status(tkui_tree_view_reserve(handle_, capacity));
        return *this;
    }

    /**
     * @brief Reads the parent node; root nodes return -1.
     * @param item A persistent identifier of an existing tree node.
     * @return The parent identifier; root node or error returns -1.
     */
    int item_parent(int item) const noexcept
    {
        return tkui_tree_view_get_parent(handle_, item);
    }

    /**
     * @brief Returns the first child; parent=-1 lists the root nodes.
     * @param parent A permanent parent identifier; tree_items::root (-1) indicates the root.
     * @return First child; parent_item_id == -1 selects the root, absence returns -1.
     */
    int first_child(int parent = tree_items::root) const noexcept
    {
        return tkui_tree_view_get_first_child(handle_, parent);
    }

    /**
     * @brief Returns the next node with the same parent or -1 if not.
     * @param item A persistent identifier of an existing tree node.
     * @return Next node with the same parent or -1 if not.
     */
    int next_sibling(int item) const noexcept
    {
        return tkui_tree_view_get_next_sibling(handle_, item);
    }

    /**
     * @brief Finds an exact match of the text among immediate descendants.
     * @param parent A permanent parent identifier; tree_items::root (-1) indicates the root.
     * @param text The searched wchar_t with a terminating NUL; is compared without ownership
     *     transfer.
     * @return The identifier of the first matched child is either -1 without a match or an error.
     */
    int find_child(int parent, const wchar_t *text) const noexcept
    {
        return tkui_tree_view_find_text(handle_, parent, text);
    }

    /**
     * @brief Reads the previous neighbor of the node.
     * @param item_id A persistent ID of an existing host.
     * @return Neighbor ID; -1 if missing or in error.
     */
    int previous_sibling(int item_id) const noexcept
    {
        return tkui_tree_view_get_previous_sibling(handle_, item_id);
    }

    /**
     * @brief Reads the depth of the node regardless of the discovery.
     * @param item_id A persistent ID of an existing host.
     * @return Number of ancestors from zero; -1 on error.
     */
    int item_depth(int item_id) const noexcept
    {
        return tkui_tree_view_get_item_depth(handle_, item_id);
    }

    /**
     * @brief Counts the rows of the expanded hierarchy, including the off-screen rows.
     * @return Number of rows; 0 for an empty tree or error.
     */
    int visible_count() const noexcept
    {
        return tkui_tree_view_get_visible_count(handle_);
    }

    /**
     * @brief Reads the persistent ID by row in the expanded hierarchy.
     * @param index The string index of zero, less than visible_count(); not a permanent ID.
     * @return Host ID; -1 on error.
     */
    int visible_item(int index) const noexcept
    {
        return tkui_tree_view_get_visible_item(handle_, index);
    }

    /**
     * @brief Reads the string index without unfolding ancestors and scrolling.
     * @param item_id A persistent ID of an existing host.
     * @return The string index from zero; -1 for a hidden node or error.
     */
    int visible_index(int item_id) const noexcept
    {
        return tkui_tree_view_get_visible_index(handle_, item_id);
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
        return tkui_tree_view_hit_test(handle_, x, y, part);
    }

    /**
     * @brief Moves a branch with ID, data, tags, and discovery.
     * @param item_id The persistent ID of the portable branch.
     * @param parent New parent or tree_items::root; loops are not allowed.
     * @param before The neighbor of the destination or tree_items::root for the end of the list.
     * @return Copy the link with the first error; the hidden current node moves to the visible
     *     parent.
     */
    widget move_tree_item(int item_id,
                          int parent = tree_items::root,
                          int before = tree_items::root) const noexcept
    {
        remember_status(tkui_tree_view_move_item(handle_, item_id, parent, before));
        return *this;
    }

    /**
     * @brief Returns the current navigation node; SINGLE also uses it for selection.
     * @return The current navigation node identifier either -1 without the current node or in case
     *     of error.
     */
    int current_item() const noexcept
    {
        return tkui_tree_view_get_current_item(handle_);
    }

    /**
     * @brief Changes the current node; in SINGLE changes the selection, in NONE/MULTIPLE only the
     *     navigation.
     * @param item A persistent identifier of an existing tree node.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    widget current_item(int item) const noexcept
    {
        remember_status(tkui_tree_view_set_current_item(handle_, item));
        return *this;
    }

    /**
     * @brief Reads the tree node selection mode.
     * @return Selection mode; returns SINGLE on error.
     */
    tree_view_selection_mode tree_selection_mode() const noexcept
    {
        return tkui_tree_view_get_selection_mode(handle_);
    }

    /**
     * @brief Specifies the mode of tree node selection.
     * @param mode Single choice, multiple choice or navigation only.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    widget selection_mode(tree_view_selection_mode mode) const noexcept
    {
        remember_status(tkui_tree_view_set_selection_mode(handle_, mode));
        return *this;
    }

    /**
     * @brief Lists the selected nodes by identifier, including collapsed branches.
     * @param index The sequence number in the set of selected nodes starting from zero.
     * @return The identifier of the selected host by serial number or -1 in case of error.
     */
    int selected_item(int index) const noexcept
    {
        return tkui_tree_view_get_selected_item(handle_, index);
    }

    /**
     * @brief Deselect the list or tree; the list retains the current row and scroll.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    widget clear_selection() const noexcept
    {
        if (is_list_kind(kind()))
        {
            remember_status(tkui_list_view_clear_selection(handle_));
            return *this;
        }
        remember_status(tkui_tree_view_clear_selection(handle_));
        return *this;
    }

    /**
     * @brief Copy the indexes of the selected list rows in ascending order.
     * @param indices Borrowing buffer or nullptr only when capacity=0.
     * @param capacity A non-negative number of places in the buffer; redundant indexes are not
     *     copied.
     * @return The total number of selected rows, including those that did not fit; -1 on error.
     */
    int get_selected_indices(int *indices = nullptr, int capacity = 0) const noexcept
    {
        return tkui_list_view_get_selected_indices(handle_, indices, capacity);
    }

    /**
     * @brief Finds the visible row, cell or header in the current list image.
     * @param x The client X coordinate in physical pixels; negative values are allowed.
     * @param y The client Y coordinate in physical pixels; negative values are allowed.
     * @return A snapshot with a logical column; NONE in case of failure or error, last_status
     *     stores the reason.
     */
    list_view_hit_result list_hit_test(int x, int y) const noexcept
    {
        list_view_hit_result result = { -1, -1, TKUI_LIST_VIEW_HIT_NONE };
        tkui_list_view_hit_test(handle_, x, y, &result);
        return result;
    }

    /**
     * @brief Reads the visible part of a list string without changing the selection or scrolling.
     * @param index Index an existing string from zero.
     * @param bounds Borrowing output in client pixels; reset on error.
     * @return TKUI_OK, including a completely hidden string with empty borders; otherwise error
     *     code.
     */
    tkui_status get_item_rect(int index, pixel_rect &bounds) const noexcept
    {
        return tkui_list_view_get_item_rect(handle_, index, &bounds);
    }

    /**
     * @brief Reads the visible part of the cell by the logical column of the list.
     * @param index Index an existing string from zero.
     * @param column A logical column; in LIST or without headers only 0 is allowed.
     * @param bounds Borrowing output in client pixels; reset on error.
     * @return TKUI_OK, including hidden cell with empty borders; otherwise error code.
     */
    tkui_status get_cell_rect(int index, int column, pixel_rect &bounds) const noexcept
    {
        return tkui_list_view_get_cell_rect(handle_, index, column, &bounds);
    }

    /**
     * @brief Reads the visible part of the table header without referring to an external source.
     * @param column The logical index of an existing column in DETAILS mode.
     * @param bounds Borrowing output in client pixels; reset on error.
     * @return TKUI_OK, including hidden header with empty borders; otherwise error code.
     */
    tkui_status get_header_rect(int column, pixel_rect &bounds) const noexcept
    {
        return tkui_list_view_get_header_rect(handle_, column, &bounds);
    }

    /**
     * @brief Checks whether the branch of the specified host is expanded.
     * @param item A persistent identifier of an existing tree node.
     * @return true for the branch unfolded, otherwise false; no node and error return false.
     */
    bool is_expanded(int item) const noexcept
    {
        return tkui_tree_view_is_expanded(handle_, item) != 0;
    }

    /**
     * @brief Changes the branch unfolding with the TKUI_EXPANDING undo event.
     * @param item A persistent identifier of an existing tree node.
     * @param expanded true expands the branch, false collapses it.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    widget expanded(int item, bool expanded = true) const noexcept
    {
        remember_status(tkui_tree_view_set_expanded(handle_, item, expanded ? 1 : 0));
        return *this;
    }

    /**
     * @brief Expand the source branches; nodes added by the handler are not included in this path.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    widget expand_all() const noexcept
    {
        remember_status(tkui_tree_view_expand_all(handle_));
        return *this;
    }

    /**
     * @brief It wraps up the open branches of the tree.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    widget collapse_all() const noexcept
    {
        remember_status(tkui_tree_view_collapse_all(handle_));
        return *this;
    }

    /**
     * @brief Checks for children or a trait of a branch that has not yet been loaded.
     * @param item A persistent identifier of an existing tree node.
     * @return true if children or deferred-loading hints are present, otherwise false; if error
     *     false.
     */
    bool can_expand(int item) const noexcept
    {
        return tkui_tree_view_can_expand(handle_, item) != 0;
    }

    /**
     * @brief Marks a branch that has not yet been loaded for deferred child addition.
     * @param item A persistent identifier of an existing tree node.
     * @param value true shows the deferred branch flag, false removes it.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    widget children_hint(int item, bool value) const noexcept
    {
        remember_status(tkui_tree_view_set_children_hint(handle_, item, value ? 1 : 0));
        return *this;
    }

    /**
     * @brief Returns the unchecked, checked, or partial check of a node.
     * @param item A persistent identifier of an existing tree node.
     * @return The status of the node check; if it is not checked, it is considered unchecked.
     */
    tree_check_state check_state(int item) const noexcept
    {
        return tkui_tree_view_get_check_state(handle_, item);
    }

    /**
     * @brief Changes the check mark of the node with the TKUI_ITEM_CHECK event without changing the
     *     check mark of the children.
     * @param item A persistent identifier of an existing tree node.
     * @param state Node mark removed, set or partially marked.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    widget check_state(int item, tree_check_state state) const noexcept
    {
        remember_status(tkui_tree_view_set_check_state(handle_, item, state));
        return *this;
    }

    /**
     * @brief Reads the configuration of independent checkboxes; MULTIPLE always shows checkboxes.
     * @return Flags explicitly enabled independent flags or false on error.
     */
    bool checkboxes() const noexcept
    {
        return tkui_tree_view_get_checkboxes(handle_) != 0;
    }

    /**
     * @brief Shows independent checkboxes; in MULTIPLE only checkboxes are visible.
     * @param enabled true shows independent node checkboxes, false hides them.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    widget checkboxes(bool enabled) const noexcept
    {
        remember_status(tkui_tree_view_set_checkboxes(handle_, enabled ? 1 : 0));
        return *this;
    }

    /**
     * @brief Returns the indentation step between the levels of the tree at the given points.
     * @return The nesting step in the pointer; returns 0 on error.
     */
    int indentation() const noexcept
    {
        return tkui_tree_view_get_indentation(handle_);
    }

    /**
     * @brief Specifies the step of indentation between the levels of the tree at the given points.
     * @param width The spacing between the levels of the tree at the given points.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    widget indentation(int width) const noexcept
    {
        remember_status(tkui_tree_view_set_indentation(handle_, width));
        return *this;
    }

    /**
     * @brief Sorts the children of the parent, keeping the identifiers and the selected node.
     * @param parent A permanent parent identifier; tree_items::root (-1) indicates the root.
     * @param recursive true also sorts all nested branches, false only immediate descendants.
     * @param descending true selects decreasing text, false selects increasing text.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    widget sort_children(int parent = tree_items::root,
                         bool recursive = false,
                         bool descending = false) const noexcept
    {
        remember_status(
            tkui_tree_view_sort(handle_, parent, recursive ? 1 : 0, descending ? 1 : 0));
        return *this;
    }

    /**
     * @brief Postpones rebuilding of visible strings until the end of the external change group.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    widget begin_update() const noexcept
    {
        remember_status(tkui_tree_view_begin_update(handle_));
        return *this;
    }

    /**
     * @brief Completes the tree changes group; the last group updates the rows and the selection
     *     event.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    widget end_update() const noexcept
    {
        remember_status(tkui_tree_view_end_update(handle_));
        return *this;
    }

    /**
     * @brief Selects the field date; nullptr clears the value without the change event.
     * @param value Gregorian date with year 1..9999; value is limited by range, pointer is
     *     borrowed before return, nullptr clears selection.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    widget picker_date(const tactik::date *value) const noexcept
    {
        remember_status(tkui_date_picker_set_date(handle_, value));
        return *this;
    }

    /**
     * @brief Reads the field date and the value indicator.
     * @param value Location for the selected date; zeros are written without selection, not changed
     *     on error.
     * @param has_value Place for the date or time attribute; true if selected, false if not
     *     selected.
     * @return TKUI_OK on success, or a tkui_status error code.
     */
    tactik::status get_picker_date(tactik::date &value, bool &has_value) const noexcept
    {
        int present = 0;
        const tkui_status result = tkui_date_picker_get_date(handle_, &value, &present);
        has_value = present != 0;
        remember_status(result);
        return result;
    }

    /**
     * @brief Specifies the inclusive limits of the date; nullptr removes the corresponding limit.
     * @param minimum Lower inclusive date with year 1..9999 or nullptr for boundary removal;
     *     not retained.
     * @param maximum Top inclusive date with year 1..9999 or nullptr for boundary removal; not
     *     retained.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    widget picker_range(const tactik::date *minimum, const tactik::date *maximum) const noexcept
    {
        remember_status(tkui_date_picker_set_range(handle_, minimum, maximum));
        return *this;
    }

    /**
     * @brief Reads the inclusive boundaries of the date picker.
     * @param minimum Location for the lower limit of the date range; not changed on error.
     * @param maximum Location for the upper limit of the date range; not changed on error.
     * @return TKUI_OK on success, or a tkui_status error code.
     */
    tactik::status get_picker_range(tactik::date &minimum, tactik::date &maximum) const noexcept
    {
        const tkui_status result = tkui_date_picker_get_range(handle_, &minimum, &maximum);
        remember_status(result);
        return result;
    }

    /**
     * @brief Sets the date selector locale; nullptr restores the system configuration.
     * @param name The locale name to be copied wchar_t with zero, e.g. L"ru-RU"; nullptr
     *     selects the user locale.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    widget picker_locale(const wchar_t *name) const noexcept
    {
        remember_status(tkui_date_picker_set_locale(handle_, name));
        return *this;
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
    size_t get_picker_locale(wchar_t *buffer = nullptr, size_t capacity = 0) const noexcept
    {
        return tkui_date_picker_get_locale(handle_, buffer, capacity);
    }

    /**
     * @brief Returns an independent snapshot of the date picker locale name.
     * @return An owning text snapshot. On failure, returns an empty snapshot with details in
     *     status().
     */
    tactik::text_snapshot picker_locale() const noexcept
    {
        auto value = tactik::text_snapshot::read(
            /**
             * @brief Adapts the reading of the date field locale for the text snapshot.
             * @param buffer The wchar_t or nullptr buffer for requesting the capacity.
             * @param capacity The buffer capacity in wchar_t elements, including zero.
             * @return Required capacity with zero or 0 in case of read error.
             */
            [this](wchar_t *buffer, size_t capacity) noexcept
            {
                return get_picker_locale(buffer, capacity);
            },
            app_,
            handle_);
        remember_status(value.status());
        return value;
    }

    /**
     * @brief Specifies the copyable tooltip of an empty date or time field.
     * @param text The wchar_t hint to be copied with zero; nullptr restores the default hint.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    widget picker_placeholder(const wchar_t *text) const noexcept
    {
        remember_status(tkui_picker_set_placeholder(handle_, text));
        return *this;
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
    size_t get_picker_placeholder(wchar_t *buffer = nullptr, size_t capacity = 0) const noexcept
    {
        return tkui_picker_get_placeholder(handle_, buffer, capacity);
    }

    /**
     * @brief Returns an independent snapshot of a date or time field tooltip.
     * @return An owning text snapshot. On failure, returns an empty snapshot with details in
     *     status().
     */
    tactik::text_snapshot picker_placeholder() const noexcept
    {
        auto value = tactik::text_snapshot::read(
            /**
             * @brief Adapts the reading of the empty selection field tooltip for a text snapshot.
             * @param buffer The wchar_t or nullptr buffer for requesting the capacity.
             * @param capacity The buffer capacity in wchar_t elements, including zero.
             * @return Required capacity with zero or 0 in case of read error.
             */
            [this](wchar_t *buffer, size_t capacity) noexcept
            {
                return get_picker_placeholder(buffer, capacity);
            },
            app_,
            handle_);
        remember_status(value.status());
        return value;
    }

    /**
     * @brief Opens or closes the date or time selector pop-up.
     * @param value true opens the panel of the visible available component; false closes it.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    widget picker_open(bool value) const noexcept
    {
        remember_status(tkui_picker_set_open(handle_, value ? 1 : 0));
        return *this;
    }

    /**
     * @brief Checks whether the selection pop-up is open.
     * @return true if the selection pane is expanded, otherwise false; false if error occurs.
     */
    bool picker_open() const noexcept
    {
        return tkui_picker_get_open(handle_) != 0;
    }

    /**
     * @brief Sets the start of the drop-down calendar week: -1 for Windows, 0–6 from Monday.
     * @param day Start of week: -1 from local, 0 Monday, ..., 6 Sunday.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    widget picker_first_day_of_week(int day) const noexcept
    {
        remember_status(tkui_calendar_date_picker_set_first_day_of_week(handle_, day));
        return *this;
    }

    /**
     * @brief Reads the drop-down calendar week start configuration.
     * @return Start of week or -1 on error.
     */
    int picker_first_day_of_week() const noexcept
    {
        return tkui_calendar_date_picker_get_first_day_of_week(handle_);
    }

    /**
     * @brief Shows or hides the navigation to the current date in the drop-down calendar.
     * @param value true shows the transition to today's date, false hides it.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    widget picker_today_visible(bool value) const noexcept
    {
        remember_status(tkui_calendar_date_picker_set_today_visible(handle_, value ? 1 : 0));
        return *this;
    }

    /**
     * @brief Checks the visibility of the transition to today.
     * @return true for visible transition to today's date, otherwise false; false on error.
     */
    bool picker_today_visible() const noexcept
    {
        return tkui_calendar_date_picker_get_today_visible(handle_) != 0;
    }

    /**
     * @brief Specifies the visible fields of the composite date picker.
     * @param value A non-empty tkui_date_fields mask with only the day, month and year bits.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    widget picker_fields(unsigned value) const noexcept
    {
        remember_status(tkui_date_picker_set_fields(handle_, value));
        return *this;
    }

    /**
     * @brief Reads the attributes of the visible fields of the composite date picker.
     * @return The mask of the visible DatePicker fields or 0 on error.
     */
    unsigned picker_fields() const noexcept
    {
        return tkui_date_picker_get_fields(handle_);
    }

    /**
     * @brief Selects the time; nullptr clears the value without a change event.
     * @param value Time: hours 0..23, minutes 0..59; minutes rounded down to step. Pointer
     *     borrowed before return, nullptr clears selection.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    widget picker_time(const tactik::time *value) const noexcept
    {
        remember_status(tkui_time_picker_set_time(handle_, value));
        return *this;
    }

    /**
     * @brief Reads the time and the sign of value.
     * @param value The location for the selected time; zeros are written without selection, not
     *     changed on error.
     * @param has_value Place for the date or time attribute; true if selected, false if not
     *     selected.
     * @return TKUI_OK on success, or a tkui_status error code.
     */
    tactik::status get_picker_time(tactik::time &value, bool &has_value) const noexcept
    {
        int present = 0;
        const tkui_status result = tkui_time_picker_get_time(handle_, &value, &present);
        has_value = present != 0;
        remember_status(result);
        return result;
    }

    /**
     * @brief Specifies the twelve-hour or twenty-four-hour time display.
     * @param value The clock format of TKUI_CLOCK_12_HOUR or TKUI_CLOCK_24_HOUR.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    widget picker_clock_format(tactik::clock_format value) const noexcept
    {
        remember_status(tkui_time_picker_set_clock_format(handle_, value));
        return *this;
    }

    /**
     * @brief Reads the time display format.
     * @return The clock format or TKUI_CLOCK_12_HOUR if error.
     */
    tactik::clock_format picker_clock_format() const noexcept
    {
        return tkui_time_picker_get_clock_format(handle_);
    }

    /**
     * @brief Specifies a minute selection step from 1 to 59.
     * @param value Minute increment from 1 to 59; selected minutes are rounded down to multiple
     *     increment.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    widget picker_minute_increment(int value) const noexcept
    {
        remember_status(tkui_time_picker_set_minute_increment(handle_, value));
        return *this;
    }

    /**
     * @brief Reads the minute selection step.
     * @return Step minutes or 0 if error.
     */
    int picker_minute_increment() const noexcept
    {
        return tkui_time_picker_get_minute_increment(handle_);
    }

    /**
     * @brief Reads the selected calendar date; saves the error as a result of the reference.
     * @param value The selected Gregorian date; output parameter.
     * @return TKUI_OK on success, or a tkui_status error code.
     */
    tactik::status get_date(tactik::date &value) const noexcept
    {
        const tkui_status operation_status = tkui_calendar_get_date(handle_, &value);
        remember_status(operation_status);
        return operation_status;
    }

    /**
     * @brief Returns the selected calendar date or zero on error.
     * @return A copy of the selected date or time; zeros if no selection or error, the reason
     *     for the status() error.
     */
    tactik::date date() const noexcept
    {
        tactik::date value = {};
        get_date(value);
        return value;
    }

    /**
     * @brief Selects a calendar date without a TKUI_CHANGE event.
     * @param value The Gregorian date to select in the current allowed range.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    widget date(tactik::date value) const noexcept
    {
        remember_status(tkui_calendar_set_date(handle_, value));
        return *this;
    }

    /**
     * @brief Limits calendar dates to inclusive; nullptr removes the limit.
     * @param minimum Lower inclusive date; nullptr removes the limit.
     * @param maximum Upper inclusive date; nullptr removes the limit.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    widget range(const tactik::date *minimum, const tactik::date *maximum) const noexcept
    {
        remember_status(tkui_calendar_set_range(handle_, minimum, maximum));
        return *this;
    }

    /**
     * @brief Reads calendar boundaries; unlimited range is 01.01.0001–31.12.9999.
     * @param minimum Lower incl. date; output parameter.
     * @param maximum Upper inclined date; output parameter.
     * @return TKUI_OK on success, or a tkui_status error code.
     */
    tactik::status get_range(tactik::date &minimum, tactik::date &maximum) const noexcept
    {
        const tkui_status operation_status = tkui_calendar_get_range(handle_, &minimum, &maximum);
        remember_status(operation_status);
        return operation_status;
    }

    /**
     * @brief Returns the first day of the month displayed or zeros on error.
     * @return Copy of the month displayed with day == 1 or zero on error.
     */
    tactik::date displayed_month() const noexcept
    {
        tactik::date value = {};
        remember_status(tkui_calendar_get_displayed_month(handle_, &value));
        return value;
    }

    /**
     * @brief Displays the calendar month, keeping the selected date.
     * @param year Gregorian year from 1 to 9999.
     * @param month Month number from 1 (January) to 12 (December).
     * @return A reference to the same widget, retaining the first configuration error.
     */
    widget displayed_month(int year, int month) const noexcept
    {
        remember_status(tkui_calendar_set_displayed_month(handle_, year, month));
        return *this;
    }

    /**
     * @brief Reads the current calendar grid: days, months or years.
     * @return Calendar level or TKUI_CALENDAR_DAYS for invalid item.
     */
    tactik::calendar_view calendar_view() const noexcept
    {
        return tkui_calendar_get_view(handle_);
    }

    /**
     * @brief Toggles the calendar grid, keeping the selected date without events.
     * @param value Calendar grid: days, months or years.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    widget calendar_view(tactik::calendar_view value) const noexcept
    {
        remember_status(tkui_calendar_set_view(handle_, value));
        return *this;
    }

    /**
     * @brief Reads first day of the week: -1 for Windows, 0 for Monday, 6 for Sunday.
     * @return Set the start of the week or -1 for the system locale.
     */
    int first_day_of_week() const noexcept
    {
        return tkui_calendar_get_first_day_of_week(handle_);
    }

    /**
     * @brief Sets the first day of the week: -1 for Windows, 0 Monday, 6 Sunday.
     * @param day First day of the week: -1 by Windows configuration, 0 Monday, 6 Sunday.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    widget first_day_of_week(int day) const noexcept
    {
        remember_status(tkui_calendar_set_first_day_of_week(handle_, day));
        return *this;
    }

    /**
     * @brief Checks the visibility of the current date navigation string.
     * @return true for visible transition to today's date, otherwise false; false on error.
     */
    bool today_visible() const noexcept
    {
        return tkui_calendar_get_today_visible(handle_) != 0;
    }

    /**
     * @brief Shows or hides the current date bar.
     * @param visible true shows the transition to today's date, false hides it.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    widget today_visible(bool visible) const noexcept
    {
        remember_status(tkui_calendar_set_today_visible(handle_, visible ? 1 : 0));
        return *this;
    }

    /**
     * @brief Specifies the Windows locale for names; nullptr selects the system locale.
     * @param name Windows locale name wchar_t; nullptr selects the system locale.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    widget locale(const wchar_t *name) const noexcept
    {
        remember_status(tkui_calendar_set_locale(handle_, name));
        return *this;
    }

    /**
     * @brief Reads the Windows locale; an empty string indicates system locale.
     * @param buffer Destination wchar_t buffer, or nullptr to query the required capacity.
     * @param capacity Buffer capacity in wchar_t elements, including room for the terminator.
     * @return Required number of wchar_t elements, including the terminator, or 0 on error.
     */
    size_t get_locale(wchar_t *buffer = nullptr, size_t capacity = 0) const noexcept
    {
        return tkui_calendar_get_locale(handle_, buffer, capacity);
    }

    /**
     * @brief Returns an independent snapshot of the calendar's Windows locale.
     * @return An owning text snapshot. On failure, returns an empty snapshot with details in
     *     status().
     */
    tactik::text_snapshot locale() const noexcept
    {
        auto value = tactik::text_snapshot::read(
            /**
             * @brief Adapts reading of the calendar locale name for an independent snapshot.
             * @param buffer The wchar_t; nullptr buffer requests the size without copying.
             * @param capacity The number of wchar_t elements in the buffer with space for the
             *     terminating NUL.
             * @return The required number of wchar_t elements with a terminating NUL or 0 on
             *     error; the insufficient buffer is not changed.
             */
            [this](wchar_t *buffer, size_t capacity) noexcept
            {
                return get_locale(buffer, capacity);
            },
            app_,
            handle_);
        remember_status(value.status());
        return value;
    }

    /**
     * @brief Sets the drop-down list tooltip when there is no selected item.
     * @param text NUL-terminated wchar_t text, copied by the widget. An empty string clears the
     *     caption.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    widget combo_placeholder(const wchar_t *text) const noexcept
    {
        remember_status(tkui_combo_box_set_placeholder(handle_, text));
        return *this;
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
        return tkui_combo_box_get_placeholder(handle_, buffer, capacity);
    }

    /**
     * @brief Reads the independent snapshot of the drop-down list tooltip.
     * @return An owning text snapshot. On failure, returns an empty snapshot with details in
     *     status().
     */
    tactik::text_snapshot combo_placeholder() const noexcept
    {
        auto value = tactik::text_snapshot::read(
            /**
             * @brief Adapts the drop-down list tooltip reading for the independent snapshot.
             * @param buffer The wchar_t; nullptr buffer requests the size without copying.
             * @param capacity The number of wchar_t elements in the buffer with space for the
             *     terminating NUL.
             * @return The required number of wchar_t elements with a terminating NUL or 0 on
             *     error; the insufficient buffer is not changed.
             */
            [this](wchar_t *buffer, size_t capacity) noexcept
            {
                return get_combo_placeholder(buffer, capacity);
            },
            app_,
            handle_);
        remember_status(value.status());
        return value;
    }

    /**
     * @brief Specifies the maximum number of visible rows in the expanded list, from 1 to 1000.
     * @param count The maximum number of items that can be displayed in the expanded list, from 1
     *     to 1000.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    widget max_visible_items(int count) const noexcept
    {
        remember_status(tkui_combo_box_set_max_visible_items(handle_, count));
        return *this;
    }

    /**
     * @brief Returns the maximum number of visible rows in a expanded list.
     * @return The limit of visible rows (default 10) or 0 for invalid element.
     */
    int max_visible_items() const noexcept
    {
        return tkui_combo_box_get_max_visible_items(handle_);
    }

    /**
     * @brief Allows you to enter ComboBox, edit ListView cells or TreeView captions.
     * @param enabled true allows input, false disables it and cancels the service editor.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    widget editable(bool enabled) const noexcept
    {
        const auto control_kind = kind();
        if (control_kind == TKUI_TREE_VIEW)
        {
            remember_status(tkui_tree_view_set_editable(handle_, enabled ? 1 : 0));
            return *this;
        }
        remember_status(control_kind == TKUI_LIST_VIEW
                            ? tkui_list_view_set_editable(handle_, enabled ? 1 : 0)
                            : tkui_combo_box_set_editable(handle_, enabled ? 1 : 0));
        return *this;
    }

    /**
     * @brief Checks permission to enter ComboBox, edit ListView cells or TreeView captions.
     * @return true if allowed, false if denied or error.
     */
    bool editable() const noexcept
    {
        const auto control_kind = kind();
        if (control_kind == TKUI_TREE_VIEW)
        {
            return tkui_tree_view_is_editable(handle_) != 0;
        }
        return control_kind == TKUI_LIST_VIEW ? tkui_list_view_is_editable(handle_) != 0
                                              : tkui_combo_box_get_editable(handle_) != 0;
    }

    /**
     * @brief Configures the free entry extension for existing items.
     * @param mode NONE disables the extension, INLINE highlights the ending of the string.
     * @return A link with the first configuration error saved; ownership is not transferred.
     */
    widget combo_completion(tactik::combo_completion mode) const noexcept
    {
        remember_status(tkui_combo_box_set_completion(handle_, mode));
        return *this;
    }

    /**
     * @brief Reads the configuration of the free input plugin.
     * @return Complement mode; NONE on error.
     */
    tactik::combo_completion combo_completion() const noexcept
    {
        return tkui_combo_box_get_completion(handle_);
    }

    /**
     * @brief Configures the adding of a committed custom string to the list.
     * @param policy Add policy; NONE keeps its own string out of the list.
     * @return A link with the first configuration error saved; ownership is not transferred.
     */
    widget combo_insert_policy(tactik::combo_insert_policy policy) const noexcept
    {
        remember_status(tkui_combo_box_set_insert_policy(handle_, policy));
        return *this;
    }

    /**
     * @brief Reads the policy to add a custom row to the list.
     * @return Add policy; NONE on error.
     */
    tactik::combo_insert_policy combo_insert_policy() const noexcept
    {
        return tkui_combo_box_get_insert_policy(handle_);
    }

    /**
     * @brief Enables searching ComboBox items by typed text.
     * @param enabled true enables searching for an item by typed text, false disables.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    widget text_search_enabled(bool enabled) const noexcept
    {
        remember_status(tkui_combo_box_set_text_search_enabled(handle_, enabled ? 1 : 0));
        return *this;
    }

    /**
     * @brief Checks the search of ComboBox items by typed text.
     * @return true if search by beginning of caption is allowed, otherwise false; false if error.
     */
    bool text_search_enabled() const noexcept
    {
        return tkui_combo_box_get_text_search_enabled(handle_) != 0;
    }

    /**
     * @brief Expands the items of the visible and accessible drop-down list.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    widget show_popup() const noexcept
    {
        remember_status(tkui_combo_box_show_popup(handle_));
        return *this;
    }

    /**
     * @brief Closes the expanded list without making a new selection.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    widget hide_popup() const noexcept
    {
        remember_status(tkui_combo_box_hide_popup(handle_));
        return *this;
    }

    /**
     * @brief Allows or denies user action on the item.
     * @param enabled true allows the action, false disables it.
     * @return This is the link for further configuration.
     */
    widget enabled(bool enabled = true) const noexcept
    {
        tkui_set_enabled(handle_, enabled ? 1 : 0);
        return *this;
    }

    /**
     * @brief Checks the availability of the item with regard to its parents.
     * @return true if the element and all parents are available, otherwise false; nullptr returns
     *     false.
     */
    bool is_enabled() const noexcept
    {
        return tkui_get_enabled(handle_) != 0;
    }

    /**
     * @brief Shows or hides an item.
     * @param visible true shows the element, false hides it.
     * @return This is the link for further configuration.
     */
    widget visible(bool visible = true) const noexcept
    {
        tkui_set_visible(handle_, visible ? 1 : 0);
        return *this;
    }

    /**
     * @brief Checks the actual visibility of the element and its parents.
     * @return true if the element and all parents are actually visible, otherwise false; nullptr
     *     returns false.
     */
    bool is_visible() const noexcept
    {
        return tkui_get_visible(handle_) != 0;
    }

    /**
     * @brief Sets or unsees a check mark without a change event.
     * @param checked true sets CHECKED, false sets UNCHECKED; partial state is overridden.
     * @return This is the link for further configuration.
     * @note Changes the checkboxes, radio buttons, ToggleButton, ToggleSplitButton and
     * ToggleSwitch. Selecting a radio button unchecks the other groups.
     */
    widget checked(bool checked = true) const noexcept
    {
        tkui_set_checked(handle_, checked ? 1 : 0);
        return *this;
    }

    /**
     * @brief Checks for a check mark.
     * @return true if checked; false for unchecked, partial or error.
     */
    bool is_checked() const noexcept
    {
        return tkui_get_checked(handle_) != 0;
    }

    /**
     * @brief Silently turns the ToggleSwitch on or off.
     * @param value true enables the switch, false disables it.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    widget toggle_is_on(bool value) const noexcept
    {
        remember_status(tkui_toggle_switch_set_is_on(handle_, value ? 1 : 0));
        return *this;
    }

    /**
     * @brief Checks the enabled state of ToggleSwitch.
     * @return The state of the switch; returns false on failure.
     */
    bool toggle_is_on() const noexcept
    {
        return tkui_toggle_switch_get_is_on(handle_) != 0;
    }

    /**
     * @brief Specifies the caption of the ToggleSwitch's enabled state; an empty string hides it.
     * @param content NUL-terminated wchar_t text, copied by the widget. An empty string clears
     *     the caption.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    widget toggle_on_content(const wchar_t *content) const noexcept
    {
        remember_status(tkui_toggle_switch_set_on_content(handle_, content));
        return *this;
    }

    /**
     * @brief Reads the caption of the on state and the required capacity with a terminating NUL.
     * @param buffer Destination wchar_t buffer, or nullptr to query the required capacity.
     * @param capacity Buffer capacity in wchar_t elements, including room for the terminator.
     * @return Required number of wchar_t elements, including the terminator, or 0 on error.
     */
    size_t get_toggle_on_content(wchar_t *buffer = nullptr, size_t capacity = 0) const noexcept
    {
        return tkui_toggle_switch_get_on_content(handle_, buffer, capacity);
    }

    /**
     * @brief Reads an independent snapshot of the ToggleSwitch enabled state caption.
     * @return An owning text snapshot. On failure, returns an empty snapshot with details in
     *     status().
     */
    tactik::text_snapshot toggle_on_content() const noexcept
    {
        auto value = tactik::text_snapshot::read(
            /**
             * @brief Adapts the reading of the on state caption for an independent snapshot.
             * @param buffer The wchar_t; nullptr buffer requests the size without copying.
             * @param capacity The number of wchar_t elements in the buffer with space for the
             *     terminating NUL.
             * @return The required number of wchar_t elements with a terminating NUL or 0 on
             *     error; the insufficient buffer is not changed.
             */
            [this](wchar_t *buffer, size_t capacity) noexcept
            {
                return get_toggle_on_content(buffer, capacity);
            },
            app_,
            handle_);
        remember_status(value.status());
        return value;
    }

    /**
     * @brief Specifies the disabled state caption of ToggleSwitch; an empty string hides it.
     * @param content NUL-terminated wchar_t text, copied by the widget. An empty string clears
     *     the caption.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    widget toggle_off_content(const wchar_t *content) const noexcept
    {
        remember_status(tkui_toggle_switch_set_off_content(handle_, content));
        return *this;
    }

    /**
     * @brief Reads the off state caption and the required capacity with a terminating NUL.
     * @param buffer Destination wchar_t buffer, or nullptr to query the required capacity.
     * @param capacity Buffer capacity in wchar_t elements, including room for the terminator.
     * @return Required number of wchar_t elements, including the terminator, or 0 on error.
     */
    size_t get_toggle_off_content(wchar_t *buffer = nullptr, size_t capacity = 0) const noexcept
    {
        return tkui_toggle_switch_get_off_content(handle_, buffer, capacity);
    }

    /**
     * @brief Reads the independent snapshot of the disabled state caption of ToggleSwitch.
     * @return An owning text snapshot. On failure, returns an empty snapshot with details in
     *     status().
     */
    tactik::text_snapshot toggle_off_content() const noexcept
    {
        auto value = tactik::text_snapshot::read(
            /**
             * @brief Adapts the off state caption reading for an independent snapshot.
             * @param buffer The wchar_t; nullptr buffer requests the size without copying.
             * @param capacity The number of wchar_t elements in the buffer with space for the
             *     terminating NUL.
             * @return The required number of wchar_t elements with a terminating NUL or 0 on
             *     error; the insufficient buffer is not changed.
             */
            [this](wchar_t *buffer, size_t capacity) noexcept
            {
                return get_toggle_off_content(buffer, capacity);
            },
            app_,
            handle_);
        remember_status(value.status());
        return value;
    }

    /**
     * @brief Changes a numeric value without a change event.
     * @param value The value limited by the current range of the item.
     * @return This is the link for further configuration.
     * @note Only the sliders, bars, and circle progress indicators change.
     */
    widget value(int value) const noexcept
    {
        tkui_set_value(handle_, value);
        return *this;
    }

    /**
     * @brief Reads the current numeric value of the element.
     * @return A value within the specified range, or zero for an empty reference and other types.
     */
    int value() const noexcept
    {
        return tkui_get_value(handle_);
    }

    /**
     * @brief Changes the number range of a component without a change event.
     * @param minimum Lower inclusion limit; minimum shall not exceed maximum.
     * @param maximum Upper inclusion limit; minimum shall not exceed maximum.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    widget range(int minimum, int maximum) const noexcept
    {
        remember_status(tkui_set_range(handle_, minimum, maximum));
        return *this;
    }

    /**
     * @brief Returns the lower limit of a range.
     * @return The lower limit of the range; 0 for nullptr and other types.
     */
    int minimum() const noexcept
    {
        return tkui_get_minimum(handle_);
    }

    /**
     * @brief Returns the upper limit of a range.
     * @return The upper limit of the range; 0 for nullptr and other types.
     */
    int maximum() const noexcept
    {
        return tkui_get_maximum(handle_);
    }

    /**
     * @brief Switches the indicator ring between value and expectation.
     * @param mode Display mode of value or waiting for unknown volume.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    widget progress_mode(tkui_progress_mode mode) const noexcept
    {
        remember_status(tkui_progress_spinner_set_mode(handle_, mode));
        return *this;
    }

    /**
     * @brief Reads the status of the loop.
     * @return Mode; returns TKUI_PROGRESS_DETERMINATE on failure.
     */
    tkui_progress_mode progress_mode() const noexcept
    {
        return tkui_progress_spinner_get_mode(handle_);
    }

    /**
     * @brief Switches the execution bar between numeric progress and waiting.
     * @param mode TKUI_PROGRESS_DETERMINATE or TKUI_PROGRESS_INDETERMINATE mode.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    widget progress_bar_mode(tkui_progress_mode mode) const noexcept
    {
        remember_status(tkui_progress_bar_set_mode(handle_, mode));
        return *this;
    }

    /**
     * @brief Reads the runway mode.
     * @return Lane mode; TKUI_PROGRESS_DETERMINATE on error.
     */
    tkui_progress_mode progress_bar_mode() const noexcept
    {
        return tkui_progress_bar_get_mode(handle_);
    }

    /**
     * @brief Includes a bar caption: your own text or an automatically calculated percentage.
     * @param visible true displays the caption; false leaves only the execution bar.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    widget progress_bar_show_text(bool visible) const noexcept
    {
        remember_status(tkui_progress_bar_set_show_text(handle_, visible ? 1 : 0));
        return *this;
    }

    /**
     * @brief Checks the display of the runtime caption.
     * @return true if caption is enabled; false if disabled or error.
     */
    bool progress_bar_show_text() const noexcept
    {
        return tkui_progress_bar_get_show_text(handle_) != 0;
    }

    /**
     * @brief Specifies the thickness of the circle indicator in the DIP; zero selects it by
     *     diameter.
     * @param width The thickness of the line at the given points; zero calculates it by diameter.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    widget stroke_width(int width) const noexcept
    {
        remember_status(tkui_progress_spinner_set_stroke_width(handle_, width));
        return *this;
    }

    /**
     * @brief Reads the specified thickness in the DIP; zero means automatic selection.
     * @return The specified thickness in DIP; 0 means automatic thickness or error.
     */
    int stroke_width() const noexcept
    {
        return tkui_progress_spinner_get_stroke_width(handle_);
    }

    /**
     * @brief Changes the positive steps of the arrows and the PageUp/PageDown slider.
     * @param single_step The positive step of the arrow keys in units of the slider value.
     * @param page_step The positive step of PageUp and PageDown in units of the slider value.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    widget slider_steps(int single_step, int page_step) const noexcept
    {
        remember_status(tkui_slider_set_steps(handle_, single_step, page_step));
        return *this;
    }

    /**
     * @brief Chooses to apply the value immediately or to confirm when you release the mouse.
     * @param enabled true commits changes during movement; false defers until release.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    widget slider_tracking(bool enabled) const noexcept
    {
        remember_status(tkui_slider_set_tracking(handle_, enabled ? 1 : 0));
        return *this;
    }

    /**
     * @brief Checks to apply the value immediately when the mouse is moved.
     * @return true if tracking is enabled; false if disabled or error.
     */
    bool slider_tracking() const noexcept
    {
        return tkui_slider_get_tracking(handle_) != 0;
    }

    /**
     * @brief Changes the direction of value growth, interpolation, and arrow keys.
     * @param enabled true returns the direction; false returns the normal direction.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    widget slider_reversed(bool enabled) const noexcept
    {
        remember_status(tkui_slider_set_reversed(handle_, enabled ? 1 : 0));
        return *this;
    }

    /**
     * @brief Checks the reverse direction of the scale.
     * @return true for reverse direction; false for normal direction or error.
     */
    bool slider_reversed() const noexcept
    {
        return tkui_slider_get_reversed(handle_) != 0;
    }

    /**
     * @brief Reads the position of the cursor, including the unconfirmed mouse movement.
     * @return The current default value in the slider range; 0 if error.
     */
    int slider_position() const noexcept
    {
        return tkui_slider_get_position(handle_);
    }

    /**
     * @brief Enables drag and drop of a copy of the string or node text.
     * @param enabled true enables port; ListBox/ListView/TreeView are allowed.
     * @return A borrowed reference with the result of the status() operation.
     */
    widget drag_enabled(bool enabled) const noexcept
    {
        remember_status(tkui_set_drag_enabled(handle_, enabled ? 1 : 0));
        return *this;
    }

    /**
     * @brief Allows to move the entire selection when normally clicking on the selected row/node.
     * @param enabled true enables the package; false preserves the single-line rollover by default.
     * @return Borrowed reference with status() result; changing the mode cancels the port.
     */
    widget drag_selection_enabled(bool enabled) const noexcept
    {
        remember_status(tkui_set_drag_selection_enabled(handle_, enabled ? 1 : 0));
        return *this;
    }

    /**
     * @brief Includes events that accept a copy of text within the application.
     * @param enabled true enables acceptance; the handler explicitly confirms ENTER/OVER/DROP.
     * @return A borrowed reference with the result of the status() operation.
     */
    widget drop_enabled(bool enabled) const noexcept
    {
        remember_status(tkui_set_drop_enabled(handle_, enabled ? 1 : 0));
        return *this;
    }

    /**
     * @brief Tests the active mouse drag of the slider.
     * @return true when dragged; false after completion or error.
     */
    bool slider_dragging() const noexcept
    {
        return tkui_slider_get_dragging(handle_) != 0;
    }

    /**
     * @brief Changes the direction of the scale; the vertical value increases from the bottom up.
     * @param value Horizontal or vertical direction of the scale.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    widget slider_orientation(tkui_orientation value) const noexcept
    {
        remember_status(tkui_slider_set_orientation(handle_, value));
        return *this;
    }

    /**
     * @brief Reads the slider direction.
     * @return The orientation; for nullptr and other types, TKUI_HORIZONTAL.
     */
    tkui_orientation slider_orientation() const noexcept
    {
        return tkui_slider_get_orientation(handle_);
    }

    /**
     * @brief Selects the side of the scale for the scale marks and captions.
     * @param value Side of the scale marks and captions.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    widget slider_tick_placement(tkui_slider_tick_placement value) const noexcept
    {
        remember_status(tkui_slider_set_tick_placement(handle_, value));
        return *this;
    }

    /**
     * @brief Reads the location of the intercepts.
     * @return Sides of the ticks; for nullptr and other types, TKUI_SLIDER_TICKS_NONE.
     */
    tkui_slider_tick_placement slider_tick_placement() const noexcept
    {
        return tkui_slider_get_tick_placement(handle_);
    }

    /**
     * @brief Specifies the interval of regular stops; zero disables regular scale.
     * @param interval The interval of the snippets in units of value; zero disables regular
     *     snippets.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    widget slider_tick_interval(int interval) const noexcept
    {
        remember_status(tkui_slider_set_tick_interval(handle_, interval));
        return *this;
    }

    /**
     * @brief Reads the regular intercept interval.
     * @return The interval of intercepts; for nullptr and other types, 0.
     */
    int slider_tick_interval() const noexcept
    {
        return tkui_slider_get_tick_interval(handle_);
    }

    /**
     * @brief Copy the ordered hatches and captions; an empty set returns the normal scale.
     * @param ticks Strictly increasing captions; array and strings are copied.
     * @param count The number of hits; zero clears the set.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    widget slider_ticks(const tkui_slider_tick *ticks, int count) const noexcept
    {
        remember_status(tkui_slider_set_ticks(handle_, ticks, count));
        return *this;
    }

    /**
     * @brief Copy the entire array of user snippets.
     * @tparam Count The number of custom intercepts in the array, determined at compilation.
     * @param ticks Strictly increasing captions; array and strings are copied.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    template <size_t Count>
    widget slider_ticks(const tkui_slider_tick (&ticks)[Count]) const noexcept
    {
        return slider_ticks(ticks, static_cast<int>(Count));
    }

    /**
     * @brief Reads the number of user hits, including out-of-range values.
     * @return The number of own hits; 0 for nullptr and other types.
     */
    int slider_tick_count() const noexcept
    {
        return tkui_slider_get_tick_count(handle_);
    }

    /**
     * @brief Reads the numeric value of the user hitch.
     * @param index The user hit index from zero.
     * @return The value of the own intercept; 0 if the element or index is incorrect.
     */
    int slider_tick_value(int index) const noexcept
    {
        return tkui_slider_get_tick_value(handle_, index);
    }

    /**
     * @brief Reads the caption of the catch according to the tkui_get_text() write rules.
     * @param index The user hit index from zero.
     * @param buffer Destination wchar_t buffer, or nullptr to query the required capacity.
     * @param capacity Buffer capacity in wchar_t elements, including room for the terminator.
     * @return Required number of wchar_t elements, including the terminator, or 0 on error.
     */
    size_t get_slider_tick_label(int index,
                                 wchar_t *buffer = nullptr,
                                 size_t capacity = 0) const noexcept
    {
        return tkui_slider_get_tick_label(handle_, index, buffer, capacity);
    }

    /**
     * @brief Reads an independent copy of the user's caption.
     * @param index The user hit index from zero.
     * @return An owning text snapshot. On failure, returns an empty snapshot with details in
     *     status().
     */
    tactik::text_snapshot slider_tick_label(int index) const noexcept
    {
        auto value = tactik::text_snapshot::read(
            /**
             * @brief Adapts the reading of the caption of the snapshot for the independent
             *     snapshot.
             * @param buffer The wchar_t; nullptr buffer requests the size without copying.
             * @param capacity The number of wchar_t elements in the buffer with space for the
             *     terminating NUL.
             * @return The required number of wchar_t elements with a terminating NUL or 0 on
             *     error; the insufficient buffer is not changed.
             */
            [this, index](wchar_t *buffer, size_t capacity) noexcept
            {
                return get_slider_tick_label(index, buffer, capacity);
            },
            app_,
            handle_);
        remember_status(value.status());
        return value;
    }

    /**
     * @brief Limits user input to the values of the interpolation.
     * @param value true binds user input to traps, false allows all values.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    widget slider_snap_to_ticks(bool value) const noexcept
    {
        remember_status(tkui_slider_set_snap_to_ticks(handle_, value ? 1 : 0));
        return *this;
    }

    /**
     * @brief Tests the binding of user input to traps.
     * @return The binding state; false for nullptr and other types.
     */
    bool slider_snap_to_ticks() const noexcept
    {
        return tkui_slider_get_snap_to_ticks(handle_) != 0;
    }

    /**
     * @brief Specifies a number without an event; NaN clears the field.
     * @param value A finite number in the specified range; NaN clears the number field.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    widget number_value(double value) const noexcept
    {
        remember_status(tkui_number_box_set_value(handle_, value));
        return *this;
    }

    /**
     * @brief Reads the confirmed number; NaN means an empty field.
     * @return A value; NaN means an empty field or an access error.
     */
    double number_value() const noexcept
    {
        return tkui_number_box_get_value(handle_);
    }

    /**
     * @brief Clears the numeric value and text without an event.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    widget number_clear() const noexcept
    {
        remember_status(tkui_number_box_clear(handle_));
        return *this;
    }

    /**
     * @brief Changes the inclusion boundaries of a number field without an event.
     * @param minimum Lower inclusion limit; minimum shall not exceed maximum.
     * @param maximum Upper inclusion limit; minimum shall not exceed maximum.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    widget number_range(double minimum, double maximum) const noexcept
    {
        remember_status(tkui_number_box_set_range(handle_, minimum, maximum));
        return *this;
    }

    /**
     * @brief Reads the lower limit of a number field.
     * @return Lower limit of numeric input; 0 for error.
     */
    double number_minimum() const noexcept
    {
        return tkui_number_box_get_minimum(handle_);
    }

    /**
     * @brief Reads the upper limit of a numeric field.
     * @return Upper limit of numeric input; 0 for error.
     */
    double number_maximum() const noexcept
    {
        return tkui_number_box_get_maximum(handle_);
    }

    /**
     * @brief Sets the positive pitch of buttons, arrows and wheels.
     * @param value Positive end step of arrows and mouse wheel.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    widget number_small_change(double value) const noexcept
    {
        remember_status(tkui_number_box_set_small_change(handle_, value));
        return *this;
    }

    /**
     * @brief Reads the small step of the number field.
     * @return Step of arrow and wheel; if error 0.
     */
    double number_small_change() const noexcept
    {
        return tkui_number_box_get_small_change(handle_);
    }

    /**
     * @brief Sets the positive step PageUp and PageDown.
     * @param value Positive end step PageUp and PageDown.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    widget number_large_change(double value) const noexcept
    {
        remember_status(tkui_number_box_set_large_change(handle_, value));
        return *this;
    }

    /**
     * @brief Reads the large step of the number field.
     * @return Step PageUp and PageDown; if error 0.
     */
    double number_large_change() const noexcept
    {
        return tkui_number_box_get_large_change(handle_);
    }

    /**
     * @brief Allows arithmetic expressions to be calculated on confirmation.
     * @param value true allows arithmetic expressions, false only accepts numbers.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    widget number_accepts_expression(bool value) const noexcept
    {
        remember_status(tkui_number_box_set_accepts_expression(handle_, value ? 1 : 0));
        return *this;
    }

    /**
     * @brief Checks the resolution of arithmetic expressions.
     * @return Resolve arithmetic expressions; false on error.
     */
    bool number_accepts_expression() const noexcept
    {
        return tkui_number_box_get_accepts_expression(handle_) != 0;
    }

    /**
     * @brief Selects whether to handle incorrect text when confirming input.
     * @param value Rule for handling incorrect text when confirming input.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    widget number_validation_mode(tkui_number_validation_mode value) const noexcept
    {
        remember_status(tkui_number_box_set_validation_mode(handle_, value));
        return *this;
    }

    /**
     * @brief Reads the validation mode of the number field.
     * @return Verification mode; if OVERWRITE error.
     */
    tkui_number_validation_mode number_validation_mode() const noexcept
    {
        return tkui_number_box_get_validation_mode(handle_);
    }

    /**
     * @brief Selects the position of the change value buttons.
     * @param value Position of the buttons to change the numeric value.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    widget number_spin_button_placement(tkui_number_spin_button_placement value) const noexcept
    {
        remember_status(tkui_number_box_set_spin_button_placement(handle_, value));
        return *this;
    }

    /**
     * @brief Reads the position of the buttons of the number field.
     * @return The way buttons are displayed; if not, HIDDEN.
     */
    tkui_number_spin_button_placement number_spin_button_placement() const noexcept
    {
        return tkui_number_box_get_spin_button_placement(handle_);
    }

    /**
     * @brief Sets the hint of an empty number field in wchar_t.
     * @param text NUL-terminated wchar_t text, copied by the widget. An empty string clears the
     *     caption.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    widget number_placeholder(const wchar_t *text) const noexcept
    {
        remember_status(tkui_number_box_set_placeholder(handle_, text));
        return *this;
    }

    /**
     * @brief Reads the tooltip; returns the required capacity with zero.
     * @param buffer Destination wchar_t buffer, or nullptr to query the required capacity.
     * @param capacity Buffer capacity in wchar_t elements, including room for the terminator.
     * @return Required number of wchar_t elements, including the terminator, or 0 on error.
     */
    size_t get_number_placeholder(wchar_t *buffer = nullptr, size_t capacity = 0) const noexcept
    {
        return tkui_number_box_get_placeholder(handle_, buffer, capacity);
    }

    /**
     * @brief Reads the independent snapshot of the number field hint.
     * @return An owning text snapshot. On failure, returns an empty snapshot with details in
     *     status().
     */
    tactik::text_snapshot number_placeholder() const noexcept
    {
        auto value = tactik::text_snapshot::read(
            /**
             * @brief Adapts the reading of the number field hint for an independent snapshot.
             * @param buffer The wchar_t; nullptr buffer requests the size without copying.
             * @param capacity The number of wchar_t elements in the buffer with space for the
             *     terminating NUL.
             * @return The required number of wchar_t elements with a terminating NUL or 0 on
             *     error; the insufficient buffer is not changed.
             */
            [this](wchar_t *buffer, size_t capacity) noexcept
            {
                return get_number_placeholder(buffer, capacity);
            },
            app_,
            handle_);
        remember_status(value.status());
        return value;
    }

    /**
     * @brief Forbids user modification of the number, while preserving selection and copying.
     * @param value true disables user editing, false allows it.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    widget number_read_only(bool value) const noexcept
    {
        remember_status(tkui_number_box_set_read_only(handle_, value ? 1 : 0));
        return *this;
    }

    /**
     * @brief Tests the read-only mode of a number field.
     * @return Read-only mode of the numeric field; false on error.
     */
    bool number_read_only() const noexcept
    {
        return tkui_number_box_get_read_only(handle_) != 0;
    }

    /**
     * @brief Confirms the current text and sends an event when the value changes.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    widget number_commit() const noexcept
    {
        remember_status(tkui_number_box_commit(handle_));
        return *this;
    }

    /**
     * @brief Sets a fractional rating; -1 removes the user rating.
     * @param value The final rating is greater than zero and no greater than max_rating; -1 cancels
     *     the rating.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    widget rating_value(double value) const noexcept
    {
        remember_status(tkui_rating_control_set_value(handle_, value));
        return *this;
    }

    /**
     * @brief Reads the rating; -1 means no user rating.
     * @return The exact value of the evaluation; -1 means no evaluation or error.
     */
    double rating_value() const noexcept
    {
        return tkui_rating_control_get_value(handle_);
    }

    /**
     * @brief Sets the number of stars from 1 to 100.
     * @param value Number of stars from 1 to 100.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    widget rating_max_rating(int value) const noexcept
    {
        remember_status(tkui_rating_control_set_max_rating(handle_, value));
        return *this;
    }

    /**
     * @brief Reads the number of rating stars.
     * @return Number of stars; returns 0 on error.
     */
    int rating_max_rating() const noexcept
    {
        return tkui_rating_control_get_max_rating(handle_);
    }

    /**
     * @brief Sets a pre-rating for the component without a user rating.
     * @param value Average rating within max_rating; -1 hides the fill.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    widget rating_placeholder_value(double value) const noexcept
    {
        remember_status(tkui_rating_control_set_placeholder_value(handle_, value));
        return *this;
    }

    /**
     * @brief Reads the preliminary assessment.
     * @return Average score; -1 means no value or error.
     */
    double rating_placeholder_value() const noexcept
    {
        return tkui_rating_control_get_placeholder_value(handle_);
    }

    /**
     * @brief Switches the rating to view mode.
     * @param value true disables user editing, false allows it.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    widget rating_read_only(bool value) const noexcept
    {
        remember_status(tkui_rating_control_set_read_only(handle_, value ? 1 : 0));
        return *this;
    }

    /**
     * @brief Checks the rating view mode.
     * @return Read-only mode; returns false on error.
     */
    bool rating_read_only() const noexcept
    {
        return tkui_rating_control_get_read_only(handle_) != 0;
    }

    /**
     * @brief Allows clearing by repeatedly selecting the same star or pressing Delete.
     * @param value true allows the user to reset the rating, false forbids.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    widget rating_clear_enabled(bool value) const noexcept
    {
        remember_status(tkui_rating_control_set_clear_enabled(handle_, value ? 1 : 0));
        return *this;
    }

    /**
     * @brief Checks the permission of user rating clearing.
     * @return Allows reset; returns false on failure.
     */
    bool rating_clear_enabled() const noexcept
    {
        return tkui_rating_control_get_clear_enabled(handle_) != 0;
    }

    /**
     * @brief Specifies the distance between stars in the DIP from 0 to 100.
     * @param value The distance between the stars at the given points.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    widget rating_spacing(int value) const noexcept
    {
        remember_status(tkui_rating_control_set_spacing(handle_, value));
        return *this;
    }

    /**
     * @brief Reads the space between stars in the DIP.
     * @return The distance between stars in DIP; returns 0 on error.
     */
    int rating_spacing() const noexcept
    {
        return tkui_rating_control_get_spacing(handle_);
    }

    /**
     * @brief Returns the slider arrow step.
     * @return The slider arrow step; for nullptr and other types, 0.
     */
    int single_step() const noexcept
    {
        return tkui_slider_get_single_step(handle_);
    }

    /**
     * @brief Returns the PageUp/PageDown step of the slider.
     * @return PageUp/PageDown step; for nullptr and other types - 0.
     */
    int page_step() const noexcept
    {
        return tkui_slider_get_page_step(handle_);
    }

    /**
     * @brief Changes the way keyboard input is automatically received.
     * @param policy The policy for an item to receive keyboard focus.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    widget focus_policy(tkui_focus_policy policy) const noexcept
    {
        remember_status(tkui_set_focus_policy(handle_, policy));
        return *this;
    }

    /**
     * @brief Returns methods for automatically receiving keyboard input.
     * @return The focus policy of the element or TKUI_FOCUS_NONE for nullptr.
     */
    tkui_focus_policy focus_policy() const noexcept
    {
        return tkui_get_focus_policy(handle_);
    }

    /**
     * @brief Checks that the keyboard input belongs to the item itself.
     * @return true if the keyboard focus is on the element itself, otherwise false; nullptr returns
     *     false.
     */
    bool has_focus() const noexcept
    {
        return tkui_has_focus(handle_) != 0;
    }

    /**
     * @brief Passes keyboard input to the item if allowed.
     * @return This is the link for further configuration.
     */
    widget focus() const noexcept
    {
        tkui_focus(handle_);
        return *this;
    }

    /**
     * @brief Reads the position and size relative to the parent element.
     * @return Rectangle in terms of units.
     */
    tkui_rect bounds() const noexcept
    {
        return tkui_get_bounds(handle_);
    }

    /**
     * @brief Sets the event handler and passes its data to the element.
     * @tparam Callback Handler type with void(event &) noexcept or void(tkui_event &)
     * noexcept.
     * @param callback A handler that passes its state without exceptions.
     * @return This is a link with the result of the handler assignment.
     * @note The handler creation, call, and destruction should not throw exceptions. The
     * handler can replace itself or close the window: its destruction is postponed until the
     * call is completed. If the handler assignment fails, the created repository is released.
     * C++14 function pointers do not preserve noexcept: the calling code guarantees no
     * exceptions. For unnamed functions and objects with the call operator noexcept is checked
     * at build. Reference capture remains borrowing: moving a lambda to an element does not
     * extend the life of the objects it refers to.
     */
    template <class Callback>
    widget on(Callback callback) const noexcept
    {
        using event_type = typename decltype(detail::callback_type<Callback>(0))::type;
        return bind(static_cast<Callback &&>(callback), static_cast<event_type *>(nullptr));
    }

    /**
     * @brief Explicit selection of object event, including for handlers with generalized or
     * overloaded call.
     * @tparam Callback Handler type; port, call, and destroy should not throw exceptions.
     * @param callback An exception-free handler; when assigned, its state is transferred to the
     *     item store.
     * @note on() preserves the C event for the previous generalized handlers.
     * @return A reference to the same widget, retaining the first configuration error.
     */
    template <class Callback>
    widget on_event(Callback callback) const noexcept
    {
        return bind(static_cast<Callback &&>(callback), static_cast<event *>(nullptr));
    }

    /**
     * @brief Removes the event handler and releases its data.
     * @note If the handler is still running, its data is released after the calls are completed.
     * @return This link has been removed.
     */
    widget off() const noexcept
    {
        remember_status(tkui_on_event(handle_, nullptr, nullptr, nullptr));
        return *this;
    }
};

/**
 * @brief Object access to the event and its source.
 * @note The object and get() only work during the handler. source() does not own the element;
 * its lifetime is limited by the window. cancel() changes the source event.
 */
class event
{
    /** @brief A source event that is available only during processing. */
    tkui_event *handle_;
    /** @brief Attachment of the item that created the event. */
    tkui_app *app_;

public:
    /**
     * @brief Binds the view to the source event without copying and transferring ownership.
     * @param native The original modifiable event; available only until the handler is finished.
     * @param app Borrowed application; must exist longer than the link or handler being
     *     created.
     * @return No return value.
     */
    explicit event(tkui_event &native, tkui_app *app = nullptr) noexcept
        : handle_(&native),
          app_(app)
    {
    }

    /**
     * @brief Returns a variable source event in handler time.
     * @return A borrowed modifiable event that is active only until the handler returns.
     */
    tkui_event *get() const noexcept
    {
        return handle_;
    }

    /**
     * @brief Returns the action that called the handler.
     * @return The type of the source event tkui_event_type.
     */
    tkui_event_type type() const noexcept
    {
        return handle_->type;
    }

    /**
     * @brief Returns a borrowed reference to the element that created the event.
     * @return A non-owning reference to the requested widget, or an empty reference if it is
     *     missing or an error occurs.
     */
    widget source() const noexcept
    {
        return widget(handle_->source, app_);
    }

    /**
     * @brief Returns a value, row number, or host identifier according to the event type.
     * @return The value, string index, or host ID according to the type of the source event.
     */
    int value() const noexcept
    {
        return handle_->value;
    }

    /**
     * @brief Reads the cause of the TKUI_EDITING_FINISHED event.
     * @return ENTER or FOCUS_LOST to end editing; ENTER for other events.
     */
    tactik::edit_finish_reason edit_finish_reason() const noexcept
    {
        return handle_->type == TKUI_EDITING_FINISHED
                   ? static_cast<tactik::edit_finish_reason>(handle_->value)
                   : TKUI_EDIT_FINISH_ENTER;
    }

    /**
     * @brief Returns TKUI_DIALOG_FINISHED or NONE for another event.
     * @note The result is available even when the dialog is destroyed; it is stored in the event
     *     itself.
     * @return The result for TKUI_DIALOG_FINISHED, otherwise TKUI_DIALOG_NONE.
     */
    tkui_dialog_result dialog_result() const noexcept
    {
        return handle_->type == TKUI_DIALOG_FINISHED
                   ? static_cast<tkui_dialog_result>(handle_->value)
                   : TKUI_DIALOG_NONE;
    }

    /**
     * @brief Returns a cell string, tab or path index, or a persistent menu item ID.
     * @return The index of the line, tab, path or menu ID according to the type of the source
     *     event.
     */
    int index() const noexcept
    {
        return handle_->index;
    }

    /**
     * @brief Reads the logical column number of the cell edit event.
     * @return The column number from zero for TKUI_CELL_*, otherwise the value of the source
     *     column.
     */
    int column() const noexcept
    {
        return handle_->column;
    }

    /**
     * @brief Reads the persistent ID of the external edit string or text reflow source.
     * @return Non-zero external record ID in TKUI_CELL_* and TKUI_DATA_* events; otherwise 0.
     */
    list_view_item_id item_id() const noexcept
    {
        return handle_->item_id;
    }

    /**
     * @brief Reads the persistent ID of the text transfer source.
     * @return Component ID to search through the application or 0 outside TKUI_DATA_*.
     */
    widget_id drag_source_id() const noexcept
    {
        return handle_->drag_source_id;
    }

    /**
     * @brief Reads the horizontal transfer coordinate relative to the event receiver.
     * @return X coordinate in physical client pixels; 0 outside TKUI_DATA_*.
     */
    int drag_x() const noexcept
    {
        return handle_->drag_x;
    }

    /**
     * @brief Reads the vertical transfer coordinate relative to the event receiver.
     * @return Y coordinate in physical client pixels; 0 outside TKUI_DATA_*.
     */
    int drag_y() const noexcept
    {
        return handle_->drag_y;
    }

    /**
     * @brief Reads a non-changeable package of source codes and identifiers.
     * @return Borrowed array from drag_item_count() records only for handler time; nullptr
     *     outside TKUI_DATA_*. Copying texts and metadata is required to save.
     */
    const drag_item *drag_items() const noexcept
    {
        return handle_->drag_items;
    }

    /**
     * @brief Reads the size of the text transfer packet.
     * @return Positive number of records in TKUI_DATA_*; 0 in the remaining events.
     */
    int drag_item_count() const noexcept
    {
        return handle_->drag_item_count;
    }

    /**
     * @brief Reads a snapshot of a cell text, input, menu command, or path item for the handler
     *     time.
     * @return The borrowed wchar_t text for the processor time or nullptr if the text is
     *     missing.
     */
    const wchar_t *text() const noexcept
    {
        return handle_->text;
    }

    /**
     * @brief Reads the borrowed data of a menu command or path item.
     * @return A borrowed pointer of the command or pathpoint data; nullptr is acceptable.
     */
    void *data() const noexcept
    {
        return handle_->data;
    }

    /**
     * @brief Marks self-processing of text without standard ComboBox acceptance.
     * @param handled true overrides the default acceptance of ComboBox text, false returns it.
     * @return No return value.
     */
    void handled(bool handled = true) const noexcept
    {
        handle_->handled = handled ? 1 : 0;
    }

    /**
     * @brief Checks the event for self-handling.
     * @return true if the source event handled is set, otherwise false.
     */
    bool is_handled() const noexcept
    {
        return handle_->handled != 0;
    }

    /**
     * @brief Returns the date selected or confirmed by the user in the calendar.
     * @return A copy of the date of the source event; has_value() determines whether a value
     *     exists.
     */
    tactik::date date() const noexcept
    {
        return handle_->date;
    }

    /**
     * @brief Returns the time selected or confirmed by the user.
     * @return A time copy of the source event; the existence of a value is determined by
     *     has_value().
     */
    tactik::time time() const noexcept
    {
        return handle_->time;
    }

    /**
     * @brief Checks for a date or time in a selection field event.
     * @return true if the date or time is present in the event of choice, otherwise false.
     */
    bool has_value() const noexcept
    {
        return handle_->has_value != 0;
    }

    /**
     * @brief Cancels an action, starts editing a cell, or accepts a new value.
     * @param cancelled true cancels the action, false removes the previously set ban.
     * @return No return value.
     */
    void cancel(bool cancelled = true) const noexcept
    {
        handle_->cancel = cancelled ? 1 : 0;
    }

    /**
     * @brief Checks the undo flag set in the source event.
     * @return true if the source event has a undo flag, otherwise false.
     */
    bool is_cancelled() const noexcept
    {
        return handle_->cancel != 0;
    }
};

namespace detail
{

/**
 * @brief Checks for exception denial and passes the object representation of the event to the
 *     handler.
 * @tparam Callback Handler type; port, call, and destroy should not throw exceptions.
 * @param callback A saved handler without exceptions; called with the selected event view.
 * @param native The original modifiable event; available only until the handler is finished.
 * @param app Borrowed application; must exist longer than the link or handler being created.
 * @param event_tag Unused event type tag for override selection; nullptr is passed.
 * @return No return value.
 */
template <class Callback>
void invoke_callback(Callback &callback,
                     tkui_event *native,
                     tkui_app *app,
                     event *event_tag) noexcept
{
    (void)event_tag;
    static_assert(noexcept(callback(*static_cast<event *>(nullptr))) ||
                      callback_pointer<Callback>::unchecked_noexcept,
                  "Tactik callbacks must be noexcept");
    event view(*native, app);
    callback(view);
}

/**
 * @brief Checks for exception denial and passes the source event C to the handler.
 * @tparam Callback Handler type; port, call, and destroy should not throw exceptions.
 * @param callback A saved handler without exceptions; called with the selected event view.
 * @param native The original modifiable event; available only until the handler is finished.
 * @param app Borrowed application; must exist longer than the link or handler being created.
 * @param event_tag Unused event type tag for override selection; nullptr is passed.
 * @return No return value.
 */
template <class Callback>
void invoke_callback(Callback &callback,
                     tkui_event *native,
                     tkui_app *app,
                     tkui_event *event_tag) noexcept
{
    (void)app;
    (void)event_tag;
    static_assert(noexcept(callback(*native)) || callback_pointer<Callback>::unchecked_noexcept,
                  "Tactik callbacks must be noexcept");
    callback(*native);
}

} /* The namespace detail. */

/**
 * @brief Owns selected paths; does not require standard C library, exceptions, or live
 * application.
 */
class file_selection
{
    /** @brief The paths belonging to the object and the number of the selected filter. */
    tkui_file_selection value_;

public:
    /**
     * @brief Creates an empty selection result without allocating memory.
     * @return No return value.
     */
    file_selection() noexcept
        : value_{}
    {
    }

    /**
     * @brief Releases all selected paths and their array.
     * @return No return value.
     */
    ~file_selection() noexcept
    {
        tkui_file_selection_clear(&value_);
    }

    /**
     * @brief Forbids copying so that the same memory does not have two owners.
     * @param other Source of prohibited copying; the resource remains with the source object.
     * @return No value: operation is forbidden at compile.
     */
    file_selection(const file_selection &other) = delete;
    /**
     * @brief Forbids assigning a copy that would share ownership of the selected paths.
     * @param other Source of prohibited copying; the resource remains with the source object.
     * @return No value: operation is forbidden at compile.
     */
    file_selection &operator=(const file_selection &other) = delete;

    /**
     * @brief Accepts the selected paths; the previous result becomes empty.
     * @param other Owner of selected paths; contains empty result after transfer.
     * @return No return value.
     */
    file_selection(file_selection &&other) noexcept
        : value_(other.value_)
    {
        other.value_ = {};
    }

    /**
     * @brief Releases the previous paths and accepts the paths of another result.
     * @param other Owner of selected paths; contains empty result after transfer.
     * @return Link to this object after transferring ownership; self-assertion preserves state.
     */
    file_selection &operator=(file_selection &&other) noexcept
    {
        if (this != &other)
        {
            clear();
            value_ = other.value_;
            other.value_ = {};
        }
        return *this;
    }

    /**
     * @brief Returns the number of selected files or folders.
     * @return The number of selected files or folders.
     */
    size_t path_count() const noexcept
    {
        return value_.path_count;
    }

    /**
     * @brief Returns a path numbered from zero; an incorrect number returns nullptr.
     * @param index Index of the selected path from zero; going outside returns nullptr.
     * @return The wchar_t borrowed path before the result is cleaned, moved, or destroyed;
     *     nullptr is out of range.
     */
    const wchar_t *path(size_t index = 0) const noexcept
    {
        return index < value_.path_count ? value_.paths[index] : nullptr;
    }

    /**
     * @brief Returns the number of the selected filter from zero.
     * @return The index of the selected file filter from zero.
     */
    unsigned filter_index() const noexcept
    {
        return value_.filter_index;
    }

    /**
     * @brief Provides access to the result of C functions; the ownership of the paths remains with
     *     the object.
     * @return The address of the result that belongs to the object; the structure cannot be
     *     released separately.
     */
    tkui_file_selection *get() noexcept
    {
        return &value_;
    }

    /**
     * @brief Frees the paths and returns the result to an empty state.
     * @return No return value.
     */
    void clear() noexcept
    {
        tkui_file_selection_clear(&value_);
    }
};

class window;

/**
 * @brief Owner of the application and window message handling shared resources.
 * @note The application must survive all window and handler data. It cannot be copied or moved.
 * It can only be addressed from the thread in which it was created; it cannot be destroyed
 * inside the event handler.
 */
class application
{
    /** @brief The application that is released with this owner. */
    tkui_app *handle_;

public:
    /**
     * @brief Creates an application with the Windows application theme at startup.
     * @note Success is tested by converting to a bool.
     * @return No return value.
     */
    application() noexcept
        : handle_(tkui_app_create())
    {
    }

    /**
     * @brief Destroys the application, remaining windows, and shared resources.
     * @return No return value.
     */
    ~application() noexcept
    {
        if (handle_)
        {
            tkui_app_destroy(handle_);
        }
    }

    /**
     * @brief Forbids the creation of an application copy.
     * @param other Source of prohibited copying; the resource remains with the source object.
     * @return No value: operation is forbidden at compile.
     */
    application(const application &other) = delete;
    /**
     * @brief Forbids assigning a copy of the application.
     * @param other Source of prohibited copying; the resource remains with the source object.
     * @return No value: operation is forbidden at compile.
     */
    application &operator=(const application &other) = delete;
    /**
     * @brief Prevents the application from being moved so that its address does not change.
     * @param other Source of forbidden transfer; application retains previous ownership.
     * @return No value: operation is forbidden at compile.
     */
    application(application &&other) = delete;
    /**
     * @brief Disables application move assignment.
     * @param other Source of forbidden transfer; application retains previous ownership.
     * @return No value: operation is forbidden at compile.
     */
    application &operator=(application &&other) = delete;

    /**
     * @brief Tests whether the application was created successfully.
     * @return true for the created application, otherwise false.
     */
    explicit operator bool() const noexcept
    {
        return handle_ != nullptr;
    }

    /**
     * @brief Returns the application to call the C functions.
     * @return A pointer without ownership transfer or a nullptr.
     */
    tkui_app *get() const noexcept
    {
        return handle_;
    }

    /**
     * @brief Reads the last result of the application.
     * @return The result code or TKUI_ERROR_MEMORY if the application has not been created.
     */
    tkui_status last_status() const noexcept
    {
        return handle_ ? tkui_app_last_status(handle_) : TKUI_ERROR_MEMORY;
    }

    /**
     * @brief Searches for the active item among all the applications.
     * @param id An unchangeable identifier of an item within the application.
     * @return A non-owning reference to the matching widget, or an empty reference if no match
     *     exists.
     */
    widget find(widget_id id) const noexcept
    {
        widget value(tkui_app_find_widget(handle_, id), handle_);
        if (!value)
        {
            const tkui_status operation_status = last_status();
            value.status_ = operation_status == TKUI_OK ? TKUI_ERROR_ARGUMENT : operation_status;
        }
        return value;
    }

    /**
     * @brief Searches for an element by its identifier and checks its appearance before creating
     *     the specified wrapper.
     * @tparam Component Target component type with component_kind constant and element type
     *     check.
     * @param id An unchangeable identifier of an item within the application.
     * @return A non-owning reference of the requested kind. Returns an empty reference with an
     *     error if the widget is missing or has a different kind.
     */
    template <class Component>
    Component find(widget_id id) const noexcept;

    /**
     * @brief Reads the specified application theme.
     * @return Copy settings or light theme for empty application.
     * @note Temporary color replacements in system high contrast mode are not enabled.
     */
    tkui_theme theme() const noexcept
    {
        return tkui_app_theme(handle_);
    }

    /**
     * @brief Gets the palette that actually draws the window.
     * @param high_contrast The default system high contrast attribute for this palette.
     * @return A copy of the current theme. If no application is running or on a different
     *     thread, returns a light palette and false in high_contrast.
     */
    tactik::theme effective_theme(bool &high_contrast) const noexcept
    {
        int active = 0;
        const auto value = tkui_app_effective_theme(handle_, &active);
        high_contrast = active != 0;
        return value;
    }

    /**
     * @brief Sets the theme for all the application windows.
     * @param settings New colors, sizes and font settings.
     * @return TKUI_OK on success, or an error code.
     */
    tkui_status theme(const tkui_theme &settings) noexcept
    {
        return tkui_app_set_theme(handle_, &settings);
    }

    /**
     * @brief Sets or clears the component sprite atlas for all application windows.
     * @param settings Atlas and region map borrowed until return, or nullptr to clear.
     * @return TKUI_OK on success or an error code; failure retains the previous atlas.
     */
    tkui_status sprite_theme(const tkui_sprite_theme *settings) noexcept
    {
        return tkui_app_set_sprite_theme(handle_, settings);
    }

    /**
     * @brief Loads the component sprite atlas and its region map from files.
     * @param atlas_path Borrowed non-empty UTF-8 path to the encoded image.
     * @param map_path Borrowed non-empty UTF-8 path to the plain-text sprite map.
     * @return TKUI_OK on success or an error code; failure retains the previous atlas.
     */
    tkui_status load_sprite_theme(const char *atlas_path, const char *map_path) noexcept
    {
        return tkui_app_load_sprite_theme_file_utf8(handle_, atlas_path, map_path);
    }

    /**
     * @brief Sets the light design theme.
     * @return TKUI_OK on success, or an error code.
     */
    tkui_status light() noexcept
    {
        return theme(light_theme());
    }

    /**
     * @brief Sets the dark design theme.
     * @return TKUI_OK on success, or an error code.
     */
    tkui_status dark() noexcept
    {
        return theme(dark_theme());
    }

    /**
     * @brief Restores the default blue palette and system layout mode.
     * @return TKUI_OK on success, or an error code.
     */
    tkui_status system() noexcept
    {
        return tkui_app_set_preset(handle_, TKUI_THEME_BLUE, TKUI_THEME_MODE_SYSTEM);
    }

    /**
     * @brief Sets a default palette for all applications windows.
     * @param preset The palette of the design.
     * @param mode Palette option; by default, it automatically follows the Windows application
     *     theme.
     * @return TKUI_OK on success or error code; false arguments do not change the theme.
     */
    tkui_status preset(theme_preset preset, theme_mode mode = TKUI_THEME_MODE_SYSTEM) noexcept
    {
        return tkui_app_set_preset(handle_, preset, mode);
    }

    /**
     * @brief Sets a high contrast theme.
     * @return TKUI_OK on success, or an error code.
     */
    tkui_status high_contrast() noexcept
    {
        return theme(high_contrast_theme());
    }

    /**
     * @brief Processes window messages until the application is terminated.
     * @return Completion code or -1 on error.
     */
    int run() noexcept
    {
        return tkui_app_run(handle_);
    }

    /**
     * @brief Requests the completion of the window message processing.
     * @param exit_code The exit code that run() returns.
     * @return No return value.
     */
    void quit(int exit_code = 0) noexcept
    {
        tkui_app_quit(handle_, exit_code);
    }

    /**
     * @brief Creates a window that belongs to this application.
     * @param title The heading in Unicode (wchar_t).
     * @param width The width of the content in terms of units.
     * @param height Height of contents in units of measure.
     * @return The owner of the created window; the result of the creation is available via
     *     status().
     */
    window create_window(const wchar_t *title,
                         int width = detail::default_window_width,
                         int height = detail::default_window_height) noexcept;

    /**
     * @brief Creates a window with a UTF-8 title and passes ownership to the window object.
     * @param title Copyable strict UTF-8 with NUL; NULL and incorrect encoding return an error.
     * @param width Positive width of content in DIP.
     * @param height Positive height of the contents in the DIP.
     * @return RAII-owner of the window or an empty owner with a reason in status().
     */
    window create_window_utf8(const char *title,
                              int width = detail::default_window_width,
                              int height = detail::default_window_height) noexcept;

    /**
     * @brief Creates a hidden dialog for show() or show_dialog().
     * @param title The title of the window or dialog wchar_t; a string with a zero at the end.
     * @param width Width in dot: one dot equals a pixel at 96 DPI.
     * @param height Height in dot: one dot equals a pixel at DPI 96.
     * @param owner Owner-borrowed window; an empty widget link means no owner.
     * @return The object that owns the new window; on error, an empty object with a reason in
     *     status().
     */
    window create_dialog(const wchar_t *title,
                         int width = detail::default_window_width,
                         int height = detail::default_window_height,
                         widget owner = widget()) noexcept;

    /**
     * @brief Creates a dialog with the specified window owner.
     * @param owner Owner-borrowed window; an empty widget link means no owner.
     * @param title The title of the window or dialog wchar_t; a string with a zero at the end.
     * @param width Width in dot: one dot equals a pixel at 96 DPI.
     * @param height Height in dot: one dot equals a pixel at DPI 96.
     * @return The object that owns the new window; on error, an empty object with a reason in
     *     status().
     */
    window create_dialog(const window &owner,
                         const wchar_t *title,
                         int width = detail::default_window_width,
                         int height = detail::default_window_height) noexcept;

    /**
     * @brief Creates a hidden dialog with UTF-8 header and returns the RAII owner.
     * @param title Copyable strict UTF-8 with zero, nullptr not allowed.
     * @param width Positive width of content in DIP.
     * @param height Positive height of the contents in the DIP.
     * @param owner A borrowed link to a window of the same application or an empty link.
     * @return The only owner of the dialog or an empty object with a reason in status().
     */
    window create_dialog_utf8(const char *title,
                              int width = detail::default_window_width,
                              int height = detail::default_window_height,
                              widget owner = widget()) noexcept;

    /**
     * @brief Creates a hidden dialog with UTF-8 header and explicit owner window.
     * @param owner Borrowed live window of this application.
     * @param title Copyable strict UTF-8 with zero, nullptr not allowed.
     * @param width Positive width of content in DIP.
     * @param height Positive height of the contents in the DIP.
     * @return The only owner of the dialog or an empty object with a reason in status().
     */
    window create_dialog_utf8(const window &owner,
                              const char *title,
                              int width = detail::default_window_width,
                              int height = detail::default_window_height) noexcept;

    /**
     * @brief Shows a topic dialog that temporarily blocks the specified owner.
     * @param options Configure the dialog; strings and arrays must exist before closing the dialog.
     * @param owner Owner-borrowed window; an empty widget link means no owner.
     * @return The ContentDialog action or TKUI_CONTENT_DIALOG_NONE action is selected when
     *     closing without action or with error; this causes last_status() to fail.
     */
    tkui_content_dialog_result content_dialog(const tkui_content_dialog_options &options,
                                              widget owner) noexcept
    {
        return tkui_content_dialog_show(handle_, owner.get(), &options);
    }

    /**
     * @brief Displays the theme dialog with the specified window owner.
     * @param options Configure the dialog; strings and arrays must exist before closing the dialog.
     * @param owner Owner-borrowed window; an empty widget link means no owner.
     * @return The ContentDialog action or TKUI_CONTENT_DIALOG_NONE action is selected when
     *     closing without action or with error; this causes last_status() to fail.
     */
    tkui_content_dialog_result content_dialog(const tkui_content_dialog_options &options,
                                              const window &owner) noexcept;

    /**
     * @brief Displays a system message and returns the result of the button pressed.
     * @param title The title of the window or dialog wchar_t; a string with a zero at the end.
     * @param text NUL-terminated wchar_t text, copied by the widget. An empty string clears the
     *     caption.
     * @param buttons Set of displayed system message buttons.
     * @param icon System message icon; TKUI_MESSAGE_ICON_NONE hides the icon.
     * @param default_button The default button index from zero in the selected set.
     * @param owner Owner-borrowed window; an empty widget link means no owner.
     * @return The selected dialog output, TKUI_DIALOG_CANCEL for cancellation or
     *     TKUI_DIALOG_NONE for error; the cause of the last_status() error.
     */
    tkui_dialog_result message_box(const wchar_t *title,
                                   const wchar_t *text,
                                   tkui_message_box_buttons buttons = TKUI_MESSAGE_OK,
                                   tkui_message_box_icon icon = TKUI_MESSAGE_ICON_NONE,
                                   int default_button = 0,
                                   widget owner = widget()) noexcept
    {
        return tkui_message_box(handle_, owner.get(), title, text, buttons, icon, default_button);
    }

    /**
     * @brief Displays a system message with the specified owner window.
     * @param title The wchar_t message header with a terminating NUL.
     * @param text The wchar_t message text with a terminating NUL.
     * @param buttons Set of displayed system message buttons.
     * @param icon System message icon; TKUI_MESSAGE_ICON_NONE hides the icon.
     * @param default_button The default button index from zero in the selected set.
     * @param owner Borrowed window-owner of the same application.
     * @return The selected dialog output, TKUI_DIALOG_CANCEL for cancellation or
     *     TKUI_DIALOG_NONE for error; the cause of the last_status() error.
     */
    tkui_dialog_result message_box(const wchar_t *title,
                                   const wchar_t *text,
                                   tkui_message_box_buttons buttons,
                                   tkui_message_box_icon icon,
                                   int default_button,
                                   const window &owner) noexcept;

    /**
     * @brief Displays the selection of a file or folder; confirmation overrides the selected paths.
     * @param options Configure the dialog; strings and arrays must exist before closing the dialog.
     * @param selection Owner of the selected paths; commit overwrites the previous result.
     * @param owner Owner-borrowed window; an empty widget link means no owner.
     * @return The selected dialog output, TKUI_DIALOG_CANCEL for cancellation or
     *     TKUI_DIALOG_NONE for error; the cause of the last_status() error.
     */
    tkui_dialog_result file_dialog(const tkui_file_dialog_options &options,
                                   file_selection &selection,
                                   widget owner = widget()) noexcept
    {
        return tkui_file_dialog_show(handle_, owner.get(), &options, selection.get());
    }

    /**
     * @brief Shows the selection of a file or folder with the specified owner window.
     * @param options Dialog settings; strings and arrays exist until the dialog is closed.
     * @param selection Owner of the selected paths; commit overwrites the previous result.
     * @param owner Borrowed window-owner of the same application.
     * @return The selected dialog output, TKUI_DIALOG_CANCEL for cancellation or
     *     TKUI_DIALOG_NONE for error; the cause of the last_status() error.
     */
    tkui_dialog_result file_dialog(const tkui_file_dialog_options &options,
                                   file_selection &selection,
                                   const window &owner) noexcept;

    /**
     * @brief Displays the color selection; confirmation updates the color and custom palette.
     * @param options The settings dialog; when confirming the color selection, the selected
     *     color and palette are also accepted.
     * @param owner Owner-borrowed window; an empty widget link means no owner.
     * @return The selected dialog output, TKUI_DIALOG_CANCEL for cancellation or
     *     TKUI_DIALOG_NONE for error; the cause of the last_status() error.
     */
    tkui_dialog_result color_dialog(tkui_color_dialog_options &options,
                                    widget owner = widget()) noexcept
    {
        return tkui_color_dialog_show(handle_, owner.get(), &options);
    }

    /**
     * @brief Displays the color selection with the specified window owner.
     * @param options The source color and palette; confirming updates them with the selected
     *     values.
     * @param owner Borrowed window-owner of the same application.
     * @return The selected dialog output, TKUI_DIALOG_CANCEL for cancellation or
     *     TKUI_DIALOG_NONE for error; the cause of the last_status() error.
     */
    tkui_dialog_result color_dialog(tkui_color_dialog_options &options,
                                    const window &owner) noexcept;

    /**
     * @brief Displays the system font and color selection; changes options only after OK.
     * @param options Borrowing before returning parameters and result; size specified in DIP,
     *     empty family and zero size use theme. Undo and error preserve structure.
     * @param owner A borrowed window from the same application; an empty link means a display
     *     without an owner.
     * @return TKUI_DIALOG_OK, TKUI_DIALOG_CANCEL or TKUI_DIALOG_NONE when last_status() fails.
     */
    tkui_dialog_result font_dialog(tkui_font_dialog_options &options,
                                   widget owner = widget()) noexcept
    {
        return tkui_font_dialog_show(handle_, owner.get(), &options);
    }

    /**
     * @brief Displays the system font selection with the specified owner.
     * @param options Parameters and result available before return; change only after OK.
     * @param owner Borrowed window-owner of the same application, temporarily blocked by the
     *     dialog.
     * @return TKUI_DIALOG_OK, TKUI_DIALOG_CANCEL or TKUI_DIALOG_NONE when last_status() fails.
     */
    tkui_dialog_result font_dialog(tkui_font_dialog_options &options, const window &owner) noexcept;
};

/**
 * @brief Owns the window and the tree of its child elements.
 * @note The information about the closed window is retained until the application is destroyed,
 * so the destroyer is safe even after the system window is closed by the user.
 */
class window
{
    /** @brief The window that this object is responsible for destroying. */
    tkui_window *handle_;
    /** @brief The application that should exist longer than the window. */
    tkui_app *app_;
    /** @brief The result of creation or the first error of subsequent configuration. */
    mutable tkui_status status_;

    friend class application;

    /**
     * @brief Accepts the created window, application and result of creation for subsequent
     * release.
     * @param handle An existing element; only the window constructor takes ownership, nullptr
     *     means no element.
     * @param app Borrowed application; must exist longer than the link or handler being
     *     created.
     * @param operation_status The result code of the operation; TKUI_OK means success.
     * @return No return value.
     */
    window(tkui_window *handle, tkui_app *app, tkui_status operation_status) noexcept
        : handle_(handle),
          app_(app),
          status_(operation_status)
    {
    }

    /**
     * @brief Saves the first error without replacing it with the results of the following actions.
     * @param operation_status The result code of the operation; TKUI_OK means success.
     * @return No return value.
     */
    void remember_status(tkui_status operation_status) const noexcept
    {
        if (status_ == TKUI_OK)
        {
            status_ = operation_status;
        }
    }

public:
    /**
     * @brief Creates an empty owner without a window.
     * @return No return value.
     */
    window() noexcept
        : handle_(nullptr),
          app_(nullptr),
          status_(TKUI_ERROR_ARGUMENT)
    {
    }

    /**
     * @brief Creates a window in the specified application.
     * @param app An application that should live longer than the window.
     * @param title The heading in Unicode (wchar_t).
     * @param width The width of the content in terms of units.
     * @param height Height of contents in units of measure.
     * @return No return value.
     */
    window(application &app,
           const wchar_t *title,
           int width = detail::default_window_width,
           int height = detail::default_window_height) noexcept
        : handle_(tkui_window_create(app.get(), title, width, height)),
          app_(app.get()),
          status_(handle_ ? TKUI_OK : app.last_status())
    {
    }

    /**
     * @brief Closes the window that belongs to the object and destroys its child items.
     * @note Also closes the replacement assigned by the handler data destroyer.
     * @return No return value.
     */
    ~window() noexcept
    {
        while (handle_)
        {
            /* Release of the handler may assign a new window; the loop will check it as well. */
            tkui_window *previous = handle_;
            handle_ = nullptr;
            app_ = nullptr;
            tkui_window_destroy(previous);
        }
    }

    /**
     * @brief Forbids copying the window owner.
     * @param other Source of prohibited copying; the resource remains with the source object.
     * @return No value: operation is forbidden at compile.
     */
    window(const window &other) = delete;
    /**
     * @brief Forbids assigning a copy of the window owner.
     * @param other Source of prohibited copying; the resource remains with the source object.
     * @return No value: operation is forbidden at compile.
     */
    window &operator=(const window &other) = delete;

    /**
     * @brief Takes ownership of another object's window.
     * @param other The former owner who, after the move, is left without a window.
     * @return No return value.
     */
    window(window &&other) noexcept
        : handle_(other.handle_),
          app_(other.app_),
          status_(other.status_)
    {
        other.handle_ = nullptr;
        other.app_ = nullptr;
    }

    /**
     * @brief Closes the previous window and takes ownership of the next window.
     * @param other The former owner who, after the move, is left without a window.
     * @return This object; assigning to itself does not change anything.
     * @note Ownership is transferred until the handlers of the previous window are destroyed.
     * Their destroyers can close or replace the window that has already been passed.
     */
    window &operator=(window &&other) noexcept
    {
        if (this != &other)
        {
            tkui_window *previous = handle_;
            handle_ = other.handle_;
            app_ = other.app_;
            status_ = other.status_;
            other.handle_ = nullptr;
            other.app_ = nullptr;

            if (previous)
            {
                tkui_window_destroy(previous);
            }
        }
        return *this;
    }

    /**
     * @brief Checks for any open windows through the common root of the backend.
     * @return true for open window, otherwise false.
     * @note The check is performed in the UI thread and does not require a backend HWND.
     */
    explicit operator bool() const noexcept
    {
        return handle_ && tkui_window_root(handle_) != nullptr;
    }

    /**
     * @brief Returns a window to access C functions.
     * @return A pointer without ownership transfer; a window closed by the user can retain it.
     */
    tkui_window *get() const noexcept
    {
        return handle_;
    }

    /**
     * @brief Returns the system window.
     * @return Borrowed from SDL_Window* or nullptr for a closed window.
     */
    void *native_handle() const noexcept
    {
        return tkui_native_handle(handle_);
    }

    /**
     * @brief Reads the result of the creation or the first configuration error.
     * @return TKUI_OK or a memorized error code.
     */
    tkui_status status() const noexcept
    {
        return status_;
    }

    /**
     * @brief Discards the first error; a closed window preserves the error argument.
     * @return No return value.
     */
    void clear_status() const noexcept
    {
        status_ = static_cast<bool>(*this) ? TKUI_OK : TKUI_ERROR_ARGUMENT;
    }

    /**
     * @brief Gives access to the general operations of the item without passing ownership of the
     *     window.
     * @return A generic non-owning reference to the same widget, retaining the configuration
     *     result.
     */
    widget as_widget() const noexcept
    {
        return widget(handle_, app_);
    }

    /**
     * @brief Returns the unchangeable window identifier within its application.
     * @return The identifier is either TKUI_WIDGET_ID_NONE when nullptr, closed component or
     *     foreign stream.
     */
    widget_id id() const noexcept
    {
        return tkui_get_id(handle_);
    }

    /**
     * @brief Searches for a window or its child by its identifier.
     * @param id An unchangeable identifier of an item within the application.
     * @return A non-owning reference to the matching widget, or an empty reference if no match
     *     exists.
     */
    widget find(widget_id id) const noexcept
    {
        widget value = as_widget().find(id);
        if (status_ != TKUI_OK)
        {
            value.status_ = status_;
        }
        return value;
    }

    /**
     * @brief Finds a window or child by its identifier and checks the view for the given wrapper.
     * @tparam Component Target component type with component_kind constant and element type
     *     check.
     * @param id An unchangeable identifier of an item within the application.
     * @return A non-owning reference of the requested kind. Returns an empty reference with an
     *     error if the widget is missing or has a different kind.
     */
    template <class Component>
    Component find(widget_id id) const noexcept;

    /**
     * @brief Changes the window title and saves the first configuration error.
     * @param value The wchar_t string to be copied with a terminating NUL; an empty string removes
     *     the caption.
     * @return A link to this window with the first saved configuration error.
     */
    window &title(const wchar_t *value) noexcept
    {
        remember_status(as_widget().text(value).status());
        return *this;
    }

    /**
     * @brief Reads the independent window title snapshot.
     * @return An owning text snapshot. On failure, returns an empty snapshot with details in
     *     status().
     */
    tactik::text_snapshot title() const noexcept
    {
        auto value = as_widget().text();
        remember_status(value.status());
        return value;
    }

    /**
     * @brief Assigns a tooltip; blank text removes it.
     * @param value The wchar_t string to be copied with a terminating NUL; an empty string removes
     *     the caption.
     * @return A link to this window with the first saved configuration error.
     */
    window &tooltip(const wchar_t *value) noexcept
    {
        remember_status(as_widget().tooltip(value).status());
        return *this;
    }

    /**
     * @brief Returns an independent copy of the window tooltip.
     * @return An owning text snapshot. On failure, returns an empty snapshot with details in
     *     status().
     */
    tactik::text_snapshot tooltip() const noexcept
    {
        auto value = as_widget().tooltip();
        remember_status(value.status());
        return value;
    }

    /**
     * @brief Overrides the custom window layout with the properties specified in override_mask.
     * @param settings Copyable layout properties; only override_mask bits are applied to style.
     * @return A link to this window with the first saved configuration error.
     */
    window &style(const tkui_style &settings) noexcept
    {
        remember_status(as_widget().style(settings).status());
        return *this;
    }

    /**
     * @brief Returns a copy of the custom window layout.
     * @return A copy of your own window layout.
     */
    tkui_style style() const noexcept
    {
        return as_widget().style();
    }

    /**
     * @brief Allows or denies interaction with the window and its child elements.
     * @param value true allows interaction with the element, false disables it.
     * @return A link to this window with the first saved configuration error.
     */
    window &enabled(bool value = true) noexcept
    {
        as_widget().enabled(value);
        return *this;
    }

    /**
     * @brief Checks whether interaction with the window is allowed.
     * @return true if window interaction is allowed, otherwise false.
     */
    bool is_enabled() const noexcept
    {
        return as_widget().is_enabled();
    }

    /**
     * @brief Shows or hides the window, with all child items preserved.
     * @param value true shows the element, false hides it.
     * @return A link to this window with the first saved configuration error.
     */
    window &visible(bool value = true) noexcept
    {
        as_widget().visible(value);
        return *this;
    }

    /**
     * @brief Tests the actual visibility of the system window.
     * @return true if the system window is actually visible, otherwise false.
     */
    bool is_visible() const noexcept
    {
        return as_widget().is_visible();
    }

    /**
     * @brief Returns the position and size of the window relative to the screen at given points.
     * @return The position relative to the screen and the size of the window at the given points;
     *     zeros on error.
     */
    tkui_rect bounds() const noexcept
    {
        return as_widget().bounds();
    }

    /**
     * @brief Specifies the resizing, frame buttons, and position of the window above normal
     *     windows.
     * @param value The window_flags bit combination for the window frame and position.
     * @return A link to this window with the first saved configuration error.
     */
    window &flags(unsigned value) noexcept
    {
        remember_status(tkui_window_set_flags(handle_, value));
        return *this;
    }

    /**
     * @brief Returns the window frame and position settings.
     * @return The combination tkui_window_flag; 0 for a window without flags or in case of error.
     */
    unsigned flags() const noexcept
    {
        return tkui_window_get_flags(handle_);
    }

    /**
     * @brief Changes the width and height of the inner area of the window at the given points.
     * @param width Width in dot: one dot equals a pixel at 96 DPI.
     * @param height Height in dot: one dot equals a pixel at DPI 96.
     * @return The size of the inner area in width and height at the conditional points; zeros on
     *     error.
     */
    window &client_size(int width, int height) noexcept
    {
        remember_status(tkui_window_set_client_size(handle_, width, height));
        return *this;
    }

    /**
     * @brief Returns the size of the inner area; the coordinates of the rectangle are zero.
     * @return The size of the inner area in width and height at the conditional points; zeros on
     *     error.
     */
    tkui_rect client_size() const noexcept
    {
        tkui_rect value = {};
        remember_status(tkui_window_get_client_size(handle_, &value.width, &value.height));
        return value;
    }

    /**
     * @brief Read the client size and usable display area in desktop units.
     * @param client_size Optional client rectangle with origin zero.
     * @param work_area Optional usable display rectangle.
     * @return OK or a window or platform error. At least one output is required.
     */
    tkui_status screen_geometry(tkui_rect *client_size, tkui_rect *work_area) const noexcept
    {
        const auto result = tkui_window_get_screen_geometry(handle_, client_size, work_area);
        remember_status(result);
        return result;
    }

    /**
     * @brief Request a window position in desktop coordinates.
     * @param x Horizontal desktop coordinate.
     * @param y Vertical desktop coordinate.
     * @return This window with any error recorded in status().
     */
    window &position(int x, int y) noexcept
    {
        remember_status(tkui_window_set_position(handle_, x, y));
        return *this;
    }

    /**
     * @brief Ask the window system to raise and activate the shown window.
     * @return This window with any error recorded in status().
     */
    window &raise() noexcept
    {
        remember_status(tkui_window_raise(handle_));
        return *this;
    }

    /**
     * @brief Request entering or leaving desktop fullscreen.
     * @param enabled True to enter fullscreen, false to restore the previous state.
     * @return This window with any error recorded in status().
     */
    window &fullscreen(bool enabled) noexcept
    {
        remember_status(tkui_window_set_fullscreen(handle_, enabled));
        return *this;
    }

    /**
     * @brief Read the current fullscreen state reported by the window system.
     * @return True in fullscreen, false in windowed mode or on error. See status().
     */
    bool is_fullscreen() const noexcept
    {
        int value = 0;
        remember_status(tkui_window_get_fullscreen(handle_, &value));
        return value != 0;
    }

    /**
     * @brief Limits the size of the inner area; zero upper limit removes the limit.
     * @param min_width Minimum width of content in the pointer; zero removes the restriction.
     * @param min_height Minimum height of content at the points; zero removes the restriction.
     * @param max_width Maximum width of content in the pointer; zero removes the limitation.
     * @param max_height Maximum height of content at the points; zero removes the limitation.
     * @return A link to this window with the first saved configuration error.
     */
    window &size_limits(int min_width,
                        int min_height,
                        int max_width = 0,
                        int max_height = 0) noexcept
    {
        remember_status(
            tkui_window_set_size_limits(handle_, min_width, min_height, max_width, max_height));
        return *this;
    }

    /**
     * @brief Writes the minimum and maximum sizes of the inner area to the passed variables.
     * @param min_width Minimum width of content in the pointer; zero removes the restriction.
     * @param min_height Minimum height of content at the points; zero removes the restriction.
     * @param max_width Maximum width of content in the pointer; zero removes the limitation.
     * @param max_height Maximum height of content at the points; zero removes the limitation.
     * @return TKUI_OK on success, or a tkui_status error code.
     */
    tkui_status get_size_limits(int &min_width,
                                int &min_height,
                                int &max_width,
                                int &max_height) const noexcept
    {
        const tkui_status value =
            tkui_window_get_size_limits(handle_, &min_width, &min_height, &max_width, &max_height);
        remember_status(value);
        return value;
    }

    /**
     * @brief Shows the topic dialog with this owner and remembers the first error.
     * @param options Configure the dialog; strings and arrays must exist before closing the dialog.
     * @return The ContentDialog action or TKUI_CONTENT_DIALOG_NONE action is selected when
     *     closing without action or error; this causes the status() error.
     */
    tkui_content_dialog_result content_dialog(const tkui_content_dialog_options &options) noexcept
    {
        tkui_app *original_app = app_;
        const tkui_content_dialog_result value =
            tkui_content_dialog_show(original_app, handle_, &options);
        remember_status(tkui_app_last_status(original_app));
        return value;
    }

    /**
     * @brief Displays a system message with this window-owner and remembers the first error.
     * @param title The title of the window or dialog wchar_t; a string with a zero at the end.
     * @param text NUL-terminated wchar_t text, copied by the widget. An empty string clears the
     *     caption.
     * @param buttons Set of displayed system message buttons.
     * @param icon System message icon; TKUI_MESSAGE_ICON_NONE hides the icon.
     * @param default_button The default button index from zero in the selected set.
     * @return The selected dialog output, TKUI_DIALOG_CANCEL for cancellation or
     *     TKUI_DIALOG_NONE for error; the reason for the status() error.
     */
    tkui_dialog_result message_box(const wchar_t *title,
                                   const wchar_t *text,
                                   tkui_message_box_buttons buttons = TKUI_MESSAGE_OK,
                                   tkui_message_box_icon icon = TKUI_MESSAGE_ICON_NONE,
                                   int default_button = 0) noexcept
    {
        tkui_app *original_app = app_;
        const tkui_dialog_result value =
            tkui_message_box(original_app, handle_, title, text, buttons, icon, default_button);
        remember_status(tkui_app_last_status(original_app));
        return value;
    }

    /**
     * @brief Shows the selection of paths with this owner; confirmation overrides the selected
     *     paths.
     * @param options Configure the dialog; strings and arrays must exist before closing the dialog.
     * @param selection Owner of the selected paths; commit overwrites the previous result.
     * @return The selected dialog output, TKUI_DIALOG_CANCEL for cancellation or
     *     TKUI_DIALOG_NONE for error; the reason for the status() error.
     */
    tkui_dialog_result file_dialog(const tkui_file_dialog_options &options,
                                   file_selection &selection) noexcept
    {
        tkui_app *original_app = app_;
        const tkui_dialog_result value =
            tkui_file_dialog_show(original_app, handle_, &options, selection.get());
        remember_status(tkui_app_last_status(original_app));
        return value;
    }

    /**
     * @brief Shows the color selection with this owner and saves the result in options.
     * @param options The settings dialog; when confirming the color selection, the selected
     *     color and palette are also accepted.
     * @return The selected dialog output, TKUI_DIALOG_CANCEL for cancellation or
     *     TKUI_DIALOG_NONE for error; the reason for the status() error.
     */
    tkui_dialog_result color_dialog(tkui_color_dialog_options &options) noexcept
    {
        tkui_app *original_app = app_;
        const tkui_dialog_result value = tkui_color_dialog_show(original_app, handle_, &options);
        remember_status(tkui_app_last_status(original_app));
        return value;
    }

    /**
     * @brief Opens the shared solid and gradient editor with this window as owner.
     * @param options Initial values and palette. Apply saves the edited values in place.
     * @return OK on Apply, CANCEL on dismissal, or NONE with details in status().
     */
    tkui_dialog_result color_editor(tkui_color_editor_options &options) noexcept
    {
        tkui_app *original_app = app_;
        const tkui_dialog_result value = tkui_color_editor_show(original_app, handle_, &options);
        remember_status(tkui_app_last_status(original_app));
        return value;
    }

    /**
     * @brief Selects font and color with this owner; preserves default settings if canceled.
     * @param options Parameters and output available before return; size specified in DIP,
     *     empty family and zero size use theme. Change only after OK.
     * @return TKUI_DIALOG_OK, TKUI_DIALOG_CANCEL or TKUI_DIALOG_NONE when status() fails.
     */
    tkui_dialog_result font_dialog(tkui_font_dialog_options &options) noexcept
    {
        tkui_app *original_app = app_;
        const tkui_dialog_result value = tkui_font_dialog_show(original_app, handle_, &options);
        remember_status(tkui_app_last_status(original_app));
        return value;
    }

    /**
     * @brief Gets the root scope for adding child elements.
     * @return The root reference that is active before the window is destroyed.
     */
    widget root() const noexcept
    {
        return widget(tkui_window_root(handle_), app_);
    }

    /**
     * @brief Shows the window to the user.
     * @return No return value.
     */
    void show() const noexcept
    {
        tkui_window_show(handle_);
    }

    /**
     * @brief Postpones the recalculation of the placement until the external group of changes is
     *     complete.
     * @return A link to this window with the first saved configuration error.
     */
    window &begin_update() noexcept
    {
        remember_status(tkui_window_begin_update(handle_));
        return *this;
    }

    /**
     * @brief Completes the change set and applies the cumulative placement changes.
     * @return A link to this window with the first saved configuration error.
     */
    window &end_update() noexcept
    {
        remember_status(tkui_window_end_update(handle_));
        return *this;
    }

    /**
     * @brief Assigns the window owner; an empty reference removes the owner.
     * @param value Borrowed window-owner; an empty widget link removes the assignment.
     * @return A link to this window with the first saved configuration error.
     */
    window &owner(widget value) noexcept
    {
        remember_status(tkui_window_set_owner(handle_, value.get()));
        return *this;
    }

    /**
     * @brief Makes the specified window the owner of this window.
     * @param value Borrowed window-owner; an empty widget link removes the assignment.
     * @return A link to this window with the first saved configuration error.
     */
    window &owner(const window &value) noexcept
    {
        return owner(value.as_widget());
    }

    /**
     * @brief Reads the reference to the owner window without transferring ownership.
     * @return A non-owning reference to the requested widget, or an empty reference if it is
     *     missing or an error occurs.
     */
    widget owner() const noexcept
    {
        return widget(tkui_window_get_owner(handle_), app_);
    }

    /**
     * @brief Displays a non-modal window with the specified owner.
     * @param owner Owner-borrowed window; an empty widget link means no owner.
     * @return No return value.
     */
    void show(widget owner) noexcept
    {
        const tkui_status operation_status = tkui_window_set_owner(handle_, owner.get());
        remember_status(operation_status);
        if (operation_status == TKUI_OK)
        {
            tkui_window_show(handle_);
        }
    }

    /**
     * @brief Displays a window and makes the specified window its owner.
     * @param owner Owner-borrowed window; an empty widget link means no owner.
     * @return No return value.
     */
    void show(const window &owner) noexcept
    {
        show(owner.as_widget());
    }

    /**
     * @brief Displays the dialog and processes messages until it is complete.
     * @param owner Owner-borrowed window; an empty widget link means no owner.
     * @note The completed dialog is hidden and can be displayed again. An empty link uses the
     * already assigned owner.
     * @return The selected dialog output, TKUI_DIALOG_CANCEL for cancellation or
     *     TKUI_DIALOG_NONE for error; the reason for the status() error.
     */
    tkui_dialog_result show_dialog(widget owner = widget()) noexcept
    {
        if (!handle_)
        {
            remember_status(TKUI_ERROR_ARGUMENT);
            return TKUI_DIALOG_NONE;
        }

        tkui_app *application = app_;
        const tkui_dialog_result value = tkui_window_show_dialog(handle_, owner.get());
        remember_status(application ? tkui_app_last_status(application) : TKUI_ERROR_ARGUMENT);
        return value;
    }

    /**
     * @brief Displays a dialog with the specified owner and waits for its processing to be
     *     completed.
     * @param owner Owner-borrowed window; an empty widget link means no owner.
     * @return The selected dialog output, TKUI_DIALOG_CANCEL for cancellation or
     *     TKUI_DIALOG_NONE for error; the reason for the status() error.
     */
    tkui_dialog_result show_dialog(const window &owner) noexcept
    {
        return show_dialog(owner.as_widget());
    }

    /**
     * @brief Displays a modal dialog and immediately returns control.
     * @param owner Borrowed window owner; an empty reference uses the assigned owner or the
     *     active application window.
     * @return This owner with the remembered first error starts the show.
     * @note The output comes in TKUI_DIALOG_FINISHED after the windows and focus are restored.
     * The normal exit hides the dialog for re-display; the messages are handled by run(). If
     * the system handler exits the dialog on display, the event may come before the return.
     */
    window &show_dialog_async(widget owner = widget()) noexcept
    {
        tkui_window *previous = handle_;
        if (!previous)
        {
            remember_status(TKUI_ERROR_ARGUMENT);
            return *this;
        }

        const tkui_status operation_status = tkui_window_show_dialog_async(previous, owner.get());
        if (handle_ == previous)
        {
            remember_status(operation_status);
        }
        return *this;
    }

    /**
     * @brief Starts a mode display without waiting with the specified window owner.
     * @param owner Borrowed window-owner of the same application.
     * @return This owner with the remembered first error starts the show.
     */
    window &show_dialog_async(const window &owner) noexcept
    {
        return show_dialog_async(owner.as_widget());
    }

    /**
     * @brief Determines a result; a non-zero result closes the modal dialog.
     * @param value The output that the dialog ends with when the action is performed.
     * @return A link to this window with the first saved configuration error.
     */
    window &dialog_result(tkui_dialog_result value) noexcept
    {
        tkui_window *previous = handle_;
        const tkui_status operation_status = tkui_window_set_dialog_result(previous, value);
        if (handle_ == previous)
        {
            remember_status(operation_status);
        }
        return *this;
    }

    /**
     * @brief Returns the action that ended the dialog.
     * @return The last output of the window; TKUI_DIALOG_NONE if no output is specified or
     *     window is nullptr.
     */
    tkui_dialog_result dialog_result() const noexcept
    {
        return tkui_window_get_dialog_result(handle_);
    }

    /**
     * @brief Assigns a button to Enter; an empty reference de-assigns.
     * @param value Borrowed button for Enter; empty reference unreferred.
     * @return A link to this window with the first saved configuration error.
     */
    window &accept_button(widget value) noexcept
    {
        remember_status(tkui_window_set_accept_button(handle_, value.get()));
        return *this;
    }

    /**
     * @brief Returns a borrowed reference to the button assigned to Enter.
     * @return A non-owning reference to the requested widget, or an empty reference if it is
     *     missing or an error occurs.
     */
    widget accept_button() const noexcept
    {
        return widget(tkui_window_get_accept_button(handle_), app_);
    }

    /**
     * @brief Assigns the button to Escape; an empty reference de-assigns.
     * @param value Borrowed button for Escape; empty reference unreferred.
     * @return A link to this window with the first saved configuration error.
     */
    window &cancel_button(widget value) noexcept
    {
        remember_status(tkui_window_set_cancel_button(handle_, value.get()));
        return *this;
    }

    /**
     * @brief Returns a borrowed reference to a button assigned to Escape.
     * @return A non-owning reference to the requested widget, or an empty reference if it is
     *     missing or an error occurs.
     */
    widget cancel_button() const noexcept
    {
        return widget(tkui_window_get_cancel_button(handle_), app_);
    }

    /**
     * @brief Recalculates and applies the placement of the window's child elements.
     * @return No return value.
     */
    void update_layout() const noexcept
    {
        tkui_window_update_layout(handle_);
    }

    /**
     * @brief Requests closure; the modal dialog is hidden for re-display.
     * @note The owner is temporarily empty during the call; TKUI_CLOSE and the
     * TKUI_DIALOG_FINISHED method called by this call refer to the closing window via
     * event.source(). When the closing is undone, the reference is preserved. If the handler
     * data destroyer assigns a new window, the owner preserves it. If the handler replaces the
     * owner, the previous window is destroyed even when the closing is undone.
     * @return No return value.
     */
    void close() noexcept
    {
        /* First publish an empty link before calling the handlers and releasing their data. */
        tkui_window *previous = handle_;
        handle_ = nullptr;
        if (previous)
        {
            const tkui_status operation_status = tkui_window_close(previous);
            if (!handle_)
            {
                remember_status(operation_status);
            }
            if (tkui_window_root(previous))
            {
                if (!handle_)
                {
                    handle_ = previous;
                }
                else if (handle_ != previous)
                {
                    tkui_window_destroy(previous);
                }
            }
        }
    }

    /**
     * @brief Destroys the window and its elements regardless of the result and display mode.
     * @return No return value.
     */
    void destroy() noexcept
    {
        tkui_window *previous = handle_;
        handle_ = nullptr;
        if (previous)
        {
            tkui_window_destroy(previous);
        }
    }

    /**
     * @brief Sets the window event handler.
     * @tparam Callback Handler type with void(event &) noexcept or void(tkui_event &)
     * noexcept.
     * @param callback Handler; creation, move, and destruction do not throw exceptions.
     * @return This is the owner with the first error of the handler assignment remembered.
     * @note The handler data belongs to the window after successful assignment.
     */
    template <class Callback>
    window &on(Callback callback) noexcept
    {
        remember_status(as_widget().on(static_cast<Callback &&>(callback)).status());
        return *this;
    }

    /**
     * @brief Explicitly specifies the window object event handler.
     * @tparam Callback Handler type; port, call, and destroy should not throw exceptions.
     * @param callback An exception-free handler; when assigned, its state is transferred to the
     *     item store.
     * @return A link to this window with the first saved configuration error.
     */
    template <class Callback>
    window &on_event(Callback callback) noexcept
    {
        remember_status(as_widget().on_event(static_cast<Callback &&>(callback)).status());
        return *this;
    }

    /**
     * @brief Removes the window event handler and frees its data.
     * @note If the handler is still running, its data is released after the calls are completed.
     * @return This is the owner with the first remembered deletion error.
     */
    window &off() noexcept
    {
        remember_status(as_widget().off().status());
        return *this;
    }
};

/**
 * @brief Creates the window owner in this application.
 * @param title The heading in Unicode (wchar_t).
 * @param width The width of the content in terms of units.
 * @param height Height of contents in units of measure.
 * @return The owner of the success window.
 */
inline window application::create_window(const wchar_t *title, int width, int height) noexcept
{
    return window(*this, title, width, height);
}

/**
 * @brief Creates a C++ object-owned window directly via the UTF-8 API.
 * @param title Copyable strict UTF-8 with NUL; NULL and incorrect encoding are rejected.
 * @param width Positive width of content in DIP.
 * @param height Positive height of the contents in the DIP.
 * @return The only owner of the window; on failure, an empty object with a reason in status().
 */
inline window application::create_window_utf8(const char *title, int width, int height) noexcept
{
    tkui_window *handle = tkui_window_create_utf8(handle_, title, width, height);
    return window(handle, handle_, handle ? TKUI_OK : last_status());
}

/**
 * @brief Shows a topic dialog with an explicitly specified owner.
 * @param options Configure the dialog; strings and arrays must exist before closing the dialog.
 * @param owner Owner-borrowed window; an empty widget link means no owner.
 * @return The ContentDialog action or TKUI_CONTENT_DIALOG_NONE action is selected when closing
 *     without action or with error; this causes last_status() to fail.
 */
inline tkui_content_dialog_result application::content_dialog(
    const tkui_content_dialog_options &options, const window &owner) noexcept
{
    return content_dialog(options, owner.as_widget());
}

/**
 * @brief Passes a borrowed reference to the window owner to the system message.
 * @param title The wchar_t message header with a terminating NUL.
 * @param text The wchar_t message text with a terminating NUL.
 * @param buttons Set of displayed system message buttons.
 * @param icon The system icon of the message.
 * @param default_button The default button index from zero in the selected set.
 * @param owner Borrowed window-owner of the same application.
 * @return The selected dialog output, TKUI_DIALOG_CANCEL for cancellation or TKUI_DIALOG_NONE
 *     for error; the cause of the last_status() error.
 */
inline tkui_dialog_result application::message_box(const wchar_t *title,
                                                   const wchar_t *text,
                                                   tkui_message_box_buttons buttons,
                                                   tkui_message_box_icon icon,
                                                   int default_button,
                                                   const window &owner) noexcept
{
    return message_box(title, text, buttons, icon, default_button, owner.as_widget());
}

/**
 * @brief Passes the borrowed owner window reference to the file selection dialog.
 * @param options Dialog settings; strings and arrays exist until the dialog is closed.
 * @param selection Owner of the selected paths; commit overwrites the previous result.
 * @param owner Borrowed window-owner of the same application.
 * @return The selected dialog output, TKUI_DIALOG_CANCEL for cancellation or TKUI_DIALOG_NONE
 *     for error; the cause of the last_status() error.
 */
inline tkui_dialog_result application::file_dialog(const tkui_file_dialog_options &options,
                                                   file_selection &selection,
                                                   const window &owner) noexcept
{
    return file_dialog(options, selection, owner.as_widget());
}

/**
 * @brief Passes a borrowed reference to the owner window to the color selection dialog.
 * @param options The source color and palette; confirming updates them with the selected values.
 * @param owner Borrowed window-owner of the same application.
 * @return The selected dialog output, TKUI_DIALOG_CANCEL for cancellation or TKUI_DIALOG_NONE
 *     for error; the cause of the last_status() error.
 */
inline tkui_dialog_result application::color_dialog(tkui_color_dialog_options &options,
                                                    const window &owner) noexcept
{
    return color_dialog(options, owner.as_widget());
}

/**
 * @brief Passes the borrowed window owner to the system font selector.
 * @param options Parameters and result available before return; change only after OK.
 * @param owner A borrowed window of the same application temporarily blocked by the dialog.
 * @return TKUI_DIALOG_OK, TKUI_DIALOG_CANCEL or TKUI_DIALOG_NONE when last_status() fails.
 */
inline tkui_dialog_result application::font_dialog(tkui_font_dialog_options &options,
                                                   const window &owner) noexcept
{
    return font_dialog(options, owner.as_widget());
}

/**
 * @brief Creates a hidden dialog and passes ownership of it to the returned object.
 * @param title The title of the window or dialog wchar_t; a string with a zero at the end.
 * @param width Width in dot: one dot equals a pixel at 96 DPI.
 * @param height Height in dot: one dot equals a pixel at DPI 96.
 * @param owner Owner-borrowed window; an empty widget link means no owner.
 * @return The object that owns the new window; on error, an empty object with a reason in status().
 */
inline window application::create_dialog(const wchar_t *title,
                                         int width,
                                         int height,
                                         widget owner) noexcept
{
    tkui_window *handle = tkui_dialog_create(handle_, owner.get(), title, width, height);
    return window(handle, handle_, handle ? TKUI_OK : last_status());
}

/**
 * @brief Creates a hidden dialog with the specified window owner.
 * @param owner Owner-borrowed window; an empty widget link means no owner.
 * @param title The title of the window or dialog wchar_t; a string with a zero at the end.
 * @param width Width in dot: one dot equals a pixel at 96 DPI.
 * @param height Height in dot: one dot equals a pixel at DPI 96.
 * @return The object that owns the new window; on error, an empty object with a reason in status().
 */
inline window application::create_dialog(const window &owner,
                                         const wchar_t *title,
                                         int width,
                                         int height) noexcept
{
    return create_dialog(title, width, height, owner.as_widget());
}

/** @copydoc application::create_dialog_utf8(const char *, int, int, widget) */
inline window application::create_dialog_utf8(const char *title,
                                              int width,
                                              int height,
                                              widget owner) noexcept
{
    tkui_window *handle = tkui_dialog_create_utf8(handle_, owner.get(), title, width, height);
    return window(handle, handle_, handle ? TKUI_OK : last_status());
}

/** @copydoc application::create_dialog_utf8(const window &, const char *, int, int) */
inline window application::create_dialog_utf8(const window &owner,
                                              const char *title,
                                              int width,
                                              int height) noexcept
{
    return create_dialog_utf8(title, width, height, owner.as_widget());
}

} /* The tactik namespace. */

#include "tkui_components.hpp"
#endif
