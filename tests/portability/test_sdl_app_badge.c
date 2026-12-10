/** @file test_sdl_app_badge.c @brief Sizes, palettes and no input for SDL Badge. */
#include "../../src/platform/tkui_sdl_app_internal.h"
#include "../../src/platform/tkui_sdl_app_text_internal.h"
#include "../../src/platform/tkui_sdl_app_button_internal.h"
#include "../tkui_test_hooks.h"
#include <tactik/tkui_utf8.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/** @brief The error counter, also stored in Release. */
static int failures;

/**
 * @brief Considers a violation with the source line number.
 * @param valid Nonzero on success.
 * @param line Source line number of the check.
 * @return Returns nothing; increases the counter on failure.
 */
static void check(int valid, int line)
{
    if (!valid)
    {
        fprintf(stderr, "SDL Badge: %d\n", line);
        ++failures;
    }
}

/** @brief Checks the expression once independently of NDEBUG. */
#define CHECK(value) check((value) != 0, __LINE__)

/**
 * @brief Tests both string factories and each memory failure without spending ID.
 * @param app Live application UI thread, not NULL; ownership is retained.
 * @return Returns nothing; created windows and resources are released.
 */
static void factories(tkui_app *app)
{
    int wide, attempt;
    for (wide = 0; wide < 2; ++wide)
    {
        int success = 0;
        for (attempt = 0; attempt < 512 && !success; ++attempt)
        {
            tkui_window *window = tkui_window_create_utf8(app, "Badge factory", 300, 160);
            size_t live = tkui_test_live_allocations();
            uint64_t id = app->state.last_widget_id;
            tkui_widget *badge;
            tkui_test_fail_allocations_after(attempt);
            badge = wide ? tkui_badge(window, L"Agj") : tkui_badge_utf8(window, "Agj");
            tkui_test_reset_allocations();
            if (badge)
            {
                success = 1;
                CHECK(tkui_get_kind(badge) == TKUI_BADGE);
                CHECK(tkui_get_focus_policy(badge) == TKUI_FOCUS_NONE);
                CHECK(badge->state.text_align == TKUI_TEXT_CENTER);
            }
            else
            {
                CHECK(tkui_test_live_allocations() == live && app->state.last_widget_id == id);
                CHECK(!tkui_window_root(window)->state.first_child);
            }
            tkui_window_destroy(window);
        }
        CHECK(success);
    }
}

/**
 * @brief Checks the natural size of the Badge without minimum button size and text OOM.
 * @param app A non-null, live application on its UI thread.
 * @return Returns nothing; the modified caption is only published with the snapshot.
 */
static void text_and_metrics(tkui_app *app)
{
    tkui_window *window = tkui_window_create_utf8(app, "Badge metrics", 300, 160);
    tkui_widget *badge = tkui_badge_utf8(window, "Agj");
    tkui_layout layout = tkui_layout_default();
    int width, height, attempt, success = 0;
    char buffer[80];
    layout.width = layout.height = TKUI_AUTO;
    layout.padding = 4;
    CHECK(tkui_set_layout(badge, &layout) == TKUI_OK);
    CHECK(tkui_caption_view_measure(badge->button->view, &width, &height) == TKUI_OK);
    CHECK(badge->state.desired_w == width + 8 && badge->state.desired_h == height + 8);
    CHECK(badge->state.desired_w < 88);
    for (attempt = 0; attempt < 1024 && !success; ++attempt)
    {
        tkui_label_model *model = badge->button->model;
        tkui_caption_view *view = badge->button->view;
        tkui_status status;
        tkui_test_fail_allocations_after(attempt);
        status = tkui_set_text_utf8(badge, "Обновлено Agj");
        tkui_test_reset_allocations();
        if (status == TKUI_OK)
        {
            success = 1;
        }
        else
        {
            CHECK(status == TKUI_ERROR_MEMORY);
            CHECK(badge->button->model == model && badge->button->view == view);
            CHECK(tkui_get_text_utf8(badge, buffer, sizeof(buffer)));
            CHECK(!strcmp(buffer, "Agj"));
        }
    }
    CHECK(success);
    CHECK(tkui_set_text(badge, L"Classic Agj") == TKUI_OK);
    CHECK(tkui_get_text_utf8(badge, buffer, sizeof(buffer)) && !strcmp(buffer, "Classic Agj"));
    tkui_window_destroy(window);
}

/**
 * @brief Checks badge fill beyond the relief band, partial redraw, style and high contrast.
 * @param app Live application UI thread, not NULL; OS settings are not changed.
 * @return Returns nothing; the framebuffer and window are released.
 */
