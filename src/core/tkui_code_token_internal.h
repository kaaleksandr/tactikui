/** @file tkui_code_token_internal.h @brief General check of categories and highlight styles. */
#ifndef TACTIK_CODE_TOKEN_INTERNAL_H
#define TACTIK_CODE_TOKEN_INTERNAL_H

#include <tactik/tkui_code_view.h>

/**
 * @brief Checks the built-in index or user token ID.
 * @param kind The category to be checked, including external parser values.
 * @return 1 for allowed category, otherwise 0; space after COUNT is reserved.
 */
static inline int tkui_code_token_kind_valid(tkui_code_token_kind kind)
{
    return (kind >= TKUI_CODE_TOKEN_PLAIN && kind < TKUI_CODE_TOKEN_COUNT) ||
           (kind >= TKUI_CODE_TOKEN_CUSTOM_FIRST && kind <= TKUI_CODE_TOKEN_CUSTOM_LAST);
}

/**
 * @brief Checks the custom category layout record.
 * @param item Borrowed record, not NULL; fields without a corresponding mask are ignored.
 * @return 1 for valid entry, otherwise 0. Uniqueness and order is checked by the calling code.
 */
static inline int tkui_code_token_style_entry_valid(const tkui_code_token_style_entry *item)
{
    const unsigned allowed =
        TKUI_CODE_TOKEN_STYLE_COLOR | TKUI_CODE_TOKEN_STYLE_BOLD | TKUI_CODE_TOKEN_STYLE_ITALIC;
    return item->kind >= TKUI_CODE_TOKEN_CUSTOM_FIRST &&
           item->kind <= TKUI_CODE_TOKEN_CUSTOM_LAST && item->fallback >= TKUI_CODE_TOKEN_PLAIN &&
           item->fallback < TKUI_CODE_TOKEN_COUNT && !(item->override_mask & ~allowed) &&
           (!(item->override_mask & TKUI_CODE_TOKEN_STYLE_COLOR) ||
            item->style.color <= 0xffffff) &&
           (!(item->override_mask & TKUI_CODE_TOKEN_STYLE_BOLD) || item->style.bold == 0 ||
            item->style.bold == 1) &&
           (!(item->override_mask & TKUI_CODE_TOKEN_STYLE_ITALIC) || item->style.italic == 0 ||
            item->style.italic == 1);
}

/**
 * @brief Finds a custom category in a validated sorted table.
 * @param items Borrowing records; NULL is allowed only with count=0.
 * @param count The number of unique records in ascending order kind.
 * @param kind The category identifier.
 * @return Borrowed record or NULL if not.
 */
static inline const tkui_code_token_style_entry *tkui_code_token_style_find(
    const tkui_code_token_style_entry *items, size_t count, tkui_code_token_kind kind)
{
    size_t lo = 0, hi = count;
    while (lo < hi)
    {
        size_t mid = lo + (hi - lo) / 2;
        if (items[mid].kind < kind)
        {
            lo = mid + 1;
        }
        else
        {
            hi = mid;
        }
    }
    return lo < count && items[lo].kind == kind ? &items[lo] : NULL;
}

/**
 * @brief Define the base category for excluding rows and comments from parentheses analysis.
 * @param items Borrowed checked table, NULL is allowed only when count=0.
 * @param count The number of unique records sorted.
 * @param kind A built-in or custom category.
 * @return The built-in category for unregistered identifiers is PLAIN.
 */
static inline tkui_code_token_kind tkui_code_token_base(const tkui_code_token_style_entry *items,
                                                        size_t count,
                                                        tkui_code_token_kind kind)
{
    const tkui_code_token_style_entry *entry;
    if (kind >= TKUI_CODE_TOKEN_PLAIN && kind < TKUI_CODE_TOKEN_COUNT)
    {
        return kind;
    }
    entry = tkui_code_token_style_find(items, count, kind);
    return entry ? entry->fallback : TKUI_CODE_TOKEN_PLAIN;
}

#endif
