/** @file test_slider_visual.c @brief Dimensions and geometric invariants of the slider without GUI. */
#include <tactik/core/tkui_slider_visual.h>
#include <limits.h>
#include <stdio.h>
#include <string.h>

static int failures;

/**
 * @brief Considers the error independently of NDEBUG.
 * @param condition Nonzero on success.
 * @param expression Borrowed expression; not NULL.
 * @param line Source line number.
 * @return Returns nothing; prints an error and increases failures.
 */
static void check(int condition, const char *expression, int line)
{
    if (!condition)
    {
        ++failures;
        fprintf(stderr, "%d: %s\n", line, expression);
    }
}

/** @brief Tests the expression without any secondary recalculations. */
#define CHECK(expression) check(!!(expression), #expression, __LINE__)

/**
 * @brief Creates a normal horizontal slider at 100 percent zoom.
 * @return Unowned image, range 0..100, value 25, captions hidden.
 */
static tkui_slider_layout_input sample(void)
{
    tkui_slider_layout_input input;
    memset(&input, 0, sizeof(input));
    input.bounds.left = 10;
    input.bounds.top = 20;
    input.bounds.right = 210;
    input.bounds.bottom = 60;
    input.maximum = 100;
    input.value = 25;
    input.padding = 4;
    input.diameter = 20;
    input.thickness = 4;
    input.tick_gap = 3;
    input.tick_length = 5;
    input.label_gap = 4;
    input.preferred_axis = 160;
    input.preferred_lane = 30;
    input.preferred_tick_reserve = 8;
    input.label_spacing = 2;
    return input;
}

/**
 * @brief Compares normal sizes and compact captions with manually calculated examples.
 * @return Returns nothing; checks orientation, turn and separate DPI rounding.
 */
static void examples(void)
{
    tkui_slider_layout_input input = sample();
    tkui_slider_placement result;
    int width, height;
    CHECK(tkui_core_slider_measure(&input, &width, &height));
    CHECK(width == 168 && height == 38);
    CHECK(tkui_core_slider_layout(&input, &result));
    CHECK(result.axis_start == 24 && result.axis_end == 196 && result.center == 67);
    CHECK(result.track.top == 38 && result.track.bottom == 42);
    CHECK(result.knob.left == 57 && result.knob.right == 77);
    CHECK(result.knob.top == 30 && result.knob.bottom == 50);
    input.reversed = 1;
    CHECK(tkui_core_slider_layout(&input, &result));
    CHECK(result.center == 153);
    input.vertical = 1;
    CHECK(tkui_core_slider_layout(&input, &result));
    CHECK(result.axis_start == 34 && result.axis_end == 46 && result.center == 37);
    input.reversed = 0;
    input.ticks_visible = 1;
    input.tick_placement = TKUI_SLIDER_TICKS_BOTH;
    input.label_count = 10;
    input.label_width = 60;
    input.font_height = 18;
    CHECK(tkui_core_slider_measure(&input, &width, &height));
    CHECK(width == 182 && height == 206);
    input.vertical = 0;
    CHECK(tkui_core_slider_measure(&input, &width, &height));
    CHECK(width == 168 && height == 98);
    /* The forty pixels preserve two full lines, a path and zero spaces. */
    CHECK(tkui_core_slider_layout(&input, &result));
    CHECK(result.content.top == 22 && result.content.bottom == 58);
    CHECK(result.font_height == 18 && result.diameter == 0);
    CHECK(!result.tick_gap && !result.tick_length && !result.label_gap);
    input.preferred_tick_reserve = 12;
    input.tick_gap = 5;
    input.tick_length = 8;
    CHECK(tkui_core_slider_measure(&input, &width, &height));
    CHECK(height == 106);
}

/**
 * @brief Checks whether the rectangle is included in the area even if the area is zero.
 * @param outer Outer area with non-negative dimensions, passed by value.
 * @param inner The test area, passed by value.
 * @return Returns nothing; records an out-of-bounds or negative size.
 */
static void contained(tkui_core_rect outer, tkui_core_rect inner)
{
    CHECK(inner.left >= outer.left && inner.right <= outer.right && inner.left <= inner.right);
    CHECK(inner.top >= outer.top && inner.bottom <= outer.bottom && inner.top <= inner.bottom);
}

/**
 * @brief Selects compact sizes, orientations, indents, captions, and outer int ranges.
 * @return Returns nothing; checks the inclusion of regions and axis order without GUI.
 */
