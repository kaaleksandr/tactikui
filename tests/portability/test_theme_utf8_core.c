/** @file test_theme_utf8_core.c @brief Font names UTF-8 and wchar_t=2/4 without window system. */
#include <tactik/core/tkui_theme_utf8.h>
#include <tactik/core/tkui_theme.h>
#include <tactik/tkui_utf8.h>
#include <tactik/tkui_unicode.h>
#include <stdio.h>
#include <string.h>

/** @brief The number of violations also checked by NDEBUG. */
static int failures;

/**
 * @brief Considers the result and outputs the expression on failure.
 * @param valid Nonzero on success.
 * @param expression Borrowed ASCII expression; not NULL.
 * @param line Source line number.
 * @return No return value. Increments failures if the assertion fails.
 */
static void check(int valid, const char *expression, int line)
{
    if (!valid)
    {
        ++failures;
        fprintf(stderr, "%d: %s\n", line, expression);
    }
}

/** @brief Checks the expression once independently of assert/NDEBUG. */
#define CHECK(expression) check((expression) != 0, #expression, __LINE__)

/**
 * @brief Checks roundtrip font names, color fields, and surface lighting across encodings.
 * @return Nothing returned; no models and OSes created, no allocations.
 */
static void test_roundtrip(void)
{
    tkui_theme_utf8 input, output;
    tkui_theme converted, repeated;
    tkui_theme_dark_utf8(&input);
    memcpy(input.font_family, "A\xd0\x96\xf0\x9f\x9a\x80", sizeof("A\xd0\x96\xf0\x9f\x9a\x80"));
    input.font_weight = 537;
    input.control_border = 0x123456;
    input.surface_effect = TKUI_SURFACE_EFFECT_NEUMORPHIC;
    CHECK(tkui_core_theme_from_utf8(&input, &converted) == TKUI_OK);
    CHECK(converted.font_family[0] == L'A' && converted.font_family[1] == 0x416);
    CHECK(converted.surface_effect == TKUI_SURFACE_EFFECT_NEUMORPHIC);
    if (sizeof(wchar_t) == 2)
    {
        CHECK(converted.font_family[2] == 0xd83d && converted.font_family[3] == 0xde80);
    }
    else
    {
        CHECK(converted.font_family[2] == 0x1f680 && !converted.font_family[3]);
    }
    CHECK(tkui_core_theme_to_utf8(&converted, &output) == TKUI_OK);
    CHECK(!strcmp(input.font_family, output.font_family));
    CHECK(output.font_weight == 537 && output.control_border == 0x123456);
    CHECK(output.surface_effect == TKUI_SURFACE_EFFECT_NEUMORPHIC);
    CHECK(tkui_core_theme_from_utf8(&output, &repeated) == TKUI_OK);
    CHECK(tkui_core_themes_equal(&converted, &repeated));
    tkui_theme_light_utf8(&input);
    CHECK(tkui_core_theme_from_utf8(&input, &converted) == TKUI_OK);
    tkui_theme_light(&repeated);
    CHECK(tkui_core_themes_equal(&converted, &repeated));
}

/**
 * @brief Checks the general UTF-16 limit and atomic failures for incorrect/incomplete strings.
 * @return Returns nothing; output is saved byte by byte in case of errors.
 */
