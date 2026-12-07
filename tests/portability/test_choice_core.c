/** @file test_choice_core.c @brief Tests of the models of the marks and radio groups without a window system. */
#include <tactik/core/tkui_choice.h>
#include <stdio.h>
#include <string.h>

/** @brief The minimal backend uses the same embedded state as Windows. */
struct tkui_widget
{
    tkui_widget_state state;
    int presentation;
};

/** @brief Monitoring the redraw log; user events are not included. */
typedef struct choice_trace
{
    tkui_widget_id changed[16];
    int count;
} choice_trace;

/** @brief Accumulated violations of the test contract. */
static int failures;

/**
 * @brief Logs the error without interrupting independent checks.
 * @param condition Nonzero on success.
 * @param message Borrowed check description; not NULL.
 * @return Returns nothing; on error increases failures.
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
 * @brief Reads the actual state of the tree without platform handles.
 * @param node Borrowed test tkui_widget; not NULL.
 * @param snapshot Full exit is mandatory.
 * @param context Unused. May be NULL.
 * @return It returns nothing; the links remain with the backend.
 */
static void read_tree(const void *node, tkui_core_tree_state *snapshot, void *context)
{
    const tkui_widget *widget = (const tkui_widget *)node;
    (void)context;
    tkui_widget_state_read_tree(&widget->state, snapshot);
}

/**
 * @brief Writes the common relationships to a single component model.
 * @param node Modifiable test tkui_widget; not NULL.
 * @param links Borrowed full snapshot of new connections; not NULL.
 * @param context Unused. May be NULL.
 * @return Returns nothing; no changes to the marks.
 */
static void write_tree(void *node, const tkui_core_tree_links *links, void *context)
{
    tkui_widget *widget = (tkui_widget *)node;
    (void)context;
    tkui_widget_state_write_links(&widget->state, links);
}

/**
 * @brief Provides the model with a real test component record.
 * @param node Borrowed test tkui_widget; not NULL.
 * @param context Unused. May be NULL.
 * @return Borrowing a changeable state without copying.
 */
static tkui_widget_state *read_state(void *node, void *context)
{
    tkui_widget *widget = (tkui_widget *)node;
    (void)context;
    return &widget->state;
}

/**
 * @brief Simulates the logical tree division by backend physical domains.
 * @param candidate Borrowed candidate; not NULL.
 * @param origin Borrowed source component; not NULL.
 * @param context Unused. May be NULL.
 * @return 1 for the same display area; otherwise 0.
 */
static int eligible(void *candidate, void *origin, void *context)
{
    (void)context;
    return ((tkui_widget *)candidate)->presentation == ((tkui_widget *)origin)->presentation;
}

/**
 * @brief Remembers the order of registration of redrawing after model change.
 * @param node Borrowed modified component; not NULL.
 * @param context Borrowed choice_trace; not NULL, sufficient capacity for script.
 * @return It does not return anything; it does not trigger events or change the tree.
 */
static void changed(void *node, void *context)
{
    choice_trace *trace = (choice_trace *)context;
    const tkui_widget *widget = (const tkui_widget *)node;
    if (trace->count < (int)(sizeof(trace->changed) / sizeof(trace->changed[0])))
    {
        trace->changed[trace->count++] = widget->state.id;
    }
    else
    {
        require(0, "redraw trace capacity");
    }
}

/** @brief Common test backend connections do not require a separate tree. */
static const tkui_core_tree tree = { read_tree, write_tree, NULL };

/**
 * @brief Creates a live independent component for the test model.
 * @param kind The type of component.
 * @param id A constant non-zero test number.
 * @return The value of the component with a zero check mark and Tab enabled.
 */
static tkui_widget make_widget(tkui_widget_kind kind, tkui_widget_id id)
{
    tkui_widget widget;
    memset(&widget, 0, sizeof(widget));
    tkui_widget_state_init(&widget.state, NULL, NULL, kind, id);
    widget.state.focus_policy = TKUI_FOCUS_STRONG;
    return widget;
}

