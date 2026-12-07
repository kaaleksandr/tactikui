/** @file test_sdl_app_rating.c @brief Public SDL RatingControl: input, rollback and drawing. */
#define SDL_MAIN_HANDLED
#include "../../src/platform/tkui_sdl_app_rating_internal.h"
#include "../../src/platform/tkui_sdl_app_button_internal.h"
#include "../../src/platform/tkui_sdl_app_text_internal.h"
#include "../../src/platform/tkui_sdl_app_edit_internal.h"
#include "../tkui_test_hooks.h"
#include <tactik/tkui_utf8.h>
#include <SDL3/SDL.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int failures;

/** @brief Borrowing nodes belong to the app; counters experience callbacks. */
typedef struct scene
{
    tkui_app *app;
    tkui_window *window;
    tkui_widget *rating, *peer;
    SDL_Window *native;
    int changes, action;
} scene;

/**
 * @brief Record a failed check even when NDEBUG is defined.
 * @param condition Nonzero on success.
 * @param expression A static expression, not NULL.
 * @param line Source line number.
 * @return Returns nothing; increases failures and prints diagnostics.
 */
static void check(int condition, const char *expression, int line)
{
    if (!condition)
    {
        ++failures;
        fprintf(stderr, "%d: %s; SDL: %s\n", line, expression, SDL_GetError());
    }
}

#define CHECK(expression) check(!!(expression), #expression, __LINE__)

/**
 * @brief Processes the current SDL queue until quit, without closing the window.
 * @param value Live UI thread scene, not NULL.
 * @return Returns nothing; checks the event/layout/render loop.
 */
static void frame(scene *value)
{
    SDL_Event event = { 0 };
    int result;
    event.type = SDL_EVENT_QUIT;
    CHECK(SDL_PushEvent(&event));
    result = tkui_app_run(value->app);
    if (result)
    {
        fprintf(stderr,
                "run=%d status=%d; SDL: %s\n",
                result,
                tkui_app_last_status(value->app),
                SDL_GetError());
        fprintf(stderr,
                "check=%d depth=%d running=%d entered=%d batch=%u input=%d\n",
                tkui_sdl_app_check(value->app),
                value->app->state.dispatch_depth,
                value->app->state.running,
                value->app->run_entered,
                value->window->state.update_depth,
                value->window->input_status);
    }
    CHECK(result == 0);
}

/**
 * @brief Puts the snapshot pointer in the real queue, translating the physical coordinates.
 * @param value Live scene, not NULL.
 * @param type MOUSE_MOTION or MOUSE_BUTTON_DOWN/UP.
 * @param x The physical coordinate of the client, cross-border is allowed.
 * @param y The physical coordinate of the client.
 * @return Returns nothing; ownership of the event is passed to SDL.
 */
static void pointer(scene *value, Uint32 type, int x, int y)
{
    SDL_Event event = { 0 };
    float lx = (float)x * value->window->size.width / value->window->size.pixel_width;
    float ly = (float)y * value->window->size.height / value->window->size.pixel_height;
    event.type = type;
    if (type == SDL_EVENT_MOUSE_MOTION)
    {
        event.motion.windowID = SDL_GetWindowID(value->native);
        event.motion.x = lx;
        event.motion.y = ly;
    }
    else
    {
        event.button.windowID = SDL_GetWindowID(value->native);
        event.button.button = SDL_BUTTON_LEFT;
        event.button.clicks = 1;
        event.button.x = lx;
        event.button.y = ly;
    }
    CHECK(SDL_PushEvent(&event));
}

/**
 * @brief Passes down/up pair after processing system focus events.
 * @param value A live scene with a visible window, not NULL.
 * @param code SDL key code.
 * @param shift A non-zero value includes Shift for step 10 DIP.
 * @return Returns nothing; checks the public focus RatingControl and finishes the frame.
 */
static void key(scene *value, SDL_Keycode code, int shift)
{
    SDL_Event event = { 0 };
    CHECK(SDL_SyncWindow(value->native));
    frame(value);
    tkui_focus(value->rating);
    CHECK(tkui_app_last_status(value->app) == TKUI_OK);
    event.type = SDL_EVENT_WINDOW_FOCUS_GAINED;
    event.window.windowID = SDL_GetWindowID(value->native);
    CHECK(SDL_PushEvent(&event));
    memset(&event, 0, sizeof(event));
    event.type = SDL_EVENT_KEY_DOWN;
    event.key.windowID = SDL_GetWindowID(value->native);
    event.key.key = code;
    event.key.mod = shift ? SDL_KMOD_SHIFT : 0;
    CHECK(SDL_PushEvent(&event));
    event.type = SDL_EVENT_KEY_UP;
    CHECK(SDL_PushEvent(&event));
    frame(value);
}

