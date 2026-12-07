/** @file tkui_widget_state.c @brief Initial state and adaptation of the shared repository to the tree. */
#include "tkui_widget_state.h"
#include <string.h>

/**
 * @brief Specifies a button family for common state and platform adapters.
 * @param kind The component type, including unknown values without memory access.
 * @return 1 for seven button types, otherwise 0; Checkbox/Radio/ToggleSwitch are not included.
 */
int tkui_core_button_is_kind(tkui_widget_kind kind)
{
    return kind == TKUI_BUTTON || kind == TKUI_REPEAT_BUTTON || kind == TKUI_HYPERLINK_BUTTON ||
           kind == TKUI_DROP_DOWN_BUTTON || kind == TKUI_SPLIT_BUTTON ||
           kind == TKUI_TOGGLE_SPLIT_BUTTON || kind == TKUI_TOGGLE_BUTTON;
}

/**
 * @brief Checks client restrictions independently of the window system.
 * @param limits Borrowing constraints are either NULL; ownership does not change.
 * @return 1 for the range 0..16000 with ordered boundaries, otherwise 0.
 */
int tkui_core_window_limits_valid(const tkui_window_limits *limits)
{
    return limits && limits->min_width >= 0 && limits->min_width <= 16000 &&
           limits->min_height >= 0 && limits->min_height <= 16000 && limits->max_width >= 0 &&
           limits->max_width <= 16000 && limits->max_height >= 0 && limits->max_height <= 16000 &&
           (!limits->max_width || limits->max_width >= limits->min_width) &&
           (!limits->max_height || limits->max_height >= limits->min_height);
}

/**
 * @brief Limits the requested size on one axis without allocations.
 * @param value Positive DIP size.
 * @param minimum Lower DIP limit checked; 0 removes the limit.
 * @param maximum DIP upper limit checked; 0 removes the limit.
 * @return The size within the tested range, including its non-zero boundaries.
 */
int tkui_core_window_limit(int value, int minimum, int maximum)
{
    if (value < minimum)
    {
        value = minimum;
    }
    if (maximum && value > maximum)
    {
        value = maximum;
    }
    return value;
}

/**
 * @brief Prepares a new entry, including Calendar/pickers, without allocations and system clocks.
 * @param state An uninitialized record without resources; not NULL.
 * @param app Borrowed application or NULL for an isolated model.
 * @param parent Borrowing parent or NULL; adding to the tree is done separately.
 * @param kind Verified backend component view.
 * @param id Permanent number or zero until publication.
 * @return Returns nothing; write visible/available, focus disabled; buttons get
 * PRIMARY/SECONDARY and RELEASE/PRESS defaults, menu – empty strings without backend resources;
 * number range 0..100, progress determinate, caption hidden and width auto. Image starts with
 * ZOOM and no buffer; GIF stopped, speed 100%; NumberBox empty. ListView/ListBox have no
 * selection and sorting; single selection and auto height. TreeView gets single selection
 * without current node, automatic height and 20 DIP indentation. ComboBox has no selection,
 * enables search and displays no more than 10 panel lines. Slider gets horizontal/tracking,
 * steps 1/10, interval 10 and empty UTF-8 intersection model. Calendar gets
 */
