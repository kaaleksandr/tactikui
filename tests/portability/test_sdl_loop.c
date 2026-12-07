/** @file test_sdl_loop.c @brief Real SDL-timeout, timeout, UTF-8 snapshot and run limits. */
#define SDL_MAIN_HANDLED
#include "../../src/platform/tkui_sdl_loop.h"
#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>
#include <stdio.h>
#include <string.h>

/** @brief Number of contract violations per cycle. */
static int failures;

/** @brief Preparation/delivery modes without SDL queue simulation. */
enum
{
    LOOP_TEXT,
    LOOP_DEADLINE,
    LOOP_PREPARE_QUIT,
    LOOP_PREPARE_ERROR,
    LOOP_EVENT_ERROR,
    LOOP_CLOSE_WINDOWS,
    LOOP_QUIT
};

/** @brief The context lives until the run returns, including the closing callback. */
typedef struct loop_scene
{
    tkui_app_state state;
    tkui_sdl_window *window;
    SDL_WindowID id;
    int windows, prepared, events, texts, finished, mode, thread_result;
    int waiting, wait_entries, wait_exits;
    uint64_t deadline, observed;
} loop_scene;

/** @brief Full unchangeable stage adapter. */
static const tkui_sdl_loop_ops operations;

/**
 * @brief Considers the failed condition along with the current SDL diagnostics.
 * @param condition Checkable 0/1.
 * @param expression Borrowed description; not NULL.
 * @param line The test line number.
 * @return Returns nothing; increases failures on failure.
 */
static void check(int condition, const char *expression, int line)
{
    if (!condition)
    {
        ++failures;
        fprintf(stderr, "%d: %s; SDL: %s\n", line, expression, SDL_GetError());
    }
}

/** @brief Calculates condition once, does not disable in Release. */
#define CHECK(expression) check((expression) != 0, #expression, __LINE__)

/**
 * @brief Reads the presence of logical windows in the scene.
 * @param context Borrowed loop_scene; not NULL.
 * @return 0/1 without side effects.
 */
static int pending(void *context)
{
    return ((loop_scene *)context)->windows;
}

/**
 * @brief Requests a real wait or a pre-waiting completion.
 * @param context A modifiable loop_scene; not NULL.
 * @param now Monotonic SDL ms.
 * @param deadline Required absolute timeout; UINT64_MAX means no timer.
 * @return OK or MEMORY to check for cleanup if initialization fails.
 */
static tkui_status prepare(void *context, uint64_t now, uint64_t *deadline)
{
    loop_scene *scene = (loop_scene *)context;
    CHECK(!scene->waiting);
    CHECK(scene->state.running);
    ++scene->prepared;
    if (scene->mode == LOOP_PREPARE_ERROR)
    {
        return TKUI_ERROR_MEMORY;
    }
    if (scene->mode == LOOP_PREPARE_QUIT)
    {
        CHECK(tkui_app_loop_quit(&scene->state, 42, 0));
    }
    else if (scene->mode == LOOP_CLOSE_WINDOWS)
    {
        scene->windows = 0;
    }
    else if (scene->mode == LOOP_DEADLINE)
    {
        if (!scene->deadline)
        {
            scene->deadline = now + 20;
        }
        if (now >= scene->deadline)
        {
            scene->observed = now;
            CHECK(tkui_app_loop_quit(&scene->state, 23, 0));
        }
        *deadline = scene->deadline;
    }
    return TKUI_OK;
}

/**
 * @brief Accepts independent UTF-8 snapshot or semantic quit.
 * @param context A modifiable loop_scene; not NULL.
 * @param event The SDL snapshot borrowed before returning; not NULL.
 * @return OK or VALIDATION to check for a processor error.
 */
static tkui_status receive(void *context, const tkui_sdl_event *event)
{
    loop_scene *scene = (loop_scene *)context;
    tkui_app_state other = { 0 };
    CHECK(!scene->waiting && scene->wait_entries == scene->wait_exits);
    ++scene->events;
    CHECK(tkui_sdl_loop_run(&other, &operations, scene) == -1);
    CHECK(!other.running && !other.quit_requested && !other.last_status);
    if (event->type == TKUI_SDL_EVENT_TEXT)
    {
        CHECK(event->window == scene->window);
        CHECK(event->text && strcmp(event->text, "\xd0\x96\xf0\x9f\x9a\x80") == 0);
        ++scene->texts;
        if (scene->mode == LOOP_EVENT_ERROR)
        {
            return TKUI_ERROR_VALIDATION;
        }
        CHECK(tkui_app_loop_quit(&scene->state, 17, 0));
    }
    else if (event->type == TKUI_SDL_EVENT_QUIT)
    {
        CHECK(event->window == NULL && event->text == NULL);
        CHECK(tkui_app_loop_quit(&scene->state, 19, 0));
    }
    return TKUI_OK;
}

/**
 * @brief Checks completion before removing the general and SDL guard.
 * @param context A modifiable loop_scene; not NULL.
 * @return Returns nothing; increases the cleanup counter exactly once per run.
 */
static void finish(void *context)
{
    loop_scene *scene = (loop_scene *)context;
    tkui_app_state other = { 0 };
    CHECK(!scene->waiting && scene->wait_entries == scene->wait_exits);
    CHECK(scene->state.running);
    CHECK(tkui_sdl_loop_run(&other, &operations, scene) == -1);
    ++scene->finished;
}

