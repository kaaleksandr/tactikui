/** @file tkui_sdl_code_editor.h @brief The state of the source code editor SDL controller. */
#ifndef TACTIK_SDL_CODE_EDITOR_H
#define TACTIK_SDL_CODE_EDITOR_H
#ifdef TACTIK_SDL_APP_TEXT
#include "tkui_sdl_app_internal.h"
#include "tkui_code_view.h"
#include "tkui_sdl_edit_session.h"
#include "../core/tkui_caret.h"
#include <tactik/tkui_code_editor.h>

/** @brief One UI thread owns the document, viewport, extension copies, and fonts. */
typedef struct tkui_sdl_code_editor
{
    tkui_code_document *document;
    tkui_code_view *view;
    tkui_code_syntax *syntax;
    tkui_text_font *fonts[4], *pending_fonts[4];
    tkui_theme pending_theme;
    float pending_scale;
    int pending_contrast;
    tkui_theme theme;
    tkui_style style, pending_style;
    tkui_core_rect bounds;
    tkui_code_theme palette;
    tkui_code_token_style_entry *token_styles;
    size_t token_style_count;
    tkui_code_annotation *annotations;
    tkui_code_diagnostic *diagnostics;
    tkui_code_annotation
        *draw_annotations; /**< The uncontrolled projection of two collections for the frame. */
    size_t diagnostic_count, draw_annotation_capacity;
    tkui_code_binding *bindings;
    uint64_t chord_deadline; /**< Timeout of second key in SDL hours, ms; 0 out of command. */
    uint32_t
        chord_repeat_key; /**< The key of the completed command whose autorepeat is being absorbed. */
    uint32_t
        chord_text_key; /**< The character of the expected SDL TEXT_INPUT after the second key. */
    const tkui_code_span *spans;
    tkui_code_span *cached_spans; /**< Copy of the UI thread for shifting tokens during parsing. */
    size_t span_capacity;
    size_t annotation_count, binding_count, span_count;
    size_t
        indentation_fold_count; /**< The number of wrappers automatically found at the end of the array. */
    uint64_t indentation_fold_revision;  /**< Audit the last block search by indentation. */
    unsigned indentation_fold_tab_width; /**< Tab width for the last search. */
    size_t first_line, first_column, hover;
    size_t reveal_first, reveal_last; /**< The byte range for the deferred display. */
    tkui_code_reveal_type reveal_type;
    int range_pending; /**< The request is valid until a successful frame or a new navigation/edit. */
    tkui_code_gutter gutter;
    tkui_code_selection drag_origin; /**< The source cart, word or string in UTF-8 coordinates. */
    unsigned drag_clicks;            /**< A single gesture, double in words, triple in lines. */
    float drag_x, drag_y; /**< The last processed mouse position in the window coordinates. */
    tkui_code_selection *drag_base;
    size_t drag_count;
    tkui_sdl_edit_session *session; /**< The only active owner of the text input window. */
    char *preedit;                  /**< Unfinished IME composition, separated from the document. */
    char *semantic_text;            /**< UTF-8 of the last published accessibility revision. */
    uint64_t *semantic_children;    /**< Owned array of consecutive accessibility line IDs. */
    size_t semantic_size, semantic_lines, semantic_capacity;
    uint64_t semantic_revision, semantic_first_line, semantic_snapshot;
    uintptr_t semantic_token;
    /* An empty match does not move the cart: the same search repeat continues after it. */
    char *empty_find;
    uint64_t find_revision, find_selection;
    size_t empty_find_offset;                 /**< Byte position of the last empty match. */
    size_t empty_find_left, empty_find_right; /**< The boundaries of the last search scope. */
    unsigned find_flags;
    uint64_t revision, selection_revision;
    tkui_caret_clock caret_clock; /**< The total clock with the system flashing interval. */
    int caret_visible, caret_restart;
    float scale;
    int high_contrast, enabled, focused, dirty, submit, pending, reveal;
    int has_palette, guides, whitespace, dragging, rectangle;
    int tab_moves_focus; /**< The standard Tab and Shift+Tab move the focus to the next component. */
    int read_only;       /**< Disables only user edits, keeping the software up to date. */
    int overwrite;       /**< Replaces grapheme when normal keyboard input. */
    int paste_full;      /**< Inserts a full buffer at each selection without spreading the rows. */
} tkui_sdl_code_editor;

/**
 * @brief Enforces a substitution mode within an open input transaction or API.
 * @param node Live UI thread editor, not NULL; callback can close it.
 * @param overwrite A non-zero value includes substitution.
 * @return Does not return anything; when the mode changes, it refreshes the frame and publishes the event.
 */
void tkui_sdl_code_set_overwrite(tkui_widget *node, int overwrite);

/**
 * @brief Apply the setting to the transaction that holds the editor.
 * @param widget Live editor under the protection of the calling code, not NULL.
 * @param moves_focus A non-zero value selects focus navigation.
 * @return Returns nothing; the event handler can remove the editor.
 */
void tkui_sdl_code_set_tab_focus(tkui_widget *widget, int moves_focus);

