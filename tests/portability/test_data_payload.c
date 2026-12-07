/** @file test_data_payload.c @brief Ownership, Unicode, atomicity, and data transfer package references. */
#include "../../src/core/tkui_data_payload.h"
#include "../tkui_test_hooks.h"
#include <limits.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

/** @brief The number of violations independent of NDEBUG. */
static int failures;

/** @brief Cyrillic, additional plane and combining into one independent expected string. */
static const char unicode_text[] = "\xd0\x96\xf0\x9f\x9a\x80"
                                   "e\xcc\x81";

/**
 * @brief Logs a condition violation with a description and a row number.
 * @param condition Nonzero on success.
 * @param expression Borrowed checked expression, not NULL.
 * @param line A positive test line number.
 * @return No return value. Increments failures if the assertion fails.
 */
static void check(int condition, const char *expression, int line)
{
    if (!condition)
    {
        fprintf(stderr, "Data payload %d: %s\n", line, expression);
        ++failures;
    }
}

/** @brief Checks the expression exactly once, including Release. */
#define CHECK(expression) check((expression) != 0, #expression, __LINE__)

/**
 * @brief Forms the expected code units without using the tested converter.
 * @param text Required output minimum of six wchar_t, does not overlap with other data.
 * @return Returns nothing; wchar_t=2 gets a pair of UTF-16, wchar_t=4 gets one scalar.
 */
static void expected_wide(wchar_t text[6])
{
    int position = 0;
    text[position++] = (wchar_t)0x0416;
    if (sizeof(wchar_t) == 2)
    {
        text[position++] = (wchar_t)0xd83d;
        text[position++] = (wchar_t)0xde80;
    }
    else
    {
        text[position++] = (wchar_t)0x1f680;
    }
    text[position++] = L'e';
    text[position++] = (wchar_t)0x0301;
    text[position] = 0;
}

/**
 * @brief Prepares borrowed records with inconsistent indexes and boundary ID.
 * @param classic Mandatory release of three classic records.
 * @param utf8 Requires independent output of three UTF-8 records.
 * @param unicode Borrowing the expected wide string, lives longer than the records.
 * @return Returns nothing; texts and metadata remain with the caller or static fixture.
 */
static void source_items(tkui_drag_item classic[3],
                         tkui_drag_item_utf8 utf8[3],
                         const wchar_t *unicode)
{
    static const int indices[3] = { 12, -1, INT_MAX };
    static const tkui_list_view_item_id ids[3] = { 37, 0, UINT64_MAX };
    const char *texts[3] = { unicode_text, "", "last" };
    const wchar_t *wide[3] = { unicode, L"", L"last" };
    int index;
    for (index = 0; index < 3; ++index)
    {
        classic[index].text = wide[index];
        classic[index].index = indices[index];
        classic[index].item_id = ids[index];
        utf8[index].text = texts[index];
        utf8[index].index = indices[index];
        utf8[index].item_id = ids[index];
    }
}

/**
 * @brief Checks the ABI-independent meaning of the entire packet and selects primary by position.
 * @param payload The borrowed live packet or NULL for the fault being diagnosed.
 * @param primary The expected position of the parent element is 0..2, not the value of the source index.
 * @return Does not return anything; read does not allocate memory or change references.
 */
static void verify(const tkui_data_payload *payload, int primary)
{
    tkui_drag_item classic[3];
    tkui_drag_item_utf8 utf8[3];
    wchar_t unicode[6];
    int index;
    CHECK(payload && payload->items && payload->items_utf8);
    if (!payload || !payload->items || !payload->items_utf8)
    {
        return;
    }
    CHECK(payload->count == 3 && payload->primary == primary && payload->references > 0);
    if (payload->count != 3)
    {
        return;
    }
    expected_wide(unicode);
    source_items(classic, utf8, unicode);
    for (index = 0; index < 3; ++index)
    {
        CHECK(payload->items[index].text && payload->items_utf8[index].text);
        if (payload->items[index].text && payload->items_utf8[index].text)
        {
            CHECK(!wcscmp(payload->items[index].text, classic[index].text));
            CHECK(!strcmp(payload->items_utf8[index].text, utf8[index].text));
        }
        CHECK(payload->items[index].index == classic[index].index);
        CHECK(payload->items_utf8[index].index == utf8[index].index);
        CHECK(payload->items[index].item_id == classic[index].item_id);
        CHECK(payload->items_utf8[index].item_id == utf8[index].item_id);
    }
}

/**
 * @brief Checks for complete copying of both ABIs after source modification and release.
 * @return Returns nothing; for each ABI and each primary item, it frees up all resources.
 */
