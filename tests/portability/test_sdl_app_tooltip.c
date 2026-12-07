/** @file test_sdl_app_tooltip.c @brief Readonly SDL tooltip: strings, deadline, OOM and real pixels. */
#define SDL_MAIN_HANDLED
#include "../../src/platform/tkui_sdl_app_tooltip_internal.h"
#include <tactik/core/tkui_theme.h>
#include <tactik/tkui_utf8.h>
#include "../tkui_test_hooks.h"
#include <SDL3/SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

static int failures;

/** @brief Borrowing scene objects belong to the app until destroy; test time is artificial. */
typedef struct scene
{
    tkui_app *app;
    tkui_window *window;
    tkui_widget *target;
    SDL_Window *native;
    uint64_t now;
} scene;

/**
 * @brief Record a failed check even when NDEBUG is defined.
 * @param condition Nonzero on success.
 * @param expression A static expression, not NULL.
 * @param line Source line number.
 * @return Returns nothing; prints diagnostics and increases failures.
 */
static void check(int condition, const char *expression, int line)
{
    if (!condition)
    {
        fprintf(stderr, "%d: %s; SDL: %s\n", line, expression, SDL_GetError());
        ++failures;
    }
}

#define CHECK(expression) check(!!(expression), #expression, __LINE__)

/**
 * @brief Provides a semantic snapshot of the same tooltip/router by way of the application's guards.
 * @param value Live UI thread scene, not NULL.
 * @param type The type of SDL bridge event.
 * @return Returns nothing; pointer move is pointed to the center of the normal readonly Label.
 */
static void event(scene *value, tkui_sdl_event_type type)
{
    tkui_sdl_event snapshot = { 0 };
    tkui_sdl_app_sdk_guard guard;
    snapshot.type = type;
    snapshot.window = value->window->native;
    snapshot.x = (float)(value->target->state.layout_bounds.left + 12) * value->window->size.width /
                 value->window->size.pixel_width;
    snapshot.y = (float)(value->target->state.layout_bounds.top + 12) * value->window->size.height /
                 value->window->size.pixel_height;
    snapshot.button = TKUI_SDL_BUTTON_LEFT;
    snapshot.key = 'A';
    tkui_sdl_app_dispatch_begin(value->app);
    guard = tkui_sdl_app_sdk_enter(value->app);
    CHECK(tkui_sdl_app_tooltip_event(value->app, &snapshot) == TKUI_OK);
    CHECK(tkui_sdl_input_handle(&value->window->input, &snapshot) == TKUI_SDL_OK);
    tkui_sdl_app_sdk_leave(value->app, guard);
    CHECK(tkui_sdl_app_dispatch_end(value->app, TKUI_OK) == TKUI_OK);
}

/**
 * @brief Performs one real tooltip frame with an artificial monotonous time.
 * @param value Live scene, not NULL.
 * @param now Monotone milliseconds, no less than the last frame.
 * @return Next deadline or UINT64_MAX if no waiting; error-free.
 */
static uint64_t tick(scene *value, uint64_t now)
{
    uint64_t deadline = UINT64_MAX;
    tkui_sdl_app_sdk_guard guard;
    tkui_status status;
    value->now = now;
    tkui_sdl_app_dispatch_begin(value->app);
    guard = tkui_sdl_app_sdk_enter(value->app);
    status = tkui_sdl_app_tooltip_frame(value->window, now, &deadline);
    tkui_sdl_app_sdk_leave(value->app, guard);
    CHECK(tkui_sdl_app_dispatch_end(value->app, status) == TKUI_OK);
    return deadline;
}

/**
 * @brief Enables hover and displays a tooltip after a system delay without sleep.
 * @param value A live mapped scene with a non-empty hint, not NULL.
 * @return Returns nothing; popup does not change the logic/SDK focus and widget IDs.
 */
