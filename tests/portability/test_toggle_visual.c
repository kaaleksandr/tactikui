/** @file test_toggle_visual.c @brief Geometry, contrast and style of the general ToggleSwitch. */
#include <tactik/core/tkui_toggle_visual.h>
#include <limits.h>
#include <stdio.h>
#include <string.h>

static int failures;

/**
 * @brief Record a failed check even when NDEBUG is defined.
 * @param condition Nonzero on success.
 * @param expression Borrowed expression; not NULL.
 * @param line The source row number.
 * @return Returns nothing; increases failures and outputs diagnostics on failure.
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
 * @brief Checks the nesting of a semi-open rect, including the empty area.
 * @param bounds Borrowed external valid rect; not NULL.
 * @param rect Borrowing test scope; not NULL.
 * @return Returns nothing; records a negative size or out of bounds.
 */
static void contained(const tkui_core_rect *bounds, const tkui_core_rect *rect)
{
    CHECK(rect->left >= bounds->left && rect->right <= bounds->right);
    CHECK(rect->top >= bounds->top && rect->bottom <= bounds->bottom);
    CHECK(rect->left <= rect->right && rect->top <= rect->bottom);
}

/**
 * @brief Creates an independent standard physical snapshot for 100% DPI.
 * @return A valid image without pointers, bounds 200x80 and header 16 px.
 */
static tkui_toggle_layout_input defaults(void)
{
    tkui_toggle_layout_input input = { 0 };
    input.bounds.right = 200;
    input.bounds.bottom = 80;
    input.padding = 4;
    input.font_height = 16;
    input.track_width = 40;
    input.track_height = 20;
    input.thumb_inset = 4;
    input.focus_margin = 3;
    input.content_gap = 12;
    input.header_gap = 8;
    input.has_header = input.has_content = 1;
    return input;
}

/**
 * @brief Checks the previous geometry, runner position, tight padding and extreme coordinates.
 * @return Does not return anything; does not use display or allocator.
 */
static void geometry(void)
{
    tkui_toggle_layout_input input = defaults();
    tkui_toggle_placement result, previous;
    const int sizes[] = { 0, 1, 2, 3, 16, 20, 40, 80, 200, INT_MAX };
    size_t width, height;
    int padding, amount;
    CHECK(tkui_core_toggle_layout(&input, &result));
    CHECK(result.header.top == 4 && result.header.bottom == 20);
    CHECK(result.track.left == 7 && result.track.right == 47);
    CHECK(result.track.top == 42 && result.track.bottom == 62);
    CHECK(result.thumb.left == 11 && result.thumb.right == 23);
    CHECK(result.focus.left == 4 && result.focus.right == 50);
    CHECK(result.content.left == 62 && result.content.top == 28);
    input.on_amount = 255;
    CHECK(tkui_core_toggle_layout(&input, &result));
    CHECK(result.thumb.left == 31 && result.thumb.right == 43);
    input.has_header = input.has_content = 0;
    input.bounds.bottom = 18;
    input.padding = 100;
    CHECK(tkui_core_toggle_layout(&input, &result));
    CHECK(result.content.top == 0 && result.content.bottom == 18);
    CHECK(result.content.left == result.focus.right);
    for (width = 0; width < sizeof(sizes) / sizeof(sizes[0]); ++width)
    {
        for (height = 0; height < sizeof(sizes) / sizeof(sizes[0]); ++height)
        {
            for (padding = 0; padding < 2; ++padding)
            {
                for (amount = 0; amount <= 255; amount += 85)
                {
                    input = defaults();
                    input.bounds.left = INT_MIN;
                    input.bounds.top = INT_MIN;
                    input.bounds.right = INT_MIN + sizes[width];
                    input.bounds.bottom = INT_MIN + sizes[height];
                    input.padding = padding ? INT_MAX : 0;
                    input.on_amount = amount;
                    CHECK(tkui_core_toggle_layout(&input, &result));
                    contained(&input.bounds, &result.header);
                    contained(&input.bounds, &result.track);
                    contained(&result.track, &result.thumb);
                    contained(&input.bounds, &result.focus);
                    contained(&input.bounds, &result.content);
                }
            }
        }
    }
    input = defaults();
    input.bounds.left = INT_MAX - 200;
    input.bounds.top = INT_MAX - 80;
    input.bounds.right = input.bounds.bottom = INT_MAX;
    CHECK(tkui_core_toggle_layout(&input, &result));
    contained(&input.bounds, &result.content);
    previous = result;
    input.on_amount = 256;
    CHECK(!tkui_core_toggle_layout(&input, &result));
    CHECK(!memcmp(&previous, &result, sizeof(result)));
    input = defaults();
    input.bounds.left = INT_MIN;
    input.bounds.right = INT_MAX;
    CHECK(!tkui_core_toggle_layout(&input, &result));
    input = defaults();
    input.header_gap = -1;
    CHECK(!tkui_core_toggle_layout(&input, &result));
    CHECK(!tkui_core_toggle_layout(NULL, &result));
    CHECK(!tkui_core_toggle_layout(&input, NULL));
    /* Alias is published after reading the entire snapshot, so it does not change the calculation. */
    {
        union
        {
            tkui_toggle_layout_input input;
            tkui_toggle_placement result;
        } alias;

        alias.input = defaults();
        input = defaults();
        CHECK(tkui_core_toggle_layout(&input, &previous));
        CHECK(tkui_core_toggle_layout(&alias.input, &alias.result));
        CHECK(!memcmp(&previous, &alias.result, sizeof(previous)));
    }
}