/**
 * @brief Checks CHANGE after accepting the evaluation and action with the tree from the callback.
 * @param event Borrowed UTF-8 snapshot, not NULL.
 * @param context The borrowed scene before the app is deleted is not NULL.
 * @return Returns nothing; action=1 changes the evaluation, action=2 closes the window.
 */
static void receive(tkui_event_utf8 *event, void *context)
{
    scene *value = (scene *)context;
    if (event->type == TKUI_CHANGE)
    {
        ++value->changes;
        CHECK(value->app->state.dispatch_depth > 0);
        CHECK(event->source == value->rating && !event->text && event->index == -1);
        CHECK(tkui_rating_control_get_value(value->rating) == event->value);
        if (value->action == 1)
        {
            CHECK(tkui_rating_control_set_value(value->rating, 2.5) == TKUI_OK);
        }
        else if (value->action == 2)
        {
            tkui_window_destroy(value->window);
        }
    }
    CHECK(event->type != TKUI_CLICK);
}

/**
 * @brief Checks classic for delivering a numeric event without a string payload.
 * @param event Borrowed classic snapshot, not NULL.
 * @param context Borrowed scene, not NULL.
 * @return Returns nothing; uses checks from the same handler.
 */
static void receive_classic(tkui_event *event, void *context)
{
    tkui_event_utf8 converted = { 0 };
    converted.type = event->type;
    converted.source = event->source;
    converted.value = event->value;
    converted.index = event->index;
    receive(&converted, context);
}

/**
 * @brief Checks the factory at each memory failure without leakage and ID waste.
 * @param value Live UI thread scene, not NULL.
 * @return Returns nothing; the window and all its resources are deleted.
 */
