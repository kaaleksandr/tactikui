/** @file test_sdl_preferences.c @brief Real-time snapshot of SDL settings, accessibility mask and notification. */
#define SDL_MAIN_HANDLED
#include "../../src/platform/tkui_sdl_preferences.h"
#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

/** @brief Number of contract violations and synchronized workflow data. */
static int failures;
static tkui_system_preferences worker_preferences;
static tkui_sdl_status worker_status;

/**
 * @brief Accounts for violation with expression and string.
 * @param condition A verifiable sign of success.
 * @param expression Borrowed description; not NULL.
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

/** @brief The check is not disabled in Release and calculates the expression once. */
#define CHECK(expression) check((expression) != 0, #expression, __LINE__)

/**
 * @brief Checks for read failure before referring to the output from another thread.
 * @param context Not used; NULL suppose the main thread is waiting to be completed.
 * @return 0 after saving the code; OS settings are not changed.
 */
static int worker(void *context)
{
    (void)context;
    worker_status = tkui_sdl_preferences_read(&worker_preferences);
    return 0;
}

#ifdef _WIN32
/**
 * @brief Sends a message only to its test HWND after the SDL wait starts.
 * @param context Borrowing HWND before thread completion; not NULL.
 * @return 0 if SendMessageTimeout is successful, otherwise 1; global settings are not changed.
 */
static int notify_settings(void *context)
{
    DWORD_PTR result;
    SDL_Delay(20);
    /* WM_SETTINGCHANGE contains a contract pointer: PostMessage rejects it with 1159. */
    return SendMessageTimeoutW(
               (HWND)context, WM_SETTINGCHANGE, 0, 0, SMTO_ABORTIFHUNG, 1000, &result)
               ? 0
               : 1;
}

/**
 * @brief Checks for Windows notifications, untimed actual waiting, and late events.
 * @return Returns nothing; HWND is owned by SDL and is destroyed only by the service.
 */
static void test_windows_notifications(void)
{
    tkui_sdl_window *window = NULL;
    SDL_Window **windows;
    SDL_Thread *thread;
    HWND handle = NULL;
    tkui_sdl_event event;
    int count, received = 0, result = -1;
    memset(&event, 0, sizeof(event));
    CHECK(tkui_sdl_window_create(
              "Settings notifications", 80, 60, TKUI_SDL_WINDOW_HIDDEN, &window) == TKUI_SDL_OK);
    windows = SDL_GetWindows(&count);
    if (windows && count == 1)
    {
        handle = (HWND)SDL_GetPointerProperty(
            SDL_GetWindowProperties(windows[0]), SDL_PROP_WINDOW_WIN32_HWND_POINTER, NULL);
    }
    SDL_free(windows);
    if (!handle)
    {
        /* The dummy driver does not create the HWND; the path is checked by the real Windows driver. */
        CHECK(strcmp(SDL_GetCurrentVideoDriver(), "windows") != 0);
        CHECK(tkui_sdl_window_destroy(window) == TKUI_SDL_OK);
        return;
    }
    while (tkui_sdl_wait(&event, 0) == TKUI_SDL_OK)
    {
        tkui_sdl_event_clear(&event);
    }
    thread = SDL_CreateThread(notify_settings, "settings notification", handle);
    CHECK(thread != NULL);
    if (thread)
    {
        /* The only timeout is the external TIMEOUT CTest: runner does not require a polling timer. */
        while (tkui_sdl_wait(&event, -1) == TKUI_SDL_OK)
        {
            if (event.type == TKUI_SDL_EVENT_SETTINGS_CHANGED)
            {
                CHECK(event.window == NULL && event.text == NULL);
                received = 1;
                break;
            }
        }
        SDL_WaitThread(thread, &result);
        CHECK(received && result == 0);
    }
    SendMessageW(handle, WM_SYSCOLORCHANGE, 0, 0);
    SendMessageW(handle, WM_THEMECHANGED, 0, 0);
    /* Both notifications must survive the HWND shutdown without borrowing the released record. */
    CHECK(tkui_sdl_window_destroy(window) == TKUI_SDL_OK);
    received = 0;
    /* A positive timeout passes the sentinel of the previous SDL_PollEvent and reads late-events. */
    while (tkui_sdl_wait(&event, 10) == TKUI_SDL_OK)
    {
        if (event.type == TKUI_SDL_EVENT_SETTINGS_CHANGED)
        {
            CHECK(event.window == NULL && event.text == NULL);
            ++received;
        }
    }
    CHECK(received >= 2);
    tkui_sdl_event_clear(&event);
}
#endif

/**
 * @brief Tests the snapshot, both the drag threshold and the actual event of the theme without changing OS settings.
 * @return 0 on success, otherwise 1; the SDL service is released at the end.
 */
