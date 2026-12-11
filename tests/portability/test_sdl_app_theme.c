/** @file test_sdl_app_theme.c @brief Public classic, UTF-8, and sprite application themes. */
#define SDL_MAIN_HANDLED
#include "../../src/platform/tkui_sdl_app_internal.h"
#include <tactik/core/tkui_theme.h>
#include <tactik/core/tkui_theme_utf8.h>
#include <tactik/tkui_utf8_types.h>
#include "../tkui_test_hooks.h"
#include <SDL3/SDL.h>
#include <stdio.h>
#include <string.h>

static int failures;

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
        fprintf(stderr, "%d: %s\n", line, expression);
        ++failures;
    }
}

#define CHECK(expression) check(!!(expression), #expression, __LINE__)

/**
 * @brief Checks all presets/modes and atomicity of classic/UTF-8 outputs.
 * @param dark Expected system mode 0/1 from available platform snapshot.
 * @return Returns nothing; functions do not require allocations and do not change the application.
 */
static void presets(int dark)
{
    int preset, mode;
    tkui_theme expected, classic, converted, previous;
    tkui_theme_utf8 utf8, previous_utf8;
    for (preset = TKUI_THEME_GOLD; preset < TKUI_THEME_PRESET_COUNT; ++preset)
    {
        for (mode = TKUI_THEME_MODE_SYSTEM; mode <= TKUI_THEME_MODE_DARK; ++mode)
        {
            CHECK(tkui_theme_resolve_preset(
                      &expected, (tkui_theme_preset)preset, (tkui_theme_mode)mode, dark) ==
                  TKUI_OK);
            CHECK(tkui_theme_from_preset(
                      &classic, (tkui_theme_preset)preset, (tkui_theme_mode)mode) == TKUI_OK);
            CHECK(tkui_theme_from_preset_utf8(
                      &utf8, (tkui_theme_preset)preset, (tkui_theme_mode)mode) == TKUI_OK);
            CHECK(tkui_core_theme_from_utf8(&utf8, &converted) == TKUI_OK);
            CHECK(tkui_core_themes_equal(&classic, &expected));
            CHECK(tkui_core_themes_equal(&converted, &expected));
        }
    }
    previous = classic;
    previous_utf8 = utf8;
    CHECK(tkui_theme_from_preset(&classic, TKUI_THEME_PRESET_COUNT, TKUI_THEME_MODE_LIGHT) ==
          TKUI_ERROR_ARGUMENT);
    CHECK(!memcmp(&classic, &previous, sizeof(classic)));
    CHECK(tkui_theme_from_preset_utf8(&utf8, TKUI_THEME_GOLD, (tkui_theme_mode)100) ==
          TKUI_ERROR_ARGUMENT);
    CHECK(!memcmp(&utf8, &previous_utf8, sizeof(utf8)));
    CHECK(tkui_theme_from_preset(NULL, TKUI_THEME_GOLD, TKUI_THEME_MODE_LIGHT) ==
          TKUI_ERROR_ARGUMENT);
    CHECK(tkui_theme_from_preset_utf8(NULL, TKUI_THEME_GOLD, TKUI_THEME_MODE_DARK) ==
          TKUI_ERROR_ARGUMENT);
}

/**
 * @brief Checks system themes and the backup palette of the empty application before initializing SDL.
 * @return Nothing is returned; no custom references and allocations are acquired.
 */
static void before_app(void)
{
    tkui_theme classic, converted;
    tkui_theme_utf8 utf8;
    int high_contrast = -1;
    classic = tkui_app_effective_theme(NULL, &high_contrast);
    tkui_theme_light(&converted);
    CHECK(!high_contrast && tkui_core_themes_equal(&classic, &converted));
    CHECK(tkui_sdl_check_thread() == TKUI_SDL_NOT_INITIALIZED);
    tkui_theme_system(&classic);
    tkui_theme_system_utf8(&utf8);
    CHECK(tkui_core_theme_from_utf8(&utf8, &converted) == TKUI_OK);
    CHECK(tkui_core_theme_valid(&classic));
    CHECK(tkui_core_themes_equal(&classic, &converted));
    tkui_theme_high_contrast(&classic);
    tkui_theme_high_contrast_utf8(&utf8);
    CHECK(tkui_core_theme_from_utf8(&utf8, &converted) == TKUI_OK);
    CHECK(tkui_core_themes_equal(&classic, &converted));
    CHECK(classic.radius == 0 && classic.background == classic.surface);
    tkui_theme_system(NULL);
    tkui_theme_high_contrast(NULL);
    tkui_theme_system_utf8(NULL);
    tkui_theme_high_contrast_utf8(NULL);
    CHECK(tkui_sdl_check_thread() == TKUI_SDL_NOT_INITIALIZED);
    CHECK(!(SDL_WasInit(SDL_INIT_VIDEO) & SDL_INIT_VIDEO));
}