static void geometry(void)
{
    static const int sizes[] = { 0, 1, 2, 3, 4, 7, 19, 20, 21, 39, 64, INT_MAX };
    static const int metrics[] = { 0, 1, 18, 100, INT_MAX };
    size_t x, y, font;
    int flags;
    for (x = 0; x < sizeof(sizes) / sizeof(*sizes); ++x)
    {
        for (y = 0; y < sizeof(sizes) / sizeof(*sizes); ++y)
        {
            for (font = 0; font < sizeof(metrics) / sizeof(*metrics); ++font)
            {
                for (flags = 0; flags < 64; ++flags)
                {
                    tkui_slider_layout_input input = sample();
                    tkui_slider_placement result;
                    input.bounds.left = INT_MIN;
                    input.bounds.right = INT_MIN + sizes[x];
                    input.bounds.top = 0;
                    input.bounds.bottom = sizes[y];
                    input.minimum = INT_MIN;
                    input.maximum = INT_MAX;
                    input.value = (flags & 1) ? INT_MIN : INT_MAX;
                    input.vertical = flags & 1;
                    input.reversed = flags & 2;
                    input.tick_placement = (flags >> 2) & 3;
                    input.ticks_visible = flags & 16;
                    input.label_count = (flags & 32) ? INT_MAX : 0;
                    input.font_height = metrics[font];
                    input.label_width = metrics[font];
                    input.padding = metrics[font];
                    CHECK(tkui_core_slider_layout(&input, &result));
                    contained(input.bounds, result.content);
                    contained(result.content, result.track);
                    contained(result.content, result.knob);
                    CHECK(result.axis_start <= result.axis_end);
                    CHECK(result.center >= result.axis_start && result.center <= result.axis_end);
                    CHECK(result.center == (input.reversed ? result.axis_start : result.axis_end));
                    CHECK(result.diameter >= 0 && result.diameter <= input.diameter);
                }
            }
        }
    }
}

/**
 * @brief Checks saturation, false inputs, atomicity and overlap of images.
 * @return Returns nothing; checks for zero dimensions and a full int coordinate range.
 */
static void transactions(void)
{
    tkui_slider_layout_input input = sample();
    tkui_slider_placement result, saved;

    union
    {
        tkui_slider_layout_input input;
        tkui_slider_placement output;
    } alias;

    int width = -1, height = -2;
    memset(&result, 0xAB, sizeof(result));
    saved = result;
    CHECK(!tkui_core_slider_layout(NULL, &result));
    CHECK(!memcmp(&saved, &result, sizeof(result)));
    input.bounds.left = INT_MIN;
    input.bounds.right = INT_MAX;
    CHECK(!tkui_core_slider_layout(&input, &result));
    CHECK(!memcmp(&saved, &result, sizeof(result)));
    input = sample();
    input.padding = -1;
    CHECK(!tkui_core_slider_measure(&input, &width, &height));
    CHECK(width == -1 && height == -2);
    CHECK(!tkui_core_slider_layout(&input, &result));
    CHECK(!memcmp(&saved, &result, sizeof(result)));
    input = sample();
    input.minimum = 101;
    CHECK(!tkui_core_slider_layout(&input, &result));
    CHECK(!memcmp(&saved, &result, sizeof(result)));
    input = sample();
    input.vertical = 1;
    input.padding = INT_MAX;
    input.label_count = INT_MAX;
    input.label_width = INT_MAX;
    input.font_height = INT_MAX;
    input.label_spacing = INT_MAX;
    input.label_gap = INT_MAX;
    input.preferred_lane = INT_MAX;
    input.preferred_tick_reserve = INT_MAX;
    input.tick_gap = INT_MAX;
    input.tick_length = INT_MAX;
    input.ticks_visible = 1;
    input.tick_placement = TKUI_SLIDER_TICKS_BOTH;
    CHECK(tkui_core_slider_measure(&input, &width, &height));
    CHECK(width == INT_MAX && height == INT_MAX);
    CHECK(tkui_core_slider_layout(&input, &result));
    contained(input.bounds, result.knob);
    alias.input = sample();
    CHECK(tkui_core_slider_layout(&alias.input, &result));
    CHECK(tkui_core_slider_layout(&alias.input, &alias.output));
    CHECK(!memcmp(&result, &alias.output, sizeof(result)));
}

/**
 * @brief Checks all palettes, including the recessed track, contrast, style, disabled and HC.
 * @return Nothing is returned; the source themes/styles are not changed and no resources are created.
 */
