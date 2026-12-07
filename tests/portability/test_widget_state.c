/**
 * @file test_widget_state.c
 * @brief Checks the actual state of the components and the tree without system windows.
 */
#include <tactik/core/tkui_widget_state.h>
#include <stdio.h>
#include <string.h>
#include <float.h>

/** @brief Minimal backend: the public opaque handle contains only the general state. */
struct tkui_widget
{
    tkui_widget_state state;
};

static int failures;

/**
 * @brief Logs a condition description check error.
 * @param condition Nonzero on success.
 * @param message Borrowed diagnostic string; not NULL.
 * @return Returns nothing; on error increases the total counter.
 */
static void require(int condition, const char *message)
{
    if (!condition)
    {
        fprintf(stderr, "FAIL: %s\n", message);
        ++failures;
    }
}

/**
 * @brief Reads the same embedded state that the window backend uses.
 * @param node A valid test tkui_widget; not NULL.
 * @param snapshot Required receiver of all fields of the image.
 * @param context Not used; NULL allowed.
 * @return Returns nothing; no system descriptors are required.
 */
static void read_node(const void *node, tkui_core_tree_state *snapshot, void *context)
{
    const tkui_widget *widget = (const tkui_widget *)node;
    (void)context;
    tkui_widget_state_read_tree(&widget->state, snapshot);
}

/**
 * @brief Changes the links in the same repository that the component properties read.
 * @param node Modifiable test tkui_widget; not NULL.
 * @param links Obligatory snapshot of faulty links.
 * @param context Not used; NULL allowed.
 * @return Returns nothing; no data is copied to the second tree.
 */
static void write_links(void *node, const tkui_core_tree_links *links, void *context)
{
    tkui_widget *widget = (tkui_widget *)node;
    (void)context;
    tkui_widget_state_write_links(&widget->state, links);
}

/**
 * @brief Checks for explicit disablement of transmission at sources, receivers and forbidden menu.
 * @return Returns nothing; re-initialization clears all three previous permissions.
 */
static void test_data_drag_defaults(void)
{
    const tkui_widget_kind kinds[] = { TKUI_WINDOW,    TKUI_COLUMN_LAYOUT, TKUI_LABEL,
                                       TKUI_BUTTON,    TKUI_LIST_VIEW,     TKUI_LIST_BOX,
                                       TKUI_TREE_VIEW, TKUI_MENU_FLYOUT };
    size_t index;
    for (index = 0; index < sizeof(kinds) / sizeof(kinds[0]); ++index)
    {
        tkui_widget_state state;
        memset(&state, 0xA5, sizeof(state));
        tkui_widget_state_init(&state, NULL, NULL, kinds[index], 9);
        require(!state.drag_enabled && !state.drop_enabled && !state.drag_selection_enabled,
                "data transfer requires explicit opt-in after every initialization");
    }
}

/**
 * @brief Checks the defaults of the list/table without windows and clears the status of the previous session.
 * @return Returns nothing; both types use the same selection, input, and guards record.
 */
static void test_list_defaults(void)
{
    const tkui_widget_kind kinds[] = { TKUI_LIST_VIEW, TKUI_LIST_BOX };
    size_t index;
    for (index = 0; index < sizeof(kinds) / sizeof(kinds[0]); ++index)
    {
        tkui_widget_state state;
        memset(&state, 0xA5, sizeof(state));
        tkui_widget_state_init(&state, NULL, NULL, kinds[index], 9);
        require(state.list.current == -1 && state.list.anchor == -1 &&
                    state.list.sort_column == -1 &&
                    state.list.sort_order == TKUI_LIST_VIEW_SORT_NONE,
                "list starts without selection, range anchor or sorted column");
        require(state.list.hover == -1 && state.list.pressed == -1 &&
                    state.list.pressed_header == -1 && state.list.hover_visual == -1 &&
                    state.list.pressed_visual == -1 && state.list.header_visual == -1,
                "list pointer targets and visual transitions start empty");
        require(state.list.view == TKUI_LIST_VIEW_LIST &&
                    state.list.selection_mode == TKUI_LIST_VIEW_SINGLE_SELECTION &&
                    !state.list.row_height && !state.list.top && !state.list.left &&
                    !state.list.columns_resizable && !state.list.columns_reorderable,
                "list defaults preserve automatic geometry and single selection");
        require(!state.list.editable && !state.list.edit_active && !state.list.edit_busy &&
                    !state.list.edit_starting && !state.list.edit_updating &&
                    !state.list.edit_generation && !state.list.source_active &&
                    !state.list.source_busy && !state.list.sorting && !state.list.refreshing &&
                    !state.list.source_current_id && !state.list.source_anchor_id &&
                    !state.list.source_top_id,
                "list editor, source identifiers and reentrancy guards start cleared");
    }
}

