/** @file test_sdl_message_native.c @brief Real X11 message box without replacing SDL SDK. */
#define SDL_MAIN_HANDLED
#include "../../src/platform/tkui_sdl_app_internal.h"
#include <tactik/tkui_utf8.h>
#include <tactik/tkui_unicode.h>
#include "../tkui_test_hooks.h"
#include <SDL3/SDL.h>
#include <xcb/xcb.h>
#include <errno.h>
#include <spawn.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

/** @brief The POSIX environment is passed to the assistant without changing DISPLAY and XAUTHORITY. */
extern char **environ;

/** @brief Fixed parameters for the address response of the own assistant process. */
typedef struct native_reply
{
    xcb_window_t owner;
    char title[96];
    int cancel;
} native_reply;

/**
 * @brief Gets the X11 atom number on a separate test connection.
 * @param connection Borrowed live XCB connection worker; not NULL.
 * @param name Borrowed ASCII name with zero; not NULL, length less than UINT16_MAX.
 * @return Atom or NONE on failure; server response is released.
 */
static xcb_atom_t native_atom(xcb_connection_t *connection, const char *name)
{
    xcb_intern_atom_reply_t *reply = xcb_intern_atom_reply(
        connection, xcb_intern_atom(connection, 0, (uint16_t)strlen(name), name), NULL);
    xcb_atom_t result = reply ? reply->atom : XCB_ATOM_NONE;
    free(reply);
    return result;
}

/**
 * @brief Checks the title and native owner, excluding the effect on the foreign dialog.
 * @param connection Borrowed XCB connection worker; not NULL.
 * @param window The XID to be checked; the disappeared window is valid and does not match.
 * @param title_atom Atom _NET_WM_NAME.
 * @param transient_atom Atom WM_TRANSIENT_FOR.
 * @param expected Borrowing parameters from the current custom dialog; not NULL.
 * @return A non-zero value only if both properties are exactly the same and the window is visible.
 */
static int native_matches(xcb_connection_t *connection,
                          xcb_window_t window,
                          xcb_atom_t title_atom,
                          xcb_atom_t transient_atom,
                          const native_reply *expected)
{
    xcb_get_property_reply_t *title = xcb_get_property_reply(
        connection,
        xcb_get_property(connection, 0, window, title_atom, XCB_GET_PROPERTY_TYPE_ANY, 0, 64),
        NULL);
    xcb_get_property_reply_t *owner = xcb_get_property_reply(
        connection,
        xcb_get_property(connection, 0, window, transient_atom, XCB_ATOM_WINDOW, 0, 1),
        NULL);
    xcb_get_window_attributes_reply_t *attributes = xcb_get_window_attributes_reply(
        connection, xcb_get_window_attributes(connection, window), NULL);
    int matches =
        title && title->format == 8 &&
        xcb_get_property_value_length(title) == (int)strlen(expected->title) &&
        !memcmp(xcb_get_property_value(title), expected->title, strlen(expected->title)) && owner &&
        owner->format == 32 && xcb_get_property_value_length(owner) == 4 &&
        *(const xcb_window_t *)xcb_get_property_value(owner) == expected->owner && attributes &&
        attributes->map_state == XCB_MAP_STATE_VIEWABLE;
    free(attributes);
    free(owner);
    free(title);
    return matches;
}

/**
 * @brief Looks for a custom dialog in a restricted tree, taking into account the window manager framework.
 * @param connection Borrowed worker connection; not NULL.
 * @param window The root of the current X11 branch.
 * @param title_atom Atom _NET_WM_NAME.
 * @param transient_atom Atom WM_TRANSIENT_FOR.
 * @param expected The dialog parameters are fixed; not NULL.
 * @param depth The remaining depth of the bypass, not more than 6.
 * @param budget Mandatory balance of nodes; decreases to zero.
 * @return Exact match XID or NONE; errors of outdated XIDs are safely skipped.
 */
static xcb_window_t native_find(xcb_connection_t *connection,
                                xcb_window_t window,
                                xcb_atom_t title_atom,
                                xcb_atom_t transient_atom,
                                const native_reply *expected,
                                unsigned depth,
                                unsigned *budget)
{
    xcb_query_tree_reply_t *tree;
    xcb_window_t found = XCB_WINDOW_NONE;
    int index;
    if (!depth || !*budget)
    {
        return found;
    }
    --*budget;
    if (native_matches(connection, window, title_atom, transient_atom, expected))
    {
        return window;
    }
    tree = xcb_query_tree_reply(connection, xcb_query_tree(connection, window), NULL);
    if (!tree)
    {
        return found;
    }
    for (index = 0; index < xcb_query_tree_children_length(tree) && !found && *budget; ++index)
    {
        found = native_find(connection,
                            xcb_query_tree_children(tree)[index],
                            title_atom,
                            transient_atom,
                            expected,
                            depth - 1,
                            budget);
    }
    free(tree);
    return found;
}

/**
 * @brief Assigns the Return key to the actual server table, without changing the layout.
 * @param connection Borrowed worker connection; not NULL.
 * @return Keycode for XK_Return or zero in case of absence/error; response memory is released.
 */