/**
 * @brief Checks for loops, third state prohibition, and atomicity of incorrect setup.
 * @return Returns nothing; errors are written to failures.
 */
static void test_local_state(void)
{
    const tkui_widget_kind kinds[] = {
        TKUI_CHECKBOX, TKUI_TOGGLE_BUTTON, TKUI_TOGGLE_SPLIT_BUTTON, TKUI_TOGGLE_SWITCH
    };
    size_t index;
    for (index = 0; index < sizeof(kinds) / sizeof(kinds[0]); ++index)
    {
        tkui_widget widget = make_widget(kinds[index], 1);
        require(tkui_core_choice_checkable(kinds[index]), "toggle kind supports checked state");
        require(tkui_core_choice_advance(&widget.state) && widget.state.checked == TKUI_CHECKED,
                "two-state toggle selects");
        require(tkui_core_choice_advance(&widget.state) && widget.state.checked == TKUI_UNCHECKED,
                "two-state toggle deselects");
        if (kinds[index] == TKUI_CHECKBOX || kinds[index] == TKUI_TOGGLE_BUTTON)
        {
            require(!tkui_core_choice_set_state(&widget.state, TKUI_INDETERMINATE) &&
                        widget.state.checked == TKUI_UNCHECKED,
                    "disabled third state is rejected atomically");
            require(tkui_core_choice_set_three_state(&widget.state, -1),
                    "nonzero enables third state");
            tkui_core_choice_advance(&widget.state);
            tkui_core_choice_advance(&widget.state);
            require(widget.state.checked == TKUI_INDETERMINATE, "third state follows checked");
            tkui_core_choice_advance(&widget.state);
            require(widget.state.checked == TKUI_UNCHECKED, "third state wraps to unchecked");
            require(tkui_core_choice_set_state(&widget.state, TKUI_INDETERMINATE),
                    "explicit partial state accepted");
            require(!tkui_core_choice_set_state(&widget.state, (tkui_check_state)-1) &&
                        widget.state.checked == TKUI_INDETERMINATE,
                    "negative state rejected without mutation");
            require(!tkui_core_choice_set_state(&widget.state, (tkui_check_state)3) &&
                        widget.state.checked == TKUI_INDETERMINATE,
                    "unknown state rejected without mutation");
            require(tkui_core_choice_set_three_state(&widget.state, 0) &&
                        widget.state.checked == TKUI_UNCHECKED && !widget.state.choice_three_state,
                    "disabling third state clears partial mark");
        }
        else
        {
            require(!tkui_core_choice_set_three_state(&widget.state, 1),
                    "switch and split do not acquire third state");
            require(!tkui_core_choice_set_state(&widget.state, TKUI_CHECKED),
                    "full-state setter is restricted to checkbox and toggle button");
        }
    }
    {
        tkui_widget radio = make_widget(TKUI_RADIO_BUTTON, 1);
        tkui_widget label = make_widget(TKUI_LABEL, 2);
        require(!tkui_core_choice_advance(&radio.state) && !radio.state.checked,
                "radio cannot toggle itself off through advance");
        require(!tkui_core_choice_checkable(TKUI_LABEL) &&
                    !tkui_core_choice_set_three_state(&label.state, 1) &&
                    !tkui_core_choice_set_state(&label.state, TKUI_CHECKED) &&
                    !tkui_core_choice_advance(&label.state),
                "passive node rejects check model operations");
        require(!tkui_core_choice_set_three_state(NULL, 1) &&
                    !tkui_core_choice_set_state(NULL, TKUI_CHECKED) &&
                    !tkui_core_choice_advance(NULL),
                "null local state is rejected");
    }
}

/**
 * @brief Checks the group area, unhidden selection, and change order.
 * @return Returns nothing; errors are written to failures.
 */
