/** @file test_sdl_app_content.c @brief Common ContentDialog: roles, Unicode, keyboard and ScrollView. */
#define SDL_MAIN_HANDLED
#include "../../src/platform/tkui_sdl_app_internal.h"
#include <tactik/tkui_utf8_types.h>
#include <tactik/tkui_utf8.h>
#include "../tkui_test_hooks.h"
#include <SDL3/SDL.h>
#include <stdio.h>
#include <string.h>

static int failures;

/**
 * @brief Record a failed check even when NDEBUG is defined.
 * @param condition Nonzero on success.
 * @param expression The borrowed static text of the check, not NULL.
 * @param line Source line number.
 * @return Returns nothing; prints diagnostics and increases failures.
 */
static void check(int condition, const char *expression, int line)
{
    if (!condition)
    {
        fprintf(stderr, "%d: %s; SDL: %s\n", line, expression, SDL_GetError());
        ++failures;
    }
}

#define CHECK(expression) check(!!(expression), #expression, __LINE__)

/**
 * @brief Checks THREAD before reading knownly unavailable options of both APIs.
 * @param context Borrowed UI thread application, not NULL; main stream is waiting for join.
 * @return Zero if both calls fail correctly, otherwise one; no SDK UI is called.
 */
static int SDLCALL foreign_thread(void *context)
{
    tkui_app *app = (tkui_app *)context;
    if (tkui_content_dialog_show_utf8(
            app, NULL, (const tkui_content_dialog_options_utf8 *)(uintptr_t)1) !=
            TKUI_CONTENT_DIALOG_NONE ||
        tkui_app_last_status(app) != TKUI_ERROR_THREAD)
    {
        return 1;
    }
    if (tkui_content_dialog_show(app, NULL, (const tkui_content_dialog_options *)(uintptr_t)1) !=
            TKUI_CONTENT_DIALOG_NONE ||
        tkui_app_last_status(app) != TKUI_ERROR_THREAD)
    {
        return 1;
    }
    return 0;
}

/**
 * @brief Checks the arguments and explicit failure of the minimal backend without creating the UI.
 * @return Returns nothing; both APIs maintain a balance of their own resources.
 */
