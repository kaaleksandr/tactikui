/** @file test_tab_layout.c @brief TabView width modes, two-way lane and extreme sizes. */
#include <tactik/core/tkui_tab_layout.h>
#include <tactik/core/tkui_tab_visual.h>
#include <limits.h>
#include <stdio.h>
#include <string.h>

static int failures;

/**
 * @brief Record a failed check even when NDEBUG is defined.
 * @param condition Nonzero on success.
 * @param line The number of the row to check.
 * @return No return value. Increments failures if the assertion fails.
 */
static void check(int condition, int line)
{
    if (!condition)
    {
        fprintf(stderr, "tab layout: %d\n", line);
        ++failures;
    }
}

#define CHECK(condition) check(!!(condition), __LINE__)

/** @brief Independent local flags and log of the allowed callback range. */
typedef struct navigation_fixture
{
    unsigned visible, enabled;
    int count;
    int *calls;
} navigation_fixture;

/**
 * @brief Checks the local header flags and the scope of each request.
 * @param context Borrowing navigation_fixture until the search is complete, not NULL.
 * @param index Checked source index 0..count-1.
 * @return 1 for both visible and enabled header, otherwise 0.
 */
static int navigation_available(const void *context, int index)
{
    const navigation_fixture *value = (const navigation_fixture *)context;
    CHECK(index >= 0 && index < value->count);
    ++*value->calls;
    return index >= 0 && index < 5 && (value->visible & value->enabled & (1u << index)) != 0;
}

/**
 * @brief Accepts any valid index for arithmetic check on the upper limit of int.
 * @param context Unused context, NULL allowed.
 * @param index The base index, non-negative and less than INT_MAX.
 * @return 1; the test does not allocate memory or change the model.
 */
static int navigation_any(const void *context, int index)
{
    (void)context;
    CHECK(index >= 0 && index < INT_MAX);
    return 1;
}

/**
 * @brief Tests the focus and transitions of all local combinations of visible/enabled five tabs.
 * @return It returns nothing; navigation does not change state, callback does not get sentinels.
 */
