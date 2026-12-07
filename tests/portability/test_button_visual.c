/** @file test_button_visual.c @brief Common button colors, contrast, custom styles and HC. */
#include <tactik/core/tkui_button_visual.h>
#include <stdio.h>

static int failures;

/**
 * @brief Logs a color contract violation without dependence on NDEBUG.
 * @param condition Nonzero on success.
 * @param expression The borrowed string of the expression; not NULL.
 * @param line Source line number of the check.
 * @return No return value. Increments failures on error.
 */
static void check(int condition, const char *expression, int line)
{
    if (!condition)
    {
        ++failures;
        fprintf(stderr, "%d: %s\n", line, expression);
    }
}

/** @brief Calculates the tested expression once. */
#define CHECK(expression) check((expression) != 0, #expression, __LINE__)

/**
 * @brief Checks all presets, light transitions, options, selection and disabled.
 * @param preset Allow built-in preset.
 * @param mode LIGHT or DARK.
 * @return Returns nothing; checks for available semantic text 4.5:1 and Secondary border 3:1.
 */
static void test_palette(tkui_theme_preset preset, tkui_theme_mode mode)
{
    tkui_theme theme;
    tkui_style style = { 0 };
    tkui_button_appearance appearance = { 0 };
    const int amounts[] = { 0, 128, 255 };
    int variant, selected;
    size_t hover, pressed;
    CHECK(tkui_theme_resolve_preset(&theme, preset, mode, 0) == TKUI_OK);
    appearance.theme = &theme;
    appearance.style = &style;
    appearance.background = theme.background;
    appearance.parent_background = theme.background;
    appearance.enabled = 1;
    for (variant = TKUI_BUTTON_PRIMARY; variant <= TKUI_BUTTON_SUBTLE; ++variant)
    {
        appearance.variant = (tkui_button_variant)variant;
        for (selected = 0; selected <= 1; ++selected)
        {
            appearance.selected = selected;
            for (hover = 0; hover < sizeof(amounts) / sizeof(amounts[0]); ++hover)
            {
                for (pressed = 0; pressed < sizeof(amounts) / sizeof(amounts[0]); ++pressed)
                {
                    tkui_color fill =
                        tkui_core_button_fill(&appearance, amounts[hover], amounts[pressed]);
                    tkui_color text = tkui_core_button_text(&appearance, fill);
                    tkui_color border = tkui_core_button_border(&appearance, fill);
                    tkui_color top = tkui_core_button_top(&appearance, fill, amounts[pressed]);
                    unsigned step;
                    CHECK(tkui_color_contrast(text, fill) >= 4.5);
                    CHECK(tkui_color_contrast(top, 0) >= tkui_color_contrast(fill, 0));
                    /* Check the intermediate lines: one readable end of the transition does not prove the readability
                       of the entire surface. */
                    for (step = 0; step <= 255; ++step)
                    {
                        tkui_color row = tkui_core_color_mix(top, fill, step);
                        CHECK(tkui_color_contrast(text, row) >= 4.5);
                        if (variant == TKUI_BUTTON_SECONDARY)
                        {
                            CHECK(tkui_color_contrast(border, row) >= 3.0);
                        }
                    }
                    if (amounts[pressed] == 255 || variant == TKUI_BUTTON_SUBTLE)
                    {
                        CHECK(top == fill);
                    }
                    if (variant == TKUI_BUTTON_SECONDARY)
                    {
                        CHECK(tkui_color_contrast(border, fill) >= 3.0);
                    }
                }
            }
            appearance.enabled = 0;
            CHECK(tkui_core_button_fill(&appearance, 255, 255) == theme.disabled);
            CHECK(tkui_core_button_text(&appearance, theme.disabled) == theme.muted);
            CHECK(tkui_core_button_top(&appearance, theme.disabled, 0) == theme.disabled);
            appearance.enabled = 1;
        }
    }
}

/**
 * @brief Tests the semantic reference on all transition portions without changing the surface.
 * @param preset Allow built-in preset.
 * @param mode LIGHT or DARK.
 * @return Returns nothing; active text has a contrast of 4.5:1, border is decorative.
 */
static void test_hyperlink_palette(tkui_theme_preset preset, tkui_theme_mode mode)
{
    tkui_theme theme;
    tkui_style style = { 0 };
    tkui_button_appearance appearance = { 0 };
    int hover, pressed;
    CHECK(tkui_theme_resolve_preset(&theme, preset, mode, 0) == TKUI_OK);
    appearance.theme = &theme;
    appearance.style = &style;
    appearance.background = theme.background;
    appearance.enabled = 1;
    for (hover = 0; hover <= 255; hover += 85)
    {
        for (pressed = 0; pressed <= 255; pressed += 85)
        {
            tkui_color text = tkui_core_hyperlink_text(&appearance, hover, pressed);
            CHECK(tkui_color_contrast(text, theme.background) >= 4.5);
            CHECK(tkui_core_hyperlink_border(&appearance) == theme.background);
        }
    }
    appearance.enabled = 0;
    CHECK(tkui_core_hyperlink_text(&appearance, 255, 255) == theme.muted);
    appearance.enabled = 1;
    style.override_mask = TKUI_STYLE_TEXT | TKUI_STYLE_BORDER;
    style.text = 0x123456u;
    style.border = 0x654321u;
    CHECK(tkui_core_hyperlink_text(&appearance, 255, 255) == style.text);
    CHECK(tkui_core_hyperlink_border(&appearance) == style.border);
    appearance.high_contrast = 1;
    CHECK(tkui_core_hyperlink_border(&appearance) == theme.background);
    CHECK(tkui_color_contrast(tkui_core_hyperlink_text(&appearance, 255, 255), theme.background) >=
          4.5);
    appearance.invalid = 1;
    CHECK(tkui_core_hyperlink_border(&appearance) == theme.error);
}

