/** @file tkui_font_locator_internal.h @brief Common checks and ownership of the result for two providers. */
#ifndef TACTIK_PLATFORM_TKUI_FONT_LOCATOR_INTERNAL_H
#define TACTIK_PLATFORM_TKUI_FONT_LOCATOR_INTERNAL_H
#include "tkui_font_locator.h"
#include <tactik/tkui_unicode.h>
#ifdef __cplusplus
extern "C"
{
#endif
/**
 * @brief Creates a directory for preparing text without forcing the check for new Windows fonts.
 * @param result Mandatory owner output; NULL on failure, releases locator_destroy.
 * @return Windows uses the current DirectWrite cache; Linux keeps an independent FcConfig. For
 *     explicit updates, use the public create.
 */
tkui_status tkui_font_locator_create_for_text(tkui_font_locator **result);

/**
 * @brief Validates the borrowed request before calling the system directory.
 * @param request The request is either NULL.
 * @return 1 within the allowed limits/Unicode, otherwise 0; no memory is allocated.
 */
int tkui_font_request_valid(const tkui_font_request *request);
/**
 * @brief Copy the local path/index to the stand-alone result after checking the limits.
 * @param path Borrowed UTF-8 path with zero up to 131072 bytes; not NULL.
 * @param face_index A real-face index, without a named variation instance.
 * @param result Required output pointer. Receives an owned object on success or NULL on error.
 * @return OK or MEMORY/FORMAT/UNSUPPORTED/ARGUMENT; file does not open.
 */
tkui_status tkui_font_match_copy(const char *path, int face_index, tkui_font_match **result);
/**
 * @brief Creates an empty owner list for sequential provider filling.
 * @param result Required output; NULL on error.
 * @return OK or ARGUMENT/MEMORY; the list is released family_list_destroy.
 */
tkui_status tkui_font_family_list_create(tkui_font_family_list **result);
/**
 * @brief Atomically inserts an independent name into a sorted list without exact duplicates.
 * @param families The provider's own editable list; not NULL, fields are not corrupted.
 * @param name Borrowed UTF-8 with zero up to 256 bytes; not NULL, copied before return.
 * @return OK, ARGUMENT, FORMAT for inappropriate name, MEMORY or UNSUPPORTED for 4097th unique
 *     name. The duplicate does not allocate memory; the error saves the entire list and its
 *     backup.
 */
tkui_status tkui_font_family_list_add(tkui_font_family_list *families, const char *name);
#ifdef __cplusplus
}
#endif
#endif
