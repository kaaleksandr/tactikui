/** @file test_sdl_app_edit_resources.c @brief Ownership of EditLine, OOM and font transaction resources. */
#define SDL_MAIN_HANDLED
#include "../../src/platform/tkui_sdl_app_edit_internal.h"
#include "../tkui_test_hooks.h"
#include <tactik/core/tkui_number_edit.h>
#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>
#include <stdio.h>
#include <string.h>

/** @brief Checks remain active with NDEBUG. */
static int failures;

/**
 * @brief Records the violation along with the expression and the row number.
 * @param condition Nonzero on success.
 * @param expression The borrowed string of the expression; not NULL.
 * @param line Source line number.
 * @return No return value. Increments failures if the assertion fails.
 */
static void check(int condition, const char *expression, int line)
{
    if (!condition)
    {
        ++failures;
        fprintf(stderr, "%d: %s; SDL: %s\n", line, expression, SDL_GetError());
    }
}

/** @brief Calculates the condition once, regardless of the assembly configuration. */
#define CHECK(expression) check((expression) != 0, #expression, __LINE__)

/** @brief Borrowing the worker failover check; the UI holds resources until join. */
typedef struct worker_context
{
    tkui_sdl_app_edit *edit;
    tkui_theme theme;
} worker_context;

/**
 * @brief Checks for failure of resource API from a foreign stream before changing pending/model/font.
 * @param context Borrowed worker_context on the UI thread stack; not NULL.
 * @return 0 if THREAD from operations, otherwise 1; void commit/discard do not change anything.
 */
static int SDLCALL wrong_thread(void *context)
{
    worker_context *worker = (worker_context *)context;
    const tkui_core_rect bounds = { 0, 0, 100, 30 };
    int failed =
        tkui_sdl_app_edit_stage(worker->edit, &worker->theme, NULL, 1, 0) != TKUI_ERROR_THREAD;
    failed |= tkui_sdl_app_edit_prepare(worker->edit, &bounds, 0, 0, TKUI_TEXT_ALIGN_LEFT, 1) !=
              TKUI_ERROR_THREAD;
    failed |= tkui_sdl_app_edit_destroy(worker->edit) != TKUI_ERROR_THREAD;
    tkui_sdl_app_edit_commit(worker->edit);
    tkui_sdl_app_edit_discard(worker->edit);
    return failed;
}

/**
 * @brief Checks the complete release of the partial creation at each own OOM.
 * @param window Borrowed active window of SDL UI thread; not NULL.
 * @param native The corresponding borrowed SDK window; not NULL, input is not yet enabled.
 * @return Returns nothing; the successful set is deleted until the next check.
 */
static void test_creation(tkui_sdl_window *window, SDL_Window *native)
{
    tkui_theme theme;
    tkui_sdl_app_edit *edit = NULL;
    size_t baseline = tkui_test_live_allocations();
    int attempt, completed = 0;
    tkui_theme_light(&theme);
    for (attempt = 0; attempt < 128; ++attempt)
    {
        tkui_status status;
        tkui_test_fail_allocations_after(attempt);
        status = tkui_sdl_app_edit_create(
            NULL, window, "AAA", &theme, NULL, 1, 0, "collection-fixture.ttc", 1, &edit);
        tkui_test_reset_allocations();
        CHECK(!SDL_TextInputActive(native));
        if (status == TKUI_OK)
        {
            completed = 1;
            CHECK(edit && edit->model && edit->font && edit->control);
            CHECK(tkui_sdl_app_edit_destroy(edit) == TKUI_OK);
            break;
        }
        CHECK(status == TKUI_ERROR_MEMORY && !edit);
        CHECK(tkui_test_live_allocations() == baseline);
    }
    CHECK(completed && tkui_test_live_allocations() == baseline);
    CHECK(tkui_sdl_app_edit_create(
              NULL, window, "two\nlines", &theme, NULL, 1, 0, "collection-fixture.ttc", 1, &edit) !=
              TKUI_OK &&
          !edit);
    CHECK(tkui_sdl_app_edit_create(
              NULL, window, NULL, &theme, NULL, 1, 0, "collection-fixture.ttc", 1, &edit) ==
              TKUI_ERROR_ARGUMENT &&
          !edit);
    CHECK(tkui_sdl_app_edit_create(
              NULL, window, "A", &theme, NULL, 1, 0, "collection-fixture.ttc", 2, &edit) ==
              TKUI_ERROR_FORMAT &&
          !edit);
    CHECK(tkui_test_live_allocations() == baseline);
}

