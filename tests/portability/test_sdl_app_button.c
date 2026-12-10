/** @file test_sdl_app_button.c @brief Public SDL Button: text, real pixels, input and lifetime. */
#define SDL_MAIN_HANDLED
#include "../../src/platform/tkui_sdl_app_internal.h"
#include "../../src/platform/tkui_sdl_app_button_internal.h"
#include "../../src/platform/tkui_sdl_app_menu_panel_internal.h"
#include <tactik/core/tkui_button_visual.h>
#include <tactik/tkui_utf8.h>
#include "../tkui_test_hooks.h"
#include <SDL3/SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>
#include <limits.h>
#include <tactik/core/tkui_file.h>
#include <tactik/core/tkui_raster_image.h>
#include "../picture_resources.h"

static int failures;

/** @brief The context lives until app_destroy; the UI handles belong to app/window. */
typedef struct scene
{
    tkui_app *app;
    tkui_window *window;
    tkui_widget *primary, *peer;
    SDL_Window *native;
    int clicks, classic_clicks, destroyed, close_on_click, change_mode_on_click;
    int changes, pending_click, close_on_change, replace_on_change;
    int repeat_action;
    int image_on_click;
    int commands, clear_on_menu;
} scene;

/** @brief Borrowing scene only during PRESS/HOVER test for diagnostics of rare crash. */
static const scene *diagnostic_scene;

/**
 * @brief Logs the violation regardless of the build configuration.
 * @param condition Nonzero on success.
 * @param expression Borrowed expression; not NULL.
 * @param line Source line number of the check.
 * @return Returns nothing; increases failures and outputs SDL diagnostics.
 */
static void check(int condition, const char *expression, int line)
{
    if (!condition)
    {
        ++failures;
        fprintf(stderr, "%d: %s; SDL: %s\n", line, expression, SDL_GetError());
        if (diagnostic_scene && diagnostic_scene->window && !diagnostic_scene->window->state.dead)
        {
            const tkui_sdl_input *input = &diagnostic_scene->window->input;
            fprintf(stderr,
                    "clicks=%d keyboard=%d focused=%llu primary=%llu pressed=%d "
                    "captured=%llu key_owner=%llu native_focus=%d status=%d\n",
                    diagnostic_scene->clicks,
                    input->keyboard_active,
                    (unsigned long long)input->focused,
                    (unsigned long long)diagnostic_scene->primary->state.id,
                    diagnostic_scene->primary->state.pressed,
                    (unsigned long long)input->captured,
                    (unsigned long long)input->key_owner,
                    SDL_GetKeyboardFocus() == diagnostic_scene->native,
                    diagnostic_scene->app->state.last_status);
        }
    }
}

/** @brief Calculates the tested expression once. */
#define CHECK(expression) check((expression) != 0, #expression, __LINE__)

/**
 * @brief Runs the actual prepare/event/render and exits run with the quit event.
 * @param value Borrowed live scene UI thread; not NULL, callback can close the window.
 * @return Returns nothing; checks for successful completion of run.
 */
static void frame(scene *value)
{
    SDL_Event event = { 0 };
    event.type = SDL_EVENT_QUIT;
    CHECK(SDL_PushEvent(&event));
    CHECK(tkui_app_run(value->app) == 0);
}

/**
 * @brief Draws the scene without reading the system policy, keeping the synthetic DPI/HC test.
 * @param value Borrowed visible scene with live canvas; not NULL.
 * @return Returns nothing; prepares the text layout and the actual SDL framebuffer.
 */
static void paint(scene *value)
{
    CHECK(tkui_sdl_app_text_layout(value->window) == TKUI_OK);
    CHECK(tkui_sdl_canvas_invalidate(value->window->canvas, NULL) == TKUI_SDL_OK);
    CHECK(tkui_sdl_canvas_render(value->window->canvas,
                                 value->app->state.effective_theme.background,
                                 tkui_sdl_app_text_draw,
                                 value->window) == TKUI_SDL_OK);
}

/**
 * @brief Reads an independent ARGB8888 snapshot of the actual client interface.
 * @param value Borrowed scene after paint; not NULL, sizes confirmed by SDK.
 * @return A snapshot that is free or NULL on read/memory error.
 */
static uint32_t *read_frame(scene *value)
{
    SDL_Surface *surface = SDL_GetWindowSurface(value->native);
    int width = value->window->size.pixel_width, height = value->window->size.pixel_height;
    uint32_t *pixels;
    CHECK(surface && surface->w == width && surface->h == height);
    if (!surface || surface->w != width || surface->h != height)
    {
        return NULL;
    }
    pixels = (uint32_t *)malloc((size_t)width * height * sizeof(*pixels));
    CHECK(pixels);
    if (!pixels)
    {
        return NULL;
    }
    if (!SDL_LockSurface(surface))
    {
        CHECK(0);
        free(pixels);
        return NULL;
    }
    CHECK(SDL_ConvertPixels(width,
                            height,
                            surface->format,
                            surface->pixels,
                            surface->pitch,
                            SDL_PIXELFORMAT_ARGB8888,
                            pixels,
                            width * 4));
    SDL_UnlockSurface(surface);
    return pixels;
}

/**
 * @brief Checks committed UTF-8 without changing the state, including the original ports.
 * @param value Borrowed scene with live primary; not NULL.
 * @param expected Borrowed UTF-8 up to 127 bytes; not NULL.
 * @return Returns nothing; checks for no getter allocations.
 */
static void check_text(scene *value, const char *expected)
{
    char text[128];
    tkui_test_fail_allocations_after(0);
    CHECK(tkui_get_text_utf8(value->primary, text, sizeof(text)) == strlen(expected) + 1);
    tkui_test_reset_allocations();
    CHECK(!strcmp(text, expected));
}

/**
 * @brief Considers release of binding after return of active CLICK callback.
 * @param context Borrowed scene before app_destroy; not NULL.
 * @return Returns nothing; increases the counter, UI handles are not renamed.
 */
static void binding_destroyed(void *context)
{
    ++((scene *)context)->destroyed;
}

/**
 * @brief Checks UTF-8 CLICK, reloads the image and closes the window on test request.
 * @param event Borrowing variable event before returning; not NULL.
 * @param context Borrowing scene until end of run; not NULL.
 * @return Returns nothing; the button/SDK memory remains alive until the callback is complete.
 */
static void clicked(tkui_event_utf8 *event, void *context)
{
    scene *value = (scene *)context;
    if (event->type == TKUI_CLICK)
    {
        CHECK(event->source == value->primary && event->index == -1 && !event->value);
        CHECK(!event->text && !event->data && value->app->state.dispatch_depth > 0);
        ++value->clicks;
        if (value->image_on_click)
        {
#ifdef _WIN32
            CHECK(tkui_button_load_resource(value->primary,
                                            NULL,
                                            (const wchar_t *)(uintptr_t)TEST_PICTURE_BITMAP,
                                            (const wchar_t *)(uintptr_t)2) == TKUI_OK);
#else
            CHECK(tkui_button_load_file_utf8(value->primary, "button-image.png") == TKUI_OK);
#endif
        }
        if (value->change_mode_on_click)
        {
            CHECK(tkui_button_set_click_mode(value->primary, TKUI_CLICK_HOVER) == TKUI_OK);
        }
        if (value->close_on_click)
        {
            int destroyed = value->destroyed;
            tkui_window_destroy(value->window);
            CHECK(value->window->state.dead && value->primary->state.dead);
            CHECK(value->window->native && value->window->canvas && value->window->close_pending);
            CHECK(value->destroyed == destroyed);
        }
    }
}

/**
 * @brief Checks the classic ABI of the same CLICK path without the string payload.
 * @param event Borrowing event before return; not NULL.
 * @param context Borrowing scene until end of run; not NULL.
 * @return Returns nothing; increases classic_clicks only for CLICK.
 */
static void classic_clicked(tkui_event *event, void *context)
{
    scene *value = (scene *)context;
    if (event->type == TKUI_CLICK)
    {
        CHECK(event->source == value->primary && event->index == -1 && !event->text);
        ++value->classic_clicks;
    }
}

/**
 * @brief Places the pointer phase in the queue with the translation of the physical coordinates into the SDL unit of the window.
 * @param value Borrowed live scene; not NULL.
 * @param type SDL_EVENT_MOUSE_BUTTON_DOWN or UP.
 * @param x Physical x coordinate, including outside the window for checking the undo.
 * @param y Physical y coordinate.
 * @return Returns nothing; capture belongs to the shared router.
 */
static void pointer(scene *value, Uint32 type, int x, int y)
{
    SDL_Event event = { 0 };
    event.type = type;
    event.button.windowID = SDL_GetWindowID(value->native);
    event.button.button = SDL_BUTTON_LEFT;
    event.button.clicks = 1;
    event.button.x = (float)x * value->window->size.width / value->window->size.pixel_width;
    event.button.y = (float)y * value->window->size.height / value->window->size.pixel_height;
    CHECK(SDL_PushEvent(&event));
}

/**
 * @brief Puts the mouse movement into the actual SDL queue without clicking a button.
 * @param value Borrowed live scene; not NULL.
 * @param x The physical x coordinate that is allowed to be negative for the component to go beyond.
 * @param y Physical y coordinate.
 * @return Returns nothing; checks the delivery of the event.
 */
static void move(scene *value, int x, int y)
{
    SDL_Event event = { 0 };
    event.type = SDL_EVENT_MOUSE_MOTION;
    event.motion.windowID = SDL_GetWindowID(value->native);
    event.motion.x = (float)x * value->window->size.width / value->window->size.pixel_width;
    event.motion.y = (float)y * value->window->size.height / value->window->size.pixel_height;
    CHECK(SDL_PushEvent(&event));
}

/**
 * @brief Puts the key phase in the queue with the confirmation of the logical window focus.
 * @param value Borrowed live scene; not NULL.
 * @param key SPACE/RETURN/TAB.
 * @param down A non-zero value for keydown, otherwise keyup.
 * @return Returns nothing; recall keydown is checked by recall without keyup.
 */
static void key(scene *value, SDL_Keycode key, int down)
{
    SDL_Event event = { 0 };
    event.type = SDL_EVENT_WINDOW_FOCUS_GAINED;
    event.window.windowID = SDL_GetWindowID(value->native);
    CHECK(SDL_PushEvent(&event));
    memset(&event, 0, sizeof(event));
    event.type = down ? SDL_EVENT_KEY_DOWN : SDL_EVENT_KEY_UP;
    event.key.windowID = SDL_GetWindowID(value->native);
    event.key.key = key;
    CHECK(SDL_PushEvent(&event));
}

/**
 * @brief Checks the atomicity of the factory and setter at each available TUI allocation refusal.
 * @param value A borrowed scene with a live primary and no active input; not NULL.
 * @return Returns nothing; the temporary windows close, the main caption remains A.
 */
static void test_transactions(scene *value)
{
    int attempt, succeeded = 0;
    for (attempt = 0; attempt < 24 && !succeeded; ++attempt)
    {
        tkui_window *window = tkui_window_create_utf8(value->app, "button OOM", 100, 80);
        size_t baseline;
        tkui_widget_id last_id;
        tkui_widget *created;
        CHECK(window);
        if (!window)
        {
            break;
        }
        baseline = tkui_test_live_allocations();
        last_id = value->app->state.last_widget_id;
        tkui_test_fail_allocations_after(attempt);
        created = tkui_button_utf8(window, "A");
        tkui_test_reset_allocations();
        if (!created)
        {
            CHECK(tkui_app_last_status(value->app) == TKUI_ERROR_MEMORY);
            CHECK(value->app->state.last_widget_id == last_id);
            CHECK(!tkui_window_root(window)->state.first_child);
            CHECK(tkui_test_live_allocations() == baseline);
        }
        else
        {
            succeeded = 1;
        }
        tkui_window_destroy(window);
    }
    CHECK(succeeded);
    CHECK(tkui_set_text_utf8(value->primary, "A") == TKUI_OK);
    succeeded = 0;
    for (attempt = 0; attempt < 24 && !succeeded; ++attempt)
    {
        size_t baseline = tkui_test_live_allocations();
        tkui_status status;
        tkui_test_fail_allocations_after(attempt);
        status = tkui_set_text_utf8(value->primary, "AA");
        tkui_test_reset_allocations();
        if (status != TKUI_OK)
        {
            CHECK(status == TKUI_ERROR_MEMORY);
            check_text(value, "A");
            CHECK(tkui_test_live_allocations() == baseline);
        }
        else
        {
            succeeded = 1;
            check_text(value, "AA");
        }
    }
    CHECK(succeeded);
    CHECK(tkui_set_text_utf8(value->primary, "A") == TKUI_OK);
    CHECK(!tkui_button_utf8(value->primary, "bad parent"));
    CHECK(!tkui_button_utf8(value->window, "\xc0\xaf"));
    CHECK(tkui_button_set_variant(value->primary, (tkui_button_variant)99) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_button_set_variant(value->peer, TKUI_BUTTON_SECONDARY) == TKUI_OK);
    CHECK(tkui_button_get_variant(value->peer) == TKUI_BUTTON_SECONDARY);
}

