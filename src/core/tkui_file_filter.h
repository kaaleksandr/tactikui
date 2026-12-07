/** @file tkui_file_filter.h @brief Tested adaptation of file masks to the SDL extension list. */
#ifndef TACTIK_CORE_FILE_FILTER_H
#define TACTIK_CORE_FILE_FILTER_H
#include "tactik/tui.h"

#ifdef __cplusplus
extern "C"
{
#endif

/**
 * @brief Converts the public file dialog masks to an independent extension list.
 * @param pattern Borrowing non-empty UTF-8 string with zero; not NULL. Supported *.ext with
 *     ASCII letters/numbers/period/hyphen/underscore and separator ;. Masks * and *.* mean all
 *     files, also within the list; redundant masks are then absorbed. Blank parts are not
 *     allowed. Other valid masks return UNSUPPORTED without weakening.
 * @param result Mandatory address of the new custom buffer for tkui_free; the old value is not
 *     released. On error, the input is retained; the input can point to the old caller buffer.
 * @return OK passes a UTF-8 buffer of type png;tar.gz or *; ARGUMENT means incorrect encoding,
 *     NULL or empty part, UNSUPPORTED means unrepresentable masks, MEMORY means failure to
 *     select. The entire string is checked for a single allocation, locale and SDL are not
 *     used.
 */
tkui_status tkui_file_filter_extensions(const char *pattern, char **result);

#ifdef __cplusplus
}
#endif
#endif
