/** @file test_sdl_picker_view.c @brief CPU-independent pickers, clipping, glyph and transitions. */
/* Optional PPM capture uses the standard C99 CRT without platform features. */
#define _CRT_SECURE_NO_WARNINGS
#include "../../src/platform/tkui_sdl_picker_view.h"
#include "../../src/platform/tkui_sdl_app_text_internal.h"
#include "../tkui_test_hooks.h"
#include <tactik/core/tkui_system.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <limits.h>

/** @brief The size of the test framebuffer with the high reference string. */
enum
{
    WIDTH = 320,
    HEIGHT = 240,
    PIXELS = WIDTH * HEIGHT
};

/** @brief The number of violations independent of NDEBUG. */
static int failures;

/**
 * @brief Logs the violation with a line number.
 * @param valid A non-zero value indicates a successful verification.
 * @param line A positive test line number.
 * @return Returns nothing; if broken increases failures.
 */
static void check(int valid, int line)
{
    if (!valid)
    {
        fprintf(stderr, "Picker view: %d\n", line);
        ++failures;
    }
}

/** @brief Calculates the tested expression once. */
#define CHECK(value) check(!!(value), __LINE__)

/**
 * @brief Creates parameters without binding to the system locale or window.
 * @param theme Mandatory output of light theme.
 * @param style Requires blank style output.
 * @param path The borrowed path of the test font, not NULL.
 * @return Parameters that borrow the output structure before returning create.
 */
static tkui_sdl_picker_options options(tkui_theme *theme, tkui_style *style, const char *path)
{
    tkui_sdl_picker_options config = { 0 };
    tkui_theme_light(theme);
    memset(style, 0, sizeof(*style));
    config.theme = theme;
    config.style = style;
    config.text = "AgЙру & 29.02.2024";
    config.path = path;
    config.bounds = (tkui_core_rect){ 5, 4, WIDTH - 5, 44 };
    config.scale = 1;
    config.enabled = config.has_value = 1;
    return config;
}

/**
 * @brief Initializes the surface without changing the pixels.
 * @param pixels Borrowed array PIXELS, not NULL.
 * @param clip The physical cut-off area by value.
 * @return Surface with opaque alpha; pixels remain with the caller.
 */
static tkui_raster_surface surface_for(uint32_t *pixels, tkui_core_rect clip)
{
    tkui_raster_surface surface = { 0 };
    surface.pixels = pixels;
    surface.width = WIDTH;
    surface.height = HEIGHT;
    surface.stride_pixels = WIDTH;
    surface.alpha = 0xff000000u;
    surface.clip = clip;
    return surface;
}

/**
 * @brief Draws the frame without allocations and controls the invariance of the surface settings.
 * @param view Borrowed ready snapshot, not NULL.
 * @param pixels Borrowed array PIXELS, not NULL.
 * @param clip Physical dirty area by value.
 * @param now The monotonous transition time in milliseconds.
 * @return Returns nothing; errors are logged in failures.
 */
static void draw(tkui_sdl_picker_view *view, uint32_t *pixels, tkui_core_rect clip, uint32_t now)
{
    tkui_raster_surface surface = surface_for(pixels, clip), previous = surface;
    tkui_test_fail_allocations_after(0);
    CHECK(tkui_sdl_picker_view_draw(view, &surface, now, 1) == TKUI_OK);
    tkui_test_reset_allocations();
    CHECK(!memcmp(&surface, &previous, sizeof(surface)));
}

/**
 * @brief Retrieves all creation failures and checks the copying of the source strings/styles.
 * @param path The borrowed path of the test font, not NULL.
 * @param full The borrowed PIXELS array of the source frame, not NULL.
 * @param reference Borrowed independent array of PIXELS for the frame after the caller is changed.
 * @return Returns nothing; partial resources are not left on each failed request.
 */