static void ownership(void)
{
    int direction, primary;
    for (direction = 0; direction < 2; ++direction)
    {
        for (primary = 0; primary < 3; ++primary)
        {
            tkui_drag_item *classic = (tkui_drag_item *)calloc(3, sizeof(*classic));
            tkui_drag_item_utf8 *utf8 = (tkui_drag_item_utf8 *)calloc(3, sizeof(*utf8));
            tkui_data_payload *payload = NULL;
            char *text_copies[3] = { NULL, NULL, NULL };
            wchar_t *wide_copies[3] = { NULL, NULL, NULL };
            wchar_t unicode[6];
            size_t baseline = tkui_test_live_allocations();
            int index, valid = classic != NULL && utf8 != NULL;
            CHECK(valid);
            if (valid)
            {
                expected_wide(unicode);
                source_items(classic, utf8, unicode);
                for (index = 0; index < 3; ++index)
                {
                    size_t bytes = strlen(utf8[index].text) + 1;
                    size_t wide_bytes = (wcslen(classic[index].text) + 1) * sizeof(wchar_t);
                    text_copies[index] = (char *)malloc(bytes);
                    wide_copies[index] = (wchar_t *)malloc(wide_bytes);
                    CHECK(text_copies[index] && wide_copies[index]);
                    if (!text_copies[index] || !wide_copies[index])
                    {
                        valid = 0;
                        break;
                    }
                    memcpy(text_copies[index], utf8[index].text, bytes);
                    memcpy(wide_copies[index], classic[index].text, wide_bytes);
                    utf8[index].text = text_copies[index];
                    classic[index].text = wide_copies[index];
                }
            }
            if (valid)
            {
                tkui_status status = direction
                                         ? tkui_data_payload_create_utf8(utf8, 3, primary, &payload)
                                         : tkui_data_payload_create(classic, 3, primary, &payload);
                CHECK(status == TKUI_OK && payload && payload->references == 1);
                if (payload)
                {
                    CHECK(payload->items != classic && payload->items_utf8 != utf8);
                    for (index = 0; index < 3; ++index)
                    {
                        CHECK(payload->items[index].text != classic[index].text);
                        CHECK(payload->items_utf8[index].text != utf8[index].text);
                    }
                }
                text_copies[0][0] = 'X';
                wide_copies[0][0] = L'X';
                memset(classic, 0, sizeof(*classic) * 3);
                memset(utf8, 0, sizeof(*utf8) * 3);
            }
            for (index = 0; index < 3; ++index)
            {
                free(text_copies[index]);
                free(wide_copies[index]);
            }
            free(classic);
            free(utf8);
            if (payload)
            {
                /* Sanitizer will detect borrowing of text or array after it is released. */
                verify(payload, primary);
                tkui_data_payload_release(payload);
            }
            CHECK(tkui_test_live_allocations() == baseline);
        }
    }
}

/**
 * @brief Retrieves all own OOM copies, including aliases of the old result entries.
 * @return Returns nothing; the error saves the old package, all its lines, and the number of references.
 */
static void allocation_failures(void)
{
    int direction;
    for (direction = 0; direction < 2; ++direction)
    {
        tkui_drag_item classic[3];
        tkui_drag_item_utf8 utf8[3];
        tkui_data_payload *original = NULL, *result;
        tkui_drag_item *old_items;
        tkui_drag_item_utf8 *old_utf8;
        const char *old_text;
        const wchar_t *old_wide;
        wchar_t unicode[6];
        size_t baseline = tkui_test_live_allocations(), owned, attempt;
        expected_wide(unicode);
        source_items(classic, utf8, unicode);
        CHECK(tkui_data_payload_create_utf8(utf8, 3, 2, &original) == TKUI_OK);
        if (!original)
        {
            continue;
        }
        old_items = original->items;
        old_utf8 = original->items_utf8;
        old_text = old_utf8[0].text;
        old_wide = old_items[0].text;
        result = original;
        owned = tkui_test_live_allocations();
        for (attempt = 0; attempt < 128; ++attempt)
        {
            tkui_status status;
            tkui_test_fail_allocations_after(attempt);
            status = direction ? tkui_data_payload_create_utf8(original->items_utf8, 3, 2, &result)
                               : tkui_data_payload_create(original->items, 3, 2, &result);
            tkui_test_reset_allocations();
            if (status == TKUI_OK)
            {
                break;
            }
            CHECK(status == TKUI_ERROR_MEMORY && result == original);
            CHECK(original->references == 1 && original->items == old_items);
            CHECK(original->items_utf8 == old_utf8 && old_utf8[0].text == old_text);
            CHECK(old_items[0].text == old_wide && tkui_test_live_allocations() == owned);
            verify(original, 2);
        }
        CHECK(attempt > 0 && attempt < 128 && result != original);
        if (result != original)
        {
            CHECK(result->references == 1 && result->items != old_items &&
                  result->items_utf8 != old_utf8);
            CHECK(result->items[0].text != old_wide && result->items_utf8[0].text != old_text);
            verify(original, 2);
            tkui_data_payload_release(original);
            original = NULL;
            verify(result, 2);
            tkui_data_payload_release(result);
        }
        tkui_data_payload_release(original);
        CHECK(tkui_test_live_allocations() == baseline);
    }
}

