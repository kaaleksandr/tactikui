/** @file test_sdl_edit_font.c @brief SDL editor font transactions with IME/undo saving. */
#define SDL_MAIN_HANDLED
#include "../../src/platform/tkui_sdl_edit_control.h"
#include "../tkui_test_hooks.h"
#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>
#include <stdio.h>
#include <string.h>

/** @brief Checks remain active in Release. */
static int failures;

/**
 * @brief Logs a violation with an expression and a source string.
 * @param condition Nonzero on success.
 * @param expression The borrowed string of the expression; not NULL.
 * @param line The test line number.
 * @return No return value. Increments failures on error.
 */
static void check(int condition, const char *expression, int line)
{
    if (!condition)
    {
        ++failures;
        fprintf(stderr, "%d: %s; SDL: %s\n", line, expression, SDL_GetError());
    }
}

/** @brief Calculates the expression exactly once independent of NDEBUG. */
#define CHECK(expression) check((expression) != 0, #expression, __LINE__)

/** @brief Borrowing worker checks; the UI thread holds objects until join. */
typedef struct worker_context
{
    tkui_sdl_edit_control *control;
    tkui_text_font *font;
} worker_context;

/**
 * @brief Checks for failure of font transactions from a foreign thread before changing the current pending.
 * @param context Borrowed worker_context on the UI thread stack; not NULL.
 * @return 0 for THREAD from both status operations, otherwise 1; void operations do not change anything.
 */
static int SDLCALL wrong_thread(void *context)
{
    worker_context *worker = (worker_context *)context;
    tkui_core_rect bounds = { 0, 0, 100, 30 };
    int failed =
        tkui_sdl_edit_control_stage_font(worker->control, worker->font) != TKUI_ERROR_THREAD;
    failed |= tkui_sdl_edit_control_prepare_staged(
                  worker->control, &bounds, 0, 0, TKUI_TEXT_ALIGN_LEFT, 1) != TKUI_ERROR_THREAD;
    tkui_sdl_edit_control_commit_font(worker->control);
    tkui_sdl_edit_control_discard_font(worker->control);
    return failed;
}

/**
 * @brief Draws the current snapshot into an independent framebuffer without the background window surface.
 * @param control Borrowed prepared controller; not NULL.
 * @param pixels The variable output is 160*96 uint32_t; not NULL.
 * @return Returns nothing; the entire framebuffer is first filled by one sentinel.
 */
static void draw_snapshot(tkui_sdl_edit_control *control, uint32_t *pixels)
{
    tkui_raster_surface surface;
    const tkui_sdl_edit_colors colors = { { 0xffffff, 0x334455, 0xffeecc, 0xffffff }, 0x8899aa };
    memset(pixels, 0x12, 160 * 96 * sizeof(*pixels));
    surface.pixels = pixels;
    surface.width = 160;
    surface.height = 96;
    surface.stride_pixels = 160;
    surface.clip.left = 0;
    surface.clip.top = 0;
    surface.clip.right = 160;
    surface.clip.bottom = 96;
    surface.alpha = 0xff000000u;
    CHECK(tkui_sdl_edit_control_draw(control, &surface, &colors, 1) == TKUI_OK);
}

/**
 * @brief Checks OOM/discard/commit at normal, password, IME and placeholder states.
 * @param window Borrowed active SDL UI thread window; not NULL.
 * @param native The corresponding borrowed SDK window; not NULL.
 * @param original The source font borrowed before return; not NULL.
 * @param replacement Borrowed new font before return; not NULL.
 * @param mode 0 — text, 1 — password, 2 — IME, 3 — empty value with placeholder.
 * @return Returns nothing; controller/model are released, both fonts are preserved.
 */
