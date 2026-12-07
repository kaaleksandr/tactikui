/** @file tkui_unicode_internal.h @brief Common strict UTF-8 decoder for Unicode modules. */
#ifndef TACTIK_CORE_TKUI_UNICODE_INTERNAL_H
#define TACTIK_CORE_TKUI_UNICODE_INTERNAL_H
#include <stddef.h>
#include <stdint.h>
#ifdef __cplusplus
extern "C"
{
#endif
/**
 * @brief Decodes one scalar of strict UTF-8, including U+0000, without reading beyond the range.
 * @param text Borrowing range length byte; NULL is allowed only if length=0.
 * @param length The number of available bytes; the terminating NUL after the range is not required.
 * @param codepoint Mandatory scalar output; saved on error.
 * @return 1..4 read bytes or 0 if empty range/invalid UTF-8/arguments.
 */
size_t tkui_utf8_decode_scalar(const unsigned char *text, size_t length, uint32_t *codepoint);
#ifdef __cplusplus
}
#endif
#endif