static void navigation_cases(void)
{
    tkui_tab_view_state state = { 0 }, previous;
    int calls = 0, mask, disabled;
    navigation_fixture value = { 0, 0, 5, &calls };
    state.count = 5;
    for (mask = 0; mask < 32; ++mask)
    {
        for (disabled = 0; disabled < 32; ++disabled)
        {
            int indices[5], count = 0, index, position, add;
            value.visible = (unsigned)mask;
            value.enabled = (unsigned)disabled;
            for (index = 0; index < 5; ++index)
            {
                if ((mask & disabled & (1 << index)) != 0)
                {
                    indices[count++] = index;
                }
            }
            for (add = 0; add <= 1; ++add)
            {
                state.add_visible = add;
                state.focus = TKUI_CORE_TAB_NONE;
                previous = state;
                CHECK(tkui_core_tab_focus_target(
                          &state, TKUI_TAB_NAV_HOME, navigation_available, &value) ==
                      (count ? indices[0]
                       : add ? TKUI_CORE_TAB_ADD
                             : TKUI_CORE_TAB_NONE));
                CHECK(tkui_core_tab_focus_target(
                          &state, TKUI_TAB_NAV_END, navigation_available, &value) ==
                      (add     ? TKUI_CORE_TAB_ADD
                       : count ? indices[count - 1]
                               : TKUI_CORE_TAB_NONE));
                CHECK(!memcmp(&state, &previous, sizeof(state)));
                for (position = 0; position < count; ++position)
                {
                    int next = position + 1 < count ? indices[position + 1] : indices[position];
                    int prev = position ? indices[position - 1] : indices[position];
                    state.focus = indices[position];
                    CHECK(tkui_core_tab_focus_target(
                              &state, TKUI_TAB_NAV_NEXT, navigation_available, &value) ==
                          (add && position + 1 == count ? TKUI_CORE_TAB_ADD : next));
                    CHECK(tkui_core_tab_focus_target(
                              &state, TKUI_TAB_NAV_PREVIOUS, navigation_available, &value) == prev);
                    CHECK(tkui_core_tab_next_enabled(
                              5, state.focus, 1, 1, navigation_available, &value) ==
                          indices[(position + 1) % count]);
                    CHECK(tkui_core_tab_next_enabled(
                              5, state.focus, -1, 1, navigation_available, &value) ==
                          indices[(position + count - 1) % count]);
                }
                state.focus = TKUI_CORE_TAB_ADD;
                CHECK(tkui_core_tab_focus_target(
                          &state, TKUI_TAB_NAV_NEXT, navigation_available, &value) ==
                      TKUI_CORE_TAB_ADD);
                CHECK(tkui_core_tab_focus_target(
                          &state, TKUI_TAB_NAV_PREVIOUS, navigation_available, &value) ==
                      (count ? indices[count - 1] : TKUI_CORE_TAB_ADD));
            }
            /* Edge search saves the edge itself when there are no available tabs. */
            CHECK(tkui_core_tab_next_enabled(5, -1, 1, 0, navigation_available, &value) ==
                  (count ? indices[0] : -1));
            CHECK(tkui_core_tab_next_enabled(5, 5, -1, 0, navigation_available, &value) ==
                  (count ? indices[count - 1] : 5));
        }
    }
    CHECK(calls > 0);
    state.count = 0;
    state.focus = TKUI_CORE_TAB_NONE;
    state.add_visible = 0;
    calls = 0;
    CHECK(tkui_core_tab_focus_target(&state, TKUI_TAB_NAV_END, navigation_available, &value) == -1);
    state.add_visible = 1;
    CHECK(tkui_core_tab_focus_target(&state, TKUI_TAB_NAV_HOME, navigation_available, &value) ==
          -2);
    CHECK(!calls);
    CHECK(tkui_core_tab_next_enabled(INT_MAX, INT_MAX, 1, 1, navigation_any, NULL) == 0);
    CHECK(tkui_core_tab_next_enabled(INT_MAX, INT_MAX, -1, 0, navigation_any, NULL) == INT_MAX - 1);
    CHECK(tkui_core_tab_next_enabled(5, INT_MIN, -1, 1, navigation_any, NULL) == -1);
    CHECK(tkui_core_tab_next_enabled(-1, 0, 1, 0, navigation_any, NULL) == -1);
    CHECK(tkui_core_tab_next_enabled(5, 0, 0, 0, navigation_any, NULL) == -1);
    CHECK(tkui_core_tab_next_enabled(5, 0, 1, 0, NULL, NULL) == -1);
    CHECK(tkui_core_tab_focus_target(NULL, TKUI_TAB_NAV_HOME, navigation_any, NULL) == -1);
    CHECK(tkui_core_tab_focus_target(&state, (tkui_tab_navigation)-1, navigation_any, NULL) == -1);
}

/**
 * @brief Checks for header unfolding, prefix overflow, and manual scroll saving.
 * @return Returns nothing; all units are physical pixels.
 */