static void show(scene *value)
{
    uint32_t delay = tkui_sdl_preferences_hover_delay();
    uint64_t start = value->now + 1000;
    uint64_t id = value->app->state.last_widget_id;
    tkui_widget_id focused = value->window->input.focused;
    SDL_Window *keyboard = SDL_GetKeyboardFocus();
    void *handle = NULL;
    CHECK(tkui_sdl_app_tooltip_cancel_branch(value->window) == TKUI_OK);
    event(value, TKUI_SDL_EVENT_POINTER_MOVE);
    if (delay)
    {
        CHECK(tick(value, start) == start + delay);
        CHECK(!value->window->tooltip_popup);
    }
    tick(value, start + delay);
    CHECK(value->window->tooltip_popup);
    if (!value->window->tooltip_popup)
    {
        return;
    }
    CHECK(tkui_sdl_window_native_handle(value->window->tooltip_popup->native, &handle) ==
          TKUI_SDL_OK);
    CHECK(handle && (SDL_GetWindowFlags((SDL_Window *)handle) & SDL_WINDOW_TOOLTIP));
    CHECK(SDL_GetWindowParent((SDL_Window *)handle) == value->native);
    CHECK(SDL_GetKeyboardFocus() == keyboard && SDL_GetKeyboardFocus() != (SDL_Window *)handle);
    CHECK(!value->window->input.captured && value->window->input.focused == focused);
    CHECK(value->app->state.last_widget_id == id);
    CHECK(tick(value, start + delay + 1) == UINT64_MAX);
}

/**
 * @brief Checks UTF-8/classic roundtrip, nullable clear, small buffers and atomic setter.
 * @param value Live scene, not NULL.
 * @return Returns nothing; leaves a multi-line hint with Unicode.
 */
static void strings(scene *value)
{
    const wchar_t wide[] = L"Agjp \u0416\U0001F680\nВторая строка";
    const wchar_t invalid[] = { (wchar_t)0xd800, 0 };
    char text[128] = "unchanged";
    wchar_t buffer[128] = L"unchanged";
    size_t required;
    tkui_rect before = tkui_get_bounds(value->target), after;
    CHECK(tkui_get_tooltip_utf8(value->target, NULL, 0) == 1);
    CHECK(tkui_set_tooltip(value->target, wide) == TKUI_OK);
    CHECK(tkui_get_tooltip(value->target, buffer, 1) > 1);
    CHECK(!wcscmp(buffer, L"unchanged"));
    CHECK(tkui_get_tooltip(value->target, buffer, 128) > 1 && !wcscmp(buffer, wide));
    required = tkui_get_tooltip_utf8(value->target, NULL, 0);
    CHECK(tkui_get_tooltip_utf8(value->target, text, 2) == required && !strcmp(text, "unchanged"));
    CHECK(tkui_get_tooltip_utf8(value->target, text, sizeof(text)) == required);
    tkui_test_fail_allocations_after(0);
    CHECK(tkui_set_tooltip_utf8(value->target, text) == TKUI_OK);
    CHECK(tkui_set_tooltip_utf8(value->target, "replacement") == TKUI_ERROR_MEMORY);
    CHECK(tkui_get_tooltip(value->target, buffer, 128) > 1 && !wcscmp(buffer, wide));
    tkui_test_reset_allocations();
    CHECK(tkui_set_tooltip_utf8(value->target, "\xc0\xaf") == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_set_tooltip(value->target, invalid) == TKUI_ERROR_ARGUMENT);
    after = tkui_get_bounds(value->target);
    CHECK(!memcmp(&before, &after, sizeof(before)));
}

/**
 * @brief Copy the actual SDK framebuffer hints into a single ARGB format.
 * @param value A live scene with a visible hint, not NULL.
 * @param bytes A mandatory output of the array size in bytes.
 * @return A custom array for free or NULL on error; SDK surface does not transfer ownership.
 */
static uint32_t *pixels(scene *value, size_t *bytes)
{
    void *handle = NULL;
    SDL_Surface *surface;
    uint32_t *result;
    CHECK(tkui_sdl_window_native_handle(value->window->tooltip_popup->native, &handle) ==
          TKUI_SDL_OK);
    surface = SDL_GetWindowSurface((SDL_Window *)handle);
    CHECK(surface);
    if (!surface)
    {
        return NULL;
    }
    *bytes = (size_t)surface->w * surface->h * 4;
    result = (uint32_t *)malloc(*bytes);
    CHECK(result);
    if (!result || !SDL_LockSurface(surface))
    {
        free(result);
        return NULL;
    }
    CHECK(SDL_ConvertPixels(surface->w,
                            surface->h,
                            surface->format,
                            surface->pixels,
                            surface->pitch,
                            SDL_PIXELFORMAT_ARGB8888,
                            result,
                            surface->w * 4));
    SDL_UnlockSurface(surface);
    return result;
}

