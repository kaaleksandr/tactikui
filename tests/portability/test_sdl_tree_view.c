/** @file test_sdl_tree_view.c @brief TreeView screenshot, real glyph pixels, themes, clip and OOM. */
/* Optional capture uses the portable CRT fopen/getenv also on Windows. */
#define _CRT_SECURE_NO_WARNINGS
#include "../../src/platform/tkui_sdl_tree_view.h"
#include "../../src/platform/tkui_sdl_app_text_internal.h"
#include "../tkui_test_hooks.h"
#include <tactik/core/tkui_theme.h>
#include <stdio.h>
#include <limits.h>
#include <stdlib.h>
#include <string.h>
static int failures;

/**
 * @brief Record a failed check even when NDEBUG is defined.
 * @param condition Nonzero on success.
 * @param line The row number of the condition to be tested.
 * @return No return value. Increments failures on error.
 */
static void check(int condition, int line)
{
    if (!condition)
    {
        fprintf(stderr, "tree view: %d\n", line);
        ++failures;
    }
}

#define CHECK(value) check(!!(value), __LINE__)

/**
 * @brief Creates repeating parameters with the fixture font.
 * @param theme Mandatory exit of the resolved light theme.
 * @param style Requires a zero style output.
 * @param path The borrowed path of the font fixture before returning create is not NULL.
 * @return Parameters of the visible image without the current node with a 20 DIP offset.
 */
static tkui_sdl_tree_view_options options(tkui_theme *theme, tkui_style *style, const char *path)
{
    tkui_sdl_tree_view_options value = { 0 };
    CHECK(tkui_theme_resolve_preset(theme, TKUI_THEME_GOLD, TKUI_THEME_MODE_LIGHT, 0) == TKUI_OK);
    memset(style, 0, sizeof(*style));
    value.theme = theme;
    value.style = style;
    value.path = path;
    value.scale = 1;
    value.enabled = 1;
    value.animate = 1;
    value.width = 360;
    value.height = 160;
    value.indentation = 20;
    value.current = -1;
    return value;
}

/**
 * @brief Creates its own framebuffer and draws an independent snapshot.
 * @param view A non-null, initialized snapshot.
 * @param width Width of framebuffer 1..32767 px.
 * @param height Framebuffer height 1..32767 px.
 * @param now Monotone milliseconds for visual transitions.
 * @return Own CRT memory for free or NULL on error; TUI leaks are checked separately.
 */
static uint32_t *frame(tkui_sdl_tree_view *view, int width, int height, uint32_t now)
{
    size_t count = (size_t)width * height, index;
    uint32_t *pixels = (uint32_t *)malloc(count * sizeof(*pixels));
    tkui_raster_surface surface = { 0 };
    CHECK(pixels);
    if (!pixels)
    {
        return NULL;
    }
    for (index = 0; index < count; ++index)
    {
        pixels[index] = 0xff123456u;
    }
    surface.pixels = pixels;
    surface.width = width;
    surface.height = height;
    surface.stride_pixels = (size_t)width;
    surface.clip.right = width;
    surface.clip.bottom = height;
    surface.alpha = 0xff000000u;
    CHECK(tkui_sdl_tree_view_draw(view, &surface, now) == TKUI_OK);
    return pixels;
}

/**
 * @brief Saves an optional PPM sample for visual preview of the scene.
 * @param pixels Borrowed opaque framebuffer or NULL on test failure.
 * @param width The width of the framebuffer in physical pixels.
 * @param height The height of the framebuffer in physical pixels.
 * @return Returns nothing; path specifies TACTIK_TREE_CAPTURE, without it there are no files.
 */
