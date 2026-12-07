/** @file test_sdl_app_message.c @brief System message contract without interactive dialog. */
#define SDL_MAIN_HANDLED
#include "../../src/platform/tkui_sdl_app_internal.h"
#include <tactik/tkui_utf8.h>
#include "../tkui_test_hooks.h"
#include <SDL3/SDL.h>
#include <stdio.h>
#include <string.h>

/** @brief Internal SDK substitution exists only in the test library. */
extern bool(SDLCALL *tkui_sdl_app_test_message_box)(const SDL_MessageBoxData *, int *);
static int failures, calls, answer, fail_sdk, expected_count, expected_default;
static tkui_app *application;
static tkui_window *expected_owner;
/** @brief A non-zero window includes a queue check within the replaced SDK. */
static SDL_Window *queue_owner;

/**
 * @brief Logs the violation independently of NDEBUG.
 * @param condition Nonzero on success.
 * @param expression A static string expression; not NULL.
 * @param line Source line number.
 * @return Returns nothing; increases the error counter.
 */
static void check(int condition, const char *expression, int line)
{
    if (!condition)
    {
        fprintf(stderr, "%d: %s\n", line, expression);
        ++failures;
    }
}

#define CHECK(expression) check(!!(expression), #expression, __LINE__)

/**
 * @brief Checks the ready SDK data and prevents re-login before returning the selected ID.
 * @param data Borrowing SDL settings, valid until returned; not NULL.
 * @param selected Required output ID; -1 simulates closing the window.
 * @return false if SDK failure is simulated, otherwise true; no dialog is opened.
 */
static bool SDLCALL show(const SDL_MessageBoxData *data, int *selected)
{
    int index;
    ++calls;
    CHECK(data->numbuttons == expected_count);
    CHECK(!strcmp(data->title, "Заголовок 🚀"));
    CHECK(!strcmp(data->message, "Текст\nВторая строка"));
    CHECK(!data->colorScheme);
    CHECK((data->flags & SDL_MESSAGEBOX_BUTTONS_LEFT_TO_RIGHT) != 0);
    CHECK(expected_owner ? data->window && SDL_GetWindowID(data->window) : !data->window);
    for (index = 0; index < data->numbuttons; ++index)
    {
        CHECK(!!(data->buttons[index].flags & SDL_MESSAGEBOX_BUTTON_RETURNKEY_DEFAULT) ==
              (index == expected_default));
        CHECK(!!(data->buttons[index].flags & SDL_MESSAGEBOX_BUTTON_ESCAPEKEY_DEFAULT) ==
              (expected_count == 1 || data->buttons[index].buttonID == TKUI_DIALOG_CANCEL));
        CHECK(data->buttons[index].text && data->buttons[index].text[0]);
    }
    CHECK(tkui_message_box_utf8(
              application, NULL, "", "", TKUI_MESSAGE_OK, TKUI_MESSAGE_ICON_NONE, 0) ==
          TKUI_DIALOG_NONE);
    CHECK(tkui_app_last_status(application) == TKUI_ERROR_ARGUMENT);
    tkui_app_destroy(application);
    CHECK(application->busy);
    if (queue_owner)
    {
        SDL_Event event = { 0 };
        event.type = SDL_EVENT_KEY_UP;
        event.key.windowID = SDL_GetWindowID(queue_owner);
        event.key.scancode = SDL_SCANCODE_RETURN;
        CHECK(SDL_PushEvent(&event));
        event.type = SDL_EVENT_WINDOW_CLOSE_REQUESTED;
        CHECK(SDL_PushEvent(&event));
    }
    *selected = answer;
    return !fail_sdk;
}

/**
 * @brief Tests the failure to call a dialog in a foreign thread without referring to the SDK.
 * @param context Borrowed application before join; not NULL.
 * @return Zero; violations are counted by the total counter after join synchronization.
 */
static int worker(void *context)
{
    CHECK(tkui_message_box_utf8(
              (tkui_app *)context, NULL, "", "", TKUI_MESSAGE_OK, TKUI_MESSAGE_ICON_NONE, 0) ==
          TKUI_DIALOG_NONE);
    return 0;
}

/**
 * @brief Tests the removal of owner input on success, cancel, and failure of both string APIs.
 * @param owner Live window application; not NULL, borrowed until returned.
 * @return Returns nothing; restores the replacement settings and clears the test queue.
 */
