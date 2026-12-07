/** @file test_sdl_app_file.c @brief File API contract, other stream callback and OOM. */
#define SDL_MAIN_HANDLED
#include "../../src/platform/tkui_sdl_app_internal.h"
#include <tactik/tkui_utf8_types.h>
#include <tactik/tkui_utf8.h>
#include <tactik/tkui_unicode.h>
#include "../tkui_test_hooks.h"
#include <SDL3/SDL.h>
#include <stdio.h>
#include <string.h>
#include <wchar.h>
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <shlobj.h>
#endif

/** @brief Internal replacement of the validation SDK only. */
extern void(SDLCALL *tkui_sdl_app_test_file_dialog)(SDL_FileDialogType,
                                                    SDL_DialogFileCallback,
                                                    void *,
                                                    SDL_PropertiesID);
static int failures, calls, response, threaded;
static tkui_app *application;
static SDL_Thread *thread;
static SDL_DialogFileCallback pending_callback;
static void *pending_context;
static SDL_FileDialogType expected_type;
static int expected_filters;
static const char *expected_location;
static void *expected_native_owner;
/** @brief Windows to check the input accumulated within the replaced SDK. */
static SDL_Window *queue_owner, *queue_other;

/**
 * @brief Record a failed check even when NDEBUG is defined.
 * @param condition Nonzero on success.
 * @param expression Static description of the check; not NULL.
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
 * @brief Adds owner and other window input, old key, and lifecycle events.
 * @return It returns nothing; it does not call runner and user callbacks.
 */
static void queue_dialog_events(void)
{
    SDL_Event event = { 0 };
    event.type = SDL_EVENT_KEY_DOWN;
    event.key.windowID = SDL_GetWindowID(queue_owner);
    event.key.scancode = SDL_SCANCODE_A;
    CHECK(SDL_PushEvent(&event));
    event.common.timestamp = 1;
    event.key.scancode = SDL_SCANCODE_B;
    CHECK(SDL_PushEvent(&event));
    event.common.timestamp = 0;
    event.key.windowID = SDL_GetWindowID(queue_other);
    event.key.scancode = SDL_SCANCODE_C;
    CHECK(SDL_PushEvent(&event));
    memset(&event, 0, sizeof(event));
    event.type = SDL_EVENT_TEXT_INPUT;
    event.text.windowID = SDL_GetWindowID(queue_owner);
    event.text.text = "🚀";
    CHECK(SDL_PushEvent(&event));
    memset(&event, 0, sizeof(event));
    event.type = SDL_EVENT_MOUSE_BUTTON_UP;
    event.button.windowID = SDL_GetWindowID(queue_owner);
    event.button.button = SDL_BUTTON_LEFT;
    CHECK(SDL_PushEvent(&event));
    memset(&event, 0, sizeof(event));
    event.type = SDL_EVENT_WINDOW_CLOSE_REQUESTED;
    event.window.windowID = SDL_GetWindowID(queue_owner);
    CHECK(SDL_PushEvent(&event));
    event.type = SDL_EVENT_WINDOW_RESIZED;
    CHECK(SDL_PushEvent(&event));
    memset(&event, 0, sizeof(event));
    event.type = SDL_EVENT_QUIT;
    CHECK(SDL_PushEvent(&event));
}

/**
 * @brief Passes the temporary response strings and destroys them after the SDK callback.
 * @param unused Not used, NULL is allowed; state is retained by synchronous call.
 * @return Zero; runs in the UI or a separate thread and does not call the application.
 */
static int deliver(void *unused)
{
    char first[] = "/Папка/е́-🚀.txt";
    const char *paths[] = { first, "/second.png", NULL };
    const char *cancel[] = { NULL };
    (void)unused;
    if (response == 1)
    {
        pending_callback(pending_context, cancel, -1);
    }
    else if (response == 2)
    {
        pending_callback(pending_context, NULL, -1);
    }
    else
    {
        if (response == 3)
        {
            paths[0] = "\xFF";
        }
        else if (response == 5)
        {
            paths[0] = "";
        }
        pending_callback(pending_context, paths, response == 4 ? 128 : expected_filters ? 1 : -1);
    }
    memset(first, '!', sizeof(first) - 1);
    return 0;
}

/**
 * @brief Tests the SDK-ready properties and simulates a synchronous/asynchronous response.
 * @param type The expected type of dialogue.
 * @param callback Required SDK temporary response acceptance function.
 * @param context Borrowing context before callback return; not NULL.
 * @param properties Live set of SDL properties before the callback is completed.
 * @return Returns nothing; is called only from the UI thread.
 */
static void SDLCALL show(SDL_FileDialogType type,
                         SDL_DialogFileCallback callback,
                         void *context,
                         SDL_PropertiesID properties)
{
    const SDL_DialogFileFilter *filters = (const SDL_DialogFileFilter *)SDL_GetPointerProperty(
        properties, SDL_PROP_FILE_DIALOG_FILTERS_POINTER, NULL);
    tkui_file_selection_utf8 ignored = { 0 };
    tkui_file_dialog_options_utf8 options = { 0 };
    ++calls;
    CHECK(type == expected_type);
    CHECK(SDL_GetNumberProperty(properties, SDL_PROP_FILE_DIALOG_NFILTERS_NUMBER, -1) ==
          expected_filters);
    CHECK(SDL_GetPointerProperty(properties, SDL_PROP_FILE_DIALOG_WINDOW_POINTER, NULL) ==
          expected_native_owner);
    CHECK(!strcmp(SDL_GetStringProperty(properties, SDL_PROP_FILE_DIALOG_LOCATION_STRING, ""),
                  expected_location ? expected_location : ""));
    if (expected_filters)
    {
        CHECK(filters && !strcmp(filters[0].pattern, "png;tar.gz"));
        CHECK(filters && !strcmp(filters[1].pattern, "*"));
        CHECK(filters && !strcmp(filters[0].name, "Изображения 🚀"));
    }
    CHECK(tkui_file_dialog_show_utf8(application, NULL, &options, &ignored) == TKUI_DIALOG_NONE);
    CHECK(tkui_app_last_status(application) == TKUI_ERROR_ARGUMENT);
    tkui_app_destroy(application);
    CHECK(application->busy);
    pending_callback = callback;
    pending_context = context;
    if (queue_owner)
    {
        queue_dialog_events();
    }
    if (threaded)
    {
        thread = SDL_CreateThread(deliver, "file-reply", NULL);
        CHECK(thread);
        if (!thread)
        {
            deliver(NULL);
        }
    }
    else
    {
        deliver(NULL);
    }
}

