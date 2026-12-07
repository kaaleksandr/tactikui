/** @file tkui_toolbar_layout.h @brief Toolbar layout without window resources and allocations. */
#ifndef TACTIK_CORE_TOOLBAR_LAYOUT_H
#define TACTIK_CORE_TOOLBAR_LAYOUT_H

#include "tkui_widget_state.h"

#ifdef __cplusplus
extern "C"
{
#endif

/**
 * @brief Provides the unique state of a node in an existing backend tree.
 * @param node A live borrowed node, not NULL; connections do not change during calculation.
 * @param context Borrowing data from the adapter; NULL validity is determined by the backend.
 * @return Not NULL, borrowed variable state until the end of the operation; no callbacks and no memory.
 */
typedef tkui_widget_state *(*tkui_toolbar_state_fn)(tkui_widget *node, void *context);

/**
 * @brief Measures the natural width of a single child without changing the tree.
 * @param node A live borrowed child of the panel, not NULL.
 * @param width Requires output of non-negative width in physical pixels.
 * @param context Borrowing adapter data; NULL allowed backend.
 * @return TKUI_OK with width or measurement error; does not trigger events and re-entry.
 */
typedef tkui_status (*tkui_toolbar_measure_fn)(tkui_widget *node, int *width, void *context);

/**
 * @brief Measures the natural width of the Toolbar before moving AS_NEEDED into the overflow.
 * @param widget Borrowed state of the panel, not NULL; tree is acyclic.
 * @param button The borrowed service button is NULL if it has not been created yet.
 * @param state Required adapter of only state children, without changing the tree.
 * @param measure Required adapter to measure only participating commands/separators.
 * @param context Borrowing context of both adapters before returning; NULL is resolved by the adapters.
 * @param gap A non-negative space in physical pixels after DPI.
 * @param width Required width output without padding; saved on error.
 * @return TKUI_OK with width 0..TKUI_LAYOUT_MAX_EXTENT, adapter error or TKUI_ERROR_ARGUMENT.
 *     ALWAYS only considers the service button; hidden of the current layout does not affect
 *     the measurement. Head/tail/duplicate separators are not measured. The kernel does not
 *     allocate memory.
 */
tkui_status tkui_core_toolbar_measure_width(const tkui_widget_state *widget,
                                            tkui_widget *button,
                                            tkui_toolbar_state_fn state,
                                            tkui_toolbar_measure_fn measure,
                                            void *context,
                                            int gap,
                                            int *width);

/**
 * @brief Places Toolbar commands, hiding the last ones AS_NEEDED and keeping NEVER.
 * @param widget Live panel state, not NULL; tree acyclic, list size less than INT_MAX.
 * @param button The state of the service button of this panel is not NULL.
 * @param state Required adapter of only state of child nodes, without re-sign-in.
 * @param context Borrowed context state before return; NULL is allowed by the adapter.
 * @param width The non-negative client width in physical pixels.
 * @param height The non-negative client height in physical pixels.
 * @param padding Non-negative internal indentation after DPI in physical pixels.
 * @param gap A non-negative space after DPI in physical pixels.
 * @return TKUI_OK after writing hidden, overflow_count, layout_bounds/placed and
 *     layout_signature; TKUI_ERROR_ARGUMENT unchanged with incorrect scalar parameters/NULL.
 *     Children's measurements are non-negative. Dimensions are saturated to
 *     TKUI_LAYOUT_MAX_EXTENT; visible and measurements are not changed. Unplaced nodes retain
 *     their previous bounds. Memory and system resources are not used.
 */
tkui_status tkui_core_toolbar_arrange(tkui_widget_state *widget,
                                      tkui_widget_state *button,
                                      tkui_toolbar_state_fn state,
                                      void *context,
                                      int width,
                                      int height,
                                      int padding,
                                      int gap);

/**
 * @brief Calculates the center decorative line of the Toolbar separator without overflow.
 * @param bounds Borrowing ordered physical boundaries, not NULL.
 * @param inset A non-negative desired vertical indentation in pixels; limited to one-third of the height.
 * @param thickness The non-negative desired thickness in pixels; limited by width.
 * @param result Required geometry output; allows matching with bounds.
 * @return One for success, including empty line; zero for failure without changing the result.
 */
int tkui_core_toolbar_separator(const tkui_core_rect *bounds,
                                int inset,
                                int thickness,
                                tkui_core_rect *result);

#ifdef __cplusplus
}
#endif
#endif
