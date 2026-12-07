/** @file tkui_tree_search.c @brief Adapts the visible tree projection to the general prefix search. */
#include "tkui_tree_search.h"

/** @brief The source borrows the invariant model and its current projection before returning the search. */
typedef struct tree_search_source
{
    const tkui_tree_model *model;
    const tkui_tree_projection *projection;
} tree_search_source;

/**
 * @brief Reads the caption of the visible string without saving it or calling user code.
 * @param context Required borrowed tree_search_source with current projection.
 * @param index Checked index of visible string 0..count-1.
 * @return Borrowed UTF-8 caption before model change; NULL if communication is broken.
 */
static const char *tree_text(const void *context, int index)
{
    const tree_search_source *source = (const tree_search_source *)context;
    const tkui_core_tree_item *item =
        tkui_core_tree_model_item(source->model, source->projection->rows[index].item);
    return item ? item->text : NULL;
}

/**
 * @brief Link the persistent ID and visible index to a common Unicode search without allocations.
 * @param search Requires a null/live prefix state.
 * @param model Mandatory invariant model with active strings.
 * @param projection Mandatory current projection of the same model.
 * @param current Live ID or -1; hidden ID is treated as no visible string.
 * @param character The Unicode scalar entered; invalid values are ignored by the general search.
 * @param now Monotonic milliseconds; not read from the system clock inside the kernel.
 * @param result Required output ID or -1, including error.
 * @return OK or ARGUMENT; error does not change search, model, and projection.
 */
tkui_status tkui_core_tree_search_character(tkui_prefix_search *search,
                                            const tkui_tree_model *model,
                                            const tkui_tree_projection *projection,
                                            int current,
                                            uint32_t character,
                                            uint64_t now,
                                            int *result)
{
    tree_search_source context;
    tkui_prefix_source source;
    int index;
    if (result)
    {
        *result = -1;
    }
    if (!search || !model || !projection || !result || current < -1 ||
        (current >= 0 && !tkui_core_tree_model_item(model, current)) ||
        projection->revision != model->revision || projection->next_id != model->next_id)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    context.model = model;
    context.projection = projection;
    source.context = &context;
    source.text = tree_text;
    source.count = projection->count;
    source.revision = model->revision;
    index = tkui_core_prefix_search_character(
        search, &source, tkui_core_tree_projection_index(projection, current), character, now);
    if (index >= 0)
    {
        *result = projection->rows[index].item;
    }
    return TKUI_OK;
}
