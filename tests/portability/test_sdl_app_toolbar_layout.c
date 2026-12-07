/** @file test_sdl_app_toolbar_layout.c @brief SDL layout Toolbar and rebound without display. */
#include "../../src/platform/tkui_sdl_app_toolbar_internal.h"
#include "../../src/platform/tkui_sdl_app_text_internal.h"
#include "../tkui_test_hooks.h"
#include <stdio.h>
#include <string.h>

/** @brief The number of violations independent of NDEBUG. */
static int failures;

/** @brief Isolated single SDL tree; no node owns SDK resources. */
typedef struct fixture
{
    tkui_app app;
    tkui_widget window, root, before, toolbar, first, separator, second, button, after;
    int calls, fail_at;
} fixture;

/**
 * @brief Considers the violation regardless of the compilation mode.
 * @param valid Nonzero on success.
 * @param line The line number of the source file.
 * @return Returns nothing; if broken increases failures.
 */
static void check(int valid, int line)
{
    if (!valid)
    {
        fprintf(stderr, "SDL toolbar layout: %d\n", line);
        ++failures;
    }
}

/** @brief Calculates the check once, including in Release. */
#define CHECK(value) check(!!(value), __LINE__)

/**
 * @brief Measures the adjacent sheet and simulates the late failure of the re-layout ScrollView.
 * @param widget Borrowed sheet, not NULL; state does not change.
 * @param width Available width or -1; not used for fixed content.
 * @param vertical Zero for width, non-zero for height.
 * @param extent Required output size in physical pixels.
 * @param context A borrowed fixture on the test stack, not NULL.
 * @return MEMORY in fail_at call, otherwise OK with measure requiring both ScrollView bars.
 */
static tkui_status measure_after(
    const tkui_widget *widget, int width, int vertical, int *extent, void *context)
{
    fixture *value = (fixture *)context;
    (void)widget;
    (void)width;
    (void)vertical;
    ++value->calls;
    if (value->calls == value->fail_at)
    {
        return TKUI_ERROR_MEMORY;
    }
    *extent = 1000;
    return TKUI_OK;
}

/**
 * @brief Initializes the tested panel with offset, separator, and service button.
 * @param value Required storage without living resources; fully cleaned.
 * @param scale DPI scale 1, 1.25 or 2; the physical size of the window is set by the test.
 * @return Returns nothing; the tree borrows only its own fixture fields.
 */
static void initialize(fixture *value, float scale)
{
    memset(value, 0, sizeof(*value));
    tkui_theme_light(&value->app.state.effective_theme);
    tkui_widget_state_init(&value->window.state, &value->app, NULL, TKUI_WINDOW, 1);
    tkui_widget_state_init(&value->root.state, &value->app, &value->window, TKUI_COLUMN_LAYOUT, 2);
    tkui_widget_state_init(&value->before.state, &value->app, &value->root, TKUI_SPACER, 3);
    tkui_widget_state_init(&value->toolbar.state, &value->app, &value->root, TKUI_TOOL_BAR, 4);
    tkui_widget_state_init(&value->first.state, &value->app, &value->toolbar, TKUI_BUTTON, 5);
    tkui_widget_state_init(&value->separator.state, &value->app, &value->toolbar, TKUI_SPACER, 6);
    tkui_widget_state_init(
        &value->second.state, &value->app, &value->toolbar, TKUI_TOGGLE_BUTTON, 7);
    tkui_widget_state_init(&value->button.state, &value->app, &value->toolbar, TKUI_BUTTON, 8);
    tkui_widget_state_init(&value->after.state, &value->app, &value->root, TKUI_LABEL, 9);
    value->window.state.first_child = &value->root;
    value->root.state.first_child = &value->before;
    value->before.state.next = &value->toolbar;
    value->toolbar.state.next = &value->after;
    value->toolbar.state.first_child = &value->first;
    value->first.state.next = &value->separator;
    value->separator.state.next = &value->second;
    value->second.state.next = &value->button;
    value->root.state.layout.padding = 7;
    value->root.state.layout.gap = 3;
    value->before.state.layout.height = 13;
    value->toolbar.state.layout.width = TKUI_FILL;
    value->toolbar.state.layout.padding = 4;
    value->toolbar.state.layout.gap = 2;
    value->first.state.layout.width = 40;
    value->first.state.layout.height = 24;
    value->separator.state.layout.width = 9;
    value->separator.state.layout.height = TKUI_FILL;
    value->separator.state.tool_bar.separator = 1;
    value->second.state.layout.width = 50;
    value->second.state.layout.height = 60;
    value->button.state.layout.width = 20;
    value->button.state.layout.height = 24;
    value->button.state.tool_bar.internal = 1;
    value->toolbar.state.tool_bar.overflow_button_id = value->button.state.id;
    value->after.state.layout.width = 1;
    value->after.state.layout.height = 1;
    value->window.size.display_scale = scale;
    value->window.size.pixel_width = 300;
    value->window.size.pixel_height = 600;
}

