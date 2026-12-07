/** @file tkui_field_edit.h @brief Common machine and UTF-8 user input completion protocol. */
#ifndef TACTIK_CORE_TKUI_FIELD_EDIT_H
#define TACTIK_CORE_TKUI_FIELD_EDIT_H
#include <tactik/tui.h>
#ifdef __cplusplus
extern "C"
{
#endif
/** @brief The only logical state of the edit; the backend separately owns the IME and the text snapshots. */
typedef struct tkui_field_edit_state
{
    int pending, finishing, composing;
} tkui_field_edit_state;

struct tkui_widget_state;
struct tkui_edit_model;
/**
 * @brief Performs built-in/custom checks against the source guard.
 * @param context Borrowed context backend until end of finish; NULL allowed by its contract.
 * @return OK or error; the backend keeps an unchangeable snapshot for VALIDATING, can normalize
 * the value, override the binding, or mark the source as removed.
 */
typedef tkui_status (*tkui_field_edit_validate_fn)(void *context);
/**
 * @brief Provides the backend with an independent UTF-8 snapshot of completion with the required callback encoding.
 * @param context Borrowed context backend before returning finish; NULL validity specifies backend.
 * @param text Borrowed independent UTF-8 snapshot before return; not NULL.
 * @param reason ENTER or FOCUS_LOST.
 * @return OK or conversion/delivery error; source and its binding holds dispatch_depth.
 */
typedef tkui_status (*tkui_field_edit_emit_fn)(void *context,
                                               const char *text,
                                               tkui_edit_finish_reason reason);

/** @brief The non-proprietary source of UTF-8 completion; the record and all borrowings live until returned by finish. */
typedef struct tkui_field_edit_utf8_source
{
    struct tkui_widget_state *state; /**< Unique state; memory is held by dispatch_depth. */
    tkui_widget *widget;             /**< Public event source; not NULL, not separately renamed. */
    const struct tkui_edit_model *model;  /**< Source model, not IME projection; not NULL. */
    int *dispatch_depth;                  /**< The total UI thread counter; not NULL. */
    tkui_field_edit_validate_fn validate; /**< Check or NULL for the already checked value. */
    void *context;                        /**< The common borrowed context validate/emit. */
    tkui_field_edit_emit_fn
        emit; /**< Optional backend bridge classic/UTF-8; NULL — old UTF-8 path. */
} tkui_field_edit_utf8_source;

/**
 * @brief Completes UTF-8 editing with check and independent EDITING_FINISHED snapshot.
 * @param source Borrowing unchangeable source before return, including callbacks; not NULL.
 * @param reason ENTER or FOCUS_LOST; pending is set by the owner before CHANGE.
 * @param enabled Effective accessibility with parental consideration.
 * @param visible Effective visibility with parental consideration.
 * @return OK, including skip/delete from callback, either ARGUMENT, VALIDATION, MEMORY and
 * validate code. Error keeps live source pending for retry.
 * @note Model/read-only/IME use a common guard. Binding is reread after validate; Without emit,
 * UTF-8 callback is required or not required; classic binding returns ARGUMENT. Optional emit
 * gets an independent UTF-8 snapshot for the classic callback backend conversion.
 * Source/model/context are released only after dispatch_depth is exited; build is performed by
 * the owner after return. New edit from the callback is not lost.
 */
tkui_status tkui_field_edit_finish_utf8(const tkui_field_edit_utf8_source *source,
                                        tkui_edit_finish_reason reason,
                                        int enabled,
                                        int visible);

/**
 * @brief Starts completion of the available field, saving new changes from future callbacks.
 * @param state The state of the UI thread that can be changed; not NULL.
 * @param reason ENTER checks always, FOCUS_LOST only when pending; other values are forbidden.
 * @param read_only A non-zero value prohibits completion.
 * @param enabled A non-zero value indicates effective accessibility, including parents.
 * @param visible A non-zero value indicates effective visibility, including parents.
 * @param started Required output 1 after start, otherwise 0; different from state fields.
 * @return OK, including a blank, or ARGUMENT for re-entry/invalid arguments. After started == 1
 * the owner holds the source, performs validation/events, then end.
 */
tkui_status tkui_field_edit_begin(tkui_field_edit_state *state,
                                  tkui_edit_finish_reason reason,
                                  int read_only,
                                  int enabled,
                                  int visible,
                                  int *started);
/**
 * @brief Removes the completion guard and restores the pending after a check/memory error.
 * @param state The variable state of the initiated completion or NULL, which is ignored.
 * @param status The result of validation/deliver; OK saves the new revision from the callbacks.
 * @return Nothing is returned; composing is preserved, no allocations and callbacks.
 */
void tkui_field_edit_end(tkui_field_edit_state *state, tkui_status status);
#ifdef __cplusplus
}
#endif
#endif
