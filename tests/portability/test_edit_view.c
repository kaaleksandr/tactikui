/** @file test_edit_view.c @brief Checks the general editor drawing, scroll, bidi and cache failures. */
#include "../../src/platform/tkui_edit_view.h"
#include "../tkui_test_hooks.h"
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/** @brief Number of violations of the audited contract. */
static int failures;

/**
 * @brief Logs a violation with the source expression.
 * @param condition Nonzero on success.
 * @param expression Borrowing string with zero; not NULL.
 * @param line Call string.
 * @return Returns nothing; increases failures.
 */
static void check(int condition, const char *expression, int line)
{
    if (!condition)
    {
        ++failures;
        fprintf(stderr, "line %d: %s\n", line, expression);
    }
}

/** @brief Calculates the tested expression once. */
#define CHECK(expression) check((expression) != 0, #expression, __LINE__)

/**
 * @brief Checks the visibility of the cart, drag outside and visual bidi steps.
 * @param model Borrowed model; not NULL.
 * @param view Its borrowed representation; not NULL.
 * @return Returns nothing; leaves the current prepared presentation.
 */
static void test_geometry(tkui_edit_model *model, tkui_edit_view *view)
{
    const char *text = "0123456789 office 0123456789 office 0123456789";
    tkui_core_rect bounds = { 10, 12, 110, 55 }, caret;
    tkui_text_placement placement;
    size_t anchor, position;
    int previous, steps;
    CHECK(tkui_edit_model_set(model, text) == TKUI_OK);
    CHECK(tkui_edit_view_set_caret_width(view, 3) == TKUI_OK);
    CHECK(tkui_edit_view_prepare(view, &bounds, 4, 100, TKUI_TEXT_ALIGN_LEFT, 1) == TKUI_OK);
    CHECK(tkui_edit_view_geometry(view, &placement, &caret) == TKUI_OK);
    CHECK(placement.x < placement.clip.left);
    CHECK(caret.right - caret.left == 3);
    CHECK(caret.left >= placement.clip.left && caret.right <= placement.clip.right);
    CHECK(tkui_edit_view_hit(view, INT_MIN, 0) == TKUI_OK);
    CHECK(tkui_edit_model_selection(model, &anchor, &position) == TKUI_OK && anchor == 0 &&
          position == 0);
    CHECK(tkui_edit_view_hit(view, INT_MAX, 1) == TKUI_OK);
    CHECK(tkui_edit_model_selection(model, &anchor, &position) == TKUI_OK && anchor == 0 &&
          position == strlen(text));
    CHECK(tkui_edit_view_geometry(view, &placement, &caret) == TKUI_OK);
    CHECK(caret.left >= placement.clip.left && caret.right <= placement.clip.right);
    CHECK(tkui_edit_model_set(model, "") == TKUI_OK);
    CHECK(tkui_edit_view_prepare(view, &bounds, 4, 100, TKUI_TEXT_ALIGN_RIGHT, 1) == TKUI_OK);
    CHECK(tkui_edit_view_geometry(view, &placement, &caret) == TKUI_OK);
    CHECK(caret.right == placement.clip.right && caret.right - caret.left == 3);
    CHECK(tkui_edit_view_set_caret_width(view, 0) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_edit_view_set_caret_width(view, 1) == TKUI_OK);
    CHECK(tkui_edit_model_set(model, "abc \xd7\x90\xd7\x91\xd7\x92 def") == TKUI_OK);
    bounds.right = 410;
    CHECK(tkui_edit_view_prepare(view, &bounds, 4, 2, TKUI_TEXT_ALIGN_LEFT, 1) == TKUI_OK);
    CHECK(tkui_edit_view_hit(view, INT_MIN, 0) == TKUI_OK);
    CHECK(tkui_edit_view_geometry(view, &placement, &caret) == TKUI_OK);
    previous = caret.left;
    for (steps = 0; steps < 100; ++steps)
    {
        CHECK(tkui_edit_view_move(view, 1, 0) == TKUI_OK);
        CHECK(tkui_edit_view_geometry(view, &placement, &caret) == TKUI_OK);
        if (caret.left == previous)
        {
            break;
        }
        CHECK(caret.left > previous);
        previous = caret.left;
    }
    CHECK(steps < 100);
    CHECK(tkui_edit_view_move(view, 0, 0) == TKUI_ERROR_ARGUMENT);
}

