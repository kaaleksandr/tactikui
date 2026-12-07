/** @file test_sdl_tab_view.c @brief CPU-snap tabs, custom fonts, clip and OOM. */
/* The optional PPM capture uses the standard C99 CRT on both platforms. */
#define _CRT_SECURE_NO_WARNINGS
#include "../../src/platform/tkui_sdl_tab_view.h"
#include "../tkui_test_hooks.h"
#include <tactik/core/tkui_theme.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int failures;

/**
 * @brief Record a failed check even when NDEBUG is defined.
 * @param condition Nonzero on success.
 * @param line The number of the row to check.
 * @return No return value. Increments failures on error.
 */
static void check(int condition, int line)
{
    if (!condition)
    {
        fprintf(stderr, "tab view: %d\n", line);
        ++failures;
    }
}

#define CHECK(condition) check(!!(condition), __LINE__)

/**
 * @brief Creates three headers with Unicode, icons and custom font for the second page.
 * @param entries Requires output of three borrowed descriptions before returning create.
 * @param item_style Mandatory style output of the second page, lives until create returns.
 * @return Returns nothing; no own memory is allocated.
 */
static void populate(tkui_sdl_tab_entry entries[3], tkui_style *item_style)
{
    int index;
    memset(entries, 0, 3 * sizeof(*entries));
    memset(item_style, 0, sizeof(*item_style));
    item_style->override_mask = TKUI_STYLE_FONT_SIZE | TKUI_STYLE_FONT_WEIGHT | TKUI_STYLE_PADDING;
    item_style->font_size = 18;
    item_style->font_weight = 700;
    item_style->padding = 15;
    for (index = 0; index < 3; ++index)
    {
        entries[index].id = (tkui_widget_id)index + 1;
        entries[index].visible = entries[index].enabled = entries[index].closable = 1;
        entries[index].alignment = (tkui_text_alignment)index;
    }
    entries[0].text = "AgЙру & Files";
    entries[0].icon = "Ж";
    entries[1].text = "Папка 🚀";
    entries[1].style = item_style;
    entries[2].text = "Current";
    entries[2].icon = "A";
}

/**
 * @brief Creates the settings for the actual font fixture and the selected second tab.
 * @param theme Mandatory output of light theme.
 * @param style Requires a zero-style container output.
 * @param state Mandatory output of the three-page general state.
 * @param path Borrowed font fixture, not NULL.
 * @return The image parameters are 550*220 px with 5/7 px margins relative to the framebuffer.
 */
static tkui_sdl_tab_options options(tkui_theme *theme,
                                    tkui_style *style,
                                    tkui_tab_view_state *state,
                                    const char *path)
{
    tkui_widget_state initial;
    tkui_sdl_tab_options result = { 0 };
    tkui_widget_state_init(&initial, NULL, NULL, TKUI_TAB_VIEW, 1);
    *state = initial.tab_view;
    state->count = 3;
    state->current = state->focus = 1;
    CHECK(tkui_theme_resolve_preset(theme, TKUI_THEME_GOLD, TKUI_THEME_MODE_LIGHT, 0) == TKUI_OK);
    memset(style, 0, sizeof(*style));
    result.theme = theme;
    result.style = style;
    result.state = state;
    result.path = path;
    result.scale = 1;
    result.enabled = 1;
    result.padding = 8;
    result.bounds.left = 5;
    result.bounds.top = 7;
    result.bounds.right = 555;
    result.bounds.bottom = 227;
    return result;
}

/**
 * @brief Draws the frame without allocations in the 560*240 framebuffer and saves the clip caller.
 * @param view A non-null, initialized snapshot.
 * @param pixels Required array of 560*240 pixels of caller code.
 * @param clip Borrowing area of partial redrawing, not NULL.
 * @param now The monotonous transition time in milliseconds.
 * @param focus A non-zero value allows the focus contour.
 * @return Returns nothing; pixels outside the clip are preserved.
 */
static void draw(
    tkui_sdl_tab_view *view, uint32_t *pixels, const tkui_core_rect *clip, uint32_t now, int focus)
{
    tkui_raster_surface surface = { 0 };
    surface.pixels = pixels;
    surface.width = 560;
    surface.height = 240;
    surface.stride_pixels = 560;
    surface.alpha = 0xff000000u;
    surface.clip = *clip;
    tkui_test_fail_allocations_after(0);
    CHECK(tkui_sdl_tab_view_draw(view, &surface, now, focus) == TKUI_OK);
    tkui_test_reset_allocations();
    CHECK(memcmp(clip, &surface.clip, sizeof(*clip)) == 0);
}

/**
 * @brief Checks allocation failures, snapshot ownership, and the selected tab's fill and focus.
 * @param path Borrowed font fixture, not NULL.
 * @return Nothing returns; all own resources are released.
 */
