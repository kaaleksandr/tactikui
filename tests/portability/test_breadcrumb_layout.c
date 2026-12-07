/** @file test_breadcrumb_layout.c @brief Path wrapping and navigation without GUI. */
#include <tactik/core/tkui_breadcrumb_layout.h>
#include <tactik/core/tkui_breadcrumb_visual.h>
#include <limits.h>
#include <stdio.h>
#include <string.h>

static int failures;

/**
 * @brief Logs the error independently of NDEBUG.
 * @param condition Nonzero on success.
 * @param line The number of the row to check.
 * @return No return value. Increments failures if the assertion fails.
 */
static void check(int condition, int line)
{
    if (!condition)
    {
        fprintf(stderr, "breadcrumb layout: %d\n", line);
        ++failures;
    }
}

#define CHECK(condition) check(!!(condition), __LINE__)

/** @brief Four-point metrics for normal and extremely long paths. */
typedef struct path_metrics
{
    int widths[4];
    int separator;
} path_metrics;

/**
 * @brief Reads metrics, keeping the long prefix without saturation.
 * @param context Borrowed path_metrics, not NULL.
 * @param index Index from 0 to 3.
 * @param width Required output of the point width in pixels.
 * @param left Required prefix output in pixels.
 * @return Returns nothing; does not change data.
 */
static void read_geometry(const void *context, int index, int *width, int64_t *left)
{
    const path_metrics *path = (const path_metrics *)context;
    int previous;
    *width = path->widths[index];
    *left = 0;
    for (previous = 0; previous < index; ++previous)
    {
        *left += (int64_t)path->widths[previous] + path->separator;
    }
}

/**
 * @brief Checks all widths, heights and edges for a path with uneven points.
 * @return Returns nothing; checks for collapse, clipping, and empty area.
 */
static void geometry_cases(void)
{
    path_metrics path = { { 80, 40, 60, 100 }, 16 };
    tkui_breadcrumb_geometry geometry = { 4, 328, 16, 32, read_geometry, &path };
    tkui_breadcrumb_layout layout;
    tkui_core_rect bounds = { -20, 7, 308, 31 }, rect;
    int width, index;
    for (width = 0; width <= 340; ++width)
    {
        bounds.right = bounds.left + width;
        CHECK(tkui_core_breadcrumb_layout(&geometry, &bounds, &layout) == TKUI_OK);
        CHECK(layout.first_visible >= 0 && layout.first_visible < 4);
        if (width >= 328)
        {
            CHECK(layout.first_visible == 0);
        }
        else
        {
            CHECK(layout.first_visible >= 1);
        }
        for (index = -2; index < 5; ++index)
        {
            int visible = tkui_core_breadcrumb_item_rect(&geometry, &layout, index, &rect);
            if (visible)
            {
                CHECK(rect.left >= bounds.left && rect.right <= bounds.right);
                CHECK(rect.top == bounds.top && rect.bottom == bounds.bottom);
                CHECK(rect.right > rect.left);
            }
            if (index >= 0 && index < layout.first_visible)
            {
                CHECK(!visible);
            }
        }
        if (width > 1)
        {
            CHECK(tkui_core_breadcrumb_item_rect(&geometry, &layout, 3, &rect));
        }
    }
    bounds.right = bounds.left + 200;
    CHECK(tkui_core_breadcrumb_layout(&geometry, &bounds, &layout) == TKUI_OK);
    CHECK(layout.first_visible == 3);
    bounds.right = bounds.left + 240;
    CHECK(tkui_core_breadcrumb_layout(&geometry, &bounds, &layout) == TKUI_OK);
    CHECK(layout.first_visible == 2);
    CHECK(tkui_core_breadcrumb_item_rect(&geometry, &layout, 2, &rect));
    CHECK(rect.left == 28 && rect.right == 88);
    CHECK(tkui_core_breadcrumb_item_rect(&geometry, &layout, 3, &rect));
    CHECK(rect.left == 104 && rect.right == 204);
    bounds.bottom = bounds.top;
    CHECK(tkui_core_breadcrumb_layout(&geometry, &bounds, &layout) == TKUI_OK);
    CHECK(!tkui_core_breadcrumb_item_rect(&geometry, &layout, 3, &rect));
}

/**
 * @brief Checks for long prefixes, extreme coordinates, and metric description errors.
 * @return Returns nothing; an error does not change the result.
 */
static void extreme_cases(void)
{
    path_metrics path = { { INT_MAX, INT_MAX, INT_MAX, 100 }, 16 };
    tkui_breadcrumb_geometry geometry = { 4, INT_MAX, 16, 32, read_geometry, &path };
    tkui_breadcrumb_layout layout, saved;
    tkui_core_rect bounds = { INT_MAX - 200, INT_MIN, INT_MAX, INT_MIN + 40 }, rect;
    CHECK(tkui_core_breadcrumb_layout(&geometry, &bounds, &layout) == TKUI_OK);
    CHECK(layout.first_visible == 3);
    CHECK(tkui_core_breadcrumb_item_rect(&geometry, &layout, 3, &rect));
    CHECK(rect.left == INT_MAX - 152 && rect.right == INT_MAX - 52);
    saved = layout;
    geometry.separator = -1;
    CHECK(tkui_core_breadcrumb_layout(&geometry, &bounds, &layout) == TKUI_ERROR_ARGUMENT);
    CHECK(memcmp(&layout, &saved, sizeof(layout)) == 0);
    geometry.separator = 16;
    bounds.left = INT_MIN;
    CHECK(tkui_core_breadcrumb_layout(&geometry, &bounds, &layout) == TKUI_ERROR_ARGUMENT);
    CHECK(memcmp(&layout, &saved, sizeof(layout)) == 0);
    bounds.left = 0;
    geometry.count = 0;
    geometry.read = NULL;
    CHECK(tkui_core_breadcrumb_layout(&geometry, &bounds, &layout) == TKUI_OK);
    CHECK(!tkui_core_breadcrumb_item_rect(&geometry, &layout, 0, &rect));
    CHECK(!tkui_core_breadcrumb_item_rect(NULL, &layout, 0, &rect));
    CHECK(rect.left == 0 && rect.top == 0 && rect.right == 0 && rect.bottom == 0);
    CHECK(tkui_core_breadcrumb_layout(NULL, &bounds, &layout) == TKUI_ERROR_ARGUMENT);
}

