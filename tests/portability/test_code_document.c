/** @file test_code_document.c @brief Checking tree, Unicode, multicursor, and atomic changes. */
#include <tactik/tkui_code_document.h>
#include "../../src/core/tkui_grapheme.h"
#include "../tkui_test_hooks.h"
#include <stdio.h>
#include <string.h>

/** @brief Total number of expectation breaches. */
static int failures;

/**
 * @brief Verifies the claim while retaining the source line.
 * @param value The condition is true.
 * @param expr Borrowing condition description, not NULL.
 * @param line A string of source code.
 * @return Returns nothing, writes an error to stderr.
 */
static void check(int value, const char *expr, int line)
{
    if (!value)
    {
        fprintf(stderr, "%d: %s\n", line, expr);
        ++failures;
    }
}

/** @brief Checks the expression exactly once. */
#define CHECK(expr) check((expr) != 0, #expr, __LINE__)

/**
 * @brief Compares the exact bytes and number of bytes with the expected string.
 * @param d A non-null, borrowed document on its UI thread.
 * @param expected Borrowing text up to 4095 bytes, not NULL.
 * @return Returns nothing, reports a difference.
 */
static void equals(const tkui_code_document *d, const char *expected)
{
    char actual[4096];
    size_t n = strlen(expected);
    CHECK(n < sizeof(actual));
    CHECK(tkui_code_document_length(d) == n);
    CHECK(tkui_code_document_read(d, 0, actual, sizeof(actual)) == n);
    CHECK(!memcmp(actual, expected, n));
}

/**
 * @brief Compares transitions and addressing from both edges with segmentation of the entire text.
 * @param d A non-null, borrowed document on its UI thread.
 * @param expected Independent copy of text, not NULL.
 * @return Returns nothing, checks grapheme, string, and extreme offsets.
 */
static void graphemes(const tkui_code_document *d, const char *expected)
{
    size_t map[4096], i, line = 0, column = 0;
    size_t count = tkui_grapheme_boundaries(expected, strlen(expected), map, 4096);
    CHECK(count > 0 && count <= 4096);
    for (i = 1; i < count; ++i)
    {
        CHECK(tkui_code_document_next(d, map[i - 1]) == map[i]);
        CHECK(tkui_code_document_previous(d, map[i]) == map[i - 1]);
        CHECK(tkui_code_document_grapheme_offset(d, i, 0) == map[i]);
        CHECK(tkui_code_document_grapheme_offset(d, count - i, 1) == map[i - 1]);
        CHECK(tkui_code_document_offset(d, line, column) == map[i - 1]);
        CHECK(tkui_code_document_column(d, map[i - 1]) == column);
        CHECK(tkui_code_document_line_at(d, map[i - 1]) == line);
        if (expected[map[i] - 1] == '\n')
        {
            CHECK(tkui_code_document_line_end(d, line) == map[i - 1]);
            ++line;
            CHECK(tkui_code_document_line_start(d, line) == map[i]);
            column = 0;
        }
        else
        {
            ++column;
        }
    }
    CHECK(tkui_code_document_grapheme_offset(d, 0, 0) == 0);
    CHECK(tkui_code_document_grapheme_offset(d, 0, 1) == strlen(expected));
    CHECK(tkui_code_document_grapheme_offset(d, SIZE_MAX, 0) == strlen(expected));
    CHECK(tkui_code_document_grapheme_offset(d, SIZE_MAX, 1) == 0);
    CHECK(tkui_code_document_line_count(d) == line + 1);
}

/**
 * @brief Returns a reproducible pseudorandom integer without a system generator.
 * @param seed The generator must be in working condition.
 * @return The next 32-bit value.
 */
static uint32_t random_value(uint32_t *seed)
{
    *seed = *seed * UINT32_C(1664525) + UINT32_C(1013904223);
    return *seed;
}

/**
 * @brief Compares fragments on inserts and deletions with a continuous reference.
 * @param d A non-null, borrowed document on its UI thread.
 * @return Does not return anything, checks bytes and boundaries after each change.
 */
static void random_edits(tkui_code_document *d)
{
    static const char *const pieces[] = { "a",
                                          "\n",
                                          "\r",
                                          "\r\n",
                                          "\xcc\x81",
                                          "\xe2\x80\x8d",
                                          "\xf0\x9f\x87\xa6",
                                          "\xf0\x9f\x87\xb0",
                                          "\xf0\x9f\x91\xa9",
                                          "\xe0\xa4\x95\xe0\xa5\x8d",
                                          "\xd8\x80",
                                          "123",
                                          "x\ny",
                                          "\t" };
    char expected[4096] = "";
    uint32_t seed = 71;
    size_t i;
    CHECK(tkui_code_document_set_text(d, "") == TKUI_OK);
    for (i = 0; i < 1600; ++i)
    {
        size_t map[4096];
        size_t n = strlen(expected);
        size_t count = tkui_grapheme_boundaries(expected, n, map, 4096);
        size_t at = random_value(&seed) % count;
        size_t del = random_value(&seed) % 4;
        const char *piece = pieces[random_value(&seed) % (sizeof(pieces) / sizeof(pieces[0]))];
        size_t length = strlen(piece), first = map[at], last = map[at];
        if ((i % 4) && at + del < count)
        {
            last = map[at + del];
        }
        CHECK(tkui_code_document_replace(d, first, last, piece) == TKUI_OK);
        memmove(expected + first + length, expected + last, n - last + 1);
        memcpy(expected + first, piece, length);
        equals(d, expected);
        graphemes(d, expected);
        if (failures)
        {
            size_t j;
            fprintf(
                stderr, "step %zu, edit [%zu, %zu), inserted %zu bytes\n", i, first, last, length);
            for (j = 0; j < strlen(expected); ++j)
            {
                fprintf(stderr, "%02x ", (unsigned char)expected[j]);
            }
            fprintf(stderr, "\n");
            for (j = 0; j < strlen(expected);)
            {
                fprintf(stderr, "%zu ", j);
                j = tkui_code_document_next(d, j);
            }
            fprintf(stderr, "\n");
            return;
        }
    }
}

/**
 * @brief Checks grouping, autopairs, indents and comment switching.
 * @param d A non-null, borrowed document on its UI thread.
 * @return Returns nothing, compares text and number of carts after the commands.
 */
static void commands(tkui_code_document *d)
{
    tkui_code_selection middle = { 3, 3 };
    uint64_t rev;
    CHECK(tkui_code_document_set_text(d, "  a\r\n  b") == TKUI_OK);
    CHECK(tkui_code_document_rectangle(d, 0, 2, 1, 2) == TKUI_OK);
    CHECK(tkui_code_document_selection_count(d) == 2);
    CHECK(tkui_code_document_insert(d, "h", 1) == TKUI_OK);
    CHECK(tkui_code_document_insert(d, "i", 1) == TKUI_OK);
    equals(d, "  hia\r\n  hib");
    CHECK(tkui_code_document_command(d, TKUI_CODE_UNDO, 0) == TKUI_OK);
    equals(d, "  a\r\n  b");
    CHECK(tkui_code_document_command(d, TKUI_CODE_REDO, 0) == TKUI_OK);
    CHECK(tkui_code_document_command(d, TKUI_CODE_COMMENT, 0) == TKUI_OK);
    equals(d, "  // hia\r\n  // hib");
    CHECK(tkui_code_document_command(d, TKUI_CODE_COMMENT, 0) == TKUI_OK);
    equals(d, "  hia\r\n  hib");
    CHECK(tkui_code_document_insert(d, "(", 1) == TKUI_OK);
    equals(d, "  hi()a\r\n  hi()b");
    rev = tkui_code_document_revision(d);
    CHECK(tkui_code_document_insert(d, ")", 1) == TKUI_OK);
    CHECK(tkui_code_document_revision(d) == rev);
    CHECK(tkui_code_document_command(d, TKUI_CODE_NEWLINE, 0) == TKUI_OK);
    equals(d, "  hi()\r\n  a\r\n  hi()\r\n  b");
    CHECK(tkui_code_document_set_text(d, "  x") == TKUI_OK);
    CHECK(tkui_code_document_set_selections(d, &middle, 1) == TKUI_OK);
    CHECK(tkui_code_document_command(d, TKUI_CODE_TAB, 0) == TKUI_OK);
    equals(d, "  x ");
    CHECK(tkui_code_document_configure(d, 8, 0, 0, 0) == TKUI_OK);
    CHECK(tkui_code_document_command(d, TKUI_CODE_TAB, 0) == TKUI_OK);
    equals(d, "  x \t");
    CHECK(tkui_code_document_command(d, TKUI_CODE_NEWLINE, 0) == TKUI_OK);
    equals(d, "  x \t\n");
    CHECK(tkui_code_document_insert(d, "[", 1) == TKUI_OK);
    equals(d, "  x \t\n[");
    CHECK(tkui_code_document_set_text(d, "a\r\nb") == TKUI_OK);
    CHECK(tkui_code_document_replace(d, 1, 2, "") == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_code_document_replace(d, 1, 3, "\x80") == TKUI_ERROR_ARGUMENT);
    equals(d, "a\r\nb");
}

/**
 * @brief Checks the shift of selected lines as one revision while preserving the direction of the selection.
 * @param d A non-null, borrowed document on its UI thread.
 * @return Returns nothing, matches text, highlights and restores history.
 */
static void block_indent(tkui_code_document *d)
{
    static const char source[] = "  abc\r\n\tz\r\nend";
    static const char shifted[] = "    abc\r\n\t    z\r\nend";
    const tkui_code_selection ranges[] = { { 3, 3 }, { 11, 4 } };
    const tkui_code_selection adjacent[] = { { 4, 1 }, { 4, 6 } };
    tkui_code_selection caret, range;

    CHECK(tkui_code_document_set_text(d, source) == TKUI_OK);
    CHECK(tkui_code_document_configure(d, 4, 1, 1, 1) == TKUI_OK);
    CHECK(tkui_code_document_set_selections(d, ranges, 2) == TKUI_OK);
    /* The reverse selection anchor is at the beginning of the third line, and the first line is touched twice. */
    CHECK(tkui_code_document_command(d, TKUI_CODE_TAB, 0) == TKUI_OK);
    equals(d, shifted);
    CHECK(tkui_code_document_selection_count(d) == 2);
    caret = tkui_code_document_selection(d, 0);
    range = tkui_code_document_selection(d, 1);
    CHECK(caret.anchor == 5 && caret.caret == 5);
    CHECK(range.anchor == 17 && range.caret == 6);

    CHECK(tkui_code_document_command(d, TKUI_CODE_UNDO, 0) == TKUI_OK);
    equals(d, source);
    caret = tkui_code_document_selection(d, 0);
    range = tkui_code_document_selection(d, 1);
    CHECK(caret.anchor == 3 && caret.caret == 3);
    CHECK(range.anchor == 11 && range.caret == 4);
    CHECK(tkui_code_document_command(d, TKUI_CODE_REDO, 0) == TKUI_OK);
    equals(d, shifted);
    range = tkui_code_document_selection(d, 1);
    CHECK(range.anchor == 17 && range.caret == 6);

    /* At the beginning of the line, the deleted end of the first selection and the beginning of the second selection coincide. */
    CHECK(tkui_code_document_set_text(d, "abc\nxyz") == TKUI_OK);
    CHECK(tkui_code_document_set_selections(d, adjacent, 2) == TKUI_OK);
    CHECK(tkui_code_document_command(d, TKUI_CODE_TAB, 0) == TKUI_OK);
    CHECK(tkui_code_document_command(d, TKUI_CODE_TAB, 0) == TKUI_OK);
    equals(d, "        abc\n        xyz");
    CHECK(tkui_code_document_selection_count(d) == 2);
    range = tkui_code_document_selection(d, 0);
    CHECK(range.anchor == 12 && range.caret == 9);
    range = tkui_code_document_selection(d, 1);
    CHECK(range.anchor == 20 && range.caret == 22);
}

/**
 * @brief Checks tab positions for mixed indents, single carts, and TAB mode.
 * @param d A non-null, borrowed document on its UI thread.
 * @return Returns nothing, checks indents bytes, carts, and empty command history.
 */
static void indent_stops(tkui_code_document *d)
{
    const tkui_code_selection mixed[] = { { 2, 2 }, { 5, 5 }, { 10, 10 } };
    const tkui_code_selection points[] = { { 1, 1 }, { 4, 4 } };
    const tkui_code_selection word = { 1, 2 };
    uint64_t revision, selection_revision;

    CHECK(tkui_code_document_configure(d, 4, 1, 1, 1) == TKUI_OK);
    CHECK(tkui_code_document_set_text(d, "\t  abc\n \tdef\nplain") == TKUI_OK);
    CHECK(tkui_code_document_set_selections(d, mixed, 3) == TKUI_OK);
    /* The cart within the deleted spaces falls on the remaining indentation border. */
    CHECK(tkui_code_document_command(d, TKUI_CODE_OUTDENT, 0) == TKUI_OK);
    equals(d, "\tabc\ndef\nplain");
    CHECK(tkui_code_document_selection_count(d) == 3);
    CHECK(tkui_code_document_selection(d, 0).caret == 1);
    CHECK(tkui_code_document_selection(d, 1).caret == 3);
    CHECK(tkui_code_document_selection(d, 2).caret == 6);

    /* Without selection, Tab inserts text directly into each carriage. */
    CHECK(tkui_code_document_configure(d, 3, 1, 1, 1) == TKUI_OK);
    CHECK(tkui_code_document_set_text(d, "ab cd") == TKUI_OK);
    CHECK(tkui_code_document_set_selections(d, points, 2) == TKUI_OK);
    CHECK(tkui_code_document_command(d, TKUI_CODE_TAB, 0) == TKUI_OK);
    equals(d, "a  b c  d");

    /* Even selecting a single character changes the indent of its line and preserves the character itself. */
    CHECK(tkui_code_document_configure(d, 8, 0, 1, 1) == TKUI_OK);
    CHECK(tkui_code_document_set_text(d, "\tx\ny") == TKUI_OK);
    CHECK(tkui_code_document_set_selections(d, &word, 1) == TKUI_OK);
    CHECK(tkui_code_document_command(d, TKUI_CODE_TAB, 0) == TKUI_OK);
    equals(d, "\t\tx\ny");
    CHECK(tkui_code_document_command(d, TKUI_CODE_OUTDENT, 0) == TKUI_OK);
    equals(d, "\tx\ny");

    /* With zero indent, Shift+Tab saves both revisions and the last history entry. */
    CHECK(tkui_code_document_set_text(d, "x") == TKUI_OK);
    CHECK(tkui_code_document_insert(d, "!", 0) == TKUI_OK);
    revision = tkui_code_document_revision(d);
    selection_revision = tkui_code_document_selection_revision(d);
    CHECK(tkui_code_document_command(d, TKUI_CODE_OUTDENT, 0) == TKUI_OK);
    equals(d, "!x");
    CHECK(tkui_code_document_revision(d) == revision);
    CHECK(tkui_code_document_selection_revision(d) == selection_revision);
    CHECK(tkui_code_document_command(d, TKUI_CODE_UNDO, 0) == TKUI_OK);
    equals(d, "x");
}

/**
 * @brief Implements sequential failings at each point of transaction preparation.
 * @param d A non-null, borrowed document on its UI thread.
 * @return Returns nothing, checks text, history, and live selection counter.
 */
static void atomic_failure(tkui_code_document *d)
{
    size_t limit;
    uint64_t revision;
    CHECK(tkui_code_document_set_text(d, "cat\ndog\nyak") == TKUI_OK);
    CHECK(tkui_code_document_rectangle(d, 0, 1, 2, 2) == TKUI_OK);
    revision = tkui_code_document_revision(d);
    for (limit = 0; limit < 512; ++limit)
    {
        size_t before = tkui_test_live_allocations();
        tkui_status status;
        tkui_test_fail_allocations_after(limit);
        status = tkui_code_document_insert(d, "AB", 0);
        tkui_test_reset_allocations();
        if (status == TKUI_OK)
        {
            break;
        }
        CHECK(status == TKUI_ERROR_MEMORY);
        CHECK(tkui_test_live_allocations() == before);
        CHECK(tkui_code_document_revision(d) == revision);
        CHECK(tkui_code_document_selection_count(d) == 3);
        equals(d, "cat\ndog\nyak");
    }
    CHECK(limit < 512);
    equals(d, "cABt\ndABg\nyABk");
    CHECK(tkui_code_document_command(d, TKUI_CODE_UNDO, 0) == TKUI_OK);
    equals(d, "cat\ndog\nyak");
}

/**
 * @brief Checks expanded tabs, word selection, and incremental clipping range.
 * @param d A non-null, borrowed document on its UI thread.
 * @return Does not return anything, checks all carts and history.
 */
static void navigation_and_cut(tkui_code_document *d)
{
    size_t start = 0, old_end = 0, new_end = 0;
    tkui_code_selection sel;
    uint64_t revision;
    CHECK(tkui_code_document_set_text(d, "x\tab\n    cd") == TKUI_OK);
    CHECK(tkui_code_document_configure(d, 4, 1, 1, 1) == TKUI_OK);
    CHECK(tkui_code_document_visual_offset(d, 0, 2) == 1);
    CHECK(tkui_code_document_visual_offset(d, 0, 4) == 2);
    CHECK(tkui_code_document_visual_column(d, 2) == 4);
    CHECK(tkui_code_document_rectangle(d, 0, 4, 1, 5) == TKUI_OK);
    sel = tkui_code_document_selection(d, 1);
    CHECK(sel.anchor == 9 && sel.caret == 10);
    CHECK(tkui_code_document_insert(d, "", 0) == TKUI_OK);
    equals(d, "x\tb\n    d");
    CHECK(tkui_code_document_change(d, &start, &old_end, &new_end));
    CHECK(start == 2 && old_end == 10 && new_end == 8);
    revision = tkui_code_document_revision(d);
    CHECK(tkui_code_document_insert(d, "", 0) == TKUI_OK);
    CHECK(tkui_code_document_revision(d) == revision);
    CHECK(tkui_code_document_command(d, TKUI_CODE_UNDO, 0) == TKUI_OK);
    equals(d, "x\tab\n    cd");
    CHECK(tkui_code_document_insert(d, "Q", 0) == TKUI_OK);
    CHECK(tkui_code_document_command(d, TKUI_CODE_REDO, 0) == TKUI_OK);
    equals(d, "x\tQb\n    Qd");
    CHECK(tkui_code_document_set_text(d, "foo_bar  два\r\nend") == TKUI_OK);
    CHECK(tkui_code_document_command(d, TKUI_CODE_WORD_RIGHT, 0) == TKUI_OK);
    CHECK(tkui_code_document_selection(d, 0).caret == 9);
    CHECK(tkui_code_document_command(d, TKUI_CODE_WORD_RIGHT, 1) == TKUI_OK);
    sel = tkui_code_document_selection(d, 0);
    CHECK(sel.anchor == 9 && sel.caret == 15);
    CHECK(tkui_code_document_command(d, TKUI_CODE_WORD_LEFT, 1) == TKUI_OK);
    CHECK(tkui_code_document_selection(d, 0).caret == 9);
    CHECK(tkui_code_document_command(d, TKUI_CODE_WORD_LEFT, 0) == TKUI_OK);
    CHECK(tkui_code_document_selection(d, 0).caret == 0);
}

/**
 * @brief Tests access to a remote row and column with all memory allocations denied.
 * @param d A non-null, borrowed document on its UI thread.
 * @return Returns nothing, checks large document ranges and local substitution.
 */
static void large_document(tkui_code_document *d)
{
    size_t i, row, col;
    const size_t rows = 8192, stride = 256;
    char sample[16];
    char *source = tkui_alloc(rows * stride + 1);
    CHECK(source != NULL);
    if (!source)
    {
        return;
    }
    memset(source, 's', rows * stride);
    for (i = 0; i < rows; ++i)
    {
        source[i * stride + 64] = '\t';
        source[(i + 1) * stride - 2] = '\r';
        source[(i + 1) * stride - 1] = '\n';
    }
    CHECK(tkui_code_document_set_text(d, source) == TKUI_OK);
    tkui_free(source);
    tkui_test_fail_allocations_after(0);
    for (i = 0; i < 512; ++i)
    {
        row = i * 13;
        col = 17 + i % 183;
        CHECK(tkui_code_document_line_start(d, row) == row * stride);
        CHECK(tkui_code_document_offset(d, row, col) == row * stride + col);
        CHECK(tkui_code_document_read(d, row * stride + 137, sample, 16) == 16);
        CHECK(!memcmp(sample, "ssssssssssssssss", 16));
        CHECK(tkui_code_document_visual_column(d, row * stride + 68) == 71);
    }
    tkui_test_reset_allocations();
    CHECK(tkui_code_document_replace(d, stride * 4096, stride * 4096 + 1, "é") == TKUI_OK);
    CHECK(tkui_code_document_offset(d, 4097, 1) == stride * 4097 + 2);
    CHECK(tkui_code_document_command(d, TKUI_CODE_UNDO, 0) == TKUI_OK);
    CHECK(tkui_code_document_length(d) == rows * stride);
}

/**
 * @brief Checks for strict UTF-16 coordinates, grapheme, CRLF, and scan buffer junction.
 * @param d Borrowed UI thread document, not NULL; content is replaced.
 * @return Does not return anything, records exact conversion violations.
 */
static void utf16_positions(tkui_code_document *d)
{
    static const size_t bytes[] = { 0, 1, 5, 6, 8, 9, 11, 13, 14 };
    static const tkui_code_position_utf16 positions[] = { { 0, 0 }, { 0, 1 }, { 0, 3 },
                                                          { 0, 4 }, { 0, 5 }, { 0, 6 },
                                                          { 1, 0 }, { 1, 1 }, { 2, 0 } };
    static const tkui_code_position_utf16 invalid[] = { { 0, 2 }, { 0, 7 }, { 1, 2 },
                                                        { 2, 1 }, { 3, 0 }, { 0, SIZE_MAX } };
    char boundary[521];
    size_t i, offset;
    tkui_code_position_utf16 position;
    CHECK(tkui_code_document_set_text(d,
                                      "A\xf0\x9f\x98\x80"
                                      "e\xcc\x81\t\r\n\xd0\x91\n") == TKUI_OK);
    tkui_test_fail_allocations_after(0);
    for (i = 0; i < sizeof(bytes) / sizeof(bytes[0]); ++i)
    {
        CHECK(tkui_code_document_to_utf16(d, bytes[i], &position) == TKUI_OK);
        CHECK(position.line == positions[i].line && position.character == positions[i].character);
        CHECK(tkui_code_document_from_utf16(d, positions[i], &offset) == TKUI_OK);
        CHECK(offset == bytes[i]);
    }
    for (i = 0; i < sizeof(invalid) / sizeof(invalid[0]); ++i)
    {
        offset = 777;
        CHECK(tkui_code_document_from_utf16(d, invalid[i], &offset) == TKUI_ERROR_ARGUMENT);
        CHECK(offset == 777);
    }
    for (i = 2; i <= 15; ++i)
    {
        if (i <= 4 || i == 7 || i == 10 || i == 12 || i == 15)
        {
            position.line = 777;
            position.character = 888;
            CHECK(tkui_code_document_to_utf16(d, i, &position) == TKUI_ERROR_ARGUMENT);
            CHECK(position.line == 777 && position.character == 888);
        }
    }
    CHECK(tkui_code_document_to_utf16(NULL, 0, &position) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_code_document_to_utf16(d, 0, NULL) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_code_document_from_utf16(d, positions[0], NULL) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_code_document_from_utf16(NULL, positions[0], &offset) == TKUI_ERROR_ARGUMENT);
    tkui_test_reset_allocations();

    memset(boundary, 'x', sizeof(boundary) - 1);
    memcpy(boundary + 254, "\xf0\x9f\x98\x80", 4);
    boundary[520] = 0;
    CHECK(tkui_code_document_set_text(d, boundary) == TKUI_OK);
    CHECK(tkui_code_document_to_utf16(d, 520, &position) == TKUI_OK);
    CHECK(position.line == 0 && position.character == 518);
    CHECK(tkui_code_document_from_utf16(d, position, &offset) == TKUI_OK && offset == 520);
    position.character = 255;
    CHECK(tkui_code_document_from_utf16(d, position, &offset) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_code_document_to_utf16(d, 256, &position) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_code_document_set_text(d, "") == TKUI_OK);
    CHECK(tkui_code_document_to_utf16(d, 0, &position) == TKUI_OK);
    CHECK(position.line == 0 && position.character == 0);
    CHECK(tkui_code_document_from_utf16(d, position, &offset) == TKUI_OK && offset == 0);
}

/**
 * @brief Checks for overwriting, outdated data rejection, and rollback on each memory failure.
 * @param d Borrowed UI thread document, not NULL; content and history are replaced.
 * @return Returns nothing, checks for atomicity of text, selections, revisions, and undo/redo.
 */