static void ownership_cases(const char *path, uint32_t *full, uint32_t *reference)
{
    tkui_theme theme;
    tkui_style style;
    tkui_sdl_picker_options config = options(&theme, &style, path);
    tkui_sdl_picker_view *view = NULL;
    size_t baseline = tkui_test_live_allocations(), attempt;
    int width, height;
    char text[] = "AgЙру & 29.02.2024";
    tkui_core_rect whole = { 0, 0, WIDTH, HEIGHT };
    int index;
    config.text = text;
    for (attempt = 0; attempt < 10000; ++attempt)
    {
        tkui_status status;
        tkui_test_fail_allocations_after(attempt);
        status = tkui_sdl_picker_view_create(&config, &view);
        tkui_test_reset_allocations();
        if (status == TKUI_OK)
        {
            break;
        }
        CHECK(status == TKUI_ERROR_MEMORY && !view);
        CHECK(tkui_test_live_allocations() == baseline);
    }
    CHECK(view && attempt < 10000);
    if (view)
    {
        CHECK(tkui_sdl_picker_view_metrics(view, &width, &height) == TKUI_OK);
        CHECK(width >= 160 && height >= theme.control_height);
        for (index = 0; index < PIXELS; ++index)
        {
            full[index] = reference[index] = 0xffffffffu;
        }
        draw(view, full, whole, 0);
        memset(text, 0, sizeof(text));
        memset(&theme, 0, sizeof(theme));
        memset(&style, 0, sizeof(style));
        draw(view, reference, whole, 0);
        CHECK(!memcmp(full, reference, PIXELS * sizeof(*full)));
    }
    tkui_sdl_picker_view_destroy(view);
    CHECK(tkui_test_live_allocations() == baseline);
}

/**
 * @brief Checks palettes, focus, DPI, styles, disabled/HC and full/partial drawing.
 * @param path The borrowed path of the test font, not NULL.
 * @param full Borrowed array PIXELS for full image, not NULL.
 * @param dirty Borrowing independent array PIXELS for partial drawing, not NULL.
 * @return Returns nothing; each frame is drawn after the caller source data is cleaned.
 */
static void paint_cases(const char *path, uint32_t *full, uint32_t *dirty)
{
    tkui_core_rect whole = { 0, 0, WIDTH, HEIGHT }, clip = { 21, 12, 210, 32 };
    int preset, mode, variant, scale, index;
    for (preset = 0; preset < TKUI_THEME_PRESET_COUNT; ++preset)
    {
        for (mode = TKUI_THEME_MODE_LIGHT; mode <= TKUI_THEME_MODE_DARK; ++mode)
        {
            for (variant = 0; variant < 5; ++variant)
            {
                for (scale = 0; scale < 3; ++scale)
                {
                    tkui_theme theme;
                    tkui_style style;
                    tkui_sdl_picker_options config = options(&theme, &style, path);
                    tkui_sdl_picker_view *view = NULL;
                    char text[] = "AgЙру & 29.02.2024";
                    CHECK(tkui_theme_resolve_preset(
                              &theme, (tkui_theme_preset)preset, (tkui_theme_mode)mode, 0) ==
                          TKUI_OK);
                    config.scale = scale == 0 ? 1.0f : scale == 1 ? 1.25f : 2.0f;
                    config.enabled = variant != 1;
                    config.has_value = variant != 2;
                    config.open = variant == 3;
                    config.text = text;
                    style.override_mask = TKUI_STYLE_BACKGROUND | TKUI_STYLE_TEXT |
                                          TKUI_STYLE_BORDER | TKUI_STYLE_RADIUS |
                                          TKUI_STYLE_PADDING;
                    style.background = 0x123456;
                    style.text = 0xffffff;
                    style.border = 0xabcdef;
                    style.radius = 12;
                    style.padding = 30;
                    if (variant == 4)
                    {
                        tkui_system_preferences preferences;
                        tkui_theme effective;
                        tkui_system_preferences_init(&preferences);
                        preferences.high_contrast = 1;
                        preferences.window = 0;
                        preferences.text = 0xffffff;
                        preferences.highlight = 0xffff00;
                        preferences.highlight_text = 0;
                        CHECK(tkui_system_effective_theme(&theme, &preferences, &effective) ==
                              TKUI_OK);
                        theme = effective;
                        config.high_contrast = 1;
                    }
                    CHECK(tkui_sdl_picker_view_create(&config, &view) == TKUI_OK);
                    if (!view)
                    {
                        continue;
                    }
                    /* Once created, the source data is no longer needed, including the UTF-8 string. */
                    memset(text, 0, sizeof(text));
                    memset(&theme, 0, sizeof(theme));
                    memset(&style, 0, sizeof(style));
                    tkui_sdl_picker_view_motion(view, 1, 1, 1, 0);
                    for (index = 0; index < PIXELS; ++index)
                    {
                        full[index] = dirty[index] = 0xff445566u;
                    }
                    draw(view, full, whole, 60);
                    draw(view, dirty, clip, 60);
                    for (index = 0; index < PIXELS; ++index)
                    {
                        int x = index % WIDTH, y = index / WIDTH;
                        int inside =
                            x >= clip.left && x < clip.right && y >= clip.top && y < clip.bottom;
                        CHECK(dirty[index] == (inside ? full[index] : 0xff445566u));
                        if (x < config.bounds.left || x >= config.bounds.right ||
                            y < config.bounds.top || y >= config.bounds.bottom)
                        {
                            CHECK(full[index] == 0xff445566u);
                        }
                    }
                    tkui_sdl_picker_view_destroy(view);
                }
            }
        }
    }
}

