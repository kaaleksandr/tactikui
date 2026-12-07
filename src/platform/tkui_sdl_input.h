/**
 * @file tkui_sdl_input.h
 * @brief Routing SDL events to the general state of logical components.
 * @note The experimental bridge does not create components and does not replace the full GUI
 * backend. All operations are performed in the SDL thread. The owner preserves the router,
 * root, context and dispatch_depth counter until returned from nested calls; removal of nodes
 * is postponed by the common lifetime compiler.
 */
#ifndef TACTIK_SDL_INPUT_H
#define TACTIK_SDL_INPUT_H

#include "tkui_sdl.h"
#include "../core/tkui_focus.h"
#include "../core/tkui_hit.h"
#include "../core/tkui_press.h"

#ifdef __cplusplus
extern "C"
{
#endif

/** @brief A snapshot of actual geometry, focus properties and supported basic click. */
typedef struct tkui_sdl_input_target
{
    tkui_widget_state *state;
    tkui_core_hit_state hit;
    tkui_core_focus_state focus;
    int pressable;
    int custom_capture; /**< Saves your own capture without the basic button activation. */
    /* The button changes pressed when exiting capture bounds; editor/selection keeps drag. */
    int track_press_inside;
    /* Zero initialization preserves the base action when released. HOVER is only MOVE. */
    tkui_click_mode click_mode;
    unsigned keys_down, keys_up;
} tkui_sdl_input_target;

/** @brief Backend; EVENT notifications can be absorbed by a non-zero result callback. */
typedef enum tkui_sdl_input_notice
{
    TKUI_SDL_INPUT_EVENT,
    TKUI_SDL_INPUT_REDRAW,
    TKUI_SDL_INPUT_FOCUS_GAINED,
    TKUI_SDL_INPUT_FOCUS_LOST,
    TKUI_SDL_INPUT_ACTIVATE
} tkui_sdl_input_notice;

/**
 * @brief Reads the actual state of the node without callback and tree change.
 * @param node Borrowed tree node; not NULL.
 * @param target Required full output; state indicates the embedded state of the node. hit
 * contains the physical geometry of the window and the effective clip; flags account for the
 * backend. focus accounts for parents and representatives of groups. keys_* uses
 * TKUI_PRESS_KEY_*.
 * @param context Borrowing backend data; NULL allowed by its contract.
 * @return Returns nothing; state with a non-zero persistent ID is retained until the end of dispatch.
 */
typedef void (*tkui_sdl_input_read_fn)(void *node, tkui_sdl_input_target *target, void *context);

/**
 * @brief Passes an event or effect backend under the protection of dispatch_depth.
 * @param node Borrowed node with a permanent ID; not NULL, can be removed from callback.
 * @param notice The effect type; ACTIVATE means the request for the component action, not the ready TKUI_CLICK.
 * @param event Borrowed SDL event or NULL when program-focus/coordinate. UTF-8 text only works
 * until return; callback does not clear the event and does not call wait with it.
 * @param context Borrowing backend data; NULL allowed by its contract.
 * @return A non-zero value absorbs the EVENT; for other notifications the result is ignored.
 * @note The backend performs action/drawing and can call tkui_events_dispatch. After changing
 * the tree, refresh is needed; before releasing the window, detach. You cannot release the
 * router/root/context or the counter during the current dispatch.
 */
typedef int (*tkui_sdl_input_notify_fn)(void *node,
                                        tkui_sdl_input_notice notice,
                                        const tkui_sdl_event *event,
                                        void *context);

/** @brief Only logical focus and capture of a single window; recipient pointers are not stored. */
typedef struct tkui_sdl_input
{
    tkui_sdl_window *window;
    void *root;
    tkui_core_tree tree;
    tkui_sdl_input_read_fn read;
    tkui_sdl_input_notify_fn notify;
    void *context;
    int *dispatch_depth;
    tkui_widget_id focused, hovered, captured, key_owner;
    unsigned held_key;
    uint64_t revision;
    int native_capture, visible, keyboard_active, pointer_valid;
    float pointer_x, pointer_y;
} tkui_sdl_input;

/**
 * @brief Attaches a new logical tree to an existing SDL window without allocations.
 * @param input An uninitialized or disconnected router with no active calls; not NULL.
 * @param window Borrowed SDL live window; not NULL.
 * @param root Borrowed live tree root; not NULL, retained until detach and end of dispatch.
 * @param tree Borrowed read-invariant adapter; not NULL, copied.
 * @param read A required adapter of general state and actual geometry.
 * @param notify Optional callback effects; NULL disables delivery of notifications.
 * @param context Borrowing data read/notify; NULL validity is set by the backend.
 * @param dispatch_depth The application's non-negative total counter; not NULL, retained until detach.
 * @return OK or argument/stream/window error; if error, input is not changed.
 */
tkui_sdl_status tkui_sdl_input_initialize(tkui_sdl_input *input,
                                          tkui_sdl_window *window,
                                          void *root,
                                          const tkui_core_tree *tree,
                                          tkui_sdl_input_read_fn read,
                                          tkui_sdl_input_notify_fn notify,
                                          void *context,
                                          int *dispatch_depth);

/**
 * @brief Deliver one event to the tree, allowing recipients to recall after a callback.
 * @param input Connected router; not NULL, storage is kept until the end of the nested calls.
 * @param event Borrowed active snapshot; not NULL, text and window are not passed to ownership.
 * @return OK, including foreign/unsupported event; ARGUMENT for incorrect coordinates, BUSY for
 * dispatch_depth limit, or SDL error. Garbage collection is performed by the caller after
 * return.
 * @note Physical capture is requested when possible; if SDL fails, the logical capture is
 * within the window and is cancelled by LEAVE. KEY is not converted to text; TEXT/COMPOSITION
 * is passed only to the current focus via EVENT. ENTER does not contain coordinates and does
 * not perform a hit test.
 */
tkui_sdl_status tkui_sdl_input_handle(tkui_sdl_input *input, const tkui_sdl_event *event);

/**
 * @brief Sets the logical focus programmatically, maintaining permission with the NONE policy.
 * @param input Connected router; not NULL.
 * @param id A persistent ID of the available interactive host; zero defocuses.
 * @return OK or ARGUMENT/SDL/BUSY error; does not activate the window.
 */
tkui_sdl_status tkui_sdl_input_focus(tkui_sdl_input *input, tkui_widget_id id);

/**
 * @brief Conciliates focus, hover and capture after changing geometry, visibility or tree.
 * @param input Connected router; not NULL.
 * @return OK or SDL/BUSY error; unavailable recipients are cancelled without activation.
 * @note Called immediately after model change, before releasing the remote nodes.
 */
tkui_sdl_status tkui_sdl_input_refresh(tkui_sdl_input *input);

/**
 * @brief Cancels only the incomplete click on the node, preserving its hover and logical focus.
 * @param input The connected router of the current thread; not NULL.
 * @param id The permanent ID of the live host; zero and missing IDs give ARGUMENT.
 * @return OK or ARGUMENT/BUSY/SDL error; capture/key owner are removed before REDRAW callback.
 */
tkui_sdl_status tkui_sdl_input_cancel_press(tkui_sdl_input *input, tkui_widget_id id);

/**
 * @brief Simultaneously cancels the keyboard press and pointer gesture, while retaining focus and hover.
 * @param input Connected router UI thread; not NULL, held until callbacks return.
 * @return OK or ARGUMENT/BUSY/SDL error; does not activate components or allocate memory.
 * @note Owners and pressed are cleaned up to SDK/REDRAW; the embedded route breaks old notifications.
 */
tkui_sdl_status tkui_sdl_input_cancel_gestures(tkui_sdl_input *input);

/**
 * @brief Disables the bridge before the window is destroyed and cancels pending actions without a callback.
 * @param input Initialized router or NULL; repeated detach is allowed.
 * @return Returns nothing; interrupts old nested routes and takes its capture. The
 * input/root/context memory remains with the owner until the current dispatch is exited.
 */
void tkui_sdl_input_detach(tkui_sdl_input *input);

#ifdef __cplusplus
}
#endif
#endif
