/** @file test_sdl_breadcrumb_view.c @brief CPU snapshot paths, clipping, states and memory failures. */
#include "../../src/platform/tkui_sdl_breadcrumb_view.h"
#include "../tkui_test_hooks.h"
#include <tactik/core/tkui_theme.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int failures;

/**
 * @brief Record a failed check even when NDEBUG is defined.
 * @param condition Nonzero on success.
 * @param line The number of the row to check.
 * @return No return value. Increments failures on error.
 */
static void check(int condition, int line)
{
    if (!condition)
    {
        fprintf(stderr, "breadcrumb view: %d\n", line);
        ++failures;
    }
}

#define CHECK(condition) check(!!(condition), __LINE__)

/**
 * @brief Creates repeatable settings with the real fixture font.
 * @param theme Mandatory output of light theme.
 * @param style Requires a zero style output.
 * @param path Borrowed font path, not NULL.
 * @return Parameters of a line with a width of 220 and a height of 40 physical pixels.
 */
static tkui_sdl_breadcrumb_options options(tkui_theme *theme, tkui_style *style, const char *path)
{
    tkui_sdl_breadcrumb_options result = { 0 };
    CHECK(tkui_theme_resolve_preset(theme, TKUI_THEME_GOLD, TKUI_THEME_MODE_LIGHT, 0) == TKUI_OK);
    memset(style, 0, sizeof(*style));
    result.theme = theme;
    result.style = style;
    result.path = path;
    result.bounds.left = 5;
    result.bounds.top = 4;
    result.bounds.right = 225;
    result.bounds.bottom = 44;
    result.scale = 1;
    result.enabled = 1;
    return result;
}

/**
 * @brief Creates a path with literal ampersands, Unicode, and borrowed data.
 * @param model Required empty record without its own resources.
 * @return It does not return anything; the resources are owned by the model until it is used.
 */
static void populate(tkui_combo_model *model)
{
    tkui_core_combo_model_init(model);
    CHECK(tkui_core_combo_model_insert(model, 0, "Root & files", NULL) == TKUI_OK);
    CHECK(tkui_core_combo_model_insert(model, 1, "Папка Ж", model) == TKUI_OK);
    CHECK(tkui_core_combo_model_insert(model, 2, "AgЙру 🚀", NULL) == TKUI_OK);
}

/**
 * @brief Draws a frame in the specified framebuffer with the caller clip.
 * @param view A non-null, initialized snapshot.
 * @param pixels Required array of 240*80 pixels, not initialized by function.
 * @param theme The enabled background color theme, not NULL.
 * @param clip Mandatory partial redrawing area in physical pixels.
 * @param now Monotonic millisecond transitions.
 * @return Returns nothing; controls no allocations when drawing.
 */
static void draw(tkui_sdl_breadcrumb_view *view,
                 uint32_t *pixels,
                 const tkui_theme *theme,
                 const tkui_core_rect *clip,
                 uint32_t now)
{
    tkui_raster_surface surface = { 0 };
    surface.pixels = pixels;
    surface.width = 240;
    surface.height = 80;
    surface.stride_pixels = 240;
    surface.alpha = 0xff000000u;
    surface.clip = *clip;
    tkui_test_fail_allocations_after(0);
    CHECK(tkui_sdl_breadcrumb_view_draw(view, &surface, now, theme->surface, 1, 2) == TKUI_OK);
    tkui_test_reset_allocations();
    CHECK(memcmp(&surface.clip, clip, sizeof(*clip)) == 0);
}

/**
 * @brief Checks rollback of each creation failure, independence and hit against the overall layout.
 * @param path Non-null, borrowed path to the test fixture.
 * @return Nothing returns; all own resources are released.
 */
static void ownership_cases(const char *path)
{
    tkui_combo_model model;
    tkui_theme theme;
    tkui_style style;
    tkui_sdl_breadcrumb_options config = options(&theme, &style, path);
    tkui_sdl_breadcrumb_view *view = NULL;
    tkui_breadcrumb_layout layout;
    size_t attempt, baseline;
    int width, height, success = 0;
    populate(&model);
    baseline = tkui_test_live_allocations();
    for (attempt = 0; attempt < 10000; ++attempt)
    {
        tkui_status status;
        tkui_test_fail_allocations_after(attempt);
        status = tkui_sdl_breadcrumb_view_create(&model, &config, &view);
        tkui_test_reset_allocations();
        if (status == TKUI_OK)
        {
            success = 1;
            break;
        }
        CHECK(status == TKUI_ERROR_MEMORY && !view);
        CHECK(tkui_test_live_allocations() == baseline);
        CHECK(model.count == 3 && strcmp(model.items[0].text, "Root & files") == 0);
    }
    CHECK(success && view);
    tkui_core_combo_model_dispose(&model);
    if (view)
    {
        CHECK(tkui_sdl_breadcrumb_view_metrics(view, &layout, &width, &height) == TKUI_OK);
        CHECK(width > 0 && height >= theme.control_height);
        CHECK(tkui_sdl_breadcrumb_view_hit(view, 225, 10) == -1);
        CHECK(tkui_sdl_breadcrumb_view_hit(view, 8, 44) == -1);
        CHECK(tkui_sdl_breadcrumb_view_hit(view, 8, 10) ==
              (layout.first_visible ? TKUI_CORE_BREADCRUMB_OVERFLOW : 0));
        tkui_sdl_breadcrumb_view_destroy(view);
    }
    CHECK(tkui_sdl_breadcrumb_view_create(NULL, &config, &view) == TKUI_ERROR_ARGUMENT && !view);
    CHECK(tkui_sdl_breadcrumb_view_draw(NULL, NULL, 0, 0, 0, 0) == TKUI_ERROR_ARGUMENT);
}