static void test_arguments(void)
{
    size_t live = tkui_test_live_allocations();
    tkui_app *app = tkui_app_create();
    tkui_window *owner;
    tkui_content_dialog_options_utf8 options = { 0 };
    tkui_content_dialog_options wide = { 0 };
    wchar_t invalid[] = { (wchar_t)0xd800, 0 };
    static char too_long[65538];
    CHECK(app);
    if (!app)
    {
        return;
    }
    owner = tkui_window_create_utf8(app, "arguments", 180, 120);
    CHECK(owner);
    CHECK(tkui_content_dialog_show_utf8(app, owner, NULL) == TKUI_CONTENT_DIALOG_NONE);
    CHECK(tkui_app_last_status(app) == TKUI_ERROR_ARGUMENT);
    options.close_button_text = "Close";
    memset(too_long, 'a', sizeof(too_long) - 1);
    options.content = too_long;
    CHECK(tkui_content_dialog_show_utf8(app, owner, &options) == TKUI_CONTENT_DIALOG_NONE);
    CHECK(tkui_app_last_status(app) == TKUI_ERROR_FORMAT);
    options.content = "Body";
    CHECK(tkui_content_dialog_show(app, owner, NULL) == TKUI_CONTENT_DIALOG_NONE);
    CHECK(tkui_app_last_status(app) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_content_dialog_show_utf8(app, NULL, &options) == TKUI_CONTENT_DIALOG_NONE);
    CHECK(tkui_app_last_status(app) == TKUI_ERROR_ARGUMENT);
    options.default_button = TKUI_CONTENT_DIALOG_BUTTON_PRIMARY;
    CHECK(tkui_content_dialog_show_utf8(app, owner, &options) == TKUI_CONTENT_DIALOG_NONE);
    CHECK(tkui_app_last_status(app) == TKUI_ERROR_ARGUMENT);
    options.default_button = TKUI_CONTENT_DIALOG_BUTTON_SECONDARY;
    CHECK(tkui_content_dialog_show_utf8(app, owner, &options) == TKUI_CONTENT_DIALOG_NONE);
    CHECK(tkui_app_last_status(app) == TKUI_ERROR_ARGUMENT);
    options.default_button = (tkui_content_dialog_button)4;
    CHECK(tkui_content_dialog_show_utf8(app, owner, &options) == TKUI_CONTENT_DIALOG_NONE);
    CHECK(tkui_app_last_status(app) == TKUI_ERROR_ARGUMENT);
    options.default_button = TKUI_CONTENT_DIALOG_BUTTON_NONE;
    options.title = "\xc0\xaf";
    CHECK(tkui_content_dialog_show_utf8(app, owner, &options) == TKUI_CONTENT_DIALOG_NONE);
    CHECK(tkui_app_last_status(app) == TKUI_ERROR_ARGUMENT);
    options.title = NULL;
    options.content = "";
    CHECK(tkui_content_dialog_show_utf8(app, owner, &options) == TKUI_CONTENT_DIALOG_NONE);
    CHECK(tkui_app_last_status(app) == TKUI_ERROR_ARGUMENT);
    options.content = "Body";
    options.close_button_text = "";
    CHECK(tkui_content_dialog_show_utf8(app, owner, &options) == TKUI_CONTENT_DIALOG_NONE);
    CHECK(tkui_app_last_status(app) == TKUI_ERROR_ARGUMENT);
    wide.title = invalid;
    wide.content = L"Body";
    wide.close_button_text = L"Close";
    CHECK(tkui_content_dialog_show(app, owner, &wide) == TKUI_CONTENT_DIALOG_NONE);
    CHECK(tkui_app_last_status(app) == TKUI_ERROR_ARGUMENT);
#ifndef TACTIK_SDL_APP_TEXT
    options.close_button_text = "Close";
    CHECK(tkui_content_dialog_show_utf8(app, owner, &options) == TKUI_CONTENT_DIALOG_NONE);
    CHECK(tkui_app_last_status(app) == TKUI_ERROR_UNSUPPORTED);
    wide.title = NULL;
    CHECK(tkui_content_dialog_show(app, owner, &wide) == TKUI_CONTENT_DIALOG_NONE);
    CHECK(tkui_app_last_status(app) == TKUI_ERROR_UNSUPPORTED);
#endif
    {
        int outcome = -1;
        SDL_Thread *worker = SDL_CreateThread(foreign_thread, "content-thread", app);
        CHECK(worker);
        if (worker)
        {
            SDL_WaitThread(worker, &outcome);
            CHECK(outcome == 0);
        }
    }
    tkui_app_destroy(app);
    CHECK(tkui_test_live_allocations() == live);
}

#ifdef TACTIK_SDL_APP_TEXT
static const char title_text[] = "Content Ж🚀";
static const char primary_text[] = "Apply Ж🚀";

/** @brief The context and settings belong to the test; all windows and widgets belong to the app. */
typedef struct content_case
{
    tkui_app *app;
    tkui_window *owner, *peer;
    tkui_window *nested_peer, *outer_window;
    int nested_calls;
    int action, calls, offset, high_contrast;
} content_case;

/**
 * @brief Returns the window's own SDL ID without passing ownership to the native handle.
 * @param window Live UI thread window, not NULL.
 * @return Non-zero SDL ID; SDK error is considered by the check.
 */
static Uint32 window_id(tkui_window *window)
{
    void *native = NULL;
    CHECK(tkui_sdl_window_native_handle(window->native, &native) == TKUI_SDL_OK);
    return SDL_GetWindowID((SDL_Window *)native);
}

/**
 * @brief Sets the target CLOSE to execute the next phase after the events of the current one.
 * @param window Live window peer UI thread, not NULL.
 * @return Returns nothing; the handler cancels the actual closure.
 */
static void queue_close(tkui_window *window)
{
    SDL_Event event = { 0 };
    event.type = SDL_EVENT_WINDOW_CLOSE_REQUESTED;
    event.window.windowID = window_id(window);
    CHECK(SDL_PushEvent(&event));
}

