/** @file test_data_drag_core.c @brief Threshold, generations, and ownership of the non-OS port session. */
#include "../../src/core/tkui_data_drag.h"
#include "../tkui_test_hooks.h"
#include <limits.h>
#include <stdio.h>
#include <string.h>

/** @brief The number of violations independent of NDEBUG. */
static int failures;

/**
 * @brief Logs a violation with an expression and a source string.
 * @param condition Nonzero on success.
 * @param expression The borrowed string of the checked expression, not NULL.
 * @param line A positive test line number.
 * @return No return value. Increments failures if the assertion fails.
 */
static void check(int condition, const char *expression, int line)
{
    if (!condition)
    {
        fprintf(stderr, "Data drag core %d: %s\n", line, expression);
        ++failures;
    }
}

/** @brief Calculates the expression exactly once, including Release. */
#define CHECK(expression) check((expression) != 0, #expression, __LINE__)

/**
 * @brief Creates a real independent package with a primary different from the source index.
 * @return The own reference or NULL when breaking the creation; must be released or passed to attach.
 */
static tkui_data_payload *make_payload(void)
{
    tkui_drag_item_utf8 items[2] = { { "first", 12, 37 },
                                     { "\xd0\x96\xf0\x9f\x9a\x80", -7, UINT64_MAX } };
    tkui_data_payload *payload = NULL;
    CHECK(tkui_data_payload_create_utf8(items, 2, 1, &payload) == TKUI_OK);
    return payload;
}

/**
 * @brief Compares all meaning fields without dependence on padding structure.
 * @param first The borrowed first snapshot is not NULL.
 * @param second Borrowing second snapshot, not NULL.
 * @return One on equal, otherwise zero; references and memory remain unchanged.
 */
static int same_state(const tkui_data_drag_state *first, const tkui_data_drag_state *second)
{
    return first->source_id == second->source_id && first->target_id == second->target_id &&
           first->item_id == second->item_id && first->origin.x == second->origin.x &&
           first->origin.y == second->origin.y && first->point.x == second->point.x &&
           first->point.y == second->point.y && first->index == second->index &&
           first->active == second->active && first->accepted == second->accepted &&
           first->notifying == second->notifying && first->serial == second->serial &&
           first->payload == second->payload;
}

/**
 * @brief Checks for cancellation during package preparation and for the transmission of exactly one link during attach.
 * @return Returns nothing; the late packet belongs to the caller until successful attach.
 */
static void reservation_and_ownership(void)
{
    tkui_data_drag_state state = { 0 }, snapshot = { 0 }, before;
    tkui_data_drag_point origin = { 71, -29 };
    tkui_data_payload *payload;
    uint64_t token, next;
    size_t baseline = tkui_test_live_allocations(), owned;
    tkui_test_fail_allocations_after(0);
    token = tkui_data_drag_arm(&state, UINT64_MAX, INT_MIN, origin);
    CHECK(token && state.serial == token && state.source_id == UINT64_MAX);
    CHECK(state.index == INT_MIN && !state.target_id && !state.item_id);
    CHECK(!state.active && !state.accepted && !state.notifying && !state.payload);
    CHECK(state.origin.x == origin.x && state.origin.y == origin.y && state.point.x == origin.x &&
          state.point.y == origin.y);
    before = state;
    CHECK(!tkui_data_drag_arm(&state, 43, 0, origin) && same_state(&state, &before));
    /* The external source can unreservation before returning the prepared strings. */
    CHECK(tkui_data_drag_detach(&state, &snapshot));
    CHECK(same_state(&snapshot, &before));
    CHECK(!state.source_id && !state.payload && !state.active && state.serial != token);
    tkui_test_reset_allocations();
    payload = make_payload();
    if (!payload)
    {
        return;
    }
    owned = tkui_test_live_allocations();
    before = state;
    tkui_test_fail_allocations_after(0);
    CHECK(!tkui_data_drag_attach(&state, token, payload));
    CHECK(same_state(&state, &before) && payload->references == 1);
    CHECK(tkui_data_payload_retain(payload) && payload->references == 2);
    next = tkui_data_drag_arm(&state, 43, -7, origin);
    CHECK(next && next != token);
    CHECK(tkui_data_drag_attach(&state, next, payload));
    CHECK(state.payload == payload && payload->references == 2);
    CHECK(state.item_id == UINT64_MAX && state.index == -7);
    /* The caller retains the second reference; attach did not increase the counter and accepted only the first. */
    tkui_data_payload_release(payload);
    CHECK(state.payload->references == 1 && tkui_test_live_allocations() == owned);
    before = state;
    CHECK(!tkui_data_drag_attach(&state, next, payload));
    CHECK(same_state(&state, &before) && payload->references == 1);
    CHECK(tkui_data_drag_detach(&state, &snapshot));
    CHECK(same_state(&snapshot, &before) && snapshot.payload == payload);
    CHECK(!state.payload && !state.source_id && !state.target_id && !state.item_id);
    CHECK(!state.active && !state.accepted && !state.index && state.serial != next);
    CHECK(payload->references == 1 && !strcmp(payload->items_utf8[0].text, "first"));
    tkui_data_payload_release(snapshot.payload);
    tkui_test_reset_allocations();
    CHECK(tkui_test_live_allocations() == baseline);
}

