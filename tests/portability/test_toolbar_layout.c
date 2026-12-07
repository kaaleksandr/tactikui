/** @file test_toolbar_layout.c @brief Toolbar overflow, separators and geometry borders. */
#include <tactik/core/tkui_toolbar_layout.h>
#include <tactik/core/tkui_layout.h>
#include <limits.h>
#include <stdio.h>
#include <string.h>

/** @brief Test backend without native resources; has only one state of the node. */
struct tkui_widget
{
    tkui_widget_state state;
};

static int failures;

/**
 * @brief Record a failed check even when NDEBUG is defined.
 * @param condition Nonzero on success.
 * @param line The number of the checked line.
 * @return Returns nothing; reports an error and increases failures.
 */
static void check(int condition, int line)
{
    if (!condition)
    {
        fprintf(stderr, "toolbar layout: %d\n", line);
        ++failures;
    }
}

#define CHECK(condition) check(!!(condition), __LINE__)

/**
 * @brief Provides the unique state of the test node.
 * @param node A live borrowed child, not NULL.
 * @param context Unused context; NULL is allowed.
 * @return Borrowing state until the end of the calculation; tree does not change.
 */
static tkui_widget_state *read_state(tkui_widget *node, void *context)
{
    (void)context;
    return &node->state;
}

/**
 * @brief Creates a panel with four commands and a service button as the first child.
 * @param bar Mandatory output of the panel state, belongs to the calling code.
 * @param children A mandatory array of five nodes, belonging to the calling code.
 * @return Returns nothing; sets the relationships, sizes, and public properties without allocations.
 */
static void fixture(tkui_widget_state *bar, tkui_widget children[5])
{
    int index;
    memset(bar, 0, sizeof(*bar));
    memset(children, 0, 5 * sizeof(*children));
    bar->kind = TKUI_TOOL_BAR;
    bar->first_child = children;
    for (index = 0; index < 5; ++index)
    {
        tkui_widget_state *child = &children[index].state;
        child->id = (tkui_widget_id)(index + 1);
        child->kind = TKUI_BUTTON;
        child->visible = child->enabled = 1;
        child->desired_w = index ? 30 : 20;
        child->desired_h = 20;
        child->next = index < 4 ? &children[index + 1] : NULL;
    }
    children[0].state.tool_bar.internal = 1;
}

/**
 * @brief Checks known transfer limits, NEVER and ALWAYS, centering and layout caption.
 * @return Returns nothing; checks results without replaying the placement algorithm.
 */
static void known_cases(void)
{
    tkui_widget_state bar;
    tkui_widget children[5];
    unsigned signature;
    fixture(&bar, children);
    /* 4 * 30 + 3 * 4 + 2 * 3 = 138: fits evenly without a service button. */
    CHECK(tkui_core_toolbar_arrange(&bar, &children[0].state, read_state, NULL, 138, 40, 3, 4) ==
          TKUI_OK);
    CHECK(bar.tool_bar.overflow_count == 0 && !children[0].state.layout_placed);
    CHECK(children[1].state.layout_bounds.left == 3);
    CHECK(children[1].state.layout_bounds.top == 10);
    CHECK(children[4].state.layout_bounds.right == 135);
    signature = bar.tool_bar.layout_signature;
    CHECK(tkui_core_toolbar_arrange(&bar, &children[0].state, read_state, NULL, 138, 40, 3, 4) ==
          TKUI_OK);
    CHECK(signature == bar.tool_bar.layout_signature);
    CHECK(tkui_core_toolbar_arrange(&bar, &children[0].state, read_state, NULL, 137, 40, 3, 4) ==
          TKUI_OK);
    CHECK(bar.tool_bar.overflow_count == 1 && children[4].state.tool_bar.hidden);
    CHECK(children[0].state.layout_bounds.left == 114);
    CHECK(children[0].state.layout_bounds.right == 134);
    CHECK(signature != bar.tool_bar.layout_signature);
    children[4].state.tool_bar.overflow = TKUI_TOOL_BAR_OVERFLOW_NEVER;
    children[1].state.tool_bar.overflow = TKUI_TOOL_BAR_OVERFLOW_ALWAYS;
    CHECK(tkui_core_toolbar_arrange(&bar, &children[0].state, read_state, NULL, 60, 40, 3, 4) ==
          TKUI_OK);
    CHECK(bar.tool_bar.overflow_count == 3);
    CHECK(!children[4].state.tool_bar.hidden && children[4].state.layout_placed);
    CHECK(children[4].state.layout_bounds.right == 33);
    children[4].state.visible = 0;
    CHECK(tkui_core_toolbar_arrange(&bar, &children[0].state, read_state, NULL, 20, 40, 3, 4) ==
          TKUI_OK);
    CHECK(bar.tool_bar.overflow_count == 3 && !children[4].state.layout_placed);
    CHECK(children[0].state.layout_bounds.left == 3);
    CHECK(children[0].state.layout_bounds.right == 17);
    /* The narrow spot does not allow for a zero-height inner area design. */
    CHECK(tkui_core_toolbar_arrange(&bar, &children[0].state, read_state, NULL, 20, 6, 3, 4) ==
          TKUI_OK);
    CHECK(!children[0].state.layout_placed);
}