/**
 * @brief Finds the sheet by appearance and public UTF-8 caption.
 * @param window Live own window, not NULL.
 * @param kind The desired type of component.
 * @param text A precise UTF-8 string with zero, not NULL.
 * @return Borrowed node or NULL; no memory allocations.
 */
static tkui_widget *find(tkui_window *window, tkui_widget_kind kind, const char *text)
{
    tkui_widget *node;
    char buffer[256];
    for (node = window; node;
         node = (tkui_widget *)tkui_core_tree_next(&tkui_sdl_app_tree, node, window))
    {
        size_t length =
            node->state.kind == kind ? tkui_get_text_utf8(node, buffer, sizeof(buffer)) : 0;
        if (length && length <= sizeof(buffer) && !strcmp(buffer, text))
        {
            return node;
        }
    }
    return NULL;
}

/**
 * @brief Clicks on an available button through the SDL queue in real geometry.
 * @param window Live dialog, not NULL.
 * @param button The placed button of this window; NULL is counted as a failure with a QUIT.
 * @return Returns nothing; the cursor and the user's system keyboard are not moved.
 */
static void click(tkui_window *window, tkui_widget *button)
{
    SDL_Event event = { 0 };
    CHECK(button);
    if (!button)
    {
        event.type = SDL_EVENT_QUIT;
        SDL_PushEvent(&event);
        return;
    }
    event.type = SDL_EVENT_WINDOW_FOCUS_GAINED;
    event.window.windowID = window_id(window);
    CHECK(SDL_PushEvent(&event));
    memset(&event, 0, sizeof(event));
    event.type = SDL_EVENT_MOUSE_BUTTON_DOWN;
    event.button.windowID = window_id(window);
    event.button.button = SDL_BUTTON_LEFT;
    event.button.x = (button->state.layout_bounds.left + button->state.layout_bounds.right) * 0.5f *
                     window->size.width / window->size.pixel_width;
    event.button.y = (button->state.layout_bounds.top + button->state.layout_bounds.bottom) * 0.5f *
                     window->size.height / window->size.pixel_height;
    CHECK(SDL_PushEvent(&event));
    event.type = SDL_EVENT_MOUSE_BUTTON_UP;
    CHECK(SDL_PushEvent(&event));
}

/**
 * @brief Puts the down/up command key pair directly into the queue of the selected window.
 * @param window Live dialog, not NULL.
 * @param code An SDL key, such as Return, End, or Escape.
 * @return Returns nothing; ownership of the records is passed to the SDK.
 */
static void key(tkui_window *window, SDL_Keycode code)
{
    SDL_Event event = { 0 };
    /* The router keyboard is activated address-wise, independently of the asynchronous native focus. */
    event.type = SDL_EVENT_WINDOW_FOCUS_GAINED;
    event.window.windowID = window_id(window);
    CHECK(SDL_PushEvent(&event));
    memset(&event, 0, sizeof(event));
    event.type = SDL_EVENT_KEY_DOWN;
    event.key.windowID = window_id(window);
    event.key.key = code;
    CHECK(SDL_PushEvent(&event));
    event.type = SDL_EVENT_KEY_UP;
    CHECK(SDL_PushEvent(&event));
}

/**
 * @brief Compares the frame of the scrolled scene with the partial clip and saves the preview if necessary.
 * @param window A live placed window, not NULL; held by a modal runner.
 * @param capture A non-zero value preserves a large scroll sample at the given env.
 * @return Returns nothing; the comparison buffer is cleared before returning.
 */