/**
 * @brief Checks UTF-8 path/TTC copying, DPI staging, undo/selection and foreign stream.
 * @param window Borrowed active SDL UI thread window; not NULL.
 * @return Returns nothing; controller/view is deleted to its own model/font/path.
 */
static void test_staging(tkui_sdl_window *window)
{
    tkui_theme theme;
    tkui_style style = { 0 };
    tkui_sdl_app_edit *edit = NULL;
    tkui_edit_model *model;
    tkui_text_font *original, *pending;
    tkui_text_layout *layout = NULL;
    tkui_text_metrics metrics;
    const tkui_core_rect bounds = { 10, 8, 150, 43 };
    char path[] = "collection-fixture.ttc";
    worker_context worker;
    SDL_Thread *thread;
    size_t anchor, caret, baseline;
    int attempt, completed = 0, result = 1;
    tkui_theme_light(&theme);
    CHECK(tkui_sdl_app_edit_create(NULL, window, "AA", &theme, NULL, 1, 0, path, 1, &edit) ==
          TKUI_OK);
    if (!edit)
    {
        return;
    }
    model = edit->model;
    original = edit->font;
    path[0] = 'X';
    CHECK(!strcmp(edit->path, "collection-fixture.ttc") && edit->face == 1);
    CHECK(tkui_edit_model_select(model, 2, 2) == TKUI_OK);
    CHECK(tkui_edit_model_insert(model, "A") == TKUI_OK);
    CHECK(tkui_edit_model_select(model, 3, 0) == TKUI_OK);
    CHECK(tkui_sdl_app_edit_prepare(edit, &bounds, 4, 100, TKUI_TEXT_ALIGN_LEFT, 1) == TKUI_OK);
    style.override_mask = TKUI_STYLE_FONT_SIZE;
    style.font_size = 21;
    baseline = tkui_test_live_allocations();
    for (attempt = 0; attempt < 128; ++attempt)
    {
        tkui_status status;
        tkui_test_fail_allocations_after(attempt);
        status = tkui_sdl_app_edit_stage(edit, &theme, &style, 1.5f, 0);
        tkui_test_reset_allocations();
        if (status == TKUI_OK)
        {
            completed = 1;
            break;
        }
        CHECK(status == TKUI_ERROR_MEMORY && !edit->pending_font);
        CHECK(edit->model == model && edit->font == original);
        CHECK(tkui_test_live_allocations() == baseline);
    }
    CHECK(completed);
    pending = edit->pending_font;
    CHECK(pending && pending != original);
    CHECK(tkui_text_layout_create(pending, "AAA", TKUI_TEXT_AUTO, &layout) == TKUI_TEXT_OK);
    if (layout)
    {
        CHECK(tkui_text_layout_metrics(layout, &metrics) == TKUI_TEXT_OK && metrics.advance == 144);
    }
    tkui_text_layout_destroy(layout);
    CHECK(tkui_sdl_app_edit_prepare(edit, &bounds, 8, 100, TKUI_TEXT_ALIGN_RIGHT, 2) == TKUI_OK);
    worker.edit = edit;
    worker.theme = theme;
    thread = SDL_CreateThread(wrong_thread, "edit-resource-worker", &worker);
    CHECK(thread);
    if (thread)
    {
        SDL_WaitThread(thread, &result);
        CHECK(!result);
    }
    CHECK(edit->pending_font == pending && edit->font == original && edit->model == model);
    tkui_sdl_app_edit_discard(edit);
    CHECK(!edit->pending_font && edit->font == original);
    CHECK(tkui_test_live_allocations() == baseline);
    CHECK(tkui_sdl_app_edit_stage(edit, &theme, &style, 1.5f, 0) == TKUI_OK);
    pending = edit->pending_font;
    tkui_test_fail_allocations_after(0);
    tkui_sdl_app_edit_commit(edit);
    tkui_test_reset_allocations();
    CHECK(edit->font == pending && !edit->pending_font && edit->model == model);
    CHECK(tkui_edit_model_selection(model, &anchor, &caret) == TKUI_OK && anchor == 3 && !caret);
    CHECK(tkui_edit_model_undo(model) == TKUI_OK && !strcmp(tkui_edit_model_text(model), "AA"));
    CHECK(tkui_sdl_app_edit_prepare(edit, &bounds, 4, 100, TKUI_TEXT_ALIGN_LEFT, 1) == TKUI_OK);
    CHECK(tkui_sdl_app_edit_stage(edit, &theme, NULL, 1, 0) == TKUI_OK);
    CHECK(tkui_sdl_app_edit_destroy(edit) == TKUI_OK);
}