static void batch_edits(tkui_code_document *d)
{
    static const tkui_code_text_edit edits[] = { { 8, 11, "Y" }, { 0, 3, "kitten" }, { 4, 7, "" } };
    static const tkui_code_text_edit invalid[][2] = {
        { { 0, 4, "x" }, { 3, 5, "y" } },  { { 0, 0, "x" }, { 0, 0, "y" } },
        { { 0, 1, "x" }, { 0, 0, "y" } },  { { 0, 0, "x" }, { 4, 40, "y" } },
        { { 0, 0, "x" }, { 6, 5, "y" } },  { { 0, 0, "\xff" }, { 8, 11, "y" } },
        { { 0, 0, "x" }, { 8, 11, NULL } }
    };
    tkui_code_selection selections[] = { { 0, 0 }, { 11, 11 } };
    tkui_code_text_edit empty = { 0, 0, "" };
    size_t i, limit;
    uint64_t revision, selection_revision;
    CHECK(tkui_code_document_set_text(d, "cat dog yak") == TKUI_OK);
    CHECK(tkui_code_document_set_selections(d, selections, 2) == TKUI_OK);
    revision = tkui_code_document_revision(d);
    selection_revision = tkui_code_document_selection_revision(d);
    CHECK(tkui_code_document_apply_edits(NULL, NULL, 0, 0) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_code_document_apply_edits(d, NULL, 1, 0) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_code_document_apply_edits(d, edits, SIZE_MAX, 0) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_code_document_apply_edits(d, edits, 3, revision + 1) == TKUI_ERROR_VALIDATION);
    CHECK(tkui_code_document_apply_edits(d, NULL, 0, revision) == TKUI_OK);
    CHECK(tkui_code_document_apply_edits(d, &empty, 1, revision) == TKUI_OK);
    for (i = 0; i < sizeof(invalid) / sizeof(invalid[0]); ++i)
    {
        CHECK(tkui_code_document_apply_edits(d, invalid[i], 2, revision) == TKUI_ERROR_ARGUMENT);
        CHECK(tkui_code_document_revision(d) == revision);
        CHECK(tkui_code_document_selection_revision(d) == selection_revision);
        equals(d, "cat dog yak");
    }
    for (limit = 0; limit < 512; ++limit)
    {
        size_t live = tkui_test_live_allocations();
        tkui_status status;
        tkui_test_fail_allocations_after(limit);
        status = tkui_code_document_apply_edits(d, edits, 3, revision);
        tkui_test_reset_allocations();
        if (status == TKUI_OK)
        {
            break;
        }
        CHECK(status == TKUI_ERROR_MEMORY);
        CHECK(tkui_test_live_allocations() == live);
        CHECK(tkui_code_document_revision(d) == revision);
        CHECK(tkui_code_document_selection_revision(d) == selection_revision);
        CHECK(tkui_code_document_selection(d, 1).caret == 11);
        equals(d, "cat dog yak");
    }
    CHECK(limit < 512);
    equals(d, "kitten  Y");
    CHECK(tkui_code_document_revision(d) == revision + 1);
    CHECK(tkui_code_document_selection_count(d) == 2);
    CHECK(tkui_code_document_selection(d, 0).caret == 6);
    CHECK(tkui_code_document_selection(d, 1).caret == 9);
    CHECK(tkui_code_document_command(d, TKUI_CODE_UNDO, 0) == TKUI_OK);
    equals(d, "cat dog yak");
    CHECK(tkui_code_document_selection(d, 0).caret == 0);
    CHECK(tkui_code_document_selection(d, 1).caret == 11);
    CHECK(tkui_code_document_apply_edits(d, invalid[0], 2, 0) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_code_document_apply_edits(d, NULL, 0, 0) == TKUI_OK);
    CHECK(tkui_code_document_command(d, TKUI_CODE_REDO, 0) == TKUI_OK);
    equals(d, "kitten  Y");
    CHECK(tkui_code_document_command(d, TKUI_CODE_UNDO, 0) == TKUI_OK);
    CHECK(tkui_code_document_command(d, TKUI_CODE_UNDO, 0) == TKUI_OK);
    equals(d, "cat dog yak");
    CHECK(tkui_code_document_command(d, TKUI_CODE_REDO, 0) == TKUI_OK);
    equals(d, "kitten  Y");

    /* UTF-16 conversion does not allow the packet to cut the combined grapheme. */
    CHECK(tkui_code_document_set_text(d, "e\xcc\x81") == TKUI_OK);
    empty.first = 1;
    empty.last = 3;
    CHECK(tkui_code_document_apply_edits(d, &empty, 1, 0) == TKUI_ERROR_ARGUMENT);
    equals(d, "e\xcc\x81");
}

/**
 * @brief Tests adjacent substitutions, reverse selection, and graph merger between substitutions.
 * @param d Borrowed UI thread document, not NULL; content and history are replaced.
 * @return Returns nothing, checks the result coordinates and cancels the packet.
 */
static void batch_boundaries(tkui_code_document *d)
{
    static const tkui_code_text_edit adjacent[] = {
        { 4, 5, "D" }, { 3, 4, "C" }, { 1, 2, "B" }, { 0, 1, "A" }
    };
    static const tkui_code_text_edit combining[] = { { 1, 2, "\xcc\x81" }, { 0, 1, "e" } };
    static const tkui_code_text_edit at_end[] = { { 2, 2, "!" }, { 0, 2, "X" } };
    tkui_code_selection selection = { 5, 0 };
    size_t start, old_end, new_end;
    CHECK(tkui_code_document_set_text(d, "ab\ncd") == TKUI_OK);
    CHECK(tkui_code_document_set_selections(d, &selection, 1) == TKUI_OK);
    CHECK(tkui_code_document_apply_edits(d, adjacent, 4, 0) == TKUI_OK);
    equals(d, "AB\nCD");
    selection = tkui_code_document_selection(d, 0);
    CHECK(selection.anchor == 5 && selection.caret == 1);
    CHECK(tkui_code_document_change(d, &start, &old_end, &new_end));
    CHECK(start == 0 && old_end == 5 && new_end == 5);
    CHECK(tkui_code_document_command(d, TKUI_CODE_UNDO, 0) == TKUI_OK);
    equals(d, "ab\ncd");
    selection = tkui_code_document_selection(d, 0);
    CHECK(selection.anchor == 5 && selection.caret == 0);

    CHECK(tkui_code_document_set_text(d, "ab") == TKUI_OK);
    CHECK(tkui_code_document_apply_edits(d, combining, 2, 0) == TKUI_OK);
    equals(d, "e\xcc\x81");
    CHECK(tkui_code_document_next(d, 0) == 3);
    CHECK(tkui_code_document_selection(d, 0).caret == 3);
    CHECK(tkui_code_document_command(d, TKUI_CODE_UNDO, 0) == TKUI_OK);
    equals(d, "ab");
    CHECK(tkui_code_document_apply_edits(d, at_end, 2, 0) == TKUI_OK);
    equals(d, "X!");
}

/**
 * @brief Tests configuration ownership, validation, and independence from history and indents.
 * @param d Borrowing UI thread document, not NULL; text and settings are overwritten.
 * @return Returns nothing, checks for failure rules and autopar behavior.
 */
static void editing_rules(tkui_code_document *d)
{
    char line[] = "#", open[] = "<!--", close[] = "-->";
    tkui_code_auto_pair pairs[] = { { '`', '`' }, { '<', '>' } };
    tkui_code_editing_rules rules = { line, open, close, pairs, 2 };
    tkui_code_editing_rules invalid, empty = { 0 };
    char maximum[130];
    const tkui_code_editing_rules *current;
    const tkui_code_auto_pair *saved;
    uint64_t revision, selection_revision;
    size_t i;
    CHECK(tkui_code_document_set_text(d, "abc") == TKUI_OK);
    CHECK(tkui_code_document_replace(d, 0, 1, "A") == TKUI_OK);
    revision = tkui_code_document_revision(d);
    selection_revision = tkui_code_document_selection_revision(d);
    CHECK(tkui_code_document_configure(d, 6, 0, 0, 0) == TKUI_OK);
    CHECK(tkui_code_document_set_editing_rules(d, &rules) == TKUI_OK);
    current = tkui_code_document_editing_rules(d);
    CHECK(current && current->line_comment != line && current->auto_pairs != pairs);
    saved = current->auto_pairs;
    line[0] = '!';
    open[0] = '!';
    pairs[0].close = '!';
    CHECK(strcmp(current->line_comment, "#") == 0);
    CHECK(strcmp(current->block_comment_start, "<!--") == 0 && current->auto_pairs[0].close == '`');
    CHECK(tkui_code_document_tab_width(d) == 6);
    CHECK(tkui_code_document_revision(d) == revision);
    CHECK(tkui_code_document_selection_revision(d) == selection_revision);
    CHECK(tkui_code_document_command(d, TKUI_CODE_UNDO, 0) == TKUI_OK);
    equals(d, "abc");
    rules = *current;
    for (i = 0; i < 9; ++i)
    {
        invalid = rules;
        switch (i)
        {
            case 0:
                invalid.line_comment = "\xff";
                break;
            case 1:
                invalid.line_comment = "#\n";
                break;
            case 2:
                invalid.line_comment = " #";
                break;
            case 3:
                invalid.block_comment_end = NULL;
                break;
            case 4:
                invalid.auto_pairs = NULL;
                break;
            case 5:
                invalid.auto_pair_count = 33;
                break;
            case 6:
                pairs[0].open = 'a';
                invalid.auto_pairs = pairs;
                break;
            case 7:
                pairs[0].open = pairs[1].open;
                invalid.auto_pairs = pairs;
                break;
            default:
                invalid.line_comment = "# ";
                break;
        }
        CHECK(tkui_code_document_set_editing_rules(d, &invalid) == TKUI_ERROR_ARGUMENT);
        CHECK(current->auto_pairs == saved && strcmp(current->line_comment, "#") == 0);
    }
    tkui_test_fail_allocations_after(0);
    CHECK(tkui_code_document_set_editing_rules(d, &rules) == TKUI_ERROR_MEMORY);
    tkui_test_reset_allocations();
    CHECK(current->auto_pairs == saved);
    /* A getter call must also first copy all borrowed fields. */
    CHECK(tkui_code_document_set_editing_rules(d, current) == TKUI_OK);
    CHECK(strcmp(current->line_comment, "#") == 0);
    CHECK(tkui_code_document_set_text(d, "") == TKUI_OK);
    CHECK(tkui_code_document_insert(d, "`", 1) == TKUI_OK);
    equals(d, "`");
    CHECK(tkui_code_document_configure(d, 4, 1, 1, 1) == TKUI_OK);
    CHECK(tkui_code_document_set_text(d, "") == TKUI_OK);
    CHECK(tkui_code_document_insert(d, "`", 1) == TKUI_OK);
    equals(d, "``");
    revision = tkui_code_document_revision(d);
    CHECK(tkui_code_document_insert(d, "`", 1) == TKUI_OK);
    CHECK(tkui_code_document_selection(d, 0).caret == 2);
    CHECK(tkui_code_document_revision(d) == revision);
    CHECK(tkui_code_document_set_text(d, "") == TKUI_OK);
    CHECK(tkui_code_document_insert(d, "<", 1) == TKUI_OK);
    equals(d, "<>");
    CHECK(tkui_code_document_command(d, TKUI_CODE_BACKSPACE, 0) == TKUI_OK);
    equals(d, "");
    CHECK(tkui_code_document_insert(d, "(", 1) == TKUI_OK);
    equals(d, "(");
    CHECK(tkui_code_document_set_text(d, "") == TKUI_OK);
    CHECK(tkui_code_document_insert(d, "`", 0) == TKUI_OK);
    equals(d, "`");
    /* The boundary prefix is placed with the added space without going beyond the buffer. */
    CHECK(tkui_code_editing_rules_init(&rules) == TKUI_OK);
    memset(maximum, '#', 129);
    maximum[128] = 0;
    rules.line_comment = maximum;
    CHECK(tkui_code_document_set_editing_rules(d, &rules) == TKUI_OK);
    maximum[128] = '#';
    maximum[129] = 0;
    CHECK(tkui_code_document_set_editing_rules(d, &rules) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_code_document_set_text(d, "x") == TKUI_OK);
    CHECK(tkui_code_document_command(d, TKUI_CODE_COMMENT, 0) == TKUI_OK);
    CHECK(tkui_code_document_length(d) == 130);
    CHECK(tkui_code_document_command(d, TKUI_CODE_COMMENT, 0) == TKUI_OK);
    equals(d, "x");
    tkui_test_fail_allocations_after(0);
    CHECK(tkui_code_document_set_editing_rules(d, &empty) == TKUI_OK);
    CHECK(tkui_code_document_command(d, TKUI_CODE_COMMENT, 0) == TKUI_ERROR_UNSUPPORTED);
    CHECK(tkui_code_document_command(d, TKUI_CODE_BLOCK_COMMENT, 0) == TKUI_ERROR_UNSUPPORTED);
    CHECK(tkui_code_document_set_editing_rules(d, NULL) == TKUI_OK);
    tkui_test_reset_allocations();
    CHECK(tkui_code_editing_rules_init(NULL) == TKUI_ERROR_ARGUMENT);
    CHECK(!tkui_code_document_editing_rules(NULL));
    CHECK(tkui_code_document_set_editing_rules(NULL, &empty) == TKUI_ERROR_ARGUMENT);
}

/**
 * @brief Checks language comments, selection direction, multicursor, and memory failures.
 * @param d Borrowed UI thread document, not NULL; text and rules are replaced.
 * @return Returns nothing, compares exact bytes, revisions, undo/redo, and live allocations.
 */
static void configured_comments(tkui_code_document *d)
{
    static const char *const markers[] = { "#", "--", "※" };
    tkui_code_editing_rules rules;
    tkui_code_selection selections[2];
    uint64_t revision, selection_revision;
    size_t i, limit;
    char expected[128];
    CHECK(tkui_code_editing_rules_init(&rules) == TKUI_OK);
    for (i = 0; i < sizeof(markers) / sizeof(markers[0]); ++i)
    {
        rules.line_comment = markers[i];
        CHECK(tkui_code_document_set_editing_rules(d, &rules) == TKUI_OK);
        CHECK(tkui_code_document_set_text(d, "  α\r\n\tβ\n") == TKUI_OK);
        selections[0].anchor = tkui_code_document_length(d);
        selections[0].caret = 0;
        CHECK(tkui_code_document_set_selections(d, selections, 1) == TKUI_OK);
        snprintf(expected, sizeof(expected), "  %s α\r\n\t%s β\n", markers[i], markers[i]);
        CHECK(tkui_code_document_command(d, TKUI_CODE_COMMENT, 0) == TKUI_OK);
        equals(d, expected);
        CHECK(tkui_code_document_command(d, TKUI_CODE_COMMENT, 0) == TKUI_OK);
        equals(d, "  α\r\n\tβ\n");
        CHECK(tkui_code_document_selection(d, 0).caret == 0);
    }
    CHECK(tkui_code_document_set_editing_rules(d, NULL) == TKUI_OK);
    CHECK(tkui_code_document_set_text(d, "Ágj\r\nbody") == TKUI_OK);
    selections[0].anchor = tkui_code_document_length(d);
    selections[0].caret = 0;
    CHECK(tkui_code_document_set_selections(d, selections, 1) == TKUI_OK);
    CHECK(tkui_code_document_command(d, TKUI_CODE_BLOCK_COMMENT, 0) == TKUI_OK);
    equals(d, "/*Ágj\r\nbody*/");
    CHECK(tkui_code_document_selection(d, 0).caret == 2);
    CHECK(tkui_code_document_selection(d, 0).anchor == selections[0].anchor + 2);
    CHECK(tkui_code_document_command(d, TKUI_CODE_BLOCK_COMMENT, 0) == TKUI_OK);
    equals(d, "Ágj\r\nbody");
    CHECK(tkui_code_document_selection(d, 0).anchor == selections[0].anchor);
    CHECK(tkui_code_document_command(d, TKUI_CODE_UNDO, 0) == TKUI_OK);
    equals(d, "/*Ágj\r\nbody*/");
    CHECK(tkui_code_document_command(d, TKUI_CODE_REDO, 0) == TKUI_OK);
    equals(d, "Ágj\r\nbody");
    CHECK(tkui_code_document_set_text(d, "") == TKUI_OK);
    CHECK(tkui_code_document_command(d, TKUI_CODE_BLOCK_COMMENT, 0) == TKUI_OK);
    equals(d, "/**/");
    CHECK(tkui_code_document_selection(d, 0).caret == 2);
    CHECK(tkui_code_document_command(d, TKUI_CODE_BLOCK_COMMENT, 0) == TKUI_OK);
    equals(d, "");
    CHECK(tkui_code_document_set_text(d, "/*wrapped*/") == TKUI_OK);
    CHECK(tkui_code_document_command(d, TKUI_CODE_SELECT_ALL, 0) == TKUI_OK);
    CHECK(tkui_code_document_command(d, TKUI_CODE_BLOCK_COMMENT, 0) == TKUI_OK);
    equals(d, "wrapped");
    CHECK(tkui_code_document_selection(d, 0).anchor == 0);
    CHECK(tkui_code_document_selection(d, 0).caret == strlen("wrapped"));

    CHECK(tkui_code_document_set_text(d, "one two") == TKUI_OK);
    selections[0].anchor = 0;
    selections[0].caret = 3;
    selections[1].anchor = 7;
    selections[1].caret = 4;
    CHECK(tkui_code_document_set_selections(d, selections, 2) == TKUI_OK);
    revision = tkui_code_document_revision(d);
    selection_revision = tkui_code_document_selection_revision(d);
    for (limit = 0; limit < 512; ++limit)
    {
        size_t live = tkui_test_live_allocations();
        tkui_status status;
        tkui_test_fail_allocations_after(limit);
        status = tkui_code_document_command(d, TKUI_CODE_BLOCK_COMMENT, 0);
        tkui_test_reset_allocations();
        if (status == TKUI_OK)
        {
            break;
        }
        CHECK(status == TKUI_ERROR_MEMORY);
        CHECK(tkui_test_live_allocations() == live);
        CHECK(tkui_code_document_revision(d) == revision);
        CHECK(tkui_code_document_selection_revision(d) == selection_revision);
        equals(d, "one two");
    }
    CHECK(limit < 512);
    equals(d, "/*one*/ /*two*/");
    CHECK(tkui_code_document_selection(d, 0).anchor == 2);
    CHECK(tkui_code_document_selection(d, 0).caret == 5);
    CHECK(tkui_code_document_selection(d, 1).anchor == 13);
    CHECK(tkui_code_document_selection(d, 1).caret == 10);
    CHECK(tkui_code_document_command(d, TKUI_CODE_UNDO, 0) == TKUI_OK);
    equals(d, "one two");
    CHECK(tkui_code_document_selection(d, 1).caret == 4);
    CHECK(tkui_code_document_set_text(d, "/*a*/") == TKUI_OK);
    selections[0].anchor = 0;
    selections[0].caret = 2;
    selections[1].anchor = 2;
    selections[1].caret = 3;
    CHECK(tkui_code_document_set_selections(d, selections, 2) == TKUI_OK);
    revision = tkui_code_document_revision(d);
    selection_revision = tkui_code_document_selection_revision(d);
    CHECK(tkui_code_document_command(d, TKUI_CODE_BLOCK_COMMENT, 0) == TKUI_ERROR_ARGUMENT);
    equals(d, "/*a*/");
    CHECK(tkui_code_document_revision(d) == revision);
    CHECK(tkui_code_document_selection_revision(d) == selection_revision);

    rules.line_comment = NULL;
    rules.block_comment_start = "<!--";
    rules.block_comment_end = "-->";
    CHECK(tkui_code_document_set_editing_rules(d, &rules) == TKUI_OK);
    CHECK(tkui_code_document_set_text(d, "текст") == TKUI_OK);
    CHECK(tkui_code_document_command(d, TKUI_CODE_SELECT_ALL, 0) == TKUI_OK);
    CHECK(tkui_code_document_command(d, TKUI_CODE_BLOCK_COMMENT, 0) == TKUI_OK);
    equals(d, "<!--текст-->");
    CHECK(tkui_code_document_command(d, TKUI_CODE_BLOCK_COMMENT, 0) == TKUI_OK);
    equals(d, "текст");
    rules.block_comment_start = "«";
    rules.block_comment_end = "»";
    CHECK(tkui_code_document_set_editing_rules(d, &rules) == TKUI_OK);
    CHECK(tkui_code_document_command(d, TKUI_CODE_BLOCK_COMMENT, 0) == TKUI_OK);
    equals(d, "«текст»");
    CHECK(tkui_code_document_command(d, TKUI_CODE_BLOCK_COMMENT, 0) == TKUI_OK);
    equals(d, "текст");
    CHECK(tkui_code_document_set_editing_rules(d, NULL) == TKUI_OK);
}

/**
 * @brief Checks for deletion of words, Unicode, spaces, line breaks, and carriage crossings.
 * @param d Borrowed UI thread document, not NULL; content and history are replaced.
 * @return Returns nothing, checks for exact bytes, carts, and reversibility of commands.
 */
static void delete_words(tkui_code_document *d)
{
    tkui_code_selection selections[3] = { { 3, 3 }, { 7, 7 }, { 0, 0 } };
    uint64_t revision, selection_revision;
    CHECK(tkui_code_document_set_text(d, "one two") == TKUI_OK);
    CHECK(tkui_code_document_command(d, TKUI_CODE_DELETE_WORD_RIGHT, 1) == TKUI_OK);
    equals(d, "two");
    CHECK(tkui_code_document_selection(d, 0).caret == 0);
    CHECK(tkui_code_document_command(d, TKUI_CODE_UNDO, 0) == TKUI_OK);
    equals(d, "one two");
    CHECK(tkui_code_document_set_selections(d, &selections[1], 1) == TKUI_OK);
    CHECK(tkui_code_document_command(d, TKUI_CODE_DELETE_WORD_LEFT, 0) == TKUI_OK);
    equals(d, "one ");
    CHECK(tkui_code_document_selection(d, 0).caret == 4);
    CHECK(tkui_code_document_command(d, TKUI_CODE_UNDO, 0) == TKUI_OK);
    CHECK(tkui_code_document_selection(d, 0).caret == 7);

    /* The late cart expands at the beginning of the early non-empty allocation. */
    selections[0].anchor = 4;
    selections[0].caret = 2;
    selections[1].anchor = selections[1].caret = 5;
    CHECK(tkui_code_document_set_text(d, "abcdef ghi") == TKUI_OK);
    CHECK(tkui_code_document_set_selections(d, selections, 2) == TKUI_OK);
    CHECK(tkui_code_document_command(d, TKUI_CODE_DELETE_WORD_LEFT, 0) == TKUI_OK);
    equals(d, "f ghi");
    CHECK(tkui_code_document_selection_count(d) == 1);
    CHECK(tkui_code_document_command(d, TKUI_CODE_UNDO, 0) == TKUI_OK);
    CHECK(tkui_code_document_selection(d, 0).anchor == 4);
    CHECK(tkui_code_document_selection(d, 0).caret == 2);
    CHECK(tkui_code_document_selection(d, 1).caret == 5);
    CHECK(tkui_code_document_command(d, TKUI_CODE_REDO, 0) == TKUI_OK);
    equals(d, "f ghi");

    CHECK(tkui_code_document_set_text(d, "one two three") == TKUI_OK);
    selections[0].anchor = selections[0].caret = 4;
    selections[1].anchor = selections[1].caret = 8;
    selections[2].anchor = selections[2].caret = 0;
    CHECK(tkui_code_document_set_selections(d, selections, 3) == TKUI_OK);
    CHECK(tkui_code_document_command(d, TKUI_CODE_DELETE_WORD_LEFT, 0) == TKUI_OK);
    equals(d, "three");
    CHECK(tkui_code_document_selection_count(d) == 1);

    CHECK(tkui_code_document_set_text(d, "e\xcc\x81 два\r\nend") == TKUI_OK);
    CHECK(tkui_code_document_command(d, TKUI_CODE_DELETE_WORD_RIGHT, 0) == TKUI_OK);
    equals(d, "два\r\nend");
    CHECK(tkui_code_document_command(d, TKUI_CODE_DELETE_WORD_RIGHT, 0) == TKUI_OK);
    equals(d, "\r\nend");
    CHECK(tkui_code_document_command(d, TKUI_CODE_DELETE_WORD_RIGHT, 0) == TKUI_OK);
    equals(d, "end");
    CHECK(tkui_code_document_command(d, TKUI_CODE_UNDO, 0) == TKUI_OK);
    CHECK(tkui_code_document_command(d, TKUI_CODE_DOWN, 0) == TKUI_OK);
    CHECK(tkui_code_document_command(d, TKUI_CODE_DELETE_WORD_LEFT, 0) == TKUI_OK);
    equals(d, "end");

    CHECK(tkui_code_document_set_text(d, "(abc)!") == TKUI_OK);
    selections[0].anchor = 4;
    selections[0].caret = 1;
    CHECK(tkui_code_document_set_selections(d, selections, 1) == TKUI_OK);
    CHECK(tkui_code_document_command(d, TKUI_CODE_DELETE_WORD_RIGHT, 0) == TKUI_OK);
    equals(d, "()!");
    CHECK(tkui_code_document_command(d, TKUI_CODE_UNDO, 0) == TKUI_OK);
    equals(d, "(abc)!");
    CHECK(tkui_code_document_set_text(d, "") == TKUI_OK);
    revision = tkui_code_document_revision(d);
    selection_revision = tkui_code_document_selection_revision(d);
    CHECK(tkui_code_document_command(d, TKUI_CODE_DELETE_WORD_LEFT, 0) == TKUI_OK);
    CHECK(tkui_code_document_command(d, TKUI_CODE_DELETE_WORD_RIGHT, 0) == TKUI_OK);
    CHECK(tkui_code_document_revision(d) == revision);
    CHECK(tkui_code_document_selection_revision(d) == selection_revision);
}