static void ownership_cases(const char *path)
{
    tkui_theme theme;
    tkui_style style, item_style;
    tkui_tab_view_state state;
    tkui_sdl_tab_entry entries[3];
    tkui_sdl_tab_options config = options(&theme, &style, &state, path);
    tkui_sdl_tab_view *view = NULL;
    tkui_tab_layout layout;
    tkui_core_rect clip = { 0, 0, 560, 240 };
    char source[] = "AgЙру & Files";
    uint32_t *pixels = (uint32_t *)malloc(2 * 560 * 240 * sizeof(*pixels));
    size_t attempt, baseline = tkui_test_live_allocations();
    int success = 0, scroll, close, index;
    populate(entries, &item_style);
    entries[0].text = source;
    for (attempt = 0; attempt < 20000; ++attempt)
    {
        tkui_status status;
        tkui_test_fail_allocations_after(attempt);
        status = tkui_sdl_tab_view_create(entries, &config, &view);
        tkui_test_reset_allocations();
        if (status == TKUI_OK)
        {
            success = 1;
            break;
        }
        CHECK(status == TKUI_ERROR_MEMORY && !view);
        CHECK(tkui_test_live_allocations() == baseline);
        CHECK(state.count == 3 && source[0] == 'A');
    }
    CHECK(success && view && pixels);
    if (view)
    {
        CHECK(tkui_sdl_tab_view_metrics(view, &layout, &scroll) == TKUI_OK && scroll == 0);
        CHECK(!layout.overflow && layout.strip_height >= 40);
        CHECK(tkui_sdl_tab_view_hit(view, 10, 20, &close) == 0 && !close);
        CHECK(tkui_sdl_tab_view_hit(view, 160, 27, &close) == 0 && close);
        CHECK(tkui_sdl_tab_view_hit(view, 540, 27, &close) == TKUI_SDL_TAB_ADD && !close);
        CHECK(tkui_sdl_tab_view_hit(view, 20, layout.strip.bottom + 3, &close) ==
              TKUI_SDL_TAB_NONE);
        if (pixels)
        {
            for (index = 0; index < 2 * 560 * 240; ++index)
            {
                pixels[index] = 0xff123456u;
            }
            draw(view, pixels, &clip, 0, 0);
            /* The outer segment fields skip the background, but still accept the click. */
            CHECK(tkui_sdl_tab_view_hit(view, 245, layout.strip.top, &close) == 1 && !close);
            CHECK(pixels[layout.strip.top * 560 + 245] == (0xff000000u | theme.background));
            CHECK(pixels[(layout.strip.bottom - 1) * 560 + 245] ==
                  (0xff000000u | theme.background));
            CHECK(pixels[(layout.strip.top + 8) * 560 + 245] ==
                  (0xff000000u | theme.surface_raised));
            memcpy(pixels, pixels + 560 * 240, 560 * 240 * sizeof(*pixels));
            draw(view, pixels, &clip, 0, 1);
            CHECK(pixels[(layout.strip.top + 8) * 560 + 245] !=
                  (0xff000000u | theme.surface_raised));
            source[0] = 'Z';
            state.current = 0;
            state.count = 0;
            memset(&item_style, 0, sizeof(item_style));
            theme.text ^= 0xffffff;
            draw(view, pixels + 560 * 240, &clip, 0, 1);
            CHECK(memcmp(pixels, pixels + 560 * 240, 560 * 240 * sizeof(*pixels)) == 0);
        }
        tkui_sdl_tab_view_destroy(view);
    }
    free(pixels);
    CHECK(tkui_test_live_allocations() == baseline);
}

/**
 * @brief Checks full/partial drawing of all presets, modes, DPI and HC.
 * @param path Borrowed font fixture, not NULL.
 * @return Returns nothing; custom font, disabled, and hidden item are included in the scenes.
 */
