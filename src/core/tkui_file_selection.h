/** @file tkui_file_selection.h @brief Ownership of the results of the file selection without a window system. */
#ifndef TACTIK_CORE_FILE_SELECTION_H
#define TACTIK_CORE_FILE_SELECTION_H
#include "tactik/tkui_utf8_types.h"

#ifdef __cplusplus
extern "C"
{
#endif

/**
 * @brief Atomically copies the classic result of the selection into independent UTF-8 paths.
 * @param source Borrowed result, not NULL; array contains path_count strings with zero. Strings
 *     are not NULL: UTF-16 with wchar_t=2, Unicode scalars with wchar_t=4; paths are not
 *     normalized. Empty result allows NULL paths; filter_index is copied without restrictions.
 * @param result A required zero or previously possessed UTF-8 result.
 * @return OK replaces the result; ARGUMENT/MEMORY saves it and releases the temporary data. All
 *     strings are checked for selections, including late Unicode errors.
 */
tkui_status tkui_file_selection_to_utf8(const tkui_file_selection *source,
                                        tkui_file_selection_utf8 *result);

/**
 * @brief Atomically copies the UTF-8 result of the selection into independent classic paths.
 * @param source Borrowed result, not NULL; array contains path_count strict UTF-8 strings with
 *     zero, not NULL. Paths are not normalized; empty result allows NULL paths. filter_index is
 *     copied without restriction; wchar_t=2 stores UTF-16, wchar_t=4 — scalars.
 * @param result A zero or previously possessed classic result is required.
 * @return OK replaces result; ARGUMENT/MEMORY keeps it without leakage of temporary resources.
 *     Checking all Unicode precedes selections.
 */
tkui_status tkui_file_selection_to_wide(const tkui_file_selection_utf8 *source,
                                        tkui_file_selection *result);

#ifdef __cplusplus
}
#endif
#endif
