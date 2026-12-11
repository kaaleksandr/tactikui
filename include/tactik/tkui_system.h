/**
 * @file tkui_system.h
 * @brief Desktop services used by Tactik UI applications.
 * @note Link to tactik::ui or tactik::ui_cpp to use these functions.
 */
#ifndef TACTIK_TKUI_SYSTEM_H
#define TACTIK_TKUI_SYSTEM_H

#include "tactik/tui.h"

#ifdef __cplusplus
extern "C"
{
#endif

/** @brief Application entry point that receives UTF-8 command-line arguments. */
typedef int (*tkui_utf8_main)(int argc, char **argv);

/**
 * @brief Call an application entry point with UTF-8 command-line arguments.
 * @param argc Argument count supplied by the process entry point.
 * @param argv Borrowed process arguments. Windows obtains Unicode arguments from the OS.
 * @param entry Non-null callback. Its argument strings are borrowed until it returns.
 * @return The callback's exit code, or a nonzero result if startup fails.
 */
int tkui_run_main_utf8(int argc, char **argv, tkui_utf8_main entry);

/**
 * @brief Look up a UTF-8 environment variable.
 * @param name Borrowed non-empty UTF-8 variable name.
 * @return Borrowed value, possibly empty, or NULL if missing or invalid. Copy the value
 *     before changing the process environment.
 */
const char *tkui_environment_utf8(const char *name);

/**
 * @brief Copy the absolute working directory, including its trailing path separator.
 * @return UTF-8 path owned by the caller and freed with tkui_free, or NULL on failure.
 */
char *tkui_working_directory_utf8(void);

/**
 * @brief Ask the desktop to open a URL with the associated application.
 * @param url Borrowed non-empty UTF-8 URL, including its scheme.
 * @return OK if the request was submitted, ARGUMENT for invalid input or PLATFORM on failure.
 */
tkui_status tkui_open_url_utf8(const char *url);

/**
 * @brief Replace the system clipboard text on the UI thread after application creation.
 * @param text Borrowed UTF-8 text. An empty string clears the text.
 * @return OK, ARGUMENT for invalid text, THREAD or PLATFORM on failure.
 */
tkui_status tkui_clipboard_set_text_utf8(const char *text);

/**
 * @brief Compare up to a byte limit of two UTF-8 strings using Unicode case folding.
 * @param left Borrowed non-null UTF-8 text.
 * @param right Borrowed non-null UTF-8 text.
 * @param bytes Maximum bytes to compare from each string. End at a UTF-8 character boundary.
 * @return Negative, zero or positive according to the folded string order.
 */
int tkui_utf8_case_compare_n(const char *left, const char *right, size_t bytes);

/**
 * @brief Search UTF-8 text using Unicode case folding.
 * @param text Borrowed non-null UTF-8 text to search.
 * @param query Borrowed non-null UTF-8 substring.
 * @return Borrowed pointer into text for the first match, text for an empty query, or NULL.
 */
const char *tkui_utf8_case_find(const char *text, const char *query);

/**
 * @brief Test whether an entry exists at a UTF-8 filesystem path.
 * @param path Borrowed UTF-8 path or NULL.
 * @return Nonzero for an accessible directory entry, zero on missing or invalid input.
 */
int tkui_path_exists_utf8(const char *path);

/**
 * @brief Read a complete non-empty file on a UTF-8 path up to a byte limit.
 * @param path Borrowed non-empty UTF-8 path.
 * @param limit Maximum file size in bytes.
 * @param data Required output for an allocated byte buffer. Release it with tkui_free.
 * @param bytes Required output for the number of bytes read.
 * @return OK, ARGUMENT, IO, MEMORY or FORMAT if empty or too large. Outputs change on success.
 */
tkui_status tkui_file_read_utf8(const char *path,
                                size_t limit,
                                unsigned char **data,
                                size_t *bytes);

/**
 * @brief Replace a file after writing all bytes to a temporary file in the same directory.
 * @param path Borrowed non-empty UTF-8 destination path.
 * @param data Borrowed byte buffer or NULL when bytes is zero.
 * @param bytes Number of bytes to write.
 * @return OK, ARGUMENT, MEMORY or IO. A write or replacement failure preserves the destination.
 */
tkui_status tkui_file_replace_utf8(const char *path, const void *data, size_t bytes);

#ifdef __cplusplus
}
#endif
#endif
