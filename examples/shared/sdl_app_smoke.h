/** @file sdl_app_smoke.h @brief Autocomplete examples; SDL is used only in test build. */
#ifndef TACTIK_EXAMPLES_SDL_APP_SMOKE_H
#define TACTIK_EXAMPLES_SDL_APP_SMOKE_H
#include <tactik/tui.h>
#include "sdl_app_scene.h"
#include <stdio.h>
#include <string.h>
#ifdef TACTIK_EXAMPLE_SMOKE
#define SDL_MAIN_HANDLED
#include <SDL3/SDL.h>
#include "sdl_smoke_surface.h"
#endif

/** @brief The context lives until join; worker only works with atomic and SDL queues. */
typedef struct sdl_app_smoke
{
    int requested;
    int menu_expected; /**< MenuBar commands, list navigation and context popup available. */
#ifdef TACTIK_EXAMPLE_SMOKE
    SDL_Thread *thread;
    SDL_AtomicInt stop, ready;
    SDL_WindowID owner;
    int width, height; /**< The logical owner size for scrolling to the last section of the form. */
#endif
} sdl_app_smoke;

/**
 * @brief Parses the parameters of the example without dependence on the window system.
 * @param argc Number of CRT arguments; not less than 1.
 * @param argv Borrowed array of CRT strings; non-NULL, ASCII parameters.
 * @return 0 for normal start, 1/2 for smoke light/dark, 3/4 for compact light/dark;
 * -1 if unknown. Compact mode checks the scroll of the present form.
 */
static int sdl_app_example_mode(int argc, char **argv)
{
    if (argc == 1)
    {
        return 0;
    }
    if (argc == 2 && !strcmp(argv[1], "--smoke"))
    {
        return 1;
    }
    if (argc == 2 && !strcmp(argv[1], "--smoke-dark"))
    {
        return 2;
    }
    if (argc == 2 && !strcmp(argv[1], "--smoke-compact"))
    {
        return 3;
    }
    if (argc == 2 && !strcmp(argv[1], "--smoke-dark-compact"))
    {
        return 4;
    }
    fprintf(
        stderr, "Usage: %s [--smoke|--smoke-dark|--smoke-compact|--smoke-dark-compact]\n", argv[0]);
    return -1;
}

#ifdef TACTIK_EXAMPLE_SMOKE
/**
 * @brief Saves the owner and the supported number of commands without premature key-sending.
 * @param smoke Borrowed null UI thread context; not NULL.
 * @return 1 for the only own window; 0 for the wrong scene, does not create resources.
 */
static int sdl_app_smoke_menu(sdl_app_smoke *smoke)
{
    const char *driver = SDL_GetCurrentVideoDriver();
    SDL_Window **windows;
    int count = 0;
    smoke->menu_expected =
        driver && (!strcmp(driver, "dummy") || !strcmp(driver, "offscreen")) ? 2 : 3;
    windows = SDL_GetWindows(&count);
    smoke->owner = windows && count == 1 ? SDL_GetWindowID(windows[0]) : 0;
    if (windows && count == 1)
    {
        SDL_GetWindowSize(windows[0], &smoke->width, &smoke->height);
    }
    SDL_SetAtomicInt(&smoke->ready,
                     windows && count == 1 &&
                         ((driver && strcmp(driver, "wayland")) ||
                          (SDL_GetWindowFlags(windows[0]) & SDL_WINDOW_INPUT_FOCUS)));
    SDL_free(windows);
    return smoke->owner != 0;
}

/**
 * @brief Passes confirmation of the actual keyboard enter worker through atomic without TUI reentry.
 * @param context Borrowed sdl_app_smoke before watch removal; not NULL.
 * @param event Borrowed SDL snapshot; not NULL, can be delivered from SDL stream.
 * @return true; watch does not absorb the event and does not invoke TUI or window SDK operations.
 */
static bool SDLCALL sdl_app_smoke_focus(void *context, SDL_Event *event)
{
    sdl_app_smoke *smoke = (sdl_app_smoke *)context;
    if (event->type == SDL_EVENT_WINDOW_FOCUS_GAINED && event->window.windowID == smoke->owner)
    {
        SDL_SetAtomicInt(&smoke->ready, 1);
    }
    return true;
}

