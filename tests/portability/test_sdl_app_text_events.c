/** @file test_sdl_app_text_events.c @brief Cancel/handled and lifetime of the SDL text bridge. */
#define SDL_MAIN_HANDLED
#include "../../src/platform/tkui_sdl_app_internal.h"
#include <tactik/tkui_utf8.h>
#include "../tkui_test_hooks.h"
#include <SDL3/SDL.h>
#include <stdio.h>
#include <string.h>
#include <wchar.h>

/** @brief The number of violations that are also included in Release. */
static int failures;

/**
 * @brief Accepts the violation and preserves the exact expression.
 * @param condition Nonzero on success.
 * @param expression Borrowing expression with zero; not NULL.
 * @param line Source line number.
 * @return No return value. Increments failures on error.
 */
static void check(int condition, const char *expression, int line)
{
    if (!condition)
    {
        ++failures;
        fprintf(stderr, "%d: %s; SDL: %s\n", line, expression, SDL_GetError());
    }
}

/** @brief Calculates the condition once without dependence on assert/NDEBUG. */
#define CHECK(expression) check((expression) != 0, #expression, __LINE__)

/** @brief The context of the test is borrowed; destroy only considers the completion of the binding possession. */
typedef struct event_context
{
    tkui_window *window;
    int cancel, handled, calls, destroyed, replace, close;
} event_context;

/**
 * @brief Takes into account the release of the old binding after the external delivery is completed.
 * @param context Live borrowed event_context, not NULL.
 * @return Returns nothing; does not free up stack memory.
 */
static void destroy_context(void *context)
{
    ++((event_context *)context)->destroyed;
}

/**
 * @brief Checks the UTF-8 snapshot and passes two independent result flags.
 * @param event Borrowed snapshot TEXT_SUBMITTED, not NULL.
 * @param context Live event_context, not NULL.
 * @return Does not return anything; can close the window, text remains available until return.
 */
static void utf8_event(tkui_event_utf8 *event, void *context)
{
    event_context *value = (event_context *)context;
    if (event->type != TKUI_TEXT_SUBMITTED)
    {
        return;
    }
    ++value->calls;
    CHECK(event->value == 7 && event->index == -1 && !event->data);
    CHECK(!strcmp(event->text, "Ж🚀"));
    CHECK(!value->destroyed);
    event->cancel = value->cancel;
    event->handled = value->handled;
    if (value->close)
    {
        CHECK(tkui_window_close(value->window) == TKUI_OK);
        CHECK(!value->destroyed && !strcmp(event->text, "Ж🚀"));
    }
}

/**
 * @brief Checks classic snapshot and safe replacement of own callback record.
 * @param event Borrowed TEXT_SUBMITTED from wchar_t=2/4, not NULL.
 * @param context Live event_context, not NULL.
 * @return Returns nothing; the old context remains alive until the external dispatch_end.
 */
static void classic_event(tkui_event *event, void *context)
{
    event_context *value = (event_context *)context;
    if (event->type != TKUI_TEXT_SUBMITTED)
    {
        return;
    }
    ++value->calls;
    CHECK(event->value == 7 && event->index == -1 && !event->data);
    CHECK(!wcscmp(event->text, L"Ж🚀"));
    event->cancel = value->cancel;
    event->handled = value->handled;
    if (value->replace)
    {
        CHECK(tkui_on_event_utf8(event->source, utf8_event, NULL, NULL) == TKUI_OK);
        CHECK(!value->destroyed && !wcscmp(event->text, L"Ж🚀"));
    }
}

/**
 * @brief Returns text under the same lifetime/SDK guards as the actual input.
 * @param window Live application window, not NULL.
 * @param cancel Optional exit cancel.
 * @param handled Optional output handled.
 * @return The status of the text bridge; the window can be removed before returning.
 */
static tkui_status dispatch(tkui_window *window, int *cancel, int *handled)
{
    tkui_app *app = window->state.app;
    tkui_status status;
    tkui_sdl_app_sdk_guard guard;
    tkui_sdl_app_dispatch_begin(app);
    guard = tkui_sdl_app_sdk_enter(app);
    status = tkui_sdl_app_text_event(window, TKUI_TEXT_SUBMITTED, "Ж🚀", 7, cancel, handled);
    tkui_sdl_app_sdk_leave(app, guard);
    return tkui_sdl_app_dispatch_end(app, status);
}

/**
 * @brief Checks both ABI, no handler, OOM, binding replacement and closure from callback.
 * @return Zero on success, otherwise one; resources return to the original baseline.
 */
int main(void)
{
    size_t baseline = tkui_test_live_allocations();
    tkui_app *app = tkui_app_create();
    tkui_window *window = app ? tkui_window_create_utf8(app, "Text events", 200, 100) : NULL;
    event_context value = { 0 };
    int cancel = 9, handled = 9;
    CHECK(window);
    if (!window)
    {
        tkui_app_destroy(app);
        return 1;
    }
    value.window = window;
    CHECK(dispatch(window, &cancel, &handled) == TKUI_OK && !cancel && !handled);
    value.handled = 1;
    CHECK(tkui_on_event_utf8(window, utf8_event, &value, NULL) == TKUI_OK);
    tkui_test_fail_allocations_after(0);
    CHECK(dispatch(window, &cancel, &handled) == TKUI_OK && !cancel && handled);
    tkui_test_reset_allocations();
    CHECK(value.calls == 1);
    value.cancel = 1;
    value.handled = 0;
    CHECK(dispatch(window, &cancel, &handled) == TKUI_OK && cancel && !handled);
    CHECK(tkui_on_event(window, classic_event, &value, destroy_context) == TKUI_OK);
    cancel = handled = 9;
    tkui_test_fail_allocations_after(0);
    CHECK(dispatch(window, &cancel, &handled) == TKUI_ERROR_MEMORY && !cancel && !handled);
    tkui_test_reset_allocations();
    CHECK(value.calls == 2);
    value.handled = 1;
    CHECK(dispatch(window, &cancel, &handled) == TKUI_OK && cancel && handled);
    value.replace = 1;
    CHECK(dispatch(window, NULL, &handled) == TKUI_OK && handled);
    CHECK(value.calls == 4 && value.destroyed == 1);
    value.destroyed = 0;
    value.close = 1;
    CHECK(tkui_on_event_utf8(window, utf8_event, &value, destroy_context) == TKUI_OK);
    CHECK(dispatch(window, &cancel, &handled) == TKUI_OK && cancel && handled);
    CHECK(value.calls == 5 && value.destroyed == 1);
    tkui_app_destroy(app);
    CHECK(tkui_test_live_allocations() == baseline);
    return failures ? 1 : 0;
}