/**
 * @brief Checks for structure errors and late incorrect Unicode before any allocation.
 * @return Returns nothing; a non-zero old result is not changed on each failure.
 */
static void invalid_arguments(void)
{
    static const char *invalid_utf8[] = { "\xc0\xaf", "\xed\xa0\x80", "\xf4\x90\x80\x80",
                                          "\xe2\x82", "\x80",         "\xff" };
    tkui_drag_item classic[3], before_classic[3];
    tkui_drag_item_utf8 utf8[3], before_utf8[3];
    tkui_data_payload *original = NULL, *result;
    wchar_t unicode[6];
    wchar_t high[] = { (wchar_t)0xd800, 0 };
    wchar_t low[] = { (wchar_t)0xdc00, 0 };
    wchar_t wrong_pair[] = { (wchar_t)0xd800, L'X', 0 };
    wchar_t scalar_overflow[] = { (wchar_t)0x110000, 0 };
    wchar_t negative[] = { (wchar_t)-1, 0 };
    const wchar_t *invalid_wide[5] = { high, low, wrong_pair, scalar_overflow, negative };
    size_t baseline = tkui_test_live_allocations(), owned, index;
    int wide_count = sizeof(wchar_t) == 4 ? 5 : 3;
    expected_wide(unicode);
    source_items(classic, utf8, unicode);
    CHECK(tkui_data_payload_create(classic, 3, 1, &original) == TKUI_OK);
    if (!original)
    {
        return;
    }
    result = original;
    owned = tkui_test_live_allocations();
    memcpy(before_classic, classic, sizeof(classic));
    memcpy(before_utf8, utf8, sizeof(utf8));
    tkui_test_fail_allocations_after(0);
    CHECK(tkui_data_payload_create(NULL, 3, 1, &result) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_data_payload_create_utf8(NULL, 3, 1, &result) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_data_payload_create(classic, 0, 0, &result) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_data_payload_create_utf8(utf8, -1, 0, &result) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_data_payload_create(classic, 3, -1, &result) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_data_payload_create_utf8(utf8, 3, 3, &result) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_data_payload_create(classic, 3, INT_MAX, &result) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_data_payload_create_utf8(utf8, 3, INT_MIN, &result) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_data_payload_create(classic, 3, 1, NULL) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_data_payload_create_utf8(utf8, 3, 1, NULL) == TKUI_ERROR_ARGUMENT);
    if ((size_t)INT_MAX > SIZE_MAX / sizeof(*classic) || (size_t)INT_MAX > SIZE_MAX / sizeof(*utf8))
    {
        /* Only x86 rejects the unrepresented array before reading INT_MAX records. In x64 such a count
         * requires a real input array and is not substituted here. */
        CHECK(tkui_data_payload_create(classic, INT_MAX, 0, &result) == TKUI_ERROR_ARGUMENT);
        CHECK(tkui_data_payload_create_utf8(utf8, INT_MAX, 0, &result) == TKUI_ERROR_ARGUMENT);
    }
    CHECK(result == original && tkui_test_live_allocations() == owned);
    CHECK(!memcmp(classic, before_classic, sizeof(classic)));
    CHECK(!memcmp(utf8, before_utf8, sizeof(utf8)));
    for (index = 0; index < sizeof(invalid_utf8) / sizeof(invalid_utf8[0]); ++index)
    {
        utf8[2].text = invalid_utf8[index];
        memcpy(before_utf8, utf8, sizeof(utf8));
        CHECK(tkui_data_payload_create_utf8(utf8, 3, 1, &result) == TKUI_ERROR_ARGUMENT);
        CHECK(result == original && tkui_test_live_allocations() == owned);
        CHECK(!memcmp(utf8, before_utf8, sizeof(utf8)));
    }
    utf8[2].text = NULL;
    CHECK(tkui_data_payload_create_utf8(utf8, 3, 1, &result) == TKUI_ERROR_ARGUMENT);
    CHECK(result == original && tkui_test_live_allocations() == owned);
    for (index = 0; index < (size_t)wide_count; ++index)
    {
        classic[2].text = invalid_wide[index];
        memcpy(before_classic, classic, sizeof(classic));
        CHECK(tkui_data_payload_create(classic, 3, 1, &result) == TKUI_ERROR_ARGUMENT);
        CHECK(result == original && tkui_test_live_allocations() == owned);
        CHECK(!memcmp(classic, before_classic, sizeof(classic)));
    }
    classic[2].text = NULL;
    CHECK(tkui_data_payload_create(classic, 3, 1, &result) == TKUI_ERROR_ARGUMENT);
    CHECK(result == original && tkui_test_live_allocations() == owned);
    verify(original, 1);
    tkui_test_reset_allocations();
    tkui_data_payload_release(original);
    CHECK(tkui_test_live_allocations() == baseline);
}

