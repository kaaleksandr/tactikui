/** @file test_sdl_app_scroll.c @brief ScrollView SDL: layout, nested clip, insert and rollback. */
#define SDL_MAIN_HANDLED
#include "../../src/platform/tkui_sdl_app_scroll_internal.h"
#include "../../src/platform/tkui_sdl_app_text_internal.h"
#include <tactik/tkui_utf8.h>
#include "../tkui_test_hooks.h"
#include <SDL3/SDL.h>
#include <stdio.h>
#include <limits.h>
#include <stdlib.h>
#include <tactik/core/tkui_theme.h>
#include <stdlib.h>
#include <tactik/core/tkui_theme.h>
#include <string.h>

static int failures;

/** @brief Borrowing objects belong to the app; events are delivered by the actual input router. */
typedef struct scene
{
    tkui_app *app;
    tkui_window *window;
    tkui_widget *view, *column, *row, *button, *nested, *nested_button, *peer;
} scene;

/**
 * @brief Record a failed check even when NDEBUG is defined.
 * @param condition Nonzero on success.
 * @param line Source line number.
 * @return Returns nothing; prints diagnostics and increases failures.
 */
static void check(int condition, int line)
{
    if (!condition)
    {
        fprintf(stderr, "scroll: %d; SDL: %s\n", line, SDL_GetError());
        ++failures;
    }
}

#define CHECK(expression) check(!!(expression), __LINE__)

/**
 * @brief Applies explicit dimensions to an element via the public layout API.
 * @param node A live node, not NULL.
 * @param width DIP or AUTO/FILL width.
 * @param height DIP or AUTO/FILL height.
 * @return Returns nothing; each record must successfully place the tree.
 */
static void size(tkui_widget *node, int width, int height)
{
    tkui_layout layout = tkui_layout_default();
    layout.width = width;
    layout.height = height;
    CHECK(tkui_set_layout(node, &layout) == TKUI_OK);
}

/**
 * @brief Deliver a semantic event to the current router under lifetime/SDK guards.
 * @param value Live scene, not NULL.
 * @param event Borrowed snapshot; window is placed automatically.
 * @return Returns nothing; router and processor errors are considered a violation.
 */
static void send(scene *value, tkui_sdl_event *event)
{
    tkui_sdl_app_sdk_guard guard;
    event->window = value->window->native;
    value->window->input_status = TKUI_OK;
    tkui_sdl_app_dispatch_begin(value->app);
    guard = tkui_sdl_app_sdk_enter(value->app);
    CHECK(tkui_sdl_input_handle(&value->window->input, event) == TKUI_SDL_OK);
    CHECK(value->window->input_status == TKUI_OK);
    tkui_sdl_app_sdk_leave(value->app, guard);
    CHECK(tkui_sdl_app_dispatch_end(value->app, TKUI_OK) == TKUI_OK);
}

/**
 * @brief Checks the physical placement of the negative beginning of nested Column/Row.
 * @param value A live scene with long and wide content, not NULL.
 * @return Returns nothing; leaves ScrollView at the beginning.
 */