/**
 * @brief Checks palette reads and sprite setter rejection from a foreign thread.
 * @param context Borrowed live application, UI thread waiting for checkout.
 * @return Zero; violations are counted by the general counter before join.
 */
static int worker(void *context)
{
    tkui_theme theme, expected;
    int high_contrast = -1;
    theme = tkui_app_effective_theme((const tkui_app *)context, &high_contrast);
    tkui_theme_light(&expected);
    CHECK(!high_contrast && tkui_core_themes_equal(&theme, &expected));
    tkui_theme_dark(&expected);
    CHECK(tkui_theme_from_preset(&theme, TKUI_THEME_BLUE, TKUI_THEME_MODE_DARK) == TKUI_OK);
    CHECK(tkui_core_themes_equal(&theme, &expected));
    CHECK(tkui_app_set_sprite_theme((tkui_app *)context, NULL) == TKUI_ERROR_THREAD);
    return 0;
}

#ifdef TACTIK_SDL_APP_TEXT
/**
 * @brief Paints pending changes and retrieves the actual SDL window surface.
 * @param window Borrowed visible and laid out window; not NULL.
 * @return Borrowed SDL surface, or NULL if the window or surface is unavailable.
 */
static SDL_Surface *sprite_surface(tkui_window *window)
{
    SDL_Window *native = (SDL_Window *)tkui_native_handle(window);
    CHECK(tkui_sdl_canvas_render(window->canvas,
                                 window->state.app->state.effective_theme.background,
                                 tkui_sdl_app_text_draw,
                                 window) == TKUI_SDL_OK);
    return native ? SDL_GetWindowSurface(native) : NULL;
}

/**
 * @brief Reads an RGB color from the presented SDL framebuffer.
 * @param surface Borrowed SDL window surface, or NULL if unavailable.
 * @param x Physical horizontal pixel coordinate.
 * @param y Physical vertical pixel coordinate.
 * @return The presented color as 0xRRGGBB, or UINT32_MAX on error.
 */
static tkui_color sprite_surface_pixel(SDL_Surface *surface, int x, int y)
{
    Uint8 red, green, blue;
    if (!surface || !SDL_ReadSurfacePixel(surface, x, y, &red, &green, &blue, NULL))
    {
        return UINT32_MAX;
    }
    return ((uint32_t)red << 16) | ((uint32_t)green << 8) | blue;
}

/**
 * @brief Reads the center pixel after presenting pending changes.
 * @param window Borrowed visible and laid out window; not NULL.
 * @return The presented center pixel as 0xRRGGBB, or UINT32_MAX on error.
 */
static tkui_color sprite_pixel(tkui_window *window)
{
    SDL_Surface *surface = sprite_surface(window);
    return surface ? sprite_surface_pixel(surface, surface->w / 2, surface->h / 2) : UINT32_MAX;
}

enum
{
    CAPTION_TEST_WIDTH = 240,
    CAPTION_TEST_HEIGHT = 104
};

/** @brief Storage for the background, presented caption and normalized glyph coverage. */
typedef struct caption_pixels
{
    tkui_color base[CAPTION_TEST_WIDTH * CAPTION_TEST_HEIGHT];
    tkui_color paint[CAPTION_TEST_WIDTH * CAPTION_TEST_HEIGHT];
    unsigned char mask[CAPTION_TEST_WIDTH * CAPTION_TEST_HEIGHT];
    int width, height, first, last;
} caption_pixels;

/**
 * @brief Measures the strongest channel change when painting text over a background.
 * @param before Packed RGB background pixel.
 * @param after Packed RGB pixel after text painting.
 * @return Maximum absolute channel difference in the range from 0 to 255.
 */
