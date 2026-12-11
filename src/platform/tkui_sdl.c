/** @file tkui_sdl.c @brief Real SDL3 windows, CPU surfaces and independent UI events. */
#define SDL_MAIN_HANDLED
#include "tkui_sdl.h"
#include "tactik/tkui_unicode.h"
#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>
#include <limits.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>
#ifdef TACTIK_SDL_X11_POINTER_TARGET
#include <X11/Xlib.h>
#include <xcb/xcb.h>
#endif
#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <commctrl.h>
#endif

/** @brief The service record is separated from the types and models of the library components. */
struct tkui_sdl_window
{
    SDL_Window *native;
    SDL_WindowID id;
    unsigned canvas_count; /**< The number of canvases holding the window. */
    unsigned pointer_buttons;
    int redraw_pending; /**< Your own EXPOSED is already waiting for delivery through the queue service. */
    tkui_sdl_cursor_kind cursor_kind;
    struct tkui_sdl_window *parent, *next;
#ifdef _WIN32
    HWND handle;
    int in_size_move;
#endif
};

/** @brief The state is only available to the main thread; SDL has its own synchronization. */
static unsigned tkui_sdl_references;
static int tkui_sdl_owns_framebuffer_hint;
static SDL_ThreadID tkui_sdl_thread;
static tkui_sdl_window *tkui_sdl_windows;
/** @brief Only the waiting UI thread is provided by the handler to the Windows system loop. */
static tkui_sdl_live_resize_fn tkui_sdl_live_resize;
/* Only the last recipient of the pointer event is allowed to change the global SDL cursor. */
static tkui_sdl_window *tkui_sdl_cursor_owner;
/* DEFAULT is borrowed; for each subsequent type, one lazy cache is provided. */
static SDL_Cursor *tkui_sdl_cursors[TKUI_SDL_CURSOR_NO];
static int tkui_sdl_cursor_unavailable[TKUI_SDL_CURSOR_NO];

#ifdef TACTIK_SDL_X11_POINTER_TARGET
/** @brief The type of documented bridge; the event queue remains with Xlib/SDL. */
typedef xcb_connection_t *(*tkui_sdl_xcb_connection_fn)(Display *display);
/** @brief Optional X11 runtime dependency; released at last shutdown. */
static SDL_SharedObject *tkui_sdl_xcb_bridge;
static tkui_sdl_xcb_connection_fn tkui_sdl_xcb_connection;
#endif

/**
 * @brief Returns default instead of any custom form, keeping the foreign SDL cursor.
 * @return Returns nothing; the system default is borrowed from SDL and is not destroyed.
 */
static void tkui_sdl_cursor_restore(void)
{
    SDL_Cursor *current = SDL_GetCursor();
    unsigned index;
    for (index = 0; current && index < TKUI_SDL_CURSOR_NO; ++index)
    {
        if (current == tkui_sdl_cursors[index])
        {
            SDL_Cursor *default_cursor = SDL_GetDefaultCursor();
            if (default_cursor)
            {
                (void)SDL_SetCursor(default_cursor);
            }
            return;
        }
    }
}

/**
 * @brief Applies the requested form of the last window, including allowing/deny drag/drop.
 * @param window Borrowed registered UI thread window; not NULL.
 * @return Returns nothing; an error creating the system cursor leaves default until shutdown.
 */
static void tkui_sdl_cursor_apply(tkui_sdl_window *window)
{
    SDL_Cursor *cursor;
    if (tkui_sdl_cursor_owner != window)
    {
        return;
    }
    cursor = SDL_GetDefaultCursor();
    if (window->cursor_kind != TKUI_SDL_CURSOR_DEFAULT)
    {
        unsigned index = (unsigned)window->cursor_kind - 1;
        if (!tkui_sdl_cursors[index] && !tkui_sdl_cursor_unavailable[index])
        {
            static const SDL_SystemCursor kinds[] = {
                SDL_SYSTEM_CURSOR_POINTER,    SDL_SYSTEM_CURSOR_TEXT,
                SDL_SYSTEM_CURSOR_EW_RESIZE,  SDL_SYSTEM_CURSOR_MOVE,
                SDL_SYSTEM_CURSOR_NS_RESIZE,  SDL_SYSTEM_CURSOR_CROSSHAIR,
                SDL_SYSTEM_CURSOR_NOT_ALLOWED
            };
            tkui_sdl_cursors[index] = SDL_CreateSystemCursor(kinds[index]);
            tkui_sdl_cursor_unavailable[index] = !tkui_sdl_cursors[index];
        }
        if (tkui_sdl_cursors[index])
        {
            cursor = tkui_sdl_cursors[index];
        }
    }
    if (cursor && SDL_GetCursor() != cursor)
    {
        (void)SDL_SetCursor(cursor);
    }
}

/**
 * @brief Removes the last pointer ownership of the specified window only.
 * @param window Borrowed current window or NULL for unconditional shutdown.
 * @return Returns nothing; the requested window shapes are saved for the next login.
 */
static void tkui_sdl_cursor_release(tkui_sdl_window *window)
{
    if (!window || tkui_sdl_cursor_owner == window)
    {
        tkui_sdl_cursor_owner = NULL;
        tkui_sdl_cursor_restore();
    }
}

/**
 * @brief Removes the cursor of the child popup immediately when hiding the parent, without affecting the other window.
 * @param window Borrowed registered parent window; not NULL.
 * @return Returns nothing; the late LEAVE keeps a separate rule for the exact owner.
 */
static void tkui_sdl_cursor_release_tree(tkui_sdl_window *window)
{
    tkui_sdl_window *current;
    for (current = tkui_sdl_cursor_owner; current; current = current->parent)
    {
        if (current == window)
        {
            tkui_sdl_cursor_release(NULL);
            return;
        }
    }
}

/**
 * @brief Changes the synchronous layout handler for the timeout in the UI thread.
 * @param resize The handler of stable client size or NULL for disconnect.
 * @return Previous handler. The operation does not call user code.
 */
tkui_sdl_live_resize_fn tkui_sdl_set_live_resize(tkui_sdl_live_resize_fn resize)
{
    tkui_sdl_live_resize_fn previous = tkui_sdl_live_resize;
    tkui_sdl_live_resize = resize;
    return previous;
}

#ifdef _WIN32
/** @brief Inline messages from layout or present do not start the second frame. */
static int tkui_sdl_resize_in_progress;
/** @brief The registered SDL type does not overlap with other users' events. */
static Uint32 tkui_sdl_settings_event;

/**
 * @brief Provides settings and updates the layout when you drag the border of your HWND.
 * @param handle Active custom SDL window until the end of WM_NCDESTROY.
 * @param message The Windows message code passed to the source SDL procedure unchanged.
 * @param wparam The first parameter of the message, not interpreted.
 * @param lparam For WM_WINDOWPOSCHANGED indicates the borrowed WINDOWPOS before returning.
 * @param id The record identifier of the subclass.
 * @param data Borrowing the recording of the live window.
 * @return The result of the SDL source procedure. The layout is given the already confirmed dimensions.
 */
static LRESULT CALLBACK tkui_sdl_windows_message(
    HWND handle, UINT message, WPARAM wparam, LPARAM lparam, UINT_PTR id, DWORD_PTR data)
{
    tkui_sdl_window *window = (tkui_sdl_window *)data;
    int resize = message == WM_WINDOWPOSCHANGED && window && window->in_size_move &&
                 tkui_sdl_live_resize && !tkui_sdl_resize_in_progress &&
                 !(((const WINDOWPOS *)lparam)->flags & SWP_NOSIZE);
    LRESULT result;
    if (window && (message == WM_ENTERSIZEMOVE || message == WM_EXITSIZEMOVE))
    {
        window->in_size_move = message == WM_ENTERSIZEMOVE;
    }
    if (window && tkui_sdl_settings_event &&
        (message == WM_SETTINGCHANGE || message == WM_SYSCOLORCHANGE || message == WM_THEMECHANGED))
    {
        SDL_Event changed;
        memset(&changed, 0, sizeof(changed));
        changed.type = tkui_sdl_settings_event;
        /* The event does not store HWND/window: closing the window before extracting remains safe. */
        (void)SDL_PushEvent(&changed);
    }
    if (resize)
    {
        /* Merge the nested size changes, including from the SDL observers. */
        tkui_sdl_resize_in_progress = 1;
    }
    result = DefSubclassProc(handle, message, wparam, lparam);
    if (resize)
    {
        /* The source procedure could call inline messages or destroy the window. By this point, SDL had
           already updated the geometry and stopped sending events under its mutex. */
        window = GetWindowSubclass(handle, tkui_sdl_windows_message, id, &data)
                     ? (tkui_sdl_window *)data
                     : NULL;
        if (window && window->in_size_move && tkui_sdl_live_resize && !IsIconic(handle))
        {
            tkui_sdl_live_resize(window);
        }
        tkui_sdl_resize_in_progress = 0;
    }
    return result;
}

/**
 * @brief Attaches notifications only to its own HWND, preserving the procedure and SDL userdata.
 * @param window Editable entry with an existing native SDL window; not NULL.
 * @return OK or PLATFORM; the dummy driver without HWND does not require a Windows adapter. If
 * it fails, the calling code destroys the created SDL window.
 */
static tkui_sdl_status tkui_sdl_windows_attach(tkui_sdl_window *window)
{
    window->handle = (HWND)SDL_GetPointerProperty(
        SDL_GetWindowProperties(window->native), SDL_PROP_WINDOW_WIN32_HWND_POINTER, NULL);
    if (!window->handle)
    {
        return TKUI_SDL_OK;
    }
    /* The record belongs only to this library. */
    return SetWindowSubclass(window->handle, tkui_sdl_windows_message, 1, (DWORD_PTR)window)
               ? TKUI_SDL_OK
               : TKUI_SDL_PLATFORM;
}

/**
 * @brief Removes the library handler from the window chain before SDL_DestroyWindow.
 * @param window The current entry of its window to be modified; not NULL.
 * @return OK on success or PLATFORM on failure. In case of failure, HWND remains in the window record.
 */
static tkui_sdl_status tkui_sdl_windows_detach(tkui_sdl_window *window)
{
    if (window->handle && !RemoveWindowSubclass(window->handle, tkui_sdl_windows_message, 1))
    {
        return TKUI_SDL_PLATFORM;
    }
    window->handle = NULL;
    return TKUI_SDL_OK;
}
#endif

/**
 * @brief Checks the stream before accessing the changing state of the service.
 * @return OK for initialized main thread; otherwise violation code.
 */
