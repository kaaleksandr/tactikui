/** @file test_text_fallback.c @brief Checks the choice of fallback, metrics, and independent string lifetime. */
#include "../../src/platform/tkui_text_internal.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/** @brief The number of fallback contract violations. */
static int failures;

/**
 * @brief Logs a violation with the call location.
 * @param condition The condition to be tested; zero means error.
 * @param expression Borrowed description with zero; not NULL.
 * @param line The call line number.
 * @return Returns nothing; increases failures.
 */
static void check(int condition, const char *expression, int line)
{
    if (!condition)
    {
        ++failures;
        fprintf(stderr, "line %d: %s\n", line, expression);
    }
}

/** @brief Calculates the expression once and saves the diagnostics. */
#define CHECK(expression) check((expression) != 0, #expression, __LINE__)

/**
 * @brief Compares the glyph bitmap of two lines, matching their baselines regardless of line height.
 * @param first Borrowed layout with fallback; not NULL.
 * @param second The borrowed reference layout of the selected file; not NULL.
 * @return Returns nothing; the temporary framebuffers are released at any exit.
 */
static void compare_baselines(const tkui_text_layout *first, const tkui_text_layout *second)
{
    tkui_text_metrics a, b;
    uint32_t *pixels_a, *pixels_b;
    int baseline_x, baseline_y, width, height;
    size_t count, index;
    CHECK(tkui_text_layout_metrics(first, &a) == TKUI_TEXT_OK);
    CHECK(tkui_text_layout_metrics(second, &b) == TKUI_TEXT_OK);
    baseline_x = (a.baseline_x > b.baseline_x ? a.baseline_x : b.baseline_x) + 20;
    baseline_y = (a.baseline_y > b.baseline_y ? a.baseline_y : b.baseline_y) + 20;
    width = baseline_x +
            (a.width - a.baseline_x > b.width - b.baseline_x ? a.width - a.baseline_x
                                                             : b.width - b.baseline_x) +
            20;
    height = baseline_y +
             (a.height - a.baseline_y > b.height - b.baseline_y ? a.height - a.baseline_y
                                                                : b.height - b.baseline_y) +
             20;
    count = (size_t)width * height;
    pixels_a = (uint32_t *)malloc(count * sizeof(uint32_t));
    pixels_b = (uint32_t *)malloc(count * sizeof(uint32_t));
    CHECK(pixels_a && pixels_b);
    if (pixels_a && pixels_b)
    {
        for (index = 0; index < count; ++index)
        {
            pixels_a[index] = pixels_b[index] = 0xff102030u;
        }
        CHECK(tkui_text_draw(first,
                             pixels_a,
                             width,
                             height,
                             (size_t)width,
                             baseline_x - a.baseline_x,
                             baseline_y - a.baseline_y,
                             0xeeeef0u,
                             NULL) == TKUI_TEXT_OK);
        CHECK(tkui_text_draw(second,
                             pixels_b,
                             width,
                             height,
                             (size_t)width,
                             baseline_x - b.baseline_x,
                             baseline_y - b.baseline_y,
                             0xeeeef0u,
                             NULL) == TKUI_TEXT_OK);
        CHECK(memcmp(pixels_a, pixels_b, count * sizeof(uint32_t)) == 0);
    }
    free(pixels_a);
    free(pixels_b);
}

/**
 * @brief Checks independent TTC faces of the common snapshot, TTF reference and failure of chain change.
 * @return Returns nothing; releases all fonts/layout and takes into account failures.
 */