static void test_modal_queue(tkui_window *owner)
{
    void *native = NULL;
    int ownerless, classic, outcome;
    CHECK(tkui_sdl_window_native_handle(owner->native, &native) == TKUI_SDL_OK);
    queue_owner = (SDL_Window *)native;
    expected_count = 1;
    expected_default = 0;
    for (ownerless = 0; ownerless < 2; ++ownerless)
    {
        expected_owner = ownerless ? NULL : owner;
        for (classic = 0; classic < 2; ++classic)
        {
            for (outcome = 0; outcome < 3; ++outcome)
            {
                tkui_dialog_result result;
                SDL_Event event;
                int count;
                answer = outcome == 1 ? -1 : TKUI_DIALOG_OK;
                fail_sdk = outcome == 2;
                SDL_PumpEvents();
                SDL_FlushEvents(SDL_EVENT_FIRST, SDL_EVENT_LAST);
                result = classic ? tkui_message_box(application,
                                                    expected_owner,
                                                    L"Заголовок 🚀",
                                                    L"Текст\nВторая строка",
                                                    TKUI_MESSAGE_OK,
                                                    TKUI_MESSAGE_ICON_NONE,
                                                    0)
                                 : tkui_message_box_utf8(application,
                                                         expected_owner,
                                                         "Заголовок 🚀",
                                                         "Текст\nВторая строка",
                                                         TKUI_MESSAGE_OK,
                                                         TKUI_MESSAGE_ICON_NONE,
                                                         0);
                CHECK(result == (outcome == 0   ? TKUI_DIALOG_OK
                                 : outcome == 1 ? TKUI_DIALOG_CANCEL
                                                : TKUI_DIALOG_NONE));
                CHECK(tkui_app_last_status(application) ==
                      (fail_sdk ? TKUI_ERROR_PLATFORM : TKUI_OK));
                count = SDL_PeepEvents(&event, 1, SDL_GETEVENT, SDL_EVENT_KEY_UP, SDL_EVENT_KEY_UP);
                CHECK(count == ownerless);
                CHECK(SDL_HasEvent(SDL_EVENT_WINDOW_CLOSE_REQUESTED));
            }
        }
    }
    queue_owner = NULL;
    expected_owner = owner;
    answer = TKUI_DIALOG_OK;
    fail_sdk = 0;
    SDL_FlushEvents(SDL_EVENT_FIRST, SDL_EVENT_LAST);
}

/**
 * @brief Checks all sets, responses, Unicode, owner, and memory/SDK/stream failures.
 * @param argc The number of arguments; the second argument includes the actual system smoke dialog.
 * @param argv Borrowing process arguments; --native expects Enter confirmation.
 * @return Zero on success, one on failure; releases windows and all time strings.
 */
