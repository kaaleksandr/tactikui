/** @file test_sdl_app.c @brief Public SDL app/window: CRT main, DIP, ownership, loop, OOM and stream. */
#define SDL_MAIN_HANDLED
#include "../../src/platform/tkui_sdl_app_internal.h"
#include "../../src/platform/tkui_sdl_loop.h"
#include <tactik/tkui_utf8.h>
#include "../tkui_test_hooks.h"
#include <SDL3/SDL.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#include <wchar.h>
#include <limits.h>
#if defined(_WIN32) && defined(TACTIK_SDL_APP_TEXT)
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#endif

/** @brief The number of violations that are also included in Release. */
static int failures;

/**
 * @brief Accepts the violation and preserves the exact expression.
 * @param condition Nonzero on success.
 * @param expression Borrowing expression with zero; not NULL.
 * @param line Source line number.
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

/** @brief Calculates the condition once without dependence on assert/NDEBUG. */
#define CHECK(expression) check((expression) != 0, #expression, __LINE__)

/**
 * @brief Finds the borrowed SDK window by the unique UTF-8 header.
 * @param title Borrowing string with zero; not NULL.
 * @return Borrowed SDL_Window or NULL; ownership is not passed.
 */
static SDL_Window *find_window(const char *title);

/** @brief The context for checking the undo of shutdown and deferred removal of handlers. */
typedef struct binding_context
{
    tkui_app *app;
    tkui_window *window;
    tkui_window *peer;
    int calls;
    int destroyed;
    int replacement_destroyed;
} binding_context;

/**
 * @brief Accounts for the release of a new record after its source is deleted.
 * @param context Borrowed binding_context on the test stack; not NULL, not released.
 * @return Returns nothing; is called after the callback exits.
 */
static void binding_replacement_destroy(void *context)
{
    binding_context *binding = (binding_context *)context;
    ++binding->replacement_destroyed;
    CHECK(binding->window->state.dead && !binding->app->state.garbage);
}

/**
 * @brief Removes another window from the removed handler's destructor.
 * @param context Borrowed binding_context on the stack; not NULL.
 * @return Returns nothing; the collector must serve the newly added queue.
 */
static void binding_destroy(void *context)
{
    binding_context *binding = (binding_context *)context;
    ++binding->destroyed;
    CHECK(binding->app->state.dispatch_depth > 0);
    tkui_window_destroy(binding->peer);
    CHECK(binding->peer->state.dead);
    tkui_app_destroy(binding->app);
    CHECK(!binding->app->state.destroying);
}

/**
 * @brief Cancels the first shutdown and checks for a valid user exit_code=-1.
 * @param event Borrowed from classic CLOSE; not NULL, no strings.
 * @param context Borrowed binding_context on the stack; not NULL.
 * @return Returns nothing; the window remains alive after run.
 */
static void binding_cancel(tkui_event *event, void *context)
{
    binding_context *binding = (binding_context *)context;
    ++binding->calls;
    CHECK(event->type == TKUI_CLOSE && event->source == binding->window);
    CHECK(event->index == -1 && !event->text && !event->data && !event->cancel);
    event->cancel = 1;
    tkui_app_quit(binding->app, -1);
}

/**
 * @brief Unexpected callback of a new record already scheduled at the time of CLOSE delivery.
 * @param event Unused borrowed UTF-8 snapshot.
 * @param context Unused borrowed context.
 * @return Returns nothing; locates a snapshot semantic violation.
 */
static void binding_unexpected(tkui_event_utf8 *event, void *context)
{
    (void)event;
    (void)context;
    CHECK(0);
}

/**
 * @brief Overrides itself and closes the source, keeping the root/SDK resources until the callback exits.
 * @param event Borrowed UTF-8 CLOSE; not NULL, payload lives until returned.
 * @param context Borrowed binding_context on the stack; not NULL.
 * @return Returns nothing; both records are released later exactly once.
 */
static void binding_remove(tkui_event_utf8 *event, void *context)
{
    binding_context *binding = (binding_context *)context;
    tkui_widget *root = tkui_window_root(binding->window);
    ++binding->calls;
    CHECK(event->type == TKUI_CLOSE && event->source == binding->window && root);
    CHECK(event->index == -1 && !event->text && !event->data);
    CHECK(tkui_on_event_utf8(
              binding->window, binding_unexpected, context, binding_replacement_destroy) ==
          TKUI_OK);
    CHECK(!binding->destroyed && !binding->replacement_destroyed);
    tkui_window_destroy(binding->window);
    CHECK(binding->window->state.dead && root->state.dead);
    CHECK(binding->window->close_pending && binding->window->native && binding->window->canvas);
    CHECK(!binding->window->input.window);
    CHECK(!binding->destroyed && !binding->replacement_destroyed);
    CHECK(tkui_on_event(root, NULL, NULL, NULL) == TKUI_ERROR_ARGUMENT);
}

/**
 * @brief Checks for undo, OOM and reentry lifetime on the real SDL queue.
 * @param app Borrowed live UI thread application without other windows; not NULL.
 * @return Returns nothing; all windows created remain closed tombstones.
 */
static void test_bindings(tkui_app *app)
{
    binding_context binding = { 0 };
    SDL_Event close = { 0 };
    SDL_Window *native;
    binding.app = app;
    binding.window = tkui_window_create_utf8(app, "binding window", 100, 80);
    binding.peer = tkui_window_create_utf8(app, "binding peer", 100, 80);
    CHECK(binding.window && binding.peer);
    if (!binding.window || !binding.peer)
    {
        tkui_window_destroy(binding.window);
        tkui_window_destroy(binding.peer);
        return;
    }
    native = find_window("binding window");
    CHECK(native);
    CHECK(tkui_on_event(binding.window, NULL, &binding, NULL) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_on_event(binding.window, binding_cancel, &binding, NULL) == TKUI_OK);
    tkui_test_fail_allocations_after(0);
    CHECK(tkui_on_event_utf8(binding.window, binding_remove, &binding, binding_destroy) ==
          TKUI_ERROR_MEMORY);
    tkui_test_reset_allocations();
    close.type = SDL_EVENT_WINDOW_CLOSE_REQUESTED;
    close.window.windowID = SDL_GetWindowID(native);
    CHECK(SDL_PushEvent(&close));
    CHECK(tkui_app_run(app) == -1 && tkui_app_last_status(app) == TKUI_OK);
    CHECK(binding.calls == 1 && !binding.destroyed && !binding.window->state.dead);
    CHECK(tkui_on_event_utf8(binding.window, binding_remove, &binding, binding_destroy) == TKUI_OK);
    CHECK(SDL_PushEvent(&close));
    CHECK(tkui_app_run(app) == 0);
    CHECK(binding.calls == 2 && binding.destroyed == 1 && binding.replacement_destroyed == 1);
    CHECK(binding.window->state.dead && binding.peer->state.dead);
    CHECK(!app->state.garbage && !app->state.retired && !app->state.collecting);
    CHECK(tkui_on_event(binding.window, binding_cancel, &binding, NULL) == TKUI_ERROR_ARGUMENT);
}

/**
 * @brief Checks linear placement, DPI, hidden branches, and save layout on fail.
 * @param app Borrowed UI thread application without live windows; not NULL.
 * @return Returns nothing; the window closes, the synthetic sizes do not change the desktop.
 */
static void test_layout(tkui_app *app)
{
    tkui_window *window = tkui_window_create_utf8(app, "layout window", 300, 200);
    tkui_widget *root, *row, *first, *last, *left, *middle, *right;
    tkui_layout layout, original;
    tkui_style style = { 0 }, saved;
    tkui_sdl_size actual;
    CHECK(window);
    if (!window)
    {
        return;
    }
    actual = window->size;
    window->size.pixel_width = 300;
    window->size.pixel_height = 200;
    window->size.display_scale = 1;
    root = tkui_window_root(window);
    layout = tkui_get_layout(root);
    layout.padding = 10;
    layout.gap = 5;
    CHECK(tkui_set_layout(root, &layout) == TKUI_OK);
    row = tkui_row_layout(root);
    first = tkui_spacer(root);
    last = tkui_spacer(root);
    left = tkui_spacer(row);
    middle = tkui_spacer(row);
    right = tkui_spacer(row);
    CHECK(row && first && last && left && middle && right);
    if (!row || !first || !last || !left || !middle || !right)
    {
        tkui_window_destroy(window);
        return;
    }
    layout = tkui_layout_default();
    layout.height = 40;
    layout.padding = 2;
    layout.gap = 3;
    CHECK(tkui_set_layout(row, &layout) == TKUI_OK);
    layout = tkui_layout_default();
    layout.min_height = 10;
    layout.grow = 1;
    CHECK(tkui_set_layout(first, &layout) == TKUI_OK);
    layout.grow = 3;
    CHECK(tkui_set_layout(last, &layout) == TKUI_OK);
    layout = tkui_layout_default();
    layout.width = 30;
    CHECK(tkui_set_layout(left, &layout) == TKUI_OK);
    layout.width = TKUI_FILL;
    layout.min_width = 20;
    CHECK(tkui_set_layout(middle, &layout) == TKUI_OK);
    layout.width = 40;
    layout.min_width = 0;
    CHECK(tkui_set_layout(right, &layout) == TKUI_OK);
    CHECK(row->state.layout_bounds.left == 10 && row->state.layout_bounds.right == 290);
    CHECK(row->state.layout_bounds.top == 10 && row->state.layout_bounds.bottom == 50);
    CHECK(first->state.layout_bounds.top == 55 && first->state.layout_bounds.bottom == 93);
    CHECK(last->state.layout_bounds.top == 98 && last->state.layout_bounds.bottom == 190);
    CHECK(left->state.layout_bounds.left == 12 && left->state.layout_bounds.right == 42);
    CHECK(middle->state.layout_bounds.left == 45 && middle->state.layout_bounds.right == 245);
    CHECK(right->state.layout_bounds.left == 248 && right->state.layout_bounds.right == 288);
    CHECK(right->state.layout_bounds.top == 12 && right->state.layout_bounds.bottom == 48);
    style.override_mask = TKUI_STYLE_PADDING | TKUI_STYLE_BACKGROUND;
    style.padding = 4;
    style.background = 0x123456;
    CHECK(tkui_set_style(row, &style) == TKUI_OK);
    CHECK(left->state.layout_bounds.left == 14 && left->state.layout_bounds.right == 44);
    CHECK(right->state.layout_bounds.top == 14 && right->state.layout_bounds.bottom == 46);
    saved = tkui_get_style(row);
    CHECK(saved.padding == 4 && saved.background == 0x123456);
    style.override_mask = TKUI_STYLE_FONT_SIZE;
    style.font_size = 0;
    CHECK(tkui_set_style(row, &style) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_get_style(row).override_mask == saved.override_mask);
    CHECK(tkui_set_style(row, NULL) == TKUI_ERROR_ARGUMENT);
    style.override_mask = 0;
    CHECK(tkui_set_style(row, &style) == TKUI_OK);
    CHECK(left->state.layout_bounds.left == 12 && left->state.layout_bounds.right == 42);
    original = tkui_get_layout(row);
    layout = original;
    layout.width = TKUI_FILL - 1;
    CHECK(tkui_set_layout(row, &layout) == TKUI_ERROR_ARGUMENT);
    layout = original;
    layout.height = 16001;
    CHECK(tkui_set_layout(row, &layout) == TKUI_ERROR_ARGUMENT);
    layout = original;
    layout.min_width = -1;
    CHECK(tkui_set_layout(row, &layout) == TKUI_ERROR_ARGUMENT);
    layout = original;
    layout.min_height = 16001;
    CHECK(tkui_set_layout(row, &layout) == TKUI_ERROR_ARGUMENT);
    layout = original;
    layout.grow = 1025;
    CHECK(tkui_set_layout(row, &layout) == TKUI_ERROR_ARGUMENT);
    layout = original;
    layout.padding = -1;
    CHECK(tkui_set_layout(row, &layout) == TKUI_ERROR_ARGUMENT);
    layout = original;
    layout.gap = 1025;
    CHECK(tkui_set_layout(row, &layout) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_set_layout(row, NULL) == TKUI_ERROR_ARGUMENT);
    layout = tkui_get_layout(row);
    CHECK(layout.width == original.width && layout.height == original.height &&
          layout.padding == original.padding && layout.gap == original.gap);
    window->size.pixel_width = 450;
    window->size.pixel_height = 300;
    window->size.display_scale = 1.5f;
    tkui_sdl_app_layout(window);
    CHECK(row->state.layout_bounds.top == 15 && row->state.layout_bounds.bottom == 75);
    CHECK(first->state.layout_bounds.top == 83 && first->state.layout_bounds.bottom == 139);
    CHECK(last->state.layout_bounds.top == 147 && last->state.layout_bounds.bottom == 285);
    CHECK(tkui_get_enabled(middle) && !tkui_get_visible(middle));
    tkui_set_enabled(row, 0);
    CHECK(!tkui_get_enabled(middle) && tkui_get_enabled(last));
    tkui_set_enabled(middle, 0);
    tkui_set_enabled(row, 1);
    CHECK(tkui_get_enabled(row) && !tkui_get_enabled(middle));
    tkui_set_enabled(middle, 7);
    CHECK(tkui_get_enabled(middle));
    tkui_set_visible(window, 1);
    CHECK(tkui_get_visible(middle));
    tkui_set_visible(window, 0);
    CHECK(!tkui_get_visible(middle) && middle->state.visible);
    tkui_set_visible(first, 0);
    CHECK(!first->state.layout_placed && last->state.layout_bounds.top == 83 &&
          last->state.layout_bounds.bottom == 285);
    tkui_set_visible(row, 0);
    CHECK(!row->state.layout_placed && !middle->state.layout_placed);
    window->size = actual;
    tkui_sdl_app_layout(window);
    tkui_window_destroy(window);
}

