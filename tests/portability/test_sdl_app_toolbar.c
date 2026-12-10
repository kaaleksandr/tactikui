/** @file test_sdl_app_toolbar.c @brief Public SDL Toolbar model and memory failure rollback. */
#define SDL_MAIN_HANDLED
#include "../../src/platform/tkui_sdl_app_toolbar_internal.h"
#include "../../src/platform/tkui_sdl_app_text_internal.h"
#include "../tkui_test_hooks.h"
#include <tactik/tkui_utf8.h>
#include <SDL3/SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/** @brief Number of violations regardless of assembly mode. */
static int failures;

/**
 * @brief Logs a condition violation with a row number.
 * @param condition Nonzero on success.
 * @param line Source line number.
 * @return No return value. Increments failures if the assertion fails.
 */
static void check(int condition, int line)
{
    if (!condition)
    {
        fprintf(stderr, "SDL toolbar: %d; %s\n", line, SDL_GetError());
        ++failures;
    }
}

/** @brief Calculates the checked expression exactly once, including in Release. */
#define CHECK(value) check(!!(value), __LINE__)

/**
 * @brief Checks child types, overflow policies, hide and update packages.
 * @param app Live application UI thread, not NULL; does not transfer ownership.
 * @return Returns nothing; the window and its children are destroyed.
 */
static void model_cases(tkui_app *app)
{
    tkui_window *window = tkui_window_create_utf8(app, "Toolbar model", 480, 240);
    tkui_widget *bar = tkui_tool_bar(window);
    tkui_widget *button = tkui_tool_bar_get_overflow_button(bar);
    tkui_widget *first = tkui_button_utf8(bar, "Первая команда");
    tkui_widget *separator = tkui_tool_bar_add_separator(bar);
    tkui_widget *second = tkui_button_utf8(bar, "Second");
    CHECK(window && bar && button && first && separator && second);
    if (!window || !bar || !button || !first || !separator || !second)
    {
        tkui_window_destroy(window);
        return;
    }
    CHECK(button->state.tool_bar.internal && button->state.tool_bar.hidden);
    CHECK(separator->state.tool_bar.separator && separator->state.focus_policy == TKUI_FOCUS_NONE);
    CHECK(tkui_tool_bar_get_overflow_count(bar) == 0);
    CHECK(tkui_tool_bar_get_item_overflow(first) == TKUI_TOOL_BAR_OVERFLOW_AS_NEEDED);
    CHECK(tkui_tool_bar_set_item_overflow(second, TKUI_TOOL_BAR_OVERFLOW_ALWAYS) == TKUI_OK);
    CHECK(tkui_tool_bar_get_overflow_count(bar) == 1);
    CHECK(second->state.visible && second->state.tool_bar.hidden);
    CHECK(!button->state.tool_bar.hidden && button->state.layout_placed);
    CHECK(!tkui_core_tree_visible(&tkui_sdl_app_tree, second, NULL, NULL));
    CHECK(tkui_tool_bar_set_item_overflow(second, TKUI_TOOL_BAR_OVERFLOW_NEVER) == TKUI_OK);
    CHECK(!second->state.tool_bar.hidden && tkui_tool_bar_get_overflow_count(bar) == 0);
    CHECK(tkui_tool_bar_set_item_overflow(button, TKUI_TOOL_BAR_OVERFLOW_ALWAYS) ==
          TKUI_ERROR_ARGUMENT);
    CHECK(tkui_tool_bar_set_item_overflow(separator, TKUI_TOOL_BAR_OVERFLOW_ALWAYS) ==
          TKUI_ERROR_ARGUMENT);
    CHECK(tkui_tool_bar_set_item_overflow(first, (tkui_tool_bar_overflow)99) ==
          TKUI_ERROR_ARGUMENT);
    CHECK(!tkui_label_utf8(bar, "Invalid child"));
    CHECK(!tkui_tool_bar_add_separator(first));
    CHECK(tkui_window_begin_update(window) == TKUI_OK);
    CHECK(tkui_tool_bar_set_item_overflow(first, TKUI_TOOL_BAR_OVERFLOW_ALWAYS) == TKUI_OK);
    CHECK(tkui_window_end_update(window) == TKUI_OK);
    CHECK(tkui_tool_bar_get_overflow_count(bar) == 1 && first->state.tool_bar.hidden);
    tkui_set_visible(first, 0);
    CHECK(tkui_app_last_status(app) == TKUI_OK);
    CHECK(tkui_tool_bar_get_overflow_count(bar) == 0);
    tkui_set_visible(first, 1);
    CHECK(tkui_app_last_status(app) == TKUI_OK);
    CHECK(tkui_tool_bar_get_overflow_count(bar) == 1);
    tkui_test_fail_allocations_after(0);
    CHECK(tkui_tool_bar_set_item_overflow(first, TKUI_TOOL_BAR_OVERFLOW_ALWAYS) == TKUI_OK);
    tkui_test_reset_allocations();
    tkui_window_destroy(window);
}

