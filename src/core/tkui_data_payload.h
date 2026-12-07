/** @file tkui_data_payload.h @brief Independent owner text packet for data transfer. */
#ifndef TACTIK_CORE_DATA_PAYLOAD_H
#define TACTIK_CORE_DATA_PAYLOAD_H
#include "tactik/tkui_utf8_types.h"

#ifdef __cplusplus
extern "C"
{
#endif

/**
 * @brief The unchangeable package owns all strings and arrays in classic and UTF-8 views.
 * @note All fields are read-only for the caller; references only change retain/release. count
 * at least one, primary - index 0..count-1 in both arrays. Metadata and order of arrays match;
 * text of each item is not NULL, including empty strings. The main event text is borrowed
 * directly from items[primary] or items_utf8[primary]. The package does not store
 * widget/window, callback, or references to the source arrays and strings. The counter is
 * non-atomic: all references are served in one UI thread or under external synchronization.
 */
typedef struct tkui_data_payload
{
    size_t references;
    tkui_drag_item *items;
    tkui_drag_item_utf8 *items_utf8;
    int count, primary;
} tkui_data_payload;

/**
 * @brief Atomically copies the classic package and prepares independent UTF-8 strings.
 * @param items A borrowed array of count entries, not NULL; remains unchanged until returned.
 *     Each text is not NULL and ends with a zero: UTF-16 with wchar_t=2, Unicode scalars with
 *     4. Empty strings are allowed; index and item_id are copied without restrictions,
 *     including index=-1. Strings and entries of an existing package can be input if its
 *     reference is held by the caller.
 * @param count The number of existing records is at least one; array sizes must be provided.
 * @param primary The index of the main item is 0..count-1, regardless of the value of items[index].index.
 * @param result Required independent output of ownership, not NULL; does not intersect with
 *     items. On success gets a new reference; the previous value of result is not released
 *     automatically.
 * @return OK with one reference or ARGUMENT/MEMORY without changing the result and inputs. All
 *     input and sizes are checked before allocations; partial resources are released on
 *     failure.
 */
tkui_status tkui_data_payload_create(const tkui_drag_item *items,
                                     int count,
                                     int primary,
                                     tkui_data_payload **result);

/**
 * @brief Atomically copies the UTF-8 package and prepares platform-independent wchar_t strings.
 * @param items Borrowing count array of records, not NULL; not changed until returned. Each
 *     text is not NULL, contains strict UTF-8 with zero; empty strings are allowed. index and
 *     item_id are copied without restriction; alias of the retained existing package is
 *     allowed.
 * @param count The number of existing records is at least one; array sizes must be provided.
 * @param primary The main item index is 0..count-1, not the source row number/node ID.
 * @param result Required independent output of ownership, not NULL; does not intersect with
 *     items. On success gets a new reference; the previous value of result is not released
 *     automatically.
 * @return OK with one reference or ARGUMENT/MEMORY without changing the result and inputs.
 *     Invalid Unicode is rejected until allocations; wchar_t=2 stores UTF-16, wchar_t=4 —
 *     scalars.
 */
tkui_status tkui_data_payload_create_utf8(const tkui_drag_item_utf8 *items,
                                          int count,
                                          int primary,
                                          tkui_data_payload **result);

/**
 * @brief Holds the packet for the callback time regardless of the main reference of the transfer session.
 * @param payload The borrowed live packet is either NULL; all requests are synchronized by the caller.
 * @return Unit after reference is added; zero remains unchanged for NULL, references=0, or
 *     SIZE_MAX. Memory, events, and system resources are not created.
 */
int tkui_data_payload_retain(tkui_data_payload *payload);

/**
 * @brief Releases a single reference by deleting all own strings and arrays after the last one.
 * @param payload The live link to be passed, or NULL for no-op; the zero counter is not
 *     changed. After the last link is released, the pointer is invalid; re-release is
 *     prohibited.
 * @return Returns nothing; source strings, widgets, and user data are unaffected.
 */
void tkui_data_payload_release(tkui_data_payload *payload);

#ifdef __cplusplus
}
#endif
#endif
