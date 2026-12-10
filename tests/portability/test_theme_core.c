/**
 * @file test_theme_core.c
 * @brief Checks common palettes and style contracts without windowing and display.
 */
#include "../../src/core/tkui_theme.h"
#include "../../src/core/tkui_limits.h"
#include <stddef.h>
#include <stdio.h>
#include <string.h>
#include <wchar.h>

/** @brief Number of contract violations detected. */
static int failures;

/**
 * @brief Registers the violation and prints its description into the standard error stream.
 * @param condition Nonzero on success.
 * @param message A required ASCII borrowed string with a terminating NUL.
 * @return Returns nothing; on error increases failures.
 */
static void require(int condition, const char *message)
{
    if (!condition)
    {
        fprintf(stderr, "FAIL: %s\n", message);
        ++failures;
    }
}

/**
 * @brief Compares contrast to independent reference values of the sRGB formula.
 * @return Returns nothing; checks accuracy and symmetry without dependency on libm.
 */
static void test_contrast(void)
{
    static const struct
    {
        tkui_color first, second;
        double ratio;
    } vectors[] = { { 0x000000, 0xffffff, 21.0 },
                    { 0x000000, 0xff0000, 5.252 },
                    { 0x000000, 0x00ff00, 15.304 },
                    { 0x000000, 0x0000ff, 2.444 },
                    { 0x777777, 0xffffff, 4.478089453577214 },
                    { 0x767676, 0xffffff, 4.542224959605253 },
                    { 0x0a0a0a, 0x0b0b0b, 1.005869036386094 } };

    size_t index;
    for (index = 0; index < sizeof(vectors) / sizeof(vectors[0]); ++index)
    {
        double actual = tkui_color_contrast(vectors[index].first, vectors[index].second);
        require(actual > vectors[index].ratio - 0.000001 &&
                    actual < vectors[index].ratio + 0.000001,
                "sRGB reference ratio");
        require(tkui_color_contrast(vectors[index].second, vectors[index].first) == actual,
                "contrast symmetry");
        require(tkui_color_contrast(vectors[index].first, vectors[index].first) == 1.0,
                "identical colors");
    }
    require(tkui_color_contrast(0xff777777, 0x13ffffff) == tkui_color_contrast(0x777777, 0xffffff),
            "unused high byte does not affect contrast");
    /* The matching error/background should leave a distinguishable frame, apart from the system HC. */
    require(tkui_core_validation_border_color(0x777777, 0x777777, 0) == 0,
            "validation border selects black on a matching middle-grey surface");
    require(tkui_core_validation_border_color(0, 0, 0) == 0xffffff,
            "validation border selects white on a matching black surface");
    require(tkui_core_validation_border_color(0x777777, 0x777777, 1) == 0x777777,
            "high contrast preserves the system error color");
}

/**
 * @brief Checks built-in options, contrast, distinctive preset settings and system resolution.
 * @return Does not return anything; does not read any OS theme settings.
 */
static void test_presets(void)
{
    int preset, mode;
    for (preset = TKUI_THEME_GOLD; preset < TKUI_THEME_PRESET_COUNT; ++preset)
    {
        require(tkui_theme_preset_name((tkui_theme_preset)preset) != NULL,
                "preset has stable name");
        for (mode = TKUI_THEME_MODE_LIGHT; mode <= TKUI_THEME_MODE_DARK; ++mode)
        {
            tkui_theme theme, system;
            tkui_color surfaces[3];
            int index;
            require(tkui_theme_resolve_preset(
                        &theme, (tkui_theme_preset)preset, (tkui_theme_mode)mode, 0) == TKUI_OK,
                    "explicit palette resolves");
            require(tkui_core_theme_valid(&theme), "built-in theme is structurally valid");
            require(theme.surface_effect == (preset == TKUI_THEME_NEUMORPHIC
                                                 ? TKUI_SURFACE_EFFECT_NEUMORPHIC
                                                 : TKUI_SURFACE_EFFECT_NONE),
                    "surface lighting is enabled by the Neumorphic preset");
            require(tkui_theme_resolve_preset(&system,
                                              (tkui_theme_preset)preset,
                                              TKUI_THEME_MODE_SYSTEM,
                                              mode == TKUI_THEME_MODE_DARK) == TKUI_OK,
                    "system palette resolves from supplied context");
            require(memcmp(&theme, &system, sizeof(theme)) == 0,
                    "system context selects the same complete theme");
            require(tkui_theme_resolve_preset(
                        &system, (tkui_theme_preset)preset, (tkui_theme_mode)mode, 1) == TKUI_OK &&
                        memcmp(&theme, &system, sizeof(theme)) == 0,
                    "explicit mode ignores system context");
            surfaces[0] = theme.background;
            surfaces[1] = theme.surface;
            surfaces[2] = theme.surface_raised;
            for (index = 0; index < 3; ++index)
            {
                require(tkui_color_contrast(theme.text, surfaces[index]) >= 4.5,
                        "normal text contrast");
                require(tkui_color_contrast(theme.muted, surfaces[index]) >= 4.5,
                        "secondary text contrast");
                require(tkui_color_contrast(theme.error, surfaces[index]) >= 4.5,
                        "error text contrast");
                require(tkui_color_contrast(theme.control_border, surfaces[index]) >= 3.0,
                        "input border contrast");
            }
            require(tkui_color_contrast(theme.accent_text, theme.accent) >= 4.5,
                    "accent text contrast");
            require(tkui_color_contrast(theme.accent_text, theme.hover) >= 4.5,
                    "hover text contrast");
            require(tkui_color_contrast(
                        tkui_core_contrast_color(&theme, 0, theme.accent_text, theme.pressed, 4.5),
                        theme.pressed) >= 4.5,
                    "pressed text contrast");
            if (theme.success)
            {
                require(tkui_color_contrast(theme.success, theme.surface_raised) >= 4.5,
                        "success badge text contrast");
            }
            if (preset == TKUI_THEME_TACTICAL && mode == TKUI_THEME_MODE_DARK)
            {
                require(theme.background == 0x0d0f12 && theme.surface == 0x161a20 &&
                            theme.border == 0x262c36 && theme.text == 0xf1f5f9 &&
                            theme.muted == 0x8b95a5 && theme.accent == 0xff5500 &&
                            theme.success == 0x10b981 && theme.surface_raised == 0x1e232b &&
                            theme.hover == 0xff6b22 && theme.pressed == 0xcc4400 &&
                            theme.panel_border == 0x292c32 && theme.shortcut_background == 0x1e232b,
                        "Tactical Dark palette keeps the specified colors");
            }
            if (preset == TKUI_THEME_NEUMORPHIC)
            {
                require(theme.control_height == 36 && theme.radius == 12 &&
                            tkui_color_contrast(theme.focus, theme.surface) >= 3.0 &&
                            tkui_color_contrast(theme.accent_text, theme.pressed) >= 4.5,
                        "Neumorphic keeps readable focus and pressed states at compact metrics");
            }
        }
    }
}