static void geometry(scene *value)
{
    int width, height, x, y, horizontal, vertical;
    tkui_core_rect before = value->button->state.layout_bounds;
    CHECK(tkui_scroll_view_get_axes(value->view, &horizontal, &vertical) == TKUI_OK);
    CHECK(horizontal == 1 && vertical == 1);
    CHECK(tkui_scroll_view_get_content_size(value->view, &width, &height) == TKUI_OK);
    CHECK(width >= 700 && height >= 600);
    CHECK(value->view->scroll.bars == 3);
    CHECK(tkui_scroll_view_set_offset(value->view, 80, 120) == TKUI_OK);
    CHECK(tkui_scroll_view_get_offset(value->view, &x, &y) == TKUI_OK && x == 80 && y == 120);
    CHECK(value->column->state.layout_bounds.left < value->view->scroll.page.left);
    CHECK(value->column->state.layout_bounds.top < value->view->scroll.page.top);
    CHECK(value->button->state.layout_bounds.left == before.left - 80);
    CHECK(value->button->state.layout_bounds.top == before.top - 120);
    CHECK(tkui_scroll_view_set_offset(value->view, -1, 0) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_scroll_view_get_offset(value->view, &x, &y) == TKUI_OK && x == 80 && y == 120);
    CHECK(tkui_scroll_view_set_offset(value->view, INT_MAX, INT_MAX) == TKUI_OK);
    CHECK(value->view->scroll.x == tkui_sdl_app_scroll_limit(value->view, 0));
    CHECK(value->view->scroll.y == tkui_sdl_app_scroll_limit(value->view, 1));
    CHECK(tkui_scroll_view_set_axes(value->view, 0, 0) == TKUI_OK);
    CHECK(value->view->scroll.x == 0 && value->view->scroll.y == 0 && !value->view->scroll.bars);
    CHECK(tkui_scroll_view_get_content_size(value->view, &width, &height) == TKUI_OK);
    CHECK(height >= 600);
    CHECK(tkui_scroll_view_set_axes(value->view, 1, 1) == TKUI_OK);
    CHECK(tkui_scroll_view_scroll_into_view(value->view, value->button) == TKUI_OK);
    CHECK(value->button->state.layout_bounds.bottom <= value->view->scroll.page.bottom);
    CHECK(value->window->input.focused == 0);
    CHECK(tkui_scroll_view_scroll_into_view(value->view, value->view) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_scroll_view_scroll_into_view(value->view, value->window) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_scroll_view_set_offset(value->view, 0, 0) == TKUI_OK);
}

/**
 * @brief Checks the rollback of the position on failures and the saving of the finished caption outside ScrollView.
 * @param value Live scene at the beginning of the content, not NULL.
 * @return Returns nothing; a successful change of position ends with a return to the beginning.
 */
static void allocations(scene *value)
{
    int attempt, success = 0;
    tkui_core_rect bounds = value->button->state.layout_bounds;
    tkui_sdl_app_scroll original = value->view->scroll;
    tkui_label_view *peer_view = value->peer->label->view;
    for (attempt = 0; attempt < 2048 && !success; ++attempt)
    {
        size_t live = tkui_test_live_allocations();
        tkui_status status;
        tkui_test_fail_allocations_after(attempt);
        status = tkui_scroll_view_set_offset(value->view, 55, 70);
        tkui_test_reset_allocations();
        success = status == TKUI_OK;
        if (!success)
        {
            CHECK(status == TKUI_ERROR_MEMORY);
            CHECK(!memcmp(&original, &value->view->scroll, sizeof(original)));
            CHECK(!memcmp(&bounds, &value->button->state.layout_bounds, sizeof(bounds)));
            CHECK(tkui_test_live_allocations() == live);
        }
        CHECK(value->peer->label->view == peer_view);
    }
    CHECK(success);
    CHECK(tkui_scroll_view_set_offset(value->view, 0, 0) == TKUI_OK);
}

/**
 * @brief Checks the opening of the focus, keys, wheel and the completion of the general deadline.
 * @param value A live mapped scene, not NULL.
 * @return Returns nothing; there is no timer or capture left after the transition.
 */
static void input(scene *value)
{
    tkui_sdl_event event = { 0 };
    tkui_sdl_app_sdk_guard guard;
    uint64_t deadline = UINT64_MAX;
    tkui_focus(value->button);
    CHECK(tkui_app_last_status(value->app) == TKUI_OK);
    CHECK(value->button->state.layout_bounds.bottom <= value->view->scroll.page.bottom);
    CHECK(value->view->scroll.y > 0);
    tkui_focus(value->view);
    CHECK(tkui_app_last_status(value->app) == TKUI_OK);
    event.type = TKUI_SDL_EVENT_FOCUS_GAINED;
    send(value, &event);
    event.type = TKUI_SDL_EVENT_KEY_DOWN;
    event.key = TKUI_SDL_KEY_HOME;
    send(value, &event);
    CHECK(value->view->scroll.y == 0);
    tkui_sdl_app_dispatch_begin(value->app);
    guard = tkui_sdl_app_sdk_enter(value->app);
    CHECK(tkui_sdl_app_scroll_frame(value->window, tkui_sdl_ticks() + 1000, &deadline) == TKUI_OK);
    tkui_sdl_app_sdk_leave(value->app, guard);
    CHECK(tkui_sdl_app_dispatch_end(value->app, TKUI_OK) == TKUI_OK);
    CHECK(value->view->scroll.visual_y == 0 && deadline == UINT64_MAX);
    event.type = TKUI_SDL_EVENT_WHEEL;
    event.x = (float)value->view->scroll.page.right - 20;
    event.y = (float)value->view->scroll.page.top + 10;
    event.delta_y = -0.25f;
    send(value, &event);
    CHECK(value->view->scroll.y > 0);
    CHECK(!value->window->input.captured);
    CHECK(tkui_scroll_view_set_offset(value->view, 0, 0) == TKUI_OK);
}

