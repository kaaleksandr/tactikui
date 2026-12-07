/** @file test_combo_search.c @brief Unicode, timeout and loop search ComboBox. */
#include <tactik/core/tkui_combo_search.h>
#include <tactik/core/tkui_list_model.h>
#include "../tkui_test_hooks.h"
#include <stdio.h>
#include <string.h>
#include <limits.h>

static int failures;

/**
 * @brief Record a failed check even when NDEBUG is defined.
 * @param condition Nonzero on success.
 * @param expression Borrowed diagnostic string; not NULL.
 * @param line Source line number of the check.
 * @return Returns nothing; on error increases failures.
 */
static void check(int condition, const char *expression, int line)
{
    if (!condition)
    {
        ++failures;
        fprintf(stderr, "%d: %s\n", line, expression);
    }
}

/** @brief Calculates the tested expression exactly once. */
#define CHECK(expression) check((expression) != 0, #expression, __LINE__)

/**
 * @brief Reads the first cell of the list regardless of the visual order of the columns.
 * @param context Borrowed list model, not NULL.
 * @param index Verified string index; line 1 is intentionally unavailable to the provider.
 * @return Borrowed UTF-8 or NULL to skip line 1.
 */
static const char *list_text(const void *context, int index)
{
    return index == 1 ? NULL
                      : tkui_core_list_model_cell((const tkui_list_model *)context, index, 0);
}

/**
 * @brief Tests the common adapter on the ListView model and fails the incorrect source.
 * @return Returns nothing; strings are released, the search does not allocate memory.
 */
static void list_source(void)
{
    tkui_list_model model = { 0 };
    tkui_prefix_source source;
    tkui_prefix_search search = { 0 }, previous;
    int order[] = { 1, 0 };
    CHECK(tkui_core_list_model_add_column(&model, "Name", 80, TKUI_TEXT_LEFT) == TKUI_OK);
    CHECK(tkui_core_list_model_add_column(&model, "Status", 80, TKUI_TEXT_LEFT) == TKUI_OK);
    CHECK(tkui_core_list_model_insert(&model, 0, "Жук", NULL) == TKUI_OK);
    CHECK(tkui_core_list_model_insert(&model, 1, "Жасмин", NULL) == TKUI_OK);
    CHECK(tkui_core_list_model_insert(&model, 2, "жара", NULL) == TKUI_OK);
    CHECK(tkui_core_list_model_insert(&model, 3, "𐐀test", NULL) == TKUI_OK);
    CHECK(tkui_core_list_model_order(&model, order, 2) == TKUI_OK);
    source.context = &model;
    source.text = list_text;
    source.count = model.count;
    source.revision = model.revision;
    tkui_test_fail_allocations_after(0);
    CHECK(tkui_core_prefix_search_character(&search, &source, -1, 0x436, 0) == 0);
    CHECK(tkui_core_prefix_search_character(&search, &source, 0, 0x410, 1) == 2);
    CHECK(search.length == 2);
    CHECK(tkui_core_prefix_search_character(&search, &source, 2, 0x416, 2) == 0);
    CHECK(search.length == 1);
    CHECK(tkui_core_prefix_search_character(&search, &source, 0, 0x436, 3) == 2);
    tkui_core_prefix_search_reset(&search);
    CHECK(tkui_core_prefix_search_character(&search, &source, -1, 0x10428, 4) == 3);
    previous = search;
    source.count = -1;
    CHECK(tkui_core_prefix_search_character(&search, &source, -1, 'a', 5) == -1);
    source.count = model.count;
    source.text = NULL;
    CHECK(tkui_core_prefix_search_character(&search, &source, -1, 'a', 5) == -1);
    CHECK(tkui_core_prefix_search_character(&search, NULL, -1, 'a', 5) == -1);
    CHECK(memcmp(&previous, &search, sizeof(search)) == 0);
    source.text = list_text;
    CHECK(tkui_core_prefix_search_character(NULL, &source, -1, 'a', 5) == -1);
    /* The generation change starts a new prefix, even if the clock has not moved. */
    ++source.revision;
    CHECK(tkui_core_prefix_search_character(&search, &source, 3, 0x436, 4) == 0);
    CHECK(search.length == 1);
    source.count = 0;
    CHECK(tkui_core_prefix_search_character(&search, &source, -1, 'a', 5) == -1);
    tkui_core_prefix_search_reset(NULL);
    tkui_test_reset_allocations();
    tkui_core_list_model_dispose(&model);
}

/** @brief External search responses and snapshot of last query without storing model strings. */
typedef struct query_fixture
{
    int calls, result, fail_call, start;
    tkui_prefix_search prefix;
} query_fixture;