static void test_groups(void)
{
    tkui_widget root = make_widget(TKUI_WINDOW, 1);
    tkui_widget other_root = make_widget(TKUI_WINDOW, 2);
    tkui_widget left = make_widget(TKUI_COLUMN_LAYOUT, 3);
    tkui_widget right = make_widget(TKUI_ROW_LAYOUT, 4);
    tkui_widget first = make_widget(TKUI_RADIO_BUTTON, 5);
    tkui_widget second = make_widget(TKUI_RADIO_BUTTON, 6);
    tkui_widget third = make_widget(TKUI_RADIO_BUTTON, 7);
    tkui_widget foreign = make_widget(TKUI_RADIO_BUTTON, 8);
    tkui_widget checkbox = make_widget(TKUI_CHECKBOX, 9);
    choice_trace trace = { { 0 }, 0 };
    tkui_core_choice choice = { &tree, read_state, eligible, changed, &trace };

    require(tkui_core_tree_append(&tree, &root, &left) &&
                tkui_core_tree_append(&tree, &root, &right) &&
                tkui_core_tree_append(&tree, &left, &first) &&
                tkui_core_tree_append(&tree, &left, &second) &&
                tkui_core_tree_append(&tree, &right, &third) &&
                tkui_core_tree_append(&tree, &other_root, &foreign) &&
                tkui_core_tree_append(&tree, &left, &checkbox),
            "group fixture uses real embedded links");
    require(tkui_core_choice_radio_matches(&choice, &second, &first) &&
                !tkui_core_choice_radio_matches(&choice, &third, &first),
            "implicit group is limited to siblings");
    first.state.checked = TKUI_CHECKED;
    second.state.checked = TKUI_CHECKED;
    third.state.checked = TKUI_CHECKED;
    require(tkui_core_choice_set_checked(&choice, &first, 7), "nonzero selects radio");
    require(first.state.checked && !second.state.checked && third.state.checked &&
                trace.count == 1 && trace.changed[0] == second.state.id,
            "already-selected radio repairs peers without redundant redraw");

    first.state.radio_group_id = 11;
    second.state.radio_group_id = 11;
    third.state.radio_group_id = 11;
    foreign.state.radio_group_id = 11;
    checkbox.state.radio_group_id = 11;
    second.state.checked = TKUI_CHECKED;
    foreign.state.checked = TKUI_CHECKED;
    checkbox.state.checked = TKUI_CHECKED;
    third.state.enabled = 0;
    right.state.visible = 0;
    trace.count = 0;
    require(tkui_core_choice_radio_matches(&choice, &third, &first) &&
                !tkui_core_choice_radio_matches(&choice, &foreign, &first) &&
                !tkui_core_choice_radio_matches(&choice, &checkbox, &first),
            "explicit groups cross layouts, not roots or component kinds");
    tkui_core_choice_set_checked(&choice, &first, 1);
    require(!second.state.checked && !third.state.checked && foreign.state.checked &&
                checkbox.state.checked && trace.count == 2 && trace.changed[0] == second.state.id &&
                trace.changed[1] == third.state.id,
            "hidden disabled peers clear in tree order while another window stays selected");

    trace.count = 0;
    tkui_core_choice_set_checked(&choice, &third, 1);
    require(!first.state.checked && third.state.checked && trace.count == 2 &&
                trace.changed[0] == first.state.id && trace.changed[1] == third.state.id,
            "programmatic hidden selection changes peers before target");
    trace.count = 0;
    tkui_core_choice_set_checked(&choice, &third, 0);
    require(!first.state.checked && !third.state.checked && trace.count == 1,
            "explicit deselection does not select another radio");
    tkui_core_choice_set_three_state(&checkbox.state, 1);
    tkui_core_choice_set_state(&checkbox.state, TKUI_INDETERMINATE);
    tkui_core_choice_set_checked(&choice, &checkbox, 1);
    require(checkbox.state.checked == TKUI_CHECKED, "bool setter replaces partial mark");

    second.state.dead = 1;
    second.state.checked = TKUI_CHECKED;
    require(!tkui_core_choice_set_checked(&choice, &second, 0) && second.state.checked,
            "dead target is not mutated");
    require(!tkui_core_choice_set_checked(&choice, &root, 1) &&
                !tkui_core_choice_set_checked(NULL, &first, 1) &&
                !tkui_core_choice_set_checked(&choice, NULL, 1) &&
                !tkui_core_choice_radio_matches(&choice, NULL, &first),
            "invalid model calls leave state unchanged");
}