/**
 * @brief Lists all failures of the panel factory and adds commands in the mixed window.
 * @param app A non-null, live application on its UI thread.
 * @return Returns nothing; fail preserves the tree, ID, geometry, and memory balance.
 */
static void factory_failures(tkui_app *app)
{
    tkui_window *window = tkui_window_create_utf8(app, "Toolbar rollback", 480, 240);
    tkui_widget *neighbor = tkui_label_utf8(window, "Сосед Agjp");
    tkui_widget *root = window->state.first_child;
    tkui_widget *bar = NULL;
    int attempt, operation;
    CHECK(window && neighbor);
    for (operation = 0; operation < 2; ++operation)
    {
        int success = 0;
        for (attempt = 0; attempt < 2048; ++attempt)
        {
            tkui_widget *node;
            tkui_widget_id id = app->state.last_widget_id;
            size_t baseline = tkui_test_live_allocations();
            tkui_core_rect bounds = neighbor->state.layout_bounds;
            tkui_widget *tail = (bar ? bar : root)->state.last_child;
            tkui_test_fail_allocations_after(attempt);
            node = bar ? tkui_button_utf8(bar, "New command") : tkui_tool_bar(window);
            tkui_test_reset_allocations();
            if (node)
            {
                if (!bar)
                {
                    bar = node;
                    CHECK(bar->state.first_child == bar->state.last_child);
                    CHECK(tkui_tool_bar_get_overflow_button(bar)->state.id == id + 2);
                }
                success = 1;
                break;
            }
            CHECK(tkui_app_last_status(app) == TKUI_ERROR_MEMORY);
            CHECK(tkui_test_live_allocations() == baseline);
            CHECK(app->state.last_widget_id == id);
            CHECK((bar ? bar : root)->state.last_child == tail);
            CHECK(!memcmp(&neighbor->state.layout_bounds, &bounds, sizeof(bounds)));
        }
        CHECK(success);
        if (!success)
        {
            break;
        }
    }
    tkui_window_destroy(window);
}

/**
 * @brief Tests each atomic policy change failure with an existing overflow.
 * @param app A non-null, live application on its UI thread.
 * @return Returns nothing; after failure, a retry without injection successfully changes the policy.
 */