/**
 * @brief Checks presets, dirty frame, scale popup change and absence of idle timer.
 * @param value A live mapped scene, not NULL.
 * @return Returns nothing; all temporary images are released.
 */
static void rendering(scene *value)
{
    int preset, mode;
    for (preset = TKUI_THEME_GOLD; preset < TKUI_THEME_PRESET_COUNT; ++preset)
    {
        for (mode = TKUI_THEME_MODE_LIGHT; mode <= TKUI_THEME_MODE_DARK; ++mode)
        {
            uint32_t *full, *partial;
            size_t bytes = 0, partial_bytes = 0;
            tkui_core_rect dirty = { 4, 4, 30, 30 };
            CHECK(tkui_app_set_preset(
                      value->app, (tkui_theme_preset)preset, (tkui_theme_mode)mode) == TKUI_OK);
            show(value);
            if (!value->window->tooltip_popup)
            {
                continue;
            }
            full = pixels(value, &bytes);
            {
                void *handle = NULL;
                SDL_Rect erased = { 4, 4, 26, 26 };
                CHECK(tkui_sdl_window_native_handle(value->window->tooltip_popup->native,
                                                    &handle) == TKUI_SDL_OK);
                CHECK(SDL_FillSurfaceRect(SDL_GetWindowSurface((SDL_Window *)handle), &erased, 0));
            }
            CHECK(tkui_sdl_canvas_invalidate(value->window->tooltip_popup->canvas, &dirty) ==
                  TKUI_SDL_OK);
            tick(value, value->now + 1);
            partial = pixels(value, &partial_bytes);
            CHECK(full && partial && bytes == partial_bytes && !memcmp(full, partial, bytes));
            free(full);
            free(partial);
        }
    }
    {
        float original = value->window->size.display_scale;
        const float scales[] = { 1.25f, 1.5f, 2.0f };
        size_t index;
        for (index = 0; index < sizeof(scales) / sizeof(scales[0]); ++index)
        {
            /* The pop-up confirms its own scale SDK instead of assuming the owner monitor. */
            value->window->size.display_scale = scales[index];
            show(value);
            if (value->window->tooltip_popup)
            {
                tkui_sdl_size actual;
                CHECK(tkui_sdl_window_size(value->window->tooltip_popup->native, &actual) ==
                      TKUI_SDL_OK);
                CHECK(value->window->tooltip_popup->size.display_scale == actual.display_scale);
            }
            CHECK(tkui_sdl_app_tooltip_cancel_branch(value->window) == TKUI_OK);
        }
        value->window->size.display_scale = original;
    }
    {
        tkui_system_preferences preferences;
        tkui_system_preferences_init(&preferences);
        preferences.high_contrast = 1;
        preferences.window = 0;
        preferences.text = 0xffffff;
        CHECK(tkui_system_effective_theme(&value->app->state.theme,
                                          &preferences,
                                          &value->app->state.effective_theme) == TKUI_OK);
        value->app->state.high_contrast = 1;
        show(value);
        CHECK(value->window->tooltip_popup && value->window->tooltip_popup->theme.surface == 0);
        CHECK(value->window->tooltip_popup && value->window->tooltip_popup->high_contrast);
        CHECK(tkui_sdl_app_tooltip_cancel_branch(value->window) == TKUI_OK);
        value->app->state.high_contrast = 0;
        CHECK(tkui_app_set_preset(value->app, TKUI_THEME_GOLD, TKUI_THEME_MODE_LIGHT) == TKUI_OK);
    }
}

/**
 * @brief Checks for undo on input, hide/disable, text deletion and owner release.
 * @param value A live mapped scene, not NULL.
 * @return Returns nothing; at the end of the popup, it is left for owner destroy.
 */