/** @brief Explicit threshold inputs/expectations, including differences wider than signed int32. */
typedef struct threshold_case
{
    tkui_data_drag_point origin, point;
    uint32_t width, height;
    int starts;
} threshold_case;

/**
 * @brief Checks the open boundaries separately by axes and the uniqueness of the start transition.
 * @return Returns nothing; the expected results are set by the table, not by the copy of the algorithm.
 */
static void thresholds(void)
{
    static const threshold_case cases[] = {
        { { 100, -50 }, { 100, -50 }, 3, 11, 0 },
        { { 100, -50 }, { 102, -40 }, 3, 11, 0 },
        { { 100, -50 }, { 98, -60 }, 3, 11, 0 },
        { { 100, -50 }, { 103, -50 }, 3, 11, 1 },
        { { 100, -50 }, { 97, -50 }, 3, 11, 1 },
        { { 100, -50 }, { 100, -39 }, 3, 11, 1 },
        { { 100, -50 }, { 100, -61 }, 3, 11, 1 },
        { { 100, -50 }, { 100, -46 }, 3, 11, 0 },
        { { 100, -50 }, { 104, -50 }, 3, 11, 1 },
        { { 0, 0 }, { 1, 0 }, 1, UINT32_MAX, 1 },
        { { 0, 0 }, { 0, -1 }, UINT32_MAX, 1, 1 },
        { { INT32_MIN, INT32_MIN }, { INT32_MAX - 1, INT32_MAX - 1 }, UINT32_MAX, UINT32_MAX, 0 },
        { { INT32_MIN, INT32_MIN }, { INT32_MAX, INT32_MAX - 1 }, UINT32_MAX, UINT32_MAX, 1 },
        { { INT32_MIN, INT32_MIN }, { INT32_MAX - 1, INT32_MAX }, UINT32_MAX, UINT32_MAX, 1 },
        { { INT32_MAX, INT32_MAX }, { INT32_MIN + 1, INT32_MIN + 1 }, UINT32_MAX, UINT32_MAX, 0 },
        { { INT32_MAX, INT32_MAX }, { INT32_MIN, INT32_MIN + 1 }, UINT32_MAX, UINT32_MAX, 1 },
        { { INT32_MAX, INT32_MAX }, { INT32_MIN + 1, INT32_MIN }, UINT32_MAX, UINT32_MAX, 1 },
        { { INT32_MIN, 0 }, { INT32_MAX, 0 }, UINT32_MAX - 1, 1, 1 },
        { { INT32_MAX, 0 }, { INT32_MIN, 0 }, UINT32_MAX - 1, 1, 1 },
        { { INT32_MAX, INT32_MIN }, { INT32_MIN, INT32_MAX }, 0, UINT32_MAX, 0 },
        { { INT32_MAX, INT32_MIN }, { INT32_MIN, INT32_MAX }, UINT32_MAX, 0, 0 }
    };
    size_t index;
    for (index = 0; index < sizeof(cases) / sizeof(cases[0]); ++index)
    {
        const threshold_case *item = &cases[index];
        tkui_data_drag_state state = { 0 }, before, snapshot = { 0 };
        tkui_data_payload *payload = make_payload();
        uint64_t token;
        size_t owned = tkui_test_live_allocations();
        if (!payload)
        {
            continue;
        }
        tkui_test_fail_allocations_after(0);
        token = tkui_data_drag_arm(&state, 11, -7, item->origin);
        CHECK(token && tkui_data_drag_attach(&state, token, payload));
        state.accepted = 1;
        before = state;
        CHECK(tkui_data_drag_start(&state, token, item->point, item->width, item->height) ==
              item->starts);
        if (!item->starts)
        {
            CHECK(same_state(&state, &before));
        }
        else
        {
            CHECK(state.active && !state.accepted && state.payload == payload);
            CHECK(state.point.x == item->point.x && state.point.y == item->point.y);
            CHECK(state.serial == token && state.origin.x == item->origin.x &&
                  state.origin.y == item->origin.y);
            /* Repeating the movement of an already active session does not override the STARTING and the ACCEPT. */
            state.accepted = 1;
            before = state;
            CHECK(!tkui_data_drag_start(&state, token, item->origin, 1, 1));
            CHECK(same_state(&state, &before));
        }
        CHECK(payload->references == 1 && tkui_test_live_allocations() == owned);
        CHECK(tkui_data_drag_detach(&state, &snapshot));
        CHECK(snapshot.active == item->starts && snapshot.payload == payload);
        tkui_data_payload_release(snapshot.payload);
        tkui_test_reset_allocations();
    }
}

