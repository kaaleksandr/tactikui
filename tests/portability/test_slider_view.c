/** @file test_slider_view.c @brief Drawing, snapshots and OOM of two-sided captions Slider. */
#include "../../src/platform/tkui_slider_view.h"
#include "../tkui_test_hooks.h"
#include <limits.h>
#include <stdio.h>
#include <string.h>

enum
{
    WIDTH = 512,
    HEIGHT = 256
};

static uint32_t actual[WIDTH * HEIGHT], expected[WIDTH * HEIGHT];
static int failures;

/** @brief Borrowing the source model and managed failure of the real font resolver. */
typedef struct resolver_context
{
    tkui_slider_model *model;
    int calls;
    tkui_text_status status;
} resolver_context;

/**
 * @brief Considers the error independently of NDEBUG.
 * @param condition Nonzero on success.
 * @param expression Borrowed expression; not NULL.
 * @param line Source line number.
 * @return Returns nothing; prints diagnostics and increases failures.
 */
static void check(int condition, const char *expression, int line)
{
    if (!condition)
    {
        ++failures;
        fprintf(stderr, "%d: %s\n", line, expression);
    }
}

/** @brief Tests the expression once in Debug and Release. */
#define CHECK(expression) check(!!(expression), #expression, __LINE__)

/**
 * @brief Fills in the normal physical dimensions and real metrics of the caption snapshot.
 * @param view Borrowed snapshot; not NULL.
 * @param input Obligation to output general geometry without possession.
 * @return Returns nothing; sets the range 0..100 and both sides.
 */
static void layout_input(tkui_slider_view *view, tkui_slider_layout_input *input)
{
    memset(input, 0, sizeof(*input));
    input->bounds.right = WIDTH;
    input->bounds.bottom = HEIGHT;
    input->maximum = 100;
    input->value = 50;
    input->diameter = 20;
    input->thickness = 4;
    input->tick_gap = 3;
    input->tick_length = 5;
    input->label_gap = 4;
    input->tick_placement = TKUI_SLIDER_TICKS_BOTH;
    input->ticks_visible = 1;
    tkui_slider_view_metrics(view, &input->label_width, &input->font_height, &input->label_count);
    input->label_width += 2;
}

/**
 * @brief Creates a framebuffer with a full clip and a normal opaque alpha.
 * @param pixels Borrowing memory is not less than WIDTH*HEIGHT pixels; not NULL.
 * @return Incompetent representation of the surface, memory stores the calling code.
 */
static tkui_raster_surface surface_for(uint32_t *pixels)
{
    tkui_raster_surface surface = { pixels,    WIDTH, HEIGHT, WIDTH, { 0, 0, WIDTH, HEIGHT },
                                    0xff000000 };
    return surface;
}

/**
 * @brief Checks the two-sided drawing, partial repaint, model snapshot and each OOM preparation.
 * @param font Borrowing physical font; not NULL, lives until check is complete.
 * @return Nothing is returned; all models and representations are released.
 */
