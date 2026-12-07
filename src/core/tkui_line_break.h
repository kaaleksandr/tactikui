/** @file tkui_line_break.h @brief Possibilities of Unicode 17.0 port to UAX #14 without dictionaries. */
#ifndef TACTIK_CORE_TKUI_LINE_BREAK_H
#define TACTIK_CORE_TKUI_LINE_BREAK_H
#include <tactik/tui.h>
#include <stddef.h>

/** @brief The portability type; the result list does not contain NONE. */
typedef enum tkui_line_break_kind
{
    TKUI_LINE_BREAK_NONE,
    TKUI_LINE_BREAK_ALLOWED,
    TKUI_LINE_BREAK_MANDATORY
} tkui_line_break_kind;

/** @brief Global UTF-8 offset after the scalar and allowed/mandatory break. */
typedef struct tkui_line_break
{
    size_t byte_offset;
    tkui_line_break_kind kind;
} tkui_line_break;
#ifdef __cplusplus
extern "C"
{
#endif
/**
 * @brief Builds default line break opportunities UAX #14 rev. 55 with LB1 resolution by default.
 * @param text Borrowing length bytes of strict UTF-8, including U+0000; NULL at length=0 is allowed.
 * @param length The number of available bytes is up to 65536; the terminating NUL after the range is not required.
 * @param buffer The output of the incremental carry or NULL for counting; the memory belongs to
 * the calling code and does not intersect with text/required. The short output is unchanged.
 * @param capacity Buffer capacity in structures; ignored if NULL.
 * @param required Mandatory output of number of possibilities, saved on error.
 * @return OK or ARGUMENT/FORMAT with limit/MEMORY; error saves all output. End always
 * MANDATORY, including empty text (0); start of non-empty text is not included. Buffer is
 * proportional to the number of scalars and is released before return. Dictionaries,
 * hyphenation, locale tailoring and crash breaks by graphs are not included.
 */
tkui_status tkui_line_breaks(
    const char *text, size_t length, tkui_line_break *buffer, size_t capacity, size_t *required);
#ifdef __cplusplus
}
#endif
#endif
