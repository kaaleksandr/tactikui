/** @file tkui_combo_model.h @brief Independent ownership of UTF-8 items in ComboBox. */
#ifndef TACTIK_CORE_COMBO_MODEL_H
#define TACTIK_CORE_COMBO_MODEL_H
#include "tactik/tui.h"
#include <stdint.h>

#ifdef __cplusplus
extern "C"
{
#endif

/** @brief The model owns strict UTF-8 text; data is borrowed and never released. */
typedef struct tkui_combo_item
{
    char *text;
    void *data;
} tkui_combo_item;

/**
 * @brief The owner list without font, window, editor and selected index.
 * @note Null write is allowed. Items are read-only until the next mutation. revision changes on
 * mutation, skips zero; errors save all resources and generation.
 */
typedef struct tkui_combo_model
{
    tkui_combo_item *items;
    int count, capacity;
    uint64_t revision;
} tkui_combo_model;

/**
 * @brief Initializes an empty model without allocating memory.
 * @param model Mandatory entry without own resources.
 * @return Returns nothing; initial generation 1.
 */
void tkui_core_combo_model_init(tkui_combo_model *model);

/**
 * @brief Releases the strings and array, keeping the borrowed data.
 * @param model Null/live model or NULL; re-release allowed.
 * @return Returns nothing; the record is reset.
 */
void tkui_core_combo_model_dispose(tkui_combo_model *model);

/**
 * @brief Atomarly inserts a copy of the caption with the borrowed data.
 * @param model Mandatory zero/live model.
 * @param index Position; negative is limited to zero, greater than count is the end of the list.
 * @param text Strict UTF-8 or NULL for empty string; model string aliases are allowed.
 * @param data A user pointer is either invalid or NULL.
 * @return OK or ARGUMENT/MEMORY; fail saves pointers, contents, and revision.
 */
tkui_status tkui_core_combo_model_insert(tkui_combo_model *model,
                                         int index,
                                         const char *text,
                                         void *data);

/**
 * @brief Atomically replaces the caption, while retaining the item's user data.
 * @param model A mandatory live model.
 * @param index Existing index 0..count-1.
 * @param text Strict UTF-8 or NULL for an empty string; alias is allowed, including substring.
 * @return OK or ARGUMENT/MEMORY; the same text does not allocate memory and does not change the revision.
 */
tkui_status tkui_core_combo_model_set_text(tkui_combo_model *model, int index, const char *text);

/**
 * @brief Removes an item without allocating memory and without releasing its data.
 * @param model A mandatory live model.
 * @param index Existing index 0..count-1.
 * @return OK or ARGUMENT if index is invalid/NULL; remaining items are kept in order.
 */
tkui_status tkui_core_combo_model_remove(tkui_combo_model *model, int index);

/**
 * @brief Replaces a faulty item binding without allocating memory.
 * @param model A mandatory live model.
 * @param index Existing index 0..count-1.
 * @param data A new borrowed pointer or NULL.
 * @return OK or ARGUMENT; identical pointer does not change revision.
 */
tkui_status tkui_core_combo_model_set_data(tkui_combo_model *model, int index, void *data);

#ifdef __cplusplus
}
#endif
#endif