/**
 * @brief Triggers a synchronous/deferred response, cancel, and each own memory failure.
 * @return Returns nothing; releases the results and attaches the SDK stream.
 */
static void test_results(void)
{
    tkui_file_dialog_filter_utf8 filters[] = { { "Изображения 🚀", "*.png;*.tar.gz" },
                                               { "Все", "*.*" } };
    tkui_file_dialog_options_utf8 options = { 0 };
    tkui_file_selection_utf8 selected = { 0 };
    size_t failure;
    options.filters = filters;
    options.filter_count = 2;
    options.flags = TKUI_FILE_DIALOG_MULTI_SELECT;
    options.title = "Выбрать 🚀";
    options.accept_label = "Открыть";
    expected_type = SDL_FILEDIALOG_OPENFILE;
    expected_filters = 2;
    CHECK(tkui_file_dialog_show_utf8(application, NULL, &options, &selected) == TKUI_DIALOG_OK);
    CHECK(selected.path_count == 2 && selected.filter_index == 1);
    CHECK(selected.paths && !strcmp(selected.paths[0], "/Папка/е́-🚀.txt"));
    threaded = 1;
    CHECK(tkui_file_dialog_show_utf8(application, NULL, &options, &selected) == TKUI_DIALOG_OK);
    if (thread)
    {
        SDL_WaitThread(thread, NULL);
        thread = NULL;
    }
    threaded = 0;
    for (response = 1; response <= 5; ++response)
    {
        char **previous = selected.paths;
        size_t live = tkui_test_live_allocations();
        CHECK(tkui_file_dialog_show_utf8(application, NULL, &options, &selected) ==
              (response == 1 ? TKUI_DIALOG_CANCEL : TKUI_DIALOG_NONE));
        CHECK(selected.paths == previous && selected.path_count == 2);
        CHECK(tkui_test_live_allocations() == live);
    }
    response = 0;
    /* Two filters and two arrays of three allocations: each failure retains the previous result. */
    for (failure = 0; failure < 8; ++failure)
    {
        char **previous = selected.paths;
        size_t live = tkui_test_live_allocations();
        tkui_test_fail_allocations_after(failure);
        CHECK(tkui_file_dialog_show_utf8(application, NULL, &options, &selected) ==
              TKUI_DIALOG_NONE);
        CHECK(tkui_app_last_status(application) == TKUI_ERROR_MEMORY);
        CHECK(selected.paths == previous && selected.path_count == 2);
        CHECK(tkui_test_live_allocations() == live);
        tkui_test_reset_allocations();
    }
    tkui_file_selection_clear_utf8(&selected);
}

/**
 * @brief Checks classic Unicode and disables unsupported/incorrect settings before SDK.
 * @return Returns nothing; releases both results.
 */
static void test_options(void)
{
    tkui_file_dialog_options_utf8 options = { 0 };
    tkui_file_selection_utf8 selected = { 0 };
    tkui_file_dialog_options classic = { 0 };
    tkui_file_selection wide = { 0 };
    size_t failure;
    int previous = calls;
    options.flags = TKUI_FILE_DIALOG_SHOW_HIDDEN;
    CHECK(tkui_file_dialog_show_utf8(application, NULL, &options, &selected) == TKUI_DIALOG_NONE);
    CHECK(tkui_app_last_status(application) == TKUI_ERROR_UNSUPPORTED && calls == previous);
    options.flags = 0;
    options.default_extension = "txt";
    CHECK(tkui_file_dialog_show_utf8(application, NULL, &options, &selected) == TKUI_DIALOG_NONE);
    CHECK(tkui_app_last_status(application) == TKUI_ERROR_UNSUPPORTED && calls == previous);
    options.default_extension = NULL;
    options.title = "\xFF";
    tkui_test_fail_allocations_after(0);
    CHECK(tkui_file_dialog_show_utf8(application, NULL, &options, &selected) == TKUI_DIALOG_NONE);
    CHECK(tkui_app_last_status(application) == TKUI_ERROR_ARGUMENT && calls == previous);
    tkui_test_reset_allocations();
    expected_filters = 0;
    classic.title = L"Выбрать 🚀";
    classic.flags = TKUI_FILE_DIALOG_MULTI_SELECT;
    CHECK(tkui_file_dialog_show(application, NULL, &classic, &wide) == TKUI_DIALOG_OK);
    CHECK(wide.path_count == 2 && wide.paths && !wcscmp(wide.paths[0], L"/Папка/е́-🚀.txt"));
    for (failure = 0; failure < 10; ++failure)
    {
        wchar_t **previous_paths = wide.paths;
        size_t live = tkui_test_live_allocations();
        tkui_test_fail_allocations_after(failure);
        CHECK(tkui_file_dialog_show(application, NULL, &classic, &wide) == TKUI_DIALOG_NONE);
        CHECK(tkui_app_last_status(application) == TKUI_ERROR_MEMORY);
        CHECK(wide.paths == previous_paths && wide.path_count == 2);
        CHECK(tkui_test_live_allocations() == live);
        tkui_test_reset_allocations();
    }
    response = 1;
    classic.flags = 0;
    classic.mode = TKUI_FILE_DIALOG_SAVE;
    expected_type = SDL_FILEDIALOG_SAVEFILE;
    CHECK(tkui_file_dialog_show(application, NULL, &classic, &wide) == TKUI_DIALOG_CANCEL);
    classic.mode = TKUI_FILE_DIALOG_FOLDER;
    expected_type = SDL_FILEDIALOG_OPENFOLDER;
    CHECK(tkui_file_dialog_show(application, NULL, &classic, &wide) == TKUI_DIALOG_CANCEL);
    CHECK(wide.path_count == 2);
    tkui_file_selection_clear(&wide);
    tkui_file_selection_clear_utf8(&selected);
}

