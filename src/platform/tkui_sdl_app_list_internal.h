/** @file tkui_sdl_app_list_internal.h @brief Resources and transactions of the public SDL list. */
#ifndef TACTIK_SDL_APP_LIST_INTERNAL_H
#define TACTIK_SDL_APP_LIST_INTERNAL_H
#include "tkui_sdl_app_internal.h"
#include "tkui_sdl_list_view.h"
#include "tkui_sdl_edit_session.h"
#include <tactik/core/tkui_combo_search.h>
#include <tactik/core/tkui_list_source_state.h>

/** @brief The value is aligned with the header states of the previous backend. */
enum
{
    TKUI_SDL_LIST_HEADER_PENDING = 1,
    TKUI_SDL_LIST_HEADER_RESIZING = 2,
    TKUI_SDL_LIST_HEADER_DRAGGING = 3
};

/**
 * @brief Specifies the resize-cursor for the current pointer/capture list.
 * @param node A live borrowed list of UI threads, not NULL.
 * @param window Its borrowed window is not NULL.
 * @return A non-zero value for the active resize or available separator.
 */
int tkui_sdl_app_list_resize_cursor(const tkui_widget *node, const tkui_window *window);

/** @brief Maps a visible source row and its logical cells to application-local semantic IDs. */
typedef struct tkui_sdl_list_semantic_row
{
    tkui_list_view_item_id source_id;
    uint64_t semantic_id;
    uint64_t *cells; /**< IDs in logical order, stored at the end of the viewport allocation. */
} tkui_sdl_list_semantic_row;

/** @brief The model belongs to the node; pending is published only after a successful layout. */
typedef struct tkui_sdl_app_list
{
    tkui_list_model model;
    uint64_t *semantic_rows, *semantic_columns; /**< Lazy stable virtual host IDs. */
    int semantic_row_count, semantic_column_count;
    tkui_sdl_list_semantic_row *semantic_source_rows; /**< Only the latest published viewport. */
    int semantic_source_count, semantic_source_columns;
    uint64_t semantic_scroll[2];            /**< Stable IDs for paging the source viewport. */
    tkui_list_view_data_source_utf8 source; /**< Copy callbacks; context remains borrowed. */
    tkui_list_view_data_source
        source_wide; /**< Alternative classic source, without context ownership. */
    int source_is_wide,
        source_count; /**< The type of callbacks and the number of external strings stored. */
    tkui_list_source_selection *source_selected; /**< A custom array of only selected records. */
    int source_selected_count;
    tkui_list_view_compare_fn
        compare;           /**< The borrowed callback of the comparison is either NULL. */
    void *compare_context; /**< Borrowing data before callback replacement. */
    tkui_sdl_list_view *view, *pending;
    tkui_sdl_edit_session *search_session;
    tkui_prefix_search search;
    int composing; /**< IME confirmation is pending; candidate keys do not change the selection. */
    tkui_widget *edit_control; /**< The editor belongs to the child tree, not the list resource. */
    char *edit_original;       /**< A custom UTF-8 snapshot before the session ends. */
    tkui_list_view_item_id edit_id;
    tkui_list_view_write_text_fn edit_writer;
    tkui_list_view_write_text_fn_utf8 edit_writer_utf8;
    void *edit_context;        /**< Borrowing context of writing an external cell. */
    const char *edit_override; /**< Borrowing text from the candidate only during recording. */
    tkui_theme theme;
    tkui_style style;
    float scale;
    int high_contrast, staged;
    int motion_active; /**< The last frame of the completed transition also requires invalidate. */
    int reveal_active,
        reveal_index;        /**< The scroll target is only for the duration of the transaction. */
    double wheel_x, wheel_y; /**< Fractional step balances; published with a successful scroll. */
} tkui_sdl_app_list;

/**
 * @brief Match stable IDs with successfully published mutations.
 * @param list Live list of UI thread, not NULL.
 * @param operation The list_apply_guarded operation code.
 * @param index The insert or delete position.
 * @param sorted_ids The array to be passed after sorting or NULL.
 * @return Returns nothing, new string identifiers are assigned on reading.
 */
