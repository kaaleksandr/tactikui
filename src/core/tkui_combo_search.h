/** @file tkui_combo_search.h @brief General search by Unicode prefix and ComboBox adapter. */
#ifndef TACTIK_CORE_COMBO_SEARCH_H
#define TACTIK_CORE_COMBO_SEARCH_H
#include "tkui_combo_model.h"
#ifdef __cplusplus
extern "C"
{
#endif
/** @brief The null record is ready to work; the prefix has a maximum of 63 Unicode scalars. */
typedef struct tkui_combo_search
{
    uint32_t prefix[63];
    unsigned length;
    uint64_t last_input, revision;
} tkui_combo_search;

/** @brief General state of the prefix; the old ComboBox name preserves kernel compatibility. */
typedef tkui_combo_search tkui_prefix_search;

/**
 * @brief Reads the caption without changing the model, searching and re-entering them.
 * @param context Borrowing context of the source; NULL is allowed by the provider's contract.
 * @param index Index 0..count-1 in the search-time-fixed model.
 * @return Borrowed strict UTF-8 before returning the search; NULL skips the record.
 */
typedef const char *(*tkui_prefix_text_fn)(const void *context, int index);

/** @brief The source of captions is unchangeable; callback and context are borrowed for the search time. */
typedef struct tkui_prefix_source
{
    const void *context;
    tkui_prefix_text_fn text;
    int count;
    uint64_t revision;
} tkui_prefix_source;

/**
 * @brief Looks for the already given Unicode prefix in the invariant model without changing search.
 * @param context Borrowed context; NULL is allowed by the provider's contract.
 * @param search A non-empty prefix borrowed from 1..63 simple-fold scalars.
 * @param start Starting index 0..count-1; search is cyclical, case-insensitive.
 * @param result Mandatory index output or -1 if no match.
 * @return OK or error; in case of error, the general algorithm retains the previous prefix.
 */
typedef tkui_status (*tkui_prefix_find_fn)(void *context,
                                           const tkui_prefix_search *search,
                                           int start,
                                           int *result);

/** @brief Borrowed search provider with cached count and model generation. */
typedef struct tkui_prefix_query
{
    void *context;
    tkui_prefix_find_fn find;
    int count;
    uint64_t revision;
} tkui_prefix_query;

/**
 * @brief Continues the prefix via a search callback without bypassing the strings by the library.
 * @param search Null/live record, not NULL; published only after a successful callback.
 * @param query Borrowed provider, not NULL; find is required, count is non-negative.
 * @param current Current index -1..count-1.
 * @param character Unicode scalar above space except DEL; others are ignored with OK.
 * @param now Monotone milliseconds; timeouts longer than 1000ms drop the prefix.
 * @param result Mandatory index output; -1 for no match, omission or error.
 * @return OK or argument/callback error with search saved; empty model is not queryed.
 */
tkui_status tkui_core_prefix_search_query(tkui_prefix_search *search,
                                          const tkui_prefix_query *query,
                                          int current,
                                          uint32_t character,
                                          uint64_t now,
                                          int *result);

/**
 * @brief Continues the general loop Unicode search without copying strings and allocations.
 * @param search Null/live record, not NULL; lengths of 63 or greater discard the sequence.
 * @param source Borrowing source, not NULL; count is non-negative, text is required.
 * @param current Index -1..count-1; other values leave the record unchanged.
 * @param character Unicode scalar above U+0020, except DEL; invalid character is ignored.
 * @param now Monotonic milliseconds; pauses longer than 1000ms or rebounds drop the prefix.
 * @return Index or -1; argument error does not change the record. The revision mutation drops
 * the search. The new prefix starts bypassing after current, continuation — with current;
 * comparison simple fold. If the long prefix fails, repeats the search for the last character
 * after current.
 */
int tkui_core_prefix_search_character(tkui_prefix_search *search,
                                      const tkui_prefix_source *source,
                                      int current,
                                      uint32_t character,
                                      uint64_t now);

/**
 * @brief Clears the common prefix without releasing resources.
 * @param search The editable record is either NULL.
 * @return Returns nothing; the next character starts a new bypass.
 */
void tkui_core_prefix_search_reset(tkui_prefix_search *search);

/**
 * @brief Reset the sequence after changing the focus or search mode.
 * @param search The record to be modified is either NULL; does not contain resources.
 * @return Returns nothing; the next input starts a new loop.
 */
void tkui_core_combo_search_reset(tkui_combo_search *search);
/**
 * @brief Continues searching by prefix, if failed repeats with last character.
 * @param search A null/live record, not NULL; length is not greater than 63.
 * @param model Borrowing a valid UTF-8 model, not NULL; mutation drops the prefix.
 * @param current The currently selected/highlighted index or -1; other values are ignored.
 * @param character Unicode scalar above U+0020 except U+007F; other values are ignored.
 * @param now Monotone milliseconds; a pause longer than 1000ms or clock backsliding drops the prefix.
 * @return The found index is either -1; model and selection are not changed, callbacks are not
 * present. New search starts after current, continuation — with current; bypass is cyclic. The
 * comparison uses Unicode 17 simple fold, no normalization, full fold and mnemonic &.
 */
int tkui_core_combo_search_character(tkui_combo_search *search,
                                     const tkui_combo_model *model,
                                     int current,
                                     uint32_t character,
                                     uint64_t now);
#ifdef __cplusplus
}
#endif
#endif