static unsigned char caption_delta(tkui_color before, tkui_color after)
{
    int maximum = 0;
    for (unsigned int shift = 0; shift < 24; shift += 8)
    {
        int delta = SDL_abs((int)((before >> shift) & 255) - (int)((after >> shift) & 255));
        if (delta > maximum)
        {
            maximum = delta;
        }
    }
    return (unsigned char)maximum;
}

/**
 * @brief Captures the same control region before and after setting its text.
 * @param window Borrowed visible fixture window, not NULL.
 * @param control Borrowed text-bearing control with fixed dimensions, not NULL.
 * @param pixels Writable pixel and mask buffer, not NULL.
 * @return Nonzero if the measured caption has visible glyphs and matches a partial repaint.
 */
static int capture_caption(tkui_window *window, tkui_widget *control, caption_pixels *pixels)
{
    SDL_Surface *surface;
    tkui_core_rect box;
    tkui_core_rect dirty;
    int number = tkui_get_kind(control) == TKUI_NUMBER_BOX;
    tkui_status status = number ? tkui_number_box_clear(control) : tkui_set_text(control, L"");
    if (status != TKUI_OK || !(surface = sprite_surface(window)))
    {
        return 0;
    }
    box = control->state.layout_bounds;
    pixels->width = box.right - box.left;
    pixels->height = box.bottom - box.top;
    if (pixels->width <= 0 || pixels->width > CAPTION_TEST_WIDTH || pixels->height <= 0 ||
        pixels->height > CAPTION_TEST_HEIGHT || box.left < 0 || box.top < 0 ||
        box.right > surface->w || box.bottom > surface->h)
    {
        return 0;
    }
    for (int y = 0; y < pixels->height; ++y)
    {
        for (int x = 0; x < pixels->width; ++x)
        {
            pixels->base[y * pixels->width + x] =
                sprite_surface_pixel(surface, box.left + x, box.top + y);
        }
    }
    status = number ? tkui_number_box_set_value(control, -123.5) : tkui_set_text(control, L"ÅgjyQ");
    if (status != TKUI_OK || !(surface = sprite_surface(window)))
    {
        return 0;
    }
    pixels->first = pixels->height;
    pixels->last = 0;
    for (int y = 0; y < pixels->height; ++y)
    {
        for (int x = 0; x < pixels->width; ++x)
        {
            int position = y * pixels->width + x;
            tkui_color color = sprite_surface_pixel(surface, box.left + x, box.top + y);
            pixels->paint[position] = color;
            pixels->mask[position] = caption_delta(pixels->base[position], color);
            if (pixels->mask[position])
            {
                if (y < pixels->first)
                {
                    pixels->first = y;
                }
                pixels->last = y + 1;
            }
        }
    }
    if (pixels->first >= pixels->last)
    {
        return 0;
    }
    dirty = (tkui_core_rect){ box.left + pixels->width / 3,
                              box.top + pixels->first,
                              box.right - pixels->width / 3,
                              box.top + pixels->last };
    if (tkui_sdl_canvas_invalidate(window->canvas, &dirty) != TKUI_SDL_OK ||
        !(surface = sprite_surface(window)))
    {
        return 0;
    }
    for (int y = 0; y < pixels->height; ++y)
    {
        for (int x = 0; x < pixels->width; ++x)
        {
            if (pixels->paint[y * pixels->width + x] !=
                sprite_surface_pixel(surface, box.left + x, box.top + y))
            {
                return 0;
            }
        }
    }
    return 1;
}

/**
 * @brief Compares compact text pixels against the same text in a tall control.
 * @param window Borrowed visible fixture window, not NULL.
 * @param control Borrowed text-bearing fixture control, not NULL.
 * @param height Compact height in DIPs, large enough to hold one line at the chosen font size.
 * @return No return value. Records glyph clipping, alignment and partial repaint failures.
 */
