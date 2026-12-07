/** @file test_sdl_app_menu_view.c @brief Caption snapshots popup without display: Unicode, glyphs and OOM. */
#include "../../src/platform/tkui_sdl_app_menu_view_internal.h"
#include "../tkui_test_hooks.h"
#include <tactik/core/tkui_theme.h>
#include <tactik/core/tkui_menu_visual.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int failures;

/**
 * @brief Record a failed check even when NDEBUG is defined.
 * @param condition Nonzero on success.
 * @param expression Borrowed checked expression; not NULL.
 * @param line The script line number.
 * @return Returns nothing; writes stderr and increases failures on error.
 */
static void check(int condition, const char *expression, int line)
{
    if (!condition)
    {
        ++failures;
        fprintf(stderr, "%d: %s\n", line, expression);
    }
}

/** @brief Calculates the expression once with the row number for diagnostics. */
#define CHECK(expression) check((expression) != 0, #expression, __LINE__)

/**
 * @brief Adds a real own point to the general model for snapshot preparation.
 * @param model Mandatory variable model.
 * @param parent SUBMENU ID or -1 for root.
 * @param kind Item type; lines contain top/bottom marks and combining mark.
 * @return New ID or -1; failed copy is released.
 */
static int append(tkui_menu_model *model, int parent, tkui_menu_item_kind kind)
{
    tkui_menu_item source = tkui_menu_item_default(), copy;
    int id = -1;
    source.kind = kind;
    source.text = L"A A\u0301gy";
    source.icon_text = L"A";
    source.shortcut_text = L"Ctrl+K";
    if (tkui_core_menu_item_copy(&source, &copy) != TKUI_OK)
    {
        CHECK(0);
        return -1;
    }
    if (tkui_core_menu_append_owned(model, parent, &copy, &id) != TKUI_OK)
    {
        tkui_core_menu_item_dispose(&copy);
        CHECK(0);
    }
    return id;
}

/**
 * @brief Builds the root command/separator/check/submenu and one child item.
 * @param model Required entry without resources; becomes the owner of the string/array.
 * @return Returns nothing; errors are logged by CHECK.
 */
static void model_create(tkui_menu_model *model)
{
    tkui_core_menu_model_init(model);
    CHECK(append(model, -1, TKUI_MENU_COMMAND) == 0);
    CHECK(append(model, -1, TKUI_MENU_SEPARATOR) == 1);
    CHECK(append(model, -1, TKUI_MENU_CHECK) == 2);
    CHECK(append(model, -1, TKUI_MENU_SUBMENU) == 3);
    CHECK(append(model, 3, TKUI_MENU_COMMAND) == 4);
}

/**
 * @brief Draws ready captions on a stand-alone surface with body/dirty clipping.
 * @param view Borrowed prepared snapshot; not NULL.
 * @param pixels Required variable framebuffer metrics.width×metrics.height.
 * @param dirty Borrowed dirty rect or NULL for full body.
 * @return Returns nothing; the model and font are not changed, the pixels remain with the caller.
 */
static void draw(tkui_sdl_menu_view *view, uint32_t *pixels, const tkui_core_rect *dirty)
{
    tkui_raster_surface surface;
    tkui_theme theme;
    tkui_style style = { 0 };
    tkui_sdl_menu_paint paint = { 0 };
    surface.pixels = pixels;
    surface.width = view->metrics.width;
    surface.height = view->metrics.height;
    surface.stride_pixels = (size_t)surface.width;
    surface.alpha = 0xff000000u;
    surface.clip.left = view->metrics.inset;
    surface.clip.top = view->metrics.inset;
    surface.clip.right = surface.width - view->metrics.inset;
    surface.clip.bottom = surface.height - view->metrics.inset;
    if (dirty)
    {
        if (surface.clip.left < dirty->left)
        {
            surface.clip.left = dirty->left;
        }
        if (surface.clip.top < dirty->top)
        {
            surface.clip.top = dirty->top;
        }
        if (surface.clip.right > dirty->right)
        {
            surface.clip.right = dirty->right;
        }
        if (surface.clip.bottom > dirty->bottom)
        {
            surface.clip.bottom = dirty->bottom;
        }
    }
    CHECK(tkui_theme_resolve_preset(&theme, TKUI_THEME_GOLD, TKUI_THEME_MODE_LIGHT, 0) == TKUI_OK);
    style.override_mask =
        TKUI_STYLE_BACKGROUND | TKUI_STYLE_BORDER | TKUI_STYLE_TEXT | TKUI_STYLE_RADIUS;
    style.text = 0xffffff;
    paint.theme = &theme;
    paint.style = &style;
    paint.scale = 1;
    paint.enabled = 1;
    paint.selected = paint.opened = -1;
    CHECK(tkui_sdl_menu_view_draw(view, &paint, &surface) == TKUI_OK);
}

