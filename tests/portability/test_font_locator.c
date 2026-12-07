/** @file test_font_locator.c @brief System families, selection, Unicode and atomic failures. */
#include "../../src/platform/tkui_font_locator_internal.h"
#include <tactik/tkui_unicode.h>
#include "../tkui_test_hooks.h"
#ifdef TACTIK_LOCATOR_TEXT_TEST
#include "../../src/platform/tkui_text.h"
#include "../../src/platform/tkui_system_text.h"
#endif
#include <stdio.h>
#include <string.h>

/** @brief The number of violations of the independent C ABI directory. */
static int failures;

/**
 * @brief Accounts for violation with expression and string.
 * @param condition A verifiable sign of success.
 * @param expression Borrowed description with zero; not NULL.
 * @param line Source line number of the check.
 * @return No return value. Increments failures on error.
 */
static void check(int condition, const char *expression, int line)
{
    if (!condition)
    {
        ++failures;
        fprintf(stderr, "%d: %s\n", line, expression);
    }
}

/** @brief Calculates the condition once independent of NDEBUG. */
#define CHECK(expression) check((expression) != 0, #expression, __LINE__)

/**
 * @brief Checks Unicode, sorting, exact duplicates, atomicity of the pool, and the limit of the list.
 * @return Returns nothing; all checks are performed without the system directory and display.
 */
static void test_family_list(void)
{
    size_t baseline = tkui_test_live_allocations();
    tkui_font_family_list *families = NULL;
    char name[258];
    int index, attempt;
    CHECK(tkui_font_family_list_create(NULL) == TKUI_ERROR_ARGUMENT);
    tkui_test_fail_allocations_after(0);
    CHECK(tkui_font_family_list_create(&families) == TKUI_ERROR_MEMORY && !families);
    tkui_test_reset_allocations();
    CHECK(tkui_font_family_list_create(&families) == TKUI_OK);
    if (!families)
    {
        return;
    }
    for (attempt = 0; attempt < 2; ++attempt)
    {
        tkui_test_fail_allocations_after((size_t)attempt);
        CHECK(tkui_font_family_list_add(families, "A") == TKUI_ERROR_MEMORY);
        tkui_test_reset_allocations();
        CHECK(!families->count && !families->capacity && !families->names);
    }
    CHECK(tkui_font_family_list_add(families, "Шрифт 🚀") == TKUI_OK);
    CHECK(tkui_font_family_list_add(families, "arial") == TKUI_OK);
    CHECK(tkui_font_family_list_add(families, "Arial") == TKUI_OK);
    tkui_test_fail_allocations_after(0);
    CHECK(tkui_font_family_list_add(families, "Arial") == TKUI_OK);
    tkui_test_reset_allocations();
    CHECK(families->count == 3);
    CHECK(!strcmp(families->names[0], "Arial") && !strcmp(families->names[1], "arial"));
    CHECK(!strcmp(families->names[2], "Шрифт 🚀"));
    CHECK(tkui_font_family_list_add(NULL, "A") == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_font_family_list_add(families, NULL) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_font_family_list_add(families, "") == TKUI_ERROR_FORMAT);
    CHECK(tkui_font_family_list_add(families, "bad\xc0\x80") == TKUI_ERROR_FORMAT);
    memset(name, 'a', 257);
    name[257] = 0;
    CHECK(tkui_font_family_list_add(families, name) == TKUI_ERROR_FORMAT);
    name[256] = 0;
    CHECK(tkui_font_family_list_add(families, name) == TKUI_OK);
    name[0] = 'z';
    CHECK(strlen(families->names[1]) == 256 && families->names[1][0] == 'a');
    for (index = 0; index < 12; ++index)
    {
        snprintf(name, sizeof(name), "Font-%02d", index);
        CHECK(tkui_font_family_list_add(families, name) == TKUI_OK);
    }
    CHECK(families->count == 16 && families->capacity == 16);
    for (attempt = 0; attempt < 2; ++attempt)
    {
        char **previous = families->names;
        tkui_test_fail_allocations_after((size_t)attempt);
        CHECK(tkui_font_family_list_add(families, "ZZ-new-family") == TKUI_ERROR_MEMORY);
        tkui_test_reset_allocations();
        CHECK(families->names == previous && families->count == 16 && families->capacity == 16);
        CHECK(!strcmp(families->names[0], "Arial"));
    }
    tkui_font_family_list_destroy(families);
    families = NULL;
    CHECK(tkui_font_family_list_create(&families) == TKUI_OK);
    if (!families)
    {
        return;
    }
    for (index = 4095; index >= 0; --index)
    {
        snprintf(name, sizeof(name), "Family-%04d", index);
        CHECK(tkui_font_family_list_add(families, name) == TKUI_OK);
    }
    CHECK(families->count == 4096 && families->capacity == 4096);
    CHECK(tkui_font_family_list_add(families, "Family-0000") == TKUI_OK);
    CHECK(tkui_font_family_list_add(families, "Family-4096") == TKUI_ERROR_UNSUPPORTED);
    CHECK(families->count == 4096);
    CHECK(!strcmp(families->names[0], "Family-0000"));
    CHECK(!strcmp(families->names[4095], "Family-4095"));
    tkui_font_family_list_destroy(families);
    tkui_font_family_list_destroy(NULL);
    CHECK(tkui_test_live_allocations() == baseline);
}