static void check_caption_pair(tkui_window *window, tkui_widget *control, int height)
{
    static caption_pixels compact, tall;
    tkui_layout layout = tkui_layout_default();
    layout.width = 160;
    layout.height = height;
    int compact_ok =
        tkui_set_layout(control, &layout) == TKUI_OK && capture_caption(window, control, &compact);
    layout.height = 68;
    int tall_ok =
        tkui_set_layout(control, &layout) == TKUI_OK && capture_caption(window, control, &tall);
    if (!compact_ok || !tall_ok || compact.width != tall.width ||
        compact.last - compact.first != tall.last - tall.first)
    {
        fprintf(stderr,
                "Caption kind %d at %.2fx, %d DIP: compact %d (%d x %d, rows %d), "
                "reference %d (%d x %d, rows %d)\n",
                tkui_get_kind(control),
                window->size.display_scale,
                height,
                compact_ok,
                compact.width,
                compact.height,
                compact.last - compact.first,
                tall_ok,
                tall.width,
                tall.height,
                tall.last - tall.first);
    }
    CHECK(compact_ok && tall_ok);
    if (compact_ok && tall_ok)
    {
        int rows = tall.last - tall.first;
        CHECK(compact.width == tall.width && compact.last - compact.first == rows);
        if (compact.width == tall.width && compact.last - compact.first == rows)
        {
            int matches = 1;
            for (int index = 0; index < rows * compact.width; ++index)
            {
                unsigned char small = compact.mask[compact.first * compact.width + index];
                unsigned char large = tall.mask[tall.first * tall.width + index];
                /* An antialiased edge can round to zero over a different surface shade. */
                if ((!small && large > 1) || (!large && small > 1))
                {
                    matches = 0;
                    break;
                }
            }
            if (!matches)
            {
                fprintf(stderr,
                        "Caption mask mismatch for kind %d at %.2fx, %d DIP\n",
                        tkui_get_kind(control),
                        window->size.display_scale,
                        height);
            }
            CHECK(matches);
        }
        /* Odd heights and raster rounding may move the painted glyphs by one physical pixel. */
        CHECK(SDL_abs(compact.first + compact.last - compact.height -
                      (tall.first + tall.last - tall.height)) <= 2);
    }
}

/**
 * @brief Exercises control painting shared by the C and C++ galleries.
 * @param app Borrowed fixture application on the UI thread, not NULL.
 * @param kind TKUI_BUTTON, TKUI_EDIT_LINE, TKUI_COMBO_BOX (editable) or TKUI_NUMBER_BOX.
 * @return No return value. Creates and destroys a window and reports rendering failures.
 */
static void preset_caption_pixels(tkui_app *app, tkui_widget_kind kind)
{
    tkui_window *window = tkui_window_create(app, L"Theme caption pixels", 320, 180);
    CHECK(window);
    if (!window)
    {
        return;
    }
    tkui_widget *root = tkui_window_root(window);
    tkui_widget *control;
    if (kind == TKUI_COMBO_BOX)
    {
        control = tkui_combo_box(root);
        if (control)
        {
            CHECK(tkui_combo_box_set_editable(control, 1) == TKUI_OK);
        }
    }
    else if (kind == TKUI_NUMBER_BOX)
    {
        control = tkui_number_box(root, 0.0);
    }
    else
    {
        control =
            kind == TKUI_BUTTON ? tkui_button(root, L"Caption") : tkui_edit_line(root, L"Caption");
    }
    CHECK(control);
    if (!control)
    {
        tkui_window_destroy(window);
        return;
    }
    tkui_window_show(window);
    int high_contrast = app->state.high_contrast;
    for (int mode = TKUI_THEME_MODE_LIGHT; mode <= TKUI_THEME_MODE_DARK; ++mode)
    {
        for (int preset = TKUI_THEME_GOLD; preset < TKUI_THEME_PRESET_COUNT; ++preset)
        {
            CHECK(tkui_app_set_preset(app, preset, mode) == TKUI_OK);
            app->state.high_contrast = 0;
            window->size.display_scale = 1.0f;
            check_caption_pair(window, control, 26);
            window->size.display_scale = 1.25f;
            check_caption_pair(window, control, 26);
            window->size.display_scale = 1.5f;
            check_caption_pair(window, control, 26);
        }
    }
    tkui_style style = { 0 };
    style.override_mask = TKUI_STYLE_BACKGROUND | TKUI_STYLE_TEXT | TKUI_STYLE_PADDING |
                          TKUI_STYLE_FONT_SIZE | TKUI_STYLE_FONT_ITALIC;
    style.background = 0x18202cu;
    style.text = 0xf0f0f0u;
    style.padding = 8;
    style.font_size = 22;
    style.font_italic = 1;
    CHECK(tkui_set_style(control, &style) == TKUI_OK);
    check_caption_pair(window, control, 36);
    tkui_set_enabled(control, 0);
    check_caption_pair(window, control, 36);
    tkui_set_enabled(control, 1);
    tkui_theme_high_contrast(&app->state.effective_theme);
    app->state.high_contrast = 1;
    check_caption_pair(window, control, 36);
    app->state.high_contrast = high_contrast;
    tkui_window_destroy(window);
}