/**
 * @brief Checks full measure/arrange when changing width, policy, DPI and explicit padding.
 * @param scale DPI scale 1, 1.25 or 2.
 * @return It returns nothing; SDK, fonts, and memory are not needed.
 */
static void layout_cases(float scale)
{
    fixture value;
    int width, natural;
    int previous_height = 0;
    initialize(&value, scale);
    /* Both sides of the overflow boundary are checked after the previous narrow layout. */
    for (width = 0; width <= 300; ++width)
    {
        const tkui_widget_state *bar = &value.toolbar.state;
        const tkui_widget *child;
        value.window.size.pixel_width = width;
        CHECK(tkui_sdl_app_layout(&value.window) == TKUI_OK);
        CHECK(bar->desired_h ==
              tkui_sdl_app_px(&value.window, 60) + 2 * tkui_sdl_app_px(&value.window, 4));
        CHECK(!previous_height || previous_height == bar->desired_h);
        previous_height = bar->desired_h;
        CHECK(value.first.state.visible && value.second.state.visible);
        for (child = bar->first_child; child; child = child->state.next)
        {
            if (child->state.layout_placed)
            {
                CHECK(child->state.layout_bounds.left >= bar->layout_bounds.left);
                CHECK(child->state.layout_bounds.right <= bar->layout_bounds.right);
                CHECK(child->state.layout_bounds.top >= bar->layout_bounds.top);
                CHECK(child->state.layout_bounds.bottom <= bar->layout_bounds.bottom);
                CHECK(!child->state.tool_bar.hidden);
            }
            CHECK(tkui_core_tree_visible(&tkui_sdl_app_tree, child, NULL, NULL) ==
                  !child->state.tool_bar.hidden);
        }
        CHECK(tkui_sdl_app_toolbar_width(&value.window, &value.toolbar, &natural) == TKUI_OK);
        CHECK(natural == tkui_sdl_app_px(&value.window, 40) + tkui_sdl_app_px(&value.window, 9) +
                             tkui_sdl_app_px(&value.window, 50) +
                             2 * tkui_sdl_app_px(&value.window, 2));
    }
    CHECK(value.first.state.layout_bounds.left ==
          value.toolbar.state.layout_bounds.left + tkui_sdl_app_px(&value.window, 4));
    CHECK(value.first.state.layout_bounds.top > value.toolbar.state.layout_bounds.top);
    CHECK(!value.button.state.layout_placed && !value.separator.state.tool_bar.hidden);
    value.second.state.tool_bar.overflow = TKUI_TOOL_BAR_OVERFLOW_ALWAYS;
    CHECK(tkui_sdl_app_layout(&value.window) == TKUI_OK);
    CHECK(value.toolbar.state.tool_bar.overflow_count == 1);
    CHECK(value.button.state.layout_placed && value.second.state.tool_bar.hidden);
    CHECK(value.separator.state.tool_bar.hidden);
    CHECK(tkui_sdl_app_toolbar_width(&value.window, &value.toolbar, &natural) == TKUI_OK);
    CHECK(natural == tkui_sdl_app_px(&value.window, 40) + tkui_sdl_app_px(&value.window, 20) +
                         tkui_sdl_app_px(&value.window, 2));
    value.toolbar.state.style.override_mask = TKUI_STYLE_PADDING;
    value.toolbar.state.style.padding = 11;
    value.toolbar.state.layout.width = TKUI_AUTO;
    CHECK(tkui_sdl_app_layout(&value.window) == TKUI_OK);
    CHECK(value.toolbar.state.desired_w == natural + 2 * tkui_sdl_app_px(&value.window, 11));
    CHECK(value.toolbar.state.desired_h ==
          tkui_sdl_app_px(&value.window, 60) + 2 * tkui_sdl_app_px(&value.window, 11));
    value.second.state.visible = 0;
    CHECK(tkui_sdl_app_layout(&value.window) == TKUI_OK);
    CHECK(value.toolbar.state.tool_bar.overflow_count == 0);
    CHECK(value.toolbar.state.desired_h ==
          tkui_sdl_app_px(&value.window, 32) + 2 * tkui_sdl_app_px(&value.window, 11));
    /* ScrollView can move the panel beyond the top/left edge of the window. */
    value.toolbar.state.layout_bounds.left = -100;
    value.toolbar.state.layout_bounds.right = 200;
    value.toolbar.state.layout_bounds.top = -30;
    value.toolbar.state.layout_bounds.bottom = 70;
    tkui_sdl_app_toolbar_arrange(&value.window, &value.toolbar, 1);
    CHECK(value.first.state.layout_bounds.left == -100 + tkui_sdl_app_px(&value.window, 11));
    CHECK(value.first.state.layout_bounds.top >= -30);
    /* An empty tree before creating a service button does not require special resources. */
    value.toolbar.state.first_child = NULL;
    CHECK(tkui_sdl_app_toolbar_width(&value.window, &value.toolbar, &natural) == TKUI_OK);
    CHECK(natural == 0);
    tkui_sdl_app_toolbar_arrange(&value.window, &value.toolbar, 1);
    CHECK(value.toolbar.state.tool_bar.overflow_count == 0);
}