/**
 * @brief Gets a full picture of captions with an opaque black background.
 * @param view Borrowed prepared snapshot with positive viewport; not NULL.
 * @return Custom CRT framebuffer for free or NULL on memory failure.
 */
static uint32_t *frame(tkui_sdl_menu_view *view)
{
    size_t count = (size_t)view->metrics.width * view->metrics.height, index;
    uint32_t *pixels = (uint32_t *)malloc(count * sizeof(*pixels));
    if (pixels)
    {
        for (index = 0; index < count; ++index)
        {
            pixels[index] = 0xff000000u;
        }
        draw(view, pixels, NULL);
    }
    return pixels;
}

/**
 * @brief Compares the entire height of the first caption with the independent high caption reference.
 * @param view Borrowed prepared snapshot without scrolling; not NULL.
 * @param alignment Alignment of the first caption used by arrange.
 * @return Returns nothing; CRT reference/frame and temporary view are released.
 */
static void check_glyphs(tkui_sdl_menu_view *view, tkui_text_alignment alignment)
{
    tkui_core_rect row, reference_bounds;
    tkui_menu_columns columns;
    tkui_caption_view *reference = NULL;
    tkui_raster_surface surface;
    uint32_t *actual = frame(view), *expected;
    size_t count, index;
    int height = view->rows[0].text.height, y, glyph_y, width = view->metrics.width;
    CHECK(actual);
    CHECK(tkui_core_menu_project_row(&view->metrics, view->rows[0].kind, 0, 0, &row));
    CHECK(tkui_core_menu_columns_rect(&view->metrics, &row, &columns));
    reference_bounds = columns.text;
    reference_bounds.top = 0;
    reference_bounds.bottom = height + 16;
    count = (size_t)width * (height + 16);
    expected = (uint32_t *)malloc(count * sizeof(*expected));
    CHECK(expected);
    if (!actual || !expected)
    {
        free(actual);
        free(expected);
        return;
    }
    for (index = 0; index < count; ++index)
    {
        expected[index] = 0xff000000u;
    }
    CHECK(tkui_caption_view_create(view->rows[0].text.model, view->font, &reference) == TKUI_OK);
    CHECK(tkui_caption_view_prepare(reference, &reference_bounds, 0, 0, alignment) == TKUI_OK);
    surface.pixels = expected;
    surface.width = width;
    surface.height = height + 16;
    surface.stride_pixels = (size_t)width;
    surface.alpha = 0xff000000u;
    surface.clip.left = 0;
    surface.clip.top = 0;
    surface.clip.right = width;
    surface.clip.bottom = height + 16;
    CHECK(tkui_caption_view_draw(reference, &surface, 0xffffff) == TKUI_OK);
    glyph_y = columns.text.top + (columns.text.bottom - columns.text.top - height) / 2;
    CHECK(glyph_y >= row.top && glyph_y + height <= row.bottom);
    for (y = 0; y < height; ++y)
    {
        size_t bytes = (size_t)(columns.text.right - columns.text.left) * sizeof(*expected);
        if (memcmp(actual + (size_t)(glyph_y + y) * width + columns.text.left,
                   expected + (size_t)(8 + y) * width + columns.text.left,
                   bytes))
        {
            CHECK(0);
            break;
        }
    }
    tkui_caption_view_destroy(reference);
    free(expected);
    free(actual);
}

/**
 * @brief Checks independent snapshot and geometry for fonts, DPI, padding and alignment.
 * @param path Borrowed UTF-8 path of the validation font; not NULL.
 * @return Returns nothing; all models/views/fonts are released between combinations.
 */
static void test_pixels(const char *path)
{
    const int sizes[] = { 12, 21, 37 }, paddings[] = { 0, 7, 100 };
    const float scales[] = { 1.0f, 1.5f };
    tkui_theme theme;
    size_t font, padding, scale;
    int alignment;
    CHECK(tkui_theme_resolve_preset(&theme, TKUI_THEME_GOLD, TKUI_THEME_MODE_LIGHT, 0) == TKUI_OK);
    for (font = 0; font < 3; ++font)
    {
        for (padding = 0; padding < 3; ++padding)
        {
            for (scale = 0; scale < 2; ++scale)
            {
                tkui_menu_model model;
                tkui_sdl_menu_view *view = NULL;
                tkui_style style = { 0 };
                model_create(&model);
                style.override_mask = TKUI_STYLE_PADDING | TKUI_STYLE_FONT_SIZE |
                                      TKUI_STYLE_FONT_UNDERLINE | TKUI_STYLE_FONT_STRIKEOUT;
                style.padding = paddings[padding];
                style.font_size = sizes[font];
                style.font_underline = style.font_strikeout = font == 1;
                CHECK(tkui_sdl_menu_view_create(
                          &model, -1, &theme, &style, scales[scale], 0, path, 0, &view) == TKUI_OK);
                CHECK(view && view->count == 4 && view->rows[1].kind == TKUI_MENU_SEPARATOR);
                tkui_core_menu_model_dispose(&model);
                if (!view)
                {
                    continue;
                }
                CHECK(!strcmp(tkui_label_model_text(view->rows[0].text.model), "A A\xcc\x81gy"));
                for (alignment = TKUI_TEXT_ALIGN_LEFT; alignment <= TKUI_TEXT_ALIGN_RIGHT;
                     ++alignment)
                {
                    CHECK(tkui_sdl_menu_view_arrange(view,
                                                     view->natural.width,
                                                     view->natural.height,
                                                     0,
                                                     (tkui_text_alignment)alignment) == TKUI_OK);
                    check_glyphs(view, (tkui_text_alignment)alignment);
                }
                tkui_sdl_menu_view_destroy(view);
            }
        }
    }
}