/**
 * @brief Checks the general state of TreeView, including Unicode search, after cleaning without the SDK.
 * @return Returns nothing; defaults of selection, input, sizes and guards are the same as native.
 */
static void test_tree_defaults(void)
{
    tkui_widget_state state;
    memset(&state, 0xA5, sizeof(state));
    tkui_widget_state_init(&state, NULL, NULL, TKUI_TREE_VIEW, 11);
    require(state.tree_view.current == -1 && state.tree_view.update_current == -1 &&
                state.tree_view.hover == -1 && state.tree_view.pressed == -1 &&
                state.tree_view.hover_visual == -1 && state.tree_view.pressed_visual == -1,
            "tree targets and deferred selection start empty");
    require(state.tree_view.selection_mode == TKUI_TREE_VIEW_SINGLE_SELECTION &&
                state.tree_view.batch_selection_mode == TKUI_TREE_VIEW_SINGLE_SELECTION &&
                state.tree_view.indentation == 20 && !state.tree_view.row_height &&
                !state.tree_view.checkboxes && !state.tree_view.top && !state.tree_view.left,
            "tree starts with single selection, automatic height and twenty DIP indentation");
    require(!state.tree_view.update_depth && !state.tree_view.refreshing &&
                !state.tree_view.editable && !state.tree_view.edit_active &&
                !state.tree_view.edit_busy && !state.tree_view.edit_starting &&
                !state.tree_view.edit_updating && !state.tree_view.edit_generation &&
                !state.tree_view.pressed_part && !state.tree_view.pressed_double &&
                !state.tree_view.wheel && !state.tree_view.hwheel,
            "tree editor, batch guards and pointer gesture start cleared");
    require(!state.tree_view.search.length && !state.tree_view.search.last_input &&
                !state.tree_view.search.revision && !state.tree_view.pending_high &&
                !state.tree_view.pending_high_time,
            "tree Unicode prefix and pending UTF-16 input start cleared");
}

/**
 * @brief Checks the initial state of the ComboBox independently of memory and backend resources.
 * @return Returns nothing; records errors in the selection, configuration, and confirmation protocol.
 */
static void test_combo_defaults(void)
{
    tkui_widget_state state;
    /* The initialization should clear the old garbage, including guards and callback revisions. */
    memset(&state, 0xA5, sizeof(state));
    tkui_widget_state_init(&state, NULL, NULL, TKUI_COMBO_BOX, 7);
    require(state.combo.index == -1 && state.combo.max_visible_items == 10,
            "empty ComboBox has no selection and ten visible popup rows");
    require(!state.combo.editable && state.combo.text_search_enabled &&
                state.combo.completion == TKUI_COMBO_COMPLETION_NONE &&
                state.combo.insert_policy == TKUI_COMBO_INSERT_NONE,
            "ComboBox starts with search and without editing, completion or insertion");
    require(!state.combo.edit_dirty && !state.combo.submitting && !state.combo.edit_revision,
            "ComboBox submission starts clean and without a reentrancy guard");
}

/**
 * @brief Checks public TabView defaults and gesture clearing when creating a new entry.
 * @return Returns nothing; the container and page are not dependent on the Win32 initializer.
 */