/**
 * @brief Checks transitions between the multipoint and visible points, including outdated focus.
 * @return Returns nothing; an empty model does not create an input target.
 */
static void navigation_cases(void)
{
    CHECK(tkui_core_breadcrumb_navigate(4, 2, 3, TKUI_BREADCRUMB_HOME) == -2);
    CHECK(tkui_core_breadcrumb_navigate(4, 2, -2, TKUI_BREADCRUMB_RIGHT) == 2);
    CHECK(tkui_core_breadcrumb_navigate(4, 2, 2, TKUI_BREADCRUMB_LEFT) == -2);
    CHECK(tkui_core_breadcrumb_navigate(4, 2, -2, TKUI_BREADCRUMB_LEFT) == -2);
    CHECK(tkui_core_breadcrumb_navigate(4, 2, 0, TKUI_BREADCRUMB_NORMALIZE) == -2);
    CHECK(tkui_core_breadcrumb_navigate(4, 2, 99, TKUI_BREADCRUMB_NORMALIZE) == 3);
    CHECK(tkui_core_breadcrumb_navigate(4, 2, -1, TKUI_BREADCRUMB_NORMALIZE) == 3);
    CHECK(tkui_core_breadcrumb_navigate(4, 0, -2, TKUI_BREADCRUMB_NORMALIZE) == 0);
    CHECK(tkui_core_breadcrumb_navigate(4, 0, -2, TKUI_BREADCRUMB_RIGHT) == 0);
    CHECK(tkui_core_breadcrumb_navigate(4, 0, 0, TKUI_BREADCRUMB_LEFT) == 0);
    CHECK(tkui_core_breadcrumb_navigate(4, 0, 3, TKUI_BREADCRUMB_RIGHT) == 3);
    CHECK(tkui_core_breadcrumb_navigate(4, 0, 0, TKUI_BREADCRUMB_END) == 3);
    CHECK(tkui_core_breadcrumb_navigate(INT_MAX, 0, INT_MAX - 1, TKUI_BREADCRUMB_RIGHT) ==
          INT_MAX - 1);
    CHECK(tkui_core_breadcrumb_navigate(0, 0, 0, TKUI_BREADCRUMB_END) == -1);
    CHECK(tkui_core_breadcrumb_navigate(4, 4, 0, TKUI_BREADCRUMB_END) == -1);
}

/**
 * @brief Checks the contrast of all presets, clear colors, disabled and HC priority.
 * @return Returns nothing; semantic accessible text maintains a minimum of 4.5:1.
 */
static void palette_cases(void)
{
    tkui_theme theme;
    tkui_style style = { 0 };
    int preset, mode, hover, press;
    for (preset = TKUI_THEME_GOLD; preset <= TKUI_THEME_RED; ++preset)
    {
        for (mode = TKUI_THEME_MODE_LIGHT; mode <= TKUI_THEME_MODE_DARK; ++mode)
        {
            CHECK(tkui_theme_resolve_preset(
                      &theme, (tkui_theme_preset)preset, (tkui_theme_mode)mode, 0) == TKUI_OK);
            for (hover = 0; hover <= 255; hover += 85)
            {
                for (press = 0; press <= 255; press += 85)
                {
                    tkui_breadcrumb_colors colors = tkui_core_breadcrumb_colors(
                        &theme, &style, theme.surface, 0, 1, hover, press);
                    CHECK(tkui_color_contrast(colors.text, colors.fill) >= 4.5);
                }
            }
        }
    }
    style.override_mask = TKUI_STYLE_TEXT | TKUI_STYLE_BORDER;
    style.text = 0x123456;
    style.border = 0x654321;
    {
        tkui_breadcrumb_colors colors =
            tkui_core_breadcrumb_colors(&theme, &style, theme.surface, 0, 1, 255, 255);
        CHECK(colors.text == style.text && colors.border == style.border);
        colors = tkui_core_breadcrumb_colors(&theme, &style, theme.surface, 1, 1, 255, 255);
        CHECK(colors.text == theme.accent_text && colors.fill == theme.accent);
        CHECK(colors.border == colors.fill);
        colors = tkui_core_breadcrumb_colors(&theme, &style, theme.surface, 0, 0, 255, 255);
        CHECK(colors.text == theme.muted && colors.fill == theme.surface);
    }
}

/**
 * @brief Runs portable path geometry checks.
 * @return 0 if all scenarios are successful, otherwise 1.
 */
int main(void)
{
    geometry_cases();
    extreme_cases();
    navigation_cases();
    palette_cases();
    return failures ? 1 : 0;
}