/**
 * @brief Checks for actual enumeration, all self-fails, and directory independence.
 * @return Returns nothing; the list is released after its system provider is destroyed.
 */
static void test_system_families(void)
{
    size_t baseline = tkui_test_live_allocations(), owned, index, attempt, count;
    tkui_font_locator *locator = NULL;
    tkui_font_family_list *families = NULL, *next = NULL;
    tkui_font_match *match = NULL;
    tkui_font_request request = { 0 };
    int succeeded = 0;
    CHECK(tkui_font_locator_create(&locator) == TKUI_OK);
    if (!locator)
    {
        return;
    }
    CHECK(tkui_font_locator_list_families(NULL, &families) == TKUI_ERROR_ARGUMENT && !families);
    CHECK(tkui_font_locator_list_families(locator, NULL) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_font_locator_list_families(locator, &families) == TKUI_OK);
    if (!families)
    {
        tkui_font_locator_destroy(locator);
        return;
    }
    count = families->count;
    CHECK(count > 0 && count <= 4096);
    for (index = 0; index < count; ++index)
    {
        CHECK(families->names[index][0] && strlen(families->names[index]) <= 256);
        CHECK(tkui_utf8_validate(families->names[index]));
        if (index)
        {
            CHECK(strcmp(families->names[index - 1], families->names[index]) < 0);
        }
    }
    owned = tkui_test_live_allocations();
    for (attempt = 0; attempt < count + 16; ++attempt)
    {
        tkui_status status;
        tkui_test_fail_allocations_after(attempt);
        status = tkui_font_locator_list_families(locator, &next);
        tkui_test_reset_allocations();
        if (status == TKUI_OK)
        {
            CHECK(next && next->count == count);
            for (index = 0; next && index < count; ++index)
            {
                CHECK(!strcmp(families->names[index], next->names[index]));
            }
            tkui_font_family_list_destroy(next);
            next = NULL;
            succeeded = 1;
            break;
        }
        CHECK(status == TKUI_ERROR_MEMORY && !next);
        CHECK(tkui_test_live_allocations() == owned);
    }
    CHECK(succeeded && tkui_test_live_allocations() == owned);
    if (count)
    {
        request.family = families->names[count / 2];
        CHECK(tkui_font_locator_match(locator, &request, &match) == TKUI_OK);
        CHECK(match && match->path && tkui_utf8_validate(match->path));
        tkui_font_match_destroy(match);
    }
    tkui_font_locator_destroy(locator);
    if (count)
    {
        CHECK(tkui_utf8_validate(families->names[0]));
    }
    tkui_font_family_list_destroy(families);
    CHECK(tkui_test_live_allocations() == baseline);
}

/**
 * @brief Tests the functionality of the copied path/index after closing the directory.
 * @param match Borrowed independent result; not NULL.
 * @return Returns nothing; if text is available, checks for actual Latin/Cyrillic coverage.
 */