/**
 * @brief Compares a compact drawing with a high reference and partial redrawing.
 * @param model Borrowed model; not NULL.
 * @param view Its borrowed representation; not NULL.
 * @param font Borrowed font with Cyrillic and combining marks; not NULL.
 * @return Returns nothing; temporary pixels and metrics are released.
 */
static void test_pixels(tkui_edit_model *model, tkui_edit_view *view, tkui_text_font *font)
{
    const char *text = "\xc3\x81gj \xd0\x99\xd1\x80\xd1\x83 e\xcc\x81";
    const tkui_edit_view_colors palettes[] = { { 0x172233u, 0xaacceeu, 0x0b1220u, 0x123456u },
                                               { 0xffff00u, 0x000080u, 0xffffffu, 0xffffffu } };
    tkui_text_layout *reference = NULL;
    tkui_text_metrics metrics;
    tkui_raster_surface full, compact, partial;
    tkui_core_rect bounds;
    uint32_t *a, *b, *c;
    int width, height, stride, alignment, mode, x, y;
    size_t count, index, palette;
    CHECK(tkui_edit_model_set(model, text) == TKUI_OK);
    CHECK(tkui_edit_model_select(model, 0, strlen(text)) == TKUI_OK);
    CHECK(tkui_text_layout_create(font, text, TKUI_TEXT_AUTO, &reference) == TKUI_TEXT_OK);
    if (!reference)
    {
        return;
    }
    tkui_text_layout_metrics(reference, &metrics);
    width = metrics.width + 12;
    height = metrics.height + 2;
    stride = width + 5;
    count = (size_t)stride * (height + 40);
    a = (uint32_t *)malloc(count * sizeof(uint32_t));
    b = (uint32_t *)malloc(count * sizeof(uint32_t));
    c = (uint32_t *)malloc(count * sizeof(uint32_t));
    CHECK(a && b && c);
    if (!a || !b || !c)
    {
        goto cleanup;
    }
    full.pixels = a;
    full.width = width;
    full.height = height + 40;
    full.stride_pixels = (size_t)stride;
    full.clip.left = full.clip.top = 0;
    full.clip.right = width;
    full.clip.bottom = height + 40;
    compact = partial = full;
    compact.pixels = b;
    partial.pixels = c;
    compact.height = partial.height = height;
    compact.clip.bottom = height;
    partial.clip.left = width / 3;
    partial.clip.right = width * 2 / 3;
    partial.clip.bottom = height;
    bounds.left = bounds.top = 0;
    bounds.right = width;
    for (mode = 0; mode < 2; ++mode)
    {
        uint32_t background = (mode ? 0xff000000u : 0) | 0x00102030u;
        full.alpha = compact.alpha = partial.alpha = background & 0xff000000u;
        for (palette = 0; palette < sizeof(palettes) / sizeof(palettes[0]); ++palette)
        {
            for (alignment = TKUI_TEXT_ALIGN_LEFT; alignment <= TKUI_TEXT_ALIGN_RIGHT; ++alignment)
            {
                for (index = 0; index < count; ++index)
                {
                    a[index] = b[index] = c[index] = background;
                }
                bounds.bottom = height + 40;
                CHECK(tkui_edit_view_prepare(
                          view, &bounds, 3, 100, (tkui_text_alignment)alignment, 0) == TKUI_OK);
                CHECK(tkui_edit_view_draw(view, &full, &palettes[palette], 0) == TKUI_OK);
                bounds.bottom = height;
                CHECK(tkui_edit_view_prepare(
                          view, &bounds, 3, 100, (tkui_text_alignment)alignment, 0) == TKUI_OK);
                CHECK(tkui_edit_view_draw(view, &compact, &palettes[palette], 0) == TKUI_OK);
                CHECK(tkui_edit_view_draw(view, &partial, &palettes[palette], 0) == TKUI_OK);
                for (y = 0; y < height; ++y)
                {
                    for (x = 0; x < stride; ++x)
                    {
                        uint32_t expected = x >= partial.clip.left && x < partial.clip.right
                                                ? b[(size_t)y * stride + x]
                                                : background;
                        CHECK(c[(size_t)y * stride + x] == expected);
                        if (x < width)
                        {
                            CHECK(b[(size_t)y * stride + x] == a[(size_t)(y + 20) * stride + x]);
                        }
                        else
                        {
                            CHECK(b[(size_t)y * stride + x] == background);
                        }
                    }
                }
            }
        }
    }
cleanup:
    free(a);
    free(b);
    free(c);
    tkui_text_layout_destroy(reference);
}