static void capture(const uint32_t *pixels, int width, int height)
{
    const char *path = getenv("TACTIK_TREE_CAPTURE");
    FILE *file;
    int index;
    if (!path || !pixels)
    {
        return;
    }
    file = fopen(path, "wb");
    CHECK(file);
    if (!file)
    {
        return;
    }
    fprintf(file, "P6\n%d %d\n255\n", width, height);
    for (index = 0; index < width * height; ++index)
    {
        fputc((int)((pixels[index] >> 16) & 255), file);
        fputc((int)((pixels[index] >> 8) & 255), file);
        fputc((int)(pixels[index] & 255), file);
    }
    CHECK(fclose(file) == 0);
}

/**
 * @brief Checks all preparation failures, permanent ID hit test and independent ownership of the drawing.
 * @param path Non-null, borrowed path to the test fixture.
 * @return Returns nothing; the old snapshot survives the removal of the source model.
 */
static void resources(const char *path)
{
    tkui_tree_model model;
    tkui_theme theme;
    tkui_style style;
    tkui_sdl_tree_view_options config = options(&theme, &style, path);
    tkui_sdl_tree_view *view = NULL;
    tkui_list_layout layout;
    tkui_tree_hit_part part;
    int root, child, grandchild, sibling, lazy, attempt, success = 0;
    size_t baseline = tkui_test_live_allocations(), owned;
    tkui_core_tree_model_init(&model);
    CHECK(tkui_core_tree_model_insert(&model, -1, -1, "Root Ж", NULL, &root) == TKUI_OK);
    CHECK(tkui_core_tree_model_insert(&model, root, -1, "Child gy", NULL, &child) == TKUI_OK);
    CHECK(tkui_core_tree_model_insert(&model, child, -1, "Hidden", NULL, &grandchild) == TKUI_OK);
    CHECK(tkui_core_tree_model_insert(&model, root, -1, "Sibling", NULL, &sibling) == TKUI_OK);
    CHECK(tkui_core_tree_model_insert(&model, -1, -1, "Lazy", NULL, &lazy) == TKUI_OK);
    CHECK(tkui_core_tree_model_set_children_hint(&model, lazy, 1) == TKUI_OK);
    CHECK(tkui_core_tree_model_set_expanded(&model, root, 1) == TKUI_OK);
    CHECK(tkui_core_tree_model_select(&model, child, 1) == TKUI_OK);
    config.selection_mode = TKUI_TREE_VIEW_MULTIPLE_SELECTION;
    config.current = root;
    owned = tkui_test_live_allocations();
    for (attempt = 0; attempt < 2048 && !success; ++attempt)
    {
        tkui_status status;
        tkui_test_fail_allocations_after(attempt);
        status = tkui_sdl_tree_view_create(&model, &config, &view);
        tkui_test_reset_allocations();
        if (status == TKUI_OK)
        {
            success = 1;
        }
        else
        {
            CHECK(!view && tkui_test_live_allocations() == owned);
        }
    }
    CHECK(success && view);
    if (view)
    {
        uint32_t *before, *after;
        int y, x;
        CHECK(tkui_sdl_tree_view_metrics(view, &layout) == TKUI_OK);
        y = layout.body.top + layout.row_height / 2;
        x = layout.body.left + 4;
        CHECK(tkui_sdl_tree_view_hit(view, x + 10, y, &part) == root &&
              part == TKUI_TREE_HIT_EXPANDER);
        CHECK(tkui_sdl_tree_view_hit(view, x + 21, y, &part) == root &&
              part == TKUI_TREE_HIT_CHECKBOX);
        CHECK(tkui_sdl_tree_view_hit(view, x + 30, y + layout.row_height, &part) == child &&
              part == TKUI_TREE_HIT_EXPANDER);
        CHECK(tkui_sdl_tree_view_hit(view, x + 10, y + 3 * layout.row_height, &part) == lazy &&
              part == TKUI_TREE_HIT_EXPANDER);
        CHECK(tkui_sdl_tree_view_hit(view, layout.body.right, y, &part) == -1 &&
              part == TKUI_TREE_HIT_NONE);
        CHECK(tkui_sdl_tree_view_hit(view, x, y, NULL) == -1);
        CHECK(tkui_sdl_tree_view_hit(NULL, x, y, &part) == -1 && part == TKUI_TREE_HIT_NONE);
        before = frame(view, config.width, config.height, 300);
        capture(before, config.width, config.height);
        tkui_core_tree_model_dispose(&model);
        after = frame(view, config.width, config.height, 300);
        CHECK(before && after &&
              !memcmp(before, after, (size_t)config.width * config.height * sizeof(*before)));
        free(before);
        free(after);
        CHECK(tkui_sdl_tree_view_tick(view, root, root, 0));
        CHECK(tkui_sdl_tree_view_tick(view, -1, -1, 40));
        CHECK(!tkui_sdl_tree_view_tick(view, -1, -1, 300));
        tkui_sdl_tree_view_destroy(view);
    }
    tkui_core_tree_model_dispose(&model);
    CHECK(tkui_test_live_allocations() == baseline);
}