/**
 * @brief Checks compact primary caption contrast on a bright sprite through a one-pixel repaint.
 * @param window Borrowed visible fixture window; not NULL.
 * @param atlas Borrowed RGBA PNG whose second pixel is opaque cyan; not NULL.
 * @param size Encoded atlas size in bytes.
 * @return No return value. The fixture owns the created button and its installed theme.
 */
static void sprite_button_caption(tkui_window *window, const unsigned char *atlas, size_t size)
{
    const tkui_sprite_region region = {
        TKUI_BUTTON, TKUI_SPRITE_BODY, TKUI_SPRITE_NORMAL, { 1, 0, 1, 1 }, 0, 0, 0, 0
    };
    const tkui_sprite_theme sprites = { atlas, size, &region, 1, 96 };
    const tkui_color fill = 0x20b0f0u;
    tkui_app *app = window->state.app;
    tkui_widget *button = tkui_button(tkui_window_root(window), L"Contrast");
    tkui_layout layout = tkui_layout_default();
    SDL_Surface *surface;
    tkui_core_rect bounds;
    int inset_x, inset_y;

    CHECK(button);
    if (!button)
    {
        return;
    }
    layout.width = 120;
    layout.height = 24;
    CHECK(tkui_set_layout(button, &layout) == TKUI_OK);
    CHECK(tkui_button_set_variant(button, TKUI_BUTTON_PRIMARY) == TKUI_OK);
    CHECK(tkui_app_set_sprite_theme(app, &sprites) == TKUI_OK);
    CHECK(tkui_sdl_app_text_layout(window) == TKUI_OK);
    surface = sprite_surface(window);
    bounds = button->state.layout_bounds;
    CHECK(sprite_surface_pixel(surface, bounds.left + 1, bounds.top + 1) == fill);

    /* A white primary caption could only brighten the green channel inside the frame. */
    inset_x = (bounds.right - bounds.left) / 4;
    inset_y = (bounds.bottom - bounds.top) / 4;
    for (int y = bounds.top + inset_y; y < bounds.bottom - inset_y; ++y)
    {
        for (int x = bounds.left + inset_x; x < bounds.right - inset_x; ++x)
        {
            tkui_color pixel = sprite_surface_pixel(surface, x, y);
            if (((pixel >> 8) & 255) < 128)
            {
                tkui_core_rect dirty = { x, y, x + 1, y + 1 };
                CHECK(tkui_sdl_canvas_invalidate(window->canvas, &dirty) == TKUI_SDL_OK);
                CHECK(sprite_surface_pixel(sprite_surface(window), x, y) == pixel);
                app->state.high_contrast = 1;
                CHECK(tkui_sdl_canvas_invalidate(window->canvas, NULL) == TKUI_SDL_OK);
                CHECK(sprite_surface_pixel(
                          sprite_surface(window), bounds.left + 1, bounds.top + 1) != fill);
                app->state.high_contrast = 0;
                CHECK(tkui_sdl_canvas_invalidate(window->canvas, NULL) == TKUI_SDL_OK);
                return;
            }
        }
    }
    CHECK(0);
}

/**
 * @brief Writes fixture bytes to a temporary relative UTF-8 test path.
 * @param path Borrowed path; not NULL.
 * @param data Borrowed bytes to write; not NULL.
 * @param bytes Number of bytes to write.
 * @return 1 when the complete file was written and closed, otherwise 0.
 */
static int write_sprite_fixture(const char *path, const void *data, size_t bytes)
{
    SDL_IOStream *file = SDL_IOFromFile(path, "wb");
    if (file)
    {
        size_t written = SDL_WriteIO(file, data, bytes);
        return SDL_CloseIO(file) && written == bytes;
    }
    return 0;
}