/**
 * @brief Checks owner, update/disabled/foreign application and home folder/name.
 * @return Returns nothing; releases the windows, the application, and the result.
 */
static void test_owner(void)
{
    tkui_window *owner = tkui_window_create_utf8(application, "file owner", 200, 120);
    tkui_app *other = tkui_app_create();
    tkui_file_dialog_options_utf8 options = { 0 };
    tkui_file_selection_utf8 selected = { 0 };
    int before = calls;
    CHECK(owner && other);
    if (!owner || !other)
    {
        tkui_app_destroy(other);
        return;
    }
    expected_type = SDL_FILEDIALOG_OPENFILE;
    expected_filters = 0;
    response = 1;
    CHECK(tkui_file_dialog_show_utf8(other, owner, &options, &selected) == TKUI_DIALOG_NONE);
    CHECK(calls == before);
    tkui_set_enabled(owner, 0);
    CHECK(tkui_file_dialog_show_utf8(application, owner, &options, &selected) == TKUI_DIALOG_NONE);
    CHECK(calls == before);
    tkui_set_enabled(owner, 1);
    CHECK(tkui_window_begin_update(owner) == TKUI_OK);
    CHECK(tkui_file_dialog_show_utf8(application, owner, &options, &selected) == TKUI_DIALOG_NONE);
    CHECK(calls == before);
    CHECK(tkui_window_end_update(owner) == TKUI_OK);
    CHECK(tkui_sdl_window_native_handle(owner->native, &expected_native_owner) == TKUI_SDL_OK);
    options.initial_directory = ".";
    options.initial_file_name = "Выбор 🚀.txt";
    expected_location = "./Выбор 🚀.txt";
    CHECK(tkui_file_dialog_show_utf8(application, owner, &options, &selected) ==
          TKUI_DIALOG_CANCEL);
    options.initial_file_name = "";
    expected_location = "./";
    CHECK(tkui_file_dialog_show_utf8(application, owner, &options, &selected) ==
          TKUI_DIALOG_CANCEL);
    options.initial_file_name = "/absolute.txt";
    expected_location = "/absolute.txt";
    CHECK(tkui_file_dialog_show_utf8(application, owner, &options, &selected) ==
          TKUI_DIALOG_CANCEL);
    options.initial_directory = "";
    options.initial_file_name = "";
    expected_location = "";
    CHECK(tkui_file_dialog_show_utf8(application, owner, &options, &selected) ==
          TKUI_DIALOG_CANCEL);
    expected_location = NULL;
    expected_native_owner = NULL;
    options.initial_directory = "tactik-file-dialog-missing-directory-927D58";
    before = calls;
    CHECK(tkui_file_dialog_show_utf8(application, NULL, &options, &selected) == TKUI_DIALOG_NONE);
    CHECK(tkui_app_last_status(application) == TKUI_ERROR_IO && calls == before);
    tkui_app_destroy(other);
    tkui_window_destroy(owner);
    tkui_file_selection_clear_utf8(&selected);
}

/**
 * @brief Checks for exclusion of input during selection, cancellation, and save-others-queue errors.
 * @return Returns nothing; releases the windows and the result, restores the SDK substitution.
 */
static void test_modal_queue(void)
{
    tkui_window *owner = tkui_window_create_utf8(application, "modal owner", 200, 120);
    tkui_window *other = tkui_window_create_utf8(application, "other window", 200, 120);
    tkui_file_dialog_options_utf8 options = { 0 };
    tkui_file_selection_utf8 selected = { 0 };
    int ownerless;
    void *native = NULL;
    CHECK(owner && other);
    if (!owner || !other)
    {
        tkui_window_destroy(owner);
        tkui_window_destroy(other);
        return;
    }
    CHECK(tkui_sdl_window_native_handle(owner->native, &native) == TKUI_SDL_OK);
    queue_owner = (SDL_Window *)native;
    CHECK(tkui_sdl_window_native_handle(other->native, &native) == TKUI_SDL_OK);
    queue_other = (SDL_Window *)native;
    options.flags = TKUI_FILE_DIALOG_MULTI_SELECT;
    for (ownerless = 0; ownerless < 2; ++ownerless)
    {
        expected_native_owner = ownerless ? NULL : queue_owner;
        for (response = 0; response <= 2; ++response)
        {
            SDL_Event keys[4];
            int count;
            SDL_PumpEvents();
            SDL_FlushEvents(SDL_EVENT_FIRST, SDL_EVENT_LAST);
            CHECK(tkui_file_dialog_show_utf8(
                      application, ownerless ? NULL : owner, &options, &selected) ==
                  (response == 0   ? TKUI_DIALOG_OK
                   : response == 1 ? TKUI_DIALOG_CANCEL
                                   : TKUI_DIALOG_NONE));
            count = SDL_PeepEvents(keys, 4, SDL_GETEVENT, SDL_EVENT_KEY_DOWN, SDL_EVENT_KEY_DOWN);
            CHECK(count == (ownerless ? 3 : 2));
            if (count == (ownerless ? 3 : 2))
            {
                /* The old key and the foreign window keep the order, the new owner keys disappear. */
                CHECK(keys[count - 2].key.scancode == SDL_SCANCODE_B);
                CHECK(keys[count - 1].key.scancode == SDL_SCANCODE_C);
            }
            CHECK(SDL_HasEvent(SDL_EVENT_TEXT_INPUT) == !!ownerless);
            CHECK(SDL_HasEvent(SDL_EVENT_MOUSE_BUTTON_UP) == !!ownerless);
            CHECK(SDL_HasEvent(SDL_EVENT_WINDOW_CLOSE_REQUESTED));
            CHECK(SDL_HasEvent(SDL_EVENT_WINDOW_RESIZED));
            CHECK(SDL_HasEvent(SDL_EVENT_QUIT));
        }
    }
    queue_owner = queue_other = NULL;
    expected_native_owner = NULL;
    response = 0;
    SDL_FlushEvents(SDL_EVENT_FIRST, SDL_EVENT_LAST);
    tkui_file_selection_clear_utf8(&selected);
    tkui_window_destroy(other);
    tkui_window_destroy(owner);
}

