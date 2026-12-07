/** @file tkui_list_source_state.h @brief Preparation of the virtual list status by stable IDs. */
#ifndef TACTIK_CORE_LIST_SOURCE_STATE_H
#define TACTIK_CORE_LIST_SOURCE_STATE_H
#include "tkui_widget_state.h"
#ifdef __cplusplus
extern "C"
{
#endif

/** @brief A snapshot of the selected outer string; memory is only needed for the selected records. */
typedef struct tkui_list_source_selection
{
    tkui_list_view_item_id id;
    int index;
} tkui_list_source_selection;

/**
 * @brief Reads the ID string under the backend lifetime protection.
 * @param context Borrowed context, NULL allowed by the adapter contract.
 * @param index Checked index 0..count-1.
 * @param id Requires non-zero ID output.
 * @return OK or error, including the owner being destroyed from the callback.
 */
typedef tkui_status (*tkui_list_source_id_fn)(void *context, int index, tkui_list_view_item_id *id);

/**
 * @brief Looking for a stable ID under the backend lifetime protection.
 * @param context Borrowed context, NULL allowed by the adapter contract.
 * @param id A non-zero stable ID.
 * @param index Required output: index or -1 for a remote record.
 * @return OK or error; model and list state not changed.
 */
typedef tkui_status (*tkui_list_source_find_fn)(void *context,
                                                tkui_list_view_item_id id,
                                                int *index);

/** @brief Source is stationary at the time of preparation; count has already been read backend and is not negative. */
typedef struct tkui_list_source_index
{
    void *context;
    int count;
    tkui_list_source_id_fn get_id;
    tkui_list_source_find_fn find_id;
} tkui_list_source_index;

/** @brief Prepared transaction: entries belong to the caller and are released by tkui_free. */
typedef struct tkui_list_source_change
{
    tkui_list_state state;
    tkui_list_source_selection *entries;
    int count;
    int replace_selection; /**< 0 keeps the previous array; entries=NULL, count the previous one. */
    int changed; /**< Current or markers changed; changing a single anchor does not notify CHANGE. */
} tkui_list_source_change;

/**
 * @brief Prepares a thinned selection/focus with modifiers without publishing the state.
 * @param source Borrowed fixed source with mandatory callbacks, not NULL.
 * @param previous The previous state, not NULL; current/anchor is -1 or exists in the source.
 * @param selected Previous snapshots with increasing indexes and non-zero IDs; NULL if zero.
 * @param selected_count The non-negative number of previous images.
 * @param index New current row or -1 to deselect.
 * @param control Non-zero Ctrl; MULTIPLE input returns 1, program set_current returns 0.
 * @param shift A non-zero Shift extends the selection from anchor to EXTENDED.
 * @param toggle A non-zero value switches the check mark when Ctrl/MULTIPLE is pressed.
 * @param result Required exit; error does not change it and releases partial resources. If
 * successful entries should be released or passed to the backend at replace_selection=1.
 * @return OK or ARGUMENT/MEMORY/callback error; simple focus change does not allocate memory.
 */
tkui_status tkui_core_list_source_choose(const tkui_list_source_index *source,
                                         const tkui_list_state *previous,
                                         const tkui_list_source_selection *selected,
                                         int selected_count,
                                         int index,
                                         int control,
                                         int shift,
                                         int toggle,
                                         tkui_list_source_change *result);

/**
 * @brief Finds the position of the first selected index for O(log k) or less.
 * @param selected Borrowing images with strictly increasing indices; NULL at count=0.
 * @param count A non-negative number of images.
 * @param index The index to be searched for; a negative value returns 0.
 * @return Position 0..count or -1 if array/number is incorrect; no callbacks or allocations.
 */
int tkui_core_list_source_lower_bound(const tkui_list_source_selection *selected,
                                      int count,
                                      int index);

/**
 * @brief Prepares the selection to be replaced by a range or to be merged with previous markers.
 * @param source Borrowed source with count >= 0 and mandatory callbacks, not NULL.
 * @param selected Borrowing previous snapshots with non-zero IDs and increasing indices
 * 0..source->count-1; NULL only when selected_count=0, are not changed and not released.
 * @param selected_count The non-negative number of previous images.
 * @param first First index inclusive; -1 together with last=-1 means an empty range.
 * @param last Last index inclusive; normal range 0 <= first <= last < count.
 * @param add A non-zero value keeps the selection out of range and reuses the intersection ID.
 * @param entries Mandatory possessive output for tkui_free; NULL on empty result/error.
 * @param count Mandatory output of the number of new images; 0 on error.
 * @return OK or ARGUMENT/MEMORY/callback error; old snapshots are saved on any output. Only the
 * range and previous selection are bypassed, not all the source strings; new IDs are checked in
 * both directions.
 */
tkui_status tkui_core_list_source_range(const tkui_list_source_index *source,
                                        const tkui_list_source_selection *selected,
                                        int selected_count,
                                        int first,
                                        int last,
                                        int add,
                                        tkui_list_source_selection **entries,
                                        int *count);

/**
 * @brief Prepares an independent snapshot of the selection without a single check, without calling the source.
 * @param selected Borrowing snapshots with non-zero IDs and increasing non-negative indices.
 * NULL is only allowed with selected_count=0; the previous memory is not released.
 * @param selected_count A non-negative number of images.
 * @param index A non-negative index that can be removed; unchecked it will give a copy of the previous selection.
 * @param entries Mandatory possessive output for tkui_free; NULL on empty result/error.
 * @param count Mandatory output of the number of new images; 0 on error.
 * @return OK or ARGUMENT/MEMORY; previous snapshots are not changed.
 */
tkui_status tkui_core_list_source_remove(const tkui_list_source_selection *selected,
                                         int selected_count,
                                         int index,
                                         tkui_list_source_selection **entries,
                                         int *count);

/**
 * @brief Prepares the virtual list recovery without bypassing all rows and allocations.
 * @param source Borrowed source with mandatory callbacks, not NULL.
 * @param previous Borrowed previous state, not NULL; current/anchor >= -1, top >= 0.
 * @param selected Previous snapshots with non-zero IDs and strictly ascending indices; NULL is
 * allowed only with selected_count=0. Does not overlap with entries.
 * @param selected_count The non-negative number of previously selected rows.
 * @param policy DEFAULT/CLEAR/NEXT for the missing current record.
 * @param entries Default scratch minimum selected_count records; NULL only if zero. In case of
 * error may contain partial result, ownership remains with the caller.
 * @param result Mandatory state exit, allows alias with previous; error saves it.
 * @param count Mandatory output of the number of prepared entries; error saves it.
 * @param changed Mandatory output 0/1 change of selection/current index; error saves it.
 * @return OK or ARGUMENT/callback error; reverse display of each affected ID is checked. Time
 * O(k log k) plus callbacks for k selected strings, memory O(1) over scratch. Old state is not
 * published automatically: the backend prepares the image/editor first.
 */
tkui_status tkui_core_list_source_rebase(const tkui_list_source_index *source,
                                         const tkui_list_state *previous,
                                         const tkui_list_source_selection *selected,
                                         int selected_count,
                                         tkui_selection_after_remove policy,
                                         tkui_list_source_selection *entries,
                                         tkui_list_state *result,
                                         int *count,
                                         int *changed);
#ifdef __cplusplus
}
#endif
#endif