static xcb_keycode_t native_return_key(xcb_connection_t *connection)
{
    const xcb_setup_t *setup = xcb_get_setup(connection);
    unsigned count = (unsigned)setup->max_keycode - setup->min_keycode + 1;
    if (count > UINT8_MAX)
    {
        return 0;
    }
    xcb_get_keyboard_mapping_reply_t *mapping = xcb_get_keyboard_mapping_reply(
        connection, xcb_get_keyboard_mapping(connection, setup->min_keycode, (uint8_t)count), NULL);
    xcb_keycode_t result = 0;
    if (mapping)
    {
        const xcb_keysym_t *symbols = xcb_get_keyboard_mapping_keysyms(mapping);
        unsigned index, slot;
        for (index = 0; index < count && !result; ++index)
        {
            for (slot = 0; slot < mapping->keysyms_per_keycode; ++slot)
            {
                if (symbols[index * mapping->keysyms_per_keycode + slot] == 0xff0d)
                {
                    result = (xcb_keycode_t)(setup->min_keycode + index);
                    break;
                }
            }
        }
    }
    free(mapping);
    return result;
}

/**
 * @brief Confirms the default or only closes the custom SDL X11 dialog.
 * @param expected Borrowing parameters from the own dialog before returning; not NULL.
 * @return Zero for successful addressing, one for error/timeout of 5 seconds.
 * @note It does not call the application API, does not change the actual focus/cursor, and does not replace the SDK.
 */
static int native_respond(const native_reply *expected)
{
    xcb_connection_t *connection = xcb_connect(NULL, NULL);
    xcb_window_t window = XCB_WINDOW_NONE;
    xcb_atom_t title, transient;
    xcb_screen_iterator_t screens;
    Uint64 started = SDL_GetTicks();
    int failed = 1;
    if (!connection || xcb_connection_has_error(connection))
    {
        if (connection)
        {
            xcb_disconnect(connection);
        }
        return 1;
    }
    title = native_atom(connection, "_NET_WM_NAME");
    transient = native_atom(connection, "WM_TRANSIENT_FOR");
    while (!window && SDL_GetTicks() - started < 5000)
    {
        screens = xcb_setup_roots_iterator(xcb_get_setup(connection));
        while (screens.rem && !window)
        {
            unsigned budget = 4096;
            window =
                native_find(connection, screens.data->root, title, transient, expected, 6, &budget);
            if (!window)
            {
                xcb_screen_next(&screens);
            }
        }
        if (!window)
        {
            SDL_Delay(10);
        }
    }
    if (window && expected->cancel)
    {
        xcb_client_message_event_t event = { 0 };
        xcb_generic_error_t *error;
        event.response_type = XCB_CLIENT_MESSAGE;
        event.format = 32;
        event.window = window;
        event.type = native_atom(connection, "WM_PROTOCOLS");
        event.data.data32[0] = native_atom(connection, "WM_DELETE_WINDOW");
        error = xcb_request_check(
            connection, xcb_send_event_checked(connection, 0, window, 0, (const char *)&event));
        failed = error != NULL;
        free(error);
    }
    else if (window)
    {
        xcb_key_press_event_t event = { 0 };
        xcb_generic_error_t *error;
        event.response_type = XCB_KEY_PRESS;
        event.detail = native_return_key(connection);
        event.root = screens.data->root;
        event.event = window;
        event.same_screen = 1;
        if (event.detail)
        {
            error = xcb_request_check(
                connection,
                xcb_send_event_checked(
                    connection, 0, window, XCB_EVENT_MASK_KEY_PRESS, (const char *)&event));
            failed = error != NULL;
            free(error);
            event.response_type = XCB_KEY_RELEASE;
            error = xcb_request_check(
                connection,
                xcb_send_event_checked(
                    connection, 0, window, XCB_EVENT_MASK_KEY_RELEASE, (const char *)&event));
            failed |= error != NULL;
            free(error);
        }
    }
    xcb_flush(connection);
    xcb_disconnect(connection);
    return failed;
}

/**
 * @brief Runs the addressed response by a separate process before fork within the present SDL dialog.
 * @param executable The borrowed name of the current binary to look for in the PATH; not NULL or empty.
 * @param reply Borrowed response parameters; strings are copied at start, not NULL.
 * @param process Mandatory PID output; on success the caller must execute waitpid.
 * @return Zero after start; POSIX error code on failure, PID is not used.
 */
static int native_start_reply(const char *executable, const native_reply *reply, pid_t *process)
{
    char owner[16];
    char *arguments[] = { (char *)executable,        "--respond",          owner,
                          reply->cancel ? "1" : "0", (char *)reply->title, NULL };
    snprintf(owner, sizeof(owner), "%lu", (unsigned long)reply->owner);
    /* The XCB stream could hold the ASan allocator when SDL forks: the child inherited a busy lock.
     * posix_spawn detaches the allocator assistant; the actual SDK message path is preserved. */
    return posix_spawnp(process, executable, NULL, NULL, arguments, environ);
}

