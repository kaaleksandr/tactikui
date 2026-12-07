/**
 * @file tkui_widget_state.h
 * @brief The only logical state of a component without window system types.
 * @note The backend embeds the entry into its own tkui_widget. Opaque handles do not mean that
 * HWND is present; the state memory does not own the application and tree links.
 */
#ifndef TACTIK_CORE_WIDGET_STATE_H
#define TACTIK_CORE_WIDGET_STATE_H

#include "tactik/tui.h"
#include "tkui_motion.h"
#include "tkui_tree.h"
#include "tkui_field_edit.h"
#include "tkui_menu_model.h"
#include "tkui_slider_model.h"
#include "tkui_number_model.h"
#include "tkui_combo_search.h"

#ifdef __cplusplus
extern "C"
{
#endif

/**
 * @brief The logical state of ListView/ListBox without strings, callbacks and window resources.
 * @note current/anchor and hover/pressed/sort indexes are -1 if no target. top — top row index;
 * left and header_start_x — physical pixels, header_start_width — DIP.
 * row_height — DIP,
 * zero selects the automatic height. the wheel/hwheel remains is used by the input adapter.
 * source_*_id — stable borrowed virtual source identifiers (0 is no). edit_generation cuts out
 * the obsolete callback continuation; *_busy prohibits re-entry. The lines, single line
 * highlighting, source and editor belong to the backend until they are ported.
 */
typedef struct tkui_list_state
{
    int current, anchor, top, left;
    int hover, pressed, pressed_header, wheel, hwheel;
    int deferred_selection;
    int columns_resizable, columns_reorderable;
    int header_mode, header_start_x, header_start_width;
    int header_start_position, header_target_position;
    int hover_visual, pressed_visual, header_visual;
    int row_height, refreshing;
    int sort_column, sortable, sorting;
    tkui_list_view_sort_order sort_order;
    tkui_list_view_mode view;
    tkui_list_view_selection_mode selection_mode;
    int editable, edit_active, edit_busy, edit_index, edit_column;
    int edit_updating, edit_starting;
    unsigned edit_generation;
    int focus_column;
    int source_active, source_busy, source_top_index;
    tkui_list_view_item_id source_current_id, source_anchor_id, source_top_id;
} tkui_list_state;

/**
 * @brief The only logical state of TreeView without strings, fonts, and system editor.
 * @note current/hover/pressed/visual/update_current contain constant IDs, -1 means no. top —
 * the index of the top row; left — the physical pixels. row_height/indentation are set in DIP,
 * row_height=0 selects the font height. pressed_part/double and wheel/hwheel serve the input
 * adapter. update_* combines batch changes events; *_busy/starting/updating prohibits reentry.
 * edit_item is only valid when edit_active; edit_generation cuts off the continuation of the
 * old session. search stores Unicode scalars; pending_high/time collects the UTF-16 input of
 * the adapter. Nodes, visible strings and editor resources are still owned by the backend.
 */
typedef struct tkui_tree_view_state
{
    int current, top, left, hover, pressed;
    int hover_visual, pressed_visual, pressed_part, pressed_double;
    int row_height, indentation, checkboxes;
    tkui_tree_view_selection_mode selection_mode, batch_selection_mode;
    int update_depth, update_current, refreshing;
    int editable, edit_active, edit_item, edit_busy, edit_starting, edit_updating;
    unsigned edit_generation;
    int wheel, hwheel;
    tkui_prefix_search search;
    uint32_t pending_high, pending_high_time;
} tkui_tree_view_state;

/**
 * @brief The logical state of TabView/TabViewItem without windows, fonts, and strings.
 * @note count — number of pages, current — page index or -1 without selection.
 * focus/hover/pressed accepts -1 without target, -2 for add, -3/-4 for scroll arrows. scroll
 * and drag_x/y — physical pixels; *_close — close button target flags. Visual targets and
 * previous_motion preserve unfinished transition when changing target.
 * width_mode/closable/add_visible/can_reorder — public settings, key_pressed — gesture key.
 * Backend separately holds icon captions, measurement array, HWND/SDL and capture.
 */
typedef struct tkui_tab_view_state
{
    tkui_tab_width_mode width_mode;
    int count, current, focus, closable, add_visible, can_reorder;
    int hover, pressed, hover_close, pressed_close, scroll;
    int hover_visual, press_visual, previous_hover;
    int hover_close_visual, press_close_visual, previous_close;
    tkui_motion_channel previous_motion;
    int drag_x, drag_y, dragging, key_pressed;
} tkui_tab_view_state;

/**
 * @brief The logical state of the Toolbar and its child commands without system windows.
 * @note hidden is set by the layout and does not change the public visible commands.
 * separator/internal distinguishes separators and service buttons from user commands.
 * overflow_count counts ported commands; layout_signature filters out the old menu. Persistent
 * IDs are allowed in a single tree; the state does not own child widgets.
 */
typedef struct tkui_tool_bar_state
{
    tkui_tool_bar_overflow overflow;
    int hidden, separator, internal, overflow_count;
    unsigned layout_signature;
    tkui_widget_id overflow_button_id, overflow_menu_id, focus_id;
} tkui_tool_bar_state;

/** @brief Rectangle in physical pixels; right and bottom edges are not included. */
typedef struct tkui_core_rect
{
    int32_t left, top, right, bottom;
} tkui_core_rect;

/**
 * @brief General status of the rules and the verification protocol; the message line is owned by the backend.
 * @note The copied rules do not contain resources. Individual guards prevent recursive field
 * and form checking; callbacks can change future rules without replacing the current snapshot.
 */
typedef struct tkui_validation_state
{
    tkui_text_validation_rules rules;
    tkui_text_validation_error rule_error;
    int rules_enabled, cancelled, invalid, running, form_running;
} tkui_validation_state;

/**
 * @brief Select and configure the ComboBox editor without strings and window system resources.
 * @note index is -1 if no selection, otherwise it is the index of an existing item.
 * max_visible_items is limited to 1..1000 lines. Revision cancels outdated commits after a user
 * callback; submitting protects against recursive commits. Item lines and add-on boundaries are
 * still owned by the backend, without duplicating these fields.
 */
typedef struct tkui_combo_state
{
    int index, max_visible_items;
    int editable, text_search_enabled, edit_dirty, submitting;
    tkui_combo_completion completion;
    tkui_combo_insert_policy insert_policy;
    unsigned edit_revision;
    /* A partial step of a closed list wheel; one step selects an adjacent item. */
    double wheel;
} tkui_combo_state;

/** @brief Requested client DIP limits; zero removes the corresponding limit. */
typedef struct tkui_window_limits
{
    int min_width, min_height, max_width, max_height;
} tkui_window_limits;

/** @brief Semantic layout and action moment of the button family without OS resources. */
typedef struct tkui_button_state
{
    tkui_button_variant variant;
    tkui_click_mode click_mode;
    /* Delay 0..INT_MAX and positive interval in milliseconds, without OS timer resource. */
    int repeat_delay_ms, repeat_interval_ms;
    /* Logical positioning of the image relative to the caption; dimensions/spaces in DIP. */
    tkui_button_image_placement image_placement;
    int image_width, image_height, image_gap;
} tkui_button_state;

/**
 * @brief Checks whether the component type belongs to a common button family.
 * @param kind Component type; unknown values are allowed and rejected.
 * @return 1 for Button/Repeat/Hyperlink/DropDown/Split/ToggleSplit/ToggleButton, otherwise 0.
 */
int tkui_core_button_is_kind(tkui_widget_kind kind);

/**
 * @brief Tests the range of 0..16000 DIP and the order of non-zero upper limits.
 * @param limits Borrowing constraints are either NULL; memory is not changed.
 * @return 1 if constraints are correct, otherwise 0; no system resources required.
 */
int tkui_core_window_limits_valid(const tkui_window_limits *limits);

/**
 * @brief Applies the inclusive boundaries of one axis of the client size.
 * @param value The requested positive DIP size.
 * @param minimum The lower limit is 0..16000 DIP; 0 removes the limit.
 * @param maximum The upper limit is 0..16000 DIP; 0 removes the limit, otherwise no less than the minimum.
 * @return Limited DIP size without changing input data and memory allocation.
 */
int tkui_core_window_limit(int value, int minimum, int maximum);

/** @brief ProgressBar/Spinner logic parameters; time in milliseconds modulo 2^32. */
typedef struct tkui_progress_state
{
    tkui_progress_mode mode;
    int show_text, stroke_width;
    uint32_t started, phase;
} tkui_progress_state;

/** @brief Logical properties of Slider; steps in units of value, SDK capture remains with the backend. */
typedef struct tkui_slider_state
{
    tkui_orientation orientation;
    tkui_slider_tick_placement tick_placement;
    int single_step, page_step, tick_interval, snap_to_ticks;
    /* The initial position is independent of the value accepted when tracking is disabled. */
    int tracking, reversed, position, dragging, drag_cancelled;
    /* Generation cancels the continuation of the deprecated drag after the embedded callback. */
    unsigned drag_serial;
    /* Single model of values/UTF-8 captions; backend stores only derived resources. */
    tkui_slider_model ticks;
} tkui_slider_state;

/**
 * @brief General image data of PictureBox, buttons and current frame GifAnimation.
 * @note pixels contains PBGRA strings with width without additional step; NULL corresponds to
 * width=height=0. PictureBox and buttons own the buffer for tkui_free, GifAnimation borrows it
 * from its own frame model and does not release it separately. The backend does not store a
 * second copy of this data; the derived caches do not own pixels.
 */
typedef struct tkui_picture_state
{
    tkui_picture_size_mode size_mode;
    uint32_t *pixels;
    int width, height;
} tkui_picture_state;

/** @brief Common date, range and gesture Calendar/pickers; local strings belong to the backend. */
typedef struct tkui_calendar_state
{
    tkui_date date, minimum, maximum;
    int year, month, first_day, today_visible;
    tkui_calendar_view view;
    int picker_index;
    int hover, pressed, hover_visual, pressed_visual;
    int wheel;
} tkui_calendar_state;

/** @brief Optional logical value and format of date/time fields without popup resources. */
typedef struct tkui_datetime_state
{
    int has_value, minute_increment;
    tkui_time time;
    tkui_clock_format clock;
    unsigned date_fields;
} tkui_datetime_state;

/** @brief The decoded model is declared separately so that the state is not dependent on the decoder. */
struct tkui_decoded_gif;

/**
 * @brief Logical playback of GifAnimation without timers and window system types.
 * @note data belongs to the component and is released through tkui_decoded_gif_destroy;
 * picture.pixels only borrows the current frame. frame_index is allowed if data is not empty.
 * remaining_delay_units stores the hundreds of milliseconds of the source GIF,
 * remaining_delay_ms is the upward rounded delay at speed_percent. The default speed is 100%.
 */
typedef struct tkui_gif_state
{
    struct tkui_decoded_gif *data;
    uint32_t remaining_delay_ms, remaining_delay_units;
    int speed_percent;
    unsigned frame_index, completed_plays;
    tkui_animation_state requested_playback_state;
    int playback_finished;
} tkui_gif_state;

/**
 * @brief Common component data used by the backend directly without synchronizing copies.
 * @note The entry changes only in the UI thread. The strings and models of individual
 * components are still in the backend; this structure does not declare the port of the whole
 * tkui_widget complete.
 */
typedef struct tkui_widget_state
{
    /* The application owns the item; the permanent number is not reused after deletion. */
    tkui_app *app;
    tkui_widget_kind kind;
    tkui_widget_id id;
    /* Unique tree and queue links; parent is preserved on deferred undo. */
    tkui_widget *parent, *first_child, *last_child, *next;
    tkui_widget *next_window, *next_garbage;
    size_t animation_subtree_count;
    /* Binding owns the context by events rules; it is released through the common queue. */
    struct tkui_binding *binding;
    tkui_focus_policy focus_policy;
    tkui_selection_after_remove selection_after_remove; /**< DEFAULT/CLEAR/NEXT without backend. */
    /* Requested properties are available immediately, independent of animation and system messages. */
    int visible, enabled, checked, value, hover, pressed, dead, suppress_change;
    /* Transfer is explicitly enabled separately from selection; all destinations are disabled by default. */
    int drag_enabled, drop_enabled, drag_selection_enabled;
    /* Unique numeric range Slider/Progress; timer resources remain with the backend. */
    int minimum, maximum;
    tkui_progress_state progress;
    tkui_slider_state slider;
    /* Image and placement mode are available without window system types. */
    tkui_picture_state picture;
    /* The frame rate and desired playback are the same for all backends. */
    tkui_gif_state gif;
    /* Number and NumberBox settings are shared; rows and editor resources are separated. */
    tkui_number_state number;
    /* The selection and configuration of the ComboBox is the same for all backend windows. */
    tkui_combo_state combo;
    tkui_list_state list;
    tkui_tree_view_state tree_view;
    tkui_tab_view_state tab_view;
    /* The toolbar stores the overflow policy and service IDs independently of the HWND commands. */
    tkui_tool_bar_state tool_bar;
    /* The only source of Calendar/pickers; the current local date is set by the clock adapter. */
    tkui_calendar_state calendar;
    tkui_datetime_state datetime;
    /* The check model is common to Checkbox/ToggleButton; radio ID 0 means the parent group. */
    int choice_three_state, radio_group_id;
    /* Unique family properties; the backend does not store a second copy of variant/click_mode. */
    tkui_button_state button;
    /* Persistent IDs and menu links are shared; the backend only stores popup/font/paint resources. */
    tkui_menu_model menu;
    /* Non-owning bindings are resolved by ID in the same logical window, removal is not held. */
    tkui_widget_id context_menu_id, button_menu_id;
    /* Edit and IME belong to the EditLine/ComboBox/NumberBox general state. */
    tkui_field_edit_state edit;
    /* The backend reads the rules and results directly; flags copied outside of the state are not allowed. */
    tkui_validation_state validation;
    /* Single source of constraints; backend converts DIP to its units when DPI changes. */
    tkui_window_limits window_limits;
    tkui_layout layout;
    tkui_style style;
    tkui_text_align text_align;
    /* The channels contain only time and values; the backend owns the timer separately. */
    tkui_motion_channel hover_motion, press_motion, toggle_motion;
    tkui_motion_channel button_hover_motion[2], button_press_motion[2];
    /* The current pass geometry does not replace the actual window borders or hit testing. */
    int desired_w, desired_h, arranging;
    tkui_core_rect layout_bounds;
    int layout_placed;
    unsigned update_depth;
    int layout_pending;
    /* Measurement caches are within the pass; the backend clears them when they are changed. */
    int measured_width, measured_width_available, width_measured;
    int measured_height_available;
} tkui_widget_state;

/**
 * @brief Initializes a new record without allocating memory or creating system resources.
 * @param state An uninitialized record or a record without associated resources; not NULL.
 * @param app Borrowed owner; NULL allowed for an isolated tree without an application.
 * @param parent Borrowed parent or NULL; the function does not add an entry to the child list.
 * @param kind The type of component pre-checked by the calling backend.
 * @param id Persistent number; zero is allowed until the component is published.
 * @return Returns nothing; sets enabled/visible, range 0..100, determinate progress, ComboBox
 * without selection with search and 10 visible lines, layout, button defaults and zero caches.
 * Progress caption hidden, width auto. Image empty, ZOOM mode; GIF stopped at 100%, NumberBox
 * empty and has 1/10 steps. ListView/ListBox starts without selection/sorting, with single
 * selection and no editor. Sending/receiving and batch selection transfer are initially
 * disabled. TreeView starts without current node, with single selection, automatic height and
 * 20 DIP indentation. Slider horizontal, tracking enabled, 1/10 steps, 10-step interval, no
 * custom marks.
 */
void tkui_widget_state_init(tkui_widget_state *state,
                            tkui_app *app,
                            tkui_widget *parent,
                            tkui_widget_kind kind,
                            tkui_widget_id id);

/**
 * @brief Reads the common links and local flags for tree algorithms.
 * @param state Borrowed valid record; not NULL.
 * @param snapshot Required output of all fields of the image; not saved after return.
 * @return Returns nothing; the backend can add alive/visible/enabled with its own conditions.
 */
void tkui_widget_state_read_tree(const tkui_widget_state *state, tkui_core_tree_state *snapshot);

/**
 * @brief Replaces only the broken links in the single logical state.
 * @param state Modified valid record; not NULL.
 * @param links Borrowing new links from tkui_widget handles or NULL in individual fields. The
 * links pointer itself is not NULL; the absence of loops is guaranteed by the tree algorithm.
 * @return Returns nothing; other properties and queues remain unchanged.
 */
void tkui_widget_state_write_links(tkui_widget_state *state, const tkui_core_tree_links *links);

#ifdef __cplusplus
}
#endif

#endif