/**
 * @brief Checks the general selection of Tab and arrows when hiding, grouping and restricting backend.
 * @return Returns nothing; errors are written to failures.
 */
static void test_navigation(void)
{
    tkui_widget root = make_widget(TKUI_WINDOW, 1);
    tkui_widget container = make_widget(TKUI_COLUMN_LAYOUT, 2);
    tkui_widget first = make_widget(TKUI_RADIO_BUTTON, 3);
    tkui_widget second = make_widget(TKUI_RADIO_BUTTON, 4);
    tkui_widget third = make_widget(TKUI_RADIO_BUTTON, 5);
    tkui_widget fourth = make_widget(TKUI_RADIO_BUTTON, 6);
    tkui_core_choice choice = { &tree, read_state, eligible, NULL, NULL };
    require(tkui_core_tree_append(&tree, &root, &first) &&
                tkui_core_tree_append(&tree, &root, &container) &&
                tkui_core_tree_append(&tree, &container, &second) &&
                tkui_core_tree_append(&tree, &root, &third) &&
                tkui_core_tree_append(&tree, &root, &fourth),
            "navigation fixture");
    first.state.radio_group_id = 4;
    second.state.radio_group_id = 4;
    third.state.radio_group_id = 4;
    fourth.state.radio_group_id = 4;
    require(tkui_core_choice_radio_tab(&choice, &third) == &first,
            "empty explicit group uses first available Tab stop");
    tkui_core_choice_set_checked(&choice, &second, 1);
    require(tkui_core_choice_radio_tab(&choice, &first) == &second,
            "selected nested node is sole Tab representative");
    require(tkui_core_choice_radio_next(&choice, &first, 0) == &second &&
                tkui_core_choice_radio_next(&choice, &second, 1) == &first &&
                tkui_core_choice_radio_next(&choice, &fourth, 0) == &first &&
                tkui_core_choice_radio_next(&choice, &first, 1) == &fourth,
            "arrow traversal follows logical order and wraps both directions");
    second.state.focus_policy = TKUI_FOCUS_NONE;
    require(tkui_core_choice_radio_tab(&choice, &first) == &first &&
                tkui_core_choice_radio_next(&choice, &first, 0) == &second,
            "Tab policy does not suppress radio arrow navigation");
    container.state.enabled = 0;
    third.state.visible = 0;
    fourth.presentation = 1;
    require(tkui_core_choice_radio_next(&choice, &first, 0) == &first &&
                tkui_core_choice_radio_next(&choice, &first, 1) == &first,
            "ancestor disable, local hide and backend area restrict navigation");
    first.state.focus_policy = TKUI_FOCUS_CLICK;
    require(!tkui_core_choice_radio_tab(&choice, &first), "no eligible Tab representative");
    first.state.enabled = 0;
    require(!tkui_core_choice_radio_next(&choice, &first, 0), "no eligible arrow target");
    first.state.enabled = 1;
    third.state.visible = 1;
    first.state.radio_group_id = 0;
    third.state.radio_group_id = 0;
    require(tkui_core_choice_radio_next(&choice, &first, 0) == &third,
            "implicit traversal ignores nested and differently grouped radios");
    third.state.radio_group_id = 9;
    require(!tkui_core_choice_radio_matches(&choice, &third, &first),
            "backend can recheck membership after a focus callback regroups its target");
    require(!tkui_core_choice_radio_tab(NULL, &first) &&
                !tkui_core_choice_radio_tab(&choice, NULL) &&
                !tkui_core_choice_radio_next(&choice, &root, 0),
            "invalid navigation input returns no candidate");
}

/**
 * @brief Runs independent checks of common bookmarks, groups, and navigation.
 * @return Zero for success; one for detected breach of contract.
 */
int main(void)
{
    test_local_state();
    test_groups();
    test_navigation();
    return failures ? 1 : 0;
}