static void rendering_cases(const char *path)
{
    tkui_theme theme;
    tkui_style style, item_style;
    tkui_tab_view_state state;
    tkui_sdl_tab_entry entries[3];
    tkui_sdl_tab_options config = options(&theme, &style, &state, path);
    tkui_core_rect whole = { 0, 0, 560, 240 }, partial = { 17, 9, 490, 63 };
    uint32_t *full = (uint32_t *)malloc(2 * 560 * 240 * sizeof(*full));
    int preset, mode, scale, width_mode, hc, index;
    CHECK(full);
    if (!full)
    {
        return;
    }
    populate(entries, &item_style);
    for (preset = TKUI_THEME_GOLD; preset <= TKUI_THEME_RED; ++preset)
    {
        for (mode = TKUI_THEME_MODE_LIGHT; mode <= TKUI_THEME_MODE_DARK; ++mode)
        {
            CHECK(tkui_theme_resolve_preset(
                      &theme, (tkui_theme_preset)preset, (tkui_theme_mode)mode, 0) == TKUI_OK);
            for (scale = 1; scale <= 2; ++scale)
            {
                config.scale = scale == 1 ? 1.25f : 2.0f;
                config.enabled = scale == 1;
                for (width_mode = TKUI_TAB_WIDTH_EQUAL; width_mode <= TKUI_TAB_WIDTH_COMPACT;
                     ++width_mode)
                {
                    state.width_mode = (tkui_tab_width_mode)width_mode;
                    state.scroll = width_mode == TKUI_TAB_WIDTH_EQUAL ? 0 : 80;
                    entries[2].visible = width_mode != TKUI_TAB_WIDTH_SIZE_TO_CONTENT;
                    for (hc = 0; hc <= 1; ++hc)
                    {
                        tkui_sdl_tab_view *view = NULL;
                        config.high_contrast = hc;
                        CHECK(tkui_sdl_tab_view_create(entries, &config, &view) == TKUI_OK);
                        if (!view)
                        {
                            continue;
                        }
                        CHECK(!tkui_sdl_tab_view_motion(view, 0, 0, 1, 1, config.enabled, 0, 0));
                        for (index = 0; index < 2 * 560 * 240; ++index)
                        {
                            full[index] = 0xff123456u;
                        }
                        draw(view, full, &whole, 300, 1);
                        draw(view, full + 560 * 240, &partial, 300, 1);
                        for (index = 0; index < 560 * 240; ++index)
                        {
                            int x = index % 560, y = index / 560;
                            int inside = x >= partial.left && x < partial.right &&
                                         y >= partial.top && y < partial.bottom;
                            CHECK(full[560 * 240 + index] == (inside ? full[index] : 0xff123456u));
                        }
                        tkui_sdl_tab_view_destroy(view);
                    }
                }
            }
        }
    }
    free(full);
}

/**
 * @brief Checks the continuation of transitions and the ID transfer after header rearrangement.
 * @param path Borrowed font fixture, not NULL.
 * @return Returns nothing; stationary and disabled states do not require frames.
 */
static void motion_cases(const char *path)
{
    tkui_theme theme;
    tkui_style style, item_style;
    tkui_tab_view_state state;
    tkui_sdl_tab_entry entries[3], moved[3];
    tkui_sdl_tab_options config = options(&theme, &style, &state, path);
    tkui_sdl_tab_view *old = NULL, *copied = NULL, *expected = NULL;
    uint32_t *pixels = (uint32_t *)malloc(2 * 560 * 240 * sizeof(*pixels));
    tkui_core_rect clip = { 0, 0, 560, 240 };
    int index;
    populate(entries, &item_style);
    CHECK(tkui_sdl_tab_view_create(entries, &config, &old) == TKUI_OK);
    if (old)
    {
        CHECK(tkui_sdl_tab_view_motion(old, 0, 0, -1, 0, 1, 1, 0));
    }
    moved[0] = entries[1];
    moved[1] = entries[0];
    moved[2] = entries[2];
    state.current = state.focus = 0;
    CHECK(tkui_sdl_tab_view_create(moved, &config, &copied) == TKUI_OK);
    CHECK(tkui_sdl_tab_view_create(moved, &config, &expected) == TKUI_OK);
    CHECK(old && copied && expected && pixels);
    if (old && copied && expected && pixels)
    {
        tkui_sdl_tab_view_copy_motion(copied, old);
        CHECK(tkui_sdl_tab_view_motion(expected, 1, 0, -1, 0, 1, 1, 0));
        for (index = 0; index < 2 * 560 * 240; ++index)
        {
            pixels[index] = 0xff123456u;
        }
        draw(copied, pixels, &clip, 60, 0);
        draw(expected, pixels + 560 * 240, &clip, 60, 0);
        CHECK(memcmp(pixels, pixels + 560 * 240, 560 * 240 * sizeof(*pixels)) == 0);
        CHECK(tkui_sdl_tab_view_motion(copied, -1, 0, -1, 0, 1, 1, 60));
        CHECK(!tkui_sdl_tab_view_motion(copied, -1, 0, -1, 0, 1, 1, 180));
        CHECK(tkui_sdl_tab_view_motion(copied, 1, 1, 1, 1, 1, 1, 200));
        CHECK(!tkui_sdl_tab_view_motion(copied, 1, 1, 1, 1, 0, 1, 201));
    }
    tkui_sdl_tab_view_destroy(old);
    tkui_sdl_tab_view_destroy(copied);
    tkui_sdl_tab_view_destroy(expected);
    free(pixels);
}