/**
 * @brief Checks the capture of both lanes, the runner move and the undo on disable.
 * @param value A live mapped scene with both axis ranges not NULL.
 * @return Returns nothing; leaves the position and capture reset.
 */
static void dragging(scene *value)
{
    int vertical;
    for (vertical = 0; vertical < 2; ++vertical)
    {
        tkui_sdl_event event = { 0 };
        CHECK(tkui_scroll_view_set_offset(value->view, 0, 0) == TKUI_OK);
        event.type = TKUI_SDL_EVENT_POINTER_MOVE;
        event.x = vertical ? (float)value->view->scroll.page.right + 5
                           : (float)value->view->scroll.page.left + 5;
        event.y = vertical ? (float)value->view->scroll.page.top + 5
                           : (float)value->view->scroll.page.bottom + 5;
        send(value, &event);
        CHECK(value->view->state.button_hover_motion[vertical].target == 255);
        event.type = TKUI_SDL_EVENT_POINTER_DOWN;
        event.button = TKUI_SDL_BUTTON_LEFT;
        send(value, &event);
        CHECK(value->window->input.captured == value->view->state.id);
        CHECK(value->view->scroll.drag_axis == (vertical ? 2 : 1));
        CHECK(value->view->state.button_press_motion[vertical].target == 255);
        event.type = TKUI_SDL_EVENT_POINTER_MOVE;
        event.buttons = TKUI_SDL_BUTTON_LEFT;
        if (vertical)
        {
            event.y += 50;
        }
        else
        {
            event.x += 50;
        }
        send(value, &event);
        CHECK(vertical ? value->view->scroll.y > 0 : value->view->scroll.x > 0);
        if (vertical)
        {
            CHECK(tkui_scroll_view_set_axes(value->view, 1, 0) == TKUI_OK);
            CHECK(!value->window->input.captured && !value->view->scroll.drag_axis);
            CHECK(tkui_scroll_view_set_axes(value->view, 1, 1) == TKUI_OK);
        }
        event.type = TKUI_SDL_EVENT_POINTER_UP;
        event.buttons = 0;
        send(value, &event);
        CHECK(!value->window->input.captured && !value->view->scroll.drag_axis);
    }
    tkui_set_enabled(value->view, 0);
    CHECK(!value->view->scroll.motion_x.duration && !value->view->scroll.motion_y.duration);
    CHECK(!value->window->input.captured);
    tkui_set_enabled(value->view, 1);
    CHECK(tkui_scroll_view_set_offset(value->view, 0, 0) == TKUI_OK);
}

/**
 * @brief Checks nested viewports, symbolic Grid coordinates and wheel transmission on the edge.
 * @param value A live mapped scene with a nested area before the long form, not NULL.
 * @return Returns nothing; returns both areas to the beginning.
 */
static void nesting(scene *value)
{
    tkui_sdl_event event = { 0 };
    tkui_core_rect original = value->nested_button->state.layout_bounds;
    CHECK(tkui_scroll_view_set_offset(value->nested, 40, 70) == TKUI_OK);
    CHECK(value->nested_button->state.layout_bounds.left == original.left - 40);
    CHECK(value->nested_button->state.layout_bounds.top == original.top - 70);
    CHECK(tkui_scroll_view_set_offset(value->nested, 0, 0) == TKUI_OK);
    CHECK(tkui_scroll_view_scroll_into_view(value->view, value->nested_button) == TKUI_OK);
    CHECK(value->nested_button->state.layout_bounds.bottom <= value->nested->scroll.page.bottom);
    CHECK(value->nested_button->state.layout_bounds.bottom <= value->view->scroll.page.bottom);
    CHECK(value->nested->scroll.y > 0);
    CHECK(tkui_scroll_view_set_offset(value->nested, 0, 0) == TKUI_OK);
    CHECK(tkui_scroll_view_set_offset(value->view, 0, 0) == TKUI_OK);
    event.type = TKUI_SDL_EVENT_WHEEL;
    event.x = (float)value->nested->scroll.page.left + 10;
    event.y = (float)value->nested->scroll.page.top + 10;
    event.delta_y = -1;
    send(value, &event);
    CHECK(value->nested->scroll.y > 0 && value->view->scroll.y == 0);
    CHECK(tkui_scroll_view_set_offset(value->nested, 0, INT_MAX) == TKUI_OK);
    send(value, &event);
    CHECK(value->view->scroll.y > 0);
    CHECK(tkui_scroll_view_set_offset(value->nested, 0, 0) == TKUI_OK);
    CHECK(tkui_scroll_view_set_offset(value->view, 0, 0) == TKUI_OK);
}

