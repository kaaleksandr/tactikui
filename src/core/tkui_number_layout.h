/** @file tkui_number_layout.h @brief General geometry and hit testing of NumberBox buttons. */
#ifndef TACTIK_CORE_TKUI_NUMBER_LAYOUT_H
#define TACTIK_CORE_TKUI_NUMBER_LAYOUT_H
#include "tkui_widget_state.h"
#ifdef __cplusplus
extern "C"
{
#endif

/**
 * @brief Places horizontal field buttons or vertical popup buttons.
 * @param bounds Borrowing ordered physical boundaries; NULL is rejected.
 * @param placement HIDDEN/COMPACT/INLINE for field; ignored for popup.
 * @param button_width The non-negative width of the button in physical pixels; ignored for popup.
 * @param popup A non-zero value divides the entire area in half: increase at the top.
 * @param decrement Independent output required; zero rectangle in absence/error.
 * @param increment Independent output required; zero rectangle in absence/error.
 * @return 1 on success (including empty area), otherwise 0; no memory is allocated. For
 * NULL/output matches, the available outputs are not changed.
 */
int tkui_core_number_buttons(const tkui_core_rect *bounds,
                             tkui_number_spin_button_placement placement,
                             int button_width,
                             int popup,
                             tkui_core_rect *decrement,
                             tkui_core_rect *increment);

/**
 * @brief Determines the button by semi-open rectangles of common geometry.
 * @param decrement The borrowed reduction area is either NULL.
 * @param increment Borrowing area of increase or NULL.
 * @param x The physical coordinate of the pointer; may be outside the component.
 * @param y The physical coordinate of the pointer; may be outside the component.
 * @return 0 for decrease, 1 for increase, -1 off buttons; decrease has priority.
 */
int tkui_core_number_hit(const tkui_core_rect *decrement,
                         const tkui_core_rect *increment,
                         int x,
                         int y);
#ifdef __cplusplus
}
#endif
#endif
