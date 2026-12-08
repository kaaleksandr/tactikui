/** @file tkui_list_model.c @brief Atomic UTF-8 rows, cells, and columns without window resources. */
#include "tkui_list_model.h"
#include <tactik/tkui_unicode.h>
#include <limits.h>
#include <string.h>

/**
 * @brief Advances a generation after a completed mutation.
 * @param model A live, variable model, not NULL.
 * @return Returns nothing; zero generation is skipped.
 */
static void changed(tkui_list_model *model)
{
    if (!++model->revision)
    {
        model->revision = 1;
    }
}

/**
 * @brief Copy valid UTF-8, allowing an alias of its own string.
 * @param text A strict string with zero, not NULL.
 * @return A custom copy for tkui_free or NULL if memory is out.
 */
static char *copy_text(const char *text)
{
    size_t size = strlen(text);
    char *copy = size < SIZE_MAX ? (char *)tkui_alloc(size + 1) : NULL;
    if (copy)
    {
        memcpy(copy, text, size + 1);
    }
    return copy;
}

/**
 * @brief Calculates the safe growth of an array.
 * @param count Current number of items, 0..INT_MAX.
 * @param capacity Current capacity is not less than count.
 * @param size The size of a single element in bytes, greater than zero.
 * @return New capacity or 0 if no element can be added.
 */
static int capacity_for(int count, int capacity, size_t size)
{
    if (count == INT_MAX || (size_t)count + 1 > SIZE_MAX / size)
    {
        return 0;
    }
    if (count < capacity)
    {
        return capacity;
    }
    if (!capacity && SIZE_MAX / size >= 8)
    {
        return 8;
    }
    return capacity <= INT_MAX / 2 && (size_t)capacity * 2 <= SIZE_MAX / size ? capacity * 2
                                                                              : count + 1;
}

/**
 * @brief Releases the own cells of the row.
 * @param row Live/null record, not NULL.
 * @return Returns nothing; data is not released, the record is reset.
 */
static void dispose_row(tkui_core_list_row *row)
{
    int column;
    for (column = 0; column < row->cell_count; ++column)
    {
        tkui_free(row->cells[column]);
    }
    tkui_free(row->cells);
    memset(row, 0, sizeof(*row));
}

/**
 * @brief Initializes an empty model without resources.
 * @param model Mandatory entry without own resources.
 * @return Returns nothing; initial generation 1.
 */
void tkui_core_list_model_init(tkui_list_model *model)
{
    memset(model, 0, sizeof(*model));
    model->revision = 1;
}

/**
 * @brief Removes all rows, but retains columns.
 * @param model Null/live model or NULL.
 * @return Returns nothing; data is not released, NULL is ignored.
 */
void tkui_core_list_model_clear(tkui_list_model *model)
{
    int index;
    if (!model)
    {
        return;
    }
    for (index = 0; index < model->count; ++index)
    {
        dispose_row(&model->rows[index]);
    }
    tkui_free(model->rows);
    model->rows = NULL;
    model->count = model->capacity = 0;
    changed(model);
}

/**
 * @brief Removes columns and extra cells while preserving the basic captions.
 * @param model Null/live model or NULL.
 * @return Returns nothing; strings, data, and selected are preserved, no allocations.
 */
void tkui_core_list_model_clear_columns(tkui_list_model *model)
{
    int index, column;
    if (!model)
    {
        return;
    }
    for (column = 0; column < model->column_count; ++column)
    {
        tkui_free(model->columns[column].text);
    }
    tkui_free(model->columns);
    model->columns = NULL;
    model->column_count = model->column_capacity = 0;
    for (index = 0; index < model->count; ++index)
    {
        tkui_core_list_row *row = &model->rows[index];
        for (column = 1; column < row->cell_count; ++column)
        {
            tkui_free(row->cells[column]);
            row->cells[column] = NULL;
        }
        row->cell_count = 1;
    }
    changed(model);
}

/**
 * @brief Releases the model and reset the record.
 * @param model Null/live model or NULL.
 * @return Returns nothing; borrowed data is not released.
 */
void tkui_core_list_model_dispose(tkui_list_model *model)
{
    if (model)
    {
        tkui_core_list_model_clear(model);
        tkui_core_list_model_clear_columns(model);
        memset(model, 0, sizeof(*model));
    }
}

/**
 * @brief Copies the row and column tables and each owned string into an independent model.
 * @param source Valid, possibly empty source model. Must be non-NULL.
 * @param result Initialized or zeroed destination. Passing the source itself is allowed.
 * @return OK on success, ARGUMENT for a NULL model, or MEMORY on allocation failure.
 * Both models remain intact on failure. User data pointers remain borrowed.
 */
