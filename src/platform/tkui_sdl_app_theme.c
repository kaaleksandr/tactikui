/** @file tkui_sdl_app_theme.c @brief Public classic/UTF-8 factories are on top of SDL preferences. */
#include "tkui_sdl_preferences.h"
#include <tactik/core/tkui_theme.h>
#include <tactik/core/tkui_theme_utf8.h>
#ifdef _WIN32
#include "tkui_windows_preferences.h"
#endif

/**
 * @brief Reads available system palette without acquiring SDL video and changing the application.
 * @param preferences Required exit; fills defaults if OS/foreign stream is unavailable.
 * @return It returns nothing; Windows is available to app, Linux uses the active SDL UI thread.
 */
static void theme_preferences(tkui_system_preferences *preferences)
{
    tkui_system_preferences_init(preferences);
    if (tkui_sdl_check_thread() == TKUI_SDL_OK)
    {
        (void)tkui_sdl_preferences_read(preferences);
    }
#ifdef _WIN32
    else
    {
        /* Windows system colors do not require the creation of a window/SDL video; keep the previous contract. */
        tkui_windows_preferences_read(preferences);
    }
#endif
}

/**
 * @brief Chooses the default light or dark theme from the available system settings.
 * @param theme The output is either NULL or changeable; ownership does not change.
 * @return Returns nothing; no configuration returns a light theme, SDL is not initialized.
 */
void tkui_theme_system(tkui_theme *theme)
{
    tkui_system_preferences preferences;
    if (!theme)
    {
        return;
    }
    theme_preferences(&preferences);
    if (preferences.dark)
    {
        tkui_theme_dark(theme);
    }
    else
    {
        tkui_theme_light(theme);
    }
}

/**
 * @brief Creates a preset with general validation and available system mode.
 * @param theme Mandatory exit, saved in case of error.
 * @param preset Preset GOLD..PRESET_COUNT-1.
 * @param mode LIGHT, DARK or SYSTEM; explicit modes do not address SDL/OS.
 * @return OK or ARGUMENT; no system setting means light mode.
 */
tkui_status tkui_theme_from_preset(tkui_theme *theme,
                                   tkui_theme_preset preset,
                                   tkui_theme_mode mode)
{
    tkui_system_preferences preferences;
    if (mode == TKUI_THEME_MODE_SYSTEM)
    {
        theme_preferences(&preferences);
        return tkui_theme_resolve_preset(theme, preset, mode, preferences.dark);
    }
    return tkui_theme_resolve_preset(theme, preset, mode, 0);
}

/**
 * @brief Creates a high contrast theme with system colors or a safe black and white palette.
 * @param theme Changeable output or NULL; font/size is the standard light theme.
 * @return Does not return anything; does not change the system policy or theme of existing applications.
 */
void tkui_theme_high_contrast(tkui_theme *theme)
{
    tkui_system_preferences preferences;
    if (!theme)
    {
        return;
    }
    theme_preferences(&preferences);
    preferences.high_contrast = 1;
    tkui_theme_light(theme);
    (void)tkui_system_effective_theme(theme, &preferences, theme);
}

/**
 * @brief Fills the system theme with the UTF-8 font name without allocations.
 * @param theme The output is either NULL or changeable; ownership does not change.
 * @return Returns nothing; uses the same system snapshot as the classic API.
 */
void tkui_theme_system_utf8(tkui_theme_utf8 *theme)
{
    tkui_theme wide;
    if (theme)
    {
        tkui_theme_system(&wide);
        (void)tkui_core_theme_to_utf8(&wide, theme);
    }
}

/**
 * @brief Fills a high contrast theme with UTF-8 font name without allocations.
 * @param theme The output is either NULL or changeable; ownership does not change.
 * @return Returns nothing; system colors are the same as the classic API.
 */
void tkui_theme_high_contrast_utf8(tkui_theme_utf8 *theme)
{
    tkui_theme wide;
    if (theme)
    {
        tkui_theme_high_contrast(&wide);
        (void)tkui_core_theme_to_utf8(&wide, theme);
    }
}

/**
 * @brief Creates a preset with UTF-8 font name and atomic publishing of the result.
 * @param theme Mandatory exit, saved in case of error.
 * @param preset Preset GOLD..PRESET_COUNT-1.
 * @param mode LIGHT, DARK or SYSTEM.
 * @return OK or ARGUMENT; memory and SDL references are not acquired.
 */
tkui_status tkui_theme_from_preset_utf8(tkui_theme_utf8 *theme,
                                        tkui_theme_preset preset,
                                        tkui_theme_mode mode)
{
    tkui_theme wide;
    tkui_status status;
    if (!theme)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    status = tkui_theme_from_preset(&wide, preset, mode);
    return status == TKUI_OK ? tkui_core_theme_to_utf8(&wide, theme) : status;
}
