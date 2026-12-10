/** @file tkui_system.c @brief Common defaults and priority of system layout policies. */
#include "tkui_system.h"
#include "tkui_theme.h"
#include <string.h>

/**
 * @brief Initializes a full snapshot with a zero OS availability mask.
 * @param preferences The snapshot to be changed is either NULL.
 * @return Returns nothing; replaces previous content with defaults, drag thresholds are 4 px.
 */
void tkui_system_preferences_init(tkui_system_preferences *preferences)
{
    if (preferences)
    {
        memset(preferences, 0, sizeof(*preferences));
        preferences->animations = 1;
        preferences->caret_interval = 500;
        preferences->wheel_lines = preferences->wheel_chars = 3;
        preferences->drag_width = 4;
        preferences->drag_height = 4;
        preferences->window = preferences->highlight_text = 0xffffffu;
        preferences->disabled_text = 0x767676u;
    }
}

/**
 * @brief Applies system high contrast colors and clears decorative surface effects.
 * @param requested Borrowed theme; not NULL.
 * @param preferences Full image with RGB colors and flags 0/1; not NULL.
 * @param effective A mandatory output that allows an alias with requested.
 * @return OK or ARGUMENT; font, DPI-dependent sizes and requested are preserved.
 */
tkui_status tkui_system_effective_theme(const tkui_theme *requested,
                                        const tkui_system_preferences *preferences,
                                        tkui_theme *effective)
{
    tkui_theme result;
    if (!effective || !tkui_core_theme_valid(requested) || !preferences ||
        (preferences->known & ~(unsigned)TKUI_SYSTEM_ALL) || preferences->dark < 0 ||
        preferences->dark > 1 || preferences->high_contrast < 0 || preferences->high_contrast > 1 ||
        preferences->animations < 0 || preferences->animations > 1 ||
        ((preferences->window | preferences->text | preferences->disabled_text |
          preferences->highlight | preferences->highlight_text) &
         0xff000000u))
    {
        return TKUI_ERROR_ARGUMENT;
    }
    result = *requested;
    if (preferences->high_contrast)
    {
        result.background = result.surface = result.surface_raised = preferences->window;
        result.text = result.error = result.border = result.focus = result.control_border =
            preferences->text;
        result.success = result.panel_border = preferences->text;
        result.shortcut_background = preferences->window;
        result.muted = preferences->disabled_text;
        result.accent = result.hover = result.pressed = preferences->highlight;
        result.accent_text = preferences->highlight_text;
        result.disabled = preferences->window;
        result.radius = 0;
        result.surface_effect = TKUI_SURFACE_EFFECT_NONE;
    }
    *effective = result;
    return TKUI_OK;
}

/**
 * @brief Disables timer requests for HC and no animation mode.
 * @param preferences The borrowed snapshot is either NULL.
 * @return ms of each phase or 0; the wagon itself remains visible when active focus.
 */
uint32_t tkui_system_caret_interval(const tkui_system_preferences *preferences)
{
    return preferences && !preferences->high_contrast && preferences->animations
               ? preferences->caret_interval
               : 0;
}