/** @brief The context of checking the nested change of topic and removal of the window during the mailing. */
typedef struct theme_context
{
    tkui_app *app;
    tkui_window *victim;
    int trigger_calls;
    int observer_calls;
    int destroyed;
} theme_context;

/**
 * @brief Considers context release of the window removed during the distribution.
 * @param context Borrowed theme_context on the stack; not NULL.
 * @return Returns nothing; the removed root is already free, the mailing is finished.
 */
static void theme_destroy(void *context)
{
    theme_context *theme = (theme_context *)context;
    ++theme->destroyed;
    CHECK(theme->victim->state.dead && !theme->victim->state.first_child);
    CHECK(!theme->app->state.notifying_theme);
}

/**
 * @brief Only the current mailing is taken into account after the embedded topic change.
 * @param event Borrowed from classic THEME_CHANGE; not NULL.
 * @param context Borrowed theme_context on the stack; not NULL.
 * @return Returns nothing; checks the already published settings and mode.
 */
static void theme_observe(tkui_event *event, void *context)
{
    theme_context *theme = (theme_context *)context;
    const tkui_theme *effective = &theme->app->state.effective_theme;
    int mode = tkui_color_contrast(effective->background, 0xffffff) >
                       tkui_color_contrast(effective->background, 0)
                   ? TKUI_THEME_MODE_DARK
                   : TKUI_THEME_MODE_LIGHT;
    ++theme->observer_calls;
    CHECK(event->type == TKUI_THEME_CHANGE && event->value == mode && event->index == -1);
    CHECK(theme->app->state.theme_mode == TKUI_THEME_MODE_DARK ||
          !theme->app->state.theme_uses_preset);
}

/**
 * @brief Changes the theme of the first UTF-8 notification and removes the unnotified window.
 * @param event Borrowed UTF-8 THEME_CHANGE; not NULL, no string payload.
 * @param context Borrowed theme_context on the stack; not NULL.
 * @return Returns nothing; the outdated mailing list should be restarted without recursion.
 */
static void theme_trigger(tkui_event_utf8 *event, void *context)
{
    theme_context *theme = (theme_context *)context;
    ++theme->trigger_calls;
    CHECK(event->type == TKUI_THEME_CHANGE && !event->text && event->index == -1);
    if (theme->trigger_calls == 1)
    {
        tkui_widget *root = tkui_window_root(theme->victim);
        CHECK(tkui_app_run(theme->app) == -1 &&
              tkui_app_last_status(theme->app) == TKUI_ERROR_ARGUMENT);
        CHECK(!tkui_app_create());
        tkui_window_destroy(theme->victim);
        CHECK(root->state.dead && !theme->destroyed);
        CHECK(tkui_app_set_preset(theme->app, TKUI_THEME_GOLD, TKUI_THEME_MODE_DARK) == TKUI_OK);
        CHECK(theme->trigger_calls == 1 && !theme->observer_calls && !theme->destroyed);
    }
}

/**
 * @brief Checks for notification order, nested shift, same-theme, and failed setter.
 * @param app Borrowed UI thread application without live windows; not NULL.
 * @return Returns nothing; all created windows are closed, contexts are released.
 */
static void test_theme_events(tkui_app *app)
{
    theme_context theme = { 0 };
    tkui_window *observer, *trigger;
    tkui_theme explicit_theme;
    theme.app = app;
    CHECK(tkui_app_set_preset(app, TKUI_THEME_GOLD, TKUI_THEME_MODE_DARK) == TKUI_OK);
    observer = tkui_window_create_utf8(app, "theme observer", 100, 80);
    theme.victim = tkui_window_create_utf8(app, "theme victim", 100, 80);
    trigger = tkui_window_create_utf8(app, "theme trigger", 100, 80);
    CHECK(observer && theme.victim && trigger);
    if (!observer || !theme.victim || !trigger)
    {
        tkui_window_destroy(observer);
        tkui_window_destroy(theme.victim);
        tkui_window_destroy(trigger);
        return;
    }
    CHECK(tkui_on_event(observer, theme_observe, &theme, NULL) == TKUI_OK);
    CHECK(tkui_on_event(theme.victim, theme_observe, &theme, theme_destroy) == TKUI_OK);
    CHECK(tkui_on_event_utf8(trigger, theme_trigger, &theme, NULL) == TKUI_OK);
    CHECK(tkui_app_set_preset(app, TKUI_THEME_GOLD, TKUI_THEME_MODE_LIGHT) == TKUI_OK);
    CHECK(theme.trigger_calls == 2 && theme.observer_calls == 1 && theme.destroyed == 1);
    CHECK(!app->state.dispatch_depth && !app->state.notifying_theme && !app->state.retired);
    CHECK(tkui_app_set_preset(app, TKUI_THEME_GOLD, TKUI_THEME_MODE_DARK) == TKUI_OK);
    CHECK(theme.trigger_calls == 2 && theme.observer_calls == 1);
    explicit_theme = tkui_app_theme(app);
    CHECK(tkui_app_set_theme(app, &explicit_theme) == TKUI_OK);
    CHECK(theme.trigger_calls == 3 && theme.observer_calls == 2);
    CHECK(tkui_app_set_theme(app, &explicit_theme) == TKUI_OK);
    CHECK(theme.trigger_calls == 3 && theme.observer_calls == 2);
    explicit_theme.font_size = 0;
    CHECK(tkui_app_set_theme(app, &explicit_theme) == TKUI_ERROR_ARGUMENT);
    CHECK(theme.trigger_calls == 3 && theme.observer_calls == 2);
    tkui_window_destroy(trigger);
    tkui_window_destroy(observer);
}

/**
 * @brief Checks public UTF-8 theme/style and atomic refusal to invalid name.
 * @param app Borrowed UI thread application without live windows; not NULL.
 * @return Returns nothing; the string settings are copied, the test window is closed.
 */
static void test_utf8_properties(tkui_app *app)
{
    tkui_theme_utf8 theme, snapshot;
    tkui_style_utf8 style = { 0 }, saved;
    tkui_window *window;
    tkui_widget *root;
    tkui_theme_light_utf8(&theme);
    memcpy(theme.font_family, "A\xd0\x96\xf0\x9f\x9a\x80", sizeof("A\xd0\x96\xf0\x9f\x9a\x80"));
    CHECK(tkui_app_set_theme_utf8(app, &theme) == TKUI_OK);
    snapshot = tkui_app_theme_utf8(app);
    CHECK(!strcmp(snapshot.font_family, theme.font_family));
    CHECK(snapshot.control_border == theme.control_border && snapshot.font_size == theme.font_size);
    memcpy(theme.font_family, "\xc0\xaf", sizeof("\xc0\xaf"));
    CHECK(tkui_app_set_theme_utf8(app, &theme) == TKUI_ERROR_ARGUMENT);
    theme = tkui_app_theme_utf8(app);
    CHECK(!strcmp(snapshot.font_family, theme.font_family));
    window = tkui_window_create_utf8(app, "UTF8 properties", 100, 80);
    CHECK(window);
    if (!window)
    {
        return;
    }
    root = tkui_window_root(window);
    style.override_mask = TKUI_STYLE_FONT_FAMILY | TKUI_STYLE_PADDING;
    style.padding = 3;
    memcpy(style.font_family, snapshot.font_family, strlen(snapshot.font_family) + 1);
    CHECK(tkui_set_style_utf8(root, &style) == TKUI_OK);
    saved = tkui_get_style_utf8(root);
    CHECK(saved.padding == 3 && !strcmp(saved.font_family, style.font_family));
    memset(style.font_family, 'x', sizeof(style.font_family));
    CHECK(tkui_set_style_utf8(root, &style) == TKUI_ERROR_ARGUMENT);
    style = tkui_get_style_utf8(root);
    CHECK(!strcmp(saved.font_family, style.font_family));
    tkui_window_destroy(window);
}

