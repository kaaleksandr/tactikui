/** @file tkui_number_text.h @brief NumberBox text operations without SDK and localization. */
#ifndef TACTIK_CORE_TKUI_NUMBER_TEXT_H
#define TACTIK_CORE_TKUI_NUMBER_TEXT_H
#include <stddef.h>
#ifdef __cplusplus
extern "C"
{
#endif

/** @brief The maximum length of a numeric input without a terminating NUL. */
enum
{
    TKUI_NUMBER_TEXT_LIMIT = 4096
};

/**
 * @brief Parses an ASCII number or expression with a decimal point and an e/E indicator.
 * @param text Borrowing string with zero up to 4096 bytes; NULL and non-ASCII are rejected.
 * @param accepts_expression Allows +, -, *, /, ^ and parentheses when value is non-zero.
 * @param value Not NULL; returns a finite number or NaN for an empty string; error does not change it.
 * @return 1 if full, otherwise 0; no allocations and no reference to the locale.
 */
int tkui_core_number_parse(const char *text, int accepts_expression, double *value);

/**
 * @brief Formats the number in ASCII with a decimal point; NaN returns an empty string.
 * @param value A finite number or NaN; Infinity is rejected, both zeros are written as 0.
 * @param text Caller buffer or NULL for request size; ownership is not passed.
 * @param capacity The capacity of text in bytes with zero; the small buffer is not changed.
 * @return Required capacity with zero (no more than 40) or 0 if Infinity.
 */
size_t tkui_core_number_format(double value, char *text, size_t capacity);

#ifdef __cplusplus
}
#endif
#endif