void tkui_sdl_app_list_semantic_commit(tkui_sdl_app_list *list,
                                       int operation,
                                       int index,
                                       uint64_t *sorted_ids);

/**
 * @brief Validates the session before changing the list rows or geometry.
 * @param node Live list under external dispatch guard, not NULL.
 * @return OK or callback/re-entry error; active session canceled with notification.
 */
tkui_status tkui_sdl_app_list_edit_before_change(tkui_widget *node);

/**
 * @brief Updates the position of the child editor against the prepared snapshot of the list.
 * @param node Live list under SDK/dispatch guard, not NULL.
 * @return OK; the invisible field is excluded from input until deferred cancel, callbacks are not called.
 */
tkui_status tkui_sdl_app_list_edit_place(tkui_widget *node);

/**
 * @brief Writes its own cell from a protected editor session.
 * @param node Live internal ListView with edit_busy, not NULL.
 * @param text Independent strict UTF-8 before return, not NULL.
 * @return OK or error; model and image are published atomically, CHANGE is not delivered.
 */
tkui_status tkui_sdl_app_list_edit_write(tkui_widget *node, const char *text);

/**
 * @brief Displays the editor string through a scroll transaction without removing edit_busy.
 * @param node Live ListView under dispatch guard, not NULL.
 * @param index Existing string index from zero.
 * @return OK or error; source callbacks cannot modify the protected session.
 */
tkui_status tkui_sdl_app_list_edit_reveal(tkui_widget *node, int index);

/**
 * @brief Completes or cancels an inline input upon notification of the ordinary EditLine.
 * @param editor The ListView child editor under the dispatch guard, not NULL.
 * @param cancel A non-zero value cancels the session, a zero confirms it.
 * @return OK or validation/memory error; SDK guard temporarily removed for public API.
 */
tkui_status tkui_sdl_app_list_edit_finish(tkui_widget *editor, int cancel);

/**
 * @brief Opens the cell from the router after temporarily removing the SDK guard.
 * @param node A live held ListView, not NULL.
 * @param index The string index from zero.
 * @param column A logical column from zero.
 * @return The result of begin_edit; the external SDK guard is always restored.
 */
tkui_status tkui_sdl_app_list_edit_begin(tkui_widget *node, int index, int column);

/**
 * @brief Creates an external source snapshot with callback protection and classic text conversion.
 * @param node Live list with active source; caller holds dispatch/SDK guard.
 * @param options Borrowing parameters from the snapshot, not NULL; source is replaced by the local adapter.
 * @param result Mandatory possessive output; NULL on error, destroyed by the normal destroy view.
 * @return OK or text/memory/callback error; closing the owner cancels the snapshot. Neither the
 * source callbacks nor the temporary text are retained after return.
 */
tkui_status tkui_sdl_app_list_source_view(tkui_widget *node,
                                          const tkui_sdl_list_view_options *options,
                                          tkui_sdl_list_view **result);

/**
 * @brief Scrolls the list, negotiating the closing popup and the new top row source ID.
 * @param node Live list under dispatch/SDK guard, not NULL.
 * @param window Borrowed list window to close pop-up panels, not NULL.
 * @param top Checked top row index.
 * @param left Verified horizontal offset in physical pixels.
 * @return OK either source, popup or placement error; previous range is retained on failure.
 */
tkui_status tkui_sdl_app_list_scroll_view(tkui_widget *node,
                                          tkui_window *window,
                                          int top,
                                          int left);

/**
 * @brief Atomically replaces the source or updates its row count and stable IDs.
 * @param node Verified live ListView UI thread, not NULL.
 * @param definition Borrowing description UTF-8/classic; NULL disables the source.
 * @param wide A non-zero value selects the classic description.
 * @param refresh A non-zero value updates the existing source; definition is ignored.
 * @return OK or error with saving the previous model, selection and image.
 */
