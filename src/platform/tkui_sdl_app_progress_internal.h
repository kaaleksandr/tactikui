/** @file tkui_sdl_app_progress_internal.h @brief Text and deadline of public SDL ProgressBar. */
#ifndef TACTIK_SDL_APP_PROGRESS_INTERNAL_H
#define TACTIK_SDL_APP_PROGRESS_INTERNAL_H
#include "tkui_sdl_app_internal.h"
#include "tkui_sdl_app_button_internal.h"
#include <tactik/core/tkui_progress_visual.h>

#ifdef __cplusplus
extern "C"
{
#endif

/** @brief Own source/caption; numeric properties and phase belong to the common widget state. */
typedef struct tkui_sdl_app_progress
{
    tkui_label_model *source;
    tkui_sdl_app_button *caption;
    tkui_progress_placement placement, pending_placement;
    int font_height, pending_font_height;
} tkui_sdl_app_progress;

/**
 * @brief Creates an independent caption of the strip with the selected physical font.
 * @param node New ProgressBar with general state; not NULL, not yet published in the tree.
 * @param caption The UTF-8 string to be copied, not NULL. An empty string includes the percentage autoformat.
 * @param scale Positive end content scale owner window.
 * @return OK or error; partial resources remain in node->progress for general destroy.
 */
tkui_status tkui_sdl_app_progress_create(tkui_widget *node, const char *caption, float scale);

/**
 * @brief Removes text resources and deadline without user callbacks.
 * @param progress Transferable ownership or NULL.
 * @return Returns nothing; the reference is invalid after being called.
 */
void tkui_sdl_app_progress_destroy(tkui_sdl_app_progress *progress);

/**
 * @brief Measures natural 160 DIP width and 10 DIP/real line height.
 * @param node Live ProgressBar with resources; not NULL, borrowed.
 * @param width The internal width is either -1; the single-line height is independent of it.
 * @param vertical Zero for width, one for height.
 * @param extent Required output of physical pixels without external padding.
 * @param context Unused. May be NULL.
 * @return OK or text error; resources and numerical status are not published.
 */
tkui_status tkui_sdl_app_progress_measure(
    const tkui_widget *node, int width, int vertical, int *extent, void *context);

/**
 * @brief Prepares a new font/view bar for a theme or style transaction.
 * @param node Live ProgressBar UI thread; not NULL, caller holds SDK/lifetime guard.
 * @param theme Borrowed resolved topic; not NULL.
 * @param style Borrowing valid style; not NULL.
 * @param scale Positive final content scale.
 * @param high_contrast A non-zero value gives priority to system colors and fonts.
 * @return OK or error without replacing committed resources.
 */
tkui_status tkui_sdl_app_progress_stage(tkui_widget *node,
                                        const tkui_theme *theme,
                                        const tkui_style *style,
                                        float scale,
                                        int high_contrast);

/**
 * @brief Prepares current/pending geometry and single-line polyline strips.
 * @param window Live window scale; not NULL, borrowed.
 * @param node The placed ProgressBar of this window; not NULL.
 * @return OK or error without changing the ready captions when refused.
 */
tkui_status tkui_sdl_app_progress_prepare(tkui_window *window, tkui_widget *node);

/**
 * @brief Publish or discard pending font/caption/geometry.
 * @param node A live ProgressBar or other node without lane resources; not NULL.
 * @param commit A non-zero value confirms the transaction.
 * @return Returns nothing; callbacks and SDK are not called.
 */
void tkui_sdl_app_progress_finish(tkui_widget *node, int commit);

/**
 * @brief Updates the caption after a temporary model write, keeping the old drawing on failure.
 * @param node Live ProgressBar UI thread; not NULL, under SDK/lifetime guard caller.
 * @param relayout A non-zero value requires a full layout; show_text/style uses it.
 * @return OK or error; caller recalls the logical properties and source on failure.
 */
tkui_status tkui_sdl_app_progress_publish(tkui_widget *node, int relayout);

/**
 * @brief Replaces the user UTF-8 text without changing the auto-percentage and without events.
 * @param node Live checked ProgressBar; not NULL.
 * @param text Copyable strict UTF-8 up to 65536 bytes; not NULL, empty selects auto caption.
 * @return OK or error with saving source/finished drawing on failure.
 */
tkui_status tkui_sdl_app_progress_set_text(tkui_widget *node, const char *text);

/**
 * @brief Draws a common stripe and caption with different colors over the rounded fill.
 * @param surface Borrowed framebuffer from component/ancestor/dirty clip; not NULL.
 * @param window Borrowed live window; not NULL.
 * @param node Hosted ProgressBar with committed resources; not NULL.
 * @param now Monotonic milliseconds modulo 2^32.
 * @return SDL_OK or PLATFORM; no memory or resources are allocated.
 */
tkui_sdl_status tkui_sdl_app_progress_draw(tkui_raster_surface *surface,
                                           tkui_window *window,
                                           tkui_widget *node,
                                           uint32_t now);

/**
 * @brief Conciliates the single deadline with the mode, availability, and system policy.
 * @param node Live ProgressBar/ProgressSpinner UI thread; not NULL, dead allowed before collector.
 * @param now Absolute monotonous milliseconds SDL.
 * @param deadline Optional minimum absolute timeout; idle does not change it.
 * @param pause A non-zero value preserves the current phase and deactivates the activity immediately.
 * @return Returns nothing; SDL timer/thread is not created, phase is paused.
 */
void tkui_sdl_app_progress_frame(tkui_widget *node, uint64_t now, uint64_t *deadline, int pause);

#ifdef __cplusplus
}
#endif
#endif