/**
 * @brief Checks the Toolbar rebound after first arrange and late repass failure.
 * @return Returns nothing; the synthetic window does not own system resources.
 */
static void rollback_cases(void)
{
    fixture value;
    tkui_tool_bar_state before[5];
    tkui_core_rect bounds[5];
    tkui_widget *nodes[5];
    int index;
    initialize(&value, 1);
    CHECK(tkui_sdl_app_layout(&value.window) == TKUI_OK);
    value.root.state.kind = TKUI_SCROLL_VIEW;
    value.root.scroll.axes = 3;
    value.after.state.layout.width = TKUI_AUTO;
    value.after.state.layout.height = TKUI_AUTO;
    value.after.measure = measure_after;
    value.after.measure_context = &value;
    value.first.state.tool_bar.overflow = TKUI_TOOL_BAR_OVERFLOW_ALWAYS;
    nodes[0] = &value.toolbar;
    nodes[1] = &value.first;
    nodes[2] = &value.separator;
    nodes[3] = &value.second;
    nodes[4] = &value.button;
    for (index = 0; index < 5; ++index)
    {
        before[index] = nodes[index]->state.tool_bar;
        bounds[index] = nodes[index]->state.layout_bounds;
    }
    value.fail_at = 3;
    CHECK(tkui_sdl_app_text_relayout_atomic(&value.window) == TKUI_ERROR_MEMORY);
    CHECK(value.calls == 3);
    for (index = 0; index < 5; ++index)
    {
        CHECK(!memcmp(&before[index], &nodes[index]->state.tool_bar, sizeof(before[index])));
        CHECK(!memcmp(&bounds[index], &nodes[index]->state.layout_bounds, sizeof(bounds[index])));
    }
    value.fail_at = 0;
    CHECK(tkui_sdl_app_text_relayout_atomic(&value.window) == TKUI_OK);
    CHECK(value.first.state.tool_bar.hidden);
    CHECK(value.toolbar.state.tool_bar.overflow_count >= 1);
}

/**
 * @brief Runs SDL checks of the Toolbar layout without display and fonts.
 * @return 0 if all tests are successful, otherwise 1.
 */
int main(void)
{
    /* The layout calculation should remain functional when all new TUI allocations are rejected. */
    tkui_test_fail_allocations_after(0);
    layout_cases(1);
    layout_cases(1.25f);
    layout_cases(2);
    tkui_test_reset_allocations();
    rollback_cases();
    CHECK(tkui_test_live_allocations() == 0);
    return failures ? 1 : 0;
}
