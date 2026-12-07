/** @file test_demo_text.c @brief Checks CRT strings of large demos with wchar_t Windows/Linux. */
#include "../../examples/gallery_c/demo_text.h"

/** @brief The number of contract violations independent of NDEBUG. */
static int failures;

/**
 * @brief Logs a violation with an expression and a source string.
 * @param valid A non-zero value on success.
 * @param expression Borrowed description; not NULL, not saved.
 * @param line Source line number.
 * @return Returns nothing; increases the counter and outputs an error.
 */
static void check(int valid, const char *expression, int line)
{
    if (!valid)
    {
        fprintf(stderr, "%d: %s\n", line, expression);
        ++failures;
    }
}

/** @brief The check calculates the condition once also in Release. */
#define CHECK(value) check(!!(value), #value, __LINE__)

/**
 * @brief Converges wide/UTF-8 formatting, borders and overlays without SDL and display.
 * @return Zero on success, one on failure; settings and files are not changed.
 */
int main(void)
{
    wchar_t text[128];
    const wchar_t *unicode = L"Проверка-е́-🚀";

    struct
    {
        wchar_t before;
        wchar_t text[5];
        wchar_t after;
    } bounded = { L'X', { 0 }, L'Y' };

    CHECK(demo_wide_format(text, 128, L"%ls %d %u %02X %%", unicode, -3, 7u, 10u) > 0);
    CHECK(!wcscmp(text, L"Проверка-е́-🚀 -3 7 0A %"));
    CHECK(demo_wide_format(text, 128, L"%ls", unicode) == (int)wcslen(unicode));
    CHECK(!wcscmp(text, unicode));
    CHECK(demo_wide_format(bounded.text, 5, L"%ls", L"abcd") == 4);
    CHECK(!wcscmp(bounded.text, L"abcd"));
    CHECK(demo_wide_format(bounded.text, 5, L"%ls", L"abcde") == -1);
    CHECK(!bounded.text[0] && bounded.before == L'X' && bounded.after == L'Y');
    CHECK(demo_wide_format(bounded.text, 1, L"%d", 1) == -1 && !bounded.text[0]);
    CHECK(demo_wide_format(bounded.text, 1, L"") == 0 && !bounded.text[0]);
    bounded.text[0] = L'Z';
    CHECK(demo_wide_format(bounded.text, 0, L"%ls", L"abc") == -1);
    CHECK(bounded.text[0] == L'Z');
    CHECK(demo_wide_format(NULL, 1, L"x") == -1);
    CHECK(demo_wide_format(bounded.text, 5, NULL) == -1 && bounded.text[0] == L'Z');
    CHECK(demo_wide_copy(text, 128, unicode) == wcslen(unicode));
    CHECK(!wcscmp(text, unicode));
    CHECK(demo_wide_copy(bounded.text, 5, L"abcdef") == 4);
    CHECK(!wcscmp(bounded.text, L"abcd"));
    CHECK(bounded.before == L'X' && bounded.after == L'Y');
    CHECK(demo_wide_copy(bounded.text, 5, bounded.text + 1) == 3);
    CHECK(!wcscmp(bounded.text, L"bcd"));
    CHECK(demo_wide_copy(bounded.text, 5, NULL) == 0 && !bounded.text[0]);
    CHECK(demo_wide_copy(bounded.text, 1, L"abcdef") == 0 && !bounded.text[0]);
    bounded.text[0] = L'Z';
    CHECK(demo_wide_copy(bounded.text, 0, L"abc") == 0 && bounded.text[0] == L'Z');
    CHECK(demo_wide_copy(NULL, 5, L"abc") == 0);
    /* Previous attachments to the end of the message use the remaining capacity of the array. */
    CHECK(demo_wide_copy(text, 128, L"prefix ") == 7);
    CHECK(demo_wide_format(text + 7, 121, L"%ls", unicode) == (int)wcslen(unicode));
    CHECK(!wcscmp(text, L"prefix Проверка-е́-🚀"));
    /* A short output does not publish part of a grapheme or multibyte symbol. */
    {
        const char *utf8 = "Проверка-е́-🚀";
        char bytes[128];
        size_t capacity;
        CHECK(demo_utf8_format(bytes, sizeof(bytes), "%s %d %u %02X %%", utf8, -3, 7u, 10u) > 0);
        CHECK(!strcmp(bytes, "Проверка-е́-🚀 -3 7 0A %"));
        for (capacity = 1; capacity <= strlen(utf8); ++capacity)
        {
            memset(bytes, 'X', sizeof(bytes));
            CHECK(demo_utf8_format(bytes, capacity, "%s", utf8) == -1);
            CHECK(!bytes[0] && bytes[capacity] == 'X');
        }
        CHECK(demo_utf8_format(bytes, strlen(utf8) + 1, "%s", utf8) == (int)strlen(utf8));
        CHECK(!strcmp(bytes, utf8));
        bytes[0] = 'Z';
        CHECK(demo_utf8_format(bytes, 0, "%s", utf8) == -1 && bytes[0] == 'Z');
        CHECK(demo_utf8_format(bytes, sizeof(bytes), NULL) == -1 && bytes[0] == 'Z');
        CHECK(demo_utf8_format(NULL, 1, "%s", utf8) == -1);
        CHECK(demo_utf8_format(bytes, 1, "") == 0 && !bytes[0]);
    }
    /* Independent scaler boundaries: Cyrillic, ASCII, combining mark, and four-byte emoji. */
    {
        const char *source = "Яé🚀";
        const size_t boundaries[] = { 0, 2, 3, 5, 9 };
        char bytes[32];
        size_t capacity, index;
        for (capacity = 1; capacity <= 12; ++capacity)
        {
            size_t expected = 0;
            for (index = 0; index < sizeof(boundaries) / sizeof(boundaries[0]); ++index)
            {
                if (boundaries[index] < capacity)
                {
                    expected = boundaries[index];
                }
            }
            memset(bytes, 'X', sizeof(bytes));
            CHECK(demo_utf8_copy(bytes, capacity, source) == expected);
            CHECK(!memcmp(bytes, source, expected) && !bytes[expected]);
            CHECK(bytes[capacity] == 'X');
        }
        CHECK(demo_utf8_copy(bytes, sizeof(bytes), source) == 9);
        CHECK(demo_utf8_copy(bytes, sizeof(bytes), bytes + 2) == 7);
        CHECK(!strcmp(bytes, "é🚀"));
        CHECK(demo_utf8_copy(bytes + 1, sizeof(bytes) - 1, bytes) == 7);
        CHECK(!strcmp(bytes + 1, "é🚀"));
        CHECK(demo_utf8_copy(bytes, sizeof(bytes), NULL) == 0 && !bytes[0]);
        bytes[0] = 'Z';
        CHECK(demo_utf8_copy(bytes, 0, source) == 0 && bytes[0] == 'Z');
        CHECK(demo_utf8_copy(NULL, sizeof(bytes), source) == 0);
    }
    /* UTF-8 bytes and UTF-16 code units are different; the previous editor limits are retained. */
    {
        char many[193];
        size_t index;
        CHECK(!demo_utf8_text_fits(NULL, 96));
        CHECK(!demo_utf8_text_fits("", 96));
        CHECK(!demo_utf8_text_fits("\xff", 96));
        CHECK(!demo_utf8_text_fits("A", 0));
        CHECK(demo_utf8_text_fits("Я", 1));
        CHECK(!demo_utf8_text_fits("🚀", 1));
        CHECK(demo_utf8_text_fits("🚀", 2));
        CHECK(!demo_utf8_text_fits("é", 1));
        CHECK(demo_utf8_text_fits("é", 2));
        for (index = 0; index < 96; ++index)
        {
            many[index * 2] = (char)0xd0;
            many[index * 2 + 1] = (char)0xaf;
        }
        many[192] = '\0';
        CHECK(demo_utf8_text_fits(many, 96));
        CHECK(!demo_utf8_text_fits(many, 95));
    }
    return failures ? 1 : 0;
}
