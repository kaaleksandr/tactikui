/** @file tkui_tree_search.h @brief Unicode search only in visible UTF-8 strings of the tree. */
#ifndef TACTIK_CORE_TREE_SEARCH_H
#define TACTIK_CORE_TREE_SEARCH_H
#include "tkui_tree_model.h"
#include "tkui_combo_search.h"
#ifdef __cplusplus
extern "C"
{
#endif

/**
 * @brief Continues the common Unicode prefix, returning a persistent ID of the visible match.
 * @param search Null/live record, not NULL; does not own strings or model.
 * @param model Initialized invariant model, not NULL; borrowed until returned.
 * @param projection The finished projection is the model with its current revision, not NULL.
 * @param current Live permanent ID or -1; hidden live ID starts searching from the first line.
 * @param character Unicode scalar above space except DEL; incorrect scalars are ignored.
 * @param now Monotonic milliseconds; pauses longer than 1000ms/clock reset drop the prefix.
 * @param result Required output ID or -1 on fail/error; does not point inside the inputs.
 * @return OK or ARGUMENT for incorrect ID or outdated projection; error saves search. No
 * highlights or events; no selection changes. Changing revision rejects the previous prefix.
 * Comparison - Unicode simple fold without normalization; new letter is searched after current,
 * continuation - starting with current, with a looping and repeating from the last letter.
 */
tkui_status tkui_core_tree_search_character(tkui_prefix_search *search,
                                            const tkui_tree_model *model,
                                            const tkui_tree_projection *projection,
                                            int current,
                                            uint32_t character,
                                            uint64_t now,
                                            int *result);
#ifdef __cplusplus
}
#endif
#endif