static void factories(scene *value)
{
    tkui_window *window = tkui_window_create_utf8(value->app, "rating factory", 300, 180);
    int attempt, success = 0;
    CHECK(!tkui_rating_control(window, NAN));
    CHECK(!tkui_rating_control(window, INFINITY));
    CHECK(!tkui_rating_control(window, 0));
    for (attempt = 0; attempt < 512 && !success; ++attempt)
    {
        tkui_widget *rating;
        size_t live = tkui_test_live_allocations();
        uint64_t id = value->app->state.last_widget_id;
        tkui_test_fail_allocations_after(attempt);
        rating = tkui_rating_control(window, 3.5);
        tkui_test_reset_allocations();
        if (rating)
        {
            success = 1;
            CHECK(tkui_rating_control_get_value(rating) == 3.5);
            CHECK(tkui_rating_control_get_max_rating(rating) == 5);
            CHECK(tkui_rating_control_get_spacing(rating) == 4);
            CHECK(tkui_rating_control_get_clear_enabled(rating));
            CHECK(!tkui_rating_control_get_read_only(rating));
        }
        else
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
 * @brief Checks properties, fraction limit, atomic layout and caption.
 * @param value Live scene, not NULL.
 * @return Returns nothing; leaves five stars with a rating of 3.5 and the caption Agjp.
 */
static void properties(scene *value)
{
    int property, attempt;
    CHECK(tkui_rating_control_set_value(value->peer, 2) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_rating_control_set_value(value->rating, NAN) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_rating_control_set_placeholder_value(value->rating, INFINITY) ==
          TKUI_ERROR_ARGUMENT);
    CHECK(tkui_rating_control_set_max_rating(value->rating, 101) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_rating_control_set_spacing(value->rating, -1) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_rating_control_set_placeholder_value(value->rating, 4.5) == TKUI_OK);
    CHECK(tkui_rating_control_set_max_rating(value->rating, 2) == TKUI_OK);
    CHECK(tkui_rating_control_get_value(value->rating) == 2);
    CHECK(tkui_rating_control_get_placeholder_value(value->rating) == 2);
    CHECK(tkui_rating_control_set_max_rating(value->rating, 5) == TKUI_OK);
    CHECK(tkui_rating_control_set_value(value->rating, 3.5) == TKUI_OK);
    CHECK(tkui_set_text_utf8(value->rating, "Agjp") == TKUI_OK);
    CHECK(tkui_set_text(value->rating, L"Agjp") == TKUI_OK);
    {
        char caption[16];
        CHECK(tkui_get_text_utf8(value->rating, caption, sizeof(caption)) == 5);
        CHECK(!strcmp(caption, "Agjp"));
    }
    for (property = 0; property < 3; ++property)
    {
        int success = 0;
        tkui_rating_placement previous = value->rating->button->rating_layout;
        for (attempt = 0; attempt < 1024 && !success; ++attempt)
        {
            tkui_status status;
            size_t live = tkui_test_live_allocations();
            tkui_test_fail_allocations_after(attempt);
            status = property == 2 ? tkui_set_text_utf8(value->rating, "A\xcc\x81gy — обновлено")
                     : property    ? tkui_rating_control_set_spacing(value->rating, 6)
                                   : tkui_rating_control_set_max_rating(value->rating, 3);
            tkui_test_reset_allocations();
            if (status == TKUI_OK)
            {
                success = 1;
            }
            else
            {
                CHECK(status == TKUI_ERROR_MEMORY);
                CHECK(tkui_rating_control_get_value(value->rating) == 3.5);
                CHECK(!memcmp(&previous, &value->rating->button->rating_layout, sizeof(previous)));
                CHECK(tkui_test_live_allocations() == live);
            }
        }
        CHECK(success);
        CHECK(tkui_rating_control_set_max_rating(value->rating, 5) == TKUI_OK);
        CHECK(tkui_rating_control_set_value(value->rating, 3.5) == TKUI_OK);
        CHECK(tkui_set_text_utf8(value->rating, "Agjp") == TKUI_OK);
    }
    tkui_test_fail_allocations_after(0);
    CHECK(tkui_rating_control_set_value(value->rating, 2.25) == TKUI_OK);
    CHECK(tkui_rating_control_set_placeholder_value(value->rating, -1) == TKUI_OK);
    CHECK(tkui_rating_control_set_read_only(value->rating, 1) == TKUI_OK);
    CHECK(tkui_rating_control_set_clear_enabled(value->rating, 0) == TKUI_OK);
    tkui_test_reset_allocations();
    CHECK(tkui_rating_control_get_read_only(value->rating));
    CHECK(!tkui_rating_control_get_clear_enabled(value->rating));
    CHECK(tkui_rating_control_set_read_only(value->rating, 0) == TKUI_OK);
    CHECK(tkui_rating_control_set_clear_enabled(value->rating, 1) == TKUI_OK);
    CHECK(tkui_rating_control_set_value(value->rating, 3.5) == TKUI_OK);
    CHECK(tkui_window_begin_update(value->window) == TKUI_OK);
    CHECK(tkui_rating_control_set_spacing(value->rating, 4) == TKUI_OK);
    CHECK(tkui_window_end_update(value->window) == TKUI_OK);
    CHECK(!value->changes);
}

/**
 * @brief Draws the entire scene into an independent buffer with a fixed opaque background.
 * @param value A live scene with a confirmed layout, not NULL.
 * @return The own pixel array or NULL on error; the caller releases free.
 */
static uint32_t *pixels(scene *value)
{
    int width = value->window->size.pixel_width, height = value->window->size.pixel_height;
    tkui_raster_surface surface = { 0 };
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
 * @brief Compares a compact caption with a high sample without clipping the top/bottom yields.
 * @param value Live scene without hover/press/focus, not NULL.
 * @param padding DIP internal indentation, including excessive.
 * @param alignment Horizontal alignment of the caption.
 * @return Returns nothing; all buffers are cleared.
 */
static void compact(scene *value, int padding, tkui_text_align alignment)
{
    tkui_style style = { 0 };
    tkui_layout layout = tkui_layout_default();
    uint32_t *tall, *small;
    int text_width, text_height, top_tall, top_small, y;
    int width = value->window->size.pixel_width;
    tkui_core_rect text;
    style.override_mask = TKUI_STYLE_PADDING | TKUI_STYLE_FONT_SIZE;
    style.padding = padding;
    style.font_size = padding ? 21 : 12;
    CHECK(tkui_set_style(value->rating, &style) == TKUI_OK);
    CHECK(tkui_set_text_align(value->rating, alignment) == TKUI_OK);
    CHECK(tkui_set_text_utf8(value->rating, "A A\xcc\x81gy") == TKUI_OK);
    layout.height = 120;
    CHECK(tkui_set_layout(value->rating, &layout) == TKUI_OK);
    CHECK(tkui_caption_view_measure(value->rating->button->view, &text_width, &text_height) ==
          TKUI_OK);
    tall = pixels(value);
    text = value->rating->button->rating_layout.caption;
    top_tall = text.top + (text.bottom - text.top - text_height) / 2;
    {
        int item_size = tkui_sdl_app_px(value->window, 24);
        if (item_size < text_height)
        {
            item_size = text_height;
        }
        /* Save the star side and text.left, removing only excess padding. */
        layout.height = (int)((item_size + tkui_sdl_app_px(value->window, 6)) /
                              value->window->size.display_scale) +
                        1;
    }
    CHECK(tkui_set_layout(value->rating, &layout) == TKUI_OK);
    small = pixels(value);
    text = value->rating->button->rating_layout.caption;
    top_small = text.top + (text.bottom - text.top - text_height) / 2;
    CHECK(top_small >= value->rating->state.layout_bounds.top);
    CHECK(top_small + text_height <= value->rating->state.layout_bounds.bottom);
    if (tall && small)
    {
        for (y = 0; y < text_height; ++y)
        {
            CHECK(!memcmp(tall + (size_t)(top_tall + y) * width + text.left,
                          small + (size_t)(top_small + y) * width + text.left,
                          (size_t)(text.right - text.left) * sizeof(*small)));
        }
    }
    free(tall);
    free(small);
}

/**
 * @brief Checks all presets, disabled, placeholder, DPI, clear colors and high contrast.
 * @param value Live scene, not NULL.
 * @return Returns nothing; returns the normal palette and scale 1.
 */
static void rendering(scene *value)
{
    int preset, mode, disabled, alignment;
    tkui_style style = { 0 };
    value->app->state.animate_controls = 0;
    tkui_sdl_app_motion_reset(value->window);
    for (preset = TKUI_THEME_GOLD; preset < TKUI_THEME_PRESET_COUNT; ++preset)
    {
        for (mode = TKUI_THEME_MODE_LIGHT; mode <= TKUI_THEME_MODE_DARK; ++mode)
        {
            CHECK(tkui_app_set_preset(
                      value->app, (tkui_theme_preset)preset, (tkui_theme_mode)mode) == TKUI_OK);
            for (disabled = 0; disabled < 2; ++disabled)
            {
                uint32_t *image;
                tkui_set_enabled(value->rating, !disabled);
                CHECK(tkui_rating_control_set_value(value->rating, disabled ? -1 : 3.5) == TKUI_OK);
                CHECK(tkui_rating_control_set_placeholder_value(value->rating, 2.25) == TKUI_OK);
                image = pixels(value);
                if (image)
                {
                    int width = value->window->size.pixel_width;
                    int height = value->window->size.pixel_height;
                    size_t bytes = (size_t)width * height * sizeof(*image);
                    uint32_t *reference = (uint32_t *)malloc(bytes);
                    tkui_raster_surface surface = { 0 };
                    CHECK(reference);
                    if (reference)
                    {
                        memcpy(reference, image, bytes);
                        surface.pixels = image;
                        surface.width = surface.stride_pixels = width;
                        surface.height = height;
                        surface.alpha = 0xff000000;
                        surface.clip.left = 30;
                        surface.clip.right = width / 2;
                        surface.clip.bottom = height;
                        CHECK(tkui_raster_fill(&surface,
                                               value->app->state.effective_theme.background));
                        CHECK(tkui_sdl_app_text_draw(&surface, value->window) == TKUI_SDL_OK);
                        CHECK(!memcmp(reference, image, bytes));
                        free(reference);
                    }
                }
                free(image);
            }
        }
    }
    tkui_set_enabled(value->rating, 1);
    for (alignment = TKUI_TEXT_LEFT; alignment <= TKUI_TEXT_RIGHT; ++alignment)
    {
        compact(value, 0, (tkui_text_align)alignment);
        compact(value, 18, (tkui_text_align)alignment);
    }
    value->window->size.display_scale = 1.25f;
    compact(value, 18, TKUI_TEXT_CENTER);
    style.override_mask = TKUI_STYLE_BACKGROUND | TKUI_STYLE_TEXT | TKUI_STYLE_BORDER;
    style.background = 0x123456;
    style.text = 0x00ff00;
    style.border = 0xff00ff;
    CHECK(tkui_set_style(value->rating, &style) == TKUI_OK);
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
        free(normal);
        free(contrast);
        value->app->state.high_contrast = 0;
    }
    value->window->size.display_scale = 1;
    memset(&style, 0, sizeof(style));
    CHECK(tkui_set_style(value->rating, &style) == TKUI_OK);
    CHECK(tkui_app_set_preset(value->app, TKUI_THEME_GOLD, TKUI_THEME_MODE_LIGHT) == TKUI_OK);
}

/**
 * @brief Checks transitions and immediate animation stops at read_only/hide/HC.
 * @param value Live visible scene, not NULL.
 * @return Returns nothing; leaves the animation disabled without any active channels.
 */
static void motion(scene *value)
{
    tkui_widget *node = value->rating;
    value->app->state.animate_controls = 1;
    tkui_sdl_app_motion_reset(value->window);
    node->state.hover = 1;
    tkui_sdl_app_motion_update(node, 1000);
    CHECK(node->state.hover_motion.duration == 120);
    node->state.pressed = 1;
    tkui_sdl_app_motion_update(node, 1060);
    CHECK(node->state.press_motion.duration == 85);
    node->state.hover = 0;
    tkui_sdl_app_motion_update(node, 1060);
    CHECK(node->state.hover_motion.from > 0 && node->state.hover_motion.target == 0);
    CHECK(tkui_rating_control_set_read_only(node, 1) == TKUI_OK);
    CHECK(!node->state.hover_motion.duration && !node->state.press_motion.duration);
    CHECK(tkui_rating_control_set_read_only(node, 0) == TKUI_OK);
    node->state.hover = 1;
    tkui_sdl_app_motion_update(node, 2000);
    tkui_set_visible(node, 0);
    CHECK(!node->state.hover_motion.duration && !node->state.press_motion.duration);
    tkui_set_visible(node, 1);
    value->app->state.high_contrast = 1;
    node->state.hover = 1;
    tkui_sdl_app_motion_update(node, 3000);
    CHECK(!node->state.hover_motion.duration && !node->state.press_motion.duration);
    value->app->state.high_contrast = 0;
    value->app->state.animate_controls = 0;
    node->state.hover = node->state.pressed = 0;
    tkui_sdl_app_motion_reset(value->window);
}

/**
 * @brief Checks arrows, fractions, revert, read_only, pointer preview and lifecycle callbacks.
 * @param value Live visible scene with actual SDL window, not NULL.
 * @return Returns nothing; the last CHANGE closes the window.
 */
static void input(scene *value)
{
    tkui_rating_placement placement;
    tkui_widget *editor = tkui_edit_line_utf8(value->window, "Focus target");
    int x, y, changes;
    CHECK(editor);
    key(value, SDLK_HOME, 0);
    tkui_focus(value->rating);
    tkui_focus(editor);
    CHECK(value->window->input.focused == editor->state.id);
    CHECK(editor->edit->focused);
    CHECK(tkui_on_event_utf8(value->rating, receive, value, NULL) == TKUI_OK);
    CHECK(tkui_rating_control_set_value(value->rating, 2.5) == TKUI_OK);
    key(value, SDLK_LEFT, 0);
    CHECK(tkui_rating_control_get_value(value->rating) == 2);
    key(value, SDLK_RIGHT, 0);
    CHECK(tkui_rating_control_get_value(value->rating) == 3);
    key(value, SDLK_END, 0);
    CHECK(tkui_rating_control_get_value(value->rating) == 5);
    key(value, SDLK_DELETE, 0);
    CHECK(tkui_rating_control_get_value(value->rating) == -1);
    key(value, SDLK_SPACE, 0);
    CHECK(tkui_rating_control_get_value(value->rating) == 1);
    key(value, SDLK_RETURN, 0);
    CHECK(tkui_rating_control_get_value(value->rating) == -1);
    CHECK(tkui_rating_control_set_clear_enabled(value->rating, 0) == TKUI_OK);
    key(value, SDLK_HOME, 0);
    key(value, SDLK_LEFT, 0);
    key(value, SDLK_DELETE, 0);
    CHECK(tkui_rating_control_get_value(value->rating) == 1);
    CHECK(tkui_rating_control_set_clear_enabled(value->rating, 1) == TKUI_OK);
    CHECK(tkui_rating_control_set_read_only(value->rating, 1) == TKUI_OK);
    key(value, SDLK_END, 0);
    CHECK(tkui_rating_control_get_value(value->rating) == 1);
    CHECK(tkui_rating_control_set_read_only(value->rating, 0) == TKUI_OK);
    placement = value->rating->button->rating_layout;
    x = placement.stars.left + 2 * (placement.item_size + placement.spacing) +
        placement.item_size / 2;
    y = (placement.stars.top + placement.stars.bottom) / 2;
    pointer(value, SDL_EVENT_MOUSE_MOTION, x, y);
    frame(value);
    CHECK(value->rating->rating.preview == 3 && tkui_rating_control_get_value(value->rating) == 1);
    pointer(value, SDL_EVENT_MOUSE_BUTTON_DOWN, x, y);
    pointer(value, SDL_EVENT_MOUSE_BUTTON_UP, x, y);
    frame(value);
    CHECK(tkui_rating_control_get_value(value->rating) == 3);
    CHECK(tkui_on_event(value->rating, receive_classic, value, NULL) == TKUI_OK);
    pointer(value, SDL_EVENT_MOUSE_BUTTON_DOWN, x, y);
    pointer(value, SDL_EVENT_MOUSE_BUTTON_UP, x, y);
    frame(value);
    CHECK(tkui_rating_control_get_value(value->rating) == -1);
    changes = value->changes;
    pointer(value, SDL_EVENT_MOUSE_BUTTON_DOWN, x, y);
    frame(value);
    tkui_focus(editor);
    CHECK(editor->edit->focused && !value->window->input.captured);
    CHECK(value->rating->rating.preview == -1);
    pointer(value, SDL_EVENT_MOUSE_BUTTON_UP, x, y);
    frame(value);
    CHECK(value->changes == changes);
    pointer(value, SDL_EVENT_MOUSE_BUTTON_DOWN, x, y);
    frame(value);
    CHECK(value->window->input.captured);
    tkui_set_enabled(value->rating, 0);
    CHECK(!value->window->input.captured && value->rating->rating.preview == -1);
    pointer(value, SDL_EVENT_MOUSE_BUTTON_UP, x, y);
    frame(value);
    CHECK(value->changes == changes);
    tkui_set_enabled(value->rating, 1);
    pointer(value, SDL_EVENT_MOUSE_BUTTON_DOWN, x, y);
    frame(value);
    CHECK(tkui_rating_control_set_read_only(value->rating, 1) == TKUI_OK);
    CHECK(!value->window->input.captured);
    pointer(value, SDL_EVENT_MOUSE_BUTTON_UP, x, y);
    frame(value);
    CHECK(value->changes == changes);
    CHECK(tkui_rating_control_set_read_only(value->rating, 0) == TKUI_OK);
    value->action = 1;
    key(value, SDLK_END, 0);
    CHECK(tkui_rating_control_get_value(value->rating) == 2.5);
    value->action = 2;
    key(value, SDLK_END, 0);
    CHECK(value->window->state.dead && !value->window->native && !value->window->canvas);
}

/**
 * @brief Performs public RatingControl checks and controls the release of resources.
 * @return Zero on success, one on factory, property, input or rendering error.
 */
int main(void)
{
    scene value = { 0 };
    SDL_Window **windows;
    int count;
    size_t live = tkui_test_live_allocations();
    value.app = tkui_app_create();
    CHECK(value.app);
    if (!value.app)
    {
        return 1;
    }
    value.window = tkui_window_create_utf8(value.app, "public RatingControl", 600, 300);
    value.rating = tkui_rating_control(value.window, 3.5);
    value.peer = tkui_button_utf8(value.window, "Neighbor");
    CHECK(value.window && value.rating && value.peer);
    windows = SDL_GetWindows(&count);
    value.native = windows && count == 1 ? windows[0] : NULL;
    SDL_free(windows);
    CHECK(value.native);
    if (value.rating && value.peer && value.native)
    {
        factories(&value);
        properties(&value);
        rendering(&value);
        tkui_window_show(value.window);
        frame(&value);
        CHECK(SDL_SyncWindow(value.native));
        frame(&value);
        motion(&value);
        input(&value);
    }
    tkui_app_destroy(value.app);
    CHECK(tkui_test_live_allocations() == live);
    return failures ? 1 : 0;
}