int main(int argc, char **argv)
{
    static const int counts[] = { 1, 2, 2, 3, 2, 3 };
    static const int answers[][3] = { { 1, 0, 0 }, { 1, 2, 0 }, { 6, 7, 0 },
                                      { 6, 7, 2 }, { 4, 2, 0 }, { 3, 4, 5 } };
    const char *title = "Заголовок 🚀", *text = "Текст\nВторая строка";
    size_t live = tkui_test_live_allocations();
    tkui_window *owner;
    tkui_app *other;
    SDL_Thread *thread;
    int set, button, previous_calls;
    application = tkui_app_create();
    CHECK(application);
    if (!application)
    {
        return 1;
    }
    owner = tkui_window_create_utf8(application, "message owner", 200, 100);
    if (argc == 2 && !strcmp(argv[1], "--native"))
    {
        /* The actual SDK is tested separately from the deterministic configuration substitution. */
        tkui_window_show(owner);
        CHECK(tkui_message_box_utf8(application,
                                    owner,
                                    "tactik-sdl-message-smoke",
                                    "Unicode: Привет 🚀\nPress Enter to choose Retry.",
                                    TKUI_MESSAGE_ABORT_RETRY_IGNORE,
                                    TKUI_MESSAGE_ICON_INFORMATION,
                                    1) == TKUI_DIALOG_RETRY);
        CHECK(tkui_app_last_status(application) == TKUI_OK);
        tkui_app_destroy(application);
        CHECK(tkui_test_live_allocations() == live);
        return failures ? 1 : 0;
    }
    other = tkui_app_create();
    CHECK(owner && other);
    tkui_sdl_app_test_message_box = show;
    for (set = 0; set < 6; ++set)
    {
        expected_count = counts[set];
        for (button = 0; button < counts[set]; ++button)
        {
            expected_default = button;
            expected_owner = button & 1 ? NULL : owner;
            answer = answers[set][button];
            CHECK(tkui_message_box_utf8(application,
                                        expected_owner,
                                        title,
                                        text,
                                        (tkui_message_box_buttons)set,
                                        (tkui_message_box_icon)(set % 5),
                                        button) == (tkui_dialog_result)answer);
            CHECK(tkui_app_last_status(application) == TKUI_OK);
        }
    }
    expected_count = 1;
    expected_default = 0;
    expected_owner = owner;
    answer = TKUI_DIALOG_OK;
    CHECK(tkui_message_box(application,
                           owner,
                           L"Заголовок 🚀",
                           L"Текст\nВторая строка",
                           TKUI_MESSAGE_OK,
                           TKUI_MESSAGE_ICON_NONE,
                           0) == TKUI_DIALOG_OK);
    previous_calls = calls;
    for (button = 0; button < 2; ++button)
    {
        tkui_test_fail_allocations_after(button);
        CHECK(tkui_message_box(application,
                               owner,
                               L"Title",
                               L"Text",
                               TKUI_MESSAGE_OK,
                               TKUI_MESSAGE_ICON_NONE,
                               0) == TKUI_DIALOG_NONE);
        CHECK(tkui_app_last_status(application) == TKUI_ERROR_MEMORY);
        tkui_test_reset_allocations();
    }
    CHECK(tkui_message_box_utf8(
              application, owner, "\xff", text, TKUI_MESSAGE_OK, TKUI_MESSAGE_ICON_NONE, 0) ==
          TKUI_DIALOG_NONE);
    CHECK(tkui_message_box_utf8(
              application, owner, NULL, text, TKUI_MESSAGE_OK, TKUI_MESSAGE_ICON_NONE, 0) ==
          TKUI_DIALOG_NONE);
    for (set = -1; set <= 6; ++set)
    {
        CHECK(tkui_message_box_utf8(application,
                                    owner,
                                    title,
                                    text,
                                    (tkui_message_box_buttons)set,
                                    TKUI_MESSAGE_ICON_NONE,
                                    set >= 0 && set < 6 ? counts[set] : 0) == TKUI_DIALOG_NONE);
    }
    CHECK(tkui_message_box_utf8(
              other, owner, title, text, TKUI_MESSAGE_OK, TKUI_MESSAGE_ICON_NONE, 0) ==
          TKUI_DIALOG_NONE);
    tkui_set_enabled(owner, 0);
    CHECK(tkui_message_box_utf8(
              application, owner, title, text, TKUI_MESSAGE_OK, TKUI_MESSAGE_ICON_NONE, 0) ==
          TKUI_DIALOG_NONE);
    tkui_set_enabled(owner, 1);
    owner->state.update_depth = 1;
    CHECK(tkui_message_box_utf8(
              application, owner, title, text, TKUI_MESSAGE_OK, TKUI_MESSAGE_ICON_NONE, 0) ==
          TKUI_DIALOG_NONE);
    owner->state.update_depth = 0;
    CHECK(tkui_message_box_utf8(
              application, owner, title, text, TKUI_MESSAGE_OK, (tkui_message_box_icon)-1, 0) ==
          TKUI_DIALOG_NONE);
    CHECK(tkui_message_box_utf8(
              application, owner, title, text, TKUI_MESSAGE_OK, TKUI_MESSAGE_ICON_NONE, -1) ==
          TKUI_DIALOG_NONE);
    thread = SDL_CreateThread(worker, "message thread", application);
    CHECK(thread);
    if (thread)
    {
        SDL_WaitThread(thread, NULL);
    }
    CHECK(calls == previous_calls);
    answer = -1;
    CHECK(tkui_message_box_utf8(
              application, owner, title, text, TKUI_MESSAGE_OK, TKUI_MESSAGE_ICON_NONE, 0) ==
          TKUI_DIALOG_CANCEL);
    answer = TKUI_DIALOG_NO;
    CHECK(tkui_message_box_utf8(
              application, owner, title, text, TKUI_MESSAGE_OK, TKUI_MESSAGE_ICON_NONE, 0) ==
          TKUI_DIALOG_NONE);
    CHECK(tkui_app_last_status(application) == TKUI_ERROR_PLATFORM);
    fail_sdk = 1;
    CHECK(tkui_message_box_utf8(
              application, owner, title, text, TKUI_MESSAGE_OK, TKUI_MESSAGE_ICON_NONE, 0) ==
          TKUI_DIALOG_NONE);
    CHECK(tkui_app_last_status(application) == TKUI_ERROR_PLATFORM);
    test_modal_queue(owner);
    tkui_sdl_app_test_message_box = NULL;
    tkui_app_destroy(other);
    tkui_app_destroy(application);
    CHECK(tkui_test_live_allocations() == live);
    return failures ? 1 : 0;
}