static tkui_sdl_status tkui_sdl_check(void)
{
    if (!SDL_IsMainThread())
    {
        return TKUI_SDL_THREAD;
    }
    if (!tkui_sdl_references)
    {
        return TKUI_SDL_NOT_INITIALIZED;
    }
    return SDL_GetCurrentThreadID() == tkui_sdl_thread ? TKUI_SDL_OK : TKUI_SDL_THREAD;
}

/**
 * @brief Provides the loop adapter with validation before calling the application state.
 * @return OK for initialized UI thread or THREAD/NOT_INITIALIZED without side effects.
 */
tkui_sdl_status tkui_sdl_check_thread(void)
{
    return tkui_sdl_check();
}

/**
 * @brief Checks the ownership of the window without renaming the caller pointer.
 * @param window The borrowed address to check; NULL is considered an error.
 * @return OK when the window is active or the thread break code or argument.
 */
static tkui_sdl_status tkui_sdl_check_window(const tkui_sdl_window *window)
{
    tkui_sdl_window *current;
    tkui_sdl_status status = tkui_sdl_check();
    if (status != TKUI_SDL_OK)
    {
        return status;
    }
    for (current = tkui_sdl_windows; current; current = current->next)
    {
        if (current == window)
        {
            return TKUI_SDL_OK;
        }
    }
    return TKUI_SDL_ARGUMENT;
}

/**
 * @brief Copying the correct UTF-8 with zero to the CRT memory.
 * @param text Borrowed checked string; not NULL.
 * @return The current snapshot or NULL if memory is out.
 */
static char *tkui_sdl_copy_text(const char *text)
{
    size_t length = strlen(text);
    char *copy;
    if (length == SIZE_MAX)
    {
        return NULL;
    }
    copy = (char *)malloc(length + 1);
    if (copy)
    {
        memcpy(copy, text, length + 1);
    }
    return copy;
}

/**
 * @brief Acquire SDL video and prefer the native framebuffer for X11 CPU surfaces.
 * @details Honor host hints for framebuffer acceleration and IME composition. Acquire the
 * optional X11/XCB bridge on X11. Local window input also works without the bridge.
 * @return OK on success, THREAD off the main thread, PLATFORM on video initialization failure,
 * or MEMORY on reference overflow or failure to initialize hints or the settings event.
 */
tkui_sdl_status tkui_sdl_initialize(void)
{
    if (!SDL_IsMainThread())
    {
        return TKUI_SDL_THREAD;
    }
    if (tkui_sdl_references == UINT_MAX)
    {
        return TKUI_SDL_MEMORY;
    }
    if (!tkui_sdl_references)
    {
        SDL_SetMainReady();
        /* Otherwise XIM/Fcitx leaves preedit with the server and does not send SDL_TEXT_EDITING. */
        if (!SDL_GetHint(SDL_HINT_IME_IMPLEMENTED_UI))
        {
            if (!SDL_SetHintWithPriority(
                    SDL_HINT_IME_IMPLEMENTED_UI, "composition", SDL_HINT_DEFAULT) &&
                !SDL_GetHint(SDL_HINT_IME_IMPLEMENTED_UI))
            {
                return TKUI_SDL_MEMORY;
            }
        }
        if (!SDL_InitSubSystem(SDL_INIT_VIDEO))
        {
            return TKUI_SDL_PLATFORM;
        }
        /* Creating the GL texture renderer can recreate an X11 window on its first paint.
         * Keep the mapped window, keyboard focus and modal relationships across that paint. */
        if (!strcmp(SDL_GetCurrentVideoDriver(), "x11") &&
            !SDL_GetHint(SDL_HINT_FRAMEBUFFER_ACCELERATION))
        {
            if (!SDL_SetHintWithPriority(SDL_HINT_FRAMEBUFFER_ACCELERATION, "0", SDL_HINT_DEFAULT))
            {
                SDL_QuitSubSystem(SDL_INIT_VIDEO);
                return TKUI_SDL_MEMORY;
            }
            tkui_sdl_owns_framebuffer_hint = 1;
        }
#ifdef _WIN32
        tkui_sdl_settings_event = SDL_RegisterEvents(1);
        if (!tkui_sdl_settings_event)
        {
            SDL_QuitSubSystem(SDL_INIT_VIDEO);
            return TKUI_SDL_PLATFORM;
        }
#endif
        tkui_sdl_thread = SDL_GetCurrentThreadID();
#ifdef TACTIK_SDL_X11_POINTER_TARGET
        if (!strcmp(SDL_GetCurrentVideoDriver(), "x11"))
        {
            tkui_sdl_xcb_bridge = SDL_LoadObject("libX11-xcb.so.1");
            if (tkui_sdl_xcb_bridge)
            {
                tkui_sdl_xcb_connection = (tkui_sdl_xcb_connection_fn)SDL_LoadFunction(
                    tkui_sdl_xcb_bridge, "XGetXCBConnection");
            }
        }
#endif
    }
    ++tkui_sdl_references;
    return TKUI_SDL_OK;
}

/**
 * @brief Release the video reference, owned framebuffer hint, cursors and optional XCB bridge
 * at the last shutdown.
 * @return OK on success, or BUSY, THREAD or NOT_INITIALIZED on failure.
 */
tkui_sdl_status tkui_sdl_shutdown(void)
{
    tkui_sdl_status status = tkui_sdl_check();
    if (status != TKUI_SDL_OK)
    {
        return status;
    }
    if (tkui_sdl_references == 1 && tkui_sdl_windows)
    {
        return TKUI_SDL_BUSY;
    }
    if (!--tkui_sdl_references)
    {
        unsigned index;
        tkui_sdl_cursor_release(NULL);
        for (index = 0; index < TKUI_SDL_CURSOR_NO; ++index)
        {
            SDL_DestroyCursor(tkui_sdl_cursors[index]);
            tkui_sdl_cursors[index] = NULL;
            tkui_sdl_cursor_unavailable[index] = 0;
        }
#ifdef _WIN32
        tkui_sdl_settings_event = 0;
#endif
#ifdef TACTIK_SDL_X11_POINTER_TARGET
        tkui_sdl_xcb_connection = NULL;
        if (tkui_sdl_xcb_bridge)
        {
            SDL_UnloadObject(tkui_sdl_xcb_bridge);
            tkui_sdl_xcb_bridge = NULL;
        }
#endif
        if (tkui_sdl_owns_framebuffer_hint)
        {
            const char *hint = SDL_GetHint(SDL_HINT_FRAMEBUFFER_ACCELERATION);
            if (hint && !strcmp(hint, "0"))
            {
                /* A higher-priority host setting made during the session takes precedence. */
                SDL_SetHintWithPriority(SDL_HINT_FRAMEBUFFER_ACCELERATION, NULL, SDL_HINT_DEFAULT);
            }
            tkui_sdl_owns_framebuffer_hint = 0;
        }
        SDL_QuitSubSystem(SDL_INIT_VIDEO);
        tkui_sdl_thread = 0;
    }
    return TKUI_SDL_OK;
}

/**
 * @brief Connects the configuration bridge and publishes the finished window in the single registry.
 * @param window A custom calloc record with live native; consumed on any result.
 * @param result Mandatory null output; takes ownership of the record only on success.
 * @return OK or PLATFORM; SDK window and record are released when bridge fails.
 */
static tkui_sdl_status tkui_sdl_window_publish(tkui_sdl_window *window, tkui_sdl_window **result)
{
#ifdef _WIN32
    if (tkui_sdl_windows_attach(window) != TKUI_SDL_OK)
    {
        SDL_DestroyWindow(window->native);
        free(window);
        return TKUI_SDL_PLATFORM;
    }
#endif
    window->id = SDL_GetWindowID(window->native);
    window->next = tkui_sdl_windows;
    tkui_sdl_windows = window;
    *result = window;
    return TKUI_SDL_OK;
}

/**
 * @brief Creates a stand-alone window with screen density.
 * @param title The valid UTF-8 string to be copied with zero; not NULL.
 * @param width Positive width in the window coordinates.
 * @param height Positive height in the window coordinates.
 * @param flags Known TKUI_SDL_WINDOW_* flags.
 * @param result Required possessive output; NULL on error.
 * @return OK or error code; partially created resources are released.
 * @note The Windows window receives the configuration notification bridge with the SDL/userdata procedure saved.
 */
tkui_sdl_status tkui_sdl_window_create(
    const char *title, int width, int height, unsigned flags, tkui_sdl_window **result)
{
    tkui_sdl_status status = tkui_sdl_check();
    tkui_sdl_window *window;
    SDL_WindowFlags native_flags = SDL_WINDOW_HIGH_PIXEL_DENSITY;
    if (!result)
    {
        return TKUI_SDL_ARGUMENT;
    }
    *result = NULL;
    if (status != TKUI_SDL_OK)
    {
        return status;
    }
    if (!tkui_utf8_validate(title) || width <= 0 || height <= 0 ||
        (flags & ~(TKUI_SDL_WINDOW_HIDDEN | TKUI_SDL_WINDOW_RESIZABLE)))
    {
        return TKUI_SDL_ARGUMENT;
    }
    window = (tkui_sdl_window *)calloc(1, sizeof(*window));
    if (!window)
    {
        return TKUI_SDL_MEMORY;
    }
    if (flags & TKUI_SDL_WINDOW_HIDDEN)
    {
        native_flags |= SDL_WINDOW_HIDDEN;
    }
    if (flags & TKUI_SDL_WINDOW_RESIZABLE)
    {
        native_flags |= SDL_WINDOW_RESIZABLE;
    }
    window->native = SDL_CreateWindow(title, width, height, native_flags);
    if (!window->native)
    {
        free(window);
        return TKUI_SDL_PLATFORM;
    }
    return tkui_sdl_window_publish(window, result);
}

/**
 * @brief Creates a real SDL popup, keeping the parent until all children are explicitly destroyed.
 * @param parent Borrowed live UI thread or popup; not NULL.
 * @param x The shift in the window coordinates relative to the parent; negative values are allowed.
 * @param y The shift in the window coordinates relative to the parent; negative values are allowed.
 * @param width Positive requested width, actual size is set by the window manager.
 * @param height Positive requested height, actual size is set by the window manager.
 * @param flags HIDDEN and/or TOOLTIP or 0; RESIZABLE and unknown bits are not allowed.
 * @param result Requires a self-exit; NULL on any failure.
 * @return OK or check/memory/platform error; no popup on the driver gives PLATFORM.
 */
