/** @file test_field_edit_utf8.c @brief Checks UTF-8 completion, normalization, and lifetime callbacks. */
#include <tactik/core/tkui_field_edit.h>
#include <tactik/core/tkui_edit_model.h>
#include <tactik/core/tkui_widget_state.h>
#include <tactik/core/tkui_events.h>
#include "../tkui_test_hooks.h"
#include <limits.h>
#include <stdio.h>
#include <string.h>

/** @brief Managed source changes within events. */
enum
{
    NORMAL,
    NORMALIZE,
    REPLACE_BINDING,
    REENTER,
    CHANGE_FINISHED,
    DELETE_VALIDATING,
    DELETE_FINISHED
};

/** @brief The source lives until finish; binding and model are released under guard check. */
typedef struct finish_fixture
{
    tkui_widget_state state;
    tkui_edit_model *model;
    tkui_binding *retired;
    tkui_field_edit_utf8_source source;
    int depth, validating, finished, alternate_finished, destroyed, reject, action, reason;
    char text[64];
} finish_fixture;

/** @brief The contract break counter. */
static int failures;

/**
 * @brief Logs a violation with an expression and a string.
 * @param condition Nonzero on success.
 * @param expression Borrowed expression; not NULL.
 * @param line Source line number of the check.
 * @return No return value. Increments failures on error.
 */
static void check(int condition, const char *expression, int line)
{
    if (!condition)
    {
        ++failures;
        fprintf(stderr, "%d: %s\n", line, expression);
    }
}

/** @brief Calculates the expression once. */
#define CHECK(expression) check((expression) != 0, #expression, __LINE__)

/**
 * @brief Collects the removed records only after the entire delivery has exited.
 * @param fixture Borrowed environment; not NULL.
 * @return Returns nothing; the active guard detaches the destroyers.
 */
static void collect(finish_fixture *fixture)
{
    tkui_binding *binding;
    if (fixture->depth)
    {
        return;
    }
    while ((binding = tkui_events_take_retired(&fixture->retired)) != NULL)
    {
        ++fixture->depth;
        tkui_events_dispose(binding);
        --fixture->depth;
    }
}

/**
 * @brief Considers the destruction of the borrowed test context without releasing the stack.
 * @param context Borrowed finish_fixture; not NULL.
 * @return Returns nothing; checks the guard of the destructor and increases the counter.
 */
static void destroyed(void *context)
{
    finish_fixture *fixture = (finish_fixture *)context;
    CHECK(fixture->depth == 1);
    ++fixture->destroyed;
}

/**
 * @brief Accepts FINISHED with the new binding set from VALIDATING.
 * @param event Borrowed UTF-8 event; not NULL.
 * @param context Borrowed finish_fixture; not NULL.
 * @return Returns nothing; keeps a separate UTF-8 snapshot and reason.
 */
static void alternate(tkui_event_utf8 *event, void *context)
{
    finish_fixture *fixture = (finish_fixture *)context;
    CHECK(event->type == TKUI_EDITING_FINISHED && fixture->depth == 2);
    CHECK(!fixture->destroyed);
    ++fixture->alternate_finished;
    strcpy(fixture->text, event->text);
    fixture->reason = event->value;
}

/**
 * @brief Changes the source from the callback and checks the invariance of the current UTF-8 payload.
 * @param event Borrowed modifiable event; not NULL.
 * @param context Borrowed finish_fixture to the end of finish; not NULL.
 * @return Returns nothing; only performs the selected environment action.
 */
static void handler(tkui_event_utf8 *event, void *context)
{
    finish_fixture *fixture = (finish_fixture *)context;
    char before[64];
    CHECK(fixture->depth == 2 && fixture->state.edit.finishing && event->text);
    CHECK(event->source == fixture->source.widget && !fixture->destroyed);
    strcpy(before, event->text);
    if (event->type == TKUI_VALIDATING)
    {
        ++fixture->validating;
        event->cancel = fixture->reject;
        if (fixture->action == NORMALIZE)
        {
            CHECK(tkui_edit_model_set(fixture->model, "73") == TKUI_OK);
        }
        else if (fixture->action == REPLACE_BINDING)
        {
            CHECK(tkui_events_replace_utf8(
                      &fixture->state.binding, &fixture->retired, alternate, fixture, destroyed) ==
                  TKUI_OK);
            collect(fixture);
            CHECK(!fixture->destroyed);
        }
        else if (fixture->action == REENTER)
        {
            CHECK(tkui_field_edit_finish_utf8(&fixture->source, TKUI_EDIT_FINISH_ENTER, 1, 1) ==
                  TKUI_ERROR_ARGUMENT);
        }
        else if (fixture->action == DELETE_VALIDATING)
        {
            fixture->state.dead = 1;
        }
    }
    else
    {
        CHECK(event->type == TKUI_EDITING_FINISHED);
        ++fixture->finished;
        fixture->reason = event->value;
        strcpy(fixture->text, event->text);
        if (fixture->action == CHANGE_FINISHED)
        {
            CHECK(tkui_edit_model_insert(fixture->model, "x") == TKUI_OK);
            fixture->state.edit.pending = 1;
        }
        else if (fixture->action == DELETE_FINISHED)
        {
            fixture->state.dead = 1;
        }
    }
    CHECK(strcmp(before, event->text) == 0);
}

