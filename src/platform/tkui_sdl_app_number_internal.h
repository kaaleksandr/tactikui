/** @file tkui_sdl_app_number_internal.h @brief Internal operations of the public SDL NumberBox. */
#ifndef TACTIK_PLATFORM_TKUI_SDL_APP_NUMBER_INTERNAL_H
#define TACTIK_PLATFORM_TKUI_SDL_APP_NUMBER_INTERNAL_H
#include "tkui_sdl_app_internal.h"
/**
 * @brief Confirms the numerical model from the router under the external lifetime guard.
 * @param widget Verified live NumberBox UI thread, not NULL.
 * @param notify A non-zero value sends CHANGE when a number is changed.
 * @return OK or model/view/layout error; successful model write is not reverted when SDK fails.
 */
tkui_status tkui_sdl_app_number_commit(tkui_widget *widget, int notify);
/**
 * @brief Assigns the source text and confirms the number without CHANGE.
 * @param widget Verified live NumberBox UI thread, not NULL.
 * @param text Verified single-line UTF-8 up to 4096 bytes, non-NULL, is copied.
 * @return OK or error; cancelling the initial record saves the model.
 */
tkui_status tkui_sdl_app_number_text(tkui_widget *widget, const char *text);
/**
 * @brief Processes the numeric keys and wheel up to the general editor under an external lifetime guard.
 * @param widget Verified live NumberBox UI thread, not NULL.
 * @param event The borrowed router event, not NULL.
 * @param handled Required output: 1 for absorbed command, otherwise 0.
 * @return OK or write/view error; callbacks can destroy the widget.
 */
tkui_status tkui_sdl_app_number_input(tkui_widget *widget,
                                      const tkui_sdl_event *event,
                                      int *handled);
#ifdef TACTIK_SDL_APP_TEXT
/**
 * @brief Applies a numeric step after the popup/router handler returns.
 * @param widget A live NumberBox under an external lifetime guard, not NULL.
 * @param direction Positive value increases, negative value decreases.
 * @param large A non-zero value selects a large step.
 * @return OK or error; CHANGE can close the owner.
 */
tkui_status tkui_sdl_app_number_step(tkui_widget *widget, int direction, int large);
/**
 * @brief Opens or closes the COMPACT popup by clicking it again.
 * @param widget Live visible NumberBox under lifetime guard, not NULL.
 * @return OK or error preparing without partially published panel.
 */
tkui_status tkui_sdl_app_number_popup_open(tkui_widget *widget);
/**
 * @brief Cancels the numeric popup until the owner is released or the mode is changed.
 * @param app A non-null, live application on its UI thread.
 * @return OK or SDK error with remaining ownership.
 */
tkui_status tkui_sdl_app_number_popup_cancel(tkui_app *app);
/**
 * @brief Closes the popup if its anchor is in the branch being modified.
 * @param root A live or closing branch root, not NULL.
 * @return OK or SDK error; callbacks are not called.
 */
tkui_status tkui_sdl_app_number_popup_cancel_branch(tkui_widget *root);
/**
 * @brief Deliver the numeric panel events before routing the main window.
 * @param app A non-null, live application.
 * @param event Borrowed SDL snapshot, not NULL.
 * @param handled Required absorption output, not NULL.
 * @return OK or error; numeric callbacks are held by the dispatch guard.
 */
tkui_status tkui_sdl_app_number_popup_event(tkui_app *app,
                                            const tkui_sdl_event *event,
                                            int *handled);
/**
 * @brief Match the popup to the anchor/availability and draw the pending frame.
 * @param app Live application under SDK guard, not NULL.
 * @param now SDL monotonous milliseconds.
 * @param deadline Optional minimum of next frame, NULL is allowed.
 * @return OK or error; loss of anchor/focus cancels popup.
 */
tkui_status tkui_sdl_app_number_popup_frame(tkui_app *app, uint64_t now, uint64_t *deadline);
/**
 * @brief Gets the overall geometry of the field spin buttons with the current DPI.
 * @param widget A live NumberBox, not NULL.
 * @param down Required output of decrease, not NULL.
 * @param up Required independent output of increase, not NULL.
 * @return Returns nothing; HIDDEN returns empty fields.
 */
void tkui_sdl_app_number_parts(tkui_widget *widget, tkui_core_rect *down, tkui_core_rect *up);
/**
 * @brief Handles pointer/activation of spin buttons before the text controller.
 * @param widget Live NumberBox under router lifetime guard, not NULL.
 * @param notice The type of notification router.
 * @param event Borrowing event or NULL for system reset.
 * @param consumed Required absorption output for router.
 * @return 1 if word processor should be omitted; 0 for normal editor.
 */
int tkui_sdl_app_number_pointer(tkui_widget *widget,
                                tkui_sdl_input_notice notice,
                                const tkui_sdl_event *event,
                                int *consumed);
/**
 * @brief Draws spin buttons with common palette and shapes.
 * @param widget A live placed NumberBox, not NULL.
 * @param surface Borrowing framebuffer from clip element, not NULL.
 * @param now The monotonous animation time in milliseconds by module 2^32.
 * @return OK or renderer error; text is rendered separately.
 */
tkui_status tkui_sdl_app_number_draw(tkui_widget *widget,
                                     tkui_raster_surface *surface,
                                     uint32_t now);
#endif
#endif
