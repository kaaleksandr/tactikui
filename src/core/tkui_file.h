/** @file tkui_file.h @brief Restricted reading of files through CRT with UTF-8/classic paths. */
#ifndef TACTIK_CORE_TKUI_FILE_H
#define TACTIK_CORE_TKUI_FILE_H
#include "tactik/tui.h"
#ifdef __cplusplus
extern "C"
{
#endif

/**
 * @brief Reads a non-empty file on a strict UTF-8 path without dependency on locale or window SDK.
 * @param path Borrowed non-empty UTF-8 path with zero; not NULL.
 * @param limit Maximum bytes before buffer allocation; 0 rejects any file as FORMAT.
 * @param data Requires custom buffer output for tkui_free; saved on error.
 * @param bytes A mandatory output of the size in bytes; saved on error.
 * @return OK or ARGUMENT/IO/FORMAT/MEMORY; empty/too large file returns FORMAT.
 * @note Windows uses wide CRT, Linux uses regular CRT with UTF-8 path bytes.
 */
tkui_status tkui_core_read_file_utf8(const char *path,
                                     size_t limit,
                                     unsigned char **data,
                                     size_t *bytes);

/**
 * @brief Reads the same file on a strict platform wchar_t path through CRT.
 * @param path Borrowed non-empty wchar_t path; UTF-16 at wchar_t=2, scalars at 4.
 * @param limit Maximum bytes before buffer allocation; 0 rejects any file as FORMAT.
 * @param data Requires custom buffer output for tkui_free; saved on error.
 * @param bytes A mandatory output of the size in bytes; saved on error.
 * @return OK or ARGUMENT/IO/FORMAT/MEMORY; locale is not used, all outputs are atomic.
 */
tkui_status tkui_core_read_file_wide(const wchar_t *path,
                                     size_t limit,
                                     unsigned char **data,
                                     size_t *bytes);

#ifdef __cplusplus
}
#endif
#endif
