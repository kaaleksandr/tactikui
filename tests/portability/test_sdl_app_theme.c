/** @file test_sdl_app_theme.c @brief Public classic/UTF-8 themes before and after SDL app without text stack. */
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
 * @brief Checks the reading of the theme from the workflow and the explicit dark palette factory.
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
    return 0;
}

/**
 * @brief Checks theme factories, active palette, high contrast mode, and SDL status.
 * @return Zero on success; one on failure, resources are released before counting.
 */
int main(void)
{
    size_t live = tkui_test_live_allocations();
    tkui_app *app;
    before_app();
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
        tkui_app_destroy(app);
    }
    CHECK(tkui_sdl_check_thread() == TKUI_SDL_NOT_INITIALIZED);
    CHECK(tkui_test_live_allocations() == live);
    return failures ? 1 : 0;
}