static void verify_file(const tkui_font_match *match)
{
    CHECK(match && match->path && tkui_utf8_validate(match->path));
    if (!match)
    {
        return;
    }
    CHECK(match->face_index >= 0 && match->face_index <= 65535);
#ifdef TACTIK_LOCATOR_TEXT_TEST
    {
        tkui_text_font *font = NULL;
        tkui_text_layout *layout = NULL;
        tkui_text_metrics metrics;
        CHECK(tkui_text_font_open_face(match->path, match->face_index, 21, &font) == TKUI_TEXT_OK);
        if (font)
        {
            CHECK(tkui_text_layout_create(font, "A\xd0\x96", TKUI_TEXT_LTR, &layout) ==
                  TKUI_TEXT_OK);
            CHECK(tkui_text_layout_metrics(layout, &metrics) == TKUI_TEXT_OK &&
                  !metrics.missing_glyphs && metrics.advance > 0);
        }
        tkui_text_layout_destroy(layout);
        tkui_text_font_destroy(font);
    }
#endif
}

/**
 * @brief Checks for errors in the query before calling the directory and discarding the mandatory exit.
 * @param locator Borrowed live directory; not NULL.
 * @return Returns nothing; the catalog and number of live allocations are preserved.
 */
static void test_arguments(tkui_font_locator *locator)
{
    const uint32_t scalar = 0xd800;
    tkui_font_request request = { 0 };
    tkui_font_match *match = NULL;
    char long_family[258];
    size_t before = tkui_test_live_allocations();
    CHECK(tkui_font_locator_match(NULL, &request, &match) == TKUI_ERROR_ARGUMENT && !match);
    CHECK(tkui_font_locator_match(locator, NULL, &match) == TKUI_ERROR_ARGUMENT && !match);
    CHECK(tkui_font_locator_match(locator, &request, NULL) == TKUI_ERROR_ARGUMENT);
    request.weight = 1001;
    CHECK(tkui_font_locator_match(locator, &request, &match) == TKUI_ERROR_ARGUMENT && !match);
    request.weight = 0;
    request.italic = -1;
    CHECK(tkui_font_locator_match(locator, &request, &match) == TKUI_ERROR_ARGUMENT && !match);
    request.italic = 0;
    request.count = 1;
    CHECK(tkui_font_locator_match(locator, &request, &match) == TKUI_ERROR_ARGUMENT && !match);
    request.codepoints = &scalar;
    CHECK(tkui_font_locator_match(locator, &request, &match) == TKUI_ERROR_ARGUMENT && !match);
    request.count = 65;
    CHECK(tkui_font_locator_match(locator, &request, &match) == TKUI_ERROR_ARGUMENT && !match);
    request.count = 0;
    request.family = "bad\xc0\x80";
    CHECK(tkui_font_locator_match(locator, &request, &match) == TKUI_ERROR_ARGUMENT && !match);
    memset(long_family, 'a', sizeof(long_family));
    long_family[257] = 0;
    request.family = long_family;
    CHECK(tkui_font_locator_match(locator, &request, &match) == TKUI_ERROR_ARGUMENT && !match);
    CHECK(tkui_test_live_allocations() == before);
}

#ifdef TACTIK_LOCATOR_TEXT_TEST
/**
 * @brief Checks for actual automatic fallback and release of the font directory.
 * @param fixture A non-zero value selects an isolated TTC instead of the system directory.
 * @return Returns nothing; checks for leaks and atomicity of failures.
 */