/** @brief The test session lives until the SDK response stream is joined; it is changed only by the UI thread. */
typedef struct modal_case
{
    tkui_window *owner, *other;
    SDL_AtomicInt serviced;
    int action, delivered, owner_events;
    SDL_DialogFileCallback callback;
    void *context;
} modal_case;

static modal_case *modal_current;

/**
 * @brief Terminates the SDK response after another window is processed or a limited wait.
 * @param context Borrowed modal_case from WaitThread; not NULL.
 * @return Zero; does not read the tree, does not call the application API, and does not call the common allocator.
 */
static int modal_reply(void *context)
{
    modal_case *value = (modal_case *)context;
    const char *paths[] = { "/modal.txt", NULL };
    Uint64 started = SDL_GetTicks();
    while (!SDL_GetAtomicInt(&value->serviced) && SDL_GetTicks() - started < 1000)
    {
        SDL_Delay(1);
    }
    value->callback(value->context, paths, -1);
    return 0;
}

/**
 * @brief Simulates the deferred SDK response and the new input of two real windows.
 * @param type The type of SDK dialog; OPENFILE in this test.
 * @param callback Mandatory response receiver; held until modal_reply is complete.
 * @param context Borrowing callback context; not NULL.
 * @param properties SDK properties before return; not NULL, not changed.
 * @return Returns nothing; the thread always ends the callback, even if the runner fails.
 */
static void SDLCALL modal_show(SDL_FileDialogType type,
                               SDL_DialogFileCallback callback,
                               void *context,
                               SDL_PropertiesID properties)
{
    modal_case *value = modal_current;
    SDL_Event event = { 0 };
    void *native = NULL;
    (void)properties;
    CHECK(type == SDL_FILEDIALOG_OPENFILE);
    CHECK(application->busy && application->state.dispatch_depth);
    value->callback = callback;
    value->context = context;
    CHECK(tkui_sdl_window_native_handle(value->owner->native, &native) == TKUI_SDL_OK);
    event.type = SDL_EVENT_KEY_DOWN;
    event.key.windowID = SDL_GetWindowID((SDL_Window *)native);
    event.key.key = SDLK_RETURN;
    CHECK(SDL_PushEvent(&event));
    event.type = SDL_EVENT_WINDOW_CLOSE_REQUESTED;
    CHECK(SDL_PushEvent(&event));
    CHECK(tkui_sdl_window_native_handle(value->other->native, &native) == TKUI_SDL_OK);
    event.window.windowID = SDL_GetWindowID((SDL_Window *)native);
    CHECK(SDL_PushEvent(&event));
    event.type = SDL_EVENT_QUIT;
    CHECK(SDL_PushEvent(&event));
    thread = SDL_CreateThread(modal_reply, "modal-reply", value);
    CHECK(thread);
    if (!thread)
    {
        const char *paths[] = { NULL };
        callback(context, paths, -1);
    }
}

/**
 * @brief Checks for a permitted public callback of another window during SDK waiting.
 * @param event Borrowed UTF-8 snapshot; not NULL, CLOSE undo preserves other.
 * @param context Borrowed modal_case until the test is completed; not NULL.
 * @return Returns nothing; action=1 closes owner, 2 starts update, 3 starts OOM.
 */
static void modal_receive(tkui_event_utf8 *event, void *context)
{
    modal_case *value = (modal_case *)context;
    tkui_file_dialog_options_utf8 options = { 0 };
    tkui_file_selection_utf8 ignored = { 0 };
    if (event->type != TKUI_CLOSE)
    {
        return;
    }
    event->cancel = 1;
    if (event->source == value->owner)
    {
        ++value->owner_events;
        return;
    }
    ++value->delivered;
    CHECK(event->source == value->other);
    {
        void *native = NULL;
        SDL_Surface *surface;
        Uint8 red = 0, green = 0, blue = 0, alpha = 0;
        tkui_color background = value->other->state.app->state.effective_theme.background;
        CHECK(tkui_sdl_window_native_handle(value->other->native, &native) == TKUI_SDL_OK);
        surface = SDL_GetWindowSurface((SDL_Window *)native);
        CHECK(surface && SDL_ReadSurfacePixel(surface, 0, 0, &red, &green, &blue, &alpha));
        CHECK(red == ((background >> 16) & 255) && green == ((background >> 8) & 255) &&
              blue == (background & 255));
    }
    CHECK(tkui_set_text_utf8(value->other, "served 🚀") == TKUI_OK);
    CHECK(tkui_file_dialog_show_utf8(application, NULL, &options, &ignored) == TKUI_DIALOG_NONE);
    CHECK(tkui_app_last_status(application) == TKUI_ERROR_ARGUMENT && !ignored.paths);
    CHECK(tkui_message_box_utf8(
              application, NULL, "nested", "blocked", TKUI_MESSAGE_OK, TKUI_MESSAGE_ICON_NONE, 0) ==
          TKUI_DIALOG_NONE);
    CHECK(tkui_app_last_status(application) == TKUI_ERROR_ARGUMENT);
    tkui_app_destroy(application);
    CHECK(tkui_app_last_status(application) == TKUI_ERROR_ARGUMENT);
    if (value->action == 1)
    {
        tkui_window_destroy(value->owner);
        CHECK(value->owner->state.dead && value->owner->native);
    }
    else if (value->action == 2)
    {
        CHECK(tkui_window_begin_update(value->other) == TKUI_OK);
    }
    else if (value->action == 3)
    {
        /* The SDK response uses its own allocator and must finish even with OOM TUI. */
        tkui_test_fail_allocations_after(0);
    }
    SDL_SetAtomicInt(&value->serviced, 1);
}

