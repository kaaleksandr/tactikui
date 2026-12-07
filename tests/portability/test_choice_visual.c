/** @file test_choice_visual.c @brief Palettes, contrast, HC and safe geometry Checkbox/Radio. */
#include <tactik/core/tkui_choice_visual.h>
#include <stdio.h>
#include <limits.h>
#include <string.h>

static int failures;

/**
 * @brief Record a failed check even when NDEBUG is defined.
 * @param condition Nonzero on success.
 * @param expression The borrowed text of the checked expression; not NULL.
 * @param line The number of the source check line.
 * @return Returns nothing; outputs diagnostics and increases failures when failure.
 */
static void check(int condition, const char *expression, int line)
{
    if (!condition)
    {
        ++failures;
        fprintf(stderr, "%d: %s\n", line, expression);
    }
}

/** @brief Calculates the expression once with the source row number. */
#define CHECK(expression) check((expression) != 0, #expression, __LINE__)

/**
 * @brief Checks the semantic colors of all presets at end and intermediate states.
 * @return Returns nothing; topics and channels are OS and display independent.
 */
static void test_palettes(void)
{
    tkui_theme theme;
    tkui_style style = { 0 };
    tkui_choice_appearance appearance = { 0 };
    const int amounts[] = { 0, 1, 85, 128, 254, 255 };
    int preset, mode, checked;
    size_t hover, pressed;
    appearance.theme = &theme;
    appearance.style = &style;
    appearance.enabled = 1;
    for (preset = TKUI_THEME_GOLD; preset < TKUI_THEME_PRESET_COUNT; ++preset)
    {
        for (mode = TKUI_THEME_MODE_LIGHT; mode <= TKUI_THEME_MODE_DARK; ++mode)
        {
            CHECK(tkui_theme_resolve_preset(
                      &theme, (tkui_theme_preset)preset, (tkui_theme_mode)mode, 0) == TKUI_OK);
            appearance.background = theme.background;
            for (checked = TKUI_UNCHECKED; checked <= TKUI_INDETERMINATE; ++checked)
            {
                appearance.checked = checked;
                for (hover = 0; hover < sizeof(amounts) / sizeof(amounts[0]); ++hover)
                {
                    for (pressed = 0; pressed < sizeof(amounts) / sizeof(amounts[0]); ++pressed)
                    {
                        tkui_choice_colors colors =
                            tkui_core_choice_colors(&appearance, amounts[hover], amounts[pressed]);
                        tkui_color surface = checked ? appearance.background : colors.fill;
                        CHECK(tkui_color_contrast(colors.text, appearance.background) >= 4.5);
                        CHECK(tkui_color_contrast(colors.mark, colors.fill) >= 4.5);
                        CHECK(tkui_color_contrast(colors.border, surface) >= 3.0);
                        if (!checked)
                        {
                            CHECK(colors.fill == theme.surface);
                        }
                    }
                }
            }
        }
    }
    appearance.enabled = 0;
    {
        tkui_choice_colors colors = tkui_core_choice_colors(&appearance, 255, 255);
        CHECK(colors.fill == theme.disabled && colors.border == theme.muted);
        CHECK(colors.mark == theme.muted && colors.text == theme.muted);
    }
}

/**
 * @brief Checks for apparent colors, priority validation and system HC palette.
 * @return Returns nothing; the expected RGB is set independently of the blending implementation.
 */
static void test_overrides(void)
{
    tkui_theme theme;
    tkui_style style = { 0 };
    tkui_choice_appearance appearance = { 0 };
    tkui_choice_colors colors;
    CHECK(tkui_theme_resolve_preset(&theme, TKUI_THEME_BLUE, TKUI_THEME_MODE_LIGHT, 0) == TKUI_OK);
    appearance.theme = &theme;
    appearance.style = &style;
    appearance.background = 0;
    appearance.enabled = appearance.checked = 1;
    style.override_mask = TKUI_STYLE_TEXT | TKUI_STYLE_BORDER | TKUI_STYLE_BACKGROUND;
    style.text = 0x112233;
    style.border = 0x445566;
    style.background = 0x778899;
    colors = tkui_core_choice_colors(&appearance, 0, 0);
    CHECK(colors.text == style.text && colors.border == style.border);
    appearance.invalid = 1;
    colors = tkui_core_choice_colors(&appearance, 255, 255);
    CHECK(colors.border != style.border);
    CHECK(tkui_color_contrast(colors.border, style.background) >= 3.0);
    theme.background = theme.surface = theme.disabled = 0;
    theme.text = theme.control_border = theme.accent = 0xffffff;
    theme.hover = theme.pressed = 0xffffff;
    theme.accent_text = 0;
    theme.error = 0xffff00;
    theme.muted = 0x808080;
    appearance.high_contrast = 1;
    colors = tkui_core_choice_colors(&appearance, 0, 0);
    CHECK(colors.fill == theme.accent && colors.border == theme.error);
    CHECK(colors.text == theme.text && colors.mark == theme.accent_text);
    appearance.invalid = 0;
    colors = tkui_core_choice_colors(&appearance, 255, 255);
    CHECK(colors.fill == theme.pressed && colors.border == theme.control_border);
    appearance.checked = 0;
    colors = tkui_core_choice_colors(&appearance, 0, 0);
    CHECK(colors.fill == theme.surface && colors.text == theme.text);
    appearance.enabled = 0;
    colors = tkui_core_choice_colors(&appearance, 255, 255);
    CHECK(colors.fill == theme.surface && colors.text == theme.muted);
}