static void reveal_cases(void)
{
    CHECK(tkui_core_tab_reveal_scroll(40, 100, 400, 50, 60) == 40);
    CHECK(tkui_core_tab_reveal_scroll(80, 100, 400, 20, 60) == 20);
    CHECK(tkui_core_tab_reveal_scroll(40, 100, 400, 160, 60) == 120);
    CHECK(tkui_core_tab_reveal_scroll(40, 100, 400, 20, 160) == 20);
    CHECK(tkui_core_tab_reveal_scroll(20, 100, 400, 20, 160) == 80);
    CHECK(tkui_core_tab_reveal_scroll(INT_MAX, 100, 400, 30, 60) == 30);
    CHECK(tkui_core_tab_reveal_scroll(40, 0, 400, 160, 60) == 220);
    CHECK(tkui_core_tab_reveal_scroll(0, 500, 400, 160, 60) == 0);
    CHECK(tkui_core_tab_reveal_scroll(0, 0, 0, 0, 0) == 0);
    CHECK(tkui_core_tab_reveal_scroll(0, 100, INT_MAX, INT64_MAX - 60, 60) == INT_MAX - 100);
    CHECK(tkui_core_tab_reveal_scroll(40, 100, 400, INT64_MAX, 60) == 40);
    CHECK(tkui_core_tab_reveal_scroll(40, 100, 400, -1, 60) == 40);
    CHECK(tkui_core_tab_reveal_scroll(40, -1, 400, 0, 60) == 40);
    CHECK(tkui_core_tab_reveal_scroll(40, 100, -1, 0, 60) == 40);
    CHECK(tkui_core_tab_reveal_scroll(40, 100, 400, 0, -1) == 40);
    CHECK(tkui_core_tab_reveal_scroll(-1, 100, 400, 0, 60) == -1);
}

/** @brief Borrowing metrics of three headers and a log of two lane passes. */
typedef struct tab_fixture
{
    tkui_tab_view_state state;
    tkui_tab_width_limits limits;
    tkui_tab_header_size items[3];
    int calls, available[2], fail_at;
} tab_fixture;

/**
 * @brief Creates normal physical metrics of three tabs at 100% DPI.
 * @return Recording without own resources and without current gesture.
 */
static tab_fixture fixture(void)
{
    tab_fixture result = { 0 };
    int index;
    result.state.count = 3;
    result.state.current = 0;
    result.limits.minimum = 96;
    result.limits.equal_maximum = 240;
    result.limits.maximum = 280;
    result.limits.compact = 48;
    result.limits.icon_gap = 8;
    result.limits.close = 28;
    for (index = 0; index < 3; ++index)
    {
        result.items[index].text_width = 50;
        result.items[index].icon_width = 20;
        result.items[index].font_height = 20;
        result.items[index].padding = 8;
        result.items[index].visible = 1;
        result.items[index].closable = 1;
        result.items[index].has_icon = 1;
    }
    return result;
}

/**
 * @brief Sums the real rules of the three headers and sets the requested viewport.
 * @param context Required tab_fixture, borrowed until the end of the layout.
 * @param available A non-negative width in physical pixels.
 * @return Full width with saturation or -1 at the set error point.
 */
static int total_width(void *context, int available)
{
    tab_fixture *value = (tab_fixture *)context;
    int index;
    int64_t total = 0;
    if (value->calls < 2)
    {
        value->available[value->calls] = available;
    }
    ++value->calls;
    if (value->fail_at == value->calls)
    {
        return -1;
    }
    for (index = 0; index < 3; ++index)
    {
        total += tkui_core_tab_header_width(
            &value->state, &value->items[index], &value->limits, index, available);
    }
    return total > INT_MAX ? INT_MAX : (int)total;
}

/**
 * @brief Checks width modes, current compact, hide, DPI and overflow protection.
 * @return Returns nothing; all operations require no fonts or windows.
 */
