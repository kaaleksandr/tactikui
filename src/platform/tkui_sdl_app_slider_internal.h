/** @file tkui_sdl_app_slider_internal.h @brief Resources and internal operations of the public SDL Slider. */
#ifndef TACTIK_PLATFORM_SDL_APP_SLIDER_INTERNAL_H
#define TACTIK_PLATFORM_SDL_APP_SLIDER_INTERNAL_H
#include "tkui_sdl_app_internal.h"
#include "tkui_slider_view.h"

/** @brief Paired font/views are published together; UTF-8 ticks belong to the common widget state. */
typedef struct tkui_sdl_app_slider
{
    tkui_text_font *font, *pending_font;
    tkui_slider_view *view, *pending_view;
    char *path;
} tkui_sdl_app_slider;

/**
 * @brief Prepares the new Slider resource before publishing it in the tree.
 * @param node New UI thread Slider; not NULL, owns the resource even in partial failure.
 * @param scale Positive content scale window, physical em 1..512 px.
 * @return OK or error; factory cleanup releases partial resource through destroy.
 */
tkui_status tkui_sdl_app_slider_create(tkui_widget *node, float scale);
/**
 * @brief Removes views up to the fonts they borrow.
 * @param slider Ownership to be transferred or NULL.
 * @return Nothing is returned; callbacks and SDL operations are not available.
 */
void tkui_sdl_app_slider_destroy(tkui_sdl_app_slider *slider);
/**
 * @brief Prepares independent font/views for test layout of the tree.
 * @param node Live Slider UI thread; not NULL, under SDK/lifetime guard.
 * @param theme Borrowed resolved topic; not NULL.
 * @param style Borrowing valid style; not NULL.
 * @param scale Positive content scale, em 1..512 px.
 * @param high_contrast A non-zero value disables colored glyphs.
 * @return OK or error without changing committed font/view; the previous pending is removed.
 */
tkui_status tkui_sdl_app_slider_stage(tkui_widget *node,
                                      const tkui_theme *theme,
                                      const tkui_style *style,
                                      float scale,
                                      int high_contrast);
/**
 * @brief Publishes or discards a pair of pending resources.
 * @param node A live node with or without a Slider resource; not NULL.
 * @param commit A non-zero value confirms successful layout, a zero cancels.
 * @return Returns nothing; the overall model and properties are unchanged.
 */
void tkui_sdl_app_slider_finish(tkui_widget *node, int commit);
/**
 * @brief Collects a physical layout with all metrics of the selected current/pending view.
 * @param window Borrowed scale owner; not NULL.
 * @param node Borrowed Slider; not NULL, belongs to window.
 * @param pending A non-zero value allows pending metrics in the test layout.
 * @param input Obligation to release borrowed image without ownership.
 * @return Returns nothing; the measured caches and state are unchanged.
 */
void tkui_sdl_app_slider_layout_input(const tkui_window *window,
                                      const tkui_widget *node,
                                      int pending,
                                      tkui_slider_layout_input *input);
/**
 * @brief Measures the natural slider without external padding added by the general layout.
 * @param node Live Slider UI thread; not NULL.
 * @param width The internal available width is either -1; natural metrics are not dependent on it.
 * @param vertical Zero measures width, one measures height.
 * @param extent Required output of physical pixels without padding.
 * @param context Unused. May be NULL.
 * @return OK or geometry error; no changes to state or resources.
 */
tkui_status tkui_sdl_app_slider_measure(
    const tkui_widget *node, int width, int vertical, int *extent, void *context);
/**
 * @brief Prepares current/pending captions of the resource after placement.
 * @param window Borrowing live owner; not NULL.
 * @param node The placed Slider of this window; not NULL.
 * @return OK or error with saving previously prepared captions.
 */
tkui_status tkui_sdl_app_slider_prepare(tkui_window *window, tkui_widget *node);
/**
 * @brief Publishes test properties with atomic layout or staging inside the update package.
 * @param node A live Slider with temporary candidate properties; not NULL, under SDK/lifetime guard.
 * @return OK or error; the caller must restore its properties/model on failure.
 */
tkui_status tkui_sdl_app_slider_publish(tkui_widget *node);
/**
 * @brief Silently changes the numeric range/value with atomic caption replacement when changing range.
 * @param node Verified live slider UI thread; not NULL.
 * @param minimum Lower inclusion limit int
 * @param maximum Upper inclusive limit int, not less than minimum.
 * @param value An arbitrary int value, limited by a range.
 * @param range_only A non-zero value preserves/limits the preview of the active drag; zero
 * corresponds to set_value and resets the preview to the accepted value.
 * @return OK or error with previous numerical properties and drawing; CHANGE is missing.
 */
tkui_status tkui_sdl_app_slider_set_numeric(
    tkui_widget *node, int minimum, int maximum, int value, int range_only);
/**
 * @brief Draws Slider with common geometry, palette, shapes and prepared UTF-8 captions.
 * @param surface Borrowed framebuffer from clip; not NULL.
 * @param window Borrowed owner with current scale and router; not NULL.
 * @param node Placed Slider; not NULL, resources held by caller.
 * @param background The actual RGB background of the element.
 * @param now Monotonic milliseconds modulo 2^32 for visual transitions.
 * @return SDL_OK or PLATFORM; no allocations or public events.
 */
tkui_sdl_status tkui_sdl_app_slider_draw(tkui_raster_surface *surface,
                                         tkui_window *window,
                                         tkui_widget *node,
                                         tkui_color background,
                                         uint32_t now);
/**
 * @brief Processes its own numeric input over the common router.
 * @param node Borrowed Slider under router lifetime guard; not NULL.
 * @param notice Notification to the router.
 * @param event Borrowed snapshot or NULL outside of raw event.
 * @param window Borrowed owner router; not NULL.
 * @return A non-zero value absorbs the raw command; callback can change/delete the tree.
 */
int tkui_sdl_app_slider_notify(tkui_widget *node,
                               tkui_sdl_input_notice notice,
                               const tkui_sdl_event *event,
                               tkui_window *window);
#endif