/**
 * @brief Sets menu/list commands after native focus and scrolls the form to Calendar.
 * @param smoke Borrowed context with owner/menu_expected unchangeable; not NULL.
 * @return 1 if all events are successfully sent, otherwise 0; works only with SDL queue.
 */
static int sdl_app_smoke_keys(const sdl_app_smoke *smoke)
{
    const SDL_Keycode keys[] = { SDLK_C, SDLK_APPLICATION, SDLK_DOWN, SDLK_RIGHT, SDLK_RETURN };
    const SDL_Keycode list_keys[] = { SDLK_L,      SDLK_DOWN, SDLK_F2,    SDLK_ESCAPE,
                                      SDLK_RETURN, SDLK_TAB,  SDLK_SPACE, SDLK_RETURN };
    size_t index, count = smoke->menu_expected == 2 ? 1 : sizeof(keys) / sizeof(keys[0]);
    SDL_Event focus;
    memset(&focus, 0, sizeof(focus));
    /* Watch can run before the original focus snapshot is published to the queue. */
    focus.type = SDL_EVENT_WINDOW_FOCUS_GAINED;
    focus.window.windowID = smoke->owner;
    if (!SDL_PushEvent(&focus))
    {
        return 0;
    }
    for (index = 0; index < count; ++index)
    {
        SDL_Event event;
        memset(&event, 0, sizeof(event));
        event.type = SDL_EVENT_KEY_DOWN;
        event.key.windowID = smoke->owner;
        event.key.key = keys[index];
        /* Alt+C selects the Check command by its English mnemonic. */
        event.key.mod = index == 0 ? SDL_KMOD_ALT : SDL_KMOD_NONE;
        if (!SDL_PushEvent(&event))
        {
            return 0;
        }
    }
    for (index = 0; index < sizeof(list_keys) / sizeof(list_keys[0]); ++index)
    {
        SDL_Event event;
        if (index == 4 || index == 7)
        {
            /* The search must process the entire commit string before the next activation. */
            memset(&event, 0, sizeof(event));
            event.type = SDL_EVENT_TEXT_INPUT;
            event.text.windowID = smoke->owner;
            event.text.text = "Sixt";
            if (!SDL_PushEvent(&event))
            {
                return 0;
            }
        }
        memset(&event, 0, sizeof(event));
        event.type = SDL_EVENT_KEY_DOWN;
        event.key.windowID = smoke->owner;
        event.key.key = list_keys[index];
        /* Alt+L focuses Lists. Tab then selects the adjacent ListBox. */
        event.key.mod = index == 0 ? SDL_KMOD_ALT : SDL_KMOD_NONE;
        if (!SDL_PushEvent(&event))
        {
            return 0;
        }
    }
    {
        SDL_Event event;
        memset(&event, 0, sizeof(event));
        event.type = SDL_EVENT_MOUSE_MOTION;
        event.motion.windowID = smoke->owner;
        event.motion.x = (float)(smoke->width - 18);
        event.motion.y = (float)smoke->height / 2.0f;
        if (!SDL_PushEvent(&event))
        {
            return 0;
        }
        /* The pointer over the own ScrollView bar excludes scrolling of the child list. */
        memset(&event, 0, sizeof(event));
        event.type = SDL_EVENT_MOUSE_WHEEL;
        event.wheel.windowID = smoke->owner;
        event.wheel.mouse_x = (float)(smoke->width - 18);
        event.wheel.mouse_y = (float)smoke->height / 2.0f;
        event.wheel.y = -1000;
        if (!SDL_PushEvent(&event))
        {
            return 0;
        }
    }
    return 1;
}

/**
 * @brief Waits for native focus for 5 seconds, sets commands and restricts run without UI handles.
 * @param context Borrowed sdl_app_smoke before join; not NULL, owner and expected commands are invariant.
 * @return 0 after cancellation/successful script; 1 after native focus timeout or queue failure.
 */
