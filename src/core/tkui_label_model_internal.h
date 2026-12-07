/** @file tkui_label_model_internal.h @brief Borrowing of the prepared word-map by the backend. */
#ifndef TACTIK_CORE_TKUI_LABEL_MODEL_INTERNAL_H
#define TACTIK_CORE_TKUI_LABEL_MODEL_INTERNAL_H
#include "tkui_label_model.h"
#ifdef __cplusplus
extern "C"
{
#endif
/**
 * @brief Prepares and borrows a sorted map of common word/grapheme boundaries.
 * @param model Changeable live model; not NULL, first query may allocate memory.
 * @param boundaries Mandatory output of an unchangeable array that lives until the actual text
 * replacement/destroy model. Ownership is not transferred, the model does not change during
 * use.
 * @param count Required output of number of elements, not less than 1; both outputs are saved in case of error.
 * @return OK or ARGUMENT/MEMORY; selection and generation remain unchanged.
 */
tkui_status tkui_label_model_word_map(tkui_label_model *model,
                                      const size_t **boundaries,
                                      size_t *count);
#ifdef __cplusplus
}
#endif
#endif