/** @brief Independent events hold a packet after the session master reference is broken. */
typedef struct nested_case
{
    tkui_data_payload *session;
    tkui_event outer;
    tkui_event_utf8 inner;
    int called;
} nested_case;

/**
 * @brief Simulates a nested delivery that cancels the session while reading two ABIs.
 * @param payload The packet under the external callback reference is not NULL.
 * @param context A live local context with a session primary reference, not NULL.
 * @return Returns nothing; the internal reference is released before the external callback.
 */
static void cancel_from_nested(tkui_data_payload *payload, nested_case *context)
{
    CHECK(tkui_data_payload_retain(payload));
    CHECK(payload->references == 3);
    tkui_data_payload_release(context->session);
    context->session = NULL;
    ++context->called;
    CHECK(payload->references == 2);
    CHECK(context->outer.text == context->outer.drag_items[payload->primary].text);
    CHECK(context->inner.text == context->inner.drag_items[payload->primary].text);
    CHECK(!wcscmp(context->outer.text, L"last") && !strcmp(context->inner.text, "last"));
    verify(payload, 2);
    tkui_data_payload_release(payload);
}

/**
 * @brief Checks for retention in nested callbacks, cancellation and counter overflow of links.
 * @return Returns nothing; the last reference releases the packet after reading both events.
 */
static void reference_lifetime(void)
{
    tkui_drag_item classic[3];
    tkui_drag_item_utf8 utf8[3];
    tkui_data_payload *payload = NULL;
    nested_case context = { 0 };
    wchar_t unicode[6];
    size_t baseline = tkui_test_live_allocations(), owned;
    expected_wide(unicode);
    source_items(classic, utf8, unicode);
    CHECK(tkui_data_payload_create_utf8(utf8, 3, 2, &payload) == TKUI_OK);
    if (!payload)
    {
        return;
    }
    owned = tkui_test_live_allocations();
    context.session = payload;
    context.outer.drag_items = payload->items;
    context.outer.drag_item_count = payload->count;
    context.outer.text = payload->items[payload->primary].text;
    context.inner.drag_items = payload->items_utf8;
    context.inner.drag_item_count = payload->count;
    context.inner.text = payload->items_utf8[payload->primary].text;
    tkui_test_fail_allocations_after(0);
    CHECK(!tkui_data_payload_retain(NULL));
    tkui_data_payload_release(NULL);
    CHECK(tkui_data_payload_retain(payload) && payload->references == 2);
    cancel_from_nested(payload, &context);
    CHECK(context.called == 1 && !context.session && payload->references == 1);
    CHECK(context.outer.drag_item_count == 3 && context.inner.drag_item_count == 3);
    CHECK(context.outer.drag_items[2].item_id == UINT64_MAX &&
          context.inner.drag_items[2].item_id == UINT64_MAX);
    CHECK(!strcmp(context.inner.text, "last") && !wcscmp(context.outer.text, L"last"));
    /* Only the test sets the boundary counters; the production caller does not change the fields. */
    payload->references = 0;
    CHECK(!tkui_data_payload_retain(payload) && !payload->references);
    tkui_data_payload_release(payload);
    CHECK(!payload->references && tkui_test_live_allocations() == owned);
    payload->references = SIZE_MAX;
    CHECK(!tkui_data_payload_retain(payload) && payload->references == SIZE_MAX);
    payload->references = SIZE_MAX - 1;
    CHECK(tkui_data_payload_retain(payload) && payload->references == SIZE_MAX);
    CHECK(!tkui_data_payload_retain(payload) && payload->references == SIZE_MAX);
    tkui_data_payload_release(payload);
    CHECK(payload->references == SIZE_MAX - 1 && tkui_test_live_allocations() == owned);
    payload->references = 1;
    verify(payload, 2);
    tkui_data_payload_release(payload);
    tkui_test_reset_allocations();
    CHECK(tkui_test_live_allocations() == baseline);
}

/**
 * @brief Runs headless C99 packet inspection with a checked common allocator.
 * @return Zero on success, one on violation of ownership/Unicode/atomicity/references.
 */
int main(void)
{
    size_t baseline = tkui_test_live_allocations();
    ownership();
    allocation_failures();
    invalid_arguments();
    reference_lifetime();
    CHECK(tkui_test_live_allocations() == baseline);
    return failures ? 1 : 0;
}
