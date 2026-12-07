/** @file test_app_loop.c @brief General run/quit, re-entry, errors, and exit without OS. */
#include <tactik/core/tkui_app_loop.h>
/* The tests should also be performed in Release. */
#ifdef NDEBUG
#undef NDEBUG
#endif
#include <assert.h>
#include <stddef.h>

/** @brief Backend with managed window availability and one iteration output. */
typedef struct loop_fixture
{
    tkui_app_state state;
    int windows, steps, finished, mode, replace_exit;
} loop_fixture;

/** @brief Unchanged operations are preserved in nested attempts. */
static const tkui_app_loop_ops operations;

/**
 * @brief Returns the actual attribute of the test backend windows.
 * @param context Borrowed loop_fixture; not NULL.
 * @return 0/1; the state is not changed and the callback is not called.
 */
static int pending(void *context)
{
    return ((loop_fixture *)context)->windows;
}

/**
 * @brief Simulates an event, window closure, platform quit, or waiting error.
 * @param context A modifiable loop_fixture; not NULL.
 * @param stopped Required zero output stop backend.
 * @param exit_code Required zero output backend code.
 * @return OK or MEMORY; checks for rerun prohibition before any state change.
 */
static tkui_status step(void *context, int *stopped, int *exit_code)
{
    loop_fixture *fixture = (loop_fixture *)context;
    assert(fixture->state.running && !*stopped && !*exit_code);
    assert(tkui_app_loop_run(&fixture->state, &operations, fixture) == -1);
    assert(fixture->state.running && !fixture->state.quit_requested);
    ++fixture->steps;
    if (fixture->mode == 1)
    {
        *stopped = 1;
        *exit_code = 31;
    }
    else if (fixture->mode == 2)
    {
        return TKUI_ERROR_MEMORY;
    }
    else if (fixture->mode == 3)
    {
        fixture->windows = 0;
    }
    else if (fixture->steps == 3)
    {
        assert(tkui_app_loop_quit(&fixture->state, 77, 0));
        assert(tkui_app_loop_quit(&fixture->state, 78, 0));
    }
    return TKUI_OK;
}

/**
 * @brief Checks for one-time cleanup while still running.
 * @param context A modifiable loop_fixture; not NULL.
 * @return Returns nothing; on request simulates a new quit from the show cancel.
 */
static void finish(void *context)
{
    loop_fixture *fixture = (loop_fixture *)context;
    assert(fixture->state.running);
    assert(tkui_app_loop_run(&fixture->state, &operations, fixture) == -1);
    ++fixture->finished;
    if (fixture->replace_exit)
    {
        assert(tkui_app_loop_quit(&fixture->state, 92, 0));
    }
}

/** @brief Full backend with unchangeable cleaning order. */
static const tkui_app_loop_ops operations = { pending, step, finish };

/**
 * @brief Validates the main cycle contract independently of the platform queue.
 * @return 0 on success; assert stops the test if the state/order of calls is broken.
 */
int main(void)
{
    loop_fixture fixture = { 0 };
    tkui_app_loop_ops invalid = { pending, NULL, finish };
    tkui_app_loop_ops no_finish = { pending, step, NULL };
    assert(!tkui_app_loop_quit(NULL, 1, 1));
    assert(!tkui_app_loop_quit(&fixture.state, 1, 0));
    assert(!fixture.state.quit_requested && !fixture.state.exit_code);
    fixture.state.modal_depth = 1;
    assert(tkui_app_loop_quit(&fixture.state, 5, 0));
    assert(tkui_app_loop_run(&fixture.state, &operations, &fixture) == -1);
    assert(fixture.state.quit_requested && fixture.state.exit_code == 5 && !fixture.finished);
    fixture.state.modal_depth = 0;
    assert(tkui_app_loop_quit(&fixture.state, 6, 1));
    assert(tkui_app_loop_run(NULL, &operations, &fixture) == -1);
    assert(tkui_app_loop_run(&fixture.state, NULL, &fixture) == -1);
    assert(tkui_app_loop_run(&fixture.state, &invalid, &fixture) == -1);
    assert(fixture.state.quit_requested && fixture.state.exit_code == 6);
    /* Even without a window, run removes the previous quit and performs cleanup exactly once. */
    assert(tkui_app_loop_run(&fixture.state, &operations, &fixture) == 0);
    assert(!fixture.state.running && !fixture.state.quit_requested && fixture.finished == 1);
    fixture.windows = 1;
    fixture.finished = 0;
    fixture.state.last_status = TKUI_ERROR_FORMAT;
    assert(tkui_app_loop_run(&fixture.state, &operations, &fixture) == 78);
    assert(fixture.steps == 3 && fixture.finished == 1 && !fixture.state.running);
    assert(fixture.state.last_status == TKUI_ERROR_FORMAT);
    fixture.mode = 1;
    fixture.steps = fixture.finished = 0;
    assert(tkui_app_loop_run(&fixture.state, &operations, &fixture) == 31);
    assert(fixture.steps == 1 && fixture.finished == 1 && !fixture.state.quit_requested);
    fixture.mode = 2;
    fixture.steps = fixture.finished = 0;
    assert(tkui_app_loop_run(&fixture.state, &operations, &fixture) == -1);
    assert(fixture.state.last_status == TKUI_ERROR_MEMORY && !fixture.state.running);
    assert(fixture.steps == 1 && fixture.finished == 1);
    fixture.mode = 3;
    fixture.steps = fixture.finished = 0;
    assert(tkui_app_loop_run(&fixture.state, &operations, &fixture) == 0);
    assert(fixture.steps == 1 && fixture.finished == 1 && !fixture.state.running);
    fixture.replace_exit = 1;
    assert(tkui_app_loop_run(&fixture.state, &operations, &fixture) == 92);
    fixture.windows = 1;
    assert(tkui_app_loop_run(&fixture.state, &no_finish, &fixture) == 0);
    return 0;
}
