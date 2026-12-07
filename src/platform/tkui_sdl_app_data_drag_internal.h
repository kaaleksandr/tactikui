/** @file tkui_sdl_app_data_drag_internal.h @brief Session migration and local SDL window events. */
#ifndef TACTIK_SDL_APP_DATA_DRAG_INTERNAL_H
#define TACTIK_SDL_APP_DATA_DRAG_INTERNAL_H
#include "tkui_sdl_app_internal.h"
#include <tactik/core/tkui_data_drag.h>

/**
 * @brief Prepares an immutable snapshot of the string/selection before ordinary focus/selection callbacks.
 * @param node Borrowed ListBox/ListView/TreeView under external lifetime/SDK guard, not NULL.
 * @param event Borrowing LEFT POINTER_DOWN snapshot in owner units; not NULL.
 * @param window A live top-level owner router, not NULL.
 * @return It returns nothing; OOM cancels only pending preparation and saves the normal click.
 *     A minimal backend without text does not start the transfer. Public events are not
 *     delivered here.
 */
void tkui_sdl_app_data_drag_down(tkui_widget *node,
                                 const tkui_sdl_event *event,
                                 tkui_window *window);

/**
 * @brief Intercepts active forward, Escape and undo to the normal SDL router.
 * @param app Live application UI thread, not NULL; self-held until returned.
 * @param event Borrowed SDL snapshot, not NULL; callbacks may close the window/component.
 * @param handled Required absorption output, not NULL; reset before processing.
 * @return OK or coordinate/SDK error; transitions and delivery of the finished payload do not
 *     allocate memory. Active transfer accepts local MOVE/UP of another live window of the same
 *     application; capture remains at the source, the physical coordinates of the recipient are
 *     considered separately. Pending of another window and pointer of another application
 *     cancel the transfer without DROP. Delivery of real inter-window movements is provided by
 *     a separate platform adapter. Pending UP remains to the ordinary router. LEAVE on
 *     confirmed physical capture takes only the recipient; without capture, on loss of focus
 *     and QUIT the session is cancelled without timer.
 */
tkui_status tkui_sdl_app_data_drag_event(tkui_app *app, const tkui_sdl_event *event, int *handled);

/**
 * @brief Cancels the move until the availability is changed, detached or the member/ancestor is destroyed.
 * @param root The retained live/closing root of the UI thread branch is not NULL; memory still exists.
 * @return Nothing returned; callbacks can delete other branches, payload lives until they
 *     return. A minimal backend without text has no active session.
 */
void tkui_sdl_app_data_drag_cancel_branch(tkui_widget *root);

/**
 * @brief Reads real geometry for drop hit test, including passive surfaces.
 * @param item Borrowed node of the UI thread tree, not NULL.
 * @param state Required output geometry/clip/accessibility; not held.
 * @param context Live window owner or NULL for searching the tree.
 * @return It does not return anything; it does not change keyboard focusability and does not allocate memory.
 */
void tkui_sdl_app_data_drag_hit_read(const void *item, tkui_core_hit_state *state, void *context);

/**
 * @brief Acquires a logical capture or removes an old gesture without ACTIVATE.
 * @param window The held window of the router UI thread, not NULL; dead is allowed when removed.
 * @param source Retained source, including dead; NULL is allowed if enabled=0.
 * @param enabled A non-zero value acquires, zero releases capture and ordinary pressed fields.
 * @return The unit for the agreed logical capture/release, otherwise zero. Failure of physical
 *     capture preserves local fallback; SDK reentry is guarded by helper. Removal does not
 *     change the capture of another ID; NULL only releases the remainder without logical owner.
 */
int tkui_sdl_app_data_drag_capture(tkui_window *window, tkui_widget *source, int enabled);

/**
 * @brief Negotiates pointer/hover for the intercepted event without the normal component action.
 * @param window UI thread window held, not NULL; closed/unlinked window skipped.
 * @param event Borrowed MOVE/UP of the same owner with endpoint coordinates in SDL units; NULL
 *     keeps the previous point and updates the hover after the capture is removed.
 * @return OK or error of argument/router/SDK; RAW, ACTIVATE and selection change are not
 *     delivered. Session/capture is not assigned; nested callbacks are enclosed by lifetime/SDK
 *     scope without collect.
 */
tkui_status tkui_sdl_app_data_drag_sync_pointer(tkui_window *window, const tkui_sdl_event *event);

/**
 * @brief Removes the usual list/tree gesture when starting a migration, while keeping the general router capture.
 * @param source The retained UI thread source, not NULL.
 * @return Nothing is returned; callbacks, allocations, and ACTIVATE are missing.
 */
void tkui_sdl_app_data_drag_clear_press(tkui_widget *source);
#endif