/**
 * @brief Checks the boundaries of name parts, directed highlights, Unicode, and general undo.
 * @param d Borrowing live UI thread document, not NULL; text and history are replaced.
 * @return Returns nothing, checks items, edit results, and revisions.
 */
static void word_parts(tkui_code_document *d)
{
    static const struct
    {
        const char *source;
        size_t offset, right, left;
    } cases[] = { { "camelCaseName", 0, 5, 0 },
                  { "camelCaseName", 5, 9, 0 },
                  { "camelCaseName", 9, 13, 5 },
                  { "camelCaseName", 13, 13, 9 },
                  { "HTTPServer", 0, 4, 0 },
                  { "HTTPServer", 10, 10, 4 },
                  { "XML2Parser", 0, 2, 0 },
                  { "version2Value", 8, 13, 0 },
                  { "snake__case", 0, 5, 0 },
                  { "snake__case", 11, 11, 7 },
                  { "kebab-case", 10, 10, 6 },
                  { "e\xcc\x81Value", 0, 3, 0 },
                  { "ёжValue", 0, 9, 0 },
                  { "🌍Name", 0, 4, 0 },
                  { "a\r\nb", 1, 3, 0 },
                  { "a\r\nb", 3, 4, 1 },
                  { "", 0, 0, 0 } };

    size_t i;
    int right;
    for (i = 0; i < sizeof(cases) / sizeof(cases[0]); ++i)
    {
        for (right = 0; right < 2; ++right)
        {
            tkui_code_selection seed = { cases[i].offset, cases[i].offset };
            size_t target = right ? cases[i].right : cases[i].left;
            tkui_code_command move = right ? TKUI_CODE_WORD_PART_RIGHT : TKUI_CODE_WORD_PART_LEFT;
            tkui_code_command erase =
                right ? TKUI_CODE_DELETE_WORD_PART_RIGHT : TKUI_CODE_DELETE_WORD_PART_LEFT;
            size_t first = seed.caret < target ? seed.caret : target;
            size_t last = seed.caret > target ? seed.caret : target;
            char expected[128];
            uint64_t revision;
            CHECK(tkui_code_document_set_text(d, cases[i].source) == TKUI_OK);
            CHECK(tkui_code_document_set_selections(d, &seed, 1) == TKUI_OK);
            revision = tkui_code_document_revision(d);
            CHECK(tkui_code_document_command(d, move, 1) == TKUI_OK);
            CHECK(tkui_code_document_selection(d, 0).anchor == seed.anchor);
            CHECK(tkui_code_document_selection(d, 0).caret == target);
            CHECK(tkui_code_document_revision(d) == revision);
            CHECK(tkui_code_document_set_selections(d, &seed, 1) == TKUI_OK);
            CHECK(tkui_code_document_command(d, move, 0) == TKUI_OK);
            CHECK(tkui_code_document_selection(d, 0).anchor == target);
            CHECK(tkui_code_document_selection(d, 0).caret == target);
            CHECK(tkui_code_document_set_selections(d, &seed, 1) == TKUI_OK);
            memcpy(expected, cases[i].source, first);
            memcpy(expected + first, cases[i].source + last, strlen(cases[i].source) - last + 1);
            CHECK(tkui_code_document_command(d, erase, 1) == TKUI_OK);
            equals(d, expected);
            CHECK(tkui_code_document_command(d, TKUI_CODE_UNDO, 0) == TKUI_OK);
            equals(d, cases[i].source);
            CHECK(tkui_code_document_selection(d, 0).caret == seed.caret);
        }
    }
    /* Adjacent deletions are merged, and a non-empty reverse range is deleted exactly. */
    {
        tkui_code_selection seeds[] = { { 2, 2 }, { 5, 5 }, { 12, 9 } };
        CHECK(tkui_code_document_set_text(d, "camelCaseName") == TKUI_OK);
        CHECK(tkui_code_document_set_selections(d, seeds, 3) == TKUI_OK);
        CHECK(tkui_code_document_command(d, TKUI_CODE_DELETE_WORD_PART_RIGHT, 0) == TKUI_OK);
        equals(d, "cae");
        CHECK(tkui_code_document_selection_count(d) == 1);
        CHECK(tkui_code_document_command(d, TKUI_CODE_UNDO, 0) == TKUI_OK);
        equals(d, "camelCaseName");
        CHECK(tkui_code_document_selection_count(d) == 3);
        CHECK(tkui_code_document_selection(d, 2).anchor == 12);
        CHECK(tkui_code_document_selection(d, 2).caret == 9);
        CHECK(tkui_code_document_command(d, TKUI_CODE_REDO, 0) == TKUI_OK);
        equals(d, "cae");
    }
    /* Navigation without Shift collapses the range to the corresponding edge. */
    for (right = 0; right < 2; ++right)
    {
        tkui_code_selection seed = { 9, 2 };
        CHECK(tkui_code_document_set_text(d, "camelCaseName") == TKUI_OK);
        CHECK(tkui_code_document_set_selections(d, &seed, 1) == TKUI_OK);
        CHECK(tkui_code_document_command(
                  d, right ? TKUI_CODE_WORD_PART_RIGHT : TKUI_CODE_WORD_PART_LEFT, 0) == TKUI_OK);
        CHECK(tkui_code_document_selection(d, 0).caret == (right ? 9 : 2));
    }
    /* The name boundary beyond several rope nodes is calculated without cutting the grapheme. */
    {
        char source[9000];
        tkui_code_selection seed = { 0, 0 };
        memset(source, 'a', 8191);
        memcpy(source + 8191, "Value", 6);
        CHECK(tkui_code_document_set_text(d, source) == TKUI_OK);
        CHECK(tkui_code_document_command(d, TKUI_CODE_WORD_PART_RIGHT, 0) == TKUI_OK);
        CHECK(tkui_code_document_selection(d, 0).caret == 8191);
        seed.anchor = seed.caret = 8196;
        CHECK(tkui_code_document_set_selections(d, &seed, 1) == TKUI_OK);
        CHECK(tkui_code_document_command(d, TKUI_CODE_WORD_PART_LEFT, 0) == TKUI_OK);
        CHECK(tkui_code_document_selection(d, 0).caret == 8191);
    }
    /* Canceling navigation after the first cart is calculated saves both carts and redo. */
    for (right = 0; right < 2; ++right)
    {
        tkui_code_selection seeds[] = { { 3, 3 }, { 12, 12 } };
        size_t limit;
        CHECK(tkui_code_document_set_text(d, "camelCase fooBar") == TKUI_OK);
        CHECK(tkui_code_document_set_selections(d, seeds, 2) == TKUI_OK);
        CHECK(tkui_code_document_insert(d, "!", 0) == TKUI_OK);
        CHECK(tkui_code_document_command(d, TKUI_CODE_UNDO, 0) == TKUI_OK);
        for (limit = 0; limit < 32; ++limit)
        {
            uint64_t revision = tkui_code_document_revision(d);
            uint64_t selection_revision = tkui_code_document_selection_revision(d);
            size_t live = tkui_test_live_allocations();
            tkui_status status;
            tkui_test_fail_allocations_after(limit);
            status = tkui_code_document_command(
                d, right ? TKUI_CODE_WORD_PART_RIGHT : TKUI_CODE_WORD_PART_LEFT, 1);
            tkui_test_reset_allocations();
            if (status == TKUI_OK)
            {
                break;
            }
            CHECK(status == TKUI_ERROR_MEMORY);
            CHECK(tkui_test_live_allocations() == live);
            CHECK(tkui_code_document_revision(d) == revision);
            CHECK(tkui_code_document_selection_revision(d) == selection_revision);
            CHECK(tkui_code_document_selection(d, 0).caret == 3);
            CHECK(tkui_code_document_selection(d, 1).caret == 12);
            CHECK(tkui_code_document_command(d, TKUI_CODE_REDO, 0) == TKUI_OK);
            equals(d, "cam!elCase fo!oBar");
            CHECK(tkui_code_document_command(d, TKUI_CODE_UNDO, 0) == TKUI_OK);
        }
        CHECK(limit < 32);
        equals(d, "camelCase fooBar");
    }
}

/**
 * @brief Checks for logical string deletion, excluded end of selection, and last EOL.
 * @param d Borrowed UI thread document, not NULL; content and history are replaced.
 * @return Returns nothing, checks the result and restores completely with one undo.
 */
static void delete_lines(tkui_code_document *d)
{
    static const struct
    {
        const char *source;
        tkui_code_selection selection;
        const char *expected;
    } cases[] = { { "one\ntwo\nthree", { 1, 1 }, "two\nthree" },
                  { "one\ntwo\nthree", { 5, 5 }, "one\nthree" },
                  { "one\ntwo\nthree", { 9, 9 }, "one\ntwo" },
                  { "one\r\ntwo\r\nthree", { 6, 6 }, "one\r\nthree" },
                  { "one\r\ntwo", { 6, 6 }, "one" },
                  { "one\r\n", { 5, 5 }, "one" },
                  { "one\ntwo\nthree", { 0, 4 }, "two\nthree" },
                  { "one\ntwo\nthree", { 8, 1 }, "three" },
                  { "one\ntwo\nthree", { 4, 13 }, "one" },
                  { "one\r\ntwo", { 8, 0 }, "" },
                  { "one\n\ntwo", { 4, 4 }, "one\ntwo" },
                  { "one", { 0, 0 }, "" },
                  { "", { 0, 0 }, "" },
                  { "e\xcc\x81\nдва", { 6, 6 }, "e\xcc\x81" } };

    size_t i;
    tkui_code_selection selections[] = { { 1, 1 }, { 5, 5 }, { 10, 10 } };
    for (i = 0; i < sizeof(cases) / sizeof(cases[0]); ++i)
    {
        CHECK(tkui_code_document_set_text(d, cases[i].source) == TKUI_OK);
        CHECK(tkui_code_document_set_selections(d, &cases[i].selection, 1) == TKUI_OK);
        CHECK(tkui_code_document_command(d, TKUI_CODE_DELETE_LINES, 1) == TKUI_OK);
        equals(d, cases[i].expected);
        CHECK(tkui_code_document_command(d, TKUI_CODE_UNDO, 0) == TKUI_OK);
        equals(d, cases[i].source);
        CHECK(tkui_code_document_selection(d, 0).anchor == cases[i].selection.anchor);
        CHECK(tkui_code_document_selection(d, 0).caret == cases[i].selection.caret);
    }
    CHECK(tkui_code_document_set_text(d, "one\ntwo\nthree\nfour") == TKUI_OK);
    CHECK(tkui_code_document_set_selections(d, selections, 3) == TKUI_OK);
    CHECK(tkui_code_document_command(d, TKUI_CODE_DELETE_LINES, 0) == TKUI_OK);
    equals(d, "four");
    CHECK(tkui_code_document_selection_count(d) == 1);
    CHECK(tkui_code_document_command(d, TKUI_CODE_UNDO, 0) == TKUI_OK);
    equals(d, "one\ntwo\nthree\nfour");
    CHECK(tkui_code_document_selection_count(d) == 3);
}

/**
 * @brief Checks for deleted to the end of the string, Unicode, CRLF, and multiple deletions.
 * @param d Borrowing live UI thread document, not NULL; text and history are replaced.
 * @return Returns nothing; checks the result, carts and redo with one undo.
 */
static void delete_to_line_edges(tkui_code_document *d)
{
    static const struct
    {
        const char *source;
        tkui_code_selection selection;
        tkui_code_command command;
        const char *expected;
        size_t caret;
    } cases[] = {
        { "  one two\r\nend", { 5, 5 }, TKUI_CODE_DELETE_TO_LINE_START, " two\r\nend", 0 },
        { "  one two\r\nend", { 5, 5 }, TKUI_CODE_DELETE_TO_LINE_END, "  one\r\nend", 5 },
        { "one\r\ntwo", { 5, 5 }, TKUI_CODE_DELETE_TO_LINE_START, "onetwo", 3 },
        { "one\r\ntwo", { 3, 3 }, TKUI_CODE_DELETE_TO_LINE_END, "onetwo", 3 },
        { "one\ntwo", { 4, 4 }, TKUI_CODE_DELETE_TO_LINE_START, "onetwo", 3 },
        { "one\ntwo", { 3, 3 }, TKUI_CODE_DELETE_TO_LINE_END, "onetwo", 3 },
        { "a\r\n\r\nb", { 3, 3 }, TKUI_CODE_DELETE_TO_LINE_END, "a\r\nb", 3 },
        { "a\r\n", { 3, 3 }, TKUI_CODE_DELETE_TO_LINE_START, "a", 1 },
        { "a\r\nb", { 3, 1 }, TKUI_CODE_DELETE_TO_LINE_START, "ab", 1 },
        { "a\r\nb", { 1, 3 }, TKUI_CODE_DELETE_TO_LINE_END, "ab", 1 },
        { "ёжe\xcc\x81🌍\r\nz", { 7, 7 }, TKUI_CODE_DELETE_TO_LINE_START, "🌍\r\nz", 0 },
        { "ёжe\xcc\x81🌍\r\nz", { 4, 4 }, TKUI_CODE_DELETE_TO_LINE_END, "ёж\r\nz", 4 }
    };

    tkui_code_selection selections[] = { { 1, 1 }, { 3, 3 }, { 7, 7 } };
    size_t i;
    int right;
    for (i = 0; i < sizeof(cases) / sizeof(cases[0]); ++i)
    {
        CHECK(tkui_code_document_set_text(d, cases[i].source) == TKUI_OK);
        CHECK(tkui_code_document_set_selections(d, &cases[i].selection, 1) == TKUI_OK);
        CHECK(tkui_code_document_command(d, cases[i].command, 1) == TKUI_OK);
        equals(d, cases[i].expected);
        CHECK(tkui_code_document_selection(d, 0).anchor == cases[i].caret);
        CHECK(tkui_code_document_selection(d, 0).caret == cases[i].caret);
        CHECK(tkui_code_document_command(d, TKUI_CODE_UNDO, 0) == TKUI_OK);
        equals(d, cases[i].source);
        CHECK(tkui_code_document_selection(d, 0).anchor == cases[i].selection.anchor);
        CHECK(tkui_code_document_selection(d, 0).caret == cases[i].selection.caret);
        CHECK(tkui_code_document_command(d, TKUI_CODE_REDO, 0) == TKUI_OK);
        equals(d, cases[i].expected);
    }
    for (right = 0; right < 2; ++right)
    {
        tkui_code_command command =
            right ? TKUI_CODE_DELETE_TO_LINE_END : TKUI_CODE_DELETE_TO_LINE_START;
        tkui_code_selection edge = { 0, 0 };
        uint64_t revision, selection_revision;
        CHECK(tkui_code_document_set_text(d, "abcd\r\nefgh") == TKUI_OK);
        CHECK(tkui_code_document_set_selections(d, selections, 3) == TKUI_OK);
        CHECK(tkui_code_document_command(d, command, 0) == TKUI_OK);
        equals(d, right ? "a\r\ne" : "d\r\nfgh");
        CHECK(tkui_code_document_selection_count(d) == 2);
        CHECK(tkui_code_document_command(d, TKUI_CODE_UNDO, 0) == TKUI_OK);
        equals(d, "abcd\r\nefgh");
        CHECK(tkui_code_document_selection_count(d) == 3);

        /* An empty delete does not change revisions and preserves the prepared redo. */
        CHECK(tkui_code_document_set_text(d, "x") == TKUI_OK);
        edge.anchor = edge.caret = right ? 1 : 0;
        CHECK(tkui_code_document_set_selections(d, &edge, 1) == TKUI_OK);
        CHECK(tkui_code_document_insert(d, "!", 0) == TKUI_OK);
        CHECK(tkui_code_document_command(d, TKUI_CODE_UNDO, 0) == TKUI_OK);
        revision = tkui_code_document_revision(d);
        selection_revision = tkui_code_document_selection_revision(d);
        CHECK(tkui_code_document_command(d, command, 0) == TKUI_OK);
        CHECK(tkui_code_document_revision(d) == revision);
        CHECK(tkui_code_document_selection_revision(d) == selection_revision);
        CHECK(tkui_code_document_command(d, TKUI_CODE_REDO, 0) == TKUI_OK);
        equals(d, right ? "x!" : "!x");
        CHECK(tkui_code_document_set_text(d, "") == TKUI_OK);
        CHECK(tkui_code_document_command(d, command, 0) == TKUI_OK);
        equals(d, "");
    }
}

/**
 * @brief Tests atomic failure of deletion of words, parts of strings and strings when redo is complete.
 * @param d Borrowed UI thread document, not NULL; text and history are replaced.
 * @return Nothing returns, checks for leaks and damaged condition.
 */
static void delete_failure(tkui_code_document *d)
{
    static const tkui_code_command commands[] = {
        TKUI_CODE_DELETE_WORD_LEFT,      TKUI_CODE_DELETE_WORD_RIGHT,
        TKUI_CODE_DELETE_LINES,          TKUI_CODE_DELETE_TO_LINE_START,
        TKUI_CODE_DELETE_TO_LINE_END,    TKUI_CODE_DELETE_WORD_PART_LEFT,
        TKUI_CODE_DELETE_WORD_PART_RIGHT
    };
    tkui_code_selection selections[] = { { 3, 3 }, { 14, 14 } };
    size_t i, limit;
    for (i = 0; i < sizeof(commands) / sizeof(commands[0]); ++i)
    {
        CHECK(tkui_code_document_set_text(d, "one two\r\nthree four") == TKUI_OK);
        CHECK(tkui_code_document_set_selections(d, selections, 2) == TKUI_OK);
        CHECK(tkui_code_document_insert(d, "!", 0) == TKUI_OK);
        CHECK(tkui_code_document_command(d, TKUI_CODE_UNDO, 0) == TKUI_OK);
        for (limit = 0; limit < 128; ++limit)
        {
            size_t live = tkui_test_live_allocations();
            uint64_t revision = tkui_code_document_revision(d);
            uint64_t selection_revision = tkui_code_document_selection_revision(d);
            tkui_status status;
            tkui_test_fail_allocations_after(limit);
            status = tkui_code_document_command(d, commands[i], 0);
            tkui_test_reset_allocations();
            if (status == TKUI_OK)
            {
                break;
            }
            CHECK(status == TKUI_ERROR_MEMORY);
            CHECK(tkui_test_live_allocations() == live);
            CHECK(tkui_code_document_revision(d) == revision);
            CHECK(tkui_code_document_selection_revision(d) == selection_revision);
            equals(d, "one two\r\nthree four");
            CHECK(tkui_code_document_selection_count(d) == 2);
            CHECK(tkui_code_document_selection(d, 0).caret == 3);
            CHECK(tkui_code_document_selection(d, 1).caret == 14);
            CHECK(tkui_code_document_command(d, TKUI_CODE_REDO, 0) == TKUI_OK);
            equals(d, "one! two\r\nthree! four");
            CHECK(tkui_code_document_command(d, TKUI_CODE_UNDO, 0) == TKUI_OK);
        }
        CHECK(limit < 128);
        CHECK(tkui_code_document_command(d, TKUI_CODE_UNDO, 0) == TKUI_OK);
        equals(d, "one two\r\nthree four");
        CHECK(tkui_code_document_selection_count(d) == 2);
    }
}

/**
 * @brief Checks for sequential and complete multi-selection of literal matches.
 * @param d Borrowed UI thread document, not NULL; content and history are replaced.
 * @return Returns nothing, checks bypass, direction, Unicode, and search box boundaries.
 */
static void occurrence_selections(tkui_code_document *d)
{
    tkui_code_selection seed = { 15, 18 };
    uint64_t revision, selection_revision;
    char source[12000];
    size_t i;
    CHECK(tkui_code_document_set_text(d, "foo foo foobar foo") == TKUI_OK);
    CHECK(tkui_code_document_command(d, TKUI_CODE_SELECT_NEXT_OCCURRENCE, 0) == TKUI_OK);
    CHECK(tkui_code_document_selection_count(d) == 1);
    CHECK(tkui_code_document_selection(d, 0).caret == 3);
    CHECK(tkui_code_document_set_selections(d, &seed, 1) == TKUI_OK);
    revision = tkui_code_document_revision(d);
    for (i = 2; i <= 4; ++i)
    {
        CHECK(tkui_code_document_command(d, TKUI_CODE_SELECT_NEXT_OCCURRENCE, 1) == TKUI_OK);
        CHECK(tkui_code_document_selection_count(d) == i);
    }
    CHECK(tkui_code_document_selection(d, 0).anchor == 0);
    CHECK(tkui_code_document_selection(d, 2).anchor == 8);
    selection_revision = tkui_code_document_selection_revision(d);
    CHECK(tkui_code_document_command(d, TKUI_CODE_SELECT_NEXT_OCCURRENCE, 0) == TKUI_OK);
    CHECK(tkui_code_document_selection_revision(d) == selection_revision);
    CHECK(tkui_code_document_revision(d) == revision);
    seed.anchor = 7;
    seed.caret = 4;
    CHECK(tkui_code_document_set_selections(d, &seed, 1) == TKUI_OK);
    CHECK(tkui_code_document_command(d, TKUI_CODE_SELECT_NEXT_OCCURRENCE, 0) == TKUI_OK);
    CHECK(tkui_code_document_selection(d, 1).anchor == 11);
    CHECK(tkui_code_document_selection(d, 1).caret == 8);
    CHECK(tkui_code_document_command(d, TKUI_CODE_SELECT_ALL_OCCURRENCES, 0) == TKUI_OK);
    CHECK(tkui_code_document_selection_count(d) == 4);
    CHECK(tkui_code_document_selection(d, 3).anchor == 18);
    CHECK(tkui_code_document_selection(d, 3).caret == 15);
    CHECK(tkui_code_document_insert(d, "X", 0) == TKUI_OK);
    equals(d, "X X Xbar X");
    CHECK(tkui_code_document_command(d, TKUI_CODE_UNDO, 0) == TKUI_OK);
    equals(d, "foo foo foobar foo");
    CHECK(tkui_code_document_selection_count(d) == 4);

    CHECK(tkui_code_document_set_text(d, "a e\xcc\x81 e") == TKUI_OK);
    seed.anchor = 6;
    seed.caret = 7;
    CHECK(tkui_code_document_set_selections(d, &seed, 1) == TKUI_OK);
    CHECK(tkui_code_document_command(d, TKUI_CODE_SELECT_ALL_OCCURRENCES, 0) == TKUI_OK);
    CHECK(tkui_code_document_selection_count(d) == 1);
    CHECK(tkui_code_document_selection(d, 0).anchor == 6);
    CHECK(tkui_code_document_set_text(d, "👩‍💻 👩") == TKUI_OK);
    seed.anchor = 12;
    seed.caret = 16;
    CHECK(tkui_code_document_set_selections(d, &seed, 1) == TKUI_OK);
    CHECK(tkui_code_document_command(d, TKUI_CODE_SELECT_ALL_OCCURRENCES, 0) == TKUI_OK);
    CHECK(tkui_code_document_selection_count(d) == 1);
    CHECK(tkui_code_document_selection(d, 0).anchor == 12);
    CHECK(tkui_code_document_set_text(d, ".* .*") == TKUI_OK);
    seed.anchor = 0;
    seed.caret = 2;
    CHECK(tkui_code_document_set_selections(d, &seed, 1) == TKUI_OK);
    CHECK(tkui_code_document_command(d, TKUI_CODE_SELECT_ALL_OCCURRENCES, 0) == TKUI_OK);
    CHECK(tkui_code_document_selection_count(d) == 2);
    CHECK(tkui_code_document_set_text(d, "one\r\ntwo one\r\ntwo") == TKUI_OK);
    seed.caret = 8;
    CHECK(tkui_code_document_set_selections(d, &seed, 1) == TKUI_OK);
    CHECK(tkui_code_document_command(d, TKUI_CODE_SELECT_ALL_OCCURRENCES, 0) == TKUI_OK);
    CHECK(tkui_code_document_selection_count(d) == 2);
    CHECK(tkui_code_document_selection(d, 1).anchor == 9);
    CHECK(tkui_code_document_selection(d, 1).caret == 17);
    CHECK(tkui_code_document_set_text(d, "aaaa") == TKUI_OK);
    seed.anchor = 1;
    seed.caret = 3;
    CHECK(tkui_code_document_set_selections(d, &seed, 1) == TKUI_OK);
    selection_revision = tkui_code_document_selection_revision(d);
    CHECK(tkui_code_document_command(d, TKUI_CODE_SELECT_NEXT_OCCURRENCE, 0) == TKUI_OK);
    CHECK(tkui_code_document_selection_revision(d) == selection_revision);
    CHECK(tkui_code_document_command(d, TKUI_CODE_SELECT_ALL_OCCURRENCES, 0) == TKUI_OK);
    CHECK(tkui_code_document_selection_count(d) == 2);
    CHECK(tkui_code_document_selection(d, 0).anchor == 0);
    CHECK(tkui_code_document_selection(d, 1).anchor == 2);

    memset(source, 'x', sizeof(source) - 1);
    source[sizeof(source) - 1] = 0;
    CHECK(tkui_code_document_set_text(d, source) == TKUI_OK);
    seed.anchor = seed.caret = 1;
    CHECK(tkui_code_document_set_selections(d, &seed, 1) == TKUI_OK);
    selection_revision = tkui_code_document_selection_revision(d);
    tkui_test_fail_allocations_after(1);
    CHECK(tkui_code_document_command(d, TKUI_CODE_SELECT_NEXT_OCCURRENCE, 0) == TKUI_ERROR_MEMORY);
    tkui_test_reset_allocations();
    CHECK(tkui_code_document_selection_revision(d) == selection_revision);
    CHECK(tkui_code_document_command(d, TKUI_CODE_SELECT_NEXT_OCCURRENCE, 0) == TKUI_OK);
    CHECK(tkui_code_document_selection(d, 0).anchor == 0);
    CHECK(tkui_code_document_selection(d, 0).caret == sizeof(source) - 1);
    memcpy(source + 4094, "needle", 6);
    memcpy(source + 9000, "needle", 6);
    CHECK(tkui_code_document_set_text(d, source) == TKUI_OK);
    seed.anchor = 4094;
    seed.caret = 4100;
    CHECK(tkui_code_document_set_selections(d, &seed, 1) == TKUI_OK);
    CHECK(tkui_code_document_command(d, TKUI_CODE_SELECT_NEXT_OCCURRENCE, 0) == TKUI_OK);
    CHECK(tkui_code_document_selection_count(d) == 2);
    CHECK(tkui_code_document_selection(d, 1).anchor == 9000);
    CHECK(tkui_code_document_command(d, TKUI_CODE_SELECT_ALL_OCCURRENCES, 0) == TKUI_OK);
    CHECK(tkui_code_document_selection_count(d) == 2);
    CHECK(tkui_code_document_set_text(d, "") == TKUI_OK);
    revision = tkui_code_document_revision(d);
    selection_revision = tkui_code_document_selection_revision(d);
    CHECK(tkui_code_document_command(d, TKUI_CODE_SELECT_NEXT_OCCURRENCE, 0) == TKUI_OK);
    CHECK(tkui_code_document_command(d, TKUI_CODE_SELECT_ALL_OCCURRENCES, 0) == TKUI_OK);
    CHECK(tkui_code_document_revision(d) == revision);
    CHECK(tkui_code_document_selection_revision(d) == selection_revision);
}