static void test_system_fallback(int fixture)
{
    tkui_text_font *font = NULL;
    tkui_text_layout *layout = NULL;
    tkui_text_metrics metrics;
    size_t baseline = tkui_test_live_allocations(), owned, attempt;
    int succeeded = 0;
    const char *family = fixture ? "Tactik Collection Alternate" : NULL;
    CHECK(tkui_text_font_open("caret-fixture.ttf", 100, &font) == TKUI_TEXT_OK);
    if (!font)
    {
        return;
    }
    CHECK(tkui_text_font_enable_system_fallback(NULL, family, 400, 0) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_text_font_enable_system_fallback(font, "\xc0\xaf", 400, 0) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_text_font_enable_system_fallback(font, family, 1001, 0) == TKUI_ERROR_ARGUMENT);
    for (attempt = 0; attempt < 8; ++attempt)
    {
        tkui_status status;
        tkui_test_fail_allocations_after(attempt);
        status = tkui_text_font_enable_system_fallback(font, family, 400, 0);
        tkui_test_reset_allocations();
        if (status == TKUI_OK)
        {
            succeeded = 1;
            break;
        }
        CHECK(status == TKUI_ERROR_MEMORY && tkui_test_live_allocations() == baseline);
    }
    CHECK(succeeded);
    owned = tkui_test_live_allocations();
    tkui_test_fail_allocations_after(0);
    CHECK(tkui_text_font_enable_system_fallback(font, family, 700, 1) == TKUI_ERROR_MEMORY);
    tkui_test_reset_allocations();
    CHECK(tkui_test_live_allocations() == owned);
    succeeded = 0;
    for (attempt = 0; attempt < 10; ++attempt)
    {
        tkui_text_status status;
        tkui_test_fail_allocations_after(attempt);
        status = tkui_text_layout_create(font, "AA", TKUI_TEXT_LTR, &layout);
        tkui_test_reset_allocations();
        if (status == TKUI_TEXT_OK)
        {
            succeeded = 1;
            break;
        }
        CHECK(status == TKUI_TEXT_MEMORY && !layout);
        CHECK(tkui_test_live_allocations() == owned);
    }
    CHECK(succeeded);
    CHECK(tkui_text_layout_metrics(layout, &metrics) == TKUI_TEXT_OK && !metrics.missing_glyphs);
    if (fixture)
    {
        CHECK(metrics.advance == 300);
    }
    tkui_text_layout_destroy(layout);
    layout = NULL;
    CHECK(tkui_text_layout_create(font, "\xd0\x96", TKUI_TEXT_LTR, &layout) == TKUI_TEXT_OK);
    CHECK(tkui_text_layout_metrics(layout, &metrics) == TKUI_TEXT_OK);
    CHECK(metrics.missing_glyphs == (fixture ? 1u : 0u));
    tkui_text_font_destroy(font);
    CHECK(tkui_test_live_allocations() == baseline);
    CHECK(tkui_text_layout_metrics(layout, &metrics) == TKUI_TEXT_OK);
    tkui_text_layout_destroy(layout);
}
#endif

/**
 * @brief Tests a separate Fontconfig process with its own TTC and no system fonts.
 * @return 0 if face/coating is correct, otherwise 1; global configurations remain unchanged.
 */
static int test_fixture(void)
{
    const uint32_t present = 'A', absent = 0x416;
    tkui_font_request request = { "Tactik Collection Alternate", 400, 0, &present, 1 };
    tkui_font_locator *locator = NULL;
    tkui_font_match *match = NULL, *missing = NULL;
#ifdef TACTIK_LOCATOR_TEXT_TEST
    test_system_fallback(1);
#endif
    CHECK(tkui_font_locator_create(&locator) == TKUI_OK);
    if (!locator)
    {
        return 1;
    }
    CHECK(tkui_font_locator_match(locator, &request, &match) == TKUI_OK);
    CHECK(match && match->face_index == 1 && strstr(match->path, "collection-fixture.ttc"));
    request.codepoints = &absent;
    CHECK(tkui_font_locator_match(locator, &request, &missing) == TKUI_ERROR_UNSUPPORTED &&
          !missing);
    tkui_font_locator_destroy(locator);
#ifdef TACTIK_LOCATOR_TEXT_TEST
    if (match)
    {
        tkui_text_font *font = NULL;
        tkui_text_layout *layout = NULL;
        tkui_text_metrics metrics;
        CHECK(tkui_text_font_open_face(match->path, match->face_index, 100, &font) == TKUI_TEXT_OK);
        CHECK(tkui_text_layout_create(font, "A", TKUI_TEXT_LTR, &layout) == TKUI_TEXT_OK);
        CHECK(tkui_text_layout_metrics(layout, &metrics) == TKUI_TEXT_OK &&
              metrics.advance == 150 && !metrics.missing_glyphs);
        tkui_text_layout_destroy(layout);
        tkui_text_font_destroy(font);
    }
#endif
    tkui_font_match_destroy(match);
    return failures ? 1 : 0;
}

