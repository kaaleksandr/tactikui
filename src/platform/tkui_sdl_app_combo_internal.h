/** @file tkui_sdl_app_combo_internal.h @brief Internal adapter of the public SDL ComboBox. */
#ifndef TACTIK_SDL_APP_COMBO_INTERNAL_H
#define TACTIK_SDL_APP_COMBO_INTERNAL_H
#include "tkui_sdl_app_internal.h"
/**
 * @brief Assigns free editable text or an existing paragraph by exact match.
 * @param widget A valid live ComboBox, not NULL.
 * @param text Strict UTF-8, not NULL, borrowed before return.
 * @return OK or error; in readonly mode, unknown caption returns ARGUMENT.
 */
tkui_status tkui_sdl_app_combo_text(tkui_widget *widget, const char *text);
#ifdef TACTIK_SDL_APP_TEXT
/**
 * @brief Commits draft and checks callback changes before standard insertion.
 * @param widget Live editable ComboBox under dispatch guard, not NULL.
 * @return OK, VALIDATION or technical error; the window can be closed by callback.
 */
tkui_status tkui_sdl_app_combo_commit(tkui_widget *widget);
/**
 * @brief Cancels draft with reset to the accepted value without CHANGE.
 * @param widget Live ComboBox under dispatch guard, not NULL.
 * @return OK or error; if failed, draft is saved.
 */
tkui_status tkui_sdl_app_combo_revert(tkui_widget *widget);

/**
 * @brief Processes the validated UTF-8 search string without writing it to the editor.
 * @param widget Live ComboBox under external dispatch guard, not NULL.
 * @param text A strict UTF-8 string or NULL for no text.
 * @return OK or error; popup changes highlight, closed list publishes CHANGE/ACTIVATE.
 */
tkui_status tkui_sdl_app_combo_search(tkui_widget *widget, const char *text);

/**
 * @brief Confirms the user selection under the external dispatch guard.
 * @param widget A live ComboBox, not NULL; callback can close the owner.
 * @param index Existing independent image index pre-agreed with the model.
 * @return OK or error; ACTIVATE follows CHANGE only for live components.
 */
tkui_status tkui_sdl_app_combo_accept(tkui_widget *widget, int index);
/**
 * @brief Opens a prepared popup regarding the owner of the component.
 * @param widget Live ComboBox under external dispatch guard, not NULL.
 * @param toggle A non-zero value closes the already open popup of this field; zero keeps it.
 * @return OK or error; the base model is not changed.
 */
tkui_status tkui_sdl_app_combo_popup_open(tkui_widget *widget, int toggle);
/**
 * @brief Closes the popup until the owner is removed or its model is changed.
 * @param app A non-null, live application on its UI thread.
 * @return OK or SDK error with remaining ownership saved for replay.
 */
tkui_status tkui_sdl_app_combo_popup_cancel(tkui_app *app);
/**
 * @brief Closes popup when changing/deleting anchor branch.
 * @param root A live or closing root, not NULL.
 * @return OK or SDK error; no user events.
 */
tkui_status tkui_sdl_app_combo_popup_cancel_branch(tkui_widget *root);
/**
 * @brief Coordinates the vividness, revision, layout and next frame popup.
 * @param app Live application under SDK guard, not NULL.
 * @param now SDL monotonous milliseconds.
 * @param deadline Optional minimum of the next term.
 * @return OK or SDK/drawing error; outdated snapshot is closed.
 */
tkui_status tkui_sdl_app_combo_popup_frame(tkui_app *app, uint64_t now, uint64_t *deadline);
/**
 * @brief Deliver popup events and confirms the result only after the controller returns.
 * @param app A non-null, live application.
 * @param event Borrowed snapshot, not NULL.
 * @param handled A mandatory event absorption output.
 * @return OK or error; callbacks can close the window/replace the popup.
 */
tkui_status tkui_sdl_app_combo_popup_event(tkui_app *app,
                                           const tkui_sdl_event *event,
                                           int *handled);

/**
 * @brief Handles focus and ComboBox keys without starting text input.
 * @param widget Live ComboBox under router dispatch guard, not NULL.
 * @param notice The type of notification for the common router.
 * @param event Borrowed snapshot or NULL outside EVENT.
 * @param window Live window owner, not NULL.
 * @return A non-zero value absorbs the command key; errors are saved in the window.
 */
int tkui_sdl_app_combo_notify(tkui_widget *widget,
                              tkui_sdl_input_notice notice,
                              const tkui_sdl_event *event,
                              tkui_window *window);
/**
 * @brief Handles text and de-inline suffix of editable ComboBox.
 * @param widget Live ComboBox under dispatch guard, not NULL.
 * @param event Borrowed event, not NULL.
 * @param actions Required output flags controller.
 * @return OK or error input/update; callbacks call the external dispatcher.
 */
tkui_status tkui_sdl_app_combo_edit_input(tkui_widget *widget,
                                          const tkui_sdl_event *event,
                                          unsigned *actions);
#endif
#endif