/**
 * @brief Checks for cache atomicity, failed drag, and no rest allocations.
 * @param model Borrowed model; not NULL.
 * @param font Borrowed font from Hebrew; not NULL.
 * @return Returns nothing; restores the allocator and releases the temporary view.
 */
static void test_failures(tkui_edit_model *model, tkui_text_font *font)
{
    tkui_edit_view *view = NULL;
    tkui_core_rect bounds = { 0, 0, 400, 60 };
    tkui_text_placement placement;
    tkui_core_rect caret;
    tkui_text_layout *reference = NULL;
    tkui_text_caret target = { 8, TKUI_TEXT_UPSTREAM };
    uint32_t pixels[160 * 64];
    tkui_raster_surface surface = { pixels, 160, 64, 160, { 0, 0, 160, 64 }, 0xff000000u };
    const tkui_edit_view_colors colors = { 0xffffffu, 0x000080u, 0xffffffu, 0xffff00u };
    size_t index, baseline, anchor, position;
    int x;
    CHECK(tkui_edit_model_set(model, "abc \xd7\x90\xd7\x91\xd7\x92 def") == TKUI_OK);
    CHECK(tkui_edit_model_select(model, 2, 8) == TKUI_OK);
    CHECK(tkui_edit_view_create(model, font, &view) == TKUI_OK);
    if (!view)
    {
        return;
    }
    baseline = tkui_test_live_allocations();
    for (index = 0; index < 2; ++index)
    {
        tkui_test_fail_allocations_after(index);
        CHECK(tkui_edit_view_prepare(view, &bounds, -1, 2, TKUI_TEXT_ALIGN_LEFT, 1) ==
              TKUI_ERROR_ARGUMENT);
        CHECK(tkui_edit_view_prepare(view, &bounds, 3, 2, TKUI_TEXT_ALIGN_LEFT, 1) ==
              TKUI_ERROR_MEMORY);
        CHECK(tkui_test_live_allocations() == baseline);
        tkui_test_reset_allocations();
    }
    CHECK(tkui_edit_model_select(model, 2, 2) == TKUI_OK);
    CHECK(tkui_edit_view_prepare(view, &bounds, 3, 2, TKUI_TEXT_ALIGN_LEFT, 1) == TKUI_OK);
    CHECK(tkui_edit_view_geometry(view, &placement, &caret) == TKUI_OK);
    CHECK(tkui_text_layout_create(font, tkui_edit_model_text(model), TKUI_TEXT_AUTO, &reference) ==
          TKUI_TEXT_OK);
    if (reference)
    {
        CHECK(tkui_text_grapheme_geometry(reference, &target, &x) == TKUI_TEXT_OK);
        baseline = tkui_test_live_allocations();
        tkui_test_fail_allocations_after(0);
        CHECK(tkui_edit_view_hit(view, placement.x + x, 1) == TKUI_ERROR_MEMORY);
        CHECK(tkui_edit_model_selection(model, &anchor, &position) == TKUI_OK && anchor == 2 &&
              position == 2);
        CHECK(tkui_test_live_allocations() == baseline);
        tkui_test_reset_allocations();
        tkui_text_layout_destroy(reference);
    }
    tkui_test_fail_allocations_after(0);
    CHECK(tkui_edit_view_prepare(view, &bounds, 3, 2, TKUI_TEXT_ALIGN_LEFT, 1) == TKUI_OK);
    tkui_test_reset_allocations();
    CHECK(tkui_edit_model_set(model, "replacement") == TKUI_OK);
    for (index = 0; index < 160 * 64; ++index)
    {
        pixels[index] = 0xff102030u;
    }
    baseline = tkui_test_live_allocations();
    tkui_test_fail_allocations_after(0);
    CHECK(tkui_edit_view_draw(view, &surface, &colors, 0x8000u) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_edit_view_draw(view, &surface, &colors, TKUI_EDIT_VIEW_FOCUSED) ==
          TKUI_ERROR_MEMORY);
    CHECK(tkui_test_live_allocations() == baseline);
    for (index = 0; index < 160 * 64; ++index)
    {
        CHECK(pixels[index] == 0xff102030u);
    }
    tkui_test_reset_allocations();
    CHECK(tkui_edit_view_draw(view, &surface, &colors, TKUI_EDIT_VIEW_FOCUSED) == TKUI_OK);
    tkui_test_fail_allocations_after(0);
    CHECK(tkui_edit_view_draw(view, &surface, &colors, TKUI_EDIT_VIEW_FOCUSED) == TKUI_OK);
    tkui_test_reset_allocations();
    tkui_edit_view_destroy(view);
}

