/** @file demo_settings.h @brief A common file repository for both main demos. */
#ifndef TACTIK_DEMO_SETTINGS_H
#define TACTIK_DEMO_SETTINGS_H
#include "tactik/tui.h"
#ifdef __cplusplus
extern "C"
{
#endif

/**
 * @brief Allows settings to be saved outside of isolated checks.
 * @return Zero only for TACTIK_DEMO_DISABLE_SETTINGS=1; the environment is not changed.
 */
int demo_settings_enabled(void);

/**
 * @brief Selects the UTF-8 configuration path of the current user via CRT.
 * @return Custom string for tkui_free or NULL if no directory/memory error. On Windows use
 * APPDATA, on Linux XDG_CONFIG_HOME or a hidden file in HOME. TACTIK_DEMO_SETTINGS_PATH
 * explicitly overrides the path; directories are not created.
 */
char *demo_settings_path(void);

/**
 * @brief Reads versioned settings without changing outputs on error.
 * @param path Borrowed non-empty UTF-8 path; NULL is rejected.
 * @param preset Mandatory output of correct preset; not changed on failure.
 * @param mode Mandatory mode exit; does not change on failure.
 * @return OK or ARGUMENT/IO/FORMAT/MEMORY; unknown version and extra bytes give FORMAT.
 */
tkui_status demo_settings_read(const char *path, tkui_theme_preset *preset, tkui_theme_mode *mode);

/**
 * @brief Saves the layout through a separate temporary file and overrides the assignment.
 * @param path Borrowed non-empty UTF-8 path; NULL is rejected.
 * @param preset A valid preset of [0, TKUI_THEME_PRESET_COUNT).
 * @param mode Mode from SYSTEM to DARK inclusive.
 * @return OK or ARGUMENT/IO/MEMORY; if failed before replacing, the previous file is saved.
 * @note Call on UI thread; temporary names differ between processes and saved.
 */
tkui_status demo_settings_write(const char *path, tkui_theme_preset preset, tkui_theme_mode mode);

#ifdef __cplusplus
}
#endif
#endif
