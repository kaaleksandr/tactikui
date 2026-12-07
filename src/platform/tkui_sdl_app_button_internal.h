/** @file tkui_sdl_app_button_internal.h @brief Ownership of text and deadline of public SDL buttons. */
#ifndef TACTIK_PLATFORM_TKUI_SDL_APP_BUTTON_INTERNAL_H
#define TACTIK_PLATFORM_TKUI_SDL_APP_BUTTON_INTERNAL_H
#include "tkui_caption_view.h"
#include "tkui_text_internal.h"
#include "tkui_sdl.h"
#include <tactik/core/tkui_button_content.h>
#include <tactik/core/tkui_choice_visual.h>
#include <tactik/core/tkui_toggle_visual.h>
#include <tactik/core/tkui_rating_visual.h>
#ifdef __cplusplus
extern "C"
{
#endif

/** @brief The button owns model/font/view; pending font/view/layout are confirmed together. */
typedef struct tkui_sdl_app_button
{
    tkui_label_model *model;
    tkui_text_font *font, *pending_font;
    tkui_text_font_cache *cache; /**< Borrowed cache app; ready fonts keep it. */
    tkui_caption_view *view, *pending_view;
    char *path;
    int face, hyperlink;
    /* Split areas hold the original part until the pointer is released. */
    int hover_part, pressed_part;
    tkui_motion_channel menu_hover_motion, menu_press_motion;
    /* Resource retention belongs to the backend: absolute time SDL, no timer/thread objects. */
    uint64_t repeat_at, repeat_generation;
    int repeat_active, repeat_waiting;
    /* PBGRA is stored in the common state.picture; layout is committed with font/view. */
    tkui_button_content_placement image_layout, pending_image_layout;
    /* Checkbox/Radio use the same font/caption transactions, but their own geometry. */
    tkui_choice_placement choice_layout, pending_choice_layout;
    /* Rating uses the same atomic pair of caption and font. */
    tkui_rating_placement rating_layout, pending_rating_layout;
    /* Only ToggleSwitch has two additional Off/On captions; there are no ownership loops. */
    struct tkui_sdl_app_button *toggle_content[2];
    tkui_toggle_layout_input toggle_input, pending_toggle_input;
} tkui_sdl_app_button;

struct tkui_widget;

/**
 * @brief Performs the basic button action for the general router and the Toolbar menu.
 * @param node A live button available under dispatch_depth, not NULL; may be overflow-hidden.
 * @return Does not return anything; CHANGE/CLICK uses the normal mechanism and allows deletion.
 */
void tkui_sdl_app_button_invoke(struct tkui_widget *node);

/**
 * @brief Measures the header and both state captions, reserving the size regardless of the choice.
 * @param widget Live ToggleSwitch with resources; not NULL, borrowed.
 * @param width The internal width is either -1; the single-line metric is independent of it.
 * @param vertical Zero for width, one for height.
 * @param extent Required output of physical pixels without external padding.
 * @param context The custom caption entry of the widget; not NULL, ownership is retained.
 * @return OK or text error; current geometry remains unchanged.
 */
tkui_status tkui_sdl_app_toggle_measure(
    const struct tkui_widget *widget, int width, int vertical, int *extent, void *context);

/**
 * @brief Prepares the header and both state captions for the current or pending geometry.
 * @param window Live window scale; not NULL, borrowed.
 * @param node The placed ToggleSwitch of this window; not NULL, borrowed.
 * @return OK or error without publishing new geometry; caller completes transaction.
 */
tkui_status tkui_sdl_app_toggle_prepare(struct tkui_widget *window, struct tkui_widget *node);

/**
 * @brief Draws ToggleSwitch with common geometry/palette and prepared caption view.
 * @param surface Framebuffer from component clip/ancestors/dirty; not NULL, borrowed.
 * @param window Live frame window; not NULL, borrowed from SDK guard.
 * @param node Hosted ToggleSwitch with committed resources; not NULL, borrowed.
 * @param background Actual background of parent in RGB, system in HC.
 * @param now The monotonous milliseconds of a frame by module 2^32.
 * @return SDL_OK or PLATFORM when ready resources are broken; callbacks are not called.
 */
tkui_sdl_status tkui_sdl_app_toggle_draw(tkui_raster_surface *surface,
                                         struct tkui_widget *window,
                                         struct tkui_widget *node,
                                         tkui_color background,
                                         uint32_t now);

/**
 * @brief Creates UTF-8 model and font/view without OS window, input, and user events.
 * @param cache Borrowed cache of one UI thread or NULL; lives until destroy result.
 * @param text Copyable valid UTF-8 up to 65536 bytes; not NULL.
 * @param theme Borrowed valid resolved topic; not NULL.
 * @param style Borrowed valid style or NULL for theme settings.
 * @param scale Positive end content scale window; em is limited to 1..512 px.
 * @param high_contrast A non-zero value disables custom glyph colors.
 * @param path Borrowed explicit UTF-8 file up to 131072 bytes or NULL for directory; copied.
 * @param face TTC index 0..65535; if path=NULL it should be 0.
 * @param hyperlink A non-zero value adds default underline if there is no explicit override.
 * @param result Required possessive output; NULL on error, button_destroy required.
 * @return OK or model/font/memory error; partial resources are released.
 */
tkui_status tkui_sdl_app_button_create(tkui_text_font_cache *cache,
                                       const char *text,
                                       const tkui_theme *theme,
                                       const tkui_style *style,
                                       float scale,
                                       int high_contrast,
                                       const char *path,
                                       int face,
                                       int hyperlink,
                                       tkui_sdl_app_button **result);

/**
 * @brief Removes text resources without calling the window system.
 * @param button The transferred ownership is either NULL; after returning the pointer is invalid.
 * @return Returns nothing; views are released to their borrowed font/model.
 */
void tkui_sdl_app_button_destroy(tkui_sdl_app_button *button);

/**
 * @brief Prepares a new font/view pair without changing committed resources and UTF-8 model.
 * @param button A borrowed Button without a pending pair; not NULL.
 * @param theme Borrowed valid resolved topic; not NULL.
 * @param style Borrowed valid style or NULL.
 * @param scale Positive final content scale; em 1..512 px.
 * @param high_contrast A non-zero value disables custom glyph colors.
 * @return OK or error; the previous model/font/view is retained on failure.
 */
tkui_status tkui_sdl_app_button_stage(tkui_sdl_app_button *button,
                                      const tkui_theme *theme,
                                      const tkui_style *style,
                                      float scale,
                                      int high_contrast);

/**
 * @brief Publishes prepared font/view without allocations and events.
 * @param button Borrowing owner or NULL; no pending is allowed.
 * @return Returns nothing; the previous pair is released after the tree is successfully prepared.
 */
void tkui_sdl_app_button_commit(tkui_sdl_app_button *button);

/**
 * @brief Discards the uncommitted pair, keeping the committed font/view/model.
 * @param button Borrowing owner or NULL.
 * @return Returns nothing; pending pointers are cleared, no system resources.
 */
void tkui_sdl_app_button_discard(tkui_sdl_app_button *button);

#ifdef __cplusplus
}
#endif
#endif
