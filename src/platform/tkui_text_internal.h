/** @file tkui_text_internal.h @brief Internal accounting of bitmap budget of composed text blocks. */
#ifndef TACTIK_PLATFORM_TKUI_TEXT_INTERNAL_H
#define TACTIK_PLATFORM_TKUI_TEXT_INTERNAL_H
#include "tkui_text.h"
#ifdef __cplusplus
extern "C"
{
#endif
/** @brief Limited snapshot of single owner files; access only from one stream. */
typedef struct tkui_text_font_cache tkui_text_font_cache;

/**
 * @brief Determines the actual bold drawing of the loaded face.
 * @param font Borrowed font or NULL; ownership is not passed.
 * @return 1 for bold face, 0 for plain face, or NULL; no memory is allocated.
 */
int tkui_text_font_is_bold(const tkui_text_font *font);
/**
 * @brief Creates an empty cache of up to 64 files and 64 MiB of unchangeable source bytes.
 * @param result Mandatory possessive output; NULL on error, release via destroy.
 * @return OK, ARGUMENT or MEMORY; global state is not used.
 */
tkui_text_status tkui_text_font_cache_create(tkui_text_font_cache **result);
/**
 * @brief Clears cache snapshots, preserving bytes and stand-alone faces of live fonts.
 * @param cache Borrowed cache or NULL; concurrent requests are not allowed.
 * @return Nothing; future openings read the files from the disk again.
 */
void tkui_text_font_cache_clear(tkui_text_font_cache *cache);
/**
 * @brief Releases the owner cache reference; live fonts keep it for fallback.
 * @param cache The passed owner cache is either NULL; after call the reference is invalid.
 * @return Nothing; the final release is after the last font.
 */
void tkui_text_font_cache_destroy(tkui_text_font_cache *cache);
/**
 * @brief Returns the number of unique source bytes in the current cache snapshot.
 * @param cache Borrowed cache or NULL; simultaneous modification is not allowed.
 * @return 0 if NULL/empty cache, otherwise no more than 64 MiB; old pinned snapshots are not included.
 */
size_t tkui_text_font_cache_bytes(const tkui_text_font_cache *cache);
/**
 * @brief Opens an independent font/face, sharing only the unchangeable snapshot of the file.
 * @param cache Borrowing cache or NULL for normal read; font retains its reference.
 * @param path Borrowing a non-empty UTF-8 path with zero; the key is compared byte by byte.
 * @param face_index TTC index 0..65535 without named variation instances.
 * @param pixel_size Size em 1..512 physical pixels.
 * @param result Required possessive output; NULL on error, destroy via font_destroy.
 * @return OK or ARGUMENT/IO/FORMAT/MEMORY/LIMIT; full cache allows private snapshot.
 * @note The file is saved for the first time after the font has been successfully prepared;
 * changes on disk are visible after clear. Fallback inherits the cache, but the logical chain
 * budget remains the same.
 */
tkui_text_status tkui_text_font_open_face_cached(tkui_text_font_cache *cache,
                                                 const char *path,
                                                 int face_index,
                                                 int pixel_size,
                                                 tkui_text_font **result);
/**
 * @brief Returns the actual mask/BGRA bytes held for a single ready string.
 * @param layout The borrowed valid string or NULL.
 * @return The number of bitmap bytes, 0 for NULL/empty image; memory is not changed.
 */
size_t tkui_text_layout_bitmap_bytes(const tkui_text_layout *layout);
/**
 * @brief Reads the allowed base line/paragraph direction of the source.
 * @param layout Borrowing ready string or NULL.
 * @return LTR/RTL; if NULL returns LTR, memory is not changed.
 */
tkui_text_direction tkui_text_layout_direction(const tkui_text_layout *layout);
/**
 * @brief Finds the nearest visual cart that fits into the source map of the permissible boundaries.
 * @param layout Borrowing string; not NULL.
 * @param caret Current local graphem cart; not NULL.
 * @param boundaries Borrowed strictly ascending global map, count of elements; not NULL,
 * checked by the calling block, all source_first+local_offset sums are allowed.
 * @param count Number of map elements, not less than 1.
 * @param source_first The initial start of the string in bytes, without overflow when adding.
 * @param direction -1 left, +1 right in physical geometry.
 * @param result Requires local cart exit, allows alias; error saves exit.
 * @return OK or ARGUMENT; if no next boundary, keeps caret, no allocations.
 */
tkui_text_status tkui_text_move_boundaries(const tkui_text_layout *layout,
                                           const tkui_text_caret *caret,
                                           const size_t *boundaries,
                                           size_t count,
                                           size_t source_first,
                                           int direction,
                                           tkui_text_caret *result);
/** @brief Independent source paragraph with logical bidi-levels before splitting into lines. */
typedef struct tkui_text_paragraph tkui_text_paragraph;
/**
 * @brief Copy single-line UTF-8 and allow Unicode bidi for the entire paragraph without raster/font.
 * @param text Borrowed UTF-8 with zero up to 65536 bytes; non-NULL, no hard breaks/controls.
 * @param direction AUTO/LTR/RTL for a whole paragraph.
 * @param result Required output pointer. Receives an owned object on success or NULL on error.
 * @return OK or ARGUMENT/MEMORY/LIMIT; the source string can be released after return.
 */
tkui_text_status tkui_text_paragraph_create(const char *text,
                                            tkui_text_direction direction,
                                            tkui_text_paragraph **result);
/**
 * @brief Releases the paragraph snapshot without affecting the already created fragments/layout.
 * @param paragraph The snapshot to be transmitted is either NULL; no active calls.
 * @return Returns nothing; fonts are not retained by the snapshot.
 */
void tkui_text_paragraph_destroy(tkui_text_paragraph *paragraph);
/**
 * @brief Forms a separate line with bidi-levels of the source paragraph and local shaping.
 * @param font Borrowed font before return; not NULL.
 * @param paragraph Borrowed invariant paragraph snapshot; not NULL.
 * @param first The beginning of the fragment in the source UTF-8 bytes, at the grapheme border.
 * @param last End of the fragment, not less than first and not further than the end; on the boundary of the grapheme.
 * @param result Required possessive output; NULL on error. The cart uses local bytes.
 * @return OK or ARGUMENT/MEMORY/FORMAT/LIMIT/error resolver. Base direction, embeddings and
 * isolates are not dumped on soft wrap; trailing whitespace rules apply to this string.
 */
tkui_text_status tkui_text_paragraph_layout(tkui_text_font *font,
                                            const tkui_text_paragraph *paragraph,
                                            size_t first,
                                            size_t last,
                                            tkui_text_layout **result);
#ifdef __cplusplus
}
#endif
#endif