/**
 * @brief Compares all compact text with an independent superscript, including the exponent parts.
 * @param path The borrowed path of the test font, not NULL.
 * @param full Borrowed PIXELS array for compact drawing, not NULL.
 * @param reference Borrowed independent array PIXELS of the reference, not NULL.
 * @return Returns nothing; the comparison does not use the truncated compact text as a sample.
 */
static void glyph_cases(const char *path, uint32_t *full, uint32_t *reference)
{
    tkui_core_rect whole = { 0, 0, WIDTH, HEIGHT };
    int size, alignment, padding, index;
    for (size = 12; size <= 22; size += 10)
    {
        for (alignment = TKUI_TEXT_ALIGN_LEFT; alignment <= TKUI_TEXT_ALIGN_RIGHT; ++alignment)
        {
            for (padding = 0; padding <= 25; padding += 25)
            {
                tkui_theme theme;
                tkui_style style;
                tkui_sdl_picker_options config = options(&theme, &style, path);
                tkui_sdl_picker_view *view = NULL;
                tkui_label_model *model = NULL;
                tkui_caption_view *caption = NULL;
                tkui_text_font *font = NULL;
                tkui_raster_surface surface;
                tkui_core_rect tall;
                int width, height, x, y, shift;
                style.override_mask = TKUI_STYLE_BACKGROUND | TKUI_STYLE_TEXT | TKUI_STYLE_BORDER |
                                      TKUI_STYLE_RADIUS | TKUI_STYLE_PADDING | TKUI_STYLE_FONT_SIZE;
                style.background = style.border = 0xffffff;
                style.text = 0;
                style.radius = 0;
                style.padding = padding;
                style.font_size = size;
                config.text = "AgЙру";
                config.alignment = (tkui_text_alignment)alignment;
                CHECK(tkui_sdl_app_font_open(NULL, &theme, &style, 1, 0, path, 0, &font) ==
                      TKUI_OK);
                CHECK(tkui_label_model_create(config.text, &model) == TKUI_OK);
                CHECK(tkui_caption_view_create(model, font, &caption) == TKUI_OK);
                CHECK(tkui_caption_view_measure(caption, &width, &height) == TKUI_OK);
                config.bounds.bottom = config.bounds.top + height + 2;
                CHECK(tkui_sdl_picker_view_create(&config, &view) == TKUI_OK);
                tall = config.bounds;
                tall.right -= 28;
                tall.top += 80;
                tall.bottom += 160;
                shift = 120;
                CHECK(tkui_caption_view_prepare(
                          caption, &tall, padding, 0, (tkui_text_alignment)alignment) == TKUI_OK);
                for (index = 0; index < PIXELS; ++index)
                {
                    full[index] = reference[index] = 0xffffffffu;
                }
                surface = surface_for(reference, whole);
                CHECK(tkui_caption_view_draw(caption, &surface, 0) == TKUI_OK);
                /* Focus contour excluded: only text is compared, the arrow is to the right of tall. */
                surface = surface_for(full, whole);
                CHECK(tkui_sdl_picker_view_draw(view, &surface, 0, 0) == TKUI_OK);
                for (y = tall.top; y < tall.bottom; ++y)
                {
                    for (x = tall.left; x < tall.right; ++x)
                    {
                        int compact_y = y - shift;
                        CHECK(reference[y * WIDTH + x] ==
                              (compact_y >= config.bounds.top && compact_y < config.bounds.bottom
                                   ? full[compact_y * WIDTH + x]
                                   : 0xffffffffu));
                    }
                }
                tkui_caption_view_destroy(caption);
                tkui_label_model_destroy(model);
                tkui_text_font_destroy(font);
                tkui_sdl_picker_view_destroy(view);
            }
        }
    }
}