/**
 * @brief Checks the ID redirect transfer after repositioning and continuous redirect.
 * @param path Non-null, borrowed path to the test fixture.
 * @return Returns nothing; reduced motion and disabled do not require the next frame.
 */
static void motion(const char *path)
{
    tkui_tree_model model;
    tkui_theme theme;
    tkui_style style;
    tkui_sdl_tree_view_options config = options(&theme, &style, path);
    tkui_sdl_tree_view *before = NULL, *after = NULL;
    tkui_list_layout layout;
    uint32_t *first, *second, *retargeted;
    int a, b, x, y;
    tkui_core_tree_model_init(&model);
    config.selection_mode = TKUI_TREE_VIEW_NONE_SELECTION;
    CHECK(tkui_core_tree_model_insert(&model, -1, -1, "A", NULL, &a) == TKUI_OK);
    CHECK(tkui_core_tree_model_insert(&model, -1, -1, "B", NULL, &b) == TKUI_OK);
    CHECK(tkui_sdl_tree_view_create(&model, &config, &before) == TKUI_OK);
    CHECK(tkui_core_tree_model_move(&model, a, -1, -1) == TKUI_OK);
    CHECK(tkui_sdl_tree_view_create(&model, &config, &after) == TKUI_OK);
    if (before && after)
    {
        CHECK(tkui_sdl_tree_view_tick(before, a, a, 0));
        tkui_sdl_tree_view_copy_motion(after, before);
        CHECK(tkui_sdl_tree_view_metrics(before, &layout) == TKUI_OK);
        first = frame(before, config.width, config.height, 40);
        second = frame(after, config.width, config.height, 40);
        x = layout.body.right - 10;
        y = layout.body.top + layout.row_height / 2;
        CHECK(first && second &&
              first[y * config.width + x] == second[(y + layout.row_height) * config.width + x]);
        CHECK(tkui_sdl_tree_view_tick(after, b, b, 40));
        retargeted = frame(after, config.width, config.height, 40);
        CHECK(second && retargeted &&
              second[(y + layout.row_height) * config.width + x] ==
                  retargeted[(y + layout.row_height) * config.width + x]);
        free(first);
        free(second);
        free(retargeted);
        CHECK(!tkui_sdl_tree_view_tick(after, b, b, 300));
        tkui_sdl_tree_view_state(after, 0, 1);
        CHECK(!tkui_sdl_tree_view_tick(after, a, a, 310));
        tkui_sdl_tree_view_state(after, 1, 0);
        CHECK(!tkui_sdl_tree_view_tick(after, b, b, 320));
    }
    tkui_sdl_tree_view_destroy(before);
    tkui_sdl_tree_view_destroy(after);
    tkui_core_tree_model_dispose(&model);
}

/**
 * @brief Compares the full image of a compact caption with a high independent caption.
 * @param path Non-null, borrowed path to the test fixture.
 * @param size Font size in DIP: 12 or 24.
 * @param padding The apparent offset in DIP: 0 or 20.
 * @param alignment LEFT/CENTER/RIGHT.
 * @param scale Scale 1, 1.25, 1.5 or 2.
 * @return Returns nothing; checks all glyph strings and the corrupted dirty area.
 */