/**
 * @brief Checks channel transfer by ID after adding, removing and replacing.
 * @param path The borrowed path of the fixture font, not NULL; ownership is not passed.
 * @return Returns nothing; frames are compared to independently triggered transitions.
 */
static void motion_identity_cases(const char *path)
{
    /* -1 indicates a new page; 0..2 refers to the source pages. */
    static const int order[][5] = { { 2, 0, 1, -1, -1 },
                                    { -1, 0, -1, 1, -1 },
                                    { 2, 1, -1, -1, -1 },
                                    { -1, -1, -1, -1, -1 },
                                    { -1, -1, -1, -1, -1 } };
    static const int counts[] = { 3, 5, 2, 3, 0 };
    tkui_theme theme;
    tkui_style style, item_style;
    tkui_tab_view_state state;
    tkui_sdl_tab_entry entries[3], moved[5];
    tkui_sdl_tab_options config = options(&theme, &style, &state, path);
    tkui_sdl_tab_view *old = NULL;
    tkui_core_rect clip = { 0, 0, 560, 240 };
    uint32_t *pixels = (uint32_t *)malloc(2 * 560 * 240 * sizeof(*pixels));
    int variant, index;
    populate(entries, &item_style);
    entries[0].id = UINT64_MAX;
    entries[1].id = 2;
    entries[2].id = UINT64_MAX / 2;
    CHECK(tkui_sdl_tab_view_create(entries, &config, &old) == TKUI_OK);
    CHECK(old && pixels);
    if (old && pixels)
    {
        CHECK(tkui_sdl_tab_view_motion(old, 0, 0, 1, 1, 1, 1, 0));
        for (variant = 0; variant < 5; ++variant)
        {
            tkui_sdl_tab_view *copied = NULL, *expected = NULL;
            int hover = -1, pressed = -1;
            state.count = counts[variant];
            state.current = state.focus = state.count ? 0 : -1;
            for (index = 0; index < state.count; ++index)
            {
                int source = order[variant][index];
                moved[index] = entries[source >= 0 ? source : 2];
                if (source < 0)
                {
                    /* New IDs check for missing records before, between, and after common IDs. */
                    moved[index].id = index == 0 ? 1 : index == 2 ? 3 : UINT64_MAX - 1;
                }
                if (source == 0)
                {
                    hover = index;
                }
                if (source == 1)
                {
                    pressed = index;
                }
            }
            CHECK(tkui_sdl_tab_view_create(moved, &config, &copied) == TKUI_OK);
            CHECK(tkui_sdl_tab_view_create(moved, &config, &expected) == TKUI_OK);
            if (copied && expected)
            {
                /* The ready index supports the rollover of new TUI allocations when they are completely rejected. */
                tkui_test_fail_allocations_after(0);
                tkui_sdl_tab_view_copy_motion(copied, NULL);
                tkui_sdl_tab_view_copy_motion(copied, copied);
                tkui_sdl_tab_view_copy_motion(copied, old);
                tkui_test_reset_allocations();
                tkui_sdl_tab_view_motion(expected, hover, 0, pressed, 1, 1, 1, 0);
                for (index = 0; index < 2 * 560 * 240; ++index)
                {
                    pixels[index] = 0xff123456u;
                }
                draw(copied, pixels, &clip, 60, 0);
                draw(expected, pixels + 560 * 240, &clip, 60, 0);
                CHECK(memcmp(pixels, pixels + 560 * 240, 560 * 240 * sizeof(*pixels)) == 0);
            }
            tkui_sdl_tab_view_destroy(copied);
            tkui_sdl_tab_view_destroy(expected);
        }
    }
    tkui_sdl_tab_view_destroy(old);
    free(pixels);
}

/**
 * @brief Checks for truncated outputs by comparing the full text to the high sample.
 * @param path Borrowed font fixture, not NULL.
 * @return Returns nothing; the vertical padding is reduced without reducing the font.
 */