/**
 * @brief Draws the actual tree into an independent framebuffer, preserving all ancestor clips.
 * @param value Live scene with ready resources, not NULL.
 * @return The custom ARGB array for free or NULL on memory failure.
 */
static uint32_t *pixels(scene *value)
{
    tkui_raster_surface surface = { 0 };
    int width = value->window->size.pixel_width;
    int height = value->window->size.pixel_height;
    uint32_t *result = (uint32_t *)calloc((size_t)width * height, sizeof(*result));
    CHECK(result);
    if (!result)
    {
        return NULL;
    }
    surface.pixels = result;
    surface.width = surface.stride_pixels = surface.clip.right = width;
    surface.height = surface.clip.bottom = height;
    surface.alpha = 0xff000000;
    CHECK(tkui_raster_fill(&surface, value->app->state.effective_theme.background));
    CHECK(tkui_sdl_app_text_draw(&surface, value->window) == TKUI_SDL_OK);
    return result;
}

/**
 * @brief Compares a partial redrawing after scrolling with a full new frame.
 * @param value Live scene with ready resources, not NULL; offset is restored.
 * @return Returns nothing; the temporary pixel arrays are released.
 */
static void partial_scroll(scene *value)
{
    tkui_raster_surface surface = { 0 };
    uint32_t *before, *after;
    CHECK(tkui_scroll_view_set_offset(value->view, 0, 0) == TKUI_OK);
    /* Fix the hover/press states so that the time of the images does not affect the comparison. */
    tkui_sdl_app_motion_reset(value->window);
    before = pixels(value);
    CHECK(tkui_scroll_view_set_offset(value->view, 30, 70) == TKUI_OK);
    after = pixels(value);
    if (before && after)
    {
        surface.pixels = before;
        surface.width = value->window->size.pixel_width;
        surface.height = value->window->size.pixel_height;
        surface.stride_pixels = (size_t)surface.width;
        surface.alpha = 0xff000000;
        surface.clip = value->view->state.layout_bounds;
        /* Repeat the cleaning and drawing canvas only inside the changed ScrollView. */
        CHECK(tkui_raster_fill(&surface, value->app->state.effective_theme.background));
        CHECK(tkui_sdl_app_text_draw(&surface, value->window) == TKUI_SDL_OK);
        CHECK(!memcmp(before, after, (size_t)surface.width * surface.height * sizeof(*before)));
    }
    free(before);
    free(after);
    CHECK(tkui_scroll_view_set_offset(value->view, 0, 0) == TKUI_OK);
}

/**
 * @brief Checks all presets, HC, style and repairs damaged text and strips.
 * @param value A live scene with scrollable content, not NULL.
 * @return Returns nothing; snapshots are released, user style is discarded.
 */