/**
 * @brief Checks the runner of other windows/applications, nested guard and owner removal.
 * @return Returns nothing; runs both APIs and all cleanup, checks queue and result.
 */
static void test_modal_runner(void)
{
    int classic, mode, action;
    tkui_sdl_app_test_file_dialog = modal_show;
    for (classic = 0; classic < 2; ++classic)
    {
        for (mode = 0; mode < 4; ++mode)
        {
            int separate = mode / 2;
            int ownerless = mode % 2;
            tkui_app *other_app = separate ? tkui_app_create() : application;
            CHECK(other_app);
            if (!other_app)
            {
                continue;
            }
            for (action = 0; action < 4; ++action)
            {
                modal_case value = { 0 };
                tkui_file_dialog_options_utf8 options = { 0 };
                tkui_file_dialog_options wide_options = { 0 };
                tkui_file_selection_utf8 selected = { 0 };
                tkui_file_selection wide_selected = { 0 };
                tkui_dialog_result result;
                int changed = action < 2 && (action != 1 || ownerless);
                value.owner = tkui_window_create_utf8(application, "modal owner", 200, 120);
                value.other = tkui_window_create_utf8(other_app, "modal other", 200, 120);
                value.action = action;
                CHECK(value.owner && value.other);
                if (!value.owner || !value.other)
                {
                    tkui_window_destroy(value.owner);
                    tkui_window_destroy(value.other);
                    continue;
                }
                CHECK(tkui_on_event_utf8(value.owner, modal_receive, &value, NULL) == TKUI_OK);
                CHECK(tkui_on_event_utf8(value.other, modal_receive, &value, NULL) == TKUI_OK);
                tkui_window_show(value.other);
                /* The different ready frame should be updated by the common prepare to CLOSE callback. */
                CHECK(tkui_sdl_canvas_render(value.other->canvas,
                                             other_app->state.effective_theme.background ^ 0xffffff,
                                             NULL,
                                             NULL) == TKUI_SDL_OK);
                tkui_sdl_app_test_file_dialog = show;
                options.flags = TKUI_FILE_DIALOG_MULTI_SELECT;
                wide_options.flags = TKUI_FILE_DIALOG_MULTI_SELECT;
                CHECK((classic
                           ? tkui_file_dialog_show(application, NULL, &wide_options, &wide_selected)
                           : tkui_file_dialog_show_utf8(application, NULL, &options, &selected)) ==
                      TKUI_DIALOG_OK);
                options.flags = 0;
                wide_options.flags = 0;
                tkui_sdl_app_test_file_dialog = modal_show;
                modal_current = &value;
                SDL_PumpEvents();
                SDL_FlushEvents(SDL_EVENT_FIRST, SDL_EVENT_LAST);
                result =
                    classic ? tkui_file_dialog_show(application,
                                                    ownerless ? NULL : value.owner,
                                                    &wide_options,
                                                    &wide_selected)
                            : tkui_file_dialog_show_utf8(
                                  application, ownerless ? NULL : value.owner, &options, &selected);
                if (thread)
                {
                    SDL_WaitThread(thread, NULL);
                    thread = NULL;
                }
                tkui_test_reset_allocations();
                CHECK(value.delivered == 1 && value.owner_events == ownerless);
                CHECK(result == (action >= 2 ? TKUI_DIALOG_NONE
                                 : !changed  ? TKUI_DIALOG_CANCEL
                                             : TKUI_DIALOG_OK));
                CHECK(tkui_app_last_status(application) == (action == 3   ? TKUI_ERROR_MEMORY
                                                            : action == 2 ? TKUI_ERROR_ARGUMENT
                                                                          : TKUI_OK));
                CHECK(classic ? wide_selected.path_count == (size_t)(changed ? 1 : 2)
                              : selected.path_count == (size_t)(changed ? 1 : 2));
                CHECK(classic
                          ? wide_selected.paths &&
                                !wcscmp(wide_selected.paths[0],
                                        changed ? L"/modal.txt" : L"/Папка/е́-🚀.txt")
                          : selected.paths && !strcmp(selected.paths[0],
                                                      changed ? "/modal.txt" : "/Папка/е́-🚀.txt"));
                CHECK(SDL_HasEvent(SDL_EVENT_QUIT));
                if (action == 2)
                {
                    CHECK(tkui_window_end_update(value.other) == TKUI_OK);
                }
                if (action == 1)
                {
                    CHECK(!value.owner->native);
                }
                else if (!ownerless)
                {
                    CHECK(SDL_HasEvent(SDL_EVENT_WINDOW_CLOSE_REQUESTED));
                }
                tkui_file_selection_clear(&wide_selected);
                tkui_file_selection_clear_utf8(&selected);
                SDL_FlushEvents(SDL_EVENT_FIRST, SDL_EVENT_LAST);
                tkui_window_destroy(value.other);
                tkui_window_destroy(value.owner);
                modal_current = NULL;
            }
            if (separate)
            {
                tkui_app_destroy(other_app);
            }
        }
    }
    tkui_sdl_app_test_file_dialog = show;
}