static void compact_cases(const char *path)
{
    tkui_theme theme;
    tkui_style style, item_style;
    tkui_tab_view_state state;
    tkui_sdl_tab_entry entries[3];
    tkui_sdl_tab_options config = options(&theme, &style, &state, path);
    tkui_sdl_tab_view *views[2] = { NULL, NULL };
    tkui_core_rect clip = { 0, 0, 560, 240 };
    uint32_t *pixels = (uint32_t *)malloc(2 * 560 * 240 * sizeof(*pixels));
    int sample, index, y;
    populate(entries, &item_style);
    state.count = 1;
    state.current = state.focus = 0;
    state.add_visible = 0;
    entries[0].text = "AgЙру";
    entries[0].icon = NULL;
    entries[0].closable = 0;
    entries[0].style = &item_style;
    item_style.override_mask = TKUI_STYLE_PADDING | TKUI_STYLE_FONT_SIZE | TKUI_STYLE_TEXT;
    item_style.font_size = 16;
    item_style.padding = 20;
    item_style.text = 0;
    style.override_mask = TKUI_STYLE_BACKGROUND | TKUI_STYLE_BORDER | TKUI_STYLE_RADIUS;
    style.background = style.border = 0xffffff;
    style.radius = 0;
    config.bounds.right = 225;
    CHECK(pixels);
    if (!pixels)
    {
        return;
    }
    for (sample = 0; sample < 2; ++sample)
    {
        config.bounds.bottom = config.bounds.top + (sample ? 80 : 26);
        CHECK(tkui_sdl_tab_view_create(entries, &config, &views[sample]) == TKUI_OK);
        for (index = 0; index < 560 * 240; ++index)
        {
            pixels[sample * 560 * 240 + index] = 0xffffffffu;
        }
        if (views[sample])
        {
            draw(views[sample], pixels + sample * 560 * 240, &clip, 0, 0);
        }
    }
    if (views[0] && views[1])
    {
        tkui_tab_layout compact, tall;
        int scroll, shift;
        CHECK(tkui_sdl_tab_view_metrics(views[0], &compact, &scroll) == TKUI_OK);
        CHECK(tkui_sdl_tab_view_metrics(views[1], &tall, &scroll) == TKUI_OK);
        shift = (tall.strip_height - compact.strip_height) / 2;
        for (y = compact.strip.top; y < compact.strip.bottom; ++y)
        {
            CHECK(memcmp(pixels + y * 560,
                         pixels + 560 * 240 + (y + shift) * 560,
                         560 * sizeof(*pixels)) == 0);
        }
        for (y = tall.strip.top; y < tall.strip.bottom; ++y)
        {
            if (y < compact.strip.top + shift || y >= compact.strip.bottom + shift)
            {
                for (index = 5; index < 225; ++index)
                {
                    CHECK(pixels[560 * 240 + y * 560 + index] == 0xffffffffu);
                }
            }
        }
    }
    tkui_sdl_tab_view_destroy(views[0]);
    tkui_sdl_tab_view_destroy(views[1]);
    free(pixels);
}

/**
 * @brief Checks HC priority over explicit colors and container/page radii.
 * @param path Borrowed font fixture, not NULL.
 * @return Returns nothing; normal styles are preserved, system colors have priority in HC.
 */
static void style_cases(const char *path)
{
    tkui_theme theme;
    tkui_style style, item_style;
    tkui_tab_view_state state;
    tkui_sdl_tab_entry entries[3];
    tkui_sdl_tab_options config = options(&theme, &style, &state, path);
    tkui_core_rect clip = { 0, 0, 560, 240 };
    uint32_t *pixels = (uint32_t *)malloc(2 * 560 * 240 * sizeof(*pixels));
    int hc, sample, index;
    CHECK(pixels);
    if (!pixels)
    {
        return;
    }
    for (hc = 0; hc <= 1; ++hc)
    {
        config.high_contrast = hc;
        for (sample = 0; sample < 2; ++sample)
        {
            tkui_sdl_tab_view *view = NULL;
            populate(entries, &item_style);
            memset(&style, 0, sizeof(style));
            if (sample)
            {
                style.override_mask =
                    TKUI_STYLE_BACKGROUND | TKUI_STYLE_BORDER | TKUI_STYLE_TEXT | TKUI_STYLE_RADIUS;
                style.background = 0x123456;
                style.border = 0x654321;
                style.text = 0xffffff;
                style.radius = 20;
                item_style.override_mask |= style.override_mask;
                item_style.background = 0x234511;
                item_style.border = 0xffffff;
                item_style.text = 0xffdddd;
                item_style.radius = 15;
            }
            CHECK(tkui_sdl_tab_view_create(entries, &config, &view) == TKUI_OK);
            for (index = 0; index < 560 * 240; ++index)
            {
                pixels[sample * 560 * 240 + index] = 0xff123456u;
            }
            if (view)
            {
                CHECK(!tkui_sdl_tab_view_motion(view, 0, 0, 1, 1, 1, 0, 0));
                draw(view, pixels + sample * 560 * 240, &clip, 0, 1);
                if (hc)
                {
                    CHECK(!tkui_sdl_tab_view_motion(view, 2, 0, -1, 0, 1, 1, 10));
                }
                tkui_sdl_tab_view_destroy(view);
            }
        }
        CHECK(hc ? memcmp(pixels, pixels + 560 * 240, 560 * 240 * sizeof(*pixels)) == 0
                 : memcmp(pixels, pixels + 560 * 240, 560 * 240 * sizeof(*pixels)) != 0);
    }
    free(pixels);
}