static void rendering(scene *value)
{
    int preset, mode;
    tkui_style style = { 0 };
    style.override_mask = TKUI_STYLE_BACKGROUND | TKUI_STYLE_BORDER;
    style.background = 0xeeeeee;
    style.border = 0x204080;
    CHECK(tkui_set_style(value->view, &style) == TKUI_OK);
    for (preset = TKUI_THEME_GOLD; preset < TKUI_THEME_PRESET_COUNT; ++preset)
    {
        for (mode = TKUI_THEME_MODE_LIGHT; mode <= TKUI_THEME_MODE_DARK; ++mode)
        {
            uint32_t *full, *partial;
            tkui_raster_surface surface = { 0 };
            int width = value->window->size.pixel_width;
            int height = value->window->size.pixel_height;
            size_t bytes = (size_t)width * height * sizeof(uint32_t);
            CHECK(tkui_app_set_preset(
                      value->app, (tkui_theme_preset)preset, (tkui_theme_mode)mode) == TKUI_OK);
            CHECK(tkui_scroll_view_scroll_into_view(value->view, value->button) == TKUI_OK);
            /* Compare the dirty and full frame of one completed visual state. */
            tkui_sdl_app_motion_reset(value->window);
            full = pixels(value);
            partial = pixels(value);
            if (full && partial)
            {
                surface.pixels = partial;
                surface.width = surface.stride_pixels = width;
                surface.height = height;
                surface.alpha = 0xff000000;
                surface.clip.left = 20;
                surface.clip.top = 25;
                surface.clip.right = width;
                surface.clip.bottom = height;
                CHECK(tkui_raster_fill(&surface, 0xff00ff));
                CHECK(tkui_raster_fill(&surface, value->app->state.effective_theme.background));
                CHECK(tkui_sdl_app_text_draw(&surface, value->window) == TKUI_SDL_OK);
                CHECK(!memcmp(full, partial, bytes));
            }
            free(full);
            free(partial);
        }
    }
    {
        tkui_system_preferences preferences;
        uint32_t *normal = pixels(value), *contrast;
        tkui_system_preferences_init(&preferences);
        preferences.high_contrast = 1;
        preferences.window = 0;
        preferences.text = 0xffffff;
        CHECK(tkui_system_effective_theme(&value->app->state.theme,
                                          &preferences,
                                          &value->app->state.effective_theme) == TKUI_OK);
        value->app->state.high_contrast = 1;
        contrast = pixels(value);
        CHECK(
            normal && contrast &&
            memcmp(normal,
                   contrast,
                   (size_t)value->window->size.pixel_width * value->window->size.pixel_height * 4));
        if (normal && contrast)
        {
            size_t corner = (size_t)(value->view->state.layout_bounds.bottom - 1) *
                                value->window->size.pixel_width +
                            value->view->state.layout_bounds.right - 1;
            CHECK(normal[corner] == 0xffeeeeee);
            CHECK(contrast[corner] == 0xff000000);
        }
        free(normal);
        free(contrast);
        value->app->state.high_contrast = 0;
        CHECK(tkui_app_set_preset(value->app, TKUI_THEME_GOLD, TKUI_THEME_MODE_LIGHT) == TKUI_OK);
    }
    memset(&style, 0, sizeof(style));
    CHECK(tkui_set_style(value->view, &style) == TKUI_OK);
    tkui_set_enabled(value->view, 0);
    free(pixels(value));
    tkui_set_enabled(value->view, 1);
    CHECK(tkui_scroll_view_set_offset(value->view, 0, 0) == TKUI_OK);
}

/**
 * @brief Checks DPI 100/125/150/200%, compact viewport and real common font/view resources.
 * @param value A live scene, not NULL; its scale is restored after the last frame.
 * @return Nothing is returned; physical positions and DIP getters are required to agree.
 */
static void scaling(scene *value)
{
    const float scales[] = { 1.0f, 1.25f, 1.5f, 2.0f };
    float original = value->window->size.display_scale;
    size_t index;
    size(value->view, TKUI_FILL, 100);
    for (index = 0; index <= sizeof(scales) / sizeof(scales[0]); ++index)
    {
        tkui_sdl_app_sdk_guard guard;
        int x, y;
        uint32_t *frame;
        value->window->size.display_scale =
            index < sizeof(scales) / sizeof(scales[0]) ? scales[index] : original;
        tkui_sdl_app_dispatch_begin(value->app);
        guard = tkui_sdl_app_sdk_enter(value->app);
        CHECK(tkui_sdl_app_text_relayout_atomic(value->window) == TKUI_OK);
        tkui_sdl_app_sdk_leave(value->app, guard);
        CHECK(tkui_sdl_app_dispatch_end(value->app, TKUI_OK) == TKUI_OK);
        CHECK(tkui_scroll_view_set_offset(value->view, 20, 30) == TKUI_OK);
        CHECK(tkui_scroll_view_get_offset(value->view, &x, &y) == TKUI_OK && x == 20 && y == 30);
        CHECK(value->view->scroll.x == tkui_sdl_app_px(value->window, 20));
        CHECK(value->view->scroll.y == tkui_sdl_app_px(value->window, 30));
        frame = pixels(value);
        free(frame);
    }
    size(value->view, TKUI_FILL, 220);
    CHECK(tkui_scroll_view_set_offset(value->view, 0, 0) == TKUI_OK);
}

