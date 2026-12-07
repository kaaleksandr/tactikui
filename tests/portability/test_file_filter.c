/** @file test_file_filter.c @brief Equivalence of extensions, non-representable masks and OOM. */
#include "../../src/core/tkui_file_filter.h"
#include "../tkui_test_hooks.h"
#include <stdio.h>
#include <string.h>

static int failures;

/**
 * @brief Record a failed check even when NDEBUG is defined.
 * @param condition Nonzero on success.
 * @param expression Static description of the check; not NULL.
 * @param line Source line number.
 * @return Returns nothing; increases the error counter.
 */
static void check(int condition, const char *expression, int line)
{
    if (!condition)
    {
        fprintf(stderr, "%d: %s\n", line, expression);
        ++failures;
    }
}

#define CHECK(expression) check(!!(expression), #expression, __LINE__)

/**
 * @brief Checks for equivalent supported templates and ownership of the result.
 * @return Returns nothing; frees up each new row.
 */
static void test_supported(void)
{
    static const char *patterns[] = { "*.png",    "*.png;*.JPEG;*.tar.gz",
                                      "*.A-Z_09", "*",
                                      "*.*",      "*.png;*.*",
                                      "*;*.png",  "file?.txt;*" };
    static const char *extensions[] = {
        "png", "png;JPEG;tar.gz", "A-Z_09", "*", "*", "*", "*", "*"
    };
    size_t index;
    for (index = 0; index < sizeof(patterns) / sizeof(patterns[0]); ++index)
    {
        char *copy = NULL;
        CHECK(tkui_file_filter_extensions(patterns[index], &copy) == TKUI_OK);
        CHECK(copy && !strcmp(copy, extensions[index]));
        tkui_free(copy);
    }
    {
        char pattern[] = "*.png;*.jpg";
        char *copy = NULL;
        CHECK(tkui_file_filter_extensions(pattern, &copy) == TKUI_OK);
        memset(pattern, '!', sizeof(pattern) - 1);
        CHECK(copy && !strcmp(copy, "png;jpg"));
        tkui_free(copy);
    }
}

/**
 * @brief Checks failings before allocation and maintains the previous pointer on each failed.
 * @return Returns nothing; disables OOM emulation before returning.
 */
static void test_errors(void)
{
    static const char *invalid[] = { "", ";*.png", "*.png;", "*.png;;*.jpg", "*;", "*;\xFF" };
    static const char *unsupported[] = { "*.pn?",  "*.png*",      "file.txt", "png",         "*.",
                                         "*.тест", "*.png;*.j?g", " *.png",   "*.png; *.jpg" };
    char previous[] = "previous";
    char *output = previous;
    size_t index;
    tkui_test_fail_allocations_after(0);
    for (index = 0; index < sizeof(invalid) / sizeof(invalid[0]); ++index)
    {
        CHECK(tkui_file_filter_extensions(invalid[index], &output) == TKUI_ERROR_ARGUMENT);
        CHECK(output == previous);
    }
    for (index = 0; index < sizeof(unsupported) / sizeof(unsupported[0]); ++index)
    {
        CHECK(tkui_file_filter_extensions(unsupported[index], &output) == TKUI_ERROR_UNSUPPORTED);
        CHECK(output == previous);
    }
    CHECK(tkui_file_filter_extensions(NULL, &output) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_file_filter_extensions("*.png", NULL) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_file_filter_extensions("*.png;*.jpg", &output) == TKUI_ERROR_MEMORY);
    CHECK(tkui_file_filter_extensions("*", &output) == TKUI_ERROR_MEMORY);
    CHECK(output == previous && !strcmp(previous, "previous"));
    tkui_test_reset_allocations();
}

/**
 * @brief Tests the conversion of file masks without platform, locale and display.
 * @return Zero on success, one on failure; checks the balance of its own allocations.
 */
int main(void)
{
    size_t live = tkui_test_live_allocations();
    test_supported();
    test_errors();
    CHECK(tkui_test_live_allocations() == live);
    return failures ? 1 : 0;
}