tkui_sdl_status tkui_sdl_window_create_popup(tkui_sdl_window *parent,
                                             int x,
                                             int y,
                                             int width,
                                             int height,
                                             unsigned flags,
                                             tkui_sdl_window **result)
{
    tkui_sdl_status status;
    tkui_sdl_window *window;
    SDL_WindowFlags native_flags =
        SDL_WINDOW_HIGH_PIXEL_DENSITY |
        (flags & TKUI_SDL_WINDOW_TOOLTIP ? SDL_WINDOW_TOOLTIP : SDL_WINDOW_POPUP_MENU);
    if (!result)
    {
        return TKUI_SDL_ARGUMENT;
    }
    *result = NULL;
    status = tkui_sdl_check_window(parent);
    if (status != TKUI_SDL_OK)
    {
        return status;
    }
    if (width <= 0 || height <= 0 || (flags & ~(TKUI_SDL_WINDOW_HIDDEN | TKUI_SDL_WINDOW_TOOLTIP)))
    {
        return TKUI_SDL_ARGUMENT;
    }
    window = (tkui_sdl_window *)calloc(1, sizeof(*window));
    if (!window)
    {
        return TKUI_SDL_MEMORY;
    }
    if (flags & TKUI_SDL_WINDOW_HIDDEN)
    {
        native_flags |= SDL_WINDOW_HIDDEN;
    }
    window->native = SDL_CreatePopupWindow(parent->native, x, y, width, height, native_flags);
    if (!window->native)
    {
        free(window);
        return TKUI_SDL_PLATFORM;
    }
    window->parent = parent;
    return tkui_sdl_window_publish(window, result);
}

/**
 * @brief Removes the window from the registry before freeing system resource.
 * @param window The active window to pass or NULL.
 * @return OK or error code; if the resource fails, it remains active.
 */
tkui_sdl_status tkui_sdl_window_destroy(tkui_sdl_window *window)
{
    tkui_sdl_window **link, *candidate;
    tkui_sdl_status status;
    if (!window)
    {
        return TKUI_SDL_OK;
    }
    status = tkui_sdl_check_window(window);
    if (status != TKUI_SDL_OK)
    {
        return status;
    }
    if (window->canvas_count)
    {
        return TKUI_SDL_BUSY;
    }
    for (candidate = tkui_sdl_windows; candidate; candidate = candidate->next)
    {
        if (candidate->parent == window)
        {
            /* SDL would implicitly destroy the child, leaving its wrapper/canvas with a dead native. */
            return TKUI_SDL_BUSY;
        }
    }
#ifdef _WIN32
    status = tkui_sdl_windows_detach(window);
    if (status != TKUI_SDL_OK)
    {
        return status;
    }
#endif
    for (link = &tkui_sdl_windows; *link && *link != window; link = &(*link)->next)
    {
        /* The above check ensures that the window is present in the current thread list. */
    }
    if (!*link)
    {
        /* The safe exit saves the list when the registry invariant is violated. */
        return TKUI_SDL_ARGUMENT;
    }
    *link = window->next;
    tkui_sdl_cursor_release(window);
    SDL_DestroyWindow(window->native);
    free(window);
    return TKUI_SDL_OK;
}

/**
 * @brief Adjusts the shape of a window without changing the pointer over another window in the common queue.
 * @param window Borrowed registered UI thread window; not NULL.
 * @param kind DEFAULT, POINTER, TEXT, RESIZE_HORIZONTAL, MOVE, RESIZE_VERTICAL, CROSS or NO.
 * @return OK or check error; inavailable system cursor replaced by default.
 */
tkui_sdl_status tkui_sdl_window_set_cursor(tkui_sdl_window *window, tkui_sdl_cursor_kind kind)
{
    tkui_sdl_status status = tkui_sdl_check_window(window);
    if (status != TKUI_SDL_OK)
    {
        return status;
    }
    if (kind < TKUI_SDL_CURSOR_DEFAULT || kind > TKUI_SDL_CURSOR_NO)
    {
        return TKUI_SDL_ARGUMENT;
    }
    window->cursor_kind = kind;
    tkui_sdl_cursor_apply(window);
    return TKUI_SDL_OK;
}

/**
 * @brief Returns the borrowed SDL_Window* only after checking the UI thread and lifetime.
 * @param window Registered service window, not NULL.
 * @param handle Mandatory void* exit without ownership; saved on error.
 * @return OK or ARGUMENT/THREAD/NOT_INITIALIZED; does not call SDK callbacks.
 */
tkui_sdl_status tkui_sdl_window_native_handle(tkui_sdl_window *window, void **handle)
{
    tkui_sdl_status status = tkui_sdl_check_window(window);
    if (status != TKUI_SDL_OK)
    {
        return status;
    }
    if (!handle)
    {
        return TKUI_SDL_ARGUMENT;
    }
    *handle = window->native;
    return TKUI_SDL_OK;
}

/**
 * @brief Returns the logical shape of the window even when running SDL dummy without cursor resources.
 * @param window Borrowed registered UI thread window; not NULL.
 * @param kind A mandatory output that is saved in case of error.
 * @return OK or window/stream/output check error; no allocations.
 */
tkui_sdl_status tkui_sdl_window_get_cursor(tkui_sdl_window *window, tkui_sdl_cursor_kind *kind)
{
    tkui_sdl_status status = tkui_sdl_check_window(window);
    if (status != TKUI_SDL_OK)
    {
        return status;
    }
    if (!kind)
    {
        return TKUI_SDL_ARGUMENT;
    }
    *kind = window->cursor_kind;
    return TKUI_SDL_OK;
}

/**
 * @brief Changes the visibility of the window and removes its own cursor when hidden without changing ownership.
 * @param window Borrowed active window; not NULL.
 * @param visible A non-zero value shows the window; a zero value hides it.
 * @return OK or a check or platform error code. Hiding an active Windows modal may reactivate its owner.
 */
tkui_sdl_status tkui_sdl_window_show(tkui_sdl_window *window, int visible)
{
    tkui_sdl_status status = tkui_sdl_check_window(window);
#ifdef _WIN32
    HWND modal_owner = NULL;
#endif
    if (status != TKUI_SDL_OK)
    {
        return status;
    }
#ifdef _WIN32
    if (!visible && window->handle && GetActiveWindow() == window->handle &&
        (SDL_GetWindowFlags(window->native) & SDL_WINDOW_MODAL))
    {
        modal_owner = GetWindow(window->handle, GW_OWNER);
    }
#endif
    if (!(visible ? SDL_ShowWindow(window->native) : SDL_HideWindow(window->native)))
    {
        return TKUI_SDL_PLATFORM;
    }
    if (!visible)
    {
#ifdef _WIN32
        /* Win32 can leave a hidden modal as the active window after SDL re-enables the owner. */
        HWND active = GetActiveWindow();
        if (modal_owner && (!active || active == window->handle) && IsWindowVisible(modal_owner) &&
            IsWindowEnabled(modal_owner) && !IsIconic(modal_owner))
        {
            SetActiveWindow(modal_owner);
        }
#endif
        tkui_sdl_cursor_release_tree(window);
    }
    return TKUI_SDL_OK;
}

/**
 * @brief Waits for confirmation of mapping/size before selecting physical metrics popup.
 * @param window Borrowed live window of UI thread; not NULL.
 * @return OK or thread/argument/SDK error; ownership and public callbacks remain unchanged.
 */
tkui_sdl_status tkui_sdl_window_sync(tkui_sdl_window *window)
{
    tkui_sdl_status status = tkui_sdl_check_window(window);
    if (status != TKUI_SDL_OK)
    {
        return status;
    }
    return SDL_SyncWindow(window->native) ? TKUI_SDL_OK : TKUI_SDL_PLATFORM;
}

/**
 * @brief Sets the UTF-8 header after checking the window's UI thread affiliation.
 * @param window Borrowed active window; not NULL.
 * @param title A valid UTF-8 string with zero; not NULL, copied from SDK.
 * @return OK or validation/platform error; window ownership retained.
 */
tkui_sdl_status tkui_sdl_window_set_title(tkui_sdl_window *window, const char *title)
{
    tkui_sdl_status status = tkui_sdl_check_window(window);
    if (status != TKUI_SDL_OK)
    {
        return status;
    }
    if (!tkui_utf8_validate(title))
    {
        return TKUI_SDL_ARGUMENT;
    }
    return SDL_SetWindowTitle(window->native, title) ? TKUI_SDL_OK : TKUI_SDL_PLATFORM;
}

/**
 * @brief Reads the window coordinate size, physical pixels and recommended scale.
 * @param window Borrowed active window; not NULL.
 * @param size Mandatory exit; changes only on success.
 * @return OK either the check or platform error code.
 */
tkui_sdl_status tkui_sdl_window_size(tkui_sdl_window *window, tkui_sdl_size *size)
{
    tkui_sdl_size value;
    tkui_sdl_status status = tkui_sdl_check_window(window);
    if (status != TKUI_SDL_OK)
    {
        return status;
    }
    if (!size)
    {
        return TKUI_SDL_ARGUMENT;
    }
    if (!SDL_GetWindowSize(window->native, &value.width, &value.height) ||
        !SDL_GetWindowSizeInPixels(window->native, &value.pixel_width, &value.pixel_height))
    {
        return TKUI_SDL_PLATFORM;
    }
    value.display_scale = SDL_GetWindowDisplayScale(window->native);
    if (value.display_scale <= 0.0f)
    {
        return TKUI_SDL_PLATFORM;
    }
    *size = value;
    return TKUI_SDL_OK;
}

/**
 * @brief Reads the normal state before applying client geometry and constraints.
 * @param window Borrowed live window of UI thread; not NULL.
 * @param normal Required output 0 for minimized/maximized, otherwise 1; error saves output.
 * @return OK or check error; visibility and focus remain unchanged.
 */
tkui_sdl_status tkui_sdl_window_normal(tkui_sdl_window *window, int *normal)
{
    tkui_sdl_status status = tkui_sdl_check_window(window);
    if (status != TKUI_SDL_OK)
    {
        return status;
    }
    if (!normal)
    {
        return TKUI_SDL_ARGUMENT;
    }
    *normal = !(SDL_GetWindowFlags(window->native) & (SDL_WINDOW_MINIMIZED | SDL_WINDOW_MAXIMIZED));
    return TKUI_SDL_OK;
}

