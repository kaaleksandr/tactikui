/**
 * @file tkui_sdl.h
 * @brief Internal service of windows, pixels and semantic events without SDL types in the contract.
 * @note Initialization and window operations belong to the main application stream. The service
 * consumes a shared SDL queue; co-queue management requires coordination.
 */
#ifndef TACTIK_TKUI_SDL_H
#define TACTIK_TKUI_SDL_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C"
{
#endif

/** @brief An opaque window belonging to the service until it is explicitly destroyed. */
typedef struct tkui_sdl_window tkui_sdl_window;

/**
 * @brief Updates the layout of a single window within the Windows resize cycle.
 * @param window A live borrowed UI thread window with already updated SDL sizes, not NULL.
 * @return Returns nothing. The SDL queue continues to belong to the main loop.
 */
typedef void (*tkui_sdl_live_resize_fn)(tkui_sdl_window *window);

/**
 * @brief Enables application rendering while waiting for events in the UI thread.
 * @param resize New client size handler or NULL for disconnect.
 * @return The previous handler to recover after the nested wait.
 */
tkui_sdl_live_resize_fn tkui_sdl_set_live_resize(tkui_sdl_live_resize_fn resize);

/** @brief System pointer forms; SDL resources remain with the service, not with the components. */
typedef enum tkui_sdl_cursor_kind
{
    TKUI_SDL_CURSOR_DEFAULT,
    TKUI_SDL_CURSOR_POINTER,
    TKUI_SDL_CURSOR_TEXT,
    TKUI_SDL_CURSOR_RESIZE_HORIZONTAL, /**< Change the width of a column or other item. */
    TKUI_SDL_CURSOR_MOVE,              /**< Rearranging columns and other movement gestures. */
    TKUI_SDL_CURSOR_RESIZE_VERTICAL,   /**< Vertical resize of panels. */
    TKUI_SDL_CURSOR_CROSS,             /**< The permitted data reception by the current surface. */
    TKUI_SDL_CURSOR_NO /**< The current surface does not accept the transferred data. */
} tkui_sdl_cursor_kind;

/** @brief The result of the operation; TIMEOUT is not an error. */
typedef enum tkui_sdl_status
{
    TKUI_SDL_OK,
    TKUI_SDL_TIMEOUT,
    TKUI_SDL_ARGUMENT,
    TKUI_SDL_MEMORY,
    TKUI_SDL_PLATFORM,
    TKUI_SDL_THREAD,
    TKUI_SDL_NOT_INITIALIZED,
    TKUI_SDL_BUSY,
    TKUI_SDL_UNSUPPORTED /**< No optional native adapter; local input is available. */
} tkui_sdl_status;

/** @brief Independent flags of the parent window being created. */
enum
{
    TKUI_SDL_WINDOW_HIDDEN = 1u,
    TKUI_SDL_WINDOW_RESIZABLE = 2u,
    TKUI_SDL_WINDOW_TOOLTIP =
        4u /**< Only create_popup: the window does not receive input and focus. */
};

/** @brief Frame properties independent of window creation flags and SDL types. */
enum
{
    TKUI_SDL_FRAME_RESIZABLE = 1u,
    TKUI_SDL_FRAME_MINIMIZE = 2u,
    TKUI_SDL_FRAME_MAXIMIZE = 4u,
    TKUI_SDL_FRAME_TOPMOST = 8u
};

/**
 * @brief Reads the frame properties; outside of Windows the header buttons are controlled by the compositor.
 * @param window Borrowed live window of UI thread; not NULL.
 * @param flags Required output TKUI_SDL_FRAME_*; error retains the previous value.
 * @return OK or check failed; outside of Windows MINIMIZE/MAXIMIZE means system policy.
 */
tkui_sdl_status tkui_sdl_window_get_frame(tkui_sdl_window *window, unsigned *flags);

/**
 * @brief Reframes the normal window while maintaining client size and ownership of resources.
 * @param window Borrowed live window of UI thread; not NULL.
 * @param flags TKUI_SDL_FRAME_* combination; unknown bits are forbidden.
 * @return OK or ARGUMENT/THREAD/PLATFORM; UNSUPPORTED when changing buttons outside Windows.
 * @note Failure to validate precedes changes; partial failure of the SDK causes a rollback.
 */
tkui_sdl_status tkui_sdl_window_set_frame(tkui_sdl_window *window, unsigned flags);

/** @brief Rectangle: start and non-negative dimensions in units specified by the operation. */
typedef struct tkui_sdl_rect
{
    int x, y, width, height;
} tkui_sdl_rect;

/** @brief The window and framebuffer sizes vary on high-density screens. */
typedef struct tkui_sdl_size
{
    int width, height; /**< The coordinates of the window that match the input coordinates. */
    int pixel_width, pixel_height; /**< Physical pixels of the surface. */
    float display_scale;           /**< OS recommended interface scale; not size ratio. */
} tkui_sdl_size;

/** @brief Semantic events; text is separate from keys. */
typedef enum tkui_sdl_event_type
{
    TKUI_SDL_EVENT_NONE,
    TKUI_SDL_EVENT_QUIT,
    TKUI_SDL_EVENT_CLOSE,
    TKUI_SDL_EVENT_EXPOSED,
    TKUI_SDL_EVENT_RESIZED,
    TKUI_SDL_EVENT_SCALE_CHANGED,
    TKUI_SDL_EVENT_SHOWN,
    TKUI_SDL_EVENT_HIDDEN,
    TKUI_SDL_EVENT_FOCUS_GAINED,
    TKUI_SDL_EVENT_FOCUS_LOST,
    TKUI_SDL_EVENT_POINTER_ENTER,
    TKUI_SDL_EVENT_POINTER_LEAVE,
    TKUI_SDL_EVENT_POINTER_MOVE,
    TKUI_SDL_EVENT_POINTER_DOWN,
    TKUI_SDL_EVENT_POINTER_UP,
    TKUI_SDL_EVENT_WHEEL,
    TKUI_SDL_EVENT_KEY_DOWN,
    TKUI_SDL_EVENT_KEY_UP,
    TKUI_SDL_EVENT_TEXT,
    TKUI_SDL_EVENT_COMPOSITION,
    TKUI_SDL_EVENT_SETTINGS_CHANGED /**< SDL theme/custom HWND settings Windows; window == NULL. */
} tkui_sdl_event_type;

/** @brief Special keys outside the Unicode range; printed keys contain a code point. */
enum
{
    TKUI_SDL_KEY_UNKNOWN = 0,
    TKUI_SDL_KEY_ENTER = 0x110000,
    TKUI_SDL_KEY_ESCAPE,
    TKUI_SDL_KEY_TAB,
    TKUI_SDL_KEY_BACKSPACE,
    TKUI_SDL_KEY_DELETE,
    TKUI_SDL_KEY_INSERT,
    TKUI_SDL_KEY_LEFT,
    TKUI_SDL_KEY_RIGHT,
    TKUI_SDL_KEY_UP,
    TKUI_SDL_KEY_DOWN,
    TKUI_SDL_KEY_HOME,
    TKUI_SDL_KEY_END,
    TKUI_SDL_KEY_PAGE_UP,
    TKUI_SDL_KEY_PAGE_DOWN,
    TKUI_SDL_KEY_F1,
    TKUI_SDL_KEY_F2,
    TKUI_SDL_KEY_F3,
    TKUI_SDL_KEY_F4,
    TKUI_SDL_KEY_F5,
    TKUI_SDL_KEY_F6,
    TKUI_SDL_KEY_F7,
    TKUI_SDL_KEY_F8,
    TKUI_SDL_KEY_F9,
    TKUI_SDL_KEY_F10,
    TKUI_SDL_KEY_F11,
    TKUI_SDL_KEY_F12,
    TKUI_SDL_KEY_MENU,
    TKUI_SDL_KEY_ALT
};

/** @brief Command modifiers; left and right options are merged. */
enum
{
    TKUI_SDL_MOD_SHIFT = 1u,
    TKUI_SDL_MOD_CONTROL = 2u,
    TKUI_SDL_MOD_ALT = 4u,
    TKUI_SDL_MOD_SUPER = 8u,
    TKUI_SDL_MOD_CAPS_LOCK = 16u,
    TKUI_SDL_MOD_NUM_LOCK = 32u
};

/** @brief Pointer buttons: button — one bit, buttons — the mask of the buttons held. */
enum
{
    TKUI_SDL_BUTTON_LEFT = 1u,
    TKUI_SDL_BUTTON_MIDDLE = 2u,
    TKUI_SDL_BUTTON_RIGHT = 4u,
    TKUI_SDL_BUTTON_EXTRA1 = 8u,
    TKUI_SDL_BUTTON_EXTRA2 = 16u
};

/**
 * @brief A snapshot of the event; reset before first use, then clear event_clear.
 * @note window is borrowed and should not be used after the window is destroyed.
 */
typedef struct tkui_sdl_event
{
    tkui_sdl_event_type type;
    tkui_sdl_window *window;
    uint64_t timestamp_ns;
    float x, y;             /**< The pointer's coordinates relative to the window. */
    float delta_x, delta_y; /**< Move the pointer or wheel steps to the right and up. */
    unsigned button, buttons;
    unsigned clicks, modifiers;
    uint32_t key; /**< Command key; not the source of the input. */
    int repeat;
    char *text;                  /**< A UTF-8 snapshot; NULL for non-text events. */
    int text_start, text_length; /**< The range of composition in code points; -1 means no. */
} tkui_sdl_event;

/**
 * @brief Acquire a reference to the SDL video service.
 * @note Use SDL_main or call SDL_SetMainReady before the first initialization. On X11,
 * Tactik UI selects the native CPU framebuffer unless the host sets SDL_FRAMEBUFFER_ACCELERATION.
 * @return OK on success, or THREAD, PLATFORM or MEMORY on failure.
 */
tkui_sdl_status tkui_sdl_initialize(void);

/**
 * @brief Checks service initialization and membership to the current UI thread without changing the queue.
 * @return OK or THREAD/NOT_INITIALIZED; windows, events, and link counters remain unchanged.
 */
tkui_sdl_status tkui_sdl_check_thread(void);

/**
 * @brief Releases the reference; the last reference is retained as long as the windows exist.
 * @return OK; BUSY for live windows; NOT_INITIALIZED or THREAD for order violations.
 */
tkui_sdl_status tkui_sdl_shutdown(void);

/**
 * @brief Creates a window with high screen density support.
 * @param title The copyable header is UTF-8 with zero; NULL is not allowed.
 * @param width Positive width in the window coordinates.
 * @param height Positive height in the window coordinates.
 * @param flags TKUI_SDL_WINDOW_* combination; unknown bits are rejected.
 * @param result Required exit; takes ownership of the window on success, NULL on failure.
 * @return OK or argument, thread, memory, or platform error code.
 */
tkui_sdl_status tkui_sdl_window_create(
    const char *title, int width, int height, unsigned flags, tkui_sdl_window **result);

/**
 * @brief Creates a child SDL popup menu window with high screen density.
 * @param parent Live registered UI thread window; not NULL, may be popup.
 * @param x Horizontal shift from the parent in the window coordinates; can be negative.
 * @param y Vertical shift from the parent in the window coordinates; can be negative.
 * @param width Positive width requested in window coordinates, WM is allowed to change it.
 * @param height Positive height requested in window coordinates, WM is allowed to change it.
 * @param flags HIDDEN and/or TOOLTIP or 0; TOOLTIP selects a window without input instead of a menu.
 * @param result Requires a self-exit; NULL on failure.
 * @return OK or check/memory/platform error; driver without popup gives PLATFORM.
 * @note Child popups must be destroyed before parent; parent destroy returns BUSY before that.
 */
tkui_sdl_status tkui_sdl_window_create_popup(tkui_sdl_window *parent,
                                             int x,
                                             int y,
                                             int width,
                                             int height,
                                             unsigned flags,
                                             tkui_sdl_window **result);

/**
 * @brief Destroys the service-owned window; late window events are skipped.
 * @param window A window to be passed; NULL means no work.
 * @return OK or THREAD/NOT_INITIALIZED/ARGUMENT/BUSY; live popup child returns BUSY. Error
 * retains ownership and registration of the window.
 */
tkui_sdl_status tkui_sdl_window_destroy(tkui_sdl_window *window);

/**
 * @brief Saves the shape of the window pointer and applies it only to the current pointer events recipient.
 * @param window Borrowed registered UI thread window; not NULL.
 * @param kind DEFAULT, POINTER, TEXT, RESIZE_HORIZONTAL, MOVE, RESIZE_VERTICAL, CROSS or NO.
 * @return OK or ARGUMENT/THREAD/NOT_INITIALIZED; lack of system cursor gives default.
 * @note Resources are created lazily, common to all windows; the driver without cursors remains working.
 */
tkui_sdl_status tkui_sdl_window_set_cursor(tkui_sdl_window *window, tkui_sdl_cursor_kind kind);

/**
 * @brief Reads the requested form regardless of the support of system cursors by the video driver.
 * @param window Borrowed registered UI thread window; not NULL.
 * @param kind Mandatory output; not changed on error.
 * @return OK or ARGUMENT/THREAD/NOT_INITIALIZED; no memory or system resources are allocated.
 */
tkui_sdl_status tkui_sdl_window_get_cursor(tkui_sdl_window *window, tkui_sdl_cursor_kind *kind);

/**
 * @brief Borrows an SDK window object without transferring ownership and creating system resources.
 * @param window Live UI thread window, not NULL.
 * @param handle Mandatory SDL_Window* output represented by void*; saved on error.
 * @return OK or check error; the output lives until the window is destroyed, it cannot be released.
 */
tkui_sdl_status tkui_sdl_window_native_handle(tkui_sdl_window *window, void **handle);

/**
 * @brief Considers canvas reference in the UI thread.
 * @param window A live registered window, not NULL.
 * @param acquire One acquires a reference, zero releases the previously acquired one.
 * @return OK or MEMORY when overflow.
 */
tkui_sdl_status tkui_sdl_window_canvas_ref(tkui_sdl_window *window, int acquire);

/**
 * @brief Shows or hides a window through the window system.
 * @param window The current borrowed window; not NULL.
 * @param visible A non-zero value shows the window, a zero value hides it.
 * @return OK or error code; change of visibility is confirmed by an event.
 */
tkui_sdl_status tkui_sdl_window_show(tkui_sdl_window *window, int visible);

/**
 * @brief Confirms the window geometry changes delayed by the window system.
 * @param window Borrowed live window UI thread; not NULL, SDL callbacks possible.
 * @return OK or check/platform error; TUI event queue not processed.
 */
tkui_sdl_status tkui_sdl_window_sync(tkui_sdl_window *window);

/**
 * @brief Copy the new UTF-8 header to the active OS window.
 * @param window Borrowed UI thread window; not NULL.
 * @param title A valid UTF-8 string with a zero; not NULL, copied from SDL.
 * @return OK or thread, argument, or platform error.
 */
tkui_sdl_status tkui_sdl_window_set_title(tkui_sdl_window *window, const char *title);

/**
 * @brief Reads the current size and zoom of a given window.
 * @param window The current borrowed window; not NULL.
 * @param size Mandatory output; not changed on error.
 * @return OK or a thread, argument, or platform error code.
 */
tkui_sdl_status tkui_sdl_window_size(tkui_sdl_window *window, tkui_sdl_size *size);
/**
 * @brief Reads whether a window is in its normal state regardless of hidden/visible.
 * @param window Borrowed live window of UI thread; not NULL.
 * @param normal Required output 0 for minimized/maximized, otherwise 1; error saves output.
 * @return OK or thread/argument/initialization check failed.
 */
tkui_sdl_status tkui_sdl_window_normal(tkui_sdl_window *window, int *normal);
/**
 * @brief Requests a new size of the normal window without revealing the SDL_Window to the backend.
 * @param window Borrowed active window; not NULL.
 * @param width Positive width in SDL window coordinates, not DIP/physical pixels.
 * @param height Positive height in the same units.
 * @return OK or ARGUMENT/THREAD/PLATFORM; false argument and minimized/maximized do not change size.
 * @note The request is asynchronous: the window system can change the size, the actual size is
 * read through window_size after the RESIZED/SCALE_CHANGED events. Canvas is updated by the
 * owner.
 */
tkui_sdl_status tkui_sdl_window_resize(tkui_sdl_window *window, int width, int height);

/**
 * @brief Enforces client size limits in SDL units without revealing the native handle.
 * @param window Borrowed live window of UI thread; not NULL.
 * @param min_width Non-negative minimum SDL width; 0 removes the boundary.
 * @param min_height Non-negative minimum SDL height; 0 removes the boundary.
 * @param max_width The maximum width of the SDL; 0 or not less than min_width.
 * @param max_height The maximum height of the SDL; 0 or not less than min_height.
 * @return OK or validation/SDK error; if the SDK fails, it tries to restore the previous
 * boundaries. Same constraints do not cause resize; the resize is confirmed asynchronously.
 */
tkui_sdl_status tkui_sdl_window_set_limits(
    tkui_sdl_window *window, int min_width, int min_height, int max_width, int max_height);

/**
 * @brief Reads the actual visibility and keyboard focus of the window for the initial input state.
 * @param window Borrowed active window; not NULL.
 * @param visible Required output 0/1; different from focused. A hidden or collapsed window returns 0.
 * @param focused Required output 0/1; different from visible. The unit indicates the SDL focus.
 * @return OK on success or argument, initialization, or thread failure; both outputs are saved
 * on failure. The function does not change focus or pull events from the queue.
 */
tkui_sdl_status tkui_sdl_window_input_state(tkui_sdl_window *window, int *visible, int *focused);

/**
 * @brief Requests a new frame by common queue events, combining window re-requests.
 * @param window A live borrowed UI thread window, not NULL; ownership does not change.
 * @return OK or SDL check/queue error; will be delivered EXPOSED without focus change.
 */
tkui_sdl_status tkui_sdl_window_request_redraw(tkui_sdl_window *window);

/**
 * @brief Shows part of the opaque CPU framebuffer without assuming the OS surface format.
 * @param window The current borrowed window; not NULL.
 * @param pixels Borrowing numbers uint32_t 0xFFRRGGBB from top to bottom; not NULL.
 * @param width The full width of the framebuffer in physical pixels; must match the window.
 * @param height The full height of the framebuffer in physical pixels; must match the window.
 * @param stride_bytes Row pitch, not less than width*4; buffer contains minimum height of rows.
 * @param dirty Modified rectangle in pixels or NULL for the entire window; is cropped around the window.
 * @return OK for shown or empty area; ARGUMENT, PLATFORM or stream error.
 */
tkui_sdl_status tkui_sdl_window_present(tkui_sdl_window *window,
                                        const uint32_t *pixels,
                                        int width,
                                        int height,
                                        size_t stride_bytes,
                                        const tkui_sdl_rect *dirty);

/**
 * @brief Releases the event text snapshot and reset all its fields.
 * @param event A previously reset or filled wait event; NULL is allowed.
 * @return Returns nothing; the borrowed window is not destroyed.
 */
void tkui_sdl_event_clear(tkui_sdl_event *event);

/**
 * @brief Waits for a single semantic event, skipping unsupported and foreign windows.
 * @param event Requires a previously reset snapshot; previous content is released.
 * @param timeout_ms Milliseconds of waiting; 0 queries the queue, -1 waits without limit.
 * @return OK for event; TIMEOUT when timeout; otherwise error code.
 */
tkui_sdl_status tkui_sdl_wait(tkui_sdl_event *event, int timeout_ms);

/**
 * @brief Retrieves the new event of another window without reading the old queue and QUIT.
 * @param event Required null or complete snapshot; replaced.
 * @param owner The borrowed live window whose events are deferred is NULL.
 * @param started The lower limit of the SDL time in nanoseconds.
 * @return OK, TIMEOUT or error; if error, the snapshot is empty, saved events are not reset.
 * @note Does not call event pump and does not change the global event filter; SDK guard sets the calling one.
 */
tkui_sdl_status tkui_sdl_poll_after(tkui_sdl_event *event,
                                    tkui_sdl_window *owner,
                                    uint64_t started);

/**
 * @brief Reads monotonous time for the general scheduler UI.
 * @return Milliseconds since SDL starts; 0 is acceptable at start.
 */
uint64_t tkui_sdl_ticks(void);

/**
 * @brief Enables or disables text input and the system IME for the window.
 * @param window The current borrowed window; not NULL.
 * @param enabled A non-zero value starts, zero ends the text input.
 * @param area The editor area in the window coordinates; NULL clears the area.
 * @param cursor_x Non-negative shift of the cart from area.x in the window coordinates.
 * @return OK or error code; text and composition events come through wait.
 */
tkui_sdl_status tkui_sdl_text_input(tkui_sdl_window *window,
                                    int enabled,
                                    const tkui_sdl_rect *area,
                                    int cursor_x);

/**
 * @brief Updates the candidate area from physical pixels without restarting the input.
 * @param window Borrowed active UI thread window; not NULL.
 * @param area Borrowing editor area in framebuffer pixels; not NULL, width/height are
 * non-negative. Area is limited to the current framebuffer window.
 * @param cursor_x The absolute coordinate of the cart in physical pixels relative to the window.
 * @return OK or error; if the argument is incorrect, the SDL range is saved.
 * @note Borders are rounded out, the cart is limited to the area; display_scale is not used
 * instead of the actual ratio. Input is run separately.
 */
tkui_sdl_status tkui_sdl_text_input_area_pixels(tkui_sdl_window *window,
                                                const tkui_sdl_rect *area,
                                                int cursor_x);

/**
 * @brief Cancels the system composition without stopping the text input.
 * @param window Borrowed active UI thread window; not NULL.
 * @return OK or platform/window/stream error; the confirmed text is not changed.
 * @note The owner also clears the local preedit projection; SDL does not promise an undo event.
 */
tkui_sdl_status tkui_sdl_text_input_clear(tkui_sdl_window *window);

/**
 * @brief Requests a confirmed capture of the active window or cancels a global explicit request.
 * @param enabled A non-zero value requests capture, a zero releases.
 * @return OK or PLATFORM when there is no common keyboard/mouse focus or platform failure. When
 * OK is enabled, it confirms SDL_WINDOW_MOUSE_CAPTURE. Automatic SDL capture when holding the
 * button can be retained after the explicit request is disabled.
 */
tkui_sdl_status tkui_sdl_capture_pointer(int enabled);

/**
 * @brief Requests a capture of a specific window or uncaptures only the capture of the window.
 * @param window Borrowed active window; not NULL.
 * @param enabled A non-zero value requests capture, a zero releases its own.
 * @return OK if successful or no capture on release; PLATFORM if the window does not have both
 * keyboard and mouse focus, OS refuses or SDL does not confirm capture with its flag; otherwise
 * argument/stream error.
 * @note SDL automatically uncaptures when focus is lost. Delayed release of the previous window
 * does not uncapture the new owner; the active window is not forced to change. An unconfirmed
 * request is not saved for the future. Automatic SDL capture when holding a button can continue
 * after the explicit request is removed before releasing the button.
 */
tkui_sdl_status tkui_sdl_window_capture_pointer(tkui_sdl_window *window, int enabled);

/**
 * @brief Finds the actual window under the captured source event point without a cursor query.
 * @param source Borrowed live window of UI thread; not NULL.
 * @param x Horizontal coordinate of the event in source window units; finite number. Native
 *     pixels should be placed in LONG on Windows and INT16 for X11 TranslateCoordinates.
 * @param y The vertical coordinate of the event; same units and constraints as x.
 * @param target Required exit of borrowed window; NULL outside client areas of service.
 * @param target_x Required output of horizontal coordinate in target window units.
 * @param target_y Required output of vertical coordinate in target window units.
 * @return OK for checked point, including no recipient; UNSUPPORTED without adapter, PLATFORM
 *     for OS error, ARGUMENT/THREAD for incorrect call. Error saves all output. If target ==
 *     NULL coordinates are zero. TUI memory is not allocated, capture is not changed; XCB uses
 *     temporary server responses. Without X11/XCB or libX11-xcb.so.1 the X11 path is not
 *     available.
 */
tkui_sdl_status tkui_sdl_window_pointer_target(tkui_sdl_window *source,
                                               float x,
                                               float y,
                                               tkui_sdl_window **target,
                                               float *target_x,
                                               float *target_y);

/**
 * @brief Copy a UTF-8 string to the system clipboard.
 * @param text Borrowing string with zero; NULL or invalid UTF-8 is rejected.
 * @return OK or error code; source string is not retained.
 */
tkui_sdl_status tkui_sdl_clipboard_set(const char *text);

/**
 * @brief Gets an independent snapshot of the system UTF-8 text.
 * @param text Required exit; release_text is released on success, NULL on failure.
 * @return OK, including empty buffer, or memory, stream, or platform error code.
 */
tkui_sdl_status tkui_sdl_clipboard_get(char **text);

/**
 * @brief Releases the string obtained by clipboard_get.
 * @param text The string to be passed is either NULL; other pointers are not allowed.
 * @return Returns nothing; the memory no longer belongs to the caller.
 */
void tkui_sdl_release_text(char *text);

#ifdef __cplusplus
}
#endif
#endif