/**
 * @brief Considers actual canvas redrawing regardless of the frequency of prepare calls.
 * @param surface Borrowed non-empty surface from clip; not NULL, no memory retained.
 * @param context Borrowed int counter on the UI thread stack; not NULL.
 * @return OK without changing pixels; enough to clean the background canvas.
 */
static tkui_sdl_status motion_draw(tkui_raster_surface *surface, void *context)
{
    CHECK(surface->pixels && surface->width > 0 && surface->height > 0);
    ++*(int *)context;
    return TKUI_SDL_OK;
}

/**
 * @brief Checks the timing, continuity, last frame and stop of SDL transitions without OS clock.
 * @param app Borrowed UI thread application without other live windows; not NULL.
 * @return Nothing returned; synthetic button node and app settings are deleted/restored.
 */
static void test_motion_scheduler(tkui_app *app)
{
    tkui_window *window = tkui_window_create_utf8(app, "motion scheduler", 120, 90);
    tkui_widget *root, *leaf;
    tkui_layout layout = tkui_layout_default();
    int saved_animations = app->state.animate_controls, saved_hc = app->state.high_contrast;
    int draws = 0, before, current;
    uint64_t deadline;
    CHECK(window);
    if (!window)
    {
        return;
    }
    root = tkui_window_root(window);
    leaf = tkui_spacer(root);
    CHECK(leaf);
    if (!leaf)
    {
        tkui_window_destroy(window);
        return;
    }
    layout.width = 40;
    layout.height = 20;
    CHECK(tkui_set_layout(leaf, &layout) == TKUI_OK);
    tkui_window_show(window);
    CHECK(tkui_app_last_status(app) == TKUI_OK);
    /* Test the scheduler before moving the Button factory, without creating a second test backend. */
    leaf->state.kind = TKUI_BUTTON;
    app->state.animate_controls = 1;
    app->state.high_contrast = 0;
    CHECK(tkui_sdl_canvas_render(window->canvas, 0, motion_draw, &draws) == TKUI_SDL_OK);
    before = draws;
    leaf->state.hover = 1;
    CHECK(tkui_sdl_app_motion_update(leaf, 100));
    CHECK(leaf->state.hover && leaf->state.hover_motion.duration == 120);
    CHECK(!tkui_motion_sample(&leaf->state.hover_motion, 100));
    deadline = UINT64_MAX;
    CHECK(tkui_sdl_app_motion_frame(window, 100, &deadline) == TKUI_OK && deadline == 115);
    CHECK(tkui_sdl_canvas_render(window->canvas, 0, motion_draw, &draws) == TKUI_SDL_OK);
    CHECK(draws == before + 1);
    CHECK(tkui_sdl_canvas_render(window->canvas, 0, motion_draw, &draws) == TKUI_SDL_OK);
    CHECK(draws == before + 1);
    current = tkui_motion_sample(&leaf->state.hover_motion, 160);
    CHECK(current > 0 && current < 255);
    leaf->state.hover = 0;
    leaf->state.pressed = 1;
    CHECK(tkui_sdl_app_motion_update(leaf, 160));
    CHECK(tkui_motion_sample(&leaf->state.hover_motion, 160) == current);
    CHECK(leaf->state.press_motion.duration == 85 && leaf->state.pressed);
    deadline = UINT64_MAX;
    CHECK(tkui_sdl_app_motion_frame(window, 244, &deadline) == TKUI_OK && deadline == 245);
    CHECK(leaf->state.hover_motion.started == 160 && leaf->state.press_motion.started == 160);
    deadline = UINT64_MAX;
    CHECK(tkui_sdl_app_motion_frame(window, 245, &deadline) == TKUI_OK && deadline == 260);
    CHECK(!leaf->state.press_motion.duration && leaf->state.press_motion.target == 255);
    deadline = UINT64_MAX;
    CHECK(tkui_sdl_app_motion_frame(window, 279, &deadline) == TKUI_OK && deadline == 280);
    CHECK(tkui_sdl_canvas_render(window->canvas, 0, motion_draw, &draws) == TKUI_SDL_OK);
    before = draws;
    deadline = UINT64_MAX;
    CHECK(tkui_sdl_app_motion_frame(window, 280, &deadline) == TKUI_OK && deadline == UINT64_MAX);
    CHECK(tkui_sdl_canvas_render(window->canvas, 0, motion_draw, &draws) == TKUI_SDL_OK);
    CHECK(draws == before + 1);
    CHECK(tkui_sdl_app_motion_frame(window, 281, &deadline) == TKUI_OK && deadline == UINT64_MAX);
    CHECK(tkui_sdl_canvas_render(window->canvas, 0, motion_draw, &draws) == TKUI_SDL_OK);
    CHECK(draws == before + 1);
    leaf->state.hover = 1;
    CHECK(tkui_sdl_app_motion_update(leaf, 300));
    app->state.animate_controls = 0;
    CHECK(!tkui_sdl_app_motion_update(leaf, 301));
    CHECK(!leaf->state.hover_motion.duration && leaf->state.hover_motion.target == 255);
    app->state.animate_controls = 1;
    leaf->state.hover = 0;
    CHECK(tkui_sdl_app_motion_update(leaf, 310));
    app->state.high_contrast = 1;
    CHECK(!tkui_sdl_app_motion_update(leaf, 311));
    CHECK(!leaf->state.hover_motion.duration && !leaf->state.hover_motion.target);
    app->state.high_contrast = 0;
    leaf->state.hover = 1;
    tkui_sdl_app_motion_update(leaf, (uint32_t)tkui_sdl_ticks());
    tkui_set_visible(root, 0);
    CHECK(!leaf->state.hover_motion.duration && !leaf->state.press_motion.duration);
    CHECK(!leaf->state.hover_motion.target && !leaf->state.press_motion.target);
    tkui_set_visible(root, 1);
    tkui_set_enabled(root, 0);
    CHECK(!leaf->state.hover_motion.duration && !leaf->state.press_motion.duration);
    CHECK(!leaf->state.hover_motion.target && !leaf->state.press_motion.target);
    leaf->state.hover = 0;
    leaf->state.pressed = 0;
    tkui_set_enabled(root, 1);
    leaf->state.hover = 1;
    CHECK(tkui_sdl_app_motion_update(leaf, 390));
    leaf->state.kind = TKUI_LABEL;
    CHECK(!tkui_sdl_app_motion_update(leaf, 400));
    CHECK(!leaf->state.hover_motion.duration && !leaf->state.hover_motion.target);
    leaf->state.kind = TKUI_BUTTON;
    leaf->state.hover = 0;
    tkui_sdl_app_motion_reset(window);
    leaf->state.hover = 1;
    CHECK(tkui_sdl_app_motion_update(leaf, UINT32_MAX - 40));
    deadline = UINT64_MAX;
    CHECK(tkui_sdl_app_motion_frame(window, (uint64_t)UINT32_MAX + 60, &deadline) == TKUI_OK);
    CHECK(deadline == (uint64_t)UINT32_MAX + 75);
    deadline = UINT64_MAX;
    CHECK(tkui_sdl_app_motion_frame(window, (uint64_t)UINT32_MAX + 80, &deadline) == TKUI_OK);
    CHECK(deadline == UINT64_MAX && !leaf->state.hover_motion.duration);
    leaf->state.hover = 0;
    CHECK(tkui_sdl_app_motion_update(leaf, (uint32_t)tkui_sdl_ticks()));
    tkui_sdl_app_dispatch_begin(app);
    tkui_window_destroy(window);
    CHECK(leaf->state.dead && !leaf->state.hover_motion.duration &&
          !leaf->state.press_motion.duration && !leaf->state.hover_motion.target);
    tkui_sdl_app_dispatch_end(app, TKUI_OK);
    app->state.animate_controls = saved_animations;
    app->state.high_contrast = saved_hc;
}

/** @brief One-time failures of the internal measurement adapter. */
typedef struct failed_measure
{
    int fail;
    int invalid;
    int calls;
} failed_measure;

/**
 * @brief Initiates an error or incorrect size to check the public boundaries of the transaction.
 * @param widget Borrowed sheet without children; not NULL.
 * @param available_width -1 for width or a non-negative physical width of the height-pass.
 * @param vertical Zero for width, one for height.
 * @param extent Required output; 10 for success, -1 for one false result.
 * @param context Borrowed failed_measure on the stack; not NULL.
 * @return MEMORY for one-time failure, otherwise OK; increases calls, public code does not call.
 */
static tkui_status measure_failure(
    const tkui_widget *widget, int available_width, int vertical, int *extent, void *context)
{
    failed_measure *failure = (failed_measure *)context;
    ++failure->calls;
    CHECK(!widget->state.first_child && (vertical ? available_width >= 0 : available_width == -1));
    if (failure->fail)
    {
        failure->fail = 0;
        return TKUI_ERROR_MEMORY;
    }
    *extent = failure->invalid ? -1 : 10;
    failure->invalid = 0;
    return TKUI_OK;
}

/**
 * @brief Checks the nested update packages, one pass measurement and retest after failure.
 * @param app Borrowed UI thread application without live windows; not NULL.
 * @return Returns nothing; the created windows are closed, the measurement context is not retained.
 */
