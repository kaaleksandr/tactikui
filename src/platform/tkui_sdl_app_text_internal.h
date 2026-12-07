/** @file tkui_sdl_app_text_internal.h @brief Text resources of the public SDL backend. */
#ifndef TACTIK_PLATFORM_TKUI_SDL_APP_TEXT_INTERNAL_H
#define TACTIK_PLATFORM_TKUI_SDL_APP_TEXT_INTERNAL_H
#include "tkui_text_internal.h"
#include "tkui_label_view.h"
#include <tactik/tui.h>
#ifdef __cplusplus
extern "C"
{
#endif
/** @brief Owner Label; pending resources are published only after successful preparation of the tree. */
typedef struct tkui_sdl_app_label
{
    struct tkui_sdl_label *control;
    tkui_label_model *model;
    tkui_text_font *font, *pending_font;
    tkui_text_font_cache *cache; /**< Borrowed cache app; font holds snapshot. */
    tkui_label_view *view, *pending_view;
    char *path;
    int face;
    tkui_text_font *measured_font;
    uint64_t measured_revision;
    int natural_width;
    int changing_text; /**< The model and drawing are held by an external call to change the text. */
} tkui_sdl_app_label;

/**
 * @brief Publishes all pending text/layout of the window or restores the previous finished drawing.
 * @param window Live UI thread root with update_depth=0; not NULL, under lifetime and SDK guard caller.
 * @return OK or error; the caller temporarily publishes the candidate model/property and
 * recalls it on failure. Geometry and committed text resources are preserved without
 * reallocations.
 */
tkui_status tkui_sdl_app_text_relayout_atomic(struct tkui_widget *window);

/**
 * @brief Publishes the geometry of the branch and when its natural measure changes, extends the work to the window.
 * @param window Borrowing UI thread window outside the package, under lifetime/SDK guard, not NULL.
 * @param root The borrowed placed node of this window or the window itself is not NULL.
 * @param dirty Optional exit of the physical boundaries of the updated area on success.
 * @return OK or error with old resources and boundaries.
 */
tkui_status tkui_sdl_app_text_relayout_region(tkui_window *window,
                                              tkui_widget *root,
                                              tkui_core_rect *dirty);

/**
 * @brief Prepares the Label text within its current boundaries.
 * @param window Borrowed live window with current zoom, not NULL.
 * @param node Borrowed hosted caption with live resources, not NULL.
 * @return OK or error in preparing text or memory allocation.
 */
tkui_status tkui_sdl_app_text_prepare_label(tkui_window *window, tkui_widget *node);

/**
 * @brief Confirmates the result text with the public status.
 * @param status The result of a text operation.
 * @return OK or ARGUMENT/MEMORY/IO/FORMAT/PLATFORM; LIMIT is considered FORMAT.
 */
tkui_status tkui_sdl_app_text_status(tkui_text_status status);
/**
 * @brief Creates a physical font from a theme/style and an optional explicit local file.
 * @param cache Borrowed cache of one UI thread or NULL; lives until destroy result.
 * @param theme Borrowing valid topic, including family; not NULL.
 * @param style Borrowed valid style is either NULL; an empty override name inherits the theme.
 * @param scale Positive end content display scale window; em rounded to 1..512 px.
 * @param high_contrast A non-zero value disables custom glyph colors for the general HC renderer.
 * @param path Borrowed UTF-8 path or NULL for system directory; explicit file has priority.
 * @param face TTC index 0..65535 for explicit file; must be 0 if path=NULL.
 * @param result Required possessive output; NULL on error, destroy via tkui_text_font_destroy.
 * @return OK or ARGUMENT/MEMORY/IO/FORMAT/PLATFORM/UNSUPPORTED; without path directory is required.
 * @note Sequential call outside the active layout; underline/strikeout draws the general text
 * renderer. Synthetic renderings are not created; system resolver is connected only if a
 * directory is available.
 */
tkui_status tkui_sdl_app_font_open(tkui_text_font_cache *cache,
                                   const tkui_theme *theme,
                                   const tkui_style *style,
                                   float scale,
                                   int high_contrast,
                                   const char *path,
                                   int face,
                                   tkui_text_font **result);

/**
 * @brief Creates the model, physical font and CPU view of a plain non-selectable label.
 * @param cache Borrowed cache of one UI thread or NULL; lives until destroy result.
 * @param text Borrowed UTF-8 with zero up to 65536 bytes; not NULL, copied by model.
 * @param theme Borrowed valid topic; not NULL.
 * @param style Borrowed valid style or NULL.
 * @param scale Positive content scale; total em 1..512 px.
 * @param high_contrast A non-zero value disables custom glyph colors.
 * @param path Borrowed UTF-8 file or NULL for directory; copied on success.
 * @param face TTC index 0..65535; without path equals 0.
 * @param result Mandatory possessive output; NULL on failure, release via label_destroy.
 * @return OK or model/font/memory error; partially created resources are released.
 */
tkui_status tkui_sdl_app_label_create(tkui_text_font_cache *cache,
                                      const char *text,
                                      const tkui_theme *theme,
                                      const tkui_style *style,
                                      float scale,
                                      int high_contrast,
                                      const char *path,
                                      int face,
                                      tkui_sdl_app_label **result);
/**
 * @brief Releases the Label's reserved and current resources without calling the OS window.
 * @param label The passed owner object is either NULL; no active calls.
 * @return Returns nothing; model, font, view, and path become invalid.
 */
void tkui_sdl_app_label_destroy(tkui_sdl_app_label *label);
/**
 * @brief Prepares a new font/view with the same model, keeping the current drawing until commit.
 * @param label Borrowed variable Label without previous pending; not NULL.
 * @param theme Borrowed new valid topic; not NULL.
 * @param style Borrowed new valid style or NULL.
 * @param scale New positive content scale; physical em 1..512 px.
 * @param high_contrast A non-zero value disables colored glyphs.
 * @return OK or preparation error; current resources/model are saved on failure.
 */
tkui_status tkui_sdl_app_label_stage(tkui_sdl_app_label *label,
                                     const tkui_theme *theme,
                                     const tkui_style *style,
                                     float scale,
                                     int high_contrast);
/**
 * @brief Publishes the prepared font/view after successful measurement and prepare.
 * @param label A changeable live Label; not NULL, no pending is allowed.
 * @return Returns nothing; the previous font/view is released, the model/selection is preserved.
 */
void tkui_sdl_app_label_commit(tkui_sdl_app_label *label);
/**
 * @brief Recalls pending resources after an error without changing the current model/drawing.
 * @param label A changeable Label or NULL; no pending is allowed.
 * @return Returns nothing; the next measurement uses the previous font.
 */
void tkui_sdl_app_label_discard(tkui_sdl_app_label *label);
/**
 * @brief Measures the Label content without padding, using pending font/view when preparing the theme.
 * @param label A changeable Label; not NULL.
 * @param width The internal width of the height-pass; non-negative, ignored for width.
 * @param vertical Zero for natural width, one for Unicode wrap height.
 * @param alignment LEFT/CENTER/RIGHT; the same value applies to the final prepare.
 * @param extent Required output size without padding; saved on error.
 * @return OK or shaping/memory error; model and current resources are not replaced.
 */
tkui_status tkui_sdl_app_label_measure(
    tkui_sdl_app_label *label, int width, int vertical, tkui_text_alignment alignment, int *extent);
#ifdef __cplusplus
}
#endif
#endif
