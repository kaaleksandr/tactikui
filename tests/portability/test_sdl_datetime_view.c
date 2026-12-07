/** @file test_sdl_datetime_view.c @brief Independence, staging, clip and status list panel. */
#define _CRT_SECURE_NO_WARNINGS
#include "../../src/platform/tkui_sdl_datetime_view.h"
#include "../tkui_test_hooks.h"
#include <tactik/core/tkui_system.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <limits.h>

/** @brief The framebuffer is high enough for a natural panel of normal font. */
enum
{
    WIDTH = 420,
    HEIGHT = 260,
    PIXELS = WIDTH * HEIGHT
};

/** @brief Independent of NDEBUG violation counter. */
static int failures;

/**
 * @brief Logs one violation with a row number.
 * @param valid A non-zero value indicates a successful verification.
 * @param line The test line number.
 * @return Returns nothing; if broken increases failures.
 */
static void check(int valid, int line)
{
    if (!valid)
    {
        fprintf(stderr, "Datetime view %d\n", line);
        ++failures;
    }
}

/** @brief Calculates the tested expression exactly once. */
#define CHECK(value) check(!!(value), __LINE__)

/**
 * @brief Prepares a small borrowed list for independent renderer testing.
 * @param lists Mandatory output of the three-band working time model.
 * @param items Mandatory output of three elements alive before returning create view.
 * @return Returns nothing; all captions are static, lists do not own them.
 */
static void fixture_lists(tkui_sdl_datetime_lists *lists, tkui_combo_item items[3])
{
    int index;
    static const char *texts[3] = { "AgЙру 12", "59", "PM" };
    memset(lists, 0, sizeof(*lists));
    memset(items, 0, sizeof(tkui_combo_item) * 3);
    lists->kind = TKUI_TIME_PICKER;
    lists->count = 3;
    for (index = 0; index < 3; ++index)
    {
        items[index].text = (char *)texts[index];
        lists->fields[index].items = &items[index];
        lists->fields[index].count = lists->fields[index].capacity = 1;
        lists->order[index] = index;
    }
}

/**
 * @brief Creates the parameters of the theme and the incomplete borrowed list.
 * @param theme Mandatory output of light theme.
 * @param style Requires blank style output.
 * @param lists The borrowed ready list before create is not NULL.
 * @param path The borrowed path to the font fixture, not NULL.
 * @return Create parameters, borrowing inputs only until create returns.
 */
static tkui_sdl_datetime_view_options options(tkui_theme *theme,
                                              tkui_style *style,
                                              const tkui_sdl_datetime_lists *lists,
                                              const char *path)
{
    tkui_sdl_datetime_view_options result = { 0 };
    tkui_theme_light(theme);
    memset(style, 0, sizeof(*style));
    result.theme = theme;
    result.style = style;
    result.lists = lists;
    result.path = path;
    result.scale = 1;
    result.animate = 1;
    return result;
}

/**
 * @brief Draws a ready frame with forbidden own allocations.
 * @param view Live snapshot, not NULL.
 * @param pixels The PIXELS array, borrowed only until return.
 * @param clip Physical area of partial redrawing.
 * @param now Monotonic milliseconds modulo uint32_t.
 * @return Returns nothing; the renderer must preserve the framebuffer parameters.
 */
static void draw(tkui_sdl_datetime_view *view, uint32_t *pixels, tkui_core_rect clip, uint32_t now)
{
    tkui_raster_surface surface = { 0 }, previous;
    surface.pixels = pixels;
    surface.width = WIDTH;
    surface.height = HEIGHT;
    surface.stride_pixels = WIDTH;
    surface.alpha = 0xff000000u;
    surface.clip = clip;
    previous = surface;
    tkui_test_fail_allocations_after(0);
    CHECK(tkui_sdl_datetime_view_draw(view, &surface, now) == TKUI_OK);
    tkui_test_reset_allocations();
    CHECK(!memcmp(&surface, &previous, sizeof(surface)));
}

/**
 * @brief Fills two independent frames with the same contrast background.
 * @param first Required array PIXELS.
 * @param second A mandatory non-intersecting array of PIXELS.
 * @return Returns nothing; sentinel allows you to detect drawing outside the clip.
 */
static void clear(uint32_t *first, uint32_t *second)
{
    int index;
    for (index = 0; index < PIXELS; ++index)
    {
        first[index] = second[index] = 0xff668899u;
    }
}

