/** @file tkui_gsettings_preferences.c @brief Read GNOME accessibility through optional GIO. */
#include "tkui_gsettings_preferences.h"
#include <string.h>

/**
 * @brief Identifies the supported desktop by the XDG_CURRENT_DESKTOP integer tokens.
 * @param desktop A borrowed string with a ':' separator or NULL.
 * @return One for GNOME/Unity, otherwise zero; no change in the environment.
 */
int tkui_gsettings_desktop_supported(const char *desktop)
{
    while (desktop && *desktop)
    {
        const char *end = strchr(desktop, ':');
        size_t length = end ? (size_t)(end - desktop) : strlen(desktop);
        if ((length == 5 && !g_ascii_strncasecmp(desktop, "GNOME", length)) ||
            (length == 5 && !g_ascii_strncasecmp(desktop, "Unity", length)))
        {
            return 1;
        }
        desktop = end ? end + 1 : NULL;
    }
    return 0;
}

/**
 * @brief Gets the key of only the existing scheme with the expected type, without fatal GIO errors.
 * @param source Borrowing valid source; not NULL.
 * @param schema_id UTF-8 scheme name; not NULL.
 * @param key The key name is UTF-8; not NULL.
 * @param type GVariant type expected; borrowed, not NULL.
 * @return The GVariant owner is either NULL; the caller releases g_variant_unref.
 */
static GVariant *preferences_value(GSettingsSchemaSource *source,
                                   const char *schema_id,
                                   const char *key,
                                   const GVariantType *type)
{
    GSettingsSchema *schema = g_settings_schema_source_lookup(source, schema_id, TRUE);
    GVariant *value = NULL;
    if (schema)
    {
        if (g_settings_schema_has_key(schema, key))
        {
            GSettings *settings = g_settings_new_full(schema, NULL, NULL);
            value = g_settings_get_value(settings, key);
            g_object_unref(settings);
            if (!g_variant_is_of_type(value, type))
            {
                g_variant_unref(value);
                value = NULL;
            }
        }
        g_settings_schema_unref(schema);
    }
    return value;
}

/**
 * @brief Adds available GNOME keys to the snapshot without changing the system configuration.
 * @param source The borrowed source of the schemes, either NULL, is not saved.
 * @param preferences The modified full snapshot or NULL; unknown fields are retained.
 * @return Returns nothing; all temporary GIO objects are released before return.
 */
void tkui_gsettings_preferences_read(GSettingsSchemaSource *source,
                                     tkui_system_preferences *preferences)
{
    GVariant *value, *blink;
    const char *interface_schema = "org.gnome.desktop.interface";
    if (!source || !preferences)
    {
        return;
    }
    value = preferences_value(
        source, "org.gnome.desktop.a11y.interface", "high-contrast", G_VARIANT_TYPE_BOOLEAN);
    if (value)
    {
        preferences->known |= TKUI_SYSTEM_HIGH_CONTRAST;
        preferences->high_contrast = g_variant_get_boolean(value);
        g_variant_unref(value);
    }
    value =
        preferences_value(source, interface_schema, "enable-animations", G_VARIANT_TYPE_BOOLEAN);
    if (value)
    {
        preferences->known |= TKUI_SYSTEM_ANIMATIONS;
        preferences->animations = g_variant_get_boolean(value);
        g_variant_unref(value);
    }
    blink = preferences_value(source, interface_schema, "cursor-blink", G_VARIANT_TYPE_BOOLEAN);
    if (blink)
    {
        if (!g_variant_get_boolean(blink))
        {
            preferences->known |= TKUI_SYSTEM_CARET;
            preferences->caret_interval = 0;
        }
        else
        {
            value = preferences_value(
                source, interface_schema, "cursor-blink-time", G_VARIANT_TYPE_INT32);
            if (value)
            {
                int32_t period = g_variant_get_int32(value);
                /* GNOME stores the full cycle; the common runner expects the duration of one phase. */
                if (period >= 2)
                {
                    preferences->known |= TKUI_SYSTEM_CARET;
                    preferences->caret_interval = (uint32_t)period / 2;
                }
                g_variant_unref(value);
            }
        }
        g_variant_unref(blink);
    }
}