/**
 * @brief Checks the actual drawing and hit clip of the large child across both viewport lanes.
 * @param value Live scene; the application is borrowed for a separate time window.
 * @return Returns nothing; window and framebuffer are released.
 */
static void clipping(scene *value)
{
    scene temporary = { 0 };
    tkui_widget *child;
    tkui_style style = { 0 };
    tkui_sdl_input_target target;
    uint32_t *frame;
    int width;
    temporary.app = value->app;
    temporary.window = tkui_window_create_utf8(value->app, "scroll clip", 160, 100);
    temporary.view = tkui_scroll_view(temporary.window);
    child = tkui_button_utf8(temporary.view, "");
    CHECK(temporary.window && temporary.view && child);
    if (!child)
    {
        tkui_window_destroy(temporary.window);
        return;
    }
    size(temporary.view, 120, 70);
    size(child, 400, 400);
    style.override_mask = TKUI_STYLE_BACKGROUND;
    style.background = 0x123456;
    CHECK(tkui_set_style(temporary.view, &style) == TKUI_OK);
    style.override_mask |= TKUI_STYLE_BORDER | TKUI_STYLE_RADIUS;
    style.background = style.border = 0xee2244;
    CHECK(tkui_set_style(child, &style) == TKUI_OK);
    CHECK(tkui_scroll_view_set_offset(temporary.view, 40, 50) == TKUI_OK);
    frame = pixels(&temporary);
    width = temporary.window->size.pixel_width;
    if (frame)
    {
        CHECK(frame[(temporary.view->scroll.page.top + 10) * width +
                    temporary.view->scroll.page.left + 10] == 0xffee2244);
        CHECK(frame[(temporary.view->scroll.page.top + 2) * width +
                    temporary.view->scroll.page.right + 1] == 0xff123456);
        CHECK(frame[(temporary.view->scroll.page.bottom + 1) * width +
                    temporary.view->scroll.page.left + 2] == 0xff123456);
        CHECK(frame[(temporary.view->state.layout_bounds.bottom + 2) * width +
                    temporary.view->state.layout_bounds.right + 2] ==
              (0xff000000 | value->app->state.effective_theme.background));
    }
    tkui_sdl_app_input_read(child, &target, temporary.window);
    CHECK(target.hit.clip.right == temporary.view->scroll.page.right);
    CHECK(target.hit.clip.bottom == temporary.view->scroll.page.bottom);
    free(frame);
    tkui_window_destroy(temporary.window);
}

/**
 * @brief Checks deadline, frame without allocations at previous position, completion and both axes.
 * @param value Live mapped scene, not NULL; previous animation setting is restored.
 * @return Returns nothing; after the idle channels are completed, there is no idle deadline.
 */