/**
 * @brief Requests the client size in SDL units, while retaining ownership of the window and canvas.
 * @param window Borrowed active window; not NULL.
 * @param width Positive width in the window coordinates.
 * @param height Positive height in the window coordinates.
 * @return OK or ARGUMENT/THREAD/PLATFORM; minimized/maximized are rejected, size confirmation
 * comes through the SDL queue.
 */
tkui_sdl_status tkui_sdl_window_resize(tkui_sdl_window *window, int width, int height)
{
    int normal;
    tkui_sdl_status status = tkui_sdl_window_normal(window, &normal);
    if (status != TKUI_SDL_OK)
    {
        return status;
    }
    if (width <= 0 || height <= 0 || !normal)
    {
        return TKUI_SDL_ARGUMENT;
    }
    return SDL_SetWindowSize(window->native, width, height) ? TKUI_SDL_OK : TKUI_SDL_PLATFORM;
}

/**
 * @brief Reads the actual HWND style or available SDL properties of the frame.
 * @param window Borrowed live window of UI thread; not NULL.
 * @param flags Required exit; error retains previous value.
 * @return OK or check/argument error; outside of Windows buttons are subject to system policy.
 */
tkui_sdl_status tkui_sdl_window_get_frame(tkui_sdl_window *window, unsigned *flags)
{
    unsigned value = TKUI_SDL_FRAME_MINIMIZE | TKUI_SDL_FRAME_MAXIMIZE;
    SDL_WindowFlags native;
    tkui_sdl_status status = tkui_sdl_check_window(window);
    if (status != TKUI_SDL_OK)
    {
        return status;
    }
    if (!flags)
    {
        return TKUI_SDL_ARGUMENT;
    }
    native = SDL_GetWindowFlags(window->native);
    if (native & SDL_WINDOW_RESIZABLE)
    {
        value |= TKUI_SDL_FRAME_RESIZABLE;
    }
    if (native & SDL_WINDOW_ALWAYS_ON_TOP)
    {
        value |= TKUI_SDL_FRAME_TOPMOST;
    }
#ifdef _WIN32
    if (window->handle)
    {
        LONG_PTR style = GetWindowLongPtrW(window->handle, GWL_STYLE);
        value &= ~(unsigned)(TKUI_SDL_FRAME_MINIMIZE | TKUI_SDL_FRAME_MAXIMIZE);
        if (style & WS_MINIMIZEBOX)
        {
            value |= TKUI_SDL_FRAME_MINIMIZE;
        }
        if (style & WS_MAXIMIZEBOX)
        {
            value |= TKUI_SDL_FRAME_MAXIMIZE;
        }
    }
#endif
    *flags = value;
    return TKUI_SDL_OK;
}

#ifdef _WIN32
/**
 * @brief Applyes resizable header buttons after SDL changes, while preserving the client area.
 * @param window Borrowed window from HWND UI thread; not NULL.
 * @param flags Checked TKUI_SDL_FRAME_* properties.
 * @return Non-zero on success; zero on Win32 failure, the previous style is restored.
 */
static int tkui_sdl_windows_frame(tkui_sdl_window *window, unsigned flags)
{
    RECT client;
    LONG_PTR previous = GetWindowLongPtrW(window->handle, GWL_STYLE);
    LONG_PTR style = previous & ~(LONG_PTR)(WS_MINIMIZEBOX | WS_MAXIMIZEBOX);
    if (flags & TKUI_SDL_FRAME_MINIMIZE)
    {
        style |= WS_MINIMIZEBOX;
    }
    if (flags & TKUI_SDL_FRAME_MAXIMIZE)
    {
        style |= WS_MAXIMIZEBOX;
    }
    if (!GetClientRect(window->handle, &client) ||
        !AdjustWindowRectEx(
            &client, (DWORD)style, FALSE, (DWORD)GetWindowLongPtrW(window->handle, GWL_EXSTYLE)))
    {
        return 0;
    }
    SetLastError(ERROR_SUCCESS);
    if (!SetWindowLongPtrW(window->handle, GWL_STYLE, style) && GetLastError())
    {
        return 0;
    }
    if (!SetWindowPos(window->handle,
                      NULL,
                      0,
                      0,
                      client.right - client.left,
                      client.bottom - client.top,
                      SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED))
    {
        SetWindowLongPtrW(window->handle, GWL_STYLE, previous);
        return 0;
    }
    return 1;
}
#endif

/**
 * @brief Applies supported frame properties by overriding a partial SDK failure.
 * @param window Borrowed live window of UI thread; not NULL.
 * @param flags TKUI_SDL_FRAME_* combination; unknown bits are forbidden.
 * @return OK or ARGUMENT/THREAD/PLATFORM/UNSUPPORTED; no TUI memory is allocated.
 */
tkui_sdl_status tkui_sdl_window_set_frame(tkui_sdl_window *window, unsigned flags)
{
    unsigned previous;
    int normal;
    const unsigned buttons = TKUI_SDL_FRAME_MINIMIZE | TKUI_SDL_FRAME_MAXIMIZE;
    tkui_sdl_status status = tkui_sdl_window_get_frame(window, &previous);
    if (status != TKUI_SDL_OK)
    {
        return status;
    }
    if (flags & ~(unsigned)(TKUI_SDL_FRAME_RESIZABLE | TKUI_SDL_FRAME_MINIMIZE |
                            TKUI_SDL_FRAME_MAXIMIZE | TKUI_SDL_FRAME_TOPMOST))
    {
        return TKUI_SDL_ARGUMENT;
    }
    status = tkui_sdl_window_normal(window, &normal);
    if (status != TKUI_SDL_OK || !normal)
    {
        return status == TKUI_SDL_OK ? TKUI_SDL_ARGUMENT : status;
    }
    if (previous == flags)
    {
        return TKUI_SDL_OK;
    }
    /* SDL does not provide general control over individual header buttons. */
#ifdef _WIN32
    if (!window->handle && ((previous ^ flags) & buttons))
#else
    if ((previous ^ flags) & buttons)
#endif
    {
        return TKUI_SDL_UNSUPPORTED;
    }
    if (((previous ^ flags) & TKUI_SDL_FRAME_RESIZABLE) &&
        !SDL_SetWindowResizable(window->native, (flags & TKUI_SDL_FRAME_RESIZABLE) != 0))
    {
        return TKUI_SDL_PLATFORM;
    }
    if (((previous ^ flags) & TKUI_SDL_FRAME_TOPMOST) &&
        !SDL_SetWindowAlwaysOnTop(window->native, (flags & TKUI_SDL_FRAME_TOPMOST) != 0))
    {
        status = TKUI_SDL_PLATFORM;
    }
#ifdef _WIN32
    /* SDL re-assigns buttons when changing resizable: explicit settings are applied last. */
    if (status == TKUI_SDL_OK && window->handle && !tkui_sdl_windows_frame(window, flags))
    {
        status = TKUI_SDL_PLATFORM;
    }
#endif
    if (status == TKUI_SDL_OK)
    {
        unsigned applied;
        /* Some SDL drivers accept TOPMOST without changing the flag; do not report false success. */
        status = tkui_sdl_window_get_frame(window, &applied);
        if (status == TKUI_SDL_OK && applied != flags)
        {
            status = TKUI_SDL_UNSUPPORTED;
        }
    }
    if (status != TKUI_SDL_OK)
    {
        (void)SDL_SetWindowAlwaysOnTop(window->native, (previous & TKUI_SDL_FRAME_TOPMOST) != 0);
        (void)SDL_SetWindowResizable(window->native, (previous & TKUI_SDL_FRAME_RESIZABLE) != 0);
#ifdef _WIN32
        if (window->handle)
        {
            (void)tkui_sdl_windows_frame(window, previous);
        }
#endif
    }
    return status;
}

/**
 * @brief Apply tested constraints in an order that allows for the replacement of non-intersecting boundaries.
 * @param native Borrowed live window of SDL UI thread; not NULL.
 * @param min_width A non-negative minimum of SDL width; 0 removes the boundary.
 * @param min_height Non-negative minimum height of SDL; 0 removes the boundary.
 * @param max_width Zero or maximum SDL width not less than min_width.
 * @param max_height Zero or maximum SDL height is not less than min_height.
 * @return true if all SDK requests are successful, otherwise false; the SDK may already have changed some of the boundaries.
 */
static bool tkui_sdl_apply_limits(
    SDL_Window *native, int min_width, int min_height, int max_width, int max_height)
{
    /* First remove the old maximum: the new minimum may be above it. */
    return SDL_SetWindowMaximumSize(native, 0, 0) &&
           SDL_SetWindowMinimumSize(native, min_width, min_height) &&
           SDL_SetWindowMaximumSize(native, max_width, max_height);
}

/**
 * @brief Changes SDK constraints with argument verification and recovery after partial failure.
 * @param window Borrowed live window of UI thread; not NULL.
 * @param min_width A non-negative minimum of SDL width; 0 removes the boundary.
 * @param min_height Non-negative minimum height of SDL; 0 removes the boundary.
 * @param max_width Zero or maximum SDL width not less than min_width.
 * @param max_height Zero or maximum SDL height is not less than min_height.
 * @return OK or ARGUMENT/THREAD/PLATFORM; equal boundaries do not send repeated SDK requests.
 */
tkui_sdl_status tkui_sdl_window_set_limits(
    tkui_sdl_window *window, int min_width, int min_height, int max_width, int max_height)
{
    int old_min_width, old_min_height, old_max_width, old_max_height;
    tkui_sdl_status status = tkui_sdl_check_window(window);
    if (status != TKUI_SDL_OK)
    {
        return status;
    }
    if (min_width < 0 || min_height < 0 || max_width < 0 || max_height < 0 ||
        (max_width && max_width < min_width) || (max_height && max_height < min_height))
    {
        return TKUI_SDL_ARGUMENT;
    }
    if (!SDL_GetWindowMinimumSize(window->native, &old_min_width, &old_min_height) ||
        !SDL_GetWindowMaximumSize(window->native, &old_max_width, &old_max_height))
    {
        return TKUI_SDL_PLATFORM;
    }
    if (old_min_width == min_width && old_min_height == min_height && old_max_width == max_width &&
        old_max_height == max_height)
    {
        return TKUI_SDL_OK;
    }
    if (!tkui_sdl_apply_limits(window->native, min_width, min_height, max_width, max_height))
    {
        /* The DIP state is published by the owner only after success; the next refresh will repeat it. */
        (void)tkui_sdl_apply_limits(
            window->native, old_min_width, old_min_height, old_max_width, old_max_height);
        return TKUI_SDL_PLATFORM;
    }
    return TKUI_SDL_OK;
}