/**
 * @brief Checks the numeric model on the active SDL editor with the view and font update.
 * @param window Borrowing window of SDL UI thread, not NULL; lives until the editor is removed.
 * @return Does not return anything; releases resources before returning, does not create a public NumberBox.
 */
static void test_number_binding(tkui_sdl_window *window)
{
    tkui_theme theme;
    tkui_sdl_app_edit *edit = NULL;
    tkui_number_state number;
    tkui_text_metrics metrics;
    const tkui_core_rect bounds = { 5, 7, 155, 33 };
    int changed = -1;
    size_t baseline = tkui_test_live_allocations();
    tkui_theme_light(&theme);
    tkui_core_number_init(&number);
    number.value = 8;
    number.accepts_expression = number.edit_dirty = 1;
    CHECK(tkui_sdl_app_edit_create(
              NULL, window, "1+2", &theme, NULL, 1, 0, "collection-fixture.ttc", 1, &edit) ==
          TKUI_OK);
    if (!edit)
    {
        return;
    }
    CHECK(tkui_sdl_app_edit_prepare(edit, &bounds, 8, 100, TKUI_TEXT_ALIGN_RIGHT, 1) == TKUI_OK);
    tkui_test_fail_allocations_after(0);
    CHECK(tkui_core_number_edit_commit(&number, edit->model, &changed) == TKUI_ERROR_MEMORY);
    tkui_test_reset_allocations();
    CHECK(number.value == 8 && number.edit_dirty && changed == -1);
    CHECK(!strcmp(tkui_edit_model_text(edit->model), "1+2"));
    CHECK(tkui_core_number_edit_commit(&number, edit->model, &changed) == TKUI_OK);
    CHECK(number.value == 3 && changed == 1 && !number.edit_dirty);
    CHECK(tkui_sdl_edit_control_refresh(edit->control) == TKUI_OK);
    CHECK(tkui_sdl_app_edit_measure(edit, &metrics) == TKUI_OK);
    CHECK(tkui_core_number_edit_range(&number, edit->model, 0, 2) == TKUI_OK);
    CHECK(number.value == 2 && !strcmp(tkui_edit_model_text(edit->model), "2"));
    CHECK(tkui_sdl_edit_control_refresh(edit->control) == TKUI_OK);
    CHECK(tkui_sdl_app_edit_stage(edit, &theme, NULL, 1.5f, 0) == TKUI_OK);
    CHECK(tkui_sdl_app_edit_prepare(edit, &bounds, 8, 100, TKUI_TEXT_ALIGN_RIGHT, 1) == TKUI_OK);
    tkui_sdl_app_edit_commit(edit);
    CHECK(tkui_sdl_app_edit_prepare(edit, &bounds, 8, 100, TKUI_TEXT_ALIGN_RIGHT, 1) == TKUI_OK);
    CHECK(number.value == 2 && !strcmp(tkui_edit_model_text(edit->model), "2"));
    CHECK(tkui_sdl_app_edit_destroy(edit) == TKUI_OK);
    CHECK(tkui_test_live_allocations() == baseline);
}

/**
 * @brief Tests the possessor set of the future public EditLine on the actual SDL window.
 * @return 0 on success, otherwise 1; all resources are deleted until window and shutdown.
 */
int main(void)
{
    tkui_sdl_window *window = NULL;
    SDL_Window **windows;
    int count;
    size_t baseline = tkui_test_live_allocations();
    SDL_SetMainReady();
    CHECK(tkui_sdl_initialize() == TKUI_SDL_OK);
    CHECK(tkui_sdl_window_create("Edit resource ownership", 160, 96, 0, &window) == TKUI_SDL_OK);
    windows = SDL_GetWindows(&count);
    CHECK(windows && count == 1);
    if (window && windows && count == 1)
    {
        test_creation(window, windows[0]);
        test_staging(window);
        test_number_binding(window);
    }
    SDL_free(windows);
    CHECK(tkui_sdl_app_edit_destroy(NULL) == TKUI_OK);
    CHECK(tkui_sdl_window_destroy(window) == TKUI_SDL_OK);
    CHECK(tkui_sdl_shutdown() == TKUI_SDL_OK);
    CHECK(tkui_test_live_allocations() == baseline);
    return failures ? 1 : 0;
}
