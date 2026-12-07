/** @file test_spinner_visual.c @brief Geometry, direction and palette of circular scale without GUI. */
#include <tactik/core/tkui_spinner_visual.h>
#include <limits.h>
#include <stdio.h>
#include <string.h>

static int failures;

/**
 * @brief Considers the violation regardless of the Release settings.
 * @param condition Nonzero on success.
 * @param expression Borrowed expression; not NULL.
 * @param line The source row number.
 * @return Returns nothing; on error increases failures and writes diagnostics.
 */
static void check(int condition, const char *expression, int line)
{
    if (!condition)
    {
        ++failures;
        fprintf(stderr, "%d: %s\n", line, expression);
    }
}

/** @brief Tests the expression once with the exact source string. */
#define CHECK(expression) check((expression) != 0, #expression, __LINE__)

/**
 * @brief Checks the periodicity, sign and monotony of the integer direction.
 * @return Returns nothing; covers all tenths of degrees and extreme int angles.
 */
static void directions(void)
{
    int angle, previous = 0;
    CHECK(!tkui_core_spinner_sine(0) && !tkui_core_spinner_sine(1800));
    CHECK(tkui_core_spinner_sine(900) == 16384);
    CHECK(tkui_core_spinner_sine(2700) == -16384);
    for (angle = 0; angle < 3600; ++angle)
    {
        int value = tkui_core_spinner_sine(angle);
        CHECK(value >= -16384 && value <= 16384);
        CHECK(value == tkui_core_spinner_sine(angle + 3600));
        CHECK(value == tkui_core_spinner_sine(angle - 3600));
        /* A cut-off of the interpolation to zero gives a symmetry error of no more than one unit. */
        CHECK(value + tkui_core_spinner_sine(-angle) >= -1 &&
              value + tkui_core_spinner_sine(-angle) <= 1);
        if (angle <= 900)
        {
            CHECK(value >= previous);
            previous = value;
        }
    }
    CHECK(tkui_core_spinner_sine(INT_MIN) == tkui_core_spinner_sine(INT_MIN % 3600));
    CHECK(tkui_core_spinner_sine(INT_MAX) == tkui_core_spinner_sine(INT_MAX % 3600));
}

/**
 * @brief Checks square, centering, free center and atomic failure of geometry.
 * @return Returns nothing; the extreme coordinates are calculated without windows and allocations.
 */