static void test_update_batches(tkui_app *app)
{
    tkui_window *window = tkui_window_create_utf8(app, "update batch", 200, 140);
    tkui_widget *root, *leaf;
    tkui_layout layout;
    failed_measure measure = { 0 };
    tkui_core_rect before;
    CHECK(window);
    if (!window)
    {
        return;
    }
    root = tkui_window_root(window);
    leaf = tkui_spacer(root);
    CHECK(leaf);
    if (!leaf)
    {
        tkui_window_destroy(window);
        return;
    }
    leaf->measure = measure_failure;
    leaf->measure_context = &measure;
    tkui_window_update_layout(window);
    CHECK(tkui_app_last_status(app) == TKUI_OK && measure.calls == 2);
    measure.calls = 0;
    CHECK(tkui_window_begin_update(NULL) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_window_end_update(NULL) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_window_begin_update(root) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_window_end_update(root) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_window_end_update(window) == TKUI_ERROR_ARGUMENT);
    tkui_test_fail_allocations_after(0);
    CHECK(tkui_window_begin_update(window) == TKUI_OK);
    CHECK(tkui_window_end_update(window) == TKUI_OK);
    tkui_test_reset_allocations();
    CHECK(!measure.calls && !window->state.layout_pending);
    window->state.update_depth = UINT_MAX;
    CHECK(tkui_window_begin_update(window) == TKUI_ERROR_ARGUMENT);
    CHECK(window->state.update_depth == UINT_MAX);
    window->state.update_depth = 0;
    before = leaf->state.layout_bounds;
    CHECK(tkui_window_begin_update(window) == TKUI_OK);
    CHECK(tkui_window_begin_update(window) == TKUI_OK);
    layout = tkui_get_layout(leaf);
    /* Keep AUTO so that the measurement adapter participates in both axes of the passage. */
    layout.min_width = 55;
    layout.min_height = 25;
    CHECK(tkui_set_layout(leaf, &layout) == TKUI_OK);
    tkui_set_visible(leaf, 0);
    CHECK(!tkui_get_visible(leaf));
    tkui_set_visible(leaf, 1);
    tkui_set_enabled(leaf, 0);
    CHECK(!tkui_get_enabled(leaf));
    tkui_set_enabled(leaf, 1);
    CHECK(tkui_spacer(root));
    tkui_window_update_layout(window);
    CHECK(tkui_app_last_status(app) == TKUI_OK && !measure.calls);
    CHECK(leaf->state.layout_bounds.right == before.right &&
          leaf->state.layout_bounds.bottom == before.bottom);
    CHECK(tkui_window_end_update(window) == TKUI_OK && !measure.calls);
    CHECK(window->state.layout_pending && window->state.update_depth == 1);
    tkui_window_show(window);
    CHECK(tkui_app_last_status(app) == TKUI_ERROR_ARGUMENT && !window->state.visible);
    CHECK(tkui_app_run(app) == -1 && tkui_app_last_status(app) == TKUI_ERROR_ARGUMENT);
    {
        tkui_app *peer = tkui_app_create();
        CHECK(peer);
        if (peer)
        {
            CHECK(tkui_app_run(peer) == -1 && tkui_app_last_status(peer) == TKUI_ERROR_ARGUMENT);
            tkui_app_destroy(peer);
        }
    }
    CHECK(tkui_window_end_update(window) == TKUI_OK && measure.calls == 2);
    CHECK(!window->state.layout_pending && !window->state.update_depth);
    CHECK(leaf->state.layout_bounds.right - leaf->state.layout_bounds.left >=
          tkui_sdl_app_px(window, 55));
    CHECK(leaf->state.layout_bounds.bottom - leaf->state.layout_bounds.top >=
          tkui_sdl_app_px(window, 25));
    CHECK(tkui_window_begin_update(window) == TKUI_OK);
    layout.min_width = 60;
    CHECK(tkui_set_layout(leaf, &layout) == TKUI_OK);
    measure.fail = 1;
    CHECK(tkui_window_end_update(window) == TKUI_ERROR_MEMORY);
    CHECK(!window->state.update_depth && window->state.layout_pending);
    CHECK(tkui_get_layout(leaf).min_width == 60);
    tkui_window_update_layout(window);
    CHECK(tkui_app_last_status(app) == TKUI_OK && !window->state.layout_pending);
    measure.calls = 0;
    CHECK(tkui_window_begin_update(window) == TKUI_OK);
    CHECK(tkui_window_begin_update(window) == TKUI_OK);
    layout.min_width = 70;
    CHECK(tkui_set_layout(leaf, &layout) == TKUI_OK && !measure.calls);
    tkui_window_destroy(window);
    CHECK(!measure.calls && window->state.dead);
    CHECK(tkui_window_begin_update(window) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_window_end_update(window) == TKUI_ERROR_ARGUMENT);
}

/**
 * @brief Checks the reversal of changes and the repeat of a deferred measurement in the window cycle.
 * @param app Borrowed UI thread application without live windows; not NULL.
 * @return Returns nothing; test sheet/window is deleted, context is not retained.
 */
static void test_measure_failures(tkui_app *app)
{
    tkui_window *window = tkui_window_create_utf8(app, "measure failures", 120, 90);
    tkui_widget *root, *leaf;
    tkui_layout layout, previous;
    tkui_style style = { 0 };
    failed_measure failure = { 0 };
    tkui_widget_id last_id;
    size_t owned;
    SDL_Event quit = { 0 };
    CHECK(window);
    if (!window)
    {
        return;
    }
    root = tkui_window_root(window);
    leaf = tkui_spacer(root);
    CHECK(leaf);
    if (!leaf)
    {
        tkui_window_destroy(window);
        return;
    }
    leaf->measure = measure_failure;
    leaf->measure_context = &failure;
    previous = tkui_get_layout(root);
    layout = previous;
    layout.padding = 5;
    failure.fail = 1;
    CHECK(tkui_set_layout(root, &layout) == TKUI_ERROR_MEMORY);
    CHECK(tkui_get_layout(root).padding == previous.padding);
    style.override_mask = TKUI_STYLE_PADDING;
    style.padding = 3;
    failure.fail = 1;
    CHECK(tkui_set_style(root, &style) == TKUI_ERROR_MEMORY);
    CHECK(!tkui_get_style(root).override_mask);
    owned = tkui_test_live_allocations();
    last_id = app->state.last_widget_id;
    failure.fail = 1;
    CHECK(!tkui_row_layout(root) && tkui_app_last_status(app) == TKUI_ERROR_MEMORY);
    CHECK(app->state.last_widget_id == last_id && tkui_test_live_allocations() == owned);
    CHECK(root->state.first_child == leaf && root->state.last_child == leaf && !leaf->state.next);
    failure.invalid = 1;
    CHECK(tkui_sdl_app_layout(window) == TKUI_ERROR_FORMAT);
    CHECK(tkui_sdl_app_layout(window) == TKUI_OK);
    failure.fail = 1;
    tkui_window_update_layout(window);
    CHECK(tkui_app_last_status(app) == TKUI_ERROR_MEMORY && !window->state.dead);
    tkui_window_update_layout(window);
    CHECK(tkui_app_last_status(app) == TKUI_OK);
    tkui_window_show(window);
    quit.type = SDL_EVENT_QUIT;
    CHECK(SDL_PushEvent(&quit));
    /* For an already placed window, the repeat is only needed after the request of a new geometry. */
    failure.fail = 1;
    tkui_window_update_layout(window);
    CHECK(tkui_app_last_status(app) == TKUI_ERROR_MEMORY && window->state.layout_pending);
    failure.fail = 1;
    CHECK(tkui_app_run(app) == -1 && tkui_app_last_status(app) == TKUI_ERROR_MEMORY);
    CHECK(!window->state.dead && window->state.layout_pending);
    CHECK(tkui_app_run(app) == 0 && tkui_app_last_status(app) == TKUI_OK);
    tkui_window_destroy(window);
}

/** @brief The context of checking the deep tree and releasing its handlers. */
typedef struct tree_context
{
    tkui_app *app;
    tkui_window *window;
    tkui_widget *leaf;
    tkui_widget_id leaf_id;
    int destroyed;
    int calls;
} tree_context;

/**
 * @brief Considers the release of the node context after the entire tree is deleted.
 * @param context Borrowed tree_context on the stack; not NULL.
 * @return Returns nothing; the dead ID search does not read the released nodes.
 */
static void tree_destroy(void *context)
{
    tree_context *tree = (tree_context *)context;
    ++tree->destroyed;
    CHECK(tree->window->state.dead && !tree->window->state.first_child);
    CHECK(!tkui_app_find_widget(tree->app, tree->leaf_id));
}

/**
 * @brief Removes the deep tree from CLOSE, verifying that all nodes are immediately unavailable.
 * @param event Borrowed classic CLOSE; not NULL.
 * @param context Borrowed tree_context on the stack; not NULL.
 * @return Returns nothing; leave memory is held until callback exits.
 */
static void tree_close(tkui_event *event, void *context)
{
    tree_context *tree = (tree_context *)context;
    ++tree->calls;
    CHECK(event->type == TKUI_CLOSE && event->source == tree->window);
    tkui_window_destroy(tree->window);
    CHECK(tree->leaf->state.dead && !tree->destroyed);
    CHECK(tkui_get_kind(tree->leaf) == TKUI_KIND_INVALID);
    CHECK(tkui_get_id(tree->leaf) == TKUI_WIDGET_ID_NONE);
    CHECK(!tkui_app_find_widget(tree->app, tree->leaf_id));
}

/**
 * @brief Checks public containers, ID, OOM, and non-recursive deletion of branched tree.
 * @param app Borrowed UI thread application without live windows; not NULL.
 * @return Returns nothing; closes the created window, TUI memory returns to baseline.
 */
static void test_tree(tkui_app *app)
{
    tree_context tree = { 0 };
    tkui_widget *root, *row, *spacer, *node;
    tkui_widget_id last;
    size_t owned;
    int index, nodes = 0;
    SDL_Event close = { 0 };
    tree.app = app;
    tree.window = tkui_window_create_utf8(app, "tree window", 100, 80);
    CHECK(tree.window);
    if (!tree.window)
    {
        return;
    }
    root = tkui_window_root(tree.window);
#ifndef TACTIK_SDL_APP_TEXT
    /* The minimal C99 backend reports no text path before publishing the node. */
    CHECK(!tkui_progress_bar(root, 35) && tkui_app_last_status(app) == TKUI_ERROR_UNSUPPORTED);
    CHECK(!tkui_progress_spinner(root, 35) && tkui_app_last_status(app) == TKUI_ERROR_UNSUPPORTED);
    CHECK(!tkui_spinner(root) && tkui_app_last_status(app) == TKUI_ERROR_UNSUPPORTED);
    CHECK(!tkui_slider(root, 35) && tkui_app_last_status(app) == TKUI_ERROR_UNSUPPORTED);
    CHECK(!tkui_picture_box(root) && tkui_app_last_status(app) == TKUI_ERROR_UNSUPPORTED);
    CHECK(!tkui_gif_animation(root) && tkui_app_last_status(app) == TKUI_ERROR_UNSUPPORTED);
    CHECK(!tkui_tree_view(root) && tkui_app_last_status(app) == TKUI_ERROR_UNSUPPORTED);
    CHECK(!tkui_breadcrumb_bar(root) && tkui_app_last_status(app) == TKUI_ERROR_UNSUPPORTED);
    /* Fields also require a text backend before publishing any ID. */
    CHECK(!tkui_date_picker(root) && tkui_app_last_status(app) == TKUI_ERROR_UNSUPPORTED);
    CHECK(!tkui_calendar_date_picker(root) && tkui_app_last_status(app) == TKUI_ERROR_UNSUPPORTED);
    CHECK(!tkui_time_picker(root) && tkui_app_last_status(app) == TKUI_ERROR_UNSUPPORTED);
    CHECK(!tkui_calendar(root) && tkui_app_last_status(app) == TKUI_ERROR_UNSUPPORTED);
    CHECK(!tkui_tab_view(root) && tkui_app_last_status(app) == TKUI_ERROR_UNSUPPORTED);
    CHECK(!tkui_tool_bar(root) && tkui_app_last_status(app) == TKUI_ERROR_UNSUPPORTED);
    CHECK(tkui_tree_view_add_item_utf8(root, -1, "wrong kind", NULL) == -1 &&
          tkui_app_last_status(app) == TKUI_ERROR_ARGUMENT);
#endif
    owned = tkui_test_live_allocations();
    last = app->state.last_widget_id;
    tkui_test_fail_allocations_after(0);
    CHECK(!tkui_column_layout(root));
    tkui_test_reset_allocations();
    CHECK(tkui_app_last_status(app) == TKUI_ERROR_MEMORY);
    CHECK(app->state.last_widget_id == last && !root->state.first_child);
    CHECK(tkui_test_live_allocations() == owned);
    row = tkui_row_layout(tree.window);
    spacer = tkui_spacer(row);
    CHECK(row && spacer && row->state.parent == root && spacer->state.layout.grow == 1);
    CHECK(tkui_get_kind(row) == TKUI_ROW_LAYOUT && tkui_get_kind(spacer) == TKUI_SPACER);
    CHECK(!tkui_row_layout(spacer) && tkui_app_last_status(app) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_get_id(row) != tkui_get_id(spacer));
    CHECK(tkui_on_event(root, tree_close, &tree, tree_destroy) == TKUI_OK);
    ++nodes;
    node = row;
    for (index = 0; index < 1024; ++index)
    {
        tkui_widget *child = index % 2 ? tkui_row_layout(node) : tkui_column_layout(node);
        CHECK(child);
        if (!child)
        {
            break;
        }
        node = child;
        CHECK(tkui_on_event(node, tree_close, &tree, tree_destroy) == TKUI_OK);
        ++nodes;
    }
    tree.leaf = node;
    tree.leaf_id = tkui_get_id(node);
    CHECK(tkui_find_widget(row, tree.leaf_id) == node);
    CHECK(tkui_find_widget(spacer, tree.leaf_id) == NULL && tkui_app_last_status(app) == TKUI_OK);
    CHECK(tkui_app_find_widget(app, tree.leaf_id) == node);
    CHECK(!tkui_find_widget(root, 0) && tkui_app_last_status(app) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_on_event(tree.window, tree_close, &tree, tree_destroy) == TKUI_OK);
    ++nodes;
    close.type = SDL_EVENT_WINDOW_CLOSE_REQUESTED;
    close.window.windowID = SDL_GetWindowID(find_window("tree window"));
    CHECK(SDL_PushEvent(&close));
    CHECK(tkui_app_run(app) == 0);
    CHECK(tree.calls == 1 && tree.destroyed == nodes);
    CHECK(!tkui_app_find_widget(app, tree.leaf_id) && tkui_app_last_status(app) == TKUI_OK);
    /* Only the window write remains; all child nodes and binding are released. */
    CHECK(tkui_test_live_allocations() + 3 == owned);
}

