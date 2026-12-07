/** @file tkui_sdl_app_menu_bar_internal.h @brief Public SDL MenuBar resources and transactions. */
#ifndef TACTIK_SDL_APP_MENU_BAR_INTERNAL_H
#define TACTIK_SDL_APP_MENU_BAR_INTERNAL_H
#include "tkui_sdl_app_internal.h"
#include "tkui_sdl_app_menu_bar_view_internal.h"

#ifdef __cplusplus
extern "C"
{
#endif

/**
 * @brief Prepares a separate horizontal snapshot of the current Menu model without publishing.
 * @param node Live MenuBar UI thread; not NULL, has pending result.
 * @param theme Borrowed valid resolved topic; not NULL.
 * @param style Borrowing valid style; not NULL.
 * @param scale Positive end content scale window.
 * @param high_contrast A non-zero value uses system layout.
 * @return OK or error; current snapshot and pending on failure are saved.
 */
tkui_status tkui_sdl_app_menu_bar_stage(tkui_widget *node,
                                        const tkui_theme *theme,
                                        const tkui_style *style,
                                        float scale,
                                        int high_contrast);

/**
 * @brief Confirms or removes a pending snapshot of the MenuBar.
 * @param node Borrowed UI thread node; not NULL, no snapshot allowed.
 * @param commit A non-zero value publishes pending, zero discards.
 * @return Returns nothing; model and public events remain unchanged.
 */
void tkui_sdl_app_menu_bar_finish(tkui_widget *node, int commit);

/**
 * @brief Measures the current/pending MenuBar against the actual font without double padding.
 * @param node Borrowed live MenuBar; not NULL.
 * @param width Available width is either -1; single-line metrics are not dependent on it.
 * @param vertical Zero for width, one for height.
 * @param extent Required output of physical pixels without padding of the overall layout.
 * @param context Not used, NULL is allowed.
 * @return OK; no allocations and callbacks.
 */
tkui_status tkui_sdl_app_menu_bar_measure(
    const tkui_widget *node, int width, int vertical, int *extent, void *context);

/**
 * @brief Publishes an independent Menu model after preparing the entire text/layout tree.
 * @param menu Borrowed from the live MenuBar UI thread; not NULL, caller already checked handle.
 * @param candidate Independent own model consumed on success; NULL preserves model on new
 * caller style transaction.
 * @return OK or error; TUI OOM saves the model, geometry, captions and open popup.
 */
tkui_status tkui_sdl_app_menu_bar_publish(tkui_widget *menu, tkui_menu_model *candidate);

/**
 * @brief Handles raw/router MenuBar notification with immediate logic and common transitions.
 * @param node Live MenuBar under lifetime guard router; not NULL.
 * @param notice The notification type of the common SDL router.
 * @param event Borrowed event or NULL outside of raw input.
 * @param window Borrowed window owner; not NULL, gets input_status.
 * @return 1 for the absorbed command, otherwise 0; callback is allowed to close the tree.
 */
int tkui_sdl_app_menu_bar_notify(tkui_widget *node,
                                 tkui_sdl_input_notice notice,
                                 const tkui_sdl_event *event,
                                 tkui_window *window);

/**
 * @brief Opens the root submenu or executes the root command by the common presenter/payload.
 * @param menu Live MenuBar UI thread under lifetime guard; not NULL, SDK reentry allowed caller.
 * @param id The permanent ID of the available root point.
 * @return OK or error; OOM popup/command preparation keeps the previous string.
 */
tkui_status tkui_sdl_app_menu_bar_activate(tkui_widget *menu, int id);

/**
 * @brief Switches the open root level with the arrow without executing commands from the navigation.
 * @param menu Live MenuBar with open string; non-NULL, UI thread.
 * @param direction 1 forward or -1 backward with cyclic bypass of available roots.
 * @return OK or error; callback of command is not created.
 */
tkui_status tkui_sdl_app_menu_bar_step(tkui_widget *menu, int direction);

/**
 * @brief Conciliates the hover/press channel of each heading and the next frame time without idle timer.
 * @param node Borrowed MenuBar before collector; not NULL, dead allowed.
 * @param now SDL monotone milliseconds, smaller than 32 bits, are used by channels.
 * @param deadline Minimum absolute timeout or NULL without waiting.
 * @param reset A non-zero value immediately terminates channels for the current logical targets.
 * @return 1 while transition is needed, otherwise 0; hidden/disabled/HC/reduced motion leaves no timeouts.
 */
int tkui_sdl_app_menu_bar_motion(tkui_widget *node, uint64_t now, uint64_t *deadline, int reset);

/**
 * @brief Passes F10/Alt and Alt+Unicode mnemonic available from MenuBar to the normal router.
 * @param app Borrowed live app UI thread; not NULL, outside SDK guard.
 * @param event Borrowed SDL snapshot; not NULL.
 * @param handled Absorption output mandatory; zero for inappropriate input.
 * @return OK or focus error; Shift+F10 remains context menu.
 */
tkui_status tkui_sdl_app_menu_bar_global(tkui_app *app, const tkui_sdl_event *event, int *handled);

/**
 * @brief Handles the pointer over the owner MenuBar when the popup string is open.
 * @param menu Live active MenuBar; not NULL, UI thread.
 * @param event Owner borrowed pointer event; not NULL.
 * @param handled Mandatory absorption output, zero out of available headers.
 * @return OK or error popup; hover switches the submenu without executing direct commands.
 */
tkui_status tkui_sdl_app_menu_bar_pointer(tkui_widget *menu,
                                          const tkui_sdl_event *event,
                                          int *handled);

/**
 * @brief Closes the MenuBar by keyboard and returns the saved available logical focus.
 * @param menu Live MenuBar UI thread outside SDK guard; not NULL, lifetime held by the caller.
 * @return OK or SDK/router error; removed/hidden/disabled old host is skipped.
 */
tkui_status tkui_sdl_app_menu_bar_leave(tkui_widget *menu);

#ifdef __cplusplus
}
#endif
#endif
