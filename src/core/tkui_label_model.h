/** @file tkui_label_model.h @brief Common UTF-8 text and graphem highlighting readonly inscriptions. */
#ifndef TACTIK_CORE_TKUI_LABEL_MODEL_H
#define TACTIK_CORE_TKUI_LABEL_MODEL_H
#include <tactik/tui.h>
#ifdef __cplusplus
extern "C"
{
#endif
/** @brief A mastery text with a graphem map; used in sequence, without windows/font. */
typedef struct tkui_label_model tkui_label_model;
/**
 * @brief Creates independent UTF-8 text captions without system window and callbacks.
 * @param text Copyable UTF-8 with zero up to 65536 bytes; not NULL, hard breaks are preserved literally.
 * @param result Required output pointer. Receives an owned object on success or NULL on error.
 * @return OK or ARGUMENT/MEMORY/FORMAT (byte limit). The selection starts at 0,0.
 * @note The model does not interpret commands/controls and does not promise their support to the renderer.
 */
tkui_status tkui_label_model_create(const char *text, tkui_label_model **result);
/**
 * @brief Releases text, graphem map and model.
 * @param model The model to be passed is either NULL; no active calls.
 * @return Returns nothing; callbacks are not called.
 */
void tkui_label_model_destroy(tkui_label_model *model);
/**
 * @brief Atomically changes the text and clears the selection after the actual replacement.
 * @param model A modifiable model; not NULL.
 * @param text Copyable UTF-8 with zero up to 65536 bytes; not NULL, can match get_text.
 * @return OK or ARGUMENT/MEMORY/FORMAT; error saves text and selection. The same text does not
 * allocate memory and saves selection. Software override does not create events.
 */
tkui_status tkui_label_model_set_text(tkui_label_model *model, const char *text);
/**
 * @brief Borrows unchangeable UTF-8 text without copying.
 * @param model Borrowed model or NULL.
 * @return A string with zero before set_text/destroy, NULL if NULL model; pointer cannot be changed/released.
 */
const char *tkui_label_model_text(const tkui_label_model *model);
/**
 * @brief Reads the source text generation to override the gesture/cache after a software replacement.
 * @param model Borrowed model or NULL.
 * @return Non-zero generation, changing when actual text is replaced; 0 when NULL. Selection
 * and setting the same text do not change generation; after UINT64_MAX the counter goes to 1.
 */
uint64_t tkui_label_model_revision(const tkui_label_model *model);
/**
 * @brief Specifies directional highlighting along the exact Unicode 17 source graphem boundaries.
 * @param model A modifiable model; not NULL.
 * @param anchor Byte offset of the fixed end from 0 to UTF-8 length.
 * @param caret Byte offset of active end; reverse order is allowed.
 * @return OK or ARGUMENT; UTF-8/combining/ZWJ/CRLF are not split, error keeps selection.
 */
tkui_status tkui_label_model_select(tkui_label_model *model, size_t anchor, size_t caret);
/**
 * @brief Reads the directed selection without changing the model.
 * @param model Borrowed model; not NULL.
 * @param anchor Mandatory output of byte fixed end, saved on error.
 * @param caret Mandatory output of the byte active end, saved on error.
 * @return OK or ARGUMENT if NULL; the order of ends is preserved.
 */
tkui_status tkui_label_model_selection(const tkui_label_model *model,
                                       size_t *anchor,
                                       size_t *caret);
/**
 * @brief Specifies graphem highlighting by compatible UTF-16 code unit indices.
 * @param model A live model that can be modified; not NULL.
 * @param anchor Anchor index UTF-16, limited by text length.
 * @param caret Active end index UTF-16; reverse direction is preserved.
 * @return OK without allocations or ARGUMENT with NULL; range expands to integers by graph.
 * @note The empty carriage inside the grapheme is moved before it; CRLF/ZWJ/pair is not separated.
 */
tkui_status tkui_label_model_select_utf16(tkui_label_model *model, size_t anchor, size_t caret);
/**
 * @brief Reads directed boundaries of graphem separation in UTF-16 code units.
 * @param model Borrowed live model; not NULL.
 * @param anchor Mandatory anchor output; saved on error.
 * @param caret Mandatory output of the active end; saved on error.
 * @return OK without allocations or ARGUMENT with NULL; outputs must not match.
 */
tkui_status tkui_label_model_selection_utf16(const tkui_label_model *model,
                                             size_t *anchor,
                                             size_t *caret);
/**
 * @brief Copy the source selected UTF-8, including literal string translations, without the clipboard API.
 * @param model Borrowed model; not NULL.
 * @param buffer Output without intersection with the model text or NULL for the size request.
 * @param capacity Capacity in bytes with zero; short output is retained entirely.
 * @return Required bytes with zero, 1 for empty allocation, 0 for NULL model. The allocation
 * direction does not change the order of the source bytes; the model does not change and no
 * memory is allocated.
 */
size_t tkui_label_model_selected_text(const tkui_label_model *model, char *buffer, size_t capacity);
/**
 * @brief Reads the Unicode Word_Break segment without cutting the inscription grapheme.
 * @param model Changeable live model; not NULL, lazy cache is created on first request.
 * @param offset The exact initial graphem boundary from 0 to length. On the common boundary the
 * next segment is selected, at the end of the text the previous one; empty text gives 0,0.
 * @param first Mandatory output of the beginning of the segment; does not intersect with last, saved on error.
 * @param last Mandatory end of segment output; saved on error.
 * @return OK or ARGUMENT/MEMORY; text, generation and selection are not changed. Segments
 * include spaces/punctuation, dictionary/locale is not applied.
 */
tkui_status tkui_label_model_word_range(tkui_label_model *model,
                                        size_t offset,
                                        size_t *first,
                                        size_t *last);
/**
 * @brief Finds the adjacent logical boundary of the word segment without changing the selection.
 * @param model Changeable live model; not NULL, first request creates lazy cache.
 * @param offset The exact reference graphem boundary from 0 to length.
 * @param direction -1 to the previous baseline, +1 to the next; bidi does not apply here.
 * @param result Mandatory byte offset output, saved on error.
 * @return OK or ARGUMENT/MEMORY; offset is preserved on the outer edge, spaces are not omitted.
 */
tkui_status tkui_label_model_word_move(tkui_label_model *model,
                                       size_t offset,
                                       int direction,
                                       size_t *result);
#ifdef __cplusplus
}
#endif
#endif