/**
 * @brief Checks all create failures and caller independence, including the font path.
 * @param path Borrowed fixture path, not NULL.
 * @param first Required PIXELS array for the source image.
 * @param second Required independent PIXELS array for comparison.
 * @return Nothing returns; every refusal must free all its own resources.
 */
static void ownership(const char *path, uint32_t *first, uint32_t *second)
{
    tkui_sdl_datetime_lists lists;
    tkui_combo_item items[3];
    tkui_theme theme;
    tkui_style style;
    tkui_sdl_datetime_view_options config;
    tkui_sdl_datetime_view *view = NULL;
    tkui_core_rect whole = { 0, 0, WIDTH, HEIGHT };
    char font_path[4096], value[] = "AgЙру";
    size_t baseline = tkui_test_live_allocations(), attempt;
    int width, height;
    fixture_lists(&lists, items);
    CHECK(strlen(path) < sizeof(font_path));
    if (strlen(path) >= sizeof(font_path))
    {
        return;
    }
    strcpy(font_path, path);
    items[0].text = value;
    config = options(&theme, &style, &lists, font_path);
    for (attempt = 0; attempt < 4096; ++attempt)
    {
        tkui_status status;
        tkui_test_fail_allocations_after(attempt);
        status = tkui_sdl_datetime_view_create(&config, &view);
        tkui_test_reset_allocations();
        if (status == TKUI_OK)
        {
            break;
        }
        CHECK(status == TKUI_ERROR_MEMORY && !view);
        CHECK(tkui_test_live_allocations() == baseline);
    }
    CHECK(view && attempt < 4096);
    if (view)
    {
        CHECK(tkui_sdl_datetime_view_metrics(view, &width, &height) == TKUI_OK);
        CHECK(width >= 320 && height > theme.control_height * 2);
        CHECK(tkui_sdl_datetime_view_prepare(view, WIDTH, HEIGHT) == TKUI_OK);
        clear(first, second);
        draw(view, first, whole, 0);
        memset(value, 0, sizeof(value));
        memset(font_path, 0, sizeof(font_path));
        memset(&theme, 0, sizeof(theme));
        memset(&style, 0, sizeof(style));
        memset(&lists, 0, sizeof(lists));
        memset(items, 0, sizeof(items));
        draw(view, second, whole, 0);
        CHECK(!memcmp(first, second, PIXELS * sizeof(*first)));
        CHECK(tkui_sdl_datetime_view_prepare(view, WIDTH - 1, HEIGHT - 1) == TKUI_OK);
        CHECK(tkui_sdl_datetime_view_prepare(view, WIDTH, HEIGHT) == TKUI_OK);
        clear(first, second);
        draw(view, first, whole, 0);
        draw(view, second, whole, 0);
        CHECK(!memcmp(first, second, PIXELS * sizeof(*first)));
    }
    tkui_sdl_datetime_view_destroy(view);
    CHECK(tkui_test_live_allocations() == baseline);
}

/**
 * @brief Checks atomic resize, including geometry/frame saving after each OOM.
 * @param path Borrowed fixture path, not NULL.
 * @param first The required PIXELS array of the reference drawing.
 * @param second Required independent PIXELS array for comparison.
 * @return Returns nothing; resize and hit test should not allocate memory.
 */