/**
 * @brief Checks end-of-file revisions, selections, history, and memory failures.
 * @param d Borrowed UI thread document, not NULL; content and history are replaced.
 * @return It does not return anything, it records the violations of the contract of both teams.
 */
static void final_newlines(tkui_code_document *d)
{
    const tkui_code_command insert = TKUI_CODE_INSERT_FINAL_NEWLINE;
    const tkui_code_command trim = TKUI_CODE_TRIM_FINAL_NEWLINES;
    const tkui_code_selection selections[] = { { 1, 0 }, { 7, 7 } };
    const tkui_code_selection trailing[] = { { 1, 0 }, { 12, 9 } };
    size_t i;
    uint64_t revision, selection_revision;
    CHECK(tkui_code_document_set_text(d, "a\nb\r\nxx") == TKUI_OK);
    CHECK(tkui_code_document_set_selections(d, selections, 2) == TKUI_OK);
    selection_revision = tkui_code_document_selection_revision(d);
    CHECK(tkui_code_document_command(d, insert, 0) == TKUI_OK);
    equals(d, "a\nb\r\nxx\r\n");
    CHECK(tkui_code_document_selection_revision(d) == selection_revision);
    CHECK(tkui_code_document_command(d, TKUI_CODE_UNDO, 0) == TKUI_OK);
    equals(d, "a\nb\r\nxx");
    revision = tkui_code_document_revision(d);
    tkui_test_fail_allocations_after(0);
    CHECK(tkui_code_document_command(d, trim, 0) == TKUI_OK);
    tkui_test_reset_allocations();
    CHECK(tkui_code_document_revision(d) == revision);
    CHECK(tkui_code_document_command(d, TKUI_CODE_REDO, 0) == TKUI_OK);
    equals(d, "a\nb\r\nxx\r\n");

    CHECK(tkui_code_document_set_text(d, "a\nb\r\nxx\r\n\n\r\n") == TKUI_OK);
    CHECK(tkui_code_document_set_selections(d, trailing, 2) == TKUI_OK);
    CHECK(tkui_code_document_command(d, trim, 0) == TKUI_OK);
    equals(d, "a\nb\r\nxx\r\n");
    CHECK(tkui_code_document_selection_count(d) == 2);
    CHECK(tkui_code_document_selection(d, 0).caret == 0);
    CHECK(tkui_code_document_selection(d, 1).anchor == 9);
    CHECK(tkui_code_document_selection(d, 1).caret == 9);
    CHECK(tkui_code_document_command(d, TKUI_CODE_UNDO, 0) == TKUI_OK);
    equals(d, "a\nb\r\nxx\r\n\n\r\n");
    CHECK(tkui_code_document_selection(d, 1).anchor == 12);
    CHECK(tkui_code_document_selection(d, 1).caret == 9);
    CHECK(tkui_code_document_command(d, TKUI_CODE_REDO, 0) == TKUI_OK);
    revision = tkui_code_document_revision(d);
    CHECK(tkui_code_document_command(d, trim, 0) == TKUI_OK);
    CHECK(tkui_code_document_command(d, insert, 0) == TKUI_OK);
    CHECK(tkui_code_document_revision(d) == revision);

    CHECK(tkui_code_document_set_text(d, "\r\n\n") == TKUI_OK);
    CHECK(tkui_code_document_command(d, trim, 0) == TKUI_OK);
    CHECK(tkui_code_document_command(d, insert, 0) == TKUI_OK);
    equals(d, "");
    CHECK(tkui_code_document_set_text(d, "😀 \t\r") == TKUI_OK);
    CHECK(tkui_code_document_command(d, insert, 0) == TKUI_OK);
    equals(d, "😀 \t\r\r\n");
    CHECK(tkui_code_document_set_text(d, "a\n \n\n") == TKUI_OK);
    CHECK(tkui_code_document_command(d, trim, 0) == TKUI_OK);
    equals(d, "a\n \n");

    for (i = 0; i < 2; ++i)
    {
        size_t limit;
        const char *before = i ? "x\r\n\n" : "x";
        const char *after = i ? "x\r\n" : "x\n";
        CHECK(tkui_code_document_set_text(d, before) == TKUI_OK);
        for (limit = 0; limit < 128; ++limit)
        {
            size_t live = tkui_test_live_allocations();
            tkui_status status;
            revision = tkui_code_document_revision(d);
            selection_revision = tkui_code_document_selection_revision(d);
            tkui_test_fail_allocations_after(limit);
            status = tkui_code_document_command(d, i ? trim : insert, 0);
            tkui_test_reset_allocations();
            if (status == TKUI_OK)
            {
                break;
            }
            CHECK(status == TKUI_ERROR_MEMORY);
            CHECK(tkui_test_live_allocations() == live);
            CHECK(tkui_code_document_revision(d) == revision);
            CHECK(tkui_code_document_selection_revision(d) == selection_revision);
            equals(d, before);
        }
        CHECK(limit < 128);
        equals(d, after);
        CHECK(tkui_code_document_command(d, TKUI_CODE_UNDO, 0) == TKUI_OK);
        equals(d, before);
    }
}

/**
 * @brief Checks the transfer of the active match and single search in both directions.
 * @param d Borrowed UI thread document, not NULL; content and history are replaced.
 * @return Returns nothing, matches ranges, direction, and revisions.
 */
static void move_occurrence(tkui_code_document *d)
{
    const tkui_code_command move = TKUI_CODE_MOVE_SELECTION_TO_NEXT_OCCURRENCE;
    tkui_code_selection seed = { 7, 4 };
    uint64_t revision;
    uint64_t selection_revision;
    CHECK(tkui_code_document_set_text(d, "one one one one") == TKUI_OK);
    CHECK(tkui_code_document_set_selections(d, &seed, 1) == TKUI_OK);
    revision = tkui_code_document_revision(d);
    CHECK(tkui_code_document_command(d, TKUI_CODE_SELECT_NEXT_OCCURRENCE, 0) == TKUI_OK);
    CHECK(tkui_code_document_command(d, move, 0) == TKUI_OK);
    CHECK(tkui_code_document_selection(d, 1).caret == 12);
    CHECK(tkui_code_document_command(d, move, 0) == TKUI_OK);
    CHECK(tkui_code_document_selection_count(d) == 2);
    CHECK(tkui_code_document_selection(d, 0).anchor == 3);
    CHECK(tkui_code_document_selection(d, 0).caret == 0);
    CHECK(tkui_code_document_selection(d, 1).caret == 4);
    CHECK(tkui_code_document_command(d, TKUI_CODE_SELECT_NEXT_OCCURRENCE, 0) == TKUI_OK);
    CHECK(tkui_code_document_selection(d, 2).caret == 8);
    CHECK(tkui_code_document_command(d, move, 0) == TKUI_OK);
    CHECK(tkui_code_document_selection(d, 2).caret == 12);
    CHECK(tkui_code_document_command(d, TKUI_CODE_SELECT_NEXT_OCCURRENCE, 0) == TKUI_OK);
    CHECK(tkui_code_document_selection_count(d) == 4);
    selection_revision = tkui_code_document_selection_revision(d);
    CHECK(tkui_code_document_command(d, move, 0) == TKUI_OK);
    CHECK(tkui_code_document_selection_revision(d) == selection_revision);
    CHECK(tkui_code_document_revision(d) == revision);
    equals(d, "one one one one");

    /* A reverse bypass through the beginning preserves the direction and active overlap. */
    seed.anchor = 7;
    seed.caret = 4;
    CHECK(tkui_code_document_set_selections(d, &seed, 1) == TKUI_OK);
    CHECK(tkui_code_document_command(d, TKUI_CODE_SELECT_PREVIOUS_OCCURRENCE, 0) == TKUI_OK);
    CHECK(tkui_code_document_selection(d, 0).caret == 0);
    CHECK(tkui_code_document_command(d, TKUI_CODE_MOVE_SELECTION_TO_PREVIOUS_OCCURRENCE, 0) ==
          TKUI_OK);
    CHECK(tkui_code_document_selection_count(d) == 2);
    CHECK(tkui_code_document_selection(d, 1).anchor == 15);
    CHECK(tkui_code_document_selection(d, 1).caret == 12);
    CHECK(tkui_code_document_command(d, TKUI_CODE_SELECT_PREVIOUS_OCCURRENCE, 0) == TKUI_OK);
    CHECK(tkui_code_document_selection(d, 1).caret == 8);
    CHECK(tkui_code_document_command(d, TKUI_CODE_SELECT_PREVIOUS_OCCURRENCE, 0) == TKUI_OK);
    CHECK(tkui_code_document_selection_count(d) == 4);
    CHECK(tkui_code_document_command(d, TKUI_CODE_CURSOR_UNDO, 0) == TKUI_OK);
    CHECK(tkui_code_document_selection_count(d) == 3);
    CHECK(tkui_code_document_revision(d) == revision);

    /* Single search preserves the direction of the main selection and collapses the set. */
    {
        const tkui_code_selection selections[] = { { 3, 0 }, { 8, 11 } };
        CHECK(tkui_code_document_set_selections(d, selections, 2) == TKUI_OK);
        CHECK(tkui_code_document_command(d, TKUI_CODE_FIND_PREVIOUS_SELECTED, 0) == TKUI_OK);
        CHECK(tkui_code_document_selection_count(d) == 1);
        CHECK(tkui_code_document_selection(d, 0).anchor == 15);
        CHECK(tkui_code_document_selection(d, 0).caret == 12);
        CHECK(tkui_code_document_command(d, TKUI_CODE_FIND_NEXT_SELECTED, 0) == TKUI_OK);
        CHECK(tkui_code_document_selection(d, 0).anchor == 3);
        CHECK(tkui_code_document_selection(d, 0).caret == 0);
        CHECK(tkui_code_document_revision(d) == revision);
    }
}

/**
 * @brief Checks for failures to prepare match allocations when a redo is saved.
 * @param d Borrowed UI thread document, not NULL; text and history are replaced.
 * @return It returns nothing, checks for atomicity, audits and no leaks.
 */
static void occurrence_failure(tkui_code_document *d)
{
    size_t mode, limit;
    static const tkui_code_command commands[] = {
        TKUI_CODE_SELECT_NEXT_OCCURRENCE,     TKUI_CODE_SELECT_ALL_OCCURRENCES,
        TKUI_CODE_SELECT_NEXT_OCCURRENCE,     TKUI_CODE_MOVE_SELECTION_TO_NEXT_OCCURRENCE,
        TKUI_CODE_SELECT_PREVIOUS_OCCURRENCE, TKUI_CODE_MOVE_SELECTION_TO_PREVIOUS_OCCURRENCE,
        TKUI_CODE_FIND_NEXT_SELECTED,         TKUI_CODE_FIND_PREVIOUS_SELECTED
    };
    for (mode = 0; mode < sizeof(commands) / sizeof(commands[0]); ++mode)
    {
        tkui_code_selection seed = { 3, 0 };
        CHECK(tkui_code_document_set_text(d, "one one one") == TKUI_OK);
        if (mode == 2)
        {
            seed.anchor = seed.caret = 1;
        }
        CHECK(tkui_code_document_set_selections(d, &seed, 1) == TKUI_OK);
        CHECK(tkui_code_document_insert(d, "z", 0) == TKUI_OK);
        CHECK(tkui_code_document_command(d, TKUI_CODE_UNDO, 0) == TKUI_OK);
        for (limit = 0; limit < 128; ++limit)
        {
            uint64_t revision = tkui_code_document_revision(d);
            uint64_t selection_revision = tkui_code_document_selection_revision(d);
            size_t live = tkui_test_live_allocations();
            tkui_status status;
            tkui_test_fail_allocations_after(limit);
            status = tkui_code_document_command(d, commands[mode], 0);
            tkui_test_reset_allocations();
            if (status == TKUI_OK)
            {
                break;
            }
            CHECK(status == TKUI_ERROR_MEMORY);
            equals(d, "one one one");
            CHECK(tkui_test_live_allocations() == live);
            CHECK(tkui_code_document_revision(d) == revision);
            CHECK(tkui_code_document_selection_revision(d) == selection_revision);
            CHECK(tkui_code_document_selection(d, 0).anchor == seed.anchor);
            CHECK(tkui_code_document_selection(d, 0).caret == seed.caret);
        }
        CHECK(limit < 128);
        CHECK(tkui_code_document_command(d, TKUI_CODE_REDO, 0) == TKUI_OK);
        equals(d, mode == 2 ? "ozne one one" : "z one one");
    }
}

/**
 * @brief Checks for full lines, repeat selections, and insertion without deleting the source text.
 * @param d Borrowed UI thread document, not NULL; text and history are replaced.
 * @return Nothing returns, records border violations, carts and cancellations.
 */
static void line_commands(tkui_code_document *d)
{
    tkui_code_selection selections[] = { { 1, 1 }, { 2, 2 }, { 6, 6 } };
    uint64_t revision;
    CHECK(tkui_code_document_set_text(d, "  x\r\n\ty") == TKUI_OK);
    CHECK(tkui_code_document_set_selections(d, selections, 3) == TKUI_OK);
    CHECK(tkui_code_document_command(d, TKUI_CODE_INSERT_LINE_BELOW, 0) == TKUI_OK);
    equals(d, "  x\r\n  \r\n\ty\r\n\t");
    CHECK(tkui_code_document_selection_count(d) == 2);
    CHECK(tkui_code_document_selection(d, 0).caret == 7);
    CHECK(tkui_code_document_selection(d, 1).caret == 14);
    CHECK(tkui_code_document_command(d, TKUI_CODE_UNDO, 0) == TKUI_OK);
    equals(d, "  x\r\n\ty");
    CHECK(tkui_code_document_selection_count(d) == 3);
    CHECK(tkui_code_document_command(d, TKUI_CODE_INSERT_LINE_ABOVE, 0) == TKUI_OK);
    equals(d, "  \r\n  x\r\n\t\r\n\ty");
    CHECK(tkui_code_document_selection(d, 0).caret == 2);
    CHECK(tkui_code_document_selection(d, 1).caret == 10);
    CHECK(tkui_code_document_command(d, TKUI_CODE_UNDO, 0) == TKUI_OK);
    CHECK(tkui_code_document_set_text(d, "a\r\nb\r\nlast") == TKUI_OK);
    selections[0].anchor = selections[0].caret = 1;
    CHECK(tkui_code_document_set_selections(d, selections, 1) == TKUI_OK);
    revision = tkui_code_document_revision(d);
    CHECK(tkui_code_document_command(d, TKUI_CODE_SELECT_LINES, 0) == TKUI_OK);
    CHECK(tkui_code_document_selection(d, 0).anchor == 0);
    CHECK(tkui_code_document_selection(d, 0).caret == 3);
    CHECK(tkui_code_document_command(d, TKUI_CODE_SELECT_LINES, 0) == TKUI_OK);
    CHECK(tkui_code_document_selection(d, 0).caret == 6);
    CHECK(tkui_code_document_command(d, TKUI_CODE_SELECT_LINES, 0) == TKUI_OK);
    CHECK(tkui_code_document_selection(d, 0).caret == 10);
    CHECK(tkui_code_document_revision(d) == revision);
    CHECK(tkui_code_document_command(d, TKUI_CODE_INSERT_LINE_BELOW, 0) == TKUI_OK);
    equals(d, "a\r\nb\r\nlast\r\n");
    CHECK(tkui_code_document_command(d, TKUI_CODE_UNDO, 0) == TKUI_OK);
    CHECK(tkui_code_document_selection(d, 0).caret == 10);
    selections[0].anchor = 3;
    selections[0].caret = 1;
    CHECK(tkui_code_document_set_selections(d, selections, 1) == TKUI_OK);
    CHECK(tkui_code_document_command(d, TKUI_CODE_SELECT_LINES, 0) == TKUI_OK);
    CHECK(tkui_code_document_selection(d, 0).caret == 3);
    CHECK(tkui_code_document_set_text(d, "") == TKUI_OK);
    CHECK(tkui_code_document_command(d, TKUI_CODE_SELECT_LINES, 0) == TKUI_OK);
    CHECK(tkui_code_document_command(d, TKUI_CODE_INSERT_LINE_ABOVE, 0) == TKUI_OK);
    equals(d, "\n");
    CHECK(tkui_code_document_selection(d, 0).caret == 0);
    CHECK(tkui_code_document_command(d, TKUI_CODE_INSERT_LINE_BELOW, 0) == TKUI_OK);
    equals(d, "\n\n");
    CHECK(tkui_code_document_selection(d, 0).caret == 1);
    CHECK(tkui_code_document_configure(d, 4, 1, 0, 1) == TKUI_OK);
    CHECK(tkui_code_document_set_text(d, "  Ёж\n") == TKUI_OK);
    CHECK(tkui_code_document_command(d, TKUI_CODE_INSERT_LINE_ABOVE, 0) == TKUI_OK);
    equals(d, "\n  Ёж\n");
    CHECK(tkui_code_document_configure(d, 4, 1, 1, 1) == TKUI_OK);
}

/**
 * @brief Tests the atomicity of new line commands on each memory allocation failure.
 * @param d Borrowed UI thread document, not NULL; text and history are replaced.
 * @return Returns nothing; checks for redo, revision, and resource saving on failure.
 */
static void line_command_failure(tkui_code_document *d)
{
    int command;
    for (command = TKUI_CODE_SELECT_LINES; command <= TKUI_CODE_INSERT_LINE_ABOVE; ++command)
    {
        size_t limit;
        tkui_code_selection selections[] = { { 1, 1 }, { 5, 5 } };
        CHECK(tkui_code_document_set_text(d, "  a\n\tb") == TKUI_OK);
        CHECK(tkui_code_document_set_selections(d, selections, 2) == TKUI_OK);
        CHECK(tkui_code_document_insert(d, "z", 0) == TKUI_OK);
        CHECK(tkui_code_document_command(d, TKUI_CODE_UNDO, 0) == TKUI_OK);
        for (limit = 0; limit < 128; ++limit)
        {
            uint64_t revision = tkui_code_document_revision(d);
            uint64_t selection_revision = tkui_code_document_selection_revision(d);
            size_t live = tkui_test_live_allocations();
            tkui_status status;
            tkui_test_fail_allocations_after(limit);
            status = tkui_code_document_command(d, (tkui_code_command)command, 0);
            tkui_test_reset_allocations();
            if (status == TKUI_OK)
            {
                break;
            }
            CHECK(status == TKUI_ERROR_MEMORY);
            equals(d, "  a\n\tb");
            CHECK(tkui_test_live_allocations() == live);
            CHECK(tkui_code_document_revision(d) == revision);
            CHECK(tkui_code_document_selection_revision(d) == selection_revision);
            CHECK(tkui_code_document_selection_count(d) == 2);
            CHECK(tkui_code_document_selection(d, 0).caret == 1);
            CHECK(tkui_code_document_selection(d, 1).caret == 5);
        }
        CHECK(limit < 128);
        if (command != TKUI_CODE_SELECT_LINES)
        {
            CHECK(tkui_code_document_command(d, TKUI_CODE_UNDO, 0) == TKUI_OK);
            equals(d, "  a\n\tb");
            CHECK(tkui_code_document_selection_count(d) == 2);
            CHECK(tkui_code_document_selection(d, 0).caret == 1);
            CHECK(tkui_code_document_selection(d, 1).caret == 5);
            CHECK(tkui_code_document_command(d, TKUI_CODE_REDO, 0) == TKUI_OK);
            equals(d,
                   command == TKUI_CODE_INSERT_LINE_BELOW ? "  a\n  \n\tb\n\t"
                                                          : "  \n  a\n\t\n\tb");
        }
        else
        {
            CHECK(tkui_code_document_command(d, TKUI_CODE_REDO, 0) == TKUI_OK);
            equals(d, " z a\n\tzb");
        }
    }
}

/**
 * @brief Checks for LF/CRLF junctions, blank strings, Unicode, and directional selection transfer.
 * @param d Borrowed UI thread document, not NULL; text and history are replaced.
 * @return Returns nothing; records text, coordinate, and history violations.
 */