void tkui_widget_state_init(tkui_widget_state *state,
                            tkui_app *app,
                            tkui_widget *parent,
                            tkui_widget_kind kind,
                            tkui_widget_id id)
{
    memset(state, 0, sizeof(*state));
    state->app = app;
    state->parent = parent;
    state->kind = kind;
    state->id = id;
    state->visible = 1;
    state->enabled = 1;
    /* Both backends start numerical components with the range 0..100 and the determinate mode. */
    state->maximum = 100;
    /* NaN, Range and NumberBox steps are set by the single initializer without SDK resources. */
    tkui_core_number_init(&state->number);
    /* An empty ComboBox has the same contract before creating an editor and popup of any backend. */
    state->combo.index = -1;
    state->combo.max_visible_items = 10;
    state->combo.text_search_enabled = 1;
    /* The image mode is set before any backend or decoding is created. */
    state->picture.size_mode = TKUI_PICTURE_ZOOM;
    /* Speed exists before loading frames, including empty/paused GIFs. */
    state->gif.speed_percent = 100;
    /* The only defaults Slider is set before creating any window system resources. */
    state->slider.single_step = 1;
    state->slider.page_step = 10;
    state->slider.tick_interval = 10;
    state->slider.tracking = 1;
    tkui_core_slider_model_init(&state->slider.ticks);
    /* Same defaults list before creating HWND/SDL and connecting virtual source. */
    state->list.current = state->list.anchor = state->list.sort_column = -1;
    state->list.hover = state->list.pressed = state->list.pressed_header = -1;
    state->list.hover_visual = state->list.pressed_visual = state->list.header_visual = -1;
    /* TreeView uses the same logical defaults before creating HWND or SDL resources. */
    state->tree_view.current = state->tree_view.update_current = -1;
    state->tree_view.hover = state->tree_view.pressed = -1;
    state->tree_view.hover_visual = state->tree_view.pressed_visual = -1;
    state->tree_view.indentation = 20;
    /* TabView and its pages get the same defaults until the window backend appears. */
    state->tab_view.current = state->tab_view.focus = -1;
    state->tab_view.hover = state->tab_view.pressed = -1;
    state->tab_view.hover_visual = state->tab_view.press_visual = -1;
    state->tab_view.previous_hover = -1;
    state->tab_view.closable = state->tab_view.add_visible = state->tab_view.can_reorder = 1;
    state->tab_view.width_mode = TKUI_TAB_WIDTH_EQUAL;
    /* The command policy is set before creating the backend resources and the service button panel. */
    state->tool_bar.overflow = TKUI_TOOL_BAR_OVERFLOW_AS_NEEDED;
    /* Until the system clock is read, the date is valid and deterministic; the range is common to the backend. */
    state->calendar.date.year = 1;
    state->calendar.date.month = 1;
    state->calendar.date.day = 1;
    state->calendar.minimum = state->calendar.date;
    state->calendar.maximum.year = 9999;
    state->calendar.maximum.month = 12;
    state->calendar.maximum.day = 31;
    state->calendar.year = 1;
    state->calendar.month = 1;
    state->calendar.first_day = -1;
    state->calendar.today_visible = 1;
    state->calendar.view = TKUI_CALENDAR_DAYS;
    state->calendar.hover = -1;
    state->calendar.pressed = -1;
    state->calendar.hover_visual = -1;
    state->calendar.pressed_visual = -1;
    state->datetime.minute_increment = 1;
    state->datetime.clock = TKUI_CLOCK_12_HOUR;
    state->datetime.date_fields = TKUI_DATE_FIELD_ALL;
    state->layout = tkui_layout_default();
    state->focus_policy = TKUI_FOCUS_NONE;
    tkui_core_menu_model_init(&state->menu);
    state->text_align = TKUI_TEXT_LEFT;
    if (tkui_core_button_is_kind(kind) && kind != TKUI_BUTTON)
    {
        state->button.variant = TKUI_BUTTON_SECONDARY;
    }
    state->button.click_mode = kind == TKUI_REPEAT_BUTTON ? TKUI_CLICK_PRESS : TKUI_CLICK_RELEASE;
    /* TabView also uses a common retention policy, so defaults are set for all views. */
    state->button.repeat_delay_ms = 500;
    state->button.repeat_interval_ms = 100;
    state->button.image_placement = TKUI_BUTTON_IMAGE_LEFT;
    state->button.image_gap = 6;
}

/**
 * @brief Gets a neutral snapshot of the actual state without referring to the backend.
 * @param state A valid borrowed record; not NULL.
 * @param snapshot Required exit; all fields are filled in before return.
 * @return Returns nothing; the logical aliveness is only defined by the dead sign.
 */
void tkui_widget_state_read_tree(const tkui_widget_state *state, tkui_core_tree_state *snapshot)
{
    snapshot->links.parent = state->parent;
    snapshot->links.first_child = state->first_child;
    snapshot->links.last_child = state->last_child;
    snapshot->links.next = state->next;
    snapshot->id = state->id;
    snapshot->alive = !state->dead;
    snapshot->enabled = state->enabled;
    snapshot->visible = state->visible;
}

/**
 * @brief Writes connections without changing flags, resources, and release queues.
 * @param state A valid modifiable record; not NULL.
 * @param links Required snapshot of borrowed tkui_widget handles; fields can be NULL.
 * @return Returns nothing; the transformation is not dependent on pointer-to-pointer representation.
 */
void tkui_widget_state_write_links(tkui_widget_state *state, const tkui_core_tree_links *links)
{
    state->parent = (tkui_widget *)links->parent;
    state->first_child = (tkui_widget *)links->first_child;
    state->last_child = (tkui_widget *)links->last_child;
    state->next = (tkui_widget *)links->next;
}