static int SDLCALL sdl_app_smoke_quit(void *context)
{
    sdl_app_smoke *smoke = (sdl_app_smoke *)context;
    int step, success;
    /* Limited waiting does not replace the compositor output of the actual keyboard focus. */
    for (step = 0; step < 500 && !SDL_GetAtomicInt(&smoke->ready); ++step)
    {
        if (SDL_GetAtomicInt(&smoke->stop))
        {
            return 0;
        }
        SDL_Delay(10);
    }
    success = SDL_GetAtomicInt(&smoke->ready) && sdl_app_smoke_keys(smoke);
    for (step = 0; step < 25; ++step)
    {
        if (SDL_GetAtomicInt(&smoke->stop))
        {
            return 0;
        }
        SDL_Delay(10);
    }
    {
        SDL_Event event;
        memset(&event, 0, sizeof(event));
        event.type = SDL_EVENT_QUIT;
        return SDL_PushEvent(&event) && success ? 0 : 1;
    }
}

/**
 * @brief Checks the client drawing and saves it to the explicit TACTIK_SDL_SMOKE_CAPTURE path.
 * @return 1 if the RGB image of the single window is heterogeneous and the BMP image is successful, otherwise 0.
 * @note The path is taken from the environment only by smoke launch; normal launch does not create files.
 */
static int sdl_app_smoke_pixels(void)
{
    int count = 0;
    const char *capture =
        SDL_GetEnvironmentVariable(SDL_GetEnvironment(), "TACTIK_SDL_SMOKE_CAPTURE");
    SDL_Window **windows = SDL_GetWindows(&count);
    SDL_Surface *surface = NULL;
    if (windows && count == 1)
    {
        surface = SDL_GetWindowSurface(windows[0]);
    }
    SDL_free(windows);
    return sdl_app_smoke_surface(surface, capture);
}

/**
 * @brief Checks the frame of the only child popup and saves a separate BMP on request.
 * @param smoke The context of the finished worker with the main window ID, not NULL.
 * @param suffix ASCII date/time name for optional filename, not NULL.
 * @return 1 if owner/popup and heterogeneous frame, otherwise 0; focus and cursor does not change.
 */
static int sdl_app_smoke_popup_pixels(const sdl_app_smoke *smoke, const char *suffix)
{
    SDL_Window **windows;
    SDL_Surface *surface = NULL;
    const char *capture =
        SDL_GetEnvironmentVariable(SDL_GetEnvironment(), "TACTIK_SDL_SMOKE_CAPTURE");
    char destination[4096];
    int count = 0, index;
    const char *path = NULL;
    if (capture && *capture)
    {
        int length = snprintf(destination, sizeof(destination), "%s.%s.bmp", capture, suffix);
        if (length < 0 || (size_t)length >= sizeof(destination))
        {
            return 0;
        }
        path = destination;
    }
    windows = SDL_GetWindows(&count);
    if (windows && count == 2)
    {
        for (index = 0; index < count; ++index)
        {
            if (SDL_GetWindowID(windows[index]) != smoke->owner)
            {
                surface = SDL_GetWindowSurface(windows[index]);
            }
        }
    }
    SDL_free(windows);
    return sdl_app_smoke_surface(surface, path);
}

/**
 * @brief Opens both list popups by the public API and checks for cancellation without changing the value.
 * @param smoke Context after join worker; all actions are performed in the UI thread, not NULL.
 * @param app The borrowed live application of this scene before the window is destroyed is not NULL.
 * @param scene The borrowed context of this scene with its own IDs of both pickers, not NULL.
 * @return 1 after successful opening/drawing/cancelling of both popups; 0 if broken.
 *     Dummy/offscreen are skipped: they do not support child native popups.
 */