/**
 * @brief Reads initial input flags without assuming that the created window is already displayed.
 * @param window Borrowed live window of service; not NULL.
 * @param visible Required output 0/1; different from focused.
 * @param focused Mandatory output 0/1; different from visible.
 * @return OK or argument/initialization/stream error without output change. Hidden and
 * collapsed windows are invisible; focus is checked on the current SDL owner.
 */
tkui_sdl_status tkui_sdl_window_input_state(tkui_sdl_window *window, int *visible, int *focused)
{
    SDL_WindowFlags flags;
    int current_visible, current_focused;
    tkui_sdl_status status = tkui_sdl_check_window(window);
    if (status != TKUI_SDL_OK)
    {
        return status;
    }
    if (!visible || !focused || visible == focused)
    {
        return TKUI_SDL_ARGUMENT;
    }
    flags = SDL_GetWindowFlags(window->native);
    current_visible = (flags & (SDL_WINDOW_HIDDEN | SDL_WINDOW_MINIMIZED)) == 0;
    current_focused = SDL_GetKeyboardFocus() == window->native;
    *visible = current_visible;
    *focused = current_focused;
    return TKUI_SDL_OK;
}

/**
 * @brief Requests a new frame by common queue events, combining window re-requests.
 * @param window A live borrowed UI thread window, not NULL; ownership does not change.
 * @return OK or SDL check/queue error; will be delivered EXPOSED without focus change.
 */
tkui_sdl_status tkui_sdl_window_request_redraw(tkui_sdl_window *window)
{
    tkui_sdl_status status = tkui_sdl_check_window(window);
    SDL_Event event = { 0 };
    if (status != TKUI_SDL_OK)
    {
        return status;
    }
    if (window->redraw_pending)
    {
        return TKUI_SDL_OK;
    }
    event.type = SDL_EVENT_WINDOW_EXPOSED;
    event.window.windowID = window->id;
    window->redraw_pending = 1;
    if (!SDL_PushEvent(&event))
    {
        window->redraw_pending = 0;
        return TKUI_SDL_PLATFORM;
    }
    return TKUI_SDL_OK;
}

/**
 * @brief Copy the modified opaque pixels to the actual SDL surface format.
 * @param window Borrowed active window; not NULL.
 * @param pixels Full borrowed buffer of numbers 0xFFRRGGBB from top to bottom; not NULL.
 * @param width The width of the entire buffer in physical pixels.
 * @param height The height of the entire buffer in physical pixels.
 * @param stride_bytes The full string step in bytes; the buffer contains the string height.
 * @param dirty A rectangle of pixels or NULL for full refresh.
 * @return OK, including empty clip; otherwise check or platform error code. Only the pixels of
 * the clip are copied, no padding and adjacent lines.
 */
tkui_sdl_status tkui_sdl_window_present(tkui_sdl_window *window,
                                        const uint32_t *pixels,
                                        int width,
                                        int height,
                                        size_t stride_bytes,
                                        const tkui_sdl_rect *dirty)
{
    tkui_sdl_status status = tkui_sdl_check_window(window);
    SDL_Surface *surface;
    SDL_Rect clip;
    int64_t right, bottom;
    int pixel_bytes;
    int converted;
    if (status != TKUI_SDL_OK)
    {
        return status;
    }
    if (!pixels || width <= 0 || height <= 0 || width > INT_MAX / 4 ||
        stride_bytes < (size_t)width * 4 || stride_bytes > INT_MAX ||
        (size_t)height > SIZE_MAX / stride_bytes ||
        (dirty && (dirty->width < 0 || dirty->height < 0)))
    {
        return TKUI_SDL_ARGUMENT;
    }
    surface = SDL_GetWindowSurface(window->native);
    if (!surface)
    {
        return TKUI_SDL_PLATFORM;
    }
    if (width != surface->w || height != surface->h)
    {
        return TKUI_SDL_ARGUMENT;
    }
    right = dirty ? (int64_t)dirty->x + dirty->width : width;
    bottom = dirty ? (int64_t)dirty->y + dirty->height : height;
    clip.x = dirty && dirty->x > 0 ? dirty->x : 0;
    clip.y = dirty && dirty->y > 0 ? dirty->y : 0;
    right = right < width ? right : width;
    bottom = bottom < height ? bottom : height;
    if (right <= clip.x || bottom <= clip.y)
    {
        return TKUI_SDL_OK;
    }
    clip.w = (int)(right - clip.x);
    clip.h = (int)(bottom - clip.y);
    pixel_bytes = SDL_BYTESPERPIXEL(surface->format);
    if (!pixel_bytes || !SDL_LockSurface(surface))
    {
        return TKUI_SDL_PLATFORM;
    }
    if (surface->format == SDL_PIXELFORMAT_ARGB8888)
    {
        int row;
        /* SDL 3.2.30 when format and pitch are equal copies height * pitch, ignoring width. For dirty
         * with non-zero x this captures adjacent pixels and goes out of buffer.
         */
        for (row = 0; row < clip.h; ++row)
        {
            size_t y = (size_t)clip.y + row;
            memcpy((unsigned char *)surface->pixels + y * surface->pitch + (size_t)clip.x * 4,
                   (const unsigned char *)pixels + y * stride_bytes + (size_t)clip.x * 4,
                   (size_t)clip.w * 4);
        }
        converted = 1;
    }
    else
    {
        /* The ARGB8888 format describes a numeric value, regardless of the CPU byte order. */
        converted = SDL_ConvertPixels(
            clip.w,
            clip.h,
            SDL_PIXELFORMAT_ARGB8888,
            (const unsigned char *)pixels + (size_t)clip.y * stride_bytes + (size_t)clip.x * 4,
            (int)stride_bytes,
            surface->format,
            (unsigned char *)surface->pixels + (size_t)clip.y * surface->pitch +
                (size_t)clip.x * pixel_bytes,
            surface->pitch);
    }
    SDL_UnlockSurface(surface);
    if (!converted || !SDL_UpdateWindowSurfaceRects(window->native, &clip, 1))
    {
        return TKUI_SDL_PLATFORM;
    }
    return TKUI_SDL_OK;
}

/**
 * @brief Releases the independent text and drops the event snapshot.
 * @param event Previously reset or filled snapshot or NULL.
 * @return Returns nothing; the window retains its owner.
 */
void tkui_sdl_event_clear(tkui_sdl_event *event)
{
    if (event)
    {
        free(event->text);
        memset(event, 0, sizeof(*event));
    }
}

/**
 * @brief Locates only the live window of the service by the system event ID.
 * @param id SDL identifier; 0 does not match any window.
 * @return Borrowed window or NULL, including late events of the destroyed window.
 */
static tkui_sdl_window *tkui_sdl_find_window(SDL_WindowID id)
{
    tkui_sdl_window *window;
    for (window = tkui_sdl_windows; window; window = window->next)
    {
        if (window->id == id)
        {
            return window;
        }
    }
    return NULL;
}

/**
 * @brief Converts the modifiers to an independent command mask.
 * @param modifiers SDL mask from keyboard snapshot.
 * @return The combination of TKUI_SDL_MOD_* without unknown bits.
 */
static unsigned tkui_sdl_modifiers(SDL_Keymod modifiers)
{
    unsigned result = 0;
    if (modifiers & SDL_KMOD_SHIFT)
    {
        result |= TKUI_SDL_MOD_SHIFT;
    }
    if (modifiers & SDL_KMOD_CTRL)
    {
        result |= TKUI_SDL_MOD_CONTROL;
    }
    if (modifiers & SDL_KMOD_ALT)
    {
        result |= TKUI_SDL_MOD_ALT;
    }
    if (modifiers & SDL_KMOD_GUI)
    {
        result |= TKUI_SDL_MOD_SUPER;
    }
    if (modifiers & SDL_KMOD_CAPS)
    {
        result |= TKUI_SDL_MOD_CAPS_LOCK;
    }
    if (modifiers & SDL_KMOD_NUM)
    {
        result |= TKUI_SDL_MOD_NUM_LOCK;
    }
    return result;
}

/**
 * @brief Translates the command key without generating text input.
 * @param key The logic key of the current SDL layout.
 * @return The code point, TKUI_SDL_KEY_* or UNKNOWN for an unknown command.
 */
static uint32_t tkui_sdl_key(SDL_Keycode key)
{
    switch (key)
    {
        case SDLK_RETURN:
        case SDLK_KP_ENTER:
            return TKUI_SDL_KEY_ENTER;
        case SDLK_ESCAPE:
            return TKUI_SDL_KEY_ESCAPE;
        case SDLK_TAB:
            return TKUI_SDL_KEY_TAB;
        case SDLK_BACKSPACE:
            return TKUI_SDL_KEY_BACKSPACE;
        case SDLK_DELETE:
            return TKUI_SDL_KEY_DELETE;
        case SDLK_INSERT:
            return TKUI_SDL_KEY_INSERT;
        case SDLK_LEFT:
            return TKUI_SDL_KEY_LEFT;
        case SDLK_RIGHT:
            return TKUI_SDL_KEY_RIGHT;
        case SDLK_UP:
            return TKUI_SDL_KEY_UP;
        case SDLK_DOWN:
            return TKUI_SDL_KEY_DOWN;
        case SDLK_HOME:
            return TKUI_SDL_KEY_HOME;
        case SDLK_END:
            return TKUI_SDL_KEY_END;
        case SDLK_PAGEUP:
            return TKUI_SDL_KEY_PAGE_UP;
        case SDLK_PAGEDOWN:
            return TKUI_SDL_KEY_PAGE_DOWN;
        case SDLK_APPLICATION:
            return TKUI_SDL_KEY_MENU;
        case SDLK_LALT:
        case SDLK_RALT:
            return TKUI_SDL_KEY_ALT;
        default:
            break;
    }
    if (key >= SDLK_F1 && key <= SDLK_F12)
    {
        return TKUI_SDL_KEY_F1 + (key - SDLK_F1);
    }
    return key >= 32 && key <= 0x10ffffu ? key : TKUI_SDL_KEY_UNKNOWN;
}

/**
 * @brief Converts the button number to an independent bit.
 * @param button The number of the SDL button.
 * @return The TKUI_SDL_BUTTON_* bit or 0 for an unsupported button.
 */