tkui_status tkui_sdl_app_list_source_attach(tkui_widget *node,
                                            const void *definition,
                                            int wide,
                                            int refresh);

/**
 * @brief Handles keyboard navigation and selection through an atomic list transaction.
 * @param node Live list under router lifetime/SDK guard, not NULL.
 * @param event The borrowed event KEY_DOWN, not NULL.
 * @param window Live window router, not NULL; gets the status of the input operation.
 * @return 1 for processed command, 0 for further routing; callback can delete the node.
 */
int tkui_sdl_app_list_key(tkui_widget *node, const tkui_sdl_event *event, tkui_window *window);

/**
 * @brief Handles pointing, pressing, releasing, activating, and list wheel.
 * @param node Live list under router lifetime/SDK guard, not NULL.
 * @param event The borrowed pointer event is not NULL.
 * @param window Live window router, not NULL; gets the status of the operation.
 * @return 1 for left click/wheel, 0 for other events; callbacks can delete the node.
 */
int tkui_sdl_app_list_pointer(tkui_widget *node, const tkui_sdl_event *event, tkui_window *window);

/**
 * @brief Updates line breaks and next frame time without system timers.
 * @param node The UI thread list node, not NULL; dead allowed before collector.
 * @param now The absolute monotonous time in milliseconds.
 * @param deadline Minimum time of next frame or NULL.
 * @param reset A non-zero value terminates transitions immediately.
 * @return 1 for active transition, otherwise 0; hidden/disabled nodes do not request frames.
 */
int tkui_sdl_app_list_motion(tkui_widget *node, uint64_t now, uint64_t *deadline, int reset);

/**
 * @brief Releases the snapshots and then the source model list.
 * @param list Ownership to be transferred or NULL.
 * @return OK or session stop error; error saves resources for retry.
 */
tkui_status tkui_sdl_app_list_destroy(tkui_sdl_app_list *list);

/**
 * @brief Conciliates the text input control and the IME area of the list without the search timer.
 * @param node A live list, not NULL; the window and SDK holds the caller.
 * @param window Borrowed list window, not NULL.
 * @return OK or session/area error; does not call user callbacks.
 */
tkui_status tkui_sdl_app_list_text_update(tkui_widget *node, tkui_window *window);

/**
 * @brief Handles focus, text, and composition search list notifications.
 * @param node Live list under dispatch/SDK guard, not NULL.
 * @param notice Notification to the router.
 * @param event Borrowed event or NULL for software focus change.
 * @param window Borrowed list window, not NULL; gets operation status.
 * @return 1 for absorbing the event, 0 for further processing; callback can close the window.
 */
int tkui_sdl_app_list_text_notify(tkui_widget *node,
                                  tkui_sdl_input_notice notice,
                                  const tkui_sdl_event *event,
                                  tkui_window *window);
/**
 * @brief Prepares the independent resources of the topic, creating the node resource on the first call.
 * @param node Live list, not NULL, under SDK guard.
 * @param theme A resolved topic, not NULL, is copied.
 * @param scale Positive window scale.
 * @param high_contrast A non-zero value includes system colors.
 * @return OK or error; committed snapshot is saved.
 */
tkui_status tkui_sdl_app_list_stage(tkui_widget *node,
                                    const tkui_theme *theme,
                                    float scale,
                                    int high_contrast);
/**
 * @brief Prepares a snapshot of the node position in the window.
 * @param window A live owner of the scale, not NULL.
 * @param node A placed list, not NULL.
 * @return OK or error without replacing the previous image.
 */
tkui_status tkui_sdl_app_list_prepare(tkui_window *window, tkui_widget *node);
/**
 * @brief Completes the snapshot transaction.
 * @param node A live node, not NULL; list is allowed.
 * @param commit A non-zero value publishes pending, zero discards.
 * @return Returns nothing; the model does not change.
 */