static void test_limits_and_errors(void)
{
    tkui_theme_utf8 input, output, output_before;
    tkui_theme converted, before;
    int index;
    tkui_theme_light_utf8(&input);
    tkui_theme_dark(&converted);
    for (index = 0; index < 31; ++index)
    {
        memcpy(input.font_family + 4 * index, "\xf0\x9f\x9a\x80", 4);
    }
    input.font_family[124] = 0;
    CHECK(tkui_core_theme_from_utf8(&input, &converted) == TKUI_OK);
    memcpy(input.font_family + 124, "\xf0\x9f\x9a\x80", 5);
    before = converted;
    CHECK(tkui_core_theme_from_utf8(&input, &converted) == TKUI_ERROR_ARGUMENT);
    CHECK(!memcmp(&before, &converted, sizeof(before)));
    memset(input.font_family, 'A', sizeof(input.font_family));
    CHECK(tkui_core_theme_from_utf8(&input, &converted) == TKUI_ERROR_ARGUMENT);
    input.font_family[63] = 0;
    CHECK(tkui_core_theme_from_utf8(&input, &converted) == TKUI_OK);
    input.font_family[63] = 'A';
    input.font_family[64] = 0;
    CHECK(tkui_core_theme_from_utf8(&input, &converted) == TKUI_ERROR_ARGUMENT);
    memcpy(input.font_family, "\xed\xa0\x80", sizeof("\xed\xa0\x80"));
    CHECK(tkui_core_theme_from_utf8(&input, &converted) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_core_theme_from_utf8(NULL, &converted) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_core_theme_from_utf8(&input, NULL) == TKUI_ERROR_ARGUMENT);
    tkui_theme_light_utf8(&output);
    output_before = output;
    converted.font_family[0] = (wchar_t)0xd800;
    converted.font_family[1] = 0;
    CHECK(tkui_core_theme_to_utf8(&converted, &output) == TKUI_ERROR_ARGUMENT);
    CHECK(!memcmp(&output, &output_before, sizeof(output)));
    for (index = 0; index < TKUI_FONT_FAMILY_CAPACITY; ++index)
    {
        converted.font_family[index] = L'A';
    }
    CHECK(tkui_core_theme_to_utf8(&converted, &output) == TKUI_ERROR_ARGUMENT);
    CHECK(!memcmp(&output, &output_before, sizeof(output)));
}

/**
 * @brief Checks masked family and roundtrip styles without reading inactive junk.
 * @return Returns nothing; including an invalid name preserves the previous output.
 */
static void test_style(void)
{
    tkui_style_utf8 input = { 0 }, output;
    tkui_style converted, before;
    memset(input.font_family, 0xff, sizeof(input.font_family));
    input.override_mask = TKUI_STYLE_PADDING;
    input.padding = 17;
    CHECK(tkui_core_style_from_utf8(&input, &converted) == TKUI_OK);
    CHECK(converted.padding == 17 && !converted.font_family[0]);
    before = converted;
    input.override_mask |= TKUI_STYLE_FONT_FAMILY;
    CHECK(tkui_core_style_from_utf8(&input, &converted) == TKUI_ERROR_ARGUMENT);
    CHECK(!memcmp(&before, &converted, sizeof(before)));
    memcpy(input.font_family, "A\xd0\x96\xf0\x9f\x9a\x80", sizeof("A\xd0\x96\xf0\x9f\x9a\x80"));
    CHECK(tkui_core_style_from_utf8(&input, &converted) == TKUI_OK);
    CHECK(tkui_core_style_to_utf8(&converted, &output) == TKUI_OK);
    CHECK(output.override_mask == input.override_mask && output.padding == 17);
    CHECK(!strcmp(input.font_family, output.font_family));
    converted.override_mask = 0;
    converted.font_family[0] = (wchar_t)0xd800;
    CHECK(tkui_core_style_to_utf8(&converted, &output) == TKUI_OK && !output.font_family[0]);
}

/**
 * @brief Runs independent checks of structure conversion from the regular CRT main.
 * @return 0 on success, else 1; does not change any global settings.
 */
int main(void)
{
    int preset;
    /* Palette names are available from the core without SDL, system directory and allocations. */
    for (preset = TKUI_THEME_GOLD; preset < TKUI_THEME_PRESET_COUNT; ++preset)
    {
        char name[32];
        const char *utf8 = tkui_theme_preset_name_utf8((tkui_theme_preset)preset);
        const wchar_t *wide = tkui_theme_preset_name((tkui_theme_preset)preset);
        CHECK(utf8 && wide);
        CHECK(tkui_wide_to_utf8(wide, name, sizeof(name)) > 0);
        CHECK(!strcmp(name, utf8));
    }
    CHECK(!tkui_theme_preset_name_utf8((tkui_theme_preset)-1));
    CHECK(!tkui_theme_preset_name_utf8(TKUI_THEME_PRESET_COUNT));
    test_roundtrip();
    test_limits_and_errors();
    test_style();
    return failures ? 1 : 0;
}