tkui_status tkui_core_list_model_clone(const tkui_list_model *source, tkui_list_model *result)
{
    tkui_list_model copy = { 0 };
    int row, column;
    if (!source || !result)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    if (source == result)
    {
        return TKUI_OK;
    }

    if (source->column_count)
    {
        copy.column_capacity = source->column_capacity;
        copy.columns = tkui_alloc((size_t)copy.column_capacity * sizeof(*copy.columns));
        if (!copy.columns)
        {
            goto failure;
        }
    }
    for (column = 0; column < source->column_count; ++column)
    {
        copy.columns[column] = source->columns[column];
        copy.columns[column].text = copy_text(source->columns[column].text);
        if (!copy.columns[column].text)
        {
            goto failure;
        }
        ++copy.column_count;
    }

    if (source->count)
    {
        /* Retain room for appends, but release excess capacity after large removals. */
        copy.capacity = source->count < source->capacity / 2 ? source->count : source->capacity;
        copy.rows = tkui_alloc((size_t)copy.capacity * sizeof(*copy.rows));
        if (!copy.rows)
        {
            goto failure;
        }
    }
    for (row = 0; row < source->count; ++row)
    {
        const tkui_core_list_row *item = &source->rows[row];
        tkui_core_list_row *target = &copy.rows[row];
        *target = *item;
        target->cells = tkui_alloc((size_t)item->cell_count * sizeof(*target->cells));
        if (!target->cells)
        {
            goto failure;
        }
        /* Zeroed slots keep sparse cells empty and allow disposal of an incomplete row. */
        ++copy.count;
        for (column = 0; column < item->cell_count; ++column)
        {
            if (item->cells[column])
            {
                target->cells[column] = copy_text(item->cells[column]);
                if (!target->cells[column])
                {
                    goto failure;
                }
            }
        }
    }

    copy.revision = source->revision;
    tkui_core_list_model_dispose(result);
    *result = copy;
    return TKUI_OK;
failure:
    tkui_core_list_model_dispose(&copy);
    return TKUI_ERROR_MEMORY;
}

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
                                        void *data)
{
    tkui_core_list_row row = { 0 }, *rows;
    int capacity;
    text = text ? text : "";
    if (!model || !tkui_utf8_validate(text))
    {
        return TKUI_ERROR_ARGUMENT;
    }
    capacity = capacity_for(model->count, model->capacity, sizeof(*rows));
    if (!capacity)
    {
        return TKUI_ERROR_MEMORY;
    }
    row.cells = (char **)tkui_alloc(sizeof(*row.cells));
    if (!row.cells)
    {
        return TKUI_ERROR_MEMORY;
    }
    row.cells[0] = copy_text(text);
    row.cell_count = 1;
    row.data = data;
    if (!row.cells[0])
    {
        dispose_row(&row);
        return TKUI_ERROR_MEMORY;
    }
    rows = model->rows;
    if (capacity != model->capacity)
    {
        rows = (tkui_core_list_row *)tkui_alloc((size_t)capacity * sizeof(*rows));
        if (!rows)
        {
            dispose_row(&row);
            return TKUI_ERROR_MEMORY;
        }
        if (model->count)
        {
            memcpy(rows, model->rows, (size_t)model->count * sizeof(*rows));
        }
    }
    index = index < 0 ? 0 : (index > model->count ? model->count : index);
    memmove(rows + index + 1, rows + index, (size_t)(model->count - index) * sizeof(*rows));
    rows[index] = row;
    if (rows != model->rows)
    {
        tkui_free(model->rows);
    }
    model->rows = rows;
    model->capacity = capacity;
    ++model->count;
    changed(model);
    return TKUI_OK;
}

/**
 * @brief Removes an existing row without allocations.
 * @param model A live model, not NULL.
 * @param index Index 0..count-1.
 * @return OK or ARGUMENT; data is not released, the caller agrees to the choice.
 */
tkui_status tkui_core_list_model_remove(tkui_list_model *model, int index)
{
    if (!model || index < 0 || index >= model->count)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    dispose_row(&model->rows[index]);
    --model->count;
    memmove(model->rows + index,
            model->rows + index + 1,
            (size_t)(model->count - index) * sizeof(*model->rows));
    memset(model->rows + model->count, 0, sizeof(*model->rows));
    changed(model);
    return TKUI_OK;
}

/**
 * @brief Reads the cell, including any empty extra cells not yet selected.
 * @param model A live model, not NULL.
 * @param index The string index is 0..count-1.
 * @param column Zero or index of an existing column.
 * @return Borrowed UTF-8 before mutation; empty string for missing cell, NULL on error.
 */