static void test_collection_faces(void)
{
    tkui_text_font *first = NULL, *second = NULL, *reference = NULL, *failed = NULL;
    tkui_text_font_cache *cache = NULL;
    size_t cached_bytes;
    tkui_text_layout *original = NULL, *wide = NULL, *expected = NULL;
    tkui_text_layout *missing = NULL, *resolved = NULL, *expected_a = NULL;
    tkui_text_metrics metrics;
    int index;
    CHECK(tkui_text_font_cache_create(&cache) == TKUI_TEXT_OK);
    CHECK(tkui_text_font_open_face_cached(cache, "collection-fixture.ttc", 0, 100, &first) ==
          TKUI_TEXT_OK);
    cached_bytes = tkui_text_font_cache_bytes(cache);
    CHECK(tkui_text_font_open_face_cached(cache, "collection-fixture.ttc", 1, 100, &second) ==
          TKUI_TEXT_OK);
    CHECK(cached_bytes != 0 && tkui_text_font_cache_bytes(cache) == cached_bytes);
    CHECK(tkui_text_font_open_face_cached(cache, "collection-fixture.ttc", 2, 100, &failed) ==
          TKUI_TEXT_FORMAT);
    CHECK(failed == NULL && tkui_text_font_cache_bytes(cache) == cached_bytes);
    tkui_text_font_cache_destroy(cache);
    CHECK(tkui_text_font_open("collection-alternate.ttf", 100, &reference) == TKUI_TEXT_OK);
    if (!first || !second || !reference)
    {
        tkui_text_font_destroy(first);
        tkui_text_font_destroy(second);
        tkui_text_font_destroy(reference);
        return;
    }
    failed = first;
    CHECK(tkui_text_font_open_face("collection-fixture.ttc", -1, 100, &failed) ==
          TKUI_TEXT_ARGUMENT);
    CHECK(failed == NULL);
    failed = first;
    CHECK(tkui_text_font_open_face("collection-fixture.ttc", 65536, 100, &failed) ==
          TKUI_TEXT_ARGUMENT);
    CHECK(failed == NULL);
    CHECK(tkui_text_font_open_face("collection-fixture.ttc", 2, 100, &failed) == TKUI_TEXT_FORMAT);
    CHECK(failed == NULL);
    CHECK(tkui_text_font_open_face("caret-fixture.ttf", 1, 100, &failed) == TKUI_TEXT_FORMAT);
    CHECK(failed == NULL);
    CHECK(tkui_text_layout_create(first, "l", TKUI_TEXT_LTR, &original) == TKUI_TEXT_OK);
    CHECK(tkui_text_layout_create(second, "l", TKUI_TEXT_LTR, &wide) == TKUI_TEXT_OK);
    CHECK(tkui_text_layout_create(reference, "l", TKUI_TEXT_LTR, &expected) == TKUI_TEXT_OK);
    CHECK(tkui_text_layout_create(first, "A", TKUI_TEXT_LTR, &missing) == TKUI_TEXT_OK);
    CHECK(tkui_text_layout_create(reference, "A", TKUI_TEXT_LTR, &expected_a) == TKUI_TEXT_OK);
    CHECK(tkui_text_layout_metrics(original, &metrics) == TKUI_TEXT_OK && metrics.advance == 100);
    CHECK(tkui_text_layout_metrics(wide, &metrics) == TKUI_TEXT_OK && metrics.advance == 150);
    CHECK(tkui_text_layout_metrics(missing, &metrics) == TKUI_TEXT_OK &&
          metrics.missing_glyphs == 1);
    CHECK(tkui_text_font_add_fallback_face(first, "collection-fixture.ttc", -1) ==
          TKUI_TEXT_ARGUMENT);
    CHECK(tkui_text_font_add_fallback_face(first, "collection-fixture.ttc", 65536) ==
          TKUI_TEXT_ARGUMENT);
    CHECK(tkui_text_font_add_fallback_face(first, "collection-fixture.ttc", 2) == TKUI_TEXT_FORMAT);
    CHECK(tkui_text_font_add_fallback_face(first, "collection-fixture.ttc", 1) == TKUI_TEXT_OK);
    CHECK(tkui_text_layout_create(first, "A", TKUI_TEXT_LTR, &resolved) == TKUI_TEXT_OK);
    CHECK(tkui_text_layout_metrics(resolved, &metrics) == TKUI_TEXT_OK && !metrics.missing_glyphs &&
          metrics.advance == 150);
    /* Failed parties do not use the 16 slots; different parties count their own bytes of the file. */
    for (index = 1; index < 16; ++index)
    {
        CHECK(tkui_text_font_add_fallback_face(first, "collection-fixture.ttc", index % 2) ==
              TKUI_TEXT_OK);
    }
    CHECK(tkui_text_font_add_fallback_face(first, "collection-fixture.ttc", 0) == TKUI_TEXT_LIMIT);
    tkui_text_font_destroy(first);
    tkui_text_font_destroy(second);
    tkui_text_font_destroy(reference);
    /* All layouts retain bitmap/metrics after closing the source collection and its faces. */
    if (wide && expected && resolved && expected_a)
    {
        compare_baselines(wide, expected);
        compare_baselines(resolved, expected_a);
    }
    CHECK(tkui_text_layout_metrics(missing, &metrics) == TKUI_TEXT_OK &&
          metrics.missing_glyphs == 1);
    tkui_text_layout_destroy(original);
    tkui_text_layout_destroy(wide);
    tkui_text_layout_destroy(expected);
    tkui_text_layout_destroy(missing);
    tkui_text_layout_destroy(resolved);
    tkui_text_layout_destroy(expected_a);
}