/**
 * @brief Compares the button's unshaded gradient and border with the actual pixels.
 * @param value Borrowing scene with primary placed; not NULL, focus/hover/press disabled.
 * @return Returns nothing; snapshot is released before return.
 */
static void check_colors(scene *value)
{
    /* A preset change can settle the button's font metrics during the first paint. */
    paint(value);
    tkui_button_appearance appearance;
    tkui_core_rect bounds = value->primary->state.layout_bounds;
    const tkui_theme *theme = &value->app->state.effective_theme;
    uint32_t *pixels;
    int width = value->window->size.pixel_width;
    int y = (bounds.top + bounds.bottom) / 2;
    int x = bounds.left + (theme->surface_effect == TKUI_SURFACE_EFFECT_NEUMORPHIC
                               ? tkui_sdl_app_px(value->window, 9)
                               : 4);
    tkui_color fill, border, top;
    appearance.theme = theme;
    appearance.style = &value->primary->state.style;
    appearance.background = theme->background;
    if (!value->app->state.high_contrast &&
        (value->primary->state.style.override_mask & TKUI_STYLE_BACKGROUND))
    {
        appearance.background = value->primary->state.style.background;
    }
    appearance.parent_background = theme->background;
    appearance.variant = value->primary->state.button.variant;
    appearance.enabled = tkui_get_enabled(value->primary);
    appearance.selected = (value->primary->state.kind == TKUI_TOGGLE_BUTTON ||
                           value->primary->state.kind == TKUI_TOGGLE_SPLIT_BUTTON) &&
                          value->primary->state.checked != TKUI_UNCHECKED;
    appearance.high_contrast = value->app->state.high_contrast;
    appearance.invalid = value->primary->state.validation.invalid;
    fill = tkui_core_button_fill(&appearance, 0, 0);
    border = tkui_core_button_border(&appearance, fill);
    top = tkui_core_button_top(&appearance, fill, 0);
    if (value->primary->state.kind == TKUI_HYPERLINK_BUTTON)
    {
        fill = appearance.background;
        top = fill;
        border = tkui_core_hyperlink_border(&appearance);
    }
    pixels = read_frame(value);
    if (pixels)
    {
        tkui_color expected = 0;
        int shift;
        int span = bounds.bottom - bounds.top - 1;
        int offset = y - bounds.top;
        /* Sample the gradient beyond the relief band and away from the caption. */
        for (shift = 0; shift <= 16; shift += 8)
        {
            unsigned first = (top >> shift) & 255u;
            unsigned last = (fill >> shift) & 255u;
            expected |= ((first * (span - offset) + last * offset) / span) << shift;
        }
        CHECK((pixels[(size_t)y * width + x] & 0xffffffu) == expected);
        CHECK((pixels[(size_t)y * width + bounds.left] & 0xffffffu) == border);
    }
    free(pixels);
}

/**
 * @brief Publishes current/pending font resources for synthetic system policy/DPI.
 * @param value Borrowed live scene with scale/HC/theme recorded; not NULL.
 * @return 1 for successful stage/layout/commit, otherwise 0 with partial pending release.
 */
static int restage(scene *value)
{
    tkui_status status = tkui_sdl_app_text_stage(
        value->window, &value->app->state.effective_theme, value->app->state.high_contrast);
    if (status == TKUI_OK)
    {
        status = tkui_sdl_app_text_layout(value->window);
    }
    CHECK(status == TKUI_OK);
    tkui_sdl_app_text_finish(value->window, status == TKUI_OK);
    return status == TKUI_OK;
}

/**
 * @brief Prepares a neutral router and channels for comparing the CPU snapshots.
 * @param value A live visible scene with input connected; not NULL.
 * @return Returns nothing; cancels the gestures and saved pointer, keeping the pixel comparison.
 */
static void render_idle(scene *value)
{
    /* Otherwise, changing the height of the button will re-launch the hover at the coordinates of the previous frame. */
    CHECK(tkui_sdl_input_cancel_gestures(&value->window->input) == TKUI_SDL_OK);
    value->window->input.pointer_valid = 0;
    CHECK(tkui_sdl_input_refresh(&value->window->input) == TKUI_SDL_OK);
    tkui_sdl_app_motion_reset(value->window);
}

/**
 * @brief Checks the palette binding of all light/dark presets and the system priority HC/error.
 * @param value Borrowed visible scene with live primary; not NULL.
 * @return Returns nothing; returns a normal GOLD/LIGHT and an empty style without error.
 * @note Normalizes the idle state of the router and motion before comparison.
 */
static void test_colors(scene *value)
{
    tkui_style style = { 0 };
    int preset, mode, variant, enabled;
    tkui_set_enabled(value->primary, 0);
    tkui_set_enabled(value->primary, 1);
    /* Play SHOWN pointer inside the button before checking the neutral palette. */
    {
        SDL_Event event = { 0 };
        event.type = SDL_EVENT_MOUSE_MOTION;
        event.motion.windowID = SDL_GetWindowID(value->native);
        event.motion.x = (float)(value->primary->state.layout_bounds.left + 10) *
                         value->window->size.width / value->window->size.pixel_width;
        event.motion.y = (float)(value->primary->state.layout_bounds.top + 10) *
                         value->window->size.height / value->window->size.pixel_height;
        CHECK(SDL_PushEvent(&event));
        frame(value);
        CHECK(value->primary->state.hover);
    }
    render_idle(value);
    for (preset = TKUI_THEME_GOLD; preset < TKUI_THEME_PRESET_COUNT; ++preset)
    {
        for (mode = TKUI_THEME_MODE_LIGHT; mode <= TKUI_THEME_MODE_DARK; ++mode)
        {
            CHECK(tkui_app_set_preset(
                      value->app, (tkui_theme_preset)preset, (tkui_theme_mode)mode) == TKUI_OK);
            for (variant = TKUI_BUTTON_PRIMARY; variant <= TKUI_BUTTON_SUBTLE; ++variant)
            {
                CHECK(tkui_button_set_variant(value->primary, (tkui_button_variant)variant) ==
                      TKUI_OK);
                for (enabled = 0; enabled <= 1; ++enabled)
                {
                    tkui_set_enabled(value->primary, enabled);
                    check_colors(value);
                }
            }
        }
    }
    value->app->state.high_contrast = 1;
    value->app->state.animate_controls = 0;
    value->app->state.effective_theme.background = 0;
    value->app->state.effective_theme.surface = 0;
    value->app->state.effective_theme.control_border = 0xffffffu;
    value->app->state.effective_theme.text = 0xffffffu;
    value->app->state.effective_theme.accent = 0xffff00u;
    value->app->state.effective_theme.accent_text = 0;
    value->app->state.effective_theme.error = 0xff00ffu;
    if (restage(value))
    {
        style.override_mask = TKUI_STYLE_BACKGROUND | TKUI_STYLE_BORDER | TKUI_STYLE_TEXT;
        style.background = 0x123456u;
        style.border = 0x654321u;
        style.text = 0x012345u;
        CHECK(tkui_set_style(value->primary, &style) == TKUI_OK);
        CHECK(tkui_button_set_variant(value->primary, TKUI_BUTTON_PRIMARY) == TKUI_OK);
        check_colors(value);
        CHECK(tkui_set_validation_error_utf8(value->primary, "error") == TKUI_OK);
        check_colors(value);
        CHECK(tkui_set_validation_error_utf8(value->primary, NULL) == TKUI_OK);
    }
    memset(&style, 0, sizeof(style));
    CHECK(tkui_set_style(value->primary, &style) == TKUI_OK);
    CHECK(tkui_app_set_preset(value->app, TKUI_THEME_GOLD, TKUI_THEME_MODE_LIGHT) == TKUI_OK);
}

/**
 * @brief Compares the full row of a compact button with an independent high enough drawing.
 * @param value Borrowed visible scene with test DPI recorded; not NULL.
 * @param style Borrowed valid style; contains font size and padding.
 * @param alignment LEFT/CENTER/RIGHT.
 * @return Returns nothing; snapshots are released, layout remains compact.
 */
static void check_compact(scene *value, const tkui_style *style, tkui_text_align alignment)
{
    tkui_layout layout = tkui_layout_default();
    tkui_core_rect tall_bounds, compact_bounds;
    uint32_t *tall = NULL, *compact = NULL, *partial = NULL;
    int natural_width = 0, text_height = 0, tall_top, compact_top, x, y;
    int width = value->window->size.pixel_width, height = value->window->size.pixel_height;
    tkui_button_parts parts;
    CHECK(tkui_set_style(value->primary, style) == TKUI_OK);
    CHECK(tkui_set_text_align(value->primary, alignment) == TKUI_OK);
    layout.width = TKUI_FILL;
    layout.height = 120;
    CHECK(tkui_set_layout(value->primary, &layout) == TKUI_OK);
    CHECK(tkui_caption_view_measure(value->primary->button->view, &natural_width, &text_height) ==
          TKUI_OK);
    paint(value);
    tall_bounds = value->primary->state.layout_bounds;
    tall_top = tall_bounds.top + (tall_bounds.bottom - tall_bounds.top - text_height) / 2;
    tall = read_frame(value);
    layout.height = (int)((text_height + 2) / value->window->size.display_scale);
    if (layout.height * value->window->size.display_scale < text_height + 2)
    {
        /* Rounding up without the C99 test dependency on a separate libm. */
        layout.height++;
    }
    CHECK(tkui_set_layout(value->primary, &layout) == TKUI_OK);
    paint(value);
    compact_bounds = value->primary->state.layout_bounds;
    compact_top =
        compact_bounds.top + (compact_bounds.bottom - compact_bounds.top - text_height) / 2;
    compact = read_frame(value);
    /* Compare the full text; the separator and the arrow have their own height geometry. */
    CHECK(tkui_core_button_parts_layout(&compact_bounds,
                                        tkui_sdl_app_button_menu_kind(value->primary->state.kind)
                                            ? tkui_sdl_app_px(value->window, 32)
                                            : 0,
                                        &parts));
    CHECK(compact_bounds.left >= 0 && compact_bounds.right <= width);
    CHECK(tall_top >= 0 && tall_top + text_height <= height);
    CHECK(compact_top >= compact_bounds.top && compact_top + text_height <= compact_bounds.bottom);
    if (tall && compact)
    {
        for (y = 0; y < text_height; ++y)
        {
            for (x = compact_bounds.left; x < parts.primary.right; ++x)
            {
                if (compact[(size_t)(compact_top + y) * width + x] !=
                    tall[(size_t)(tall_top + y) * width + x])
                {
                    CHECK(0);
                    goto cleanup;
                }
            }
        }
        if (alignment == TKUI_TEXT_CENTER && style->padding == 7)
        {
            tkui_core_rect dirty = compact_bounds;
            dirty.left = (dirty.left + dirty.right) / 2;
            CHECK(tkui_sdl_canvas_invalidate(value->window->canvas, &dirty) == TKUI_SDL_OK);
            CHECK(tkui_sdl_canvas_render(value->window->canvas,
                                         value->app->state.effective_theme.background,
                                         tkui_sdl_app_text_draw,
                                         value->window) == TKUI_SDL_OK);
            partial = read_frame(value);
            CHECK(partial && !memcmp(compact, partial, (size_t)width * height * sizeof(*compact)));
        }
    }

cleanup:
    free(tall);
    free(compact);
    free(partial);
}

/**
 * @brief Checks compact text with two DPIs, different fonts, paddings and alignments.
 * @param value Borrowed visible scene with live primary; not NULL.
 * @return Returns nothing; SDK DPI/desktop settings do not change, layout/font restores.
 * @note Starts comparison with neutral pointer/gesture/motion channels.
 */
