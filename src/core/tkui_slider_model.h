/** @file tkui_slider_model.h @brief Portable UTF-8 interpolation and numeric binding Slider. */
#ifndef TACTIK_CORE_SLIDER_MODEL_H
#define TACTIK_CORE_SLIDER_MODEL_H
#include "tactik/tkui_utf8_types.h"
#include <stdint.h>

#ifdef __cplusplus
extern "C"
{
#endif

/**
 * @brief The sole owner of the sorted snippets and copies of the strict UTF-8 captions.
 * @note The array and strings are read-only until the next actual replacement/dispose. Null
 * write is allowed. revision changes on replacement and skips zero on overflow.
 */
typedef struct tkui_slider_model
{
    tkui_slider_tick_utf8 *ticks;
    int count;
    uint64_t revision;
} tkui_slider_model;

/**
 * @brief Sets an empty model without allocating memory or font resources.
 * @param model A mandatory uninitialized record without its own resources.
 * @return Returns nothing; count=0, ticks=NULL, initial generation 1.
 */
void tkui_core_slider_model_init(tkui_slider_model *model);

/**
 * @brief Releases the array and all custom UTF-8 captions.
 * @param model Null/live model or NULL to be modified; outer strings are not changed.
 * @return Returns nothing; the record is reset and allowed to be reused.
 */
void tkui_core_slider_model_dispose(tkui_slider_model *model);

/**
 * @brief Atomically replaces strictly increasing interpolations regardless of the number range of the Slider.
 * @param model Mandatory zero/live model; sole owner of legacy resources.
 * @param ticks The copyable array count of elements; NULL is allowed if count=0. Own array and
 * captions are allowed as input; NULL caption is normalized to an empty string, UTF-8 strict.
 * @param count The number of elements 0..INT_MAX, int values must strictly increase.
 * @return OK or ARGUMENT/MEMORY; reject saves all pointers/bytes/revision of the old model.
 * Identical content does not allocate memory, does not change generation and references.
 */
tkui_status tkui_core_slider_model_set_ticks(tkui_slider_model *model,
                                             const tkui_slider_tick_utf8 *ticks,
                                             int count);

/**
 * @brief Finds the first hit with a given or large binary search.
 * @param model Borrowed null/live model or NULL for empty list.
 * @param value A desired value, including the entire int range.
 * @return Index 0..count, count if not; zero for NULL.
 */
int tkui_core_slider_model_lower_bound(const tkui_slider_model *model, int value);

/**
 * @brief Finds a semi-open range of intercepts within the Slider inclusion boundaries.
 * @param model Borrowing model or NULL for an empty list.
 * @param minimum Lower inclusion limit int
 * @param maximum Upper limit of inclusion; if maximum<minimum output [0,0].
 * @param first Required start output, not coinciding with end.
 * @param end Mandatory non-exclusive end output, not matched by first.
 * @return Returns nothing; resources and the order of hits remain unchanged.
 */
void tkui_core_slider_model_bounds(
    const tkui_slider_model *model, int minimum, int maximum, int *first, int *end);

/**
 * @brief Binds the value to the nearest own or regular match.
 * @param model Borrowing model or NULL; if no visible intercepts are used interval.
 * @param minimum Lower inclusion limit int
 * @param maximum Upper inclusion limit; incorrect range retains value.
 * @param value A value pre-limited by a permissible range.
 * @param interval Regular step 0..INT_MAX, negative disables regular scale.
 * @param enabled A non-zero value allows binding; zero only limits the range.
 * @return The value in the range; if the distances are equal, the lower one is selected, as in native.
 */
int tkui_core_slider_model_snap(
    const tkui_slider_model *model, int minimum, int maximum, int value, int interval, int enabled);

/**
 * @brief Finds the neighboring mark without overriding the regular scale of the full int range.
 * @param model Borrowing model or NULL for regular scale.
 * @param minimum Lower inclusion limit int
 * @param maximum Upper inclusion limit; incorrect range retains value.
 * @param value A value that is pre-limited by a range.
 * @param interval Regular step 0..INT_MAX, negative disables regular markers.
 * @param direction Positive value increases, negative value decreases, zero value retains.
 * @return Adjacent own/regular mark or boundary, value when no movement.
 */
int tkui_core_slider_model_adjacent(const tkui_slider_model *model,
                                    int minimum,
                                    int maximum,
                                    int value,
                                    int interval,
                                    int direction);

#ifdef __cplusplus
}
#endif
#endif