static void check_frame(tkui_window *window, int capture)
{
    tkui_sdl_app_sdk_guard guard = tkui_sdl_app_sdk_enter(window->state.app);
    void *native = NULL;
    SDL_Surface *surface;
    tkui_core_rect clip = { 19, 27, 237, 179 };
    CHECK(tkui_sdl_canvas_invalidate(window->canvas, NULL) == TKUI_SDL_OK);
    CHECK(tkui_sdl_canvas_render(window->canvas,
                                 window->state.app->state.effective_theme.background,
                                 tkui_sdl_app_text_draw,
                                 window) == TKUI_SDL_OK);
    CHECK(tkui_sdl_window_native_handle(window->native, &native) == TKUI_SDL_OK);
    surface = SDL_GetWindowSurface((SDL_Window *)native);
    CHECK(surface);
    if (surface)
    {
        size_t size = (size_t)surface->pitch * surface->h;
        void *copy = SDL_malloc(size);
        CHECK(copy);
        if (copy)
        {
            memcpy(copy, surface->pixels, size);
            CHECK(tkui_sdl_canvas_invalidate(window->canvas, &clip) == TKUI_SDL_OK);
            CHECK(tkui_sdl_canvas_render(window->canvas,
                                         window->state.app->state.effective_theme.background,
                                         tkui_sdl_app_text_draw,
                                         window) == TKUI_SDL_OK);
            CHECK(!memcmp(copy, surface->pixels, size));
            SDL_free(copy);
        }
        if (capture && SDL_getenv("TACTIK_CONTENT_PREVIEW"))
        {
            CHECK(SDL_SaveBMP(surface, SDL_getenv("TACTIK_CONTENT_PREVIEW")));
        }
    }
    tkui_sdl_app_sdk_leave(window->state.app, guard);
}

/**
 * @brief Validates the current nested ContentDialog by checking both lock areas.
 * @param event Borrowed CLOSE of a separate nested_peer, not NULL; canceled.
 * @param context Borrowed content_case before app removal, not NULL.
 * @return Returns nothing; the selection is made through the real SDL pointer queue.
 */
static void nested_receive(tkui_event_utf8 *event, void *context)
{
    content_case *value = (content_case *)context;
    tkui_window *window = value->app->state.windows;
    if (event->type != TKUI_CLOSE)
    {
        return;
    }
    event->cancel = 1;
    ++value->nested_calls;
    CHECK(window != value->outer_window && window->modal_active);
    CHECK(value->app->state.modal_depth == 2 && value->owner->dialog_blocked);
    CHECK(value->outer_window->dialog_blocked == (value->action == 16));
    CHECK(value->peer->dialog_blocked == (value->action == 17));
    click(window, find(window, TKUI_BUTTON, "Nested OK"));
}

/**
 * @brief Performs role/keyboard phases and checks scroll and bottom action geometry.
 * @param event Borrowed CLOSE from independent peer, not NULL; canceled.
 * @param context Borrowed content_case before app removal, not NULL.
 * @return Returns nothing; verification errors should not leave the dialog open indefinitely.
 */