/**
 * @brief Tests normal drop before drag starts without losing the snapshot of the original click.
 * @return Nothing returned; the backend can continue the normal click for snapshot.active=0.
 */
static void ordinary_click(void)
{
    tkui_data_drag_state state = { 0 }, snapshot = { 0 };
    tkui_data_drag_point origin = { -81, 17 }, nearby = { -80, 18 };
    tkui_data_payload *payload = make_payload();
    uint64_t token;
    size_t owned = tkui_test_live_allocations();
    if (!payload)
    {
        return;
    }
    tkui_test_fail_allocations_after(0);
    token = tkui_data_drag_arm(&state, 19, -7, origin);
    CHECK(token && tkui_data_drag_attach(&state, token, payload));
    CHECK(!tkui_data_drag_start(&state, token, nearby, 4, 8));
    CHECK(tkui_data_drag_detach(&state, &snapshot));
    CHECK(snapshot.source_id == 19 && snapshot.index == -7 && !snapshot.active);
    CHECK(snapshot.origin.x == origin.x && snapshot.origin.y == origin.y);
    CHECK(snapshot.point.x == origin.x && snapshot.point.y == origin.y);
    CHECK(snapshot.payload == payload && payload->references == 1);
    CHECK(!state.active && !state.source_id && !state.payload && state.serial != token);
    CHECK(tkui_test_live_allocations() == owned);
    tkui_data_payload_release(snapshot.payload);
    tkui_test_reset_allocations();
}

/**
 * @brief Imitates an inline finish during a callback of a disconnected session.
 * @param live A live empty record with notifying=1, not NULL.
 * @param outer An independent external snapshot with its own payload reference, not NULL.
 * @return Returns nothing; preserves the external guard and the availability of its strings.
 */
static void nested_finish(tkui_data_drag_state *live, const tkui_data_drag_state *outer)
{
    tkui_data_drag_state inner = { 0 }, before;
    uint64_t serial = live->serial;
    ++live->notifying;
    CHECK(live->notifying == 2);
    CHECK(tkui_data_drag_detach(live, &inner));
    CHECK(inner.notifying == 2 && !inner.payload && !inner.source_id);
    CHECK(live->notifying == 2 && live->serial != serial);
    before = *live;
    CHECK(!tkui_data_drag_arm(live, 73, 0, outer->point) && same_state(live, &before));
    CHECK(tkui_data_payload_retain(outer->payload) && outer->payload->references == 2);
    CHECK(!strcmp(outer->payload->items_utf8[0].text, "first"));
    tkui_data_payload_release(outer->payload);
    CHECK(outer->payload->references == 1);
    --live->notifying;
    CHECK(live->notifying == 1);
}