void tkui_sdl_app_list_finish(tkui_widget *node, int commit);
/**
 * @brief Measures the natural size of the 160x120 DIP list without external padding.
 * @param node A live list, not NULL.
 * @param width Not used; available width is either -1.
 * @param vertical A non-zero value requests height.
 * @param extent Required output of physical pixels.
 * @param context Unused. May be NULL.
 * @return OK; resources remain unchanged.
 */
tkui_status tkui_sdl_app_list_measure(
    const tkui_widget *node, int width, int vertical, int *extent, void *context);
/**
 * @brief Measures the column with renderer font; for external model only the visible rows are taken into account.
 * @param node Live ListView under lifetime/SDK guard, not NULL.
 * @param column The verified index of the created column.
 * @param mode HEADER, CONTENT or HEADER_AND_CONTENT.
 * @param width Mandatory DIP output 1..16000, saved in case of error.
 * @return OK or font/memory error; model and design remain unchanged.
 */
tkui_status tkui_sdl_app_list_autosize(tkui_widget *node,
                                       int column,
                                       tkui_list_view_column_autosize mode,
                                       int *width);
/**
 * @brief Copy the external cell to its own UTF-8 under lifetime/source guard.
 * @param node Verified live external ListView, not NULL.
 * @param row Verified index.
 * @param column A valid logical column.
 * @param result Required output for tkui_free; NULL on error.
 * @return OK or error; callback can close the owner.
 */
tkui_status tkui_sdl_app_list_source_text(tkui_widget *node, int row, int column, char **result);

/**
 * @brief Delegates sorting to the source and publishes snapshots with restored ID selection.
 * @param node Verified live external ListView, not NULL.
 * @param column Verified logical column from zero.
 * @param order ASCENDING or DESCENDING.
 * @return OK or error; callback can close the window, late callback requires refresh of the model.
 */
tkui_status tkui_sdl_app_list_source_sort(tkui_widget *node,
                                          int column,
                                          tkui_list_view_sort_order order);

/**
 * @brief Delegates the search for an external model under lifetime and re-entry protection.
 * @param node Verified live external ListView, not NULL.
 * @param column A valid logical column.
 * @param text Borrowed strict UTF-8, not NULL; valid until returned.
 * @param start Starts the loop 0..count-1; if empty source 0.
 * @param prefix A non-zero value searches for the beginning of the string, zero is an exact match.
 * @param result Mandatory index output; -1 for no result/callback or error.
 * @return OK or error; callbacks can close the window, lines are not rearranged.
 */
tkui_status tkui_sdl_app_list_source_find_text(
    tkui_widget *node, int column, const char *text, int start, int prefix, int *result);

/**
 * @brief Reads optional string data with lifetime check after callback.
 * @param node Verified live external ListView, not NULL.
 * @param row The string index is checked.
 * @return Borrowing data is either NULL; error is written to the app before the tree is released.
 */
void *tkui_sdl_app_list_source_data(tkui_widget *node, int row);

/**
 * @brief Reads the ID or finds its index under callbacks protection.
 * @param node Validated external ListView, not NULL.
 * @param index Required index input or search output, -1 if not.
 * @param id Required ID output or non-zero search input.
 * @param by_id A non-zero value looks for an index by ID.
 * @return OK or error; callback can close the owner.
 */
tkui_status tkui_sdl_app_list_source_lookup(tkui_widget *node,
                                            int *index,
                                            tkui_list_view_item_id *id,
                                            int by_id);

/**
 * @brief Prepares a thinned selection for a common SDL transaction without publishing resources.
 * @param node Live external ListView under dispatch/SDK guard, not NULL.
 * @param operation 10=current, 11=mode, 12=selected, 13=ensure, 14=all, 15=clear, 17/19/20=input.
 * @param index The string index or mode for 11.
 * @param flags The value selected for 12 or Ctrl/Shift/toggle for input.
 * @param result Required exit; entries belong to the caller and are released by tkui_free.
 * @return OK or error; if error, the output is not changed, callback can close the window.
 */
tkui_status tkui_sdl_app_list_source_select(
    tkui_widget *node, int operation, int index, int flags, tkui_list_source_change *result);
#endif
