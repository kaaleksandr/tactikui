/**
 * @file tkui_grapheme.h
 * @brief The internal boundaries of extended grapheme clusters Unicode 17.0 without memory allocations.
 */
#ifndef TACTIK_CORE_TKUI_GRAPHEME_H
#define TACTIK_CORE_TKUI_GRAPHEME_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C"
{
#endif

/**
 * @brief Checks UTF-8 and builds a graph map according to UAX #29, revision 47, without tailoring.
 * @param text Borrowing length bytes; NULL is allowed only if length == 0. U+0000 is allowed
 * within the range; the terminating NUL after the range is not required.
 * @param length The number of available bytes; SIZE_MAX is not allowed. The input does not change during the call.
 * @param buffer Output byte offsets; NULL requests a size without writing. Memory does not
 * intersect with text and belongs to the calling code.
 * @param capacity The buffer capacity in size_t; if NULL the buffer is ignored.
 * @return The number of offsets required, including 0 and length; empty input returns one
 * offset of 0. Invalid UTF-8, NULL non-empty input or overflow returns 0. In case of error or
 * low buffer capacity the entire buffer is preserved. The card strictly increases; HarfBuzz
 * clusters do not overwrite this card. The two linear passes use permanent working memory.
 */
size_t tkui_grapheme_boundaries(const char *text, size_t length, size_t *buffer, size_t capacity);

/**
 * @brief Specifies the scalar after which the segmentation is independent of the preceding text.
 * @param codepoint A valid Unicode scalar value.
 * @return 1 if the scalar completely overwrites the UAX #29 context, otherwise 0.
 */
int tkui_grapheme_resets_context(uint32_t codepoint);

/**
 * @brief Finds the next boundary of the grapheme by binary searching on the finished map.
 * @param boundaries Borrowed unmodified map tkui_grapheme_boundaries; not NULL.
 * @param count Number of map elements, not less than 1; the last element is the length of the text.
 * @param offset Byte position from 0 to the last boundary, including within the UTF-8 character.
 * @return The nearest boundary is strictly to the right of offset; at the end, end is returned.
 * SIZE_MAX means NULL, zero count, nonzero first element, or offset after end. The sorting of
 * inner elements is not rechecked; complexity O(log count).
 */
size_t tkui_grapheme_next(const size_t *boundaries, size_t count, size_t offset);

/**
 * @brief Finds the previous boundary of the grapheme by binary searching the finished map.
 * @param boundaries Borrowed unmodified map tkui_grapheme_boundaries; not NULL.
 * @param count Number of map elements, not less than 1; the last element is the length of the text.
 * @param offset Byte position from 0 to the last boundary, including within the UTF-8 character.
 * @return The nearest limit is strictly left of offset; returns 0 at the beginning. SIZE_MAX
 * means NULL, zero count, nonzero first element, or offset at the end. The sorting of inner
 * elements is not rechecked; complexity O(log count).
 */
size_t tkui_grapheme_previous(const size_t *boundaries, size_t count, size_t offset);

#ifdef __cplusplus
}
#endif
#endif