static void compact_case(
    const char *path, int size, int padding, tkui_text_alignment alignment, float scale)
{
    tkui_tree_model model;
    tkui_theme theme;
    tkui_style style;
    tkui_sdl_tree_view_options config = options(&theme, &style, path);
    tkui_sdl_tree_view *view = NULL;
    tkui_text_font *font = NULL;
    tkui_label_model *label = NULL;
    tkui_caption_view *caption = NULL;
    tkui_list_layout layout;
    tkui_raster_surface surface = { 0 };
    tkui_core_rect bounds;
    uint32_t *actual = NULL, *expected = NULL;
    int item, width, height, glyph_y, y, padding_px;
    size_t count = (size_t)config.width * config.height, index;
    tkui_core_tree_model_init(&model);
    style.override_mask = TKUI_STYLE_BACKGROUND | TKUI_STYLE_BORDER | TKUI_STYLE_TEXT |
                          TKUI_STYLE_PADDING | TKUI_STYLE_FONT_SIZE | TKUI_STYLE_RADIUS;
    style.background = 0;
    style.border = 0;
    style.text = 0xffffff;
    style.padding = padding;
    style.font_size = size;
    config.scale = scale;
    config.alignment = alignment;
    if (tkui_sdl_app_font_open(NULL, &theme, &style, config.scale, 0, path, 0, &font) != TKUI_OK ||
        tkui_label_model_create("A A\xcc\x81gy", &label) != TKUI_OK ||
        tkui_caption_view_create(label, font, &caption) != TKUI_OK ||
        tkui_caption_view_measure(caption, &width, &height) != TKUI_OK)
    {
        CHECK(0);
        goto cleanup;
    }
    config.row_height = (int)((height + 2) / scale);
    if ((int)(config.row_height * scale + 0.5f) < height + 2)
    {
        ++config.row_height;
    }
    padding_px = (int)(padding * scale + 0.5f);
    CHECK(tkui_core_tree_model_insert(&model, -1, -1, "A A\xcc\x81gy", NULL, &item) == TKUI_OK);
    CHECK(tkui_sdl_tree_view_create(&model, &config, &view) == TKUI_OK && view);
    if (!view)
    {
        goto cleanup;
    }
    CHECK(tkui_sdl_tree_view_metrics(view, &layout) == TKUI_OK);
    actual = frame(view, config.width, config.height, 300);
    expected = (uint32_t *)malloc(count * sizeof(*expected));
    CHECK(actual && expected);
    if (!actual || !expected)
    {
        goto cleanup;
    }
    for (index = 0; index < count; ++index)
    {
        expected[index] = 0xff000000u;
    }
    bounds.left = layout.body.left + padding_px + (int)(config.indentation * scale + 0.5f);
    bounds.right = layout.body.left + layout.total_width;
    if (bounds.right < layout.body.right)
    {
        bounds.right = layout.body.right;
    }
    bounds.top = 0;
    bounds.bottom = height + 16;
    CHECK(tkui_caption_view_prepare(caption, &bounds, padding_px, 0, alignment) == TKUI_OK);
    surface.pixels = expected;
    surface.width = config.width;
    surface.height = config.height;
    surface.stride_pixels = (size_t)config.width;
    surface.alpha = 0xff000000u;
    surface.clip.right = config.width;
    surface.clip.bottom = config.height;
    CHECK(tkui_caption_view_draw(caption, &surface, 0xffffff) == TKUI_OK);
    glyph_y = layout.body.top + (layout.row_height - height) / 2;
    for (y = 0; y < height; ++y)
    {
        CHECK(!memcmp(actual + (size_t)(glyph_y + y) * config.width,
                      expected + (size_t)(8 + y) * config.width,
                      (size_t)config.width * sizeof(*actual)));
    }
    memcpy(expected, actual, count * sizeof(*expected));
    surface.pixels = actual;
    surface.clip.left = 30;
    surface.clip.top = glyph_y + height / 2;
    surface.clip.right = config.width - 2;
    surface.clip.bottom = surface.clip.top + 2;
    for (y = surface.clip.top; y < surface.clip.bottom; ++y)
    {
        int x;
        for (x = surface.clip.left; x < surface.clip.right; ++x)
        {
            actual[(size_t)y * config.width + x] = 0xff234567u;
        }
    }
    CHECK(tkui_sdl_tree_view_draw(view, &surface, 300) == TKUI_OK);
    CHECK(!memcmp(expected, actual, count * sizeof(*actual)));
cleanup:
    free(actual);
    free(expected);
    tkui_sdl_tree_view_destroy(view);
    tkui_caption_view_destroy(caption);
    tkui_label_model_destroy(label);
    tkui_text_font_destroy(font);
    tkui_core_tree_model_dispose(&model);
}

