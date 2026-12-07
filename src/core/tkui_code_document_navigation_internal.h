/** @file tkui_code_document_navigation_internal.h @brief Move to collapsed lines. */
#ifndef TACTIK_CODE_DOCUMENT_NAVIGATION_H
#define TACTIK_CODE_DOCUMENT_NAVIGATION_H
#include "tactik/tkui_code_document.h"
/**
 * @brief Calculates one move without changing the model and history.
 * @param d A non-null, borrowed document on its UI thread.
 * @param sel Borrowing selection with byte boundaries.
 * @param command One of the navigation commands, including navigation by word or part of name.
 * @param extend A continuation flag for the selection to be folded with arrows.
 * @param out The required output of the new cart in bytes.
 * @return OK or MEMORY when calculating word boundaries.
 */
tkui_status tkui_code_document_move_target(tkui_code_document *d,
                                           tkui_code_selection sel,
                                           tkui_code_command command,
                                           int extend,
                                           size_t *out);

/**
 * @brief Reads the scroll destination of the last multiselection or the main cart.
 * @param d Borrowed live UI thread document, not NULL.
 * @return UTF-8 offset of the added match; after other selections, a 0-indexed carriage.
 */
size_t tkui_code_document_reveal_target(const tkui_code_document *d);
#endif
