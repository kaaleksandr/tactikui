/** @file @brief Snapshot of font files: total budget, independent faces and lifetime. */
/* The standard C99 CRT is used for custom ASCII paths of test files. */
#define _CRT_SECURE_NO_WARNINGS
#include "../../src/platform/tkui_text_internal.h"
#include <stdio.h>
#include <string.h>

/** @brief Number of breached checks of the current process. */
static int failures;

/**
 * @brief Accepts violation without disabling checks in Release.
 * @param condition Nonzero on success.
 * @param expression Borrowed description with zero; not NULL.
 * @param line Source line number.
 * @return Nothing; increases failures and prints the reason when an error occurs.
 */
static void check(int condition, const char *expression, int line)
{
    if (!condition)
    {
        ++failures;
        fprintf(stderr, "%d: %s\n", line, expression);
    }
}

/** @brief Calculates the condition exactly once. */
#define CHECK(expression) check((expression) != 0, #expression, __LINE__)

/**
 * @brief Copies its own small fixture to a separate file of the current test.
 * @param fixture Borrowed ASCII name of an existing fixture; not NULL.
 * @param path Borrowing ASCII name of the own output file; not NULL.
 * @return The number of bytes copied, 0 on error; both FILE are closed.
 */
static size_t copy_fixture(const char *fixture, const char *path)
{
    FILE *source = fopen(fixture, "rb");
    FILE *output = fopen(path, "wb");
    unsigned char buffer[1024];
    size_t count, total = 0;
    int failed = !source || !output;
    if (!failed)
    {
        while ((count = fread(buffer, 1, sizeof(buffer), source)) != 0)
        {
            if (fwrite(buffer, 1, count, output) != count)
            {
                failed = 1;
                break;
            }
            total += count;
        }
        failed |= ferror(source) != 0;
    }
    if (source)
    {
        failed |= fclose(source) != 0;
    }
    if (output)
    {
        failed |= fclose(output) != 0;
    }
    CHECK(!failed && total != 0);
    return failed ? 0 : total;
}

/**
 * @brief Checks the size and coverage of the finished font independently of other faces and files.
 * @param font Borrowed font or NULL if previously failed to prepare.
 * @param size Expected em BDF 1..512 physical pixels.
 * @return Nothing; the temporary layout is released with any result.
 */
static void check_font(tkui_text_font *font, int size)
{
    tkui_text_layout *layout = NULL;
    tkui_text_metrics metrics;
    CHECK(tkui_text_layout_create(font, "A\xd0\x96", TKUI_TEXT_AUTO, &layout) == TKUI_TEXT_OK);
    if (layout)
    {
        CHECK(tkui_text_layout_metrics(layout, &metrics) == TKUI_TEXT_OK);
        CHECK(metrics.missing_glyphs == 0 && metrics.advance == size * 2);
        CHECK(metrics.ink_width == size * 2 && metrics.ink_height == size);
    }
    tkui_text_layout_destroy(layout);
}

/**
 * @brief Checks immutable snapshot, clear, partial failback and fallback after owner release.
 * @return Nothing; frees all fonts, cache, and your own copy of the file.
 */
static void test_snapshot(void)
{
    tkui_text_font_cache *cache = NULL;
    tkui_text_font *small = NULL, *large = NULL, *third = NULL, *rejected = NULL;
    FILE *output;
    size_t bytes = copy_fixture("bitmap-fixture.bdf", "font-cache-snapshot.bdf");
    CHECK(tkui_text_font_cache_create(&cache) == TKUI_TEXT_OK);
    if (!cache || !bytes)
    {
        tkui_text_font_cache_destroy(cache);
        remove("font-cache-snapshot.bdf");
        return;
    }
    CHECK(tkui_text_font_open_face_cached(cache, "font-cache-snapshot.bdf", 0, 16, &small) ==
          TKUI_TEXT_OK);
    CHECK(tkui_text_font_open_face_cached(cache, "font-cache-snapshot.bdf", 0, 32, &large) ==
          TKUI_TEXT_OK);
    CHECK(tkui_text_font_cache_bytes(cache) == bytes);
    check_font(small, 16);
    check_font(large, 32);
    check_font(small, 16);
    output = fopen("font-cache-snapshot.bdf", "wb");
    CHECK(output != NULL);
    if (output)
    {
        CHECK(fputs("invalid font", output) >= 0);
        CHECK(fclose(output) == 0);
    }
    CHECK(tkui_text_font_open_face_cached(cache, "font-cache-snapshot.bdf", 0, 24, &third) ==
          TKUI_TEXT_OK);
    check_font(third, 24);
    CHECK(tkui_text_font_cache_bytes(cache) == bytes);
    tkui_text_font_cache_clear(cache);
    CHECK(tkui_text_font_cache_bytes(cache) == 0);
    CHECK(tkui_text_font_open_face_cached(cache, "font-cache-snapshot.bdf", 0, 16, &rejected) ==
          TKUI_TEXT_FORMAT);
    CHECK(rejected == NULL && tkui_text_font_cache_bytes(cache) == 0);
    check_font(small, 16);
    check_font(large, 32);
    CHECK(copy_fixture("bitmap-fixture.bdf", "font-cache-snapshot.bdf") == bytes);
    tkui_text_font_cache_destroy(cache);
    /* The only cache owners are now fonts; resolver can still add fallbacks. */
    CHECK(tkui_text_font_add_fallback(small, "font-cache-snapshot.bdf") == TKUI_TEXT_OK);
    CHECK(remove("font-cache-snapshot.bdf") == 0);
    CHECK(tkui_text_font_add_fallback(large, "font-cache-snapshot.bdf") == TKUI_TEXT_OK);
    check_font(small, 16);
    check_font(large, 32);
    tkui_text_font_destroy(third);
    tkui_text_font_destroy(large);
    tkui_text_font_destroy(small);
}

