/** @file tkui_list_model.h @brief A master UTF-8 row and column model of ListView/ListBox. */
#ifndef TACTIK_CORE_LIST_MODEL_H
#define TACTIK_CORE_LIST_MODEL_H
#include "tactik/tui.h"
#include <stdint.h>
#ifdef __cplusplus
extern "C"
{
#endif
/** @brief Own cells; missing cells are empty, data is borrowed, selected is 0/1. */
typedef struct tkui_core_list_row
{
    char **cells;
    int cell_count;
    void *data;
    int selected;
} tkui_core_list_row;

/** @brief A custom header; width in DIP, order contains the logical index of the visible position. */
typedef struct tkui_core_list_column
{
    char *text;
    int width;
    tkui_text_align alignment;
    int order;
} tkui_core_list_column;

/**
 * @brief Model without backend; null write is allowed, arrays are read-only.
 * @note Mutations change revision, omitting zero; errors preserve pointers and generation. The
 * main cell exists without columns. Selection/sorting and callbacks are agreed by the caller.
 */
typedef struct tkui_list_model
{
    tkui_core_list_row *rows;
    tkui_core_list_column *columns;
    int count, capacity, column_count, column_capacity;
    uint64_t revision;
} tkui_list_model;

/**
 * @brief Initializes an empty model without resources.
 * @param model Mandatory entry without own resources.
 * @return Returns nothing; initial generation 1.
 */
void tkui_core_list_model_init(tkui_list_model *model);

/**
 * @brief Removes all rows, but retains columns.
 * @param model Null/live model or NULL.
 * @return Returns nothing; data is not released, NULL is ignored.
 */
void tkui_core_list_model_clear(tkui_list_model *model);

/**
 * @brief Removes columns and extra cells while preserving the basic captions.
 * @param model Null/live model or NULL.
 * @return Returns nothing; strings, data, and selected are preserved, no allocations.
 */
void tkui_core_list_model_clear_columns(tkui_list_model *model);

/**
 * @brief Releases the model and reset the record.
 * @param model Null/live model or NULL.
 * @return Returns nothing; borrowed data is not released.
 */
void tkui_core_list_model_dispose(tkui_list_model *model);

/**
 * @brief Creates an independent copy for test mutation and preparation of backend resources.
 * @param source A valid null/live model, not NULL; remains unchanged.
 * @param result Null/live model of the destination, not NULL; previous resources are replaced on success.
 * @return OK or ARGUMENT/MEMORY; in case of error both models are invariant, alias
 * source=result is allowed. Rows, columns, selection and revision are copied; data remains
 * borrowed. The capacity of the copy may vary. The generation of the copy is intended to
 * continue the source transaction.
 */
tkui_status tkui_core_list_model_clone(const tkui_list_model *source, tkui_list_model *result);

/**
 * @brief Inserts an unselected row with one base cell.
 * @param model Null/live model, not NULL.
 * @param index Position limited by the range 0..count.
 * @param text The copyable string is strict UTF-8 or NULL for empty; internal alias is allowed.
 * @param data Borrowed pointer or NULL.
 * @return OK or ARGUMENT/MEMORY; error saves all strings and capacity.
 */
tkui_status tkui_core_list_model_insert(tkui_list_model *model,
                                        int index,
                                        const char *text,
                                        void *data);

/**
 * @brief Removes an existing row without allocations.
 * @param model A live model, not NULL.
 * @param index Index 0..count-1.
 * @return OK or ARGUMENT; data is not released, the caller agrees to the choice.
 */
tkui_status tkui_core_list_model_remove(tkui_list_model *model, int index);

/**
 * @brief Reads the cell, including any empty extra cells not yet selected.
 * @param model A live model, not NULL.
 * @param index The string index is 0..count-1.
 * @param column Zero or index of an existing column.
 * @return Borrowed UTF-8 before mutation; empty string for missing cell, NULL on error.
 */
const char *tkui_core_list_model_cell(const tkui_list_model *model, int index, int column);

/**
 * @brief Atomically replaces a cell and expands the string array if necessary.
 * @param model A live model, not NULL.
 * @param index The string index is 0..count-1.
 * @param column Zero or index of an existing column.
 * @param text Copyable strict UTF-8 or NULL for empty; alias allowed.
 * @return OK or ARGUMENT/MEMORY; error saves text, pointers, and generation.
 */
tkui_status tkui_core_list_model_set_cell(tkui_list_model *model,
                                          int index,
                                          int column,
                                          const char *text);

/**
 * @brief Adds a column without creating additional rows cells.
 * @param model Null/live model, not NULL.
 * @param text Copyable strict UTF-8 or NULL for empty; alias allowed.
 * @param width Width 1..16000 DIP.
 * @param alignment LEFT/CENTER/RIGHT.
 * @return OK or ARGUMENT/MEMORY; error preserves headers, order, and capacity.
 */
tkui_status tkui_core_list_model_add_column(tkui_list_model *model,
                                            const char *text,
                                            int width,
                                            tkui_text_align alignment);

/**
 * @brief Atomically replaces the properties of a logical column, preserving the order.
 * @param model A live model, not NULL.
 * @param column The index of an existing column.
 * @param text The copyable string is strict UTF-8 or NULL; aliases are allowed.
 * @param width Width 1..16000 DIP.
 * @param alignment LEFT/CENTER/RIGHT.
 * @return OK or ARGUMENT/MEMORY; error saves all properties.
 */
tkui_status tkui_core_list_model_set_column(
    tkui_list_model *model, int column, const char *text, int width, tkui_text_align alignment);

/**
 * @brief Checks for complete rearrangement before changing the visual order.
 * @param model Null/live model, not NULL.
 * @param order Borrowed count array of indices, NULL allowed only at count=0.
 * @param count The number of existing columns.
 * @return OK or ARGUMENT; no allocations, wrong order does not change the model.
 */
tkui_status tkui_core_list_model_order(tkui_list_model *model, const int *order, int count);

#ifdef __cplusplus
}
#endif
#endif