static unsigned tkui_sdl_button(unsigned button)
{
    switch (button)
    {
        case SDL_BUTTON_LEFT:
            return TKUI_SDL_BUTTON_LEFT;
        case SDL_BUTTON_MIDDLE:
            return TKUI_SDL_BUTTON_MIDDLE;
        case SDL_BUTTON_RIGHT:
            return TKUI_SDL_BUTTON_RIGHT;
        case SDL_BUTTON_X1:
            return TKUI_SDL_BUTTON_EXTRA1;
        case SDL_BUTTON_X2:
            return TKUI_SDL_BUTTON_EXTRA2;
        default:
            return 0;
    }
}

/**
 * @brief Copy a supported SDL event to an independent owner snapshot.
 * @param native Borrowed SDL event; not NULL, valid until the next queue read.
 * @param event Mandatory reset output; text memory is freed by event_clear.
 * @return OK for the translated event, TIMEOUT for the skip or MEMORY/PLATFORM.
 */
static tkui_sdl_status tkui_sdl_translate(const SDL_Event *native, tkui_sdl_event *event)
{
    SDL_Window *native_window;
    const char *text = NULL;
    unsigned index;
    event->timestamp_ns = native->common.timestamp;
    if (native->type == SDL_EVENT_QUIT)
    {
        event->type = TKUI_SDL_EVENT_QUIT;
        return TKUI_SDL_OK;
    }
    if (native->type == SDL_EVENT_SYSTEM_THEME_CHANGED
#ifdef _WIN32
        || (tkui_sdl_settings_event && native->type == tkui_sdl_settings_event)
#endif
    )
    {
        event->type = TKUI_SDL_EVENT_SETTINGS_CHANGED;
        return TKUI_SDL_OK;
    }
    native_window = SDL_GetWindowFromEvent(native);
    event->window = native_window ? tkui_sdl_find_window(SDL_GetWindowID(native_window)) : NULL;
    if (!event->window)
    {
        if (native->type == SDL_EVENT_MOUSE_MOTION || native->type == SDL_EVENT_WINDOW_MOUSE_ENTER)
        {
            /* The other SDL window should not inherit our form after the pointer moves. */
            tkui_sdl_cursor_release(NULL);
        }
        return TKUI_SDL_TIMEOUT;
    }
    event->modifiers = tkui_sdl_modifiers(SDL_GetModState());
    switch (native->type)
    {
        case SDL_EVENT_WINDOW_CLOSE_REQUESTED:
            event->type = TKUI_SDL_EVENT_CLOSE;
            break;
        case SDL_EVENT_WINDOW_EXPOSED:
            /* Any expose provides the scheduled frame and allows the next request. */
            event->window->redraw_pending = 0;
            event->type = TKUI_SDL_EVENT_EXPOSED;
            break;
        case SDL_EVENT_WINDOW_RESIZED:
        case SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED:
            event->type = TKUI_SDL_EVENT_RESIZED;
            break;
        case SDL_EVENT_WINDOW_DISPLAY_SCALE_CHANGED:
            event->type = TKUI_SDL_EVENT_SCALE_CHANGED;
            break;
        case SDL_EVENT_WINDOW_SHOWN:
        case SDL_EVENT_WINDOW_RESTORED:
            event->type = TKUI_SDL_EVENT_SHOWN;
            break;
        case SDL_EVENT_WINDOW_HIDDEN:
        case SDL_EVENT_WINDOW_MINIMIZED:
            event->type = TKUI_SDL_EVENT_HIDDEN;
            /* The hide may come without FOCUS_LOST; the previous gesture is no longer continued. */
            event->window->pointer_buttons = 0;
            break;
        case SDL_EVENT_WINDOW_FOCUS_GAINED:
            event->type = TKUI_SDL_EVENT_FOCUS_GAINED;
            break;
        case SDL_EVENT_WINDOW_FOCUS_LOST:
            event->type = TKUI_SDL_EVENT_FOCUS_LOST;
            event->window->pointer_buttons = 0;
            break;
        case SDL_EVENT_WINDOW_MOUSE_ENTER:
            event->type = TKUI_SDL_EVENT_POINTER_ENTER;
            break;
        case SDL_EVENT_WINDOW_MOUSE_LEAVE:
            event->type = TKUI_SDL_EVENT_POINTER_LEAVE;
            break;
        case SDL_EVENT_MOUSE_MOTION:
            event->type = TKUI_SDL_EVENT_POINTER_MOVE;
            event->x = native->motion.x;
            event->y = native->motion.y;
            event->delta_x = native->motion.xrel;
            event->delta_y = native->motion.yrel;
            for (index = 1; index <= 5; ++index)
            {
                if (native->motion.state & SDL_BUTTON_MASK(index))
                {
                    event->buttons |= tkui_sdl_button(index);
                }
            }
            event->window->pointer_buttons = event->buttons;
            break;
        case SDL_EVENT_MOUSE_BUTTON_DOWN:
        case SDL_EVENT_MOUSE_BUTTON_UP:
            event->type = native->type == SDL_EVENT_MOUSE_BUTTON_DOWN ? TKUI_SDL_EVENT_POINTER_DOWN
                                                                      : TKUI_SDL_EVENT_POINTER_UP;
            event->x = native->button.x;
            event->y = native->button.y;
            event->button = tkui_sdl_button(native->button.button);
            event->clicks = native->button.clicks;
            if (native->type == SDL_EVENT_MOUSE_BUTTON_DOWN)
            {
                event->window->pointer_buttons |= event->button;
            }
            else
            {
                event->window->pointer_buttons &= ~event->button;
            }
            event->buttons = event->window->pointer_buttons;
            break;
        case SDL_EVENT_MOUSE_WHEEL:
            event->type = TKUI_SDL_EVENT_WHEEL;
            event->x = native->wheel.mouse_x;
            event->y = native->wheel.mouse_y;
            event->delta_x = native->wheel.x;
            event->delta_y = native->wheel.y;
            if (native->wheel.direction == SDL_MOUSEWHEEL_FLIPPED)
            {
                event->delta_x = -event->delta_x;
                event->delta_y = -event->delta_y;
            }
            break;
        case SDL_EVENT_KEY_DOWN:
        case SDL_EVENT_KEY_UP:
            event->type = native->type == SDL_EVENT_KEY_DOWN ? TKUI_SDL_EVENT_KEY_DOWN
                                                             : TKUI_SDL_EVENT_KEY_UP;
            event->key = tkui_sdl_key(native->key.key);
            event->modifiers = tkui_sdl_modifiers(native->key.mod);
            event->repeat = native->key.repeat;
            break;
        case SDL_EVENT_TEXT_INPUT:
            event->type = TKUI_SDL_EVENT_TEXT;
            text = native->text.text;
            break;
        case SDL_EVENT_TEXT_EDITING:
            event->type = TKUI_SDL_EVENT_COMPOSITION;
            text = native->edit.text;
            event->text_start = native->edit.start;
            event->text_length = native->edit.length;
            break;
        default:
            return TKUI_SDL_TIMEOUT;
    }
    if (text)
    {
        if (!tkui_utf8_validate(text))
        {
            return TKUI_SDL_PLATFORM;
        }
        event->text = tkui_sdl_copy_text(text);
        if (!event->text)
        {
            return TKUI_SDL_MEMORY;
        }
    }
    else if (event->type == TKUI_SDL_EVENT_TEXT || event->type == TKUI_SDL_EVENT_COMPOSITION)
    {
        return TKUI_SDL_PLATFORM;
    }
    if (event->type == TKUI_SDL_EVENT_POINTER_ENTER || event->type == TKUI_SDL_EVENT_POINTER_MOVE ||
        event->type == TKUI_SDL_EVENT_POINTER_DOWN || event->type == TKUI_SDL_EVENT_POINTER_UP ||
        event->type == TKUI_SDL_EVENT_WHEEL)
    {
        tkui_sdl_cursor_owner = event->window;
        tkui_sdl_cursor_apply(event->window);
    }
    else if (event->type == TKUI_SDL_EVENT_HIDDEN)
    {
        tkui_sdl_cursor_release_tree(event->window);
    }
    else if (event->type == TKUI_SDL_EVENT_POINTER_LEAVE)
    {
        tkui_sdl_cursor_release(event->window);
    }
    return TKUI_SDL_OK;
}

/** @brief The only event to be retrieved; the strings are copied before being removed from the SDL queue. */
typedef struct tkui_sdl_modal_poll
{
    SDL_Window *owner;
    uint64_t started;
    SDL_Event native;
    char *text;
    int found, failed;
} tkui_sdl_modal_poll;

/**
 * @brief Selects the first new record outside the owner, keeping the old queue and QUIT.
 * @param context Borrowed tkui_sdl_modal_poll for FilterEvents; not NULL.
 * @param event Borrowed SDL queue record; not NULL, not changing.
 * @return false for the extracted record only; public code and rendering SDK are not called.
 */
static bool SDLCALL tkui_sdl_modal_take(void *context, SDL_Event *event)
{
    tkui_sdl_modal_poll *poll = (tkui_sdl_modal_poll *)context;
    const char *text = NULL;
    if (poll->found || event->common.timestamp < poll->started || event->type == SDL_EVENT_QUIT ||
        (poll->owner && SDL_GetWindowFromEvent(event) == poll->owner))
    {
        return true;
    }
    poll->found = 1;
    poll->native = *event;
    if (event->type == SDL_EVENT_TEXT_INPUT)
    {
        text = event->text.text;
    }
    else if (event->type == SDL_EVENT_TEXT_EDITING)
    {
        text = event->edit.text;
    }
    if (text)
    {
        /* Queue record pointers cannot be saved after a filter is returned. */
        poll->text = SDL_strdup(text);
        poll->failed = !poll->text;
        if (event->type == SDL_EVENT_TEXT_INPUT)
        {
            poll->native.text.text = poll->text;
        }
        else
        {
            poll->native.edit.text = poll->text;
        }
    }
    return false;
}

/**
 * @brief Reads the new part of another window queue for the nested waiting system dialog.
 * @param event Required null or filled owner snapshot; replaced.
 * @param owner The borrowed live window whose events are retained is either NULL.
 * @param started The lower limit of the SDL time in nanoseconds.
 * @return OK, TIMEOUT or error; old records, owner and QUIT keep order.
 */