static void test_compact_pixels(scene *value)
{
    const int sizes[] = { 12, 21, 37 }, paddings[] = { 0, 7, 100 };
    float original_scale = value->window->size.display_scale;
    tkui_style style = { 0 };
    tkui_layout layout = tkui_layout_default();
    size_t size, padding;
    int scale, alignment;
    render_idle(value);
    CHECK(tkui_set_text_utf8(value->primary, "A A\xcc\x81gy") == TKUI_OK);
    style.override_mask = TKUI_STYLE_BACKGROUND | TKUI_STYLE_BORDER | TKUI_STYLE_TEXT |
                          TKUI_STYLE_RADIUS | TKUI_STYLE_PADDING | TKUI_STYLE_FONT_SIZE |
                          TKUI_STYLE_FONT_UNDERLINE | TKUI_STYLE_FONT_STRIKEOUT;
    style.text = 0xffffffu;
    for (scale = 0; scale < 2; ++scale)
    {
        value->window->size.display_scale = original_scale * (scale ? 1.5f : 1.0f);
        if (!restage(value))
        {
            break;
        }
        for (size = 0; size < sizeof(sizes) / sizeof(sizes[0]); ++size)
        {
            style.font_size = sizes[size];
            style.font_underline = size == 1;
            style.font_strikeout = size == 1;
            for (padding = 0; padding < sizeof(paddings) / sizeof(paddings[0]); ++padding)
            {
                style.padding = paddings[padding];
                for (alignment = TKUI_TEXT_LEFT; alignment <= TKUI_TEXT_RIGHT; ++alignment)
                {
                    check_compact(value, &style, (tkui_text_align)alignment);
                }
            }
        }
    }
    /* Getter/refresh returns the actual zoom and also recreates the font of the neighboring button. */
    tkui_window_update_layout(value->window);
    CHECK(tkui_app_last_status(value->app) == TKUI_OK);
    CHECK(value->window->size.display_scale == original_scale);
    memset(&style, 0, sizeof(style));
    CHECK(tkui_set_style(value->primary, &style) == TKUI_OK);
    CHECK(tkui_set_text_utf8(value->primary, "A") == TKUI_OK);
    layout.width = TKUI_FILL;
    layout.height = 40;
    CHECK(tkui_set_layout(value->primary, &layout) == TKUI_OK);
    frame(value);
}

/**
 * @brief Tests PRESS/HOVER, gesture cancellation when changing mode and nested switch from CLICK.
 * @param value Borrowed visible scene with two buttons; not NULL.
 * @return Returns nothing; removes the temporary binding, restores the RELEASE and the
 * FOCUS_LOST delivery state. External focus loss SDK is not mixed with the synthetic focus
 * script.
 */
static void test_click_modes(scene *value)
{
    tkui_core_rect bounds = value->primary->state.layout_bounds;
    int x = (bounds.left + bounds.right) / 2, y = (bounds.top + bounds.bottom) / 2;
    bool focus_lost_enabled = SDL_EventEnabled(SDL_EVENT_WINDOW_FOCUS_LOST);
    diagnostic_scene = value;
    /* Here we set the logical focus by synthetic events. The external WSLg/WM FOCUS_LOST should not
       interrupt this script; its handling is checked in test_sdl_input.c. */
    SDL_SetEventEnabled(SDL_EVENT_WINDOW_FOCUS_LOST, false);
    SDL_FlushEvent(SDL_EVENT_WINDOW_FOCUS_LOST);
    CHECK(tkui_button_get_click_mode(value->primary) == TKUI_CLICK_RELEASE);
    CHECK(tkui_button_set_click_mode(value->primary, (tkui_click_mode)-1) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_button_set_click_mode(value->window, TKUI_CLICK_PRESS) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_on_event_utf8(value->primary, clicked, value, NULL) == TKUI_OK);
    CHECK(tkui_button_set_click_mode(value->primary, TKUI_CLICK_PRESS) == TKUI_OK);
    CHECK(tkui_button_get_click_mode(value->primary) == TKUI_CLICK_PRESS);
    pointer(value, SDL_EVENT_MOUSE_BUTTON_DOWN, x, y);
    pointer(value, SDL_EVENT_MOUSE_BUTTON_DOWN, x, y);
    frame(value);
    CHECK(value->clicks == 1 && value->primary->state.pressed);
    pointer(value, SDL_EVENT_MOUSE_BUTTON_UP, x, y);
    frame(value);
    CHECK(value->clicks == 1 && !value->window->input.captured);
    key(value, SDLK_SPACE, 1);
    key(value, SDLK_SPACE, 1);
    frame(value);
    CHECK(value->clicks == 2 && value->primary->state.pressed);
    key(value, SDLK_SPACE, 0);
    frame(value);
    CHECK(value->clicks == 2 && !value->primary->state.pressed);

    CHECK(tkui_button_set_click_mode(value->primary, TKUI_CLICK_RELEASE) == TKUI_OK);
    pointer(value, SDL_EVENT_MOUSE_BUTTON_DOWN, x, y);
    frame(value);
    CHECK(value->primary->state.pressed);
    CHECK(tkui_button_set_click_mode(value->primary, TKUI_CLICK_PRESS) == TKUI_OK);
    CHECK(!value->primary->state.pressed && !value->window->input.captured);
    pointer(value, SDL_EVENT_MOUSE_BUTTON_UP, x, y);
    frame(value);
    CHECK(value->clicks == 2);
    key(value, SDLK_RETURN, 1);
    frame(value);
    CHECK(value->clicks == 3 && value->window->input.key_owner);
    CHECK(tkui_button_set_click_mode(value->primary, TKUI_CLICK_RELEASE) == TKUI_OK);
    CHECK(!value->primary->state.pressed && !value->window->input.key_owner);
    key(value, SDLK_RETURN, 0);
    frame(value);
    CHECK(value->clicks == 3);

    CHECK(tkui_button_set_click_mode(value->primary, TKUI_CLICK_HOVER) == TKUI_OK);
    tkui_focus(value->peer);
    move(value, -10, -10);
    move(value, x, y);
    frame(value);
    CHECK(value->clicks == 4 && tkui_has_focus(value->peer));
    move(value, x + 1, y);
    pointer(value, SDL_EVENT_MOUSE_BUTTON_DOWN, x, y);
    pointer(value, SDL_EVENT_MOUSE_BUTTON_UP, x, y);
    frame(value);
    CHECK(value->clicks == 4 && !value->window->input.captured && tkui_has_focus(value->peer));
    tkui_focus(value->primary);
    key(value, SDLK_SPACE, 1);
    key(value, SDLK_SPACE, 0);
    key(value, SDLK_RETURN, 1);
    key(value, SDLK_RETURN, 0);
    frame(value);
    CHECK(value->clicks == 4 && !value->primary->state.pressed);
    tkui_set_enabled(value->primary, 0);
    move(value, -10, -10);
    move(value, x, y);
    frame(value);
    CHECK(value->clicks == 4);
    tkui_set_enabled(value->primary, 1);
    CHECK(value->clicks == 4);
    move(value, -10, -10);
    move(value, x, y);
    frame(value);
    CHECK(value->clicks == 5);

    CHECK(tkui_button_set_click_mode(value->primary, TKUI_CLICK_PRESS) == TKUI_OK);
    value->change_mode_on_click = 1;
    /* Disable above removed focus: Hover intentionally does not restore it. */
    tkui_focus(value->primary);
    key(value, SDLK_RETURN, 1);
    frame(value);
    CHECK(value->clicks == 6 && !value->window->input.key_owner && !value->primary->state.pressed);
    CHECK(tkui_button_get_click_mode(value->primary) == TKUI_CLICK_HOVER);
    key(value, SDLK_RETURN, 0);
    frame(value);
    CHECK(value->clicks == 6);
    value->change_mode_on_click = 0;
    CHECK(tkui_button_set_click_mode(value->primary, TKUI_CLICK_RELEASE) == TKUI_OK);
    CHECK(tkui_on_event_utf8(value->primary, NULL, NULL, NULL) == TKUI_OK);
    value->clicks = 0;
    SDL_SetEventEnabled(SDL_EVENT_WINDOW_FOCUS_LOST, focus_lost_enabled);
    diagnostic_scene = NULL;
}

/**
 * @brief Checks RELEASE CLICK, cancel out of bounds, disabled, key, Tab and both ABIs.
 * @param value Borrowed visible scene with two buttons; not NULL.
 * @return Returns nothing; the final CLICK closes the window, primary is no longer used.
 */
static void test_input(scene *value)
{
    tkui_core_rect bounds = value->primary->state.layout_bounds;
    int x = (bounds.left + bounds.right) / 2, y = (bounds.top + bounds.bottom) / 2;
    CHECK(tkui_on_event_utf8(value->primary, clicked, value, binding_destroyed) == TKUI_OK);
    pointer(value, SDL_EVENT_MOUSE_BUTTON_DOWN, x, y);
    frame(value);
    CHECK(!value->clicks && value->primary->state.pressed);
    pointer(value, SDL_EVENT_MOUSE_BUTTON_UP, x, y);
    frame(value);
    CHECK(value->clicks == 1 && !value->primary->state.pressed && !value->window->input.captured);
    pointer(value, SDL_EVENT_MOUSE_BUTTON_DOWN, x, y);
    pointer(value, SDL_EVENT_MOUSE_BUTTON_UP, -10, -10);
    frame(value);
    CHECK(value->clicks == 1 && !value->window->input.captured);
    tkui_set_enabled(value->primary, 0);
    pointer(value, SDL_EVENT_MOUSE_BUTTON_DOWN, x, y);
    pointer(value, SDL_EVENT_MOUSE_BUTTON_UP, x, y);
    frame(value);
    CHECK(value->clicks == 1);
    tkui_set_enabled(value->primary, 1);
    tkui_focus(value->primary);
    key(value, SDLK_SPACE, 1);
    key(value, SDLK_SPACE, 1);
    frame(value);
    CHECK(value->clicks == 1 && value->primary->state.pressed);
    key(value, SDLK_SPACE, 0);
    frame(value);
    CHECK(value->clicks == 2 && !value->primary->state.pressed);
    key(value, SDLK_TAB, 1);
    frame(value);
    CHECK(tkui_has_focus(value->peer));
    tkui_focus(value->primary);
    CHECK(tkui_on_event(value->primary, classic_clicked, value, NULL) == TKUI_OK);
    CHECK(value->destroyed == 1);
    key(value, SDLK_RETURN, 1);
    key(value, SDLK_RETURN, 0);
    frame(value);
    CHECK(value->classic_clicks == 1);
    CHECK(tkui_on_event_utf8(value->primary, clicked, value, binding_destroyed) == TKUI_OK);
    value->close_on_click = 1;
    key(value, SDLK_RETURN, 1);
    key(value, SDLK_RETURN, 0);
    frame(value);
    CHECK(value->window->state.dead && !value->window->native && !value->window->canvas);
    CHECK(value->destroyed == 2 && value->clicks == 3);
}

/**
 * @brief Checks the order of the ToggleButton CHANGE/CLICK and the already published bookmark.
 * @param event Borrowed snapshot before return; not NULL, CHANGE/CLICK without text/data.
 * @param context The borrowed scene of the checked button before returning run; not NULL.
 * @return Returns nothing; replaces the binding or closes the window from CHANGE on request.
 */
static void toggle_changed(tkui_event_utf8 *event, void *context)
{
    scene *value = (scene *)context;
    CHECK(event->source == value->primary && !event->text && !event->data && event->index == -1);
    if (event->type == TKUI_CHANGE)
    {
        CHECK(!value->pending_click);
        CHECK(event->value == (int)tkui_toggle_button_get_state(value->primary));
        ++value->changes;
        value->pending_click = 1;
        if (value->replace_on_change)
        {
            CHECK(tkui_on_event(value->primary, classic_clicked, value, NULL) == TKUI_OK);
        }
        if (value->close_on_change)
        {
            tkui_window_destroy(value->window);
            CHECK(value->window->state.dead && value->window->native && value->window->canvas);
        }
    }
    else if (event->type == TKUI_CLICK)
    {
        CHECK(value->pending_click && !event->value);
        value->pending_click = 0;
        ++value->clicks;
    }
}

/**
 * @brief Activates the keyboard button and checks the full cycle of the user mark.
 * @param value Borrowed visible scene ToggleButton; not NULL, binding set.
 * @param expected Expected mark after RELEASE; UNCHECKED/CHECKED/INDETERMINATE.
 * @return Does not return anything; CHANGE always precedes a single CLICK.
 */
static void toggle_cycle(scene *value, tkui_check_state expected)
{
    int before = value->clicks;
    tkui_focus(value->primary);
    key(value, SDLK_SPACE, 1);
    key(value, SDLK_SPACE, 0);
    frame(value);
    CHECK(value->clicks == before + 1 && value->changes == value->clicks);
    CHECK(!value->pending_click && tkui_toggle_button_get_state(value->primary) == expected);
}

/**
 * @brief Tests new choice properties without repeating common caption/compact pixel scripts.
 * @param app Borrowed live application without open SDK windows; not NULL.
 * @return Returns nothing; own window is closed from CHANGE, CLICK is suppressed.
 */
