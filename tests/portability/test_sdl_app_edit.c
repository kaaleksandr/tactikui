/** @file test_sdl_app_edit.c @brief Public SDL EditLine: pixels, input, IME and callback lifecycle. */
#define SDL_MAIN_HANDLED
#include "../../src/platform/tkui_sdl_app_internal.h"
#include "../../src/platform/tkui_sdl_app_edit_internal.h"
#include <tactik/core/tkui_raster_marks.h>
#include <tactik/core/tkui_theme.h>
#include <tactik/tkui_utf8.h>
#include "../tkui_test_hooks.h"
#include <SDL3/SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

/** @brief All checks are also active with NDEBUG. */
static int failures;

/** @brief Borrowing scenes; children handles are cleaned after closing the window. */
typedef struct scene
{
    tkui_app *app;
    tkui_window *window;
    tkui_widget *field, *other;
    SDL_Window *native;
    int changes, finished, reason, classic_changes, classic_finished;
    int restyle, close_on_finish, close_on_change, closed;
    char last_finished[128];
    char clipboard[128];
    int reads, writes, clipboard_error, clipboard_reentry;
    int validating, validate_cancel, normalize_validation, close_on_validate;
} scene;

/**
 * @brief Accounts for violation with expression, line number, and SDL diagnostics.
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

/** @brief Calculates the condition once, regardless of the assembly configuration. */
#define CHECK(expression) check((expression) != 0, #expression, __LINE__)

/**
 * @brief Executes the actual prepare/render through the public run and terminates it with the quit event.
 * @param value Borrowed UI thread scene with live window; not NULL.
 * @return Returns nothing; the window remains active after return.
 */
static void frame(scene *value)
{
    SDL_Event quit = { 0 };
    quit.type = SDL_EVENT_QUIT;
    CHECK(SDL_PushEvent(&quit));
    CHECK(tkui_app_run(value->app) == 0 && !value->window->state.dead);
}

/**
 * @brief Creates an independent ARGB8888 snapshot of the real SDL client framebuffer.
 * @param value Borrowed scene after render; not NULL.
 * @return Owning pixels for free or NULL on read/memory error.
 */