static void join_line_commands(tkui_code_document *d)
{
    static const struct
    {
        const char *source;
        const char *expected;
    } cases[] = { { "", "" },
                  { "last", "last" },
                  { "a\nb", "a b" },
                  { "a  \r\n\t b\n\tc", "a b c" },
                  { "  a\n\n \t\n b  ", "  a b  " },
                  { "\n\t\na\n", "a\n" },
                  { " \r\n\t\r\n", "\r\n" },
                  { "Ёж\n\té\n中😀", "Ёж é 中😀" },
                  { "a \n b", "a   b" } };

    size_t i;
    tkui_code_selection selections[4];
    uint64_t revision;
    for (i = 0; i < sizeof(cases) / sizeof(cases[0]); ++i)
    {
        CHECK(tkui_code_document_set_text(d, cases[i].source) == TKUI_OK);
        selections[0].anchor = strlen(cases[i].source);
        selections[0].caret = 0;
        CHECK(tkui_code_document_set_selections(d, selections, 1) == TKUI_OK);
        CHECK(tkui_code_document_command(d, TKUI_CODE_JOIN_LINES, 0) == TKUI_OK);
        equals(d, cases[i].expected);
        CHECK(tkui_code_document_selection(d, 0).caret == 0);
        CHECK(tkui_code_document_selection(d, 0).anchor == strlen(cases[i].expected));
        CHECK(tkui_code_document_command(d, TKUI_CODE_UNDO, 0) == TKUI_OK);
        equals(d, cases[i].source);
        CHECK(tkui_code_document_selection(d, 0).anchor == strlen(cases[i].source));
        CHECK(tkui_code_document_command(d, TKUI_CODE_REDO, 0) == TKUI_OK);
        equals(d, cases[i].expected);
    }
    CHECK(tkui_code_document_set_text(d, "ab\ncd\nef\ngh\nlast") == TKUI_OK);
    selections[0].anchor = selections[0].caret = 1;
    selections[1].anchor = selections[1].caret = 2;
    selections[2].anchor = selections[2].caret = 7;
    selections[3].anchor = selections[3].caret = 13;
    CHECK(tkui_code_document_set_selections(d, selections, 4) == TKUI_OK);
    CHECK(tkui_code_document_command(d, TKUI_CODE_JOIN_LINES, 0) == TKUI_OK);
    equals(d, "ab cd\nef gh\nlast");
    CHECK(tkui_code_document_selection_count(d) == 4);
    CHECK(tkui_code_document_command(d, TKUI_CODE_UNDO, 0) == TKUI_OK);
    equals(d, "ab\ncd\nef\ngh\nlast");
    CHECK(tkui_code_document_selection_count(d) == 4);
    CHECK(tkui_code_document_set_text(d, "a\nb\nc\nd") == TKUI_OK);
    selections[0].anchor = 0;
    selections[0].caret = 4;
    CHECK(tkui_code_document_set_selections(d, selections, 1) == TKUI_OK);
    CHECK(tkui_code_document_command(d, TKUI_CODE_JOIN_LINES, 1) == TKUI_OK);
    equals(d, "a b\nc\nd");
    CHECK(tkui_code_document_selection(d, 0).anchor == 0);
    CHECK(tkui_code_document_selection(d, 0).caret == 4);
    /* Neighboring carts request a common string, each of its junctions is deleted once. */
    CHECK(tkui_code_document_set_text(d, "a\nb\nc") == TKUI_OK);
    selections[0].anchor = selections[0].caret = 1;
    selections[1].anchor = selections[1].caret = 3;
    CHECK(tkui_code_document_set_selections(d, selections, 2) == TKUI_OK);
    CHECK(tkui_code_document_command(d, TKUI_CODE_JOIN_LINES, 0) == TKUI_OK);
    equals(d, "a b c");
    CHECK(tkui_code_document_selection_count(d) == 2);
    /* An empty command on the last line does not destroy an existing redo. */
    CHECK(tkui_code_document_set_text(d, "last") == TKUI_OK);
    CHECK(tkui_code_document_insert(d, "x", 0) == TKUI_OK);
    CHECK(tkui_code_document_command(d, TKUI_CODE_UNDO, 0) == TKUI_OK);
    revision = tkui_code_document_revision(d);
    CHECK(tkui_code_document_command(d, TKUI_CODE_JOIN_LINES, 0) == TKUI_OK);
    CHECK(tkui_code_document_revision(d) == revision);
    CHECK(tkui_code_document_command(d, TKUI_CODE_REDO, 0) == TKUI_OK);
    equals(d, "xlast");
}

/**
 * @brief Recalls memory failures when joining multiple junctions and checks atomicity.
 * @param d Borrowed UI thread document, not NULL; text and history are replaced.
 * @return Returns nothing; checks for leaks and saves redo on failure.
 */
static void join_line_failure(tkui_code_document *d)
{
    size_t limit;
    tkui_code_selection selection = { 10, 0 };
    CHECK(tkui_code_document_set_text(d, "a \r\n b\n  c") == TKUI_OK);
    CHECK(tkui_code_document_set_selections(d, &selection, 1) == TKUI_OK);
    CHECK(tkui_code_document_insert(d, "z", 0) == TKUI_OK);
    CHECK(tkui_code_document_command(d, TKUI_CODE_UNDO, 0) == TKUI_OK);
    for (limit = 0; limit < 256; ++limit)
    {
        uint64_t revision = tkui_code_document_revision(d);
        uint64_t selection_revision = tkui_code_document_selection_revision(d);
        size_t live = tkui_test_live_allocations();
        tkui_status status;
        tkui_test_fail_allocations_after(limit);
        status = tkui_code_document_command(d, TKUI_CODE_JOIN_LINES, 0);
        tkui_test_reset_allocations();
        if (status == TKUI_OK)
        {
            break;
        }
        CHECK(status == TKUI_ERROR_MEMORY);
        equals(d, "a \r\n b\n  c");
        CHECK(tkui_test_live_allocations() == live);
        CHECK(tkui_code_document_revision(d) == revision);
        CHECK(tkui_code_document_selection_revision(d) == selection_revision);
        CHECK(tkui_code_document_selection_count(d) == 1);
        CHECK(tkui_code_document_selection(d, 0).anchor == 10);
        CHECK(tkui_code_document_selection(d, 0).caret == 0);
    }
    CHECK(limit < 256);
    equals(d, "a b c");
    CHECK(tkui_code_document_command(d, TKUI_CODE_UNDO, 0) == TKUI_OK);
    equals(d, "a \r\n b\n  c");
    CHECK(tkui_code_document_selection(d, 0).anchor == 10);
}

/**
 * @brief Checks for end-of-line carts, excluded border, and general undo.
 * @param d Borrowed UI thread document, not NULL; text and history are replaced.
 * @return Does not return anything; records violations of allocations, history, and atomicity.
 */
static void line_end_cursors(tkui_code_document *d)
{
    tkui_code_selection selections[] = { { 1, 0 }, { 2, 2 }, { 10, 6 } };
    size_t i;
    uint64_t revision, selection_revision;
    size_t live;
    CHECK(tkui_code_document_set_text(d, "ab\r\n\r\nЁж\n中😀") == TKUI_OK);
    /* The two carriages of the first row give one end; the reverse selection captures the third. */
    CHECK(tkui_code_document_set_selections(d, selections, 3) == TKUI_OK);
    revision = tkui_code_document_revision(d);
    selection_revision = tkui_code_document_selection_revision(d);
    live = tkui_test_live_allocations();
    tkui_test_fail_allocations_after(0);
    CHECK(tkui_code_document_command(d, TKUI_CODE_CURSORS_AT_LINE_ENDS, 0) == TKUI_ERROR_MEMORY);
    tkui_test_reset_allocations();
    CHECK(tkui_test_live_allocations() == live);
    CHECK(tkui_code_document_selection_revision(d) == selection_revision);
    CHECK(tkui_code_document_selection(d, 0).anchor == 1);
    CHECK(tkui_code_document_command(d, TKUI_CODE_CURSORS_AT_LINE_ENDS, 0) == TKUI_OK);
    CHECK(tkui_code_document_revision(d) == revision);
    CHECK(tkui_code_document_selection_count(d) == 2);
    CHECK(tkui_code_document_selection(d, 0).caret == 2);
    CHECK(tkui_code_document_selection(d, 1).caret == 10);
    CHECK(tkui_code_document_set_text(d, "a\r\n\r\nЁж\n中😀") == TKUI_OK);
    selections[0].anchor = 10;
    selections[0].caret = 0;
    CHECK(tkui_code_document_set_selections(d, selections, 1) == TKUI_OK);
    CHECK(tkui_code_document_command(d, TKUI_CODE_CURSORS_AT_LINE_ENDS, 1) == TKUI_OK);
    CHECK(tkui_code_document_selection_count(d) == 3);
    for (i = 0; i < 3; ++i)
    {
        size_t end = tkui_code_document_line_end(d, i);
        CHECK(tkui_code_document_selection(d, i).anchor == end);
        CHECK(tkui_code_document_selection(d, i).caret == end);
    }
    CHECK(tkui_code_document_insert(d, ";", 0) == TKUI_OK);
    equals(d, "a;\r\n;\r\nЁж;\n中😀");
    CHECK(tkui_code_document_command(d, TKUI_CODE_UNDO, 0) == TKUI_OK);
    equals(d, "a\r\n\r\nЁж\n中😀");
    CHECK(tkui_code_document_selection_count(d) == 3);
    CHECK(tkui_code_document_command(d, TKUI_CODE_CURSORS_AT_LINE_ENDS, 0) == TKUI_OK);
    CHECK(tkui_code_document_command(d, TKUI_CODE_REDO, 0) == TKUI_OK);
    equals(d, "a;\r\n;\r\nЁж;\n中😀");
    CHECK(tkui_code_document_set_text(d, "") == TKUI_OK);
    CHECK(tkui_code_document_command(d, TKUI_CODE_CURSORS_AT_LINE_ENDS, 0) == TKUI_OK);
    CHECK(tkui_code_document_selection_count(d) == 1);
    CHECK(tkui_code_document_selection(d, 0).caret == 0);
}

/**
 * @brief Checks the movement of blocks, byte columns, and direction of margins.
 * @param d Borrowed UI thread document, not NULL; text and history are replaced.
 * @return Returns nothing; records line, graph, selection and undo/redo violations.
 */
static void reorder_line_commands(tkui_code_document *d)
{
    static const struct
    {
        const char *source;
        tkui_code_command command;
        tkui_code_selection selection;
        const char *expected;
        tkui_code_selection result;
    } cases[] = {
        { "a\nb\nc", TKUI_CODE_MOVE_LINES_UP, { 2, 3 }, "b\na\nc", { 0, 1 } },
        { "a\nb\nc", TKUI_CODE_MOVE_LINES_DOWN, { 2, 3 }, "a\nc\nb", { 4, 5 } },
        { "a\nb\nc", TKUI_CODE_MOVE_LINES_DOWN, { 4, 2 }, "a\nc\nb", { 5, 4 } },
        { "a\nb\nc", TKUI_CODE_COPY_LINES_UP, { 2, 3 }, "a\nb\nb\nc", { 2, 3 } },
        { "a\nb\nc", TKUI_CODE_COPY_LINES_DOWN, { 2, 3 }, "a\nb\nb\nc", { 4, 5 } },
        { "a\r\nb\nc", TKUI_CODE_MOVE_LINES_UP, { 3, 4 }, "b\na\r\nc", { 0, 1 } },
        { "a\r\nb\nc", TKUI_CODE_MOVE_LINES_DOWN, { 3, 4 }, "a\r\nc\nb", { 5, 6 } },
        { "a\r\nb\nc", TKUI_CODE_MOVE_LINES_UP, { 5, 6 }, "a\r\nc\nb", { 3, 4 } },
        { "a\r\nb\nc", TKUI_CODE_MOVE_LINES_UP, { 3, 6 }, "b\nc\r\na", { 0, 3 } },
        { "a\r\nb", TKUI_CODE_COPY_LINES_UP, { 0, 4 }, "a\r\nb\r\na\r\nb", { 0, 4 } },
        { "a\r\nb", TKUI_CODE_COPY_LINES_DOWN, { 4, 0 }, "a\r\nb\r\na\r\nb", { 10, 6 } },
        { "a\r\n", TKUI_CODE_MOVE_LINES_UP, { 3, 3 }, "\r\na", { 0, 0 } },
        { "a\r\n", TKUI_CODE_MOVE_LINES_DOWN, { 0, 0 }, "\r\na", { 2, 2 } },
        { "a\r\n", TKUI_CODE_COPY_LINES_UP, { 3, 3 }, "a\r\n\r\n", { 3, 3 } },
        { "a\r\n", TKUI_CODE_COPY_LINES_DOWN, { 3, 3 }, "a\r\n\r\n", { 5, 5 } },
        { "", TKUI_CODE_COPY_LINES_UP, { 0, 0 }, "\n", { 0, 0 } },
        { "", TKUI_CODE_COPY_LINES_DOWN, { 0, 0 }, "\n", { 1, 1 } },
        { "Ж\r\né\n中😀", TKUI_CODE_MOVE_LINES_DOWN, { 2, 0 }, "é\nЖ\r\n中😀", { 6, 4 } }
    };

    size_t i;
    tkui_code_selection selections[] = { { 3, 3 }, { 5, 5 } };
    for (i = 0; i < sizeof(cases) / sizeof(cases[0]); ++i)
    {
        CHECK(tkui_code_document_set_text(d, cases[i].source) == TKUI_OK);
        CHECK(tkui_code_document_set_selections(d, &cases[i].selection, 1) == TKUI_OK);
        CHECK(tkui_code_document_command(d, cases[i].command, 1) == TKUI_OK);
        equals(d, cases[i].expected);
        graphemes(d, cases[i].expected);
        CHECK(tkui_code_document_selection(d, 0).anchor == cases[i].result.anchor);
        CHECK(tkui_code_document_selection(d, 0).caret == cases[i].result.caret);
        CHECK(tkui_code_document_command(d, TKUI_CODE_UNDO, 0) == TKUI_OK);
        equals(d, cases[i].source);
        CHECK(tkui_code_document_selection(d, 0).anchor == cases[i].selection.anchor);
        CHECK(tkui_code_document_selection(d, 0).caret == cases[i].selection.caret);
        CHECK(tkui_code_document_command(d, TKUI_CODE_REDO, 0) == TKUI_OK);
        equals(d, cases[i].expected);
    }
    CHECK(tkui_code_document_set_text(d, "0\n1\n2\n3\n4\n5") == TKUI_OK);
    CHECK(tkui_code_document_set_selections(d, selections, 2) == TKUI_OK);
    CHECK(tkui_code_document_command(d, TKUI_CODE_MOVE_LINES_DOWN, 0) == TKUI_OK);
    equals(d, "0\n3\n1\n2\n4\n5");
    CHECK(tkui_code_document_selection_count(d) == 2);
    CHECK(tkui_code_document_selection(d, 0).caret == 5);
    CHECK(tkui_code_document_selection(d, 1).caret == 7);
    CHECK(tkui_code_document_command(d, TKUI_CODE_UNDO, 0) == TKUI_OK);
    selections[1].anchor = selections[1].caret = 9;
    CHECK(tkui_code_document_set_selections(d, selections, 2) == TKUI_OK);
    CHECK(tkui_code_document_command(d, TKUI_CODE_COPY_LINES_DOWN, 0) == TKUI_OK);
    equals(d, "0\n1\n1\n2\n3\n4\n4\n5");
    CHECK(tkui_code_document_selection(d, 0).caret == 5);
    CHECK(tkui_code_document_selection(d, 1).caret == 13);
    /* Moving beyond the edge does not create history or destroy an existing redo. */
    CHECK(tkui_code_document_set_text(d, "a\nb") == TKUI_OK);
    CHECK(tkui_code_document_insert(d, "x", 0) == TKUI_OK);
    CHECK(tkui_code_document_command(d, TKUI_CODE_UNDO, 0) == TKUI_OK);
    {
        uint64_t revision = tkui_code_document_revision(d);
        uint64_t selection_revision = tkui_code_document_selection_revision(d);
        CHECK(tkui_code_document_command(d, TKUI_CODE_MOVE_LINES_UP, 0) == TKUI_OK);
        CHECK(tkui_code_document_revision(d) == revision);
        CHECK(tkui_code_document_selection_revision(d) == selection_revision);
    }
    CHECK(tkui_code_document_command(d, TKUI_CODE_REDO, 0) == TKUI_OK);
    equals(d, "xa\nb");
}

/**
 * @brief Reconciliates all five-row blocks with independent row re-numbering.
 * @param d Borrowed UI thread document, not NULL; text and history are replaced.
 * @return Returns nothing; checks the row order, direction, and borders of the selections.
 */
static void reorder_line_matrix(tkui_code_document *d)
{
    size_t first, last;
    int command, reverse;
    for (first = 0; first < 5; ++first)
    {
        for (last = first; last < 5; ++last)
        {
            for (command = TKUI_CODE_MOVE_LINES_UP; command <= TKUI_CODE_COPY_LINES_DOWN; ++command)
            {
                for (reverse = 0; reverse < 2; ++reverse)
                {
                    char expected[32];
                    size_t order[10], used = 0, i, j, bytes = 0;
                    size_t target = first,
                           span = last == 4 ? 9 - first * 2 : (last - first + 1) * 2;
                    size_t end = first * 2 + span;
                    int copy = command >= TKUI_CODE_COPY_LINES_UP;
                    int down = command == TKUI_CODE_MOVE_LINES_DOWN ||
                               command == TKUI_CODE_COPY_LINES_DOWN;
                    int move = !copy && (down ? last < 4 : first > 0);
                    tkui_code_selection selection;
                    selection.anchor = reverse ? end : first * 2;
                    selection.caret = reverse ? first * 2 : end;
                    for (i = 0; i < 5; ++i)
                    {
                        if ((copy && !down && i == first) || (move && !down && i + 1 == first) ||
                            (move && down && i == last + 1))
                        {
                            for (j = first; j <= last; ++j)
                            {
                                order[used++] = j;
                            }
                        }
                        if (move && down && i == first)
                        {
                            order[used++] = last + 1;
                        }
                        if (!move || ((i < first || i > last) && !(down && i == last + 1)))
                        {
                            order[used++] = i;
                        }
                        if (copy && down && i == last)
                        {
                            for (j = first; j <= last; ++j)
                            {
                                order[used++] = j;
                            }
                        }
                    }
                    for (i = 0; i < used; ++i)
                    {
                        expected[bytes++] = (char)('a' + order[i]);
                        if (i + 1 < used)
                        {
                            expected[bytes++] = '\n';
                        }
                    }
                    expected[bytes] = 0;
                    if (move)
                    {
                        target = down ? first + 1 : first - 1;
                    }
                    else if (copy && down)
                    {
                        target += last - first + 1;
                    }
                    end = target * 2 + span;
                    if (end > bytes)
                    {
                        end = bytes;
                    }
                    CHECK(tkui_code_document_set_text(d, "a\nb\nc\nd\ne") == TKUI_OK);
                    CHECK(tkui_code_document_set_selections(d, &selection, 1) == TKUI_OK);
                    CHECK(tkui_code_document_command(d, (tkui_code_command)command, 0) == TKUI_OK);
                    equals(d, expected);
                    CHECK(tkui_code_document_selection(d, 0).anchor ==
                          (reverse ? end : target * 2));
                    CHECK(tkui_code_document_selection(d, 0).caret == (reverse ? target * 2 : end));
                }
            }
        }
    }
}

/**
 * @brief Checks for each memory failure when rearranging and copying multiple blocks.
 * @param d Borrowed UI thread document, not NULL; text and history are replaced.
 * @return Does not return anything; checks for snapshots, revisions, and leaks.
 */
static void reorder_line_failure(tkui_code_document *d)
{
    int command;
    for (command = TKUI_CODE_MOVE_LINES_UP; command <= TKUI_CODE_COPY_LINES_DOWN; ++command)
    {
        size_t limit;
        tkui_code_selection selections[] = { { 4, 3 }, { 10, 9 } };
        CHECK(tkui_code_document_set_text(d, "a\r\nb\r\nc\r\nd") == TKUI_OK);
        CHECK(tkui_code_document_set_selections(d, selections, 2) == TKUI_OK);
        CHECK(tkui_code_document_insert(d, "z", 0) == TKUI_OK);
        CHECK(tkui_code_document_command(d, TKUI_CODE_UNDO, 0) == TKUI_OK);
        for (limit = 0; limit < 256; ++limit)
        {
            uint64_t revision = tkui_code_document_revision(d);
            uint64_t selection_revision = tkui_code_document_selection_revision(d);
            size_t live = tkui_test_live_allocations();
            tkui_status status;
            tkui_test_fail_allocations_after(limit);
            status = tkui_code_document_command(d, (tkui_code_command)command, 0);
            tkui_test_reset_allocations();
            if (status == TKUI_OK)
            {
                break;
            }
            CHECK(status == TKUI_ERROR_MEMORY);
            equals(d, "a\r\nb\r\nc\r\nd");
            CHECK(tkui_code_document_revision(d) == revision);
            CHECK(tkui_code_document_selection_revision(d) == selection_revision);
            CHECK(tkui_test_live_allocations() == live);
            CHECK(tkui_code_document_selection_count(d) == 2);
            CHECK(tkui_code_document_selection(d, 0).anchor == 4);
            CHECK(tkui_code_document_selection(d, 1).caret == 9);
        }
        CHECK(limit < 256);
        CHECK(tkui_code_document_command(d, TKUI_CODE_UNDO, 0) == TKUI_OK);
        equals(d, "a\r\nb\r\nc\r\nd");
        CHECK(tkui_code_document_selection(d, 1).anchor == 10);
    }
}

/**
 * @brief Checks tail removal independent of selection with Unicode and EOL preservation.
 * @param d Borrowed UI thread document, not NULL; text and history are replaced.
 * @return Returns nothing; records text, coordinates, history, and revision violations.
 */
static void trim_whitespace_commands(tkui_code_document *d)
{
    const char *source = "  a \t\r\n\t\nЖ  \né\t";
    const char *expected = "  a\r\n\nЖ\né";
    tkui_code_selection selections[] = { { 5, 5 }, { 8, 8 }, { 13, 11 }, { 18, 18 } };
    uint64_t revision, selection_revision;
    CHECK(tkui_code_document_set_text(d, source) == TKUI_OK);
    CHECK(tkui_code_document_set_selections(d, selections, 4) == TKUI_OK);
    CHECK(tkui_code_document_command(d, TKUI_CODE_TRIM_TRAILING_WHITESPACE, 1) == TKUI_OK);
    equals(d, expected);
    graphemes(d, expected);
    CHECK(tkui_code_document_selection_count(d) == 4);
    CHECK(tkui_code_document_selection(d, 0).caret == 3);
    CHECK(tkui_code_document_selection(d, 1).caret == 5);
    CHECK(tkui_code_document_selection(d, 2).anchor == 8);
    CHECK(tkui_code_document_selection(d, 2).caret == 8);
    CHECK(tkui_code_document_selection(d, 3).caret == 12);
    CHECK(tkui_code_document_command(d, TKUI_CODE_UNDO, 0) == TKUI_OK);
    equals(d, source);
    CHECK(tkui_code_document_selection(d, 2).anchor == 13);
    CHECK(tkui_code_document_selection(d, 2).caret == 11);
    CHECK(tkui_code_document_command(d, TKUI_CODE_REDO, 0) == TKUI_OK);
    equals(d, expected);
    revision = tkui_code_document_revision(d);
    selection_revision = tkui_code_document_selection_revision(d);
    tkui_test_fail_allocations_after(0);
    CHECK(tkui_code_document_command(d, TKUI_CODE_TRIM_TRAILING_WHITESPACE, 0) == TKUI_OK);
    tkui_test_reset_allocations();
    CHECK(tkui_code_document_revision(d) == revision);
    CHECK(tkui_code_document_selection_revision(d) == selection_revision);
    CHECK(tkui_code_document_set_text(d, source) == TKUI_OK);
    selections[0].anchor = strlen(source);
    selections[0].caret = 0;
    CHECK(tkui_code_document_set_selections(d, selections, 1) == TKUI_OK);
    CHECK(tkui_code_document_command(d, TKUI_CODE_TRIM_TRAILING_WHITESPACE, 0) == TKUI_OK);
    CHECK(tkui_code_document_selection(d, 0).anchor == strlen(expected));
    CHECK(tkui_code_document_selection(d, 0).caret == 0);
    /* Other Unicode spaces and the inner/lead indent do not apply to the ASCII tail. */
    CHECK(tkui_code_document_set_text(d, "\t x \t \r\n　\n ") == TKUI_OK);
    CHECK(tkui_code_document_command(d, TKUI_CODE_TRIM_TRAILING_WHITESPACE, 0) == TKUI_OK);
    equals(d, "\t x \r\n　\n ");
    CHECK(tkui_code_document_set_text(d, " \t\r\n\t \n \t") == TKUI_OK);
    CHECK(tkui_code_document_command(d, TKUI_CODE_TRIM_TRAILING_WHITESPACE, 0) == TKUI_OK);
    equals(d, "\r\n\n");
    CHECK(tkui_code_document_set_text(d, "") == TKUI_OK);
    CHECK(tkui_code_document_command(d, TKUI_CODE_TRIM_TRAILING_WHITESPACE, 0) == TKUI_OK);
    equals(d, "");
    CHECK(tkui_code_document_set_text(d, "clean\r\nend") == TKUI_OK);
    CHECK(tkui_code_document_insert(d, "x", 0) == TKUI_OK);
    CHECK(tkui_code_document_command(d, TKUI_CODE_UNDO, 0) == TKUI_OK);
    CHECK(tkui_code_document_command(d, TKUI_CODE_TRIM_TRAILING_WHITESPACE, 0) == TKUI_OK);
    CHECK(tkui_code_document_command(d, TKUI_CODE_REDO, 0) == TKUI_OK);
    equals(d, "xclean\r\nend");
}