/**
 * @brief Checks font replacement and explicit disablement of its modified fallback chain.
 * @param model Borrowed model; not NULL.
 * @param path Borrowed UTF-8 path of system font from Latin; not NULL.
 * @return Returns nothing; the custom font and view are released.
 */
static void test_font_refresh(tkui_edit_model *model, const char *path)
{
    tkui_text_font *font = NULL;
    tkui_edit_view *view = NULL;
    uint32_t *before = NULL, *after = NULL;
    const tkui_edit_view_colors colors = { 0xffffffu, 0x000080u, 0xffffffu, 0xffff00u };
    tkui_core_rect bounds = { 0, 0, 200, 70 };
    tkui_raster_surface surface;
    size_t index, count = 200 * 70;
    CHECK(tkui_text_font_open("caret-fixture.ttf", 37, &font) == TKUI_TEXT_OK);
    CHECK(tkui_edit_model_set(model, "ffiA") == TKUI_OK);
    if (!font)
    {
        return;
    }
    CHECK(tkui_edit_view_create(model, font, &view) == TKUI_OK);
    before = (uint32_t *)malloc(count * sizeof(uint32_t));
    after = (uint32_t *)malloc(count * sizeof(uint32_t));
    CHECK(before && after);
    if (!view || !before || !after)
    {
        goto cleanup;
    }
    for (index = 0; index < count; ++index)
    {
        before[index] = after[index] = 0xff102030u;
    }
    surface.pixels = before;
    surface.width = 200;
    surface.height = 70;
    surface.stride_pixels = 200;
    surface.clip = bounds;
    surface.alpha = 0xff000000u;
    CHECK(tkui_edit_view_prepare(view, &bounds, 3, 3, TKUI_TEXT_ALIGN_LEFT, 1) == TKUI_OK);
    CHECK(tkui_edit_view_draw(view, &surface, &colors, 0) == TKUI_OK);
    CHECK(tkui_text_font_add_fallback(font, path) == TKUI_TEXT_OK);
    CHECK(tkui_edit_view_set_font(view, font) == TKUI_OK);
    surface.pixels = after;
    CHECK(tkui_edit_view_draw(view, &surface, &colors, 0) == TKUI_OK);
    CHECK(memcmp(before, after, count * sizeof(uint32_t)) != 0);
cleanup:
    free(before);
    free(after);
    tkui_edit_view_destroy(view);
    tkui_text_font_destroy(font);
}

/**
 * @brief Tests the independence of the IME cart from the target read-only projection selection.
 * @param model Borrowing source model; not NULL.
 * @param font Borrowed font; not NULL.
 * @return Returns nothing; projection and representation are released.
 */