static void test_toggle(tkui_app *app)
{
    scene value = { 0 };
    SDL_Window **windows;
    int count;
    value.app = app;
    /* The previous scene closed before reading the test QUIT added by frame(). */
    SDL_FlushEvent(SDL_EVENT_QUIT);
    value.window = tkui_window_create_utf8(app, "toggle button", 600, 400);
    CHECK(value.window);
    if (!value.window)
    {
        return;
    }
    value.primary = tkui_toggle_button_utf8(value.window, "A");
    value.peer = tkui_toggle_button(value.window, L"Classic A");
    CHECK(value.primary && value.peer);
    windows = SDL_GetWindows(&count);
    value.native = windows && count == 1 ? windows[0] : NULL;
    SDL_free(windows);
    CHECK(value.native);
    if (!value.primary || !value.peer || !value.native)
    {
        tkui_window_destroy(value.window);
        return;
    }
    CHECK(tkui_get_kind(value.primary) == TKUI_TOGGLE_BUTTON);
    CHECK(tkui_button_get_variant(value.primary) == TKUI_BUTTON_SECONDARY);
    CHECK(tkui_button_get_click_mode(value.primary) == TKUI_CLICK_RELEASE);
    CHECK(!tkui_toggle_button_get_three_state(value.primary) && !tkui_get_checked(value.primary));
    CHECK(tkui_toggle_button_set_state(value.primary, TKUI_INDETERMINATE) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_toggle_button_set_state(value.primary, (tkui_check_state)99) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_toggle_button_set_three_state(value.window, 1) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_on_event_utf8(value.primary, toggle_changed, &value, NULL) == TKUI_OK);
    tkui_window_show(value.window);
    frame(&value);
    SDL_FlushEvent(SDL_EVENT_QUIT);
    /* The first software surface in Wayland recreates the mapping: we process it HIDDEN/SHOWN. */
    CHECK(SDL_SyncWindow(value.native));
    frame(&value);
    SDL_FlushEvent(SDL_EVENT_QUIT);
    toggle_cycle(&value, TKUI_CHECKED);
    toggle_cycle(&value, TKUI_UNCHECKED);
    CHECK(tkui_toggle_button_set_three_state(value.primary, 1) == TKUI_OK);
    CHECK(tkui_toggle_button_get_three_state(value.primary));
    toggle_cycle(&value, TKUI_CHECKED);
    toggle_cycle(&value, TKUI_INDETERMINATE);
    CHECK(!tkui_get_checked(value.primary));
    toggle_cycle(&value, TKUI_UNCHECKED);

    /* Software setters and getters do not require new memory and do not create events. */
    tkui_test_fail_allocations_after(0);
    CHECK(tkui_toggle_button_set_state(value.primary, TKUI_INDETERMINATE) == TKUI_OK);
    CHECK(tkui_toggle_button_set_three_state(value.primary, 0) == TKUI_OK);
    CHECK(tkui_toggle_button_get_state(value.primary) == TKUI_UNCHECKED);
    tkui_set_checked(value.primary, 1);
    CHECK(tkui_get_checked(value.primary));
    tkui_test_reset_allocations();
    CHECK(value.changes == 5 && value.clicks == 5);
    CHECK(tkui_toggle_button_set_three_state(value.primary, 1) == TKUI_OK);
    CHECK(tkui_toggle_button_set_state(value.primary, TKUI_INDETERMINATE) == TKUI_OK);
    test_colors(&value);
    CHECK(tkui_toggle_button_set_state(value.primary, TKUI_CHECKED) == TKUI_OK);
    check_colors(&value);
    CHECK(tkui_toggle_button_set_state(value.primary, TKUI_UNCHECKED) == TKUI_OK);
    check_colors(&value);

    value.replace_on_change = 1;
    tkui_focus(value.primary);
    key(&value, SDLK_RETURN, 1);
    key(&value, SDLK_RETURN, 0);
    frame(&value);
    CHECK(value.changes == 6 && value.clicks == 5 && value.classic_clicks == 1);
    value.replace_on_change = 0;
    value.pending_click = 0;
    CHECK(tkui_on_event_utf8(value.primary, toggle_changed, &value, binding_destroyed) == TKUI_OK);
    value.close_on_change = 1;
    key(&value, SDLK_RETURN, 1);
    key(&value, SDLK_RETURN, 0);
    frame(&value);
    CHECK(value.changes == 7 && value.clicks == 5 && value.pending_click);
    CHECK(value.destroyed == 1 && value.window->state.dead && !value.window->native);
}

/**
 * @brief Checks the lifetime of the recurrence and on request changes its policy from CLICK.
 * @param event Borrowed snapshot before return; not NULL, expected CLICK without text/data.
 * @param context The borrowed RepeatButton scene before the dispatch is completed; not NULL.
 * @return Returns nothing; switching off/changing interval/closing are performed immediately.
 */
static void repeat_clicked(tkui_event_utf8 *event, void *context)
{
    scene *value = (scene *)context;
    if (event->type != TKUI_CLICK)
    {
        return;
    }
    CHECK(event->source == value->primary && !event->text && !event->data && !event->value);
    CHECK(value->app->state.dispatch_depth > 0);
    ++value->clicks;
    if (value->repeat_action == 1)
    {
        tkui_set_enabled(value->primary, 0);
    }
    else if (value->repeat_action == 2)
    {
        CHECK(tkui_repeat_button_set_interval_ms(value->primary, 777) == TKUI_OK);
    }
    else if (value->repeat_action == 3)
    {
        tkui_window_destroy(value->window);
        CHECK(value->window->state.dead && value->window->native && value->window->canvas);
        CHECK(!value->destroyed);
    }
}

/**
 * @brief Performs a single deadline frame with time-managed, no waiting desktop.
 * @param value Borrowed RepeatButton scene; not NULL, window can close from CLICK.
 * @param now Absolute milliseconds of test; values around UINT64_MAX are allowed.
 * @return The next due date or UINT64_MAX if there is no active recurrence.
 */
static uint64_t repeat_tick(scene *value, uint64_t now)
{
    uint64_t deadline = UINT64_MAX;
    CHECK(tkui_sdl_app_repeat_frame(value->window, now, &deadline) == TKUI_OK);
    return deadline;
}

/** @brief The worker only owns the window ID copy; the UI tree is not read from another thread. */
typedef struct repeat_release_context
{
    SDL_WindowID window_id;
    int pushed;
} repeat_release_context;

/**
 * @brief Ends the actual deadline waiting cycle by releasing the key and QUIT through the SDL queue.
 * @param context Borrowed repeat_release_context from SDL_WaitThread; not NULL.
 * @return 0 if both events are set, otherwise 1; API libraries and windows from the worker are not called.
 */
static int repeat_release(void *context)
{
    repeat_release_context *value = (repeat_release_context *)context;
    SDL_Event event = { 0 };
    SDL_Delay(80);
    event.type = SDL_EVENT_KEY_UP;
    event.key.windowID = value->window_id;
    event.key.key = SDLK_SPACE;
    value->pushed = SDL_PushEvent(&event);
    memset(&event, 0, sizeof(event));
    event.type = SDL_EVENT_QUIT;
    value->pushed = SDL_PushEvent(&event) && value->pushed;
    return value->pushed ? 0 : 1;
}

/**
 * @brief Returns the managed failure of the measurement of the adjacent visible component.
 * @param widget Borrowed visible node; not NULL, state is unchanged.
 * @param width Available physical width; not used.
 * @param vertical Non-zero value for vertical phase; not used.
 * @param extent Mandatory exit; does not change on failure.
 * @param context Unused borrowing; NULL is allowed.
 * @return MEMORY independent of the axis being measured, without memory allocations and callbacks.
 */
static tkui_status repeat_measure_failure(
    const tkui_widget *widget, int width, int vertical, int *extent, void *context)
{
    (void)widget;
    (void)width;
    (void)vertical;
    (void)extent;
    (void)context;
    return TKUI_ERROR_MEMORY;
}

/**
 * @brief Checks the RepeatButton deadline, capture undo and callback mutation without new pixel copies.
 * @param app Borrowed live application without open SDK windows; not NULL.
 * @return Returns nothing; the last redo closes the window and releases the binding.
 */
static void test_repeat(tkui_app *app)
{
    scene value = { 0 };
    SDL_Window **windows;
    tkui_core_rect bounds;
    uint64_t at, next, started;
    int count, x, y, before;
    value.app = app;
    SDL_FlushEvent(SDL_EVENT_QUIT);
    value.window = tkui_window_create_utf8(app, "repeat button", 400, 200);
    CHECK(value.window);
    if (!value.window)
    {
        return;
    }
    value.primary = tkui_repeat_button_utf8(value.window, "A");
    value.peer = tkui_repeat_button(value.window, L"Classic A");
    windows = SDL_GetWindows(&count);
    value.native = windows && count == 1 ? windows[0] : NULL;
    SDL_free(windows);
    CHECK(value.primary && value.peer && value.native);
    if (!value.primary || !value.peer || !value.native)
    {
        tkui_window_destroy(value.window);
        return;
    }
    CHECK(tkui_get_kind(value.primary) == TKUI_REPEAT_BUTTON);
    CHECK(tkui_button_get_variant(value.primary) == TKUI_BUTTON_SECONDARY);
    CHECK(tkui_button_get_click_mode(value.primary) == TKUI_CLICK_PRESS);
    CHECK(tkui_repeat_button_get_initial_delay_ms(value.primary) == 500);
    CHECK(tkui_repeat_button_get_interval_ms(value.primary) == 100);
    CHECK(tkui_repeat_button_set_initial_delay_ms(value.primary, -1) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_repeat_button_set_interval_ms(value.primary, 0) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_repeat_button_set_interval_ms(value.window, 10) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_button_set_click_mode(value.primary, TKUI_CLICK_RELEASE) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_button_set_click_mode(value.primary, TKUI_CLICK_PRESS) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_on_event_utf8(value.primary, repeat_clicked, &value, binding_destroyed) == TKUI_OK);
    tkui_window_show(value.window);
    frame(&value);
    SDL_FlushEvent(SDL_EVENT_QUIT);
    CHECK(SDL_SyncWindow(value.native));
    frame(&value);
    SDL_FlushEvent(SDL_EVENT_QUIT);
    bounds = value.primary->state.layout_bounds;
    x = (bounds.left + bounds.right) / 2;
    y = (bounds.top + bounds.bottom) / 2;
    pointer(&value, SDL_EVENT_MOUSE_BUTTON_DOWN, x, y);
    frame(&value);
    CHECK(value.clicks == 1 && value.primary->button->repeat_active);
    at = value.primary->button->repeat_at;
    CHECK(repeat_tick(&value, at - 1) == at && value.clicks == 1);
    next = repeat_tick(&value, at);
    CHECK(value.clicks == 2 && !value.primary->button->repeat_waiting && next == at + 100);
    next = repeat_tick(&value, next + 1000);
    CHECK(value.clicks == 3 && value.primary->button->repeat_at == next);
    value.repeat_action = 2;
    started = tkui_sdl_ticks();
    next = repeat_tick(&value, next);
    CHECK(value.clicks == 4 && tkui_repeat_button_get_interval_ms(value.primary) == 777);
    CHECK(next >= started + 777 && next == value.primary->button->repeat_at);
    value.repeat_action = 0;
    repeat_tick(&value, UINT64_MAX - 10);
    CHECK(value.clicks == 5 && value.primary->button->repeat_at == UINT64_MAX);
    pointer(&value, SDL_EVENT_MOUSE_BUTTON_UP, x, y);
    frame(&value);
    CHECK(value.clicks == 5 && !value.primary->button->repeat_active);

    CHECK(tkui_repeat_button_set_initial_delay_ms(value.primary, 5000) == TKUI_OK);
    before = value.clicks;
    pointer(&value, SDL_EVENT_MOUSE_BUTTON_DOWN, x, y);
    frame(&value);
    move(&value, -10, -10);
    frame(&value);
    CHECK(value.clicks == before + 1 && !value.primary->state.pressed &&
          !value.primary->button->repeat_active && value.window->input.captured);
    started = tkui_sdl_ticks();
    move(&value, x, y);
    frame(&value);
    CHECK(value.clicks == before + 1 && value.primary->state.pressed &&
          value.primary->button->repeat_waiting &&
          value.primary->button->repeat_at >= started + 5000);
    pointer(&value, SDL_EVENT_MOUSE_BUTTON_UP, x, y);
    frame(&value);
    CHECK(!value.primary->button->repeat_active && value.clicks == before + 1);

    tkui_focus(value.primary);
    key(&value, SDLK_SPACE, 1);
    key(&value, SDLK_SPACE, 1);
    frame(&value);
    CHECK(value.clicks == before + 2 && value.primary->button->repeat_active);
    value.repeat_action = 1;
    CHECK(repeat_tick(&value, value.primary->button->repeat_at) == UINT64_MAX);
    CHECK(value.clicks == before + 3 && !value.primary->button->repeat_active &&
          !value.window->input.key_owner);
    value.repeat_action = 0;
    tkui_set_enabled(value.primary, 1);
    CHECK(!value.primary->button->repeat_active);
    pointer(&value, SDL_EVENT_MOUSE_BUTTON_DOWN, x, y);
    frame(&value);
    {
        tkui_sdl_app_measure_fn previous = value.peer->measure;
        value.peer->measure = repeat_measure_failure;
        tkui_set_visible(value.primary, 0);
        CHECK(tkui_app_last_status(app) == TKUI_ERROR_MEMORY);
        value.peer->measure = previous;
    }
    CHECK(!value.primary->button->repeat_active && !value.window->input.captured);
    tkui_set_visible(value.primary, 1);
    frame(&value);

    /* Checking the current run: deadlines wake the UI to QUIT from the worker, SDL timers are not needed. */
    CHECK(tkui_repeat_button_set_initial_delay_ms(value.primary, 1) == TKUI_OK);
    CHECK(tkui_repeat_button_set_interval_ms(value.primary, 5) == TKUI_OK);
    tkui_focus(value.primary);
    before = value.clicks;
    {
        repeat_release_context release = { 0 };
        SDL_Thread *worker;
        int result = 1;
        release.window_id = SDL_GetWindowID(value.native);
        worker = SDL_CreateThread(repeat_release, "repeat-release", &release);
        CHECK(worker);
        if (worker)
        {
            key(&value, SDLK_SPACE, 1);
            CHECK(tkui_app_run(app) == 0);
            SDL_WaitThread(worker, &result);
            CHECK(!result && release.pushed && value.clicks >= before + 2);
            CHECK(!value.primary->button->repeat_active && !value.window->input.key_owner);
        }
    }
    CHECK(tkui_repeat_button_set_initial_delay_ms(value.primary, 5000) == TKUI_OK);
    pointer(&value, SDL_EVENT_MOUSE_BUTTON_DOWN, x, y);
    frame(&value);
    value.repeat_action = 3;
    CHECK(repeat_tick(&value, value.primary->button->repeat_at) == UINT64_MAX);
    CHECK(value.destroyed == 1 && value.window->state.dead && !value.window->native);
}

