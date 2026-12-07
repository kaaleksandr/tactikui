/** @file test_sdl_app_menu_panel.c @brief Real popup surfaces, images, OOM and chain of ownership. */
#define SDL_MAIN_HANDLED
#include "../../src/platform/tkui_sdl_app_menu_panel_internal.h"
#include "../tkui_test_hooks.h"
#include <tactik/core/tkui_theme.h>
#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int failures;

/**
 * @brief Considers the error independently of NDEBUG.
 * @param condition Nonzero on success.
 * @param expression Borrowed expression; not NULL.
 * @param line The script line number.
 * @return Returns nothing; writes a diagnostic with SDL error on failure.
 */
static void check(int condition, const char *expression, int line)
{
    if (!condition)
    {
        ++failures;
        fprintf(stderr, "%d: %s; SDL: %s\n", line, expression, SDL_GetError());
    }
}

/** @brief Calculates the expression once with the check line number. */
#define CHECK(expression) check((expression) != 0, #expression, __LINE__)

/**
 * @brief Finds the only SDK window with the given parent without unfolding the internal wrapper.
 * @param parent Borrowed SDK parent or NULL for a standalone window.
 * @return Borrowed window or NULL if absent/ambiguous; SDL array freed.
 */
static SDL_Window *find_native(SDL_Window *parent)
{
    int count = 0, index, found = 0;
    SDL_Window **windows = SDL_GetWindows(&count), *result = NULL;
    for (index = 0; windows && index < count; ++index)
    {
        if (SDL_GetWindowParent(windows[index]) == parent)
        {
            ++found;
            result = windows[index];
        }
    }
    SDL_free(windows);
    return found == 1 ? result : NULL;
}

/**
 * @brief Adds custom wide strings to the check command.
 * @param model A modifiable Menu model; not NULL.
 * @param parent SUBMENU ID or -1 for root.
 * @param kind Permitted item type.
 * @return New ID or -1 on failure; uncommitted copy is released.
 */