/**
 * @brief Checks for memory failures, partially visible lines, and scroll separators.
 * @param path Borrowed UTF-8 path of the validation font; not NULL.
 * @return Nothing returns; all own resources are released.
 */
static void test_transactions(const char *path)
{
    tkui_menu_model model;
    tkui_sdl_menu_view *view = NULL;
    tkui_theme theme;
    size_t attempt, live;
    int succeeded = 0, old_width, old_height;
    uint32_t *before, *after;
    model_create(&model);
    CHECK(tkui_theme_resolve_preset(&theme, TKUI_THEME_BLUE, TKUI_THEME_MODE_DARK, 0) == TKUI_OK);
    live = tkui_test_live_allocations();
    for (attempt = 0; attempt < 256; ++attempt)
    {
        tkui_status status;
        tkui_test_fail_allocations_after(attempt);
        status = tkui_sdl_menu_view_create(&model, -1, &theme, NULL, 1, 0, path, 0, &view);
        tkui_test_reset_allocations();
        if (status == TKUI_OK)
        {
            succeeded = 1;
            break;
        }
        CHECK(status == TKUI_ERROR_MEMORY && !view && tkui_test_live_allocations() == live);
    }
    CHECK(succeeded && view);
    tkui_core_menu_model_dispose(&model);
    if (!view)
    {
        return;
    }
    CHECK(tkui_sdl_menu_view_arrange(
              view, view->natural.width, view->natural.height, 0, TKUI_TEXT_ALIGN_LEFT) == TKUI_OK);
    before = frame(view);
    CHECK(before);
    old_width = view->metrics.width;
    old_height = view->metrics.height;
    succeeded = 0;
    for (attempt = 0; attempt < 256; ++attempt)
    {
        tkui_status status;
        tkui_caption_view *previous = view->rows[0].text.view;
        live = tkui_test_live_allocations();
        tkui_test_fail_allocations_after(attempt);
        status =
            tkui_sdl_menu_view_arrange(view, old_width + 24, old_height, 0, TKUI_TEXT_ALIGN_LEFT);
        tkui_test_reset_allocations();
        if (status == TKUI_OK)
        {
            succeeded = 1;
            break;
        }
        CHECK(status == TKUI_ERROR_MEMORY && view->rows[0].text.view == previous &&
              view->metrics.width == old_width && view->metrics.height == old_height &&
              tkui_test_live_allocations() == live);
        after = frame(view);
        CHECK(before && after &&
              !memcmp(before, after, (size_t)old_width * old_height * sizeof(*after)));
        free(after);
    }
    CHECK(succeeded);
    free(before);
    {
        int width = view->metrics.width,
            height = view->natural.row_height + 2 * view->natural.inset;
        int top = view->rows[1].offset - 1;
        uint32_t *full = frame(view), *scrolled;
        int y;
        /* The screen will have one pixel of the first row, the separator and part of the next. */
        tkui_test_fail_allocations_after(0);
        CHECK(tkui_sdl_menu_view_arrange(view, width, height, top, TKUI_TEXT_ALIGN_LEFT) ==
              TKUI_OK);
        tkui_test_reset_allocations();
        CHECK(view->first == 0 && view->end == 3);
        scrolled = frame(view);
        CHECK(full && scrolled);
        if (full && scrolled)
        {
            for (y = view->metrics.inset; y < height - view->metrics.inset; ++y)
            {
                CHECK(!memcmp(full + (size_t)(y + top) * width,
                              scrolled + (size_t)y * width,
                              (size_t)width * sizeof(*full)));
            }
        }
        free(full);
        free(scrolled);
    }
    tkui_test_fail_allocations_after(0);
    CHECK(tkui_sdl_menu_view_arrange(view,
                                     view->metrics.width,
                                     view->natural.row_height + 2 * view->natural.inset,
                                     view->rows[2].offset,
                                     TKUI_TEXT_ALIGN_RIGHT) == TKUI_OK);
    tkui_test_reset_allocations();
    CHECK(view->first == 2 && view->end == 3);
    before = frame(view);
    CHECK(before);
    if (before)
    {
        tkui_core_rect dirty = { view->metrics.width / 2,
                                 view->metrics.inset,
                                 view->metrics.width,
                                 view->metrics.height - view->metrics.inset };
        int x, y;
        size_t bytes = (size_t)view->metrics.width * view->metrics.height * sizeof(*before);
        after = (uint32_t *)malloc(bytes);
        CHECK(after);
        if (after)
        {
            memcpy(after, before, bytes);
            for (y = dirty.top; y < dirty.bottom; ++y)
            {
                for (x = dirty.left; x < dirty.right; ++x)
                {
                    after[(size_t)y * view->metrics.width + x] = 0xff000000u;
                }
            }
            draw(view, after, &dirty);
            CHECK(!memcmp(before, after, bytes));
            free(after);
        }
    }
    free(before);
    CHECK(tkui_sdl_menu_view_arrange(view, 1, 1, 0, TKUI_TEXT_ALIGN_LEFT) == TKUI_OK);
    CHECK(view->prepared && view->metrics.width == 1 && view->metrics.height == 1);
    tkui_sdl_menu_view_destroy(view);
}