/**
 * @brief Checks Hyperlink factory, default underline and preserving explicit font override.
 * @param app Borrowed live application without open SDK windows; not NULL.
 * @return Returns nothing; the last keystroke closes the window itself.
 */
static void test_hyperlink(tkui_app *app)
{
    scene value = { 0 };
    SDL_Window **windows;
    tkui_style style = { 0 };
    uint32_t *default_pixels, *explicit_pixels, *plain_pixels;
    size_t bytes;
    int count;
    value.app = app;
    SDL_FlushEvent(SDL_EVENT_QUIT);
    value.window = tkui_window_create_utf8(app, "hyperlink button", 600, 400);
    CHECK(value.window);
    if (!value.window)
    {
        return;
    }
    value.primary = tkui_hyperlink_button_utf8(value.window, "A A\xcc\x81gy");
    value.peer = tkui_hyperlink_button(value.window, L"Classic A");
    windows = SDL_GetWindows(&count);
    value.native = windows && count == 1 ? windows[0] : NULL;
    SDL_free(windows);
    CHECK(value.primary && value.peer && value.native);
    if (!value.primary || !value.peer || !value.native)
    {
        tkui_window_destroy(value.window);
        return;
    }
    CHECK(tkui_get_kind(value.primary) == TKUI_HYPERLINK_BUTTON);
    CHECK(tkui_button_get_variant(value.primary) == TKUI_BUTTON_SUBTLE);
    CHECK(tkui_button_get_click_mode(value.primary) == TKUI_CLICK_RELEASE);
    tkui_window_show(value.window);
    frame(&value);
    SDL_FlushEvent(SDL_EVENT_QUIT);
    CHECK(SDL_SyncWindow(value.native));
    frame(&value);
    SDL_FlushEvent(SDL_EVENT_QUIT);
    test_colors(&value);
    paint(&value);
    bytes = (size_t)value.window->size.pixel_width * value.window->size.pixel_height * 4;
    default_pixels = read_frame(&value);
    style.override_mask = TKUI_STYLE_FONT_UNDERLINE;
    style.font_underline = 1;
    CHECK(tkui_set_style(value.primary, &style) == TKUI_OK);
    paint(&value);
    explicit_pixels = read_frame(&value);
    style.font_underline = 0;
    CHECK(tkui_set_style(value.primary, &style) == TKUI_OK);
    paint(&value);
    plain_pixels = read_frame(&value);
    CHECK(default_pixels && explicit_pixels && plain_pixels);
    if (default_pixels && explicit_pixels && plain_pixels)
    {
        CHECK(!memcmp(default_pixels, explicit_pixels, bytes));
        CHECK(memcmp(default_pixels, plain_pixels, bytes));
    }
    free(default_pixels);
    free(explicit_pixels);
    free(plain_pixels);
    {
        tkui_sdl_cursor_kind kind;
        tkui_core_rect bounds = value.primary->state.layout_bounds;
        tkui_widget *field = tkui_edit_line_utf8(value.window, "A");
        tkui_widget *label = tkui_label_utf8(value.window, "A");
        CHECK(field && label);
        move(&value, (bounds.left + bounds.right) / 2, (bounds.top + bounds.bottom) / 2);
        frame(&value);
        CHECK(tkui_sdl_window_get_cursor(value.window->native, &kind) == TKUI_SDL_OK &&
              kind == TKUI_SDL_CURSOR_POINTER);
        tkui_set_enabled(value.primary, 0);
        CHECK(tkui_sdl_window_get_cursor(value.window->native, &kind) == TKUI_SDL_OK &&
              kind == TKUI_SDL_CURSOR_DEFAULT);
        tkui_set_enabled(value.primary, 1);
        if (field && label)
        {
            CHECK(tkui_edit_line_set_read_only(field, 1) == TKUI_OK);
            bounds = field->state.layout_bounds;
            move(&value, (bounds.left + bounds.right) / 2, (bounds.top + bounds.bottom) / 2);
            frame(&value);
            CHECK(tkui_sdl_window_get_cursor(value.window->native, &kind) == TKUI_SDL_OK &&
                  kind == TKUI_SDL_CURSOR_TEXT);
            CHECK(tkui_label_set_selectable(label, 1) == TKUI_OK);
            bounds = label->state.layout_bounds;
            move(&value, (bounds.left + bounds.right) / 2, (bounds.top + bounds.bottom) / 2);
            frame(&value);
            CHECK(tkui_sdl_window_get_cursor(value.window->native, &kind) == TKUI_SDL_OK &&
                  kind == TKUI_SDL_CURSOR_TEXT);
            CHECK(tkui_label_set_selectable(label, 0) == TKUI_OK);
            CHECK(tkui_sdl_window_get_cursor(value.window->native, &kind) == TKUI_SDL_OK &&
                  kind == TKUI_SDL_CURSOR_DEFAULT);
        }
    }
    value.close_on_click = 1;
    CHECK(tkui_on_event_utf8(value.primary, clicked, &value, binding_destroyed) == TKUI_OK);
    tkui_focus(value.primary);
    key(&value, SDLK_RETURN, 1);
    key(&value, SDLK_RETURN, 0);
    frame(&value);
    CHECK(value.clicks == 1 && value.destroyed == 1 && value.window->state.dead);
}

/**
 * @brief Compares the real color pixels of the image with the known PBGRA quadrants.
 * @param value Borrowed scene with loaded quadrants; not NULL, the drawing is not overlapped by focus.
 * @return Returns nothing; also checks the general disabled composition on the actual fill.
 */
static void check_image_colors(scene *value)
{
    const uint32_t colors[] = { 0xffe02030u, 0xff20c040u, 0xff2040e0u, 0xffe0c020u };
    tkui_sdl_app_button *button = value->primary->button;
    tkui_core_rect image;
    uint32_t *pixels;
    int width, height, enabled, index;
    tkui_color fill;
    paint(value);
    image = button->image_layout.image;
    width = image.right - image.left;
    height = image.bottom - image.top;
    CHECK(width >= 4 && height >= 4);
    pixels = read_frame(value);
    if (!pixels || width < 4 || height < 4)
    {
        free(pixels);
        return;
    }
    enabled = tkui_get_enabled(value->primary);
    fill = pixels[(size_t)((value->primary->state.layout_bounds.top +
                            value->primary->state.layout_bounds.bottom) /
                           2) *
                      value->window->size.pixel_width +
                  value->primary->state.layout_bounds.left + 4];
    for (index = 0; index < 4; ++index)
    {
        int x = image.left + ((index & 1) ? width * 3 / 4 : width / 4);
        int y = image.top + ((index & 2) ? height * 3 / 4 : height / 4);
        uint32_t expected =
            tkui_raster_image_composite(fill, colors[index], 16, enabled, 0xff000000u);
        CHECK(pixels[(size_t)y * value->window->size.pixel_width + x] == expected);
    }
    free(pixels);
}

/**
 * @brief Compares a partial image with a full frame, allowing for a missing neighboring button.
 * @param value Borrowed scene with button placed; not NULL, image optional.
 * @param expected Full framebuffer pixel_width×pixel_height of the current window; not NULL.
 * @return Returns nothing; the whole frame is compared, including the pixels behind the dirty area.
 * @note When differentiated, prints the first pixel and the input state for diagnostics of a rare fault.
 */
static void check_image_partial(scene *value, const uint32_t *expected)
{
    tkui_core_rect dirty = value->primary->state.layout_bounds;
    tkui_core_rect image = value->primary->button->image_layout.image;
    uint32_t *actual;
    dirty.left = value->primary->state.picture.pixels ? image.left + (image.right - image.left) / 2
                                                      : dirty.left + (dirty.right - dirty.left) / 2;
    CHECK(tkui_sdl_canvas_invalidate(value->window->canvas, &dirty) == TKUI_SDL_OK);
    CHECK(tkui_sdl_canvas_render(value->window->canvas,
                                 value->app->state.effective_theme.background,
                                 tkui_sdl_app_text_draw,
                                 value->window) == TKUI_SDL_OK);
    actual = read_frame(value);
    CHECK(actual);
    if (actual)
    {
        size_t bytes =
            (size_t)value->window->size.pixel_width * value->window->size.pixel_height * 4;
        if (memcmp(actual, expected, bytes))
        {
            size_t index;
            for (index = 0; index < bytes / sizeof(*actual); ++index)
            {
                if (actual[index] != expected[index])
                {
                    fprintf(stderr,
                            "partial first=%zu,%zu expected=%08x actual=%08x "
                            "hover=%d/%d pressed=%d focus=%llu pointer=%d %.1f,%.1f\n",
                            index % value->window->size.pixel_width,
                            index / value->window->size.pixel_width,
                            (unsigned)expected[index],
                            (unsigned)actual[index],
                            value->primary->state.hover,
                            value->peer ? value->peer->state.hover : 0,
                            value->primary->state.pressed,
                            (unsigned long long)value->window->input.focused,
                            value->window->input.pointer_valid,
                            value->window->input.pointer_x,
                            value->window->input.pointer_y);
                    break;
                }
            }
        }
        CHECK(!memcmp(actual, expected, bytes));
    }
    free(actual);
}

/**
 * @brief Compares a full text bar with a high image button on the same flat background.
 * @param value Borrowing scene with quadrants and short caption; not NULL.
 * @param partial A non-zero value additionally checks the dirty clip through the image.
 * @return Returns nothing; the compact button height is sufficient for full font.
 * @note On difference prints metrics and input state without changing the reference comparison.
 */
static void check_image_compact(scene *value, int partial)
{
    tkui_layout layout = tkui_layout_default();
    tkui_style original_style = tkui_get_style(value->primary);
    tkui_style reference_style = original_style;
    tkui_core_rect reference, compact;
    uint32_t *tall_pixels, *compact_pixels;
    int text_width, text_height, row, physical_width = value->window->size.pixel_width;
    /* The gradient depends on the height of the figure: we only fix the background to compare the
       entire glyphs and their smoothing, not the different underlays of the high and low
       button. */
    if (!(reference_style.override_mask & TKUI_STYLE_BACKGROUND))
    {
        reference_style.override_mask |= TKUI_STYLE_BACKGROUND;
        reference_style.background = value->app->state.effective_theme.surface;
    }
    CHECK(tkui_set_style(value->primary, &reference_style) == TKUI_OK);
    layout.width = TKUI_FILL;
    layout.height = 120;
    CHECK(tkui_set_layout(value->primary, &layout) == TKUI_OK);
    CHECK(tkui_caption_view_measure(value->primary->button->view, &text_width, &text_height) ==
          TKUI_OK);
    paint(value);
    reference = value->primary->button->image_layout.text;
    tall_pixels = read_frame(value);
    if (partial && tall_pixels)
    {
        check_image_partial(value, tall_pixels);
    }
    layout.height = (int)((text_height + 2) / value->window->size.display_scale);
    if (layout.height * value->window->size.display_scale < text_height + 2)
    {
        ++layout.height;
    }
    CHECK(tkui_set_layout(value->primary, &layout) == TKUI_OK);
    paint(value);
    compact = value->primary->button->image_layout.text;
    compact_pixels = read_frame(value);
    CHECK(tall_pixels && compact_pixels);
    CHECK(compact.bottom - compact.top == text_height &&
          reference.bottom - reference.top == text_height);
    CHECK(compact.right - compact.left == reference.right - reference.left);
    CHECK(compact.top >= value->primary->state.layout_bounds.top &&
          compact.bottom <= value->primary->state.layout_bounds.bottom);
    if (tall_pixels && compact_pixels && reference.left >= 0 && compact.left >= 0 &&
        reference.right <= physical_width && compact.right <= physical_width &&
        reference.top >= 0 && compact.top >= 0 &&
        reference.bottom <= value->window->size.pixel_height &&
        compact.bottom <= value->window->size.pixel_height &&
        compact.right - compact.left == reference.right - reference.left)
    {
        for (row = 0; row < text_height; ++row)
        {
            size_t reference_offset =
                (size_t)(reference.top + row) * physical_width + reference.left;
            size_t compact_offset = (size_t)(compact.top + row) * physical_width + compact.left;
            if (memcmp(tall_pixels + reference_offset,
                       compact_pixels + compact_offset,
                       (size_t)(compact.right - compact.left) * sizeof(*tall_pixels)))
            {
                fprintf(stderr,
                        "compact row=%d height=%d ref=%d,%d-%d,%d compact=%d,%d-%d,%d "
                        "hover=%d/%d pointer=%d %.1f,%.1f\n",
                        row,
                        text_height,
                        reference.left,
                        reference.top,
                        reference.right,
                        reference.bottom,
                        compact.left,
                        compact.top,
                        compact.right,
                        compact.bottom,
                        value->primary->state.hover,
                        value->peer ? value->peer->state.hover : 0,
                        value->window->input.pointer_valid,
                        value->window->input.pointer_x,
                        value->window->input.pointer_y);
                CHECK(0);
                break;
            }
        }
    }
    free(tall_pixels);
    free(compact_pixels);
    CHECK(tkui_set_style(value->primary, &original_style) == TKUI_OK);
}