/**
 * @brief Checks for empty/compact viewport, input errors and scroll limit.
 * @param path Borrowed font fixture, not NULL.
 * @return Returns nothing; incorrect inputs do not leave partial resources.
 */
static void limit_cases(const char *path)
{
    tkui_theme theme;
    tkui_style style, item_style;
    tkui_tab_view_state state;
    tkui_sdl_tab_entry entries[3];
    tkui_sdl_tab_options config = options(&theme, &style, &state, path), invalid;
    tkui_sdl_tab_view *view = NULL;
    tkui_tab_layout layout;
    int scroll, close;
    populate(entries, &item_style);
    CHECK(tkui_sdl_tab_view_create(entries, NULL, &view) == TKUI_ERROR_ARGUMENT && !view);
    CHECK(tkui_sdl_tab_view_create(entries, &config, NULL) == TKUI_ERROR_ARGUMENT);
    invalid = config;
    invalid.scale = 0;
    CHECK(tkui_sdl_tab_view_create(entries, &invalid, &view) == TKUI_ERROR_ARGUMENT && !view);
    entries[1].id = entries[0].id;
    CHECK(tkui_sdl_tab_view_create(entries, &config, &view) == TKUI_ERROR_ARGUMENT && !view);
    entries[1].id = 2;
    entries[2].id = 0;
    CHECK(tkui_sdl_tab_view_create(entries, &config, &view) == TKUI_ERROR_ARGUMENT && !view);
    entries[0].id = UINT64_MAX;
    entries[2].id = UINT64_MAX;
    CHECK(tkui_sdl_tab_view_create(entries, &config, &view) == TKUI_ERROR_ARGUMENT && !view);
    entries[0].id = 1;
    entries[2].id = 3;
    entries[1].text = "\xc0\xaf";
    CHECK(tkui_sdl_tab_view_create(entries, &config, &view) == TKUI_ERROR_ARGUMENT && !view);
    populate(entries, &item_style);
    state.scroll = INT_MAX;
    config.bounds.right = config.bounds.left + 120;
    CHECK(tkui_sdl_tab_view_create(entries, &config, &view) == TKUI_OK);
    if (view)
    {
        CHECK(tkui_sdl_tab_view_metrics(view, &layout, &scroll) == TKUI_OK);
        CHECK(layout.overflow &&
              scroll == layout.total_width - (layout.viewport.right - layout.viewport.left));
        CHECK(tkui_sdl_tab_view_hit(
                  view, layout.previous.left + 1, layout.previous.top + 1, &close) ==
              TKUI_SDL_TAB_PREVIOUS);
        CHECK(tkui_sdl_tab_view_hit(view, layout.next.left + 1, layout.next.top + 1, &close) ==
              TKUI_SDL_TAB_NONE);
        tkui_sdl_tab_view_destroy(view);
    }
    state.scroll = 0;
    config.bounds.right = config.bounds.left;
    config.bounds.bottom = config.bounds.top;
    CHECK(tkui_sdl_tab_view_create(entries, &config, &view) == TKUI_OK);
    CHECK(tkui_sdl_tab_view_hit(view, config.bounds.left, config.bounds.top, &close) ==
          TKUI_SDL_TAB_NONE);
    tkui_sdl_tab_view_destroy(view);
    state.count = 0;
    state.current = state.focus = -1;
    config.bounds.right = config.bounds.left + 200;
    config.bounds.bottom = config.bounds.top + 100;
    CHECK(tkui_sdl_tab_view_create(NULL, &config, &view) == TKUI_OK);
    if (view)
    {
        CHECK(tkui_sdl_tab_view_metrics(view, &layout, &scroll) == TKUI_OK && !layout.total_width);
        CHECK(tkui_sdl_tab_view_hit(view, layout.add.left + 1, layout.add.top + 1, &close) ==
              TKUI_SDL_TAB_ADD);
        tkui_sdl_tab_view_destroy(view);
    }
}

/**
 * @brief Compares the test area of the page with the new image and instant focus with the full frame.
 * @param path The borrowed font fixture until the check is complete is not NULL.
 * @return Returns nothing; test queries preserve the geometry and pixels of the source image.
 */