static void width_cases(void)
{
    tab_fixture value = fixture();
    CHECK(tkui_core_tab_header_width(&value.state, &value.items[0], &value.limits, 0, 600) == 200);
    CHECK(tkui_core_tab_header_width(&value.state, &value.items[0], &value.limits, 0, 900) == 240);
    CHECK(tkui_core_tab_header_width(&value.state, &value.items[0], &value.limits, 0, 0) == 96);
    value.state.width_mode = TKUI_TAB_WIDTH_SIZE_TO_CONTENT;
    CHECK(tkui_core_tab_header_width(&value.state, &value.items[0], &value.limits, 0, 100) == 122);
    value.items[0].closable = 0;
    CHECK(tkui_core_tab_header_width(&value.state, &value.items[0], &value.limits, 0, 100) == 96);
    value.items[0].closable = 1;
    value.state.width_mode = TKUI_TAB_WIDTH_COMPACT;
    CHECK(tkui_core_tab_header_width(&value.state, &value.items[0], &value.limits, 0, 100) == 122);
    CHECK(tkui_core_tab_header_width(&value.state, &value.items[1], &value.limits, 1, 100) == 48);
    CHECK(tkui_core_tab_close_visible(value.state.width_mode, 0, 0, 1));
    CHECK(!tkui_core_tab_close_visible(value.state.width_mode, 0, 1, 1));
    value.items[1].padding = 20;
    CHECK(tkui_core_tab_header_width(&value.state, &value.items[1], &value.limits, 1, 100) == 60);
    value.items[1].font_height = value.items[1].padding = INT_MAX;
    CHECK(tkui_core_tab_header_width(&value.state, &value.items[1], &value.limits, 1, 100) ==
          INT_MAX);
    value.items[0].text_width = value.items[0].icon_width = value.items[0].padding = INT_MAX;
    CHECK(tkui_core_tab_header_width(&value.state, &value.items[0], &value.limits, 0, 100) == 280);
    value.items[0].visible = 0;
    CHECK(tkui_core_tab_header_width(&value.state, &value.items[0], &value.limits, 0, 100) == 0);
    CHECK(tkui_core_tab_header_width(NULL, &value.items[0], &value.limits, 0, 100) == 0);
    value = fixture();
    value.limits.minimum *= 2;
    value.limits.equal_maximum *= 2;
    value.limits.maximum *= 2;
    value.limits.compact *= 2;
    value.limits.icon_gap *= 2;
    value.limits.close *= 2;
    value.items[0].text_width *= 2;
    value.items[0].icon_width *= 2;
    value.items[0].font_height *= 2;
    value.items[0].padding *= 2;
    value.state.width_mode = TKUI_TAB_WIDTH_SIZE_TO_CONTENT;
    CHECK(tkui_core_tab_header_width(&value.state, &value.items[0], &value.limits, 0, 200) == 244);
}

/**
 * @brief Tests the compression of the lane on all compact widths with and without add.
 * @return Returns nothing; arrows do not overlap the viewport, pages remain in bounds.
 */
static void strip_cases(void)
{
    tab_fixture value = fixture();
    tkui_core_rect bounds = { -20, 10, 180, 150 };
    tkui_tab_layout layout;
    int width, add;
    CHECK(tkui_core_tab_layout(&bounds, 40, 32, 8, 1, total_width, &value, &layout) == TKUI_OK);
    CHECK(value.calls == 2 && value.available[0] == 168 && value.available[1] == 104);
    CHECK(layout.overflow && layout.total_width == 288 && layout.strip_height == 40);
    CHECK(layout.viewport.left == 12 && layout.viewport.right == 116);
    CHECK(layout.add.left == 148 && layout.add.right == 180);
    CHECK(layout.previous.right == 12 && layout.next.left == 116);
    CHECK(layout.content.left == -12 && layout.content.right == 172 && layout.content.top == 58 &&
          layout.content.bottom == 142);
    for (add = 0; add <= 1; ++add)
    {
        for (width = 0; width <= 600; ++width)
        {
            value.calls = 0;
            bounds.right = bounds.left + width;
            CHECK(tkui_core_tab_layout(&bounds, 40, 32, 1000, add, total_width, &value, &layout) ==
                  TKUI_OK);
            CHECK(value.calls == (layout.overflow ? 2 : 1));
            CHECK(layout.viewport.left >= bounds.left && layout.viewport.right <= bounds.right &&
                  layout.viewport.left <= layout.viewport.right);
            CHECK(layout.content.left >= bounds.left && layout.content.right <= bounds.right &&
                  layout.content.top >= layout.strip.bottom &&
                  layout.content.bottom <= bounds.bottom);
            if (layout.overflow)
            {
                CHECK(layout.previous.right == layout.viewport.left);
                CHECK(layout.next.left == layout.viewport.right);
            }
        }
    }
    bounds.right = bounds.left + 600;
    value.calls = 0;
    CHECK(tkui_core_tab_layout(&bounds, 40, 32, 8, 1, total_width, &value, &layout) == TKUI_OK);
    CHECK(!layout.overflow && layout.total_width == 567 && value.calls == 1);
}