static int append(tkui_menu_model *model, int parent, tkui_menu_item_kind kind)
{
    tkui_menu_item source = tkui_menu_item_default(), copy;
    int id = -1;
    source.kind = kind;
    source.text = L"A A\u0301gy";
    source.icon_text = L"A";
    source.shortcut_text = L"Ctrl+K";
    source.checked = kind == TKUI_MENU_CHECK || kind == TKUI_MENU_RADIO;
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
 * @brief Compares the real SDL surface with the CPU-independent frame as a whole.
 * @param panel Borrowed displayed panel; not NULL, paint/view are prepared.
 * @param native Borrowed corresponding SDK window; not NULL.
 * @return Returns nothing; the temporary CRT framebuffer is released before returning.
 */
static void check_surface(tkui_sdl_menu_panel *panel, SDL_Window *native)
{
    tkui_raster_surface reference;
    SDL_Surface *actual;
    uint32_t *pixels;
    size_t count = (size_t)panel->size.pixel_width * panel->size.pixel_height;
    int x, y, matches = 1, ink = 0;
    Uint8 red, green, blue, alpha;
    CHECK(SDL_SyncWindow(native));
    CHECK(tkui_sdl_menu_panel_render(panel, panel->paint.now) == TKUI_OK);
    actual = SDL_GetWindowSurface(native);
    CHECK(actual && actual->w == panel->size.pixel_width && actual->h == panel->size.pixel_height);
    pixels = (uint32_t *)malloc(count * sizeof(*pixels));
    CHECK(pixels);
    if (!actual || !pixels)
    {
        free(pixels);
        return;
    }
    memset(pixels, 0, count * sizeof(*pixels));
    reference.pixels = pixels;
    reference.width = panel->size.pixel_width;
    reference.height = panel->size.pixel_height;
    reference.stride_pixels = reference.width;
    reference.alpha = 0xff000000u;
    reference.clip.left = reference.clip.top = 0;
    reference.clip.right = reference.width;
    reference.clip.bottom = reference.height;
    CHECK(tkui_sdl_menu_view_draw(panel->view, &panel->paint, &reference) == TKUI_OK);
    for (y = 0; y < reference.height && matches; ++y)
    {
        for (x = 0; x < reference.width; ++x)
        {
            uint32_t expected = pixels[(size_t)y * reference.width + x];
            if (!SDL_ReadSurfacePixel(actual, x, y, &red, &green, &blue, &alpha) ||
                red != ((expected >> 16) & 255) || green != ((expected >> 8) & 255) ||
                blue != (expected & 255) || alpha != 255)
            {
                matches = 0;
                break;
            }
            if ((expected & 0xffffff) != panel->theme.surface)
            {
                ++ink;
            }
        }
    }
    CHECK(matches && ink > 20);
    free(pixels);
}

/**
 * @brief Checks real frames of light/dark presets, states, HC and dirty redraw.
 * @param panel Borrowed displayed root panel with string ID 0; not NULL.
 * @param native Borrowed corresponding SDK window; not NULL.
 * @return Returns nothing; restores the original layout and state after verification.
 */
static void test_states(tkui_sdl_menu_panel *panel, SDL_Window *native)
{
    tkui_theme original = panel->theme;
    int preset, mode, state;
    tkui_core_rect dirty = {
        panel->size.pixel_width / 2, 0, panel->size.pixel_width, panel->size.pixel_height
    };
    for (preset = TKUI_THEME_GOLD; preset < TKUI_THEME_PRESET_COUNT; ++preset)
    {
        for (mode = TKUI_THEME_MODE_LIGHT; mode <= TKUI_THEME_MODE_DARK; ++mode)
        {
            CHECK(tkui_theme_resolve_preset(
                      &panel->theme, (tkui_theme_preset)preset, (tkui_theme_mode)mode, 0) ==
                  TKUI_OK);
            for (state = 0; state < 4; ++state)
            {
                panel->paint.enabled = state != 3;
                panel->paint.selected = state == 1 ? 0 : -1;
                tkui_motion_retarget(
                    &panel->view->rows[0].hover_motion, state == 2 ? 255 : 0, 0, 0);
                tkui_motion_retarget(
                    &panel->view->rows[0].press_motion, state == 2 ? 255 : 0, 0, 0);
                CHECK(tkui_sdl_canvas_invalidate(panel->canvas, NULL) == TKUI_SDL_OK);
                check_surface(panel, native);
            }
        }
    }
    panel->theme = original;
    panel->style.override_mask = TKUI_STYLE_BACKGROUND | TKUI_STYLE_BORDER | TKUI_STYLE_TEXT;
    panel->style.background = 0x102030;
    panel->style.border = 0x987654;
    panel->style.text = 0xfedcba;
    panel->paint.enabled = 1;
    panel->paint.selected = 0;
    CHECK(tkui_sdl_canvas_invalidate(panel->canvas, NULL) == TKUI_SDL_OK);
    check_surface(panel, native);
    panel->paint.high_contrast = 1;
    panel->theme.surface = panel->theme.accent_text = 0;
    panel->theme.text = panel->theme.accent = panel->theme.border = 0xffffff;
    CHECK(tkui_sdl_canvas_invalidate(panel->canvas, NULL) == TKUI_SDL_OK);
    check_surface(panel, native);
    /* Redrawing half of the panel must preserve the entire previously displayed frame. */
    CHECK(tkui_sdl_canvas_invalidate(panel->canvas, &dirty) == TKUI_SDL_OK);
    check_surface(panel, native);
    panel->paint.high_contrast = 0;
    panel->paint.selected = -1;
    panel->style.override_mask = 0;
    panel->theme = original;
    tkui_motion_retarget(&panel->view->rows[0].hover_motion, 0, 0, 0);
    tkui_motion_retarget(&panel->view->rows[0].press_motion, 0, 0, 0);
    tkui_motion_retarget(&panel->view->rows[0].hover_motion, 255, TKUI_HOVER_DURATION_MS, 0);
    tkui_motion_retarget(&panel->view->rows[0].press_motion, 255, TKUI_PRESS_DURATION_MS, 0);
    panel->paint.now = 45;
    CHECK(tkui_sdl_canvas_invalidate(panel->canvas, NULL) == TKUI_SDL_OK);
    check_surface(panel, native);
    tkui_motion_retarget(&panel->view->rows[0].hover_motion, 0, 0, 45);
    tkui_motion_retarget(&panel->view->rows[0].press_motion, 0, 0, 45);
    CHECK(tkui_sdl_canvas_invalidate(panel->canvas, NULL) == TKUI_SDL_OK);
    CHECK(tkui_sdl_menu_panel_render(panel, 0) == TKUI_OK);
}

/**
 * @brief Checks the SDK for prohibiting operations on the live panel from the workflow.
 * @param context Borrowed tkui_sdl_menu_panel before returning worker; not NULL.
 * @return 0 if THREAD is correct, otherwise 1; ownership remains with the UI thread.
 */
static int SDLCALL worker(void *context)
{
    tkui_sdl_menu_panel *panel = (tkui_sdl_menu_panel *)context;
    return tkui_sdl_menu_panel_render(panel, 0) == TKUI_ERROR_THREAD &&
                   tkui_sdl_menu_panel_destroy(panel) == TKUI_ERROR_THREAD
               ? 0
               : 1;
}

/**
 * @brief Checks the scale snapshot replacement on display and every memory failure before publishing.
 * @param panel A live custom mapped panel without child levels; not NULL.
 * @param model Borrowed invariant source model until returned; not NULL.
 * @param path The borrowed strict UTF-8 path of the test font; not NULL.
 * @return Returns nothing; failure leaves the previous view, successful display agrees DPI.
 */
static void test_present(tkui_sdl_menu_panel *panel, const tkui_menu_model *model, const char *path)
{
    int attempt, succeeded = 0;
    float scale = panel->paint.scale;
    size_t live = tkui_test_live_allocations();
    tkui_sdl_menu_view *previous = panel->view;
    for (attempt = 0; attempt < 256 && !succeeded; ++attempt)
    {
        tkui_status status;
        /* Model the scale, selected by the compositor after preparing the hidden window. */
        panel->paint.scale = scale + 1.0f;
        tkui_test_fail_allocations_after(attempt);
        status = tkui_sdl_menu_panel_present(panel, model, path, 0);
        tkui_test_reset_allocations();
        if (status == TKUI_OK)
        {
            succeeded = 1;
            CHECK(panel->view != previous && panel->paint.scale == scale);
        }
        else
        {
            CHECK(status == TKUI_ERROR_MEMORY);
            CHECK(panel->view == previous && tkui_test_live_allocations() == live);
            panel->paint.scale = scale;
            CHECK(tkui_sdl_menu_panel_render(panel, 0) == TKUI_OK);
        }
    }
    CHECK(succeeded);
}

/**
 * @brief Checks the hidden preparation, real rendering, OOM and release of two levels.
 * @param root Borrowed mapped SDL root window; not NULL.
 * @param root_native Borrowed corresponding SDK window; not NULL.
 * @param path Borrowed UTF-8 path of the validation font; not NULL.
 * @return Returns nothing; model, panels and worker are released, root is preserved.
 */
static void test_panels(tkui_sdl_window *root, SDL_Window *root_native, const char *path)
{
    tkui_menu_model model;
    tkui_sdl_menu_panel *panel = NULL, *candidate = NULL;
    tkui_theme theme;
    tkui_status status;
    SDL_Window *native;
    SDL_Thread *thread;
    size_t live, attempt;
    int code = -1, succeeded = 0;
    const char *driver = SDL_GetCurrentVideoDriver();
    tkui_core_menu_model_init(&model);
    CHECK(append(&model, -1, TKUI_MENU_COMMAND) == 0);
    CHECK(append(&model, -1, TKUI_MENU_SEPARATOR) == 1);
    CHECK(append(&model, -1, TKUI_MENU_CHECK) == 2);
    CHECK(append(&model, -1, TKUI_MENU_SUBMENU) == 3);
    CHECK(append(&model, 3, TKUI_MENU_RADIO) == 4);
    CHECK(tkui_theme_resolve_preset(&theme, TKUI_THEME_BLUE, TKUI_THEME_MODE_DARK, 0) == TKUI_OK);
    live = tkui_test_live_allocations();
    status = tkui_sdl_menu_panel_create(&model, -1, root, 12, 15, &theme, NULL, 0, path, 0, &panel);
    if (!strcmp(driver, "dummy") || !strcmp(driver, "offscreen"))
    {
        CHECK(status == TKUI_ERROR_PLATFORM && !panel && tkui_test_live_allocations() == live);
        tkui_core_menu_model_dispose(&model);
        return;
    }
    CHECK(status == TKUI_OK && panel);
    if (!panel)
    {
        tkui_core_menu_model_dispose(&model);
        return;
    }
    native = find_native(root_native);
    CHECK(native && (SDL_GetWindowFlags(native) & SDL_WINDOW_HIDDEN));
    CHECK(tkui_sdl_menu_panel_present(panel, &model, path, 0) == TKUI_OK);
    test_present(panel, &model, path);
    check_surface(panel, native);
    test_states(panel, native);
    live = tkui_test_live_allocations();
    for (attempt = 0; attempt < 256; ++attempt)
    {
        tkui_test_fail_allocations_after(attempt);
        status = tkui_sdl_menu_panel_create(
            &model, -1, root, 25, 25, &theme, NULL, 0, path, 0, &candidate);
        tkui_test_reset_allocations();
        if (status == TKUI_OK)
        {
            succeeded = 1;
            CHECK(tkui_sdl_menu_panel_destroy(candidate) == TKUI_OK);
            break;
        }
        CHECK(status == TKUI_ERROR_MEMORY && !candidate && tkui_test_live_allocations() == live);
        CHECK(find_native(root_native) == native);
    }
    CHECK(succeeded && tkui_test_live_allocations() == live);
    CHECK(tkui_sdl_menu_panel_create(&model,
                                     3,
                                     panel->native,
                                     panel->size.width - 4,
                                     5,
                                     &theme,
                                     NULL,
                                     1,
                                     path,
                                     0,
                                     &panel->next) == TKUI_OK);
    CHECK(panel->next);
    tkui_core_menu_model_dispose(&model);
    if (panel->next)
    {
        SDL_Window *child_native = find_native(native);
        CHECK(child_native);
        CHECK(tkui_sdl_menu_panel_present(panel->next, &model, path, 0) == TKUI_OK);
        check_surface(panel->next, child_native);
        CHECK(tkui_sdl_window_destroy(panel->native) == TKUI_SDL_BUSY);
    }
    thread = SDL_CreateThread(worker, "popup-thread", panel);
    CHECK(thread);
    if (thread)
    {
        SDL_WaitThread(thread, &code);
        CHECK(code == 0);
    }
    /* A complete redraw of a finished immutable image does not allocate TUI memory even after removing the model. */
    tkui_test_fail_allocations_after(0);
    CHECK(tkui_sdl_canvas_invalidate(panel->canvas, NULL) == TKUI_SDL_OK);
    CHECK(tkui_sdl_menu_panel_render(panel, 0) == TKUI_OK);
    tkui_test_reset_allocations();
    check_surface(panel, native);
    CHECK(tkui_sdl_menu_panel_destroy(panel) == TKUI_OK);
    CHECK(!find_native(root_native));
}

/**
 * @brief Tests the owner panel on the actual SDL driver or the expected dummy failure.
 * @param argc The number of CRT arguments; 2 expected.
 * @param argv Borrowing arguments; argv[1] — UTF-8 font path TTC/COLR/bitmap.
 * @return 0 on success, otherwise 1; all windows, canvas and TUI allocations are released.
 */
int main(int argc, char **argv)
{
    tkui_sdl_window *root = NULL;
    tkui_sdl_canvas *canvas = NULL;
    size_t baseline = tkui_test_live_allocations();
    SDL_Window *native;
    if (argc != 2)
    {
        return 1;
    }
    SDL_SetMainReady();
    CHECK(tkui_sdl_initialize() == TKUI_SDL_OK);
    CHECK(tkui_sdl_window_create("Menu panel", 520, 400, TKUI_SDL_WINDOW_HIDDEN, &root) ==
          TKUI_SDL_OK);
    CHECK(tkui_sdl_canvas_create(root, &canvas) == TKUI_SDL_OK);
    CHECK(tkui_sdl_window_show(root, 1) == TKUI_SDL_OK);
    CHECK(tkui_sdl_canvas_render(canvas, 0x123456, NULL, NULL) == TKUI_SDL_OK);
    native = find_native(NULL);
    CHECK(native && SDL_SyncWindow(native));
    if (root && native)
    {
        test_panels(root, native, argv[1]);
    }
    CHECK(tkui_sdl_canvas_destroy(canvas) == TKUI_SDL_OK);
    CHECK(tkui_sdl_window_destroy(root) == TKUI_SDL_OK);
    CHECK(tkui_sdl_shutdown() == TKUI_SDL_OK);
    CHECK(tkui_test_live_allocations() == baseline);
    return failures ? 1 : 0;
}