/**
 * @brief Checks detach to callbacks, embedded guard, and protection of new session from old token.
 * @return Returns nothing; both independent packets are released after their callbacks.
 */
static void callback_reentry(void)
{
    tkui_data_drag_state state = { 0 }, outer = { 0 }, current = { 0 }, before;
    tkui_data_drag_point origin = { 0, 0 }, moved = { 4, 8 };
    size_t baseline = tkui_test_live_allocations(), owned;
    tkui_data_payload *first = make_payload(), *second = make_payload();
    uint64_t token, next;
    if (!first || !second)
    {
        tkui_data_payload_release(first);
        tkui_data_payload_release(second);
        return;
    }
    owned = tkui_test_live_allocations();
    tkui_test_fail_allocations_after(0);
    token = tkui_data_drag_arm(&state, 17, -7, origin);
    CHECK(token && tkui_data_drag_attach(&state, token, first));
    CHECK(tkui_data_drag_start(&state, token, moved, 4, 8));
    state.target_id = 29;
    state.accepted = 1;
    state.notifying = 1;
    before = state;
    CHECK(tkui_data_drag_detach(&state, &outer));
    CHECK(same_state(&outer, &before));
    CHECK(!state.source_id && !state.target_id && !state.payload && !state.active);
    CHECK(!state.accepted && state.notifying == 1 && state.serial != token);
    before = state;
    CHECK(!tkui_data_drag_arm(&state, 73, 0, moved) && same_state(&state, &before));
    nested_finish(&state, &outer);
    --state.notifying;
    CHECK(!state.notifying && outer.notifying == 1 && outer.payload == first);
    /* After the external callback is completed, the new session is allowed; the old token does not change it. */
    next = tkui_data_drag_arm(&state, 73, INT_MAX, moved);
    CHECK(next && next != token && tkui_data_drag_attach(&state, next, second));
    before = state;
    CHECK(!tkui_data_drag_attach(&state, token, first));
    CHECK(!tkui_data_drag_start(&state, token, origin, 1, 1));
    CHECK(same_state(&state, &before) && first->references == 1 && second->references == 1);
    CHECK(tkui_test_live_allocations() == owned);
    tkui_data_payload_release(outer.payload);
    CHECK(state.payload == second && !strcmp(second->items_utf8[0].text, "first"));
    CHECK(tkui_data_drag_detach(&state, &current) && current.payload == second);
    tkui_data_payload_release(current.payload);
    tkui_test_reset_allocations();
    CHECK(tkui_test_live_allocations() == baseline);
}

/**
 * @brief Checks for invalid arguments, busy records, and the invariance of the detach output.
 * @return Returns nothing; a rejected attach never takes the caller reference.
 */
