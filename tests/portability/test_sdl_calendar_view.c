/** @file test_sdl_calendar_view.c @brief CPU Calendar, independence, glyph/clip and memory failures. */
#include "../../src/platform/tkui_sdl_calendar_view.h"
#include "../../src/platform/tkui_sdl_app_text_internal.h"
#include "../tkui_test_hooks.h"
#include <tactik/core/tkui_system.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/** @brief Errors are retained independently of NDEBUG. */
static int failures;

/**
 * @brief Logs the violation with a line number.
 * @param valid Nonzero on success.
 * @param line Source line number.
 * @return No return value. Increments failures if the assertion fails.
 */
static void check(int valid, int line)
{
    if (!valid)
    {
        fprintf(stderr, "Calendar view: %d\n", line);
        ++failures;
    }
}

/** @brief Calculates the check once, including Release. */
#define CHECK(value) check(!!(value), __LINE__)

/** @brief The size of the framebuffer, sufficient for full and high reference text. */
enum
{
    WIDTH = 400,
    HEIGHT = 480,
    PIXELS = WIDTH * HEIGHT
};

/**
 * @brief Creates repeating parameters with separate view year and selected date.
 * @param theme Mandatory output of light theme.
 * @param style Requires blank style output.
 * @param state Mandatory exit of Calendar model.
 * @param labels Required output of borrowed UTF-8 captions with static lifetime.
 * @param path Non-null, borrowed path to the test fixture.
 * @return Parameters with references to outputs; the caller stores them until the create returns.
 */
static tkui_sdl_calendar_options options(tkui_theme *theme,
                                         tkui_style *style,
                                         tkui_calendar_state *state,
                                         tkui_sdl_calendar_labels *labels,
                                         const char *path)
{
    tkui_sdl_calendar_options config = { 0 };
    tkui_widget_state widget;
    int index;
    tkui_theme_light(theme);
    memset(style, 0, sizeof(*style));
    tkui_widget_state_init(&widget, NULL, NULL, TKUI_CALENDAR, 1);
    *state = widget.calendar;
    state->date.year = state->year = 2024;
    state->date.month = state->month = 2;
    state->date.day = 29;
    labels->title = "AgЙру & 2024";
    labels->today = "Сегодня: 29 февраля 2024";
    for (index = 0; index < 7; ++index)
    {
        labels->weekdays[index] = "Дн";
    }
    for (index = 0; index < 12; ++index)
    {
        labels->months[index] = "AgЙру";
    }
    config.theme = theme;
    config.style = style;
    config.state = state;
    config.labels = labels;
    config.path = path;
    config.bounds.left = 5;
    config.bounds.top = 4;
    config.bounds.right = WIDTH - 5;
    config.bounds.bottom = HEIGHT - 4;
    config.today = state->date;
    config.scale = 1;
    config.enabled = 1;
    return config;
}

/**
 * @brief Initializes the surface without changing the pixel buffer.
 * @param pixels Borrowed array of pixels PIXELS, not NULL.
 * @param clip The cut-off area by value.
 * @return Surface with opaque alpha and a given clip.
 */
static tkui_raster_surface surface_for(uint32_t *pixels, tkui_core_rect clip)
{
    tkui_raster_surface surface = { 0 };
    surface.pixels = pixels;
    surface.width = WIDTH;
    surface.height = HEIGHT;
    surface.stride_pixels = WIDTH;
    surface.alpha = 0xff000000u;
    surface.clip = clip;
    return surface;
}

/**
 * @brief Draws the finished image without selections and controls the retention of framebuffer fields.
 * @param view A non-null, initialized snapshot.
 * @param pixels Borrowed array of pixels PIXELS, not NULL.
 * @param clip Area of dirty clip.
 * @param now The monotonous transition time in milliseconds.
 * @return Returns nothing; all surface fields are preserved.
 */
static void draw(tkui_sdl_calendar_view *view, uint32_t *pixels, tkui_core_rect clip, uint32_t now)
{
    tkui_raster_surface surface = surface_for(pixels, clip), previous = surface;
    tkui_test_fail_allocations_after(0);
    CHECK(tkui_sdl_calendar_view_draw(view, &surface, now, 1) == TKUI_OK);
    tkui_test_reset_allocations();
    CHECK(!memcmp(&surface, &previous, sizeof(surface)));
}

/**
 * @brief Checks all creation failures and checks the release of the full/partial snapshot.
 * @param path Non-null, borrowed path to the test fixture.
 * @return Returns nothing; the source captions and model are preserved on failure.
 */