/**
 * @brief Checks the record limit and private snapshot when the cache is full.
 * @return Nothing; clears the cache and deletes only the files created by this test.
 */
static void test_capacity(void)
{
    tkui_text_font_cache *cache = NULL;
    size_t bytes = 0;
    int index;
    CHECK(tkui_text_font_cache_create(&cache) == TKUI_TEXT_OK);
    if (!cache)
    {
        return;
    }
    for (index = 0; index < 65; ++index)
    {
        char path[64];
        tkui_text_font *font = NULL;
        snprintf(path, sizeof(path), "font-cache-capacity-%d.bdf", index);
        bytes = copy_fixture("bitmap-fixture.bdf", path);
        CHECK(tkui_text_font_open_face_cached(cache, path, 0, 16, &font) == TKUI_TEXT_OK);
        check_font(font, 16);
        tkui_text_font_destroy(font);
        CHECK(remove(path) == 0);
        if (index < 64)
        {
            CHECK(tkui_text_font_open_face_cached(cache, path, 0, 16, &font) == TKUI_TEXT_OK);
        }
        else
        {
            CHECK(tkui_text_font_open_face_cached(cache, path, 0, 16, &font) == TKUI_TEXT_IO);
        }
        tkui_text_font_destroy(font);
    }
    CHECK(tkui_text_font_cache_bytes(cache) == bytes * 64);
    tkui_text_font_cache_destroy(cache);
}

/**
 * @brief Creates a valid TTF with a tail up to a maximum of 32 MiB without a large working array.
 * @param path Borrowing ASCII name of the own file; not NULL.
 * @return Nothing; preparation errors are taken into account by the general check.
 */
static void make_large_fixture(const char *path)
{
    FILE *file;
    CHECK(copy_fixture("caret-fixture.ttf", path) != 0);
    file = fopen(path, "r+b");
    CHECK(file != NULL);
    if (file)
    {
        CHECK(fseek(file, 32L * 1024 * 1024 - 1, SEEK_SET) == 0);
        CHECK(fputc(0, file) != EOF);
        CHECK(fclose(file) == 0);
    }
}

/**
 * @brief Checks the 64 MiB cache budget and the preservation of the logical chain budget when sharing.
 * @return Nothing; frees fonts/cache and only its own three files.
 */
static void test_byte_budget(void)
{
    tkui_text_font_cache *cache = NULL;
    tkui_text_font *first = NULL, *second = NULL, *private_font = NULL;
    make_large_fixture("font-cache-large-1.ttf");
    make_large_fixture("font-cache-large-2.ttf");
    CHECK(copy_fixture("bitmap-fixture.bdf", "font-cache-budget.bdf") != 0);
    CHECK(tkui_text_font_cache_create(&cache) == TKUI_TEXT_OK);
    if (cache)
    {
        CHECK(tkui_text_font_open_face_cached(cache, "font-cache-large-1.ttf", 0, 16, &first) ==
              TKUI_TEXT_OK);
        CHECK(tkui_text_font_open_face_cached(cache, "font-cache-large-2.ttf", 0, 16, &second) ==
              TKUI_TEXT_OK);
        CHECK(tkui_text_font_cache_bytes(cache) == 64u * 1024 * 1024);
        CHECK(tkui_text_font_add_fallback(first, "font-cache-large-2.ttf") == TKUI_TEXT_OK);
        CHECK(tkui_text_font_add_fallback(first, "font-cache-large-1.ttf") == TKUI_TEXT_LIMIT);
        CHECK(tkui_text_font_open_face_cached(
                  cache, "font-cache-budget.bdf", 0, 16, &private_font) == TKUI_TEXT_OK);
        CHECK(tkui_text_font_cache_bytes(cache) == 64u * 1024 * 1024);
        CHECK(remove("font-cache-budget.bdf") == 0);
        check_font(private_font, 16);
        tkui_text_font_destroy(private_font);
        private_font = NULL;
        CHECK(tkui_text_font_open_face_cached(
                  cache, "font-cache-budget.bdf", 0, 16, &private_font) == TKUI_TEXT_IO);
    }
    tkui_text_font_destroy(private_font);
    tkui_text_font_destroy(second);
    tkui_text_font_destroy(first);
    tkui_text_font_cache_destroy(cache);
    CHECK(remove("font-cache-large-1.ttf") == 0);
    CHECK(remove("font-cache-large-2.ttf") == 0);
    remove("font-cache-budget.bdf");
}

/**
 * @brief Runs headless ownership checks without the window system and system directory.
 * @return Zero for success, one for contract breach.
 */
int main(void)
{
    tkui_text_font *font = NULL;
    CHECK(tkui_text_font_cache_create(NULL) == TKUI_TEXT_ARGUMENT);
    CHECK(tkui_text_font_cache_bytes(NULL) == 0);
    tkui_text_font_cache_clear(NULL);
    tkui_text_font_cache_destroy(NULL);
    CHECK(tkui_text_font_open_face_cached(NULL, NULL, 0, 16, &font) == TKUI_TEXT_ARGUMENT);
    CHECK(font == NULL);
    test_snapshot();
    test_capacity();
    test_byte_budget();
    return failures ? 1 : 0;
}