/**
 * @brief Checks for transition continuity, channel copying, disabled/HC and empty bounds.
 * @param path The borrowed path of the test font, not NULL.
 * @param full Borrowed array PIXELS, not NULL.
 * @param reference Borrowed independent array PIXELS, not NULL.
 * @return Returns nothing; completed and forbidden transitions do not require frames.
 */
static void motion_cases(const char *path, uint32_t *full, uint32_t *reference)
{
    tkui_theme theme;
    tkui_style style;
    tkui_sdl_picker_options config = options(&theme, &style, path);
    tkui_sdl_picker_view *view = NULL, *copy = NULL;
    tkui_core_rect whole = { 0, 0, WIDTH, HEIGHT };
    int index;
    CHECK(tkui_sdl_picker_view_create(&config, &view) == TKUI_OK);
    CHECK(tkui_sdl_picker_view_create(&config, &copy) == TKUI_OK);
    CHECK(tkui_sdl_picker_view_motion(view, 1, 1, 1, 0));
    for (index = 0; index < PIXELS; ++index)
    {
        full[index] = reference[index] = 0xffffffffu;
    }
    draw(view, full, whole, 30);
    CHECK(tkui_sdl_picker_view_motion(view, 0, 0, 1, 30));
    draw(view, reference, whole, 30);
    CHECK(!memcmp(full, reference, PIXELS * sizeof(*full)));
    tkui_sdl_picker_view_copy_motion(copy, view);
    for (index = 0; index < PIXELS; ++index)
    {
        reference[index] = 0xffffffffu;
    }
    draw(copy, reference, whole, 30);
    CHECK(!memcmp(full, reference, PIXELS * sizeof(*full)));
    CHECK(!tkui_sdl_picker_view_motion(view, 0, 0, 1, 150));
    CHECK(tkui_sdl_picker_view_motion(view, 1, 1, 1, 151));
    tkui_sdl_picker_view_enabled(view, 0);
    CHECK(!tkui_sdl_picker_view_motion(view, 1, 1, 1, 160));
    tkui_sdl_picker_view_enabled(view, 1);
    CHECK(!tkui_sdl_picker_view_motion(view, 1, 1, 0, 170));
    tkui_sdl_picker_view_destroy(view);
    tkui_sdl_picker_view_destroy(copy);
    config.high_contrast = 1;
    CHECK(tkui_sdl_picker_view_create(&config, &view) == TKUI_OK);
    CHECK(!tkui_sdl_picker_view_motion(view, 1, 1, 1, 0));
    tkui_sdl_picker_view_destroy(view);
    config.high_contrast = 0;
    config.bounds.right = config.bounds.left;
    CHECK(tkui_sdl_picker_view_create(&config, &view) == TKUI_OK);
    CHECK(!tkui_sdl_picker_view_motion(view, 1, 1, 1, 0));
    draw(view, full, whole, 0);
    tkui_sdl_picker_view_destroy(view);
}

/**
 * @brief Compares the unallocated unfolding with independent frames create(open=0/1).
 * @param path The borrowed path of the fixed font, not NULL.
 * @param full Borrowing PIXELS array of the variable field, not NULL.
 * @param reference Borrowed independent array PIXELS of the reference, not NULL.
 * @return Returns nothing; arrow and color changes immediately, font/geometry is preserved.
 */
