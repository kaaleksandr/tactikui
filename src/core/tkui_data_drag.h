/** @file tkui_data_drag.h @brief Non-memory-allocating transitions of the text transfer session without the OS. */
#ifndef TACTIK_CORE_DATA_DRAG_H
#define TACTIK_CORE_DATA_DRAG_H
#include "tkui_data_payload.h"
#include <stdint.h>

#ifdef __cplusplus
extern "C"
{
#endif

/** @brief A physical point; the unified origin/point coordinate system is provided by the adapter. */
typedef struct tkui_data_drag_point
{
    int32_t x, y;
} tkui_data_drag_point;

/**
 * @brief One pending/active port with a permanent ID and its own reference to the payload.
 * @note The detach snapshot takes the payload reference, the live snapshot is released from
 *     ownership until the platform captures and callbacks. notifying belongs to the live
 *     snapshot and is retained at detach, including the nested cancel. serial skips zero; the
 *     adapter checks the token after each user call.
 */
typedef struct tkui_data_drag_state
{
    tkui_widget_id source_id, target_id;
    tkui_list_view_item_id item_id;
    tkui_data_drag_point origin, point;
    int index, active, accepted, notifying;
    uint64_t serial;
    tkui_data_payload *payload;
} tkui_data_drag_state;

/**
 * @brief Reserves a pending session until the text and callbacks of the external source are prepared.
 * @param state Null/free UI thread record, not NULL; notifying must be zero.
 * @param source_id Non-zero persistent source ID; recipient not yet known.
 * @param index The source string index or host ID; copied without range limitation.
 * @param origin The physical starting point in the coordinate system of future pending movements.
 * @return New non-zero token or zero without change for invalid/busy record. Payload not yet
 *     available; previous session not cancelled, no memory allocated.
 */
uint64_t tkui_data_drag_arm(tkui_data_drag_state *state,
                            tkui_widget_id source_id,
                            int index,
                            tkui_data_drag_point origin);

/**
 * @brief Attaches the prepared immutable package only to the source pending session.
 * @param state A live pending UI thread entry, not NULL; no own reference yet.
 * @param token Non-zero token of successful arm; obsolete generation rejected.
 * @param payload A ready live packet, not NULL; a single link is passed only on success.
 * @return The unit after transferring ownership and setting the item_id of the main item,
 *     otherwise zero. The error retains the state and the caller reference; retain/release and
 *     callbacks are not executed.
 */
int tkui_data_drag_attach(tkui_data_drag_state *state, uint64_t token, tkui_data_payload *payload);

/**
 * @brief Starts the transfer after exiting the open system threshold rectangle.
 * @param state Pending record with its own payload, not NULL; active must be zero.
 * @param token A non-zero token of the same arm; the legacy generation is rejected.
 * @param point A physical point in the same coordinate system as origin.
 * @param width The positive horizontal threshold in physical pixels.
 * @param height The positive vertical threshold in physical pixels.
 * @return The unit on the move active=1; point is published, accepted is dropped. Zero without
 *     changes on incorrect arguments, previous active or point strictly within origin +/-
 *     width/height. Equal to any boundary triggers the move without allocations.
 */
int tkui_data_drag_start(tkui_data_drag_state *state,
                         uint64_t token,
                         tkui_data_drag_point point,
                         uint32_t width,
                         uint32_t height);

/**
 * @brief Passes the snapshot of completion before releasing capture and delivering user events.
 * @param state A live or empty UI thread record, not NULL.
 * @param snapshot A required independent record without own ownership; does not match state.
 *     Gets all previous fields and the payload reference that the caller releases after
 *     callbacks.
 * @return Unit after copying/clearing live and changing serial with keeping LIVE notifying.
 *     Even an empty entry changes serial. NULL/matching addresses return zero without change;
 *     memory, capture, events and payload release are not executed.
 */
int tkui_data_drag_detach(tkui_data_drag_state *state, tkui_data_drag_state *snapshot);

#ifdef __cplusplus
}
#endif
#endif
