/** @file tkui_sdl_app_breadcrumb_internal.h @brief Public path string resources and transactions. */
#ifndef TACTIK_SDL_APP_BREADCRUMB_INTERNAL_H
#define TACTIK_SDL_APP_BREADCRUMB_INTERNAL_H
#include "tkui_sdl_app_internal.h"
#ifdef TACTIK_SDL_APP_TEXT
#include "tkui_sdl_breadcrumb_view.h"

/** @brief Single model path and independent committed/pending snapshots. */
typedef struct tkui_sdl_app_breadcrumb
{
    tkui_combo_model model;
    tkui_sdl_breadcrumb_view *view, *pending;
    tkui_theme theme;
    tkui_style style;
    float scale;
    int high_contrast, staged, current;
    int hover, pressed, key_pressed, motion_active;
    uint64_t input_serial, menu_revision;
    tkui_widget_id menu_id;
} tkui_sdl_app_breadcrumb;

/**
 * @brief Releases the model and images without referring to data.
 * @param resource Ownership to be transferred or NULL.
 * @return Returns nothing; the resource becomes invalid.
 */
void tkui_sdl_app_breadcrumb_destroy(tkui_sdl_app_breadcrumb *resource);
/**
 * @brief Prepares the independent candidate for the general commit window.
 * @param node A live path string, not NULL; no resources are allowed at creation.
 * @param theme Borrowed resolved topic, not NULL.
 * @param scale The window scale (0.512].
 * @param high_contrast A non-zero value selects system colors.
 * @return OK or error; committed is saved on failure.
 */
tkui_status tkui_sdl_app_breadcrumb_stage(tkui_widget *node,
                                          const tkui_theme *theme,
                                          float scale,
                                          int high_contrast);
/**
 * @brief Match the image with the published layout geometry.
 * @param window Live UI thread window, not NULL.
 * @param node The placed path string with resources, not NULL.
 * @return OK or error; the old snapshot is saved on failure.
 */
tkui_status tkui_sdl_app_breadcrumb_prepare(tkui_window *window, tkui_widget *node);
/**
 * @brief Publish or discard the prepared snapshot.
 * @param node A held host, not NULL; no resources allowed.
 * @param commit A non-zero value publishes a candidate.
 * @return Returns nothing; no allocations or events.
 */
void tkui_sdl_app_breadcrumb_finish(tkui_widget *node, int commit);
/**
 * @brief Reads the natural size of the prepared image.
 * @param node A live path string with resources, not NULL.
 * @param width Available width or -1; not used.
 * @param vertical A non-zero value selects the height.
 * @param extent Required output physical size with overall layout limit.
 * @param context Unused. May be NULL.
 * @return OK or metric error; no state changes.
 */
tkui_status tkui_sdl_app_breadcrumb_measure(
    const tkui_widget *node, int width, int vertical, int *extent, void *context);
/**
 * @brief Discards the unfinished gesture without a selection event.
 * @param node A live or deferred path string under the lifetime guard, not NULL.
 * @return Returns nothing; releases the capture belonging to the host.
 */
void tkui_sdl_app_breadcrumb_cancel(tkui_widget *node);
/**
 * @brief Conciliates channel points and the nearest awakening of the common runner.
 * @param node The retained UI thread path string, not NULL.
 * @param now SDL monotonous milliseconds.
 * @param deadline Optional entry/exit of the nearest time; UINT64_MAX without time.
 * @param reset A non-zero value immediately ends transitions and gestures.
 * @return 1 for active transitions, otherwise 0; no events and allocations.
 */
int tkui_sdl_app_breadcrumb_motion(tkui_widget *node, uint64_t now, uint64_t *deadline, int reset);
/**
 * @brief Performs mouse and keyboard paths under the lifetime guard router.
 * @param node A live path string, not NULL.
 * @param notice The type of notification router.
 * @param event Borrowed snapshot or NULL outside EVENT.
 * @param window Live window router, not NULL; gets input_status.
 * @return 1 for processed input, otherwise 0; callback can close the window.
 */
int tkui_sdl_app_breadcrumb_notify(tkui_widget *node,
                                   tkui_sdl_input_notice notice,
                                   const tkui_sdl_event *event,
                                   tkui_window *window);
#endif
#endif