static void layout_queries(const char *path)
{
    static const tkui_core_rect bounds[] = { { 5, 7, 555, 227 },   { 5, 7, 125, 227 },
                                             { 5, 7, 6, 8 },       { 5, 7, 5, 7 },
                                             { -30, -40, 90, 10 }, { 0, 0, 500, 39 },
                                             { 0, 0, 500, 41 } };
    tkui_theme theme;
    tkui_style style, item_style;
    tkui_tab_view_state state;
    tkui_sdl_tab_entry entries[3];
    tkui_sdl_tab_options config = options(&theme, &style, &state, path), candidate;
    tkui_sdl_tab_view *view = NULL, *other = NULL;
    tkui_tab_layout original, after, expected;
    tkui_core_rect content, clip = { 0, 0, 560, 240 };
    uint32_t *first = (uint32_t *)malloc(560 * 240 * sizeof(*first));
    uint32_t *second = (uint32_t *)malloc(560 * 240 * sizeof(*second));
    int index, variant, scroll, original_scroll;
    populate(entries, &item_style);
    CHECK(first && second);
    for (variant = 0; variant < 4; ++variant)
    {
        style.override_mask = TKUI_STYLE_PADDING | TKUI_STYLE_RADIUS;
        style.padding = variant & 1 ? 64 : 0;
        style.radius = variant & 1 ? 64 : 0;
        config.high_contrast = variant >= 2;
        config.scale = variant & 1 ? 2 : 1;
        CHECK(tkui_sdl_tab_view_create(entries, &config, &view) == TKUI_OK);
        if (!view)
        {
            continue;
        }
        CHECK(tkui_sdl_tab_view_metrics(view, &original, &original_scroll) == TKUI_OK);
        for (index = 0; index < (int)(sizeof(bounds) / sizeof(bounds[0])); ++index)
        {
            candidate = config;
            candidate.bounds = bounds[index];
            tkui_test_fail_allocations_after(0);
            CHECK(tkui_sdl_tab_view_content_bounds(view, &candidate.bounds, &content) == TKUI_OK);
            tkui_test_reset_allocations();
            CHECK(tkui_sdl_tab_view_create(entries, &candidate, &other) == TKUI_OK);
            if (other)
            {
                CHECK(tkui_sdl_tab_view_metrics(other, &expected, &scroll) == TKUI_OK);
                CHECK(!memcmp(&content, &expected.content, sizeof(content)));
                content = candidate.bounds;
                CHECK(tkui_sdl_tab_view_content_bounds(view, &content, &content) == TKUI_OK);
                CHECK(!memcmp(&content, &expected.content, sizeof(content)));
                tkui_sdl_tab_view_destroy(other);
                other = NULL;
            }
        }
        CHECK(tkui_sdl_tab_view_metrics(view, &after, &scroll) == TKUI_OK);
        CHECK(!memcmp(&original, &after, sizeof(original)) && original_scroll == scroll);
        content = config.bounds;
        candidate.bounds = config.bounds;
        candidate.bounds.left = INT_MIN;
        candidate.bounds.right = INT_MAX;
        CHECK(tkui_sdl_tab_view_content_bounds(view, &candidate.bounds, &content) ==
              TKUI_ERROR_ARGUMENT);
        CHECK(!memcmp(&content, &config.bounds, sizeof(content)));
        CHECK(tkui_sdl_tab_view_content_bounds(NULL, &config.bounds, &content) ==
              TKUI_ERROR_ARGUMENT);
        CHECK(tkui_sdl_tab_view_content_bounds(view, NULL, &content) == TKUI_ERROR_ARGUMENT);
        CHECK(tkui_sdl_tab_view_content_bounds(view, &config.bounds, NULL) == TKUI_ERROR_ARGUMENT);

        /* Changing only the focus draws the same frame as a full preparation with a new goal. */
        for (index = TKUI_SDL_TAB_ADD; index < state.count; ++index)
        {
            int previous_focus = state.focus;
            tkui_test_fail_allocations_after(0);
            CHECK(tkui_sdl_tab_view_set_focus(view, index) == TKUI_OK);
            tkui_test_reset_allocations();
            state.focus = index;
            CHECK(tkui_sdl_tab_view_create(entries, &config, &other) == TKUI_OK);
            state.focus = previous_focus;
            if (first && second && other)
            {
                memset(first, 0xff, 560 * 240 * sizeof(*first));
                memset(second, 0xff, 560 * 240 * sizeof(*second));
                draw(view, first, &clip, 0, 1);
                draw(other, second, &clip, 0, 1);
                CHECK(!memcmp(first, second, 560 * 240 * sizeof(*first)));
                CHECK(tkui_sdl_tab_view_set_focus(view, state.count) == TKUI_ERROR_ARGUMENT);
                CHECK(tkui_sdl_tab_view_set_focus(view, TKUI_SDL_TAB_NEXT) == TKUI_ERROR_ARGUMENT);
                memset(first, 0xff, 560 * 240 * sizeof(*first));
                draw(view, first, &clip, 0, 1);
                CHECK(!memcmp(first, second, 560 * 240 * sizeof(*first)));
            }
            tkui_sdl_tab_view_destroy(other);
            other = NULL;
        }
        tkui_sdl_tab_view_destroy(view);
        view = NULL;
    }
    CHECK(tkui_sdl_tab_view_set_focus(NULL, -1) == TKUI_ERROR_ARGUMENT);
    free(first);
    free(second);
}