static void test_tab_defaults(void)
{
    const tkui_widget_kind kinds[] = { TKUI_TAB_VIEW, TKUI_TAB_VIEW_ITEM };
    size_t index;
    for (index = 0; index < sizeof(kinds) / sizeof(kinds[0]); ++index)
    {
        tkui_widget_state state;
        memset(&state, 0xA5, sizeof(state));
        tkui_widget_state_init(&state, NULL, NULL, kinds[index], 13);
        require(state.tab_view.width_mode == TKUI_TAB_WIDTH_EQUAL && state.tab_view.closable &&
                    state.tab_view.add_visible && state.tab_view.can_reorder,
                "tab defaults preserve equal widths, close, add and reorder permissions");
        require(!state.tab_view.count && state.tab_view.current == -1 &&
                    state.tab_view.focus == -1 && state.tab_view.hover == -1 &&
                    state.tab_view.pressed == -1 && state.tab_view.hover_visual == -1 &&
                    state.tab_view.press_visual == -1 && state.tab_view.previous_hover == -1,
                "new tabs have no selected page or stale pointer target");
        require(!state.tab_view.scroll && !state.tab_view.dragging && !state.tab_view.drag_x &&
                    !state.tab_view.drag_y && !state.tab_view.key_pressed &&
                    !state.tab_view.hover_close && !state.tab_view.pressed_close &&
                    !state.tab_view.hover_close_visual && !state.tab_view.press_close_visual &&
                    !state.tab_view.previous_close && !state.tab_view.previous_motion.from &&
                    !state.tab_view.previous_motion.target &&
                    !state.tab_view.previous_motion.started &&
                    !state.tab_view.previous_motion.duration,
                "tab gestures, close targets and previous motion are cleared without SDK");
    }
}

/**
 * @brief Tests the clearing of the panel state, commands and separators without a backend initializer.
 * @return Returns nothing; fixes incorrect defaults and remaining service IDs.
 */
static void test_toolbar_defaults(void)
{
    const tkui_widget_kind kinds[] = { TKUI_TOOL_BAR, TKUI_BUTTON, TKUI_SPACER };
    size_t index;
    for (index = 0; index < sizeof(kinds) / sizeof(kinds[0]); ++index)
    {
        tkui_widget_state state;
        /* The common kernel clears all fields regardless of the contents of the selected block. */
        memset(&state, 0xA5, sizeof(state));
        tkui_widget_state_init(&state, NULL, NULL, kinds[index], 17);
        require(state.tool_bar.overflow == TKUI_TOOL_BAR_OVERFLOW_AS_NEEDED,
                "toolbar commands start with automatic overflow");
        require(!state.tool_bar.hidden && !state.tool_bar.separator && !state.tool_bar.internal &&
                    !state.tool_bar.overflow_count && !state.tool_bar.layout_signature,
                "toolbar starts without hidden commands, separators or stale layout");
        require(!state.tool_bar.overflow_button_id && !state.tool_bar.overflow_menu_id &&
                    !state.tool_bar.focus_id,
                "toolbar does not retain backend child IDs before publication");
    }
}

/**
 * @brief Checks the common defaults of buttons, number types and images without window resources.
 * @return Returns nothing; logging errors in classification and initial properties.
 */