tkui_sdl_status tkui_sdl_poll_after(tkui_sdl_event *event, tkui_sdl_window *owner, uint64_t started)
{
    tkui_sdl_modal_poll poll = { 0 };
    tkui_sdl_status status = tkui_sdl_check();
    if (!event)
    {
        return TKUI_SDL_ARGUMENT;
    }
    tkui_sdl_event_clear(event);
    if (status != TKUI_SDL_OK)
    {
        return status;
    }
    if (owner)
    {
        status = tkui_sdl_check_window(owner);
        if (status != TKUI_SDL_OK)
        {
            return status;
        }
        poll.owner = owner->native;
    }
    poll.started = started;
    for (;;)
    {
        poll.found = 0;
        SDL_FilterEvents(tkui_sdl_modal_take, &poll);
        if (!poll.found)
        {
            return TKUI_SDL_TIMEOUT;
        }
        status = poll.failed ? TKUI_SDL_MEMORY : tkui_sdl_translate(&poll.native, event);
        SDL_free(poll.text);
        poll.text = NULL;
        if (status == TKUI_SDL_OK)
        {
            return status;
        }
        tkui_sdl_event_clear(event);
        if (status != TKUI_SDL_TIMEOUT)
        {
            return status;
        }
    }
}

/**
 * @brief Waits for an event with a common deadline, without extending the deadline because of missing events.
 * @param event Required previously reset or filled snapshot; replaced.
 * @param timeout_ms Wait in milliseconds: -1 infinite, 0 no lock.
 * @return OK, TIMEOUT or error code; if error, the snapshot is empty.
 */
tkui_sdl_status tkui_sdl_wait(tkui_sdl_event *event, int timeout_ms)
{
    tkui_sdl_status status = tkui_sdl_check();
    Uint64 started;
    int remaining = timeout_ms;
    if (!event || timeout_ms < -1)
    {
        return TKUI_SDL_ARGUMENT;
    }
    tkui_sdl_event_clear(event);
    if (status != TKUI_SDL_OK)
    {
        return status;
    }
    started = SDL_GetTicks();
    for (;;)
    {
        SDL_Event native;
        SDL_ClearError();
        if (!(remaining == 0 ? SDL_PollEvent(&native) : SDL_WaitEventTimeout(&native, remaining)))
        {
            return *SDL_GetError() ? TKUI_SDL_PLATFORM : TKUI_SDL_TIMEOUT;
        }
        status = tkui_sdl_translate(&native, event);
        if (status == TKUI_SDL_OK)
        {
            return status;
        }
        tkui_sdl_event_clear(event);
        if (status != TKUI_SDL_TIMEOUT)
        {
            return status;
        }
        if (timeout_ms > 0)
        {
            Uint64 elapsed = SDL_GetTicks() - started;
            if (elapsed >= (Uint64)timeout_ms)
            {
                return TKUI_SDL_TIMEOUT;
            }
            remaining = timeout_ms - (int)elapsed;
        }
    }
}

/**
 * @brief Reads monotonous milliseconds without running background timers.
 * @return SDL time in milliseconds; 0 is acceptable.
 */
uint64_t tkui_sdl_ticks(void)
{
    return SDL_GetTicks();
}

/**
 * @brief Configures the IME area and enables or disables text input events.
 * @param window The current borrowed window; not NULL.
 * @param enabled A non-zero value enables input, zero disables.
 * @param area The editor area in the window coordinates or NULL to reset.
 * @param cursor_x Non-negative displacement of the cart from the left edge of the area.
 * @return OK or error code; the previous application text remains unchanged.
 */
tkui_sdl_status tkui_sdl_text_input(tkui_sdl_window *window,
                                    int enabled,
                                    const tkui_sdl_rect *area,
                                    int cursor_x)
{
    tkui_sdl_status status = tkui_sdl_check_window(window);
    SDL_Rect rect;
    if (status != TKUI_SDL_OK)
    {
        return status;
    }
    if (cursor_x < 0 || (area && (area->width < 0 || area->height < 0)))
    {
        return TKUI_SDL_ARGUMENT;
    }
    if (!enabled)
    {
        return SDL_StopTextInput(window->native) ? TKUI_SDL_OK : TKUI_SDL_PLATFORM;
    }
    if (area)
    {
        rect.x = area->x;
        rect.y = area->y;
        rect.w = area->width;
        rect.h = area->height;
    }
    if (!SDL_SetTextInputArea(window->native, area ? &rect : NULL, cursor_x) ||
        !SDL_StartTextInput(window->native))
    {
        return TKUI_SDL_PLATFORM;
    }
    return TKUI_SDL_OK;
}

/**
 * @brief Limits the physical coordinate to one framebuffer axis.
 * @param value Coordinate or sum of coordinate and size calculated without overflow.
 * @param limit The positive size of the framebuffer in pixels.
 * @return A value from zero to limit inclusive.
 */
static int64_t tkui_sdl_clip_pixel(int64_t value, int limit)
{
    return value < 0 ? 0 : (value > limit ? limit : value);
}

/**
 * @brief Converts the physical area to window coordinates and refreshes the IME without restarting.
 * @param window Borrowed active window; not NULL.
 * @param area Borrowed framebuffer area; not NULL, sizes are non-negative.
 * @param cursor_x The absolute physical coordinate of the cart relative to the window.
 * @return OK or error code before changing the range when incorrect input.
 */
tkui_sdl_status tkui_sdl_text_input_area_pixels(tkui_sdl_window *window,
                                                const tkui_sdl_rect *area,
                                                int cursor_x)
{
    tkui_sdl_size size;
    tkui_sdl_status status = tkui_sdl_check_window(window);
    SDL_Rect rect;
    int64_t left, top, right, bottom, cursor;
    if (status != TKUI_SDL_OK)
    {
        return status;
    }
    if (!area || area->width < 0 || area->height < 0)
    {
        return TKUI_SDL_ARGUMENT;
    }
    status = tkui_sdl_window_size(window, &size);
    if (status != TKUI_SDL_OK)
    {
        return status;
    }
    if (size.width <= 0 || size.height <= 0 || size.pixel_width <= 0 || size.pixel_height <= 0)
    {
        return TKUI_SDL_PLATFORM;
    }
    left = tkui_sdl_clip_pixel(area->x, size.pixel_width);
    top = tkui_sdl_clip_pixel(area->y, size.pixel_height);
    right = tkui_sdl_clip_pixel((int64_t)area->x + area->width, size.pixel_width);
    bottom = tkui_sdl_clip_pixel((int64_t)area->y + area->height, size.pixel_height);
    cursor = tkui_sdl_clip_pixel(cursor_x, size.pixel_width);
    cursor = cursor < left ? left : (cursor > right ? right : cursor);
    /* After the constraint, the product of two ints is placed in int64_t. */
    rect.x = (int)(left * size.width / size.pixel_width);
    rect.y = (int)(top * size.height / size.pixel_height);
    rect.w = (int)((right * size.width + size.pixel_width - 1) / size.pixel_width) - rect.x;
    rect.h = (int)((bottom * size.height + size.pixel_height - 1) / size.pixel_height) - rect.y;
    if (left == right)
    {
        rect.w = 0;
    }
    if (top == bottom)
    {
        rect.h = 0;
    }
    cursor = cursor * size.width / size.pixel_width - rect.x;
    return SDL_SetTextInputArea(window->native, &rect, (int)cursor) ? TKUI_SDL_OK
                                                                    : TKUI_SDL_PLATFORM;
}

/**
 * @brief Discards an unconfirmed system composition without changing the input activity.
 * @param window Borrowed active window; not NULL.
 * @return OK or window/stream/platform error.
 */
tkui_sdl_status tkui_sdl_text_input_clear(tkui_sdl_window *window)
{
    tkui_sdl_status status = tkui_sdl_check_window(window);
    if (status != TKUI_SDL_OK)
    {
        return status;
    }
    return SDL_ClearComposition(window->native) ? TKUI_SDL_OK : TKUI_SDL_PLATFORM;
}

/**
 * @brief Requests and confirms the physical capture of the specified window.
 * @param native Borrowed active window SDL or NULL for missing focus.
 * @return OK only if SDL_WINDOW_MOUSE_CAPTURE is set; otherwise PLATFORM. Failure before
 * request does not change the global capture; uncommitted custom request is cancelled.
 */
static tkui_sdl_status tkui_sdl_acquire_capture(SDL_Window *native)
{
    if (!native || SDL_GetKeyboardFocus() != native || SDL_GetMouseFocus() != native)
    {
        return TKUI_SDL_PLATFORM;
    }
    /* SDL 3.2 selects owner by mouse focus, and true can only mean capture_desired. Without the flag
     * confirmed, the router must keep a local fallback. */
    if (!SDL_CaptureMouse(true) || !(SDL_GetWindowFlags(native) & SDL_WINDOW_MOUSE_CAPTURE))
    {
        /* We do not leave a wish on the sideline that could take another window later. */
        (void)SDL_CaptureMouse(false);
        return TKUI_SDL_PLATFORM;
    }
    return TKUI_SDL_OK;
}

/**
 * @brief Asks for a confirmed capture of the active window or cancels an explicit request.
 * @param enabled A non-zero value enables capture, a zero one disables.
 * @return OK or a stream or platform error code; both types of focus are required to enable.
 * Auto-capture SDL when holding the button is not cancelled by disabling the explicit request.
 */
tkui_sdl_status tkui_sdl_capture_pointer(int enabled)
{
    tkui_sdl_status status = tkui_sdl_check();
    if (status != TKUI_SDL_OK)
    {
        return status;
    }
    if (enabled)
    {
        return tkui_sdl_acquire_capture(SDL_GetKeyboardFocus());
    }
    return SDL_CaptureMouse(false) ? TKUI_SDL_OK : TKUI_SDL_PLATFORM;
}

/**
 * @brief Reconciliates capture with the actual owner of the SDL, not with the outdated router flag.
 * @param window Borrowed live window of service; not NULL.
 * @param enabled A non-zero value takes the capture, a zero takes only its own.
 * @return OK if success/no own capture, PLATFORM if failure or other keyboard/mouse focus
 * during request; otherwise argument, initialization or stream error. Successful inclusion is
 * confirmed by the SDL flag, not only by the accepted capture_desired.
 */
tkui_sdl_status tkui_sdl_window_capture_pointer(tkui_sdl_window *window, int enabled)
{
    tkui_sdl_status status = tkui_sdl_check_window(window);
    if (status != TKUI_SDL_OK)
    {
        return status;
    }
    if (enabled)
    {
        return tkui_sdl_acquire_capture(window->native);
    }
    else if (!(SDL_GetWindowFlags(window->native) & SDL_WINDOW_MOUSE_CAPTURE))
    {
        /* Loss of focus could take off the capture earlier, and another window — already acquire a new one. */
        return TKUI_SDL_OK;
    }
    return SDL_CaptureMouse(false) ? TKUI_SDL_OK : TKUI_SDL_PLATFORM;
}