#ifdef _WIN32
/** @brief Address of the native dialog; the strings are borrowed before joining the worker. */
typedef struct native_case
{
    const wchar_t *title;
    HWND owner;
    HWND found;
    int accept;
    const wchar_t *folder;
    const wchar_t *file; /**< Borrowed absolute path of its own fixture or NULL. */
} native_case;

/** @brief Looking for the unique BROWSEINFO caption that Windows places inside the window. */
typedef struct native_title_search
{
    const wchar_t *title;
    int found;
} native_title_search;

/**
 * @brief Looks for an exact caption only among the descendants of an already verified own dialogue.
 * @param window Borrowed HWND of Windows child enumeration.
 * @param context Borrowed native_title_search before returning EnumChildWindows; not NULL.
 * @return FALSE for match, TRUE for continue; window and focus remain unchanged.
 */
static BOOL CALLBACK native_find_title(HWND window, LPARAM context)
{
    native_title_search *search = (native_title_search *)context;
    wchar_t title[128];
    if (GetWindowTextW(window, title, 128) && !wcscmp(title, search->title))
    {
        search->found = 1;
        return FALSE;
    }
    return TRUE;
}

/**
 * @brief Finds a custom dialog by process, class, unique header, and owner.
 * @param window Borrowed top-level enumeration window from Windows.
 * @param context Required borrowed native_case; found HWND does not transfer ownership.
 * @return FALSE after discovering its dialog, TRUE to continue enumeration.
 */
static BOOL CALLBACK native_find(HWND window, LPARAM context)
{
    DWORD process = 0;
    wchar_t class_name[32];
    wchar_t title[128];
    native_case *value = (native_case *)context;
    GetWindowThreadProcessId(window, &process);
    if (process == GetCurrentProcessId() && IsWindowVisible(window) &&
        GetClassNameW(window, class_name, 32) && !wcscmp(class_name, L"#32770") &&
        GetWindow(window, GW_OWNER) == value->owner)
    {
        native_title_search search = { value->title, 0 };
        GetWindowTextW(window, title, 128);
        /* SHBrowseForFolder uses lpszTitle as the caption, not the window title. */
        if (wcscmp(title, value->title))
        {
            EnumChildWindows(window, native_find_title, (LPARAM)&search);
        }
        else
        {
            search.found = 1;
        }
        if (search.found)
        {
            value->found = window;
            return FALSE;
        }
    }
    return TRUE;
}

/** @brief Search the bottom visible field of the standard custom file dialog. */
typedef struct native_file_search
{
    HWND edit;
    int top;
} native_file_search;

/**
 * @brief Looks for the filename field below the address bar and searches for its dialog.
 * @param window A subsidiary of HWND already tested own dialogue.
 * @param context Borrowed native_file_search before returning EnumChildWindows; not NULL.
 * @return TRUE for full bypass; focus and content of controls remain unchanged.
 */
static BOOL CALLBACK native_find_file_edit(HWND window, LPARAM context)
{
    native_file_search *search = (native_file_search *)context;
    wchar_t name[32];
    RECT bounds;
    if (IsWindowVisible(window) && GetClassNameW(window, name, 32) && !wcscmp(name, L"Edit") &&
        GetWindowRect(window, &bounds) && (!search->edit || bounds.top > search->top))
    {
        search->edit = window;
        search->top = bounds.top;
    }
    return TRUE;
}

/**
 * @brief Checks the suggested file name and selects its absolute path in the dialog.
 * @param dialog Borrowed HWND from a tested custom file dialog; not NULL.
 * @param path The absolute Unicode path of the own fixture; not NULL, copied by the control.
 * @return S_OK after editing, E_PENDING until the suggestion appears, or E_FAIL on message error.
 */
static HRESULT native_set_file_value(HWND dialog, const wchar_t *path)
{
    native_file_search search = { NULL, 0 };
    wchar_t current[MAX_PATH];
    const wchar_t *suggested, *name, *extension;
    DWORD_PTR ignored;
    EnumChildWindows(dialog, native_find_file_edit, (LPARAM)&search);
    if (!search.edit || !GetWindowTextW(search.edit, current, MAX_PATH))
    {
        return E_PENDING;
    }

    suggested = wcsrchr(current, L'\\');
    suggested = suggested ? suggested + 1 : current;
    name = wcsrchr(path, L'\\') + 1;
    extension = wcsrchr(name, L'.');
    /* The Shell may hide the registered extension in the editable suggestion. */
    if (wcscmp(suggested, name) && !(extension && wcslen(suggested) == (size_t)(extension - name) &&
                                     !wcsncmp(suggested, name, (size_t)(extension - name))))
    {
        return E_PENDING;
    }

    /* Replacing the selection also notifies the Shell that the user edited the file name. */
    if (!SendMessageTimeoutW(search.edit, EM_SETSEL, 0, -1, SMTO_ABORTIFHUNG, 1000, &ignored) ||
        !SendMessageTimeoutW(
            search.edit, EM_REPLACESEL, FALSE, (LPARAM)path, SMTO_ABORTIFHUNG, 1000, &ignored))
    {
        return E_FAIL;
    }
    return S_OK;
}

/**
 * @brief Chooses its own absolute path and responds to the dialog without system input.
 * @param context Borrowed native_case before joining worker; not NULL.
 * @return Zero after closing the dialog, one if refused or no response within 10 seconds.
 */