static void test_button_defaults(void)
{
    const tkui_widget_kind kinds[] = { TKUI_BUTTON,           TKUI_REPEAT_BUTTON,
                                       TKUI_HYPERLINK_BUTTON, TKUI_DROP_DOWN_BUTTON,
                                       TKUI_SPLIT_BUTTON,     TKUI_TOGGLE_SPLIT_BUTTON,
                                       TKUI_TOGGLE_BUTTON };
    size_t index;
    for (index = 0; index < sizeof(kinds) / sizeof(kinds[0]); ++index)
    {
        tkui_widget_state state;
        tkui_widget_state_init(&state, NULL, NULL, kinds[index], 0);
        /* Common numeric defaults are no longer reset in the native factory. */
        require(state.minimum == 0 && state.maximum == 100 &&
                    state.progress.mode == TKUI_PROGRESS_DETERMINATE && !state.progress.show_text &&
                    !state.progress.stroke_width && !state.progress.phase &&
                    !state.progress.started,
                "numeric and progress defaults belong to the shared state");
        /* The image does not require a backend resource and gets the previous native mode. */
        require(state.picture.size_mode == TKUI_PICTURE_ZOOM && !state.picture.pixels &&
                    !state.picture.width && !state.picture.height,
                "picture defaults belong to the shared state without pixel allocation");
        /* The NumberBox is independent of the system EDIT and gets the only defaults. */
        require(tkui_core_number_is_empty(state.number.value) && state.number.minimum == -DBL_MAX &&
                    state.number.maximum == DBL_MAX && state.number.small_change == 1.0 &&
                    state.number.large_change == 10.0 &&
                    state.number.validation_mode == TKUI_NUMBER_VALIDATION_OVERWRITE &&
                    state.number.spin_placement == TKUI_NUMBER_SPIN_HIDDEN &&
                    !state.number.accepts_expression && !state.number.edit_dirty &&
                    !state.number.submitting && !state.number.wheel &&
                    state.number.hover_part == -1 && state.number.pressed_part == -1,
                "NumberBox defaults belong to the shared numerical model without EDIT resources");
        /* GIF stores the desired state separately from the availability of any SDK timer. */
        require(!state.gif.data && state.gif.speed_percent == 100 && !state.gif.frame_index &&
                    !state.gif.completed_plays && !state.gif.remaining_delay_ms &&
                    !state.gif.remaining_delay_units && !state.gif.playback_finished &&
                    state.gif.requested_playback_state == TKUI_ANIMATION_STOPPED,
                "GIF logical playback defaults do not depend on timers or the decoder");
        /* The logical properties of the Slider are available from the same backend without HWND, strings or capture. */
        require(state.slider.orientation == TKUI_HORIZONTAL &&
                    state.slider.tick_placement == TKUI_SLIDER_TICKS_NONE &&
                    state.slider.single_step == 1 && state.slider.page_step == 10 &&
                    state.slider.tick_interval == 10 && state.slider.tracking &&
                    !state.slider.snap_to_ticks && !state.slider.reversed &&
                    !state.slider.position && !state.slider.dragging &&
                    !state.slider.drag_cancelled && !state.slider.drag_serial,
                "slider defaults and drag flags belong to the shared widget state");
        require(!state.slider.ticks.count && !state.slider.ticks.ticks &&
                    state.slider.ticks.revision == 1,
                "every backend starts with the same empty owned UTF-8 tick model");
        require(!state.menu.items && !state.menu.item_count && state.menu.first_alive == -1 &&
                    state.menu.last_alive == -1 && state.menu.first_root == -1 &&
                    state.menu.last_root == -1,
                "menu topology starts empty in the single shared widget state");
        require(!state.context_menu_id && !state.button_menu_id,
                "menu bindings start empty in the shared state");
        require(tkui_core_button_is_kind(kinds[index]), "every button kind uses the shared model");
        require(state.button.variant ==
                    (kinds[index] == TKUI_BUTTON ? TKUI_BUTTON_PRIMARY : TKUI_BUTTON_SECONDARY),
                "button visual defaults are independent of the platform");
        require(state.button.click_mode ==
                    (kinds[index] == TKUI_REPEAT_BUTTON ? TKUI_CLICK_PRESS : TKUI_CLICK_RELEASE),
                "only RepeatButton activates on press by default");
        require(state.button.repeat_delay_ms == 500 && state.button.repeat_interval_ms == 100,
                "repeat timing defaults are shared by every backend");
        require(state.button.image_placement == TKUI_BUTTON_IMAGE_LEFT &&
                    state.button.image_width == 0 && state.button.image_height == 0 &&
                    state.button.image_gap == 6,
                "image placement defaults are shared without owning pixels");
    }
    require(!tkui_core_button_is_kind(TKUI_KIND_INVALID) && !tkui_core_button_is_kind(TKUI_LABEL) &&
                !tkui_core_button_is_kind(TKUI_CHECKBOX) &&
                !tkui_core_button_is_kind(TKUI_RADIO_BUTTON) &&
                !tkui_core_button_is_kind((tkui_widget_kind)10000),
            "choices and unsupported values are not buttons with command menus");
}