static void staging(const char *path, uint32_t *first, uint32_t *second)
{
    tkui_sdl_datetime_lists lists;
    tkui_combo_item items[3];
    tkui_theme theme;
    tkui_style style;
    tkui_sdl_datetime_view_options config;
    tkui_sdl_datetime_view *view = NULL;
    tkui_core_rect whole = { 0, 0, WIDTH, HEIGHT }, original, actual;
    size_t attempt, baseline;
    fixture_lists(&lists, items);
    config = options(&theme, &style, &lists, path);
    CHECK(tkui_sdl_datetime_view_create(&config, &view) == TKUI_OK);
    if (!view)
    {
        return;
    }
    CHECK(tkui_sdl_datetime_view_prepare(view, WIDTH, HEIGHT) == TKUI_OK);
    CHECK(tkui_sdl_datetime_view_rect(view, 0, &original));
    clear(first, second);
    draw(view, first, whole, 0);
    baseline = tkui_test_live_allocations();
    for (attempt = 0; attempt < 4096; ++attempt)
    {
        tkui_status status;
        tkui_test_fail_allocations_after(attempt);
        status = tkui_sdl_datetime_view_prepare(view, WIDTH - 37, HEIGHT - 29);
        tkui_test_reset_allocations();
        if (status == TKUI_OK)
        {
            break;
        }
        CHECK(status == TKUI_ERROR_MEMORY);
        CHECK(tkui_test_live_allocations() == baseline);
        CHECK(tkui_sdl_datetime_view_rect(view, 0, &actual));
        CHECK(!memcmp(&original, &actual, sizeof(actual)));
        memset(second, 0x99, PIXELS * sizeof(*second));
        /* Rounded corners preserve the caller background, so restore it before comparing. */
        {
            int index;
            for (index = 0; index < PIXELS; ++index)
            {
                second[index] = 0xff668899u;
            }
        }
        draw(view, second, whole, 0);
        CHECK(!memcmp(first, second, PIXELS * sizeof(*first)));
    }
    CHECK(attempt < 4096);
    tkui_test_fail_allocations_after(0);
    CHECK(tkui_sdl_datetime_view_prepare(view, WIDTH - 37, HEIGHT - 29) == TKUI_OK);
    CHECK(tkui_sdl_datetime_view_hit(view, 0, 0) == -1);
    tkui_test_reset_allocations();
    tkui_sdl_datetime_view_destroy(view);
}

/**
 * @brief Checks palettes, DPI, style, HC, hidden fields and dirty/full match of drawing.
 * @param path Borrowed fixture path, not NULL.
 * @param first Required array PIXELS of full image.
 * @param second Required independent PIXELS array of partial image.
 * @return Returns nothing; the text uses the already tested picker/caption paths.
 */
static void paint(const char *path, uint32_t *first, uint32_t *second)
{
    tkui_core_rect whole = { 0, 0, WIDTH, HEIGHT }, clip = { 19, 17, WIDTH - 19, HEIGHT - 31 };
    int preset, mode, variant;
    for (preset = 0; preset < TKUI_THEME_PRESET_COUNT; ++preset)
    {
        for (mode = TKUI_THEME_MODE_LIGHT; mode <= TKUI_THEME_MODE_DARK; ++mode)
        {
            for (variant = 0; variant < 4; ++variant)
            {
                tkui_sdl_datetime_lists lists;
                tkui_combo_item items[3];
                tkui_theme theme;
                tkui_style style;
                tkui_sdl_datetime_view_options config;
                tkui_sdl_datetime_view *view = NULL;
                int index;
                fixture_lists(&lists, items);
                config = options(&theme, &style, &lists, path);
                CHECK(tkui_theme_resolve_preset(
                          &theme, (tkui_theme_preset)preset, (tkui_theme_mode)mode, 0) == TKUI_OK);
                config.scale = variant == 0 ? 1 : variant == 1 ? 1.25f : 2;
                if (variant)
                {
                    style.override_mask = TKUI_STYLE_BACKGROUND | TKUI_STYLE_TEXT |
                                          TKUI_STYLE_BORDER | TKUI_STYLE_RADIUS |
                                          TKUI_STYLE_PADDING | TKUI_STYLE_FONT_SIZE;
                    style.background = 0x123456;
                    style.text = 0xffffff;
                    style.border = 0xaabbcc;
                    style.radius = 9;
                    style.padding = 19;
                    style.font_size = 18;
                }
                if (variant == 2)
                {
                    lists.kind = TKUI_DATE_PICKER;
                    lists.count = 2;
                    lists.order[0] = 1;
                    lists.order[1] = 0;
                }
                if (variant == 3)
                {
                    tkui_system_preferences preferences;
                    tkui_theme effective;
                    tkui_system_preferences_init(&preferences);
                    preferences.high_contrast = 1;
                    preferences.window = 0;
                    preferences.text = 0xffffff;
                    preferences.highlight = 0xffff00;
                    preferences.highlight_text = 0;
                    CHECK(tkui_system_effective_theme(&theme, &preferences, &effective) == TKUI_OK);
                    theme = effective;
                    config.high_contrast = 1;
                }
                CHECK(tkui_sdl_datetime_view_create(&config, &view) == TKUI_OK);
                if (!view)
                {
                    continue;
                }
                CHECK(tkui_sdl_datetime_view_prepare(view, WIDTH, HEIGHT) == TKUI_OK);
                tkui_sdl_datetime_view_motion(view, 3, 3, 3, 0);
                clear(first, second);
                draw(view, first, whole, 60);
                draw(view, second, clip, 60);
                for (index = 0; index < PIXELS; ++index)
                {
                    int x = index % WIDTH, y = index / WIDTH;
                    int inside =
                        x >= clip.left && x < clip.right && y >= clip.top && y < clip.bottom;
                    CHECK(second[index] == (inside ? first[index] : 0xff668899u));
                }
                for (index = 0; index < 5; ++index)
                {
                    tkui_core_rect bounds;
                    int visible = tkui_sdl_datetime_view_rect(view, index, &bounds);
                    CHECK(visible == !(variant == 2 && index == 2));
                    if (visible)
                    {
                        CHECK(tkui_sdl_datetime_view_hit(view,
                                                         (bounds.left + bounds.right) / 2,
                                                         (bounds.top + bounds.bottom) / 2) ==
                              index);
                    }
                }
                CHECK(tkui_sdl_datetime_view_hit(view, INT_MIN, INT_MAX) == -1);
                tkui_sdl_datetime_view_destroy(view);
            }
        }
    }
}

