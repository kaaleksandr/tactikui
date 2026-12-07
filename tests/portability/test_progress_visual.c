/** @file test_progress_visual.c @brief Range, geometry and color ProgressBar without display. */
#include <tactik/core/tkui_progress_visual.h>
#include <limits.h>
#include <stdio.h>
#include <string.h>

static int failures;

/**
 * @brief Record a failed check even when NDEBUG is defined.
 * @param condition Nonzero on success.
 * @param expression Borrowed expression; not NULL.
 * @param line The number of the source check line.
 * @return Returns nothing; increases failures and writes diagnostics on failure.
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
 * @brief Creates a standard physical snapshot of the lane with half progress.
 * @return Self-made image 200x40, padding=4, font=18, no references to resources.
 */
static tkui_progress_layout_input defaults(void)
{
    tkui_progress_layout_input input = { 0 };
    input.bounds.right = 200;
    input.bounds.bottom = 40;
    input.padding = 4;
    input.font_height = 18;
    input.track_thickness = 12;
    input.radius = 8;
    input.maximum = 100;
    input.value = 50;
    return input;
}

/**
 * @brief Checks rounding of values on full int range by an independent 64-bit oracle.
 * @return Returns nothing; boundaries are inclusive, half rounded up.
 */
static void ranges(void)
{
    const int values[] = { INT_MIN, -100, -1, 0, 1, 100, INT_MAX };
    const int extents[] = { 0, 1, 2, 3, 100, 10000, INT_MAX };
    size_t low, high, value, extent;
    for (low = 0; low < sizeof(values) / sizeof(values[0]); ++low)
    {
        for (high = low; high < sizeof(values) / sizeof(values[0]); ++high)
        {
            for (value = 0; value < sizeof(values) / sizeof(values[0]); ++value)
            {
                for (extent = 0; extent < sizeof(extents) / sizeof(extents[0]); ++extent)
                {
                    int expected = 0;
                    int64_t span = (int64_t)values[high] - values[low];
                    int64_t position = (int64_t)values[value] - values[low];
                    if (span > 0 && position > 0)
                    {
                        expected = position >= span
                                       ? extents[extent]
                                       : (int)((position * extents[extent] + span / 2) / span);
                    }
                    CHECK(tkui_core_progress_value_pixels(
                              values[low], values[high], values[value], extents[extent]) ==
                          expected);
                }
            }
        }
    }
    CHECK(tkui_core_progress_value_pixels(0, 2, 1, 1) == 1);
    CHECK(tkui_core_progress_value_pixels(10, 0, 5, 100) == 0);
    CHECK(tkui_core_progress_value_pixels(0, 100, 50, -1) == 0);
}

/**
 * @brief Checks pause, phase continuation, and system millisecond overflow.
 * @return Returns nothing; simulates a backend timer without creating and waiting for it.
 */
static void clock_phase(void)
{
    uint32_t phase = tkui_core_progress_phase(400, 1000, 1, 1300);
    CHECK(phase == 700);
    CHECK(tkui_core_progress_phase(phase, 1300, 0, 100000) == 700);
    CHECK(tkui_core_progress_phase(phase, 100000, 1, 100100) == 800);
    CHECK(tkui_core_progress_phase(phase, 100000, 1, 101000) == 100);
    CHECK(tkui_core_progress_phase(50, UINT32_MAX - 100, 1, 99) == 250);
    CHECK(tkui_core_progress_phase(UINT32_MAX, 0, 0, 0) == UINT32_MAX % 1600);
}

/**
 * @brief Checks the nesting of semi-open areas, including empty fill.
 * @param bounds Borrowed valid outer rectangle; not NULL.
 * @param rect Borrowed inner rectangle; not NULL.
 * @return Returns nothing; out of bounds and negative size are logged.
 */
static void contained(const tkui_core_rect *bounds, const tkui_core_rect *rect)
{
    CHECK(rect->left >= bounds->left && rect->right <= bounds->right);
    CHECK(rect->top >= bounds->top && rect->bottom <= bounds->bottom);
    CHECK(rect->left <= rect->right && rect->top <= rect->bottom);
}

/**
 * @brief Checks compact text, phase, extreme coordinates and atomic failure of geometry.
 * @return Returns nothing; all scripts run without fonts, windows, or memory.
 */