/**
 * @brief Checks the boundary coordinates and the result saving in case of second pass error.
 * @return Nothing is returned; no narrowing of sizes and negative viewports occur.
 */
static void limit_cases(void)
{
    tab_fixture value = fixture();
    tkui_core_rect bounds = { INT_MIN, INT_MIN, -1, -1 };
    tkui_tab_layout layout, saved;
    CHECK(tkui_core_tab_layout(
              &bounds, INT_MAX, INT_MAX, INT_MAX, 1, total_width, &value, &layout) == TKUI_OK);
    CHECK(layout.viewport.left == INT_MIN && layout.viewport.right == INT_MIN);
    CHECK(layout.content.top == -1 && layout.content.bottom == -1);
    saved = layout;
    bounds.left = 0;
    bounds.top = 0;
    bounds.right = 100;
    bounds.bottom = 80;
    value.calls = 0;
    value.fail_at = 2;
    CHECK(tkui_core_tab_layout(&bounds, 40, 32, 8, 1, total_width, &value, &layout) ==
          TKUI_ERROR_ARGUMENT);
    CHECK(memcmp(&layout, &saved, sizeof(layout)) == 0);
    bounds.left = INT_MIN;
    bounds.right = INT_MAX;
    CHECK(tkui_core_tab_layout(&bounds, 40, 32, 8, 1, total_width, &value, &layout) ==
          TKUI_ERROR_ARGUMENT);
    CHECK(memcmp(&layout, &saved, sizeof(layout)) == 0);
    CHECK(tkui_core_tab_layout(NULL, 40, 32, 8, 1, total_width, &value, &layout) ==
          TKUI_ERROR_ARGUMENT);
}

/**
 * @brief Checks text slots, compact icon, and vertical indentation reduction.
 * @return Returns nothing; font bounds are placed, full bounds are not viewport dependent.
 */
static void header_cases(void)
{
    tkui_tab_header_placement placement = { 0 };
    tkui_tab_header_layout layout, saved;
    placement.bounds.left = -40;
    placement.bounds.top = 7;
    placement.bounds.right = 160;
    placement.bounds.bottom = 39;
    placement.font_height = 24;
    placement.padding = 20;
    placement.show_close = 1;
    placement.has_icon = 1;
    placement.icon_width = 24;
    placement.close_size = 28;
    placement.close_inset = 4;
    placement.icon_gap = 8;
    placement.text_gap = 2;
    CHECK(tkui_core_tab_header_layout(&placement, &layout) == TKUI_OK);
    CHECK(memcmp(&layout.tab, &placement.bounds, sizeof(layout.tab)) == 0);
    CHECK(layout.close.left == 128 && layout.close.right == 156);
    CHECK(layout.close.top == 9 && layout.close.bottom == 37);
    CHECK(layout.icon.left == -20 && layout.icon.right == 4);
    CHECK(layout.icon.top == 11 && layout.icon.bottom == 35);
    CHECK(layout.text.left == 12 && layout.text.right == 126);
    CHECK(layout.text.top == 11 && layout.text.bottom == 35);
    placement.compact = 1;
    CHECK(tkui_core_tab_header_layout(&placement, &layout) == TKUI_OK);
    CHECK(layout.icon.left == 48 && layout.icon.right == 72);
    CHECK(!layout.text.left && !layout.text.top && !layout.text.right && !layout.text.bottom);
    placement.has_icon = 0;
    placement.font_height = 80;
    CHECK(tkui_core_tab_header_layout(&placement, &layout) == TKUI_OK);
    CHECK(layout.text.left == -20 && layout.text.right == 126);
    CHECK(layout.text.top == placement.bounds.top && layout.text.bottom == placement.bounds.bottom);
    CHECK(!layout.icon.left && !layout.icon.right);
    placement.show_close = 0;
    CHECK(tkui_core_tab_header_layout(&placement, &layout) == TKUI_OK);
    CHECK(layout.text.right == 140 && !layout.close.left && !layout.close.right);
    saved = layout;
    placement.has_icon = 1;
    placement.icon_width = INT_MAX;
    placement.bounds.left = INT_MIN;
    placement.bounds.right = INT_MIN + 200;
    CHECK(tkui_core_tab_header_layout(&placement, &layout) == TKUI_ERROR_ARGUMENT);
    CHECK(memcmp(&layout, &saved, sizeof(layout)) == 0);
    placement.icon_width = 20;
    placement.bounds.right = placement.bounds.left;
    placement.compact = 0;
    placement.padding = 0;
    placement.has_icon = 0;
    CHECK(tkui_core_tab_header_layout(&placement, &layout) == TKUI_OK);
    CHECK(layout.text.left == layout.text.right && layout.text.left == INT_MIN);
}

