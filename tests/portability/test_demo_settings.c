/** @file test_demo_settings.c @brief Checks the common format, UTF-8 paths and overwrite settings. */
#include "../../examples/gallery_c/demo_settings.h"
#include <stdio.h>
#include <string.h>
#include <wchar.h>

/** @brief The number of contract violations; used only in the current test process. */
static int failures;

/**
 * @brief Logs a violation with a source string for the CTest diagnostics.
 * @param condition Nonzero on success.
 * @param line The row number of the claim being checked.
 * @return No return value. Increments failures if the assertion fails.
 */
static void check(int condition, int line)
{
    if (!condition)
    {
        fprintf(stderr, "demo settings: line %d\n", line);
        ++failures;
    }
}

/** @brief Tests the expression exactly once and saves the diagnostic string. */
#define CHECK(condition) check((condition) != 0, __LINE__)

/**
 * @brief Replaces the record with the corrupted bytes and checks the integrity of both outputs.
 * @param bytes Borrowed array minimum count bytes; not NULL, ownership does not change.
 * @param count The number of bytes to write, including a permissible zero.
 * @return Returns nothing; the violation is logged, the file is closed before reading.
 */
static void check_corrupt(const unsigned char *bytes, size_t count)
{
    FILE *file = NULL;
    tkui_theme_preset preset = TKUI_THEME_GOLD;
    tkui_theme_mode mode = TKUI_THEME_MODE_SYSTEM;
#ifdef _WIN32
    (void)fopen_s(&file, "demo-settings-invalid.bin", "wb");
#else
    file = fopen("demo-settings-invalid.bin", "wb");
#endif
    CHECK(file != NULL);
    if (!file)
    {
        return;
    }
    CHECK(fwrite(bytes, 1, count, file) == count);
    CHECK(fclose(file) == 0);
    CHECK(demo_settings_read("demo-settings-invalid.bin", &preset, &mode) == TKUI_ERROR_FORMAT);
    CHECK(preset == TKUI_THEME_GOLD && mode == TKUI_THEME_MODE_SYSTEM);
}

/**
 * @brief Checks all layouts, strict format, Unicode path, and fails without writing.
 * @return Zero on success, one on failure; own files are deleted before return.
 */
int main(void)
{
    const char *path =
        "demo-\xd0\xbd\xd0\xb0\xd1\x81\xd1\x82\xd1\x80\xd0\xbe\xd0\xb9\xd0\xba\xd0\xb8.bin";
    unsigned char bytes[17] = { 'T', 'U', 'I', 'D', 'E', 'M', 'O', '1' };
    tkui_theme_preset preset;
    tkui_theme_mode mode;
    int p, m;
    size_t index;
    char *resolved = demo_settings_path();
    CHECK(resolved != NULL);
    if (resolved)
    {
        CHECK(strcmp(resolved, "demo-settings-test.bin") == 0);
    }
    CHECK(demo_settings_enabled() == 0);
    tkui_free(resolved);
    for (p = 0; p < TKUI_THEME_PRESET_COUNT; ++p)
    {
        for (m = TKUI_THEME_MODE_SYSTEM; m <= TKUI_THEME_MODE_DARK; ++m)
        {
            /* The rewrite must overwrite the existing file, not just create a new one. */
            CHECK(demo_settings_write(path, (tkui_theme_preset)p, (tkui_theme_mode)m) == TKUI_OK);
            CHECK(demo_settings_read(path, &preset, &mode) == TKUI_OK);
            CHECK((int)preset == p && (int)mode == m);
        }
    }
    CHECK(demo_settings_write(path, (tkui_theme_preset)-1, TKUI_THEME_MODE_DARK) ==
          TKUI_ERROR_ARGUMENT);
    CHECK(demo_settings_write(path, TKUI_THEME_GOLD, (tkui_theme_mode)-1) == TKUI_ERROR_ARGUMENT);
    CHECK(demo_settings_write(path, TKUI_THEME_PRESET_COUNT, TKUI_THEME_MODE_DARK) ==
          TKUI_ERROR_ARGUMENT);
    CHECK(demo_settings_write(path, TKUI_THEME_GOLD, (tkui_theme_mode)3) == TKUI_ERROR_ARGUMENT);
    CHECK(demo_settings_read(path, &preset, &mode) == TKUI_OK);
    CHECK((int)preset == TKUI_THEME_PRESET_COUNT - 1 && mode == TKUI_THEME_MODE_DARK);
    CHECK(demo_settings_read(NULL, &preset, &mode) == TKUI_ERROR_ARGUMENT);
    CHECK(demo_settings_read("", &preset, &mode) == TKUI_ERROR_ARGUMENT);
    CHECK(demo_settings_read("\xff", &preset, &mode) == TKUI_ERROR_ARGUMENT);
    CHECK(demo_settings_read(path, NULL, &mode) == TKUI_ERROR_ARGUMENT);
    CHECK(demo_settings_read(path, &preset, NULL) == TKUI_ERROR_ARGUMENT);
    CHECK(demo_settings_write(NULL, TKUI_THEME_GOLD, TKUI_THEME_MODE_DARK) == TKUI_ERROR_ARGUMENT);
    CHECK(demo_settings_write("", TKUI_THEME_GOLD, TKUI_THEME_MODE_DARK) == TKUI_ERROR_ARGUMENT);
    CHECK(demo_settings_write("\xff", TKUI_THEME_GOLD, TKUI_THEME_MODE_DARK) ==
          TKUI_ERROR_ARGUMENT);
    CHECK(demo_settings_write(".", TKUI_THEME_GOLD, TKUI_THEME_MODE_DARK) == TKUI_ERROR_IO);
    for (index = 0; index < sizeof(bytes); ++index)
    {
        if (index != 16)
        {
            check_corrupt(bytes, index);
        }
    }
    check_corrupt(bytes, sizeof(bytes));
    for (index = 0; index < 16; ++index)
    {
        /* Any damage to the tag, child or parent bytes of the fields must be rejected. */
        unsigned char saved = bytes[index];
        bytes[index] = 255;
        check_corrupt(bytes, 16);
        bytes[index] = saved;
    }
    CHECK(remove("demo-settings-invalid.bin") == 0);
#ifdef _WIN32
    CHECK(_wremove(L"demo-\x043d\x0430\x0441\x0442\x0440\x043e\x0439\x043a\x0438.bin") == 0);
#else
    CHECK(remove(path) == 0);
#endif
    CHECK(demo_settings_read(path, &preset, &mode) == TKUI_ERROR_IO);
    return failures ? 1 : 0;
}