/**
 * @brief Checks the general defaults of Calendar/pickers after memory is filled with trash.
 * @return Returns nothing; checks date to system clock, range, gestures and format.
 */
static void test_calendar_defaults(void)
{
    static const tkui_widget_kind kinds[] = {
        TKUI_CALENDAR, TKUI_CALENDAR_DATE_PICKER, TKUI_DATE_PICKER, TKUI_TIME_PICKER, TKUI_BUTTON
    };
    tkui_widget_state state;
    size_t index;
    for (index = 0; index < sizeof(kinds) / sizeof(*kinds); ++index)
    {
        memset(&state, 0xa5, sizeof(state));
        tkui_widget_state_init(&state, NULL, NULL, kinds[index], 1);
        require(state.calendar.date.year == 1 && state.calendar.date.month == 1 &&
                    state.calendar.date.day == 1 && state.calendar.minimum.year == 1 &&
                    state.calendar.minimum.month == 1 && state.calendar.minimum.day == 1 &&
                    state.calendar.maximum.year == 9999 && state.calendar.maximum.month == 12 &&
                    state.calendar.maximum.day == 31,
                "Calendar starts with a valid deterministic date and full Gregorian range");
        require(state.calendar.year == 1 && state.calendar.month == 1 &&
                    state.calendar.first_day == -1 && state.calendar.today_visible &&
                    state.calendar.view == TKUI_CALENDAR_DAYS && !state.calendar.picker_index,
                "Calendar view defaults do not read locale or system clocks");
        require(state.calendar.hover == -1 && state.calendar.pressed == -1 &&
                    state.calendar.hover_visual == -1 && state.calendar.pressed_visual == -1 &&
                    !state.calendar.wheel,
                "Calendar has no stale pointer targets or wheel remainder");
        require(!state.datetime.has_value && state.datetime.minute_increment == 1 &&
                    !state.datetime.time.hour && !state.datetime.time.minute &&
                    state.datetime.clock == TKUI_CLOCK_12_HOUR &&
                    state.datetime.date_fields == TKUI_DATE_FIELD_ALL,
                "Pickers start empty with one-minute increments and all date fields");
    }
}

/**
 * @brief Checks independent axes, unrestricted and DIP range limits.
 * @return Returns nothing; logs errors in failures without system windows.
 */
static void test_window_limits(void)
{
    tkui_window_limits limits = { 0, 0, 0, 0 };
    int *fields[] = {
        &limits.min_width, &limits.min_height, &limits.max_width, &limits.max_height
    };
    size_t i;
    require(!tkui_core_window_limits_valid(NULL), "NULL limits are invalid");
    require(tkui_core_window_limits_valid(&limits), "zero removes every bound");
    for (i = 0; i < sizeof(fields) / sizeof(fields[0]); ++i)
    {
        *fields[i] = -1;
        require(!tkui_core_window_limits_valid(&limits), "negative bound is invalid on every axis");
        *fields[i] = 16001;
        require(!tkui_core_window_limits_valid(&limits),
                "oversized bound is invalid on every axis");
        *fields[i] = 16000;
        require(tkui_core_window_limits_valid(&limits), "16000 DIP bound is inclusive");
        *fields[i] = 0;
    }
    limits.min_width = 300;
    limits.max_width = 299;
    require(!tkui_core_window_limits_valid(&limits), "inverted width bounds are invalid");
    limits.max_width = 300;
    limits.min_height = 100;
    limits.max_height = 99;
    require(!tkui_core_window_limits_valid(&limits), "height is validated independently");
    limits.max_height = 100;
    require(tkui_core_window_limits_valid(&limits), "fixed client size is supported");
    require(tkui_core_window_limit(1, 0, 0) == 1 && tkui_core_window_limit(1000, 0, 0) == 1000,
            "zero bounds preserve a requested size");
    require(tkui_core_window_limit(299, 300, 500) == 300 &&
                tkui_core_window_limit(400, 300, 500) == 400 &&
                tkui_core_window_limit(501, 300, 500) == 500 &&
                tkui_core_window_limit(16000, 300, 0) == 16000 &&
                tkui_core_window_limit(1, 0, 500) == 1,
            "clamping preserves interior values and supports a single bound");
}

