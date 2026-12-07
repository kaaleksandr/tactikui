/** @file tkui_case_fold_internal.h @brief General Unicode case comparison for search. */
#ifndef TACTIK_CORE_CASE_FOLD_INTERNAL_H
#define TACTIK_CORE_CASE_FOLD_INTERNAL_H
#include <stdint.h>
#ifdef __cplusplus
extern "C"
{
#endif
/**
 * @brief Calculates Unicode 17 simple C/S fold without normalization and locale.
 * @param character A valid Unicode scalar; ownership is not passed.
 * @return The corresponding scalar or input value if no display.
 */
uint32_t tkui_core_case_fold(uint32_t character);
/**
 * @brief Compares strict UTF-8 strings by Unicode simple fold and scalar order.
 * @param left The first valid string with zero, not NULL.
 * @param right The second valid string with zero, not NULL.
 * @return -1/0/1; without locale, normalization, and allocations.
 */
int tkui_core_utf8_case_compare(const char *left, const char *right);
#ifdef __cplusplus
}
#endif
#endif