/** @brief The context of the external runner that checks the prohibition of the nested public run. */
typedef struct nested_loop
{
    tkui_app_state state;
    tkui_app *app;
    int calls;
} nested_loop;

/**
 * @brief Keeps the external runner until the only prepare.
 * @param context Borrowed nested_loop; not NULL, not changed.
 * @return 1; completion performs prepare via quit.
 */
static int nested_pending(void *context)
{
    (void)context;
    return 1;
}

/**
 * @brief Checks the failure of the nested run before entering the callbacks and ends the external loop.
 * @param context Borrowed nested_loop; not NULL.
 * @param now The unused SDL time in milliseconds.
 * @param deadline Unused mandatory timeout, no waiting will be.
 * @return OK; violations are taken into account by CHECK, the state of the public application is preserved.
 */
static tkui_status nested_prepare(void *context, uint64_t now, uint64_t *deadline)
{
    nested_loop *loop = (nested_loop *)context;
    (void)now;
    (void)deadline;
    ++loop->calls;
    CHECK(tkui_app_run(loop->app) == -1);
    CHECK(tkui_app_last_status(loop->app) == TKUI_ERROR_ARGUMENT);
    CHECK(!loop->app->state.running && !loop->app->run_entered);
    tkui_app_loop_quit(&loop->state, 0, 0);
    return TKUI_OK;
}

/**
 * @brief Rejects unexpected handler call after quit in prepare.
 * @param context Unused borrowed nested_loop.
 * @param event An unused borrowed SDL event snapshot.
 * @return PLATFORM; the default test does not call the handler.
 */
static tkui_status nested_event(void *context, const tkui_sdl_event *event)
{
    (void)context;
    (void)event;
    CHECK(0);
    return TKUI_ERROR_PLATFORM;
}

/**
 * @brief Converges DIP with different content scale/pixel density without changing desktop settings.
 * @return Returns nothing; false/unrepresentable values retain output.
 */
static void test_units(void)
{
    tkui_sdl_size size = { 640, 480, 640, 480, 1.5f };
    int width = 17, height = 23;
    CHECK(tkui_sdl_app_window_units(&size, 320, 200, &width, &height) && width == 480 &&
          height == 300);
    size.pixel_width = 1280;
    size.pixel_height = 960;
    size.display_scale = 2;
    CHECK(tkui_sdl_app_window_units(&size, 320, 200, &width, &height) && width == 320 &&
          height == 200);
    size.pixel_height = 1440;
    size.display_scale = 1.5f;
    CHECK(tkui_sdl_app_window_units(&size, 320, 200, &width, &height) && width == 240 &&
          height == 100);
    size.pixel_width = 640;
    size.pixel_height = 480;
    size.display_scale = 1.25f;
    CHECK(tkui_sdl_app_window_units(&size, 101, 57, &width, &height) && width == 126 &&
          height == 71);
    width = 17;
    height = 23;
    CHECK(!tkui_sdl_app_window_units(NULL, 100, 100, &width, &height));
    CHECK(!tkui_sdl_app_window_units(&size, 0, 100, &width, &height));
    CHECK(!tkui_sdl_app_window_units(&size, 16001, 100, &width, &height));
    CHECK(!tkui_sdl_app_window_units(&size, 100, 100, &width, &width));
    size.display_scale = NAN;
    CHECK(!tkui_sdl_app_window_units(&size, 100, 100, &width, &height));
    size.display_scale = INFINITY;
    CHECK(!tkui_sdl_app_window_units(&size, 100, 100, &width, &height));
    CHECK(width == 17 && height == 23);
    size.pixel_width = 1280;
    size.pixel_height = 960;
    size.display_scale = 2;
    CHECK(tkui_sdl_app_client_dip(&size, &width, &height) && width == 640 && height == 480);
    size.pixel_height = 1440;
    size.display_scale = 1.5f;
    CHECK(tkui_sdl_app_client_dip(&size, &width, &height) && width == 853 && height == 960);
    size.pixel_width = 126;
    size.pixel_height = 71;
    size.display_scale = 1.25f;
    CHECK(tkui_sdl_app_client_dip(&size, &width, &height) && width == 101 && height == 57);
    size.pixel_width = 0;
    size.pixel_height = 0;
    CHECK(tkui_sdl_app_client_dip(&size, &width, &height) && !width && !height);
    width = 17;
    height = 23;
    CHECK(!tkui_sdl_app_client_dip(NULL, &width, &height));
    CHECK(!tkui_sdl_app_client_dip(&size, &width, &width));
    size.display_scale = NAN;
    CHECK(!tkui_sdl_app_client_dip(&size, &width, &height));
    size.display_scale = INFINITY;
    CHECK(!tkui_sdl_app_client_dip(&size, &width, &height));
    size.display_scale = 1;
    size.pixel_width = -1;
    CHECK(!tkui_sdl_app_client_dip(&size, &width, &height));
    CHECK(width == 17 && height == 23);
}

/**
 * @brief Checks DIP boundary translations for fractional scale and axis density mismatch.
 * @return Returns nothing; the test does not refer to the SDK and checks the atomicity of the output.
 */
static void test_limit_units(void)
{
    tkui_sdl_size size = { 640, 480, 1280, 1440, 1.5f };
    tkui_window_limits limits = { 100, 80, 300, 0 }, mapped = { 17, 23, 31, 47 };
    CHECK(tkui_sdl_app_limits_units(&size, &limits, &mapped));
    CHECK(mapped.min_width == 75 && mapped.min_height == 40 && mapped.max_width == 225 &&
          mapped.max_height == 0);
    limits.min_width = 0;
    limits.min_height = 1;
    limits.max_width = 0;
    limits.max_height = 1;
    CHECK(tkui_sdl_app_limits_units(&size, &limits, &limits));
    CHECK(limits.min_width == 0 && limits.min_height == 1 && limits.max_width == 0 &&
          limits.max_height == 1);
    limits.max_width = 16001;
    CHECK(!tkui_sdl_app_limits_units(&size, &limits, &mapped));
    CHECK(!tkui_sdl_app_limits_units(NULL, &limits, &mapped));
    CHECK(!tkui_sdl_app_limits_units(&size, NULL, &mapped));
    CHECK(!tkui_sdl_app_limits_units(&size, &limits, NULL));
    CHECK(mapped.min_width == 75 && mapped.min_height == 40 && mapped.max_width == 225);
    memset(&limits, 0, sizeof(limits));
    size.pixel_width = 0;
    CHECK(tkui_sdl_app_limits_units(&size, &limits, &mapped));
    CHECK(!mapped.min_width && !mapped.min_height && !mapped.max_width && !mapped.max_height);
    limits.max_height = 100;
    CHECK(!tkui_sdl_app_limits_units(&size, &limits, &mapped));
    CHECK(!mapped.max_height);
}

/**
 * @brief Finds the SDK window by independently copied header.
 * @param title Borrowed UTF-8 header with zero; not NULL, unique among test windows.
 * @return Borrowed SDL_Window or NULL; the SDL list array is always released.
 */
static SDL_Window *find_window(const char *title)
{
    int count = 0, index;
    SDL_Window **windows = SDL_GetWindows(&count);
    SDL_Window *found = NULL;
    for (index = 0; windows && index < count; ++index)
    {
        if (strcmp(SDL_GetWindowTitle(windows[index]), title) == 0)
        {
            found = windows[index];
        }
    }
    SDL_free(windows);
    return found;
}

/**
 * @brief Checks for four own stages of window failure and no publication of root/ID.
 * @param app Borrowed application without windows; not NULL.
 * @return Returns nothing; each revocation returns the TUI allocations to the baseline.
 */
static void test_window_failures(tkui_app *app)
{
    size_t attempt, owned = tkui_test_live_allocations();
    CHECK(!tkui_window_create_utf8(app, "\xc0\xaf", 160, 96));
    CHECK(tkui_app_last_status(app) == TKUI_ERROR_ARGUMENT);
    CHECK(!tkui_window_create_utf8(app, "invalid", 0, 96));
    CHECK(tkui_app_last_status(app) == TKUI_ERROR_ARGUMENT);
    for (attempt = 0; attempt < 4; ++attempt)
    {
        tkui_test_fail_allocations_after(attempt);
        CHECK(tkui_window_create_utf8(app, "OOM window", 160, 96) == NULL);
        tkui_test_reset_allocations();
        CHECK(tkui_app_last_status(app) == TKUI_ERROR_MEMORY);
        CHECK(!app->state.windows && !app->state.last_widget_id && !app->busy);
        CHECK(tkui_test_live_allocations() == owned);
        CHECK(find_window("OOM window") == NULL);
    }
}