/**
 * @brief Checks fonts, indentation, scale, and alignment on full glyphs.
 * @param path Non-null, borrowed path to the test fixture.
 * @return Returns nothing; each variant creates an independent high reference.
 */
static void compact_text(const char *path)
{
    int size, padding, alignment, scale;
    for (size = 12; size <= 24; size += 12)
    {
        for (padding = 0; padding <= 20; padding += 20)
        {
            for (alignment = 0; alignment < 3; ++alignment)
            {
                for (scale = 1; scale <= 2; ++scale)
                {
                    compact_case(path, size, padding, (tkui_text_alignment)alignment, scale);
                }
            }
        }
    }
    compact_case(path, 24, 20, TKUI_TEXT_ALIGN_CENTER, 1.25f);
    compact_case(path, 24, 20, TKUI_TEXT_ALIGN_RIGHT, 1.5f);
}

/**
 * @brief Compares the shift of the finished image with a high reference and checks depth saturation.
 * @param path Non-null, borrowed path to the test fixture.
 * @return Returns nothing; partially visible arrows and glyphs retain full geometry.
 */
static void scrolling(const char *path)
{
    tkui_tree_model model;
    tkui_theme theme;
    tkui_style style;
    tkui_sdl_tree_view_options config = options(&theme, &style, path);
    tkui_sdl_tree_view *full = NULL, *scrolled = NULL, *limits = NULL;
    tkui_list_layout layout;
    uint32_t *expected, *actual;
    int root, child, item, index, x, y;
    tkui_core_tree_model_init(&model);
    /* Outer roundings depend on the viewport height, not on the scroll of the content. The flat frame
     * makes the high/low benchmark comparable; the regular radii check themes. */
    style.override_mask = TKUI_STYLE_RADIUS;
    style.radius = 0;
    CHECK(tkui_core_tree_model_insert(&model, -1, -1, "Root Agy", NULL, &root) == TKUI_OK);
    CHECK(tkui_core_tree_model_insert(&model, root, -1, "Child Й", NULL, &child) == TKUI_OK);
    for (index = 0; index < 4; ++index)
    {
        CHECK(tkui_core_tree_model_insert(&model, root, -1, "Sibling", NULL, &item) == TKUI_OK);
    }
    CHECK(tkui_core_tree_model_set_expanded(&model, root, 1) == TKUI_OK);
    CHECK(tkui_core_tree_model_set_check(&model, root, TKUI_TREE_MIXED) == TKUI_OK);
    config.checkboxes = 1;
    config.selection_mode = TKUI_TREE_VIEW_NONE_SELECTION;
    config.height = 240;
    CHECK(tkui_sdl_tree_view_create(&model, &config, &full) == TKUI_OK);
    config.height = 68;
    CHECK(tkui_sdl_tree_view_create(&model, &config, &scrolled) == TKUI_OK);
    if (full && scrolled)
    {
        /* The position of the text and arrows is recalculated for the fractional position of the finished tree. */
        CHECK(tkui_sdl_tree_view_prepare_scroll(scrolled, 0, 7) == TKUI_OK);
        tkui_sdl_tree_view_finish_scroll(scrolled, 1);
        CHECK(tkui_sdl_tree_view_metrics(scrolled, &layout) == TKUI_OK);
        expected = frame(full, config.width, 240, 300);
        actual = frame(scrolled, config.width, config.height, 300);
        if (expected && actual)
        {
            int differences = 0;
            for (y = layout.body.top; y < layout.body.bottom; ++y)
            {
                for (x = layout.body.left; x < layout.body.right; ++x)
                {
                    uint32_t found = actual[(size_t)y * config.width + x];
                    uint32_t wanted = expected[(size_t)(y + 7) * config.width + x];
                    if (found != wanted)
                    {
                        if (differences < 8)
                        {
                            fprintf(stderr,
                                    "scroll pixel %d,%d: %08x != %08x\n",
                                    x,
                                    y,
                                    (unsigned)found,
                                    (unsigned)wanted);
                        }
                        ++differences;
                    }
                }
            }
            CHECK(!differences);
        }
        free(expected);
        free(actual);
        {
            tkui_core_rect before, after;
            CHECK(tkui_sdl_tree_view_text_rect(scrolled, root, &before) == TKUI_OK);
            /* Canceling a new page saves both the drawing and the current editor rectangle. */
            expected = frame(scrolled, config.width, config.height, 300);
            CHECK(tkui_sdl_tree_view_prepare_scroll(scrolled, 0, INT_MAX) == TKUI_OK);
            tkui_sdl_tree_view_finish_scroll(scrolled, 0);
            actual = frame(scrolled, config.width, config.height, 300);
            CHECK(
                expected && actual &&
                !memcmp(expected, actual, (size_t)config.width * config.height * sizeof(*actual)));
            free(expected);
            free(actual);
            CHECK(tkui_sdl_tree_view_text_rect(scrolled, root, &after) == TKUI_OK);
            CHECK(!memcmp(&before, &after, sizeof(before)));
            CHECK(tkui_sdl_tree_view_prepare_scroll(scrolled, 0, INT_MAX) == TKUI_OK);
            tkui_sdl_tree_view_finish_scroll(scrolled, 1);
            CHECK(tkui_sdl_tree_view_text_rect(scrolled, root, &after) == TKUI_ERROR_ARGUMENT);
        }
    }
    /* The artificial depth limit checks saturation without billions of real nodes. */
    model.items[child].depth = INT_MAX;
    config.scroll_y = 0;
    CHECK(tkui_sdl_tree_view_create(&model, &config, &limits) == TKUI_OK);
    if (limits)
    {
        actual = frame(limits, config.width, config.height, 300);
        free(actual);
        tkui_sdl_tree_view_destroy(limits);
        limits = NULL;
    }
    config.scroll_x = (int64_t)INT_MAX * 32767;
    CHECK(tkui_sdl_tree_view_create(&model, &config, &limits) == TKUI_OK);
    if (limits)
    {
        actual = frame(limits, config.width, config.height, 300);
        free(actual);
    }
    tkui_sdl_tree_view_destroy(limits);
    tkui_sdl_tree_view_destroy(full);
    tkui_sdl_tree_view_destroy(scrolled);
    tkui_core_tree_model_dispose(&model);
}