/**
 * @brief Checks for partial modifications with incorrect palette parameters.
 * @return Returns nothing; also checks for previous values of the initial layout.
 */
static void test_defaults_and_atomicity(void)
{
    tkui_theme theme, previous;
    tkui_layout layout = tkui_layout_default();
    tkui_theme_light(&theme);
    previous = theme;
    require(wcscmp(theme.font_family, L"Segoe UI") == 0 && theme.font_weight == 400,
            "compatible default font metadata");
    require(layout.width == TKUI_AUTO && layout.height == TKUI_AUTO && layout.min_width == 0 &&
                layout.min_height == 0 && layout.grow == 0 && layout.padding == 0 &&
                layout.gap == 0,
            "layout defaults");
    require(tkui_theme_resolve_preset(NULL, TKUI_THEME_GOLD, TKUI_THEME_MODE_LIGHT, 0) ==
                TKUI_ERROR_ARGUMENT,
            "null theme rejected");
    require(tkui_theme_resolve_preset(&theme, TKUI_THEME_PRESET_COUNT, TKUI_THEME_MODE_LIGHT, 0) ==
                    TKUI_ERROR_ARGUMENT &&
                memcmp(&theme, &previous, sizeof(theme)) == 0,
            "invalid preset preserves destination");
    require(tkui_theme_resolve_preset(&theme, (tkui_theme_preset)-1, TKUI_THEME_MODE_DARK, 1) ==
                    TKUI_ERROR_ARGUMENT &&
                memcmp(&theme, &previous, sizeof(theme)) == 0,
            "negative preset preserves destination");
    require(tkui_theme_resolve_preset(&theme, TKUI_THEME_BLUE, (tkui_theme_mode)99, 0) ==
                    TKUI_ERROR_ARGUMENT &&
                memcmp(&theme, &previous, sizeof(theme)) == 0,
            "invalid mode preserves destination");
    require(tkui_theme_preset_name(TKUI_THEME_PRESET_COUNT) == NULL &&
                tkui_theme_preset_name((tkui_theme_preset)-1) == NULL,
            "invalid preset name rejected");
    tkui_theme_light(NULL);
    tkui_theme_dark(NULL);
}

/**
 * @brief Checks metric ranges, font termination and surface effect validation.
 * @return No return value. Records failed constraints.
 */
