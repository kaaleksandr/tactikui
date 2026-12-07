/** @file tkui_edit_model.h @brief Independent single-line UTF-8 model with grapheme and undo/redo. */
#ifndef TACTIK_CORE_TKUI_EDIT_MODEL_H
#define TACTIK_CORE_TKUI_EDIT_MODEL_H
#include <tactik/tui.h>
#ifdef __cplusplus
extern "C"
{
#endif

/** @brief A dominant model; used sequentially in the UI thread without callbacks. */
typedef struct tkui_edit_model tkui_edit_model;

/** @brief Prepared accurate record; owns the future shot and borrows the editor. */
typedef struct tkui_edit_write tkui_edit_write;

/**
 * @brief Prepares an exact replacement for an editor atomic transaction with another model.
 * @param model Live editor, not NULL; do not change or delete until commit/discard.
 * @param text Copyable single-line UTF-8, not NULL; current-line alias allowed.
 * @param result Required output; NULL on error, otherwise owner record.
 * @return OK or ARGUMENT/FORMAT/MEMORY; exceeding the maximum, including UTF-16, is not cut.
 * Text, selection, history, modified and editor revision remain unchanged.
 */
tkui_status tkui_edit_model_prepare_set(tkui_edit_model *model,
                                        const char *text,
                                        tkui_edit_write **result);

/**
 * @brief Applies a prepared substitution without memory allocations and callbacks.
 * @param write Record from prepare_set or NULL; ownership transferred, reuse prohibited.
 * @return Does not return anything; clears history/modified, puts the cart at the end. The
 * borrowed editor should remain alive and unchanged since preparation.
 */
void tkui_edit_model_commit_set(tkui_edit_write *write);

/**
 * @brief Cancels the preparation, keeping the editor entirely.
 * @param write Record from prepare_set or NULL; ownership passed.
 * @return Returns nothing; releases only prepared resources.
 */
void tkui_edit_model_discard_set(tkui_edit_write *write);

/** @brief The graphemic byte boundaries of preedit and a separate IME cart in the projection. */
typedef struct tkui_edit_preedit_range
{
    size_t first, last, cursor;
} tkui_edit_preedit_range;

/**
 * @brief Creates a read-only projection of the active preedit instead of highlighting the source model.
 * @param source Borrowed model; not NULL, read-only is rejected.
 * @param preedit Borrowing non-empty single-string UTF-8 with zero; not NULL.
 * @param start The position of the IME cursor in the preedit scalars, from 0 to length; -1 selects the end.
 * @param length The length of the target range in scalars; -1 means no. If start is unknown,
 * the target range is not selected; all values are checked.
 * @param result Required possessive output for destroy; NULL on error.
 * @param range Mandatory output of graphemically rounded boundaries; saved on error.
 * @return OK or ARGUMENT, VALIDATION, FORMAT, MEMORY. The source model and its history are
 * never changed; the user maximum is not applied to the uncommitted projection, but the 65536
 * byte limit is preserved. Empty preedit is undone by the owner without projection.
 * @note The projection stores the target selection; range.cursor separately sets the IME cart.
 */
tkui_status tkui_edit_model_project_preedit(const tkui_edit_model *source,
                                            const char *preedit,
                                            int start,
                                            int length,
                                            tkui_edit_model **result,
                                            tkui_edit_preedit_range *range);

/**
 * @brief Creates an empty editor with a length limit of Unicode scalar values.
 * @param maximum Maximum scalars from 0 to 65536; 0 only allows an empty string.
 * @param result Required possessive output for destroy; on NULL error.
 * @return OK, ARGUMENT or MEMORY. Additionally, there is a limit of 65536 bytes UTF-8.
 */
tkui_status tkui_edit_model_create(size_t maximum, tkui_edit_model **result);
/**
 * @brief Releases text, graphem maps and snapshots of history.
 * @param model The model to be passed is either NULL; further use is prohibited.
 * @return Returns nothing; releases all the model-belonging data.
 */
void tkui_edit_model_destroy(tkui_edit_model *model);
/**
 * @brief Returns the borrowed UTF-8 of the current value without copying.
 * @param model The valid model; not NULL.
 * @return A string with zero until the next text change/destroy; NULL if NULL model.
 */
const char *tkui_edit_model_text(const tkui_edit_model *model);
/**
 * @brief Reads the generation of actual UTF-8 values for caches and backend notifications.
 * @param model Borrowed model or NULL.
 * @return Non-zero generation of text, 0 if NULL; after UINT64_MAX the counter goes to 1.
 * @note Grows only when changing bytes of value, including undo/redo and maximum trimming.
 * Selecting, policies, and replacing with the same text do not change the generation; error
 * also preserves it.
 */
uint64_t tkui_edit_model_revision(const tkui_edit_model *model);
/**
 * @brief Programmatically replaces text, cleans history and modified, independent of read-only.
 * @param model The current model to be modified; not NULL.
 * @param text The UTF-8 string to be copied with zero; not NULL, may belong to the model.
 * @return OK, ARGUMENT for incorrect UTF-8/delimiters, FORMAT for limit, MEMORY. In case of
 * error text, selection and history are saved. The cart is placed at the end. In maximum_utf16
 * mode saves the allowed scalar prefix instead of the length error.
 */
tkui_status tkui_edit_model_set(tkui_edit_model *model, const char *text);
/**
 * @brief Reads both ends of the directed selection in UTF-8 bytes.
 * @param model Borrowed model; not NULL.
 * @param anchor Mandatory fixed end output; retained in case of error.
 * @param caret Mandatory moving end output; saved in case of error.
 * @return OK or ARGUMENT; the indexes always coincide with the boundaries of the graph.
 */
tkui_status tkui_edit_model_selection(const tkui_edit_model *model, size_t *anchor, size_t *caret);
/**
 * @brief Sets directional selection without changing text and history.
 * @param model Borrowed variable model; not NULL.
 * @param anchor Byte shift of the beginning of the selection at the grapheme border.
 * @param caret Byte shift of the cart at the grapheme border.
 * @return OK or ARGUMENT; incorrect borders retain the previous selection.
 */
tkui_status tkui_edit_model_select(tkui_edit_model *model, size_t anchor, size_t caret);
/**
 * @brief Sets directional selection by UTF-16 indexes without allocations.
 * @param model A live model that can be modified; not NULL.
 * @param anchor UTF-16 anchor index; after the end is limited by length.
 * @param caret UTF-16 index of the cart; after the end is limited by length.
 * @return OK or ARGUMENT; range expands to graphem, empty cart rounded to the left.
 */
tkui_status tkui_edit_model_select_utf16(tkui_edit_model *model, size_t anchor, size_t caret);
/**
 * @brief Reads the directed ends of the selection in UTF-16 units.
 * @param model Borrowed live model; not NULL.
 * @param anchor Required separate anchor output; saved in case of error.
 * @param caret A separate carriage output is required; saved in case of error.
 * @return OK without allocations or ARGUMENT with NULL/matching outputs.
 */
tkui_status tkui_edit_model_selection_utf16(const tkui_edit_model *model,
                                            size_t *anchor,
                                            size_t *caret);
/**
 * @brief Moves the cart along logical grapheme; bidi-navigation is performed above.
 * @param model A modifiable model; not NULL.
 * @param direction -1 for the previous grapheme, +1 for the next.
 * @param extend A non-zero value preserves the anchor; otherwise the selection collapses.
 * @return OK or ARGUMENT. The position is retained at the end of the text.
 */
tkui_status tkui_edit_model_move(tkui_edit_model *model, int direction, int extend);
/**
 * @brief Replaces the selection with UTF-8 input with one undo step.
 * @param model Changeable model; not NULL, read-only forbids action.
 * @param text The input to be copied with zero; not NULL, may be a substring of the current text.
 * @return OK, ARGUMENT, FORMAT at limit, MEMORY or VALIDATION in read-only. In case of error
 * all state is preserved. The cart is rounded to the right when merging with graph. In
 * maximum_utf16 mode a scalar prefix is inserted, placed instead of the selection.
 */
tkui_status tkui_edit_model_insert(tkui_edit_model *model, const char *text);
/**
 * @brief Exactly adds a suffix to a non-empty entry at the end and highlights the added part.
 * @param model Live editor, not NULL; read-only prohibits editing.
 * @param suffix Strict single-line UTF-8 with zero, not NULL; current text alias allowed.
 * @param completed Required output: 1 if supplemented, otherwise 0, including errors.
 * @return OK or ARGUMENT/FORMAT/MEMORY/VALIDATION; error saves text/select/undo. Empty
 * input/suffix, selection, carriage not at the end, and merge by graph give a successful no-op.
 * The UTF-16 limit does not truncate the suffix; success saves one undo step to the typed
 * prefix.
 */
tkui_status tkui_edit_model_complete(tkui_edit_model *model, const char *suffix, int *completed);

/**
 * @brief Removes the selection or the adjacent whole grapheme.
 * @param model A modifiable model; not NULL.
 * @param direction -1 for Backspace, +1 for Delete; other values are prohibited.
 * @return OK, ARGUMENT, MEMORY or VALIDATION in read-only; on the edge of a successful no-op.
 */
tkui_status tkui_edit_model_delete(tkui_edit_model *model, int direction);
/**
 * @brief Toggles the prohibition of user editing text.
 * @param model Model changeable; NULL is ignored.
 * @param read_only A non-zero value disables insert/delete/undo/redo.
 * @return Returns nothing; the selection and the program set remain available.
 */
void tkui_edit_model_read_only(tkui_edit_model *model, int read_only);
/**
 * @brief Reads the user modification ban before an external action, such as Cut.
 * @param model Borrowed model or NULL.
 * @return 1 for read-only or NULL, otherwise 0; model does not change.
 */
int tkui_edit_model_is_read_only(const tkui_edit_model *model);
/**
 * @brief Toggles the password policy of the display and the user export.
 * @param model The model to be changed is either NULL, which is ignored.
 * @param password A non-zero value enables the mask and disables the Copy/Cut adapter.
 * @return Returns nothing; text, selection, history, and program reading are preserved.
 */
void tkui_edit_model_password(tkui_edit_model *model, int password);
/**
 * @brief Reads password policy before shaping and referring to clipboard.
 * @param model Borrowed model or NULL.
 * @return 1 for password or NULL, otherwise 0; the text of the software getter is not masked.
 */
int tkui_edit_model_is_password(const tkui_edit_model *model);
/**
 * @brief Programmatically changes the limit of scalars, trimming text only by whole grapheme.
 * @param model Modifiable model; not NULL, read-only does not prevent configuration.
 * @param maximum The new limit is 0 to 65536 scalars; 0 leaves the string empty.
 * @return OK or ARGUMENT without changes; no allocations. Decrease clears undo/redo even if
 * text is already being inserted. Crop limits selection and discards modified.
 */
tkui_status tkui_edit_model_set_maximum(tkui_edit_model *model, size_t maximum);
/**
 * @brief Selects the UTF-16 limit for program writing and user input.
 * @param model Modifiable model; not NULL, read-only does not prevent configuration.
 * @param maximum New limit of 0..65536 UTF-16 units without zero.
 * @return OK or ARGUMENT without changes; no allocations. Current text is truncated to graphs;
 * change units/decrease clears history. Subsequent set/insert truncates the input by scalars.
 */
tkui_status tkui_edit_model_set_maximum_utf16(tkui_edit_model *model, size_t maximum);
/**
 * @brief Reads the set limit in units of the last setter.
 * @param model Borrowed model or NULL.
 * @return The limit is 0..65536 scalars or UTF-16 according to the last setter; 0 if NULL. The
 * overall byte limit works separately.
 */
size_t tkui_edit_model_maximum(const tkui_edit_model *model);
/**
 * @brief Sets the user modification attribute independently of read-only.
 * @param model The model to be changed is either NULL, which is ignored.
 * @param modified A non-zero value sets the flag, zero reset.
 * @return Returns nothing; text, selection, and history are preserved.
 */
void tkui_edit_model_modified(tkui_edit_model *model, int modified);
/**
 * @brief Reads the user modification attribute.
 * @param model Borrowed model or NULL.
 * @return 1 after user change/undo/redo, otherwise 0; NULL returns 0. Program set and trim
 * limits discard the flag; no history does not change it.
 */
int tkui_edit_model_is_modified(const tkui_edit_model *model);
/**
 * @brief Checks for undo or redo snapshots without considering read-only.
 * @param model Borrowed model or NULL.
 * @param redo A non-zero value selects redo, zero undo.
 * @return 1 if history is present, otherwise 0; the action still checks read-only.
 */
int tkui_edit_model_can_history(const tkui_edit_model *model, int redo);
/**
 * @brief Removes undo and redo independently of read-only.
 * @param model The model to be changed is either NULL, which is ignored.
 * @return Returns nothing; text, selection, and modifications are preserved, no allocations.
 */
void tkui_edit_model_clear_history(tkui_edit_model *model);
/**
 * @brief Undoes the last change along with the previous allocation without allocations.
 * @param model A modifiable model; not NULL.
 * @return OK, including no history, ARGUMENT or VALIDATION in read-only. History is one-level;
 * new change removes redo.
 */
tkui_status tkui_edit_model_undo(tkui_edit_model *model);
/**
 * @brief Redoes the undone change without allocations.
 * @param model A modifiable model; not NULL.
 * @return OK, including no redo, ARGUMENT or VALIDATION in read-only.
 */
tkui_status tkui_edit_model_redo(tkui_edit_model *model);
#ifdef __cplusplus
}
#endif
#endif