/** @brief Borrowings remain alive until the workflow joins. */
typedef struct worker_context
{
    tkui_app *app;
    tkui_window *window;
} worker_context;

/**
 * @brief Tests the failure of the workflow for windows, frames, and trees without changing the UI state.
 * @param context Borrowed worker_context before join; not NULL.
 * @return 0 if failures are expected, otherwise 1; does not write the overall failures or UI state.
 */
static int SDLCALL wrong_thread(void *context)
{
    worker_context *worker = (worker_context *)context;
    int width = 17, height = 23;
    if (tkui_app_create() != NULL)
    {
        return 1;
    }
    if (tkui_app_last_status(worker->app) != TKUI_ERROR_THREAD)
    {
        return 1;
    }
    if (tkui_window_create_utf8(worker->app, "worker", 10, 10) != NULL)
    {
        return 1;
    }
    if (tkui_app_set_preset(worker->app, TKUI_THEME_GOLD, TKUI_THEME_MODE_DARK) !=
        TKUI_ERROR_THREAD)
    {
        return 1;
    }
    if (tkui_window_root(worker->window) != NULL || tkui_app_run(worker->app) != -1)
    {
        return 1;
    }
    if (tkui_window_close(worker->window) != TKUI_ERROR_THREAD)
    {
        return 1;
    }
    if (tkui_window_set_flags(worker->window, 7) != TKUI_ERROR_THREAD ||
        tkui_window_get_flags(worker->window) != 0)
    {
        return 1;
    }
    if (tkui_window_set_client_size(worker->window, 100, 80) != TKUI_ERROR_THREAD ||
        tkui_window_get_client_size(worker->window, &width, &height) != TKUI_ERROR_THREAD ||
        width != 17 || height != 23)
    {
        return 1;
    }
    if (tkui_window_set_size_limits(worker->window, 0, 0, 0, 0) != TKUI_ERROR_THREAD ||
        tkui_window_get_size_limits(worker->window, &width, &height, &width, &height) !=
            TKUI_ERROR_THREAD ||
        width != 17 || height != 23)
    {
        return 1;
    }
    if (tkui_window_begin_update(worker->window) != TKUI_ERROR_THREAD ||
        tkui_window_end_update(worker->window) != TKUI_ERROR_THREAD)
    {
        return 1;
    }
    tkui_window_update_layout(worker->window);
    if (tkui_on_event(worker->window, NULL, NULL, NULL) != TKUI_ERROR_THREAD ||
        tkui_on_event_utf8(worker->window, NULL, NULL, NULL) != TKUI_ERROR_THREAD)
    {
        return 1;
    }
    if (tkui_set_style(worker->window, NULL) != TKUI_ERROR_THREAD ||
        tkui_set_layout(worker->window, NULL) != TKUI_ERROR_THREAD ||
        tkui_get_visible(worker->window) || tkui_get_enabled(worker->window))
    {
        return 1;
    }
    if (tkui_set_style_utf8(worker->window, NULL) != TKUI_ERROR_THREAD ||
        tkui_app_set_theme_utf8(worker->app, NULL) != TKUI_ERROR_THREAD)
    {
        return 1;
    }
    tkui_set_visible(worker->window, 0);
    tkui_set_enabled(worker->window, 0);
    tkui_window_show(worker->window);
    tkui_window_destroy(worker->window);
    tkui_app_quit(worker->app, 99);
    tkui_app_destroy(worker->app);
    return 0;
}

/**
 * @brief Places an independent request to close the SDK window in the current queue.
 * @param window Borrowed SDL live window; not NULL.
 * @return Returns nothing; closure is performed by a public app loop.
 */
static void push_close(SDL_Window *window)
{
    SDL_Event event;
    memset(&event, 0, sizeof(event));
    event.type = SDL_EVENT_WINDOW_CLOSE_REQUESTED;
    event.window.windowID = SDL_GetWindowID(window);
    CHECK(SDL_PushEvent(&event));
}

/** @brief Borrowing the synchronous SDK callback check in SDL pump. */
typedef struct pump_context
{
    tkui_app *app;
    tkui_window *window;
    SDL_Window *native;
    tkui_widget *bar;
    int calls;
} pump_context;

#if defined(_WIN32) && defined(TACTIK_SDL_APP_TEXT)
/**
 * @brief Counts the color of the represented pixel from the current window surface.
 * @param native Borrowing SDL window in UI thread, not NULL.
 * @param x The coordinate of the left edge in physical pixels.
 * @param y The coordinate from the top edge in physical pixels.
 * @return Color 0xRRGGBB or UINT32_MAX when there is an error in receiving or reading the surface.
 */
static uint32_t presented_color(SDL_Window *native, int x, int y)
{
    SDL_Surface *surface = SDL_GetWindowSurface(native);
    Uint8 red, green, blue;
    if (!surface || !SDL_ReadSurfacePixel(surface, x, y, &red, &green, &blue, NULL))
    {
        return UINT32_MAX;
    }
    return ((uint32_t)red << 16) | ((uint32_t)green << 8) | blue;
}

/**
 * @brief Checks the position and pattern of the bottom bar at two steps of one resize.
 * @param pump Borrowing the displayed Windows window and its bar in the UI thread, not NULL.
 * @return Returns nothing; errors are accounted for until the system loop is exited.
 */
static void check_live_layout(pump_context *pump)
{
    HWND handle = SDL_GetPointerProperty(
        SDL_GetWindowProperties(pump->native), SDL_PROP_WINDOW_WIN32_HWND_POINTER, NULL);
    tkui_core_rect bounds = pump->bar->state.layout_bounds;
    int x = (bounds.left + bounds.right) / 2;
    int y = (bounds.top + bounds.bottom) / 2;
    /* A shift greater than the height of the strip leaves it at its former center in the background at any DPI. */
    int offset = bounds.bottom - bounds.top + 16;
    uint32_t color = presented_color(pump->native, x, y);
    RECT outer, original_client;
    int step;
    CHECK(color != UINT32_MAX && color != pump->app->state.effective_theme.background);
    if (!handle || !GetWindowRect(handle, &outer) || !GetClientRect(handle, &original_client))
    {
        CHECK(0);
        return;
    }

    /* The external SDL pump is still on the stack: the RESIZED/EXPOSED queue is not being serviced by the test. */
    SendMessageW(handle, WM_ENTERSIZEMOVE, 0, 0);
    for (step = 2; step >= 1; --step)
    {
        RECT client;
        int dx, dy;
        CHECK(SetWindowPos(handle,
                           NULL,
                           0,
                           0,
                           outer.right - outer.left + step * offset,
                           outer.bottom - outer.top + step * offset,
                           SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE));
        if (!GetClientRect(handle, &client))
        {
            CHECK(0);
            break;
        }
        dx = client.right - original_client.right;
        dy = client.bottom - original_client.bottom;
        CHECK(dx == step * offset && dy == step * offset);
        CHECK(pump->bar->state.layout_bounds.right == bounds.right + dx);
        CHECK(pump->bar->state.layout_bounds.top == bounds.top + dy);
        CHECK(presented_color(pump->native, x, y + dy) == color);
        CHECK(presented_color(pump->native, x, y) == pump->app->state.effective_theme.background);
    }
    SendMessageW(handle, WM_EXITSIZEMOVE, 0, 0);
}
#endif

/**
 * @brief Checks Windows synchronous layout and prevents nested changes while waiting for SDL.
 * @param context Borrowed pump_context on the UI thread stack; not NULL.
 * @return Returns nothing; the window and the application are preserved until the queue is delivered.
 */
static void SDLCALL pump_callback(void *context)
{
    pump_context *pump = (pump_context *)context;
    tkui_app *nested = tkui_app_create();
    ++pump->calls;
    CHECK(!nested);
    if (nested)
    {
        tkui_app_destroy(nested);
    }
    CHECK(tkui_set_text_utf8(pump->window, "SDK reentry") == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_window_close(pump->window) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_window_set_client_size(pump->window, 100, 80) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_window_set_size_limits(pump->window, 0, 0, 0, 0) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_window_begin_update(pump->window) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_window_end_update(pump->window) == TKUI_ERROR_ARGUMENT);
    tkui_window_update_layout(pump->window);
    tkui_window_destroy(pump->window);
    CHECK(!pump->window->state.dead);
    tkui_app_destroy(pump->app);
    CHECK(!pump->app->state.destroying);
#if defined(_WIN32) && defined(TACTIK_SDL_APP_TEXT)
    if (pump->bar)
    {
        check_live_layout(pump);
    }
#endif
}

/**
 * @brief Puts the SDK callback in the UI thread queue without waiting for it to be executed.
 * @param context Borrowed pump_context on the UI thread stack; live until join and end of run.
 * @return 0 if successful, otherwise 1; SDL will call a callback inside the pump.
 */
static int SDLCALL queue_pump_callback(void *context)
{
    return SDL_RunOnMainThread(pump_callback, context, false) ? 0 : 1;
}

/**
 * @brief Waits for client size confirmation, without asking for window position confirmation.
 * @param window Borrowed live window of UI thread; not NULL.
 * @param width The expected DIP width, rounding to one unit allowed.
 * @param height The expected DIP height, rounding to the nearest unit allowed.
 * @return 1 if confirmed within two seconds, otherwise 0; event queue is preserved.
 */
static int wait_client_size(tkui_window *window, int width, int height)
{
    Uint64 deadline = SDL_GetTicks() + 2000;
    int actual_width, actual_height;
    /* SDL_SyncWindow on X11 also waits for a position that the window manager can change. */
    do
    {
        SDL_PumpEvents();
        if (tkui_window_get_client_size(window, &actual_width, &actual_height) != TKUI_OK)
        {
            return 0;
        }
        if (actual_width >= width - 1 && actual_width <= width + 1 && actual_height >= height - 1 &&
            actual_height <= height + 1)
        {
            return 1;
        }
        SDL_Delay(1);
    }
    while (SDL_GetTicks() < deadline);
    return 0;
}

/**
 * @brief Checks client DIPs, lack of getter allocations and SDK resize confirmation.
 * @param window Borrowed ordinary UI thread window; not NULL, remains displayed after verification.
 * @param native The corresponding SDL borrowed window; not NULL.
 * @return Returns nothing; the original client DIP size is restored without changing the OS settings.
 */