/**
 * @brief Checks all presets, intermediate gradient rates and style/HC/validation priority.
 * @return Returns nothing; semantic contrasts are checked numerically.
 */
static void palettes(void)
{
    tkui_theme theme;
    tkui_style style = { 0 };
    tkui_toggle_appearance appearance = { 0 };
    tkui_toggle_colors colors;
    int preset, mode, on, hover, pressed;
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
            for (on = 0; on <= 255; on += 17)
            {
                for (hover = 0; hover <= 255; hover += 51)
                {
                    for (pressed = 0; pressed <= 255; pressed += 51)
                    {
                        colors = tkui_core_toggle_colors(&appearance, on, hover, pressed);
                        CHECK(tkui_color_contrast(colors.text, appearance.background) >= 4.5);
                        CHECK(tkui_color_contrast(colors.border, appearance.background) >= 3.0);
                        CHECK(tkui_color_contrast(colors.thumb_border, colors.fill) >= 3.0);
                    }
                }
            }
        }
    }
    style.override_mask = TKUI_STYLE_BACKGROUND | TKUI_STYLE_BORDER | TKUI_STYLE_TEXT;
    style.background = 0x102030;
    style.border = 0x405060;
    style.text = 0x708090;
    colors = tkui_core_toggle_colors(&appearance, 128, 100, 200);
    CHECK(colors.fill == style.background && colors.border == style.border);
    CHECK(colors.text == style.text);
    appearance.invalid = 1;
    colors = tkui_core_toggle_colors(&appearance, 128, 100, 200);
    CHECK(colors.border == tkui_core_validation_border_color(theme.error, style.background, 0));
    appearance.high_contrast = 1;
    colors = tkui_core_toggle_colors(&appearance, 0, 0, 0);
    CHECK(colors.fill == theme.surface && colors.text != style.text);
    CHECK(colors.border == theme.error);
    appearance.enabled = 0;
    colors = tkui_core_toggle_colors(&appearance, 255, 255, 255);
    CHECK(colors.fill == theme.disabled && colors.border == theme.muted);
    CHECK(colors.thumb == theme.muted && colors.text == theme.muted);
}

/**
 * @brief Runs independent tests of the common visual model ToggleSwitch.
 * @return 0 on success, otherwise 1; OS does not create resources.
 */
int main(void)
{
    geometry();
    palettes();
    return failures ? 1 : 0;
}
