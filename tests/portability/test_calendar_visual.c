/** @file test_calendar_visual.c @brief Calendar palette, contrast, explicit styles and system HC. */
#include <tactik/core/tkui_calendar_visual.h>
#include <tactik/core/tkui_system.h>
#include <stdio.h>

/** @brief The number of violations independent of NDEBUG. */
static int failures;

/**
 * @brief Logs the violation with the source line number.
 * @param valid Nonzero on success.
 * @param line Source line number of the check.
 * @return No return value. Increments failures if the assertion fails.
 */
static void check(int valid, int line)
{
    if (!valid)
    {
        fprintf(stderr, "Calendar visual: %d\n", line);
        ++failures;
    }
}

/** @brief Calculates the expression once, including Release. */
#define CHECK(value) check(!!(value), __LINE__)

/**
 * @brief Checks all cell attributes and intermediate colors of two common channels.
 * @param theme Borrowing valid topic, not NULL.
 * @param palette Borrowing corresponding palette, not NULL.
 * @return Returns nothing; semantic accessible text is checked for final fill.
 */
static void cell_matrix(const tkui_theme *theme, const tkui_calendar_palette *palette)
{
    static const int amounts[] = { 0, 1, 64, 128, 255 };
    int flags;
    size_t hover, pressed;
    for (flags = 0; flags < 32; ++flags)
    {
        tkui_calendar_cell_visual visual = { 0 };
        visual.available = (flags & 1) != 0;
        visual.selected = (flags & 2) != 0;
        visual.marked = (flags & 4) != 0;
        visual.adjacent = (flags & 8) != 0;
        visual.focused = (flags & 16) != 0;
        for (hover = 0; hover < sizeof(amounts) / sizeof(*amounts); ++hover)
        {
            for (pressed = 0; pressed < sizeof(amounts) / sizeof(*amounts); ++pressed)
            {
                tkui_calendar_cell_colors colors;
                int available = palette->enabled && visual.available;
                visual.hover = amounts[hover];
                visual.pressed = amounts[pressed];
                colors = tkui_core_calendar_cell_colors(theme, palette, &visual);
                if (available)
                {
                    if (palette->custom_text)
                    {
                        CHECK(colors.text == palette->text);
                    }
                    else
                    {
                        CHECK(tkui_color_contrast(colors.text, colors.fill) >= 4.5);
                    }
                    if (visual.focused)
                    {
                        CHECK(colors.border == colors.fill);
                    }
                    if (visual.selected)
                    {
                        CHECK(colors.fill == palette->selection);
                    }
                }
                else
                {
                    CHECK(colors.fill == palette->background && colors.text == palette->muted);
                }
            }
        }
    }
}

/**
 * @brief Checks both the mode of all built-in presets, disabled and styles without their own TEXT.
 * @return Returns nothing; the input frame has a 3:1 contrast to the actual surface.
 */
static void preset_cases(void)
{
    int preset, mode, disabled, custom;
    for (preset = TKUI_THEME_GOLD; preset < TKUI_THEME_PRESET_COUNT; ++preset)
    {
        for (mode = TKUI_THEME_MODE_LIGHT; mode <= TKUI_THEME_MODE_DARK; ++mode)
        {
            tkui_theme theme;
            CHECK(tkui_theme_resolve_preset(
                      &theme, (tkui_theme_preset)preset, (tkui_theme_mode)mode, 0) == TKUI_OK);
            for (disabled = 0; disabled <= 1; ++disabled)
            {
                for (custom = 0; custom <= 1; ++custom)
                {
                    tkui_style style = { 0 };
                    tkui_calendar_palette palette;
                    if (custom)
                    {
                        style.override_mask = TKUI_STYLE_BACKGROUND;
                        style.background = 0x112233;
                    }
                    palette = tkui_core_calendar_palette(&theme, &style, 0, !disabled);
                    if (!disabled)
                    {
                        CHECK(tkui_color_contrast(palette.text, palette.background) >= 4.5);
                        CHECK(tkui_color_contrast(palette.border, palette.background) >= 3.0);
                    }
                    else
                    {
                        CHECK(palette.background == theme.disabled && palette.text == theme.muted);
                    }
                    cell_matrix(&theme, &palette);
                }
            }
        }
    }
}

/**
 * @brief Checks the preservation of the natural colors and the priority of the system HC palette.
 * @return Returns nothing; OS settings are not read or changed.
 */
static void style_cases(void)
{
    tkui_theme theme, effective;
    tkui_style style = { 0 };
    tkui_calendar_palette palette;
    tkui_system_preferences preferences;
    tkui_theme_light(&theme);
    style.override_mask = TKUI_STYLE_BACKGROUND | TKUI_STYLE_TEXT | TKUI_STYLE_BORDER;
    style.background = 0x103050;
    style.text = 0xabcdef;
    style.border = 0x987654;
    palette = tkui_core_calendar_palette(&theme, &style, 0, 1);
    CHECK(palette.background == style.background && palette.raised == style.background);
    CHECK(palette.text == style.text && palette.border == style.border && palette.custom_text);
    CHECK(tkui_core_calendar_fill(&palette, 1, 255, 255) == style.background);
    cell_matrix(&theme, &palette);
    tkui_system_preferences_init(&preferences);
    preferences.high_contrast = 1;
    preferences.window = 0;
    preferences.text = 0xffffff;
    preferences.highlight = 0xffff00;
    preferences.highlight_text = 0;
    CHECK(tkui_system_effective_theme(&theme, &preferences, &effective) == TKUI_OK);
    palette = tkui_core_calendar_palette(&effective, &style, 1, 1);
    CHECK(!palette.custom_text && palette.background == effective.surface);
    CHECK(palette.text == effective.text && palette.border == effective.control_border);
    CHECK(palette.selection == preferences.highlight &&
          palette.selection_text == preferences.highlight_text);
    cell_matrix(&effective, &palette);
}

/**
 * @brief Runs portable color checks without renderer and system resources.
 * @return Zero if all checks are successful, one if there is a violation.
 */
int main(void)
{
    preset_cases();
    style_cases();
    return failures ? 1 : 0;
}