/**
 * @brief Checks the common TabView colors in all presets, explicit styles and HC.
 * @return Returns nothing; the available semantic text maintains a contrast of 4.5:1.
 */
static void palette_cases(void)
{
    tkui_theme theme;
    tkui_style view = { 0 }, item = { 0 };
    int preset, mode, raised, hover, press;
    for (preset = TKUI_THEME_GOLD; preset <= TKUI_THEME_RED; ++preset)
    {
        for (mode = TKUI_THEME_MODE_LIGHT; mode <= TKUI_THEME_MODE_DARK; ++mode)
        {
            CHECK(tkui_theme_resolve_preset(
                      &theme, (tkui_theme_preset)preset, (tkui_theme_mode)mode, 0) == TKUI_OK);
            for (raised = 0; raised <= 1; ++raised)
            {
                tkui_color base = raised ? theme.surface : theme.background;
                for (hover = 0; hover <= 255; hover += 51)
                {
                    for (press = 0; press <= 255; press += 51)
                    {
                        tkui_color fill = tkui_core_tab_fill(&theme, base, 0, 1, hover, press);
                        tkui_color text = tkui_core_tab_text(&theme, &view, &item, fill, 0, 1);
                        CHECK(tkui_color_contrast(text, fill) >= 4.5);
                        CHECK(tkui_color_contrast(tkui_core_focus_color(&theme, fill, 0), fill) >=
                              3.0);
                    }
                }
                CHECK(tkui_core_tab_fill(&theme, base, 0, 0, 255, 255) == base);
                CHECK(tkui_core_tab_text(&theme, &view, &item, base, 0, 0) == theme.muted);
            }
        }
    }
    view.override_mask = item.override_mask = TKUI_STYLE_TEXT;
    view.text = 0x123456;
    item.text = 0x654321;
    CHECK(tkui_core_tab_text(&theme, &view, &item, theme.surface, 0, 1) == item.text);
    item.override_mask = 0;
    CHECK(tkui_core_tab_text(&theme, &view, &item, theme.surface, 0, 1) == view.text);
    CHECK(tkui_core_tab_fill(&theme, theme.surface, 1, 1, 255, 255) == theme.accent);
    CHECK(tkui_core_tab_text(&theme, &view, &item, theme.accent, 1, 1) ==
          tkui_core_contrast_color(&theme, 1, theme.text, theme.accent, 4.5));
}

/**
 * @brief Runs portable checks on navigation, widths, and tab bars.
 * @return 0 on success, otherwise 1.
 */
int main(void)
{
    navigation_cases();
    reveal_cases();
    width_cases();
    strip_cases();
    limit_cases();
    header_cases();
    palette_cases();
    return failures ? 1 : 0;
}