static void rendering(tkui_app *app)
{
    tkui_window *window = tkui_window_create_utf8(app, "Badge pixels", 300, 160);
    tkui_widget *badge = tkui_badge_utf8(window, "Agj");
    tkui_widget *button = tkui_button_utf8(window, "focus target");
    tkui_layout layout = tkui_layout_default();
    tkui_style style = { 0 };
    tkui_raster_surface surface = { 0 };
    uint32_t *pixels = (uint32_t *)calloc(300 * 160, sizeof(*pixels));
    uint32_t *reference = (uint32_t *)calloc(300 * 160, sizeof(*reference));
    int preset, mode, disabled;
    layout.height = 28;
    CHECK(tkui_set_layout(badge, &layout) == TKUI_OK);
    style.override_mask = TKUI_STYLE_FONT_SIZE | TKUI_STYLE_PADDING;
    style.font_size = 24;
    style.padding = 12;
    CHECK(tkui_set_style(badge, &style) == TKUI_OK);
    CHECK(pixels && reference);
    surface.pixels = pixels;
    surface.width = surface.stride_pixels = surface.clip.right = 300;
    surface.height = surface.clip.bottom = 160;
    surface.alpha = 0xff000000;
    for (preset = TKUI_THEME_GOLD; pixels && reference && preset < TKUI_THEME_PRESET_COUNT;
         ++preset)
    {
        for (mode = TKUI_THEME_MODE_LIGHT; mode <= TKUI_THEME_MODE_DARK; ++mode)
        {
            CHECK(tkui_app_set_preset(app, (tkui_theme_preset)preset, (tkui_theme_mode)mode) ==
                  TKUI_OK);
            const tkui_theme *theme = &app->state.effective_theme;
            int accent = preset == TKUI_THEME_NEUMORPHIC && !app->state.high_contrast;
            for (disabled = 0; disabled < 2; ++disabled)
            {
                int x =
                    badge->state.layout_bounds.right - (accent ? tkui_sdl_app_px(window, 7) : 4);
                int y = (badge->state.layout_bounds.top + badge->state.layout_bounds.bottom) / 2;
                tkui_color fill = disabled ? theme->disabled
                                  : accent ? theme->accent
                                           : theme->surface_raised;
                tkui_set_enabled(badge, !disabled);
                surface.clip.right = 300;
                surface.clip.bottom = 160;
                CHECK(tkui_raster_fill(&surface, app->state.effective_theme.background));
                CHECK(tkui_sdl_app_text_draw(&surface, window) == TKUI_SDL_OK);
                CHECK((pixels[y * 300 + x] & 0xffffff) == fill);
                memcpy(reference, pixels, 300 * 160 * sizeof(*pixels));
                surface.clip.right = 157;
                surface.clip.bottom = 57;
                CHECK(tkui_raster_fill(&surface, app->state.effective_theme.background));
                CHECK(tkui_sdl_app_text_draw(&surface, window) == TKUI_SDL_OK);
                CHECK(!memcmp(reference, pixels, 300 * 160 * sizeof(*pixels)));
            }
        }
    }
    tkui_set_enabled(badge, 1);
    window->state.visible = window->input.visible = window->input.keyboard_active = 1;
    CHECK(tkui_sdl_input_focus(&window->input, badge->state.id) == TKUI_SDL_ARGUMENT);
    CHECK(tkui_sdl_input_focus(&window->input, button->state.id) == TKUI_SDL_OK);
    style.override_mask |=
        TKUI_STYLE_BACKGROUND | TKUI_STYLE_TEXT | TKUI_STYLE_BORDER | TKUI_STYLE_RADIUS;
    style.background = 0x123456;
    style.text = 0xffffff;
    style.border = 0xabcdef;
    style.radius = 8;
    window->size.display_scale = 1.25f;
    CHECK(tkui_set_style(badge, &style) == TKUI_OK);
    if (pixels)
    {
        int x = badge->state.layout_bounds.right - tkui_sdl_app_px(window, 7);
        int y = (badge->state.layout_bounds.top + badge->state.layout_bounds.bottom) / 2;
        surface.clip.right = 300;
        surface.clip.bottom = 160;
        CHECK(tkui_raster_fill(&surface, app->state.effective_theme.background));
        CHECK(tkui_sdl_app_text_draw(&surface, window) == TKUI_SDL_OK);
        CHECK((pixels[y * 300 + x] & 0xffffff) == style.background);
    }
    {
        tkui_system_preferences preferences;
        tkui_system_preferences_init(&preferences);
        preferences.high_contrast = 1;
        preferences.window = 0;
        preferences.text = 0xffffff;
        CHECK(tkui_system_effective_theme(
                  &app->state.theme, &preferences, &app->state.effective_theme) == TKUI_OK);
        app->state.high_contrast = 1;
        CHECK(tkui_sdl_app_text_stage(window, &app->state.effective_theme, 1) == TKUI_OK);
        CHECK(tkui_sdl_app_text_layout(window) == TKUI_OK);
        tkui_sdl_app_text_finish(window, 1);
        if (pixels)
        {
            int x = badge->state.layout_bounds.right - 4;
            int y = (badge->state.layout_bounds.top + badge->state.layout_bounds.bottom) / 2;
            surface.clip.right = 300;
            surface.clip.bottom = 160;
            CHECK(tkui_raster_fill(&surface, app->state.effective_theme.background));
            CHECK(tkui_sdl_app_text_draw(&surface, window) == TKUI_SDL_OK);
            CHECK((pixels[y * 300 + x] & 0xffffff) == app->state.effective_theme.surface_raised);
        }
    }
    free(reference);
    free(pixels);
    tkui_window_destroy(window);
    CHECK(tkui_app_set_preset(app, TKUI_THEME_GOLD, TKUI_THEME_MODE_LIGHT) == TKUI_OK);
}

/**
 * @brief Triggers Badge checks and controls the release of resources after the application.
 * @return Zero on success, one on failure; all resources are released before counting.
 */
int main(void)
{
    size_t live = tkui_test_live_allocations();
    tkui_app *app = tkui_app_create();
    CHECK(app);
    if (app)
    {
        factories(app);
        text_and_metrics(app);
        rendering(app);
        tkui_app_destroy(app);
    }
    CHECK(tkui_test_live_allocations() == live);
    return failures ? 1 : 0;
}