/**
 * @brief Checks the value with an independent VALIDATING snapshot under the general guard of finish.
 * @param context Borrowed finish_fixture; not NULL.
 * @return OK, VALIDATION or MEMORY; snapshot is released after callback.
 */
static tkui_status validate(void *context)
{
    finish_fixture *fixture = (finish_fixture *)context;
    const char *text = tkui_edit_model_text(fixture->model);
    size_t bytes = strlen(text) + 1;
    char *snapshot = (char *)tkui_alloc(bytes);
    tkui_event_utf8 event = { 0 };
    CHECK(fixture->depth == 1 && fixture->state.edit.finishing);
    if (!snapshot)
    {
        return TKUI_ERROR_MEMORY;
    }
    memcpy(snapshot, text, bytes);
    event.type = TKUI_VALIDATING;
    event.source = fixture->source.widget;
    event.text = snapshot;
    tkui_events_dispatch_utf8(&fixture->depth, fixture->state.binding, &event);
    tkui_free(snapshot);
    return event.cancel ? TKUI_ERROR_VALIDATION : TKUI_OK;
}

/**
 * @brief Creates a model-independent and possessive UTF-8 callback.
 * @param fixture A mandatory output, living until dispose; not NULL.
 * @return Returns nothing; errors are marked CHECK.
 */
static void initialize(finish_fixture *fixture)
{
    memset(fixture, 0, sizeof(*fixture));
    tkui_widget_state_init(&fixture->state, NULL, NULL, TKUI_EDIT_LINE, 2);
    CHECK(tkui_edit_model_create(32, &fixture->model) == TKUI_OK);
    CHECK(tkui_edit_model_set(fixture->model,
                              "\xd0\x96"
                              "e\xcc\x81\xf0\x9f\x9a\x80") == TKUI_OK);
    CHECK(tkui_events_replace_utf8(
              &fixture->state.binding, &fixture->retired, handler, fixture, destroyed) == TKUI_OK);
    fixture->source.state = &fixture->state;
    fixture->source.widget = (tkui_widget *)fixture;
    fixture->source.model = fixture->model;
    fixture->source.dispatch_depth = &fixture->depth;
    fixture->source.validate = validate;
    fixture->source.context = fixture;
}

/**
 * @brief Releases the model and all removed callbacks after finish.
 * @param fixture Changeable environment; not NULL.
 * @return Returns nothing; checks for an active dispatch.
 */
static void dispose(finish_fixture *fixture)
{
    CHECK(!fixture->depth);
    tkui_events_retire(&fixture->retired, fixture->state.binding);
    fixture->state.binding = NULL;
    collect(fixture);
    tkui_edit_model_destroy(fixture->model);
}

/**
 * @brief Checks all types of source changes from VALIDATING/FINISHED.
 * @return Nothing is returned; each environment is released separately.
 */
static void test_callbacks(void)
{
    int action;
    for (action = NORMAL; action <= DELETE_FINISHED; ++action)
    {
        finish_fixture fixture;
        initialize(&fixture);
        fixture.action = action;
        fixture.state.edit.pending = 1;
        CHECK(tkui_field_edit_finish_utf8(&fixture.source, TKUI_EDIT_FINISH_ENTER, 1, 1) ==
              TKUI_OK);
        CHECK(fixture.validating == 1 && !fixture.depth && !fixture.destroyed);
        if (action == DELETE_VALIDATING)
        {
            CHECK(!fixture.finished && !fixture.alternate_finished && fixture.state.dead);
        }
        else
        {
            CHECK(fixture.finished + fixture.alternate_finished == 1 &&
                  fixture.reason == TKUI_EDIT_FINISH_ENTER);
            CHECK(fixture.alternate_finished == (action == REPLACE_BINDING));
            if (action == NORMALIZE)
            {
                CHECK(strcmp(fixture.text, "73") == 0);
            }
            else
            {
                CHECK(strcmp(fixture.text,
                             "\xd0\x96"
                             "e\xcc\x81\xf0\x9f\x9a\x80") == 0);
            }
            if (!fixture.state.dead)
            {
                CHECK(!fixture.state.edit.finishing &&
                      fixture.state.edit.pending == (action == CHANGE_FINISHED));
            }
        }
        dispose(&fixture);
        CHECK(fixture.destroyed == (action == REPLACE_BINDING ? 2 : 1));
    }
}