/**
 * @brief Checks for common links, local flags, and disabled data routes.
 * @return Zero for successful verification; one for invariant error.
 */
int main(void)
{
    tkui_widget root, group, first, last;
    tkui_core_tree tree = { read_node, write_links, NULL };
    tkui_core_tree_state snapshot;
    tkui_layout defaults = tkui_layout_default();

    test_window_limits();
    test_data_drag_defaults();
    test_button_defaults();
    test_combo_defaults();
    test_list_defaults();
    test_tree_defaults();
    test_tab_defaults();
    test_toolbar_defaults();
    test_calendar_defaults();
    memset(&root, 0xa5, sizeof(root));
    tkui_widget_state_init(&root.state, NULL, NULL, TKUI_WINDOW, 1);
    tkui_widget_state_init(&group.state, NULL, NULL, TKUI_COLUMN_LAYOUT, 2);
    tkui_widget_state_init(&first.state, NULL, NULL, TKUI_BUTTON, 3);
    tkui_widget_state_init(&last.state, NULL, NULL, TKUI_EDIT_LINE, 4);
    require(root.state.visible && root.state.enabled && !root.state.dead,
            "new node is logically alive without an HWND");
    require(!root.state.binding && !root.state.next_garbage && !root.state.next_window &&
                !root.state.update_depth && !root.state.layout_placed &&
                !root.state.choice_three_state && !root.state.radio_group_id,
            "fresh state has no ownership or stale layout cache");
    require(!root.state.window_limits.min_width && !root.state.window_limits.min_height &&
                !root.state.window_limits.max_width && !root.state.window_limits.max_height,
            "a new window has no requested client limits");
    require(root.state.layout.width == defaults.width &&
                root.state.layout.height == defaults.height &&
                root.state.focus_policy == TKUI_FOCUS_NONE,
            "backend-independent defaults preserve the creation contract");
    /* Unprepared backend data should not leave a failed or active check. */
    require(!root.state.validation.rules_enabled && !root.state.validation.cancelled &&
                !root.state.validation.invalid && !root.state.validation.running &&
                !root.state.validation.form_running &&
                root.state.validation.rule_error == TKUI_TEXT_VALIDATION_ERROR_NONE,
            "fresh state has no validation error or reentry guard");

    require(tkui_core_tree_append(&tree, &root, &group) &&
                tkui_core_tree_append(&tree, &group, &first) &&
                tkui_core_tree_append(&tree, &group, &last),
            "the embedded state can form a tree without platform resources");
    require(root.state.first_child == &group && group.state.parent == &root &&
                group.state.first_child == &first && group.state.last_child == &last &&
                first.state.next == &last,
            "tree operations update the actual component state");
    require(tkui_core_tree_find(&tree, &root, 4) == &last &&
                tkui_core_tree_root(&tree, &last) == &root,
            "ID lookup and ancestry use the shared state");

    group.state.enabled = 0;
    group.state.visible = 0;
    require(!tkui_core_tree_enabled(&tree, &last) &&
                !tkui_core_tree_visible(&tree, &last, NULL, NULL),
            "parent state immediately affects descendants");
    require(tkui_core_tree_find(&tree, &root, 4) == &last,
            "hidden and disabled nodes retain identity");
    last.state.dead = 1;
    require(!tkui_core_tree_find(&tree, &root, 4), "dead nodes are excluded from lookup");
    tkui_widget_state_read_tree(&last.state, &snapshot);
    require(!snapshot.alive && snapshot.enabled && snapshot.visible,
            "local lifetime and local interaction flags remain independent");

    require(tkui_core_tree_detach(&tree, &last, 1), "detachment succeeds before collection");
    require(group.state.last_child == &first && !first.state.next && last.state.parent == &group &&
                !last.state.next,
            "detachment retains ancestry only for deferred cancellation");
    require(tkui_core_tree_next(&tree, &first, &root) == NULL,
            "detached storage is unreachable through the original tree");
    return failures ? 1 : 0;
}