/**
 * @brief Resolves the local source point into the actual client window of the service.
 * @param source Borrowed live window of UI thread; not NULL.
 * @param x The final horizontal coordinate in the source window units.
 * @param y The vertical coordinate of the end in the source window units.
 * @param target Required exit of the borrowed window or NULL outside its client area.
 * @param target_x Required output of the receiver horizontal coordinate; zero without window.
 * @param target_y Required output of the receiver vertical coordinate; zero without window.
 * @return OK, UNSUPPORTED without adapter, PLATFORM on OS error or argument/stream error.
 *     Outputs are changed only on OK; capture, focus and cursor position are retained. TUI own
 *     memory is not allocated; XCB owns temporary server responses.
 */
tkui_sdl_status tkui_sdl_window_pointer_target(tkui_sdl_window *source,
                                               float x,
                                               float y,
                                               tkui_sdl_window **target,
                                               float *target_x,
                                               float *target_y)
{
    tkui_sdl_status status = tkui_sdl_check_window(source);
    if (!target || !target_x || !target_y || !isfinite(x) || !isfinite(y))
    {
        return TKUI_SDL_ARGUMENT;
    }
    if (status != TKUI_SDL_OK)
    {
        return status;
    }
#ifdef _WIN32
    {
        RECT bounds;
        POINT point;
        HWND hit;
        tkui_sdl_window *candidate;
        int width, height;
        double client_x, client_y;
        if (!source->handle)
        {
            return TKUI_SDL_UNSUPPORTED;
        }
        if (!GetClientRect(source->handle, &bounds) ||
            !SDL_GetWindowSize(source->native, &width, &height) || width <= 0 || height <= 0 ||
            bounds.right <= 0 || bounds.bottom <= 0)
        {
            return TKUI_SDL_PLATFORM;
        }
        /* SDL stores window units; HWND client area takes into account the actual DPI of the window.
         * floor preserves the excluded left/top edge for negative fractional points. */
        client_x = floor((double)x * bounds.right / width);
        client_y = floor((double)y * bounds.bottom / height);
        if (client_x < LONG_MIN || client_x > LONG_MAX || client_y < LONG_MIN ||
            client_y > LONG_MAX)
        {
            return TKUI_SDL_ARGUMENT;
        }
        point.x = (LONG)client_x;
        point.y = (LONG)client_y;
        /* Check the sum before ClientToScreen, so that the extreme event does not turn over LONG. */
        {
            POINT origin = { 0, 0 };
            if (!ClientToScreen(source->handle, &origin))
            {
                return TKUI_SDL_PLATFORM;
            }
            client_x += origin.x;
            client_y += origin.y;
            if (client_x < LONG_MIN || client_x > LONG_MAX || client_y < LONG_MIN ||
                client_y > LONG_MAX)
            {
                return TKUI_SDL_ARGUMENT;
            }
            point.x = (LONG)client_x;
            point.y = (LONG)client_y;
        }
        hit = WindowFromPoint(point);
        for (candidate = tkui_sdl_windows; candidate; candidate = candidate->next)
        {
            if (candidate->handle && candidate->handle == hit)
            {
                POINT local = point;
                if (!ScreenToClient(hit, &local) || !GetClientRect(hit, &bounds) ||
                    !SDL_GetWindowSize(candidate->native, &width, &height) || bounds.right <= 0 ||
                    bounds.bottom <= 0 || width <= 0 || height <= 0)
                {
                    return TKUI_SDL_PLATFORM;
                }
                if (PtInRect(&bounds, local))
                {
                    *target = candidate;
                    *target_x = (float)((double)local.x * width / bounds.right);
                    *target_y = (float)((double)local.y * height / bounds.bottom);
                    return TKUI_SDL_OK;
                }
                break;
            }
        }
        /* The header, the HWND and the desktop do not become a drop-surface under them. */
        *target = NULL;
        *target_x = 0;
        *target_y = 0;
        return TKUI_SDL_OK;
    }
#elif defined(TACTIK_SDL_X11_POINTER_TARGET)
    {
        SDL_PropertiesID properties = SDL_GetWindowProperties(source->native);
        Display *display = (Display *)SDL_GetPointerProperty(
            properties, SDL_PROP_WINDOW_X11_DISPLAY_POINTER, NULL);
        xcb_window_t source_id =
            (xcb_window_t)SDL_GetNumberProperty(properties, SDL_PROP_WINDOW_X11_WINDOW_NUMBER, 0);
        xcb_connection_t *connection;
        xcb_get_geometry_reply_t *geometry;
        xcb_generic_error_t *error = NULL;
        xcb_window_t current;
        double client_x, client_y;
        int width, height;
        unsigned depth;
        if (!display || !source_id || !tkui_sdl_xcb_connection)
        {
            return TKUI_SDL_UNSUPPORTED;
        }
        if (!SDL_GetWindowSize(source->native, &width, &height) || width <= 0 || height <= 0)
        {
            return TKUI_SDL_PLATFORM;
        }
        connection = tkui_sdl_xcb_connection(display);
        if (!connection || xcb_connection_has_error(connection))
        {
            return TKUI_SDL_PLATFORM;
        }
        /* We use the SDL connection, not a new connection with a modified DISPLAY. Checked replies do not
         * pass BadWindow to the global Xlib error handler. */
        geometry =
            xcb_get_geometry_reply(connection, xcb_get_geometry(connection, source_id), &error);
        if (!geometry || error)
        {
            free(geometry);
            free(error);
            return TKUI_SDL_PLATFORM;
        }
        client_x = floor((double)x * geometry->width / width);
        client_y = floor((double)y * geometry->height / height);
        current = geometry->root;
        free(geometry);
        /* TranslateCoordinates accepts INT16; narrowing of a wider point is not allowed. */
        if (client_x < INT16_MIN || client_x > INT16_MAX || client_y < INT16_MIN ||
            client_y > INT16_MAX)
        {
            return TKUI_SDL_ARGUMENT;
        }
        for (depth = 0; depth < 256; ++depth)
        {
            tkui_sdl_window *candidate;
            xcb_translate_coordinates_reply_t *translated = xcb_translate_coordinates_reply(
                connection,
                xcb_translate_coordinates(
                    connection, source_id, current, (int16_t)client_x, (int16_t)client_y),
                &error);
            int local_x, local_y;
            xcb_window_t child;
            if (!translated || error || !translated->same_screen)
            {
                free(translated);
                free(error);
                return TKUI_SDL_PLATFORM;
            }
            local_x = translated->dst_x;
            local_y = translated->dst_y;
            child = translated->child;
            free(translated);
            for (candidate = tkui_sdl_windows; candidate; candidate = candidate->next)
            {
                xcb_window_t id =
                    (xcb_window_t)SDL_GetNumberProperty(SDL_GetWindowProperties(candidate->native),
                                                        SDL_PROP_WINDOW_X11_WINDOW_NUMBER,
                                                        0);
                if (id && id == current)
                {
                    geometry = xcb_get_geometry_reply(
                        connection, xcb_get_geometry(connection, id), &error);
                    if (!geometry || error ||
                        !SDL_GetWindowSize(candidate->native, &width, &height) ||
                        !geometry->width || !geometry->height || width <= 0 || height <= 0)
                    {
                        free(geometry);
                        free(error);
                        return TKUI_SDL_PLATFORM;
                    }
                    if (local_x >= 0 && local_y >= 0 && local_x < geometry->width &&
                        local_y < geometry->height && !child)
                    {
                        *target = candidate;
                        *target_x = (float)((double)local_x * width / geometry->width);
                        *target_y = (float)((double)local_y * height / geometry->height);
                        free(geometry);
                        return TKUI_SDL_OK;
                    }
                    free(geometry);
                    break;
                }
            }
            if (!child)
            {
                *target = NULL;
                *target_x = 0;
                *target_y = 0;
                return TKUI_SDL_OK;
            }
            /* We only bypass the branch under the dot: the WM frame and the foreign overlay are not without. */
            current = child;
        }
        return TKUI_SDL_PLATFORM;
    }
#else
    return TKUI_SDL_UNSUPPORTED;
#endif
}

/**
 * @brief Copy the validated UTF-8 to the system clipboard.
 * @param text Borrowing string with zero; NULL and incorrect encoding are rejected.
 * @return OK or error code; input memory is not retained.
 */
tkui_sdl_status tkui_sdl_clipboard_set(const char *text)
{
    tkui_sdl_status status = tkui_sdl_check();
    if (status != TKUI_SDL_OK)
    {
        return status;
    }
    if (!tkui_utf8_validate(text))
    {
        return TKUI_SDL_ARGUMENT;
    }
    return SDL_SetClipboardText(text) ? TKUI_SDL_OK : TKUI_SDL_PLATFORM;
}

/**
 * @brief Gets the appropriate CRT snapshot of the clipboard.
 * @param text Required possessive output; NULL on error.
 * @return OK, including an empty string, or a memory, stream, or platform error code.
 */
tkui_sdl_status tkui_sdl_clipboard_get(char **text)
{
    tkui_sdl_status status = tkui_sdl_check();
    char *native;
    if (!text)
    {
        return TKUI_SDL_ARGUMENT;
    }
    *text = NULL;
    if (status != TKUI_SDL_OK)
    {
        return status;
    }
    native = SDL_GetClipboardText();
    if (!native)
    {
        return TKUI_SDL_PLATFORM;
    }
    if (!tkui_utf8_validate(native))
    {
        SDL_free(native);
        return TKUI_SDL_PLATFORM;
    }
    *text = tkui_sdl_copy_text(native);
    SDL_free(native);
    return *text ? TKUI_SDL_OK : TKUI_SDL_MEMORY;
}

/**
 * @brief Releases the owner string clipboard_get through the same CRT.
 * @param text The string to be passed is either NULL.
 * @return Returns nothing; the vacated address is no longer valid.
 */
void tkui_sdl_release_text(char *text)
{
    free(text);
}

/**
 * @brief Considers canvas reference in the UI thread.
 * @param window A live registered window, not NULL.
 * @param acquire One acquires a reference, zero releases the previously acquired one.
 * @return OK or MEMORY when overflow.
 */
tkui_sdl_status tkui_sdl_window_canvas_ref(tkui_sdl_window *window, int acquire)
{
    if (acquire)
    {
        if (window->canvas_count == UINT_MAX)
        {
            return TKUI_SDL_MEMORY;
        }
        ++window->canvas_count;
    }
    else
    {
        --window->canvas_count;
    }
    return TKUI_SDL_OK;
}