/**
 * @brief Fixes a bug where UTF-8 finish incorrectly called classic callback.
 * @param event Unused classic event; not NULL in the dispatcher contract.
 * @param context Unused borrowed context; NULL is allowed.
 * @return Returns nothing; any call is considered a slot encoding violation.
 */
static void unexpected_classic(tkui_event *event, void *context)
{
    (void)event;
    (void)context;
    CHECK(0);
}

/**
 * @brief Checks retry after snapshot failures, IME/read-only pass and guard save.
 * @return 0 if all checks are successful and memory is released, otherwise 1.
 */
int main(void)
{
    finish_fixture fixture;
    size_t baseline = tkui_test_live_allocations(), attempt;
    test_callbacks();
    initialize(&fixture);
    for (attempt = 0; attempt < 2; ++attempt)
    {
        size_t live = tkui_test_live_allocations();
        fixture.state.edit.pending = 1;
        tkui_test_fail_allocations_after(attempt);
        CHECK(tkui_field_edit_finish_utf8(&fixture.source, TKUI_EDIT_FINISH_ENTER, 1, 1) ==
              TKUI_ERROR_MEMORY);
        tkui_test_reset_allocations();
        CHECK(fixture.state.edit.pending && !fixture.state.edit.finishing && !fixture.depth);
        CHECK(tkui_test_live_allocations() == live && !fixture.finished);
    }
    fixture.reject = 1;
    CHECK(tkui_field_edit_finish_utf8(&fixture.source, TKUI_EDIT_FINISH_ENTER, 1, 1) ==
          TKUI_ERROR_VALIDATION);
    CHECK(fixture.state.edit.pending && !fixture.finished);
    fixture.reject = 0;
    CHECK(tkui_field_edit_finish_utf8(&fixture.source, TKUI_EDIT_FINISH_FOCUS_LOST, 1, 1) ==
          TKUI_OK);
    CHECK(fixture.finished == 1 && !fixture.state.edit.pending);
    CHECK(tkui_field_edit_finish_utf8(&fixture.source, TKUI_EDIT_FINISH_FOCUS_LOST, 1, 1) ==
          TKUI_OK);
    CHECK(fixture.finished == 1);
    fixture.state.edit.composing = 1;
    CHECK(tkui_field_edit_finish_utf8(&fixture.source, TKUI_EDIT_FINISH_ENTER, 1, 1) == TKUI_OK);
    CHECK(fixture.finished == 1);
    fixture.state.edit.composing = 0;
    tkui_edit_model_read_only(fixture.model, 1);
    CHECK(tkui_field_edit_finish_utf8(&fixture.source, TKUI_EDIT_FINISH_ENTER, 1, 1) == TKUI_OK);
    CHECK(fixture.finished == 1);
    tkui_edit_model_read_only(fixture.model, 0);
    fixture.source.validate = NULL;
    CHECK(tkui_events_replace(
              &fixture.state.binding, &fixture.retired, unexpected_classic, &fixture, destroyed) ==
          TKUI_OK);
    CHECK(tkui_field_edit_finish_utf8(&fixture.source, TKUI_EDIT_FINISH_ENTER, 1, 1) ==
          TKUI_ERROR_ARGUMENT);
    CHECK(fixture.finished == 1 && fixture.state.edit.pending && !fixture.state.edit.finishing);
    fixture.depth = INT_MAX - 1;
    CHECK(tkui_field_edit_finish_utf8(&fixture.source, TKUI_EDIT_FINISH_ENTER, 1, 1) ==
          TKUI_ERROR_ARGUMENT);
    CHECK(fixture.depth == INT_MAX - 1);
    fixture.depth = 0;
    dispose(&fixture);
    CHECK(tkui_test_live_allocations() == baseline);
    return failures ? 1 : 0;
}