/**
 * @brief Loads an alternative sprite from files and checks recovery from invalid input.
 * @param window Borrowed live fixture window with an active atlas.
 * @param atlas Borrowed RGBA PNG with two 1-pixel frames; not NULL.
 * @param atlas_size Byte count of the encoded image.
 * @param previous Expected pixel with the previously installed sprite.
 * @return Nothing; removes the generated files, which the app does not retain.
 */
static void sprite_theme_files(tkui_window *window,
                               const unsigned char *atlas,
                               size_t atlas_size,
                               tkui_color previous)
{
    static const char mapping[] =
        "TactikUI Sprites 1\ndpi 96\ncolumn_layout body normal 1 0 1 1 0 0 0 0\n";
    static const char invalid[] =
        "TactikUI Sprites 1\ndpi 96\ncolumn_layout body unknown 1 0 1 1 0 0 0 0\n";
    unsigned long long id = (unsigned long long)SDL_GetTicksNS();
    char atlas_path[64], map_path[64];
    tkui_app *app = window->state.app;
    snprintf(atlas_path, sizeof(atlas_path), "sprite-atlas-%llu.png", id);
    snprintf(map_path, sizeof(map_path), "sprite-map-%llu.txt", id);

    CHECK(write_sprite_fixture(atlas_path, atlas, atlas_size));
    CHECK(tkui_app_load_sprite_theme_file_utf8(app, atlas_path, map_path) == TKUI_ERROR_IO);
    CHECK(write_sprite_fixture(map_path, invalid, sizeof(invalid) - 1));
    CHECK(tkui_app_load_sprite_theme_file_utf8(app, atlas_path, map_path) == TKUI_ERROR_FORMAT);
    CHECK(tkui_sdl_canvas_invalidate(window->canvas, NULL) == TKUI_SDL_OK);
    CHECK(sprite_pixel(window) == previous);

    CHECK(write_sprite_fixture(map_path, mapping, sizeof(mapping) - 1));
    CHECK(tkui_app_load_sprite_theme_file_utf8(app, atlas_path, map_path) == TKUI_OK);
    CHECK(remove(map_path) == 0);
    CHECK(remove(atlas_path) == 0);
    CHECK(sprite_pixel(window) == 0x20b0f0u);
}

/**
 * @brief Checks copied sprite resources, failed replacements, and precedence of procedural styles.
 * @param app Borrowed live UI thread application; not NULL.
 * @return Nothing; invalid requests retain the same atlas and the code palette stays available.
 */
