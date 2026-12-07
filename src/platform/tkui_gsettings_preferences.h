/** @file tkui_gsettings_preferences.h @brief Optional GNOME policy reader without writing. */
#ifndef TACTIK_PLATFORM_TKUI_GSETTINGS_PREFERENCES_H
#define TACTIK_PLATFORM_TKUI_GSETTINGS_PREFERENCES_H
#include <tactik/core/tkui_system.h>
#include <gio/gio.h>

/**
 * @brief Specifies a desktop with supported layouts without changing the environment.
 * @param desktop XDG_CURRENT_DESKTOP value, separated by colons; NULL is allowed.
 * @return Non-zero value only for GNOME or Unity tokens, case-insensitive.
 */
int tkui_gsettings_desktop_supported(const char *desktop);
/**
 * @brief Reads available HC, animations and half-period carts from the specified scheme source.
 * @param source Borrowing source GIO; NULL leaves the snapshot unchanged.
 * @param preferences A changeable snapshot with defaults; NULL supposed, ownership is not transferred.
 * @return Returns nothing; missing/wrongly typed keys are ignored. Does not write
 *     configuration, hold objects, or run a GLib loop or timer.
 */
void tkui_gsettings_preferences_read(GSettingsSchemaSource *source,
                                     tkui_system_preferences *preferences);
#endif
