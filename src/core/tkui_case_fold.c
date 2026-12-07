/** @file tkui_case_fold.c @brief Common Unicode simple case fold without locale. */
#include "tkui_case_fold_internal.h"
#include <stddef.h>
#include <string.h>
#include "tkui_unicode_internal.h"
#include "tactik/tkui_unicode.h"

/** @brief Non-intersecting range with constant difference and source step 1 or 2. */
typedef struct menu_case_range
{
    uint32_t first, last;
    int32_t delta;
    unsigned step;
} menu_case_range;

#include "tkui_case_fold_data_internal.h"

/**
 * @brief Calculates a single-character C/S mapping without locale and system tables.
 * @param character A valid Unicode scalar.
 * @return Canonical simple case-fold scalar; missing in the table are displayed in itself.
 */
uint32_t tkui_core_case_fold(uint32_t character)
{
    size_t low = 0, high = sizeof(menu_case_ranges) / sizeof(menu_case_ranges[0]);
    while (low < high)
    {
        size_t middle = low + (high - low) / 2;
        const menu_case_range *range = &menu_case_ranges[middle];
        if (character < range->first)
        {
            high = middle;
        }
        else if (character > range->last)
        {
            low = middle + 1;
        }
        else
        {
            return (character - range->first) % range->step
                       ? character
                       : (uint32_t)((int32_t)character + range->delta);
        }
    }
    return character;
}

/**
 * @brief Compares two verified UTF-8 strings against Unicode simple-fold scalars.
 * @param left A borrowed valid string with zero, not NULL.
 * @param right A borrowed valid string with zero, not NULL.
 * @return -1, 0 or 1; does not apply normalization, locale, and multi-character full fold.
 */
int tkui_core_utf8_case_compare(const char *left, const char *right)
{
    size_t left_size = strlen(left), right_size = strlen(right);
    while (left_size && right_size)
    {
        uint32_t first, second;
        size_t first_bytes =
            tkui_utf8_decode_scalar((const unsigned char *)left, left_size, &first);
        size_t second_bytes =
            tkui_utf8_decode_scalar((const unsigned char *)right, right_size, &second);
        first = tkui_core_case_fold(first);
        second = tkui_core_case_fold(second);
        if (first != second)
        {
            return first < second ? -1 : 1;
        }
        left += first_bytes;
        right += second_bytes;
        left_size -= first_bytes;
        right_size -= second_bytes;
    }
    return left_size ? 1 : right_size ? -1 : 0;
}

/** @copydoc tkui_utf8_compare_folded */
int tkui_utf8_compare_folded(const char *left, const char *right, int *order)
{
    if (!order || !tkui_utf8_validate(left) || !tkui_utf8_validate(right))
    {
        return 0;
    }
    *order = tkui_core_utf8_case_compare(left, right);
    return 1;
}