/**
 * @brief Tests the new image/text path with different fonts, DPI, padding and alignments.
 * @param value Borrowed scene from quadrants; not NULL, previous scale restored.
 * @return Returns nothing; the common caption checks without the image are not duplicated here.
 * @note Normalizes idle so that the hover transition does not change the text bar between the reference and compact.
 */
static void test_image_pixels(scene *value)
{
    const int sizes[] = { 12, 21, 37 }, paddings[] = { 0, 7, 100 };
    tkui_style style = { 0 };
    float scale = value->window->size.display_scale;
    int dpi, placement, alignment;
    size_t font, padding;
    render_idle(value);
    CHECK(tkui_button_set_variant(value->primary, TKUI_BUTTON_PRIMARY) == TKUI_OK);
    CHECK(tkui_set_text_utf8(value->primary, "A A\xcc\x81gy") == TKUI_OK);
    CHECK(tkui_button_set_image_extent(value->primary, 8, 4) == TKUI_OK);
    style.override_mask = TKUI_STYLE_BACKGROUND | TKUI_STYLE_BORDER | TKUI_STYLE_TEXT |
                          TKUI_STYLE_RADIUS | TKUI_STYLE_PADDING | TKUI_STYLE_FONT_SIZE |
                          TKUI_STYLE_FONT_UNDERLINE | TKUI_STYLE_FONT_STRIKEOUT;
    style.background = 0;
    style.border = 0;
    style.text = 0xffffffu;
    for (dpi = 0; dpi < 2; ++dpi)
    {
        value->window->size.display_scale = scale * (dpi ? 1.5f : 1.0f);
        CHECK(restage(value));
        for (font = 0; font < sizeof(sizes) / sizeof(sizes[0]); ++font)
        {
            style.font_size = sizes[font];
            style.font_underline = font == 1;
            style.font_strikeout = font == 1;
            for (padding = 0; padding < sizeof(paddings) / sizeof(paddings[0]); ++padding)
            {
                style.padding = paddings[padding];
                CHECK(tkui_set_style(value->primary, &style) == TKUI_OK);
                for (placement = TKUI_BUTTON_IMAGE_LEFT; placement <= TKUI_BUTTON_IMAGE_BOTTOM;
                     ++placement)
                {
                    CHECK(tkui_button_set_image_placement(
                              value->primary, (tkui_button_image_placement)placement) == TKUI_OK);
                    for (alignment = TKUI_TEXT_LEFT; alignment <= TKUI_TEXT_RIGHT; ++alignment)
                    {
                        CHECK(tkui_set_text_align(value->primary, (tkui_text_align)alignment) ==
                              TKUI_OK);
                        check_image_compact(value,
                                            font == 1 && padding == 1 &&
                                                alignment == TKUI_TEXT_CENTER &&
                                                (placement == TKUI_BUTTON_IMAGE_LEFT ||
                                                 placement == TKUI_BUTTON_IMAGE_BOTTOM));
                    }
                }
            }
        }
    }
    tkui_window_update_layout(value->window);
    CHECK(tkui_app_last_status(value->app) == TKUI_OK &&
          value->window->size.display_scale == scale);
    memset(&style, 0, sizeof(style));
    CHECK(tkui_set_style(value->primary, &style) == TKUI_OK);
}

/**
 * @brief Checks decoder/parameters on each TUI allocation failure and failed layout.
 * @param value Borrowed scene with previous image; not NULL.
 * @param encoded Borrowed valid PNG buffer before return; not NULL.
 * @param bytes Size of encoded in bytes.
 * @return Returns nothing; the live node saves pixels/view/settings on each failure.
 */
static void test_image_transactions(scene *value, const unsigned char *encoded, size_t bytes)
{
    int attempt, succeeded = 0;
    for (attempt = 0; attempt < 64 && !succeeded; ++attempt)
    {
        uint32_t *previous_pixels = value->primary->state.picture.pixels;
        tkui_caption_view *previous_view = value->primary->button->view;
        size_t baseline = tkui_test_live_allocations();
        tkui_status status;
        tkui_test_fail_allocations_after(attempt);
        status = tkui_button_load_memory(value->primary, encoded, bytes);
        tkui_test_reset_allocations();
        if (status == TKUI_OK)
        {
            succeeded = 1;
        }
        else
        {
            CHECK(status == TKUI_ERROR_MEMORY);
            CHECK(value->primary->state.picture.pixels == previous_pixels &&
                  value->primary->button->view == previous_view);
            CHECK(tkui_test_live_allocations() == baseline);
        }
    }
    CHECK(succeeded);
    {
        tkui_sdl_app_measure_fn previous_measure = value->peer->measure;
        tkui_caption_view *previous_view = value->primary->button->view;
        uint32_t *previous_pixels = value->primary->state.picture.pixels;
        tkui_button_image_placement previous_placement =
            tkui_button_get_image_placement(value->primary);
        value->peer->measure = repeat_measure_failure;
        CHECK(tkui_button_set_image_placement(value->primary, TKUI_BUTTON_IMAGE_RIGHT) ==
              TKUI_ERROR_MEMORY);
        CHECK(tkui_button_get_image_placement(value->primary) == previous_placement &&
              value->primary->button->view == previous_view &&
              value->primary->state.picture.pixels == previous_pixels);
        CHECK(tkui_button_clear_image(value->primary) == TKUI_ERROR_MEMORY);
        CHECK(value->primary->state.picture.pixels == previous_pixels &&
              value->primary->button->view == previous_view);
        value->peer->measure = previous_measure;
        tkui_window_update_layout(value->window);
        CHECK(tkui_app_last_status(value->app) == TKUI_OK);
    }
}

/**
 * @brief Calls the resource API from a foreign stream without reading the Win32 module.
 * @param context Borrowed live SDL button; main thread waiting for SDL_WaitThread.
 * @return THREAD if thread is correctly checked before reading the resource, otherwise another error code.
 */
static int resource_foreign_thread(void *context)
{
    return (int)tkui_button_load_resource((tkui_widget *)context, NULL, L"A", NULL);
}

/**
 * @brief Checks the SDL image API, real PBGRA pixels and ownership until the end of the callback.
 * @param app Borrowed live application without SDK windows; not NULL.
 * @return Returns nothing; the last CLICK reloads the image and closes the window.
 * @note Before image-shots intentionally points the pointer to the area that disappears when compact.
 */