/**
 * @brief Moves the focus to the diagnostics within the already checked input or public dispatch.
 * @param node Live UI thread editor under caller code protection, not NULL.
 * @param previous A non-zero value selects the previous start position, a zero one selects the next.
 * @param found Required output: 1 for transition, 0 for empty collection or error.
 * @return OK or model error; events are not published, public UI checks are not called.
 */
tkui_status tkui_sdl_code_goto_diagnostic(tkui_widget *node, int previous, int *found);

/**
 * @brief Moves carts to pair brackets without publishing events and public UI checks.
 * @param node Live UI thread editor under caller code protection, not NULL.
 * @param extend A non-zero value preserves the anchor of the selections.
 * @param found Required output: 1 on transition, otherwise 0; reset on error.
 * @return OK or MEMORY; if the selection is rejected, text, revisions, and history are saved.
 */
tkui_status tkui_sdl_code_goto_bracket(tkui_widget *node, int extend, int *found);

/**
 * @brief Calculates the scroll of the deferred range by the finished geometry and the coil map.
 * @param code A live state of the UI thread with a checked range_pending request, not NULL.
 * @return OK or MEMORY; unfolds the intersecting rolls, does not change the document.
 */
tkui_status tkui_sdl_code_reveal_range(tkui_sdl_code_editor *code);

/**
 * @brief Checks the graphem boundary of editor extension ranges.
 * @param document Borrowed UI thread model, not NULL.
 * @param byte UTF-8 offset, including the beginning and end of the document.
 * @return 1 for the allowed grapheme limit, otherwise 0.
 */
int tkui_sdl_code_boundary(const tkui_code_document *document, size_t byte);

/**
 * @brief Frees the rows of a single diagnostic record.
 * @param item The modifiable owner record, not NULL; row fields can be NULL.
 * @return Returns nothing, frees strings without changing the range.
 */
void tkui_sdl_code_clear_diagnostic(tkui_code_diagnostic *item);

/**
 * @brief Releases the diagnostics collection along with its strings.
 * @param items The owner array is either NULL at count=0.
 * @param count The number of initialized records.
 * @return Returns nothing, frees the array and strings.
 */
void tkui_sdl_code_clear_diagnostics(tkui_code_diagnostic *items, size_t count);

/**
 * @brief Reserves the projection of common annotations and future diagnostics collection.
 * @param code The live state of the editor, not NULL.
 * @param annotations Planned number of regular annotations.
 * @param diagnostics The number of diagnostic records to be planned.
 * @return OK or MEMORY; in case of error, the previous projection is retained.
 */
tkui_status tkui_sdl_code_reserve_annotations(tkui_sdl_code_editor *code,
                                              size_t annotations,
                                              size_t diagnostics);

/**
 * @brief Creates a document, background parser, and snapshot for CPU rendering.
 * @param node New unpublished node, not NULL.
 * @param window Owner's borrowed window, lives longer than the editor session.
 * @param text Borrowing UTF-8 with zero, copied.
 * @return OK on success, or a validation or allocation error.
 */
tkui_status tkui_sdl_code_create(tkui_widget *node, tkui_window *window, const char *text);

/**
 * @brief Ends the workflow and releases the document and snapshot.
 * @param code The owner resource is either NULL.
 * @return Returns nothing; all resources are released.
 */
void tkui_sdl_code_destroy(tkui_sdl_code_editor *code);

/**
 * @brief Returns the natural size of the workspace in pixels.
 * @param node A non-null, live editor on its UI thread.
 * @param width The available width in pixels or -1 for natural width.
 * @param vertical A non-zero value requests height.
 * @param extent Required output in pixels.
 * @param context Not used; NULL is allowed.
 * @return OK, the document content is not measured.
 */
tkui_status tkui_sdl_code_measure(
    const tkui_widget *node, int width, int vertical, int *extent, void *context);

/**
 * @brief Updates fonts and visible strings when changing geometry, theme, or revision.
 * @param node A non-null, live editor on its UI thread.
 * @param window Owner window; not NULL.
 * @param now Time in monotonous milliseconds.
 * @param deadline Minimum next frame time in milliseconds, not NULL.
 * @return OK on success, or a validation or allocation error.
 */
tkui_status tkui_sdl_code_update(tkui_widget *node,
                                 tkui_window *window,
                                 uint64_t now,
                                 uint64_t *deadline);

/**
 * @brief Plays the finished image without allocations.
 * @param node A non-null, live editor on its UI thread.
 * @param surface Borrowed surface from dirty clip.
 * @return OK or rendering error.
 */
tkui_status tkui_sdl_code_draw(tkui_widget *node, tkui_raster_surface *surface);

/**
 * @brief Provides input and synchronizes the text session.
 * @param node A non-null, live editor on its UI thread.
 * @param notice The type of router notification.
 * @param event Borrowed event or NULL when focus is changed.
 * @param window Window protected by dispatch; not NULL.
 * @return 1 for processed command, 0 for further routing.
 */
int tkui_sdl_code_notify(tkui_widget *node,
                         tkui_sdl_input_notice notice,
                         const tkui_sdl_event *event,
                         tkui_window *window);