static void policy_failures(tkui_app *app)
{
    tkui_window *window = tkui_window_create_utf8(app, "Toolbar policy", 480, 240);
    tkui_widget *bar = tkui_tool_bar(window);
    tkui_widget *command = tkui_button_utf8(bar, "Command");
    tkui_widget *neighbor = tkui_label_utf8(window, "Neighbor");
    int attempt, success = 0;
    CHECK(window && bar && command && neighbor);
    for (attempt = 0; attempt < 2048; ++attempt)
    {
        size_t baseline = tkui_test_live_allocations();
        tkui_core_rect bounds = neighbor->state.layout_bounds;
        tkui_status status;
        tkui_test_fail_allocations_after(attempt);
        status = tkui_tool_bar_set_item_overflow(command, TKUI_TOOL_BAR_OVERFLOW_ALWAYS);
        tkui_test_reset_allocations();
        if (status == TKUI_OK)
        {
            success = 1;
            break;
        }
        CHECK(status == TKUI_ERROR_MEMORY);
        CHECK(tkui_tool_bar_get_item_overflow(command) == TKUI_TOOL_BAR_OVERFLOW_AS_NEEDED);
        CHECK(!command->state.tool_bar.hidden && tkui_tool_bar_get_overflow_count(bar) == 0);
        CHECK(tkui_test_live_allocations() == baseline);
        CHECK(!memcmp(&neighbor->state.layout_bounds, &bounds, sizeof(bounds)));
    }
    CHECK(success && tkui_tool_bar_get_overflow_count(bar) == 1);
    tkui_window_destroy(window);
}

/**
 * @brief Passes the key to the real router with the same guards as the window backend.
 * @param window Live UI thread window, not NULL.
 * @param key SDL or ASCII Space semantic code.
 * @param modifiers SHIFT/CONTROL/ALT/SUPER mask.
 * @param up Non-zero value sends KEY_UP, zero sends KEY_DOWN.
 * @return Handler error or OK; collector is serviced before return.
 */
static tkui_status send_key(tkui_window *window, uint32_t key, unsigned modifiers, int up)
{
    tkui_app *app = window->state.app;
    tkui_sdl_event event = { 0 };
    tkui_sdl_app_sdk_guard guard;
    tkui_status status;
    event.type = up ? TKUI_SDL_EVENT_KEY_UP : TKUI_SDL_EVENT_KEY_DOWN;
    event.key = key;
    event.modifiers = modifiers;
    event.window = window->native;
    tkui_sdl_app_dispatch_begin(app);
    guard = tkui_sdl_app_sdk_enter(app);
    window->input_status = TKUI_OK;
    CHECK(tkui_sdl_input_handle(&window->input, &event) == TKUI_SDL_OK);
    status = window->input_status;
    tkui_sdl_app_sdk_leave(app, guard);
    return tkui_sdl_app_dispatch_end(app, status);
}

/**
 * @brief Counts the activations of the ordinary command without changing the tree.
 * @param event The borrowed event before returning, not NULL.
 * @param context Borrowing counter int before window destruction, not NULL.
 * @return Returns nothing; increases the counter only for CLICK.
 */
static void count_click(tkui_event *event, void *context)
{
    if (event->type == TKUI_CLICK)
    {
        ++*(int *)context;
    }
}

/**
 * @brief Tests single tab stop, focus memory, loop bypass and normal activation.
 * @param app A non-null, live application on its UI thread.
 * @return Returns nothing; the window is destroyed, focus does not require new TUI allocations.
 */