static void sprite_themes(tkui_app *app)
{
    /* Two RGBA pixels: translucent (224, 80, 32, 128) and opaque (32, 176, 240, 255). */
    static const unsigned char encoded[] = {
        0x89, 0x50, 0x4e, 0x47, 0x0d, 0x0a, 0x1a, 0x0a, 0x00, 0x00, 0x00, 0x0d, 0x49, 0x48, 0x44,
        0x52, 0x00, 0x00, 0x00, 0x02, 0x00, 0x00, 0x00, 0x01, 0x08, 0x06, 0x00, 0x00, 0x00, 0xf4,
        0x22, 0x7f, 0x8a, 0x00, 0x00, 0x00, 0x11, 0x49, 0x44, 0x41, 0x54, 0x78, 0x9c, 0x63, 0x78,
        0x10, 0xa0, 0xd0, 0xa0, 0xb0, 0xe1, 0xc3, 0x7f, 0x00, 0x11, 0xe8, 0x04, 0x90, 0xd5, 0xc3,
        0x15, 0x1f, 0x00, 0x00, 0x00, 0x00, 0x49, 0x45, 0x4e, 0x44, 0xae, 0x42, 0x60, 0x82
    };
    const tkui_sprite_region background = {
        TKUI_COLUMN_LAYOUT, TKUI_SPRITE_BODY, TKUI_SPRITE_NORMAL, { 0, 0, 1, 1 }, 0, 0, 0, 0
    };
    unsigned char input[sizeof(encoded)];
    tkui_sprite_region regions[] = { background, background };
    tkui_sprite_theme sprites = { input, sizeof(input), regions, 1, 0 };
    tkui_theme theme, assigned;
    tkui_style style = { 0 };
    tkui_window *window;
    tkui_widget *root;
    const tkui_color composed = 0x804030u;
    int high_contrast;
    float display_scale;
    size_t live;

    tkui_theme_light(&theme);
    theme.background = 0x203040u;
    CHECK(tkui_app_set_theme(app, &theme) == TKUI_OK);
    window = tkui_window_create(app, L"Sprite theme", 160, 120);
    root = tkui_window_root(window);
    CHECK(window && root);
    if (!window || !root)
    {
        return;
    }
    tkui_window_show(window);
    CHECK(tkui_app_last_status(app) == TKUI_OK);
    high_contrast = app->state.high_contrast;
    /* Hold the test background constant while exercising the high contrast paint gate. */
    app->state.high_contrast = 0;
    app->state.effective_theme.background = theme.background;
    CHECK(sprite_pixel(window) == theme.background);

    memcpy(input, encoded, sizeof(input));
    CHECK(tkui_app_set_sprite_theme(app, &sprites) == TKUI_OK);
    memset(input, 0, sizeof(input));
    regions[0].source.x = 1;
    CHECK(sprite_pixel(window) == composed);
    assigned = tkui_app_theme(app);
    CHECK(tkui_core_themes_equal(&theme, &assigned));

    live = tkui_test_live_allocations();
    CHECK(tkui_app_set_sprite_theme(app, &sprites) == TKUI_ERROR_FORMAT);
    sprites.atlas = encoded;
    regions[0].source.width = 2;
    CHECK(tkui_app_set_sprite_theme(app, &sprites) == TKUI_ERROR_ARGUMENT);
    regions[0] = background;
    regions[0].left = 1;
    CHECK(tkui_app_set_sprite_theme(app, &sprites) == TKUI_ERROR_ARGUMENT);
    regions[0] = background;
    sprites.region_count = 2;
    CHECK(tkui_app_set_sprite_theme(app, &sprites) == TKUI_ERROR_ARGUMENT);
    sprites.region_count = 1;
    regions[0].kind = TKUI_BUTTON;
    regions[0].state = TKUI_SPRITE_HOVER;
    CHECK(tkui_app_set_sprite_theme(app, &sprites) == TKUI_ERROR_ARGUMENT);
    regions[0] = background;
    tkui_test_fail_allocations_after(0);
    CHECK(tkui_app_set_sprite_theme(app, &sprites) == TKUI_ERROR_MEMORY);
    tkui_test_reset_allocations();
    CHECK(tkui_test_live_allocations() == live);
    CHECK(tkui_sdl_canvas_invalidate(window->canvas, NULL) == TKUI_SDL_OK);
    CHECK(sprite_pixel(window) == composed);

    style.override_mask = TKUI_STYLE_BACKGROUND;
    style.background = 0x204060u;
    CHECK(tkui_set_style(root, &style) == TKUI_OK);
    CHECK(sprite_pixel(window) == style.background);
    style.override_mask = 0;
    CHECK(tkui_set_style(root, &style) == TKUI_OK);
    CHECK(sprite_pixel(window) == composed);

    app->state.high_contrast = 1;
    CHECK(tkui_sdl_canvas_invalidate(window->canvas, NULL) == TKUI_SDL_OK);
    CHECK(sprite_pixel(window) == theme.background);
    app->state.high_contrast = 0;
    CHECK(tkui_sdl_canvas_invalidate(window->canvas, NULL) == TKUI_SDL_OK);
    CHECK(sprite_pixel(window) == composed);

    sprite_theme_files(window, encoded, sizeof(encoded), composed);
    CHECK(tkui_app_set_sprite_theme(app, NULL) == TKUI_OK);
    CHECK(sprite_pixel(window) == theme.background);
    CHECK(tkui_app_set_sprite_theme(app, &sprites) == TKUI_OK);
    CHECK(sprite_pixel(window) == composed);
    display_scale = window->size.display_scale;
    window->size.display_scale = 1.0f;
    sprite_button_caption(window, encoded, sizeof(encoded));
    window->size.display_scale = 1.25f;
    sprite_button_caption(window, encoded, sizeof(encoded));
    window->size.display_scale = display_scale;
    app->state.high_contrast = high_contrast;
    tkui_window_destroy(window);
}

/**
 * @brief Checks that the renderer accepts all embedded sprite atlases and maps.
 * @param app Borrowed live application on its UI thread; not NULL.
 * @return No return value. Records failures and clears the active atlas.
 */