/**
 * @brief Copy the bytes of the document and the terminating NUL.
 * @param node A non-null, live editor on its UI thread.
 * @param buffer Output either NULL for size request.
 * @param capacity The buffer capacity in bytes.
 * @return Required capacity with zero. Small buffer is kept.
 */
size_t tkui_sdl_code_get_text(const tkui_widget *node, char *buffer, size_t capacity);

/**
 * @brief Overwrites the entire document and discards the history as a common setter.
 * @param node A non-null, live editor on its UI thread.
 * @param text Borrowed UTF-8 with zero, not NULL.
 * @return OK on success, or a validation or allocation error.
 */
tkui_status tkui_sdl_code_set_text(tkui_widget *node, const char *text);

/**
 * @brief Reconciliates revisions, scrolls, and events after the command is completed.
 * @param node Live editor protected by dispatch; not NULL.
 * @param events A non-zero value allows CHANGE and CURSOR_MOVED.
 * @return Returns nothing; the event handler can remove the editor.
 */
void tkui_sdl_code_changed(tkui_widget *node, int events);

/**
 * @brief Schedules the preparation of visible lines and the redrawing of the component area.
 * @param node A non-null, live editor on its UI thread.
 * @return Returns nothing; the document is saved.
 */
void tkui_sdl_code_invalidate(tkui_widget *node);

/**
 * @brief Prepares four drafts before publication of the theme and DPI.
 * @param node Live or creating editor, not NULL.
 * @param theme Borrowed verified theme, not NULL.
 * @param scale DPI scale, greater than zero.
 * @param high_contrast A non-zero value selects the system layout.
 * @return OK or font opening error; previous resources are available.
 */
tkui_status tkui_sdl_code_stage(tkui_widget *node,
                                const tkui_theme *theme,
                                float scale,
                                int high_contrast);

/**
 * @brief Accepts the prepared fonts or rollbacks the change.
 * @param code Widget resources are either NULL.
 * @param commit A non-zero value publishes the prepared set.
 * @return Returns nothing; intermediate resources are released.
 */
void tkui_sdl_code_finish(tkui_sdl_code_editor *code, int commit);

/**
 * @brief Shows the wrappers that hide the program-selected item.
 * @param code Live UI thread controller, not NULL.
 * @param caret The byte position of the cart.
 * @return Returns nothing; visibility will be taken into account by the nearest prepare.
 */
void tkui_sdl_code_reveal_folds(tkui_sdl_code_editor *code, size_t caret);

/**
 * @brief Releases individual captions and their array.
 * @param items The owner array is either NULL.
 * @param count The number of initialized records.
 * @return Returns nothing; memory is returned to the library.
 */
void tkui_sdl_code_clear_annotations(tkui_code_annotation *items, size_t count);

/**
 * @brief Changes the visibility of the block on the selected row of the roll field.
 * @param node A non-null, live editor on its UI thread.
 * @param line The document line from zero.
 * @param recursive A non-zero value applies the state to nested blocks.
 * @return OK on success, or a validation or allocation error.
 */
tkui_status tkui_sdl_code_fold(tkui_widget *node, size_t line, int recursive);

/**
 * @brief Changes the nearest main cart wrap within the current dispatch.
 * @param node A valid UI thread editor, not NULL.
 * @param action The FOLD, UNFOLD, TOGGLE_FOLD, FOLD_RECURSIVELY or UNFOLD_RECURSIVELY command.
 * @return OK or memory error; publishes an event when moving selections.
 */
tkui_status tkui_sdl_code_fold_at_caret(tkui_widget *node, tkui_code_action action);

/**
 * @brief Changes the wrappings within the transaction, finding additional blocks in the indents.
 * @param node Live UI thread editor under dispatch protection, not NULL.
 * @param collapsed A non-zero value collapses the blocks, a zero value unfolds them.
 * @return OK or MEMORY; if the selection fails, scroll and roll are saved.
 */
tkui_status tkui_sdl_code_fold_all(tkui_widget *node, int collapsed);

/**
 * @brief Collapses blocks of the specified level outside the main cart inside the dispatch.
 * @param node A non-null, live editor on its UI thread.
 * @param level The level of inclusion, greater than zero.
 * @return OK or MEMORY; on failure saves the rolls and selections.
 */
tkui_status tkui_sdl_code_fold_level(tkui_widget *node, unsigned level);

/**
 * @brief Moves the main cart to the beginning of the block header.
 * @param node Live UI thread editor under dispatch protection, not NULL.
 * @param action The TKUI_CODE_ACTION_GOTO_*_FOLD action was verified.
 * @return OK, including without a target, or MEMORY with the previous state.
 */
tkui_status tkui_sdl_code_goto_fold(tkui_widget *node, tkui_code_action action);

/**
 * @brief Changes the wrappings outside the branches selected by the start of the selections.
 * @param node Live UI thread editor under dispatch protection, not NULL.
 * @param collapsed A non-zero value collapses the remaining blocks, a zero one unfolds.
 * @return OK or MEMORY; if failed, the selections and rolls are saved.
 */
tkui_status tkui_sdl_code_fold_all_except(tkui_widget *node, int collapsed);

#endif
#endif
