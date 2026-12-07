/** @file tkui_menu_search.c @brief OS-independent register and cyclic menu search. */
#include "tkui_menu_search.h"

#include "tkui_case_fold_internal.h"

/**
 * @brief Reads the first scalar of the caption from UTF-16 or wchar32 without reading after zero.
 * @param text Borrowed valid null-terminated string; not NULL.
 * @return Scalar or U+0000 for empty text; input checked when creating MenuItem.
 */
static uint32_t menu_first_scalar(const wchar_t *text)
{
    uint32_t first = (uint32_t)text[0];
    if (sizeof(wchar_t) == 2 && first >= 0xd800 && first <= 0xdbff && text[1])
    {
        return 0x10000 + ((first - 0xd800) << 10) + ((uint32_t)text[1] - 0xdc00);
    }
    return first;
}

/**
 * @brief Finds the first unshielded mnemonic and compares one Unicode scalar.
 * @param text Borrowed valid wchar_t=2/4 caption or NULL.
 * @param character Unicode scalar not lower than U+0020; invalid values do not match.
 * @return 1 for simple case-fold matching, otherwise 0; no allocations and normalization.
 */
int tkui_core_menu_character_matches(const wchar_t *text, uint32_t character)
{
    const wchar_t *match = text, *cursor;
    if (!text || character < 0x20 || character > 0x10ffff ||
        (character >= 0xd800 && character <= 0xdfff))
    {
        return 0;
    }
    for (cursor = text; *cursor; ++cursor)
    {
        if (*cursor == L'&' && cursor[1])
        {
            if (cursor[1] == L'&')
            {
                ++cursor;
            }
            else
            {
                match = cursor + 1;
                break;
            }
        }
    }
    return *match &&
           tkui_core_case_fold(menu_first_scalar(match)) == tkui_core_case_fold(character);
}

/**
 * @brief Bypass the available points of the level once and returns the next match.
 * @param model Borrowing valid model or NULL.
 * @param parent The live SUBMENU ID or -1 for the root.
 * @param current Current permanent ID or missing/other level to start from the edge.
 * @param character Unicode scalar not lower than U+0020.
 * @param matches Optional output of the number of available matches; set to zero.
 * @return Next matching persistent ID or -1 if parent is missing/not valid.
 */
int tkui_core_menu_find_character(
    const tkui_menu_model *model, int parent, int current, uint32_t character, int *matches)
{
    int first, item, count = 0, found = -1;
    if (matches)
    {
        *matches = 0;
    }
    if (!model ||
        (parent != -1 && (!tkui_core_menu_has_item(model, parent) ||
                          tkui_core_menu_node_at(model, parent)->item.kind != TKUI_MENU_SUBMENU)))
    {
        return -1;
    }
    first = item = tkui_core_menu_next(model, parent, current, 1);
    if (first < 0)
    {
        return -1;
    }
    do
    {
        if (tkui_core_menu_character_matches(tkui_core_menu_node_at(model, item)->item.text,
                                             character))
        {
            if (found < 0)
            {
                found = item;
            }
            ++count;
        }
        item = tkui_core_menu_next(model, parent, item, 1);
    }
    while (item >= 0 && item != first);
    if (matches)
    {
        *matches = count;
    }
    return found;
}