static void receive(tkui_event_utf8 *event, void *context)
{
    content_case *value = (content_case *)context;
    tkui_window *window = value->app->state.windows;
    tkui_widget *primary, *secondary, *close, *scroll = NULL, *node;
    int y = 0;
    if (event->type != TKUI_CLOSE)
    {
        return;
    }
    event->cancel = 1;
    ++value->calls;
    CHECK(window != value->peer && window != value->owner && window->state.visible);
    if (window == value->peer || window == value->owner)
    {
        click(window, NULL);
        return;
    }
    CHECK(!tkui_get_enabled(value->owner) && tkui_get_enabled(value->peer));
    primary = find(window, TKUI_BUTTON, primary_text);
    secondary = find(window, TKUI_BUTTON, "Later");
    close = find(window, TKUI_BUTTON, "Close");
    for (node = window; node;
         node = (tkui_widget *)tkui_core_tree_next(&tkui_sdl_app_tree, node, window))
    {
        if (node->state.kind == TKUI_SCROLL_VIEW)
        {
            scroll = node;
        }
    }
    CHECK(scroll && close && ((value->action == 10) == !primary));
    if (!scroll || !close)
    {
        click(window, NULL);
        return;
    }
    CHECK(close->state.layout_bounds.bottom <= window->size.pixel_height);
    CHECK(close->state.layout_bounds.right <= window->size.pixel_width);
    CHECK(tkui_scroll_view_get_offset(scroll, NULL, &y) == TKUI_OK);
    if (value->action == 6)
    {
        if (value->calls == 1)
        {
            CHECK(y == 0);
            key(window, SDLK_END);
        }
        else if (value->calls == 2)
        {
            CHECK(y > 0);
            value->offset = y;
            check_frame(window, 1);
            key(window, SDLK_PAGEUP);
        }
        else if (value->calls == 3)
        {
            CHECK(y < value->offset);
            key(window, SDLK_HOME);
        }
        else
        {
            CHECK(y == 0);
            click(window, close);
            return;
        }
        queue_close(value->peer);
        return;
    }
    if (value->calls > 1)
    {
        CHECK(value->action == 5 || value->action == 15);
        click(window, close);
        return;
    }
    if (value->high_contrast)
    {
        tkui_theme_high_contrast(&value->app->state.effective_theme);
        value->app->state.high_contrast = 1;
        {
            tkui_sdl_app_sdk_guard guard = tkui_sdl_app_sdk_enter(value->app);
            CHECK(tkui_sdl_app_text_stage(window, &value->app->state.effective_theme, 1) ==
                  TKUI_OK);
            tkui_sdl_app_text_finish(window, 1);
            CHECK(tkui_sdl_app_layout_window(window) == TKUI_OK);
            tkui_sdl_app_sdk_leave(value->app, guard);
        }
    }
    check_frame(window, 0);
    if (value->action >= 16)
    {
        tkui_content_dialog_options_utf8 options = { 0 };
        options.title = "Nested content";
        options.content = "Вложенный текст / Nested text Ж🚀";
        options.primary_button_text = "Nested OK";
        options.close_button_text = "Close";
        options.default_button = TKUI_CONTENT_DIALOG_BUTTON_PRIMARY;
        value->outer_window = window;
        queue_close(value->nested_peer);
        CHECK(tkui_content_dialog_show_utf8(value->app,
                                            value->action == 16 ? window : value->peer,
                                            &options) == TKUI_CONTENT_DIALOG_PRIMARY);
        CHECK(value->nested_calls == 1 && value->app->state.modal_depth == 1);
        CHECK(value->owner->dialog_blocked && !window->dialog_blocked &&
              !value->peer->dialog_blocked);
        CHECK(window->modal_active && tkui_get_enabled(window));
        click(window, primary);
    }
    else if (value->action == 8)
    {
        tkui_window_destroy(value->owner);
    }
    else if (value->action == 9)
    {
        queue_close(window);
    }
    else if (value->action == 3)
    {
        key(window, SDLK_ESCAPE);
    }
    else if (value->action == 7)
    {
        tkui_test_fail_allocations_after(0);
        key(window, SDLK_END);
    }
    else if (value->action == 4 || value->action == 5 || value->action == 12 ||
             value->action == 13 || value->action == 15)
    {
        tkui_sdl_app_sdk_guard guard;
        if (value->action == 15)
        {
            tkui_set_enabled(secondary, 0);
        }
        guard = tkui_sdl_app_sdk_enter(value->app);
        CHECK(tkui_sdl_input_focus(&window->input, 0) == TKUI_SDL_OK);
        tkui_sdl_app_sdk_leave(value->app, guard);
        key(window, SDLK_RETURN);
        if (value->action == 5 || value->action == 15)
        {
            queue_close(value->peer);
        }
    }
    else if (value->action == 14)
    {
        tkui_focus(secondary);
        key(window, SDLK_RETURN);
    }
    else
    {
        click(window, value->action == 0 ? primary : value->action == 1 ? secondary : close);
    }
}

/**
 * @brief Tests one user script with independent classic/UTF-8 parameters.
 * @param action Input type receive in the range 0..17; 16/17 opens the nested ContentDialog.
 * @param classic A non-zero value is chosen by the wchar_t adapter.
 * @param preset Preset interface theme.
 * @param mode Light or dark version.
 * @param high_contrast A non-zero value checks the HC scene.
 * @return Returns nothing; the source options and own resources are preserved correctly.
 */