/**
 * @brief Checks all palettes, offset, system HC priority and input item boundary.
 * @param path Non-null, borrowed path to the test fixture.
 * @return Returns nothing; HC ignores obvious colors, including text and border flags.
 */
static void themes(const char *path)
{
    int preset, dark, hc, enabled;
    for (preset = TKUI_THEME_GOLD; preset <= TKUI_THEME_RED; ++preset)
    {
        for (dark = 0; dark <= 1; ++dark)
        {
            for (hc = 0; hc <= 1; ++hc)
            {
                for (enabled = 0; enabled <= 1; ++enabled)
                {
                    tkui_tree_model model;
                    tkui_theme theme;
                    tkui_style style;
                    tkui_sdl_tree_view_options config = options(&theme, &style, path);
                    tkui_sdl_tree_view *view = NULL, *overridden = NULL;
                    uint32_t *first, *second;
                    int root, child;
                    tkui_core_tree_model_init(&model);
                    CHECK(tkui_theme_resolve_preset(&theme,
                                                    (tkui_theme_preset)preset,
                                                    dark ? TKUI_THEME_MODE_DARK
                                                         : TKUI_THEME_MODE_LIGHT,
                                                    0) == TKUI_OK);
                    config.high_contrast = hc;
                    config.enabled = enabled;
                    config.animate = 0;
                    config.selection_mode = TKUI_TREE_VIEW_MULTIPLE_SELECTION;
                    CHECK(tkui_core_tree_model_insert(&model, -1, -1, "Root", NULL, &root) ==
                          TKUI_OK);
                    CHECK(tkui_core_tree_model_insert(&model, root, -1, "Child", NULL, &child) ==
                          TKUI_OK);
                    CHECK(tkui_core_tree_model_set_expanded(&model, root, 1) == TKUI_OK);
                    CHECK(tkui_core_tree_model_select(&model, child, 1) == TKUI_OK);
                    CHECK(tkui_sdl_tree_view_create(&model, &config, &view) == TKUI_OK);
                    if (view)
                    {
                        CHECK(!tkui_sdl_tree_view_tick(view, root, root, 0));
                        tkui_sdl_tree_view_focus(view, 1, root);
                        first = frame(view, config.width, config.height, 300);
                        if (enabled && first)
                        {
                            tkui_color border =
                                first[(config.height / 2) * config.width] & 0xffffff;
                            tkui_color background =
                                first[(config.height - 3) * config.width + config.width / 2] &
                                0xffffff;
                            CHECK(tkui_color_contrast(border, background) >= 3.0);
                        }
                        style.override_mask =
                            TKUI_STYLE_BACKGROUND | TKUI_STYLE_BORDER | TKUI_STYLE_TEXT;
                        style.background = 0xff00ff;
                        style.border = 0x00ff00;
                        style.text = 0x112233;
                        CHECK(tkui_sdl_tree_view_create(&model, &config, &overridden) == TKUI_OK);
                        if (overridden)
                        {
                            CHECK(!tkui_sdl_tree_view_tick(overridden, root, root, 0));
                            tkui_sdl_tree_view_focus(overridden, 1, root);
                            second = frame(overridden, config.width, config.height, 300);
                            if (first && second)
                            {
                                int equal =
                                    !memcmp(first,
                                            second,
                                            (size_t)config.width * config.height * sizeof(*first));
                                CHECK(hc ? equal : !equal);
                            }
                            free(second);
                        }
                        free(first);
                    }
                    tkui_sdl_tree_view_destroy(view);
                    tkui_sdl_tree_view_destroy(overridden);
                    tkui_core_tree_model_dispose(&model);
                }
            }
        }
    }
}

