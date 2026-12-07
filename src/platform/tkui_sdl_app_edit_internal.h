/** @file tkui_sdl_app_edit_internal.h @brief Owner resources of public SDL EditLine. */
#ifndef TACTIK_PLATFORM_TKUI_SDL_APP_EDIT_INTERNAL_H
#define TACTIK_PLATFORM_TKUI_SDL_APP_EDIT_INTERNAL_H
#include "tkui_sdl_app_text_internal.h"
#include "tkui_sdl_edit_control.h"
#include <tactik/core/tkui_combo_search.h>
#include <tactik/tkui_code_editor.h>
#ifdef __cplusplus
extern "C"
{
#endif

/**
 * @brief Calls public validation, temporarily allowing callback reentry.
 * @param context Live editor under dispatch guard, not NULL.
 * @return The result of validation; SDK guard is restored after callback.
 */
tkui_status tkui_sdl_app_edit_validate(void *context);

/**
 * @brief Specifies the button of the compound text field for mouse input and selecting the cursor type.
 * @param widget A live placed field, not NULL.
 * @param window Owner window with actual size, not NULL.
 * @param x The horizontal coordinate in units of the SDL window.
 * @param y Vertical coordinate in units of the SDL window.
 * @return 0 for ComboBox arrow or NumberBox decrease, 1 for increase, otherwise -1.
 */
int tkui_sdl_app_edit_button_at(tkui_widget *widget, tkui_window *window, float x, float y);

/** @brief The window is borrowed; model/font/controller/path belong to the UI thread set. */
typedef struct tkui_sdl_app_edit
{
    tkui_text_font_cache *cache; /**< Borrowing app cache before removing set of resources. */
    tkui_edit_model *model;
    tkui_text_font *font, *pending_font;
    tkui_sdl_edit_control *control;
    tkui_code_binding *command_keys; /**< Custom editor panel combinations. */
    size_t command_key_count;
    char *path;
    int face;
    tkui_text_font *measured_font;
    uint64_t measured_revision;
    int measured_password, caret_visible, focused;
    tkui_text_metrics metrics;
    /* Search does not change the read-only editor; the composition keeps the navigation to the IME. */
    tkui_combo_search combo_search;
    int combo_composing, combo_arrow_pressed;
    /* The custom committed free text to cancel the draft; NULL means empty. */
    char *combo_committed;
    /* The revision and byte boundaries protect against undoing only the current appended queue. */
    uint64_t combo_completion_revision;
    size_t combo_completion_start, combo_completion_end;
} tkui_sdl_app_edit;

/**
 * @brief Creates the UTF-8 model, font, and inactive controller before publishing EditLine to the tree.
 * @param cache Borrowed cache of one UI thread or NULL; lives until destroy result.
 * @param window Borrowed live SDL window UI thread before destroy set; not NULL.
 * @param text Copyable single-line UTF-8 with zero up to 65536 bytes; not NULL.
 * @param theme Borrowed valid topic; not NULL.
 * @param style Borrowed valid style or NULL for inheriting the theme.
 * @param scale Positive content scale; physical em 1..512 px.
 * @param high_contrast A non-zero value disables custom glyph colors.
 * @param path Borrowing UTF-8 file up to 131072 bytes or NULL for directory; is being copied.
 * @param face TTC index 0..65535; without path equals 0.
 * @param result Required output pointer. Receives an owned object on success or NULL on error.
 * @return OK or model/font/controller/memory error; window input is not activated.
 */
tkui_status tkui_sdl_app_edit_create(tkui_text_font_cache *cache,
                                     tkui_sdl_window *window,
                                     const char *text,
                                     const tkui_theme *theme,
                                     const tkui_style *style,
                                     float scale,
                                     int high_contrast,
                                     const char *path,
                                     int face,
                                     tkui_sdl_app_edit **result);
/**
 * @brief Stops the controller and releases the set until the borrowed window is removed.
 * @param edit The UI thread set to pass or NULL; no active operations.
 * @return OK or stream error/session stop; if error, the current set is saved without pending.
 */
tkui_status tkui_sdl_app_edit_destroy(tkui_sdl_app_edit *edit);
/**
 * @brief Prepares a new font/controller view, keeping the model/undo/preedit and the old drawing.
 * @param edit Changeable prepared set without pending; not NULL, projection is negotiated before stage.
 * @param theme Borrowed new valid topic; not NULL.
 * @param style Borrowed new valid style or NULL.
 * @param scale Positive content scale; physical em 1..512 px.
 * @param high_contrast A non-zero value disables custom glyph colors.
 * @return OK or error; current resources are retained, the previous SDK area is negotiated to stage.
 * @note Before commit/discard model/IME/focus/placeholder are not changed; handle is not called.
 */
tkui_status tkui_sdl_app_edit_stage(tkui_sdl_app_edit *edit,
                                    const tkui_theme *theme,
                                    const tkui_style *style,
                                    float scale,
                                    int high_contrast);
/**
 * @brief Prepares the final geometry of the current or staged controller after the layout tree.
 * @param edit Borrowed live set of UI thread; not NULL.
 * @param bounds Borrowed ordered physical bounds of the component; not NULL.
 * @param padding_x Non-negative horizontal indentation in pixels.
 * @param padding_y A non-negative vertical offset in pixels.
 * @param alignment LEFT/CENTER/RIGHT.
 * @param caret_width The width of the cart is 1..32767 physical pixels.
 * @return OK or error; pending prepare does not change the SDK area, current synchronizes it.
 */
tkui_status tkui_sdl_app_edit_prepare(tkui_sdl_app_edit *edit,
                                      const tkui_core_rect *bounds,
                                      int padding_x,
                                      int padding_y,
                                      tkui_text_alignment alignment,
                                      int caret_width);
/**
 * @brief Publishes staged resources without allocations and releases the old font after view.
 * @param edit A changeable UI thread set or NULL; no active operations.
 * @return Returns nothing; the usual prepare is required until the next input/draw for the SDK area.
 */
void tkui_sdl_app_edit_commit(tkui_sdl_app_edit *edit);
/**
 * @brief Discards the staged view/font without changing the model and current drawing.
 * @param edit A changeable UI thread set or NULL; no active operations.
 * @return Returns nothing; current resources and SDK area are preserved.
 */
void tkui_sdl_app_edit_discard(tkui_sdl_app_edit *edit);
/**
 * @brief Measures the value of either the password-mask of the current/pending font with the text generation cache.
 * @param edit A live UI thread set that can be changed; not NULL.
 * @param result Requires physical metrics to be output without indentation; saved on error.
 * @return OK or text/memory/stream error; model, selection and controller remain unchanged.
 */
tkui_status tkui_sdl_app_edit_measure(tkui_sdl_app_edit *edit, tkui_text_metrics *result);
#ifdef __cplusplus
}
#endif
#endif