static void test_dialog(
    int action, int classic, tkui_theme_preset preset, tkui_theme_mode mode, int high_contrast)
{
    size_t live = tkui_test_live_allocations(), index, used = 0;
    content_case value = { 0 };
    tkui_content_dialog_options_utf8 options = { 0 }, before;
    tkui_content_dialog_options wide = { 0 }, wide_before;
    tkui_content_dialog_result result;
    tkui_status status;
    char text[8192];
    wchar_t wide_text[8192];
    value.app = tkui_app_create();
    CHECK(value.app);
    if (!value.app)
    {
        return;
    }
    CHECK(tkui_app_set_preset(value.app, preset, mode) == TKUI_OK);
    if (action == 6)
    {
        tkui_theme theme = value.app->state.effective_theme;
        theme.font_size = 24;
        theme.spacing = 16;
        theme.control_height = 48;
        CHECK(tkui_app_set_theme(value.app, &theme) == TKUI_OK);
    }
    for (index = 0; index < (action == 6 || action == 7 ? 64u : 2u); ++index)
    {
        int length = snprintf(text + used,
                              sizeof(text) - used,
                              "Agjp Жж 🚀 — содержимое / content, line %u\n",
                              (unsigned)index);
        CHECK(length > 0 && (size_t)length < sizeof(text) - used);
        used += (size_t)length;
    }
    options.title = action == 10 ? NULL : action == 11 ? "" : title_text;
    options.content = text;
    options.primary_button_text = action == 10 ? NULL : primary_text;
    options.secondary_button_text = action == 10 ? "" : "Later";
    options.close_button_text = "Close";
    options.default_button = action == 4 || action == 15    ? TKUI_CONTENT_DIALOG_BUTTON_SECONDARY
                             : action == 5                  ? TKUI_CONTENT_DIALOG_BUTTON_NONE
                             : action == 10 || action == 13 ? TKUI_CONTENT_DIALOG_BUTTON_CLOSE
                                                            : TKUI_CONTENT_DIALOG_BUTTON_PRIMARY;
    CHECK(tkui_utf8_to_wide(text, wide_text, sizeof(wide_text) / sizeof(wide_text[0])));
    wide.title = action == 10 ? NULL : action == 11 ? L"" : L"Content Ж\U0001F680";
    wide.content = wide_text;
    wide.primary_button_text = action == 10 ? NULL : L"Apply Ж\U0001F680";
    wide.secondary_button_text = action == 10 ? L"" : L"Later";
    wide.close_button_text = L"Close";
    wide.default_button = options.default_button;
    before = options;
    wide_before = wide;
    value.owner = tkui_window_create_utf8(value.app, "content owner", 180, 120);
    value.peer = tkui_window_create_utf8(value.app, "content peer", 180, 120);
    if (action >= 16)
    {
        value.nested_peer = tkui_window_create_utf8(value.app, "nested content peer", 180, 120);
        CHECK(value.nested_peer);
        if (value.nested_peer)
        {
            CHECK(tkui_on_event_utf8(value.nested_peer, nested_receive, &value, NULL) == TKUI_OK);
            tkui_window_show(value.nested_peer);
        }
    }
    value.action = action;
    value.high_contrast = high_contrast;
    CHECK(value.owner && value.peer);
    if (value.owner && value.peer)
    {
        CHECK(tkui_on_event_utf8(value.peer, receive, &value, NULL) == TKUI_OK);
        tkui_window_show(value.owner);
        tkui_window_show(value.peer);
        queue_close(value.peer);
        fprintf(stderr, "content scenario: action=%d classic=%d\n", action, classic);
        result = classic ? tkui_content_dialog_show(value.app, value.owner, &wide)
                         : tkui_content_dialog_show_utf8(value.app, value.owner, &options);
        status = tkui_app_last_status(value.app);
        tkui_test_reset_allocations();
        CHECK(result == (action == 0 || action == 12 || action >= 16 ? TKUI_CONTENT_DIALOG_PRIMARY
                         : action == 1 || action == 4 || action == 14
                             ? TKUI_CONTENT_DIALOG_SECONDARY
                             : TKUI_CONTENT_DIALOG_NONE));
        CHECK(status == (action == 7 ? TKUI_ERROR_MEMORY : TKUI_OK));
        CHECK(value.calls == (action == 6 ? 4 : action == 5 || action == 15 ? 2 : 1));
        CHECK(!value.owner->dialog_blocked);
        CHECK(!memcmp(&options, &before, sizeof(options)));
        CHECK(!memcmp(&wide, &wide_before, sizeof(wide)));
    }
    tkui_app_destroy(value.app);
    CHECK(tkui_test_live_allocations() == live);
}