static void transactions(tkui_text_font *font)
{
    const tkui_slider_tick_utf8 ticks[] = { { -1, "hidden" }, { 0, "Ag" },    { 25, "" },
                                            { 50, "Agjp" },   { 100, "END" }, { 101, "hidden" } };
    tkui_slider_model model = { 0 };
    tkui_slider_view *view = NULL, *failed = NULL;
    tkui_slider_layout_input input, candidate;
    tkui_theme theme;
    tkui_style style = { 0 };
    tkui_slider_appearance appearance = { 0 };
    tkui_raster_surface surface = surface_for(actual);
    int width, height, count, attempt, success = 0, vertical;
    size_t live;
    CHECK(tkui_theme_resolve_preset(&theme, TKUI_THEME_BLUE, TKUI_THEME_MODE_LIGHT, 0) == TKUI_OK);
    appearance.theme = &theme;
    appearance.style = &style;
    appearance.background = theme.background;
    appearance.enabled = 1;
    CHECK(tkui_core_slider_model_set_ticks(&model, ticks, 6) == TKUI_OK);
    CHECK(tkui_slider_view_create(&model, 0, 100, font, &view) == TKUI_OK);
    if (!view)
    {
        goto cleanup;
    }
    tkui_slider_view_metrics(view, &width, &height, &count);
    CHECK(width > 0 && height > 0 && count == 3);
    CHECK(tkui_slider_view_draw(view, &surface, &appearance, 50, 2, 3) == TKUI_ERROR_VALIDATION);
    layout_input(view, &input);
    CHECK(tkui_slider_view_prepare(view, &input, 2) == TKUI_OK);
    memset(actual, 0, sizeof(actual));
    CHECK(tkui_slider_view_draw(view, &surface, &appearance, 50, 2, 3) == TKUI_OK);
    memcpy(expected, actual, sizeof(actual));
    memset(actual, 0, sizeof(actual));
    surface.clip.right = WIDTH / 2;
    CHECK(tkui_slider_view_draw(view, &surface, &appearance, 50, 2, 3) == TKUI_OK);
    surface.clip.left = WIDTH / 2;
    surface.clip.right = WIDTH;
    CHECK(tkui_slider_view_draw(view, &surface, &appearance, 50, 2, 3) == TKUI_OK);
    CHECK(!memcmp(actual, expected, sizeof(actual)));
    surface.clip.left = 0;
    candidate = input;
    candidate.bounds.right -= 31;
    candidate.vertical = 1;
    candidate.reversed = 1;
    /* Warm up the font/glyph cache until you check the exact number of live TUI selections. */
    CHECK(tkui_slider_view_prepare(view, &candidate, 2) == TKUI_OK);
    CHECK(tkui_slider_view_prepare(view, &input, 2) == TKUI_OK);
    live = tkui_test_live_allocations();
    for (attempt = 0; attempt < 512; ++attempt)
    {
        tkui_status status;
        tkui_test_fail_allocations_after(attempt);
        status = tkui_slider_view_prepare(view, &candidate, 2);
        tkui_test_reset_allocations();
        if (status == TKUI_OK)
        {
            success = 1;
            break;
        }
        CHECK(status == TKUI_ERROR_MEMORY);
        CHECK(tkui_test_live_allocations() == live);
        memset(actual, 0, sizeof(actual));
        CHECK(tkui_slider_view_draw(view, &surface, &appearance, 50, 2, 3) == TKUI_OK);
        CHECK(!memcmp(actual, expected, sizeof(actual)));
    }
    CHECK(success);
    CHECK(tkui_slider_view_prepare(view, &input, 2) == TKUI_OK);
    tkui_test_fail_allocations_after(0);
    input.value = 99;
    CHECK(tkui_slider_view_prepare(view, &input, 2) == TKUI_OK);
    memset(actual, 0, sizeof(actual));
    CHECK(tkui_slider_view_draw(view, &surface, &appearance, 50, 2, 3) == TKUI_OK);
    tkui_test_reset_allocations();
    CHECK(!memcmp(actual, expected, sizeof(actual)));
    /* The cache holds copies of all captions and does not refer to the modified source list. */
    CHECK(tkui_core_slider_model_set_ticks(&model, NULL, 0) == TKUI_OK);
    memset(actual, 0, sizeof(actual));
    CHECK(tkui_slider_view_draw(view, &surface, &appearance, 50, 2, 3) == TKUI_OK);
    CHECK(!memcmp(actual, expected, sizeof(actual)));
    for (vertical = 0; vertical < 2; ++vertical)
    {
        input.vertical = vertical;
        input.reversed = 1;
        CHECK(tkui_slider_view_prepare(view, &input, 2) == TKUI_OK);
        memset(actual, 0, sizeof(actual));
        CHECK(tkui_slider_view_draw(view, &surface, &appearance, 50, 2, 3) == TKUI_OK);
    }
    input.bounds.left = INT_MIN;
    input.bounds.right = INT_MAX;
    CHECK(tkui_slider_view_prepare(view, &input, 2) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_slider_view_create(NULL, 100, 0, font, &failed) == TKUI_ERROR_ARGUMENT && !failed);
    CHECK(tkui_slider_view_create(NULL, 0, 100, NULL, &failed) == TKUI_ERROR_ARGUMENT && !failed);
    CHECK(tkui_slider_view_create(NULL, 0, 100, font, &failed) == TKUI_OK);
    tkui_slider_view_destroy(failed);
    failed = NULL;
    CHECK(tkui_core_slider_model_set_ticks(&model, ticks, 6) == TKUI_OK);
    live = tkui_test_live_allocations();
    success = 0;
    for (attempt = 0; attempt < 512; ++attempt)
    {
        tkui_status status;
        tkui_test_fail_allocations_after(attempt);
        status = tkui_slider_view_create(&model, 0, 100, font, &failed);
        tkui_test_reset_allocations();
        if (status == TKUI_OK)
        {
            success = 1;
            tkui_slider_view_destroy(failed);
            failed = NULL;
            break;
        }
        CHECK(status == TKUI_ERROR_MEMORY && !failed);
        CHECK(tkui_test_live_allocations() == live);
    }
    CHECK(success);

cleanup:
    tkui_slider_view_destroy(failed);
    tkui_slider_view_destroy(view);
    tkui_core_slider_model_dispose(&model);
}