/**
 * @brief Checks the unfolding of the selected header on creation and the failure of the hidden/disabled focus.
 * @param path The borrowed font fixture until the check is complete is not NULL.
 * @return Returns nothing; the initial state is not changed even when scroll is adjusted.
 */
static void reveal_cases(const char *path)
{
    tkui_theme theme;
    tkui_style style, item_style;
    tkui_tab_view_state state;
    tkui_sdl_tab_entry entries[3];
    tkui_sdl_tab_options config = options(&theme, &style, &state, path);
    tkui_sdl_tab_view *view = NULL;
    tkui_tab_layout layout;
    int scroll, available, pass;
    populate(entries, &item_style);
    config.bounds.right = config.bounds.left + 120;
    config.reveal_current = 1;
    for (pass = 0; pass < 2; ++pass)
    {
        state.scroll = pass ? INT_MAX : 0;
        CHECK(tkui_sdl_tab_view_create(entries, &config, &view) == TKUI_OK);
        if (view)
        {
            CHECK(tkui_sdl_tab_view_metrics(view, &layout, &scroll) == TKUI_OK);
            available = layout.viewport.right - layout.viewport.left;
            CHECK(layout.overflow && scroll == (pass ? 96 : 192 - available));
            CHECK(state.scroll == (pass ? INT_MAX : 0));
            tkui_sdl_tab_view_destroy(view);
            view = NULL;
        }
    }
    entries[1].visible = 0;
    entries[2].enabled = 0;
    state.scroll = 0;
    state.add_visible = 0;
    CHECK(tkui_sdl_tab_view_create(entries, &config, &view) == TKUI_OK);
    if (view)
    {
        CHECK(tkui_sdl_tab_view_metrics(view, &layout, &scroll) == TKUI_OK && !scroll);
        CHECK(tkui_sdl_tab_view_set_focus(view, 1) == TKUI_ERROR_ARGUMENT);
        CHECK(tkui_sdl_tab_view_set_focus(view, 2) == TKUI_ERROR_ARGUMENT);
        CHECK(tkui_sdl_tab_view_set_focus(view, TKUI_SDL_TAB_ADD) == TKUI_ERROR_ARGUMENT);
        CHECK(tkui_sdl_tab_view_set_focus(view, 0) == TKUI_OK);
        tkui_sdl_tab_view_destroy(view);
    }
}

/**
 * @brief Saves an optional PPM snapshot for visual preview by the renderer.
 * @param path Borrowed font fixture, not NULL.
 * @return Returns nothing; without TACTIK_TAB_CAPTURE the file is not created.
 */
static void capture(const char *path)
{
    const char *destination = getenv("TACTIK_TAB_CAPTURE");
    tkui_theme theme;
    tkui_style style, item_style;
    tkui_tab_view_state state;
    tkui_sdl_tab_entry entries[3];
    tkui_sdl_tab_options config;
    tkui_sdl_tab_view *view = NULL;
    tkui_core_rect clip = { 0, 0, 560, 240 };
    uint32_t *pixels;
    FILE *file;
    int index;
    if (!destination)
    {
        return;
    }
    config = options(&theme, &style, &state, path);
    populate(entries, &item_style);
    pixels = (uint32_t *)malloc(560 * 240 * sizeof(*pixels));
    CHECK(pixels);
    CHECK(tkui_sdl_tab_view_create(entries, &config, &view) == TKUI_OK);
    if (pixels && view)
    {
        for (index = 0; index < 560 * 240; ++index)
        {
            pixels[index] = 0xffffffffu;
        }
        draw(view, pixels, &clip, 0, 1);
        file = fopen(destination, "wb");
        CHECK(file);
        if (file)
        {
            fprintf(file, "P6\n560 240\n255\n");
            for (index = 0; index < 560 * 240; ++index)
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
    tkui_sdl_tab_view_destroy(view);
    free(pixels);
}

/**
 * @brief Runs CPU checks on the independent tab snapshot with a resource counter.
 * @param argc The program name and the font fixture path are required.
 * @param argv Borrowing CRT arguments, not NULL.
 * @return 0 for success, 1 for failure, 2 for failed launch.
 */
int main(int argc, char **argv)
{
    size_t baseline = tkui_test_live_allocations();
    if (argc != 2)
    {
        return 2;
    }
    ownership_cases(argv[1]);
    rendering_cases(argv[1]);
    motion_cases(argv[1]);
    motion_identity_cases(argv[1]);
    compact_cases(argv[1]);
    style_cases(argv[1]);
    limit_cases(argv[1]);
    layout_queries(argv[1]);
    reveal_cases(argv[1]);
    capture(argv[1]);
    CHECK(tkui_test_live_allocations() == baseline);
    return failures ? 1 : 0;
}
