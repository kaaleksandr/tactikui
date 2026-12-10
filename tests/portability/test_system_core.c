/** @file test_system_core.c @brief HC priority, metrics retention, and cart timer policy. */
#include <tactik/core/tkui_system.h>
#include <tactik/core/tkui_theme.h>
#ifdef NDEBUG
#undef NDEBUG
#endif
#include <assert.h>
#include <string.h>

/**
 * @brief Checks input defaults and high contrast colors and effects for all presets.
 * @return 0 on success; assert stops the check on priority/atomicity error.
 */
int main(void)
{
    tkui_system_preferences preferences;
    tkui_theme requested, effective, unchanged;
    int preset, mode;
    tkui_system_preferences_init(NULL);
    tkui_system_preferences_init(&preferences);
    assert(!preferences.known && !preferences.high_contrast && !preferences.dark);
    assert(preferences.wheel_lines == 3 && preferences.wheel_chars == 3);
    assert(preferences.drag_width == 4 && preferences.drag_height == 4);
    /* The new known setting should not change the system palette resolution. */
    preferences.known = TKUI_SYSTEM_DRAG_WIDTH | TKUI_SYSTEM_DRAG_HEIGHT;
    assert(tkui_system_caret_interval(&preferences) == 500);
    assert(!tkui_system_caret_interval(NULL));
    preferences.animations = 0;
    assert(!tkui_system_caret_interval(&preferences));
    preferences.animations = 1;
    preferences.high_contrast = 1;
    assert(!tkui_system_caret_interval(&preferences));
    for (preset = 0; preset < TKUI_THEME_PRESET_COUNT; ++preset)
    {
        for (mode = TKUI_THEME_MODE_LIGHT; mode <= TKUI_THEME_MODE_DARK; ++mode)
        {
            assert(tkui_theme_resolve_preset(&requested, preset, mode, 0) == TKUI_OK);
            requested.font_size = 27;
            requested.control_height = 43;
            requested.spacing = 19;
            requested.font_weight = 700;
            requested.font_italic = 1;
            requested.radius = 13;
            preferences.high_contrast = 0;
            assert(tkui_system_effective_theme(&requested, &preferences, &effective) == TKUI_OK);
            assert(memcmp(&requested, &effective, sizeof(requested)) == 0);
            preferences.high_contrast = 1;
            assert(tkui_system_effective_theme(&requested, &preferences, &effective) == TKUI_OK);
            assert(effective.background == 0xffffffu && effective.surface == 0xffffffu);
            assert(effective.text == 0 && effective.control_border == 0 && effective.focus == 0);
            assert(effective.accent == 0 && effective.accent_text == 0xffffffu);
            assert(effective.radius == 0 && effective.error == effective.text);
            assert(effective.surface_effect == TKUI_SURFACE_EFFECT_NONE);
            assert(effective.font_size == 27 && effective.control_height == 43);
            assert(effective.spacing == 19 && effective.font_weight == 700 &&
                   effective.font_italic);
            assert(memcmp(effective.font_family,
                          requested.font_family,
                          sizeof(effective.font_family)) == 0);
            /* The logout can be the same as the login, and the normal custom theme is stored separately. */
            unchanged = requested;
            assert(tkui_system_effective_theme(&effective, &preferences, &effective) == TKUI_OK);
            assert(memcmp(&requested, &unchanged, sizeof(requested)) == 0);
        }
    }
    unchanged = effective;
    assert(tkui_system_effective_theme(NULL, &preferences, &effective) == TKUI_ERROR_ARGUMENT);
    assert(tkui_system_effective_theme(&requested, NULL, &effective) == TKUI_ERROR_ARGUMENT);
    assert(tkui_system_effective_theme(&requested, &preferences, NULL) == TKUI_ERROR_ARGUMENT);
    preferences.known = TKUI_SYSTEM_ALL + 1u;
    assert(tkui_system_effective_theme(&requested, &preferences, &effective) ==
           TKUI_ERROR_ARGUMENT);
    preferences.known = 0;
    preferences.animations = 2;
    assert(tkui_system_effective_theme(&requested, &preferences, &effective) ==
           TKUI_ERROR_ARGUMENT);
    preferences.animations = 1;
    preferences.window = 0xff000000u;
    assert(tkui_system_effective_theme(&requested, &preferences, &effective) ==
           TKUI_ERROR_ARGUMENT);
    assert(memcmp(&effective, &unchanged, sizeof(effective)) == 0);
    return 0;
}
