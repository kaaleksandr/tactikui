/** @file test_sort.c @brief Index sorting stability, end results and cancellation. */
#include <tactik/core/tkui_sort.h>
#include "../tkui_test_hooks.h"
#include <stdio.h>
#include <string.h>
#include <limits.h>
static int failures;

/** @brief The base values are not changed; fail_at specifies the number of failed comparisons. */
typedef struct fixture
{
    const int *values;
    int calls, fail_at;
} fixture;

/**
 * @brief Considers the error independently of NDEBUG.
 * @param condition Nonzero on success.
 * @param line The string of the condition to be tested.
 * @return Returns nothing; on error increases failures.
 */
static void check(int condition, int line)
{
    if (!condition)
    {
        fprintf(stderr, "core sort: %d\n", line);
        ++failures;
    }
}

#define CHECK(value) check((value) != 0, __LINE__)

/**
 * @brief Compares baseline values, intentionally returning extremely symbolic results.
 * @param context Borrowed fixture, not NULL.
 * @param left First value index checked.
 * @param right Verified second value index.
 * @param result Mandatory exit; fails to write.
 * @return OK or VALIDATION on the specified call number.
 */
static tkui_status compare(void *context, int left, int right, int *result)
{
    fixture *data = (fixture *)context;
    ++data->calls;
    if (data->calls == data->fail_at)
    {
        return TKUI_ERROR_VALIDATION;
    }
    *result = data->values[left] < data->values[right]
                  ? INT_MIN
                  : (data->values[left] > data->values[right] ? INT_MAX : 0);
    return TKUI_OK;
}

/**
 * @brief Checks the entire order and integrity of the rearrangement, including equal keys.
 * @param entries Replace count indexes, not NULL.
 * @param values Default values, not NULL.
 * @param count Number of elements 0..257.
 * @param descending A non-zero value indicates the reverse order of the key.
 * @return Returns nothing; equal keys must follow the source indexes.
 */
static void verify(const int *entries, const int *values, int count, int descending)
{
    int index, seen[257] = { 0 };
    for (index = 0; index < count; ++index)
    {
        CHECK(entries[index] >= 0 && entries[index] < count);
        if (entries[index] < 0 || entries[index] >= count)
        {
            return;
        }
        CHECK(!seen[entries[index]]);
        seen[entries[index]] = 1;
        if (index)
        {
            int left = entries[index - 1], right = entries[index];
            CHECK(descending ? values[left] >= values[right] : values[left] <= values[right]);
            CHECK(values[left] != values[right] || left < right);
        }
    }
}

/**
 * @brief Retrieves sizes, duplicate keys, directions, and unorderly source indexes.
 * @return Returns nothing; sorting works on forbidden allocations.
 */
static void ordering(void)
{
    int count, direction, pattern;
    for (pattern = 0; pattern < 4; ++pattern)
    {
        for (count = 0; count <= 257; ++count)
        {
            int values[257], entries[257], original[257], index;
            for (index = 0; index < count; ++index)
            {
                values[index] =
                    pattern == 0
                        ? 1
                        : (pattern == 1 ? index
                                        : (pattern == 2 ? count - index : (index * 37) % 13));
            }
            memcpy(original, values, (size_t)count * sizeof(*values));
            for (direction = 0; direction < 2; ++direction)
            {
                fixture data = { values, 0, -1 };
                for (index = 0; index < count; ++index)
                {
                    entries[index] = count - index - 1;
                }
                tkui_test_fail_allocations_after(0);
                CHECK(tkui_core_sort_indices(entries,
                                             count,
                                             compare,
                                             &data,
                                             direction ? TKUI_LIST_VIEW_SORT_DESCENDING
                                                       : TKUI_LIST_VIEW_SORT_ASCENDING) == TKUI_OK);
                tkui_test_reset_allocations();
                verify(entries, values, count, direction);
                CHECK(!memcmp(original, values, (size_t)count * sizeof(*values)));
                CHECK(count > 1 || !data.calls);
                /* The rough upper limit distinguishes O(n log n) from the quadratic bypass. */
                CHECK(data.calls <= count * 32);
            }
        }
    }
}

/**
 * @brief Checks for immediate termination of comparisons on each possible failure.
 * @return Returns nothing; the error does not require memory release and retains values.
 */
static void cancellation(void)
{
    const int values[] = { 4, 1, 3, 1, 9, 0, 5, 2 };
    int entries[8], index, fail, calls;
    fixture data = { values, 0, -1 };
    for (index = 0; index < 8; ++index)
    {
        entries[index] = index;
    }
    CHECK(tkui_core_sort_indices(entries, 8, compare, &data, TKUI_LIST_VIEW_SORT_ASCENDING) ==
          TKUI_OK);
    calls = data.calls;
    for (fail = 1; fail <= calls; ++fail)
    {
        data.calls = 0;
        data.fail_at = fail;
        for (index = 0; index < 8; ++index)
        {
            entries[index] = index;
        }
        CHECK(tkui_core_sort_indices(entries, 8, compare, &data, TKUI_LIST_VIEW_SORT_ASCENDING) ==
              TKUI_ERROR_VALIDATION);
        CHECK(data.calls == fail);
    }
    data.calls = 0;
    CHECK(tkui_core_sort_indices(NULL, 0, compare, &data, TKUI_LIST_VIEW_SORT_ASCENDING) ==
          TKUI_OK);
    CHECK(tkui_core_sort_indices(NULL, 1, compare, &data, TKUI_LIST_VIEW_SORT_ASCENDING) ==
          TKUI_ERROR_ARGUMENT);
    CHECK(tkui_core_sort_indices(entries, -1, compare, &data, TKUI_LIST_VIEW_SORT_ASCENDING) ==
          TKUI_ERROR_ARGUMENT);
    CHECK(tkui_core_sort_indices(entries, 8, NULL, &data, TKUI_LIST_VIEW_SORT_ASCENDING) ==
          TKUI_ERROR_ARGUMENT);
    CHECK(tkui_core_sort_indices(entries, 8, compare, &data, TKUI_LIST_VIEW_SORT_NONE) ==
          TKUI_ERROR_ARGUMENT);
    CHECK(!data.calls);
}

/**
 * @brief Performs independent algorithm checks without sorting windows and allocations.
 * @return Zero on success, otherwise one; checks for leaks.
 */
int main(void)
{
    size_t baseline = tkui_test_live_allocations();
    ordering();
    cancellation();
    CHECK(tkui_test_live_allocations() == baseline);
    return failures ? 1 : 0;
}