static void keyboard_cases(tkui_app *app)
{
    tkui_window *window = tkui_window_create_utf8(app, "Toolbar keyboard", 640, 360);
    tkui_widget *before = tkui_button_utf8(window, "Before");
    tkui_widget *bar = tkui_tool_bar(window);
    tkui_widget *first = tkui_button_utf8(bar, "First");
    tkui_widget *separator = tkui_tool_bar_add_separator(bar);
    tkui_widget *second = tkui_button_utf8(bar, "Second");
    tkui_widget *hidden = tkui_button_utf8(bar, "Overflow");
    tkui_widget *after = tkui_button_utf8(window, "After");
    tkui_widget *overflow = tkui_tool_bar_get_overflow_button(bar);
    tkui_sdl_input_target target;
    int clicks = 0;
    CHECK(window && before && bar && first && separator && second && hidden && after && overflow);
    CHECK(tkui_tool_bar_set_item_overflow(hidden, TKUI_TOOL_BAR_OVERFLOW_ALWAYS) == TKUI_OK);
    CHECK(tkui_on_event(second, count_click, &clicks, NULL) == TKUI_OK);
    window->state.visible = window->input.visible = window->input.keyboard_active = 1;
    tkui_focus(before);
    CHECK(send_key(window, TKUI_SDL_KEY_TAB, 0, 0) == TKUI_OK);
    CHECK(window->input.focused == first->state.id);
    CHECK(send_key(window, TKUI_SDL_KEY_RIGHT, 0, 0) == TKUI_OK);
    CHECK(window->input.focused == second->state.id && !clicks);
    tkui_sdl_app_input_read(first, &target, window);
    CHECK(!target.focus.tab_stop && target.focus.focusable);
    tkui_sdl_app_input_read(second, &target, window);
    CHECK(target.focus.tab_stop);
    CHECK(send_key(window, TKUI_SDL_KEY_TAB, 0, 0) == TKUI_OK);
    CHECK(window->input.focused == after->state.id);
    CHECK(send_key(window, TKUI_SDL_KEY_TAB, TKUI_SDL_MOD_SHIFT, 0) == TKUI_OK);
    CHECK(window->input.focused == second->state.id);
    CHECK(send_key(window, TKUI_SDL_KEY_END, 0, 0) == TKUI_OK);
    CHECK(window->input.focused == overflow->state.id);
    CHECK(send_key(window, TKUI_SDL_KEY_RIGHT, 0, 0) == TKUI_OK);
    CHECK(window->input.focused == first->state.id);
    CHECK(send_key(window, TKUI_SDL_KEY_LEFT, 0, 0) == TKUI_OK);
    CHECK(window->input.focused == overflow->state.id);
    CHECK(send_key(window, TKUI_SDL_KEY_HOME, 0, 0) == TKUI_OK);
    CHECK(window->input.focused == first->state.id);
    CHECK(send_key(window, TKUI_SDL_KEY_END, TKUI_SDL_MOD_CONTROL, 0) == TKUI_OK);
    CHECK(send_key(window, TKUI_SDL_KEY_RIGHT, TKUI_SDL_MOD_ALT, 0) == TKUI_OK);
    CHECK(send_key(window, TKUI_SDL_KEY_RIGHT, TKUI_SDL_MOD_SUPER, 0) == TKUI_OK);
    CHECK(send_key(window, TKUI_SDL_KEY_RIGHT, 0, 1) == TKUI_OK);
    CHECK(window->input.focused == first->state.id);
    tkui_set_enabled(second, 0);
    CHECK(send_key(window, TKUI_SDL_KEY_RIGHT, 0, 0) == TKUI_OK);
    CHECK(window->input.focused == overflow->state.id);
    tkui_set_enabled(second, 1);
    tkui_set_visible(first, 0);
    CHECK(send_key(window, TKUI_SDL_KEY_HOME, 0, 0) == TKUI_OK);
    CHECK(window->input.focused == second->state.id);
    CHECK(send_key(window, ' ', 0, 0) == TKUI_OK && !clicks);
    CHECK(send_key(window, ' ', 0, 1) == TKUI_OK && clicks == 1);
    tkui_test_fail_allocations_after(0);
    CHECK(send_key(window, TKUI_SDL_KEY_RIGHT, 0, 0) == TKUI_OK);
    CHECK(window->input.focused == overflow->state.id);
    CHECK(send_key(window, TKUI_SDL_KEY_LEFT, 0, 0) == TKUI_OK);
    CHECK(window->input.focused == second->state.id);
    tkui_test_reset_allocations();
    CHECK(tkui_set_focus_policy(second, TKUI_FOCUS_CLICK) == TKUI_OK);
    CHECK(tkui_sdl_app_toolbar_tab_target(bar) == overflow);
    tkui_set_enabled(overflow, 0);
    CHECK(!tkui_sdl_app_toolbar_tab_target(bar));
    tkui_focus(before);
    CHECK(send_key(window, TKUI_SDL_KEY_TAB, 0, 0) == TKUI_OK);
    CHECK(window->input.focused == after->state.id);
    tkui_window_destroy(window);
}

