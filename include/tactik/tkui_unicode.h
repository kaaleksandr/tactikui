/**
 * @file tkui_unicode.h
 * @brief OS-independent strict UTF-8/UTF-16/wchar_t conversions and Unicode properties.
 */
#ifndef TACTIK_TKUI_UNICODE_H
#define TACTIK_TKUI_UNICODE_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C"
{
#endif

/**
 * @brief Checks the UTF-8 string without changing memory and allocations.
 * @param text Borrowing string with a zero at the end; NULL is considered an error.
 * @return 1 for valid UTF-8, including empty string; 0 for NULL or encoding error.
 */
int tkui_utf8_validate(const char *text);

/**
 * @brief Compares strict UTF-8 strings to Unicode scalars after simple case folding.
 * @param left The first borrowed string is UTF-8 with zero, NULL is not allowed.
 * @param right The second borrowed string is UTF-8 with zero, NULL is not allowed.
 * @param order Required output: -1, 0 or 1 for a string less, equal or greater than.
 * @return 1 on success, 0 on NULL or encoding error, leaving the previous value of order.
 * @note The comparison uses the Unicode library table, without locale, normalization, and
 *     allocations.
 */
int tkui_utf8_compare_folded(const char *left, const char *right, int *order);

/**
 * @brief Checks the Default_Ignorable_Code_Point property Unicode 17.0 without allocations.
 * @param codepoint Unicode scalar; surrogates and values above U+10FFFF are rejected.
 * @return 1 for default-ignorable, otherwise 0, including invalid scalars.
 * @note Used when selecting font: visible Format characters, such as U+0600, are not equalized
 * to default-ignorable. The implementation is part of the common Unicode table module.
 */
int tkui_unicode_is_default_ignorable(uint32_t codepoint);

/**
 * @brief Converts UTF-8 to UTF-16 or specifies the required capacity.
 * @param text Borrowing UTF-8 string with zero; NULL is not allowed.
 * @param buffer Output buffer without intersection with text; NULL requests size.
 * @param capacity The buffer capacity in uint16_t elements with zero; ignored for NULL.
 * @return Required capacity with zero; 0 for UTF-8 error or overflow. If error or insufficient
 * capacity, the buffer is not changed.
 */
size_t tkui_utf8_to_utf16(const char *text, uint16_t *buffer, size_t capacity);

/**
 * @brief Converts UTF-16 to UTF-8 or specifies the required capacity.
 * @param text Borrowing UTF-16 string with zero; NULL is not allowed.
 * @param buffer Output buffer without intersection with text; NULL requests size.
 * @param capacity The buffer capacity in bytes with zero; ignored for NULL.
 * @return The number of bytes required with zero; 0 for odd surrogate or overflow. In case of
 * error or insufficient capacity, the buffer is not changed.
 */
size_t tkui_utf16_to_utf8(const uint16_t *text, char *buffer, size_t capacity);
/**
 * @brief Converts UTF-8 to platform-specific wchar_t without locale and memory allocation.
 * @param text Borrowed UTF-8 with zero; NULL is not allowed.
 * @param buffer Non-intersecting output or NULL for size request.
 * @param capacity Capacity in wchar_t with zero; if NULL buffer is ignored.
 * @return Required wchar_t with zero or 0 on error/overflow; small buffer is not changed.
 * @note If sizeof(wchar_t)=2, the result is UTF-16, if 4, Unicode scalars; other sizes are ignored.
 */
size_t tkui_utf8_to_wide(const char *text, wchar_t *buffer, size_t capacity);
/**
 * @brief Converts the platform wchar_t to UTF-8 without locale and memory allocation.
 * @param text Borrowing wchar_t string with zero; NULL is not allowed.
 * @param buffer Non-intersecting output or NULL for size request.
 * @param capacity Capacity in bytes with zero; if NULL the buffer is ignored.
 * @return Required bytes with zero or 0 in case of incorrect Unicode/overflow; the small buffer is
 *     not changed.
 * @note If sizeof(wchar_t)=2, UTF-16 pairs are checked, if 4, scalars are checked; other sizes are
 *     rejected.
 */
size_t tkui_wide_to_utf8(const wchar_t *text, char *buffer, size_t capacity);

#ifdef __cplusplus
}
#endif
#endif
