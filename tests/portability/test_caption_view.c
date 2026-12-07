/** @file test_caption_view.c @brief Normalization of caption, cache, compact drawing and OOM transactions. */
#include "../../src/platform/tkui_caption_view.h"
#include "../tkui_test_hooks.h"
#include <limits.h>
#include <stdio.h>
#include <string.h>

/** @brief Fixed framebuffer does not consume the limited Windows x86 stack. */
enum
{
    WIDTH = 512,
    HEIGHT = 160
};

static uint32_t actual[WIDTH * HEIGHT], expected[WIDTH * HEIGHT];
static int failures;

/**
 * @brief Logs a contract violation independently of NDEBUG.
 * @param condition Nonzero on success.
 * @param expression Borrowing expression with zero; not NULL.
 * @param line Source line number of the check.
 * @return No return value. Increments failures on error.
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
 * @brief Checks the displayed spaces and the preservation of the old display after width failure.
 * @param path Borrowing local UTF-8 font path before return; not NULL.
 * @param size Positive height em of physical pixels.
 * @return Returns nothing; destroys the view to font/model, snapshots are not retained.
 */
static void test_caption(const char *path, int size)
{
    const char source[] = "A\r\nA\rA\nA\tA\xe2\x80\xa8"
                          "A\xe2\x80\xa9"
                          "A";
    const char normalized[] = "A A A A A A A";
    tkui_text_font *font = NULL;
    tkui_label_model *model = NULL;
    tkui_caption_view *view = NULL, *failed = NULL;
    tkui_text_layout *reference = NULL;
    tkui_text_metrics metrics;
    tkui_text_placement placement;
    tkui_core_rect bounds, invalid;
    tkui_raster_surface surface = { 0 };
    int width = 17, height = 23;
    CHECK(tkui_text_font_open(path, size, &font) == TKUI_TEXT_OK);
    CHECK(tkui_label_model_create(source, &model) == TKUI_OK);
    if (!font || !model)
    {
        goto cleanup;
    }
    CHECK(tkui_caption_view_create(NULL, font, &failed) == TKUI_ERROR_ARGUMENT && !failed);
    CHECK(tkui_caption_view_create(model, NULL, &failed) == TKUI_ERROR_ARGUMENT && !failed);
    CHECK(tkui_caption_view_create(model, font, NULL) == TKUI_ERROR_ARGUMENT);
    tkui_test_fail_allocations_after(0);
    CHECK(tkui_caption_view_create(model, font, &failed) == TKUI_ERROR_MEMORY && !failed);
    tkui_test_reset_allocations();
    CHECK(tkui_caption_view_create(model, font, &view) == TKUI_OK);
    CHECK(tkui_text_layout_create(font, normalized, TKUI_TEXT_AUTO, &reference) == TKUI_TEXT_OK);
    if (!view || !reference)
    {
        goto cleanup;
    }
    CHECK(tkui_text_layout_metrics(reference, &metrics) == TKUI_TEXT_OK);
    surface.width = WIDTH;
    surface.height = HEIGHT;
    surface.stride_pixels = WIDTH;
    surface.alpha = 0xff000000u;
    surface.clip.right = WIDTH;
    surface.clip.bottom = HEIGHT;
    surface.pixels = actual;
    memset(actual, 0, sizeof(actual));
    CHECK(tkui_caption_view_draw(view, &surface, 0xffffffu) == TKUI_ERROR_VALIDATION);
    CHECK(tkui_caption_view_measure(view, &width, &height) == TKUI_OK);
    CHECK(width == metrics.width && height == metrics.height);
    CHECK(!strcmp(tkui_label_model_text(model), source));
    bounds.left = 12;
    bounds.right = WIDTH - 12;
    bounds.top = 20;
    bounds.bottom = bounds.top + metrics.height + 2;
    CHECK(metrics.width < bounds.right - bounds.left);
    CHECK(tkui_caption_view_prepare(view, &bounds, 0, 100, TKUI_TEXT_ALIGN_LEFT) == TKUI_OK);
    CHECK(tkui_caption_view_draw(view, &surface, 0xffffffu) == TKUI_OK);
    /* The standard is high enough and uses a full string, not a caption cache/ellipsis. */
    memset(expected, 0, sizeof(expected));
    placement.x = bounds.left;
    placement.y = bounds.top + 1;
    placement.clip = bounds;
    surface.pixels = expected;
    CHECK(tkui_text_draw_placed(reference, &surface, &placement, 0xffffffu) == TKUI_TEXT_OK);
    CHECK(!memcmp(actual, expected, sizeof(actual)));
    surface.pixels = actual;
    invalid = bounds;
    invalid.left = INT_MIN;
    invalid.right = INT_MAX;
    tkui_test_fail_allocations_after(0);
    CHECK(tkui_caption_view_measure(view, &width, &height) == TKUI_OK);
    CHECK(tkui_caption_view_prepare(view, &bounds, 0, 100, TKUI_TEXT_ALIGN_RIGHT) == TKUI_OK);
    CHECK(tkui_caption_view_prepare(view, &bounds, 0, 100, TKUI_TEXT_ALIGN_LEFT) == TKUI_OK);
    CHECK(tkui_caption_view_prepare(view, &invalid, 0, 0, TKUI_TEXT_ALIGN_LEFT) ==
          TKUI_ERROR_FORMAT);
    memset(actual, 0, sizeof(actual));
    CHECK(tkui_caption_view_draw(view, &surface, 0xffffffu) == TKUI_OK);
    tkui_test_reset_allocations();
    CHECK(!memcmp(actual, expected, sizeof(actual)));
    CHECK(tkui_label_model_set_text(model, "AA") == TKUI_OK);
    CHECK(tkui_caption_view_draw(view, &surface, 0xffffffu) == TKUI_ERROR_VALIDATION);
    width = 17;
    height = 23;
    tkui_test_fail_allocations_after(0);
    CHECK(tkui_caption_view_measure(view, &width, &height) == TKUI_ERROR_MEMORY);
    tkui_test_reset_allocations();
    CHECK(width == 17 && height == 23);
    CHECK(tkui_caption_view_prepare(view, &bounds, 0, 0, TKUI_TEXT_ALIGN_CENTER) == TKUI_OK);
    CHECK(tkui_caption_view_measure(NULL, &width, &height) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_caption_view_measure(view, NULL, &height) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_caption_view_prepare(view, NULL, 0, 0, TKUI_TEXT_ALIGN_LEFT) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_caption_view_prepare(view, &bounds, -1, 0, TKUI_TEXT_ALIGN_LEFT) ==
          TKUI_ERROR_ARGUMENT);
    bounds.right = bounds.left;
    CHECK(tkui_caption_view_prepare(view, &bounds, 0, 0, TKUI_TEXT_ALIGN_LEFT) == TKUI_OK);
    memset(actual, 0, sizeof(actual));
    memset(expected, 0, sizeof(expected));
    CHECK(tkui_caption_view_draw(view, &surface, 0xffffffu) == TKUI_OK);
    CHECK(!memcmp(actual, expected, sizeof(actual)));

cleanup:
    tkui_test_reset_allocations();
    tkui_caption_view_destroy(view);
    tkui_caption_view_destroy(failed);
    tkui_text_layout_destroy(reference);
    tkui_label_model_destroy(model);
    tkui_text_font_destroy(font);
}