/**
 * @brief Checks all widths and combinations of policies/visible of four commands.
 * @return Returns nothing; checks the hide order, clip, centering, and API invariance.
 */
static void exhaustive_cases(void)
{
    int policy, mask, width, index;
    for (policy = 0; policy < 81; ++policy)
    {
        for (mask = 0; mask < 16; ++mask)
        {
            for (width = 0; width <= 160; ++width)
            {
                tkui_widget_state bar;
                tkui_widget children[5];
                int code = policy, count = 0, hidden_seen = 0, previous_right = 0;
                fixture(&bar, children);
                for (index = 1; index < 5; ++index)
                {
                    children[index].state.visible = (mask >> (index - 1)) & 1;
                    children[index].state.tool_bar.overflow = (tkui_tool_bar_overflow)(code % 3);
                    code /= 3;
                }
                CHECK(tkui_core_toolbar_arrange(
                          &bar, &children[0].state, read_state, NULL, width, 40, 3, 4) == TKUI_OK);
                for (index = 1; index < 5; ++index)
                {
                    tkui_widget_state *child = &children[index].state;
                    CHECK(child->visible == ((mask >> (index - 1)) & 1));
                    CHECK(child->desired_w == 30 && child->desired_h == 20);
                    if (!child->visible)
                    {
                        CHECK(!child->layout_placed);
                        continue;
                    }
                    if (child->tool_bar.overflow == TKUI_TOOL_BAR_OVERFLOW_ALWAYS)
                    {
                        CHECK(child->tool_bar.hidden);
                    }
                    if (child->tool_bar.overflow == TKUI_TOOL_BAR_OVERFLOW_NEVER)
                    {
                        CHECK(!child->tool_bar.hidden);
                    }
                    if (child->tool_bar.overflow == TKUI_TOOL_BAR_OVERFLOW_AS_NEEDED)
                    {
                        CHECK(!hidden_seen || child->tool_bar.hidden);
                        hidden_seen |= child->tool_bar.hidden;
                    }
                    count += child->tool_bar.hidden != 0;
                    if (child->layout_placed)
                    {
                        CHECK(!child->tool_bar.hidden);
                        CHECK(child->layout_bounds.left >= 3);
                        CHECK(child->layout_bounds.left >= previous_right);
                        CHECK(child->layout_bounds.right > child->layout_bounds.left);
                        CHECK(child->layout_bounds.right <= width - 3);
                        CHECK(child->layout_bounds.top == 10 && child->layout_bounds.bottom == 30);
                        previous_right = child->layout_bounds.right;
                    }
                }
                CHECK(count == bar.tool_bar.overflow_count);
                CHECK(children[0].state.tool_bar.hidden == (count == 0));
                if (children[0].state.layout_placed)
                {
                    CHECK(count && width > 6);
                    CHECK(children[0].state.layout_bounds.right == width - 3);
                    CHECK(children[0].state.layout_bounds.left >= previous_right);
                }
            }
        }
    }
}

/**
 * @brief Checks for leading, tail, adjacent, and hidden separators between commands.
 * @return Returns nothing; of the several separators, the first visible one between the commands remains.
 */
