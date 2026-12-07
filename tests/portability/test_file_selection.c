/** @file test_file_selection.c @brief Path ownership, Unicode and atomicity without display. */
#include "../../src/core/tkui_file_selection.h"
#include "../tkui_test_hooks.h"
#include <limits.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <wchar.h>

static int failures;

/**
 * @brief Record a failed check even when NDEBUG is defined.
 * @param condition Nonzero on success.
 * @param expression Static description of the check; not NULL.
 * @param line Source line number.
 * @return Returns nothing; increases the violation counter.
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
 * @brief Checks UTF-8/wchar_t independence, empty paths, and atomicity of each OOM.
 * @return Returns nothing; releases all results.
 */
static void test_copy(void)
{
    char text[] = "/Папка/AgЙру-е́-🚀.txt";
    char *paths[] = { text, "", "/second" };
    tkui_file_selection_utf8 source = { paths, 3, UINT_MAX }, copy = { 0 };
    tkui_file_selection wide = { 0 };
    size_t failure, live = tkui_test_live_allocations();
    CHECK(tkui_file_selection_to_wide(&source, &wide) == TKUI_OK);
    CHECK(tkui_file_selection_to_utf8(&wide, &copy) == TKUI_OK);
    CHECK(copy.path_count == 3 && wide.path_count == 3);
    CHECK(copy.filter_index == UINT_MAX && wide.filter_index == UINT_MAX);
    CHECK(!strcmp(copy.paths[0], text) && !strcmp(copy.paths[1], ""));
    CHECK(!strcmp(copy.paths[2], "/second"));
    text[0] = '!';
    CHECK(copy.paths[0][0] == '/');
    for (failure = 0; failure < 4; ++failure)
    {
        char **old_bytes = copy.paths;
        wchar_t **old_wide = wide.paths;
        size_t before = tkui_test_live_allocations();
        tkui_test_fail_allocations_after(failure);
        CHECK(tkui_file_selection_to_utf8(&wide, &copy) == TKUI_ERROR_MEMORY);
        CHECK(copy.paths == old_bytes && copy.filter_index == UINT_MAX);
        CHECK(!strcmp(copy.paths[0], "/Папка/AgЙру-е́-🚀.txt"));
        tkui_test_fail_allocations_after(failure);
        CHECK(tkui_file_selection_to_wide(&source, &wide) == TKUI_ERROR_MEMORY);
        CHECK(wide.paths == old_wide && wide.filter_index == UINT_MAX);
        CHECK(tkui_test_live_allocations() == before);
        tkui_test_reset_allocations();
    }
    /* A successful replication replaces the previous resources while retaining the number of own blocks. */
    CHECK(tkui_file_selection_to_wide(&source, &wide) == TKUI_OK);
    CHECK(tkui_file_selection_to_utf8(&wide, &copy) == TKUI_OK);
    CHECK(copy.paths[0][0] == '!');
    CHECK(tkui_test_live_allocations() == live + 8);
    source.path_count = 0;
    source.paths = NULL;
    tkui_test_fail_allocations_after(0);
    CHECK(tkui_file_selection_to_wide(&source, &wide) == TKUI_OK);
    CHECK(tkui_file_selection_to_utf8(&wide, &copy) == TKUI_OK);
    CHECK(!copy.paths && !wide.paths && !copy.path_count && !wide.path_count);
    CHECK(copy.filter_index == UINT_MAX);
    tkui_test_reset_allocations();
    tkui_file_selection_clear(&wide);
    tkui_file_selection_clear(&wide);
    tkui_file_selection_clear_utf8(&copy);
    tkui_file_selection_clear_utf8(&copy);
    CHECK(!wide.filter_index && !copy.filter_index);
    CHECK(tkui_test_live_allocations() == live);
}

/**
 * @brief Checks arguments, late incorrect Unicode, and sizes before reading arrays.
 * @return Returns nothing; results are saved in case of errors.
 */
static void test_invalid(void)
{
    char *bytes[] = { "valid", "\xF0\x80\x80\x80" };
    wchar_t invalid[] = { (wchar_t)0xD800, 0 };
    wchar_t *words[] = { L"valid", invalid };
    tkui_file_selection_utf8 source = { bytes, 2, 0 }, output = { 0 };
    tkui_file_selection wide = { words, 2, 0 }, result = { 0 };
    output.filter_index = 17;
    result.filter_index = 19;
    tkui_test_fail_allocations_after(0);
    CHECK(tkui_file_selection_to_wide(&source, &result) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_file_selection_to_utf8(&wide, &output) == TKUI_ERROR_ARGUMENT);
    bytes[1] = NULL;
    words[1] = NULL;
    CHECK(tkui_file_selection_to_wide(&source, &result) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_file_selection_to_utf8(&wide, &output) == TKUI_ERROR_ARGUMENT);
    source.paths = NULL;
    wide.paths = NULL;
    CHECK(tkui_file_selection_to_wide(&source, &result) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_file_selection_to_utf8(&wide, &output) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_file_selection_to_wide(NULL, &result) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_file_selection_to_utf8(NULL, &output) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_file_selection_to_wide(&source, NULL) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_file_selection_to_utf8(&wide, NULL) == TKUI_ERROR_ARGUMENT);
    source.paths = bytes;
    wide.paths = words;
    source.path_count = SIZE_MAX;
    wide.path_count = SIZE_MAX;
    CHECK(tkui_file_selection_to_wide(&source, &result) == TKUI_ERROR_MEMORY);
    CHECK(tkui_file_selection_to_utf8(&wide, &output) == TKUI_ERROR_MEMORY);
    CHECK(!output.paths && output.filter_index == 17);
    CHECK(!result.paths && result.filter_index == 19);
    tkui_test_reset_allocations();
    tkui_file_selection_clear(NULL);
    tkui_file_selection_clear_utf8(NULL);
}

/**
 * @brief Runs file dialog output checks without SDK and system windows.
 * @return Zero on success, one on failure; checks the balance of its own memory.
 */
int main(void)
{
    size_t live = tkui_test_live_allocations();
    test_copy();
    test_invalid();
    CHECK(tkui_test_live_allocations() == live);
    return failures ? 1 : 0;
}
