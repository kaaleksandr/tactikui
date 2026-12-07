/** @file tkui_menu_search.h @brief Unicode menu search by mnemonic and initial character. */
#ifndef TACTIK_CORE_MENU_SEARCH_H
#define TACTIK_CORE_MENU_SEARCH_H
#include "tkui_menu_model.h"
#include <stdint.h>

#ifdef __cplusplus
extern "C"
{
#endif

/**
 * @brief Compares a character with the first explicit &mnemonic or the first character of the caption.
 * @param text Borrowed valid wchar_t=2/4 string with zero or NULL for empty.
 * @param character Unicode scalar not lower than U+0020; surrogates/out of range are rejected.
 * @return 1 if Unicode 17 simple case fold matches, otherwise 0; no allocations and locale.
 * @note && means literal &, the last single & does not set a mnemonic; comparison is
 * single-symbol, without normalization, full folding and Turkic tailoring.
 */
int tkui_core_menu_character_matches(const wchar_t *text, uint32_t character);

/**
 * @brief Looks for matches one level after the current point with a loop transition.
 * @param model Borrowing valid model or NULL for missing.
 * @param parent The live SUBMENU ID or -1 for the root; other values are ignored.
 * @param current Current item ID or -1/remote/other level to start from the edge.
 * @param character The Unicode scalar to be checked is not lower than U+0020.
 * @param matches Optional output of the number of available matches; zero if no/error.
 * @return The persistent ID of the next match or -1; disabled/separator are omitted.
 */
int tkui_core_menu_find_character(
    const tkui_menu_model *model, int parent, int current, uint32_t character, int *matches);

#ifdef __cplusplus
}
#endif
#endif