static void test_theme_validation(void)
{
    static const struct
    {
        size_t offset;
        int minimum, maximum;
    } ranges[] = { { offsetof(tkui_theme, font_size), 1, TKUI_MAX_FONT_SIZE_DIP },
                   { offsetof(tkui_theme, spacing), 0, TKUI_MAX_THEME_SPACING_DIP },
                   { offsetof(tkui_theme, control_height), 1, TKUI_MAX_CONTROL_HEIGHT_DIP },
                   { offsetof(tkui_theme, radius), 0, TKUI_MAX_RADIUS_DIP },
                   { offsetof(tkui_theme, font_weight), 0, 1000 },
                   { offsetof(tkui_theme, font_italic), 0, 1 },
                   { offsetof(tkui_theme, font_underline), 0, 1 },
                   { offsetof(tkui_theme, font_strikeout), 0, 1 } };

    tkui_theme theme;
    size_t index;
    require(!tkui_core_theme_valid(NULL), "null theme is invalid");
    for (index = 0; index < sizeof(ranges) / sizeof(ranges[0]); ++index)
    {
        int *field;
        tkui_theme_light(&theme);
        field = (int *)((unsigned char *)&theme + ranges[index].offset);
        *field = ranges[index].minimum;
        require(tkui_core_theme_valid(&theme), "theme lower bound accepted");
        *field = ranges[index].maximum;
        require(tkui_core_theme_valid(&theme), "theme upper bound accepted");
        *field = ranges[index].minimum - 1;
        require(!tkui_core_theme_valid(&theme), "theme below lower bound rejected");
        *field = ranges[index].maximum + 1;
        require(!tkui_core_theme_valid(&theme), "theme above upper bound rejected");
    }
    tkui_theme_light(&theme);
    theme.font_family[0] = L'\0';
    require(!tkui_core_theme_valid(&theme), "theme requires nonempty family");
    for (index = 0; index < TKUI_FONT_FAMILY_CAPACITY; ++index)
    {
        theme.font_family[index] = L'x';
    }
    require(!tkui_core_theme_valid(&theme), "unterminated family rejected within array");
    theme.font_family[TKUI_FONT_FAMILY_CAPACITY - 1] = L'\0';
    require(tkui_core_theme_valid(&theme), "family termination uses elements rather than bytes");
    theme.surface_effect = (tkui_surface_effect)2;
    require(!tkui_core_theme_valid(&theme), "unknown surface effect is invalid");
}

/**
 * @brief Checks the inheritance of disabled fields and compares only active overrides.
 * @return Returns nothing; the lack of a mask prevents the name from being read outside its array.
 */
static void test_style_validation_and_equality(void)
{
    tkui_style first = { 0 };
    tkui_style second = { 0 };
    size_t index;
    require(!tkui_core_style_valid(NULL), "null style is invalid");
    second.font_size = -1;
    second.radius = -1;
    for (index = 0; index < TKUI_FONT_FAMILY_CAPACITY; ++index)
    {
        second.font_family[index] = L'x';
    }
    require(tkui_core_style_valid(&second) && tkui_core_styles_equal(&first, &second),
            "unmasked invalid fields are inherited and ignored");
    second.override_mask = TKUI_STYLE_FONT_FAMILY;
    require(!tkui_core_style_valid(&second), "active family must terminate");
    second.font_family[0] = L'\0';
    require(tkui_core_style_valid(&second), "empty active family inherits the theme");
    second.override_mask = TKUI_STYLE_FONT_SIZE;
    require(!tkui_core_style_valid(&second), "active invalid font size rejected");
    second.font_size = TKUI_MAX_FONT_SIZE_DIP;
    require(tkui_core_style_valid(&second), "maximum font size accepted");
    first.override_mask = TKUI_STYLE_FONT_SIZE;
    first.font_size = second.font_size;
    require(tkui_core_styles_equal(&first, &second) && tkui_core_style_fonts_equal(&first, &second),
            "equal active fields ignore unrelated storage");
    second.override_mask |= TKUI_STYLE_BACKGROUND;
    require(!tkui_core_styles_equal(&first, &second) &&
                tkui_core_style_fonts_equal(&first, &second),
            "background override affects style but not font identity");
    second.override_mask = (unsigned)TKUI_STYLE_ALL + 1u;
    require(!tkui_core_style_valid(&second), "unknown override bit rejected");
}

/**
 * @brief Checks theme equality independently of the font name tail and structure padding.
 * @return No return value. Records differences in colors, metrics, effects and font name.
 */
static void test_theme_equality(void)
{
    tkui_theme first, second;
    tkui_theme_light(&first);
    second = first;
    require(tkui_core_themes_equal(&first, &second), "copied themes compare equal");
    second.font_family[TKUI_FONT_FAMILY_CAPACITY - 1] = L'x';
    require(tkui_core_themes_equal(&first, &second), "font tail after terminator ignored");
    second.font_family[0] = L'x';
    require(!tkui_core_themes_equal(&first, &second), "significant font name differs");
    second = first;
    second.control_border ^= 1;
    require(!tkui_core_themes_equal(&first, &second), "input border participates in equality");
    second = first;
    ++second.spacing;
    require(!tkui_core_themes_equal(&first, &second), "layout metrics participate in equality");
    second = first;
    second.surface_effect = TKUI_SURFACE_EFFECT_NEUMORPHIC;
    require(!tkui_core_themes_equal(&first, &second), "surface effect participates in equality");
}

/**
 * @brief Runs the common theme module checks and returns the normal CRT code.
 * @return 0 for all contracts; 1 for any irregularity found.
 */
int main(void)
{
    test_contrast();
    test_presets();
    test_defaults_and_atomicity();
    test_theme_validation();
    test_theme_equality();
    test_style_validation_and_equality();
    return failures ? 1 : 0;
}