/** @brief The managed resolver checks the composition of the whole grapheme and the possession of context. */
typedef struct resolver_probe
{
    const char *path;
    int face_index, calls, destroyed;
    uint32_t scalars[64];
    size_t count;
    tkui_text_status status;
} resolver_probe;

/**
 * @brief Returns the managed file and saves the scalars of the last request.
 * @param context Borrowed resolver_probe; not NULL.
 * @param codepoints Borrowing visible scalars of grapheme before return.
 * @param count Number of scalars from 1 to 64.
 * @param path Required output path with lifetime probe or NULL if not.
 * @param face_index Mandatory face index output.
 * @return Managed status, including MEMORY for layout error checking.
 */
static tkui_text_status resolve_probe(
    void *context, const uint32_t *codepoints, size_t count, const char **path, int *face_index)
{
    resolver_probe *probe = (resolver_probe *)context;
    ++probe->calls;
    probe->count = count;
    memcpy(probe->scalars, codepoints, count * sizeof(*codepoints));
    *path = probe->path;
    *face_index = probe->face_index;
    return probe->status;
}

/**
 * @brief Marks the only release of the accepted context without releasing the stack.
 * @param context Borrowed resolver_probe; not NULL, valid until the test is completed.
 * @return Nothing returns; increases destroyed.
 */
static void destroy_probe(void *context)
{
    ++((resolver_probe *)context)->destroyed;
}

/**
 * @brief Checks for whole grapheme, TTC, reuse, errors, and request limit.
 * @param system_path Borrowed UTF-8 file with combining acute; not NULL.
 * @return Returns nothing; the finished layouts are compared after the font is destroyed.
 */