/**
 * @brief Remembers the request and simulates a long prefix missing or callback error.
 * @param context Borrowed query_fixture, not NULL.
 * @param search Non-empty prefix, not NULL; copied for verification.
 * @param start Verified initial index.
 * @param result Required output of the specified index; long prefix not found.
 * @return MEMORY on the given call, otherwise OK; no allocations.
 */
static tkui_status query_callback(void *context,
                                  const tkui_prefix_search *search,
                                  int start,
                                  int *result)
{
    query_fixture *fixture = (query_fixture *)context;
    ++fixture->calls;
    fixture->prefix = *search;
    fixture->start = start;
    *result = search->length > 1 ? -1 : fixture->result;
    return fixture->calls == fixture->fail_call ? TKUI_ERROR_MEMORY : TKUI_OK;
}

/**
 * @brief Checks callback, first/retry rollback and INT_MAX limits without strings.
 * @return Does not return anything; the search does not allocate memory and does not retain context.
 */
static void query_source(void)
{
    query_fixture fixture = { 0 };
    tkui_prefix_query query = { &fixture, query_callback, INT_MAX, 1 };
    tkui_prefix_search search = { 0 }, previous;
    int result, calls;
    fixture.result = INT_MAX - 1;
    tkui_test_fail_allocations_after(0);
    CHECK(tkui_core_prefix_search_query(&search, &query, INT_MAX - 1, 'A', 10, &result) == TKUI_OK);
    CHECK(result == INT_MAX - 1 && fixture.calls == 1 && fixture.start == 0);
    CHECK(search.length == 1 && search.prefix[0] == 'a');
    previous = search;
    fixture.fail_call = fixture.calls + 1;
    CHECK(tkui_core_prefix_search_query(&search, &query, result, 'A', 11, &result) ==
          TKUI_ERROR_MEMORY);
    CHECK(result == -1 && !memcmp(&search, &previous, sizeof(search)));
    fixture.fail_call = fixture.calls + 2;
    CHECK(tkui_core_prefix_search_query(&search, &query, INT_MAX - 1, 'A', 11, &result) ==
          TKUI_ERROR_MEMORY);
    CHECK(result == -1 && !memcmp(&search, &previous, sizeof(search)));
    fixture.fail_call = 0;
    CHECK(tkui_core_prefix_search_query(&search, &query, INT_MAX - 1, 'A', 11, &result) == TKUI_OK);
    CHECK(fixture.start == 0 && search.length == 1);
    fixture.result = INT_MAX;
    previous = search;
    CHECK(tkui_core_prefix_search_query(&search, &query, -1, 'B', 2000, &result) ==
          TKUI_ERROR_ARGUMENT);
    CHECK(result == -1 && !memcmp(&search, &previous, sizeof(search)));
    fixture.result = -2;
    CHECK(tkui_core_prefix_search_query(&search, &query, -1, 'B', 2000, &result) ==
          TKUI_ERROR_ARGUMENT);
    CHECK(!memcmp(&search, &previous, sizeof(search)));
    fixture.result = 0;
    ++query.revision;
    CHECK(tkui_core_prefix_search_query(&search, &query, -1, 0x10400, 11, &result) == TKUI_OK);
    CHECK(search.length == 1 && search.prefix[0] == 0x10428);
    previous = search;
    calls = fixture.calls;
    CHECK(tkui_core_prefix_search_query(&search, &query, -1, 0xd800, 12, &result) == TKUI_OK);
    CHECK(result == -1 && fixture.calls == calls && !memcmp(&search, &previous, sizeof(search)));
    query.count = 0;
    CHECK(tkui_core_prefix_search_query(&search, &query, -1, 'a', 12, &result) == TKUI_OK);
    CHECK(result == -1 && fixture.calls == calls);
    previous = search;
    CHECK(tkui_core_prefix_search_query(&search, &query, 0, 'a', 12, &result) ==
          TKUI_ERROR_ARGUMENT);
    CHECK(tkui_core_prefix_search_query(&search, NULL, -1, 'a', 12, &result) ==
          TKUI_ERROR_ARGUMENT);
    CHECK(tkui_core_prefix_search_query(&search, &query, -1, 'a', 12, NULL) == TKUI_ERROR_ARGUMENT);
    CHECK(!memcmp(&search, &previous, sizeof(search)) && fixture.calls == calls);
    tkui_test_reset_allocations();
}

/**
 * @brief Checks prefix, callbacks, timeout and model change without search allocations.
 * @return Zero on success, otherwise one; own rows are freed.
 */