static void smooth(scene *value)
{
    tkui_sdl_event event = { 0 };
    tkui_sdl_app_sdk_guard guard;
    uint64_t now, deadline = UINT64_MAX;
    int original = value->app->state.animate_controls;
    tkui_label_view *peer_view = value->peer->label->view;
    value->app->state.animate_controls = 1;
    CHECK(tkui_scroll_view_set_offset(value->view, 0, 0) == TKUI_OK);
    event.type = TKUI_SDL_EVENT_WHEEL;
    event.x = (float)value->view->scroll.page.right - 20;
    event.y = (float)value->view->scroll.page.top + 10;
    event.delta_x = 1;
    event.delta_y = -1;
    send(value, &event);
    CHECK(value->view->scroll.x > 0 && value->view->scroll.y > 0);
    CHECK(value->view->scroll.motion_x.duration && value->view->scroll.motion_y.duration);
    now = tkui_sdl_ticks();
    tkui_sdl_app_dispatch_begin(value->app);
    guard = tkui_sdl_app_sdk_enter(value->app);
    CHECK(tkui_sdl_app_scroll_frame(value->window, now + 15, &deadline) == TKUI_OK);
    CHECK(deadline > now && deadline <= now + 30);
    CHECK(value->view->scroll.visual_y <= value->view->scroll.y);
    /* A moving viewport does not recreate text in the adjacent part of the same window. */
    CHECK(value->peer->label->view == peer_view);
    /* The repeat frame at the same time preserves the drawing without preparing new resources. */
    deadline = UINT64_MAX;
    tkui_test_fail_allocations_after(0);
    CHECK(tkui_sdl_app_scroll_frame(value->window, now + 15, &deadline) == TKUI_OK);
    tkui_test_reset_allocations();
    CHECK(deadline > now && deadline <= now + 30);
    deadline = UINT64_MAX;
    CHECK(tkui_sdl_app_scroll_frame(value->window, now + 1000, &deadline) == TKUI_OK);
    CHECK(deadline == UINT64_MAX);
    CHECK(value->view->scroll.visual_x == value->view->scroll.x);
    CHECK(value->view->scroll.visual_y == value->view->scroll.y);
    tkui_sdl_app_sdk_leave(value->app, guard);
    CHECK(tkui_sdl_app_dispatch_end(value->app, TKUI_OK) == TKUI_OK);
    CHECK(tkui_scroll_view_set_offset(value->view, 0, 0) == TKUI_OK);
    event.delta_x = 0;
    event.modifiers = TKUI_SDL_MOD_SHIFT;
    send(value, &event);
    CHECK(value->view->scroll.x > 0 && value->view->scroll.y == 0);
    value->app->state.animate_controls = original;
    CHECK(tkui_scroll_view_set_offset(value->view, 0, 0) == TKUI_OK);
}

/**
 * @brief Checks stationary pointer routing after immediate and animated scrolling.
 * @param value A live scene with a nested area at the beginning of the content, not NULL.
 * @return Returns nothing; a new hit is published before the scroll deadline disappears.
 */
static void routing(scene *value)
{
    tkui_sdl_event event = { 0 };
    tkui_sdl_app_sdk_guard guard;
    uint64_t deadline = UINT64_MAX;
    CHECK(tkui_scroll_view_set_offset(value->view, 0, 0) == TKUI_OK);
    tkui_focus(value->view);
    event.type = TKUI_SDL_EVENT_POINTER_MOVE;
    event.x = (float)value->view->scroll.page.left + 10;
    event.y = (float)value->view->scroll.page.top + 10;
    send(value, &event);
    CHECK(value->window->input.hovered == value->nested->state.id);
    event.type = TKUI_SDL_EVENT_KEY_DOWN;
    event.key = TKUI_SDL_KEY_END;
    send(value, &event);
    tkui_sdl_app_dispatch_begin(value->app);
    guard = tkui_sdl_app_sdk_enter(value->app);
    CHECK(tkui_sdl_app_scroll_frame(value->window, tkui_sdl_ticks() + 1000, &deadline) == TKUI_OK);
    tkui_sdl_app_sdk_leave(value->app, guard);
    CHECK(tkui_sdl_app_dispatch_end(value->app, TKUI_OK) == TKUI_OK);
    CHECK(value->window->input.hovered == value->view->state.id);
    CHECK(!value->view->scroll.motion_y.duration);
    CHECK(tkui_scroll_view_set_offset(value->view, 0, 0) == TKUI_OK);
}

/** @brief The stream does not own the node; outputs are saved if the UI thread fails. */
typedef struct thread_probe
{
    tkui_widget *view;
    tkui_status get_status, set_status;
    int x, y;
} thread_probe;

/**
 * @brief Checks for getter/setter failure when called from the workflow.
 * @param context Borrowed thread_probe, not NULL; lives until SDL_WaitThread.
 * @return Zero; results are written to probe, UI is unchanged.
 */
static int SDLCALL worker(void *context)
{
    thread_probe *probe = (thread_probe *)context;
    probe->get_status = tkui_scroll_view_get_offset(probe->view, &probe->x, &probe->y);
    probe->set_status = tkui_scroll_view_set_axes(probe->view, 0, 0);
    return 0;
}

/**
 * @brief Checks for API, thread, and atomic factory errors at each memory failure.
 * @param value Live scene, not NULL.
 * @return Returns nothing; the timeout window and stream are released.
 */
