/** @file tkui_tree_projection.c @brief Atomic projection of visible strings and TreeView ID constants. */
#include "tkui_tree_model.h"
#include <string.h>

/**
 * @brief Releases a single row buffer and back card.
 * @param projection Zero/live projection or NULL.
 * @return Returns nothing; the source model is not read, the record is reset.
 */
void tkui_core_tree_projection_dispose(tkui_tree_projection *projection)
{
    if (projection)
    {
        tkui_free(projection->rows);
        memset(projection, 0, sizeof(*projection));
    }
}

/**
 * @brief Prepares independent ID/depths and reverse indexes before replacing the previous snapshot.
 * @param model Initialized model, not NULL; remains unchanged until returned.
 * @param result Zero/live projection, not NULL; previous image is saved in case of error.
 * @return OK or ARGUMENT/MEMORY; an empty model without history ID does not allocate memory.
 * @note An empty snapshot is published before bypassing arrays; other paths have a shared buffer allocated.
 */
tkui_status tkui_core_tree_projection_build(const tkui_tree_model *model,
                                            tkui_tree_projection *result)
{
    tkui_tree_projection copy = { 0 };
    size_t row_bytes, index_bytes;
    int item, index = 0;
    if (!model || !result)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    for (item = tkui_core_tree_model_next(model, -1, 1); item >= 0;
         item = tkui_core_tree_model_next(model, item, 1))
    {
        ++copy.count;
    }
    if ((size_t)copy.count > SIZE_MAX / sizeof(*copy.rows) ||
        (size_t)model->next_id > SIZE_MAX / sizeof(*copy.indices))
    {
        return TKUI_ERROR_MEMORY;
    }
    row_bytes = (size_t)copy.count * sizeof(*copy.rows);
    index_bytes = (size_t)model->next_id * sizeof(*copy.indices);
    if (row_bytes > SIZE_MAX - index_bytes)
    {
        return TKUI_ERROR_MEMORY;
    }
    copy.next_id = model->next_id;
    copy.revision = model->revision;
    if (!row_bytes && !index_bytes)
    {
        /* A model without rows and history IDs has no array to fill. */
        tkui_core_tree_projection_dispose(result);
        *result = copy;
        return TKUI_OK;
    }
    copy.rows = (tkui_core_tree_row *)tkui_alloc(row_bytes + index_bytes);
    if (!copy.rows)
    {
        return TKUI_ERROR_MEMORY;
    }
    /* The string consists of two int, so the end of the array is also aligned for the back map. */
    copy.indices = (int *)((unsigned char *)copy.rows + row_bytes);
    for (item = 0; item < copy.next_id; ++item)
    {
        copy.indices[item] = -1;
    }
    for (item = tkui_core_tree_model_next(model, -1, 1); item >= 0;
         item = tkui_core_tree_model_next(model, item, 1))
    {
        copy.rows[index].item = item;
        copy.rows[index].depth = model->items[item].depth;
        copy.indices[item] = index;
        ++index;
    }
    tkui_core_tree_projection_dispose(result);
    *result = copy;
    return TKUI_OK;
}

/**
 * @brief Reads the reverse index without referring to the model.
 * @param projection Zero/live projection or NULL.
 * @param item A persistent ID from build time.
 * @return The index of the visible string or -1 for a hidden/remote/unknown host.
 */
int tkui_core_tree_projection_index(const tkui_tree_projection *projection, int item)
{
    return projection && item >= 0 && item < projection->next_id ? projection->indices[item] : -1;
}
