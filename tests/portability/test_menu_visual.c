/** @file test_menu_visual.c @brief Contrast all menu palettes, transitions, styles and HC. */
#include <tactik/core/tkui_menu_visual.h>
#include <stdio.h>

static int failures;

/**
 * @brief Considers the error independently of NDEBUG.
 * @param condition Nonzero on success.
 * @param expression Borrowed expression; not NULL.
 * @param line Source line number of the check.
 * @return Returns nothing; writes diagnostics and increases failures on failure.
 */
static void check(int condition, const char *expression, int line)
{
    if (!condition)
    {
        ++failures;
        fprintf(stderr, "%d: %s\n", line, expression);
    }
}

/** @brief Checks the expression once against the source string. */
#define CHECK(expression) check((expression) != 0, #expression, __LINE__)

/**
 * @brief Checks the contrast of popup/MenuBar text and disabled on all transition portions.
 * @param preset Allow built-in preset.
 * @param mode LIGHT or DARK.
 * @return Returns nothing; no system resources or memory are used.
 */
static void test_palette(tkui_theme_preset preset, tkui_theme_mode mode)
{
    tkui_theme theme;
    tkui_style style = { 0 };
    const int amounts[] = { 0, 1, 85, 128, 254, 255 };
    size_t hover, pressed;
    int selected;
    CHECK(tkui_theme_resolve_preset(&theme, preset, mode, 0) == TKUI_OK);
    for (selected = 0; selected <= 1; ++selected)
    {
        for (hover = 0; hover < sizeof(amounts) / sizeof(amounts[0]); ++hover)
        {
            for (pressed = 0; pressed < sizeof(amounts) / sizeof(amounts[0]); ++pressed)
            {
                tkui_menu_colors colors = tkui_core_menu_colors(
                    &theme, &style, 0, 1, 1, selected, amounts[hover], amounts[pressed]);
                CHECK(colors.background == theme.surface && colors.border == theme.border);
                CHECK(tkui_color_contrast(colors.text, colors.fill) >= 4.5);
                colors = tkui_core_menu_colors(
                    &theme, &style, 0, 1, 0, selected, amounts[hover], amounts[pressed]);
                CHECK(colors.fill == theme.surface && colors.text == theme.muted);
                colors = tkui_core_menu_bar_colors(&theme,
                                                   &style,
                                                   theme.background,
                                                   0,
                                                   1,
                                                   selected,
                                                   amounts[hover],
                                                   amounts[pressed]);
                CHECK(colors.background == theme.background && colors.border == theme.background);
                CHECK(tkui_color_contrast(colors.text, colors.fill) >= 4.5);
                colors = tkui_core_menu_bar_colors(&theme,
                                                   &style,
                                                   theme.background,
                                                   0,
                                                   0,
                                                   selected,
                                                   amounts[hover],
                                                   amounts[pressed]);
                CHECK(colors.fill == theme.background && colors.text == theme.muted);
            }
        }
    }
}

/**
 * @brief Checks independent expected popup/MenuBar colors and style/HC palette priority.
 * @return Returns nothing; does not change the global system settings.
 */
static void test_overrides(void)
{
    tkui_theme theme;
    tkui_style style = { 0 };
    tkui_menu_colors colors;
    CHECK(tkui_theme_resolve_preset(&theme, TKUI_THEME_BLUE, TKUI_THEME_MODE_DARK, 0) == TKUI_OK);
    /* Simple RGB values give a testable, mix-independent rounding of each channel. */
    style.override_mask = TKUI_STYLE_BACKGROUND | TKUI_STYLE_BORDER | TKUI_STYLE_TEXT;
    style.background = 0x000000;
    style.border = 0x010203;
    style.text = 0x040506;
    theme.accent = 0xffffff;
    theme.control_border = 0x000000;
    colors = tkui_core_menu_colors(&theme, &style, 0, 1, 1, 0, 255, 0);
    CHECK(colors.background == 0 && colors.border == 0x010203 && colors.fill == 0x282828);
    CHECK(colors.text == style.text);
    colors = tkui_core_menu_colors(&theme, &style, 0, 1, 1, 1, 0, 255);
    CHECK(colors.fill == 0x242424 && colors.text == style.text);
    colors = tkui_core_menu_colors(&theme, &style, 0, 0, 1, 0, 0, 0);
    CHECK(colors.text != style.text && tkui_color_contrast(colors.text, colors.fill) >= 4.5);
    theme.surface = 0;
    theme.text = 0xffffff;
    theme.accent = 0xffffff;
    theme.accent_text = 0;
    colors = tkui_core_menu_colors(&theme, &style, 1, 1, 1, 0, 0, 0);
    CHECK(colors.background == theme.surface && colors.border == theme.border);
    CHECK(colors.fill == theme.surface && colors.text == theme.text);
    colors = tkui_core_menu_colors(&theme, &style, 1, 1, 1, 1, 0, 0);
    CHECK(colors.fill == theme.accent && colors.text == theme.accent_text);
    colors = tkui_core_menu_colors(&theme, &style, 1, 1, 1, 0, 1, 0);
    CHECK(colors.text == theme.accent_text);
    colors = tkui_core_menu_colors(&theme, &style, 1, 1, 0, 1, 255, 255);
    CHECK(colors.fill == theme.surface && colors.text == theme.muted);
    colors = tkui_core_menu_bar_colors(&theme, &style, 0x101010, 0, 1, 0, 0, 0);
    CHECK(colors.fill == 0x101010 && colors.text == style.text);
    colors = tkui_core_menu_bar_colors(&theme, &style, 0x101010, 0, 1, 1, 0, 0);
    CHECK(colors.fill == 0x282828 && colors.text == style.text);
    theme.pressed = 0xc0c0c0;
    colors = tkui_core_menu_bar_colors(&theme, &style, 0x101010, 0, 1, 1, 255, 255);
    CHECK(colors.fill == theme.pressed && colors.text == style.text);
    colors = tkui_core_menu_bar_colors(&theme, &style, 0, 1, 1, 1, 0, 0);
    CHECK(colors.fill == theme.accent && colors.text == theme.accent_text);
    colors = tkui_core_menu_bar_colors(&theme, &style, 0, 1, 1, 0, 1, 0);
    CHECK(colors.text == theme.accent_text);
    colors = tkui_core_menu_bar_colors(&theme, &style, 0, 1, 0, 1, 255, 255);
    CHECK(colors.fill == 0 && colors.text == theme.muted);
}

/**
 * @brief Runs independent checks of all light/dark presets and overrides.
 * @return 0 on success, otherwise 1; no display required.
 */
int main(void)
{
    int preset;
    for (preset = TKUI_THEME_GOLD; preset < TKUI_THEME_PRESET_COUNT; ++preset)
    {
        test_palette((tkui_theme_preset)preset, TKUI_THEME_MODE_LIGHT);
        test_palette((tkui_theme_preset)preset, TKUI_THEME_MODE_DARK);
    }
    test_overrides();
    return failures ? 1 : 0;
}