/**
 * @brief Recalls memory failures of multi-line deletion queues without losing redo.
 * @param d Borrowed UI thread document, not NULL; text and history are replaced.
 * @return Does not return anything; checks for allocations, history, revisions, and leaks.
 */
static void trim_whitespace_failure(tkui_code_document *d)
{
    size_t limit;
    tkui_code_selection selection = { 0, 0 };
    CHECK(tkui_code_document_set_text(d, "a \r\nb\t\nc ") == TKUI_OK);
    CHECK(tkui_code_document_set_selections(d, &selection, 1) == TKUI_OK);
    CHECK(tkui_code_document_insert(d, "z", 0) == TKUI_OK);
    CHECK(tkui_code_document_command(d, TKUI_CODE_UNDO, 0) == TKUI_OK);
    for (limit = 0; limit < 256; ++limit)
    {
        uint64_t revision = tkui_code_document_revision(d);
        uint64_t selection_revision = tkui_code_document_selection_revision(d);
        size_t live = tkui_test_live_allocations();
        tkui_status status;
        tkui_test_fail_allocations_after(limit);
        status = tkui_code_document_command(d, TKUI_CODE_TRIM_TRAILING_WHITESPACE, 0);
        tkui_test_reset_allocations();
        if (status == TKUI_OK)
        {
            break;
        }
        CHECK(status == TKUI_ERROR_MEMORY);
        equals(d, "a \r\nb\t\nc ");
        CHECK(tkui_code_document_revision(d) == revision);
        CHECK(tkui_code_document_selection_revision(d) == selection_revision);
        CHECK(tkui_test_live_allocations() == live);
        CHECK(tkui_code_document_selection(d, 0).caret == 0);
        CHECK(tkui_code_document_command(d, TKUI_CODE_REDO, 0) == TKUI_OK);
        equals(d, "za \r\nb\t\nc ");
        CHECK(tkui_code_document_command(d, TKUI_CODE_UNDO, 0) == TKUI_OK);
    }
    CHECK(limit < 256);
    equals(d, "a\r\nb\nc");
    CHECK(tkui_code_document_command(d, TKUI_CODE_UNDO, 0) == TKUI_OK);
    equals(d, "a \r\nb\t\nc ");
}

/**
 * @brief Checks sorting and rotation, Unicode, EOL, direction and borders of selections.
 * @param d Borrowed UI thread document, not NULL; text and history are replaced.
 * @return Returns nothing; records result violations and general undo.
 */
static void sort_line_commands(tkui_code_document *d)
{
    static const struct
    {
        const char *source;
        const char *ascending;
        const char *descending;
        const char *reversed;
    } cases[] = { { "c\r\na\nb", "a\r\nb\nc", "c\r\nb\na", "b\r\na\nc" },
                  { "b\n\na\n", "\na\nb\n", "b\na\n\n", "a\n\nb\n" },
                  { "Ж\né\n中\n😀\nA", "A\né\nЖ\n中\n😀", "😀\n中\nЖ\né\nA", "A\n😀\n中\né\nЖ" },
                  { "b\na\na", "a\na\nb", "b\na\na", "a\na\nb" },
                  { "x10\nx2\nX", "X\nx10\nx2", "x2\nx10\nX", "X\nx2\nx10" } };

    size_t i;
    int direction;
    for (i = 0; i < sizeof(cases) / sizeof(cases[0]); ++i)
    {
        for (direction = 0; direction < 3; ++direction)
        {
            tkui_code_selection selection = { strlen(cases[i].source), 0 };
            const char *expected = direction == 2 ? cases[i].reversed
                                   : direction    ? cases[i].descending
                                                  : cases[i].ascending;
            CHECK(tkui_code_document_set_text(d, cases[i].source) == TKUI_OK);
            CHECK(tkui_code_document_set_selections(d, &selection, 1) == TKUI_OK);
            CHECK(tkui_code_document_command(d,
                                             direction == 2 ? TKUI_CODE_REVERSE_LINES
                                             : direction    ? TKUI_CODE_SORT_LINES_DESCENDING
                                                            : TKUI_CODE_SORT_LINES_ASCENDING,
                                             1) == TKUI_OK);
            equals(d, expected);
            CHECK(tkui_code_document_selection(d, 0).anchor >
                  tkui_code_document_selection(d, 0).caret);
            if (strcmp(cases[i].source, expected))
            {
                CHECK(tkui_code_document_command(d, TKUI_CODE_UNDO, 0) == TKUI_OK);
                equals(d, cases[i].source);
                CHECK(tkui_code_document_selection(d, 0).anchor == selection.anchor);
                CHECK(tkui_code_document_command(d, TKUI_CODE_REDO, 0) == TKUI_OK);
                equals(d, expected);
            }
        }
    }
    {
        /* The common string of two selections is sorted once; the adjacent block is sorted independently. */
        tkui_code_selection selections[] = { { 1, 3 }, { 4, 5 }, { 6, 9 }, { 10, 10 } };
        CHECK(tkui_code_document_set_text(d, "c\nb\na\ne\nd\nZ") == TKUI_OK);
        CHECK(tkui_code_document_set_selections(d, selections, 4) == TKUI_OK);
        CHECK(tkui_code_document_command(d, TKUI_CODE_SORT_LINES_ASCENDING, 0) == TKUI_OK);
        equals(d, "b\nc\na\nd\ne\nZ");
        CHECK(tkui_code_document_selection(d, 0).anchor == 0);
        CHECK(tkui_code_document_selection(d, 0).caret == 3);
        CHECK(tkui_code_document_selection(d, 1).anchor == 4);
        CHECK(tkui_code_document_selection(d, 3).caret == 10);
        CHECK(tkui_code_document_command(d, TKUI_CODE_UNDO, 0) == TKUI_OK);
        equals(d, "c\nb\na\ne\nd\nZ");
    }
    {
        tkui_code_selection selections[] = { { 0, 3 }, { 3, 5 } };
        CHECK(tkui_code_document_set_text(d, "c\nb\na\nZ") == TKUI_OK);
        CHECK(tkui_code_document_set_selections(d, selections, 2) == TKUI_OK);
        CHECK(tkui_code_document_command(d, TKUI_CODE_SORT_LINES_ASCENDING, 0) == TKUI_OK);
        equals(d, "a\nb\nc\nZ");
        CHECK(tkui_code_document_selection_count(d) == 1);
        CHECK(tkui_code_document_selection(d, 0).caret == 5);
    }
    {
        /* The excluded Z string and the final CRLF remain outside the sorting. */
        tkui_code_selection selection = { 0, 6 };
        CHECK(tkui_code_document_set_text(d, "b\r\na\r\nZ") == TKUI_OK);
        CHECK(tkui_code_document_set_selections(d, &selection, 1) == TKUI_OK);
        CHECK(tkui_code_document_command(d, TKUI_CODE_SORT_LINES_ASCENDING, 0) == TKUI_OK);
        equals(d, "a\r\nb\r\nZ");
        CHECK(tkui_code_document_selection(d, 0).caret == 4);
    }
    {
        tkui_code_selection selection = { 0, 3 };
        uint64_t revision, selection_revision;
        CHECK(tkui_code_document_set_text(d, "a\nb") == TKUI_OK);
        CHECK(tkui_code_document_insert(d, "z", 0) == TKUI_OK);
        CHECK(tkui_code_document_command(d, TKUI_CODE_UNDO, 0) == TKUI_OK);
        CHECK(tkui_code_document_set_selections(d, &selection, 1) == TKUI_OK);
        revision = tkui_code_document_revision(d);
        selection_revision = tkui_code_document_selection_revision(d);
        CHECK(tkui_code_document_command(d, TKUI_CODE_SORT_LINES_ASCENDING, 0) == TKUI_OK);
        CHECK(tkui_code_document_revision(d) == revision);
        CHECK(tkui_code_document_selection_revision(d) == selection_revision);
        CHECK(tkui_code_document_command(d, TKUI_CODE_REDO, 0) == TKUI_OK);
        equals(d, "za\nb");
        selection.anchor = selection.caret = 0;
        CHECK(tkui_code_document_set_selections(d, &selection, 1) == TKUI_OK);
        CHECK(tkui_code_document_command(d, TKUI_CODE_SORT_LINES_ASCENDING, 0) == TKUI_OK);
        equals(d, "za\nb");
    }
}

/**
 * @brief Replaces multiple block rearrangement failures, including selection mergers.
 * @param command Sort by ascending, rotate or remove duplicate rows.
 * @param d Borrowed UI thread document, not NULL; text and history are replaced.
 * @return Returns nothing; checks for atomicity, redo and no leaks.
 */
static void sort_line_failure(tkui_code_document *d, tkui_code_command command)
{
    size_t limit;
    int duplicates = command == TKUI_CODE_DELETE_DUPLICATE_LINES;
    const char *source = duplicates ? "c\nc\na\ne\ne" : "c\nb\na\ne\nd";
    const char *expected = duplicates ? "c\na\ne" : "a\nb\nc\nd\ne";
    tkui_code_selection selections[] = { { 0, 3 }, { 3, 5 }, { 6, 9 } };
    CHECK(tkui_code_document_set_text(d, source) == TKUI_OK);
    CHECK(tkui_code_document_insert(d, "z", 0) == TKUI_OK);
    CHECK(tkui_code_document_command(d, TKUI_CODE_UNDO, 0) == TKUI_OK);
    CHECK(tkui_code_document_set_selections(d, selections, 3) == TKUI_OK);
    for (limit = 0; limit < 256; ++limit)
    {
        uint64_t revision = tkui_code_document_revision(d);
        uint64_t selection_revision = tkui_code_document_selection_revision(d);
        size_t live = tkui_test_live_allocations();
        tkui_status status;
        tkui_test_fail_allocations_after(limit);
        status = tkui_code_document_command(d, command, 0);
        tkui_test_reset_allocations();
        if (status == TKUI_OK)
        {
            break;
        }
        CHECK(status == TKUI_ERROR_MEMORY);
        equals(d, source);
        CHECK(tkui_code_document_revision(d) == revision);
        CHECK(tkui_code_document_selection_revision(d) == selection_revision);
        CHECK(tkui_test_live_allocations() == live);
        CHECK(tkui_code_document_selection_count(d) == 3);
        CHECK(tkui_code_document_selection(d, 1).anchor == 3);
        CHECK(tkui_code_document_command(d, TKUI_CODE_REDO, 0) == TKUI_OK);
        equals(d, duplicates ? "zc\nc\na\ne\ne" : "zc\nb\na\ne\nd");
        CHECK(tkui_code_document_command(d, TKUI_CODE_UNDO, 0) == TKUI_OK);
        CHECK(tkui_code_document_set_selections(d, selections, 3) == TKUI_OK);
    }
    CHECK(limit < 256);
    equals(d, expected);
    CHECK(tkui_code_document_command(d, TKUI_CODE_UNDO, 0) == TKUI_OK);
    equals(d, source);
}

/**
 * @brief Checks for independent turns, excluded strings and no empty revisions.
 * @param d Borrowed UI thread document, not NULL; text and history are replaced.
 * @return Does not return anything; records boundary violations, revisions, and redo.
 */
static void reverse_line_boundaries(tkui_code_document *d)
{
    tkui_code_selection selections[] = { { 0, 6 }, { 7, 10 } };
    tkui_code_selection palindrome = { 0, 5 };
    uint64_t revision, selection_revision;
    CHECK(tkui_code_document_set_text(d, "b\r\na\r\nZ\nc\nd") == TKUI_OK);
    CHECK(tkui_code_document_set_selections(d, selections, 2) == TKUI_OK);
    CHECK(tkui_code_document_command(d, TKUI_CODE_REVERSE_LINES, 0) == TKUI_OK);
    equals(d, "a\r\nb\r\nc\nZ\nd");
    CHECK(tkui_code_document_command(d, TKUI_CODE_UNDO, 0) == TKUI_OK);
    equals(d, "b\r\na\r\nZ\nc\nd");
    CHECK(tkui_code_document_set_text(d, "a\nb\na") == TKUI_OK);
    CHECK(tkui_code_document_insert(d, "z", 0) == TKUI_OK);
    CHECK(tkui_code_document_command(d, TKUI_CODE_UNDO, 0) == TKUI_OK);
    CHECK(tkui_code_document_set_selections(d, &palindrome, 1) == TKUI_OK);
    revision = tkui_code_document_revision(d);
    selection_revision = tkui_code_document_selection_revision(d);
    CHECK(tkui_code_document_command(d, TKUI_CODE_REVERSE_LINES, 0) == TKUI_OK);
    CHECK(tkui_code_document_revision(d) == revision);
    CHECK(tkui_code_document_selection_revision(d) == selection_revision);
    CHECK(tkui_code_document_command(d, TKUI_CODE_REDO, 0) == TKUI_OK);
    equals(d, "za\nb\na");
}

/**
 * @brief Checks for first entries, Unicode, spaces, blank strings, and EOL preservation.
 * @param d Borrowed UI thread document, not NULL; text and history are replaced.
 * @return Returns nothing; records result violations, undo/redo and selections.
 */
static void duplicate_line_commands(tkui_code_document *d)
{
    static const struct
    {
        const char *source;
        const char *expected;
    } cases[] = { { "a\r\nb\na\r\nc\nb", "a\r\nb\nc" },
                  { "a\na\n", "a\n" },
                  { "\n\n", "\n" },
                  { "a\n\na\n\nb", "a\n\nb" },
                  { "😀\nЖ\n😀\né\né\né", "😀\nЖ\né\né" },
                  { "a\nA\na \na\n a", "a\nA\na \n a" } };

    size_t i;
    for (i = 0; i < sizeof(cases) / sizeof(cases[0]); ++i)
    {
        tkui_code_selection selection = { strlen(cases[i].source), 0 };
        CHECK(tkui_code_document_set_text(d, cases[i].source) == TKUI_OK);
        CHECK(tkui_code_document_set_selections(d, &selection, 1) == TKUI_OK);
        CHECK(tkui_code_document_command(d, TKUI_CODE_DELETE_DUPLICATE_LINES, 1) == TKUI_OK);
        equals(d, cases[i].expected);
        /* The single empty string gives an empty selection before the saved EOL. */
        CHECK(tkui_code_document_selection(d, 0).anchor >=
              tkui_code_document_selection(d, 0).caret);
        CHECK(tkui_code_document_command(d, TKUI_CODE_UNDO, 0) == TKUI_OK);
        equals(d, cases[i].source);
        CHECK(tkui_code_document_selection(d, 0).anchor == selection.anchor);
        CHECK(tkui_code_document_command(d, TKUI_CODE_REDO, 0) == TKUI_OK);
        equals(d, cases[i].expected);
    }
    {
        tkui_code_selection selections[] = { { 0, 5 }, { 11, 6 }, { 12, 12 } };
        CHECK(tkui_code_document_set_text(d, "a\na\nb\nc\nc\nd\nZ") == TKUI_OK);
        CHECK(tkui_code_document_set_selections(d, selections, 3) == TKUI_OK);
        CHECK(tkui_code_document_command(d, TKUI_CODE_DELETE_DUPLICATE_LINES, 0) == TKUI_OK);
        equals(d, "a\nb\nc\nd\nZ");
        CHECK(tkui_code_document_selection_count(d) == 3);
        CHECK(tkui_code_document_selection(d, 0).caret == 3);
        CHECK(tkui_code_document_selection(d, 1).anchor == 7);
        CHECK(tkui_code_document_selection(d, 1).caret == 4);
        CHECK(tkui_code_document_selection(d, 2).caret == 8);
        CHECK(tkui_code_document_command(d, TKUI_CODE_UNDO, 0) == TKUI_OK);
        equals(d, "a\na\nb\nc\nc\nd\nZ");
        CHECK(tkui_code_document_selection(d, 2).caret == 12);
    }
    {
        tkui_code_selection selections[] = { { 0, 4 }, { 6, 9 } };
        uint64_t revision, selection_revision;
        CHECK(tkui_code_document_set_text(d, "a\nb\nZ\na\nb") == TKUI_OK);
        CHECK(tkui_code_document_insert(d, "z", 0) == TKUI_OK);
        CHECK(tkui_code_document_command(d, TKUI_CODE_UNDO, 0) == TKUI_OK);
        CHECK(tkui_code_document_set_selections(d, selections, 2) == TKUI_OK);
        revision = tkui_code_document_revision(d);
        selection_revision = tkui_code_document_selection_revision(d);
        /* Duplications between independent blocks are not deleted, the excluded Z row is preserved. */
        CHECK(tkui_code_document_command(d, TKUI_CODE_DELETE_DUPLICATE_LINES, 0) == TKUI_OK);
        equals(d, "a\nb\nZ\na\nb");
        CHECK(tkui_code_document_revision(d) == revision);
        CHECK(tkui_code_document_selection_revision(d) == selection_revision);
        CHECK(tkui_code_document_command(d, TKUI_CODE_REDO, 0) == TKUI_OK);
        equals(d, "za\nb\nZ\na\nb");
    }
    {
        /* Cart and single-line selection do not start the entire document. */
        tkui_code_selection selection = { 0, 1 };
        uint64_t revision, selection_revision;
        CHECK(tkui_code_document_set_text(d, "a\na\nb") == TKUI_OK);
        CHECK(tkui_code_document_set_selections(d, &selection, 1) == TKUI_OK);
        revision = tkui_code_document_revision(d);
        selection_revision = tkui_code_document_selection_revision(d);
        CHECK(tkui_code_document_command(d, TKUI_CODE_REVERSE_LINES, 0) == TKUI_OK);
        CHECK(tkui_code_document_command(d, TKUI_CODE_DELETE_DUPLICATE_LINES, 0) == TKUI_OK);
        CHECK(tkui_code_document_revision(d) == revision);
        CHECK(tkui_code_document_selection_revision(d) == selection_revision);
        selection.anchor = selection.caret = 0;
        CHECK(tkui_code_document_set_selections(d, &selection, 1) == TKUI_OK);
        selection_revision = tkui_code_document_selection_revision(d);
        CHECK(tkui_code_document_command(d, TKUI_CODE_REVERSE_LINES, 0) == TKUI_OK);
        CHECK(tkui_code_document_command(d, TKUI_CODE_DELETE_DUPLICATE_LINES, 0) == TKUI_OK);
        CHECK(tkui_code_document_revision(d) == revision);
        CHECK(tkui_code_document_selection_revision(d) == selection_revision);
        equals(d, "a\na\nb");
    }
}

/**
 * @brief Checks indentation conversion, Unicode, EOL, and screen positions preservation.
 * @param d Borrowed document, not NULL; contents and settings are overwritten.
 * @return Returns nothing; records text, selection, and history violations.
 */
static void indentation_commands(tkui_code_document *d)
{
    const char *source = " \tЖ\t x\r\n\t  é\n \t\r\n \tend";
    const char *spaces = "    Ж\t x\r\n      é\n    \r\n \tend";
    const char *tabs = "\tЖ\t x\r\n\t  é\n\t\r\n \tend";
    tkui_code_selection selections[] = { { 1, 1 }, { 12, 10 }, { 0, 0 } };
    uint64_t revision, selection_revision;
    CHECK(tkui_code_document_configure(d, 4, 1, 1, 1) == TKUI_OK);
    CHECK(tkui_code_document_set_text(d, source) == TKUI_OK);
    /* The two positions within the indents and the reverse selection check the movement of both borders. */
    CHECK(tkui_code_document_set_selections(d, selections, 3) == TKUI_OK);
    CHECK(tkui_code_document_command(d, TKUI_CODE_INDENTATION_TO_SPACES, 1) == TKUI_OK);
    equals(d, spaces);
    graphemes(d, spaces);
    CHECK(tkui_code_document_selection(d, 0).caret == 0);
    CHECK(tkui_code_document_selection(d, 1).caret == 1);
    CHECK(tkui_code_document_selection(d, 2).anchor == 17);
    CHECK(tkui_code_document_selection(d, 2).caret == 15);
    CHECK(tkui_code_document_command(d, TKUI_CODE_UNDO, 0) == TKUI_OK);
    equals(d, source);
    CHECK(tkui_code_document_selection(d, 2).anchor == 12);
    CHECK(tkui_code_document_selection(d, 2).caret == 10);
    CHECK(tkui_code_document_command(d, TKUI_CODE_REDO, 0) == TKUI_OK);
    equals(d, spaces);
    CHECK(tkui_code_document_command(d, TKUI_CODE_INDENTATION_TO_TABS, 0) == TKUI_OK);
    equals(d, tabs);
    graphemes(d, tabs);
    /* The position inside the future TAB is rounded to the left and merged with the cart at the beginning. */
    CHECK(tkui_code_document_selection_count(d) == 2);
    CHECK(tkui_code_document_selection(d, 0).caret == 0);
    CHECK(tkui_code_document_command(d, TKUI_CODE_UNDO, 0) == TKUI_OK);
    equals(d, spaces);
    revision = tkui_code_document_revision(d);
    selection_revision = tkui_code_document_selection_revision(d);
    tkui_test_fail_allocations_after(0);
    CHECK(tkui_code_document_command(d, TKUI_CODE_INDENTATION_TO_SPACES, 0) == TKUI_OK);
    tkui_test_reset_allocations();
    CHECK(tkui_code_document_revision(d) == revision);
    CHECK(tkui_code_document_selection_revision(d) == selection_revision);
    CHECK(tkui_code_document_command(d, TKUI_CODE_REDO, 0) == TKUI_OK);
    equals(d, tabs);
    /* A space with a combination character is not cut; ordinary prefixes are converted. */
    CHECK(tkui_code_document_set_text(d, "    ́x\r\n\t ́y") == TKUI_OK);
    CHECK(tkui_code_document_command(d, TKUI_CODE_INDENTATION_TO_TABS, 0) == TKUI_OK);
    equals(d, "    ́x\r\n\t ́y");
    CHECK(tkui_code_document_command(d, TKUI_CODE_INDENTATION_TO_SPACES, 0) == TKUI_OK);
    equals(d, "    ́x\r\n     ́y");
    CHECK(tkui_code_document_set_text(d, "") == TKUI_OK);
    tkui_test_fail_allocations_after(0);
    CHECK(tkui_code_document_command(d, TKUI_CODE_INDENTATION_TO_TABS, 0) == TKUI_OK);
    CHECK(tkui_code_document_command(d, TKUI_CODE_INDENTATION_TO_SPACES, 0) == TKUI_OK);
    tkui_test_reset_allocations();
}

/**
 * @brief Checks all allowed Tab widths, mixed indents, and blank lines.
 * @param d Borrowed document, not NULL; text and settings are overwritten.
 * @return Returns nothing; records screen width and exact byte violations.
 */
static void indentation_widths(tkui_code_document *d)
{
    unsigned width;
    for (width = 1; width <= 32; ++width)
    {
        char expected[128];
        size_t columns = width == 1 ? 2 : width;
        memset(expected, ' ', columns);
        memcpy(expected + columns, "x\r\n", 3);
        memset(expected + columns + 3, ' ', width);
        memcpy(expected + columns + 3 + width, "\nend\t x", 8);
        CHECK(tkui_code_document_configure(d, width, 0, 0, 0) == TKUI_OK);
        CHECK(tkui_code_document_set_text(d, " \tx\r\n\t\nend\t x") == TKUI_OK);
        CHECK(tkui_code_document_command(d, TKUI_CODE_INDENTATION_TO_SPACES, 0) == TKUI_OK);
        equals(d, expected);
        CHECK(tkui_code_document_visual_column(d, columns) == columns);
        CHECK(tkui_code_document_command(d, TKUI_CODE_INDENTATION_TO_TABS, 0) == TKUI_OK);
        equals(d, width == 1 ? "\t\tx\r\n\t\nend\t x" : "\tx\r\n\t\nend\t x");
        CHECK(tkui_code_document_command(d, TKUI_CODE_UNDO, 0) == TKUI_OK);
        equals(d, expected);
    }
    CHECK(tkui_code_document_configure(d, 4, 1, 1, 1) == TKUI_OK);
}

/**
 * @brief Picks the failures of all offset conversion allocations in both directions.
 * @param d Borrowing document, not NULL; text, history, and highlights are replaced.
 * @return Returns nothing; checks for atomicity, redo and no leaks.
 */