static void separator_cases(void)
{
    tkui_widget_state bar;
    tkui_widget children[5];
    fixture(&bar, children);
    children[1].state.kind = children[2].state.kind = TKUI_SPACER;
    children[1].state.tool_bar.separator = children[2].state.tool_bar.separator = 1;
    CHECK(tkui_core_toolbar_arrange(&bar, &children[0].state, read_state, NULL, 200, 40, 3, 4) ==
          TKUI_OK);
    CHECK(children[1].state.tool_bar.hidden && children[2].state.tool_bar.hidden);
    fixture(&bar, children);
    children[2].state.kind = children[3].state.kind = TKUI_SPACER;
    children[2].state.tool_bar.separator = children[3].state.tool_bar.separator = 1;
    children[2].state.desired_w = children[3].state.desired_w = 2;
    CHECK(tkui_core_toolbar_arrange(&bar, &children[0].state, read_state, NULL, 200, 40, 3, 4) ==
          TKUI_OK);
    CHECK(!children[2].state.tool_bar.hidden && children[3].state.tool_bar.hidden);
    CHECK(children[2].state.layout_bounds.top == 3 && children[2].state.layout_bounds.bottom == 37);
    CHECK(children[4].state.layout_bounds.left == 43);
    children[2].state.visible = 0;
    CHECK(tkui_core_toolbar_arrange(&bar, &children[0].state, read_state, NULL, 200, 40, 3, 4) ==
          TKUI_OK);
    CHECK(children[2].state.tool_bar.hidden && !children[3].state.tool_bar.hidden);
    children[4].state.tool_bar.overflow = TKUI_TOOL_BAR_OVERFLOW_ALWAYS;
    CHECK(tkui_core_toolbar_arrange(&bar, &children[0].state, read_state, NULL, 200, 40, 3, 4) ==
          TKUI_OK);
    CHECK(bar.tool_bar.overflow_count == 1);
    CHECK(children[2].state.tool_bar.hidden && children[3].state.tool_bar.hidden);
}

/**
 * @brief Checks for size saturation, empty panel and state retention with incorrect arguments.
 * @return Returns nothing; the arithmetic is also checked in the sanitizer build.
 */
static void boundary_cases(void)
{
    tkui_widget_state bar, before;
    tkui_widget children[5], previous[5];
    int index;
    fixture(&bar, children);
    for (index = 0; index < 5; ++index)
    {
        children[index].state.desired_w = INT_MAX;
        children[index].state.desired_h = INT_MAX;
    }
    CHECK(tkui_core_toolbar_arrange(
              &bar, &children[0].state, read_state, NULL, INT_MAX, INT_MAX, INT_MAX, INT_MAX) ==
          TKUI_OK);
    CHECK(bar.tool_bar.overflow_count == 4 && !children[0].state.layout_placed);
    CHECK(tkui_core_toolbar_arrange(
              &bar, &children[0].state, read_state, NULL, INT_MAX, INT_MAX, 0, INT_MAX) == TKUI_OK);
    CHECK(bar.tool_bar.overflow_count == 0);
    CHECK(children[1].state.layout_bounds.right == TKUI_LAYOUT_MAX_EXTENT);
    CHECK(!children[2].state.layout_placed);
    before = bar;
    memcpy(previous, children, sizeof(children));
    CHECK(tkui_core_toolbar_arrange(&bar, &children[0].state, read_state, NULL, -1, 40, 3, 4) ==
          TKUI_ERROR_ARGUMENT);
    CHECK(tkui_core_toolbar_arrange(&bar, &children[0].state, read_state, NULL, 40, -1, 3, 4) ==
          TKUI_ERROR_ARGUMENT);
    CHECK(tkui_core_toolbar_arrange(&bar, &children[0].state, read_state, NULL, 40, 40, -1, 4) ==
          TKUI_ERROR_ARGUMENT);
    CHECK(tkui_core_toolbar_arrange(&bar, &children[0].state, read_state, NULL, 40, 40, 3, -1) ==
          TKUI_ERROR_ARGUMENT);
    CHECK(tkui_core_toolbar_arrange(&bar, &children[0].state, NULL, NULL, 40, 40, 3, 4) ==
          TKUI_ERROR_ARGUMENT);
    CHECK(tkui_core_toolbar_arrange(&bar, NULL, read_state, NULL, 40, 40, 3, 4) ==
          TKUI_ERROR_ARGUMENT);
    CHECK(tkui_core_toolbar_arrange(NULL, &children[0].state, read_state, NULL, 40, 40, 3, 4) ==
          TKUI_ERROR_ARGUMENT);
    CHECK(!memcmp(&before, &bar, sizeof(bar)));
    CHECK(!memcmp(previous, children, sizeof(children)));
    fixture(&bar, children);
    children[0].state.next = NULL;
    CHECK(tkui_core_toolbar_arrange(&bar, &children[0].state, read_state, NULL, 40, 40, 3, 4) ==
          TKUI_OK);
    CHECK(!bar.tool_bar.overflow_count && !children[0].state.layout_placed);
}