/**
 * @brief Compares full and partial drawings of all presets, scale, HC and style.
 * @param path Non-null, borrowed path to the test fixture.
 * @return Returns nothing; real captions and separators are checked in the overall clip.
 */
static void rendering_cases(const char *path)
{
    tkui_combo_model model;
    tkui_theme theme;
    tkui_style style;
    tkui_sdl_breadcrumb_options config = options(&theme, &style, path);
    tkui_core_rect whole = { 0, 0, 240, 80 }, partial = { 17, 9, 196, 33 };
    uint32_t *full = (uint32_t *)malloc(240 * 80 * sizeof(*full));
    uint32_t *dirty = (uint32_t *)malloc(240 * 80 * sizeof(*dirty));
    int preset, mode, scale, hc, index;
    populate(&model);
    CHECK(full && dirty);
    if (!full || !dirty)
    {
        free(full);
        free(dirty);
        tkui_core_combo_model_dispose(&model);
        return;
    }
    for (preset = TKUI_THEME_GOLD; preset < TKUI_THEME_PRESET_COUNT; ++preset)
    {
        for (mode = TKUI_THEME_MODE_LIGHT; mode <= TKUI_THEME_MODE_DARK; ++mode)
        {
            CHECK(tkui_theme_resolve_preset(
                      &theme, (tkui_theme_preset)preset, (tkui_theme_mode)mode, 0) == TKUI_OK);
            for (scale = 1; scale <= 2; ++scale)
            {
                for (hc = 0; hc <= 1; ++hc)
                {
                    tkui_sdl_breadcrumb_view *view = NULL, *overridden = NULL;
                    config.scale = scale == 1 ? 1.25f : 2.0f;
                    config.alignment = (tkui_text_alignment)(preset % 3);
                    config.high_contrast = hc;
                    config.enabled = scale == 1;
                    memset(&style, 0, sizeof(style));
                    CHECK(tkui_sdl_breadcrumb_view_create(&model, &config, &view) == TKUI_OK);
                    if (!view)
                    {
                        continue;
                    }
                    for (index = 0; index < 240 * 80; ++index)
                    {
                        full[index] = dirty[index] = 0xff123456u;
                    }
                    draw(view, full, &theme, &whole, 0);
                    draw(view, dirty, &theme, &partial, 0);
                    for (index = 0; index < 240 * 80; ++index)
                    {
                        int x = index % 240, y = index / 240;
                        int inside = x >= partial.left && x < partial.right && y >= partial.top &&
                                     y < partial.bottom;
                        CHECK(dirty[index] == (inside ? full[index] : 0xff123456u));
                    }
                    style.override_mask = TKUI_STYLE_PADDING | TKUI_STYLE_TEXT;
                    if (!hc)
                    {
                        style.override_mask |= TKUI_STYLE_FONT_SIZE;
                    }
                    style.padding = 25;
                    style.font_size = 22;
                    style.text = 0x800040;
                    CHECK(tkui_sdl_breadcrumb_view_create(&model, &config, &overridden) == TKUI_OK);
                    if (overridden)
                    {
                        for (index = 0; index < 240 * 80; ++index)
                        {
                            dirty[index] = 0xff123456u;
                        }
                        draw(overridden, dirty, &theme, &whole, 0);
                        CHECK(hc ? memcmp(full, dirty, 240 * 80 * sizeof(*full)) == 0
                                 : memcmp(full, dirty, 240 * 80 * sizeof(*full)) != 0);
                    }
                    tkui_sdl_breadcrumb_view_destroy(overridden);
                    tkui_sdl_breadcrumb_view_destroy(view);
                }
            }
        }
    }
    free(full);
    free(dirty);
    tkui_core_combo_model_dispose(&model);
}

/**
 * @brief Tests continuity of transition from current state, disconnection and compact boundaries.
 * @param path Non-null, borrowed path to the test fixture.
 * @return Nothing returned; channels do not require frames after completion or reset.
 */