/**
 * @brief Checks compact viewport, transitions, channel transfers and invalid arguments.
 * @param path Borrowed fixture path, not NULL.
 * @param first Required PIXELS array for source transitions.
 * @param second Required independent PIXELS array for deferred transitions.
 * @return Returns nothing; empty areas do not leave any active transitions.
 */
static void states(const char *path, uint32_t *first, uint32_t *second)
{
    tkui_sdl_datetime_lists lists;
    tkui_combo_item items[3];
    tkui_theme theme;
    tkui_style style;
    tkui_sdl_datetime_view_options config;
    tkui_sdl_datetime_view *view = NULL, *copy = NULL;
    tkui_core_rect whole = { 0, 0, WIDTH, HEIGHT }, bounds;
    int index, width = 17, height = 19;
    fixture_lists(&lists, items);
    config = options(&theme, &style, &lists, path);
    CHECK(tkui_sdl_datetime_view_create(&config, &view) == TKUI_OK);
    CHECK(tkui_sdl_datetime_view_create(&config, &copy) == TKUI_OK);
    if (!view || !copy)
    {
        tkui_sdl_datetime_view_destroy(view);
        tkui_sdl_datetime_view_destroy(copy);
        return;
    }
    CHECK(!tkui_sdl_datetime_view_motion(view, -1, -1, 0, 0));
    clear(first, second);
    draw(view, first, whole, 0);
    CHECK(tkui_sdl_datetime_view_motion(view, 0, 0, 0, 0));
    CHECK(tkui_sdl_datetime_view_motion(view, 3, 3, 0, 60));
    tkui_test_fail_allocations_after(0);
    tkui_sdl_datetime_view_reset_motion(view, 60);
    CHECK(!tkui_sdl_datetime_view_motion(view, -1, -1, 0, 60));
    tkui_test_reset_allocations();
    draw(view, second, whole, 60);
    CHECK(!memcmp(first, second, PIXELS * sizeof(*first)));
    CHECK(tkui_sdl_datetime_view_motion(view, 0, 0, 0, 0));
    CHECK(tkui_sdl_datetime_view_motion(view, 3, 3, 3, 60));
    tkui_test_fail_allocations_after(0);
    tkui_sdl_datetime_view_copy_motion(copy, view);
    CHECK(tkui_sdl_datetime_view_motion(copy, 3, 3, 3, 60));
    tkui_test_reset_allocations();
    clear(first, second);
    draw(view, first, whole, 95);
    draw(copy, second, whole, 95);
    CHECK(!memcmp(first, second, PIXELS * sizeof(*first)));
    CHECK(!tkui_sdl_datetime_view_motion(view, 3, 3, 3, 400));
    CHECK(tkui_sdl_datetime_view_prepare(view, -1, HEIGHT) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_sdl_datetime_view_prepare(view, 32768, HEIGHT) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_sdl_datetime_view_metrics(NULL, &width, &height) == TKUI_ERROR_ARGUMENT);
    CHECK(width == 17 && height == 19);
    CHECK(tkui_sdl_datetime_view_metrics(view, &width, &width) == TKUI_ERROR_ARGUMENT);
    CHECK(!tkui_sdl_datetime_view_rect(view, 5, &bounds));
    CHECK(!bounds.left && !bounds.top && !bounds.right && !bounds.bottom);
    for (index = 0; index <= 80; ++index)
    {
        CHECK(tkui_sdl_datetime_view_prepare(view, index, index) == TKUI_OK);
        draw(view, first, whole, 500);
        CHECK(tkui_sdl_datetime_view_hit(view, index, index) == -1);
    }
    CHECK(tkui_sdl_datetime_view_prepare(view, 0, 0) == TKUI_OK);
    CHECK(!tkui_sdl_datetime_view_motion(view, 3, 3, 3, 600));
    CHECK(!tkui_sdl_datetime_view_rect(view, 3, &bounds));
    tkui_sdl_datetime_view_destroy(view);
    view = NULL;
    CHECK(tkui_sdl_datetime_view_create(NULL, &view) == TKUI_ERROR_ARGUMENT && !view);
    CHECK(tkui_sdl_datetime_view_create(&config, NULL) == TKUI_ERROR_ARGUMENT);
    tkui_sdl_datetime_view_destroy(copy);
}