static void invalid_arguments(void)
{
    tkui_data_drag_state state = { 0 }, before, output, saved_output;
    tkui_data_drag_point origin = { INT32_MIN, INT32_MAX };
    tkui_data_payload *payload = make_payload();
    tkui_data_payload invalid;
    uint64_t token;
    int index;
    size_t baseline = tkui_test_live_allocations();
    if (!payload)
    {
        return;
    }
    memset(&output, 0x5a, sizeof(output));
    saved_output = output;
    tkui_test_fail_allocations_after(0);
    CHECK(!tkui_data_drag_arm(NULL, 1, 0, origin));
    CHECK(!tkui_data_drag_attach(NULL, 1, payload));
    CHECK(!tkui_data_drag_start(NULL, 1, origin, 1, 1));
    CHECK(!tkui_data_drag_detach(NULL, &output));
    CHECK(!memcmp(&output, &saved_output, sizeof(output)));
    before = state;
    CHECK(!tkui_data_drag_arm(&state, 0, 0, origin) && same_state(&state, &before));
    CHECK(!tkui_data_drag_detach(&state, NULL) && same_state(&state, &before));
    CHECK(!tkui_data_drag_detach(&state, &state) && same_state(&state, &before));
    for (index = 0; index < 5; ++index)
    {
        memset(&state, 0, sizeof(state));
        if (index == 0)
        {
            state.source_id = 3;
        }
        else if (index == 1)
        {
            state.target_id = 5;
        }
        else if (index == 2)
        {
            state.active = 1;
        }
        else if (index == 3)
        {
            state.payload = payload;
        }
        else
        {
            state.notifying = 1;
        }
        before = state;
        CHECK(!tkui_data_drag_arm(&state, 7, 0, origin) && same_state(&state, &before));
    }
    memset(&state, 0, sizeof(state));
    token = tkui_data_drag_arm(&state, 7, INT_MAX, origin);
    CHECK(token);
    before = state;
    CHECK(!tkui_data_drag_attach(&state, 0, payload));
    CHECK(!tkui_data_drag_attach(&state, token + 1, payload));
    CHECK(!tkui_data_drag_attach(&state, token, NULL));
    CHECK(!tkui_data_drag_start(&state, token, origin, 1, 1));
    CHECK(same_state(&state, &before));
    for (index = 0; index < 6; ++index)
    {
        invalid = *payload;
        if (index == 0)
        {
            invalid.references = 0;
        }
        else if (index == 1)
        {
            invalid.count = 0;
        }
        else if (index == 2)
        {
            invalid.primary = -1;
        }
        else if (index == 3)
        {
            invalid.primary = invalid.count;
        }
        else if (index == 4)
        {
            invalid.items = NULL;
        }
        else
        {
            invalid.items_utf8 = NULL;
        }
        CHECK(!tkui_data_drag_attach(&state, token, &invalid));
        CHECK(same_state(&state, &before));
    }
    CHECK(payload->references == 1 && tkui_test_live_allocations() == baseline);
    CHECK(tkui_data_drag_attach(&state, token, payload));
    before = state;
    CHECK(!tkui_data_drag_start(&state, 0, origin, 1, 1));
    CHECK(!tkui_data_drag_start(&state, token + 1, origin, 1, 1));
    CHECK(!tkui_data_drag_start(&state, token, origin, 0, 1));
    CHECK(!tkui_data_drag_start(&state, token, origin, 1, 0));
    CHECK(!tkui_data_drag_detach(&state, &state));
    CHECK(same_state(&state, &before));
    CHECK(tkui_data_drag_detach(&state, &output) && output.payload == payload);
    tkui_data_payload_release(output.payload);
    tkui_test_reset_allocations();
}

/**
 * @brief Checks the wrap of both generation transitions and detachs the already empty record.
 * @return Returns nothing; a null token is never published.
 */
static void serial_wrap(void)
{
    tkui_data_drag_state state = { 0 }, snapshot = { 0 }, before;
    tkui_data_drag_point origin = { 3, 7 };
    tkui_data_payload *payload = make_payload();
    uint64_t token;
    if (!payload)
    {
        return;
    }
    state.serial = UINT64_MAX;
    tkui_test_fail_allocations_after(0);
    token = tkui_data_drag_arm(&state, 17, -7, origin);
    CHECK(token == 1 && state.serial == 1);
    CHECK(tkui_data_drag_attach(&state, token, payload));
    state.serial = UINT64_MAX;
    before = state;
    CHECK(tkui_data_drag_detach(&state, &snapshot));
    CHECK(same_state(&snapshot, &before) && state.serial == 1 && !state.payload);
    CHECK(!tkui_data_drag_attach(&state, UINT64_MAX, payload) && payload->references == 1);
    tkui_data_payload_release(snapshot.payload);
    state.serial = UINT64_MAX;
    state.notifying = 2;
    before = state;
    CHECK(tkui_data_drag_detach(&state, &snapshot));
    CHECK(same_state(&snapshot, &before) && state.serial == 1 && state.notifying == 2);
    CHECK(!snapshot.payload && !state.source_id && !state.active);
    before = state;
    CHECK(tkui_data_drag_detach(&state, &snapshot));
    CHECK(same_state(&snapshot, &before) && state.serial == 2 && state.notifying == 2);
    tkui_test_reset_allocations();
}

/**
 * @brief Runs the general session checks without windows, SDK callbacks and system coordinates.
 * @return Zero for success, one for breaks, possession or threshold.
 */
int main(void)
{
    size_t baseline = tkui_test_live_allocations();
    reservation_and_ownership();
    thresholds();
    ordinary_click();
    callback_reentry();
    invalid_arguments();
    serial_wrap();
    CHECK(tkui_test_live_allocations() == baseline);
    return failures ? 1 : 0;
}