static void test_images(tkui_app *app)
{
    scene value = { 0 };
    SDL_Window **windows;
    unsigned char *encoded = NULL;
    size_t bytes;
    int count, width = 71, height = 83, preset, mode, enabled;
    value.app = app;
    SDL_FlushEvent(SDL_EVENT_QUIT);
    value.window = tkui_window_create_utf8(app, "button images", 800, 400);
    CHECK(value.window);
    if (!value.window)
    {
        return;
    }
    value.primary = tkui_button_utf8(value.window, "A");
    value.peer = tkui_button(value.window, L"Classic A");
    windows = SDL_GetWindows(&count);
    value.native = windows && count == 1 ? windows[0] : NULL;
    SDL_free(windows);
    CHECK(value.primary && value.peer && value.native);
    if (!value.primary || !value.peer || !value.native)
    {
        tkui_window_destroy(value.window);
        return;
    }
    CHECK(tkui_button_get_image_size(value.primary, &width, &height) == TKUI_OK && !width &&
          !height);
    CHECK(tkui_button_get_image_gap(value.primary) == 6);
    CHECK(tkui_button_set_image_extent(value.primary, 1, 0) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_button_set_image_extent(value.primary, 4097, 1) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_button_set_image_gap(value.primary, 257) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_button_load_memory(value.primary, NULL, 10) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_button_load_file_utf8(value.primary, "\xc0\xaf") == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_core_read_file_utf8("button-image.png", INT_MAX, &encoded, &bytes) == TKUI_OK);
    if (!encoded)
    {
        tkui_window_destroy(value.window);
        return;
    }
    CHECK(tkui_button_load_memory(value.primary, encoded, bytes) == TKUI_OK);
    CHECK(tkui_button_get_image_size(value.primary, &width, &height) == TKUI_OK && width == 16 &&
          height == 8);
    CHECK(value.primary->state.picture.pixels[0] == 0xffe02030u);
    {
        /* On Linux, a correct PE call is rejected explicitly without reading the module and replacing the pixels. */
        uint32_t *previous_pixels = value.primary->state.picture.pixels;
        const wchar_t malformed[] = { 0xd800, 0 };
        SDL_Thread *worker;
        int result = -1;
        CHECK(tkui_button_load_resource(value.primary, NULL, NULL, NULL) == TKUI_ERROR_ARGUMENT);
        CHECK(tkui_button_load_resource(value.primary, NULL, L"", NULL) == TKUI_ERROR_ARGUMENT);
        CHECK(tkui_button_load_resource(value.primary, NULL, L"A", L"") == TKUI_ERROR_ARGUMENT);
        CHECK(tkui_button_load_resource(value.primary, NULL, malformed, NULL) ==
              TKUI_ERROR_ARGUMENT);
        worker = SDL_CreateThread(resource_foreign_thread, "resource-thread", value.primary);
        CHECK(worker);
        if (worker)
        {
            SDL_WaitThread(worker, &result);
            CHECK(result == TKUI_ERROR_THREAD);
        }
#ifdef _WIN32
        {
            tkui_status status =
                tkui_button_load_resource(value.primary, NULL, L"BUTTON_NAMED", L"TACTIK_IMAGE");
            if (status != TKUI_OK)
            {
                fprintf(stderr, "Named PE resource status=%d\n", (int)status);
            }
            CHECK(status == TKUI_OK);
        }
        CHECK(tkui_button_load_resource(
                  value.primary, NULL, (const wchar_t *)(uintptr_t)TEST_PICTURE_PNG, NULL) ==
              TKUI_OK);
        CHECK(value.primary->state.picture.pixels[0] == 0xffe02030u);
        CHECK(tkui_button_load_resource(value.primary,
                                        NULL,
                                        (const wchar_t *)(uintptr_t)TEST_PICTURE_BITMAP,
                                        (const wchar_t *)(uintptr_t)2) == TKUI_OK);
        CHECK(value.primary->state.picture.width == 16 &&
              value.primary->state.picture.height == 8 &&
              value.primary->state.picture.pixels[0] == 0xffe02030u);
        {
            size_t attempt, baseline = tkui_test_live_allocations();
            int succeeded = 0;
            /* Each wrapper/decoder/caption error saves the previous image and heap. */
            for (attempt = 0; attempt < 64; ++attempt)
            {
                tkui_status status;
                uint32_t *old_pixels = value.primary->state.picture.pixels;
                tkui_test_fail_allocations_after(attempt);
                status = tkui_button_load_resource(value.primary,
                                                   NULL,
                                                   (const wchar_t *)(uintptr_t)TEST_PICTURE_BITMAP,
                                                   (const wchar_t *)(uintptr_t)2);
                tkui_test_reset_allocations();
                if (status == TKUI_OK)
                {
                    succeeded = 1;
                    break;
                }
                CHECK(status == TKUI_ERROR_MEMORY &&
                      value.primary->state.picture.pixels == old_pixels);
                CHECK(tkui_test_live_allocations() == baseline);
            }
            CHECK(succeeded);
        }
        previous_pixels = value.primary->state.picture.pixels;
        CHECK(tkui_button_load_resource(value.primary, NULL, L"missing-image", NULL) ==
              TKUI_ERROR_IO);
        CHECK(tkui_button_load_resource(value.primary,
                                        NULL,
                                        (const wchar_t *)(uintptr_t)TEST_PICTURE_ICON,
                                        (const wchar_t *)(uintptr_t)14) == TKUI_ERROR_UNSUPPORTED);
        CHECK(tkui_button_load_resource(
                  value.primary, NULL, (const wchar_t *)(uintptr_t)TEST_PICTURE_TIFF, NULL) ==
              TKUI_ERROR_UNSUPPORTED);
#else
        CHECK(tkui_button_load_resource(value.primary,
                                        (void *)(uintptr_t)1,
                                        (const wchar_t *)(uintptr_t)TEST_PICTURE_PNG,
                                        NULL) == TKUI_ERROR_UNSUPPORTED);
        tkui_test_fail_allocations_after(0);
        CHECK(tkui_button_load_resource(value.primary, NULL, L"A", NULL) == TKUI_ERROR_UNSUPPORTED);
        tkui_test_reset_allocations();
#endif
        CHECK(value.primary->state.picture.pixels == previous_pixels);
    }
    {
        /* Failure to read or decode does not remove the previous own buffer. */
        uint32_t *previous_pixels = value.primary->state.picture.pixels;
        CHECK(tkui_button_load_file_utf8(value.primary, "missing-button-image.png") ==
              TKUI_ERROR_IO);
        CHECK(tkui_button_load_memory(value.primary, "invalid", 7) == TKUI_ERROR_FORMAT);
        CHECK(value.primary->state.picture.pixels == previous_pixels);
        width = 71;
        CHECK(tkui_button_get_image_size(value.primary, &width, NULL) == TKUI_ERROR_ARGUMENT);
        CHECK(width == 71);
    }
    CHECK(tkui_button_load_file_utf8(value.primary, "button-image-\xd0\x96-\xf0\x9f\x9a\x80.png") ==
          TKUI_OK);
    CHECK(tkui_button_load_file(value.peer, L"button-image-\u0416-\U0001F680.png") == TKUI_OK);
    CHECK(tkui_button_set_image_extent(value.primary, 32, 16) == TKUI_OK);
    tkui_window_show(value.window);
    frame(&value);
    SDL_FlushEvent(SDL_EVENT_QUIT);
    CHECK(SDL_SyncWindow(value.native));
    frame(&value);
    SDL_FlushEvent(SDL_EVENT_QUIT);
    test_image_transactions(&value, encoded, bytes);
    memset(encoded, 0, bytes);
    tkui_free(encoded);
    CHECK(value.primary->state.picture.pixels[0] == 0xffe02030u);
    for (preset = TKUI_THEME_GOLD; preset < TKUI_THEME_PRESET_COUNT; ++preset)
    {
        for (mode = TKUI_THEME_MODE_LIGHT; mode <= TKUI_THEME_MODE_DARK; ++mode)
        {
            CHECK(tkui_app_set_preset(app, (tkui_theme_preset)preset, (tkui_theme_mode)mode) ==
                  TKUI_OK);
            for (enabled = 0; enabled <= 1; ++enabled)
            {
                tkui_set_enabled(value.primary, enabled);
                check_image_colors(&value);
            }
        }
    }
    test_colors(&value);
    /* Check that the idle preparation is not dependent on the hover that came before the image samples. */
    {
        tkui_layout hover_layout = tkui_layout_default();
        SDL_Event event = { 0 };
        hover_layout.width = TKUI_FILL;
        hover_layout.height = 120;
        CHECK(tkui_set_layout(value.primary, &hover_layout) == TKUI_OK);
        event.type = SDL_EVENT_MOUSE_MOTION;
        event.motion.windowID = SDL_GetWindowID(value.native);
        event.motion.x = (float)(value.primary->state.layout_bounds.left + 10) *
                         value.window->size.width / value.window->size.pixel_width;
        event.motion.y = (float)(value.primary->state.layout_bounds.top + 80) *
                         value.window->size.height / value.window->size.pixel_height;
        CHECK(SDL_PushEvent(&event));
        frame(&value);
        CHECK(value.primary->state.hover);
    }
    test_image_pixels(&value);
    CHECK(tkui_button_clear_image(value.primary) == TKUI_OK);
    CHECK(tkui_button_get_image_size(value.primary, &width, &height) == TKUI_OK && !width &&
          !height);
    CHECK(tkui_button_get_image_extent(value.primary, &width, &height) == TKUI_OK && width == 8 &&
          height == 4);
    CHECK(tkui_button_load_file_utf8(value.primary, "button-animated.gif") == TKUI_OK);
    CHECK(value.primary->state.picture.pixels[0] == 0xffe02030u);
    CHECK(tkui_button_load_file_utf8(value.primary, "button-alpha.png") == TKUI_OK);
    CHECK(value.primary->state.picture.pixels[0] == 0);
    CHECK(tkui_button_set_image_extent(value.primary, 64, 32) == TKUI_OK);
    for (enabled = 0; enabled <= 1; ++enabled)
    {
        uint32_t *actual;
        tkui_core_rect image;
        int band;
        tkui_set_enabled(value.primary, enabled);
        paint(&value);
        image = value.primary->button->image_layout.image;
        actual = read_frame(&value);
        CHECK(actual);
        if (actual)
        {
            /* The centers of the four bands are removed from the borders of the bilinear filter and the rounded mask. */
            int row = (image.top + image.bottom) / 2;
            uint32_t fill = actual[(size_t)row * value.window->size.pixel_width +
                                   value.primary->state.layout_bounds.left + 4];
            for (band = 0; band < 4; ++band)
            {
                int column = image.left + (image.right - image.left) * (2 * band + 1) / 8;
                uint32_t source =
                    value.primary->state.picture
                        .pixels[(size_t)(value.primary->state.picture.height / 2) *
                                    value.primary->state.picture.width +
                                value.primary->state.picture.width * (2 * band + 1) / 8];
                CHECK(actual[(size_t)row * value.window->size.pixel_width + column] ==
                      tkui_raster_image_composite(fill, source, 16, enabled, 0xff000000u));
            }
            check_image_partial(&value, actual);
            free(actual);
        }
    }
    value.close_on_click = 1;
    value.image_on_click = 1;
    CHECK(tkui_on_event_utf8(value.primary, clicked, &value, binding_destroyed) == TKUI_OK);
    tkui_focus(value.primary);
    key(&value, SDLK_RETURN, 1);
    key(&value, SDLK_RETURN, 0);
    frame(&value);
    CHECK(value.clicks == 1 && value.destroyed == 1 && value.window->state.dead);
}

/**
 * @brief Checks the contract of the composed button: CHANGE to CLICK and legacy MENU without payload.
 * @param event Borrowed UTF-8 snapshot before return; not NULL.
 * @param context Borrowed scene before returning run; not NULL.
 * @return Returns nothing; callback is allowed to clear commands and remove the window.
 */
static void compound_changed(tkui_event_utf8 *event, void *context)
{
    scene *value = (scene *)context;
    if (event->type == TKUI_CHANGE)
    {
        CHECK(value->primary->state.kind == TKUI_TOGGLE_SPLIT_BUTTON);
        CHECK(event->value == tkui_get_checked(value->primary));
        ++value->changes;
    }
    else if (event->type == TKUI_CLICK)
    {
        CHECK(value->primary->state.kind != TKUI_DROP_DOWN_BUTTON);
        ++value->clicks;
    }
    else if (event->type == TKUI_MENU)
    {
        CHECK(event->source == value->primary && event->value == 0 && event->index == -1);
        CHECK(!event->text && !event->data && !value->primary->menu_popup);
        ++value->commands;
        if (value->clear_on_menu)
        {
            CHECK(tkui_button_clear_commands(value->primary) == TKUI_OK);
        }
        if (value->close_on_click)
        {
            tkui_window_destroy(value->window);
        }
    }
}

/**
 * @brief Checks the classic ABI of the same MENU/CLICK/CHANGE without strings and user data.
 * @param event Borrowed classic snapshot before return; not NULL.
 * @param context Borrowing scene before returning runner; not NULL.
 * @return Returns nothing; passes the checked scalar arrays to the general callbacks check.
 */
static void compound_classic(tkui_event *event, void *context)
{
    tkui_event_utf8 snapshot = { 0 };
    CHECK(!event->text && !event->data);
    snapshot.type = event->type;
    snapshot.source = event->source;
    snapshot.value = event->value;
    snapshot.index = event->index;
    compound_changed(&snapshot, context);
}

/**
 * @brief Checks Split transitions, turns off the current share and removes deadlines.
 * @param value Live visible Split/ToggleSplit scene of UI thread; not NULL.
 * @return Returns nothing; the original system policy and ready channels are restored.
 */
static void compound_motion(scene *value)
{
    tkui_sdl_app_button *button = value->primary->button;
    int animate = value->app->state.animate_controls;
    uint64_t deadline = UINT64_MAX;
    int fraction;
    value->primary->state.hover = value->primary->state.pressed = 0;
    tkui_sdl_app_motion_reset(value->window);
    value->app->state.animate_controls = 1;
    value->primary->state.hover = 1;
    button->hover_part = 1;
    CHECK(tkui_sdl_app_motion_update(value->primary, 1000));
    CHECK(button->menu_hover_motion.duration == TKUI_HOVER_DURATION_MS);
    CHECK(value->primary->state.hover_motion.target == 0);
    fraction = tkui_motion_sample(&button->menu_hover_motion, 1040);
    CHECK(fraction > 0 && fraction < 255);
    button->hover_part = 0;
    CHECK(tkui_sdl_app_motion_update(value->primary, 1040));
    CHECK(button->menu_hover_motion.from == fraction && button->menu_hover_motion.target == 0);
    CHECK(value->primary->state.hover_motion.target == 255);
    CHECK(tkui_sdl_app_motion_frame(value->window, 1040, &deadline) == TKUI_OK);
    CHECK(deadline > 1040 && deadline <= 1055);
    deadline = UINT64_MAX;
    CHECK(tkui_sdl_app_motion_frame(value->window, 1300, &deadline) == TKUI_OK);
    CHECK(deadline == UINT64_MAX);
    value->primary->state.pressed = 1;
    button->pressed_part = 1;
    CHECK(tkui_sdl_app_motion_update(value->primary, 1400));
    CHECK(button->menu_press_motion.duration == TKUI_PRESS_DURATION_MS);
    tkui_set_enabled(value->primary, 0);
    CHECK(!button->menu_press_motion.duration && !button->menu_hover_motion.duration);
    tkui_set_enabled(value->primary, 1);
    value->app->state.animate_controls = animate;
    value->primary->state.hover = value->primary->state.pressed = 0;
    tkui_sdl_app_motion_reset(value->window);
}

/**
 * @brief Checks the early THREAD for all new list operations before reading the text/model.
 * @param context Borrowed live composer button before join; not NULL.
 * @return 0 if expected failures, otherwise 1; UI list and popup remain unchanged.
 */
static int SDLCALL compound_worker(void *context)
{
    tkui_widget *button = (tkui_widget *)context;
    return tkui_button_add_command_utf8(button, "\xc0\xaf", NULL) == -1 &&
                   tkui_button_add_command(button, NULL, NULL) == -1 &&
                   tkui_button_clear_commands(button) == TKUI_ERROR_THREAD &&
                   tkui_button_get_command_count(button) == 0 &&
                   tkui_button_get_command_text(button, 0, NULL, 0) == 0 &&
                   tkui_button_get_command_text_utf8(button, 0, NULL, 0) == 0 &&
                   !tkui_button_get_command_data(button, 0) &&
                   tkui_button_show_menu(button) == TKUI_ERROR_THREAD
               ? 0
               : 1;
}

/**
 * @brief Sends Enter to the current active popup via the common Menu router.
 * @param value A live scene with its own list of commands open primary; not NULL.
 * @return Returns nothing; callback is allowed to destroy the window before returning.
 */
static void accept_compound(scene *value)
{
    tkui_sdl_event event = { 0 };
    int handled = 0;
    event.window = value->primary->menu_popup ? value->primary->menu_popup->native : NULL;
    event.type = TKUI_SDL_EVENT_KEY_DOWN;
    event.key = TKUI_SDL_KEY_ENTER;
    CHECK(event.window);
    CHECK(tkui_sdl_app_menu_event(value->app, &event, &handled) == TKUI_OK && handled);
}

/**
 * @brief Checks commands/geometry/drawing/input of three composed types with a common renderer.
 * @param app Live UI thread application without SDK windows; not NULL, test windows are removed.
 * @return Returns nothing; Unicode, OOM, small text, and popup lifetime are checked.
 */