/** @brief Measurement log and managed single call failure without memory allocation. */
typedef struct measure_fixture
{
    int calls, ids[5], fail_on, negative;
} measure_fixture;

/**
 * @brief Returns the width of the test child and records the exact order of measurements.
 * @param node A live borrowed child with ID 1..5, not NULL.
 * @param width Mandatory width output; negative intentionally breaks the adapter contract.
 * @param context Borrowed measure_fixture before call end, not NULL.
 * @return MEMORY if fail_on matches the call number; otherwise OK with test width.
 */
static tkui_status measure_width(tkui_widget *node, int *width, void *context)
{
    measure_fixture *measurement = (measure_fixture *)context;
    CHECK(measurement->calls < 5);
    if (measurement->calls < 5)
    {
        measurement->ids[measurement->calls] = (int)node->state.id;
    }
    ++measurement->calls;
    *width = measurement->negative ? -1 : node->state.desired_w;
    return measurement->calls == measurement->fail_on ? TKUI_ERROR_MEMORY : TKUI_OK;
}

/**
 * @brief Checks the natural width independently of previous hidden, DPI and measurement errors.
 * @return Returns nothing; redundant and tail splitters are not passed to the adapter.
 */
static void measurement_cases(void)
{
    tkui_widget_state bar, before;
    tkui_widget children[5], previous[5];
    measure_fixture measurement = { 0 };
    int width = -1, index, failed;
    fixture(&bar, children);
    for (index = 1; index < 5; ++index)
    {
        children[index].state.tool_bar.hidden = 1;
    }
    before = bar;
    memcpy(previous, children, sizeof(children));
    CHECK(tkui_core_toolbar_measure_width(
              &bar, children, read_state, measure_width, &measurement, 4, &width) == TKUI_OK);
    CHECK(width == 132 && measurement.calls == 4);
    CHECK(!memcmp(&before, &bar, sizeof(bar)));
    CHECK(!memcmp(previous, children, sizeof(children)));
    for (index = 0; index < 5; ++index)
    {
        children[index].state.desired_w *= 2;
    }
    memset(&measurement, 0, sizeof(measurement));
    CHECK(tkui_core_toolbar_measure_width(
              &bar, children, read_state, measure_width, &measurement, 8, &width) == TKUI_OK);
    CHECK(width == 264);
    fixture(&bar, children);
    children[2].state.kind = TKUI_SPACER;
    children[2].state.tool_bar.separator = 1;
    children[2].state.desired_w = 2;
    children[4].state.tool_bar.overflow = TKUI_TOOL_BAR_OVERFLOW_ALWAYS;
    memset(&measurement, 0, sizeof(measurement));
    CHECK(tkui_core_toolbar_measure_width(
              &bar, children, read_state, measure_width, &measurement, 4, &width) == TKUI_OK);
    CHECK(width == 94 && measurement.calls == 4);
    CHECK(measurement.ids[0] == 2 && measurement.ids[1] == 3 && measurement.ids[2] == 4 &&
          measurement.ids[3] == 1);
    for (failed = 1; failed <= 4; ++failed)
    {
        memset(&measurement, 0, sizeof(measurement));
        measurement.fail_on = failed;
        width = 345;
        CHECK(tkui_core_toolbar_measure_width(
                  &bar, children, read_state, measure_width, &measurement, 4, &width) ==
              TKUI_ERROR_MEMORY);
        CHECK(width == 345 && measurement.calls == failed);
    }
    memset(&measurement, 0, sizeof(measurement));
    measurement.negative = 1;
    CHECK(tkui_core_toolbar_measure_width(
              &bar, children, read_state, measure_width, &measurement, 4, &width) ==
          TKUI_ERROR_ARGUMENT);
    CHECK(width == 345);
    memset(&measurement, 0, sizeof(measurement));
    children[3].state.visible = 0;
    /* The separator before ALWAYS does not occupy space next to the service button. */
    CHECK(tkui_core_toolbar_measure_width(
              &bar, children, read_state, measure_width, &measurement, 4, &width) == TKUI_OK);
    CHECK(width == 54 && measurement.calls == 2);
    CHECK(measurement.ids[0] == 2 && measurement.ids[1] == 1);
    memset(&measurement, 0, sizeof(measurement));
    CHECK(tkui_core_toolbar_measure_width(
              &bar, NULL, read_state, measure_width, &measurement, 4, &width) == TKUI_OK);
    CHECK(width == 30 && measurement.calls == 1);
    children[1].state.visible = 0;
    children[4].state.visible = 0;
    memset(&measurement, 0, sizeof(measurement));
    CHECK(tkui_core_toolbar_measure_width(
              &bar, children, read_state, measure_width, &measurement, 4, &width) == TKUI_OK);
    CHECK(width == 0 && measurement.calls == 0);
    width = 345;
    CHECK(tkui_core_toolbar_measure_width(
              &bar, children, read_state, measure_width, &measurement, -1, &width) ==
          TKUI_ERROR_ARGUMENT);
    CHECK(tkui_core_toolbar_measure_width(
              NULL, children, read_state, measure_width, &measurement, 4, &width) ==
          TKUI_ERROR_ARGUMENT);
    CHECK(tkui_core_toolbar_measure_width(
              &bar, children, NULL, measure_width, &measurement, 4, &width) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_core_toolbar_measure_width(
              &bar, children, read_state, NULL, &measurement, 4, &width) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_core_toolbar_measure_width(
              &bar, children, read_state, measure_width, &measurement, 4, NULL) ==
          TKUI_ERROR_ARGUMENT);
    CHECK(width == 345 && measurement.calls == 0);
    fixture(&bar, children);
    for (index = 0; index < 5; ++index)
    {
        children[index].state.desired_w = INT_MAX;
    }
    CHECK(tkui_core_toolbar_measure_width(
              &bar, children, read_state, measure_width, &measurement, INT_MAX, &width) == TKUI_OK);
    CHECK(width == TKUI_LAYOUT_MAX_EXTENT);
}

