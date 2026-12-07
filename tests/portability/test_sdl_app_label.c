/** @file test_sdl_app_label.c @brief Public Label: actual frame, compact text and resources. */
#define SDL_MAIN_HANDLED
#include "../../src/platform/tkui_sdl_app_internal.h"
#include "../../src/platform/tkui_sdl_app_text_internal.h"
#include "../../src/platform/tkui_sdl_label.h"
#include <tactik/core/tkui_theme.h>
#include <tactik/tkui_utf8.h>
#include "../tkui_test_hooks.h"
#include <SDL3/SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/** @brief The number of violations stored by NDEBUG. */
static int failures;

/** @brief Borrowing resources from a single scene; clip_parent limits overflow checking. */
typedef struct scene
{
    tkui_app *app;
    tkui_window *window;
    tkui_widget *label;
    tkui_widget *clip_parent;
    const char *text;
    SDL_Window *native;
    tkui_core_rect painted; /**< The actual refresh area after text changes. */
    int copies;
    int closed;
} scene;

/**
 * @brief Considers the violation and outputs the expression with the SDK error.
 * @param valid Nonzero on success.
 * @param expression Borrowed ASCII expression; not NULL.
 * @param line Source line number.
 * @return Returns nothing; increases failures on failure.
 */
static void check(int valid, const char *expression, int line)
{
    if (!valid)
    {
        ++failures;
        fprintf(stderr, "%d: %s; SDL: %s\n", line, expression, SDL_GetError());
    }
}

/** @brief Checks the expression once independently of NDEBUG. */
#define CHECK(expression) check((expression) != 0, #expression, __LINE__)

/**
 * @brief Performs the actual prepare/render and exits run through the queue without closing the window.
 * @param value Borrowed live scene of UI thread; not NULL.
 * @return Returns nothing; run must save the window and return 0.
 */
static void frame(scene *value)
{
    SDL_Event quit = { 0 };
    quit.type = SDL_EVENT_QUIT;
    CHECK(SDL_PushEvent(&quit));
    CHECK(tkui_app_run(value->app) == 0 && !value->window->state.dead);
}

/**
 * @brief Reads an independent ARGB8888 snapshot of the actual SDL surface.
 * @param value Borrowed scene after render; not NULL.
 * @return Owning pixels for free or NULL on error.
 */
static uint32_t *read_frame(const scene *value)
{
    SDL_Surface *surface = SDL_GetWindowSurface(value->native);
    int width = value->window->size.pixel_width;
    int height = value->window->size.pixel_height;
    uint32_t *pixels;
    int converted;
    CHECK(surface && surface->w == width && surface->h == height);
    if (!surface || surface->w != width || surface->h != height)
    {
        return NULL;
    }
    pixels = (uint32_t *)malloc((size_t)width * (size_t)height * sizeof(*pixels));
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
    converted = SDL_ConvertPixels(width,
                                  height,
                                  surface->format,
                                  surface->pixels,
                                  surface->pitch,
                                  SDL_PIXELFORMAT_ARGB8888,
                                  pixels,
                                  width * 4);
    SDL_UnlockSurface(surface);
    CHECK(converted);
    if (!converted)
    {
        free(pixels);
        return NULL;
    }
    return pixels;
}

/**
 * @brief Compares the entire frame, only extracting the first difference.
 * @param value Borrowed scene with actual physical dimensions; not NULL.
 * @param expected Borrowed full ARGB8888 reference; not NULL.
 * @return Returns nothing; an independent surface image is released.
 */
static void compare_frame(const scene *value, const uint32_t *expected)
{
    uint32_t *actual = read_frame(value);
    size_t count =
        (size_t)value->window->size.pixel_width * (size_t)value->window->size.pixel_height;
    size_t index;
    if (!actual)
    {
        return;
    }
    for (index = 0; index < count; ++index)
    {
        if (actual[index] != expected[index])
        {
            ++failures;
            fprintf(stderr, "pixel %zu: %08x != %08x\n", index, actual[index], expected[index]);
            break;
        }
    }
    free(actual);
}

/**
 * @brief Match the compact Label with a full text block of sufficient height and repeats the dirty fragment.
 * @param value Borrowed live scene; not NULL, text is single-line and fits width.
 * @param disabled Expected branch entry ban: 0/1.
 * @param direct A non-zero value uses a direct canvas render for synthetic HC.
 * @param partial A non-zero value repeats the fragment that crosses the middle of the glyph.
 * @return Returns nothing; temporary font/block/pixels are released.
 */
