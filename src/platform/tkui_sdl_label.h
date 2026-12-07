/** @file tkui_sdl_label.h @brief SDL readonly Label controller: focus, graphem selection and copy. */
#ifndef TACTIK_PLATFORM_TKUI_SDL_LABEL_H
#define TACTIK_PLATFORM_TKUI_SDL_LABEL_H
#include "tkui_label_view.h"
#include "tkui_sdl.h"
#ifdef __cplusplus
extern "C"
{
#endif
/** @brief Owner UI controller; window/model/font borrowed, no own IME/timers. */
typedef struct tkui_sdl_label tkui_sdl_label;

/** @brief The result of the command for the redraw owner; pointer down is not marked HANDLED for router. */
enum
{
    TKUI_SDL_LABEL_HANDLED = 1,
    TKUI_SDL_LABEL_SELECTION = 2,
    TKUI_SDL_LABEL_COPY = 4
};

/**
 * @brief Passes an unchangeable snapshot of the selected UTF-8 to the clipboard provider.
 * @param context Borrowing context from the provider; NULL is allowed by its contract.
 * @param text Borrowed UTF-8 with zero before return; not NULL, preserves original hard breaks.
 * @return OK or write error; model/controller is not destroyed inside the callback.
 */
typedef tkui_status (*tkui_sdl_label_clipboard_write)(void *context, const char *text);
/**
 * @brief Creates a readonly controller and its own CPU representation without a child SDL window.
 * @param window Borrowed live SDL window before destroy; not NULL.
 * @param model Borrowed model before destroy; not NULL.
 * @param font Borrowing physical font before set_font/destroy; not NULL.
 * @param result Required output pointer. Receives an owned object on success or NULL on error.
 * @return OK or ARGUMENT/MEMORY/THREAD/PLATFORM. SDL TEXT/IME input is not started.
 */
tkui_status tkui_sdl_label_create(tkui_sdl_window *window,
                                  tkui_label_model *model,
                                  tkui_text_font *font,
                                  tkui_sdl_label **result);
/**
 * @brief Creates a controller on top of existing model/views without a second text cache.
 * @param window Borrowed live SDL window before destroy; not NULL.
 * @param model The borrowed model from which the view is created; not NULL, lives until bind/destroy.
 * @param view Borrowed view of this model; not NULL, lives until bind/destroy.
 * @param result Required output pointer. Receives an owned object on success or NULL on error.
 * @return OK or ARGUMENT/MEMORY/THREAD/PLATFORM; model/view are not taken.
 */
tkui_status tkui_sdl_label_create_borrowed(tkui_sdl_window *window,
                                           tkui_label_model *model,
                                           tkui_label_view *view,
                                           tkui_sdl_label **result);
/**
 * @brief Reconnects borrowed model/view when publishing prepared tree resources.
 * @param control The create_borrowed controller is out of the active operation; not NULL.
 * @param model New borrowed view model; not NULL, lives until bind/destroy.
 * @param view New borrowed view; not NULL, lives until bind/destroy.
 * @return OK without allocations or ARGUMENT/THREAD/PLATFORM; refusal preserves old borrowings.
 * @note Saves focus/clipboard, cancels drag/navigation; prepare is required until next input.
 */
tkui_status tkui_sdl_label_bind(tkui_sdl_label *control,
                                tkui_label_model *model,
                                tkui_label_view *view);
/**
 * @brief Releases the controller after detach router and before destroying window/model/font.
 * @param control The controller to be passed is either NULL; no active handle/prepare/draw.
 * @return OK or THREAD/PLATFORM; ARGUMENT on re-entry, ownership retained on error.
 */
tkui_status tkui_sdl_label_destroy(tkui_sdl_label *control);
/**
 * @brief Disables the font cache and cancels drag when software replaces the physical font.
 * @param control Changeable controller; not NULL.
 * @param font Borrowed new font; not NULL, valid until replaced/destroyed.
 * @return OK or ARGUMENT/THREAD/PLATFORM; model/selection is saved.
 */
tkui_status tkui_sdl_label_set_font(tkui_sdl_label *control, tkui_text_font *font);
/**
 * @brief Copy the clipboard write function or return the system SDL provider.
 * @param control Changeable controller; not NULL, out of active callback.
 * @param write Borrowed function or NULL for SDL; code is valid until replaced/destroyed.
 * @param context Borrowing context before replace/destroy; should be NULL if write=NULL.
 * @return OK or ARGUMENT/THREAD/PLATFORM; context is not taken.
 */
tkui_status tkui_sdl_label_set_clipboard(tkui_sdl_label *control,
                                         tkui_sdl_label_clipboard_write write,
                                         void *context);
/**
 * @brief Copy the selection explicitly, regardless of focus and controller visibility.
 * @param control Borrowed live controller outside active call; not NULL.
 * @return OK or stream/memory/provider error; empty selection saves clipboard.
 * @note Callback takes an independent snapshot; removal/reentry of the controller is prohibited until return.
 */
tkui_status tkui_sdl_label_copy_selection(tkui_sdl_label *control);
/**
 * @brief Applies the logical focus of the router and cancels the drag when it is lost.
 * @param control Changeable controller; not NULL.
 * @param focused 0/1 focus; does not activate the system window or launch the IME.
 * @return OK or ARGUMENT/THREAD/PLATFORM; selection is saved.
 */
tkui_status tkui_sdl_label_focus(tkui_sdl_label *control, int focused);
/**
 * @brief Cancels drag after hiding/disable/delete or resetting capture by shared router.
 * @param control Changeable controller; not NULL.
 * @return OK or ARGUMENT/THREAD/PLATFORM; model/selection remains unchanged.
 */
tkui_status tkui_sdl_label_cancel_pointer(tkui_sdl_label *control);
/**
 * @brief Prepares the geometry before input/drawing and saves the parameters for subsequent events.
 * @param control Changeable controller; not NULL.
 * @param bounds Borrowed physical bounds of the component; not NULL.
 * @param padding_x Non-negative horizontal offset in physical pixels.
 * @param padding_y Non-negative vertical offset; decreases with tight height.
 * @param alignment LEFT/CENTER/RIGHT of each row.
 * @param wrap NONE=0, GRAPHEME=1 or UNICODE=2 with a crash grapheme fit.
 * @return OK or argument/stream/prepare error; previous parameters are retained on failure.
 */
tkui_status tkui_sdl_label_prepare(tkui_sdl_label *control,
                                   const tkui_core_rect *bounds,
                                   int padding_x,
                                   int padding_y,
                                   tkui_text_alignment alignment,
                                   int wrap);
/**
 * @brief Handles pointer drag/Shift-click, Ctrl+A, Ctrl+C/Ctrl+Insert and Escape.
 * @param control Changeable UI thread controller; not NULL, pointer requires prepare.
 * @param event Borrowed SDL snapshot before return; not NULL, foreign window is ignored.
 * @param actions Mandatory output of HANDLED/SELECTION/COPY flags, reset before processing.
 * @return OK or flow/memory/geometry/clipboard error. Selection changes immediately; repeated
 * text replacement undoes old drag. TEXT/COMPOSITION/editing are ignored.
 * @note Router has capture and should consider selectable node pressable with keys_*=0; pointer
 * events are not absorbed, focus/cancel are passed by the appropriate methods. Arrow/Home/End
 * supports Shift; Ctrl+Home/End goes to text borders. Home/End selects the physical edges of a
 * line; Up/Down preserves x over short lines. Without Shift Left/Right without Ctrl collapse
 * the selection to the visual edge of its ends without any additional step. Double-click
 * selects the word segment under the pointer; subsequent drag expands the range by whole
 * segments in both directions. Shift+double-click preserves the usual Shift-click policy.
 * Ctrl+Left/Right selects the nearest visual word border, with
 */
tkui_status tkui_sdl_label_handle(tkui_sdl_label *control,
                                  const tkui_sdl_event *event,
                                  unsigned *actions);
/**
 * @brief Prepares and renders the label with the common CPU renderer; selection is visible when logical focus.
 * @param control Changeable prepared controller; not NULL.
 * @param surface Changeable framebuffer; not NULL, raster contract is in effect.
 * @param colors Borrowing semantic colors after enabled/theme/HC; not NULL.
 * @return OK or stream/prep/drawing error; no timers/IME.
 */
tkui_status tkui_sdl_label_draw(tkui_sdl_label *control,
                                tkui_raster_surface *surface,
                                const tkui_label_view_colors *colors);
#ifdef __cplusplus
}
#endif
#endif