static void indentation_failure(tkui_code_document *d)
{
    int tabs;
    for (tabs = 0; tabs <= 1; ++tabs)
    {
        const char *source = tabs ? "    a\r\n      b\n    " : "\ta\r\n\t  b\n\t";
        const char *expected = tabs ? "\ta\r\n\t  b\n\t" : "    a\r\n      b\n    ";
        tkui_code_selection selection = { strlen(source), 0 };
        size_t limit;
        tkui_code_command command =
            tabs ? TKUI_CODE_INDENTATION_TO_TABS : TKUI_CODE_INDENTATION_TO_SPACES;
        CHECK(tkui_code_document_set_text(d, source) == TKUI_OK);
        CHECK(tkui_code_document_set_selections(d, &selection, 1) == TKUI_OK);
        CHECK(tkui_code_document_insert(d, "z", 0) == TKUI_OK);
        CHECK(tkui_code_document_command(d, TKUI_CODE_UNDO, 0) == TKUI_OK);
        for (limit = 0; limit < 256; ++limit)
        {
            uint64_t revision = tkui_code_document_revision(d);
            uint64_t selection_revision = tkui_code_document_selection_revision(d);
            size_t live = tkui_test_live_allocations();
            tkui_status status;
            tkui_test_fail_allocations_after(limit);
            status = tkui_code_document_command(d, command, 0);
            tkui_test_reset_allocations();
            if (status == TKUI_OK)
            {
                break;
            }
            CHECK(status == TKUI_ERROR_MEMORY);
            equals(d, source);
            CHECK(tkui_code_document_revision(d) == revision);
            CHECK(tkui_code_document_selection_revision(d) == selection_revision);
            CHECK(tkui_test_live_allocations() == live);
            CHECK(tkui_code_document_selection(d, 0).anchor == selection.anchor);
            CHECK(tkui_code_document_selection(d, 0).caret == 0);
            CHECK(tkui_code_document_command(d, TKUI_CODE_REDO, 0) == TKUI_OK);
            equals(d, "z");
            CHECK(tkui_code_document_command(d, TKUI_CODE_UNDO, 0) == TKUI_OK);
        }
        CHECK(limit < 256);
        equals(d, expected);
        CHECK(tkui_code_document_command(d, TKUI_CODE_UNDO, 0) == TKUI_OK);
        equals(d, source);
        CHECK(tkui_code_document_selection(d, 0).anchor == selection.anchor);
    }
}

/**
 * @brief Checks for EOL change, logical positions, Unicode, blank strings, and history.
 * @param d Borrowing document, not NULL; contents and highlights are replaced.
 * @return Returns nothing; records atomicity and byte accuracy violations.
 */
static void eol_commands(tkui_code_document *d)
{
    const char *source = "Ж\r\n\nx\ré\n";
    int crlf;
    for (crlf = 0; crlf <= 1; ++crlf)
    {
        const char *expected = crlf ? "Ж\r\n\r\nx\ré\r\n" : "Ж\n\nx\ré\n";
        tkui_code_command command = crlf ? TKUI_CODE_EOL_TO_CRLF : TKUI_CODE_EOL_TO_LF;
        tkui_code_selection selections[] = { { 2, 2 }, { 4, 4 }, { 11, 5 } };
        uint64_t revision, selection_revision;
        size_t limit;
        CHECK(tkui_code_document_set_text(d, source) == TKUI_OK);
        CHECK(tkui_code_document_set_selections(d, selections, 3) == TKUI_OK);
        /* An existing redo branch must survive each memory allocation failure. */
        CHECK(tkui_code_document_insert(d, "z", 0) == TKUI_OK);
        CHECK(tkui_code_document_command(d, TKUI_CODE_UNDO, 0) == TKUI_OK);
        for (limit = 0; limit < 256; ++limit)
        {
            size_t live = tkui_test_live_allocations();
            tkui_status status;
            revision = tkui_code_document_revision(d);
            selection_revision = tkui_code_document_selection_revision(d);
            tkui_test_fail_allocations_after(limit);
            status = tkui_code_document_command(d, command, 1);
            tkui_test_reset_allocations();
            if (status == TKUI_OK)
            {
                break;
            }
            CHECK(status == TKUI_ERROR_MEMORY);
            equals(d, source);
            CHECK(tkui_code_document_revision(d) == revision);
            CHECK(tkui_code_document_selection_revision(d) == selection_revision);
            CHECK(tkui_test_live_allocations() == live);
            CHECK(tkui_code_document_selection_count(d) == 3);
            CHECK(tkui_code_document_selection(d, 0).caret == 2);
            CHECK(tkui_code_document_selection(d, 1).caret == 4);
            CHECK(tkui_code_document_selection(d, 2).anchor == 11);
            CHECK(tkui_code_document_selection(d, 2).caret == 5);
            CHECK(tkui_code_document_command(d, TKUI_CODE_REDO, 0) == TKUI_OK);
            CHECK(tkui_code_document_command(d, TKUI_CODE_UNDO, 0) == TKUI_OK);
        }
        CHECK(limit < 256);
        equals(d, expected);
        graphemes(d, expected);
        CHECK(tkui_code_document_line_count(d) == 4);
        CHECK(tkui_code_document_selection_count(d) == 3);
        CHECK(tkui_code_document_selection(d, 0).caret == 2);
        CHECK(tkui_code_document_selection(d, 1).caret == (crlf ? 4u : 3u));
        CHECK(tkui_code_document_selection(d, 2).anchor == strlen(expected));
        CHECK(tkui_code_document_selection(d, 2).caret == (crlf ? 6u : 4u));
        revision = tkui_code_document_revision(d);
        selection_revision = tkui_code_document_selection_revision(d);
        /* Repeating the command does not require memory and does not create an unnecessary undo step. */
        tkui_test_fail_allocations_after(0);
        CHECK(tkui_code_document_command(d, command, 0) == TKUI_OK);
        tkui_test_reset_allocations();
        CHECK(tkui_code_document_revision(d) == revision);
        CHECK(tkui_code_document_selection_revision(d) == selection_revision);
        CHECK(tkui_code_document_command(d, TKUI_CODE_UNDO, 0) == TKUI_OK);
        equals(d, source);
        CHECK(tkui_code_document_selection(d, 2).anchor == 11);
        CHECK(tkui_code_document_selection(d, 2).caret == 5);
        CHECK(tkui_code_document_command(d, TKUI_CODE_REDO, 0) == TKUI_OK);
        equals(d, expected);
        /* Already normalized text does not lose redo when selecting the same EOL again. */
        CHECK(tkui_code_document_command(d, TKUI_CODE_SELECT_ALL, 0) == TKUI_OK);
        CHECK(tkui_code_document_insert(d, "z", 0) == TKUI_OK);
        CHECK(tkui_code_document_command(d, TKUI_CODE_UNDO, 0) == TKUI_OK);
        revision = tkui_code_document_revision(d);
        selection_revision = tkui_code_document_selection_revision(d);
        tkui_test_fail_allocations_after(0);
        CHECK(tkui_code_document_command(d, command, 0) == TKUI_OK);
        tkui_test_reset_allocations();
        CHECK(tkui_code_document_revision(d) == revision);
        CHECK(tkui_code_document_selection_revision(d) == selection_revision);
        CHECK(tkui_code_document_command(d, TKUI_CODE_REDO, 0) == TKUI_OK);
        equals(d, "z");
        CHECK(tkui_code_document_set_text(d, crlf ? "a\nb" : "a\r\nb") == TKUI_OK);
        CHECK(tkui_code_document_command(d, command, 0) == TKUI_OK);
        equals(d, crlf ? "a\r\nb" : "a\nb");
        CHECK(tkui_code_document_set_text(d, "last\r") == TKUI_OK);
        CHECK(tkui_code_document_command(d, command, 0) == TKUI_OK);
        equals(d, "last\r");
        CHECK(tkui_code_document_set_text(d, "") == TKUI_OK);
        tkui_test_fail_allocations_after(0);
        CHECK(tkui_code_document_command(d, command, 0) == TKUI_OK);
        tkui_test_reset_allocations();
        equals(d, "");
    }
    /* A saved CR can form a new CRLF grapheme; it cannot be divided by a carriage. */
    CHECK(tkui_code_document_set_text(d, "x\r\r\nz") == TKUI_OK);
    {
        tkui_code_selection selection = { 2, 2 };
        CHECK(tkui_code_document_set_selections(d, &selection, 1) == TKUI_OK);
    }
    CHECK(tkui_code_document_command(d, TKUI_CODE_EOL_TO_LF, 0) == TKUI_OK);
    equals(d, "x\r\nz");
    CHECK(tkui_code_document_selection(d, 0).caret == 3);
    CHECK(tkui_code_document_command(d, TKUI_CODE_UNDO, 0) == TKUI_OK);
    equals(d, "x\r\r\nz");
    CHECK(tkui_code_document_selection(d, 0).caret == 2);
}

/**
 * @brief Checks vertical cart addition, column saving, history, and failures.
 * @param d Borrowing test document, not NULL; contents are replaced.
 * @return Returns nothing; errors are logged via CHECK.
 */
static void vertical_cursors(tkui_code_document *d)
{
    const char *source = "abcdef\r\nx\r\n\tёжe\xcc\x81🌍\r\nabcdef";
    size_t positions[] = { 5, 9, 14, 30 };
    size_t direction, i;
    CHECK(tkui_code_document_configure(d, 4, 1, 1, 1) == TKUI_OK);
    for (direction = 0; direction < 2; ++direction)
    {
        tkui_code_command command =
            direction ? TKUI_CODE_ADD_CURSOR_ABOVE : TKUI_CODE_ADD_CURSOR_BELOW;
        tkui_code_selection seed = { direction ? 30 : 5, direction ? 30 : 5 };
        uint64_t revision, selection_revision;
        CHECK(tkui_code_document_set_text(d, source) == TKUI_OK);
        CHECK(tkui_code_document_set_selections(d, &seed, 1) == TKUI_OK);
        revision = tkui_code_document_revision(d);
        for (i = 0; i < 3; ++i)
        {
            size_t j;
            CHECK(tkui_code_document_command(d, command, 1) == TKUI_OK);
            CHECK(tkui_code_document_selection_count(d) == i + 2);
            for (j = 0; j < i + 2; ++j)
            {
                tkui_code_selection selection = tkui_code_document_selection(d, j);
                size_t expected = positions[direction ? 2 - i + j : j];
                CHECK(selection.anchor == expected && selection.caret == expected);
            }
        }
        equals(d, source);
        CHECK(tkui_code_document_revision(d) == revision);
        selection_revision = tkui_code_document_selection_revision(d);
        /* The document boundary does not require memory and does not publish a false change. */
        tkui_test_fail_allocations_after(0);
        CHECK(tkui_code_document_command(d, command, 0) == TKUI_OK);
        tkui_test_reset_allocations();
        CHECK(tkui_code_document_selection_revision(d) == selection_revision);
        CHECK(tkui_code_document_insert(d, "!", 0) == TKUI_OK);
        equals(d, "abcde!f\r\nx!\r\n\tё!жe\xcc\x81🌍\r\nabcde!f");
        CHECK(tkui_code_document_command(d, TKUI_CODE_UNDO, 0) == TKUI_OK);
        equals(d, source);
        CHECK(tkui_code_document_selection_count(d) == 4);
        CHECK(tkui_code_document_command(d, TKUI_CODE_REDO, 0) == TKUI_OK);
        CHECK(tkui_code_document_command(d, TKUI_CODE_UNDO, 0) == TKUI_OK);
        /* Changing the selections will discard the saved column and save the redo. */
        seed.anchor = 8;
        seed.caret = 9;
        CHECK(tkui_code_document_set_selections(d, &seed, 1) == TKUI_OK);
        selection_revision = tkui_code_document_selection_revision(d);
        tkui_test_fail_allocations_after(0);
        CHECK(tkui_code_document_command(d, TKUI_CODE_ADD_CURSOR_BELOW, 0) == TKUI_ERROR_MEMORY);
        tkui_test_reset_allocations();
        CHECK(tkui_code_document_selection_revision(d) == selection_revision);
        CHECK(tkui_code_document_selection_count(d) == 1);
        CHECK(tkui_code_document_selection(d, 0).anchor == 8);
        CHECK(tkui_code_document_command(d, TKUI_CODE_ADD_CURSOR_BELOW, 0) == TKUI_OK);
        CHECK(tkui_code_document_selection(d, 1).caret == 11);
        CHECK(tkui_code_document_selection(d, 0).anchor == 8);
        CHECK(tkui_code_document_command(d, TKUI_CODE_REDO, 0) == TKUI_OK);
        equals(d, "abcde!f\r\nx!\r\n\tё!жe\xcc\x81🌍\r\nabcde!f");
    }
    /* The TAB is rounded to the left, the combining mark is not separated. */
    CHECK(tkui_code_document_set_text(d, "ab\n\te\xcc\x81🌍\n1234567") == TKUI_OK);
    {
        tkui_code_selection seed = { 2, 2 };
        CHECK(tkui_code_document_set_selections(d, &seed, 1) == TKUI_OK);
        CHECK(tkui_code_document_command(d, TKUI_CODE_ADD_CURSOR_BELOW, 0) == TKUI_OK);
        CHECK(tkui_code_document_selection(d, 1).caret == 3);
        CHECK(tkui_code_document_command(d, TKUI_CODE_ADD_CURSOR_BELOW, 0) == TKUI_OK);
        CHECK(tkui_code_document_selection(d, 2).caret == 14);
    }
    CHECK(tkui_code_document_set_text(d, "") == TKUI_OK);
    tkui_test_fail_allocations_after(0);
    CHECK(tkui_code_document_command(d, TKUI_CODE_ADD_CURSOR_ABOVE, 0) == TKUI_OK);
    CHECK(tkui_code_document_command(d, TKUI_CODE_ADD_CURSOR_BELOW, 0) == TKUI_OK);
    tkui_test_reset_allocations();
}

/**
 * @brief Tests exiting multi-cursor mode without memory and history changes.
 * @param d Borrowing test document, not NULL; contents are replaced.
 * @return Returns nothing; errors are logged via CHECK.
 */
static void remove_secondary_cursors(tkui_code_document *d)
{
    tkui_code_selection selections[] = { { 3, 1 }, { 5, 5 }, { 8, 6 } };
    uint64_t revision, selection_revision;
    CHECK(tkui_code_document_set_text(d, "abcdefghi") == TKUI_OK);
    CHECK(tkui_code_document_set_selections(d, selections, 3) == TKUI_OK);
    CHECK(tkui_code_document_insert(d, "X", 0) == TKUI_OK);
    CHECK(tkui_code_document_command(d, TKUI_CODE_UNDO, 0) == TKUI_OK);
    revision = tkui_code_document_revision(d);
    selection_revision = tkui_code_document_selection_revision(d);
    /* Even if all memory allocations are rejected, the original reverse allocation remains. */
    tkui_test_fail_allocations_after(0);
    CHECK(tkui_code_document_command(d, TKUI_CODE_REMOVE_SECONDARY_CURSORS, 1) == TKUI_OK);
    tkui_test_reset_allocations();
    CHECK(tkui_code_document_revision(d) == revision);
    CHECK(tkui_code_document_selection_revision(d) != selection_revision);
    CHECK(tkui_code_document_selection_count(d) == 1);
    CHECK(tkui_code_document_selection(d, 0).anchor == 3);
    CHECK(tkui_code_document_selection(d, 0).caret == 1);
    selection_revision = tkui_code_document_selection_revision(d);
    CHECK(tkui_code_document_command(d, TKUI_CODE_REMOVE_SECONDARY_CURSORS, 0) == TKUI_OK);
    CHECK(tkui_code_document_selection_revision(d) == selection_revision);
    equals(d, "abcdefghi");
    CHECK(tkui_code_document_command(d, TKUI_CODE_REDO, 0) == TKUI_OK);
    equals(d, "aXdeXfXi");
    CHECK(tkui_code_document_command(d, TKUI_CODE_UNDO, 0) == TKUI_OK);
    /* Redo remembers the current single selection for the next undo. */
    CHECK(tkui_code_document_selection_count(d) == 1);
    CHECK(tkui_code_document_selection(d, 0).anchor == 3);
    CHECK(tkui_code_document_selection(d, 0).caret == 1);
    /* After exiting, the next team of carts starts a new series from the current column. */
    CHECK(tkui_code_document_set_text(d, "abcdef\nx\nabcdef") == TKUI_OK);
    selections[0].anchor = selections[0].caret = 5;
    CHECK(tkui_code_document_set_selections(d, selections, 1) == TKUI_OK);
    CHECK(tkui_code_document_command(d, TKUI_CODE_ADD_CURSOR_BELOW, 0) == TKUI_OK);
    CHECK(tkui_code_document_command(d, TKUI_CODE_REMOVE_SECONDARY_CURSORS, 0) == TKUI_OK);
    CHECK(tkui_code_document_command(d, TKUI_CODE_ADD_CURSOR_BELOW, 0) == TKUI_OK);
    CHECK(tkui_code_document_selection_count(d) == 2);
    CHECK(tkui_code_document_selection(d, 1).caret == 8);
}

/**
 * @brief Checks for undo and redo of cart movements, branching and revert on text editing.
 * @param d Borrowing test document, not NULL; text and history are replaced.
 * @return Returns nothing; errors are logged via CHECK.
 */
static void cursor_undo_redo(tkui_code_document *d)
{
    const tkui_code_selection selections[] = { { 3, 1 }, { 7, 7 } };
    uint64_t revision, selection_revision;
    size_t i;
    CHECK(tkui_code_document_set_text(d, "abcdefgh") == TKUI_OK);
    CHECK(tkui_code_document_insert(d, "X", 0) == TKUI_OK);
    CHECK(tkui_code_document_command(d, TKUI_CODE_UNDO, 0) == TKUI_OK);
    revision = tkui_code_document_revision(d);
    CHECK(tkui_code_document_set_selections(d, selections, 2) == TKUI_OK);
    CHECK(tkui_code_document_command(d, TKUI_CODE_REMOVE_SECONDARY_CURSORS, 0) == TKUI_OK);
    CHECK(tkui_code_document_command(d, TKUI_CODE_END, 0) == TKUI_OK);
    CHECK(tkui_code_document_command(d, TKUI_CODE_END, 0) == TKUI_OK);
    /* Returning through the new array and through the removal of the carts requires no memory. */
    tkui_test_fail_allocations_after(0);
    CHECK(tkui_code_document_command(d, TKUI_CODE_CURSOR_UNDO, 0) == TKUI_OK);
    CHECK(tkui_code_document_selection_count(d) == 1);
    CHECK(tkui_code_document_selection(d, 0).caret == 1);
    CHECK(tkui_code_document_command(d, TKUI_CODE_CURSOR_UNDO, 0) == TKUI_OK);
    CHECK(tkui_code_document_selection_count(d) == 2);
    CHECK(tkui_code_document_selection(d, 0).anchor == 3);
    CHECK(tkui_code_document_selection(d, 1).caret == 7);
    CHECK(tkui_code_document_command(d, TKUI_CODE_CURSOR_REDO, 0) == TKUI_OK);
    CHECK(tkui_code_document_selection_count(d) == 1);
    CHECK(tkui_code_document_selection(d, 0).anchor == 3);
    CHECK(tkui_code_document_selection(d, 0).caret == 1);
    CHECK(tkui_code_document_command(d, TKUI_CODE_CURSOR_REDO, 0) == TKUI_OK);
    CHECK(tkui_code_document_selection(d, 0).caret == 8);
    tkui_test_reset_allocations();
    CHECK(tkui_code_document_command(d, TKUI_CODE_CURSOR_UNDO, 0) == TKUI_OK);
    CHECK(tkui_code_document_command(d, TKUI_CODE_DOC_HOME, 0) == TKUI_OK);
    selection_revision = tkui_code_document_selection_revision(d);
    CHECK(tkui_code_document_command(d, TKUI_CODE_CURSOR_REDO, 0) == TKUI_OK);
    CHECK(tkui_code_document_selection_revision(d) == selection_revision);
    /* Text redo discards both parts of the cart history. */
    CHECK(tkui_code_document_command(d, TKUI_CODE_CURSOR_UNDO, 0) == TKUI_OK);
    CHECK(tkui_code_document_revision(d) == revision);
    CHECK(tkui_code_document_command(d, TKUI_CODE_REDO, 0) == TKUI_OK);
    equals(d, "Xabcdefgh");
    selection_revision = tkui_code_document_selection_revision(d);
    CHECK(tkui_code_document_command(d, TKUI_CODE_CURSOR_UNDO, 0) == TKUI_OK);
    CHECK(tkui_code_document_command(d, TKUI_CODE_CURSOR_REDO, 0) == TKUI_OK);
    CHECK(tkui_code_document_selection_revision(d) == selection_revision);
    for (i = 0; i < 35; ++i)
    {
        tkui_code_command move = i % 2 ? TKUI_CODE_RIGHT : TKUI_CODE_LEFT;
        CHECK(tkui_code_document_command(d, move, 0) == TKUI_OK);
    }
    for (i = 0; i < 32; ++i)
    {
        selection_revision = tkui_code_document_selection_revision(d);
        CHECK(tkui_code_document_command(d, TKUI_CODE_CURSOR_UNDO, 0) == TKUI_OK);
        CHECK(tkui_code_document_selection_revision(d) != selection_revision);
    }
    selection_revision = tkui_code_document_selection_revision(d);
    CHECK(tkui_code_document_command(d, TKUI_CODE_CURSOR_UNDO, 0) == TKUI_OK);
    CHECK(tkui_code_document_selection_revision(d) == selection_revision);
    for (i = 0; i < 32; ++i)
    {
        selection_revision = tkui_code_document_selection_revision(d);
        CHECK(tkui_code_document_command(d, TKUI_CODE_CURSOR_REDO, 0) == TKUI_OK);
        CHECK(tkui_code_document_selection_revision(d) != selection_revision);
    }
    selection_revision = tkui_code_document_selection_revision(d);
    CHECK(tkui_code_document_command(d, TKUI_CODE_CURSOR_REDO, 0) == TKUI_OK);
    CHECK(tkui_code_document_selection_revision(d) == selection_revision);
}

/**
 * @brief Checks for graph rearrangements, row boundaries, multiple carts, and general undo.
 * @param d Borrowing test document, not NULL; text and history are replaced.
 * @return Returns nothing; errors are logged via CHECK.
 */
static void transpose_commands(tkui_code_document *d)
{
    static const struct
    {
        const char *before;
        const char *after;
        size_t caret;
        size_t result;
    } cases[] = { { "abcd", "acbd", 2, 3 },
                  { "abcd", "abdc", 4, 4 },
                  { "abcd", "abcd", 0, 0 },
                  { "a\r\nbc", "a\r\ncb", 4, 5 },
                  { "ab\r\ncd", "ba\r\ncd", 2, 2 },
                  { "a\n", "a\n", 1, 1 },
                  { "\r\n", "\r\n", 0, 0 },
                  { "", "", 0, 0 },
                  { "e\xcc\x81😀x", "😀e\xcc\x81x", 3, 7 },
                  { "👩‍💻Ж", "Ж👩‍💻", 11, 13 },
                  { "a\tb", "\tab", 1, 2 } };

    size_t i;
    for (i = 0; i < sizeof(cases) / sizeof(cases[0]); ++i)
    {
        tkui_code_selection selection = { cases[i].caret, cases[i].caret };
        uint64_t revision;
        CHECK(tkui_code_document_set_text(d, cases[i].before) == TKUI_OK);
        CHECK(tkui_code_document_set_selections(d, &selection, 1) == TKUI_OK);
        revision = tkui_code_document_revision(d);
        CHECK(tkui_code_document_command(d, TKUI_CODE_TRANSPOSE_CHARACTERS, 1) == TKUI_OK);
        equals(d, cases[i].after);
        graphemes(d, cases[i].after);
        CHECK(tkui_code_document_selection(d, 0).caret == cases[i].result);
        CHECK(tkui_code_document_selection(d, 0).anchor == cases[i].result);
        if (!strcmp(cases[i].before, cases[i].after))
        {
            CHECK(tkui_code_document_revision(d) == revision);
        }
        else
        {
            CHECK(tkui_code_document_command(d, TKUI_CODE_UNDO, 0) == TKUI_OK);
            equals(d, cases[i].before);
            CHECK(tkui_code_document_selection(d, 0).caret == cases[i].caret);
            CHECK(tkui_code_document_command(d, TKUI_CODE_REDO, 0) == TKUI_OK);
            equals(d, cases[i].after);
        }
    }
    {
        /* The second pair intersects the first; the reverse separation remains intact. */
        tkui_code_selection selections[] = { { 1, 1 }, { 2, 2 }, { 5, 5 }, { 9, 7 } };
        CHECK(tkui_code_document_set_text(d, "abc\r\ndefghi") == TKUI_OK);
        CHECK(tkui_code_document_set_selections(d, selections, 4) == TKUI_OK);
        CHECK(tkui_code_document_command(d, TKUI_CODE_TRANSPOSE_CHARACTERS, 0) == TKUI_OK);
        equals(d, "bac\r\ndefghi");
        CHECK(tkui_code_document_selection_count(d) == 3);
        CHECK(tkui_code_document_selection(d, 2).anchor == 9);
        CHECK(tkui_code_document_selection(d, 2).caret == 7);
        CHECK(tkui_code_document_command(d, TKUI_CODE_UNDO, 0) == TKUI_OK);
        equals(d, "abc\r\ndefghi");
        CHECK(tkui_code_document_selection_count(d) == 4);
    }
    {
        tkui_code_selection selections[] = { { 1, 1 }, { 6, 6 } };
        CHECK(tkui_code_document_set_text(d, "abc\r\ndef") == TKUI_OK);
        CHECK(tkui_code_document_set_selections(d, selections, 2) == TKUI_OK);
        CHECK(tkui_code_document_command(d, TKUI_CODE_TRANSPOSE_CHARACTERS, 0) == TKUI_OK);
        equals(d, "bac\r\nedf");
        CHECK(tkui_code_document_selection(d, 0).caret == 2);
        CHECK(tkui_code_document_selection(d, 1).caret == 7);
        CHECK(tkui_code_document_command(d, TKUI_CODE_UNDO, 0) == TKUI_OK);
        equals(d, "abc\r\ndef");
    }
}