static void test_preedit(tkui_edit_model *model, tkui_text_font *font)
{
    tkui_edit_model *projection = NULL;
    tkui_edit_view *view = NULL;
    tkui_edit_preedit_range range;
    tkui_core_rect bounds = { 0, 0, 200, 60 }, original, overridden;
    tkui_text_placement placement;
    tkui_text_caret caret;
    size_t anchor, position;
    CHECK(tkui_edit_model_set(model, "ab") == TKUI_OK);
    CHECK(tkui_edit_model_select(model, 1, 1) == TKUI_OK);
    CHECK(tkui_edit_model_project_preedit(model, "XYZ", 1, 1, &projection, &range) == TKUI_OK);
    if (!projection)
    {
        return;
    }
    CHECK(tkui_edit_view_create(projection, font, &view) == TKUI_OK);
    if (view)
    {
        CHECK(tkui_edit_view_prepare(view, &bounds, 3, 2, TKUI_TEXT_ALIGN_LEFT, 1) == TKUI_OK);
        CHECK(tkui_edit_view_geometry(view, &placement, &original) == TKUI_OK);
        caret.byte_offset = range.cursor;
        caret.affinity = TKUI_TEXT_DOWNSTREAM;
        CHECK(tkui_edit_view_set_caret_override(view, &caret) == TKUI_OK);
        CHECK(tkui_edit_view_prepare(view, &bounds, 3, 2, TKUI_TEXT_ALIGN_LEFT, 1) == TKUI_OK);
        CHECK(tkui_edit_view_geometry(view, &placement, &overridden) == TKUI_OK);
        CHECK(overridden.left < original.left);
        caret.byte_offset = SIZE_MAX;
        CHECK(tkui_edit_view_set_caret_override(view, &caret) == TKUI_ERROR_ARGUMENT);
        CHECK(tkui_edit_view_move(view, 1, 0) == TKUI_ERROR_VALIDATION);
        CHECK(tkui_edit_view_hit(view, 10, 0) == TKUI_ERROR_VALIDATION);
        CHECK(tkui_edit_model_selection(projection, &anchor, &position) == TKUI_OK && anchor == 2 &&
              position == 3);
        CHECK(tkui_edit_view_set_caret_override(view, NULL) == TKUI_OK);
        CHECK(tkui_edit_view_prepare(view, &bounds, 3, 2, TKUI_TEXT_ALIGN_LEFT, 1) == TKUI_OK);
        CHECK(tkui_edit_view_geometry(view, &placement, &overridden) == TKUI_OK);
        CHECK(overridden.left == original.left);
        tkui_edit_view_destroy(view);
    }
    CHECK(strcmp(tkui_edit_model_text(model), "ab") == 0);
    CHECK(tkui_edit_model_selection(model, &anchor, &position) == TKUI_OK && anchor == 1 &&
          position == 1);
    tkui_edit_model_destroy(projection);
}

/**
 * @brief Checks pixel composition, bidi breaks, scroll and dirty clip independence.
 * @param model Borrowed model; not NULL, temporarily changing.
 * @param font Borrowed font; not NULL.
 * @return Returns nothing; temporary layout/views are released.
 */
