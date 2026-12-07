/** @file tkui_sdl_edit_control.h @brief Composite SDL editor: model, input, IME-projection and CPU-view. */
#ifndef TACTIK_PLATFORM_TKUI_SDL_EDIT_CONTROL_H
#define TACTIK_PLATFORM_TKUI_SDL_EDIT_CONTROL_H
#include "tkui_edit_view.h"
#include "tkui_sdl_edit_session.h"
#include <tactik/core/tkui_field_edit.h>
#ifdef __cplusplus
extern "C"
{
#endif
/** @brief The owner controller of the UI thread; window, source model, and font are borrowed. */
typedef struct tkui_sdl_edit_control tkui_sdl_edit_control;

/**
 * @brief Calculates the visibility of the cart and the delay of the next one-time wake.
 * @param control The modifiable controller is either NULL; the call does not draw and does not call callbacks.
 * @param now Monotonic ms by module 2^32; between calls of less than a full turn.
 * @param interval ms of each phase; 0 for constant OS/animations/HC cart settings.
 * @param enabled Effective accessibility with parental consideration.
 * @param visible Effective visibility with parental consideration.
 * @param delay Requires exit ms before shift; 0 requires to remove the previous owner's timer.
 * @return 0/1 for passing to draw; 0 for NULL. Input/select/preedit starts the visible phase.
 * @note The owner calls after events and changes the policy before waiting for the next event,
 * disables the field when the phase changes and cancels the timer before destroy.
 */
int tkui_sdl_edit_control_caret(tkui_sdl_edit_control *control,
                                uint32_t now,
                                uint32_t interval,
                                int enabled,
                                int visible,
                                uint32_t *delay);

/** @brief Owner-enabled color values and hints, including high contrast. */
typedef struct tkui_sdl_edit_colors
{
    tkui_edit_view_colors value;
    uint32_t placeholder;
} tkui_sdl_edit_colors;

/**
 * @brief Atomically copies a single-line UTF-8 hint without changing the model value/history.
 * @param control Changeable controller; not NULL.
 * @param text Copyable UTF-8 with zero up to 65536 bytes; not NULL, empty string removes the hint.
 * @return OK or text/memory error; previous hint is retained on failure.
 */
tkui_status tkui_sdl_edit_control_set_placeholder(tkui_sdl_edit_control *control, const char *text);
/**
 * @brief Reads the value-independent tooltip without copying.
 * @param control Borrowed controller or NULL.
 * @return Borrowed UTF-8 before set_placeholder/destroy, empty string without hint, or NULL
 * with NULL control. Hint is not involved in selection/clipboard/validation.
 */
const char *tkui_sdl_edit_control_placeholder(const tkui_sdl_edit_control *control);
/**
 * @brief Creates a composer without a separate system child window.
 * @param window Borrowed SDL window before destroy; not NULL.
 * @param model Borrowed model before destroy; not NULL.
 * @param font Borrowing font before destroy/set_font; not NULL.
 * @param result Required output pointer. Receives an owned object on success or NULL on error.
 * @return OK or ARGUMENT, MEMORY, THREAD, PLATFORM; callbacks are not called.
 */
tkui_status tkui_sdl_edit_control_create(tkui_sdl_window *window,
                                         tkui_edit_model *model,
                                         tkui_text_font *font,
                                         tkui_sdl_edit_control **result);
/**
 * @brief Stops the input and releases the controller before the borrowed objects are destroyed.
 * @param control The controller to pass is either NULL.
 * @return OK or stop/ARGUMENT error when finish is active; ownership is retained on error.
 */
tkui_status tkui_sdl_edit_control_destroy(tkui_sdl_edit_control *control);
/**
 * @brief Returns a command adapter to assign a clipboard provider.
 * @param control Borrowed controller or NULL.
 * @return Borrowed adapter before destroy or NULL; handle is not called directly.
 */
tkui_sdl_edit *tkui_sdl_edit_control_editor(tkui_sdl_edit_control *control);
/**
 * @brief Apply the logical focus allowed by the owner to the tree and active window.
 * @param control Changeable controller; not NULL.
 * @param focused A non-zero value allows input; read-only leaves only commands/selection.
 * @return OK or SDL error; loss of focus cancels composition and drag.
 * @note Called by FOCUS_GAINED/LOST of the shared router; with hidden/disable the owner unfocuses.
 */
tkui_status tkui_sdl_edit_control_focus(tkui_sdl_edit_control *control, int focused);

/**
 * @brief Allows TEXT to search read-only lists without a cart and edit the model.
 * @param control A live controller outside pending font, not NULL; owns a shared IME session.
 * @param enabled A non-zero value passes the input of this session, a zero releases it.
 * @return OK or error; the caller processes TEXT/COMPOSITION itself.
 */
tkui_status tkui_sdl_edit_control_search_focus(tkui_sdl_edit_control *control, int enabled);
/**
 * @brief Explicit completion of the revision through the common UTF-8 validation/FINISHED protocol.
 * @param control Changeable controller; not NULL, held by owner until return callbacks.
 * @param source Borrowed invariant source, model is the same as control; not NULL.
 * @param reason ENTER after SUBMIT or FOCUS_LOST before focus(control, 0) is called.
 * @param enabled Effective access to the field, including parents.
 * @param visible Effective field visibility, including parents.
 * @return OK or general code of finish. Repeated finish/direct destroy of callback give ARGUMENT.
 * @note The owner sets source.state.edit.pending before the user CHANGE and defers the release
 * of widget/model/control until the output of source.dispatch_depth. The composition is
 * synchronized from the adapter; handle/draw themselves do not call public callbacks.
 */
tkui_status tkui_sdl_edit_control_finish(tkui_sdl_edit_control *control,
                                         const tkui_field_edit_utf8_source *source,
                                         tkui_edit_finish_reason reason,
                                         int enabled,
                                         int visible);
/**
 * @brief Match external set/maximum/read-only/password to input, overriding the previous preedit.
 * @param control Changeable controller; not NULL.
 * @return OK or error; is called after a program change of the model until the next event/draw.
 */
tkui_status tkui_sdl_edit_control_refresh(tkui_sdl_edit_control *control);
/**
 * @brief Changes the font or disables the updated fallback string of the same font.
 * @param control Changeable controller; not NULL.
 * @param font Borrowed new font; not NULL, lives until destroy/next set_font.
 * @return OK or ARGUMENT; model and focus are saved, view is updated on prepare.
 */
tkui_status tkui_sdl_edit_control_set_font(tkui_sdl_edit_control *control, tkui_text_font *font);
/**
 * @brief Prepares the current value/preedit by the last bounds before the font transaction.
 * @param control Prepared UI controller out of pending; not NULL, call from finish callback allowed.
 * @return OK or ARGUMENT/THREAD/PLATFORM/text error; session area is negotiated without restart.
 */
tkui_status tkui_sdl_edit_control_prepare_current(tkui_sdl_edit_control *control);
/**
 * @brief Prepares separate view/layout of new font on invariant model/IME and current bounds.
 * @param control Prepared UI controller without dirty projection/pending; not NULL.
 * @param font Borrowed new font before discard or replaced after commit; not NULL.
 * @return OK or ARGUMENT/MEMORY/THREAD/PLATFORM/error text; current drawing and SDK area are old.
 * @note Before commit/discard the owner does not change model/IME/placeholder/focus and does
 * not return the handle. Draw old state and prepare_staged are allowed; other callbacks do not
 * change the controller.
 */
tkui_status tkui_sdl_edit_control_stage_font(tkui_sdl_edit_control *control, tkui_text_font *font);
/**
 * @brief Prepares staged font geometry without SDK calls after layout tree.
 * @param control Borrowed controller with pending font; not NULL.
 * @param bounds New physical boundaries of the element; not NULL, ordered.
 * @param padding_x Non-negative horizontal indentation in pixels.
 * @param padding_y A non-negative vertical offset in pixels.
 * @param alignment LEFT/CENTER/RIGHT.
 * @param caret_width The width of the cart is 1..32767 physical pixels.
 * @return OK or error; current resources and session area remain unchanged, pending can be dropped.
 */
tkui_status tkui_sdl_edit_control_prepare_staged(tkui_sdl_edit_control *control,
                                                 const tkui_core_rect *bounds,
                                                 int padding_x,
                                                 int padding_y,
                                                 tkui_text_alignment alignment,
                                                 int caret_width);
/**
 * @brief Publishes staged font/view/layout without allocations, preserving model/undo/IME/focus.
 * @param control Borrowed UI controller or NULL; no pending is allowed.
 * @return It returns nothing; the old font is no longer borrowed and can be released. Others'
 * stream and active preparation do not change anything.
 * @note The ordinary prepare is required before the next input/draw to synchronize the SDK IME area.
 */
void tkui_sdl_edit_control_commit_font(tkui_sdl_edit_control *control);
/**
 * @brief Discards the staged view/layout without changing the current resources and session.
 * @param control Borrowed UI controller or NULL; no active calls.
 * @return Returns nothing; the new font remains in the caller's possession and can be deleted.
 * Other streams and active preparation do not change anything.
 */
void tkui_sdl_edit_control_discard_font(tkui_sdl_edit_control *control);
/**
 * @brief Prepares the source/IME presentation and synchronizes the candidate area.
 * @param control Changeable controller; not NULL.
 * @param bounds Borrowed physical bounds of the element; not NULL, ordered.
 * @param padding_x Non-negative horizontal padding in physical pixels.
 * @param padding_y Non-negative vertical padding, decreasing when lacking height.
 * @param alignment LEFT/CENTER/RIGHT.
 * @param caret_width The width of the cart is from 1 to 32767 physical pixels after taking into account the owner's DPI.
 * @return OK or preparation/SDL error. If the pixels fail, the successful input is already
 * owned by the model and is not cancelled due to a subsequent rendering error.
 */
tkui_status tkui_sdl_edit_control_prepare(tkui_sdl_edit_control *control,
                                          const tkui_core_rect *bounds,
                                          int padding_x,
                                          int padding_y,
                                          tkui_text_alignment alignment,
                                          int caret_width);
/**
 * @brief Draws prepared editor, IME-target and highlighting composition.
 * @param control Changeable controller after first prepare; not NULL.
 * @param surface Borrowed variable framebuffer from dirty clip; not NULL.
 * @param colors Owner-enabled color values and placeholder; not NULL.
 * @param caret_visible A non-zero value shows the cart when focused; the timer is owned by the owner.
 * @return OK or error before drawing when preparation fails; background/border drawn by owner.
 */
tkui_status tkui_sdl_edit_control_draw(tkui_sdl_edit_control *control,
                                       tkui_raster_surface *surface,
                                       const tkui_sdl_edit_colors *colors,
                                       int caret_visible);
/**
 * @brief Handles the shared router event without public callbacks.
 * @param control Changeable prepared controller; not NULL.
 * @param event Borrowing event of its own window; not NULL. Pointer remains in the window coordinates.
 * @param actions Mandatory output of TKUI_SDL_EDIT_* commands; owner compares model before CHANGE.
 * @return OK or error; visual Left/Right and pointer use the same graphem geometry as draw.
 * @note Pointer down is not absorbed: router assigns focus/capture after EVENT. Drag requires
 * delivery to captured host; capture cancellation is passed through cancel_pointer.
 */
tkui_status tkui_sdl_edit_control_handle(tkui_sdl_edit_control *control,
                                         const tkui_sdl_event *event,
                                         unsigned *actions);
/**
 * @brief Cancels local drag after cancelling capture by shared router.
 * @param control The changeable controller is either NULL.
 * @return Returns nothing; the selection and text are preserved.
 */
void tkui_sdl_edit_control_cancel_pointer(tkui_sdl_edit_control *control);
#ifdef __cplusplus
}
#endif
#endif