/**
 * @brief Checks for incorrect parameters, empty viewport and partially external image placement.
 * @param path Non-null, borrowed path to the test fixture.
 * @return Returns nothing; errors do not return partial resource, external framebuffer is protected.
 */
static void limits(const char *path)
{
    tkui_tree_model model;
    tkui_theme theme;
    tkui_style style;
    tkui_sdl_tree_view_options config = options(&theme, &style, path), invalid;
    tkui_sdl_tree_view *view = NULL;
    tkui_list_layout layout;
    tkui_tree_hit_part part;
    uint32_t *pixels;
    int item;
    tkui_core_tree_model_init(&model);
    CHECK(tkui_sdl_tree_view_create(NULL, &config, &view) == TKUI_ERROR_ARGUMENT && !view);
    CHECK(tkui_sdl_tree_view_create(&model, NULL, &view) == TKUI_ERROR_ARGUMENT && !view);
    CHECK(tkui_sdl_tree_view_create(&model, &config, NULL) == TKUI_ERROR_ARGUMENT);
    invalid = config;
    invalid.scale = 0;
    CHECK(tkui_sdl_tree_view_create(&model, &invalid, &view) == TKUI_ERROR_ARGUMENT && !view);
    invalid = config;
    invalid.indentation = 0;
    CHECK(tkui_sdl_tree_view_create(&model, &invalid, &view) == TKUI_ERROR_ARGUMENT && !view);
    invalid = config;
    invalid.row_height = 257;
    CHECK(tkui_sdl_tree_view_create(&model, &invalid, &view) == TKUI_ERROR_ARGUMENT && !view);
    invalid = config;
    invalid.x = INT_MAX;
    CHECK(tkui_sdl_tree_view_create(&model, &invalid, &view) == TKUI_ERROR_ARGUMENT && !view);
    invalid = config;
    invalid.current = 0;
    CHECK(tkui_sdl_tree_view_create(&model, &invalid, &view) == TKUI_ERROR_ARGUMENT && !view);
    invalid = config;
    invalid.scroll_y = -1;
    CHECK(tkui_sdl_tree_view_create(&model, &invalid, &view) == TKUI_ERROR_ARGUMENT && !view);
    CHECK(tkui_sdl_tree_view_metrics(NULL, &layout) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_sdl_tree_view_draw(NULL, NULL, 0) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_core_tree_model_insert(&model, -1, -1, "Agy", NULL, &item) == TKUI_OK);
    invalid = config;
    invalid.width = 1;
    invalid.height = 1;
    CHECK(tkui_sdl_tree_view_create(&model, &invalid, &view) == TKUI_OK);
    if (view)
    {
        pixels = frame(view, 1, 1, 300);
        free(pixels);
        CHECK(tkui_sdl_tree_view_hit(view, 0, 0, &part) == -1 && part == TKUI_TREE_HIT_NONE);
        tkui_sdl_tree_view_destroy(view);
        view = NULL;
    }
    config.x = -17;
    config.y = -11;
    CHECK(tkui_sdl_tree_view_create(&model, &config, &view) == TKUI_OK);
    if (view)
    {
        pixels = frame(view, config.width, config.height, 300);
        if (pixels)
        {
            CHECK(pixels[80 * config.width + config.width - 1] == 0xff123456u);
            CHECK(pixels[80 * config.width + 100] != 0xff123456u);
        }
        free(pixels);
        CHECK(tkui_sdl_tree_view_hit(view, 1, 1, &part) == item && part == TKUI_TREE_HIT_ROW);
        CHECK(tkui_sdl_tree_view_metrics(view, NULL) == TKUI_ERROR_ARGUMENT);
        CHECK(tkui_sdl_tree_view_draw(view, NULL, 0) == TKUI_ERROR_ARGUMENT);
        tkui_sdl_tree_view_destroy(view);
    }
    tkui_core_tree_model_dispose(&model);
}

/**
 * @brief Runs a headless TreeView snapshot with all your own allocations under control.
 * @param argc Number of arguments; program and font path required.
 * @param argv Borrowing strings from the process, not NULL.
 * @return Zero on success, otherwise one; SDL window and display are not needed.
 */
int main(int argc, char **argv)
{
    size_t baseline = tkui_test_live_allocations();
    if (argc != 2)
    {
        return 1;
    }
    resources(argv[1]);
    motion(argv[1]);
    compact_text(argv[1]);
    scrolling(argv[1]);
    themes(argv[1]);
    limits(argv[1]);
    tkui_sdl_tree_view_destroy(NULL);
    CHECK(tkui_test_live_allocations() == baseline);
    return failures ? 1 : 0;
}