static void palettes(void)
{
    tkui_theme theme;
    tkui_style style;
    tkui_slider_appearance appearance;
    int preset, dark, amount;
    memset(&style, 0, sizeof(style));
    memset(&appearance, 0, sizeof(appearance));
    appearance.theme = &theme;
    appearance.style = &style;
    for (preset = 0; preset < TKUI_THEME_PRESET_COUNT; ++preset)
    {
        for (dark = 0; dark <= 1; ++dark)
        {
            tkui_slider_colors normal, pressed;
            tkui_slider_tick_colors label;
            CHECK(tkui_theme_resolve_preset(&theme,
                                            (tkui_theme_preset)preset,
                                            dark ? TKUI_THEME_MODE_DARK : TKUI_THEME_MODE_LIGHT,
                                            0) == TKUI_OK);
            appearance.background = theme.background;
            appearance.enabled = 1;
            appearance.high_contrast = 0;
            appearance.invalid = 0;
            style.override_mask = 0;
            normal = tkui_core_slider_colors(&appearance, 0, 0);
            pressed = tkui_core_slider_colors(&appearance, 255, 255);
            CHECK(normal.track ==
                  (preset == TKUI_THEME_NEUMORPHIC ? theme.surface : theme.control_border));
            CHECK(normal.track_border == theme.control_border && normal.active == theme.accent);
            if (preset == TKUI_THEME_NEUMORPHIC)
            {
                CHECK(tkui_color_contrast(normal.track_border, normal.track) >= 3.0);
                CHECK(tkui_color_contrast(normal.track_border, appearance.background) >= 3.0);
            }
            CHECK(normal.knob == (dark ? theme.text : theme.surface_raised));
            for (amount = 0; amount <= 255; amount += 51)
            {
                tkui_slider_colors colors = tkui_core_slider_colors(&appearance, amount, amount);
                CHECK(tkui_color_contrast(colors.knob_border, colors.knob) >= 3.0);
                CHECK(tkui_color_contrast(colors.knob_border, appearance.background) >= 3.0);
                CHECK(colors.knob == tkui_core_color_mix(normal.knob, pressed.knob, amount));
            }
            label = tkui_core_slider_tick_colors(&appearance, 1);
            CHECK(tkui_color_contrast(label.text, label.selection) >= 4.5);
            CHECK(label.selection == tkui_core_color_mix(theme.surface, theme.accent, 40));
            label = tkui_core_slider_tick_colors(&appearance, 0);
            CHECK(label.text == theme.text && label.tick == theme.control_border);
            style.override_mask = TKUI_STYLE_BACKGROUND | TKUI_STYLE_BORDER | TKUI_STYLE_TEXT;
            style.background = 0x123456;
            style.border = 0xabcdef;
            style.text = 0x234567;
            normal = tkui_core_slider_colors(&appearance, 120, 180);
            CHECK(normal.active == style.background && normal.knob == style.background);
            CHECK(normal.track_border == style.border && normal.knob_border == style.border);
            label = tkui_core_slider_tick_colors(&appearance, 1);
            CHECK(label.text == style.text && label.tick == style.border);
            CHECK(label.selection == tkui_core_color_mix(style.background, theme.accent, 40));
            appearance.enabled = 0;
            normal = tkui_core_slider_colors(&appearance, 255, 255);
            label = tkui_core_slider_tick_colors(&appearance, 1);
            CHECK(normal.knob == theme.disabled && normal.active == theme.muted);
            CHECK(label.text == theme.muted && label.tick == theme.muted);
            CHECK(label.selection == theme.disabled);
            appearance.enabled = 1;
            appearance.high_contrast = 1;
            for (amount = 0; amount <= 255; amount += 51)
            {
                tkui_slider_colors own = tkui_core_slider_colors(&appearance, amount, amount);
                tkui_slider_tick_colors own_label = tkui_core_slider_tick_colors(&appearance, 1);
                style.override_mask = 0;
                normal = tkui_core_slider_colors(&appearance, amount, amount);
                label = tkui_core_slider_tick_colors(&appearance, 1);
                CHECK(!memcmp(&own, &normal, sizeof(normal)));
                CHECK(!memcmp(&own_label, &label, sizeof(label)));
                CHECK(normal.track == theme.control_border);
                CHECK(label.text == theme.accent_text && label.selection == theme.accent);
                style.override_mask = TKUI_STYLE_BACKGROUND | TKUI_STYLE_BORDER | TKUI_STYLE_TEXT;
            }
            appearance.invalid = 1;
            normal = tkui_core_slider_colors(&appearance, 128, 128);
            label = tkui_core_slider_tick_colors(&appearance, 0);
            CHECK(normal.track_border == theme.error && normal.knob_border == theme.error);
            CHECK(label.tick == theme.error);
            appearance.high_contrast = 0;
            normal = tkui_core_slider_colors(&appearance, 128, 128);
            CHECK(normal.knob_border ==
                  tkui_core_validation_border_color(theme.error, style.background, 0));
        }
    }
}

/**
 * @brief Runs OS-independent geometry and slider palette checks.
 * @return 0 for success; 1 for size, geometry, atomicity, or color violations.
 */
int main(void)
{
    examples();
    geometry();
    transactions();
    palettes();
    return failures ? 1 : 0;
}