static void test_compound(tkui_app *app)
{
    tkui_widget *(*factories[])(tkui_widget *, const char *) = { tkui_drop_down_button_utf8,
                                                                 tkui_split_button_utf8,
                                                                 tkui_toggle_split_button_utf8 };
    const tkui_widget_kind kinds[] = { TKUI_DROP_DOWN_BUTTON,
                                       TKUI_SPLIT_BUTTON,
                                       TKUI_TOGGLE_SPLIT_BUTTON };
    const char *driver = SDL_GetCurrentVideoDriver();
    int popup = strcmp(driver, "dummy") && strcmp(driver, "offscreen");
    size_t kind;
    for (kind = 0; kind < 3; ++kind)
    {
        scene value = { 0 };
        SDL_Window **windows;
        tkui_layout layout = tkui_layout_default();
        tkui_core_rect bounds;
        char text[64], short_text[2] = { 'x', 0 };
        wchar_t wide[32];
        int count, x, arrow, y, index;
        size_t attempt, live;
        value.app = app;
        SDL_FlushEvent(SDL_EVENT_QUIT);
        value.window = tkui_window_create_utf8(app, "compound", 600, 400);
        value.primary = factories[kind](value.window, "A");
        CHECK(value.primary && tkui_get_kind(value.primary) == kinds[kind]);
        if (!value.primary)
        {
            tkui_window_destroy(value.window);
            continue;
        }
        windows = SDL_GetWindows(&count);
        value.native = windows && count == 1 ? windows[0] : NULL;
        SDL_free(windows);
        CHECK(value.native);
        CHECK(tkui_on_event_utf8(value.primary, compound_changed, &value, NULL) == TKUI_OK);
        CHECK(tkui_button_get_command_count(value.primary) == 0);
        CHECK(tkui_button_add_command_utf8(value.primary, "Ж\xf0\x9f\x98\x80", &value) == 0);
        CHECK(tkui_button_add_command(value.primary, L"Classic", NULL) == 1);
        CHECK(tkui_button_get_command_text_utf8(value.primary, 0, text, sizeof(text)) == 7);
        CHECK(!strcmp(text, "Ж\xf0\x9f\x98\x80"));
        CHECK(tkui_button_get_command_text(value.primary, 1, wide, 32) == 8);
        CHECK(!wcscmp(wide, L"Classic") &&
              tkui_button_get_command_data(value.primary, 0) == &value);
        CHECK(tkui_button_get_command_text_utf8(value.primary, 0, short_text, 2) == 7);
        CHECK(short_text[0] == 'x');
        {
            int result = -1;
            SDL_Thread *thread =
                SDL_CreateThread(compound_worker, "compound-worker", value.primary);
            CHECK(thread);
            if (thread)
            {
                SDL_WaitThread(thread, &result);
                CHECK(result == 0 && tkui_button_get_command_count(value.primary) == 2);
            }
        }
        CHECK(tkui_button_add_command_utf8(value.primary, "\xc0\xaf", NULL) == -1);
        CHECK(tkui_button_add_command(value.primary, NULL, NULL) == -1);
        CHECK(tkui_button_get_command_text_utf8(value.primary, -1, text, sizeof(text)) == 0);
        for (index = 2; index < 8; ++index)
        {
            CHECK(tkui_button_add_command_utf8(value.primary, "command", NULL) == index);
        }
        layout.width = TKUI_FILL;
        layout.height = 40;
        CHECK(tkui_set_layout(value.primary, &layout) == TKUI_OK);
        tkui_window_show(value.window);
        frame(&value);
        CHECK(SDL_SyncWindow(value.native));
        frame(&value);
        if (popup)
        {
            CHECK(tkui_button_show_menu(value.primary) == TKUI_OK && value.primary->menu_popup);
        }
        live = tkui_test_live_allocations();
        for (attempt = 0; attempt < 32; ++attempt)
        {
            int id;
            tkui_test_fail_allocations_after(attempt);
            id = tkui_button_add_command_utf8(value.primary, "growth", NULL);
            tkui_test_reset_allocations();
            if (id >= 0)
            {
                CHECK(id == 8);
                break;
            }
            CHECK(tkui_app_last_status(app) == TKUI_ERROR_MEMORY);
            CHECK(tkui_button_get_command_count(value.primary) == 8);
            CHECK(tkui_test_live_allocations() == live);
            CHECK(!popup || value.primary->menu_popup);
        }
        CHECK(attempt < 32 && !value.primary->menu_popup);
        CHECK(tkui_button_clear_commands(value.primary) == TKUI_OK);
        CHECK(tkui_button_add_command_utf8(value.primary, "first", NULL) == 0);
        if (kind == 2)
        {
            tkui_set_checked(value.primary, 1);
            CHECK(tkui_get_checked(value.primary) && !value.changes && !value.clicks);
            CHECK(tkui_toggle_button_set_three_state(value.primary, 1) == TKUI_ERROR_ARGUMENT);
        }
        test_colors(&value);
        if (kind == 2)
        {
            tkui_set_checked(value.primary, 0);
            CHECK(!tkui_get_checked(value.primary));
        }
        test_compact_pixels(&value);
        if (kind == 1)
        {
            tkui_button_parts parts;
            /* One common image path is checked for Split without duplicate for two wrappers. */
            CHECK(tkui_button_load_file_utf8(value.primary, "button-image.png") == TKUI_OK);
            CHECK(tkui_button_set_image_extent(value.primary, 16, 8) == TKUI_OK);
            check_image_compact(&value, 1);
            CHECK(tkui_core_button_parts_layout(
                &value.primary->state.layout_bounds, tkui_sdl_app_px(value.window, 32), &parts));
            CHECK(value.primary->button->image_layout.clip.right <= parts.primary.right);
            CHECK(value.primary->button->image_layout.image.right <= parts.primary.right);
            CHECK(tkui_button_clear_image(value.primary) == TKUI_OK);
        }
        if (kind)
        {
            compound_motion(&value);
        }
        layout.width = 16;
        layout.height = 30;
        CHECK(tkui_set_layout(value.primary, &layout) == TKUI_OK);
        paint(&value);
        {
            uint32_t *pixels = read_frame(&value);
            CHECK(pixels);
            if (pixels)
            {
                check_image_partial(&value, pixels);
            }
            free(pixels);
        }
        layout.width = TKUI_FILL;
        layout.height = 40;
        CHECK(tkui_set_layout(value.primary, &layout) == TKUI_OK);
        frame(&value);
        CHECK(tkui_on_event_utf8(value.primary, compound_changed, &value, NULL) == TKUI_OK);
        bounds = value.primary->state.layout_bounds;
        x = bounds.left + 20;
        arrow = bounds.right - 4;
        y = (bounds.top + bounds.bottom) / 2;
        tkui_focus(value.primary);
        if (kind)
        {
            pointer(&value, SDL_EVENT_MOUSE_BUTTON_DOWN, x, y);
            pointer(&value, SDL_EVENT_MOUSE_BUTTON_UP, arrow, y);
            frame(&value);
            CHECK(value.clicks == 0 && !value.primary->menu_popup);
            pointer(&value, SDL_EVENT_MOUSE_BUTTON_DOWN, x, y);
            pointer(&value, SDL_EVENT_MOUSE_BUTTON_UP, x, y);
            frame(&value);
            CHECK(value.clicks == 1 && value.changes == (kind == 2 ? 1 : 0));
            CHECK(!value.primary->menu_popup);
            CHECK(tkui_button_set_click_mode(value.primary, TKUI_CLICK_PRESS) == TKUI_OK);
            pointer(&value, SDL_EVENT_MOUSE_BUTTON_DOWN, x, y);
            frame(&value);
            CHECK(value.clicks == 2);
            pointer(&value, SDL_EVENT_MOUSE_BUTTON_UP, x, y);
            frame(&value);
            CHECK(value.clicks == 2);
            CHECK(tkui_button_set_click_mode(value.primary, TKUI_CLICK_HOVER) == TKUI_OK);
            move(&value, -5, -5);
            frame(&value);
            move(&value, x, y);
            frame(&value);
            CHECK(value.clicks == 3);
            if (popup)
            {
                move(&value, arrow, y);
                frame(&value);
                CHECK(value.primary->menu_popup);
                CHECK(tkui_sdl_app_menu_cancel(value.primary) == TKUI_OK);
            }
            CHECK(tkui_button_set_click_mode(value.primary, TKUI_CLICK_RELEASE) == TKUI_OK);
        }
        if (popup)
        {
            int checked = value.primary->state.checked;
            pointer(&value, SDL_EVENT_MOUSE_BUTTON_DOWN, arrow, y);
            pointer(&value, SDL_EVENT_MOUSE_BUTTON_UP, arrow, y);
            frame(&value);
            CHECK(value.primary->menu_popup);
            if (value.primary->menu_popup)
            {
                accept_compound(&value);
            }
            CHECK(value.commands == 1 && value.primary->state.checked == checked);
            tkui_focus(value.primary);
            {
                SDL_Event focus = { 0 }, open = { 0 };
                /* Synthetic shortcut follows focus owner as a real WM input. */
                focus.type = SDL_EVENT_WINDOW_FOCUS_GAINED;
                focus.window.windowID = SDL_GetWindowID(value.native);
                CHECK(SDL_PushEvent(&focus));
                open.type = SDL_EVENT_KEY_DOWN;
                open.key.windowID = focus.window.windowID;
                open.key.key = kind == 1 ? SDLK_DOWN : SDLK_F4;
                open.key.mod = kind == 1 ? SDL_KMOD_ALT : 0;
                CHECK(SDL_PushEvent(&open));
            }
            frame(&value);
            CHECK(value.primary->menu_popup);
            value.clear_on_menu = 1;
            if (value.primary->menu_popup)
            {
                accept_compound(&value);
            }
            CHECK(value.commands == 2 && !tkui_button_get_command_count(value.primary));
            CHECK(tkui_button_add_command_utf8(value.primary, "again", NULL) == 0);
            {
                tkui_widget *attached = tkui_menu(value.window);
                tkui_menu_item_utf8 item = tkui_menu_item_default_utf8();
                item.text = "Flyout takes precedence";
                CHECK(tkui_menu_add_item_utf8(attached, -1, &item) >= 0);
                CHECK(tkui_button_set_menu(value.primary, attached) == TKUI_OK);
                CHECK(tkui_button_show_menu(value.primary) == TKUI_OK);
                CHECK(tkui_menu_is_open(attached) && !value.primary->menu_popup);
                CHECK(tkui_menu_hide(attached) == TKUI_OK);
                CHECK(tkui_button_set_menu(value.primary, NULL) == TKUI_OK);
            }
            CHECK(tkui_on_event(value.primary, compound_classic, &value, NULL) == TKUI_OK);
            CHECK(tkui_button_show_menu(value.primary) == TKUI_OK && value.primary->menu_popup);
            value.close_on_click = 1;
            if (value.primary->menu_popup)
            {
                accept_compound(&value);
            }
            CHECK(value.window->state.dead && !value.window->native);
        }
        else
        {
            tkui_window_destroy(value.window);
        }
    }
}

/**
 * @brief Launches public SDL button scenes and checks for TUI resource release.
 * @return 0 on success, otherwise 1; SDL and app are destroyed before return.
 */
int main(void)
{
    scene value = { 0 };
    SDL_Window **windows;
    int count;
    size_t baseline = tkui_test_live_allocations();
    value.app = tkui_app_create();
    CHECK(value.app);
    if (!value.app)
    {
        return 1;
    }
    value.window = tkui_window_create_utf8(value.app, "public button", 600, 400);
    CHECK(value.window);
    if (!value.window)
    {
        tkui_app_destroy(value.app);
        return 1;
    }
    value.primary = tkui_button_utf8(value.window, "A\r\nA");
    value.peer = tkui_button(value.window, L"Classic A");
    CHECK(value.primary && value.peer);
    windows = SDL_GetWindows(&count);
    if (windows && count == 1)
    {
        value.native = windows[0];
    }
    SDL_free(windows);
    CHECK(value.native);
    if (value.primary && value.peer && value.native)
    {
        wchar_t wide[32];
        CHECK(tkui_get_kind(value.primary) == TKUI_BUTTON);
        CHECK(tkui_get_text_align(value.primary) == TKUI_TEXT_CENTER);
        CHECK(tkui_get_focus_policy(value.primary) == TKUI_FOCUS_STRONG);
        check_text(&value, "A\r\nA");
        CHECK(tkui_set_text(value.primary, L"A\u0416") == TKUI_OK);
        CHECK(tkui_get_text(value.primary, wide, 32) == 3 && !wcscmp(wide, L"A\u0416"));
        test_transactions(&value);
        tkui_window_show(value.window);
        frame(&value);
        paint(&value);
        {
            uint32_t *pixels = read_frame(&value);
            CHECK(pixels);
            free(pixels);
        }
        test_colors(&value);
        test_compact_pixels(&value);
        test_click_modes(&value);
        test_input(&value);
        test_toggle(value.app);
        test_repeat(value.app);
        test_hyperlink(value.app);
        test_images(value.app);
        test_compound(value.app);
    }
    tkui_app_destroy(value.app);
    CHECK(tkui_test_live_allocations() == baseline);
    return failures ? 1 : 0;
}