static void test_underline(tkui_edit_model *model, tkui_text_font *font)
{
    const char *text = "abc \xd7\x90\xd7\x91\xd7\x92 def";
    uint32_t full_pixels[160 * 80], partial_pixels[160 * 80];
    tkui_text_layout *layout = NULL;
    tkui_edit_view *view = NULL;
    tkui_text_rect rectangles[16];
    tkui_text_metrics metrics;
    tkui_text_placement placement;
    tkui_core_rect bounds = { 7, 5, 150, 70 }, caret;
    tkui_raster_surface full = { 0 }, partial;
    size_t count, index, allocations;
    int alignment, mode, compact, x, y, top, limit, split, thickness;
    CHECK(tkui_edit_model_set(model, text) == TKUI_OK);
    CHECK(tkui_edit_model_select(model, 6, 6) == TKUI_OK);
    CHECK(tkui_edit_view_create(model, font, &view) == TKUI_OK);
    CHECK(tkui_text_layout_create(font, text, TKUI_TEXT_AUTO, &layout) == TKUI_TEXT_OK);
    if (!view || !layout)
    {
        goto cleanup;
    }
    tkui_text_layout_metrics(layout, &metrics);
    CHECK(tkui_text_selection_rects(layout, 0, 6, rectangles, 16, &count) == TKUI_TEXT_OK);
    CHECK(count == 2);
    full.pixels = full_pixels;
    full.width = 160;
    full.height = 80;
    full.stride_pixels = 160;
    full.clip.right = 160;
    full.clip.bottom = 80;
    for (compact = 0; compact < 2; ++compact)
    {
        bounds.right = compact ? 45 : 150;
        bounds.bottom = compact ? 22 : 70;
        thickness = compact ? 2 : 1;
        for (alignment = TKUI_TEXT_ALIGN_LEFT; alignment <= TKUI_TEXT_ALIGN_RIGHT; ++alignment)
        {
            CHECK(tkui_edit_view_prepare(view, &bounds, 3, 100, alignment, 1) == TKUI_OK);
            CHECK(tkui_edit_view_geometry(view, &placement, &caret) == TKUI_OK);
            limit = placement.y + metrics.height;
            limit = limit < placement.clip.bottom ? limit : placement.clip.bottom;
            top = placement.y + metrics.baseline_y + 1;
            top = top < limit - thickness ? top : limit - thickness;
            top = top > placement.clip.top ? top : placement.clip.top;
            for (mode = 0; mode < 2; ++mode)
            {
                full.alpha = mode ? 0xff000000u : 0;
                memset(full_pixels, 0x5a, sizeof(full_pixels));
                memset(partial_pixels, 0x5a, sizeof(partial_pixels));
                allocations = tkui_test_live_allocations();
                tkui_test_fail_allocations_after(0);
                CHECK(tkui_edit_view_draw_preedit(view, &full, 0, 6, thickness, 0x123456u) ==
                      TKUI_OK);
                CHECK(tkui_test_live_allocations() == allocations);
                tkui_test_reset_allocations();
                partial = full;
                partial.pixels = partial_pixels;
                /* Slice along both axes catches the baseline binding to dirty instead of the whole string. */
                for (split = 0; split < 4; ++split)
                {
                    partial.clip.left = split & 1 ? 38 : 0;
                    partial.clip.right = split & 1 ? 160 : 38;
                    partial.clip.top = split & 2 ? top + 1 : 0;
                    partial.clip.bottom = split & 2 ? 80 : top + 1;
                    CHECK(tkui_edit_view_draw_preedit(view, &partial, 6, 0, thickness, 0x123456u) ==
                          TKUI_OK);
                }
                CHECK(memcmp(full_pixels, partial_pixels, sizeof(full_pixels)) == 0);
                for (y = 0; y < 80; ++y)
                {
                    for (x = 0; x < 160; ++x)
                    {
                        int covered = 0;
                        for (index = 0; index < count; ++index)
                        {
                            int left = placement.x + rectangles[index].x;
                            covered |= x >= left && x < left + rectangles[index].width;
                        }
                        covered = covered && x >= placement.clip.left && x < placement.clip.right &&
                                  y >= top && y < top + thickness && y < limit;
                        CHECK(full_pixels[y * 160 + x] ==
                              (covered ? full.alpha | 0x123456u : 0x5a5a5a5au));
                    }
                }
                CHECK(tkui_edit_view_draw_preedit(view, &full, 0, 5, 1, 0) == TKUI_ERROR_ARGUMENT);
                CHECK(tkui_edit_view_draw_preedit(view, &full, 0, 6, 0, 0) == TKUI_ERROR_ARGUMENT);
                CHECK(tkui_edit_view_draw_preedit(view, &full, 6, 6, 1, 0) == TKUI_OK);
                CHECK(memcmp(full_pixels, partial_pixels, sizeof(full_pixels)) == 0);
            }
        }
    }
    CHECK(tkui_edit_model_set(model, "changed") == TKUI_OK);
    CHECK(tkui_edit_view_draw_preedit(view, &full, 0, 6, 1, 0) == TKUI_ERROR_ARGUMENT);
cleanup:
    tkui_edit_view_destroy(view);
    tkui_text_layout_destroy(layout);
}