static int native_answer(void *context)
{
    native_case *value = (native_case *)context;
    int attempt;
    int sent = 0;
    uint64_t deadline = SDL_GetTicks() + 10000;
    for (attempt = 0; attempt < 500 && SDL_GetTicks() < deadline; ++attempt)
    {
        value->found = NULL;
        EnumWindows(native_find, (LPARAM)value);
        if (value->found)
        {
            if (value->file)
            {
                /* The full path is independent of the home directory saved by the shell. */
                if (FAILED(native_set_file_value(value->found, value->file)))
                {
                    SDL_Delay(20);
                    continue;
                }
            }
            if (value->folder)
            {
                DWORD_PTR ignored;
                /* The tree selection is targeted: it is not dependent on the Shell default folder or the mouse position. */
                if (!SendMessageTimeoutW(value->found,
                                         BFFM_SETSELECTIONW,
                                         TRUE,
                                         (LPARAM)value->folder,
                                         SMTO_ABORTIFHUNG,
                                         1000,
                                         &ignored))
                {
                    return 1;
                }
            }
            HWND button = GetDlgItem(value->found, IDOK);
            if (value->accept && (!button || !IsWindowEnabled(button)))
            {
                SDL_Delay(20);
                continue;
            }
            DWORD_PTR ignored;
            /* The action of the custom button confirms the selection without global input. */
            if (value->accept
                    ? !SendMessageTimeoutW(button, BM_CLICK, 0, 0, SMTO_ABORTIFHUNG, 1000, &ignored)
                    : !PostMessageW(value->found, WM_CLOSE, 0, 0))
            {
                return 1;
            }
            sent = 1;
        }
        else if (sent)
        {
            return 0;
        }
        SDL_Delay(20);
    }
    if (value->found && IsWindow(value->found))
    {
        /* The automation error should not leave its own modal dialog open. */
        PostMessageW(value->found, WM_CLOSE, 0, 0);
    }
    return 1;
}

/**
 * @brief Checks the actual SDL display open/save/folder and address override without selecting a file.
 * @return Does not return anything; does not move the cursor or focus, does not close other windows.
 */
static void test_native(void)
{
    tkui_file_dialog_options_utf8 options = { 0 };
    tkui_file_selection_utf8 selected = { 0 };
    char title[128];
    wchar_t wide_title[128];
    int mode;
    snprintf(
        title, sizeof(title), "Tactik SDL file smoke %lu", (unsigned long)GetCurrentProcessId());
    options.title = title;
    options.initial_directory = ".";
    CHECK(tkui_utf8_to_wide(title, wide_title, 128));
    for (mode = TKUI_FILE_DIALOG_OPEN; mode <= TKUI_FILE_DIALOG_FOLDER; ++mode)
    {
        native_case value = { wide_title, NULL, NULL, 0, NULL, NULL };
        SDL_Thread *closer = SDL_CreateThread(native_answer, "file-cancel", &value);
        int closed = 1;
        CHECK(closer);
        if (!closer)
        {
            break;
        }
        options.mode = (tkui_file_dialog_mode)mode;
        CHECK(tkui_file_dialog_show_utf8(application, NULL, &options, &selected) ==
              TKUI_DIALOG_CANCEL);
        SDL_WaitThread(closer, &closed);
        CHECK(!closed && tkui_app_last_status(application) == TKUI_OK);
        CHECK(!selected.paths && !selected.path_count);
    }
    tkui_file_selection_clear_utf8(&selected);
}

/**
 * @brief Reads the volume and file index of an existing test file or directory.
 * @param path Borrowed, non-null Windows path to the fixture or selection.
 * @param info Required output, valid only on success.
 * @return Nonzero on success. The temporary handle is closed before returning.
 */
static int native_file_info(const wchar_t *path, BY_HANDLE_FILE_INFORMATION *info)
{
    HANDLE handle = CreateFileW(path,
                                FILE_READ_ATTRIBUTES,
                                FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                                NULL,
                                OPEN_EXISTING,
                                FILE_FLAG_BACKUP_SEMANTICS,
                                NULL);
    if (handle == INVALID_HANDLE_VALUE)
    {
        return 0;
    }

    BOOL success = GetFileInformationByHandle(handle, info);
    CloseHandle(handle);
    return success;
}

/**
 * @brief Checks Unicode file and folder selection by both APIs against the temporary fixtures.
 * @return Returns nothing. Save confirms a new file name without writing the file.
 */
