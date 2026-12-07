/** @file tkui_slider_model.c @brief Mastering UTF-8 snapping and general rules of snapping Slider. */
#include "tkui_slider_model.h"
#include <tactik/tkui_unicode.h>
#include <string.h>

/**
 * @brief Specifies an empty independent model before publishing by the owner.
 * @param model Mandatory entry without own resources.
 * @return Returns nothing; no memory is allocated, initial generation equals 1.
 */
void tkui_core_slider_model_init(tkui_slider_model *model)
{
    memset(model, 0, sizeof(*model));
    model->revision = 1;
}

/**
 * @brief Releases only the own strings and the model array.
 * @param model Null/live model or NULL; external borrowings are invalid after return.
 * @return Returns nothing; the record is reset, redisposition is safe.
 */
void tkui_core_slider_model_dispose(tkui_slider_model *model)
{
    if (model)
    {
        int index;
        for (index = 0; index < model->count; ++index)
        {
            tkui_free((void *)model->ticks[index].label);
        }
        tkui_free(model->ticks);
        memset(model, 0, sizeof(*model));
    }
}

/**
 * @brief Prepares an independent list and publishes it only after all rows/allocations have been checked.
 * @param model Mandatory zero/live model with its own resources.
 * @param ticks Copyable traps; NULL allowed with count=0, current resource alias allowed.
 * @param count A non-negative number of strictly increasing values; UTF-8 captions or NULL.
 * @return OK or ARGUMENT/MEMORY with the old model being saved on failure.
 */
tkui_status tkui_core_slider_model_set_ticks(tkui_slider_model *model,
                                             const tkui_slider_tick_utf8 *ticks,
                                             int count)
{
    tkui_slider_model next = { 0 };
    int index, same;
    uint64_t revision;
    if (!model || count < 0 || (count && !ticks))
    {
        return TKUI_ERROR_ARGUMENT;
    }
    if ((size_t)count > SIZE_MAX / sizeof(*next.ticks))
    {
        return TKUI_ERROR_MEMORY;
    }
    same = count == model->count;
    for (index = 0; index < count; ++index)
    {
        const char *label = ticks[index].label ? ticks[index].label : "";
        if ((index && ticks[index].value <= ticks[index - 1].value) || !tkui_utf8_validate(label))
        {
            return TKUI_ERROR_ARGUMENT;
        }
        if (same && (ticks[index].value != model->ticks[index].value ||
                     strcmp(label, model->ticks[index].label)))
        {
            same = 0;
        }
    }
    if (same)
    {
        return TKUI_OK;
    }
    if (count)
    {
        next.ticks = (tkui_slider_tick_utf8 *)tkui_alloc((size_t)count * sizeof(*next.ticks));
        if (!next.ticks)
        {
            return TKUI_ERROR_MEMORY;
        }
        for (index = 0; index < count; ++index)
        {
            const char *label = ticks[index].label ? ticks[index].label : "";
            size_t bytes = strlen(label);
            char *copy = bytes < SIZE_MAX ? (char *)tkui_alloc(bytes + 1) : NULL;
            if (!copy)
            {
                tkui_core_slider_model_dispose(&next);
                return TKUI_ERROR_MEMORY;
            }
            memcpy(copy, label, bytes + 1);
            next.ticks[index].value = ticks[index].value;
            next.ticks[index].label = copy;
            ++next.count;
        }
    }
    revision = model->revision + 1;
    next.revision = revision ? revision : 1;
    /* All aliases of the source array and rows have already been copied before the previous owner was released. */
    tkui_core_slider_model_dispose(model);
    *model = next;
    return TKUI_OK;
}

/**
 * @brief Performs a binary search without arithmetic over user values.
 * @param model Borrowing model or NULL for an empty list.
 * @param value The desired value int.
 * @return First position with value or large value, count if not.
 */
int tkui_core_slider_model_lower_bound(const tkui_slider_model *model, int value)
{
    int first = 0, count = model ? model->count : 0;
    while (count > 0)
    {
        int half = count / 2, middle = first + half;
        if (model->ticks[middle].value < value)
        {
            first = middle + 1;
            count -= half + 1;
        }
        else
        {
            count = half;
        }
    }
    return first;
}

/**
 * @brief Selects only the own marks within the inclusive range of Slider.
 * @param model Borrowed model or NULL.
 * @param minimum Lower inclusion limit int
 * @param maximum Upper inclusion limit int
 * @param first Required start output, separate from end.
 * @param end A mandatory non-exclusive end output, separate from first.
 * @return Returns nothing; an incorrect range returns an empty [0,0].
 */