static int sdl_app_smoke_pickers(const sdl_app_smoke *smoke,
                                 tkui_app *app,
                                 const sdl_app_scene *scene)
{
    const char *driver = SDL_GetCurrentVideoDriver();
    int index;
    if (driver && (!strcmp(driver, "dummy") || !strcmp(driver, "offscreen")))
    {
        return 1;
    }
    for (index = 0; index < 2; ++index)
    {
        tkui_widget *picker = tkui_app_find_widget(app, scene->picker_ids[index]);
        tkui_date date_before, date_after;
        tkui_time time_before, time_after;
        int has_before = 0, has_after = 0, valid;
        tkui_status status;
        memset(&date_before, 0, sizeof(date_before));
        memset(&date_after, 0, sizeof(date_after));
        memset(&time_before, 0, sizeof(time_before));
        memset(&time_after, 0, sizeof(time_after));
        if (!picker || tkui_get_kind(picker) != (index ? TKUI_TIME_PICKER : TKUI_DATE_PICKER) ||
            tkui_picker_get_open(picker))
        {
            return 0;
        }
        status = index ? tkui_time_picker_get_time(picker, &time_before, &has_before)
                       : tkui_date_picker_get_date(picker, &date_before, &has_before);
        if (status != TKUI_OK || !has_before)
        {
            return 0;
        }
        status = tkui_picker_set_open(picker, 1);
        if (status != TKUI_OK)
        {
            fprintf(stderr, "Public %s popup open failed: %d\n", index ? "time" : "date", status);
            return 0;
        }
        valid = tkui_picker_get_open(picker) &&
                sdl_app_smoke_popup_pixels(smoke, index ? "time" : "date");
        /* The undo is also performed when the snapshot fails, so as not to leave the native popup by the window. */
        status = tkui_picker_set_open(picker, 0);
        valid = valid && status == TKUI_OK && !tkui_picker_get_open(picker);
        status = index ? tkui_time_picker_get_time(picker, &time_after, &has_after)
                       : tkui_date_picker_get_date(picker, &date_after, &has_after);
        valid = valid && status == TKUI_OK && has_after == has_before;
        if (index)
        {
            valid = valid && time_after.hour == time_before.hour &&
                    time_after.minute == time_before.minute;
        }
        else
        {
            valid = valid && date_after.year == date_before.year &&
                    date_after.month == date_before.month && date_after.day == date_before.day;
        }
        if (!valid)
        {
            fprintf(stderr, "Public %s popup cancellation failed\n", index ? "time" : "date");
            return 0;
        }
    }
    return tkui_app_last_status(app) == TKUI_OK;
}

/**
 * @brief Checks the reception of the entire UTF-8 packet by the common DROP handler of both demos.
 * @param scene A live UI thread scene with a status tag, not NULL; worker has already finished.
 * @return Unit after full copy of two lines and rejection of incomplete packet. Tests the demo
 *     action; the gesture routing is separately tested by SDL integration tests.
 */
static int sdl_app_smoke_drop(sdl_app_scene *scene)
{
    const char expected[] = "First 🚀 | Second";
    char text[sizeof(expected)];
    tkui_drag_item_utf8 items[] = { { "First 🚀", 0, 0 }, { "Second", 2, 0 } };
    tkui_event_utf8 event;
    /* A single common header is compiled as both C99 and C++14 with enum as the first field. */
    memset(&event, 0, sizeof(event));
    event.type = TKUI_DATA_DROP;
    event.source = scene->status;
    event.text = items[0].text;
    event.drag_items = items;
    event.drag_item_count = 2;
    sdl_app_scene_dragged(&event, scene);
    if (!event.handled || tkui_get_text_utf8(scene->status, text, sizeof(text)) != sizeof(text) ||
        strcmp(text, expected))
    {
        return 0;
    }
    /* An incomplete package shall not alter the already accepted data even partially. */
    items[1].text = NULL;
    event.handled = 0;
    sdl_app_scene_dragged(&event, scene);
    return !event.handled &&
           tkui_get_text_utf8(scene->status, text, sizeof(text)) == sizeof(text) &&
           !strcmp(text, expected);
}
#endif

#ifdef TACTIK_EXAMPLE_SMOKE
/**
 * @brief Tests responses and reuse of the common C/C++ scene dialog.
 * @param scene Live scene of UI thread before first run, not NULL; changes status and dialog_finished.
 * @return 1 if OK/CANCEL is successful and owner is restored, otherwise 0; test window is removed.
 */
static int sdl_app_smoke_dialog(sdl_app_scene *scene)
{
    int success;
    unsigned before = scene->dialog_finished;
    if (sdl_app_scene_show_dialog(scene) != TKUI_OK)
    {
        return 0;
    }
    success = !tkui_get_enabled(scene->window) && tkui_get_visible(scene->dialog) &&
              tkui_window_get_accept_button(scene->dialog) &&
              tkui_window_get_cancel_button(scene->dialog);
    success = tkui_window_set_dialog_result(scene->dialog, TKUI_DIALOG_OK) == TKUI_OK && success;
    success = success && scene->dialog_finished == before + 1 &&
              tkui_window_get_dialog_result(scene->dialog) == TKUI_DIALOG_OK &&
              tkui_get_enabled(scene->window) && !tkui_get_visible(scene->dialog);
    if (success && sdl_app_scene_show_dialog(scene) == TKUI_OK)
    {
        success = tkui_window_close(scene->dialog) == TKUI_OK &&
                  scene->dialog_finished == before + 2 &&
                  tkui_window_get_dialog_result(scene->dialog) == TKUI_DIALOG_CANCEL &&
                  tkui_get_enabled(scene->window) && !tkui_get_visible(scene->dialog);
    }
    else
    {
        success = 0;
    }
    /* The other smoke-snaps check the main window and the only popup separately. */
    tkui_window_destroy(scene->dialog);
    scene->dialog = NULL;
    return success;
}
#endif