static void check_frame(scene *value, int disabled, int direct, int partial)
{
    tkui_text_font *font = NULL;
    tkui_text_block *block = NULL;
    tkui_text_block_metrics metrics;
    tkui_theme theme = value->app->state.effective_theme;
    tkui_style style = tkui_get_style(value->label);
    tkui_layout layout = tkui_get_layout(value->label);
    tkui_core_rect bounds;
    tkui_raster_surface surface;
    uint32_t *expected = NULL;
    const char *path = SDL_GetEnvironmentVariable(SDL_GetEnvironment(), "TACTIK_SDL_FONT");
    int padding, horizontal, width, height;
    tkui_color text, background, border;
    CHECK(tkui_get_enabled(value->label) == !disabled);
    CHECK(tkui_sdl_app_font_open(NULL,
                                 &theme,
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
    CHECK(tkui_text_block_create(font, value->text, TKUI_TEXT_AUTO, 0, &block) == TKUI_TEXT_OK);
    if (!block)
    {
        tkui_text_font_destroy(font);
        return;
    }
    CHECK(tkui_text_block_measure(block, &metrics) == TKUI_TEXT_OK);
    /* The height is enough for the full font, but intentionally does not fit the declared padding. */
    {
        double height_dip = (double)metrics.height / value->window->size.display_scale;
        layout.height = (int)height_dip;
        if ((double)layout.height < height_dip)
        {
            ++layout.height;
        }
    }
    CHECK(tkui_set_layout(value->label, &layout) == TKUI_OK);
    if (!direct)
    {
        frame(value);
    }
    else
    {
        CHECK(tkui_sdl_canvas_render(
                  value->window->canvas, theme.background, tkui_sdl_app_text_draw, value->window) ==
              TKUI_SDL_OK);
    }
    bounds = value->label->state.layout_bounds;
    width = value->window->size.pixel_width;
    height = value->window->size.pixel_height;
    expected = (uint32_t *)malloc((size_t)width * (size_t)height * sizeof(*expected));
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
    CHECK(tkui_raster_fill(&surface, theme.background));
    surface.clip = value->clip_parent ? value->clip_parent->state.layout_bounds : bounds;
    background = !value->app->state.high_contrast && (style.override_mask & TKUI_STYLE_BACKGROUND)
                     ? style.background
                     : theme.background;
    border = style.override_mask & TKUI_STYLE_BORDER
                 ? value->app->state.high_contrast ? theme.border : style.border
                 : background;
    if (style.override_mask & (TKUI_STYLE_BACKGROUND | TKUI_STYLE_BORDER))
    {
        int radius = tkui_sdl_app_px(
            value->window, style.override_mask & TKUI_STYLE_RADIUS ? style.radius : theme.radius);
        CHECK(tkui_raster_box(&surface, &bounds, background, border, radius));
    }
    padding = tkui_sdl_app_px(
        value->window, style.override_mask & TKUI_STYLE_PADDING ? style.padding : layout.padding);
    horizontal =
        padding < (bounds.right - bounds.left) / 2 ? padding : (bounds.right - bounds.left) / 2;
    CHECK(tkui_text_block_set_alignment(block,
                                        bounds.right - bounds.left - 2 * horizontal,
                                        (tkui_text_alignment)tkui_get_text_align(value->label)) ==
          TKUI_TEXT_OK);
    text = disabled ? theme.muted
           : !value->app->state.high_contrast && (style.override_mask & TKUI_STYLE_TEXT)
               ? style.text
               : theme.text;
    CHECK(tkui_text_block_draw(block,
                               &surface,
                               bounds.left + horizontal,
                               bounds.top + (bounds.bottom - bounds.top - metrics.height) / 2,
                               text) == TKUI_TEXT_OK);
    compare_frame(value, expected);
    if (partial)
    {
        tkui_core_rect dirty = bounds;
        dirty.left += 2;
        dirty.top += (bounds.bottom - bounds.top) / 2;
        dirty.right = bounds.left + (bounds.right - bounds.left) / 2;
        CHECK(tkui_sdl_canvas_invalidate(value->window->canvas, &dirty) == TKUI_SDL_OK);
        CHECK(tkui_sdl_canvas_render(
                  value->window->canvas, theme.background, tkui_sdl_app_text_draw, value->window) ==
              TKUI_SDL_OK);
        compare_frame(value, expected);
    }
cleanup:
    free(expected);
    tkui_text_block_destroy(block);
    tkui_text_font_destroy(font);
}

/**
 * @brief Checks presets, decorations, 12/21/37 DIP, alignment and disabled parent.
 * @param value A borrowed scene with one visible Label; not NULL.
 * @return Returns nothing; each frame is compared to an independent full text image.
 */
static void test_matrix(scene *value)
{
    const int sizes[] = { 12, 21, 37 };
    tkui_widget *root = tkui_window_root(value->window);
    tkui_style style = { 0 };
    int preset, mode, size, decoration, alignment, disabled;
    style.override_mask = TKUI_STYLE_FONT_SIZE | TKUI_STYLE_PADDING | TKUI_STYLE_FONT_UNDERLINE |
                          TKUI_STYLE_FONT_STRIKEOUT;
    style.padding = 8;
    for (preset = TKUI_THEME_GOLD; preset < TKUI_THEME_PRESET_COUNT; ++preset)
    {
        for (mode = TKUI_THEME_MODE_LIGHT; mode <= TKUI_THEME_MODE_DARK; ++mode)
        {
            CHECK(tkui_app_set_preset(
                      value->app, (tkui_theme_preset)preset, (tkui_theme_mode)mode) == TKUI_OK);
            for (size = 0; size < 3; ++size)
            {
                style.font_size = sizes[size];
                for (decoration = 0; decoration < 4; ++decoration)
                {
                    style.font_underline = (decoration & 1) != 0;
                    style.font_strikeout = (decoration & 2) != 0;
                    CHECK(tkui_set_style(value->label, &style) == TKUI_OK);
                    for (alignment = TKUI_TEXT_LEFT; alignment <= TKUI_TEXT_RIGHT; ++alignment)
                    {
                        CHECK(tkui_set_text_align(value->label, (tkui_text_align)alignment) ==
                              TKUI_OK);
                        for (disabled = 0; disabled < 2; ++disabled)
                        {
                            tkui_set_enabled(root, !disabled);
                            check_frame(value,
                                        disabled,
                                        0,
                                        !disabled && alignment == TKUI_TEXT_CENTER && size == 1);
                        }
                    }
                }
            }
        }
    }
    tkui_set_enabled(root, 1);
    style.override_mask |=
        TKUI_STYLE_BACKGROUND | TKUI_STYLE_BORDER | TKUI_STYLE_TEXT | TKUI_STYLE_RADIUS;
    style.background = 0x223344;
    style.border = 0x778899;
    style.text = 0xffffff;
    style.radius = 6;
    CHECK(tkui_set_style(value->label, &style) == TKUI_OK);
    check_frame(value, 0, 0, 1);
}

/**
 * @brief Remembers the affected area of the frame and draws the window by default composer.
 * @param surface Borrowing surface with clip update in pixels, not NULL.
 * @param context A borrowed scene with a verified caption, not NULL.
 * @return SDL_OK or drawing error. The area is written before drawing.
 */
static tkui_sdl_status draw_changed_label(tkui_raster_surface *surface, void *context)
{
    scene *value = (scene *)context;
    value->painted = surface->clip;
    return tkui_sdl_app_text_draw(surface, value->window);
}

/**
 * @brief Checks the local text shift, pixels and rebound of each own OOM stage.
 * @param value Borrowed scene with visible Label; not NULL.
 * @return Returns nothing; the original caption and drawing model are restored.
 */
static void test_text_setter(scene *value)
{
    const char *original = value->text;
    const char *replacement = "A\xcc\x81g\n\xd0\x96jp";
    tkui_label_model *previous;
    tkui_layout original_layout = tkui_get_layout(value->label);
    tkui_layout fixed_height = original_layout;
    tkui_color background = value->app->state.effective_theme.background;
    uint32_t *partial;
    size_t baseline;
    char buffer[80];
    int attempt, completed = 0;
    /* At a fixed height, FILL in a regular column preserves both measures. */
    fixed_height.width = TKUI_FILL;
    CHECK(tkui_set_layout(value->label, &fixed_height) == TKUI_OK);
    frame(value);
    /* Font keeps cache of new glyphs even after the text is rebounded; re-heat it to OOM series. */
    CHECK(tkui_set_text_utf8(value->label, replacement) == TKUI_OK);
    CHECK(tkui_sdl_canvas_render(value->window->canvas, background, draw_changed_label, value) ==
          TKUI_SDL_OK);
    CHECK(!memcmp(&value->painted, &value->label->state.layout_bounds, sizeof(value->painted)));
    partial = read_frame(value);
    if (partial)
    {
        /* The standard is fully measured and drawn with the new text. */
        tkui_window_update_layout(value->window);
        CHECK(tkui_sdl_canvas_render(
                  value->window->canvas, background, tkui_sdl_app_text_draw, value->window) ==
              TKUI_SDL_OK);
        compare_frame(value, partial);
        free(partial);
    }
    CHECK(tkui_set_text_utf8(value->label, original) == TKUI_OK);
    CHECK(tkui_set_layout(value->label, &original_layout) == TKUI_OK);
    previous = value->label->label->model;
    baseline = tkui_test_live_allocations();
    tkui_test_fail_allocations_after(0);
    CHECK(tkui_set_text_utf8(value->label, original) == TKUI_OK);
    tkui_test_reset_allocations();
    CHECK(value->label->label->model == previous);
    CHECK(tkui_set_text_utf8(value->label, NULL) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_set_text_utf8(value->label, "\xc0\xaf") == TKUI_ERROR_ARGUMENT);
    for (attempt = 0; attempt < 128; ++attempt)
    {
        tkui_status status;
        tkui_test_fail_allocations_after(attempt);
        status = tkui_set_text_utf8(value->label, replacement);
        tkui_test_reset_allocations();
        if (status == TKUI_OK)
        {
            completed = 1;
            break;
        }
        CHECK(status == TKUI_ERROR_MEMORY);
        CHECK(value->label->label->model == previous);
        CHECK(tkui_get_text_utf8(value->label, buffer, sizeof(buffer)) == strlen(original) + 1);
        CHECK(!strcmp(buffer, original));
        CHECK(tkui_test_live_allocations() == baseline && !value->app->busy);
        check_frame(value, 0, 0, 1);
    }
    CHECK(completed);
    value->text = replacement;
    check_frame(value, 0, 0, 1);
    CHECK(tkui_set_text_utf8(value->label, "") == TKUI_OK);
    value->text = "";
    frame(value);
    CHECK(tkui_get_text_utf8(value->label, buffer, sizeof(buffer)) == 1 && !buffer[0]);
    CHECK(tkui_set_text_utf8(value->label, original) == TKUI_OK);
    value->text = original;
    check_frame(value, 0, 0, 1);
}

/**
 * @brief Places the synthetic key after getting the window focus in the actual SDL queue.
 * @param value Borrowed scene with live SDK window; not NULL.
 * @param key SDL key code; no text input is created.
 * @param modifiers SDL_KMOD_CTRL/SHIFT or zero.
 * @return Returns nothing; delivery is made by the next public app_run.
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
 * @brief Puts the full click in the queue with the conversion of physical coordinates to SDL units of the window.
 * @param value Borrowed visible scene; not NULL.
 * @param x The horizontal physical coordinate of the canvas.
 * @param y The vertical physical coordinate of the canvas.
 * @return Returns nothing; the router should take the capture off after releasing.
 */
static void queue_click(scene *value, int x, int y)
{
    SDL_Event event = { 0 };
    event.type = SDL_EVENT_MOUSE_BUTTON_DOWN;
    event.button.windowID = SDL_GetWindowID(value->native);
    event.button.button = SDL_BUTTON_LEFT;
    event.button.clicks = 1;
    event.button.x = (float)x * value->window->size.width / value->window->size.pixel_width;
    event.button.y = (float)y * value->window->size.height / value->window->size.pixel_height;
    CHECK(SDL_PushEvent(&event));
    event.type = SDL_EVENT_MOUSE_BUTTON_UP;
    CHECK(SDL_PushEvent(&event));
}

/**
 * @brief Takes a snapshot of Ctrl+C and checks the SDK guard during the active controller handle.
 * @param context Borrowing scene to end of handle; not NULL.
 * @param text Borrowed UTF-8 snapshot before return; AAA expected.
 * @return OK; does not change the system clipboard and does not retain the snapshot.
 */
static tkui_status copy_snapshot(void *context, const char *text)
{
    scene *value = (scene *)context;
    CHECK(!strcmp(text, "AAA"));
    CHECK(tkui_set_text_utf8(value->label, "reentry") == TKUI_ERROR_ARGUMENT);
    tkui_window_destroy(value->window);
    CHECK(!value->window->state.dead);
    ++value->copies;
    return TKUI_OK;
}

/**
 * @brief Checks public selectable/focus, mouse, Tab, commands and rebind text/font.
 * @param value Borrowed visible scene with only Label; not NULL.
 * @return Returns nothing; the source text is restored, the selectable remains enabled.
 */
static void test_public_input(scene *value)
{
    tkui_widget *root = tkui_window_root(value->window);
    const char *original = value->text;
    size_t anchor, caret;
    tkui_style previous_style = tkui_get_style(value->label), resized_style = previous_style;
    uint32_t *selected;
    int index, colored = 0;
    CHECK(!tkui_label_get_selectable(value->label));
    CHECK(tkui_set_focus_policy(root, TKUI_FOCUS_STRONG) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_label_set_selectable(root, 1) == TKUI_ERROR_ARGUMENT);
    tkui_test_fail_allocations_after(0);
    CHECK(tkui_label_set_selectable(value->label, 1) == TKUI_ERROR_MEMORY);
    tkui_test_reset_allocations();
    CHECK(!tkui_label_get_selectable(value->label));
    CHECK(tkui_label_set_selectable(value->label, 1) == TKUI_OK);
    CHECK(tkui_get_focus_policy(value->label) == TKUI_FOCUS_STRONG);
    queue_key(value, SDLK_TAB, SDL_KMOD_NONE);
    frame(value);
    CHECK(tkui_has_focus(value->label));
    queue_key(value, SDLK_A, SDL_KMOD_CTRL);
    frame(value);
    CHECK(tkui_label_model_selection(value->label->label->model, &anchor, &caret) == TKUI_OK);
    CHECK(anchor == 0 && caret == strlen(original));
    selected = read_frame(value);
    if (selected)
    {
        for (index = 0; index < value->window->size.pixel_width * value->window->size.pixel_height;
             ++index)
        {
            if ((selected[index] & 0xffffffu) == value->app->state.effective_theme.accent)
            {
                ++colored;
            }
        }
        CHECK(colored > 0);
        free(selected);
    }
    tkui_set_enabled(root, 0);
    CHECK(!tkui_has_focus(value->label) && !value->window->input.captured);
    check_frame(value, 1, 0, 1);
    tkui_set_enabled(root, 1);
    CHECK(tkui_set_focus_policy(value->label, TKUI_FOCUS_NONE) == TKUI_OK);
    tkui_focus(value->label);
    CHECK(tkui_app_last_status(value->app) == TKUI_OK && tkui_has_focus(value->label));
    CHECK(tkui_set_text_utf8(value->label, "AAA") == TKUI_OK);
    CHECK(tkui_label_model_selection(value->label->label->model, &anchor, &caret) == TKUI_OK);
    CHECK(!anchor && !caret);
    queue_key(value, SDLK_A, SDL_KMOD_CTRL);
    frame(value);
    CHECK(tkui_label_model_selection(value->label->label->model, &anchor, &caret) == TKUI_OK);
    CHECK(!anchor && caret == 3);
    ++resized_style.font_size;
    CHECK(tkui_set_style(value->label, &resized_style) == TKUI_OK);
    CHECK(tkui_has_focus(value->label));
    CHECK(tkui_sdl_label_set_clipboard(value->label->label->control, copy_snapshot, value) ==
          TKUI_OK);
    queue_key(value, SDLK_C, SDL_KMOD_CTRL);
    frame(value);
    CHECK(value->copies == 1);
    CHECK(tkui_sdl_label_set_clipboard(value->label->label->control, NULL, NULL) == TKUI_OK);
    CHECK(tkui_set_style(value->label, &previous_style) == TKUI_OK);
    CHECK(tkui_set_text_utf8(value->label, original) == TKUI_OK);
    CHECK(tkui_set_focus_policy(value->label, TKUI_FOCUS_CLICK) == TKUI_OK);
    tkui_set_enabled(root, 0);
    tkui_set_enabled(root, 1);
    queue_click(value,
                value->label->state.layout_bounds.left + 2,
                value->label->state.layout_bounds.top + 2);
    frame(value);
    CHECK(tkui_has_focus(value->label) && !value->window->input.captured);
    tkui_set_visible(root, 0);
    CHECK(!tkui_has_focus(value->label) && !value->window->input.captured);
    tkui_set_visible(root, 1);
    CHECK(tkui_label_set_selectable(value->label, 0) == TKUI_OK);
    CHECK(!tkui_label_get_selectable(value->label));
    CHECK(tkui_get_focus_policy(value->label) == TKUI_FOCUS_NONE);
    CHECK(tkui_label_set_selectable(value->label, 1) == TKUI_OK);
}

/**
 * @brief Checks software selection after rendering, text snapshots and explicit copying.
 * @param value Borrowed scene with selectable Label enabled; not NULL.
 * @return Returns nothing; the source text is restored, the clipboard provider is returned.
 */
static void test_selection_api(scene *value)
{
    const char text[] = "A\xcc\x81\xf0\x9f\x9a\x80\r\nZ";
    const wchar_t expected[] = L"A\u0301\U0001F680\r\nZ";
    char buffer[sizeof(text)];
    wchar_t wide[sizeof(expected) / sizeof(expected[0])];
    int first = 99, last = 88, copies;
    CHECK(tkui_set_text_utf8(value->label, text) == TKUI_OK);
    CHECK(tkui_label_set_selection(value->label, 7, 0) == TKUI_OK);
    /* The frame after the program selection should prepare the highlight on both lines. */
    frame(value);
    tkui_test_fail_allocations_after(0);
    CHECK(tkui_label_get_selection(value->label, &first, &last) == TKUI_OK);
    CHECK(first == 0 && last == 7);
    memset(buffer, 0x5a, sizeof(buffer));
    CHECK(tkui_label_get_selected_text_utf8(value->label, buffer, 1) == sizeof(text));
    CHECK(buffer[0] == 0x5a);
    CHECK(tkui_label_get_selected_text_utf8(value->label, buffer, sizeof(buffer)) == sizeof(text));
    CHECK(!strcmp(buffer, text));
    wide[0] = L'X';
    CHECK(tkui_label_get_selected_text(value->label, wide, 1) == sizeof(wide) / sizeof(wide[0]));
    CHECK(wide[0] == L'X');
    CHECK(tkui_label_get_selected_text(value->label, wide, sizeof(wide) / sizeof(wide[0])) ==
          sizeof(wide) / sizeof(wide[0]));
    CHECK(!memcmp(wide, expected, sizeof(expected)));
    CHECK(tkui_set_text_utf8(value->label, text) == TKUI_OK);
    CHECK(tkui_label_get_selection(value->label, &first, &last) == TKUI_OK && first == 0 &&
          last == 7);
    tkui_test_reset_allocations();
    CHECK(tkui_label_set_selection(value->label, -1, 0) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_label_set_selection(value->label, 3, 4) == TKUI_OK);
    CHECK(tkui_label_get_selection(value->label, &first, &last) == TKUI_OK && first == 2 &&
          last == 4);
    CHECK(tkui_label_get_selected_text_utf8(value->label, buffer, sizeof(buffer)) == 5);
    CHECK(!strcmp(buffer, "\xf0\x9f\x9a\x80"));
    CHECK(tkui_label_set_selection(value->label, 1, 1) == TKUI_OK);
    CHECK(tkui_label_get_selection(value->label, &first, &last) == TKUI_OK && !first && !last);
    CHECK(tkui_set_text_utf8(value->label, "AAA") == TKUI_OK);
    CHECK(tkui_label_set_selection(value->label, 0, 3) == TKUI_OK);
    CHECK(tkui_sdl_label_set_clipboard(value->label->label->control, copy_snapshot, value) ==
          TKUI_OK);
    copies = value->copies;
    tkui_set_enabled(value->label, 0);
    tkui_set_visible(value->label, 0);
    tkui_test_fail_allocations_after(0);
    CHECK(tkui_label_copy_selection(value->label) == TKUI_ERROR_MEMORY);
    tkui_test_reset_allocations();
    CHECK(value->copies == copies);
    CHECK(tkui_label_copy_selection(value->label) == TKUI_OK && value->copies == copies + 1);
    CHECK(tkui_label_set_selection(value->label, 0, 0) == TKUI_OK);
    CHECK(tkui_label_copy_selection(value->label) == TKUI_OK && value->copies == copies + 1);
    CHECK(tkui_sdl_label_set_clipboard(value->label->label->control, NULL, NULL) == TKUI_OK);
    tkui_set_enabled(value->label, 1);
    tkui_set_visible(value->label, 1);
    CHECK(tkui_set_text_utf8(value->label, value->text) == TKUI_OK);
}

/**
 * @brief Only considers the notification after all Label resources have been published.
 * @param event Borrowed from classic THEME_CHANGE; not NULL.
 * @param context The address of the borrowed int counter on the stack; not NULL.
 * @return Returns nothing; increases the count of successful theme changes.
 */
static void theme_event(tkui_event *event, void *context)
{
    CHECK(event->type == TKUI_THEME_CHANGE);
    ++*(int *)context;
}

/**
 * @brief Checks factory rollback, theme changes and font override on all custom OOMs.
 * @param value Borrowed live scene; not NULL.
 * @return Returns nothing; a successful additional Label is hidden and remains in the window.
 */
static void test_transactions(scene *value)
{
    tkui_widget *root = tkui_window_root(value->window);
    tkui_widget *created = NULL;
    tkui_widget_id previous_id = value->app->state.last_widget_id;
    tkui_widget *previous_last = root->state.last_child;
    tkui_theme previous_theme = tkui_app_theme(value->app), next_theme;
    tkui_style previous_style = tkui_get_style(value->label), next_style;
    size_t baseline = tkui_test_live_allocations(), attempt;
    int notifications = 0, completed = 0;
    for (attempt = 0; attempt < 128; ++attempt)
    {
        tkui_test_fail_allocations_after(attempt);
        created = tkui_label_utf8(root, "A");
        tkui_test_reset_allocations();
        if (created)
        {
            completed = 1;
            break;
        }
        CHECK(tkui_app_last_status(value->app) == TKUI_ERROR_MEMORY);
        CHECK(value->app->state.last_widget_id == previous_id &&
              root->state.last_child == previous_last);
        CHECK(tkui_test_live_allocations() == baseline && !value->app->busy);
    }
    CHECK(completed);
    if (created)
    {
        tkui_set_visible(created, 0);
    }
    CHECK(tkui_on_event(value->window, theme_event, &notifications, NULL) == TKUI_OK);
    next_theme = previous_theme;
    ++next_theme.font_size;
    baseline = tkui_test_live_allocations();
    completed = 0;
    for (attempt = 0; attempt < 128; ++attempt)
    {
        tkui_status status;
        tkui_test_fail_allocations_after(attempt);
        status = tkui_app_set_theme(value->app, &next_theme);
        tkui_test_reset_allocations();
        if (status == TKUI_OK)
        {
            completed = 1;
            break;
        }
        CHECK(status == TKUI_ERROR_MEMORY && !notifications);
        CHECK(tkui_core_themes_equal(&value->app->state.theme, &previous_theme));
        CHECK(!value->label->label->pending_font && !value->label->label->pending_view);
        CHECK(tkui_test_live_allocations() == baseline && !value->app->busy);
    }
    CHECK(completed && notifications == 1);
    CHECK(tkui_on_event(value->window, NULL, NULL, NULL) == TKUI_OK);
    next_style = previous_style;
    next_style.font_size = 31;
    baseline = tkui_test_live_allocations();
    completed = 0;
    for (attempt = 0; attempt < 128; ++attempt)
    {
        tkui_status status;
        tkui_test_fail_allocations_after(attempt);
        status = tkui_set_style(value->label, &next_style);
        tkui_test_reset_allocations();
        if (status == TKUI_OK)
        {
            completed = 1;
            break;
        }
        CHECK(status == TKUI_ERROR_MEMORY);
        CHECK(tkui_core_styles_equal(&value->label->state.style, &previous_style));
        CHECK(!value->label->label->pending_font && !value->label->label->pending_view);
        CHECK(tkui_test_live_allocations() == baseline);
    }
    CHECK(completed);
    if (value->label->label->path)
    {
        char first = value->label->label->path[0];
        tkui_theme recolored = tkui_app_theme(value->app);
        tkui_style current = tkui_get_style(value->label), unavailable = current;
        tkui_text_font *loaded = value->label->label->font;
        tkui_core_rect bounds = value->label->state.layout_bounds;
        int first_unit, last_unit, selected_end;
        uint32_t *pixels;
        CHECK(tkui_label_set_selection(value->label, 0, (int)strlen(value->text)) == TKUI_OK);
        CHECK(tkui_label_get_selection(value->label, &first_unit, &selected_end) == TKUI_OK);
        CHECK(first_unit == 0 && selected_end > 0);
        /* Simultaneously remove the source file without changing the file system. */
        value->label->label->path[0] = 'X';
        recolored.background ^= 0x010101;
        CHECK(tkui_app_set_theme(value->app, &recolored) == TKUI_OK);
        frame(value);
        pixels = read_frame(value);
        if (pixels)
        {
            /* The boxes outside the caption show the actual published background of the topic. */
            CHECK((pixels[0] & 0xffffffu) == recolored.background);
            free(pixels);
        }
        CHECK(value->label->label->font == loaded);
        CHECK(!memcmp(&bounds, &value->label->state.layout_bounds, sizeof(bounds)));
        CHECK(tkui_label_get_selection(value->label, &first_unit, &last_unit) == TKUI_OK);
        CHECK(first_unit == 0 && last_unit == selected_end);
        CHECK(tkui_set_text_utf8(value->label, "loaded font") == TKUI_OK);
        CHECK(tkui_set_text_utf8(value->label, value->text) == TKUI_OK);
        ++unavailable.font_size;
        CHECK(tkui_set_style(value->label, &unavailable) == TKUI_ERROR_IO);
        CHECK(tkui_core_styles_equal(&value->label->state.style, &current));
        value->label->label->path[0] = first;
    }
}

/**
 * @brief Checks the cutoff of the drawing and hits the high Label with the low parent container.
 * @param value Borrowed live scene; not NULL.
 * @return Returns nothing; the original label is restored, the additional branch is hidden.
 */
static void test_parent_clip(scene *value)
{
    tkui_widget *original = value->label;
    tkui_widget *parent = tkui_column_layout(value->window);
    tkui_widget *label = parent ? tkui_label_utf8(parent, value->text) : NULL;
    tkui_style style = tkui_get_style(original);
    tkui_layout layout = tkui_layout_default();
    CHECK(parent && label);
    if (!parent || !label)
    {
        return;
    }
    layout.width = 200;
    layout.height = 12;
    CHECK(tkui_set_layout(parent, &layout) == TKUI_OK);
    CHECK(tkui_set_style(label, &style) == TKUI_OK);
    tkui_set_visible(original, 0);
    value->label = label;
    value->clip_parent = parent;
    check_frame(value, 0, 0, 1);
    CHECK(tkui_label_set_selectable(label, 1) == TKUI_OK);
    queue_click(value, label->state.layout_bounds.left + 2, parent->state.layout_bounds.bottom + 2);
    frame(value);
    CHECK(!tkui_has_focus(label));
    value->label = original;
    value->clip_parent = NULL;
    tkui_set_visible(parent, 0);
    tkui_set_visible(original, 1);
}

/**
 * @brief Requests closure from callback and checks the integrity of active borrowings.
 * @param event Borrowed event before return; only CLOSE is processed, not NULL.
 * @param context Borrowed scene before app_run; not NULL.
 * @return Does not return anything; logical handles are closed immediately, SDK/controller live until return.
 */
static void close_from_callback(tkui_event *event, void *context)
{
    scene *value = (scene *)context;
    if (event->type != TKUI_CLOSE)
    {
        return;
    }
    tkui_widget *root = tkui_window_root(value->window);
    SDL_WindowID id = SDL_GetWindowID(value->native);
    CHECK(event->type == TKUI_CLOSE && value->label->label->control && root);
    tkui_window_destroy(value->window);
    CHECK(value->window->state.dead && root->state.dead);
    CHECK(value->window->close_pending && value->window->native && value->window->canvas);
    CHECK(!value->window->input.window && value->label->label->control);
    CHECK(SDL_GetWindowFromID(id) == value->native);
    ++value->closed;
}

/**
 * @brief Checks the completion of SDK/controller release after returning the CLOSE callback.
 * @param value Borrowed live scene; not NULL, after returning its Label handle is invalid.
 * @return Returns nothing; the window record remains tombstone until app_destroy.
 */
static void test_deferred_close(scene *value)
{
    SDL_Event close = { 0 };
    CHECK(tkui_on_event(value->window, close_from_callback, value, NULL) == TKUI_OK);
    close.type = SDL_EVENT_WINDOW_CLOSE_REQUESTED;
    close.window.windowID = SDL_GetWindowID(value->native);
    CHECK(SDL_PushEvent(&close));
    CHECK(tkui_app_run(value->app) == 0 && value->closed == 1);
    CHECK(value->window->state.dead && !value->window->close_pending);
    CHECK(!value->window->native && !value->window->canvas && !value->window->state.first_child);
    value->label = NULL;
    value->native = NULL;
}

/**
 * @brief Checks the public AUTO height after changing the width by an independent Unicode block.
 * @param value Borrowing scene; not NULL, only visible caption.
 * @return Returns nothing; the previous placement rules are restored.
 */
static void test_wrap(scene *value)
{
    tkui_layout original = tkui_get_layout(value->label), layout = original;
    tkui_style style = tkui_get_style(value->label);
    tkui_text_font *font = NULL;
    const char *path = SDL_GetEnvironmentVariable(SDL_GetEnvironment(), "TACTIK_SDL_FONT");
    const int widths[] = { 30, 220 };
    int index, first_height = 0;
    CHECK(tkui_sdl_app_font_open(NULL,
                                 &value->app->state.effective_theme,
                                 &style,
                                 value->window->size.display_scale,
                                 0,
                                 path,
                                 0,
                                 &font) == TKUI_OK);
    if (!font)
    {
        return;
    }
    for (index = 0; index < 2; ++index)
    {
        tkui_text_block *block = NULL;
        tkui_text_block_metrics metrics;
        int padding = tkui_sdl_app_px(value->window, style.padding);
        int width;
        layout.width = widths[index];
        layout.height = TKUI_AUTO;
        CHECK(tkui_set_layout(value->label, &layout) == TKUI_OK);
        width = value->label->state.layout_bounds.right - value->label->state.layout_bounds.left -
                2 * padding;
        CHECK(tkui_text_block_create_unicode_wrapped(
                  font, value->text, TKUI_TEXT_AUTO, 0, width, &block) == TKUI_TEXT_OK);
        if (block)
        {
            CHECK(tkui_text_block_measure(block, &metrics) == TKUI_TEXT_OK);
            CHECK(value->label->state.desired_h == metrics.height + 2 * padding);
            if (!index)
            {
                first_height = metrics.height;
            }
            else if (strlen(value->text) > 4)
            {
                CHECK(first_height > metrics.height);
            }
        }
        tkui_text_block_destroy(block);
        frame(value);
    }
    CHECK(tkui_set_layout(value->label, &original) == TKUI_OK);
    tkui_text_font_destroy(font);
}

/**
 * @brief Checks the new scale of resources and restores the actual SDL scale in prepare.
 * @param value Borrowed live scene; not NULL.
 * @return Returns nothing; the desktop DPI is not changed, the cache is checked against the current window.
 */
static void test_scale(scene *value)
{
    float actual_scale = value->window->size.display_scale;
    value->window->size.display_scale = actual_scale * 1.5f;
    CHECK(tkui_sdl_app_text_stage(value->window, &value->app->state.effective_theme, 0) == TKUI_OK);
    CHECK(tkui_sdl_app_text_layout(value->window) == TKUI_OK);
    tkui_sdl_app_text_finish(value->window, 1);
    check_frame(value, 0, 1, 1);
    frame(value);
    CHECK(value->window->size.display_scale == actual_scale);
    check_frame(value, 0, 0, 1);
}

/**
 * @brief Checks the priority of the synthetic HC palette without changing OS settings.
 * @param value Borrowed scene; not NULL, current style has explicit colors.
 * @return Returns nothing; the same compositor and real SDL surface is used.
 */
static void test_high_contrast(scene *value)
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
    CHECK(tkui_sdl_app_text_stage(value->window, &value->app->state.effective_theme, 1) == TKUI_OK);
    CHECK(tkui_sdl_app_text_layout(value->window) == TKUI_OK);
    tkui_sdl_app_text_finish(value->window, 1);
    check_frame(value, 0, 1, 1);
}

/**
 * @brief Checks one snapshot app at Label/Button/EditLine and the isolation of the second app.
 * @param value Live scene with first caption and logged CTest font file; not NULL.
 * @return Nothing; the temporary windows and the second application are deleted, the original Label remains alive.
 */
static void test_font_cache(scene *value)
{
    tkui_app *other;
    tkui_window *temporary;
    size_t bytes = tkui_text_font_cache_bytes(value->app->font_cache);
    CHECK(bytes != 0 && value->label->label->cache == value->app->font_cache);
    temporary = tkui_window_create_utf8(value->app, "same app font snapshots", 320, 240);
    CHECK(temporary != NULL);
    if (temporary)
    {
        CHECK(tkui_label_utf8(temporary, value->text) != NULL);
        CHECK(tkui_button_utf8(temporary, value->text) != NULL);
        CHECK(tkui_edit_line_utf8(temporary, value->text) != NULL);
        CHECK(tkui_text_font_cache_bytes(value->app->font_cache) == bytes);
        tkui_window_destroy(temporary);
        CHECK(tkui_text_font_cache_bytes(value->app->font_cache) == bytes);
    }
    other = tkui_app_create();
    CHECK(other != NULL);
    if (other)
    {
        CHECK(other->font_cache && other->font_cache != value->app->font_cache);
        CHECK(tkui_text_font_cache_bytes(other->font_cache) == 0);
        temporary = tkui_window_create_utf8(other, "independent app snapshots", 320, 240);
        CHECK(temporary != NULL);
        if (temporary)
        {
            CHECK(tkui_label_utf8(temporary, value->text) != NULL);
            CHECK(tkui_text_font_cache_bytes(other->font_cache) == bytes);
        }
        tkui_app_destroy(other);
        CHECK(tkui_text_font_cache_bytes(value->app->font_cache) == bytes);
    }
}

/**
 * @brief Compares partial and full frames after changing one of 120 captions.
 * @param value Borrowed scene with new window and empty root, not NULL.
 * @return Returns nothing, the tree belongs to the window before the application is destroyed.
 */
static void test_dirty_tree(scene *value)
{
    enum
    {
        rows = 12,
        columns = 10,
        samples = 24
    };

    tkui_widget *changed = NULL;
    tkui_color background = value->app->state.effective_theme.background;
    uint32_t *expected = NULL;
    uint32_t *original;
    Uint64 elapsed[2] = { 0 };
    size_t visits[2] = { 0 }, blocks[2] = { 0 }, widths[2] = { 0 };
    int y, x, pass, sample;
    CHECK(tkui_window_begin_update(value->window) == TKUI_OK);
    for (y = 0; y < rows; ++y)
    {
        tkui_widget *row = tkui_row_layout(value->window);
        CHECK(row);
        for (x = 0; row && x < columns; ++x)
        {
            tkui_widget *label = tkui_label_utf8(row, "A");
            tkui_layout layout;
            CHECK(label);
            if (!label)
            {
                continue;
            }
            layout = tkui_get_layout(label);
            layout.width = 42;
            layout.height = 24;
            CHECK(tkui_set_layout(label, &layout) == TKUI_OK);
            if (y == rows / 2 && x == columns / 2)
            {
                changed = label;
            }
        }
    }
    CHECK(tkui_window_end_update(value->window) == TKUI_OK);
    if (!changed)
    {
        return;
    }
    tkui_window_show(value->window);
    frame(value);
    original = read_frame(value);
    for (pass = 0; pass < 2; ++pass)
    {
        for (sample = 0; sample < samples; ++sample)
        {
            Uint64 start;
            tkui_test_draw_visits = 0;
            tkui_test_label_blocks = 0;
            tkui_test_label_widths = 0;
            start = SDL_GetPerformanceCounter();
            CHECK(tkui_set_text_utf8(changed, sample % 2 ? "A" : "AAA") == TKUI_OK);
            if (pass)
            {
                CHECK(tkui_sdl_canvas_invalidate(value->window->canvas, NULL) == TKUI_SDL_OK);
            }
            CHECK(tkui_sdl_canvas_render(
                      value->window->canvas, background, draw_changed_label, value) == TKUI_SDL_OK);
            elapsed[pass] += SDL_GetPerformanceCounter() - start;
            visits[pass] += tkui_test_draw_visits;
            blocks[pass] += tkui_test_label_blocks;
            widths[pass] += tkui_test_label_widths;
            if (!pass)
            {
                CHECK(!memcmp(
                    &value->painted, &changed->state.layout_bounds, sizeof(value->painted)));
            }
            if (!sample && !pass)
            {
                expected = read_frame(value);
                if (original && expected)
                {
                    /* A cut-off or empty Label would produce the same frames in both modes. */
                    size_t pixels = (size_t)value->window->size.pixel_width *
                                    (size_t)value->window->size.pixel_height;
                    CHECK(memcmp(original, expected, pixels * sizeof(*expected)) != 0);
                }
            }
            if (!sample && pass && expected)
            {
                compare_frame(value, expected);
            }
        }
        printf("%s: %.2f us/frame, %zu visits, %zu label blocks, %zu width blocks (%d frames)\n",
               pass ? "full" : "dirty",
               (double)elapsed[pass] * 1e6 / SDL_GetPerformanceFrequency() / samples,
               visits[pass],
               blocks[pass],
               widths[pass],
               samples);
    }
    CHECK(visits[0] > 0 && visits[0] < visits[1]);
    CHECK(blocks[0] == samples && blocks[1] == samples);
    free(original);
    free(expected);
}

/**
 * @brief Checks the public UTF-8 Label from the normal CRT main with the actual SDL window.
 * @param argc Number of arguments: 1 or 2 with validation mode.
 * @param argv Borrowing CRT arguments; --dirty-tree measures bypass, --color changes fixture.
 * @return 0 on success, otherwise 1; app/window/Label and its own resources are released.
 */
int main(int argc, char **argv)
{
    scene value = { 0 };
    tkui_widget *root;
    tkui_layout layout;
    char text[32];
    int count = 0;
    SDL_Window **windows;
    size_t baseline = tkui_test_live_allocations();
    int dirty_tree = argc > 1 && !strcmp(argv[1], "--dirty-tree");
    value.text =
        argc > 1 && !strcmp(argv[1], "--color") ? "\xf0\x9f\x9a\x80" : "A\xcc\x81gjp\xd0\x96";
    value.app = tkui_app_create();
    CHECK(value.app);
    if (!value.app)
    {
        return 1;
    }
    value.window = tkui_window_create_utf8(
        value.app, "public SDL Label", dirty_tree ? 640 : 320, dirty_tree ? 520 : 140);
    CHECK(value.window);
    if (!value.window)
    {
        tkui_app_destroy(value.app);
        return 1;
    }
    if (dirty_tree)
    {
        value.native = (SDL_Window *)tkui_native_handle(value.window);
        CHECK(value.native);
        if (value.native)
        {
            test_dirty_tree(&value);
        }
        tkui_app_destroy(value.app);
        CHECK(tkui_test_live_allocations() == baseline);
        return failures ? 1 : 0;
    }
    root = tkui_window_root(value.window);
    layout = tkui_get_layout(root);
    layout.padding = 12;
    CHECK(tkui_set_layout(root, &layout) == TKUI_OK);
    value.label = tkui_label_utf8(value.window, value.text);
    CHECK(value.label && tkui_get_kind(value.label) == TKUI_LABEL);
    if (!value.label)
    {
        tkui_app_destroy(value.app);
        return 1;
    }
    test_font_cache(&value);
    CHECK(tkui_get_text_utf8(value.label, NULL, 0) == strlen(value.text) + 1);
    memset(text, 0x5a, sizeof(text));
    CHECK(tkui_get_text_utf8(value.label, text, 1) == strlen(value.text) + 1 && text[0] == 0x5a);
    CHECK(tkui_get_text_utf8(value.label, text, sizeof(text)) == strlen(value.text) + 1);
    CHECK(!strcmp(text, value.text));
    CHECK(!tkui_label_utf8(root, "\xc0\xaf") &&
          tkui_app_last_status(value.app) == TKUI_ERROR_ARGUMENT);
    windows = SDL_GetWindows(&count);
    value.native = windows && count == 1 ? windows[0] : NULL;
    SDL_free(windows);
    CHECK(value.native);
    if (value.native)
    {
        tkui_window_show(value.window);
        frame(&value);
        test_matrix(&value);
        test_text_setter(&value);
        test_public_input(&value);
        test_selection_api(&value);
        test_transactions(&value);
        test_parent_clip(&value);
        test_wrap(&value);
        test_scale(&value);
        test_high_contrast(&value);
        test_deferred_close(&value);
    }
    tkui_app_destroy(value.app);
    CHECK(tkui_test_live_allocations() == baseline);
    return failures ? 1 : 0;
}