static void ownership_cases(const char *path)
{
    tkui_theme theme;
    tkui_style style;
    tkui_calendar_state state;
    tkui_sdl_calendar_labels labels;
    tkui_sdl_calendar_options config = options(&theme, &style, &state, &labels, path);
    tkui_sdl_calendar_view *view = NULL;
    size_t baseline = tkui_test_live_allocations(), attempt;
    for (attempt = 0; attempt < 20000; ++attempt)
    {
        tkui_status status;
        tkui_test_fail_allocations_after(attempt);
        status = tkui_sdl_calendar_view_create(&config, &view);
        tkui_test_reset_allocations();
        if (status == TKUI_OK)
        {
            break;
        }
        CHECK(status == TKUI_ERROR_MEMORY && !view);
        CHECK(tkui_test_live_allocations() == baseline);
        CHECK(state.date.day == 29 && !strcmp(labels.title, "AgЙру & 2024"));
    }
    CHECK(view && attempt < 20000);
    tkui_sdl_calendar_view_destroy(view);
    CHECK(tkui_test_live_allocations() == baseline);
    labels.title = "\xff";
    CHECK(tkui_sdl_calendar_view_create(&config, &view) == TKUI_ERROR_ARGUMENT && !view);
    CHECK(tkui_test_live_allocations() == baseline);
    CHECK(tkui_sdl_calendar_view_create(NULL, &view) == TKUI_ERROR_ARGUMENT && !view);
    CHECK(tkui_sdl_calendar_view_draw(NULL, NULL, 0, 0) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_sdl_calendar_view_hit(NULL, 0, 0) == TKUI_CORE_CALENDAR_NONE);
}

/**
 * @brief Compares full/dirty, state and source independence in all presets and levels.
 * @param path Non-null, borrowed path to the test fixture.
 * @return Returns nothing; checks normal/explicit/disabled/HC styles at 125/200% DPI.
 */
static void rendering_cases(const char *path)
{
    uint32_t *full = (uint32_t *)malloc(PIXELS * sizeof(*full));
    uint32_t *dirty = (uint32_t *)malloc(PIXELS * sizeof(*dirty));
    tkui_core_rect whole = { 0, 0, WIDTH, HEIGHT }, partial = { 21, 17, 310, 419 };
    int preset, mode, variant, level, index;
    CHECK(full && dirty);
    if (!full || !dirty)
    {
        free(full);
        free(dirty);
        return;
    }
    for (preset = TKUI_THEME_GOLD; preset < TKUI_THEME_PRESET_COUNT; ++preset)
    {
        for (mode = TKUI_THEME_MODE_LIGHT; mode <= TKUI_THEME_MODE_DARK; ++mode)
        {
            for (variant = 0; variant < 4; ++variant)
            {
                for (level = TKUI_CALENDAR_DAYS; level <= TKUI_CALENDAR_YEARS; ++level)
                {
                    tkui_theme theme;
                    tkui_style style;
                    tkui_calendar_state state;
                    tkui_sdl_calendar_labels labels;
                    tkui_sdl_calendar_options config =
                        options(&theme, &style, &state, &labels, path);
                    tkui_sdl_calendar_view *view = NULL;
                    tkui_calendar_layout layout;
                    int width, height, target;
                    CHECK(tkui_theme_resolve_preset(
                              &theme, (tkui_theme_preset)preset, (tkui_theme_mode)mode, 0) ==
                          TKUI_OK);
                    state.view = (tkui_calendar_view)level;
                    state.picker_index = 1;
                    config.scale = variant & 1 ? 2.0f : 1.25f;
                    config.enabled = variant != 2;
                    config.high_contrast = variant == 3;
                    config.alignment = (tkui_text_alignment)(preset % 3);
                    if (variant == 1 || variant == 3)
                    {
                        style.override_mask = TKUI_STYLE_BACKGROUND | TKUI_STYLE_TEXT |
                                              TKUI_STYLE_BORDER | TKUI_STYLE_PADDING |
                                              TKUI_STYLE_RADIUS;
                        style.background = 0x123456;
                        style.text = 0xfedcba;
                        style.border = 0xabcdef;
                        style.padding = 20;
                        style.radius = 3;
                    }
                    if (config.high_contrast)
                    {
                        tkui_system_preferences preferences;
                        tkui_theme effective;
                        tkui_system_preferences_init(&preferences);
                        preferences.high_contrast = 1;
                        preferences.window = 0;
                        preferences.text = 0xffffff;
                        preferences.highlight = 0xffff00;
                        preferences.highlight_text = 0;
                        CHECK(tkui_system_effective_theme(&theme, &preferences, &effective) ==
                              TKUI_OK);
                        theme = effective;
                    }
                    CHECK(tkui_sdl_calendar_view_create(&config, &view) == TKUI_OK);
                    if (!view)
                    {
                        continue;
                    }
                    CHECK(tkui_sdl_calendar_view_metrics(view, &layout, &width, &height) ==
                          TKUI_OK);
                    CHECK(width > 0 && height > 0 && layout.font_height > 0);
                    target = tkui_sdl_calendar_view_hit(view, layout.title.left, layout.title.top);
                    CHECK(target == (config.enabled && level != TKUI_CALENDAR_YEARS
                                         ? TKUI_CORE_CALENDAR_HEADER
                                         : TKUI_CORE_CALENDAR_NONE));
                    tkui_sdl_calendar_view_motion(view, target, target, 1, 1, 0);
                    for (index = 0; index < PIXELS; ++index)
                    {
                        full[index] = dirty[index] = 0xff987654u;
                    }
                    draw(view, full, whole, 60);
                    draw(view, dirty, partial, 60);
                    for (index = 0; index < PIXELS; ++index)
                    {
                        int x = index % WIDTH, y = index / WIDTH;
                        int inside = x >= partial.left && x < partial.right && y >= partial.top &&
                                     y < partial.bottom;
                        CHECK(dirty[index] == (inside ? full[index] : 0xff987654u));
                    }
                    /* After create the snapshot does not depend on any input object. */
                    memset(&theme, 0, sizeof(theme));
                    memset(&style, 0, sizeof(style));
                    memset(&state, 0, sizeof(state));
                    memset(&labels, 0, sizeof(labels));
                    for (index = 0; index < PIXELS; ++index)
                    {
                        dirty[index] = 0xff987654u;
                    }
                    draw(view, dirty, whole, 60);
                    CHECK(!memcmp(full, dirty, PIXELS * sizeof(*full)));
                    CHECK(!tkui_sdl_calendar_view_motion(view, target, target, 0, 1, 61));
                    tkui_sdl_calendar_view_destroy(view);
                }
            }
        }
    }
    free(full);
    free(dirty);
}

