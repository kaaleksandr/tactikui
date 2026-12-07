/** @file test_gsettings_preferences.c @brief Isolated testing of GNOME system policies. */
#include "tkui_gsettings_preferences.h"
#include <stdio.h>
#include <string.h>

/** @brief The violation counter is independent of NDEBUG. */
static int failures;

/**
 * @brief Record a contract violation without stopping other checks.
 * @param condition A non-zero value on success.
 * @param line The source row number.
 * @return Returns nothing; on error increases the counter and outputs a string.
 */
static void check(int condition, int line)
{
    if (!condition)
    {
        fprintf(stderr, "GSettings check failed: %d\n", line);
        ++failures;
    }
}

/** @brief The check calculates the condition once in Release as well. */
#define CHECK(condition) check((condition) != 0, __LINE__)

/**
 * @brief Checks defaults, changes in backend memory and turns a full cycle into a half-cycle.
 * @param source Owns by the caller; isolated full circuits without a system parent, not NULL.
 * @return Returns nothing; releases GIO objects, does not write user settings.
 */
static void test_full(GSettingsSchemaSource *source)
{
    GSettingsSchema *schema =
        g_settings_schema_source_lookup(source, "org.gnome.desktop.interface", FALSE);
    GSettings *settings = g_settings_new_full(schema, NULL, NULL);
    GSettingsSchema *accessibility =
        g_settings_schema_source_lookup(source, "org.gnome.desktop.a11y.interface", FALSE);
    GSettings *accessibility_settings = g_settings_new_full(accessibility, NULL, NULL);
    tkui_system_preferences preferences;
    tkui_system_preferences_init(&preferences);
    tkui_gsettings_preferences_read(source, &preferences);
    CHECK(preferences.known ==
          (TKUI_SYSTEM_HIGH_CONTRAST | TKUI_SYSTEM_ANIMATIONS | TKUI_SYSTEM_CARET));
    CHECK(!preferences.high_contrast && preferences.animations);
    CHECK(preferences.caret_interval == 600);
    CHECK(g_settings_set_boolean(settings, "enable-animations", FALSE));
    CHECK(g_settings_set_boolean(accessibility_settings, "high-contrast", TRUE));
    CHECK(g_settings_set_int(settings, "cursor-blink-time", 1251));
    tkui_gsettings_preferences_read(source, &preferences);
    CHECK(preferences.high_contrast && !preferences.animations);
    CHECK(preferences.caret_interval == 625);
    CHECK(!tkui_system_caret_interval(&preferences));
    CHECK(g_settings_set_boolean(settings, "cursor-blink", FALSE));
    tkui_gsettings_preferences_read(source, &preferences);
    CHECK(!preferences.caret_interval);
    CHECK(g_settings_set_boolean(settings, "cursor-blink", TRUE));
    CHECK(g_settings_set_int(settings, "cursor-blink-time", 1));
    tkui_system_preferences_init(&preferences);
    tkui_gsettings_preferences_read(source, &preferences);
    CHECK(!(preferences.known & TKUI_SYSTEM_CARET) && preferences.caret_interval == 500);
    CHECK(g_settings_set_int(settings, "cursor-blink-time", -1));
    tkui_gsettings_preferences_read(source, &preferences);
    CHECK(!(preferences.known & TKUI_SYSTEM_CARET) && preferences.caret_interval == 500);
    g_object_unref(settings);
    g_settings_schema_unref(schema);
    g_object_unref(accessibility_settings);
    g_settings_schema_unref(accessibility);
}

/**
 * @brief Tests its own schemas and memory backend without SDL, display and dconf entry.
 * @param argc Number of arguments; no arguments for basic test, otherwise the schema catalog and mode.
 * @param argv Borrowing UTF-8 strings until the process is terminated; not NULL.
 * @return Zero for success; one for incorrect arguments, scheme, or contract violation.
 */
int main(int argc, char **argv)
{
    GSettingsSchemaSource *source;
    GError *error = NULL;
    tkui_system_preferences preferences, before;
    if (argc != 1 && argc != 3)
    {
        return 1;
    }
    /* Variable set to CTest before the process starts: GIO never opens the dconf backend. */
    CHECK(!g_strcmp0(g_getenv("GSETTINGS_BACKEND"), "memory"));
    CHECK(tkui_gsettings_desktop_supported("ubuntu:GNOME"));
    CHECK(tkui_gsettings_desktop_supported("gnome:Unity"));
    CHECK(tkui_gsettings_desktop_supported(":unity:"));
    CHECK(!tkui_gsettings_desktop_supported("KDE"));
    CHECK(!tkui_gsettings_desktop_supported("GNOMEShell"));
    CHECK(!tkui_gsettings_desktop_supported(NULL));
    CHECK(!tkui_gsettings_desktop_supported(""));
    tkui_system_preferences_init(&preferences);
    before = preferences;
    tkui_gsettings_preferences_read(NULL, &preferences);
    CHECK(!memcmp(&before, &preferences, sizeof(before)));
    if (argc == 1)
    {
        return failures ? 1 : 0;
    }
    source = g_settings_schema_source_new_from_directory(argv[1], NULL, TRUE, &error);
    if (!source)
    {
        fprintf(stderr, "%s\n", error ? error->message : "Missing schema source");
        g_clear_error(&error);
        return 1;
    }
    tkui_gsettings_preferences_read(source, NULL);
    if (!strcmp(argv[2], "full"))
    {
        test_full(source);
    }
    else
    {
        tkui_gsettings_preferences_read(source, &preferences);
        CHECK(!memcmp(&before, &preferences, sizeof(before)));
    }
    g_settings_schema_source_unref(source);
    return failures ? 1 : 0;
}