/** @brief Context of managed failure shaping and replacement of models from font resolver. */
typedef struct resolver_context
{
    tkui_label_model *model;
    int calls, mutate;
    tkui_text_status status;
} resolver_context;

/**
 * @brief Simulates a text allocator failure or a model change during shaping.
 * @param context Borrowed resolver_context before font destruction; not NULL.
 * @param codepoints Borrowing scalars of the missing grapheme; not NULL, not retained.
 * @param count Number of scalars 1..64.
 * @param path Required output; always NULL, no additional file is loaded.
 * @param face_index Required exit; set to 0 without transferring ownership.
 * @return Status context, including MEMORY for deterministic failure shaping.
 */
static tkui_text_status resolve_caption(
    void *context, const uint32_t *codepoints, size_t count, const char **path, int *face_index)
{
    resolver_context *resolver = (resolver_context *)context;
    CHECK(codepoints && count && count <= 64);
    ++resolver->calls;
    if (resolver->mutate && resolver->calls == 1)
    {
        CHECK(tkui_label_model_set_text(resolver->model, resolver->mutate == 1 ? "ffiB" : "A") ==
              TKUI_OK);
    }
    *path = NULL;
    *face_index = 0;
    return resolver->status;
}

/**
 * @brief Checks the resolver reentry and display atomicity when shaping fails.
 * @return Returns nothing; destroys the font for the life of the borrowed context.
 */