/**
 * @brief Tests the dialog, schedules the menu script and autocompletes the BUILD_TESTING build.
 * @param smoke Required uninitialized context until finish; not NULL.
 * @param mode Verified mode 0..4; application already created in main stream.
 * @param scene Live UI thread scene, not NULL; dialog is checked only in smoke mode.
 * @return 1 on success, otherwise 0; normal start does not create a worker or timer.
 */
static int sdl_app_smoke_start(sdl_app_smoke *smoke, int mode, sdl_app_scene *scene)
{
    memset(smoke, 0, sizeof(*smoke));
    smoke->requested = mode != 0;
    if (!smoke->requested)
    {
        return 1;
    }
#ifdef TACTIK_EXAMPLE_SMOKE
    if (!sdl_app_smoke_dialog(scene) || !sdl_app_smoke_menu(smoke))
    {
        return 0;
    }
    SDL_SetAtomicInt(&smoke->stop, 0);
    if (!SDL_AddEventWatch(sdl_app_smoke_focus, smoke))
    {
        return 0;
    }
    smoke->thread = SDL_CreateThread(sdl_app_smoke_quit, "public-example-smoke", smoke);
    if (!smoke->thread)
    {
        SDL_RemoveEventWatch(sdl_app_smoke_focus, smoke);
    }
    return smoke->thread != NULL;
#else
    (void)scene;
    fprintf(stderr, "Smoke mode requires BUILD_TESTING=ON\n");
    return 0;
#endif
}

/**
 * @brief Exit worker, check commands, frame, cancel picker, and accept full string package.
 * @param smoke Borrowed successfully run context; not NULL, finish is called once.
 * @param app Borrowed live application UI thread; not NULL, window not yet destroyed.
 * @param result The result of the public app_run.
 * @param menu_commands The number of MENU events processed in the scene after app_run.
 * @param list_activated ACTIVATE bits: 1/2=ListView/ListBox, 4/8=find the sixth row of each target.
 * @param scene The scene borrowed from the ID picker before the window is deleted is not NULL; the check changes the status.
 * @return 0 if run/checks are successful, otherwise 1; worker no longer uses the SDL queue.
 */
static int sdl_app_smoke_finish(sdl_app_smoke *smoke,
                                tkui_app *app,
                                int result,
                                unsigned menu_commands,
                                unsigned list_activated,
                                sdl_app_scene *scene)
{
    int success = result == 0 && tkui_app_last_status(app) == TKUI_OK;
    success = success && (!smoke->requested || menu_commands == (unsigned)smoke->menu_expected);
    success = success && (!smoke->requested || list_activated == 15);
#ifdef TACTIK_EXAMPLE_SMOKE
    if (smoke->requested)
    {
        int worker_result = 1;
        SDL_SetAtomicInt(&smoke->stop, 1);
        SDL_WaitThread(smoke->thread, &worker_result);
        SDL_RemoveEventWatch(sdl_app_smoke_focus, smoke);
        success = success && !worker_result && sdl_app_smoke_pixels() &&
                  sdl_app_smoke_pickers(smoke, app, scene) && sdl_app_smoke_drop(scene);
    }
#else
    (void)smoke;
    (void)scene;
#endif
    if (!success)
    {
#ifdef TACTIK_EXAMPLE_SMOKE
        fprintf(stderr, "Native focus readiness: %d\n", SDL_GetAtomicInt(&smoke->ready));
#endif
        fprintf(stderr,
                "Public SDL example failed: run=%d, status=%d, menu=%u, expected=%d, lists=%u\n",
                result,
                (int)tkui_app_last_status(app),
                menu_commands,
                smoke->menu_expected,
                list_activated);
    }
    return success ? 0 : 1;
}
#endif