static void open_cases(const char *path, uint32_t *full, uint32_t *reference)
{
    tkui_theme theme;
    tkui_style style;
    tkui_sdl_picker_options config = options(&theme, &style, path);
    tkui_sdl_picker_view *view = NULL, *opened = NULL, *closed = NULL;
    tkui_core_rect whole = { 0, 0, WIDTH, HEIGHT };
    tkui_raster_surface target = surface_for(full, whole);
    tkui_raster_surface sample = surface_for(reference, whole);
    size_t live;
    int index, width, height, expected_width, expected_height;
    CHECK(tkui_sdl_picker_view_create(&config, &view) == TKUI_OK);
    CHECK(tkui_sdl_picker_view_create(&config, &closed) == TKUI_OK);
    config.open = 1;
    CHECK(tkui_sdl_picker_view_create(&config, &opened) == TKUI_OK);
    if (view && opened && closed)
    {
        CHECK(tkui_sdl_picker_view_metrics(view, &expected_width, &expected_height) == TKUI_OK);
        live = tkui_test_live_allocations();
        tkui_test_fail_allocations_after(0);
        tkui_sdl_picker_view_open(NULL, 1);
        tkui_sdl_picker_view_open(view, 7);
        for (index = 0; index < PIXELS; ++index)
        {
            full[index] = reference[index] = 0xffffffffu;
        }
        CHECK(tkui_sdl_picker_view_draw(view, &target, 0, 1) == TKUI_OK);
        CHECK(tkui_sdl_picker_view_draw(opened, &sample, 0, 1) == TKUI_OK);
        CHECK(!memcmp(full, reference, PIXELS * sizeof(*full)));
        for (index = 0; index < PIXELS; ++index)
        {
            reference[index] = 0xffffffffu;
        }
        CHECK(tkui_sdl_picker_view_draw(closed, &sample, 0, 1) == TKUI_OK);
        CHECK(memcmp(full, reference, PIXELS * sizeof(*full)) != 0);
        tkui_sdl_picker_view_open(view, 0);
        for (index = 0; index < PIXELS; ++index)
        {
            full[index] = 0xffffffffu;
        }
        CHECK(tkui_sdl_picker_view_draw(view, &target, 0, 1) == TKUI_OK);
        CHECK(!memcmp(full, reference, PIXELS * sizeof(*full)));
        CHECK(tkui_sdl_picker_view_metrics(view, &width, &height) == TKUI_OK);
        CHECK(width == expected_width && height == expected_height);
        CHECK(tkui_test_live_allocations() == live);
        tkui_test_reset_allocations();
    }
    tkui_sdl_picker_view_destroy(view);
    tkui_sdl_picker_view_destroy(opened);
    tkui_sdl_picker_view_destroy(closed);
}

/**
 * @brief Checks for compact widths, empty area, and deviation of extreme arguments.
 * @param path The borrowed path of the test font, not NULL.
 * @param pixels Borrowed array PIXELS, not NULL.
 * @return Returns nothing; false calls do not publish the snapshot or change the metric output.
 */
static void argument_cases(const char *path, uint32_t *pixels)
{
    tkui_theme theme;
    tkui_style style;
    tkui_sdl_picker_options config = options(&theme, &style, path), saved = config;
    tkui_sdl_picker_view *view = NULL;
    tkui_core_rect whole = { 0, 0, WIDTH, HEIGHT };
    int width, height = 17;
    for (width = 0; width <= 80; ++width)
    {
        config.bounds.right = config.bounds.left + width;
        CHECK(tkui_sdl_picker_view_create(&config, &view) == TKUI_OK);
        draw(view, pixels, whole, 0);
        tkui_sdl_picker_view_destroy(view);
    }
    config = saved;
    CHECK(tkui_sdl_picker_view_create(NULL, &view) == TKUI_ERROR_ARGUMENT && !view);
    CHECK(tkui_sdl_picker_view_create(&config, NULL) == TKUI_ERROR_ARGUMENT);
    config.text = "\xff";
    CHECK(tkui_sdl_picker_view_create(&config, &view) == TKUI_ERROR_ARGUMENT && !view);
    config = saved;
    config.scale = 0;
    CHECK(tkui_sdl_picker_view_create(&config, &view) == TKUI_ERROR_ARGUMENT && !view);
    config = saved;
    config.face = -1;
    CHECK(tkui_sdl_picker_view_create(&config, &view) == TKUI_ERROR_ARGUMENT && !view);
    config = saved;
    config.bounds.left = INT_MIN;
    config.bounds.right = INT_MAX;
    CHECK(tkui_sdl_picker_view_create(&config, &view) == TKUI_ERROR_ARGUMENT && !view);
    config.bounds.left = INT_MAX - 20;
    config.bounds.right = INT_MAX;
    config.bounds.top = INT_MIN;
    config.bounds.bottom = INT_MIN + 40;
    CHECK(tkui_sdl_picker_view_create(&config, &view) == TKUI_OK);
    draw(view, pixels, whole, 0);
    tkui_sdl_picker_view_destroy(view);
    CHECK(tkui_sdl_picker_view_metrics(NULL, &width, &height) == TKUI_ERROR_ARGUMENT &&
          height == 17);
    tkui_sdl_picker_view_enabled(NULL, 1);
    tkui_sdl_picker_view_copy_motion(NULL, NULL);
    CHECK(!tkui_sdl_picker_view_motion(NULL, 1, 1, 1, 0));
    CHECK(tkui_sdl_picker_view_draw(NULL, NULL, 0, 0) == TKUI_ERROR_ARGUMENT);
    tkui_sdl_picker_view_destroy(NULL);
}

