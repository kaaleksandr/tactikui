/** @file test_number_visual.c @brief Contrast, states and priorities of the NumberBox palette. */
#include <tactik/core/tkui_number_visual.h>
#include <stdio.h>
#include <string.h>

static int failures;

/**
 * @brief Logs the error independently of NDEBUG.
 * @param condition Nonzero on success.
 * @param line Source line number of the check.
 * @return Returns nothing; increases the error counter.
 */
static void check(int condition, int line)
{
    if (!condition)
    {
        fprintf(stderr, "number visual: %d\n", line);
        ++failures;
    }
}

#define CHECK(value) check((value) != 0, __LINE__)

/**
 * @brief Compares full and partial button rendering, including tight borders and compact.
 * @param colors The borrowed allowed palette of the current preset, not NULL.
 * @return Returns nothing; checks clip, opacity, and retaining external pixels.
 */
static void drawing(const tkui_number_colors *colors)
{
    uint32_t full[48 * 48], partial[48 * 48];
    tkui_raster_surface surface = { full, 48, 48, 48, { 0, 0, 48, 48 }, 0xff000000 };
    tkui_number_button_metrics metrics = { 2, 6, 10, 1 };
    int size, mode, index;
    for (size = 2; size <= 42; size += 8)
    {
        tkui_core_rect bounds = { 3, 3, 3 + size, 3 + size };
        /* Large cases use 200% DPI metrics, narrow cases use normal scale. */
        metrics.inset = size > 20 ? 4 : 2;
        metrics.radius = size > 20 ? 12 : 6;
        metrics.arrow_size = size > 20 ? 20 : 10;
        metrics.thickness = size > 20 ? 2 : 1;
        for (mode = 0; mode < 3; ++mode)
        {
            memset(full, 0x55, sizeof(full));
            memset(partial, 0x55, sizeof(partial));
            surface.pixels = full;
            surface.clip.left = 0;
            surface.clip.right = 48;
            CHECK(tkui_core_number_draw_button(
                &surface, &bounds, colors, &metrics, mode ? 1 : -1, mode == 2));
            surface.pixels = partial;
            surface.clip.right = 23;
            CHECK(tkui_core_number_draw_button(
                &surface, &bounds, colors, &metrics, mode ? 1 : -1, mode == 2));
            surface.clip.left = 23;
            surface.clip.right = 48;
            CHECK(tkui_core_number_draw_button(
                &surface, &bounds, colors, &metrics, mode ? 1 : -1, mode == 2));
            CHECK(!memcmp(full, partial, sizeof(full)));
            for (index = 0; index < 48 * 48; ++index)
            {
                int x = index % 48, y = index / 48;
                if (x < bounds.left || x >= bounds.right || y < bounds.top || y >= bounds.bottom)
                {
                    CHECK(full[index] == 0x55555555);
                }
                else
                {
                    CHECK(full[index] == 0x55555555 || (full[index] >> 24) == 255);
                }
            }
        }
    }
    {
        tkui_core_rect bounds = { 3, 3, 31, 31 };
        memcpy(full, partial, sizeof(full));
        metrics.thickness = 0;
        CHECK(!tkui_core_number_draw_button(&surface, &bounds, colors, &metrics, 1, 0));
        CHECK(!memcmp(full, partial, sizeof(full)));
    }
}

/**
 * @brief Checks contrast in all states, including intermediate gradient percentages.
 * @param preset Allow built-in preset.
 * @param mode Light or dark.
 * @return Returns nothing; theme and style are local, no resources.
 */
static void palette(tkui_theme_preset preset, tkui_theme_mode mode)
{
    tkui_theme theme;
    tkui_style style = { 0 };
    tkui_number_appearance appearance = { &theme, &style, 1, 0, 0 };
    tkui_number_colors field, button;
    int hover, pressed;
    CHECK(tkui_theme_resolve_preset(&theme, preset, mode, 0) == TKUI_OK);
    field = tkui_core_number_colors(&appearance);
    drawing(&field);
    CHECK(field.fill == theme.surface);
    CHECK(tkui_color_contrast(field.text, field.fill) >= 4.5);
    CHECK(tkui_color_contrast(field.border, field.fill) >= 3.0);
    for (hover = 0; hover <= 255; hover += 15)
    {
        for (pressed = 0; pressed <= 255; pressed += 15)
        {
            button = tkui_core_number_button_colors(&appearance, field.fill, 1, hover, pressed);
            CHECK(tkui_color_contrast(button.text, button.fill) >= 4.5);
            CHECK(button.border == button.fill);
        }
    }
    button = tkui_core_number_button_colors(&appearance, field.fill, 0, 255, 255);
    drawing(&button);
    CHECK(button.fill == field.fill && button.text == theme.muted);
    appearance.enabled = 0;
    field = tkui_core_number_colors(&appearance);
    CHECK(field.fill == theme.disabled && field.text == theme.muted);
    button = tkui_core_number_button_colors(&appearance, field.fill, 1, 255, 255);
    CHECK(button.fill == theme.disabled && button.text == theme.muted);
}

/**
 * @brief Checks for explicit style, validation and priority of high contrast system colors.
 * @return Returns nothing; the system palette is modeled by the pre-resolved theme.
 */
static void overrides(void)
{
    tkui_theme theme;
    tkui_style style = { 0 };
    tkui_number_appearance appearance = { &theme, &style, 1, 0, 0 };
    tkui_number_colors colors;
    CHECK(tkui_theme_resolve_preset(&theme, TKUI_THEME_BLUE, TKUI_THEME_MODE_LIGHT, 0) == TKUI_OK);
    style.override_mask = TKUI_STYLE_BACKGROUND | TKUI_STYLE_TEXT | TKUI_STYLE_BORDER;
    style.background = 0x123456;
    style.text = 0xabcdef;
    style.border = 0x876543;
    colors = tkui_core_number_colors(&appearance);
    CHECK(colors.fill == style.background && colors.text == style.text &&
          colors.border == style.border);
    colors = tkui_core_number_button_colors(&appearance, style.background, 1, 255, 255);
    CHECK(colors.text == style.text);
    appearance.invalid = 1;
    colors = tkui_core_number_colors(&appearance);
    CHECK(colors.border == tkui_core_validation_border_color(theme.error, style.background, 0));
    CHECK(tkui_color_contrast(colors.border, colors.fill) >= 3.0);
    appearance.invalid = 0;
    appearance.high_contrast = 1;
    colors = tkui_core_number_colors(&appearance);
    CHECK(colors.fill == theme.surface && colors.text == theme.text &&
          colors.border == theme.control_border);
    colors = tkui_core_number_button_colors(&appearance, theme.surface, 1, 0, 0);
    CHECK(colors.fill == theme.surface && colors.text == theme.text);
    appearance.invalid = 1;
    colors = tkui_core_number_colors(&appearance);
    CHECK(colors.border == tkui_core_validation_border_color(theme.error, theme.surface, 1));
}

/**
 * @brief Launches the matrix of all light/dark presets and custom styles.
 * @return 0 on success, otherwise 1; without SDK and display.
 */
int main(void)
{
    int preset, mode;
    for (preset = TKUI_THEME_GOLD; preset < TKUI_THEME_PRESET_COUNT; ++preset)
    {
        for (mode = TKUI_THEME_MODE_LIGHT; mode <= TKUI_THEME_MODE_DARK; ++mode)
        {
            palette((tkui_theme_preset)preset, (tkui_theme_mode)mode);
        }
    }
    overrides();
    return failures ? 1 : 0;
}
