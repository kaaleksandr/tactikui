/** @file test_slider_model.c @brief UTF-8 hash, OOM and independent oracle bindings. */
#include <tactik/core/tkui_slider_model.h>
#include "../tkui_test_hooks.h"
#include <limits.h>
#include <stdio.h>
#include <string.h>

static int failures;

/**
 * @brief Record a failed check even when NDEBUG is defined.
 * @param condition Nonzero on success.
 * @param expression Borrowed expression; not NULL.
 * @param line The source string for the check.
 * @return Returns nothing; writes diagnostics and increases failures when error.
 */
static void check(int condition, const char *expression, int line)
{
    if (!condition)
    {
        ++failures;
        fprintf(stderr, "%d: %s\n", line, expression);
    }
}

/** @brief Calculates the tested expression once. */
#define CHECK(expression) check((expression) != 0, #expression, __LINE__)

/**
 * @brief Checks for string copies, NULL normalization, idempotent set, and every allocator failure.
 * @return Returns nothing; live allocations are returned to the baseline.
 */
static void ownership(void)
{
    char original[] = "Alpha";
    const tkui_slider_tick_utf8 initial[] = { { -10, original }, { 10, NULL } };
    const tkui_slider_tick_utf8 target[] = { { INT_MIN, "\xd0\x96\xf0\x9f\x9a\x80" },
                                             { 0, NULL },
                                             { INT_MAX, "Omega" } };
    tkui_slider_tick_utf8 invalid[] = { { 1, "valid" }, { 0, "\xc0\xaf" } };
    tkui_slider_model model;
    tkui_slider_tick_utf8 *previous;
    uint64_t revision;
    size_t live = tkui_test_live_allocations();
    int attempt, succeeded = 0;
    tkui_core_slider_model_init(&model);
    CHECK(!model.count && !model.ticks && model.revision == 1);
    CHECK(tkui_core_slider_model_set_ticks(&model, initial, 2) == TKUI_OK);
    CHECK(model.count == 2 && model.ticks[0].label != original && !model.ticks[1].label[0]);
    original[0] = 'B';
    CHECK(!strcmp(model.ticks[0].label, "Alpha"));
    previous = model.ticks;
    revision = model.revision;
    tkui_test_fail_allocations_after(0);
    CHECK(tkui_core_slider_model_set_ticks(&model, model.ticks, model.count) == TKUI_OK);
    CHECK(tkui_core_slider_model_set_ticks(&model, invalid, 2) == TKUI_ERROR_ARGUMENT);
    invalid[1].value = 2;
    CHECK(tkui_core_slider_model_set_ticks(&model, invalid, 2) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_core_slider_model_set_ticks(&model, NULL, 1) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_core_slider_model_set_ticks(&model, NULL, -1) == TKUI_ERROR_ARGUMENT);
    tkui_test_reset_allocations();
    CHECK(model.ticks == previous && model.revision == revision && model.count == 2);
    for (attempt = 0; attempt < 16 && !succeeded; ++attempt)
    {
        size_t owned = tkui_test_live_allocations();
        tkui_status status;
        tkui_test_fail_allocations_after(attempt);
        status = tkui_core_slider_model_set_ticks(&model, target, 3);
        tkui_test_reset_allocations();
        if (status == TKUI_OK)
        {
            succeeded = 1;
        }
        else
        {
            CHECK(status == TKUI_ERROR_MEMORY && tkui_test_live_allocations() == owned);
            CHECK(model.ticks == previous && model.revision == revision && model.count == 2);
            CHECK(!strcmp(model.ticks[0].label, "Alpha") && !model.ticks[1].label[0]);
        }
    }
    CHECK(succeeded && model.count == 3 && model.revision == revision + 1);
    CHECK(!strcmp(model.ticks[0].label, target[0].label));
    CHECK(tkui_core_slider_model_set_ticks(&model, model.ticks + 2, 1) == TKUI_OK);
    CHECK(model.count == 1 && !strcmp(model.ticks[0].label, "Omega"));
    {
        /* The entry caption can be part of the old string, released only after the copy. */
        tkui_slider_tick_utf8 alias = { 5, model.ticks[0].label + 1 };
        CHECK(tkui_core_slider_model_set_ticks(&model, &alias, 1) == TKUI_OK);
        CHECK(!strcmp(model.ticks[0].label, "mega"));
    }
    tkui_test_fail_allocations_after(0);
    CHECK(tkui_core_slider_model_set_ticks(&model, NULL, 0) == TKUI_OK);
    tkui_test_reset_allocations();
    CHECK(!model.ticks && !model.count && tkui_test_live_allocations() == live);
    tkui_core_slider_model_dispose(&model);
    tkui_core_slider_model_dispose(&model);
    tkui_core_slider_model_dispose(NULL);
    CHECK(!model.revision && tkui_test_live_allocations() == live);
}

/**
 * @brief Linearly selects the nearest or neighboring marker as an independent oracle.
 * @param ticks Borrowed sorted count array of marks; NULL allowed at count=0.
 * @param count The non-negative length of the array.
 * @param minimum Lower inclusion limit.
 * @param maximum Upper inclusive limit, not less than minimum.
 * @param value Arbitrary baseline.
 * @param direction Zero for the nearest, positive/negative for the neighbouring mark.
 * @return A limited value or a selected mark, a tie is allowed in favour of the lower.
 */