/**
 * @brief Compares the compact caption with the full high benchmark of the general text renderer.
 * @param font Borrowing physical font; not NULL.
 * @return Returns nothing; top/bottom outputs must match exactly.
 */
static void compact(tkui_text_font *font)
{
    const char *text = "Agjp";
    const tkui_slider_tick_utf8 tick = { 50, "Agjp" };
    tkui_slider_model model = { 0 };
    tkui_slider_view *view = NULL;
    tkui_slider_layout_input input;
    tkui_slider_appearance appearance = { 0 };
    tkui_theme theme;
    tkui_style style = { 0 };
    tkui_text_layout *reference = NULL;
    tkui_text_metrics metrics;
    tkui_text_placement placement = { 0 };
    tkui_raster_surface surface = surface_for(actual);
    int reversed, side;
    CHECK(tkui_core_slider_model_set_ticks(&model, &tick, 1) == TKUI_OK);
    CHECK(tkui_slider_view_create(&model, 0, 100, font, &view) == TKUI_OK);
    CHECK(tkui_text_layout_create(font, text, TKUI_TEXT_AUTO, &reference) == TKUI_TEXT_OK);
    if (!view || !reference)
    {
        goto cleanup;
    }
    CHECK(tkui_text_layout_metrics(reference, &metrics) == TKUI_TEXT_OK);
    CHECK(tkui_theme_resolve_preset(&theme, TKUI_THEME_BLUE, TKUI_THEME_MODE_LIGHT, 0) == TKUI_OK);
    style.override_mask = TKUI_STYLE_TEXT;
    style.text = 0xffffff;
    appearance.theme = &theme;
    appearance.style = &style;
    appearance.enabled = 1;
    layout_input(view, &input);
    input.bounds.bottom = input.font_height;
    input.padding = 100;
    input.tick_placement = TKUI_SLIDER_TICKS_BEFORE;
    CHECK(tkui_slider_view_prepare(view, &input, 2) == TKUI_OK);
    memset(actual, 0, sizeof(actual));
    CHECK(tkui_slider_view_draw(view, &surface, &appearance, -1, 2, 3) == TKUI_OK);
    memset(expected, 0, sizeof(expected));
    placement.x = WIDTH / 2 - metrics.width / 2;
    placement.y = 0;
    placement.clip = surface.clip;
    surface.pixels = expected;
    CHECK(tkui_text_draw_placed(reference, &surface, &placement, 0xffffff) == TKUI_TEXT_OK);
    CHECK(!memcmp(actual, expected, sizeof(actual)));
    input.tick_placement = TKUI_SLIDER_TICKS_AFTER;
    CHECK(tkui_slider_view_prepare(view, &input, 2) == TKUI_OK);
    memset(actual, 0, sizeof(actual));
    surface.pixels = actual;
    CHECK(tkui_slider_view_draw(view, &surface, &appearance, -1, 2, 3) == TKUI_OK);
    CHECK(!memcmp(actual, expected, sizeof(actual)));
    input.vertical = 1;
    input.padding = 0;
    input.bounds.bottom = HEIGHT;
    input.tick_placement = TKUI_SLIDER_TICKS_BOTH;
    for (reversed = 0; reversed < 2; ++reversed)
    {
        tkui_slider_placement geometry;
        input.reversed = reversed;
        CHECK(tkui_core_slider_layout(&input, &geometry));
        CHECK(tkui_slider_view_prepare(view, &input, 2) == TKUI_OK);
        memset(actual, 0, sizeof(actual));
        surface.pixels = actual;
        CHECK(tkui_slider_view_draw(view, &surface, &appearance, -1, 2, 3) == TKUI_OK);
        memset(expected, 0, sizeof(expected));
        surface.pixels = expected;
        placement.y = geometry.center - input.font_height / 2;
        for (side = 0; side < 2; ++side)
        {
            /* Full high benchmark checks LEFT/RIGHT without repeating caption placement. */
            placement.x =
                side ? geometry.knob.right + input.tick_gap + input.tick_length + input.label_gap
                     : geometry.knob.left - input.tick_gap - input.tick_length - input.label_gap -
                           metrics.width;
            CHECK(tkui_text_draw_placed(reference, &surface, &placement, 0xffffff) == TKUI_TEXT_OK);
        }
        CHECK(!memcmp(actual, expected, sizeof(actual)));
    }

cleanup:
    tkui_text_layout_destroy(reference);
    tkui_slider_view_destroy(view);
    tkui_core_slider_model_dispose(&model);
}