static void test_resolver(const char *system_path)
{
    tkui_text_font *font = NULL, *reference_font = NULL;
    tkui_text_layout *layout = NULL, *reference = NULL;
    tkui_text_metrics metrics;
    resolver_probe probe = { 0 };
    char many[101];
    char long_grapheme[132];
    int index;
    CHECK(tkui_text_font_set_resolver(NULL, NULL, NULL, NULL) == TKUI_TEXT_ARGUMENT);
    CHECK(tkui_text_font_open("caret-fixture.ttf", 100, &font) == TKUI_TEXT_OK);
    if (!font)
    {
        return;
    }
    probe.path = "collection-fixture.ttc";
    probe.face_index = 1;
    CHECK(tkui_text_font_set_resolver(font, resolve_probe, &probe, destroy_probe) == TKUI_TEXT_OK);
    CHECK(tkui_text_font_set_resolver(font, resolve_probe, &probe, destroy_probe) ==
          TKUI_TEXT_ARGUMENT);
    CHECK(tkui_text_font_set_resolver(font, NULL, &probe, NULL) == TKUI_TEXT_ARGUMENT);
    CHECK(probe.destroyed == 0);
    CHECK(tkui_text_layout_create(font, "AA", TKUI_TEXT_AUTO, &layout) == TKUI_TEXT_OK);
    CHECK(probe.calls == 1 && probe.count == 1 && probe.scalars[0] == 'A');
    CHECK(tkui_text_layout_metrics(layout, &metrics) == TKUI_TEXT_OK);
    CHECK(metrics.missing_glyphs == 0 && metrics.advance == 300);
    CHECK(tkui_text_font_open("collection-alternate.ttf", 100, &reference_font) == TKUI_TEXT_OK);
    CHECK(tkui_text_layout_create(reference_font, "AA", TKUI_TEXT_AUTO, &reference) ==
          TKUI_TEXT_OK);
    tkui_text_font_destroy(font);
    tkui_text_font_destroy(reference_font);
    CHECK(probe.destroyed == 1);
    if (layout && reference)
    {
        compare_baselines(layout, reference);
    }
    tkui_text_layout_destroy(layout);
    tkui_text_layout_destroy(reference);
    layout = reference = NULL;
    font = reference_font = NULL;

    /* Incomplete coverage does not occupy the slot; 16 subsequent explicit additions are allowed. */
    memset(&probe, 0, sizeof(probe));
    probe.path = "caret-fixture.ttf";
    CHECK(tkui_text_font_open("caret-fixture.ttf", 100, &font) == TKUI_TEXT_OK);
    CHECK(tkui_text_font_set_resolver(font, resolve_probe, &probe, NULL) == TKUI_TEXT_OK);
    CHECK(tkui_text_layout_create(font, "ffi", TKUI_TEXT_AUTO, &layout) == TKUI_TEXT_OK);
    CHECK(probe.calls == 0);
    tkui_text_layout_destroy(layout);
    layout = NULL;
    long_grapheme[0] = 'f';
    for (index = 0; index < 65; ++index)
    {
        long_grapheme[1 + index * 2] = (char)0xcc;
        long_grapheme[2 + index * 2] = (char)0x81;
    }
    long_grapheme[131] = 0;
    CHECK(tkui_text_layout_create(font, long_grapheme, TKUI_TEXT_AUTO, &layout) == TKUI_TEXT_OK);
    CHECK(probe.calls == 0);
    tkui_text_layout_destroy(layout);
    layout = NULL;
    CHECK(tkui_text_layout_create(font, "f\xcc\x81", TKUI_TEXT_AUTO, &layout) == TKUI_TEXT_OK);
    CHECK(probe.calls == 1 && probe.count == 2 && probe.scalars[0] == 'f' &&
          probe.scalars[1] == 0x301);
    tkui_text_layout_destroy(layout);
    layout = NULL;
    for (index = 0; index < 16; ++index)
    {
        CHECK(tkui_text_font_add_fallback(font, "caret-fixture.ttf") == TKUI_TEXT_OK);
    }
    CHECK(tkui_text_layout_create(font, "A", TKUI_TEXT_AUTO, &layout) == TKUI_TEXT_OK);
    CHECK(probe.calls == 1);
    tkui_text_layout_destroy(layout);
    tkui_text_font_destroy(font);
    layout = NULL;
    font = NULL;

    memset(&probe, 0, sizeof(probe));
    probe.path = system_path;
    CHECK(tkui_text_font_open("caret-fixture.ttf", 100, &font) == TKUI_TEXT_OK);
    CHECK(tkui_text_font_set_resolver(font, resolve_probe, &probe, destroy_probe) == TKUI_TEXT_OK);
    CHECK(tkui_text_layout_create(font, "f\xcc\x81\xe2\x80\x8d", TKUI_TEXT_AUTO, &layout) ==
          TKUI_TEXT_OK);
    CHECK(probe.calls == 1 && probe.count == 2);
    CHECK(tkui_text_font_open(system_path, 100, &reference_font) == TKUI_TEXT_OK);
    CHECK(tkui_text_layout_create(
              reference_font, "f\xcc\x81\xe2\x80\x8d", TKUI_TEXT_AUTO, &reference) == TKUI_TEXT_OK);
    if (layout && reference)
    {
        compare_baselines(layout, reference);
    }
    tkui_text_layout_destroy(layout);
    tkui_text_layout_destroy(reference);
    tkui_text_font_destroy(reference_font);
    layout = reference = NULL;
    CHECK(tkui_text_font_set_resolver(font, NULL, NULL, NULL) == TKUI_TEXT_OK);
    CHECK(probe.destroyed == 1);
    tkui_text_font_destroy(font);
    CHECK(probe.destroyed == 1);
    font = NULL;

    memset(&probe, 0, sizeof(probe));
    CHECK(tkui_text_font_open("caret-fixture.ttf", 21, &font) == TKUI_TEXT_OK);
    CHECK(tkui_text_font_set_resolver(font, resolve_probe, &probe, NULL) == TKUI_TEXT_OK);
    memset(many, 'A', sizeof(many) - 1);
    many[sizeof(many) - 1] = 0;
    CHECK(tkui_text_layout_create(font, many, TKUI_TEXT_AUTO, &layout) == TKUI_TEXT_OK);
    CHECK(probe.calls == 64);
    tkui_text_layout_destroy(layout);
    layout = NULL;
    probe.status = TKUI_TEXT_MEMORY;
    CHECK(tkui_text_layout_create(font, "A", TKUI_TEXT_AUTO, &layout) == TKUI_TEXT_MEMORY);
    CHECK(layout == NULL);
    probe.status = TKUI_TEXT_OK;
    probe.path = "missing-font-file.ttf";
    CHECK(tkui_text_layout_create(font, "A", TKUI_TEXT_AUTO, &layout) == TKUI_TEXT_OK);
    CHECK(tkui_text_layout_metrics(layout, &metrics) == TKUI_TEXT_OK &&
          metrics.missing_glyphs == 1);
    tkui_text_layout_destroy(layout);
    layout = NULL;
    probe.path = "collection-fixture.ttc";
    probe.face_index = -1;
    CHECK(tkui_text_layout_create(font, "A", TKUI_TEXT_AUTO, &layout) == TKUI_TEXT_ARGUMENT);
    CHECK(layout == NULL);
    tkui_text_font_destroy(font);
}