/**
 * @brief Checks the actual local directory, independent ownership, and all its failover stages.
 * @param argc The number of CRT arguments; 1 or 2.
 * @param argv Borrowing arguments; --fixture selects a separate process with a test Fontconfig.
 * @return 0 on success, otherwise 1; does not require a window and does not change the global Fontconfig/COM configuration.
 */
int main(int argc, char **argv)
{
    const uint32_t points[] = { 'A', 0x416, 0x200d, 0xfe0f };
    tkui_font_request request = { NULL, 400, 0, points, 4 };
    tkui_font_locator *locator = NULL;
    tkui_font_match *match = NULL;
    size_t baseline = tkui_test_live_allocations(), attempt, owned;
    int succeeded = 0;
    if (argc == 2 && strcmp(argv[1], "--fixture") == 0)
    {
        return test_fixture();
    }
    test_family_list();
    test_system_families();
#ifdef TACTIK_LOCATOR_TEXT_TEST
    test_system_fallback(0);
#endif
    CHECK(tkui_font_locator_create(NULL) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_font_locator_create_for_text(NULL) == TKUI_ERROR_ARGUMENT);
    tkui_font_locator_destroy(NULL);
    tkui_font_match_destroy(NULL);
    tkui_test_fail_allocations_after(0);
    CHECK(tkui_font_locator_create(&locator) == TKUI_ERROR_MEMORY && !locator);
    CHECK(tkui_font_locator_create_for_text(&locator) == TKUI_ERROR_MEMORY && !locator);
    tkui_test_reset_allocations();
    CHECK(tkui_test_live_allocations() == baseline);
    CHECK(tkui_font_locator_create(&locator) == TKUI_OK);
    if (!locator)
    {
        return 1;
    }
    test_arguments(locator);
    CHECK(tkui_font_locator_match(locator, &request, &match) == TKUI_OK);
    tkui_font_locator_destroy(locator);
    locator = NULL;
    verify_file(match);
    tkui_font_match_destroy(match);
    match = NULL;
    CHECK(tkui_test_live_allocations() == baseline);
    CHECK(tkui_font_locator_create(&locator) == TKUI_OK);
    if (!locator)
    {
        return 1;
    }
    owned = tkui_test_live_allocations();
    for (attempt = 0; attempt < 8; ++attempt)
    {
        tkui_status status;
        tkui_test_fail_allocations_after(attempt);
        status = tkui_font_locator_match(locator, &request, &match);
        tkui_test_reset_allocations();
        if (status == TKUI_OK)
        {
            CHECK(attempt >= 2);
            tkui_font_match_destroy(match);
            match = NULL;
            succeeded = 1;
            break;
        }
        CHECK(status == TKUI_ERROR_MEMORY && !match);
        CHECK(tkui_test_live_allocations() == owned);
    }
    CHECK(succeeded && tkui_test_live_allocations() == owned);
    request.family = "Tactik deliberately absent font family";
    request.weight = 700;
    request.italic = 1;
    CHECK(tkui_font_locator_match(locator, &request, &match) == TKUI_OK);
    verify_file(match);
    tkui_font_match_destroy(match);
    match = NULL;
    request.family = "\xd0\xa8\xd1\x80\xd0\xb8\xd1\x84\xd1\x82 Tactik absent";
    CHECK(tkui_font_locator_match(locator, &request, &match) == TKUI_OK);
    verify_file(match);
    tkui_font_match_destroy(match);
    tkui_font_locator_destroy(locator);
    CHECK(tkui_test_live_allocations() == baseline);
    /* A text directory retains ownership of the path after its destruction. */
    locator = NULL;
    match = NULL;
    request.family = NULL;
    request.weight = 400;
    request.italic = 0;
    CHECK(tkui_font_locator_create_for_text(&locator) == TKUI_OK);
    if (locator)
    {
        CHECK(tkui_font_locator_match(locator, &request, &match) == TKUI_OK);
        tkui_font_locator_destroy(locator);
        verify_file(match);
        tkui_font_match_destroy(match);
    }
    CHECK(tkui_test_live_allocations() == baseline);
    return failures ? 1 : 0;
}