/**
 * @brief Changes the source model on first shaping and simulates a text engine failure.
 * @param context Borrowed resolver_context before font destruction; not NULL.
 * @param codepoints Borrowing missing grapheme; not NULL, not retained.
 * @param count Number of scalars 1..64.
 * @param path Required NULL output; additional font is not loaded.
 * @param face_index Obligation output zero, possession is not transferred.
 * @return Managed status, including MEMORY; the source list is cleared on first call.
 */
static tkui_text_status resolve_slider(
    void *context, const uint32_t *codepoints, size_t count, const char **path, int *face_index)
{
    resolver_context *resolver = (resolver_context *)context;
    CHECK(codepoints && count && count <= 64);
    if (!resolver->calls++)
    {
        CHECK(tkui_core_slider_model_set_ticks(resolver->model, NULL, 0) == TKUI_OK);
    }
    *path = NULL;
    *face_index = 0;
    return resolver->status;
}

/**
 * @brief Checks for independence from source mutation and rollback when actual shaping fails.
 * @return Returns nothing; destroys the view to the borrowed font and its context.
 */
static void resolver_transactions(void)
{
    const tkui_slider_tick_utf8 ticks[] = { { 20, "A" }, { 80, "B" } };
    tkui_slider_model model = { 0 };
    resolver_context resolver = { &model, 0, TKUI_TEXT_OK };
    tkui_text_font *font = NULL;
    tkui_slider_view *view = NULL;
    tkui_slider_layout_input input;
    tkui_theme theme;
    tkui_style style = { 0 };
    tkui_slider_appearance appearance = { 0 };
    tkui_raster_surface surface = surface_for(actual);
    int width, height, count;
    CHECK(tkui_text_font_open("caret-fixture.ttf", 18, &font) == TKUI_TEXT_OK);
    CHECK(tkui_core_slider_model_set_ticks(&model, ticks, 2) == TKUI_OK);
    if (!font)
    {
        goto cleanup;
    }
    CHECK(tkui_text_font_set_resolver(font, resolve_slider, &resolver, NULL) == TKUI_TEXT_OK);
    CHECK(tkui_slider_view_create(&model, 0, 100, font, &view) == TKUI_OK);
    if (!view)
    {
        goto cleanup;
    }
    tkui_slider_view_metrics(view, &width, &height, &count);
    CHECK(resolver.calls && model.count == 0 && count == 2);
    CHECK(width > 0 && height > 0);
    CHECK(tkui_theme_resolve_preset(&theme, TKUI_THEME_BLUE, TKUI_THEME_MODE_LIGHT, 0) == TKUI_OK);
    appearance.theme = &theme;
    appearance.style = &style;
    appearance.enabled = 1;
    layout_input(view, &input);
    CHECK(tkui_slider_view_prepare(view, &input, 2) == TKUI_OK);
    memset(actual, 0, sizeof(actual));
    CHECK(tkui_slider_view_draw(view, &surface, &appearance, 20, 2, 3) == TKUI_OK);
    memcpy(expected, actual, sizeof(actual));
    resolver.status = TKUI_TEXT_MEMORY;
    input.bounds.right -= 100;
    CHECK(tkui_slider_view_prepare(view, &input, 2) == TKUI_ERROR_MEMORY);
    memset(actual, 0, sizeof(actual));
    CHECK(tkui_slider_view_draw(view, &surface, &appearance, 20, 2, 3) == TKUI_OK);
    CHECK(!memcmp(actual, expected, sizeof(actual)));

cleanup:
    tkui_slider_view_destroy(view);
    tkui_text_font_destroy(font);
    tkui_core_slider_model_dispose(&model);
}

/**
 * @brief Checks font sizes, strict snapshots, atomicity and no leaks without SDL.
 * @param argc Number of CRT arguments; not less than 1.
 * @param argv Borrowed CRT array; argv[1] specifies the optional UTF-8 font path.
 * @return 0 for success; 1 for draw break, rollback, or resource ownership.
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
    for (index = 0; index < sizeof(sizes) / sizeof(*sizes); ++index)
    {
        tkui_text_font *font = NULL;
        CHECK(tkui_text_font_open(path, sizes[index], &font) == TKUI_TEXT_OK);
        if (font)
        {
            compact(font);
            transactions(font);
        }
        tkui_text_font_destroy(font);
    }
    resolver_transactions();
    CHECK(tkui_test_live_allocations() == baseline);
    return failures ? 1 : 0;
}
