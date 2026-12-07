/** @file tkui_menu_utf8.h @brief Portable MenuItem conversions and UTF-8-capable snapshots. */
#ifndef TACTIK_CORE_MENU_UTF8_H
#define TACTIK_CORE_MENU_UTF8_H
#include "tactik/tkui_utf8_types.h"

#ifdef __cplusplus
extern "C"
{
#endif

/**
 * @brief Creates an independently released wchar_t UTF-8 copy of the properties without a backend.
 * @param source Required borrowed properties; NULL strings are preserved, UTF-8 is strict.
 * @param result Mandatory exit without own resources; persists on failure.
 * @return OK or ARGUMENT/MEMORY; successful strings release tkui_core_menu_item_dispose.
 * @note WCHAR Windows and Unicode Linux scalars are handled without locale and system APIs.
 */
tkui_status tkui_core_menu_item_from_utf8(const tkui_menu_item_utf8 *source,
                                          tkui_menu_item *result);

/**
 * @brief Creates an independent UTF-8 snapshot of the wchar_t properties, atomically replacing the previous snapshot.
 * @param source Required borrowed properties; NULL strings are preserved.
 * @param snapshot Requires a null or previous custom snapshot; error preserves it.
 * @return OK or ARGUMENT/MEMORY; success to release tkui_menu_item_snapshot_clear_utf8.
 */
tkui_status tkui_core_menu_item_to_utf8(const tkui_menu_item *source,
                                        tkui_menu_item_snapshot_utf8 *snapshot);

#ifdef __cplusplus
}
#endif
#endif
