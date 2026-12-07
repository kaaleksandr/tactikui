/** @file test_file.c @brief CRT reading Unicode paths, size limitation and atomicity errors. */
#include <tactik/core/tkui_file.h>
#include "../tkui_test_hooks.h"
#include <stdio.h>
#include <string.h>

static int failures;
static const char utf8_path[] = "crt-\xd0\x96-\xf0\x9f\x9a\x80.dat";
static const wchar_t wide_path[] = L"crt-\u0416-\U0001F680.dat";
static const unsigned char expected[] = { 0, 0x12, 0x80, 0xff, '\n' };

/**
 * @brief Addresses the violation without dependency on NDEBUG.
 * @param condition Nonzero on success.
 * @param expression The borrowed string of the expression; not NULL.
 * @param line Source line number of the check.
 * @return Returns nothing; increases failures and outputs diagnostics on failure.
 */
static void check(int condition, const char *expression, int line)
{
    if (!condition)
    {
        ++failures;
        fprintf(stderr, "%d: %s\n", line, expression);
    }
}

/** @brief Tests the expression once with the row number. */
#define CHECK(expression) check((expression) != 0, #expression, __LINE__)

/**
 * @brief Independently creates a binary file with Unicode name via the default CRT.
 * @param empty A non-zero value creates an empty file, zero is five known bytes.
 * @return 1 on success, otherwise 0; the thread is closed, the file belongs to the test until remove.
 */
static int write_fixture(int empty)
{
    FILE *file = NULL;
    int success = 1;
#ifdef _WIN32
    _wfopen_s(&file, wide_path, L"wb");
#else
    file = fopen(utf8_path, "wb");
#endif
    if (!file)
    {
        return 0;
    }
    if (!empty)
    {
        success = fwrite(expected, 1, sizeof(expected), file) == sizeof(expected);
    }
    return fclose(file) == 0 && success;
}

/**
 * @brief Reads the Unicode fixture of one of the interfaces and compares all binary bytes.
 * @param wide A non-zero value is chosen by the wchar_t API, zero by the UTF-8 API.
 * @return Returns nothing; frees the output buffer in the same test allocator.
 */
static void read_fixture(int wide)
{
    unsigned char *data = NULL;
    size_t bytes = 0;
    tkui_status status = wide
                             ? tkui_core_read_file_wide(wide_path, sizeof(expected), &data, &bytes)
                             : tkui_core_read_file_utf8(utf8_path, sizeof(expected), &data, &bytes);
    CHECK(status == TKUI_OK && bytes == sizeof(expected) && data);
    if (status == TKUI_OK)
    {
        CHECK(!memcmp(data, expected, sizeof(expected)));
    }
    tkui_free(data);
}

/**
 * @brief Checks failure of UTF-8 reader and full retention of borrowed output.
 * @param path The borrowed path or NULL to check for error argument.
 * @param limit Maximum bytes before allocation.
 * @param status An error other than OK was expected.
 * @return Returns nothing; canary is not passed to reader.
 */
static void expect_error(const char *path, size_t limit, tkui_status status)
{
    unsigned char canary = 0x42;
    unsigned char *data = &canary;
    size_t bytes = 23;
    CHECK(tkui_core_read_file_utf8(path, limit, &data, &bytes) == status);
    CHECK(data == &canary && canary == 0x42 && bytes == 23);
}

/**
 * @brief Checks for real path/buffer allocation failures and confirms no leaks.
 * @param wide A non-zero value is chosen by the wchar_t API, zero by the UTF-8 API.
 * @return Returns nothing; after failure, the next request can read the same file.
 */
static void test_allocation_failures(int wide)
{
    int attempt, succeeded = 0;
    size_t baseline = tkui_test_live_allocations();
    for (attempt = 0; attempt < 4 && !succeeded; ++attempt)
    {
        unsigned char canary = 0x42;
        unsigned char *data = &canary;
        size_t bytes = 23;
        tkui_status status;
        tkui_test_fail_allocations_after(attempt);
        status = wide ? tkui_core_read_file_wide(wide_path, sizeof(expected), &data, &bytes)
                      : tkui_core_read_file_utf8(utf8_path, sizeof(expected), &data, &bytes);
        tkui_test_reset_allocations();
        if (status == TKUI_OK)
        {
            CHECK(bytes == sizeof(expected) && !memcmp(data, expected, bytes));
            tkui_free(data);
            succeeded = 1;
        }
        else
        {
            CHECK(status == TKUI_ERROR_MEMORY && data == &canary && bytes == 23 && canary == 0x42);
        }
        CHECK(tkui_test_live_allocations() == baseline);
    }
    CHECK(succeeded);
}

/**
 * @brief Checks the UTF-8/wchar_t CRT reader without SDL, C++, and system window libraries.
 * @return 0 on success, otherwise 1; the own fixture and all buffers are deleted before return.
 */
int main(void)
{
    wchar_t invalid_wide[] = { (wchar_t)0xd800, 0 };
    unsigned char canary = 0x42, *data = &canary;
    size_t bytes = 23, baseline = tkui_test_live_allocations();
    CHECK(write_fixture(0));
    if (failures)
    {
        return 1;
    }
    read_fixture(0);
    read_fixture(1);
    test_allocation_failures(0);
    test_allocation_failures(1);
    expect_error(NULL, 10, TKUI_ERROR_ARGUMENT);
    expect_error("", 10, TKUI_ERROR_ARGUMENT);
    expect_error("\xc0\xaf", 10, TKUI_ERROR_ARGUMENT);
    expect_error("crt-not-present.dat", 10, TKUI_ERROR_IO);
    expect_error(utf8_path, sizeof(expected) - 1, TKUI_ERROR_FORMAT);
    expect_error(utf8_path, 0, TKUI_ERROR_FORMAT);
    CHECK(tkui_core_read_file_utf8(utf8_path, 10, NULL, &bytes) == TKUI_ERROR_ARGUMENT);
    CHECK(bytes == 23);
    CHECK(tkui_core_read_file_wide(invalid_wide, 10, &data, &bytes) == TKUI_ERROR_ARGUMENT);
    CHECK(data == &canary && bytes == 23 && canary == 0x42);
    CHECK(write_fixture(1));
    expect_error(utf8_path, 10, TKUI_ERROR_FORMAT);
#ifdef _WIN32
    CHECK(_wremove(wide_path) == 0);
#else
    CHECK(remove(utf8_path) == 0);
#endif
    CHECK(tkui_test_live_allocations() == baseline);
    return failures ? 1 : 0;
}