static uint32_t *read_frame(scene *value)
{
    SDL_Surface *surface = SDL_GetWindowSurface(value->native);
    uint32_t *pixels;
    int width = value->window->size.pixel_width, height = value->window->size.pixel_height;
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
 * @brief Compares the entire frame with an independent full text image.
 * @param value Borrowed scene after render; not NULL.
 * @param expected Borrowing ARGB8888 pixels of client surface size; not NULL.
 * @return Returns nothing; outputs only the first mismatch of each frame.
 */
static void compare_frame(scene *value, const uint32_t *expected)
{
    uint32_t *actual = read_frame(value);
    size_t index,
        count = (size_t)value->window->size.pixel_width * value->window->size.pixel_height;
    if (!actual)
    {
        return;
    }
    for (index = 0; index < count; ++index)
    {
        if (actual[index] != expected[index])
        {
            fprintf(stderr, "pixel %zu: %08x != %08x\n", index, actual[index], expected[index]);
            CHECK(0);
            break;
        }
    }
    free(actual);
}

/**
 * @brief Checks compact glyph placement and partial redrawing over the expected themed frame.
 * @param value Borrowed scene with only visible unfocused EditLine; not NULL.
 * @param text Borrowing the source UTF-8 text of the model; not NULL.
 * @param disabled A non-zero value selects muted text.
 * @param dirty A non-zero value additionally checks the narrow dirty area across the glyph.
 * @param direct A non-zero value draws without run for synthetic DPI/HC, without reading OS settings.
 * @return Returns nothing; the full standard includes the actual ink with top/bottom outputs.
 */
static void check_compact(scene *value, const char *text, int disabled, int dirty, int direct)
{
    tkui_text_font *font = NULL;
    tkui_text_layout *line = NULL;
    tkui_text_metrics metrics;
    tkui_text_placement placement;
    tkui_style style = tkui_get_style(value->field);
    tkui_layout layout = tkui_get_layout(value->field);
    const tkui_theme *theme = &value->app->state.effective_theme;
    const char *path = SDL_GetEnvironmentVariable(SDL_GetEnvironment(), "TACTIK_SDL_FONT");
    tkui_raster_surface surface;
    tkui_core_rect bounds;
    uint32_t *expected = NULL;
    int width, height, padding, radius;
    tkui_color background, border, foreground;
    CHECK(tkui_sdl_app_font_open(NULL,
                                 theme,
                                 &style,
                                 value->window->size.display_scale,
                                 value->app->state.high_contrast,
                                 path,
                                 0,
                                 &font) == TKUI_OK);
    if (!font)
    {
        return;
    }
    CHECK(tkui_text_layout_create(font, text, TKUI_TEXT_AUTO, &line) == TKUI_TEXT_OK);
    if (!line)
    {
        goto cleanup;
    }
    CHECK(tkui_text_layout_metrics(line, &metrics) == TKUI_TEXT_OK);
    {
        double dip = metrics.height / (double)value->window->size.display_scale;
        layout.height = (int)dip;
        if (layout.height < dip)
        {
            ++layout.height;
        }
    }
    layout.width = 260;
    CHECK(tkui_set_layout(value->field, &layout) == TKUI_OK);
    if (direct)
    {
        CHECK(tkui_sdl_canvas_invalidate(value->window->canvas, NULL) == TKUI_SDL_OK);
        CHECK(tkui_sdl_canvas_render(value->window->canvas,
                                     theme->background,
                                     tkui_sdl_app_text_draw,
                                     value->window) == TKUI_SDL_OK);
    }
    else
    {
        frame(value);
    }
    bounds = value->field->state.layout_bounds;
    width = value->window->size.pixel_width;
    height = value->window->size.pixel_height;
    expected = (uint32_t *)malloc((size_t)width * height * sizeof(*expected));
    CHECK(expected);
    if (!expected)
    {
        goto cleanup;
    }
    surface.pixels = expected;
    surface.width = width;
    surface.height = height;
    surface.stride_pixels = (size_t)width;
    surface.clip.left = 0;
    surface.clip.top = 0;
    surface.clip.right = width;
    surface.clip.bottom = height;
    surface.alpha = 0xff000000u;
    CHECK(tkui_raster_fill(&surface, theme->background));
    {
        const tkui_widget *parent;
        for (parent = value->field->state.parent; parent; parent = parent->state.parent)
        {
            const tkui_core_rect *clip = &parent->state.layout_bounds;
            surface.clip.left = surface.clip.left > clip->left ? surface.clip.left : clip->left;
            surface.clip.top = surface.clip.top > clip->top ? surface.clip.top : clip->top;
            surface.clip.right =
                surface.clip.right < clip->right ? surface.clip.right : clip->right;
            surface.clip.bottom =
                surface.clip.bottom < clip->bottom ? surface.clip.bottom : clip->bottom;
        }
    }
    background = !value->app->state.high_contrast && (style.override_mask & TKUI_STYLE_BACKGROUND)
                     ? style.background
                     : theme->surface;
    border = !value->app->state.high_contrast && (style.override_mask & TKUI_STYLE_BORDER)
                 ? style.border
                 : theme->control_border;
    if (value->field->state.validation.invalid && !disabled)
    {
        border = theme->error;
        if (!value->app->state.high_contrast && tkui_color_contrast(border, background) < 3.0)
        {
            border = tkui_color_contrast(0, background) > tkui_color_contrast(0xffffff, background)
                         ? 0
                         : 0xffffff;
        }
    }
    radius = tkui_sdl_app_px(
        value->window, style.override_mask & TKUI_STYLE_RADIUS ? style.radius : theme->radius);
    CHECK(tkui_raster_theme_box(&surface,
                                &bounds,
                                background,
                                border,
                                radius,
                                theme,
                                tkui_sdl_app_px(value->window, 5),
                                disabled || value->app->state.high_contrast ? TKUI_RELIEF_FLAT
                                                                            : TKUI_RELIEF_INSET));
    padding = tkui_sdl_app_px(
        value->window, style.override_mask & TKUI_STYLE_PADDING ? style.padding : layout.padding);
    CHECK(tkui_text_place_line(line,
                               &bounds,
                               padding,
                               padding,
                               (tkui_text_alignment)tkui_get_text_align(value->field),
                               &placement) == TKUI_TEXT_OK);
    foreground = disabled ? theme->muted
                 : !value->app->state.high_contrast && (style.override_mask & TKUI_STYLE_TEXT)
                     ? style.text
                     : theme->text;
    CHECK(tkui_text_draw_placed(line, &surface, &placement, foreground) == TKUI_TEXT_OK);
    compare_frame(value, expected);
    if (dirty)
    {
        tkui_core_rect clip = bounds;
        clip.left += 11;
        clip.right = clip.left + 7;
        CHECK(tkui_sdl_canvas_invalidate(value->window->canvas, &clip) == TKUI_SDL_OK);
        CHECK(tkui_sdl_canvas_render(value->window->canvas,
                                     theme->background,
                                     tkui_sdl_app_text_draw,
                                     value->window) == TKUI_SDL_OK);
        compare_frame(value, expected);
    }
cleanup:
    free(expected);
    tkui_text_layout_destroy(line);
    tkui_text_font_destroy(font);
}

/**
 * @brief Checks all presets/modes, various em/padding, alignment, disabled and explicit colors.
 * @param value Borrowed scene with only visible EditLine; not NULL.
 * @param text Borrowing source UTF-8 text; not NULL.
 * @return Returns nothing; each frame is checked against a full independent drawing of the text.
 */
static void test_render(scene *value, const char *text)
{
    const int sizes[] = { 12, 21, 37 };
    tkui_widget *root = tkui_window_root(value->window);
    tkui_style style = { 0 };
    int preset, mode, size, pad, alignment, disabled;
    style.override_mask = TKUI_STYLE_FONT_SIZE | TKUI_STYLE_PADDING;
    for (preset = 0; preset < TKUI_THEME_PRESET_COUNT; ++preset)
    {
        for (mode = TKUI_THEME_MODE_LIGHT; mode <= TKUI_THEME_MODE_DARK; ++mode)
        {
            CHECK(tkui_app_set_preset(
                      value->app, (tkui_theme_preset)preset, (tkui_theme_mode)mode) == TKUI_OK);
            for (size = 0; size < 3; ++size)
            {
                for (pad = 0; pad < 2; ++pad)
                {
                    style.font_size = sizes[size];
                    style.padding = pad * 8;
                    CHECK(tkui_set_style(value->field, &style) == TKUI_OK);
                    for (alignment = TKUI_TEXT_LEFT; alignment <= TKUI_TEXT_RIGHT; ++alignment)
                    {
                        CHECK(tkui_set_text_align(value->field, (tkui_text_align)alignment) ==
                              TKUI_OK);
                        for (disabled = 0; disabled < 2; ++disabled)
                        {
                            tkui_set_enabled(root, !disabled);
                            check_compact(value,
                                          text,
                                          disabled,
                                          !disabled && alignment == TKUI_TEXT_CENTER,
                                          0);
                            if (!disabled && alignment == TKUI_TEXT_CENTER)
                            {
                                CHECK(tkui_set_validation_error_utf8(value->field, "error") ==
                                      TKUI_OK);
                                check_compact(value, text, 0, 1, 0);
                                CHECK(tkui_set_validation_error_utf8(value->field, NULL) ==
                                      TKUI_OK);
                            }
                        }
                    }
                }
            }
        }
    }
    tkui_set_enabled(root, 1);
    style.override_mask |=
        TKUI_STYLE_TEXT | TKUI_STYLE_BACKGROUND | TKUI_STYLE_BORDER | TKUI_STYLE_RADIUS;
    style.text = 0xffffff;
    style.background = 0x223344;
    style.border = 0x99aabb;
    style.radius = 6;
    CHECK(tkui_set_style(value->field, &style) == TKUI_OK);
    check_compact(value, text, 0, 1, 0);
    style.background = value->app->state.effective_theme.error;
    CHECK(tkui_set_style(value->field, &style) == TKUI_OK);
    CHECK(tkui_set_validation_error_utf8(value->field, "error") == TKUI_OK);
    check_compact(value, text, 0, 1, 0);
    tkui_set_enabled(root, 0);
    check_compact(value, text, 1, 1, 0);
    tkui_set_enabled(root, 1);
    CHECK(tkui_set_validation_error_utf8(value->field, NULL) == TKUI_OK);
}

/**
 * @brief Checks the public factory rollback and write failure before changing the model.
 * @param value Borrowed scene with two live fields; not NULL.
 * @param text The borrowed base value of the primary field; not NULL.
 * @return Returns nothing; the additional successfully created field is hidden.
 */
static void test_transactions(scene *value, const char *text)
{
    tkui_widget *root = tkui_window_root(value->window);
    tkui_widget *last = root->state.last_child, *created = NULL;
    tkui_widget_id previous_id = value->app->state.last_widget_id;
    size_t baseline = tkui_test_live_allocations(), attempt;
    for (attempt = 0; attempt < 256; ++attempt)
    {
        tkui_test_fail_allocations_after(attempt);
        created = tkui_edit_line_utf8(root, text);
        tkui_test_reset_allocations();
        if (created)
        {
            break;
        }
        CHECK(tkui_app_last_status(value->app) == TKUI_ERROR_MEMORY);
        CHECK(root->state.last_child == last && value->app->state.last_widget_id == previous_id);
        CHECK(tkui_test_live_allocations() == baseline && !value->app->busy);
    }
    CHECK(created);
    if (created)
    {
        tkui_set_visible(created, 0);
    }
    tkui_test_fail_allocations_after(0);
    CHECK(tkui_set_text_utf8(value->field, "replacement") == TKUI_ERROR_MEMORY);
    tkui_test_reset_allocations();
    CHECK(!strcmp(tkui_edit_model_text(value->field->edit->model), text));
    CHECK(tkui_edit_line_set_placeholder_utf8(value->field, "old") == TKUI_OK);
    tkui_test_fail_allocations_after(0);
    CHECK(tkui_edit_line_set_placeholder_utf8(value->field, "new") == TKUI_ERROR_MEMORY);
    tkui_test_reset_allocations();
    {
        char hint[8];
        CHECK(tkui_edit_line_get_placeholder_utf8(value->field, hint, sizeof(hint)) == 4);
        CHECK(!strcmp(hint, "old"));
    }
    CHECK(tkui_edit_line_set_placeholder_utf8(value->field, "") == TKUI_OK);
}

/**
 * @brief Checks DPI refresh and preserving accepted SDK limits when fonts fail late.
 * @param value Borrowed visible scene without focus; not NULL.
 * @param text Borrowing source value; not NULL.
 * @return Returns nothing; the next run restores the SDL window scale.
 */
static void test_scale(scene *value, const char *text)
{
    float original = value->window->size.display_scale;
    value->window->size.display_scale *= 1.5f;
    {
        int width, height;
        float staged_scale = value->window->size.display_scale;
        CHECK(tkui_window_get_client_size(value->window, &width, &height) == TKUI_OK);
        CHECK(width > 0 && height > 0 && value->window->size.display_scale == staged_scale);
    }
    CHECK(tkui_sdl_app_text_stage(value->window,
                                  &value->app->state.effective_theme,
                                  value->app->state.high_contrast) == TKUI_OK);
    CHECK(tkui_sdl_app_text_layout(value->window) == TKUI_OK);
    tkui_sdl_app_text_finish(value->window, 1);
    CHECK(tkui_set_validation_error_utf8(value->field, "error") == TKUI_OK);
    check_compact(value, text, 0, 1, 1);
    CHECK(tkui_set_validation_error_utf8(value->field, NULL) == TKUI_OK);
    frame(value);
    CHECK(value->window->size.display_scale == original);
    value->window->size.display_scale *= 1.5f;
    tkui_test_fail_allocations_after(0);
    CHECK(tkui_window_set_size_limits(value->window, 0, 0, 16000, 0) == TKUI_ERROR_MEMORY);
    tkui_test_reset_allocations();
    CHECK(value->window->state.window_limits.max_width == 16000);
    CHECK(value->window->size.display_scale == original * 1.5f);
    /* Getter does not mask the incomplete DPI preparation, and retry completes it with the new borders. */
    {
        int width, height;
        CHECK(tkui_window_get_client_size(value->window, &width, &height) == TKUI_OK);
        CHECK(value->window->size.display_scale == original * 1.5f);
    }
    tkui_window_update_layout(value->window);
    CHECK(tkui_app_last_status(value->app) == TKUI_OK);
    CHECK(value->window->size.display_scale == original);
    CHECK(value->window->state.window_limits.max_width == 16000);
    CHECK(tkui_window_set_size_limits(value->window, 0, 0, 0, 0) == TKUI_OK);
}

/**
 * @brief Checks the priority of system HC colors over explicit style without changing OS settings.
 * @param value Borrowed scene without focus, with style from test_render; not NULL.
 * @param text Borrowing source UTF-8 text; not NULL.
 * @return Returns nothing; public change of preset restores OS settings.
 */
static void test_high_contrast(scene *value, const char *text)
{
    tkui_system_preferences preferences;
    tkui_system_preferences_init(&preferences);
    preferences.high_contrast = 1;
    preferences.window = 0;
    preferences.text = 0xffffff;
    preferences.disabled_text = 0xc0c0c0;
    CHECK(tkui_system_effective_theme(&value->app->state.theme,
                                      &preferences,
                                      &value->app->state.effective_theme) == TKUI_OK);
    value->app->state.high_contrast = 1;
    CHECK(tkui_set_validation_error_utf8(value->field, "error") == TKUI_OK);
    CHECK(tkui_sdl_app_text_stage(value->window, &value->app->state.effective_theme, 1) == TKUI_OK);
    CHECK(tkui_sdl_app_text_layout(value->window) == TKUI_OK);
    tkui_sdl_app_text_finish(value->window, 1);
    check_compact(value, text, 0, 1, 1);
    CHECK(tkui_set_validation_error_utf8(value->field, NULL) == TKUI_OK);
    CHECK(tkui_app_set_preset(value->app, TKUI_THEME_GOLD, TKUI_THEME_MODE_DARK) == TKUI_OK);
}

/**
 * @brief Places the key after synthetic window focus in the actual SDL queue.
 * @param value Borrowed scene with live SDK window; not NULL.
 * @param key SDL key code.
 * @param modifiers SDL_KMOD_CTRL/SHIFT or zero.
 * @return Returns nothing; delivery is performed by the next public run.
 */
static void queue_key(scene *value, SDL_Keycode key, SDL_Keymod modifiers)
{
    SDL_Event event = { 0 };
    event.type = SDL_EVENT_WINDOW_FOCUS_GAINED;
    event.window.windowID = SDL_GetWindowID(value->native);
    CHECK(SDL_PushEvent(&event));
    memset(&event, 0, sizeof(event));
    event.type = SDL_EVENT_KEY_DOWN;
    event.key.windowID = SDL_GetWindowID(value->native);
    event.key.key = key;
    event.key.mod = modifiers;
    CHECK(SDL_PushEvent(&event));
}

/**
 * @brief Puts committed UTF-8 input into the queue of its window.
 * @param value Borrowed scene with live SDK window; not NULL.
 * @param text Borrowed UTF-8, living until the end of the next run; not NULL.
 * @return Returns nothing; the source bytes are not changed.
 */
static void queue_text(scene *value, const char *text)
{
    SDL_Event event = { 0 };
    event.type = SDL_EVENT_TEXT_INPUT;
    event.text.windowID = SDL_GetWindowID(value->native);
    event.text.text = text;
    CHECK(SDL_PushEvent(&event));
}

/**
 * @brief Considers UTF-8 CHANGE/VALIDATING/FINISHED and checks changes/closures from callback.
 * @param event Borrowed event before return; text events have an independent snapshot.
 * @param context Borrowing scene until end of run; not NULL.
 * @return Returns nothing; the controller remains alive until active finish is returned.
 */
static void changed(tkui_event_utf8 *event, void *context)
{
    scene *value = (scene *)context;
    CHECK(event->source == value->field);
    if (event->type == TKUI_CHANGE)
    {
        CHECK(!event->text);
        ++value->changes;
        if (value->close_on_change)
        {
            tkui_window_destroy(value->window);
            CHECK(value->window->state.dead && value->window->close_pending);
            CHECK(value->window->native && value->field->edit->control);
            ++value->closed;
        }
    }
    else if (event->type == TKUI_VALIDATING)
    {
        char snapshot[128];
        ++value->validating;
        CHECK(event->text && strlen(event->text) < sizeof(snapshot));
        if (event->text && strlen(event->text) < sizeof(snapshot))
        {
            memcpy(snapshot, event->text, strlen(event->text) + 1);
            if (value->normalize_validation)
            {
                CHECK(tkui_set_text_utf8(value->field, "fixed") == TKUI_OK);
                CHECK(tkui_set_text_validation_rules(value->field, NULL) == TKUI_OK);
                CHECK(tkui_validate(value->field) == TKUI_ERROR_ARGUMENT);
                CHECK(!strcmp(event->text, snapshot));
            }
            if (value->close_on_validate)
            {
                tkui_window_destroy(value->window);
                CHECK(value->window->state.dead && value->window->close_pending);
                CHECK(value->window->native && value->field->edit->control);
                CHECK(!strcmp(event->text, snapshot));
                ++value->closed;
            }
        }
        event->cancel = value->validate_cancel;
    }
    else if (event->type == TKUI_EDITING_FINISHED)
    {
        CHECK(event->text && strlen(event->text) < sizeof(value->last_finished));
        if (event->text && strlen(event->text) < sizeof(value->last_finished))
        {
            memcpy(value->last_finished, event->text, strlen(event->text) + 1);
        }
        ++value->finished;
        value->reason = event->value;
        if (value->restyle)
        {
            tkui_theme theme = tkui_app_theme(value->app);
            ++theme.font_size;
            CHECK(tkui_app_set_theme(value->app, &theme) == TKUI_OK);
            CHECK(!strcmp(event->text, value->last_finished));
        }
        if (value->close_on_finish)
        {
            tkui_window_destroy(value->window);
            CHECK(value->window->state.dead && value->window->close_pending);
            CHECK(value->window->native && value->field->edit->control);
            CHECK(!strcmp(event->text, value->last_finished));
            ++value->closed;
        }
    }
}

/**
 * @brief Checks the classic wchar_t FINISHED snapshot and its independence from the program record.
 * @param event Borrowed classic event before return; text FINISHED is not NULL.
 * @param context Borrowing scene until end of run; not NULL.
 * @return Returns nothing; the program entry does not generate an additional CHANGE.
 */
static void classic_changed(tkui_event *event, void *context)
{
    scene *value = (scene *)context;
    if (event->type == TKUI_CHANGE)
    {
        ++value->classic_changes;
    }
    else if (event->type == TKUI_VALIDATING)
    {
        CHECK(event->text && !wcscmp(event->text, L"\u0416\U0001F680"));
    }
    else if (event->type == TKUI_EDITING_FINISHED)
    {
        CHECK(event->text && !wcscmp(event->text, L"\u0416\U0001F680"));
        CHECK(tkui_set_text_utf8(value->field, "changed") == TKUI_OK);
        CHECK(!wcscmp(event->text, L"\u0416\U0001F680"));
        ++value->classic_finished;
    }
}

/**
 * @brief Checks the public getter without partially writing the short buffer.
 * @param value Borrowed scene with live field; not NULL.
 * @param expected Borrowing expected UTF-8 text with zero; up to 127 bytes.
 * @return Nothing is returned; the getter does not change the model and callback counters.
 */
static void check_text(scene *value, const char *expected)
{
    char buffer[128];
    memset(buffer, 0x5a, sizeof(buffer));
    CHECK(tkui_get_text_utf8(value->field, buffer, 1) == strlen(expected) + 1);
    CHECK(!*expected || buffer[0] == 0x5a);
    CHECK(tkui_get_text_utf8(value->field, buffer, sizeof(buffer)) == strlen(expected) + 1);
    CHECK(!strcmp(buffer, expected));
}

/**
 * @brief Deliver the left-click event through the window queue and executes one frame.
 * @param value Borrowed visible scene with input field; not NULL.
 * @param type SDL type: press, release or move with the button pressed.
 * @param x Horizontal coordinate in physical pixels of the window, including outside the frame.
 * @param clicks The number of consecutive SDL clicks; ignored for movement.
 * @return Returns nothing; after the frame, the selection is available via the public API.
 */
static void mouse_event(scene *value, Uint32 type, int x, Uint8 clicks)
{
    SDL_Event event = { 0 };
    tkui_sdl_size size = value->window->size;
    tkui_core_rect bounds = value->field->state.layout_bounds;
    SDL_WindowID id = SDL_GetWindowID(value->native);
    float logical_x = (float)x * size.width / size.pixel_width;
    float logical_y = (float)(bounds.top + bounds.bottom) * 0.5f * size.height / size.pixel_height;
    event.type = type;
    if (type == SDL_EVENT_MOUSE_MOTION)
    {
        event.motion.windowID = id;
        event.motion.state = SDL_BUTTON_LMASK;
        event.motion.x = logical_x;
        /* Even with constant X, this is the actual movement relative to the press. */
        event.motion.y = logical_y + 1.0f;
    }
    else
    {
        event.button.windowID = id;
        event.button.button = SDL_BUTTON_LEFT;
        event.button.clicks = clicks;
        event.button.x = logical_x;
        event.button.y = logical_y;
    }
    CHECK(SDL_PushEvent(&event));
    frame(value);
}

/**
 * @brief Checks public mouse highlighting, including UTF-8 compound grapheme.
 * @param value Borrowed scene with live field; not NULL.
 * @param expected Expected UTF-8 highlighted text less than 32 bytes long; not NULL.
 * @return Returns nothing; logs length and content errors.
 */
static void check_mouse_text(scene *value, const char *expected)
{
    char selected[32] = { 0 };
    CHECK(tkui_edit_line_get_selected_text_utf8(value->field, selected, sizeof(selected)) ==
          strlen(expected) + 1);
    if (strcmp(selected, expected) != 0)
    {
        fprintf(stderr, "Mouse selection: expected \"%s\", got \"%s\"\n", expected, selected);
        ++failures;
    }
}

/**
 * @brief Checks for word retention when getting focus scrolls to the end of the field.
 * @param value Visible scene with active window and text alignment to the left; not NULL.
 * @param padding The actual horizontal offset of the field in physical pixels.
 * @return Returns nothing; restores the original field size.
 */
static void test_scrolled_mouse_word(scene *value, int padding)
{
    const char word[] = "supercalifragilistic";
    tkui_layout saved = tkui_get_layout(value->field), narrow = saved;
    int edge, start, length;
    narrow.width = 96;
    CHECK(tkui_sdl_input_focus(&value->window->input, 0) == TKUI_SDL_OK);
    CHECK(tkui_set_layout(value->field, &narrow) == TKUI_OK);
    CHECK(tkui_set_text_utf8(value->field, "supercalifragilistic next") == TKUI_OK);
    CHECK(tkui_edit_line_set_selection(value->field, 0, 0) == TKUI_OK);
    frame(value);
    CHECK(!tkui_has_focus(value->field));
    edge = value->field->state.layout_bounds.right - padding - 1;
    mouse_event(value, SDL_EVENT_MOUSE_BUTTON_DOWN, edge, 2);
    CHECK(tkui_has_focus(value->field));
    check_mouse_text(value, word);
    mouse_event(value, SDL_EVENT_MOUSE_MOTION, edge, 0);
    check_mouse_text(value, word);
    mouse_event(value, SDL_EVENT_MOUSE_BUTTON_UP, edge, 2);
    check_mouse_text(value, word);

    /* A new click in the same pixel will see the current layout with the end of the word at the edge. */
    mouse_event(value, SDL_EVENT_MOUSE_BUTTON_DOWN, edge, 1);
    mouse_event(value, SDL_EVENT_MOUSE_BUTTON_UP, edge, 1);
    CHECK(tkui_edit_line_get_selection(value->field, &start, &length) == TKUI_OK);
    CHECK(start == (int)strlen(word) && !length);
    CHECK(tkui_set_layout(value->field, &saved) == TKUI_OK);
}

/**
 * @brief Checks the positioning of the cart, Shift, double and triple click and grab when drag.
 * @param value Borrowed visible scene with prepared geometry; not NULL.
 * @return Returns nothing; restores the input and field alignment settings.
 */
static void test_mouse_selection(scene *value)
{
    const char source[] = "ox le\xcc\x81 go";
    const size_t offsets[] = { 1, 4, 7, 8 };
    int x[4], start, length, padding;
    size_t index;
    tkui_style style = tkui_get_style(value->field);
    tkui_layout layout = tkui_get_layout(value->field);
    tkui_text_align alignment = tkui_get_text_align(value->field);
    tkui_text_layout *line = NULL;
    tkui_core_rect bounds;
    SDL_Event activate = { 0 };
    SDL_Keymod saved_mods = SDL_GetModState();
    CHECK(tkui_set_text_utf8(value->field, source) == TKUI_OK);
    CHECK(tkui_set_text_align(value->field, TKUI_TEXT_LEFT) == TKUI_OK);
    /* SDL dummy does not activate the window itself before a synthetic mouse click. */
    activate.type = SDL_EVENT_WINDOW_FOCUS_GAINED;
    activate.window.windowID = SDL_GetWindowID(value->native);
    CHECK(SDL_PushEvent(&activate));
    frame(value);
    bounds = value->field->state.layout_bounds;
    padding = tkui_sdl_app_px(
        value->window, style.override_mask & TKUI_STYLE_PADDING ? style.padding : layout.padding);
    CHECK(tkui_text_layout_create(value->field->edit->font, source, TKUI_TEXT_AUTO, &line) ==
          TKUI_TEXT_OK);
    if (!line)
    {
        return;
    }
    for (index = 0; index < sizeof(offsets) / sizeof(offsets[0]); ++index)
    {
        tkui_text_caret caret = { offsets[index], TKUI_TEXT_DOWNSTREAM };
        CHECK(tkui_text_grapheme_geometry(line, &caret, &x[index]) == TKUI_TEXT_OK);
        x[index] += bounds.left + padding;
    }
    tkui_text_layout_destroy(line);
    CHECK(tkui_on_event_utf8(value->field, changed, value, NULL) == TKUI_OK);
    SDL_SetModState(SDL_KMOD_NONE);

    /* The last pixel e with an accent is closer to the next carriage, but still inside the word. */
    mouse_event(value, SDL_EVENT_MOUSE_BUTTON_DOWN, x[2] - 1, 2);
    CHECK(value->window->input.captured == value->field->state.id);
    check_mouse_text(value, "le\xcc\x81");
    mouse_event(value, SDL_EVENT_MOUSE_MOTION, x[3] + 1, 0);
    check_mouse_text(value, "le\xcc\x81 go");
    mouse_event(value, SDL_EVENT_MOUSE_MOTION, bounds.left - 1, 0);
    check_mouse_text(value, "ox le\xcc\x81");
    mouse_event(value, SDL_EVENT_MOUSE_MOTION, x[2] - 1, 0);
    mouse_event(value, SDL_EVENT_MOUSE_BUTTON_UP, x[2] - 1, 2);
    check_mouse_text(value, "le\xcc\x81");
    CHECK(!value->window->input.captured);

    /* The queue can deliver the end of the gesture coordinate first when releasing the button. */
    mouse_event(value, SDL_EVENT_MOUSE_BUTTON_DOWN, x[2] - 1, 2);
    mouse_event(value, SDL_EVENT_MOUSE_BUTTON_UP, x[3] + 1, 2);
    check_mouse_text(value, "le\xcc\x81 go");

    /* A push-button motion completes the capture even if a push event is missed. */
    mouse_event(value, SDL_EVENT_MOUSE_BUTTON_DOWN, x[2] - 1, 2);
    {
        SDL_Event hover = { 0 };
        hover.type = SDL_EVENT_MOUSE_MOTION;
        hover.motion.windowID = SDL_GetWindowID(value->native);
        CHECK(SDL_PushEvent(&hover));
        frame(value);
    }
    CHECK(!value->window->input.captured);
    check_mouse_text(value, "le\xcc\x81");

    mouse_event(value, SDL_EVENT_MOUSE_BUTTON_DOWN, x[1], 1);
    mouse_event(value, SDL_EVENT_MOUSE_BUTTON_UP, x[1], 1);
    CHECK(tkui_edit_line_get_selection(value->field, &start, &length) == TKUI_OK);
    CHECK(start == 4 && length == 0);
    SDL_SetModState(SDL_KMOD_SHIFT);
    mouse_event(value, SDL_EVENT_MOUSE_BUTTON_DOWN, x[3], 1);
    mouse_event(value, SDL_EVENT_MOUSE_BUTTON_UP, x[3], 1);
    check_mouse_text(value, "e\xcc\x81 ");
    SDL_SetModState(SDL_KMOD_NONE);

    CHECK(tkui_edit_line_set_read_only(value->field, 1) == TKUI_OK);
    CHECK(tkui_sdl_input_focus(&value->window->input, 0) == TKUI_SDL_OK);
    mouse_event(value, SDL_EVENT_MOUSE_BUTTON_DOWN, x[0], 2);
    check_mouse_text(value, "ox");
    mouse_event(value, SDL_EVENT_MOUSE_MOTION, x[3] + 1, 0);
    mouse_event(value, SDL_EVENT_MOUSE_BUTTON_UP, x[3] + 1, 2);
    check_mouse_text(value, source);
    mouse_event(value, SDL_EVENT_MOUSE_BUTTON_DOWN, x[0], 3);
    mouse_event(value, SDL_EVENT_MOUSE_BUTTON_UP, x[0], 3);
    check_mouse_text(value, source);
    CHECK(tkui_edit_line_set_password(value->field, 1) == TKUI_OK);
    CHECK(tkui_edit_line_set_selection(value->field, 0, 0) == TKUI_OK);
    mouse_event(value, SDL_EVENT_MOUSE_BUTTON_DOWN, bounds.left + padding + 1, 2);
    mouse_event(value, SDL_EVENT_MOUSE_BUTTON_UP, bounds.left + padding + 1, 2);
    CHECK(tkui_edit_line_get_selection(value->field, &start, &length) == TKUI_OK);
    CHECK(start == 0 && length == 9);
    check_text(value, source);
    CHECK(value->changes == 0 && !tkui_edit_line_get_modified(value->field));

    CHECK(tkui_on_event_utf8(value->field, NULL, NULL, NULL) == TKUI_OK);
    CHECK(tkui_edit_line_set_password(value->field, 0) == TKUI_OK);
    CHECK(tkui_edit_line_set_read_only(value->field, 0) == TKUI_OK);
    test_scrolled_mouse_word(value, padding);
    SDL_SetModState(saved_mods);
    CHECK(tkui_set_text_align(value->field, alignment) == TKUI_OK);
}

/**
 * @brief Checks public UTF-16 borders and independent UTF-8/wchar_t selection snapshots.
 * @param value Borrowed live scene of UI thread; not NULL.
 * @return Returns nothing; program operations do not send CHANGE.
 */
static void test_selection(scene *value)
{
    int start = 99, length = 99;
    char selected[16];
    wchar_t wide[8];
    CHECK(tkui_set_text_utf8(value->field,
                             "A\xcc\x81\xf0\x9f\x9a\x80"
                             "B") == TKUI_OK);
    CHECK(tkui_edit_line_set_selection(value->field, 3, 1) == TKUI_OK);
    tkui_test_fail_allocations_after(0);
    CHECK(tkui_edit_line_get_selection(value->field, &start, &length) == TKUI_OK);
    CHECK(start == 2 && length == 2);
    memset(selected, 0x5a, sizeof(selected));
    CHECK(tkui_edit_line_get_selected_text_utf8(value->field, selected, 4) == 5);
    CHECK(selected[0] == 0x5a);
    CHECK(tkui_edit_line_get_selected_text_utf8(value->field, selected, sizeof(selected)) == 5);
    CHECK(!strcmp(selected, "\xf0\x9f\x9a\x80"));
    wide[0] = L'Z';
    CHECK(tkui_edit_line_get_selected_text(value->field, wide, 1) ==
          (sizeof(wchar_t) == 2 ? 3u : 2u));
    CHECK(wide[0] == L'Z');
    CHECK(tkui_edit_line_get_selected_text(value->field, wide, 8) ==
          (sizeof(wchar_t) == 2 ? 3u : 2u));
    CHECK(!wcscmp(wide, L"\U0001F680"));
    tkui_test_reset_allocations();
    CHECK(tkui_edit_line_set_selection(value->field, 3, 0) == TKUI_OK);
    CHECK(tkui_edit_line_get_selection(value->field, &start, NULL) == TKUI_OK && start == 2);
    CHECK(tkui_edit_line_get_selection(value->field, NULL, &length) == TKUI_OK && !length);
    CHECK(tkui_edit_line_get_selected_text_utf8(value->field, selected, sizeof(selected)) == 1);
    CHECK(!*selected);
    CHECK(tkui_edit_line_set_selection(value->field, -1, 0) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_edit_line_get_selection(value->field, NULL, NULL) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_edit_line_select_all(value->field) == TKUI_OK);
    CHECK(tkui_edit_line_get_selection(value->field, &start, &length) == TKUI_OK);
    CHECK(start == 0 && length == 5);
    CHECK(tkui_edit_line_get_selected_text_utf8(value->field, selected, sizeof(selected)) == 9);
    CHECK(!strcmp(selected,
                  "A\xcc\x81\xf0\x9f\x9a\x80"
                  "B"));
    CHECK(!value->changes && !value->finished);
}

/**
 * @brief Checks the public UTF-16 boundary, including zero/emoji and readonly program entry.
 * @param value Borrowing scene of the UI thread before the processor is connected; not NULL.
 * @return Returns nothing; the original limit of 32767 is restored.
 */
static void test_limits(scene *value)
{
    CHECK(tkui_edit_line_get_max_length(value->field) == 32767);
    CHECK(tkui_set_text_utf8(value->field,
                             "A\xf0\x9f\x9a\x80"
                             "B") == TKUI_OK);
    CHECK(tkui_edit_line_set_max_length(value->field, 3) == TKUI_OK);
    check_text(value, "A\xf0\x9f\x9a\x80");
    CHECK(tkui_edit_line_set_max_length(value->field, 2) == TKUI_OK);
    check_text(value, "A");
    CHECK(tkui_set_text_utf8(value->field,
                             "\xf0\x9f\x9a\x80"
                             "Z") == TKUI_OK);
    check_text(value, "\xf0\x9f\x9a\x80");
    CHECK(tkui_edit_line_set_read_only(value->field, 1) == TKUI_OK);
    CHECK(tkui_edit_line_set_max_length(value->field, 1) == TKUI_OK);
    check_text(value, "");
    CHECK(tkui_set_text_utf8(value->field, "AB") == TKUI_OK);
    check_text(value, "A");
    CHECK(tkui_edit_line_set_max_length(value->field, 0) == TKUI_OK);
    CHECK(tkui_set_text_utf8(value->field, "AB") == TKUI_OK);
    check_text(value, "");
    CHECK(tkui_edit_line_set_max_length(value->field, -1) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_edit_line_set_max_length(value->field, 32768) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_edit_line_get_max_length(value->field) == 0);
    CHECK(tkui_edit_line_set_max_length(value->field, 32767) == TKUI_OK);
    CHECK(tkui_edit_line_set_read_only(value->field, 0) == TKUI_OK);
    CHECK(!value->changes && !value->finished);
}

/**
 * @brief Checks explicit replacement/undo/modified commands without keyboard focus.
 * @param value Borrowed live scene of UI thread; not NULL.
 * @return Returns nothing; the binding and counters are reset to their original state.
 */
static void test_commands(scene *value)
{
    const char *original = "A\xd0\x96\xf0\x9f\x9a\x80"
                           "B";
    CHECK(tkui_on_event_utf8(value->field, changed, value, NULL) == TKUI_OK);
    CHECK(tkui_set_text_utf8(value->field, original) == TKUI_OK);
    CHECK(!tkui_edit_line_can_undo(value->field) && !tkui_edit_line_get_modified(value->field));
    CHECK(tkui_edit_line_set_selection(value->field, 1, 3) == TKUI_OK);
    CHECK(tkui_edit_line_replace_selection_utf8(value->field, "X") == TKUI_OK);
    check_text(value, "AXB");
    CHECK(value->changes == 1 && tkui_edit_line_can_undo(value->field));
    CHECK(tkui_edit_line_get_modified(value->field));
    CHECK(tkui_edit_line_undo(value->field) == TKUI_OK);
    check_text(value, original);
    CHECK(value->changes == 2 && tkui_edit_line_can_undo(value->field));
    CHECK(tkui_edit_line_undo(value->field) == TKUI_OK);
    check_text(value, "AXB");
    CHECK(value->changes == 3);
    CHECK(tkui_edit_line_clear_undo(value->field) == TKUI_OK);
    CHECK(!tkui_edit_line_can_undo(value->field) && tkui_edit_line_get_modified(value->field));
    CHECK(tkui_edit_line_set_selection(value->field, 1, 1) == TKUI_OK);
    CHECK(tkui_edit_line_replace_selection_utf8(value->field, "X") == TKUI_OK);
    CHECK(value->changes == 3 && tkui_edit_line_can_undo(value->field));
    CHECK(tkui_edit_line_set_modified(value->field, 0) == TKUI_OK);
    CHECK(!tkui_edit_line_get_modified(value->field));
    CHECK(tkui_edit_line_set_read_only(value->field, 1) == TKUI_OK);
    CHECK(tkui_edit_line_undo(value->field) == TKUI_OK);
    CHECK(tkui_edit_line_replace_selection_utf8(value->field, "Y") == TKUI_OK);
    CHECK(tkui_edit_line_clear_undo(value->field) == TKUI_OK);
    CHECK(tkui_edit_line_can_undo(value->field) && value->changes == 3);
    CHECK(tkui_edit_line_set_read_only(value->field, 0) == TKUI_OK);
    tkui_set_enabled(tkui_window_root(value->window), 0);
    CHECK(tkui_edit_line_replace_selection_utf8(value->field, "Y") == TKUI_OK);
    CHECK(tkui_edit_line_undo(value->field) == TKUI_OK);
    CHECK(tkui_edit_line_set_modified(value->field, 1) == TKUI_OK);
    CHECK(tkui_edit_line_get_modified(value->field) && value->changes == 3);
    tkui_set_enabled(tkui_window_root(value->window), 1);
    CHECK(tkui_edit_line_set_max_length(value->field, 1) == TKUI_OK);
    CHECK(!tkui_edit_line_can_undo(value->field) && !tkui_edit_line_get_modified(value->field));
    CHECK(tkui_edit_line_replace_selection_utf8(value->field, "\xf0\x9f\x9a\x80") == TKUI_OK);
    CHECK(value->changes == 3);
    CHECK(tkui_edit_line_set_max_length(value->field, 32767) == TKUI_OK);
    CHECK(tkui_edit_line_select_all(value->field) == TKUI_OK);
    tkui_test_fail_allocations_after(0);
    CHECK(tkui_edit_line_replace_selection_utf8(value->field, "new") == TKUI_ERROR_MEMORY);
    tkui_test_reset_allocations();
    check_text(value, "A");
    CHECK(value->changes == 3);
    CHECK(tkui_edit_line_replace_selection_utf8(value->field, "\xc0\xaf") == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_on_event_utf8(value->field, NULL, NULL, NULL) == TKUI_OK);
    value->changes = 0;
    {
        scene closing = { 0 };
        closing.app = value->app;
        closing.window = tkui_window_create_utf8(value->app, "Command callback lifetime", 160, 96);
        CHECK(closing.window);
        if (closing.window)
        {
            closing.field = tkui_edit_line_utf8(closing.window, "");
            CHECK(closing.field);
            if (closing.field)
            {
                closing.close_on_change = 1;
                CHECK(tkui_on_event_utf8(closing.field, changed, &closing, NULL) == TKUI_OK);
                CHECK(tkui_edit_line_replace_selection_utf8(closing.field, "A") == TKUI_OK);
                CHECK(closing.closed == 1 && closing.window->state.dead);
                CHECK(!closing.window->native && !closing.window->close_pending);
            }
            tkui_window_destroy(closing.window);
        }
    }
}

/**
 * @brief Reads the user's own clipboard snapshot without changing the user's system buffer.
 * @param context The borrowed scene before the command returns; not NULL.
 * @param text Required tkui_alloc owner output for clipboard_release; NULL on error.
 * @return OK or IO/MEMORY; the counter also takes into account failed reads.
 */
static tkui_status clipboard_read(void *context, char **text)
{
    scene *value = (scene *)context;
    size_t bytes = strlen(value->clipboard) + 1;
    ++value->reads;
    *text = NULL;
    if (value->clipboard_error)
    {
        return TKUI_ERROR_IO;
    }
    *text = (char *)tkui_alloc(bytes);
    if (!*text)
    {
        return TKUI_ERROR_MEMORY;
    }
    memcpy(*text, value->clipboard, bytes);
    return TKUI_OK;
}

/**
 * @brief Copy snapshot to test clipboard and test SDK reentry guard.
 * @param context The borrowed scene before the command returns; not NULL.
 * @param text Borrowed UTF-8 with zero up to 127 bytes; not NULL.
 * @return OK or IO; snapshot belongs to the caller and is not retained after return.
 */
static tkui_status clipboard_write(void *context, const char *text)
{
    scene *value = (scene *)context;
    ++value->writes;
    if (value->clipboard_reentry)
    {
        CHECK(tkui_set_text_utf8(value->field, "forbidden") == TKUI_ERROR_ARGUMENT);
        CHECK(tkui_edit_line_replace_selection_utf8(value->field, "forbidden") ==
              TKUI_ERROR_ARGUMENT);
        tkui_window_destroy(value->window);
        CHECK(!value->window->state.dead && value->window->native);
    }
    if (value->clipboard_error)
    {
        return TKUI_ERROR_IO;
    }
    CHECK(strlen(text) < sizeof(value->clipboard));
    if (strlen(text) >= sizeof(value->clipboard))
    {
        return TKUI_ERROR_FORMAT;
    }
    memcpy(value->clipboard, text, strlen(text) + 1);
    return TKUI_OK;
}

/**
 * @brief Releases a test snapshot and verifies the restoration of the original multiline copy.
 * @param context The borrowed scene before the command returns; not NULL.
 * @param text The passed snapshot clipboard_read; is not NULL, no longer used.
 * @return Returns nothing; the time-lapse of the first line is not left in the snapshot.
 */
static void clipboard_release(void *context, char *text)
{
    scene *value = (scene *)context;
    CHECK(!strcmp(text, value->clipboard));
    tkui_free(text);
}

/**
 * @brief Checks explicit copy/cut/paste, first line, policies, and clipboard/model errors.
 * @param value Borrowed live scene of UI thread; not NULL.
 * @return Returns nothing; system clipboard is not changed, provider/binding is removed.
 */
static void test_clipboard(scene *value)
{
    const char *original = "A\xd0\x96\xf0\x9f\x9a\x80"
                           "B";
    tkui_sdl_edit_clipboard provider = {
        value, clipboard_read, clipboard_write, clipboard_release
    };
    tkui_sdl_edit *editor = tkui_sdl_edit_control_editor(value->field->edit->control);
    int changes, writes, reads, start, length;
    size_t baseline;
    CHECK(tkui_sdl_edit_set_clipboard(editor, &provider) == TKUI_OK);
    CHECK(tkui_on_event_utf8(value->field, changed, value, NULL) == TKUI_OK);
    CHECK(tkui_set_text_utf8(value->field, original) == TKUI_OK);
    CHECK(tkui_edit_line_set_selection(value->field, 1, 3) == TKUI_OK);
    value->clipboard_reentry = 1;
    CHECK(tkui_edit_line_copy(value->field) == TKUI_OK);
    CHECK(value->writes == 1 && !strcmp(value->clipboard, "\xd0\x96\xf0\x9f\x9a\x80"));
    CHECK(!value->changes);
    CHECK(tkui_edit_line_set_read_only(value->field, 1) == TKUI_OK);
    CHECK(tkui_edit_line_copy(value->field) == TKUI_OK);
    writes = value->writes;
    reads = value->reads;
    CHECK(tkui_edit_line_cut(value->field) == TKUI_OK);
    CHECK(tkui_edit_line_paste(value->field) == TKUI_OK);
    CHECK(value->writes == writes && value->reads == reads);
    CHECK(tkui_edit_line_set_read_only(value->field, 0) == TKUI_OK);
    tkui_set_enabled(value->field, 0);
    CHECK(tkui_edit_line_copy(value->field) == TKUI_OK);
    CHECK(value->writes == writes + 1);
    tkui_set_enabled(value->field, 1);
    CHECK(tkui_edit_line_set_password(value->field, 1) == TKUI_OK);
    writes = value->writes;
    CHECK(tkui_edit_line_copy(value->field) == TKUI_OK);
    CHECK(tkui_edit_line_cut(value->field) == TKUI_OK);
    CHECK(value->writes == writes);
    memcpy(value->clipboard, "Z", 2);
    CHECK(tkui_edit_line_paste(value->field) == TKUI_OK);
    check_text(value, "AZB");
    CHECK(value->changes == 1);
    CHECK(tkui_edit_line_undo(value->field) == TKUI_OK);
    check_text(value, original);
    CHECK(tkui_edit_line_set_password(value->field, 0) == TKUI_OK);
    memcpy(value->clipboard, "e\xcc\x81\r\nignored", sizeof("e\xcc\x81\r\nignored"));
    CHECK(tkui_edit_line_paste(value->field) == TKUI_OK);
    check_text(value,
               "Ae\xcc\x81"
               "B");
    CHECK(value->changes == 3);
    CHECK(tkui_edit_line_select_all(value->field) == TKUI_OK);
    value->clipboard[0] = 0;
    CHECK(tkui_edit_line_paste(value->field) == TKUI_OK);
    CHECK(tkui_edit_line_get_selection(value->field, &start, &length) == TKUI_OK);
    CHECK(start == 0 && length == 4 && value->changes == 3);
    value->clipboard_error = 1;
    CHECK(tkui_edit_line_copy(value->field) == TKUI_ERROR_IO);
    CHECK(tkui_edit_line_paste(value->field) == TKUI_ERROR_IO);
    CHECK(value->changes == 3);
    value->clipboard_error = 0;
    baseline = tkui_test_live_allocations();
    tkui_test_fail_allocations_after(1);
    CHECK(tkui_edit_line_cut(value->field) == TKUI_ERROR_MEMORY);
    tkui_test_reset_allocations();
    CHECK(tkui_test_live_allocations() == baseline);
    check_text(value,
               "Ae\xcc\x81"
               "B");
    CHECK(!strcmp(value->clipboard,
                  "Ae\xcc\x81"
                  "B") &&
          value->changes == 3);
    CHECK(tkui_edit_line_cut(value->field) == TKUI_OK);
    check_text(value, "");
    CHECK(value->changes == 4);
    CHECK(tkui_edit_line_undo(value->field) == TKUI_OK);
    check_text(value,
               "Ae\xcc\x81"
               "B");
    changes = value->changes;
    CHECK(tkui_edit_line_set_selection(value->field, 0, 0) == TKUI_OK);
    writes = value->writes;
    CHECK(tkui_edit_line_copy(value->field) == TKUI_OK && value->writes == writes);
    CHECK(value->changes == changes);
    CHECK(tkui_on_event_utf8(value->field, NULL, NULL, NULL) == TKUI_OK);
    CHECK(tkui_sdl_edit_set_clipboard(editor, NULL) == TKUI_OK);
    value->changes = 0;
}

/**
 * @brief Considers the delivery of the check after the text is prepared for the wchar_t handler.
 * @param event A borrowed field event, not NULL, lives until returned.
 * @param context The borrowed counter of VALIDATING calls is not NULL.
 * @return Returns nothing; leaves the decision to the built-in rules.
 */
static void count_wide_validations(tkui_event *event, void *context)
{
    int *calls = (int *)context;
    if (event->type == TKUI_VALIDATING)
    {
        ++*calls;
    }
}

/**
 * @brief Tests field rules, memory failure error saving, and Enter handling.
 * @param value Borrowed live scene of UI thread; not NULL.
 * @return Returns nothing; rules/bindings/errors and counters are removed before the next script.
 */
static void test_validation(scene *value)
{
    tkui_text_validation_rules rules, retained;
    char message[128];
    wchar_t wide[32];
    tkui_test_fail_allocations_after(0);
    CHECK(tkui_validate(value->field) == TKUI_OK);
    tkui_test_reset_allocations();
    tkui_text_validation_rules_init(&rules);
    rules.required = 1;
    rules.minimum_length = 2;
    rules.maximum_length = 3;
    CHECK(tkui_set_text_validation_rules(value->field, &rules) == TKUI_OK);
    CHECK(tkui_set_text_utf8(value->field, "") == TKUI_OK);
    CHECK(tkui_validate(value->field) == TKUI_ERROR_VALIDATION);
    CHECK(tkui_get_text_validation_error(value->field) == TKUI_TEXT_VALIDATION_ERROR_REQUIRED);
    CHECK(tkui_has_validation_error(value->field));
    CHECK(tkui_get_validation_error_utf8(value->field, message, sizeof(message)) > 1);
    CHECK(*message);
    CHECK(tkui_set_text_utf8(value->field, "A") == TKUI_OK);
    CHECK(tkui_validate(value->field) == TKUI_ERROR_VALIDATION);
    CHECK(tkui_get_text_validation_error(value->field) == TKUI_TEXT_VALIDATION_ERROR_TOO_SHORT);
    CHECK(tkui_set_text_utf8(value->field,
                             "\xf0\x9f\x9a\x80"
                             "A") == TKUI_OK);
    CHECK(tkui_validate(value->field) == TKUI_OK && !tkui_has_validation_error(value->field));
    tkui_text_validation_rules_init(&rules);
    rules.kind = TKUI_TEXT_VALIDATION_INTEGER;
    rules.integer_minimum = -5;
    rules.integer_maximum = 5;
    CHECK(tkui_set_text_validation_rules(value->field, &rules) == TKUI_OK);
    CHECK(tkui_set_text_utf8(value->field, "6") == TKUI_OK);
    CHECK(tkui_validate(value->field) == TKUI_ERROR_VALIDATION);
    CHECK(tkui_get_text_validation_error(value->field) == TKUI_TEXT_VALIDATION_ERROR_INTEGER_RANGE);
    CHECK(tkui_set_text_utf8(value->field, " 1") == TKUI_OK);
    CHECK(tkui_validate(value->field) == TKUI_ERROR_VALIDATION);
    CHECK(tkui_get_text_validation_error(value->field) == TKUI_TEXT_VALIDATION_ERROR_INTEGER);
    CHECK(tkui_set_text_utf8(value->field, "-5") == TKUI_OK);
    CHECK(tkui_validate(value->field) == TKUI_OK);
    rules.integer_maximum = -6;
    CHECK(tkui_set_text_validation_rules(value->field, &rules) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_get_text_validation_rules(value->field, &retained) == TKUI_OK);
    CHECK(retained.integer_minimum == -5 && retained.integer_maximum == 5);
    CHECK(tkui_set_validation_error_utf8(value->field, "hint \xd0\x96\xf0\x9f\x9a\x80") == TKUI_OK);
    CHECK(tkui_validate(value->field) == TKUI_ERROR_VALIDATION);
    tkui_test_fail_allocations_after(0);
    CHECK(tkui_set_validation_error_utf8(value->field, "new") == TKUI_ERROR_MEMORY);
    memset(message, 0x5a, sizeof(message));
    CHECK(tkui_get_validation_error_utf8(value->field, message, 1) == 12 && message[0] == 0x5a);
    CHECK(tkui_get_validation_error_utf8(value->field, message, sizeof(message)) == 12);
    CHECK(!strcmp(message, "hint \xd0\x96\xf0\x9f\x9a\x80"));
    CHECK(tkui_get_validation_error(value->field, wide, 32) == (sizeof(wchar_t) == 2 ? 9u : 8u));
    CHECK(!wcscmp(wide, L"hint \u0416\U0001F680"));
    tkui_test_reset_allocations();
    CHECK(tkui_set_validation_error_utf8(value->field, "\xc0\xaf") == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_set_validation_error_utf8(value->field, NULL) == TKUI_OK);
    CHECK(tkui_set_text_validation_rules(value->field, NULL) == TKUI_OK);
    CHECK(tkui_on_event_utf8(value->field, changed, value, NULL) == TKUI_OK);
    value->validate_cancel = 1;
    CHECK(tkui_validate(value->field) == TKUI_ERROR_VALIDATION);
    CHECK(tkui_has_validation_error(value->field));
    value->validate_cancel = 0;
    {
        int wide_calls = 0;
        tkui_text_validation_rules_init(&rules);
        rules.minimum_length = 3;
        CHECK(tkui_set_text_validation_rules(value->field, &rules) == TKUI_OK);
        CHECK(tkui_on_event(value->field, count_wide_validations, &wide_calls, NULL) == TKUI_OK);

        /* The UTF-8 snapshot is ready. The wchar_t buffer failure retains the previous undo and the reason NONE. */
        tkui_test_fail_allocations_after(1);
        CHECK(tkui_validate(value->field) == TKUI_ERROR_MEMORY);
        tkui_test_reset_allocations();
        CHECK(wide_calls == 0);
        CHECK(tkui_get_text_validation_error(value->field) == TKUI_TEXT_VALIDATION_ERROR_NONE);
        CHECK(tkui_has_validation_error(value->field));

        /* When repeating, the processor gets a snapshot, and the reason becomes the length of the string "-5". */
        CHECK(tkui_validate(value->field) == TKUI_ERROR_VALIDATION);
        CHECK(wide_calls == 1);
        CHECK(tkui_get_text_validation_error(value->field) == TKUI_TEXT_VALIDATION_ERROR_TOO_SHORT);
        CHECK(tkui_set_text_validation_rules(value->field, NULL) == TKUI_OK);
        CHECK(tkui_on_event_utf8(value->field, changed, value, NULL) == TKUI_OK);
    }
    CHECK(tkui_validate(value->field) == TKUI_OK && !tkui_has_validation_error(value->field));
    {
        int calls = value->validating;
        tkui_test_fail_allocations_after(0);
        CHECK(tkui_validate(value->field) == TKUI_ERROR_MEMORY);
        tkui_test_reset_allocations();
        CHECK(value->validating == calls && !value->field->state.validation.running);
    }
    tkui_text_validation_rules_init(&rules);
    rules.required = 1;
    CHECK(tkui_set_text_validation_rules(value->field, &rules) == TKUI_OK);
    CHECK(tkui_set_text_utf8(value->field, "") == TKUI_OK);
    value->normalize_validation = 1;
    CHECK(tkui_validate(value->field) == TKUI_ERROR_VALIDATION);
    CHECK(tkui_get_text_validation_error(value->field) == TKUI_TEXT_VALIDATION_ERROR_REQUIRED);
    check_text(value, "fixed");
    value->normalize_validation = 0;
    CHECK(tkui_validate(value->field) == TKUI_OK);
    CHECK(tkui_set_text_validation_rules(value->field, &rules) == TKUI_OK);
    CHECK(tkui_set_text_utf8(value->field, "") == TKUI_OK);
    tkui_focus(value->field);
    queue_key(value, SDLK_RETURN, SDL_KMOD_NONE);
    frame(value);
    CHECK(!value->finished && tkui_has_validation_error(value->field));
    CHECK(value->field->state.edit.pending);
    CHECK(tkui_set_text_utf8(value->field, "ok") == TKUI_OK);
    queue_key(value, SDLK_RETURN, SDL_KMOD_NONE);
    frame(value);
    CHECK(value->finished == 1 && !strcmp(value->last_finished, "ok"));
    CHECK(!tkui_has_validation_error(value->field));
    CHECK(tkui_set_text_validation_rules(value->field, NULL) == TKUI_OK);
    value->normalize_validation = 1;
    CHECK(tkui_set_text_utf8(value->field, "before") == TKUI_OK);
    queue_key(value, SDLK_RETURN, SDL_KMOD_NONE);
    frame(value);
    CHECK(value->finished == 2 && !strcmp(value->last_finished, "fixed"));
    value->normalize_validation = 0;
    CHECK(tkui_on_event_utf8(value->field, NULL, NULL, NULL) == TKUI_OK);
    value->finished = value->validating = 0;
    {
        scene closing = { 0 };
        closing.app = value->app;
        closing.window =
            tkui_window_create_utf8(value->app, "Validation callback lifetime", 160, 96);
        CHECK(closing.window);
        if (closing.window)
        {
            closing.field = tkui_edit_line_utf8(closing.window, "snapshot");
            CHECK(closing.field);
            if (closing.field)
            {
                closing.close_on_validate = 1;
                CHECK(tkui_on_event_utf8(closing.field, changed, &closing, NULL) == TKUI_OK);
                CHECK(tkui_validate(closing.field) == TKUI_ERROR_ARGUMENT);
                CHECK(closing.closed == 1 && !closing.window->native &&
                      !closing.window->close_pending);
            }
            tkui_window_destroy(closing.window);
        }
    }
}

/** @brief Form script not mastered; fields and window are held by common dispatch protocol. */
typedef struct form_scene
{
    tkui_window *window;
    tkui_widget *first, *second, *third, *late;
    tkui_widget *visited[8];
    int calls, reject, mutate, close_root, retire_first, destroyed;
} form_scene;

/**
 * @brief Closes the form window after the first binding is deleted, checking the later ID resolution.
 * @param context Borrowed form_scene on the stack before returning validate_form; not NULL.
 * @return Returns nothing; context is not released, window is closed logically immediately.
 */
static void form_context_destroy(void *context)
{
    form_scene *value = (form_scene *)context;
    ++value->destroyed;
    tkui_window_destroy(value->window);
    CHECK(value->window->state.dead);
}

/**
 * @brief Respects the check order and changes the tree from the first/second form callback.
 * @param event Borrowed event; only VALIDATING is considered.
 * @param context Borrowed form_scene before returning form; not NULL.
 * @return Returns nothing; the first refusal is cancel, the composition of the image is not expanded.
 */
static void form_validating(tkui_event_utf8 *event, void *context)
{
    form_scene *value = (form_scene *)context;
    if (event->type != TKUI_VALIDATING)
    {
        return;
    }
    CHECK(value->calls < 8);
    if (value->calls < 8)
    {
        value->visited[value->calls++] = event->source;
    }
    if (event->source == value->first)
    {
        CHECK(tkui_validate_form(value->window, NULL) == TKUI_ERROR_ARGUMENT);
        CHECK(tkui_validate_form(value->first, NULL) == TKUI_ERROR_ARGUMENT);
        event->cancel = value->reject;
        if (value->mutate && !value->late)
        {
            tkui_set_enabled(value->second, 0);
            value->late = tkui_edit_line_utf8(value->window, "late");
            CHECK(value->late);
            if (value->late)
            {
                CHECK(tkui_on_event_utf8(value->late, form_validating, value, NULL) == TKUI_OK);
            }
        }
        if (value->close_root)
        {
            tkui_window_destroy(value->window);
            CHECK(value->window->state.dead && value->window->native);
            CHECK(value->first->edit->control);
        }
    }
    else if (event->source == value->second && value->retire_first)
    {
        CHECK(tkui_on_event_utf8(value->first, NULL, NULL, NULL) == TKUI_OK);
        CHECK(!value->destroyed);
    }
}

/**
 * @brief Checks public form snapshot, inherited flags, OOM and destruction from callbacks/destructor.
 * @param value Borrowed UI thread scene with live main window; not NULL.
 * @return Returns nothing; additional fields are hidden, bindings are removed.
 */
static void test_form(scene *value)
{
    form_scene form = { 0 };
    tkui_widget *invalid = value->field;
    tkui_widget *root = tkui_window_root(value->window);
    int closing;
    form.window = value->window;
    form.first = value->field;
    form.second = value->other;
    form.third = tkui_edit_line_utf8(value->window, "third");
    CHECK(form.third);
    if (!form.third)
    {
        return;
    }
    tkui_set_visible(form.second, 1);
    CHECK(tkui_on_event_utf8(form.first, form_validating, &form, NULL) == TKUI_OK);
    CHECK(tkui_on_event_utf8(form.second, form_validating, &form, NULL) == TKUI_OK);
    CHECK(tkui_on_event_utf8(form.third, form_validating, &form, NULL) == TKUI_OK);
    CHECK(tkui_set_validation_error_utf8(form.third, "manual") == TKUI_OK);
    form.reject = 1;
    CHECK(tkui_validate_form(form.first, &invalid) == TKUI_ERROR_VALIDATION);
    CHECK(invalid == form.first && form.calls == 1);
    form.calls = 0;
    CHECK(tkui_validate_form(form.window, &invalid) == TKUI_ERROR_VALIDATION);
    CHECK(invalid == form.first && form.calls == 3);
    CHECK(form.visited[0] == form.first && form.visited[1] == form.second &&
          form.visited[2] == form.third);
    CHECK(tkui_has_focus(value->field));
    form.reject = 0;
    CHECK(tkui_set_validation_error_utf8(form.third, NULL) == TKUI_OK);
    form.calls = 0;
    form.mutate = 1;
    CHECK(tkui_validate_form(form.window, &invalid) == TKUI_OK);
    CHECK(!invalid && form.calls == 2 && form.late);
    CHECK(form.visited[0] == form.first && form.visited[1] == form.third);
    form.mutate = 0;
    form.calls = 0;
    CHECK(tkui_validate_form(form.window, &invalid) == TKUI_OK);
    CHECK(!invalid && form.calls == 3 && form.visited[2] == form.late);
    tkui_set_enabled(root, 0);
    form.calls = 0;
    tkui_test_fail_allocations_after(0);
    CHECK(tkui_validate_form(form.window, &invalid) == TKUI_OK && !invalid && !form.calls);
    tkui_test_reset_allocations();
    tkui_set_enabled(root, 1);
    tkui_test_fail_allocations_after(0);
    CHECK(tkui_validate_form(form.window, &invalid) == TKUI_ERROR_MEMORY);
    tkui_test_reset_allocations();
    CHECK(!invalid && !form.calls && !form.window->state.validation.form_running);
    tkui_test_fail_allocations_after(1);
    CHECK(tkui_validate_form(form.window, &invalid) == TKUI_ERROR_MEMORY);
    tkui_test_reset_allocations();
    CHECK(!invalid && !form.calls && !form.first->state.validation.running);
    CHECK(tkui_on_event_utf8(form.first, NULL, NULL, NULL) == TKUI_OK);
    CHECK(tkui_on_event_utf8(form.second, NULL, NULL, NULL) == TKUI_OK);
    CHECK(tkui_on_event_utf8(form.third, NULL, NULL, NULL) == TKUI_OK);
    if (form.late)
    {
        CHECK(tkui_on_event_utf8(form.late, NULL, NULL, NULL) == TKUI_OK);
        tkui_set_visible(form.late, 0);
    }
    tkui_set_visible(form.third, 0);
    tkui_set_visible(form.second, 0);
    tkui_set_enabled(form.second, 1);
    for (closing = 0; closing < 2; ++closing)
    {
        form_scene owned = { 0 };
        owned.window = tkui_window_create_utf8(value->app, "Form callback lifetime", 160, 96);
        CHECK(owned.window);
        if (!owned.window)
        {
            continue;
        }
        owned.first = tkui_edit_line_utf8(owned.window, "first");
        owned.second = tkui_edit_line_utf8(owned.window, "second");
        CHECK(owned.first && owned.second);
        if (owned.first && owned.second)
        {
            owned.close_root = !closing;
            owned.retire_first = closing;
            owned.reject = closing;
            CHECK(tkui_on_event_utf8(owned.first,
                                     form_validating,
                                     &owned,
                                     closing ? form_context_destroy : NULL) == TKUI_OK);
            CHECK(tkui_on_event_utf8(owned.second, form_validating, &owned, NULL) == TKUI_OK);
            tkui_window_show(owned.window);
            CHECK(tkui_validate_form(owned.window, &invalid) ==
                  (closing ? TKUI_ERROR_VALIDATION : TKUI_ERROR_ARGUMENT));
            CHECK(!invalid && owned.window->state.dead && !owned.window->native);
            CHECK(owned.calls == (closing ? 2 : 1) && owned.destroyed == closing);
        }
        tkui_window_destroy(owned.window);
    }
    /* Temporary displayed windows leave focus events; deliver them until new input. */
    frame(value);
}

/**
 * @brief Checks the failure order of all public field types on the active form tab.
 * @param app Live application of the UI thread; not NULL, ownership remains with the calling code.
 * @return Returns nothing; takes into account failures and releases the test window.
 */
static void test_form_field_kinds(tkui_app *app)
{
    static const tkui_widget_kind kinds[] = { TKUI_CHECKBOX,
                                              TKUI_EDIT_LINE,
                                              TKUI_NUMBER_BOX,
                                              TKUI_COMBO_BOX,
                                              TKUI_RADIO_BUTTON,
                                              TKUI_TOGGLE_BUTTON,
                                              TKUI_TOGGLE_SPLIT_BUTTON,
                                              TKUI_TOGGLE_SWITCH,
                                              TKUI_SLIDER,
                                              TKUI_RATING_CONTROL,
                                              TKUI_CALENDAR,
                                              TKUI_CALENDAR_DATE_PICKER,
                                              TKUI_DATE_PICKER,
                                              TKUI_TIME_PICKER,
                                              TKUI_LIST_BOX,
                                              TKUI_LIST_VIEW,
                                              TKUI_TREE_VIEW };
    tkui_widget *fields[sizeof(kinds) / sizeof(kinds[0])];
    tkui_window *window = tkui_window_create_utf8(app, "Form fields", 320, 240);
    tkui_widget *tabs;
    tkui_widget *first_page;
    tkui_widget *second_page;
    tkui_widget *button;
    tkui_widget *other_field;
    tkui_widget *invalid = NULL;
    size_t index;
    CHECK(window);
    if (!window)
    {
        return;
    }
    tabs = tkui_tab_view(window);
    first_page = tkui_tab_view_add_item_utf8(tabs, "Fields");
    second_page = tkui_tab_view_add_item_utf8(tabs, "Other");
    button = tkui_button_utf8(first_page, "Submit");
    other_field = tkui_checkbox_utf8(second_page, "Other flag");
    CHECK(tabs && first_page && second_page && button && other_field);
    CHECK(tkui_set_validation_error_utf8(button, "Not a field") == TKUI_OK);
    CHECK(tkui_set_validation_error_utf8(other_field, "Inactive page") == TKUI_OK);

    /* Errors are assigned in advance to detect the omission or rearrangement of any two fields. */
    for (index = 0; index < sizeof(kinds) / sizeof(kinds[0]); ++index)
    {
        fields[index] = tkui_create_utf8(first_page, kinds[index], "");
        CHECK(fields[index]);
        CHECK(tkui_set_validation_error_utf8(fields[index], "Rejected") == TKUI_OK);
    }
    tkui_window_show(window);
    for (index = 0; index < sizeof(kinds) / sizeof(kinds[0]); ++index)
    {
        CHECK(tkui_validate_form(window, &invalid) == TKUI_ERROR_VALIDATION);
        CHECK(invalid == fields[index]);
        CHECK(tkui_set_validation_error_utf8(fields[index], NULL) == TKUI_OK);
    }

    /* Normal button and field errors on a hidden tab do not reject the active page. */
    CHECK(tkui_validate_form(window, &invalid) == TKUI_OK);
    CHECK(invalid == NULL);
    CHECK(tkui_tab_view_set_current_index(tabs, 1) == TKUI_OK);
    CHECK(tkui_validate_form(window, &invalid) == TKUI_ERROR_VALIDATION);
    CHECK(invalid == other_field);
    tkui_window_destroy(window);
}

/**
 * @brief Checks immediate Edit events/focus on deferred layout and text resources.
 * @param value Borrowed visible scene of UI thread; not NULL.
 * @return Returns nothing; returns style/layout and removes binding/focus before the next test.
 */
static void test_edit_update_batch(scene *value)
{
    tkui_layout saved_layout = tkui_get_layout(value->field), layout = saved_layout;
    tkui_style saved_style = tkui_get_style(value->field), style = saved_style;
    tkui_core_rect before = value->field->state.layout_bounds;
    frame(value);
    CHECK(tkui_on_event_utf8(value->field, changed, value, NULL) == TKUI_OK);
    CHECK(tkui_set_text_utf8(value->field, "AB") == TKUI_OK);
    tkui_focus(value->field);
    CHECK(tkui_has_focus(value->field));
    CHECK(tkui_window_begin_update(value->window) == TKUI_OK);
    CHECK(tkui_window_begin_update(value->window) == TKUI_OK);
    layout.min_height = 45;
    CHECK(tkui_set_layout(value->field, &layout) == TKUI_OK);
    style.override_mask |= TKUI_STYLE_PADDING;
    style.padding = 3;
    CHECK(tkui_set_style(value->field, &style) == TKUI_OK);
    CHECK(tkui_edit_line_select_all(value->field) == TKUI_OK);
    CHECK(tkui_edit_line_replace_selection_utf8(value->field, "CD") == TKUI_OK);
    CHECK(value->changes == 1);
    check_text(value, "CD");
    CHECK(value->field->state.layout_bounds.right == before.right &&
          value->field->state.layout_bounds.bottom == before.bottom);
    tkui_set_enabled(value->field, 0);
    CHECK(!tkui_has_focus(value->field));
    CHECK(!SDL_TextInputActive(value->native));
    tkui_set_enabled(value->field, 1);
    tkui_focus(value->field);
    CHECK(tkui_has_focus(value->field));
    CHECK(tkui_window_end_update(value->window) == TKUI_OK);
    CHECK(value->window->state.layout_pending);
    CHECK(tkui_window_end_update(value->window) == TKUI_OK);
    CHECK(!value->window->state.layout_pending);
    CHECK(tkui_on_event_utf8(value->field, NULL, NULL, NULL) == TKUI_OK);
    tkui_set_enabled(value->field, 0);
    tkui_set_enabled(value->field, 1);
    CHECK(tkui_set_style(value->field, &saved_style) == TKUI_OK);
    CHECK(tkui_set_layout(value->field, &saved_layout) == TKUI_OK);
    value->changes = 0;
    value->finished = 0;
    frame(value);
}

/**
 * @brief Checks input/IME, same-value CHANGE, readonly/password and both ABI events through the queue.
 * @param value Borrowed visible scene; not NULL.
 * @return Returns nothing; the field remains with the UTF-8 handler and input enabled.
 */
static void test_input(scene *value)
{
    SDL_Event composition = { 0 };
    char hint[32];
    CHECK(tkui_on_event_utf8(value->field, changed, value, NULL) == TKUI_OK);
    CHECK(tkui_set_text_utf8(value->field, "A") == TKUI_OK && !value->changes);
    tkui_focus(value->field);
    queue_key(value, SDLK_END, SDL_KMOD_CTRL);
    queue_text(value, "A");
    frame(value);
    CHECK(tkui_has_focus(value->field) && SDL_TextInputActive(value->native));
    CHECK(value->changes == 1 && !value->finished);
    check_text(value, "AA");
    queue_key(value, SDLK_A, SDL_KMOD_CTRL);
    queue_text(value, "AA");
    frame(value);
    CHECK(value->changes == 1);
    composition.type = SDL_EVENT_TEXT_EDITING;
    composition.edit.windowID = SDL_GetWindowID(value->native);
    composition.edit.text = "e\xcc\x81";
    composition.edit.start = 2;
    composition.edit.length = 0;
    CHECK(SDL_PushEvent(&composition));
    frame(value);
    check_text(value, "AA");
    CHECK(value->changes == 1);
    queue_text(value, "\xd0\x96");
    queue_key(value, SDLK_RETURN, SDL_KMOD_NONE);
    frame(value);
    CHECK(value->changes == 2 && value->finished == 1 && value->reason == TKUI_EDIT_FINISH_ENTER);
    CHECK(!strcmp(value->last_finished, "AA\xd0\x96"));
    CHECK(tkui_edit_line_set_read_only(value->field, 1) == TKUI_OK);
    CHECK(tkui_edit_line_get_read_only(value->field) && !SDL_TextInputActive(value->native));
    queue_text(value, "B");
    frame(value);
    check_text(value, "AA\xd0\x96");
    CHECK(value->changes == 2);
    CHECK(tkui_set_text_utf8(value->field, "readonly") == TKUI_OK && value->changes == 2);
    CHECK(tkui_edit_line_set_password(value->field, 1) == TKUI_OK);
    CHECK(tkui_edit_line_get_password(value->field));
    check_text(value, "readonly");
    CHECK(tkui_edit_line_set_placeholder_utf8(value->field, "hint \xd0\x96") == TKUI_OK);
    CHECK(tkui_edit_line_get_placeholder_utf8(value->field, hint, sizeof(hint)) == 8);
    CHECK(!strcmp(hint, "hint \xd0\x96"));
    CHECK(tkui_edit_line_set_password(value->field, 0) == TKUI_OK);
    CHECK(tkui_edit_line_set_read_only(value->field, 0) == TKUI_OK);
    CHECK(tkui_on_event(value->field, classic_changed, value, NULL) == TKUI_OK);
    CHECK(tkui_set_text_utf8(value->field, "\xd0\x96") == TKUI_OK);
    queue_key(value, SDLK_END, SDL_KMOD_CTRL);
    queue_text(value, "\xf0\x9f\x9a\x80");
    queue_key(value, SDLK_RETURN, SDL_KMOD_NONE);
    frame(value);
    CHECK(value->classic_changes == 1 && value->classic_finished == 1);
    check_text(value, "changed");
    CHECK(tkui_on_event_utf8(value->field, changed, value, NULL) == TKUI_OK);
    value->restyle = 1;
    queue_key(value, SDLK_RETURN, SDL_KMOD_NONE);
    frame(value);
    CHECK(value->finished == 2 && !strcmp(value->last_finished, "changed"));
    value->restyle = 0;
    tkui_set_visible(value->other, 1);
    queue_text(value, "A");
    queue_key(value, SDLK_TAB, SDL_KMOD_NONE);
    frame(value);
    CHECK(value->finished == 3 && value->reason == TKUI_EDIT_FINISH_FOCUS_LOST);
    CHECK(tkui_has_focus(value->other) && SDL_TextInputActive(value->native));
    queue_key(value, SDLK_TAB, SDL_KMOD_SHIFT);
    frame(value);
    CHECK(tkui_has_focus(value->field) && value->finished == 3);
    tkui_set_visible(value->other, 0);
    tkui_set_enabled(value->field, 0);
    CHECK(!tkui_has_focus(value->field) && !SDL_TextInputActive(value->native));
    tkui_set_enabled(value->field, 1);
    tkui_focus(value->field);
    {
        int changes = value->changes;
        CHECK(tkui_edit_line_set_max_length(value->field, 3) == TKUI_OK);
        CHECK(tkui_set_text_utf8(value->field, "A") == TKUI_OK);
        queue_text(value,
                   "\xf0\x9f\x9a\x80"
                   "X");
        frame(value);
        check_text(value, "A\xf0\x9f\x9a\x80");
        CHECK(value->changes == changes + 1);
        CHECK(tkui_edit_line_set_max_length(value->field, 0) == TKUI_OK);
        queue_text(value, "A");
        frame(value);
        check_text(value, "");
        CHECK(value->changes == changes + 1);
        CHECK(tkui_edit_line_set_max_length(value->field, 32767) == TKUI_OK);
    }
}

/**
 * @brief Checks the closure from FINISHED with the live controller before returning and final cleaning.
 * @param value Borrowed visible scene from field; not NULL.
 * @return Returns nothing; child handles after run become invalid.
 */
static void test_close(scene *value)
{
    value->close_on_finish = 1;
    queue_key(value, SDLK_RETURN, SDL_KMOD_NONE);
    CHECK(tkui_app_run(value->app) == 0 && value->closed == 1);
    CHECK(value->window->state.dead && !value->window->close_pending);
    CHECK(!value->window->native && !value->window->canvas && !value->window->state.first_child);
    value->field = value->other = NULL;
    value->native = NULL;
}

/**
 * @brief Checks public EditLine and form bypass, input and rendering in SDL framebuffer.
 * @param argc The number of process arguments; values greater than 1 include color sample.
 * @param argv Borrowed CRT array; optional --color, not changed.
 * @return 0 on success, otherwise 1; all TUI resources are returned to the original baseline.
 */
int main(int argc, char **argv)
{
    scene value = { 0 };
    const char *text = argc > 1 ? "\xf0\x9f\x9a\x80" : "A\xcc\x81gjp\xd0\x96";
    tkui_layout layout;
    SDL_Window **windows;
    int count;
    size_t baseline = tkui_test_live_allocations();
    (void)argv;
    value.app = tkui_app_create();
    CHECK(value.app);
    if (!value.app)
    {
        return 1;
    }
    value.window = tkui_window_create_utf8(value.app, "Public SDL EditLine", 360, 160);
    CHECK(value.window);
    if (!value.window)
    {
        tkui_app_destroy(value.app);
        return 1;
    }
    layout = tkui_get_layout(tkui_window_root(value.window));
    layout.padding = 12;
    CHECK(tkui_set_layout(tkui_window_root(value.window), &layout) == TKUI_OK);
    value.field = tkui_edit_line_utf8(value.window, text);
    value.other = tkui_edit_line_utf8(value.window, "other");
    CHECK(value.field && value.other && tkui_get_kind(value.field) == TKUI_EDIT_LINE);
    tkui_set_visible(value.other, 0);
    windows = SDL_GetWindows(&count);
    value.native = windows && count == 1 ? windows[0] : NULL;
    SDL_free(windows);
    CHECK(value.native);
    if (value.field && value.other && value.native)
    {
        tkui_window_show(value.window);
        frame(&value);
        check_text(&value, text);
        test_transactions(&value, text);
        test_render(&value, text);
        test_scale(&value, text);
        test_high_contrast(&value, text);
        test_selection(&value);
        test_limits(&value);
        test_commands(&value);
        test_clipboard(&value);
        test_validation(&value);
        test_form(&value);
        test_edit_update_batch(&value);
        test_mouse_selection(&value);
        test_input(&value);
        test_close(&value);
        test_form_field_kinds(value.app);
    }
    tkui_app_destroy(value.app);
    CHECK(tkui_test_live_allocations() == baseline);
    return failures ? 1 : 0;
}