static int reference(const tkui_slider_tick_utf8 *ticks,
                     int count,
                     int minimum,
                     int maximum,
                     int value,
                     int direction)
{
    int index, selected, found = 0;
    uint64_t distance = UINT64_MAX;
    if (value < minimum)
    {
        value = minimum;
    }
    if (value > maximum)
    {
        value = maximum;
    }
    selected = value;
    for (index = 0; index < count; ++index)
    {
        int candidate = ticks[index].value;
        int64_t delta = (int64_t)candidate - value;
        uint64_t next = (uint64_t)(delta < 0 ? -delta : delta);
        if (candidate < minimum || candidate > maximum || (direction > 0 && candidate <= value) ||
            (direction < 0 && candidate >= value))
        {
            continue;
        }
        if (!found || next < distance)
        {
            found = 1;
            selected = candidate;
            distance = next;
        }
    }
    return selected;
}

/**
 * @brief Conciliates binary search, range and snapping of user bookmarks with linear oracle.
 * @return Returns nothing; the list contains values outside some ranges.
 */
static void custom(void)
{
    const tkui_slider_tick_utf8 ticks[] = {
        { -100, NULL }, { -10, "left" }, { 0, NULL }, { 10, NULL }, { 100, "right" }
    };
    tkui_slider_model model = { 0 };
    int low, high, value;
    CHECK(tkui_core_slider_model_set_ticks(&model, ticks, 5) == TKUI_OK);
    for (value = -120; value <= 120; ++value)
    {
        int index = 0;
        while (index < 5 && ticks[index].value < value)
        {
            ++index;
        }
        CHECK(tkui_core_slider_model_lower_bound(&model, value) == index);
    }
    for (low = -120; low <= 120; low += 20)
    {
        for (high = low; high <= 120; high += 20)
        {
            int first, end, expected_first = 0, expected_end = 0;
            while (expected_first < 5 && ticks[expected_first].value < low)
            {
                ++expected_first;
            }
            while (expected_end < 5 && ticks[expected_end].value <= high)
            {
                ++expected_end;
            }
            tkui_core_slider_model_bounds(&model, low, high, &first, &end);
            CHECK(first == expected_first && end == expected_end);
            for (value = -130; value <= 130; value += 3)
            {
                CHECK(tkui_core_slider_model_snap(&model, low, high, value, 0, 1) ==
                      reference(ticks, 5, low, high, value, 0));
                CHECK(tkui_core_slider_model_adjacent(&model, low, high, value, 0, 1) ==
                      reference(ticks, 5, low, high, value, 1));
                CHECK(tkui_core_slider_model_adjacent(&model, low, high, value, 0, -1) ==
                      reference(ticks, 5, low, high, value, -1));
            }
        }
    }
    tkui_core_slider_model_dispose(&model);
}

/**
 * @brief Compares the regular scale and added upper limit with the explicit checklist.
 * @return Returns nothing; the entire int range is checked without listing its values.
 */
static void regular(void)
{
    int low, span, interval, value;
    for (low = -40; low <= 0; low += 7)
    {
        for (span = 0; span <= 80; span += 11)
        {
            for (interval = 1; interval <= 19; interval += 3)
            {
                tkui_slider_tick_utf8 marks[82];
                int count = 0, mark;
                for (mark = low; mark < low + span; mark += interval)
                {
                    marks[count++].value = mark;
                }
                marks[count++].value = low + span;
                for (value = low - 10; value <= low + span + 10; ++value)
                {
                    CHECK(tkui_core_slider_model_snap(NULL, low, low + span, value, interval, 1) ==
                          reference(marks, count, low, low + span, value, 0));
                    CHECK(tkui_core_slider_model_adjacent(
                              NULL, low, low + span, value, interval, 1) ==
                          reference(marks, count, low, low + span, value, 1));
                    CHECK(tkui_core_slider_model_adjacent(
                              NULL, low, low + span, value, interval, -1) ==
                          reference(marks, count, low, low + span, value, -1));
                }
            }
        }
    }
    {
        const tkui_slider_tick_utf8 marks[] = {
            { INT_MIN, NULL }, { -1, NULL }, { INT_MAX - 1, NULL }, { INT_MAX, NULL }
        };
        const int values[] = { INT_MIN, INT_MIN + 1, -2, -1, 0, INT_MAX - 2, INT_MAX - 1, INT_MAX };
        size_t index;
        for (index = 0; index < sizeof(values) / sizeof(values[0]); ++index)
        {
            CHECK(tkui_core_slider_model_snap(NULL, INT_MIN, INT_MAX, values[index], INT_MAX, 1) ==
                  reference(marks, 4, INT_MIN, INT_MAX, values[index], 0));
            CHECK(tkui_core_slider_model_adjacent(
                      NULL, INT_MIN, INT_MAX, values[index], INT_MAX, 1) ==
                  reference(marks, 4, INT_MIN, INT_MAX, values[index], 1));
            CHECK(tkui_core_slider_model_adjacent(
                      NULL, INT_MIN, INT_MAX, values[index], INT_MAX, -1) ==
                  reference(marks, 4, INT_MIN, INT_MAX, values[index], -1));
        }
    }
    CHECK(tkui_core_slider_model_snap(NULL, -5, 5, 100, 10, 0) == 5);
    CHECK(tkui_core_slider_model_snap(NULL, -5, 5, 1, 0, 1) == 1);
    CHECK(tkui_core_slider_model_snap(NULL, 5, -5, 17, 10, 1) == 17);
    CHECK(tkui_core_slider_model_adjacent(NULL, -5, 5, 1, 10, 0) == 1);
    CHECK(tkui_core_slider_model_adjacent(NULL, -5, 5, 1, 0, 1) == 1);
    CHECK(tkui_core_slider_model_lower_bound(NULL, INT_MIN) == 0);
}

/**
 * @brief Tests the portable model without window system resources and memory leaks.
 * @return 0 on success, otherwise 1; all custom models are released before return.
 */
int main(void)
{
    size_t live = tkui_test_live_allocations();
    ownership();
    custom();
    regular();
    CHECK(tkui_test_live_allocations() == live);
    return failures ? 1 : 0;
}