/**
 * @brief Waits for its own assistant, repeating waitpid only on the EINTR signal.
 * @param process A positive PID of a successfully started and not yet assembled helper.
 * @return Zero after default successful response; one if wait or assistant fails.
 */
static int native_wait_reply(pid_t process)
{
    int status;
    pid_t result;
    do
    {
        result = waitpid(process, &status, 0);
    }
    while (result < 0 && errno == EINTR);
    return result != process || !WIFEXITED(status) || WEXITSTATUS(status) != 0;
}

/**
 * @brief Parses the internal CLI of the assistant and responds only to its own X11 dialog.
 * @param argv Five borrowed process arguments; owner is a decimal XID, cancel is 0/1.
 * @return Zero for successful response, one for X11 error, 2 for incorrect arguments.
 */
static int native_helper(char **argv)
{
    native_reply reply = { 0 };
    char *end;
    unsigned long owner;
    int result;
    errno = 0;
    owner = strtoul(argv[2], &end, 10);
    if (errno || argv[2][0] < '0' || argv[2][0] > '9' || *end || !owner || owner > UINT32_MAX ||
        (strcmp(argv[3], "0") && strcmp(argv[3], "1")) || !argv[4][0] ||
        strlen(argv[4]) >= sizeof(reply.title))
    {
        return 2;
    }
    reply.owner = (xcb_window_t)owner;
    reply.cancel = argv[3][0] == '1';
    memcpy(reply.title, argv[4], strlen(argv[4]) + 1);
    result = native_respond(&reply);
    SDL_Quit();
    return result;
}

/**
 * @brief Tests real classic/UTF-8 dialogs with Return and system shutdown on X11.
 * @param argc One argument of the normal start or five arguments of the internal --respond.
 * @param argv Borrowing OS strings, not NULL; argv[0] sets the current binary for spawnp.
 * @return Zero on success, 77 out of X11, one on failure, 2 on incorrect CLI; releases the
 * application and gathers its own response processes.
 */
int main(int argc, char **argv)
{
    if (argc == 5 && !strcmp(argv[1], "--respond"))
    {
        return native_helper(argv);
    }
    if (argc != 1)
    {
        return 2;
    }
    size_t live = tkui_test_live_allocations();
    tkui_app *app = tkui_app_create();
    tkui_window *owner;
    void *native = NULL;
    int classic, cancel, failures = 0;
    if (!app)
    {
        return 1;
    }
    if (strcmp(SDL_GetCurrentVideoDriver(), "x11"))
    {
        tkui_app_destroy(app);
        return 77;
    }
    owner = tkui_window_create_utf8(app, "native message owner", 240, 120);
    if (!owner || tkui_sdl_window_native_handle(owner->native, &native) != TKUI_SDL_OK)
    {
        tkui_app_destroy(app);
        return 1;
    }
    tkui_window_show(owner);
    for (classic = 0; classic < 2; ++classic)
    {
        for (cancel = 0; cancel < 2; ++cancel)
        {
            native_reply reply = { 0 };
            pid_t process;
            tkui_dialog_result result;
            wchar_t wide_title[96];
            int sent = 1;
            reply.owner =
                (xcb_window_t)SDL_GetNumberProperty(SDL_GetWindowProperties((SDL_Window *)native),
                                                    SDL_PROP_WINDOW_X11_WINDOW_NUMBER,
                                                    0);
            reply.cancel = cancel;
            snprintf(reply.title,
                     sizeof(reply.title),
                     "tactik-message-%lu-%d-%d",
                     (unsigned long)getpid(),
                     classic,
                     cancel);
            if (!reply.owner || !tkui_utf8_to_wide(reply.title, wide_title, 96))
            {
                ++failures;
                break;
            }
            if (native_start_reply(argv[0], &reply, &process))
            {
                ++failures;
                break;
            }
            result = classic ? tkui_message_box(app,
                                                owner,
                                                wide_title,
                                                L"Привет 🚀\nNative X11 dialog",
                                                TKUI_MESSAGE_ABORT_RETRY_IGNORE,
                                                TKUI_MESSAGE_ICON_INFORMATION,
                                                1)
                             : tkui_message_box_utf8(app,
                                                     owner,
                                                     reply.title,
                                                     "Привет 🚀\nNative X11 dialog",
                                                     TKUI_MESSAGE_ABORT_RETRY_IGNORE,
                                                     TKUI_MESSAGE_ICON_INFORMATION,
                                                     1);
            sent = native_wait_reply(process);
            if (sent || result != (cancel ? TKUI_DIALOG_CANCEL : TKUI_DIALOG_RETRY) ||
                tkui_app_last_status(app) != TKUI_OK)
            {
                fprintf(stderr,
                        "classic=%d cancel=%d sent=%d result=%d\n",
                        classic,
                        cancel,
                        sent,
                        (int)result);
                ++failures;
            }
        }
    }
    tkui_app_destroy(app);
    return failures || tkui_test_live_allocations() != live ? 1 : 0;
}
