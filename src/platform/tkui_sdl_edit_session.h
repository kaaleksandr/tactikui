/** @file tkui_sdl_edit_session.h @brief A single SDL window editor text input session. */
#ifndef TACTIK_PLATFORM_TKUI_SDL_EDIT_SESSION_H
#define TACTIK_PLATFORM_TKUI_SDL_EDIT_SESSION_H
#include "tkui_sdl_edit.h"
#ifdef __cplusplus
extern "C"
{
#endif
/** @brief The UI thread session; window and optional editor are borrowed until successful destroy. */
typedef struct tkui_sdl_edit_session tkui_sdl_edit_session;
/**
 * @brief Creates an inactive session; each editor allows only one live session.
 * @param window Borrowed active window; not NULL.
 * @param editor Borrowed handler; not NULL, not destroyed before session.
 * @param result Required output pointer. Receives an owned object on success or NULL on error.
 * @return OK or ARGUMENT, MEMORY, THREAD, PLATFORM.
 * @note The owner routes events through the session and does not start the window's text input
 * itself while the session is active.
 */
tkui_status tkui_sdl_edit_session_create(tkui_sdl_window *window,
                                         tkui_sdl_edit *editor,
                                         tkui_sdl_edit_session **result);
/**
 * @brief Creates a search session without an editor model, cart, and local preedit.
 * @param window Borrowed live window of UI thread before destroy session, not NULL.
 * @param result Required output pointer. Receives an owned object on success or NULL on error.
 * @return OK or ARGUMENT/MEMORY/THREAD/PLATFORM; session initially inactive. The owner handles
 * TEXT/COMPOSITION and Escape. The common registry excludes simultaneous ownership of the input
 * of the window with the editor; handle only handles input loss.
 */
tkui_status tkui_sdl_edit_session_create_search(tkui_sdl_window *window,
                                                tkui_sdl_edit_session **result);
/**
 * @brief Stops the user's input, cancels preedit, and releases the session.
 * @param session The transmitted session is either NULL; editor/window remains alive.
 * @return OK or stop/flow error; if error, ownership is retained for retry.
 */
tkui_status tkui_sdl_edit_session_destroy(tkui_sdl_edit_session *session);
/**
 * @brief Passes the window's text input to the session or stops its own input.
 * @param session A modifiable session; not NULL.
 * @param enabled A non-zero value activates; zero cancels the composition and disables.
 * @return OK or error. Changing editor first stops the previous session; failing to start
 * leaves the new session inactive. If stopping after the area fails also, active remains set to
 * restart by the owner. Re-enable does not restart.
 * @note The owner allows input only to the visible, enabled, focused editor or search component
 * of the active window. Disable causes deactivation; read-only disables editing, but not
 * independent caption search.
 */
tkui_status tkui_sdl_edit_session_focus(tkui_sdl_edit_session *session, int enabled);
/**
 * @brief Preserves the physical editor area and refreshes the active IME without restarting.
 * @param session A modifiable session; not NULL.
 * @param area The framebuffer area to be copied; not NULL, sizes are non-negative.
 * @param cursor_x The absolute X of the cart in physical pixels of the window.
 * @return OK or error; an inactive session does not change the scope of another editor.
 */
tkui_status tkui_sdl_edit_session_area(tkui_sdl_edit_session *session,
                                       const tkui_sdl_rect *area,
                                       int cursor_x);
/**
 * @brief Directs input only to the active editor of its window and supports IME override.
 * @param session A modifiable session; not NULL.
 * @param event Borrowed snapshot; not NULL, window must match for processing.
 * @param actions Required output TKUI_SDL_EDIT_*; zero on ignore/error.
 * @return OK or error. Hidden/focus lost/close stops input; focus gained does not activate
 * component automatically. Escape cancels system and local composition.
 */
tkui_status tkui_sdl_edit_session_handle(tkui_sdl_edit_session *session,
                                         const tkui_sdl_event *event,
                                         unsigned *actions);
/**
 * @brief Reads the local ownership attribute of the input without referring to the OS.
 * @param session Borrowed UI thread session or NULL.
 * @return 1 for active session, otherwise 0; actual focus is chosen by the component owner.
 */
int tkui_sdl_edit_session_active(const tkui_sdl_edit_session *session);
#ifdef __cplusplus
}
#endif
#endif
