/** @file tkui_font_locator.h @brief Family directory and selection of local UTF-8 file and TTC-face. */
#ifndef TACTIK_PLATFORM_TKUI_FONT_LOCATOR_H
#define TACTIK_PLATFORM_TKUI_FONT_LOCATOR_H
#include <tactik/tui.h>
#include <stddef.h>
#include <stdint.h>
#ifdef __cplusplus
extern "C"
{
#endif
/** @brief The parent directory; used in sequence, separately from fonts and layout. */
typedef struct tkui_font_locator tkui_font_locator;

/** @brief Borrowed request; zero initialization means system common family. */
typedef struct tkui_font_request
{
    const char *family; /**< UTF-8 up to 256 bytes without zero; NULL/empty string — system-ui. */
    int weight;         /**< Preferred OpenType weight 1..1000; 0 means 400. */
    int italic; /**< 0/1 inclination preference; the nearest available real person is selected. */
    const uint32_t *codepoints; /**< Borrowing Unicode scalars before returning; NULL at count=0. */
    size_t count; /**< From 0 to 64; all visible scalars must be present in the selected face. */
} tkui_font_request;

/** @brief Owner result; fields are read-only, release via match_destroy. */
typedef struct tkui_font_match
{
    char *path; /**< A custom UTF-8 path up to 131072 bytes; not NULL if matched successfully. */
    int face_index; /**< Collection face 0..65535; named variation instances are not supported. */
} tkui_font_match;

/** @brief Independent UTF-8 family names; all fields are read-only. */
typedef struct tkui_font_family_list
{
    /** @brief Custom strings up to 256 bytes without zero in the order strcmp; NULL array at count=0. */
    char **names;
    size_t count;    /**< Number of unique names 0..4096; empty directory is allowed. */
    size_t capacity; /**< Internal pointer pool; not changed by the calling code. */
} tkui_font_family_list;

/**
 * @brief Creates a custom system directory context without a window/renderer and without changing the global config.
 * @param result Required output pointer. Receives an owned object on success or NULL on error.
 * @return OK or ARGUMENT/MEMORY/PLATFORM; Linux uses Fontconfig, Windows uses DirectWrite.
 */
tkui_status tkui_font_locator_create(tkui_font_locator **result);
/**
 * @brief Frees the directory; previously returned results and open fonts are preserved.
 * @param locator The context to pass is either NULL; no active matches.
 * @return Returns nothing; the global catalog of other users is not changed.
 */
void tkui_font_locator_destroy(tkui_font_locator *locator);
/**
 * @brief Selects a local file/index, checking for full coverage of the list of visible scalars.
 * @param locator Borrowing context before return; not NULL, used sequentially.
 * @param request Borrowed unchangeable request before return; not NULL.
 * @param result Required output pointer. Receives an owned object on success or NULL on error.
 * @return OK or ARGUMENT, MEMORY, PLATFORM, FORMAT; UNSUPPORTED means no suitable local
 * face/unsupported index. Family and drawing are preferences, system override is allowed.
 * Default_Ignorable does not require a separate glyph.
 * @note Does not load cloud files, does not guarantee support for the format by the rasterizer
 * itself, does not create a synthetic drawing, and does not update already created layouts.
 * Windows checks up to 4096 families and up to 64 family persons; new fonts require a new
 * directory.
 */
tkui_status tkui_font_locator_match(tkui_font_locator *locator,
                                    const tkui_font_request *request,
                                    tkui_font_match **result);
/**
 * @brief Releases a local copy of the result independent of the lifetime directory.
 * @param match The result to be passed is either NULL.
 * @return Returns nothing; the font file is not deleted or kept open.
 */
void tkui_font_match_destroy(tkui_font_match *match);
/**
 * @brief Copies the names of installed families without downloading files and cloud resources.
 * @param locator Borrowing directory before return; not NULL, used sequentially.
 * @param result Required owner output; NULL on error. List is independent of locator.
 * @return OK or ARGUMENT/MEMORY/PLATFORM/UNSUPPORTED; failure does not publish partial list.
 * @note Names with incorrect Unicode, empty, and longer than 256 bytes are excluded.
 * DirectWrite chooses en-us or the first localized name, Fontconfig the first name FC_FAMILY.
 * Duplicates are removed case sensitively. Limits: 4096 unique Windows names and families,
 * 65536 Fontconfig entries; overrun returns UNSUPPORTED without tacit truncation.
 */
tkui_status tkui_font_locator_list_families(tkui_font_locator *locator,
                                            tkui_font_family_list **result);
/**
 * @brief Releases all names and the list itself regardless of the directory's lifetime.
 * @param families The pass list_families is either NULL; no re-ownership allowed.
 * @return Returns nothing; the system directory and font files are not changed.
 */
void tkui_font_family_list_destroy(tkui_font_family_list *families);
#ifdef __cplusplus
}
#endif
#endif