/**
 * @brief Compares the entire compact heading with an independent superscript of the same font.
 * @param path Non-null, borrowed path to the test fixture.
 * @return Returns nothing; Aggro outlines, padding, and all alignments do not trim the glyph.
 */
static void glyph_cases(const char *path)
{
    uint32_t *full = (uint32_t *)malloc(PIXELS * sizeof(*full));
    uint32_t *reference = (uint32_t *)malloc(PIXELS * sizeof(*reference));
    tkui_core_rect whole = { 0, 0, WIDTH, HEIGHT };
    int size, alignment, padding, index;
    CHECK(full && reference);
    if (!full || !reference)
    {
        free(full);
        free(reference);
        return;
    }
    for (size = 12; size <= 22; size += 10)
    {
        for (alignment = TKUI_TEXT_ALIGN_LEFT; alignment <= TKUI_TEXT_ALIGN_RIGHT; ++alignment)
        {
            for (padding = 0; padding <= 25; padding += 25)
            {
                tkui_theme theme;
                tkui_style style;
                tkui_calendar_state state;
                tkui_sdl_calendar_labels labels;
                tkui_sdl_calendar_options config = options(&theme, &style, &state, &labels, path);
                tkui_sdl_calendar_view *view = NULL;
                tkui_caption_view *caption = NULL;
                tkui_label_model *model = NULL;
                tkui_text_font *font = NULL;
                tkui_calendar_layout layout;
                tkui_core_rect tall;
                tkui_raster_surface surface;
                int width, height, x, y;
                style.override_mask = TKUI_STYLE_BACKGROUND | TKUI_STYLE_TEXT | TKUI_STYLE_BORDER |
                                      TKUI_STYLE_RADIUS | TKUI_STYLE_PADDING | TKUI_STYLE_FONT_SIZE;
                style.background = style.border = 0xffffff;
                style.text = 0;
                style.radius = 0;
                style.padding = padding;
                style.font_size = size;
                labels.title = "AgЙру";
                config.alignment = (tkui_text_alignment)alignment;
                state.today_visible = 0;
                CHECK(tkui_sdl_calendar_view_create(&config, &view) == TKUI_OK);
                CHECK(tkui_sdl_calendar_view_metrics(view, &layout, &width, &height) == TKUI_OK);
                tkui_sdl_calendar_view_destroy(view);
                view = NULL;
                config.bounds.bottom = config.bounds.top + 8 * layout.font_height + 2;
                CHECK(tkui_sdl_calendar_view_create(&config, &view) == TKUI_OK);
                CHECK(tkui_sdl_calendar_view_metrics(view, &layout, &width, &height) == TKUI_OK);
                CHECK(layout.title.bottom - layout.title.top >= layout.font_height);
                CHECK(tkui_sdl_app_font_open(NULL, &theme, &style, 1, 0, path, 0, &font) ==
                      TKUI_OK);
                CHECK(tkui_label_model_create(labels.title, &model) == TKUI_OK);
                CHECK(tkui_caption_view_create(model, font, &caption) == TKUI_OK);
                tall = layout.title;
                tall.top += 80;
                tall.bottom += 160;
                CHECK(tkui_caption_view_prepare(
                          caption, &tall, 1, 1, (tkui_text_alignment)alignment) == TKUI_OK);
                for (index = 0; index < PIXELS; ++index)
                {
                    full[index] = reference[index] = 0xffffffffu;
                }
                surface = surface_for(reference, whole);
                CHECK(tkui_caption_view_draw(caption, &surface, 0) == TKUI_OK);
                draw(view, full, whole, 0);
                for (y = tall.top; y < tall.bottom; ++y)
                {
                    for (x = tall.left; x < tall.right; ++x)
                    {
                        int compact_y = y - 120;
                        CHECK(reference[y * WIDTH + x] ==
                              (compact_y >= layout.title.top && compact_y < layout.title.bottom
                                   ? full[compact_y * WIDTH + x]
                                   : 0xffffffffu));
                    }
                }
                tkui_caption_view_destroy(caption);
                tkui_label_model_destroy(model);
                tkui_text_font_destroy(font);
                tkui_sdl_calendar_view_destroy(view);
            }
        }
    }
    free(full);
    free(reference);
}