/**
 * @brief Checks the atomicity of failovers on each memory allocation.
 * @param d Borrowing test document, not NULL; text and history are replaced.
 * @return Returns nothing; checks both revisions, selections, redo, and no leaks.
 */
static void transpose_failure(tkui_code_document *d)
{
    size_t limit;
    tkui_code_selection selections[] = { { 1, 1 }, { 5, 5 } };
    CHECK(tkui_code_document_set_text(d, "abc\ndef") == TKUI_OK);
    CHECK(tkui_code_document_set_selections(d, selections, 2) == TKUI_OK);
    CHECK(tkui_code_document_insert(d, "X", 0) == TKUI_OK);
    CHECK(tkui_code_document_command(d, TKUI_CODE_UNDO, 0) == TKUI_OK);
    for (limit = 0; limit < 256; ++limit)
    {
        uint64_t revision = tkui_code_document_revision(d);
        uint64_t selection_revision = tkui_code_document_selection_revision(d);
        size_t live = tkui_test_live_allocations();
        tkui_status status;
        tkui_test_fail_allocations_after(limit);
        status = tkui_code_document_command(d, TKUI_CODE_TRANSPOSE_CHARACTERS, 0);
        tkui_test_reset_allocations();
        if (status == TKUI_OK)
        {
            break;
        }
        CHECK(status == TKUI_ERROR_MEMORY);
        equals(d, "abc\ndef");
        CHECK(tkui_test_live_allocations() == live);
        CHECK(tkui_code_document_revision(d) == revision);
        CHECK(tkui_code_document_selection_revision(d) == selection_revision);
        CHECK(tkui_code_document_selection_count(d) == 2);
        CHECK(tkui_code_document_selection(d, 0).caret == 1);
        CHECK(tkui_code_document_selection(d, 1).caret == 5);
        CHECK(tkui_code_document_command(d, TKUI_CODE_REDO, 0) == TKUI_OK);
        equals(d, "aXbc\ndXef");
        CHECK(tkui_code_document_command(d, TKUI_CODE_UNDO, 0) == TKUI_OK);
    }
    CHECK(limit < 256);
    equals(d, "bac\nedf");
    CHECK(tkui_code_document_command(d, TKUI_CODE_UNDO, 0) == TKUI_OK);
    equals(d, "abc\ndef");
}

/**
 * @brief Checks smart home, highlight direction, unicode and save history.
 * @param d Borrowed UI thread model, not NULL; ownership is retained.
 * @return Does not return anything; records navigation breaks and undo/redo.
 */
static void smart_home(tkui_code_document *d)
{
    static const struct
    {
        const char *text;
        size_t caret, content;
    } cases[] = { { "    text", 8, 4 },
                  { "\t  text", 7, 3 },
                  { "    text", 1, 4 },
                  { "\t  ", 1, 3 },
                  { "", 0, 0 },
                  { "text", 3, 0 },
                  { "  猫e\xCC\x81", sizeof("  猫e\xCC\x81") - 1, 2 },
                  { " \xCC\x81x", sizeof(" \xCC\x81x") - 1, 0 } };

    size_t i;
    for (i = 0; i < sizeof(cases) / sizeof(cases[0]); ++i)
    {
        tkui_code_selection selection = { cases[i].caret, cases[i].caret };
        uint64_t revision;
        CHECK(tkui_code_document_set_text(d, cases[i].text) == TKUI_OK);
        CHECK(tkui_code_document_set_selections(d, &selection, 1) == TKUI_OK);
        revision = tkui_code_document_revision(d);
        CHECK(tkui_code_document_command(d, TKUI_CODE_HOME, 0) == TKUI_OK);
        CHECK(tkui_code_document_selection(d, 0).caret == cases[i].content);
        CHECK(tkui_code_document_selection(d, 0).anchor == cases[i].content);
        CHECK(tkui_code_document_command(d, TKUI_CODE_HOME, 1) == TKUI_OK);
        CHECK(tkui_code_document_selection(d, 0).caret == 0);
        CHECK(tkui_code_document_selection(d, 0).anchor == cases[i].content);
        CHECK(tkui_code_document_command(d, TKUI_CODE_HOME, 1) == TKUI_OK);
        CHECK(tkui_code_document_selection(d, 0).caret == cases[i].content);
        CHECK(tkui_code_document_revision(d) == revision);
    }
    /* CRLF is not indented; each cart uses its own logical string. */
    {
        tkui_code_selection selections[] = { { 5, 5 }, { 10, 10 } };
        CHECK(tkui_code_document_set_text(d, "  abc\r\n\tde") == TKUI_OK);
        CHECK(tkui_code_document_set_selections(d, selections, 2) == TKUI_OK);
        CHECK(tkui_code_document_command(d, TKUI_CODE_HOME, 1) == TKUI_OK);
        CHECK(tkui_code_document_selection(d, 0).anchor == 5);
        CHECK(tkui_code_document_selection(d, 0).caret == 2);
        CHECK(tkui_code_document_selection(d, 1).anchor == 10);
        CHECK(tkui_code_document_selection(d, 1).caret == 8);
        CHECK(tkui_code_document_command(d, TKUI_CODE_HOME, 1) == TKUI_OK);
        CHECK(tkui_code_document_selection(d, 0).caret == 0);
        CHECK(tkui_code_document_selection(d, 1).caret == 7);
        CHECK(tkui_code_document_command(d, TKUI_CODE_HOME, 0) == TKUI_OK);
        CHECK(tkui_code_document_insert(d, "!", 0) == TKUI_OK);
        CHECK(tkui_code_document_command(d, TKUI_CODE_UNDO, 0) == TKUI_OK);
        CHECK(tkui_code_document_command(d, TKUI_CODE_HOME, 0) == TKUI_OK);
        CHECK(tkui_code_document_command(d, TKUI_CODE_REDO, 0) == TKUI_OK);
        equals(d, "  !abc\r\n\t!de");
    }
}

/**
 * @brief Checks the explicit adding and removing of language comments.
 * @param d Borrowed document, not NULL; rules at the end are discarded.
 * @return Returns nothing, checks text, selection, and revision history.
 */
static void explicit_line_comments(tkui_code_document *d)
{
    tkui_code_editing_rules rules;
    const tkui_code_selection selection = { 12, 0 };
    uint64_t revision;

    CHECK(tkui_code_editing_rules_init(&rules) == TKUI_OK);
    rules.line_comment = "--";
    CHECK(tkui_code_document_set_editing_rules(d, &rules) == TKUI_OK);
    CHECK(tkui_code_document_set_text(d, "  -- a\r\n\tb\r\nc") == TKUI_OK);
    CHECK(tkui_code_document_set_selections(d, &selection, 1) == TKUI_OK);
    CHECK(tkui_code_document_command(d, TKUI_CODE_ADD_LINE_COMMENT, 0) == TKUI_OK);
    equals(d, "  -- -- a\r\n\t-- b\r\nc");
    CHECK(tkui_code_document_selection(d, 0).anchor == 18);
    CHECK(tkui_code_document_selection(d, 0).caret == 0);
    CHECK(tkui_code_document_command(d, TKUI_CODE_REMOVE_LINE_COMMENT, 0) == TKUI_OK);
    equals(d, "  -- a\r\n\tb\r\nc");
    CHECK(tkui_code_document_command(d, TKUI_CODE_REMOVE_LINE_COMMENT, 0) == TKUI_OK);
    equals(d, "  a\r\n\tb\r\nc");
    revision = tkui_code_document_revision(d);
    CHECK(tkui_code_document_command(d, TKUI_CODE_REMOVE_LINE_COMMENT, 0) == TKUI_OK);
    CHECK(tkui_code_document_revision(d) == revision);
    CHECK(tkui_code_document_command(d, TKUI_CODE_UNDO, 0) == TKUI_OK);
    equals(d, "  -- a\r\n\tb\r\nc");
    CHECK(tkui_code_document_selection(d, 0).anchor == selection.anchor);
    CHECK(tkui_code_document_selection(d, 0).caret == selection.caret);
    CHECK(tkui_code_document_command(d, TKUI_CODE_REDO, 0) == TKUI_OK);
    equals(d, "  a\r\n\tb\r\nc");

    rules.line_comment = NULL;
    CHECK(tkui_code_document_set_editing_rules(d, &rules) == TKUI_OK);
    CHECK(tkui_code_document_command(d, TKUI_CODE_ADD_LINE_COMMENT, 0) == TKUI_ERROR_UNSUPPORTED);
    CHECK(tkui_code_document_command(d, TKUI_CODE_REMOVE_LINE_COMMENT, 0) ==
          TKUI_ERROR_UNSUPPORTED);
    CHECK(tkui_code_document_set_editing_rules(d, NULL) == TKUI_OK);
}

/**
 * @brief Checks for duplicate mixed selections with Unicode, CRLF and multiple carts.
 * @param d Borrowed modifiable document, not NULL.
 * @return Returns nothing, checks bytes, copy positions, and atomic undo.
 */
static void duplicate_selections(tkui_code_document *d)
{
    const char original[] = "ab cé def\r\nlast";
    const char expected[] = "ab cécé def\r\nab cé def\r\nlast\r\nlast";
    const tkui_code_selection mixed[] = { { 1, 1 }, { 6, 3 }, { 8, 8 }, { 13, 13 } };
    const tkui_code_selection copies[] = { { 9, 6 }, { 16, 16 }, { 23, 23 }, { 34, 34 } };
    const tkui_code_selection same_end[] = { { 0, 0 }, { 3, 5 } };
    size_t i;
    uint64_t revision, selection_revision;

    CHECK(tkui_code_document_set_text(d, original) == TKUI_OK);
    CHECK(tkui_code_document_set_selections(d, mixed, 4) == TKUI_OK);
    revision = tkui_code_document_revision(d);
    selection_revision = tkui_code_document_selection_revision(d);
    tkui_test_fail_allocations_after(3);
    CHECK(tkui_code_document_command(d, TKUI_CODE_DUPLICATE_SELECTION, 0) == TKUI_ERROR_MEMORY);
    tkui_test_reset_allocations();
    CHECK(tkui_code_document_revision(d) == revision);
    CHECK(tkui_code_document_selection_revision(d) == selection_revision);
    equals(d, original);

    CHECK(tkui_code_document_command(d, TKUI_CODE_DUPLICATE_SELECTION, 0) == TKUI_OK);
    equals(d, expected);
    CHECK(tkui_code_document_selection_count(d) == 4);
    for (i = 0; i < 4; ++i)
    {
        tkui_code_selection actual = tkui_code_document_selection(d, i);
        CHECK(actual.anchor == copies[i].anchor && actual.caret == copies[i].caret);
    }
    CHECK(tkui_code_document_command(d, TKUI_CODE_UNDO, 0) == TKUI_OK);
    equals(d, original);
    for (i = 0; i < 4; ++i)
    {
        tkui_code_selection actual = tkui_code_document_selection(d, i);
        CHECK(actual.anchor == mixed[i].anchor && actual.caret == mixed[i].caret);
    }
    CHECK(tkui_code_document_command(d, TKUI_CODE_REDO, 0) == TKUI_OK);
    equals(d, expected);

    CHECK(tkui_code_document_set_text(d, "abcde") == TKUI_OK);
    CHECK(tkui_code_document_set_selections(d, same_end, 2) == TKUI_OK);
    CHECK(tkui_code_document_command(d, TKUI_CODE_DUPLICATE_SELECTION, 0) == TKUI_OK);
    equals(d, "abcdede\nabcde");
    CHECK(tkui_code_document_selection(d, 0).anchor == 5);
    CHECK(tkui_code_document_selection(d, 0).caret == 7);
    CHECK(tkui_code_document_selection(d, 1).caret == 8);

    CHECK(tkui_code_document_set_text(d, "a\r\nb") == TKUI_OK);
    CHECK(tkui_code_document_command(d, TKUI_CODE_SELECT_ALL, 0) == TKUI_OK);
    CHECK(tkui_code_document_command(d, TKUI_CODE_DUPLICATE_SELECTION, 0) == TKUI_OK);
    equals(d, "a\r\nba\r\nb");
    CHECK(tkui_code_document_selection(d, 0).anchor == 4);
    CHECK(tkui_code_document_selection(d, 0).caret == 8);
}

/**
 * @brief Tests the reading of the Unicode segment from the cart without changing the document and selections.
 * @param d Borrowed test document, not NULL.
 * @return Returns nothing; reports violations through the check counter.
 */
static void query_word_range(tkui_code_document *d)
{
    const size_t word_end = strlen("те\xcc\x81ст");
    const size_t second_line = strlen("те\xcc\x81ст\t\r\n");
    const tkui_code_selection carets[] = { { 2, 2 }, { second_line, second_line } };
    tkui_code_selection range = { 0, 0 };
    uint64_t revision, selection_revision;
    /* At the end of a non-empty string, the last segment is returned in whole grapheme. */
    CHECK(tkui_code_document_set_text(d, "те\xcc\x81ст") == TKUI_OK);
    CHECK(tkui_code_document_word_range(d, word_end, &range) == TKUI_OK);
    CHECK(range.anchor == 0 && range.caret == word_end);
    CHECK(tkui_code_document_set_text(d, "те\xcc\x81ст\t\r\n") == TKUI_OK);
    CHECK(tkui_code_document_set_selections(d, carets, 2) == TKUI_OK);
    revision = tkui_code_document_revision(d);
    selection_revision = tkui_code_document_selection_revision(d);
    CHECK(tkui_code_document_word_range(d, 2, &range) == TKUI_OK);
    CHECK(range.anchor == 0 && range.caret == word_end);
    CHECK(tkui_code_document_word_range(d, 4, &range) == TKUI_ERROR_ARGUMENT);
    CHECK(range.anchor == 0 && range.caret == word_end);
    CHECK(tkui_code_document_word_range(d, word_end, &range) == TKUI_OK);
    CHECK(range.anchor == word_end && range.caret == word_end);
    CHECK(tkui_code_document_word_range(d, second_line, &range) == TKUI_OK);
    CHECK(range.anchor == second_line && range.caret == second_line);
    CHECK(tkui_code_document_revision(d) == revision);
    CHECK(tkui_code_document_selection_revision(d) == selection_revision);
    CHECK(tkui_code_document_selection_count(d) == 2);
}

/**
 * @brief Tests graph substitution, row and neighbor boundaries, memory refusal, and undo.
 * @param d Borrowed test model, not NULL; changes content and history.
 * @return Does not return anything, registers violations via CHECK.
 */
static void overwrite_text(tkui_code_document *d)
{
    const char *source = "ae\xCC\x81\xF0\x9F\x98\x80z\r\nqr";
    const tkui_code_selection carets[] = { { 0, 0 }, { 4, 4 }, { 13, 11 } };
    const tkui_code_selection adjacent[] = { { 0, 0 }, { 1, 1 }, { 3, 3 } };
    uint64_t revision;
    CHECK(tkui_code_document_set_text(d, source) == TKUI_OK);
    CHECK(tkui_code_document_set_selections(d, carets, 3) == TKUI_OK);
    revision = tkui_code_document_revision(d);
    CHECK(tkui_code_document_overwrite(d, "\xFF") == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_code_document_overwrite(d, "") == TKUI_OK);
    tkui_test_fail_allocations_after(0);
    CHECK(tkui_code_document_overwrite(d, "XY") == TKUI_ERROR_MEMORY);
    tkui_test_reset_allocations();
    CHECK(tkui_code_document_revision(d) == revision);
    equals(d, source);
    CHECK(tkui_code_document_overwrite(d, "XY") == TKUI_OK);
    equals(d, "XYXY\r\nXY");
    CHECK(tkui_code_document_selection_count(d) == 3);
    CHECK(tkui_code_document_command(d, TKUI_CODE_UNDO, 0) == TKUI_OK);
    equals(d, source);
    CHECK(tkui_code_document_selection(d, 2).anchor == 13);
    CHECK(tkui_code_document_selection(d, 2).caret == 11);
    CHECK(tkui_code_document_command(d, TKUI_CODE_REDO, 0) == TKUI_OK);
    equals(d, "XYXY\r\nXY");

    CHECK(tkui_code_document_set_text(d, "abc\r\nz") == TKUI_OK);
    CHECK(tkui_code_document_set_selections(d, adjacent, 3) == TKUI_OK);
    CHECK(tkui_code_document_overwrite(d, "XY") == TKUI_OK);
    equals(d, "XYXYXY\r\nz");
    CHECK(tkui_code_document_set_selections(d, adjacent, 1) == TKUI_OK);
    CHECK(tkui_code_document_overwrite(d, "\n") == TKUI_OK);
    equals(d, "\nXYXYXY\r\nz");
    CHECK(tkui_code_document_overwrite(d, "e\xCC\x81") == TKUI_OK);
    equals(d, "\ne\xCC\x81YXYXY\r\nz");
}

/**
 * @brief Checks the distribution of buffer lines, blank lines, and full insert mode.
 * @param d Borrowed test model, not NULL; changes content and history.
 * @return Does not return anything, registers violations via CHECK.
 */
static void paste_lines(tkui_code_document *d)
{
    const tkui_code_selection carets[] = { { 1, 1 }, { 4, 3 }, { 6, 6 } };
    const char *source = "ab\nc\nd";
    uint64_t revision;
    CHECK(tkui_code_document_set_text(d, source) == TKUI_OK);
    CHECK(tkui_code_document_set_selections(d, carets, 3) == TKUI_OK);
    revision = tkui_code_document_revision(d);
    CHECK(tkui_code_document_paste(d, "\xFF\n\nΩ", 1) == TKUI_ERROR_ARGUMENT);
    equals(d, source);
    tkui_test_fail_allocations_after(0);
    CHECK(tkui_code_document_paste(d, "Ж\r\n\r\nΩ\r\n", 1) == TKUI_ERROR_MEMORY);
    tkui_test_reset_allocations();
    CHECK(tkui_code_document_revision(d) == revision);
    equals(d, source);
    CHECK(tkui_code_document_paste(d, "Ж\r\n\r\nΩ\r\n", 1) == TKUI_OK);
    equals(d, "aЖb\n\ndΩ");
    CHECK(tkui_code_document_selection(d, 1).caret == 5);
    CHECK(tkui_code_document_command(d, TKUI_CODE_UNDO, 0) == TKUI_OK);
    equals(d, source);
    CHECK(tkui_code_document_selection(d, 1).anchor == 4);
    CHECK(tkui_code_document_selection(d, 1).caret == 3);
    CHECK(tkui_code_document_command(d, TKUI_CODE_REDO, 0) == TKUI_OK);
    equals(d, "aЖb\n\ndΩ");
    CHECK(tkui_code_document_command(d, TKUI_CODE_UNDO, 0) == TKUI_OK);
    CHECK(tkui_code_document_paste(d, "1\n2", 1) == TKUI_OK);
    equals(d, "a1\n2b\n1\n2\nd1\n2");
    CHECK(tkui_code_document_command(d, TKUI_CODE_UNDO, 0) == TKUI_OK);
    CHECK(tkui_code_document_paste(d, "1\n2\n3", 0) == TKUI_OK);
    equals(d, "a1\n2\n3b\n1\n2\n3\nd1\n2\n3");
    CHECK(tkui_code_document_command(d, TKUI_CODE_UNDO, 0) == TKUI_OK);
    CHECK(tkui_code_document_set_selections(d, carets, 1) == TKUI_OK);
    CHECK(tkui_code_document_paste(d, "1\r\n2\r", 1) == TKUI_OK);
    equals(d, "a1\r\n2\rb\nc\nd");
}

/**
 * @brief Tests the expansion stages and recovery of multiple directed allocations.
 * @param d Borrowed test document, not NULL; text is replaced.
 * @return Does not return anything, registers violations via CHECK.
 */
static void smart_selections(tkui_code_document *d)
{
    const tkui_code_selection initial[] = { { 4, 3 }, { 14, 14 } };
    CHECK(tkui_code_document_set_text(d, "  alpha  \r\n  beta\r\n") == TKUI_OK);
    CHECK(tkui_code_document_set_selections(d, initial, 2) == TKUI_OK);
    uint64_t revision = tkui_code_document_revision(d);
    CHECK(tkui_code_document_command(d, TKUI_CODE_EXPAND_SELECTION, 0) == TKUI_OK);
    CHECK(tkui_code_document_selection(d, 0).anchor == 7);
    CHECK(tkui_code_document_selection(d, 0).caret == 2);
    CHECK(tkui_code_document_selection(d, 1).anchor == 13);
    CHECK(tkui_code_document_selection(d, 1).caret == 17);
    CHECK(tkui_code_document_command(d, TKUI_CODE_EXPAND_SELECTION, 0) == TKUI_OK);
    CHECK(tkui_code_document_selection(d, 0).anchor == 9);
    CHECK(tkui_code_document_selection(d, 0).caret == 0);
    CHECK(tkui_code_document_command(d, TKUI_CODE_SHRINK_SELECTION, 0) == TKUI_OK);
    CHECK(tkui_code_document_selection(d, 0).anchor == 7);
    CHECK(tkui_code_document_command(d, TKUI_CODE_SHRINK_SELECTION, 0) == TKUI_OK);
    CHECK(tkui_code_document_selection(d, 0).anchor == 4);
    CHECK(tkui_code_document_selection(d, 0).caret == 3);
    CHECK(tkui_code_document_selection(d, 1).caret == 14);
    CHECK(tkui_code_document_command(d, TKUI_CODE_SHRINK_SELECTION, 0) == TKUI_OK);
    CHECK(tkui_code_document_selection_count(d) == 2);
    CHECK(tkui_code_document_revision(d) == revision);
    {
        const tkui_code_selection word = { 3, 4 };
        CHECK(tkui_code_document_set_text(d, " \xcc\x81x y") == TKUI_OK);
        CHECK(tkui_code_document_set_selections(d, &word, 1) == TKUI_OK);
        CHECK(tkui_code_document_command(d, TKUI_CODE_EXPAND_SELECTION, 0) == TKUI_OK);
        CHECK(tkui_code_document_selection(d, 0).anchor == 3);
        CHECK(tkui_code_document_selection(d, 0).caret == 6);
    }
}

/**
 * @brief Runs document checks, including reading the Unicode segment at the cart.
 * @return Zero for success, one for contract breach.
 */
int main(void)
{
    tkui_code_document *d = NULL;
    CHECK(tkui_code_document_create("", &d) == TKUI_OK);
    if (d)
    {
        commands(d);
        smart_home(d);
        block_indent(d);
        indent_stops(d);
        navigation_and_cut(d);
        large_document(d);
        random_edits(d);
        atomic_failure(d);
        utf16_positions(d);
        batch_edits(d);
        batch_boundaries(d);
        editing_rules(d);
        configured_comments(d);
        explicit_line_comments(d);
        duplicate_selections(d);
        delete_words(d);
        word_parts(d);
        query_word_range(d);
        delete_lines(d);
        delete_to_line_edges(d);
        delete_failure(d);
        occurrence_selections(d);
        occurrence_failure(d);
        move_occurrence(d);
        final_newlines(d);
        line_commands(d);
        line_command_failure(d);
        join_line_commands(d);
        join_line_failure(d);
        line_end_cursors(d);
        vertical_cursors(d);
        remove_secondary_cursors(d);
        cursor_undo_redo(d);
        smart_selections(d);
        transpose_commands(d);
        transpose_failure(d);
        overwrite_text(d);
        paste_lines(d);
        reorder_line_commands(d);
        reorder_line_matrix(d);
        reorder_line_failure(d);
        trim_whitespace_commands(d);
        trim_whitespace_failure(d);
        eol_commands(d);
        indentation_commands(d);
        indentation_widths(d);
        indentation_failure(d);
        sort_line_commands(d);
        sort_line_failure(d, TKUI_CODE_SORT_LINES_ASCENDING);
        sort_line_failure(d, TKUI_CODE_REVERSE_LINES);
        reverse_line_boundaries(d);
        duplicate_line_commands(d);
        sort_line_failure(d, TKUI_CODE_DELETE_DUPLICATE_LINES);
        tkui_code_document_destroy(d);
    }
    CHECK(tkui_test_live_allocations() == 0);
    return failures ? 1 : 0;
}