/**
 * @brief Checks for selective failures of classic conversions, factories, styles and stage preparation.
 * @return Returns nothing; owner settings and availability are preserved, app releases tombstones.
 */
static void test_creation_failures(void)
{
    static const size_t attempts[] = { 0, 1, 2, 4, 8, 16, 32, 64, 128, 256, 512, 1024, 2048, 4096 };
    size_t live = tkui_test_live_allocations(), index;
    content_case value = { 0 };
    tkui_content_dialog_options_utf8 options = { 0 }, before;
    tkui_content_dialog_options wide = { 0 }, wide_before;
    int classic;
    value.app = tkui_app_create();
    CHECK(value.app);
    if (!value.app)
    {
        return;
    }
    value.owner = tkui_window_create_utf8(value.app, "OOM content owner", 180, 120);
    value.peer = tkui_window_create_utf8(value.app, "OOM content peer", 180, 120);
    value.action = 2;
    options.title = title_text;
    options.content = "Agjp Жж 🚀 — OOM content";
    options.primary_button_text = primary_text;
    options.secondary_button_text = "Later";
    options.close_button_text = "Close";
    wide.title = L"Content Ж\U0001F680";
    wide.content = L"Agjp Жж \U0001F680 — OOM content";
    wide.primary_button_text = L"Apply Ж\U0001F680";
    wide.secondary_button_text = L"Later";
    wide.close_button_text = L"Close";
    before = options;
    wide_before = wide;
    CHECK(value.owner && value.peer);
    if (value.owner && value.peer)
    {
        CHECK(tkui_on_event_utf8(value.peer, receive, &value, NULL) == TKUI_OK);
        tkui_window_show(value.owner);
        tkui_window_show(value.peer);
        for (classic = 0; classic < 2; ++classic)
        {
            for (index = 0; index < sizeof(attempts) / sizeof(attempts[0]); ++index)
            {
                tkui_status status;
                value.calls = 0;
                queue_close(value.peer);
                tkui_test_fail_allocations_after(attempts[index]);
                CHECK((classic ? tkui_content_dialog_show(value.app, value.owner, &wide)
                               : tkui_content_dialog_show_utf8(value.app, value.owner, &options)) ==
                      TKUI_CONTENT_DIALOG_NONE);
                status = tkui_app_last_status(value.app);
                tkui_test_reset_allocations();
                CHECK(status == TKUI_OK || status == TKUI_ERROR_MEMORY);
                CHECK(!memcmp(&options, &before, sizeof(options)));
                CHECK(!memcmp(&wide, &wide_before, sizeof(wide)));
                CHECK(!value.owner->dialog_blocked);
                SDL_FlushEvent(SDL_EVENT_WINDOW_CLOSE_REQUESTED);
            }
        }
    }
    tkui_app_destroy(value.app);
    CHECK(tkui_test_live_allocations() == live);
}
#endif

/**
 * @brief Launches both APIs, roles, input, all presets, and the general scene scroll.
 * @return Zero on success, one on failure; TUI is called only from the UI thread.
 */
int main(void)
{
    size_t live = tkui_test_live_allocations();
    test_arguments();
#ifdef TACTIK_SDL_APP_TEXT
    {
        int action, classic, preset, mode;
        for (classic = 0; classic < 2; ++classic)
        {
            for (action = 0; action < 18; ++action)
            {
                test_dialog(action, classic, TKUI_THEME_GOLD, TKUI_THEME_MODE_LIGHT, 0);
            }
        }
        for (preset = 0; preset < TKUI_THEME_PRESET_COUNT; ++preset)
        {
            for (mode = TKUI_THEME_MODE_LIGHT; mode <= TKUI_THEME_MODE_DARK; ++mode)
            {
                test_dialog(0, 0, (tkui_theme_preset)preset, (tkui_theme_mode)mode, 0);
            }
        }
        test_dialog(0, 0, TKUI_THEME_GOLD, TKUI_THEME_MODE_LIGHT, 1);
        test_creation_failures();
    }
#endif
    CHECK(tkui_test_live_allocations() == live);
    return failures ? 1 : 0;
}
