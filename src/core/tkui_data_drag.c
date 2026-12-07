/** @file tkui_data_drag.c @brief Generations, threshold, and ownership transfer of a shared relay session. */
#include "tkui_data_drag.h"
#include <string.h>

/**
 * @brief Advances the generation, keeping zero as the sign of the missing token.
 * @param serial Old generation; UINT64_MAX enabled.
 * @return Next non-zero generation; after UINT64_MAX returns one.
 */
static uint64_t data_drag_next_serial(uint64_t serial)
{
    ++serial;
    return serial ? serial : 1;
}

/**
 * @brief Reserves a free session until the payload and user callbacks are prepared.
 * @param state A free UI thread record, not NULL; notifying must be zero.
 * @param source_id A non-zero persistent source ID.
 * @param index The source string index or host ID to be copied, any int.
 * @param origin The physical starting point in the coordinate system pending movements.
 * @return New non-zero token or zero without changes for invalid/busy inputs.
 */
uint64_t tkui_data_drag_arm(tkui_data_drag_state *state,
                            tkui_widget_id source_id,
                            int index,
                            tkui_data_drag_point origin)
{
    if (!state || !source_id || state->source_id || state->target_id || state->active ||
        state->payload || state->notifying)
    {
        return 0;
    }
    state->serial = data_drag_next_serial(state->serial);
    state->source_id = source_id;
    state->item_id = 0;
    state->index = index;
    state->origin = origin;
    state->point = origin;
    state->accepted = 0;
    return state->serial;
}

/**
 * @brief Passes the finished packet to the same unfinished pending session without retain/release.
 * @param state Pending record without its own payload, not NULL.
 * @param token Nonzero current generation of state.
 * @param payload A ready live packet, not NULL; a single link is passed only on success.
 * @return One when transferring ownership; zero preserves the record and caller reference.
 */
int tkui_data_drag_attach(tkui_data_drag_state *state, uint64_t token, tkui_data_payload *payload)
{
    if (!state || !token || state->serial != token || !state->source_id || state->active ||
        state->payload || !payload || !payload->references || payload->count < 1 ||
        payload->primary < 0 || payload->primary >= payload->count || !payload->items ||
        !payload->items_utf8)
    {
        return 0;
    }
    state->item_id = payload->items[payload->primary].item_id;
    state->payload = payload;
    return 1;
}

/**
 * @brief Makes the prepared session active when the threshold limit is reached.
 * @param state Pending record with its own payload, not NULL.
 * @param token Nonzero current generation of state.
 * @param point A physical point in the same coordinate system as origin.
 * @param width The positive horizontal threshold in physical pixels.
 * @param height The positive vertical threshold in physical pixels.
 * @return One when switching active=1/accepted=0; zero without changes inside the open
 *     threshold rectangle, incorrect entries or already started session.
 */
int tkui_data_drag_start(tkui_data_drag_state *state,
                         uint64_t token,
                         tkui_data_drag_point point,
                         uint32_t width,
                         uint32_t height)
{
    int64_t x, y;
    if (!state || !token || state->serial != token || !state->source_id || state->active ||
        !state->payload || !width || !height)
    {
        return 0;
    }
    /* The difference of extreme int32 is placed in int64; the denial of UINT32_MAX is also safe. */
    x = (int64_t)point.x - state->origin.x;
    y = (int64_t)point.y - state->origin.y;
    if (x > -(int64_t)width && x < (int64_t)width && y > -(int64_t)height && y < (int64_t)height)
    {
        return 0;
    }
    state->point = point;
    state->active = 1;
    state->accepted = 0;
    return 1;
}

/**
 * @brief Disconnects the old snapshot, keeping live notifying when inserted cancel.
 * @param state A live or empty UI thread record, not NULL.
 * @param snapshot Independent binding exit without previous ownership; not equal to state. Gets
 *     the payload reference that the caller releases after completing callbacks.
 * @return One after ownership transfer and serial change; zero without change at NULL/alias.
 *     Empty record also gets new generation; callbacks and memory release are not available.
 */
int tkui_data_drag_detach(tkui_data_drag_state *state, tkui_data_drag_state *snapshot)
{
    uint64_t serial;
    int notifying;
    if (!state || !snapshot || state == snapshot)
    {
        return 0;
    }
    *snapshot = *state;
    serial = data_drag_next_serial(state->serial);
    notifying = state->notifying;
    memset(state, 0, sizeof(*state));
    state->serial = serial;
    state->notifying = notifying;
    return 1;
}