static void builtin_sprite_themes(tkui_app *app)
{
    const tkui_sprite_theme sample = tkui_sprite_theme_sample();
    const tkui_sprite_theme light = tkui_sprite_theme_classic(0);
    const tkui_sprite_theme dark = tkui_sprite_theme_classic(1);

    CHECK(sample.atlas_dpi == 96 && sample.region_count == 8);
    CHECK(light.atlas_dpi == 192 && dark.atlas_dpi == 192);
    CHECK(light.atlas != dark.atlas);
    CHECK(light.regions == dark.regions && light.region_count == dark.region_count);
    CHECK(tkui_app_set_sprite_theme(app, &sample) == TKUI_OK);
    CHECK(tkui_app_set_sprite_theme(app, &light) == TKUI_OK);
    CHECK(tkui_app_set_sprite_theme(app, &dark) == TKUI_OK);
    CHECK(tkui_app_set_sprite_theme(app, NULL) == TKUI_OK);
}
#endif

/**
 * @brief Checks theme factories, active palettes and sprites, high contrast, and SDL status.
 * @return Zero on success; one on failure, resources are released before counting.
 */
int main(void)
{
    size_t live = tkui_test_live_allocations();
    tkui_app *app;
    before_app();
    CHECK(tkui_app_set_sprite_theme(NULL, NULL) == TKUI_ERROR_ARGUMENT);
    app = tkui_app_create();
    CHECK(app);
    if (app)
    {
        tkui_system_preferences preferences;
        tkui_theme expected, actual, previous = app->state.effective_theme;
        SDL_Thread *thread;
        CHECK(tkui_sdl_preferences_read(&preferences) == TKUI_SDL_OK);
        CHECK(app->state.theme_preset == TKUI_THEME_BLUE);
        CHECK(app->state.theme_mode == TKUI_THEME_MODE_SYSTEM);
        tkui_test_fail_allocations_after(0);
        presets(preferences.dark);
        tkui_theme_system(&actual);
        if (preferences.dark)
        {
            tkui_theme_dark(&expected);
        }
        else
        {
            tkui_theme_light(&expected);
        }
        CHECK(tkui_core_themes_equal(&actual, &expected));
        preferences.high_contrast = 1;
        tkui_theme_light(&expected);
        CHECK(tkui_system_effective_theme(&expected, &preferences, &expected) == TKUI_OK);
        tkui_theme_high_contrast(&actual);
        CHECK(tkui_core_themes_equal(&actual, &expected));
        tkui_test_reset_allocations();
        CHECK(tkui_core_themes_equal(&previous, &app->state.effective_theme));
        /* Change only the test state, so that the result does not depend on the OS customization. */
        app->state.effective_theme = expected;
        app->state.high_contrast = 1;
        {
            int high_contrast = 0;
            actual = tkui_app_effective_theme(app, &high_contrast);
            CHECK(high_contrast && tkui_core_themes_equal(&actual, &expected));
            actual = tkui_app_effective_theme(app, NULL);
            CHECK(tkui_core_themes_equal(&actual, &expected));
        }
        thread = SDL_CreateThread(worker, "explicit theme", app);
        CHECK(thread);
        if (thread)
        {
            SDL_WaitThread(thread, NULL);
        }
        CHECK(tkui_sdl_check_thread() == TKUI_SDL_OK);
#ifdef TACTIK_SDL_APP_TEXT
        sprite_themes(app);
        builtin_sprite_themes(app);
        preset_caption_pixels(app, TKUI_BUTTON);
        preset_caption_pixels(app, TKUI_EDIT_LINE);
        preset_caption_pixels(app, TKUI_COMBO_BOX);
        preset_caption_pixels(app, TKUI_NUMBER_BOX);
#else
        {
            const tkui_sprite_theme sprites = { 0 };
            CHECK(tkui_app_set_sprite_theme(app, &sprites) == TKUI_ERROR_UNSUPPORTED);
            CHECK(tkui_app_load_sprite_theme_file_utf8(app, "atlas.png", "atlas.txt") ==
                  TKUI_ERROR_UNSUPPORTED);
            CHECK(tkui_app_set_sprite_theme(app, NULL) == TKUI_OK);
        }
#endif
        tkui_app_destroy(app);
    }
    CHECK(tkui_sdl_check_thread() == TKUI_SDL_NOT_INITIALIZED);
    CHECK(tkui_test_live_allocations() == live);
    return failures ? 1 : 0;
}