/**
 * @brief Checks toolbar interior fill, separator color and full and partial frame equality.
 * @param app Live application UI thread, not NULL; OS settings are not changed.
 * @return Returns nothing; framebuffer and window are released, HC is restored.
 */
static void rendering_cases(tkui_app *app)
{
    tkui_window *window = tkui_window_create_utf8(app, "Toolbar paint", 640, 360);
    tkui_widget *view = tkui_tab_view(window);
    tkui_widget *page = tkui_tab_view_add_item_utf8(view, "Page");
    tkui_widget *bar = tkui_tool_bar(page);
    tkui_widget *first = tkui_button_utf8(bar, "Ágyp");
    tkui_widget *separator = tkui_tool_bar_add_separator(bar);
    tkui_widget *second = tkui_button_utf8(bar, "X");
    uint32_t *pixels = (uint32_t *)calloc(640 * 360, sizeof(*pixels));
    uint32_t *reference = (uint32_t *)calloc(640 * 360, sizeof(*reference));
    tkui_raster_surface surface = { 0 };
    tkui_style style = { 0 };
    int preset, mode, dpi, disabled, width;
    CHECK(window && bar && first && separator && second && pixels && reference);
    surface.pixels = pixels;
    surface.width = surface.stride_pixels = surface.clip.right = 640;
    surface.height = surface.clip.bottom = 360;
    surface.alpha = 0xff000000;
    for (preset = TKUI_THEME_GOLD; pixels && reference && preset < TKUI_THEME_PRESET_COUNT;
         ++preset)
    {
        for (mode = TKUI_THEME_MODE_SYSTEM; mode <= TKUI_THEME_MODE_DARK; ++mode)
        {
            CHECK(tkui_app_set_preset(app, (tkui_theme_preset)preset, (tkui_theme_mode)mode) ==
                  TKUI_OK);
            for (dpi = 0; dpi < 3; ++dpi)
            {
                window->size.display_scale = dpi == 0 ? 1.0f : dpi == 1 ? 1.25f : 2.0f;
                CHECK(tkui_sdl_app_text_relayout_atomic(window) == TKUI_OK);
                for (disabled = 0; disabled < 2; ++disabled)
                {
                    int x = separator->state.layout_bounds.left +
                            (separator->state.layout_bounds.right -
                             separator->state.layout_bounds.left) /
                                2;
                    int y = (bar->state.layout_bounds.top + bar->state.layout_bounds.bottom) / 2;
                    int interior_x =
                        second->state.layout_bounds.right +
                        (bar->state.layout_bounds.right - second->state.layout_bounds.right) / 2;
                    tkui_set_enabled(bar, !disabled);
                    surface.clip.left = surface.clip.top = 0;
                    surface.clip.right = 640;
                    surface.clip.bottom = 360;
                    CHECK(tkui_raster_fill(&surface, app->state.effective_theme.background));
                    CHECK(tkui_sdl_app_text_draw(&surface, window) == TKUI_SDL_OK);
                    CHECK(separator->state.layout_placed && !separator->state.tool_bar.hidden);
                    CHECK((pixels[y * 640 + x] & 0xffffff) == app->state.effective_theme.border);
                    CHECK((pixels[y * 640 + interior_x] & 0xffffff) ==
                          app->state.effective_theme.surface);
                    CHECK((pixels[bar->state.layout_bounds.top * 640 +
                                  bar->state.layout_bounds.left] &
                           0xffffff) == app->state.effective_theme.surface);
                    memcpy(reference, pixels, 640 * 360 * sizeof(*pixels));
                    surface.clip.right = x + 1;
                    surface.clip.bottom = y + 1;
                    CHECK(tkui_raster_fill(&surface, app->state.effective_theme.background));
                    CHECK(tkui_sdl_app_text_draw(&surface, window) == TKUI_SDL_OK);
                    CHECK(!memcmp(reference, pixels, 640 * 360 * sizeof(*pixels)));
                }
            }
        }
    }
    /* A narrow strip may not even fit a multi-dot; the renderer must respect the clip. */
    for (width = 0; pixels && width <= 80; ++width)
    {
        window->size.pixel_width = width;
        CHECK(tkui_sdl_app_text_relayout_atomic(window) == TKUI_OK);
        surface.clip.left = surface.clip.top = 0;
        surface.clip.right = 640;
        surface.clip.bottom = 360;
        CHECK(tkui_raster_fill(&surface, app->state.effective_theme.background));
        CHECK(tkui_sdl_app_text_draw(&surface, window) == TKUI_SDL_OK);
    }
    window->size.pixel_width = 640;
    CHECK(tkui_sdl_app_text_relayout_atomic(window) == TKUI_OK);
    style.override_mask = TKUI_STYLE_BACKGROUND | TKUI_STYLE_BORDER | TKUI_STYLE_RADIUS;
    style.background = 0x203040;
    style.border = 0xabc123;
    style.radius = 3;
    CHECK(tkui_set_style(bar, &style) == TKUI_OK);
    style.override_mask = TKUI_STYLE_BORDER;
    style.border = 0x345678;
    CHECK(tkui_set_style(separator, &style) == TKUI_OK);
    for (mode = 0; pixels && mode < 2; ++mode)
    {
        int x, y, interior_x;
        if (mode)
        {
            tkui_system_preferences preferences;
            tkui_system_preferences_init(&preferences);
            preferences.high_contrast = 1;
            preferences.window = 0;
            preferences.text = 0xffffff;
            CHECK(tkui_system_effective_theme(
                      &app->state.theme, &preferences, &app->state.effective_theme) == TKUI_OK);
            app->state.high_contrast = 1;
            CHECK(tkui_sdl_app_text_relayout_atomic(window) == TKUI_OK);
        }
        x = (separator->state.layout_bounds.left + separator->state.layout_bounds.right) / 2;
        y = (bar->state.layout_bounds.top + bar->state.layout_bounds.bottom) / 2;
        interior_x = second->state.layout_bounds.right +
                     (bar->state.layout_bounds.right - second->state.layout_bounds.right) / 2;
        surface.clip.right = 640;
        surface.clip.bottom = 360;
        CHECK(tkui_raster_fill(&surface, app->state.effective_theme.background));
        CHECK(tkui_sdl_app_text_draw(&surface, window) == TKUI_SDL_OK);
        CHECK((pixels[y * 640 + x] & 0xffffff) ==
              (mode ? app->state.effective_theme.border : style.border));
        CHECK((pixels[y * 640 + interior_x] & 0xffffff) ==
              (mode ? app->state.effective_theme.background : style.background));
    }
    free(reference);
    free(pixels);
    tkui_window_destroy(window);
    app->state.high_contrast = 0;
    CHECK(tkui_app_set_preset(app, TKUI_THEME_GOLD, TKUI_THEME_MODE_LIGHT) == TKUI_OK);
}

/**
 * @brief Runs tests for the public model and all custom memory failures.
 * @return Zero on success, one on breach; the application is destroyed before leak testing.
 */
int main(void)
{
    size_t baseline = tkui_test_live_allocations();
    tkui_app *app = tkui_app_create();
    CHECK(app);
    if (app)
    {
        model_cases(app);
        factory_failures(app);
        policy_failures(app);
        keyboard_cases(app);
        rendering_cases(app);
        tkui_app_destroy(app);
    }
    CHECK(tkui_test_live_allocations() == baseline);
    return failures ? 1 : 0;
}