static void test_mode(tkui_sdl_window *window,
                      SDL_Window *native,
                      tkui_text_font *original,
                      tkui_text_font *replacement,
                      int mode)
{
    tkui_edit_model *model = NULL;
    tkui_sdl_edit_control *control = NULL;
    const tkui_core_rect bounds = { 4, 4, 150, 38 }, moved = { 8, 8, 146, 45 };
    uint32_t before[160 * 96], after[160 * 96];
    tkui_sdl_event composition = { 0 };
    SDL_Rect old_area, new_area;
    SDL_Thread *thread;
    worker_context worker;
    size_t baseline, anchor, caret;
    int attempt, completed = 0, cursor, next_cursor, start, length, result = 1;
    unsigned actions;
    CHECK(tkui_edit_model_create(128, &model) == TKUI_OK);
    CHECK(tkui_edit_model_set(model, "A") == TKUI_OK);
    CHECK(tkui_edit_model_select(model, 1, 1) == TKUI_OK);
    CHECK(tkui_edit_model_insert(model, "A") == TKUI_OK);
    CHECK(tkui_edit_model_select(model, 1, 2) == TKUI_OK);
    if (mode == 1)
    {
        tkui_edit_model_password(model, 1);
    }
    if (mode == 3)
    {
        CHECK(tkui_edit_model_set(model, "") == TKUI_OK);
    }
    CHECK(tkui_sdl_edit_control_create(window, model, original, &control) == TKUI_OK);
    if (!control)
    {
        tkui_edit_model_destroy(model);
        return;
    }
    CHECK(tkui_sdl_edit_control_set_placeholder(control, "AAAA") == TKUI_OK);
    CHECK(tkui_sdl_edit_control_focus(control, 1) == TKUI_OK);
    CHECK(tkui_sdl_edit_control_prepare(control, &bounds, 4, 100, TKUI_TEXT_ALIGN_LEFT, 1) ==
          TKUI_OK);
    if (mode == 2)
    {
        composition.window = window;
        composition.type = TKUI_SDL_EVENT_COMPOSITION;
        composition.text = "A";
        composition.text_start = 0;
        composition.text_length = 1;
        CHECK(tkui_sdl_edit_control_handle(control, &composition, &actions) == TKUI_OK);
    }
    draw_snapshot(control, before);
    CHECK(SDL_GetTextInputArea(native, &old_area, &cursor));
    baseline = tkui_test_live_allocations();
    for (attempt = 0; attempt < 32; ++attempt)
    {
        tkui_status status;
        tkui_test_fail_allocations_after(attempt);
        status = tkui_sdl_edit_control_stage_font(control, replacement);
        tkui_test_reset_allocations();
        if (status == TKUI_OK)
        {
            completed = 1;
            break;
        }
        CHECK(status == TKUI_ERROR_MEMORY);
        CHECK(tkui_test_live_allocations() == baseline);
        draw_snapshot(control, after);
        CHECK(!memcmp(before, after, sizeof(before)));
    }
    CHECK(completed);
    CHECK(tkui_sdl_edit_control_prepare_staged(control, &moved, 8, 100, TKUI_TEXT_ALIGN_RIGHT, 2) ==
          TKUI_OK);
    CHECK(SDL_GetTextInputArea(native, &new_area, &next_cursor));
    CHECK(!memcmp(&old_area, &new_area, sizeof(old_area)) && cursor == next_cursor);
    CHECK(tkui_sdl_edit_control_set_font(control, replacement) == TKUI_ERROR_ARGUMENT);
    worker.control = control;
    worker.font = replacement;
    thread = SDL_CreateThread(wrong_thread, "edit-font-worker", &worker);
    CHECK(thread);
    if (thread)
    {
        SDL_WaitThread(thread, &result);
        CHECK(!result);
    }
    draw_snapshot(control, after);
    CHECK(!memcmp(before, after, sizeof(before)));
    tkui_sdl_edit_control_discard_font(control);
    CHECK(tkui_test_live_allocations() == baseline);
    CHECK(tkui_sdl_edit_control_stage_font(control, replacement) == TKUI_OK);
    CHECK(tkui_sdl_edit_control_prepare_staged(control, &moved, 8, 100, TKUI_TEXT_ALIGN_RIGHT, 2) ==
          TKUI_OK);
    tkui_test_fail_allocations_after(0);
    tkui_sdl_edit_control_commit_font(control);
    draw_snapshot(control, after);
    tkui_test_reset_allocations();
    CHECK(memcmp(before, after, sizeof(before)) != 0);
    CHECK(SDL_TextInputActive(native));
    CHECK(SDL_GetTextInputArea(native, &new_area, &next_cursor));
    CHECK(memcmp(&old_area, &new_area, sizeof(old_area)) != 0 || cursor != next_cursor);
    CHECK(!strcmp(tkui_edit_model_text(model), mode == 3 ? "" : "AA"));
    CHECK(tkui_edit_model_selection(model, &anchor, &caret) == TKUI_OK);
    CHECK(anchor == (mode == 3 ? 0u : 1u) && caret == (mode == 3 ? 0u : 2u));
    if (mode == 2)
    {
        const char *preedit =
            tkui_sdl_edit_preedit(tkui_sdl_edit_control_editor(control), &start, &length);
        CHECK(!strcmp(preedit, "A") && start == 0 && length == 1);
    }
    CHECK(tkui_sdl_edit_control_refresh(control) == TKUI_OK);
    if (mode != 3)
    {
        CHECK(tkui_edit_model_undo(model) == TKUI_OK && !strcmp(tkui_edit_model_text(model), "A"));
    }
    /* Destructor also releases the pending view before removing the model/font. */
    CHECK(tkui_sdl_edit_control_prepare(control, &bounds, 4, 100, TKUI_TEXT_ALIGN_LEFT, 1) ==
          TKUI_OK);
    CHECK(tkui_sdl_edit_control_stage_font(control, original) == TKUI_OK);
    CHECK(tkui_sdl_edit_control_destroy(control) == TKUI_OK);
    tkui_edit_model_destroy(model);
}

/**
 * @brief Checks font transactions on the current SDL window without changing the system font.
 * @return 0 on success, otherwise 1; all windows, controllers, models and fonts are released.
 */
int main(void)
{
    tkui_sdl_window *window = NULL;
    tkui_text_font *original = NULL, *replacement = NULL;
    SDL_Window **windows;
    int count, mode;
    size_t baseline = tkui_test_live_allocations();
    SDL_SetMainReady();
    CHECK(tkui_sdl_initialize() == TKUI_SDL_OK);
    CHECK(tkui_sdl_window_create("Edit font transaction", 160, 96, 0, &window) == TKUI_SDL_OK);
    CHECK(tkui_text_font_open("bitmap-fixture.bdf", 13, &original) == TKUI_TEXT_OK);
    CHECK(tkui_text_font_open_face("collection-fixture.ttc", 1, 23, &replacement) == TKUI_TEXT_OK);
    windows = SDL_GetWindows(&count);
    CHECK(windows && count == 1);
    if (window && original && replacement && windows && count == 1)
    {
        for (mode = 0; mode < 4; ++mode)
        {
            test_mode(window, windows[0], original, replacement, mode);
        }
    }
    SDL_free(windows);
    tkui_text_font_destroy(original);
    tkui_text_font_destroy(replacement);
    CHECK(tkui_sdl_window_destroy(window) == TKUI_SDL_OK);
    CHECK(tkui_sdl_shutdown() == TKUI_SDL_OK);
    CHECK(tkui_test_live_allocations() == baseline);
    return failures ? 1 : 0;
}
