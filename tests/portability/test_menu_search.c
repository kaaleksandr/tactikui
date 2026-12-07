/** @file test_menu_search.c @brief Unicode corpus, mnemonics and permanent IDs without display. */
#include <tactik/core/tkui_menu_search.h>
#include "../tkui_test_hooks.h"
#include <stdio.h>
#include <string.h>

static int failures;
/* Independent oracle from the official corpus; size is constant and acceptable for Windows x86. */
static uint32_t expected[0x110000];

/**
 * @brief Record a failed check even when NDEBUG is defined.
 * @param condition Nonzero on success.
 * @param expression The borrowed string of the checked expression; not NULL.
 * @param line Source line number of the check.
 * @return Returns nothing; failures increase when broken.
 */
static void check(int condition, const char *expression, int line)
{
    if (!condition)
    {
        ++failures;
        fprintf(stderr, "%d: %s\n", line, expression);
    }
}

/** @brief Tests the expression once and saves the source string. */
#define CHECK(expression) check((expression) != 0, #expression, __LINE__)

/**
 * @brief Encodes one scalar into the platform wchar_t independently of the source CRT encoding.
 * @param scalar A valid non-zero Unicode scalar.
 * @param text Requires at least three wchar_t outputs; caller owns the buffer.
 * @return Returns nothing; the string ends with zero.
 */
static void wide(uint32_t scalar, wchar_t *text)
{
    if (sizeof(wchar_t) == 2 && scalar > 0xffff)
    {
        text[0] = (wchar_t)(0xd800 + ((scalar - 0x10000) >> 10));
        text[1] = (wchar_t)(0xdc00 + ((scalar - 0x10000) & 0x3ff));
        text[2] = 0;
    }
    else
    {
        text[0] = (wchar_t)scalar;
        text[1] = 0;
    }
}

/**
 * @brief Checks the entire range of scalars against an independent C/S oracle from the Unicode corpus.
 * @param path Borrowed path of the official CaseFolding.txt; not NULL, ASCII path of CRT.
 * @return Returns nothing; the file is closed, the incorrect corpus is logged as an error.
 */
static void corpus(const char *path)
{
    FILE *file = fopen(path, "rb");
    char line[512], status;
    unsigned source, target;
    uint32_t scalar;
    int mappings = 0;
    CHECK(file);
    if (!file)
    {
        return;
    }
    for (scalar = 0; scalar < 0x110000; ++scalar)
    {
        expected[scalar] = scalar;
    }
    while (fgets(line, sizeof(line), file))
    {
        if (sscanf(line, "%x; %c; %x", &source, &status, &target) == 3 &&
            (status == 'C' || status == 'S'))
        {
            CHECK(source < 0x110000 && target < 0x110000);
            if (source < 0x110000 && target < 0x110000)
            {
                expected[source] = target;
                ++mappings;
            }
        }
    }
    CHECK(!ferror(file) && mappings == 1512);
    fclose(file);
    for (scalar = 0x20; scalar < 0x110000; ++scalar)
    {
        wchar_t text[3];
        uint32_t other = (scalar + 291) % 0x110000;
        if (scalar >= 0xd800 && scalar <= 0xdfff)
        {
            continue;
        }
        if (other < 0x20 || (other >= 0xd800 && other <= 0xdfff))
        {
            other = 0x10ffff;
        }
        wide(scalar, text);
        if (!tkui_core_menu_character_matches(text, expected[scalar]) ||
            tkui_core_menu_character_matches(text, other) != (expected[scalar] == expected[other]))
        {
            fprintf(stderr,
                    "Unicode mismatch: U+%06X -> U+%06X, probe U+%06X\n",
                    (unsigned)scalar,
                    (unsigned)expected[scalar],
                    (unsigned)other);
            CHECK(0);
            break;
        }
    }
}

/**
 * @brief Adds an independent copy of the caption to the test hierarchy without a window system.
 * @param model A live model that can be modified; not NULL, owns the result.
 * @param parent SUBMENU ID or -1 for root.
 * @param kind The type of the permitted menu item.
 * @param text Borrowed valid wchar_t string with zero; not NULL, copied.
 * @param enabled A non-zero value allows selection.
 * @return A permanent ID or -1 with an error logged.
 */
