/** @file tkui_sdl_accessibility.h @brief The logical window communication with the system client. */
#ifndef TACTIK_PLATFORM_TKUI_SDL_ACCESSIBILITY_H
#define TACTIK_PLATFORM_TKUI_SDL_ACCESSIBILITY_H
#include <tactik/tui.h>

/**
 * @brief Connects the system adapter before displaying the window.
 * @param window Live UI thread window, not NULL.
 * @return Returns nothing, reconnection is allowed.
 */
void tkui_accessibility_attach(tkui_window *window);
/**
 * @brief Disconnects the provider and releases unconfirmed requests.
 * @param window A live or closing UI thread window, not NULL.
 * @return Returns nothing, no adapter is allowed.
 */
void tkui_accessibility_detach(tkui_window *window);
/**
 * @brief Publishes the available tree after widgets are placed.
 * @param window Visible live window of UI thread, not NULL.
 * @return Nonzero if the active adapter requested a snapshot, zero otherwise.
 */
int tkui_accessibility_update(tkui_window *window);
/**
 * @brief Executes system requests on the UI thread through the usual widget actions.
 * @param window The visible window under the tree hold before returning is not NULL.
 * @return Returns nothing, the action handler can delete any node.
 */
void tkui_accessibility_dispatch(tkui_window *window);
#endif