static void lifecycle(scene *value)
{
    const tkui_sdl_event_type actions[] = { TKUI_SDL_EVENT_KEY_DOWN,
                                            TKUI_SDL_EVENT_WHEEL,
                                            TKUI_SDL_EVENT_POINTER_LEAVE,
                                            TKUI_SDL_EVENT_FOCUS_LOST,
                                            TKUI_SDL_EVENT_POINTER_DOWN };
    size_t index;
    for (index = 0; index < sizeof(actions) / sizeof(actions[0]); ++index)
    {
        show(value);
        event(value, actions[index]);
        CHECK(!value->window->tooltip_popup && !value->window->tooltip_ready);
        CHECK(tick(value, value->now + 100000) == UINT64_MAX);
        CHECK(!value->window->tooltip_popup);
    }
    show(value);
    tkui_set_enabled(value->target, 0);
    CHECK(!value->window->tooltip_popup);
    tkui_set_enabled(value->target, 1);
    show(value);
    tkui_set_visible(value->target, 0);
    CHECK(!value->window->tooltip_popup);
    tkui_set_visible(value->target, 1);
    show(value);
    CHECK(tkui_set_tooltip_utf8(value->target, NULL) == TKUI_OK);
    CHECK(!value->window->tooltip_popup && tkui_get_tooltip_utf8(value->target, NULL, 0) == 1);
    CHECK(tkui_set_tooltip_utf8(value->target, "Agjp closing owner") == TKUI_OK);
    show(value);
}

/**
 * @brief Tests each allocator failure at deferred display without UI stops and leaks.
 * @param value A live mapped scene with a non-empty hint, not NULL.
 * @return Returns nothing; the successful panel is removed after the loop is complete.
 */
static void allocations(scene *value)
{
    int attempt, success = 0;
    show(value);
    CHECK(tkui_sdl_app_tooltip_cancel_branch(value->window) == TKUI_OK);
    for (attempt = 0; attempt < 1024 && !success; ++attempt)
    {
        uint32_t delay = tkui_sdl_preferences_hover_delay();
        size_t live = tkui_test_live_allocations();
        event(value, TKUI_SDL_EVENT_POINTER_MOVE);
        if (delay)
        {
            tick(value, value->now + 1000);
        }
        else
        {
            value->now += 1000;
        }
        tkui_test_fail_allocations_after(attempt);
        tick(value, value->now + delay);
        tkui_test_reset_allocations();
        success = value->window->tooltip_popup != NULL;
        if (!success)
        {
            CHECK(tkui_test_live_allocations() == live);
            CHECK(!value->window->tooltip_ready && !value->window->input.captured);
        }
        CHECK(tkui_sdl_app_tooltip_cancel_branch(value->window) == TKUI_OK);
    }
    CHECK(success);
}

/**
 * @brief Performs tooltip checks and monitors the release of all own resources.
 * @return Zero for success, one for breaking lines, frames, deadline or possession.
 */
int main(void)
{
    scene value = { 0 };
    tkui_layout layout = tkui_layout_default();
    size_t live = tkui_test_live_allocations();
    value.app = tkui_app_create();
    CHECK(value.app);
    if (!value.app)
    {
        return 1;
    }
    value.window = tkui_window_create_utf8(value.app, "tooltip owner", 500, 260);
    value.target = tkui_label_utf8(value.window, "Agjp readonly tooltip target");
    CHECK(value.window && value.target);
    layout.height = 42;
    CHECK(tkui_set_layout(value.target, &layout) == TKUI_OK);
    value.native = (SDL_Window *)tkui_native_handle(value.window);
    CHECK(value.native);
    if (value.target && value.native)
    {
        strings(&value);
        tkui_window_show(value.window);
        CHECK(SDL_SyncWindow(value.native));
        rendering(&value);
        allocations(&value);
        lifecycle(&value);
        tkui_window_destroy(value.window);
        CHECK(value.window->state.dead && !value.window->native && !value.window->tooltip_popup);
    }
    tkui_app_destroy(value.app);
    CHECK(tkui_test_live_allocations() == live);
    return failures ? 1 : 0;
}