int main(void)
{
    tkui_system_preferences preferences, before;
    tkui_sdl_event event;
    SDL_Event native;
    SDL_Thread *thread;
    int received = 0;
    SDL_SetMainReady();
    memset(&preferences, 0xa5, sizeof(preferences));
    before = preferences;
    CHECK(tkui_sdl_preferences_read(&preferences) == TKUI_SDL_NOT_INITIALIZED);
    CHECK(memcmp(&before, &preferences, sizeof(before)) == 0);
    CHECK(tkui_sdl_initialize() == TKUI_SDL_OK);
    CHECK(tkui_sdl_preferences_read(NULL) == TKUI_SDL_ARGUMENT);
    CHECK(tkui_sdl_preferences_read(&preferences) == TKUI_SDL_OK);
    CHECK(!(preferences.known & ~(unsigned)TKUI_SYSTEM_ALL));
#ifdef _WIN32
    CHECK(preferences.known & TKUI_SYSTEM_COLORS);
    {
        UINT lines, chars;
        int drag_width = GetSystemMetrics(SM_CXDRAG);
        int drag_height = GetSystemMetrics(SM_CYDRAG);
        if (drag_width > 0)
        {
            CHECK((preferences.known & TKUI_SYSTEM_DRAG_WIDTH) &&
                  preferences.drag_width == (uint32_t)drag_width);
        }
        else
        {
            CHECK(!(preferences.known & TKUI_SYSTEM_DRAG_WIDTH) && preferences.drag_width == 4);
        }
        if (drag_height > 0)
        {
            CHECK((preferences.known & TKUI_SYSTEM_DRAG_HEIGHT) &&
                  preferences.drag_height == (uint32_t)drag_height);
        }
        else
        {
            CHECK(!(preferences.known & TKUI_SYSTEM_DRAG_HEIGHT) && preferences.drag_height == 4);
        }
        if (SystemParametersInfoW(SPI_GETWHEELSCROLLLINES, 0, &lines, 0))
        {
            CHECK((preferences.known & TKUI_SYSTEM_WHEEL_LINES) &&
                  preferences.wheel_lines == lines);
        }
        if (SystemParametersInfoW(SPI_GETWHEELSCROLLCHARS, 0, &chars, 0))
        {
            CHECK((preferences.known & TKUI_SYSTEM_WHEEL_CHARS) &&
                  preferences.wheel_chars == chars);
        }
    }
#else
    /* Unknown fields retain defaults; the optional GNOME reader marks them as read. */
    CHECK(!(preferences.known & ~(unsigned)(TKUI_SYSTEM_THEME | TKUI_SYSTEM_HIGH_CONTRAST |
                                            TKUI_SYSTEM_ANIMATIONS | TKUI_SYSTEM_CARET)));
    if (!(preferences.known & TKUI_SYSTEM_HIGH_CONTRAST))
    {
        CHECK(!preferences.high_contrast);
    }
    if (!(preferences.known & TKUI_SYSTEM_ANIMATIONS))
    {
        CHECK(preferences.animations);
    }
    if (!(preferences.known & TKUI_SYSTEM_CARET))
    {
        CHECK(preferences.caret_interval == 500);
    }
    if (getenv("TACTIK_TEST_GSETTINGS"))
    {
        /* Isolated CTest schemes confirm the inclusion of the reader in the public SDL snapshot. */
        CHECK((preferences.known &
               (TKUI_SYSTEM_HIGH_CONTRAST | TKUI_SYSTEM_ANIMATIONS | TKUI_SYSTEM_CARET)) ==
              (TKUI_SYSTEM_HIGH_CONTRAST | TKUI_SYSTEM_ANIMATIONS | TKUI_SYSTEM_CARET));
        CHECK(!preferences.high_contrast && preferences.animations &&
              preferences.caret_interval == 600);
    }
    CHECK(preferences.wheel_lines == 3 && preferences.wheel_chars == 3);
    CHECK(preferences.drag_width == 4 && preferences.drag_height == 4);
#endif
    before = worker_preferences;
    thread = SDL_CreateThread(worker, "preferences wrong thread", NULL);
    CHECK(thread != NULL);
    if (thread)
    {
        SDL_WaitThread(thread, NULL);
        CHECK(worker_status == TKUI_SDL_THREAD);
        CHECK(memcmp(&before, &worker_preferences, sizeof(before)) == 0);
    }
    memset(&native, 0, sizeof(native));
    memset(&event, 0, sizeof(event));
    native.type = SDL_EVENT_SYSTEM_THEME_CHANGED;
    CHECK(SDL_PushEvent(&native));
    while (tkui_sdl_wait(&event, 0) == TKUI_SDL_OK)
    {
        if (event.type == TKUI_SDL_EVENT_SETTINGS_CHANGED)
        {
            CHECK(event.window == NULL && event.text == NULL);
            received = 1;
        }
    }
    CHECK(received);
    tkui_sdl_event_clear(&event);
#ifdef _WIN32
    test_windows_notifications();
#endif
    CHECK(tkui_sdl_shutdown() == TKUI_SDL_OK);
    return failures ? 1 : 0;
}