static void motion_cases(const char *path)
{
    tkui_combo_model model;
    tkui_theme theme;
    tkui_style style;
    tkui_sdl_breadcrumb_options config = options(&theme, &style, path);
    tkui_sdl_breadcrumb_view *view = NULL;
    populate(&model);
    CHECK(tkui_sdl_breadcrumb_view_create(&model, &config, &view) == TKUI_OK);
    if (view)
    {
        int hover = tkui_sdl_breadcrumb_view_hit(view, 8, 10);
        CHECK(tkui_sdl_breadcrumb_view_motion(view, hover, -1, 1, 1, 0));
        CHECK(tkui_sdl_breadcrumb_view_motion(view, -1, -1, 1, 1, 60));
        CHECK(!tkui_sdl_breadcrumb_view_motion(view, -1, -1, 1, 1, 180));
        CHECK(tkui_sdl_breadcrumb_view_motion(view, hover, hover, 1, 1, 200));
        CHECK(!tkui_sdl_breadcrumb_view_motion(view, hover, hover, 0, 1, 201));
        CHECK(!tkui_sdl_breadcrumb_view_motion(view, hover, hover, 1, 0, 202));
        tkui_sdl_breadcrumb_view_destroy(view);
    }
    config.bounds.right = config.bounds.left;
    config.bounds.bottom = config.bounds.top;
    CHECK(tkui_sdl_breadcrumb_view_create(&model, &config, &view) == TKUI_OK);
    CHECK(tkui_sdl_breadcrumb_view_hit(view, 5, 4) == -1);
    tkui_sdl_breadcrumb_view_destroy(view);
    tkui_core_combo_model_dispose(&model);
}

/**
 * @brief Compares all text in a compact string with a high enough sample.
 * @param path Non-null, borrowed path to the test fixture.
 * @return Nothing returns; large indents do not cut the upper and lower yields.
 */
static void compact_cases(const char *path)
{
    tkui_combo_model model;
    tkui_theme theme;
    tkui_style style;
    tkui_sdl_breadcrumb_options config = options(&theme, &style, path);
    uint32_t *pixels = (uint32_t *)malloc(2 * 240 * 80 * sizeof(*pixels));
    int size, alignment, index;
    CHECK(pixels);
    if (!pixels)
    {
        return;
    }
    tkui_core_combo_model_init(&model);
    CHECK(tkui_core_combo_model_insert(&model, 0, "AgЙру", NULL) == TKUI_OK);
    for (size = 12; size <= 16; size += 4)
    {
        for (alignment = TKUI_TEXT_ALIGN_LEFT; alignment <= TKUI_TEXT_ALIGN_RIGHT; ++alignment)
        {
            tkui_sdl_breadcrumb_view *views[2] = { NULL, NULL };
            int sample;
            style.override_mask = TKUI_STYLE_PADDING | TKUI_STYLE_FONT_SIZE;
            style.padding = 20;
            style.font_size = size;
            config.alignment = (tkui_text_alignment)alignment;
            for (sample = 0; sample < 2; ++sample)
            {
                tkui_raster_surface surface = { 0 };
                config.bounds.bottom = config.bounds.top + (sample ? 64 : 24);
                CHECK(tkui_sdl_breadcrumb_view_create(&model, &config, &views[sample]) == TKUI_OK);
                for (index = 0; index < 240 * 80; ++index)
                {
                    pixels[sample * 240 * 80 + index] = 0xff000000u | theme.surface;
                }
                surface.pixels = pixels + sample * 240 * 80;
                surface.width = 240;
                surface.height = 80;
                surface.stride_pixels = 240;
                surface.alpha = 0xff000000u;
                surface.clip.right = 240;
                surface.clip.bottom = 80;
                CHECK(tkui_sdl_breadcrumb_view_draw(
                          views[sample], &surface, 0, theme.surface, 0, 0) == TKUI_OK);
            }
            if (views[0] && views[1])
            {
                int y;
                for (y = 4; y < 28; ++y)
                {
                    CHECK(memcmp(pixels + y * 240,
                                 pixels + 240 * 80 + (y + 20) * 240,
                                 240 * sizeof(*pixels)) == 0);
                }
                /* The high sample does not contain omitted glyph strings outside the comparison. */
                for (y = 4; y < 68; ++y)
                {
                    if (y < 24 || y >= 48)
                    {
                        for (index = 5; index < 225; ++index)
                        {
                            CHECK(pixels[240 * 80 + y * 240 + index] ==
                                  (0xff000000u | theme.surface));
                        }
                    }
                }
            }
            tkui_sdl_breadcrumb_view_destroy(views[0]);
            tkui_sdl_breadcrumb_view_destroy(views[1]);
        }
    }
    tkui_core_combo_model_dispose(&model);
    free(pixels);
}

/**
 * @brief Starts the CPU to check the path string with its own resource counter.
 * @param argc The program name and the font fixture path are required.
 * @param argv Borrowing CRT arguments, not NULL.
 * @return 0 if all scenarios are successful, otherwise 1 or 2 if the run is not successful.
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
    motion_cases(argv[1]);
    compact_cases(argv[1]);
    CHECK(tkui_test_live_allocations() == baseline);
    return failures ? 1 : 0;
}