static void test_native_selection(void)
{
    wchar_t temporary[MAX_PATH], directory[MAX_PATH] = { 0 }, path[MAX_PATH], save_path[MAX_PATH];
    wchar_t wide_title[128];
    char directory_utf8[MAX_PATH * 4], title[128];
    tkui_window *owner = NULL;
    void *native = NULL;
    HWND owner_handle = NULL;
    HANDLE fixture;
    DWORD length = GetTempPathW(MAX_PATH, temporary);
    int classic, mode;
    CHECK(length && length < MAX_PATH);
    if (!length || length >= MAX_PATH)
    {
        return;
    }
    /* The unique name is reserved by the OS; previous user files are not affected. */
    CHECK(GetTempFileNameW(temporary, L"tui", 0, directory));
    if (!directory[0])
    {
        return;
    }
    CHECK(DeleteFileW(directory));
    if (!CreateDirectoryW(directory, NULL))
    {
        CHECK(0);
        return;
    }
    if (wcslen(directory) + 32 >= MAX_PATH)
    {
        CHECK(0);
        CHECK(RemoveDirectoryW(directory));
        return;
    }
    swprintf(path, MAX_PATH, L"%ls\\Проверка-е́-🚀.txt", directory);
    swprintf(save_path, MAX_PATH, L"%ls\\Сохранить-е́-🚀.txt", directory);
    fixture = CreateFileW(path, GENERIC_WRITE, 0, NULL, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, NULL);
    CHECK(fixture != INVALID_HANDLE_VALUE);
    if (fixture == INVALID_HANDLE_VALUE)
    {
        CHECK(RemoveDirectoryW(directory));
        return;
    }
    CHECK(CloseHandle(fixture));
    CHECK(tkui_wide_to_utf8(directory, directory_utf8, sizeof(directory_utf8)));
    owner = tkui_window_create_utf8(application, "file selection owner", 240, 160);
    CHECK(owner);
    if (owner && tkui_sdl_window_native_handle(owner->native, &native) == TKUI_SDL_OK)
    {
        owner_handle = (HWND)SDL_GetPointerProperty(SDL_GetWindowProperties((SDL_Window *)native),
                                                    SDL_PROP_WINDOW_WIN32_HWND_POINTER,
                                                    NULL);
    }
    CHECK(owner_handle);
    for (classic = 0; owner_handle && classic < 2; ++classic)
    {
        for (mode = TKUI_FILE_DIALOG_OPEN; mode <= TKUI_FILE_DIALOG_FOLDER; ++mode)
        {
            tkui_file_dialog_options_utf8 options = { 0 };
            tkui_file_dialog_options wide_options = { 0 };
            tkui_file_selection_utf8 selected = { 0 };
            tkui_file_selection wide_selected = { 0 };
            const wchar_t *expected = mode == TKUI_FILE_DIALOG_OPEN   ? path
                                      : mode == TKUI_FILE_DIALOG_SAVE ? save_path
                                                                      : directory;
            wchar_t converted[MAX_PATH];
            const wchar_t *actual = NULL;
            native_case value = { wide_title,
                                  owner_handle,
                                  NULL,
                                  1,
                                  mode == TKUI_FILE_DIALOG_FOLDER ? directory : NULL,
                                  mode == TKUI_FILE_DIALOG_FOLDER ? NULL : expected };
            SDL_Thread *answer;
            int answered = 1;
            snprintf(title,
                     sizeof(title),
                     "Tactik file selection %lu %d %d",
                     (unsigned long)GetCurrentProcessId(),
                     classic,
                     mode);
            CHECK(tkui_utf8_to_wide(title, wide_title, 128));
            options.mode = wide_options.mode = (tkui_file_dialog_mode)mode;
            options.title = title;
            wide_options.title = wide_title;
            options.initial_directory = directory_utf8;
            wide_options.initial_directory = directory;
            options.initial_file_name = mode == TKUI_FILE_DIALOG_OPEN   ? "Проверка-е́-🚀.txt"
                                        : mode == TKUI_FILE_DIALOG_SAVE ? "Сохранить-е́-🚀.txt"
                                                                        : NULL;
            wide_options.initial_file_name = mode == TKUI_FILE_DIALOG_OPEN   ? L"Проверка-е́-🚀.txt"
                                             : mode == TKUI_FILE_DIALOG_SAVE ? L"Сохранить-е́-🚀.txt"
                                                                             : NULL;
            answer = SDL_CreateThread(native_answer, "file-select", &value);
            CHECK(answer);
            if (!answer)
            {
                continue;
            }
            CHECK((classic
                       ? tkui_file_dialog_show(application, owner, &wide_options, &wide_selected)
                       : tkui_file_dialog_show_utf8(application, owner, &options, &selected)) ==
                  TKUI_DIALOG_OK);
            SDL_WaitThread(answer, &answered);
            CHECK(!answered && tkui_app_last_status(application) == TKUI_OK);
            CHECK(classic ? wide_selected.path_count == 1 : selected.path_count == 1);
            if (classic && wide_selected.path_count == 1 && wide_selected.paths)
            {
                actual = wide_selected.paths[0];
            }
            else if (!classic && selected.path_count == 1 && selected.paths)
            {
                size_t units = tkui_utf8_to_wide(selected.paths[0], converted, MAX_PATH);
                if (units && units <= MAX_PATH)
                {
                    actual = converted;
                }
            }
            CHECK(actual);
            if (actual)
            {
                CHECK((actual[0] && actual[1] == L':' && actual[2] == L'\\') ||
                      (actual[0] == L'\\' && actual[1] == L'\\'));
                if (mode == TKUI_FILE_DIALOG_SAVE)
                {
                    const wchar_t *name = wcsrchr(actual, L'\\');
                    CHECK(name && !wcscmp(name, wcsrchr(save_path, L'\\')));
                }
                else
                {
                    /* The Shell may expand a short name in the temporary directory path. */
                    BY_HANDLE_FILE_INFORMATION fixture_info, selected_info;
                    CHECK(native_file_info(expected, &fixture_info) &&
                          native_file_info(actual, &selected_info) &&
                          fixture_info.dwVolumeSerialNumber == selected_info.dwVolumeSerialNumber &&
                          fixture_info.nFileIndexHigh == selected_info.nFileIndexHigh &&
                          fixture_info.nFileIndexLow == selected_info.nFileIndexLow);
                }
            }
            CHECK(GetFileAttributesW(save_path) == INVALID_FILE_ATTRIBUTES);
            tkui_file_selection_clear(&wide_selected);
            tkui_file_selection_clear_utf8(&selected);
        }
    }
    tkui_window_destroy(owner);
    CHECK(DeleteFileW(path));
    CHECK(RemoveDirectoryW(directory));
}
#endif

/**
 * @brief Tests the file API and optional real-time Windows dialog cancellation.
 * @param argc The number of arguments for the process.
 * @param argv Borrowing arguments; --native includes the real Windows SDK without substitution.
 * @return Zero on success, one on failure; checks the balance of its own allocations.
 */
int main(int argc, char **argv)
{
    size_t live = tkui_test_live_allocations();
    application = tkui_app_create();
    CHECK(application);
    if (!application)
    {
        return 1;
    }
    if (argc > 1 && !strcmp(argv[1], "--native"))
    {
#ifdef _WIN32
        test_native();
        test_native_selection();
#else
        CHECK(0);
#endif
    }
    else
    {
        tkui_sdl_app_test_file_dialog = show;
        test_results();
        test_options();
        test_owner();
        test_modal_queue();
        test_modal_runner();
    }
    tkui_sdl_app_test_file_dialog = NULL;
    tkui_app_destroy(application);
    CHECK(tkui_test_live_allocations() == live);
    return failures ? 1 : 0;
}