static void validation(scene *value)
{
    thread_probe probe = { 0 };
    SDL_Thread *thread;
    tkui_window *window;
    int attempt, success = 0;
    CHECK(tkui_scroll_view(NULL) == NULL);
    CHECK(tkui_scroll_view(value->button) == NULL);
    CHECK(tkui_scroll_view_get_axes(value->view, NULL, NULL) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_scroll_view_get_offset(value->view, NULL, NULL) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_scroll_view_get_content_size(value->view, NULL, NULL) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_scroll_view_set_axes(value->button, 0, 0) == TKUI_ERROR_ARGUMENT);
    probe.view = value->view;
    probe.x = 41;
    probe.y = 42;
    thread = SDL_CreateThread(worker, "scroll wrong thread", &probe);
    CHECK(thread);
    if (thread)
    {
        SDL_WaitThread(thread, NULL);
        CHECK(probe.get_status == TKUI_ERROR_THREAD && probe.set_status == TKUI_ERROR_THREAD);
        CHECK(probe.x == 41 && probe.y == 42);
    }
    window = tkui_window_create_utf8(value->app, "scroll factory", 200, 100);
    CHECK(window);
    for (attempt = 0; window && attempt < 256 && !success; ++attempt)
    {
        size_t live = tkui_test_live_allocations();
        tkui_widget_id id = value->app->state.last_widget_id;
        tkui_widget *view;
        tkui_test_fail_allocations_after(attempt);
        view = tkui_scroll_view(window);
        tkui_test_reset_allocations();
        success = view != NULL;
        if (!success)
        {
            CHECK(tkui_test_live_allocations() == live);
            CHECK(value->app->state.last_widget_id == id);
            CHECK(!tkui_window_root(window)->state.first_child);
        }
    }
    CHECK(success);
    tkui_window_destroy(window);
}

/**
 * @brief Exercises scrolling and stationary pointer routing with and without animations.
 * @return Zero on success, one on violation of geometry, input, atomicity or possession.
 */
int main(void)
{
    scene value = { 0 };
    size_t live = tkui_test_live_allocations();
    value.app = tkui_app_create();
    CHECK(value.app);
    if (!value.app)
    {
        return 1;
    }
    value.window = tkui_window_create_utf8(value.app, "scroll owner", 420, 280);
    value.view = tkui_scroll_view(value.window);
    CHECK(value.window && value.view);
    if (!value.view)
    {
        tkui_app_destroy(value.app);
        return 1;
    }
    size(value.view, TKUI_FILL, 220);
    value.column = tkui_column_layout(value.view);
    size(value.column, 700, TKUI_FILL);
    value.nested = tkui_scroll_view(value.column);
    size(value.nested, 200, 80);
    {
        tkui_widget *grid = tkui_grid_layout(value.nested, 1, 1);
        tkui_widget *content = tkui_column_layout(grid);
        size(grid, 400, TKUI_AUTO);
        size(content, TKUI_FILL, TKUI_AUTO);
        size(tkui_spacer(content), 1, 250);
        value.nested_button = tkui_button_utf8(content, "Agjp nested field");
        CHECK(value.nested_button);
    }
    CHECK(tkui_label(value.column, L"Agjp scroll content"));
    size(tkui_spacer(value.column), 10, 600);
    value.row = tkui_row_layout(value.column);
    value.button = tkui_button_utf8(value.row, "Agjp bottom field");
    value.peer = tkui_label(value.window, L"Agjp outside viewport");
    CHECK(value.column && value.row && value.button && value.peer);
    tkui_window_show(value.window);
    validation(&value);
    geometry(&value);
    allocations(&value);
    input(&value);
    nesting(&value);
    dragging(&value);
    rendering(&value);
    partial_scroll(&value);
    scaling(&value);
    clipping(&value);
    smooth(&value);
    value.app->state.animate_controls = 0;
    routing(&value);
    value.app->state.animate_controls = 1;
    routing(&value);
    tkui_set_visible(value.window, 0);
    CHECK(!value.view->scroll.motion_x.duration && !value.view->scroll.motion_y.duration);
    tkui_window_destroy(value.window);
    CHECK(value.window->state.dead && !value.window->native);
    tkui_app_destroy(value.app);
    CHECK(tkui_test_live_allocations() == live);
    return failures ? 1 : 0;
}