/**
 * @brief Checks the physical separator line, saturation of indents, and extreme coordinates.
 * @return Returns nothing; false arguments save the output, alias allowed.
 */
static void separator_geometry_cases(void)
{
    tkui_core_rect bounds = { 10, 20, 19, 50 };
    tkui_core_rect line, previous;
    CHECK(tkui_core_toolbar_separator(&bounds, 6, 1, &line));
    CHECK(line.left == 14 && line.right == 15 && line.top == 26 && line.bottom == 44);
    CHECK(tkui_core_toolbar_separator(&bounds, INT_MAX, INT_MAX, &line));
    CHECK(line.left == 10 && line.right == 19 && line.top == 30 && line.bottom == 40);
    bounds.left = bounds.right = -20;
    bounds.top = bounds.bottom = -10;
    CHECK(tkui_core_toolbar_separator(&bounds, 6, 1, &line));
    CHECK(!memcmp(&bounds, &line, sizeof(line)));
    bounds.left = bounds.top = INT_MIN;
    bounds.right = bounds.bottom = INT_MAX;
    CHECK(tkui_core_toolbar_separator(&bounds, 6, 1, &line));
    CHECK(line.left == -1 && line.right == 0 && line.top == INT_MIN + 6 &&
          line.bottom == INT_MAX - 6);
    CHECK(tkui_core_toolbar_separator(&bounds, 6, 1, &bounds));
    CHECK(!memcmp(&bounds, &line, sizeof(line)));
    previous = line;
    CHECK(!tkui_core_toolbar_separator(NULL, 6, 1, &line));
    CHECK(!tkui_core_toolbar_separator(&bounds, -1, 1, &line));
    CHECK(!tkui_core_toolbar_separator(&bounds, 6, -1, &line));
    CHECK(!tkui_core_toolbar_separator(&bounds, 6, 1, NULL));
    bounds.right = bounds.left - 1;
    CHECK(!tkui_core_toolbar_separator(&bounds, 6, 1, &line));
    CHECK(!memcmp(&previous, &line, sizeof(line)));
}

/**
 * @brief Runs portable geometry checks, including a separator line without display.
 * @return 0 if all checks are successful, 1 if contract is breached.
 */
int main(void)
{
    known_cases();
    exhaustive_cases();
    separator_cases();
    boundary_cases();
    measurement_cases();
    separator_geometry_cases();
    return failures ? 1 : 0;
}