static void geometry(void)
{
    const int sizes[] = { 0, 1, 2, 3, 4, 5, 16, 31, 100, INT_MAX };
    tkui_spinner_layout_input input = { 0 };
    tkui_spinner_placement result, before;
    size_t width, height;
    int padding, stroke, phase;
    input.bounds.right = 50;
    input.bounds.bottom = 100;
    input.padding = 5;
    input.maximum = 100;
    input.value = 50;
    CHECK(tkui_core_spinner_layout(&input, &result));
    CHECK(result.ring.left == 5 && result.ring.right == 45 && result.ring.top == 30 &&
          result.ring.bottom == 70 && result.stroke == 4 && !result.start && result.sweep == 1800);
    input.indeterminate = 1;
    for (phase = 0; phase < 1600; phase += 400)
    {
        const int sweeps[] = { 1600, 2500, 1600, 700 };
        input.phase = phase;
        CHECK(tkui_core_spinner_layout(&input, &result));
        CHECK(result.start == phase * 3600 / 1600 && result.sweep == sweeps[phase / 400]);
    }
    for (width = 0; width < sizeof(sizes) / sizeof(sizes[0]); ++width)
    {
        for (height = 0; height < sizeof(sizes) / sizeof(sizes[0]); ++height)
        {
            for (padding = 0; padding < 3; ++padding)
            {
                for (stroke = 0; stroke < 3; ++stroke)
                {
                    int64_t diameter, delta_x, delta_y;
                    input.bounds.left = input.bounds.top = INT_MIN;
                    input.bounds.right = INT_MIN + sizes[width];
                    input.bounds.bottom = INT_MIN + sizes[height];
                    input.padding = padding == 2 ? INT_MAX : padding * 7;
                    input.stroke = stroke == 2 ? INT_MAX : stroke * 7;
                    input.minimum = INT_MIN;
                    input.maximum = INT_MAX;
                    input.value = INT_MAX;
                    input.phase = UINT32_MAX;
                    CHECK(tkui_core_spinner_layout(&input, &result));
                    diameter = (int64_t)result.ring.right - result.ring.left;
                    CHECK(diameter == (int64_t)result.ring.bottom - result.ring.top);
                    CHECK(result.ring.left >= input.bounds.left &&
                          result.ring.right <= input.bounds.right &&
                          result.ring.top >= input.bounds.top &&
                          result.ring.bottom <= input.bounds.bottom);
                    delta_x = ((int64_t)input.bounds.right - result.ring.right) -
                              ((int64_t)result.ring.left - input.bounds.left);
                    delta_y = ((int64_t)input.bounds.bottom - result.ring.bottom) -
                              ((int64_t)result.ring.top - input.bounds.top);
                    CHECK(delta_x >= 0 && delta_x <= 1 && delta_y >= 0 && delta_y <= 1);
                    CHECK((diameter < 3 && !result.stroke) ||
                          (diameter >= 3 && result.stroke >= 1 && 2LL * result.stroke < diameter));
                    CHECK(result.start >= 0 && result.start < 3600 && result.sweep >= 700 &&
                          result.sweep <= 2500);
                }
            }
        }
    }
    before = result;
    input.padding = -1;
    CHECK(!tkui_core_spinner_layout(&input, &result) && !memcmp(&result, &before, sizeof(result)));
    input.padding = 0;
    input.stroke = -1;
    CHECK(!tkui_core_spinner_layout(&input, &result) && !memcmp(&result, &before, sizeof(result)));
    input.stroke = 0;
    input.bounds.right = INT_MAX;
    CHECK(!tkui_core_spinner_layout(&input, &result) && !memcmp(&result, &before, sizeof(result)));
    CHECK(!tkui_core_spinner_layout(NULL, &result));
    CHECK(!tkui_core_spinner_layout(&input, NULL));
}

/**
 * @brief Checks semantic colors and accessibility/HC priority over explicit style.
 * @return Returns nothing; all presets are tested in light and dark.
 */
static void palettes(void)
{
    tkui_theme theme;
    tkui_style style = { 0 };
    int preset, dark, enabled, contrast;
    style.override_mask = TKUI_STYLE_TEXT | TKUI_STYLE_BORDER;
    style.text = 0x123456;
    style.border = 0xabcdef;
    for (preset = TKUI_THEME_GOLD; preset < TKUI_THEME_PRESET_COUNT; ++preset)
    {
        for (dark = 0; dark < 2; ++dark)
        {
            CHECK(tkui_theme_resolve_preset(&theme,
                                            (tkui_theme_preset)preset,
                                            dark ? TKUI_THEME_MODE_DARK : TKUI_THEME_MODE_LIGHT,
                                            0) == TKUI_OK);
            for (enabled = 0; enabled < 2; ++enabled)
            {
                for (contrast = 0; contrast < 2; ++contrast)
                {
                    tkui_spinner_colors colors = tkui_core_spinner_colors(
                        &theme, &style, theme.background, contrast, enabled);
                    CHECK(colors.active ==
                          (enabled ? contrast ? theme.accent : style.text : theme.muted));
                    CHECK(colors.track ==
                          (contrast  ? theme.control_border
                           : enabled ? style.border
                                     : tkui_core_color_mix(theme.background, style.border, 128)));
                }
            }
        }
    }
}

/**
 * @brief Performs independent tests of the portable circular scale calculation.
 * @return 0 on success, otherwise 1; the test does not create window system resources.
 */
int main(void)
{
    directions();
    geometry();
    palettes();
    return failures ? 1 : 0;
}
