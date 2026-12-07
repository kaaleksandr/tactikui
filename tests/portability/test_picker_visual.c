/** @file test_picker_visual.c @brief Contrast, states and priorities of the pop-up box style. */
#include <tactik/core/tkui_picker_visual.h>
#include <stdio.h>
#include <string.h>

/** @brief The number of violations independent of NDEBUG. */
static int failures;

/**
 * @brief Logs the violation with a line number.
 * @param valid A non-zero value indicates a successful verification.
 * @param line A positive test line number.
 * @return Returns nothing; if broken increases failures.
 */
static void check(int valid, int line)
{
    if (!valid)
    {
        fprintf(stderr, "Picker visual: %d\n", line);
        ++failures;
    }
}

/** @brief Calculates the tested expression once. */
#define CHECK(value) check(!!(value), __LINE__)

/**
 * @brief Checks the contrast of the available field, including fill and intermediate gradients.
 * @param theme Borrowed resolved topic, not NULL.
 * @return Returns nothing; collects all attributes and user surfaces.
 */
static void state_cases(const tkui_theme *theme)
{
    tkui_style style = { 0 };
    tkui_picker_appearance appearance = { 0 };
    static const int fractions[] = { 0, 85, 128, 255 };
    static const tkui_color backgrounds[] = { 0x000000, 0xffffff, 0x777777, 0x446688 };
    tkui_picker_colors colors;
    int flags, surface;
    size_t hover, pressed;
    appearance.theme = theme;
    appearance.style = &style;
    for (surface = -1; surface < 4; ++surface)
    {
        style.override_mask = surface < 0 ? 0 : TKUI_STYLE_BACKGROUND;
        if (surface >= 0)
        {
            style.background = backgrounds[surface];
        }
        for (flags = 0; flags < 16; ++flags)
        {
            appearance.enabled = flags & 1;
            appearance.has_value = flags & 2;
            appearance.open = flags & 4;
            appearance.invalid = flags & 8;
            for (hover = 0; hover < sizeof(fractions) / sizeof(fractions[0]); ++hover)
            {
                for (pressed = 0; pressed < sizeof(fractions) / sizeof(fractions[0]); ++pressed)
                {
                    colors =
                        tkui_core_picker_colors(&appearance, fractions[hover], fractions[pressed]);
                    if (appearance.enabled)
                    {
                        CHECK(tkui_color_contrast(colors.text, colors.fill) >= 4.5);
                        CHECK(tkui_color_contrast(colors.arrow, colors.fill) >= 4.5);
                        CHECK(tkui_color_contrast(colors.border, colors.fill) >= 3.0);
                        if (surface >= 0)
                        {
                            CHECK(colors.fill == backgrounds[surface]);
                        }
                    }
                    else
                    {
                        CHECK(colors.fill == theme->disabled && colors.text == theme->muted &&
                              colors.arrow == theme->muted &&
                              colors.border == theme->control_border);
                    }
                }
            }
        }
    }
}

/**
 * @brief Checks for clear colors, disabled, validation and system priority HC.
 * @param theme Borrowed resolved topic, not NULL.
 * @return Returns nothing; the apparent low contrast is only maintained outside HC.
 */
static void style_cases(const tkui_theme *theme)
{
    tkui_style style = { 0 }, plain = { 0 };
    tkui_picker_appearance appearance = { 0 };
    tkui_picker_colors colors, reference;
    int flags;
    style.override_mask = TKUI_STYLE_BACKGROUND | TKUI_STYLE_TEXT | TKUI_STYLE_BORDER;
    style.background = 0x334455;
    style.text = 0x334456;
    style.border = 0x334457;
    appearance.theme = theme;
    appearance.style = &style;
    appearance.enabled = 1;
    appearance.open = 1;
    colors = tkui_core_picker_colors(&appearance, 128, 255);
    CHECK(colors.fill == style.background && colors.text == style.text &&
          colors.arrow == style.text && colors.border == style.border);
    appearance.invalid = 1;
    colors = tkui_core_picker_colors(&appearance, 128, 255);
    CHECK(colors.border == tkui_core_validation_border_color(theme->error, colors.fill, 0));
    appearance.enabled = 0;
    colors = tkui_core_picker_colors(&appearance, 128, 255);
    CHECK(colors.fill == theme->disabled && colors.text == theme->muted &&
          colors.arrow == theme->muted && colors.border == style.border);
    appearance.high_contrast = 1;
    for (flags = 0; flags < 16; ++flags)
    {
        appearance.enabled = flags & 1;
        appearance.has_value = flags & 2;
        appearance.open = flags & 4;
        appearance.invalid = flags & 8;
        appearance.style = &style;
        colors = tkui_core_picker_colors(&appearance, 85, 128);
        appearance.style = &plain;
        reference = tkui_core_picker_colors(&appearance, 85, 128);
        CHECK(colors.fill == reference.fill && colors.text == reference.text &&
              colors.arrow == reference.arrow && colors.border == reference.border);
    }
}

/**
 * @brief Checks all light and dark presets in the common palette of the drop-down fields.
 * @return Zero for success, one for violation of contrast or style priority.
 */
int main(void)
{
    tkui_theme theme;
    int preset, mode;
    for (preset = 0; preset < TKUI_THEME_PRESET_COUNT; ++preset)
    {
        for (mode = 0; mode < 2; ++mode)
        {
            CHECK(tkui_theme_resolve_preset(&theme,
                                            (tkui_theme_preset)preset,
                                            mode ? TKUI_THEME_MODE_DARK : TKUI_THEME_MODE_LIGHT,
                                            0) == TKUI_OK);
            state_cases(&theme);
            style_cases(&theme);
        }
    }
    return failures ? 1 : 0;
}
