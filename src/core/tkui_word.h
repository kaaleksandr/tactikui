/** @file tkui_word.h @brief Unicode 17.0 logical word boundaries without dictionaries and allocations. */
#ifndef TACTIK_CORE_TKUI_WORD_H
#define TACTIK_CORE_TKUI_WORD_H
#include <stddef.h>
#ifdef __cplusplus
extern "C"
{
#endif
/**
 * @brief Builds default word boundaries according to UAX #29 revision 47, without tailoring/dictionaries.
 * @param text Borrowing length bytes from strict UTF-8; NULL is allowed at length=0. Built-in
 * U+0000 is allowed; a terminating NUL after the range is not required.
 * @param length Number of available bytes; SIZE_MAX is not allowed.
 * @param buffer Output of the source byte offsets or NULL for the boundary number query; does
 * not intersect with text, memory is left for the calling code.
 * @param capacity The buffer capacity in size_t; short buffer is preserved entirely.
 * @return The number of borders, including 0 and length; for empty text one border is 0.
 * Invalid UTF-8/arguments/overflows return 0 without writing. Two linear passages use permanent
 * working memory; these are segments, including spaces/punctuation, not the ready-made
 * Ctrl+arrow policy. For map navigation, tkui_grapheme_next/previous is suitable.
 */
size_t tkui_word_boundaries(const char *text, size_t length, size_t *buffer, size_t capacity);
/**
 * @brief Marks the common boundaries of words and graphs in a compact bitmap.
 * @param text Borrowed UTF-8; NULL is allowed only with length=0.
 * @param length Length in bytes; SIZE_MAX is not allowed.
 * @param bits A null buffer of length / 8 + 1 bytes; not NULL, belongs to the caller.
 * @return 1 for success, 0 for failure; if UTF-8 is incorrect, the map may be partially filled.
 */
int tkui_word_grapheme_bits(const char *text, size_t length, unsigned char *bits);
/**
 * @brief Finds a logical segment of a word, spaces or punctuation for whole-graphem separation.
 * @param text Borrowing bytes strictly UTF-8, NULL allowed at length=0.
 * @param length The size of the text in bytes, less than SIZE_MAX. The built-in U+0000 is allowed.
 * @param offset Byte position from 0 to length. On the border the segment to the right is
 * selected, at the end of the text the last segment is selected.
 * @param first A mandatory output of the start of the segment in bytes, separate from the last.
 * @param last The mandatory output of the unenclosed end of the segment in bytes.
 * @return 1 on success, for empty text both boundaries are 0. Invalid arguments or UTF-8 return
 * 0 without writing. The search is performed in one linear pass without memory allocation.
 */
int tkui_word_grapheme_range(
    const char *text, size_t length, size_t offset, size_t *first, size_t *last);
#ifdef __cplusplus
}
#endif
#endif