static void test_client_size(tkui_window *window, SDL_Window *native)
{
    tkui_app *app = window->state.app;
    tkui_sdl_size cached;
    int width = 17, height = 23, before_width, before_height, pixel_width, pixel_height;
    float scale;
    CHECK(tkui_window_get_client_size(NULL, &width, &height) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_window_get_client_size(window, NULL, &height) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_window_get_client_size(window, &width, NULL) == TKUI_ERROR_ARGUMENT);
    CHECK(width == 17 && height == 23);
    CHECK(tkui_window_get_client_size(window, &before_width, &before_height) == TKUI_OK);
    CHECK(tkui_window_set_client_size(window, 0, 100) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_window_set_client_size(window, 100, 16001) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_window_get_client_size(window, &width, &height) == TKUI_OK);
    CHECK(width == before_width && height == before_height);
    tkui_set_enabled(window, 0);
    tkui_test_fail_allocations_after(0);
    CHECK(tkui_window_set_client_size(window, 220, 140) == TKUI_OK);
    CHECK(tkui_window_get_client_size(window, &width, &height) == TKUI_OK);
    tkui_test_reset_allocations();
    tkui_set_enabled(window, 1);
    tkui_window_show(window);
    CHECK(wait_client_size(window, 220, 140));
    cached = window->size;
    CHECK(SDL_GetWindowSizeInPixels(native, &pixel_width, &pixel_height));
    scale = SDL_GetWindowDisplayScale(native);
    tkui_test_fail_allocations_after(0);
    CHECK(tkui_window_get_client_size(window, &width, &height) == TKUI_OK);
    tkui_test_reset_allocations();
    CHECK(width >= 219 && width <= 221 && height >= 139 && height <= 141);
    CHECK(width == (int)(pixel_width / (double)scale + 0.5));
    CHECK(height == (int)(pixel_height / (double)scale + 0.5));
    CHECK(window->size.pixel_width == cached.pixel_width &&
          window->size.pixel_height == cached.pixel_height &&
          window->size.display_scale == cached.display_scale);
    tkui_window_update_layout(window);
    CHECK(tkui_app_last_status(app) == TKUI_OK);
    CHECK(window->state.layout_bounds.right == pixel_width &&
          window->state.layout_bounds.bottom == pixel_height);
    CHECK(tkui_window_set_client_size(window, before_width, before_height) == TKUI_OK);
    CHECK(wait_client_size(window, before_width, before_height));
    tkui_window_update_layout(window);
    CHECK(tkui_app_last_status(app) == TKUI_OK);
}

/**
 * @brief Compares actual SDK boundaries with a single DIP state conversion.
 * @param window Borrowed live window of UI thread; not NULL.
 * @param native The corresponding SDL borrowed window; not NULL.
 * @return Returns nothing; records the differences without changing the size.
 */
static void check_native_limits(tkui_window *window, SDL_Window *native)
{
    tkui_sdl_size size;
    tkui_window_limits expected, actual;
    CHECK(tkui_sdl_window_size(window->native, &size) == TKUI_SDL_OK);
    CHECK(tkui_sdl_app_limits_units(&size, &window->state.window_limits, &expected));
    CHECK(SDL_GetWindowMinimumSize(native, &actual.min_width, &actual.min_height));
    CHECK(SDL_GetWindowMaximumSize(native, &actual.max_width, &actual.max_height));
    CHECK(actual.min_width == expected.min_width && actual.min_height == expected.min_height &&
          actual.max_width == expected.max_width && actual.max_height == expected.max_height);
}

/**
 * @brief Checks DIP restrictions, SDK tracking, non-intersecting substitutions and size recovery.
 * @param window Borrowed displayed normal UI thread window without children; not NULL.
 * @param native The corresponding borrowed SDK window; not NULL.
 * @return Returns nothing; removes the limits and returns the original client size.
 */
static void test_size_limits(tkui_window *window, SDL_Window *native)
{
    int min_width = 17, min_height = 23, max_width = 31, max_height = 47;
    int width, height, missing;
    CHECK(tkui_window_get_client_size(window, &width, &height) == TKUI_OK);
    CHECK(tkui_window_set_size_limits(NULL, 0, 0, 0, 0) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_window_get_size_limits(NULL, &min_width, &min_height, &max_width, &max_height) ==
          TKUI_ERROR_ARGUMENT);
    for (missing = 0; missing < 4; ++missing)
    {
        CHECK(tkui_window_get_size_limits(window,
                                          missing == 0 ? NULL : &min_width,
                                          missing == 1 ? NULL : &min_height,
                                          missing == 2 ? NULL : &max_width,
                                          missing == 3 ? NULL : &max_height) ==
              TKUI_ERROR_ARGUMENT);
        CHECK(min_width == 17 && min_height == 23 && max_width == 31 && max_height == 47);
    }
    tkui_test_fail_allocations_after(0);
    CHECK(tkui_window_set_size_limits(window, 200, 140, 320, 220) == TKUI_OK);
    CHECK(tkui_window_get_size_limits(window, &min_width, &min_height, &max_width, &max_height) ==
          TKUI_OK);
    tkui_test_reset_allocations();
    CHECK(min_width == 200 && min_height == 140 && max_width == 320 && max_height == 220);
    CHECK(wait_client_size(window, 200, 140));
    check_native_limits(window, native);
    CHECK(tkui_window_set_size_limits(window, -1, 0, 0, 0) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_window_set_size_limits(window, 321, 140, 320, 220) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_window_set_size_limits(window, 0, 0, 16001, 0) == TKUI_ERROR_ARGUMENT);
    CHECK(window->state.window_limits.min_width == 200 &&
          window->state.window_limits.max_width == 320);
    check_native_limits(window, native);
    CHECK(tkui_window_set_client_size(window, 500, 400) == TKUI_OK);
    CHECK(wait_client_size(window, 320, 220));
    /* The direct request SDK checks the same boundaries that limit user stretching. */
    CHECK(SDL_SetWindowSize(native, 1, 1));
    CHECK(wait_client_size(window, 200, 140));
    CHECK(tkui_window_set_size_limits(window, 180, 120, 180, 120) == TKUI_OK);
    CHECK(wait_client_size(window, 180, 120));
    CHECK(tkui_window_set_size_limits(window, 400, 260, 500, 300) == TKUI_OK);
    CHECK(wait_client_size(window, 400, 260));
    check_native_limits(window, native);
    CHECK(SDL_SetWindowMaximumSize(native, 0, 0));
    CHECK(SDL_SetWindowMinimumSize(native, 0, 0));
    /* Refresh restores the DIP borders and does not lose DPI change due to reading size. */
    window->size.display_scale *= 1.5f;
    tkui_window_update_layout(window);
    CHECK(tkui_app_last_status(window->state.app) == TKUI_OK);
    check_native_limits(window, native);
    CHECK(tkui_window_set_size_limits(window, 0, 0, 0, 0) == TKUI_OK);
    CHECK(tkui_window_get_size_limits(window, &min_width, &min_height, &max_width, &max_height) ==
          TKUI_OK);
    CHECK(!min_width && !min_height && !max_width && !max_height);
    check_native_limits(window, native);
    CHECK(tkui_window_set_client_size(window, width, height) == TKUI_OK);
    CHECK(wait_client_size(window, width, height));
}

/**
 * @brief Tests the system cycle, live layout, and window drawing of two applications.
 * @param app Borrowed first application with live window; not NULL.
 * @param window Borrowing first window, saved after SDL_QUIT; not NULL.
 * @param native The corresponding SDK window; not NULL.
 * @return Returns nothing; the second attachment is deleted, the first window is closed through the queue.
 */
static void test_loop(tkui_app *app, tkui_window *window, SDL_Window *native)
{
    tkui_app *other = tkui_app_create();
    tkui_window *peer = other ? tkui_window_create_utf8(other, "peer app", 100, 80) : NULL;
    SDL_Window *peer_native = find_window("peer app");
    SDL_Surface *surface;
    SDL_Event quit;
    Uint8 red, green, blue, alpha;
    pump_context pump = { other, peer, peer_native, NULL, 0 };
    SDL_Thread *pump_thread;
    int queued = 1;
    CHECK(other != NULL && peer != NULL && peer_native != NULL);
    if (!other || !peer || !peer_native)
    {
        tkui_app_destroy(other);
        return;
    }
    tkui_window_show(window);
    CHECK(tkui_app_last_status(app) == TKUI_OK);
#if defined(_WIN32) && defined(TACTIK_SDL_APP_TEXT)
    if (strcmp(SDL_GetCurrentVideoDriver(), "windows") == 0)
    {
        tkui_widget *root = tkui_window_root(peer);
        tkui_widget *space = tkui_spacer(root);
        tkui_layout layout = tkui_layout_default();
        /* The free height above the strip binds it to the bottom edge of the client area. */
        layout.grow = 1;
        CHECK(tkui_set_layout(space, &layout) == TKUI_OK);
        pump.bar = tkui_progress_bar(root, 100);
        CHECK(pump.bar);
        tkui_window_show(peer);
        CHECK(tkui_app_last_status(other) == TKUI_OK);
    }
#endif
    push_close(peer_native);
    memset(&quit, 0, sizeof(quit));
    quit.type = SDL_EVENT_QUIT;
    CHECK(SDL_PushEvent(&quit));
    pump_thread = SDL_CreateThread(queue_pump_callback, "queue-SDK-callback", &pump);
    CHECK(pump_thread);
    if (pump_thread)
    {
        SDL_WaitThread(pump_thread, &queued);
    }
    CHECK(!queued && !pump.calls);
    CHECK(tkui_app_run(app) == 0 && !window->state.dead && peer->state.dead);
    CHECK(pump.calls == 1);
    CHECK(tkui_window_root(peer) == NULL);
    CHECK(tkui_app_run(other) == 0);
    tkui_app_destroy(other);
    CHECK(SDL_WasInit(SDL_INIT_VIDEO) != 0);
    surface = SDL_GetWindowSurface(native);
    CHECK(surface != NULL);
    if (surface)
    {
        uint32_t expected = app->state.effective_theme.background;
        CHECK(SDL_ReadSurfacePixel(surface, 0, 0, &red, &green, &blue, &alpha));
        CHECK(red == ((expected >> 16) & 255) && green == ((expected >> 8) & 255) &&
              blue == (expected & 255));
    }
    tkui_set_enabled(window, 0);
    push_close(native);
    CHECK(SDL_PushEvent(&quit));
    CHECK(tkui_app_run(app) == 0 && !window->state.dead);
    tkui_set_enabled(window, 1);
    push_close(native);
    CHECK(tkui_app_run(app) == 0 && window->state.dead && !window->native && !window->canvas);
    CHECK(tkui_window_root(window) == NULL);
    tkui_window_destroy(window);
    CHECK(tkui_app_run(app) == 0);
}

/**
 * @brief Checks UTF-8 VALIDATING windows without text stack and snapshot invariance on writing.
 * @param event Borrowing event before return; VALIDATING text is not NULL.
 * @param context Borrowed int counter on the stack; not NULL.
 * @return Returns nothing; title changes, re-checking of the current host is rejected.
 */
static void base_validating(tkui_event_utf8 *event, void *context)
{
    CHECK(event->type == TKUI_VALIDATING && event->text && !strcmp(event->text, "old"));
    CHECK(tkui_set_text_utf8(event->source, "new") == TKUI_OK);
    CHECK(tkui_validate(event->source) == TKUI_ERROR_ARGUMENT);
    CHECK(event->text && !strcmp(event->text, "old"));
    ++*(int *)context;
}