/**
 * @brief Checks the priority of explicit RGB and flat surface in the system HC palette.
 * @return Returns nothing; its own low-contrast colors are only preserved outside HC.
 */
static void test_overrides(void)
{
    tkui_theme theme;
    tkui_style style = { 0 }, defaults = { 0 };
    tkui_button_appearance appearance = { 0 }, system;
    int variant;
    CHECK(tkui_theme_resolve_preset(&theme, TKUI_THEME_GOLD, TKUI_THEME_MODE_LIGHT, 0) == TKUI_OK);
    appearance.theme = &theme;
    appearance.style = &style;
    appearance.background = 0x123456u;
    appearance.parent_background = 0xabcdefu;
    appearance.enabled = 1;
    style.override_mask = TKUI_STYLE_BACKGROUND | TKUI_STYLE_TEXT | TKUI_STYLE_BORDER;
    style.background = 0x123456u;
    style.text = 0x112233u;
    style.border = 0x445566u;
    CHECK(tkui_core_button_fill(&appearance, 0, 0) == style.background);
    CHECK(tkui_core_button_fill(&appearance, 255, 255) == style.background);
    CHECK(tkui_core_button_text(&appearance, style.background) == style.text);
    CHECK(tkui_core_button_border(&appearance, style.background) == style.border);
    CHECK(tkui_core_button_top(&appearance, style.background, 0) == style.background);
    appearance.invalid = 1;
    CHECK(tkui_core_button_border(&appearance, style.background) ==
          tkui_core_validation_border_color(theme.error, style.background, 0));
    appearance.enabled = 0;
    CHECK(tkui_core_button_border(&appearance, theme.disabled) == style.border);
    appearance.invalid = 0;
    appearance.enabled = 1;
    appearance.high_contrast = 1;
    system = appearance;
    system.style = &defaults;
    for (variant = TKUI_BUTTON_PRIMARY; variant <= TKUI_BUTTON_SUBTLE; ++variant)
    {
        tkui_color fill;
        appearance.variant = (tkui_button_variant)variant;
        system.variant = (tkui_button_variant)variant;
        fill = tkui_core_button_fill(&appearance, 128, 128);
        CHECK(fill == tkui_core_button_fill(&system, 128, 128));
        CHECK(tkui_core_button_top(&appearance, fill, 0) == fill);
        CHECK(tkui_core_button_text(&appearance, fill) == tkui_core_button_text(&system, fill));
        CHECK(tkui_core_button_border(&appearance, fill) == tkui_core_button_border(&system, fill));
    }
    appearance.invalid = 1;
    CHECK(tkui_core_button_border(&appearance, theme.surface) == theme.error);
    /* Subtle inherits the background of the ancestor, and its border remains decorative. */
    appearance.high_contrast = 0;
    appearance.invalid = 0;
    appearance.style = &defaults;
    appearance.variant = TKUI_BUTTON_SUBTLE;
    CHECK(tkui_core_button_fill(&appearance, 0, 0) == appearance.parent_background);
    CHECK(tkui_core_button_border(&appearance, appearance.parent_background) ==
          appearance.parent_background);
}

/**
 * @brief Checks RGB rounding, quick blend ends, and volume knob contrast.
 * @return 0 if successful, otherwise 1; SDL and text dependencies are not required.
 */
int main(void)
{
    int preset, mode;
    CHECK(tkui_core_color_mix(0x123456u, 0xabcdefu, 0) == 0x123456u);
    CHECK(tkui_core_color_mix(0x123456u, 0xabcdefu, 255) == 0xabcdefu);
    CHECK(tkui_core_color_mix(0, 0xffffffu, 128) == 0x808080u);
    CHECK(tkui_core_color_mix(0xffffffu, 0, 128) == 0x7f7f7fu);
    CHECK(tkui_core_color_mix(0xaa123456u, 0xbbabcdefu, 0) == 0x123456u);
    CHECK(tkui_core_color_mix(0xaa123456u, 0xbbabcdefu, 255) == 0xabcdefu);
    for (preset = TKUI_THEME_GOLD; preset < TKUI_THEME_PRESET_COUNT; ++preset)
    {
        for (mode = TKUI_THEME_MODE_LIGHT; mode <= TKUI_THEME_MODE_DARK; ++mode)
        {
            test_palette((tkui_theme_preset)preset, (tkui_theme_mode)mode);
            test_hyperlink_palette((tkui_theme_preset)preset, (tkui_theme_mode)mode);
        }
    }
    test_overrides();
    return failures ? 1 : 0;
}