/**
 * @brief Checks the parity of the waiting fence for events, timeouts, and errors.
 * @param context Borrowed loop_scene; not NULL.
 * @param entering One before wait, zero after it.
 * @return Returns nothing; updates the counters for prepare/receive/finish.
 */
static void wait_guard(void *context, int entering)
{
    loop_scene *scene = (loop_scene *)context;
    CHECK(scene->waiting == !entering);
    scene->waiting = entering;
    if (entering)
    {
        ++scene->wait_entries;
    }
    else
    {
        ++scene->wait_exits;
    }
}

/** @brief Uses the current SDL queue and the common lifetime/run/quit protocol. */
static const tkui_sdl_loop_ops operations = { pending, prepare, receive, finish, wait_guard };

/**
 * @brief Checks for failure of runner from workflow before any scene operations.
 * @param context Borrowed loop_scene; not NULL, the main thread is waiting to be completed.
 * @return 0 for default end of stream; the runner result is saved in the scene.
 */
static int worker(void *context)
{
    loop_scene *scene = (loop_scene *)context;
    scene->thread_result = tkui_sdl_loop_run(&scene->state, &operations, scene);
    return 0;
}

/**
 * @brief Checks the real cycle without artificial sleep and background timers.
 * @return 0 on success, otherwise 1; all resources belonging to the test are released.
 */
int main(void)
{
    loop_scene scene = { 0 };
    tkui_sdl_event drained = { 0 };
    SDL_Window **windows;
    SDL_Thread *thread;
    SDL_Event text = { 0 };
    int count, mode, prepared, finished;
    SDL_SetMainReady();
    CHECK(tkui_sdl_loop_run(&scene.state, &operations, &scene) == -1);
    CHECK(!scene.prepared && !scene.finished);
    CHECK(tkui_sdl_initialize() == TKUI_SDL_OK);
    CHECK(tkui_sdl_window_create("SDL shared loop", 160, 96, 0, &scene.window) == TKUI_SDL_OK);
    windows = SDL_GetWindows(&count);
    if (windows && count == 1)
    {
        scene.id = SDL_GetWindowID(windows[0]);
    }
    SDL_free(windows);
    CHECK(scene.id != 0);
    while (tkui_sdl_wait(&drained, 0) == TKUI_SDL_OK)
    {
        tkui_sdl_event_clear(&drained);
    }
    scene.windows = 1;
    thread = SDL_CreateThread(worker, "loop wrong thread", &scene);
    CHECK(thread != NULL);
    if (thread)
    {
        SDL_WaitThread(thread, NULL);
        CHECK(scene.thread_result == -1 && !scene.prepared && !scene.finished);
    }
    text.type = SDL_EVENT_TEXT_INPUT;
    text.text.windowID = scene.id;
    text.text.text = "\xd0\x96\xf0\x9f\x9a\x80";
    for (mode = LOOP_TEXT; mode <= LOOP_QUIT; ++mode)
    {
        scene.mode = mode;
        scene.windows = 1;
        prepared = scene.prepared;
        finished = scene.finished;
        if (mode == LOOP_TEXT || mode == LOOP_EVENT_ERROR)
        {
            CHECK(SDL_PushEvent(&text));
        }
        else if (mode == LOOP_QUIT)
        {
            SDL_Event quit = { 0 };
            quit.type = SDL_EVENT_QUIT;
            CHECK(SDL_PushEvent(&quit));
        }
        if (mode == LOOP_TEXT)
        {
            CHECK(tkui_sdl_loop_run(&scene.state, &operations, &scene) == 17);
            CHECK(scene.texts == 1);
        }
        else if (mode == LOOP_DEADLINE)
        {
            CHECK(tkui_sdl_loop_run(&scene.state, &operations, &scene) == 23);
            CHECK(scene.observed >= scene.deadline && scene.prepared - prepared >= 2);
        }
        else if (mode == LOOP_PREPARE_QUIT)
        {
            CHECK(tkui_sdl_loop_run(&scene.state, &operations, &scene) == 42);
            CHECK(scene.prepared == prepared + 1);
        }
        else if (mode == LOOP_PREPARE_ERROR)
        {
            CHECK(tkui_sdl_loop_run(&scene.state, &operations, &scene) == -1);
            CHECK(scene.state.last_status == TKUI_ERROR_MEMORY);
        }
        else if (mode == LOOP_EVENT_ERROR)
        {
            CHECK(tkui_sdl_loop_run(&scene.state, &operations, &scene) == -1);
            CHECK(scene.state.last_status == TKUI_ERROR_VALIDATION && scene.texts == 2);
        }
        else if (mode == LOOP_QUIT)
        {
            CHECK(tkui_sdl_loop_run(&scene.state, &operations, &scene) == 19);
        }
        else
        {
            CHECK(tkui_sdl_loop_run(&scene.state, &operations, &scene) == 0);
            CHECK(scene.prepared == prepared + 1);
        }
        CHECK(scene.finished == finished + 1 && !scene.state.running);
    }
    tkui_sdl_event_clear(&drained);
    CHECK(tkui_sdl_window_destroy(scene.window) == TKUI_SDL_OK);
    CHECK(tkui_sdl_shutdown() == TKUI_SDL_OK);
    return failures ? 1 : 0;
}