/**
 * @brief Checks blank form, manual message and snapshot callback without font stack.
 * @param app Borrowed live application UI thread; not NULL.
 * @return Returns nothing; the temporary window closes with all messages/bindings.
 */
static void test_base_validation(tkui_app *app)
{
    tkui_window *window = tkui_window_create_utf8(app, "old", 160, 96);
    char message[16];
    wchar_t wide[16];
    int calls = 0;
    tkui_widget *invalid = window;
    CHECK(window);
    if (!window)
    {
        return;
    }
    tkui_test_fail_allocations_after(0);
    CHECK(tkui_validate_form(window, &invalid) == TKUI_OK && !invalid);
    tkui_test_reset_allocations();
    CHECK(tkui_set_validation_error_utf8(window, "\xd0\x96") == TKUI_OK);
    tkui_test_fail_allocations_after(0);
    CHECK(tkui_validate(window) == TKUI_ERROR_VALIDATION);
    CHECK(tkui_set_validation_error_utf8(window, "new") == TKUI_ERROR_MEMORY);
    CHECK(tkui_get_validation_error_utf8(window, message, sizeof(message)) == 3);
    CHECK(!strcmp(message, "\xd0\x96"));
    CHECK(tkui_get_validation_error(window, wide, 16) == 2 && !wcscmp(wide, L"\u0416"));
    tkui_test_reset_allocations();
    CHECK(tkui_on_event_utf8(window, base_validating, &calls, NULL) == TKUI_OK);
    CHECK(tkui_validate(window) == TKUI_ERROR_VALIDATION && calls == 1);
    CHECK(tkui_on_event_utf8(window, NULL, NULL, NULL) == TKUI_OK);
    CHECK(tkui_set_validation_error_utf8(window, NULL) == TKUI_OK);
    tkui_test_fail_allocations_after(0);
    CHECK(tkui_validate(window) == TKUI_OK && !tkui_has_validation_error(window));
    tkui_test_reset_allocations();
    CHECK(tkui_set_validation_error_utf8(window, "owned until close") == TKUI_OK);
    tkui_window_destroy(window);
}

/** @brief Incompetent with the reversal, recursive request and direct destroy scripts of CLOSE. */
typedef struct programmatic_close
{
    tkui_window *window;
    int calls, cancel, destroy;
} programmatic_close;

/**
 * @brief Checks the re-CLOSE and layout from the handler without losing SDK lifetime.
 * @param event Borrowing CLOSE before returning; not NULL.
 * @param context Borrowed programmatic_close on the stack; not NULL.
 * @return Returns nothing; undo and direct delete are specified by the script.
 */
static void programmatic_closing(tkui_event_utf8 *event, void *context)
{
    programmatic_close *value = (programmatic_close *)context;
    int calls = ++value->calls;
    CHECK(event->type == TKUI_CLOSE && event->source == value->window);
    CHECK(tkui_window_close(value->window) == TKUI_OK && value->calls == calls);
    tkui_window_update_layout(value->window);
    CHECK(tkui_app_last_status(value->window->state.app) == TKUI_OK);
    if (value->destroy)
    {
        tkui_window_destroy(value->window);
        CHECK(value->window->state.dead && value->window->native && value->window->close_pending);
    }
    event->cancel = value->cancel;
}

/**
 * @brief Checks the software CLOSE of hidden/disabled windows, canceling and closing from callback.
 * @param app Borrowed live application UI thread; not NULL.
 * @return Returns nothing; temporary windows are closed, the SDK is released until close returns.
 */
static void test_programmatic_close(tkui_app *app)
{
    programmatic_close value = { 0 };
    int scenario;
    CHECK(tkui_window_close(NULL) == TKUI_ERROR_ARGUMENT);
    tkui_window_update_layout(NULL);
    for (scenario = 0; scenario < 2; ++scenario)
    {
        value.window = tkui_window_create_utf8(app, "Programmatic close", 160, 96);
        value.calls = 0;
        value.cancel = 1;
        value.destroy = scenario;
        CHECK(value.window);
        if (!value.window)
        {
            continue;
        }
        CHECK(tkui_on_event_utf8(value.window, programmatic_closing, &value, NULL) == TKUI_OK);
        tkui_set_enabled(value.window, 0);
        tkui_test_fail_allocations_after(0);
        CHECK(tkui_window_close(value.window) == TKUI_OK);
        tkui_test_reset_allocations();
        CHECK(value.calls == 1 && !value.window->requesting_close);
        if (!scenario)
        {
            CHECK(!value.window->state.dead && value.window->native);
            value.cancel = 0;
            CHECK(tkui_window_close(value.window) == TKUI_OK && value.calls == 2);
        }
        CHECK(value.window->state.dead && !value.window->native && !value.window->close_pending);
        CHECK(tkui_window_close(value.window) == TKUI_ERROR_ARGUMENT);
        tkui_window_update_layout(value.window);
        CHECK(tkui_app_last_status(app) == TKUI_ERROR_ARGUMENT);
        tkui_window_destroy(value.window);
    }
}

/**
 * @brief Checks CRT main, ownership, software CLOSE/layout and basic validation.
 * @return 0 on success, otherwise 1; app/window/SDL references are released to the original baseline.
 */
int main(void)
{
    tkui_app *app;
    tkui_window *window;
    SDL_Window *native;
    SDL_Thread *thread;
    worker_context worker;
    tkui_theme theme, before;
    tkui_sdl_window *foreign = NULL;
    char title[] = "public \xd0\x96\xf0\x9f\x9a\x80";
    size_t baseline = tkui_test_live_allocations();
    int thread_result = -1;
    nested_loop nested = { 0 };
    const tkui_sdl_loop_ops nested_operations = {
        nested_pending, nested_prepare, nested_event, NULL, NULL
    };
    test_units();
    test_limit_units();
    tkui_app_destroy(NULL);
    CHECK(tkui_app_last_status(NULL) == TKUI_ERROR_ARGUMENT);
    tkui_test_fail_allocations_after(0);
    CHECK(tkui_app_create() == NULL);
    tkui_test_reset_allocations();
    CHECK(SDL_WasInit(SDL_INIT_VIDEO) == 0 && tkui_test_live_allocations() == baseline);
    app = tkui_app_create();
    CHECK(app != NULL);
    if (!app)
    {
        return 1;
    }
    CHECK(tkui_app_last_status(app) == TKUI_OK);
    CHECK(tkui_app_run(app) == 0);
    nested.app = app;
    CHECK(tkui_sdl_loop_run(&nested.state, &nested_operations, &nested) == 0);
    CHECK(nested.calls == 1);
    CHECK(tkui_app_run(app) == 0 && tkui_app_last_status(app) == TKUI_OK);
    tkui_app_quit(app, 99);
    CHECK(!app->state.quit_requested);
    test_window_failures(app);
    test_base_validation(app);
    test_programmatic_close(app);
    window = tkui_window_create_utf8(app, title, 160, 96);
    CHECK(window != NULL);
    if (!window)
    {
        tkui_app_destroy(app);
        return 1;
    }
    native = find_window(title);
    CHECK(native != NULL);
    title[0] = 'X';
    CHECK(window->text[0] == 'p');
    tkui_test_fail_allocations_after(0);
    CHECK(tkui_set_text_utf8(window, "changed") == TKUI_ERROR_MEMORY);
    tkui_test_reset_allocations();
    CHECK(window->text[0] == 'p');
    CHECK(tkui_set_text_utf8(window, "\xc0\xaf") == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_set_text_utf8(window, "new \xd0\x96\xf0\x9f\x9a\x80") == TKUI_OK);
    CHECK(!strcmp(SDL_GetWindowTitle(native), window->text));
    CHECK(tkui_get_text_utf8(window, NULL, 0) == strlen(window->text) + 1);
    tkui_test_fail_allocations_after(0);
    CHECK(tkui_set_text_utf8(window, window->text) == TKUI_OK);
    tkui_test_reset_allocations();
    CHECK(tkui_window_root(window) != NULL && window->state.id != 0);
    CHECK(window->state.first_child->state.kind == TKUI_COLUMN_LAYOUT);
    CHECK(window->state.first_child->state.id != window->state.id);
    tkui_theme_dark(&theme);
    CHECK(tkui_app_set_theme(app, &theme) == TKUI_OK && !app->state.theme_uses_preset);
    before = tkui_app_theme(app);
    theme.font_size = 0;
    CHECK(tkui_app_set_theme(app, &theme) == TKUI_ERROR_ARGUMENT);
    theme = tkui_app_theme(app);
    CHECK(theme.background == before.background && theme.font_size == before.font_size);
    CHECK(tkui_app_set_preset(app, TKUI_THEME_GOLD, TKUI_THEME_MODE_DARK) == TKUI_OK);
    app->state.dispatch_depth = 1;
    tkui_app_destroy(app);
    CHECK(tkui_app_last_status(app) == TKUI_ERROR_ARGUMENT && !app->state.destroying);
    app->state.dispatch_depth = 0;
    CHECK(tkui_app_set_preset(app, TKUI_THEME_GOLD, TKUI_THEME_MODE_DARK) == TKUI_OK);
    worker.app = app;
    worker.window = window;
    thread = SDL_CreateThread(wrong_thread, "public-app-worker", &worker);
    CHECK(thread != NULL);
    if (thread)
    {
        SDL_WaitThread(thread, &thread_result);
        CHECK(thread_result == 0);
        CHECK(tkui_app_last_status(app) == TKUI_OK && !window->state.dead && window->state.enabled);
    }
    if (native)
    {
        test_client_size(window, native);
        test_size_limits(window, native);
        test_loop(app, window, native);
    }
    test_bindings(app);
    test_tree(app);
    test_layout(app);
    test_theme_events(app);
    test_utf8_properties(app);
    test_measure_failures(app);
    test_update_batches(app);
    test_motion_scheduler(app);
    CHECK(tkui_sdl_window_create(
              "foreign service window", 32, 32, TKUI_SDL_WINDOW_HIDDEN, &foreign) == TKUI_SDL_OK);
    tkui_app_destroy(app);
    CHECK(tkui_app_last_status(app) == TKUI_ERROR_ARGUMENT && !app->state.destroying);
    CHECK(tkui_sdl_window_destroy(foreign) == TKUI_SDL_OK);
    tkui_app_destroy(app);
    CHECK(SDL_WasInit(SDL_INIT_VIDEO) == 0);
    CHECK(tkui_test_live_allocations() == baseline);
    /* The SDL own link does not take video from the host application. */
    CHECK(SDL_InitSubSystem(SDL_INIT_VIDEO));
    app = tkui_app_create();
    CHECK(app != NULL);
    tkui_app_destroy(app);
    CHECK(SDL_WasInit(SDL_INIT_VIDEO) != 0);
    SDL_QuitSubSystem(SDL_INIT_VIDEO);
    CHECK(tkui_test_live_allocations() == baseline);
    return failures ? 1 : 0;
}