static void geometry(void)
{
    const int sizes[] = { 0, 1, 2, 3, 18, 40, 200, INT_MAX };
    tkui_progress_layout_input input = defaults();
    tkui_progress_placement result, previous;
    size_t width, height;
    int mode, show, padding;
    CHECK(tkui_core_progress_layout(&input, &result));
    CHECK(result.track.left == 4 && result.track.right == 196);
    CHECK(result.track.top == 14 && result.track.bottom == 26 && result.radius == 6);
    CHECK(result.active.right == 100 && result.percentage == 50);
    input.show_text = 1;
    input.bounds.bottom = 20;
    CHECK(tkui_core_progress_layout(&input, &result));
    CHECK(result.track.top == 1 && result.track.bottom == 19);
    input = defaults();
    input.indeterminate = 1;
    input.phase = 400;
    CHECK(tkui_core_progress_layout(&input, &result));
    CHECK(result.active.left == 68 && result.active.right == 132);
    previous = result;
    input.phase = 1200;
    CHECK(tkui_core_progress_layout(&input, &result));
    CHECK(!memcmp(&result, &previous, sizeof(result)));
    input.phase = 2000;
    CHECK(tkui_core_progress_layout(&input, &result));
    CHECK(!memcmp(&result, &previous, sizeof(result)));
    for (width = 0; width < sizeof(sizes) / sizeof(sizes[0]); ++width)
    {
        for (height = 0; height < sizeof(sizes) / sizeof(sizes[0]); ++height)
        {
            for (mode = 0; mode < 2; ++mode)
            {
                for (show = 0; show < 2; ++show)
                {
                    for (padding = 0; padding <= 32; padding += 8)
                    {
                        input = defaults();
                        input.bounds.left = input.bounds.top = INT_MIN;
                        input.bounds.right = INT_MIN + sizes[width];
                        input.bounds.bottom = INT_MIN + sizes[height];
                        input.padding = padding;
                        input.indeterminate = mode;
                        input.show_text = show;
                        input.phase = UINT32_MAX;
                        CHECK(tkui_core_progress_layout(&input, &result));
                        contained(&input.bounds, &result.track);
                        contained(&result.track, &result.active);
                    }
                }
            }
        }
    }
    previous = result;
    input.padding = -1;
    CHECK(!tkui_core_progress_layout(&input, &result));
    CHECK(!memcmp(&result, &previous, sizeof(result)));
    input = defaults();
    input.bounds.left = INT_MIN;
    input.bounds.right = INT_MAX;
    CHECK(!tkui_core_progress_layout(&input, &result));
    CHECK(!memcmp(&result, &previous, sizeof(result)));
    CHECK(!tkui_core_progress_layout(NULL, &result));
    input = defaults();
    CHECK(!tkui_core_progress_layout(&input, NULL));
    {
        union
        {
            tkui_progress_layout_input input;
            tkui_progress_placement output;
        } shared;

        shared.input = defaults();
        CHECK(tkui_core_progress_layout(&shared.input, &shared.output));
        CHECK(shared.output.active.right == 100 && shared.output.percentage == 50);
    }
}

/**
 * @brief Checks the contrast of all presets, disabled, clear colors and system priority HC.
 * @return Returns nothing; compares semantic RGB values without a renderer.
 */
static void colors(void)
{
    tkui_theme theme;
    tkui_style style = { 0 };
    int preset, mode, enabled;
    for (preset = TKUI_THEME_GOLD; preset < TKUI_THEME_PRESET_COUNT; ++preset)
    {
        for (mode = TKUI_THEME_MODE_LIGHT; mode <= TKUI_THEME_MODE_DARK; ++mode)
        {
            CHECK(tkui_theme_resolve_preset(
                      &theme, (tkui_theme_preset)preset, (tkui_theme_mode)mode, 0) == TKUI_OK);
            for (enabled = 0; enabled < 2; ++enabled)
            {
                tkui_progress_colors result = tkui_core_progress_colors(&theme, &style, 0, enabled);
                CHECK(tkui_color_contrast(result.on_track, result.track) >= 4.5);
                CHECK(tkui_color_contrast(result.on_fill, result.fill) >= 4.5);
            }
        }
    }
    style.override_mask = TKUI_STYLE_BACKGROUND | TKUI_STYLE_BORDER | TKUI_STYLE_TEXT;
    style.background = 0x123456;
    style.border = 0x234567;
    style.text = 0x345678;
    {
        tkui_progress_colors result = tkui_core_progress_colors(&theme, &style, 0, 1);
        CHECK(result.fill == style.background && result.border == style.border);
        CHECK(result.on_track == style.text && result.on_fill == style.text);
        result = tkui_core_progress_colors(&theme, &style, 0, 0);
        CHECK(result.fill == theme.muted && result.border == style.border);
        result = tkui_core_progress_colors(&theme, &style, 1, 1);
        CHECK(result.fill == theme.accent && result.border == theme.control_border);
        CHECK(result.on_track != style.text && result.on_fill != style.text);
    }
}

/**
 * @brief Performs headless testing of the common visual layer ProgressBar.
 * @return 0 on success, otherwise 1; no resources remain after the tests.
 */
int main(void)
{
    ranges();
    clock_phase();
    geometry();
    colors();
    return failures ? 1 : 0;
}