/**
 * @brief Checks fallback, resolver, TTC faces and file limit.
 * @param argc The number of CRT arguments; 1 or 2.
 * @param argv argv[1] if available, specifies a UTF-8 file with Latin/Cyrillic/Hebrew.
 * @return 0 for success; 1 for failure or missing required font.
 */
int main(int argc, char **argv)
{
    test_collection_faces();
#ifdef _WIN32
    const char *path = "C:/Windows/Fonts/segoeui.ttf";
#else
    const char *path = "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf";
#endif
    tkui_text_font *font = NULL;
    tkui_text_layout *before = NULL, *after = NULL;
    tkui_text_metrics original = { 0 }, metrics = { 0 };
    tkui_text_caret caret = { 1, TKUI_TEXT_DOWNSTREAM };
    uint32_t *first = NULL, *second = NULL;
    size_t pixels = 0, index;
    int width = 0, height = 0, x = -1;
    if (argc > 1)
    {
        path = argv[1];
    }
    test_resolver(path);
    CHECK(tkui_text_font_open("caret-fixture.ttf", 100, &font) == TKUI_TEXT_OK);
    if (!font)
    {
        return 1;
    }
    CHECK(tkui_text_layout_create(font, "ffi \xd0\x96", TKUI_TEXT_AUTO, &before) == TKUI_TEXT_OK);
    if (before)
    {
        CHECK(tkui_text_layout_metrics(before, &original) == TKUI_TEXT_OK);
        CHECK(original.missing_glyphs == 1);
    }
    CHECK(tkui_text_font_add_fallback(font, "\xc0\xaf") == TKUI_TEXT_ARGUMENT);
    CHECK(tkui_text_font_add_fallback(font, "GraphemeBreakTest.txt") == TKUI_TEXT_FORMAT);
    CHECK(tkui_text_font_add_fallback(font, path) == TKUI_TEXT_OK);
    {
        tkui_text_font *reference_font = NULL;
        tkui_text_layout *reference = NULL, *combined = NULL;
        CHECK(tkui_text_font_open(path, 100, &reference_font) == TKUI_TEXT_OK);
        if (reference_font)
        {
            /* The main file contains f but not acute: the entire cluster should go into fallback. */
            CHECK(tkui_text_layout_create(font, "f\xcc\x81", TKUI_TEXT_AUTO, &combined) ==
                  TKUI_TEXT_OK);
            CHECK(tkui_text_layout_create(
                      reference_font, "f\xcc\x81", TKUI_TEXT_AUTO, &reference) == TKUI_TEXT_OK);
            if (combined && reference)
            {
                compare_baselines(combined, reference);
            }
            tkui_text_layout_destroy(combined);
            tkui_text_layout_destroy(reference);
            tkui_text_font_destroy(reference_font);
        }
    }
    CHECK(tkui_text_layout_create(font, "ffi \xd0\x96", TKUI_TEXT_AUTO, &after) == TKUI_TEXT_OK);
    if (after)
    {
        CHECK(tkui_text_layout_metrics(after, &metrics) == TKUI_TEXT_OK);
        CHECK(metrics.missing_glyphs == 0 && metrics.height >= original.height);
        CHECK(tkui_text_grapheme_geometry(after, &caret, &x) == TKUI_TEXT_OK && x == 25);
        width = metrics.width + 4;
        height = metrics.height + 4;
        pixels = (size_t)width * height;
        first = (uint32_t *)malloc(pixels * sizeof(uint32_t));
        second = (uint32_t *)malloc(pixels * sizeof(uint32_t));
        CHECK(first && second);
        if (first && second)
        {
            for (index = 0; index < pixels; ++index)
            {
                first[index] = second[index] = 0xff102030u;
            }
            CHECK(
                tkui_text_draw(after, first, width, height, (size_t)width, 2, 2, 0xeeeef0u, NULL) ==
                TKUI_TEXT_OK);
        }
    }
    tkui_text_font_destroy(font);
    font = NULL;
    if (after && first && second)
    {
        CHECK(tkui_text_draw(after, second, width, height, (size_t)width, 2, 2, 0xeeeef0u, NULL) ==
              TKUI_TEXT_OK);
        CHECK(memcmp(first, second, pixels * sizeof(uint32_t)) == 0);
    }
    if (before)
    {
        CHECK(tkui_text_layout_metrics(before, &original) == TKUI_TEXT_OK);
        CHECK(original.missing_glyphs == 1);
    }
    free(first);
    free(second);
    tkui_text_layout_destroy(before);
    tkui_text_layout_destroy(after);
    CHECK(tkui_text_font_open("caret-fixture.ttf", 21, &font) == TKUI_TEXT_OK);
    if (font)
    {
        for (index = 0; index < 16; ++index)
        {
            const char *fixture = index ? "caret-fixture.ttf" : "fallback-\xd0\x96.ttf";
            CHECK(tkui_text_font_add_fallback(font, fixture) == TKUI_TEXT_OK);
        }
        CHECK(tkui_text_font_add_fallback(font, "caret-fixture.ttf") == TKUI_TEXT_LIMIT);
        tkui_text_font_destroy(font);
    }
    return failures ? 1 : 0;
}