/**
 * @brief Stores four field states for visual inspection of the CPU renderer.
 * @param path The borrowed path of the test font, not NULL.
 * @param pixels Borrowing PIXELS array, not NULL; contents are replaced.
 * @return Returns nothing; without the TACTIK_PICKER_CAPTURE variable, no file is created.
 */
static void capture(const char *path, uint32_t *pixels)
{
    const char *destination = getenv("TACTIK_PICKER_CAPTURE");
    tkui_core_rect whole = { 0, 0, WIDTH, HEIGHT };
    FILE *file;
    int row, index;
    if (!destination)
    {
        return;
    }
    for (index = 0; index < PIXELS; ++index)
    {
        pixels[index] = 0xffeeeeeeu;
    }
    for (row = 0; row < 4; ++row)
    {
        tkui_theme theme;
        tkui_style style;
        tkui_sdl_picker_options config = options(&theme, &style, path);
        tkui_sdl_picker_view *view = NULL;
        config.bounds.top += row * 52;
        config.bounds.bottom += row * 52;
        config.enabled = row != 2;
        config.has_value = row != 0;
        config.open = row == 3;
        if (row >= 2)
        {
            tkui_theme_dark(&theme);
        }
        CHECK(tkui_sdl_picker_view_create(&config, &view) == TKUI_OK);
        if (view)
        {
            draw(view, pixels, whole, 0);
            tkui_sdl_picker_view_destroy(view);
        }
    }
    file = fopen(destination, "wb");
    CHECK(file);
    if (file)
    {
        fprintf(file, "P6\n%d %d\n255\n", WIDTH, HEIGHT);
        for (index = 0; index < PIXELS; ++index)
        {
            unsigned char rgb[3];
            rgb[0] = (unsigned char)(pixels[index] >> 16);
            rgb[1] = (unsigned char)(pixels[index] >> 8);
            rgb[2] = (unsigned char)pixels[index];
            CHECK(fwrite(rgb, sizeof(rgb), 1, file) == 1);
        }
        CHECK(fclose(file) == 0);
    }
}

/**
 * @brief Runs CPU array checks without windows and monitors the balance of its own resources.
 * @param argc The program name and the required path of the font fixture.
 * @param argv Borrowing CRT arguments, not NULL.
 * @return Zero for success, one for failure, 2 for test memory failure/error.
 */
int main(int argc, char **argv)
{
    uint32_t *full, *reference;
    size_t baseline = tkui_test_live_allocations();
    if (argc != 2)
    {
        return 2;
    }
    full = (uint32_t *)malloc(PIXELS * sizeof(*full));
    reference = (uint32_t *)malloc(PIXELS * sizeof(*reference));
    if (!full || !reference)
    {
        free(full);
        free(reference);
        return 2;
    }
    ownership_cases(argv[1], full, reference);
    paint_cases(argv[1], full, reference);
    glyph_cases(argv[1], full, reference);
    motion_cases(argv[1], full, reference);
    open_cases(argv[1], full, reference);
    argument_cases(argv[1], full);
    capture(argv[1], full);
    CHECK(tkui_test_live_allocations() == baseline);
    free(full);
    free(reference);
    return failures ? 1 : 0;
}