static void test_resolver(void)
{
    tkui_text_font *font = NULL;
    tkui_label_model *model = NULL;
    tkui_caption_view *view = NULL;
    resolver_context resolver = { 0 };
    tkui_core_rect bounds = { 10, 10, 200, 80 }, narrow = { 10, 10, 11, 80 };
    tkui_raster_surface surface = { 0 };
    int width = 17, height = 23;
    /* Fixture does not contain A/B: resolver is called independently of system fonts. */
    CHECK(tkui_text_font_open("caret-fixture.ttf", 18, &font) == TKUI_TEXT_OK);
    CHECK(tkui_label_model_create("A", &model) == TKUI_OK);
    if (!font || !model)
    {
        goto cleanup;
    }
    resolver.model = model;
    resolver.mutate = 1;
    CHECK(tkui_text_font_set_resolver(font, resolve_caption, &resolver, NULL) == TKUI_TEXT_OK);
    CHECK(tkui_caption_view_create(model, font, &view) == TKUI_OK);
    if (!view)
    {
        goto cleanup;
    }
    CHECK(tkui_caption_view_measure(view, &width, &height) == TKUI_ERROR_VALIDATION);
    CHECK(resolver.calls && width == 17 && height == 23);
    CHECK(!strcmp(tkui_label_model_text(model), "ffiB"));
    resolver.mutate = 0;
    CHECK(tkui_caption_view_prepare(view, &bounds, 0, 0, TKUI_TEXT_ALIGN_LEFT) == TKUI_OK);
    surface.width = WIDTH;
    surface.height = HEIGHT;
    surface.stride_pixels = WIDTH;
    surface.alpha = 0xff000000u;
    surface.clip.right = WIDTH;
    surface.clip.bottom = HEIGHT;
    surface.pixels = expected;
    memset(expected, 0, sizeof(expected));
    CHECK(tkui_caption_view_draw(view, &surface, 0xffffffu) == TKUI_OK);
    {
        size_t index;
        int painted = 0;
        for (index = 0; index < sizeof(expected) / sizeof(expected[0]); ++index)
        {
            painted = painted || expected[index] != 0;
        }
        CHECK(painted);
    }
    /* The text stack itself uses CRT; the resolver gives a managed failure without replacing the allocator. */
    resolver.status = TKUI_TEXT_MEMORY;
    /* Width change does not require re-shaping as long as the measured line is placed. */
    ++bounds.right;
    resolver.calls = 0;
    CHECK(tkui_caption_view_prepare(view, &bounds, 0, 0, TKUI_TEXT_ALIGN_LEFT) == TKUI_OK);
    CHECK(!resolver.calls);
    CHECK(tkui_caption_view_prepare(view, &narrow, 0, 0, TKUI_TEXT_ALIGN_LEFT) ==
          TKUI_ERROR_MEMORY);
    surface.pixels = actual;
    memset(actual, 0, sizeof(actual));
    CHECK(tkui_caption_view_draw(view, &surface, 0xffffffu) == TKUI_OK);
    CHECK(!memcmp(actual, expected, sizeof(actual)));
    resolver.status = TKUI_TEXT_OK;
    resolver.mutate = 2;
    resolver.calls = 0;
    CHECK(tkui_caption_view_prepare(view, &narrow, 0, 0, TKUI_TEXT_ALIGN_LEFT) ==
          TKUI_ERROR_VALIDATION);
    CHECK(!strcmp(tkui_label_model_text(model), "A"));
    resolver.mutate = 0;
    CHECK(tkui_caption_view_prepare(view, &bounds, 0, 0, TKUI_TEXT_ALIGN_LEFT) == TKUI_OK);

cleanup:
    tkui_caption_view_destroy(view);
    tkui_text_font_destroy(font);
    tkui_label_model_destroy(model);
}

/**
 * @brief Checks the cache for three font sizes and no leaks on all branches.
 * @param argc Number of CRT arguments; not less than 1.
 * @param argv Borrowed CRT array; argv[1] if available specifies the local UTF-8 font path.
 * @return 0 on success, otherwise 1; the common text font stack does not require SDL and display.
 */
int main(int argc, char **argv)
{
#ifdef _WIN32
    const char *path = "C:/Windows/Fonts/segoeui.ttf";
#else
    const char *path = "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf";
#endif
    const int sizes[] = { 12, 21, 37 };
    size_t index, baseline = tkui_test_live_allocations();
    if (argc > 1)
    {
        path = argv[1];
    }
    for (index = 0; index < sizeof(sizes) / sizeof(sizes[0]); ++index)
    {
        test_caption(path, sizes[index]);
    }
    test_resolver();
    CHECK(tkui_test_live_allocations() == baseline);
    return failures ? 1 : 0;
}