/**
 * @brief Checks for continuation of transitions, negotiated channels, and empty component.
 * @param path Non-null, borrowed path to the test fixture.
 * @return Returns nothing; in idle/disabled/HC no additional frames are required.
 */
static void motion_cases(const char *path)
{
    tkui_theme theme;
    tkui_style style;
    tkui_calendar_state state;
    tkui_sdl_calendar_labels labels;
    tkui_sdl_calendar_options config = options(&theme, &style, &state, &labels, path);
    tkui_sdl_calendar_view *view = NULL, *next = NULL;
    CHECK(tkui_sdl_calendar_view_create(&config, &view) == TKUI_OK);
    CHECK(tkui_sdl_calendar_view_motion(view, TKUI_CORE_CALENDAR_HEADER, -1, 1, 1, 0));
    CHECK(tkui_sdl_calendar_view_create(&config, &next) == TKUI_OK);
    tkui_sdl_calendar_view_copy_motion(next, view);
    CHECK(tkui_sdl_calendar_view_motion(next, -1, -1, 1, 1, 60));
    CHECK(!tkui_sdl_calendar_view_motion(next, -1, -1, 1, 1, 180));
    CHECK(tkui_sdl_calendar_view_motion(view, -1, -1, 1, 1, 60));
    CHECK(!tkui_sdl_calendar_view_motion(view, -1, -1, 1, 1, 180));
    CHECK(tkui_sdl_calendar_view_motion(view, -2, -2, 1, 1, 200));
    CHECK(!tkui_sdl_calendar_view_motion(view, -2, -2, 0, 1, 201));
    CHECK(!tkui_sdl_calendar_view_motion(view, -2, -2, 1, 0, 202));
    tkui_sdl_calendar_view_destroy(next);
    tkui_sdl_calendar_view_destroy(view);
    config.bounds.right = config.bounds.left;
    config.bounds.bottom = config.bounds.top;
    CHECK(tkui_sdl_calendar_view_create(&config, &view) == TKUI_OK);
    CHECK(tkui_sdl_calendar_view_hit(view, 5, 4) == TKUI_CORE_CALENDAR_NONE);
    CHECK(!tkui_sdl_calendar_view_motion(view, -2, -2, 1, 1, 0));
    tkui_sdl_calendar_view_destroy(view);
}

/**
 * @brief Runs the Calendar CPU check with its own resource balance.
 * @param argc The program name and the fixture path are required.
 * @param argv Borrowing CRT arguments, not NULL.
 * @return Zero for success, one for violations, 2 for failed launch.
 */
int main(int argc, char **argv)
{
    size_t baseline = tkui_test_live_allocations();
    if (argc != 2)
    {
        return 2;
    }
    ownership_cases(argv[1]);
    rendering_cases(argv[1]);
    glyph_cases(argv[1]);
    motion_cases(argv[1]);
    CHECK(tkui_test_live_allocations() == baseline);
    return failures ? 1 : 0;
}