void tkui_core_slider_model_bounds(
    const tkui_slider_model *model, int minimum, int maximum, int *first, int *end)
{
    if (maximum < minimum)
    {
        *first = 0;
        *end = 0;
        return;
    }
    *first = tkui_core_slider_model_lower_bound(model, minimum);
    *end = tkui_core_slider_model_lower_bound(model, maximum);
    if (model && *end < model->count && model->ticks[*end].value == maximum)
    {
        ++*end;
    }
}

/**
 * @brief Limits the value to an inclusive permissible range without subtracting int.
 * @param value The initial numeric value.
 * @param minimum Lower limit int.
 * @param maximum The upper limit of the checked int, not less than minimum.
 * @return value or the nearest inclusion limit.
 */
static int slider_clamp(int value, int minimum, int maximum)
{
    if (value < minimum)
    {
        return minimum;
    }
    if (value > maximum)
    {
        return maximum;
    }
    return value;
}

/**
 * @brief Selects the nearest mark with the native equality of distance rule in favor of the lower one.
 * @param model Borrowed list or NULL for regular marks.
 * @param minimum Lower inclusion limit int
 * @param maximum Upper inclusion limit int, incorrect range retains value.
 * @param value The baseline value, limited by the range.
 * @param interval Positive regular step or negative disconnect.
 * @param enabled A non-zero value allows binding.
 * @return Value within the allowed range without memory allocation and model change.
 */
int tkui_core_slider_model_snap(
    const tkui_slider_model *model, int minimum, int maximum, int value, int interval, int enabled)
{
    int first, end, index, lower, upper;
    int64_t offset, remainder, next;
    if (minimum > maximum)
    {
        return value;
    }
    value = slider_clamp(value, minimum, maximum);
    if (!enabled)
    {
        return value;
    }
    tkui_core_slider_model_bounds(model, minimum, maximum, &first, &end);
    if (first < end)
    {
        index = tkui_core_slider_model_lower_bound(model, value);
        if (index <= first)
        {
            return model->ticks[first].value;
        }
        if (index >= end)
        {
            return model->ticks[end - 1].value;
        }
        lower = model->ticks[index - 1].value;
        upper = model->ticks[index].value;
    }
    else
    {
        if (interval <= 0)
        {
            return value;
        }
        offset = (int64_t)value - minimum;
        remainder = offset % interval;
        lower = (int)((int64_t)value - remainder);
        next = (int64_t)value + interval - remainder;
        upper = next >= maximum ? maximum : (int)next;
    }
    return (int64_t)value - lower <= (int64_t)upper - value ? lower : upper;
}

/**
 * @brief Selects the adjacent custom/regular marker without over-selecting a huge range.
 * @param model Borrowed list or NULL for regular marks.
 * @param minimum Lower inclusion limit int
 * @param maximum Upper inclusion limit int, incorrect range retains value.
 * @param value The baseline value, limited by the range.
 * @param interval Positive regular step or negative disconnect.
 * @param direction A directional sign, zero does not move the value.
 * @return Adjacent mark/boundary or value when not moving; model does not change.
 */
int tkui_core_slider_model_adjacent(const tkui_slider_model *model,
                                    int minimum,
                                    int maximum,
                                    int value,
                                    int interval,
                                    int direction)
{
    int first, end, index;
    int64_t offset, remainder, next;
    if (minimum > maximum)
    {
        return value;
    }
    value = slider_clamp(value, minimum, maximum);
    if (!direction)
    {
        return value;
    }
    tkui_core_slider_model_bounds(model, minimum, maximum, &first, &end);
    if (first < end)
    {
        index = tkui_core_slider_model_lower_bound(model, value);
        if (direction > 0)
        {
            if (index < end && model->ticks[index].value == value)
            {
                ++index;
            }
            if (index >= end)
            {
                return value;
            }
            index = slider_clamp(index, first, end - 1);
        }
        else
        {
            if (index <= first)
            {
                return value;
            }
            index = slider_clamp(index - 1, first, end - 1);
        }
        return model->ticks[index].value;
    }
    if (interval <= 0)
    {
        return value;
    }
    offset = (int64_t)value - minimum;
    remainder = offset % interval;
    next = direction > 0 ? (int64_t)value + interval - remainder
                         : (int64_t)value - (remainder ? remainder : interval);
    if (next <= minimum)
    {
        return minimum;
    }
    if (next >= maximum)
    {
        return maximum;
    }
    return (int)next;
}