/**
 * @brief Converges a rectangle with independent semi-open coordinates.
 * @param rect Borrowing result; not NULL.
 * @param left The expected left edge in pixels.
 * @param top The expected top edge in pixels.
 * @param right The expected right edge in pixels.
 * @param bottom The expected bottom edge in pixels.
 * @return Returns nothing; the result is unchanged.
 */
static void check_rect(const tkui_core_rect *rect, int left, int top, int right, int bottom)
{
    CHECK(rect->left == left && rect->top == top && rect->right == right && rect->bottom == bottom);
}

/**
 * @brief Checks for compact strings, large font, INT32 borders, aliases, and atomic failures.
 * @return Returns nothing; no memory or font resources are required.
 */
static void test_geometry(void)
{
    tkui_core_rect bounds = { 10, 20, 210, 60 };
    tkui_choice_placement placement, previous;
    CHECK(tkui_core_choice_layout(&bounds, 8, 16, 0, 8, &placement));
    check_rect(&placement.indicator, 18, 32, 34, 48);
    check_rect(&placement.text, 42, 28, 202, 52);
    CHECK(tkui_core_choice_layout(&bounds, 8, 16, 37, 8, &placement));
    check_rect(&placement.indicator, 18, 32, 34, 48);
    check_rect(&placement.text, 42, 21, 202, 59);
    CHECK(tkui_core_choice_layout(&bounds, 100, 18, 37, 8, &placement));
    check_rect(&placement.indicator, 110, 40, 110, 40);
    check_rect(&placement.text, 110, 21, 110, 59);
    bounds.right = 20;
    CHECK(tkui_core_choice_layout(&bounds, 0, 18, 200, 8, &placement));
    check_rect(&placement.indicator, 10, 35, 20, 45);
    check_rect(&placement.text, 20, 20, 20, 60);
    bounds.right = bounds.left;
    bounds.bottom = bounds.top;
    CHECK(tkui_core_choice_layout(&bounds, INT_MAX, INT_MAX, INT_MAX, INT_MAX, &placement));
    check_rect(&placement.text, 10, 20, 10, 20);
    bounds.left = INT32_MIN;
    bounds.right = -1;
    bounds.top = INT32_MAX - 100;
    bounds.bottom = INT32_MAX;
    CHECK(tkui_core_choice_layout(&bounds, 0, 18, 37, 8, &placement));
    check_rect(&placement.indicator, INT32_MIN, INT32_MAX - 59, INT32_MIN + 18, INT32_MAX - 41);
    CHECK(tkui_core_choice_layout(&placement.indicator, 0, 16, 0, 0, &placement));
    previous = placement;
    CHECK(!tkui_core_choice_layout(NULL, 0, 16, 0, 8, &placement));
    CHECK(!tkui_core_choice_layout(&bounds, -1, 16, 0, 8, &placement));
    CHECK(!tkui_core_choice_layout(&bounds, 0, -1, 0, 8, &placement));
    CHECK(!tkui_core_choice_layout(&bounds, 0, 16, -1, 8, &placement));
    CHECK(!tkui_core_choice_layout(&bounds, 0, 16, 0, -1, &placement));
    CHECK(!tkui_core_choice_layout(&bounds, 0, 16, 0, 8, NULL));
    bounds.right = INT32_MAX;
    CHECK(!tkui_core_choice_layout(&bounds, 0, 16, 0, 8, &placement));
    CHECK(!memcmp(&placement, &previous, sizeof(placement)));
}

/**
 * @brief Launches headless checks of the common visual model Checkbox/Radio.
 * @return 0 on success, otherwise 1; system settings are not changed.
 */
int main(void)
{
    test_palettes();
    test_overrides();
    test_geometry();
    return failures ? 1 : 0;
}
