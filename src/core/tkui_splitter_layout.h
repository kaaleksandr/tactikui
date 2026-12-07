/** @file tkui_splitter_layout.h @brief The overall state and geometry of the two panels without the OS API. */
#ifndef TACTIK_CORE_TKUI_SPLITTER_LAYOUT_H
#define TACTIK_CORE_TKUI_SPLITTER_LAYOUT_H
#include "tkui_widget_state.h"
#ifdef __cplusplus
extern "C"
{
#endif

/** @brief UI thread status: DIP sizes, capture offset in physical pixels. */
typedef struct tkui_splitter_state
{
    tkui_orientation orientation;
    int position, min_sizes[2], thickness;
    int dragging, drag_cancelled, drag_origin_position, drag_origin_actual;
    int drag_pointer_offset;
    unsigned
        drag_serial; /**< The capture generation cuts off the continuation of the outdated callback. */
    unsigned mutation_serial; /**< The audit of the item cuts out obsolete change events. */
} tkui_splitter_state;

/** @brief Borrowing geometry parameters; all dimensions are already translated into physical pixels. */
typedef struct tkui_splitter_layout_input
{
    tkui_core_rect bounds;
    tkui_orientation orientation;
    int padding, thickness, position; /**< position=TKUI_AUTO or a non-negative panel length. */
    int minimum
        [2]; /**< Maximum of the apparent minimum of the panel and its child minimum after DPI. */
    unsigned visible_mask; /**< The 0/1 bits show the visibility of the corresponding panel. */
} tkui_splitter_layout_input;

/** @brief Geometry inside bounds; hidden panels and missing handles have zero boundaries. */
typedef struct tkui_splitter_layout
{
    tkui_core_rect panes[2], handle, content;
    int count, vertical, axis_start, available, position, minimum, maximum;
} tkui_splitter_layout;

/**
 * @brief Sets the default separator settings without window context.
 * @param state An uninitialized state without resources, not NULL.
 * @return Returns nothing; horizontal axis, AUTO, 8 DIP thickness, gesture not active.
 */
void tkui_core_splitter_init(tkui_splitter_state *state);

/**
 * @brief Calculates panels, handles and position constraints with proportional compression of minimums.
 * @param input Borrowed parameters, not NULL; bounds are ordered, lengths are no longer than
 * INT_MAX. Indent/thickness/minimums are non-negative, position>=0 or AUTO, visible_mask=0..3.
 * @param result Required output, not NULL; error saves it, alias input/result is forbidden.
 * @return OK or ARGUMENT; no allocations, callbacks, and DPI/window system dependencies.
 */
tkui_status tkui_core_splitter_layout(const tkui_splitter_layout_input *input,
                                      tkui_splitter_layout *result);
#ifdef __cplusplus
}
#endif
#endif