int main(void)
{
    size_t baseline = tkui_test_live_allocations();
    tkui_combo_model model = { 0 };
    tkui_combo_search search = { 0 }, previous;
    int index;
    const char *labels[] = { "Alpha", "Alpine", "Beta",   "Bravo",  "&Alpha", "Жук",
                             "жара",  "𐐀test",  "Straße", "éclair", "" };
    query_source();
    for (index = 0; index < (int)(sizeof(labels) / sizeof(labels[0])); ++index)
    {
        CHECK(tkui_core_combo_model_insert(&model, index, labels[index], NULL) == TKUI_OK);
    }
    tkui_test_fail_allocations_after(0);
    CHECK(tkui_core_combo_search_character(&search, &model, -1, 'a', 10) == 0);
    CHECK(tkui_core_combo_search_character(&search, &model, 0, 'L', 20) == 0);
    CHECK(tkui_core_combo_search_character(&search, &model, 0, 'p', 30) == 0);
    CHECK(tkui_core_combo_search_character(&search, &model, 0, 'i', 40) == 1);
    CHECK(search.length == 4);
    /* Failed long prefix starts searching for the last character after current. */
    CHECK(tkui_core_combo_search_character(&search, &model, 1, 'b', 50) == 2);
    CHECK(tkui_core_combo_search_character(&search, &model, 2, 'B', 60) == 3);
    CHECK(tkui_core_combo_search_character(&search, &model, 3, 'b', 70) == 2);
    CHECK(search.length == 1);
    CHECK(tkui_core_combo_search_character(&search, &model, 2, 'r', 1070) == 3);
    CHECK(search.length == 2);
    CHECK(tkui_core_combo_search_character(&search, &model, 3, 'a', 2071) == 0);
    CHECK(search.length == 1);
    CHECK(tkui_core_combo_search_character(&search, &model, 0, 'a', 5) == 1);
    tkui_core_combo_search_reset(&search);
    CHECK(tkui_core_combo_search_character(&search, &model, -1, 0x436, 0) == 5);
    CHECK(tkui_core_combo_search_character(&search, &model, 5, 0x416, 1) == 6);
    tkui_core_combo_search_reset(&search);
    CHECK(tkui_core_combo_search_character(&search, &model, -1, 0x10428, 0) == 7);
    tkui_core_combo_search_reset(&search);
    CHECK(tkui_core_combo_search_character(&search, &model, -1, '&', 0) == 4);
    tkui_core_combo_search_reset(&search);
    CHECK(tkui_core_combo_search_character(&search, &model, -1, 0xc9, 0) == 9);
    tkui_core_combo_search_reset(&search);
    CHECK(tkui_core_combo_search_character(&search, &model, -1, 'e', 0) == -1);
    previous = search;
    CHECK(tkui_core_combo_search_character(&search, &model, 0, ' ', 4) == -1);
    CHECK(tkui_core_combo_search_character(&search, &model, 0, 0xd800, 4) == -1);
    CHECK(tkui_core_combo_search_character(&search, &model, 0, 0x110000, 4) == -1);
    CHECK(tkui_core_combo_search_character(&search, &model, 0, 0x7f, 4) == -1);
    CHECK(tkui_core_combo_search_character(&search, &model, 100, 'a', 4) == -1);
    CHECK(!memcmp(&previous, &search, sizeof(search)));
    CHECK(tkui_core_combo_search_character(NULL, &model, 0, 'a', 4) == -1);
    CHECK(tkui_core_combo_search_character(&search, NULL, 0, 'a', 4) == -1);
    tkui_test_reset_allocations();
    tkui_core_combo_search_reset(&search);
    CHECK(tkui_core_combo_search_character(&search, &model, -1, 'a', 0) == 0);
    CHECK(tkui_core_combo_model_set_text(&model, 0, "Lime") == TKUI_OK);
    CHECK(tkui_core_combo_search_character(&search, &model, 0, 'l', 1) == 0);
    CHECK(search.length == 1);
    /* Buffer fill does not read after the caption and is cleared before the next character. */
    {
        char long_label[70];
        memset(long_label, 'x', sizeof(long_label) - 1);
        long_label[sizeof(long_label) - 1] = 0;
        CHECK(tkui_core_combo_model_set_text(&model, 0, long_label) == TKUI_OK);
        tkui_core_combo_search_reset(&search);
        for (index = 0; index < 63; ++index)
        {
            CHECK(tkui_core_combo_search_character(&search, &model, 0, 'x', 5) == 0);
        }
        CHECK(search.length == 63);
        CHECK(tkui_core_combo_search_character(&search, &model, 0, 'x', 5) == 0);
        CHECK(search.length == 1);
    }
    tkui_core_combo_model_dispose(&model);
    CHECK(tkui_core_combo_search_character(&search, &model, -1, 'a', 6) == -1);
    tkui_core_combo_search_reset(NULL);
    list_source();
    CHECK(tkui_test_live_allocations() == baseline);
    return failures ? 1 : 0;
}
