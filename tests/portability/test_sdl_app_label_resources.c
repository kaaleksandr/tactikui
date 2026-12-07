/** @file test_sdl_app_label_resources.c @brief Ownership of model/font/view and rollback SDL Label. */
#include "../../src/platform/tkui_sdl_app_text_internal.h"
#include "../tkui_test_hooks.h"
#include <stdio.h>
#include <string.h>

/** @brief The number of violations also checked in Release. */
static int failures;

/**
 * @brief Accounts for violation with expression and row number.
 * @param valid Nonzero on success.
 * @param expression Borrowed ASCII expression; not NULL.
 * @param line Source line number.
 * @return Returns nothing; increases failures on failure.
 */
static void check(int valid, const char *expression, int line)
{
    if (!valid)
    {
        ++failures;
        fprintf(stderr, "%d: %s\n", line, expression);
    }
}

/** @brief Checks the expression once independently of NDEBUG. */
#define CHECK(expression) check((expression) != 0, #expression, __LINE__)

/**
 * @brief Tests all self-failover stages without leakage of partially created resources.
 * @return Returns nothing; a successful limit must meet before 64 TUI-allocations.
 */
static void test_failures(void)
{
    tkui_theme theme;
    tkui_sdl_app_label *label = NULL;
    size_t baseline = tkui_test_live_allocations();
    size_t attempt;
    int completed = 0;
    tkui_theme_light(&theme);
    for (attempt = 0; attempt < 64; ++attempt)
    {
        tkui_status status;
        tkui_test_fail_allocations_after(attempt);
        status = tkui_sdl_app_label_create(
            NULL, "AAAA AAAA", &theme, NULL, 1, 0, "collection-fixture.ttc", 1, &label);
        tkui_test_reset_allocations();
        if (status == TKUI_OK)
        {
            CHECK(label);
            completed = 1;
            tkui_sdl_app_label_destroy(label);
            break;
        }
        CHECK(status == TKUI_ERROR_MEMORY && !label);
        CHECK(tkui_test_live_allocations() == baseline);
    }
    CHECK(completed && tkui_test_live_allocations() == baseline);
}

/**
 * @brief Checks stage/discard/commit with the actual wrap and preserving the directed selection.
 * @return Returns nothing; view is released to font, model is preserved between updates.
 */
static void test_stage(void)
{
    tkui_theme theme;
    tkui_style style = { 0 };
    tkui_sdl_app_label *label = NULL;
    tkui_label_model *model;
    tkui_label_view *old_view, *prepared_view;
    tkui_text_font *old_font;
    tkui_core_rect bounds = { 7, 5, 87, 205 };
    char path[] = "collection-fixture.ttc";
    size_t anchor, caret;
    size_t attempt, owned;
    int completed = 0;
    int width, height, updated_height;
    tkui_theme_light(&theme);
    CHECK(tkui_sdl_app_label_create(NULL, "AAAA AAAA AAAA", &theme, NULL, 1, 0, path, 1, &label) ==
          TKUI_OK);
    if (!label)
    {
        return;
    }
    path[0] = 'X';
    CHECK(!strcmp(label->path, "collection-fixture.ttc"));
    model = label->model;
    CHECK(tkui_label_model_select(model, 4, 0) == TKUI_OK);
    CHECK(tkui_sdl_app_label_measure(label, 76, 0, TKUI_TEXT_ALIGN_LEFT, &width) == TKUI_OK);
    CHECK(width > 0);
    CHECK(tkui_sdl_app_label_measure(label, 76, 1, TKUI_TEXT_ALIGN_LEFT, &height) == TKUI_OK);
    CHECK(tkui_label_view_prepare(
              label->view, &bounds, 2, 2, TKUI_TEXT_ALIGN_LEFT, TKUI_LABEL_WRAP_UNICODE) ==
          TKUI_OK);
    old_view = label->view;
    old_font = label->font;
    style.override_mask = TKUI_STYLE_FONT_SIZE;
    style.font_size = 21;
    owned = tkui_test_live_allocations();
    for (attempt = 0; attempt < 64; ++attempt)
    {
        tkui_status status;
        tkui_test_fail_allocations_after(attempt);
        status = tkui_sdl_app_label_stage(label, &theme, &style, 1.5f, 1);
        tkui_test_reset_allocations();
        if (status == TKUI_OK)
        {
            completed = 1;
            tkui_sdl_app_label_discard(label);
            break;
        }
        CHECK(status == TKUI_ERROR_MEMORY && !label->pending_font && !label->pending_view);
        CHECK(label->view == old_view && label->font == old_font);
        CHECK(tkui_test_live_allocations() == owned);
    }
    CHECK(completed && tkui_test_live_allocations() == owned);
    CHECK(tkui_sdl_app_label_stage(label, &theme, &style, 1.5f, 1) == TKUI_OK);
    CHECK(label->view == old_view && label->font == old_font && label->model == model);
    CHECK(label->pending_view && label->pending_font);
    CHECK(tkui_sdl_app_label_measure(label, 76, 1, TKUI_TEXT_ALIGN_LEFT, &updated_height) ==
          TKUI_OK);
    CHECK(updated_height > height);
    {
        uint32_t pixels[32 * 16] = { 0 };
        tkui_raster_surface surface = { pixels, 32, 16, 32, { 0, 0, 32, 16 }, 0xff000000 };
        tkui_label_view_colors colors = { 0xabcdef, 0, 0xffffff };
        CHECK(tkui_label_view_draw(old_view, &surface, &colors, 0) == TKUI_OK);
    }
    tkui_sdl_app_label_discard(label);
    CHECK(label->view == old_view && label->font == old_font && !label->pending_view);
    CHECK(tkui_sdl_app_label_measure(label, 76, 1, TKUI_TEXT_ALIGN_LEFT, &updated_height) ==
          TKUI_OK);
    CHECK(updated_height == height);
    CHECK(tkui_sdl_app_label_stage(label, &theme, &style, 1.5f, 0) == TKUI_OK);
    prepared_view = label->pending_view;
    CHECK(tkui_sdl_app_label_measure(label, 76, 1, TKUI_TEXT_ALIGN_LEFT, &updated_height) ==
          TKUI_OK);
    CHECK(tkui_label_view_prepare(
              prepared_view, &bounds, 2, 2, TKUI_TEXT_ALIGN_LEFT, TKUI_LABEL_WRAP_UNICODE) ==
          TKUI_OK);
    tkui_sdl_app_label_commit(label);
    CHECK(label->model == model && label->view == prepared_view);
    CHECK(!label->pending_font && !label->pending_view);
    CHECK(tkui_label_model_selection(model, &anchor, &caret) == TKUI_OK && anchor == 4 &&
          caret == 0);
    CHECK(tkui_sdl_app_label_stage(label, &theme, NULL, 0, 0) == TKUI_ERROR_ARGUMENT);
    CHECK(label->view == prepared_view && !label->pending_font);
    tkui_sdl_app_label_destroy(label);
}

/**
 * @brief Checks the resources of the future public Label without display and SDL main setup.
 * @return 0 on success, otherwise 1; own TUI allocations are returned to baseline.
 */
int main(void)
{
    size_t baseline = tkui_test_live_allocations();
    test_failures();
    test_stage();
    CHECK(tkui_test_live_allocations() == baseline);
    return failures ? 1 : 0;
}