/**
 * @brief Checks for empty levels, substitution and rejection of invalid arguments without leakage.
 * @param path Borrowing UTF-8 path of existing validation font; not NULL.
 * @return Returns nothing; releases the model and independent snapshot submenu.
 */
static void test_edges(const char *path)
{
    tkui_menu_model model;
    tkui_sdl_menu_view *view = NULL;
    tkui_theme theme;
    tkui_menu_metrics previous;
    size_t live;
    CHECK(tkui_theme_resolve_preset(&theme, TKUI_THEME_GOLD, TKUI_THEME_MODE_LIGHT, 0) == TKUI_OK);
    tkui_core_menu_model_init(&model);
    live = tkui_test_live_allocations();
    tkui_test_fail_allocations_after(0);
    CHECK(tkui_sdl_menu_view_create(&model, -1, &theme, NULL, 1, 0, path, 0, &view) == TKUI_OK);
    tkui_test_reset_allocations();
    CHECK(!view && tkui_test_live_allocations() == live);
    model_create(&model);
    CHECK(tkui_sdl_menu_view_create(&model, 0, &theme, NULL, 1, 0, path, 0, &view) ==
          TKUI_ERROR_ARGUMENT);
    CHECK(!view);
    CHECK(tkui_sdl_menu_view_create(&model, 3, &theme, NULL, 0, 0, path, 0, &view) ==
          TKUI_ERROR_ARGUMENT);
    CHECK(!view);
    CHECK(tkui_sdl_menu_view_create(&model, 3, &theme, NULL, 1, 0, path, 0, &view) == TKUI_OK);
    tkui_core_menu_model_dispose(&model);
    CHECK(view && view->count == 1 && view->rows[0].id == 4);
    if (view)
    {
        CHECK(tkui_sdl_menu_view_arrange(
                  view, view->natural.width, view->natural.height, 0, TKUI_TEXT_ALIGN_LEFT) ==
              TKUI_OK);
        previous = view->metrics;
        CHECK(tkui_sdl_menu_view_arrange(view, -1, 20, 0, TKUI_TEXT_ALIGN_LEFT) ==
              TKUI_ERROR_ARGUMENT);
        CHECK(!memcmp(&previous, &view->metrics, sizeof(previous)));
        /* A narrow body leaves empty columns neat and the ellipsis cache correct. */
        CHECK(
            tkui_sdl_menu_view_arrange(
                view, 2 * view->natural.inset + 1, view->natural.height, 0, TKUI_TEXT_ALIGN_LEFT) ==
            TKUI_OK);
        tkui_sdl_menu_view_destroy(view);
    }
}

/**
 * @brief Runs the C99 resource check without initializing the SDL and display.
 * @param argc The number of CRT arguments; 2 expected.
 * @param argv Borrowing arguments; argv[1] — UTF-8 file normal/COLR/bitmap font.
 * @return 0 on success, otherwise 1; all TUI allocations are returned to baseline.
 */
int main(int argc, char **argv)
{
    size_t baseline = tkui_test_live_allocations();
    if (argc != 2)
    {
        return 1;
    }
    test_pixels(argv[1]);
    test_transactions(argv[1]);
    test_edges(argv[1]);
    CHECK(tkui_test_live_allocations() == baseline);
    return failures ? 1 : 0;
}
