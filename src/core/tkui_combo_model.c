/** @file tkui_combo_model.c @brief Atomic operations of UTF-8 list of items without backend. */
#include "tkui_combo_model.h"
#include <tactik/tkui_unicode.h>
#include <limits.h>
#include <string.h>

/**
 * @brief Advances a generation after a completed mutation.
 * @param model Mandatory variable model.
 * @return Returns nothing; zero is omitted in overflow.
 */
static void changed(tkui_combo_model *model)
{
    ++model->revision;
    if (!model->revision)
    {
        model->revision = 1;
    }
}

/**
 * @brief Copy a null-terminated string that has already been checked.
 * @param text Required string; the caller checks for UTF-8.
 * @return A custom copy for tkui_free or NULL if memory is out.
 */
static char *copy_text(const char *text)
{
    size_t bytes = strlen(text);
    char *copy = bytes < SIZE_MAX ? (char *)tkui_alloc(bytes + 1) : NULL;
    if (copy)
    {
        memcpy(copy, text, bytes + 1);
    }
    return copy;
}

/**
 * @brief Creates an empty model without calling the window system.
 * @param model Required entry without resources.
 * @return Returns nothing; the generation starts at 1.
 */
void tkui_core_combo_model_init(tkui_combo_model *model)
{
    memset(model, 0, sizeof(*model));
    model->revision = 1;
}

/**
 * @brief Frees up its own resources and reset the model.
 * @param model Null/live record or NULL.
 * @return Returns nothing; user data is not released.
 */
void tkui_core_combo_model_dispose(tkui_combo_model *model)
{
    if (model)
    {
        int index;
        for (index = 0; index < model->count; ++index)
        {
            tkui_free(model->items[index].text);
        }
        tkui_free(model->items);
        memset(model, 0, sizeof(*model));
    }
}

/**
 * @brief Prepares the string and the required array before changing the live model.
 * @param model Mandatory zero/live model.
 * @param index Position with a limit of 0..count.
 * @param text Strict UTF-8 or NULL; internal aliases allowed.
 * @param data Borrowed user pointer or NULL.
 * @return OK or ARGUMENT/MEMORY; reject completely preserves the previous model.
 */
tkui_status tkui_core_combo_model_insert(tkui_combo_model *model,
                                         int index,
                                         const char *text,
                                         void *data)
{
    char *copy;
    tkui_combo_item *items;
    int capacity, position;
    text = text ? text : "";
    if (!model || !tkui_utf8_validate(text))
    {
        return TKUI_ERROR_ARGUMENT;
    }
    if (model->count == INT_MAX || (size_t)model->count + 1 > SIZE_MAX / sizeof(*items))
    {
        return TKUI_ERROR_MEMORY;
    }
    copy = copy_text(text);
    if (!copy)
    {
        return TKUI_ERROR_MEMORY;
    }
    items = model->items;
    capacity = model->capacity;
    if (model->count == capacity)
    {
        capacity = capacity == 0 ? 8
                                 : (capacity <= INT_MAX / 2 &&
                                            (size_t)capacity * 2 <= SIZE_MAX / sizeof(*items)
                                        ? capacity * 2
                                        : model->count + 1);
        items = (tkui_combo_item *)tkui_alloc((size_t)capacity * sizeof(*items));
        if (!items)
        {
            tkui_free(copy);
            return TKUI_ERROR_MEMORY;
        }
        if (model->count)
        {
            memcpy(items, model->items, (size_t)model->count * sizeof(*items));
        }
    }
    index = index < 0 ? 0 : (index > model->count ? model->count : index);
    /* The string was copied before moving the array: aliases of the own item are allowed. */
    for (position = model->count; position > index; --position)
    {
        items[position] = items[position - 1];
    }
    items[index].text = copy;
    items[index].data = data;
    if (items != model->items)
    {
        tkui_free(model->items);
    }
    model->items = items;
    model->capacity = capacity;
    ++model->count;
    changed(model);
    return TKUI_OK;
}

/**
 * @brief Replaces the caption after successful copying, while retaining the remaining properties.
 * @param model A mandatory live model.
 * @param index Index of an existing item.
 * @param text Strict UTF-8 or NULL; alias of own string allowed.
 * @return OK or ARGUMENT/MEMORY; the same string preserves the pointer and generation.
 */
tkui_status tkui_core_combo_model_set_text(tkui_combo_model *model, int index, const char *text)
{
    char *copy;
    text = text ? text : "";
    if (!model || index < 0 || index >= model->count || !tkui_utf8_validate(text))
    {
        return TKUI_ERROR_ARGUMENT;
    }
    if (!strcmp(model->items[index].text, text))
    {
        return TKUI_OK;
    }
    copy = copy_text(text);
    if (!copy)
    {
        return TKUI_ERROR_MEMORY;
    }
    tkui_free(model->items[index].text);
    model->items[index].text = copy;
    changed(model);
    return TKUI_OK;
}

/**
 * @brief Delete its own row and move the remaining items.
 * @param model A mandatory live model.
 * @param index Existing index 0..count-1.
 * @return OK or ARGUMENT; data is not released, memory is not allocated.
 */
tkui_status tkui_core_combo_model_remove(tkui_combo_model *model, int index)
{
    if (!model || index < 0 || index >= model->count)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    tkui_free(model->items[index].text);
    --model->count;
    for (; index < model->count; ++index)
    {
        model->items[index] = model->items[index + 1];
    }
    /* Do not leave the hanging pointers behind the logical end of the array. */
    memset(model->items + model->count, 0, sizeof(*model->items));
    changed(model);
    return TKUI_OK;
}

/**
 * @brief Updates borrowed data without changing the caption or order.
 * @param model A mandatory live model.
 * @param index Existing index 0..count-1.
 * @param data Borrowed pointer or NULL.
 * @return OK or ARGUMENT; previous data is not released.
 */
tkui_status tkui_core_combo_model_set_data(tkui_combo_model *model, int index, void *data)
{
    if (!model || index < 0 || index >= model->count)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    if (model->items[index].data != data)
    {
        model->items[index].data = data;
        changed(model);
    }
    return TKUI_OK;
}