/**
 * @brief Keeps the light date bar and dark time bar for visual inspection.
 * @param path The borrowed path to the font fixture, not NULL.
 * @param destination Borrowing path of output PPM, not NULL; file is overwritten.
 * @param pixels Required working framebuffer PIXELS, borrowed until return.
 * @return Returns nothing; creation, renderer, and write errors are counted in failures.
 */
static void capture(const char *path, const char *destination, uint32_t *pixels)
{
    FILE *file;
    int row, index;
    for (index = 0; index < PIXELS; ++index)
    {
        pixels[index] = 0xff668899u;
    }
    for (row = 0; row < 2; ++row)
    {
        tkui_sdl_datetime_lists lists;
        tkui_combo_item items[3];
        tkui_theme theme;
        tkui_style style;
        tkui_sdl_datetime_view_options config;
        tkui_sdl_datetime_view *view = NULL;
        tkui_raster_surface surface = { 0 };
        fixture_lists(&lists, items);
        config = options(&theme, &style, &lists, path);
        if (row)
        {
            tkui_theme_dark(&theme);
            items[0].text = "12";
            items[1].text = "45";
        }
        else
        {
            lists.kind = TKUI_DATE_PICKER;
            lists.order[0] = 2;
            lists.order[1] = 1;
            lists.order[2] = 0;
            items[0].text = "2026";
            items[1].text = "Ноябрь";
            items[2].text = "23";
        }
        CHECK(tkui_sdl_datetime_view_create(&config, &view) == TKUI_OK);
        if (!view)
        {
            continue;
        }
        CHECK(tkui_sdl_datetime_view_prepare(view, WIDTH, HEIGHT / 2) == TKUI_OK);
        surface.pixels = pixels + row * WIDTH * (HEIGHT / 2);
        surface.width = WIDTH;
        surface.height = HEIGHT / 2;
        surface.stride_pixels = WIDTH;
        surface.alpha = 0xff000000u;
        surface.clip = (tkui_core_rect){ 0, 0, WIDTH, HEIGHT / 2 };
        CHECK(tkui_raster_fill(&surface, theme.surface));
        CHECK(tkui_sdl_datetime_view_draw(view, &surface, 0) == TKUI_OK);
        tkui_sdl_datetime_view_destroy(view);
    }
    file = fopen(destination, "wb");
    CHECK(file);
    if (!file)
    {
        return;
    }
    CHECK(fprintf(file, "P6\n%d %d\n255\n", WIDTH, HEIGHT) > 0);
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

/**
 * @brief Runs headless composition checks of existing text renderer.
 * @param argc The number of CRT arguments; the font fixture path is required, then allow the PPM path.
 * @param argv Borrowing CRT arguments, not NULL.
 * @return Zero for success, one for failure, 2 for test start/memory error.
 */
int main(int argc, char **argv)
{
    uint32_t *first, *second;
    size_t baseline = tkui_test_live_allocations();
    if (argc != 2 && argc != 3)
    {
        return 2;
    }
    first = (uint32_t *)malloc(PIXELS * sizeof(*first));
    second = (uint32_t *)malloc(PIXELS * sizeof(*second));
    if (!first || !second)
    {
        free(first);
        free(second);
        return 2;
    }
    ownership(argv[1], first, second);
    staging(argv[1], first, second);
    paint(argv[1], first, second);
    states(argv[1], first, second);
    if (argc == 3)
    {
        capture(argv[1], argv[2], first);
    }
    CHECK(tkui_test_live_allocations() == baseline);
    free(first);
    free(second);
    return failures ? 1 : 0;
}
