/** @file tkui_code_view.h @brief Prepared frame of multiline editor. */
#ifndef TACTIK_PLATFORM_TKUI_CODE_VIEW_H
#define TACTIK_PLATFORM_TKUI_CODE_VIEW_H

#include "tkui_text.h"
#include <tactik/tkui_code_document.h>
#include <tactik/tkui_code_view.h>

#ifdef __cplusplus
extern "C"
{
#endif

/** @brief A snapshot of only visible text fragments with common input and rendering geometry. */
typedef struct tkui_code_view tkui_code_view;

/** @brief The prepare input; all pointers are borrowed only for the duration of the call. */
typedef struct tkui_code_view_options
{
    const tkui_code_document *document;
    const char *preedit;      /**< Borrowed UTF-8 IME composition from the main cart or NULL. */
    tkui_text_font *fonts[4]; /**< Normal, bold, italic and bold italic faces. */
    const tkui_theme *theme;
    const tkui_style *style;
    const tkui_code_theme *palette;
    tkui_core_rect bounds;
    float scale;
    int high_contrast, enabled, focused, show_whitespace, show_guides, tab_width;
    int overwrite; /**< Shows the underlined substitution mode cart. */
    size_t first_line, first_column;
    const tkui_code_span *spans;
    size_t span_count;
    const tkui_code_annotation *annotations;
    size_t annotation_count;
    const tkui_code_token_style_entry *token_styles; /**< Sorted by kind, no duplicates. */
    size_t token_style_count;
} tkui_code_view_options;

/**
 * @brief Finds the pair ()/[]/{} next to the cart, excluding the STRING and COMMENT tokens.
 * @param options Borrowing document, tokens and base categories, not NULL.
 * @param caret Position in UTF-8 bytes; right parenthesis takes precedence over left parenthesis.
 * @param first Lower limit of search, no more last.
 * @param last Excluded upper limit of search, no longer than the length of the document.
 * @param budget The maximum size in bytes; SIZE_MAX allows the full range.
 * @param pair Requires two byte offsets; if not both equal SIZE_MAX.
 * @return 1 if a pair is present, otherwise 0; no memory is allocated, no document is changed.
 */
int tkui_code_view_match_bracket(const tkui_code_view_options *options,
                                 size_t caret,
                                 size_t first,
                                 size_t last,
                                 size_t budget,
                                 size_t pair[2]);

/**
 * @brief Creates an empty drawing list for the visible area of the editor.
 * @param result Exit of ownership; not NULL, reset on error.
 * @return OK, ARGUMENT or MEMORY.
 */
tkui_status tkui_code_view_create(tkui_code_view **result);
/**
 * @brief Releases the frame and its layouts.
 * @param view The transmitted frame is either NULL.
 * @return Returns nothing; the fonts and the document are owned by the owner.
 */
void tkui_code_view_destroy(tkui_code_view *view);
/**
 * @brief Creates a new drawing list with visibility, fonts and annotations.
 * @param view Changeable owner of snapshot; not NULL.
 * @param options Borrowed set of parameters; document, theme, and main font are required.
 * @return OK or format, argument, or memory error; if error, the previous frame is available.
 */
tkui_status tkui_code_view_prepare(tkui_code_view *view, const tkui_code_view_options *options);

/**
 * @brief Changes the phase of the cart without re-processing text and selections.
 * @param view Prepared frame, not NULL; belongs to UI thread.
 * @param visible A non-zero value shows the carts at the available frame focus.
 * @return Returns nothing; the input geometry and IME are preserved.
 */
void tkui_code_view_set_caret_visible(tkui_code_view *view, int visible);

/** @brief A form or layout reproduction operation from a fixed list of commands. */
typedef enum tkui_code_draw_kind
{
    TKUI_CODE_DRAW_FILL,
    TKUI_CODE_DRAW_BOX,
    TKUI_CODE_DRAW_CIRCLE,
    TKUI_CODE_DRAW_TEXT,
    TKUI_CODE_DRAW_FOCUS
} tkui_code_draw_kind;

/**
 * @brief Borrowed command; the clip and bounds fields are set in physical pixels. For TEXT the
 * upper left corner bounds sets the origin of the layout. BOX and FOCUS use the corner radius.
 * FOCUS uses fill as the underlying RGB color and borrows focus_theme during the callback.
 */
typedef struct tkui_code_draw_command
{
    tkui_code_draw_kind kind;
    tkui_core_rect clip, bounds;
    uint32_t fill, border;
    int radius;
    const tkui_text_layout *layout;
    const tkui_theme *focus_theme;
    float focus_scale; /**< Physical pixels per DIP for a FOCUS command. */
} tkui_code_draw_command;

/**
 * @brief Accepts the prepared command of any graphical backend.
 * @param context Borrowed backend context or NULL according to owner contract.
 * @param command A non-changeable command, only active during call; not NULL.
 * @return Returns nothing; commands are executed sequentially within the clip.
 */
typedef void (*tkui_code_render_fn)(void *context, const tkui_code_draw_command *command);

/**
 * @brief Renders the visible part of the command list through a custom renderer.
 * @param view Prepared non-changeable frame, not NULL; retained until return.
 * @param clip Borrowed ordered dirty clip in physical pixels, not NULL.
 * @param render Callback to the graphical backend, not NULL; does not change the source frame.
 * @param context Borrowing argument render or NULL.
 * @return OK or ARGUMENT. No command allocates memory.
 */
tkui_status tkui_code_view_render(const tkui_code_view *view,
                                  const tkui_core_rect *clip,
                                  tkui_code_render_fn render,
                                  void *context);
/**
 * @brief Reproduces the prepared geometry in the dirty clip without memory allocations.
 * @param view Prepared borrowed snapshot; not NULL.
 * @param surface A common framebuffer that can be changed; not NULL.
 * @return OK or ARGUMENT for incorrect surface.
 */
tkui_status tkui_code_view_draw(const tkui_code_view *view, tkui_raster_surface *surface);
/**
 * @brief Finds the nearest grapheme boundary and the left field area in the finished frame.
 * @param view Borrowed frame; not NULL.
 * @param x The horizontal coordinate of the framebuffer in pixels.
 * @param y The vertical coordinate of the framebuffer in pixels.
 * @param line Mandatory output of the document line number from zero.
 * @param byte Required output of UTF-8 byte position in the document.
 * @param gutter Required output tkui_code_gutter.
 * @param character Optional output of the beginning of the grapheme under the pointer, SIZE_MAX outside the text.
 * @return 1 for success, 0 for empty frame or argument error.
 */
int tkui_code_view_hit(const tkui_code_view *view,
                       int x,
                       int y,
                       size_t *line,
                       size_t *byte,
                       int *gutter,
                       size_t *character);
/**
 * @brief Returns the position for an IME, tooltip, or autocomplete list.
 * @param view Borrowed frame; not NULL.
 * @param byte The grapheme boundary in UTF-8 bytes of the current frame.
 * @param result Required carriage output in physical framebuffer pixels.
 * @return 1 if visible position, otherwise 0 without change in result.
 */
int tkui_code_view_anchor(const tkui_code_view *view, size_t byte, tkui_core_rect *result);
/**
 * @brief Estimates the number of full lines for page scrolling.
 * @param view The prepared frame is either NULL.
 * @return Frame capacity in standard lines, not less than one.
 */
size_t tkui_code_view_rows(const tkui_code_view *view);
/**
 * @brief Estimates the available width in the columns of the main font.
 * @param view The prepared frame is either NULL.
 * @return Frame capacity in medium-width characters, not less than one.
 */
size_t tkui_code_view_columns(const tkui_code_view *view);

#ifdef __cplusplus
}
#endif
#endif