static int append(
    tkui_menu_model *model, int parent, tkui_menu_item_kind kind, const wchar_t *text, int enabled)
{
    tkui_menu_item item = tkui_menu_item_default(), owned = { 0 };
    int id = -1;
    item.kind = kind;
    item.text = text;
    item.enabled = enabled;
    CHECK(tkui_core_menu_item_copy(&item, &owned) == TKUI_OK);
    CHECK(tkui_core_menu_append_owned(model, parent, &owned, &id) == TKUI_OK);
    tkui_core_menu_item_dispose(&owned);
    return id;
}

/**
 * @brief Checks for shielding, Unicode case, repeat matches, and level independence.
 * @return Returns nothing; all resources are released, search works with forced OOM.
 */
static void search(void)
{
    tkui_menu_model model;
    int first, second, parent, child, count;
    size_t live = tkui_test_live_allocations();
    CHECK(tkui_core_menu_character_matches(L"&File", 'f'));
    CHECK(!tkui_core_menu_character_matches(L"Find &Again", 'f'));
    CHECK(tkui_core_menu_character_matches(L"Find && &Again", 'a'));
    CHECK(tkui_core_menu_character_matches(L"&&Ampersand", '&'));
    CHECK(tkui_core_menu_character_matches(L"Trailing&", 't'));
    CHECK(!tkui_core_menu_character_matches(NULL, 'a'));
    CHECK(!tkui_core_menu_character_matches(L"", 'a'));
    CHECK(!tkui_core_menu_character_matches(L"a", 0xd800));
    CHECK(!tkui_core_menu_character_matches(L"a", 0x110000));
    CHECK(!tkui_core_menu_character_matches(L"a", 0x1f));
    CHECK(tkui_core_menu_character_matches(L"\x0416", 0x0436));
    CHECK(tkui_core_menu_character_matches(L"\x03c2", 0x03a3));
    CHECK(tkui_core_menu_character_matches(L"\x212a", 'k'));
    CHECK(tkui_core_menu_character_matches(L"\x1e9e", 0xdf));
    CHECK(!tkui_core_menu_character_matches(L"\x0130", 'i'));
    CHECK(!tkui_core_menu_character_matches(L"\x00e9", 'e'));
    tkui_core_menu_model_init(&model);
    first = append(&model, -1, TKUI_MENU_COMMAND, L"&Alpha", 1);
    second = append(&model, -1, TKUI_MENU_COMMAND, L"&Again", 1);
    CHECK(append(&model, -1, TKUI_MENU_COMMAND, L"&Absent", 0) >= 0);
    parent = append(&model, -1, TKUI_MENU_SUBMENU, L"&Root", 1);
    child = append(&model, parent, TKUI_MENU_COMMAND, L"&Alpha", 1);
    CHECK(append(&model, -1, TKUI_MENU_SEPARATOR, L"", 1) >= 0);
    tkui_test_fail_allocations_after(0);
    CHECK(tkui_core_menu_find_character(&model, -1, -1, 'a', &count) == first && count == 2);
    CHECK(tkui_core_menu_find_character(&model, -1, first, 'a', &count) == second && count == 2);
    CHECK(tkui_core_menu_find_character(&model, -1, second, 'a', NULL) == first);
    CHECK(tkui_core_menu_find_character(&model, parent, first, 'a', &count) == child && count == 1);
    CHECK(tkui_core_menu_find_character(&model, -1, child, 'r', &count) == parent && count == 1);
    CHECK(tkui_core_menu_find_character(&model, -1, -1, 'z', &count) == -1 && !count);
    CHECK(tkui_core_menu_find_character(&model, first, -1, 'a', &count) == -1 && !count);
    CHECK(tkui_core_menu_find_character(NULL, -1, -1, 'a', &count) == -1 && !count);
    tkui_test_reset_allocations();
    CHECK(tkui_core_menu_remove(&model, first) == TKUI_OK);
    CHECK(tkui_core_menu_find_character(&model, -1, first, 'a', &count) == second && count == 1);
    tkui_core_menu_model_dispose(&model);
    CHECK(tkui_test_live_allocations() == live);
}

/**
 * @brief Checks the corpus and menu semantics on wchar_t=2/4 without GUI and locale.
 * @param argc The number of CRT arguments; 2 expected.
 * @param argv Borrowing CRT strings; argv[1] specifies the ASCII path of CaseFolding.txt.
 * @return 0 on success, otherwise 1; all resources are released before return.
 */
int main(int argc, char **argv)
{
    CHECK(argc == 2);
    if (argc == 2)
    {
        corpus(argv[1]);
    }
    search();
    return failures ? 1 : 0;
}