/**
 * @brief Compares password with an independent drawing of four masks and checks the source indexes.
 * @param model Borrowed model; not NULL.
 * @param font Borrowed font with U+25CF; not NULL.
 * @return Returns nothing; frees resources and disables password.
 */
static void test_password(tkui_edit_model *model, tkui_text_font *font)
{
    const char *text = "ae\xcc\x81\xd0\x96\xf0\x9f\x91\xa9\xe2\x80\x8d\xf0\x9f\x9a\x80";
    const char *mask = "\xe2\x97\x8f\xe2\x97\x8f\xe2\x97\x8f\xe2\x97\x8f";
    const size_t boundaries[] = { 0, 1, 4, 6, 17 };
    const tkui_edit_view_colors colors = { 0x172233u, 0xaacceeu, 0x0b1220u, 0x203040u };
    uint32_t actual[160 * 80], expected[160 * 80];
    tkui_raster_surface surface = { 0 };
    tkui_core_rect bounds = { 7, 5, 150, 70 };
    tkui_edit_model *reference = NULL, *projection = NULL;
    tkui_edit_view *view = NULL, *reference_view = NULL;
    tkui_edit_preedit_range range;
    tkui_text_layout *invalid = NULL;
    size_t index, anchor, caret;
    int alignment, compact, mode;
    CHECK(tkui_edit_model_set(model, text) == TKUI_OK);
    CHECK(tkui_edit_view_create(model, font, &view) == TKUI_OK);
    CHECK(tkui_edit_model_create(128, &reference) == TKUI_OK);
    if (reference)
    {
        CHECK(tkui_edit_model_set(reference, mask) == TKUI_OK);
        CHECK(tkui_edit_model_select(reference, 6, 9) == TKUI_OK);
        CHECK(tkui_edit_view_create(reference, font, &reference_view) == TKUI_OK);
    }
    if (!view || !reference_view)
    {
        goto cleanup;
    }
    /* Switching on an already prepared view must disable plaintext-layout. */
    CHECK(tkui_edit_view_prepare(view, &bounds, 3, 100, TKUI_TEXT_ALIGN_LEFT, 1) == TKUI_OK);
    tkui_edit_model_password(model, 1);
    CHECK(tkui_edit_model_select(model, 4, 6) == TKUI_OK);
    surface.width = 160;
    surface.height = 80;
    surface.stride_pixels = 160;
    surface.clip.right = 160;
    surface.clip.bottom = 80;
    for (compact = 0; compact < 2; ++compact)
    {
        bounds.right = compact ? 45 : 150;
        bounds.bottom = compact ? 22 : 70;
        for (alignment = TKUI_TEXT_ALIGN_LEFT; alignment <= TKUI_TEXT_ALIGN_RIGHT; ++alignment)
        {
            CHECK(tkui_edit_view_prepare(view, &bounds, 3, 100, alignment, 1) == TKUI_OK);
            CHECK(tkui_edit_view_prepare(reference_view, &bounds, 3, 100, alignment, 1) == TKUI_OK);
            for (mode = 0; mode < 2; ++mode)
            {
                memset(actual, 0x5a, sizeof(actual));
                memset(expected, 0x5a, sizeof(expected));
                surface.alpha = mode ? 0xff000000u : 0;
                surface.pixels = actual;
                CHECK(tkui_edit_view_draw(view, &surface, &colors, 3) == TKUI_OK);
                surface.pixels = expected;
                CHECK(tkui_edit_view_draw(reference_view, &surface, &colors, 3) == TKUI_OK);
                CHECK(memcmp(actual, expected, sizeof(actual)) == 0);
            }
        }
    }
    CHECK(tkui_edit_view_hit(view, INT_MIN, 0) == TKUI_OK);
    for (index = 0; index < sizeof(boundaries) / sizeof(boundaries[0]); ++index)
    {
        CHECK(tkui_edit_model_selection(model, &anchor, &caret) == TKUI_OK &&
              caret == boundaries[index]);
        CHECK(tkui_edit_view_move(view, 1, 0) == TKUI_OK);
    }
    CHECK(strcmp(tkui_edit_model_text(model), text) == 0);
    CHECK(tkui_edit_model_project_preedit(model, "XYZ", 1, 1, &projection, &range) == TKUI_OK);
    CHECK(tkui_edit_model_is_password(projection));
    CHECK(tkui_text_layout_create_password(font, "a\nb", &invalid) == TKUI_TEXT_ARGUMENT &&
          !invalid);
cleanup:
    tkui_edit_view_destroy(view);
    tkui_edit_view_destroy(reference_view);
    tkui_edit_model_destroy(reference);
    tkui_edit_model_destroy(projection);
    tkui_edit_model_password(model, 0);
}