const char *tkui_core_list_model_cell(const tkui_list_model *model, int index, int column)
{
    const tkui_core_list_row *row;
    if (!model || index < 0 || index >= model->count || column < 0 ||
        (column && column >= model->column_count))
    {
        return NULL;
    }
    row = &model->rows[index];
    return column < row->cell_count && row->cells[column] ? row->cells[column] : "";
}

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
                                          const char *text)
{
    tkui_core_list_row *row;
    char *copy, **cells;
    text = text ? text : "";
    if (!tkui_core_list_model_cell(model, index, column) || !tkui_utf8_validate(text))
    {
        return TKUI_ERROR_ARGUMENT;
    }
    if ((size_t)column + 1 > SIZE_MAX / sizeof(*cells))
    {
        return TKUI_ERROR_MEMORY;
    }
    copy = copy_text(text);
    if (!copy)
    {
        return TKUI_ERROR_MEMORY;
    }
    row = &model->rows[index];
    cells = row->cells;
    if (column >= row->cell_count)
    {
        cells = (char **)tkui_alloc(((size_t)column + 1) * sizeof(*cells));
        if (!cells)
        {
            tkui_free(copy);
            return TKUI_ERROR_MEMORY;
        }
        memset(cells, 0, ((size_t)column + 1) * sizeof(*cells));
        memcpy(cells, row->cells, (size_t)row->cell_count * sizeof(*cells));
        tkui_free(row->cells);
        row->cells = cells;
        row->cell_count = column + 1;
    }
    tkui_free(cells[column]);
    cells[column] = copy;
    changed(model);
    return TKUI_OK;
}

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
                                            tkui_text_align alignment)
{
    tkui_core_list_column *columns;
    char *copy;
    int capacity, index;
    text = text ? text : "";
    if (!model || !tkui_utf8_validate(text) || width < 1 || width > 16000 ||
        alignment < TKUI_TEXT_LEFT || alignment > TKUI_TEXT_RIGHT)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    capacity = capacity_for(model->column_count, model->column_capacity, sizeof(*columns));
    if (!capacity)
    {
        return TKUI_ERROR_MEMORY;
    }
    copy = copy_text(text);
    if (!copy)
    {
        return TKUI_ERROR_MEMORY;
    }
    columns = model->columns;
    if (capacity != model->column_capacity)
    {
        columns = (tkui_core_list_column *)tkui_alloc((size_t)capacity * sizeof(*columns));
        if (!columns)
        {
            tkui_free(copy);
            return TKUI_ERROR_MEMORY;
        }
        if (model->column_count)
        {
            memcpy(columns, model->columns, (size_t)model->column_count * sizeof(*columns));
        }
        tkui_free(model->columns);
    }
    index = model->column_count++;
    columns[index].text = copy;
    columns[index].width = width;
    columns[index].alignment = alignment;
    columns[index].order = index;
    model->columns = columns;
    model->column_capacity = capacity;
    changed(model);
    return TKUI_OK;
}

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
    tkui_list_model *model, int column, const char *text, int width, tkui_text_align alignment)
{
    char *copy;
    text = text ? text : "";
    if (!model || column < 0 || column >= model->column_count || !tkui_utf8_validate(text) ||
        width < 1 || width > 16000 || alignment < TKUI_TEXT_LEFT || alignment > TKUI_TEXT_RIGHT)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    copy = copy_text(text);
    if (!copy)
    {
        return TKUI_ERROR_MEMORY;
    }
    tkui_free(model->columns[column].text);
    model->columns[column].text = copy;
    model->columns[column].width = width;
    model->columns[column].alignment = alignment;
    changed(model);
    return TKUI_OK;
}

/**
 * @brief Checks for complete rearrangement before changing the visual order.
 * @param model Null/live model, not NULL.
 * @param order Borrowed count array of indices, NULL allowed only at count=0.
 * @param count The number of existing columns.
 * @return OK or ARGUMENT; no allocations, wrong order does not change the model.
 */
tkui_status tkui_core_list_model_order(tkui_list_model *model, const int *order, int count)
{
    int position, earlier;
    if (!model || count != model->column_count || (count && !order))
    {
        return TKUI_ERROR_ARGUMENT;
    }
    for (position = 0; position < count; ++position)
    {
        if (order[position] < 0 || order[position] >= count)
        {
            return TKUI_ERROR_ARGUMENT;
        }
        for (earlier = 0; earlier < position; ++earlier)
        {
            if (order[position] == order[earlier])
            {
                return TKUI_ERROR_ARGUMENT;
            }
        }
    }
    for (position = 0; position < count; ++position)
    {
        model->columns[position].order = order[position];
    }
    changed(model);
    return TKUI_OK;
}