/**
 * @brief Checks for an empty mask and maximum source text without reducing the limit due to UTF-8.
 * @param font Borrowed font with 12 px height; not NULL.
 * @return Returns nothing; releases the temporary source bytes and layout.
 */
static void test_password_limit(tkui_text_font *font)
{
    tkui_text_layout *layout = NULL;
    tkui_text_metrics metrics;
    tkui_text_caret caret = { 65536, TKUI_TEXT_UPSTREAM };
    char *text = (char *)malloc(65538);
    int x;
    CHECK(tkui_text_layout_create_password(font, "", &layout) == TKUI_TEXT_OK);
    tkui_text_layout_destroy(layout);
    layout = NULL;
    CHECK(text != NULL);
    if (!text)
    {
        return;
    }
    memset(text, 'a', 65537);
    text[65536] = 0;
    CHECK(tkui_text_layout_create_password(font, text, &layout) == TKUI_TEXT_OK);
    if (layout)
    {
        CHECK(tkui_text_layout_metrics(layout, &metrics) == TKUI_TEXT_OK);
        CHECK(metrics.glyph_count == 65536);
        CHECK(tkui_text_grapheme_geometry(layout, &caret, &x) == TKUI_TEXT_OK && x > 0);
        tkui_text_layout_destroy(layout);
        layout = NULL;
    }
    text[65536] = 'a';
    text[65537] = 0;
    CHECK(tkui_text_layout_create_password(font, text, &layout) == TKUI_TEXT_LIMIT && !layout);
    free(text);
}

/**
 * @brief Runs the general view checks without a window system.
 * @return 0 if all tests are successful, otherwise 1.
 */
int main(void)
{
#ifdef _WIN32
    const char *path = "C:/Windows/Fonts/segoeui.ttf";
#else
    const char *path = "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf";
#endif
    const int sizes[] = { 12, 21, 37 };
    size_t size_index;
    size_t baseline = tkui_test_live_allocations();
    for (size_index = 0; size_index < sizeof(sizes) / sizeof(sizes[0]); ++size_index)
    {
        tkui_text_font *font = NULL;
        tkui_edit_model *model = NULL;
        tkui_edit_view *view = NULL;
        CHECK(tkui_text_font_open(path, sizes[size_index], &font) == TKUI_TEXT_OK);
        CHECK(tkui_edit_model_create(128, &model) == TKUI_OK);
        if (font && model)
        {
            tkui_test_fail_allocations_after(0);
            CHECK(tkui_edit_view_create(model, font, &view) == TKUI_ERROR_MEMORY && view == NULL);
            tkui_test_reset_allocations();
            CHECK(tkui_edit_view_create(model, font, &view) == TKUI_OK);
            if (view)
            {
                test_geometry(model, view);
                test_pixels(model, view, font);
                tkui_edit_view_destroy(view);
            }
            test_failures(model, font);
            test_font_refresh(model, path);
            test_preedit(model, font);
            test_underline(model, font);
            test_password(model, font);
            if (!size_index)
            {
                test_password_limit(font);
            }
        }
        tkui_edit_model_destroy(model);
        tkui_text_font_destroy(font);
        CHECK(tkui_test_live_allocations() == baseline);
    }
    return failures ? 1 : 0;
}
