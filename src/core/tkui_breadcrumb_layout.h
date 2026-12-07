/** @file tkui_breadcrumb_layout.h @brief Geometry and navigation of the path without a window system. */
#ifndef TACTIK_CORE_BREADCRUMB_LAYOUT_H
#define TACTIK_CORE_BREADCRUMB_LAYOUT_H
#include "tkui_widget_state.h"
#ifdef __cplusplus
extern "C"
{
#endif

/** @brief Service purposes of navigation path. */
enum
{
    TKUI_CORE_BREADCRUMB_NONE = -1,
    TKUI_CORE_BREADCRUMB_OVERFLOW = -2
};

/**
 * @brief Reads the measured metrics of one point without changing the model.
 * @param context Borrowed backend context; NULL validity is set by the adapter.
 * @param index Checked source index 0..count-1.
 * @param width Requires output of positive point width in physical pixels.
 * @param left Required output of non-negative prefix in pixels with separators.
 * @return Returns nothing; the metrics are consistent and remain until the end of the calculation.
 */
typedef void (*tkui_breadcrumb_geometry_fn)(const void *context,
                                            int index,
                                            int *width,
                                            int64_t *left);

/** @brief Borrowing dimensions; prefixes use the source width of the separator. */
typedef struct tkui_breadcrumb_geometry
{
    int count, total, separator, overflow_width;
    tkui_breadcrumb_geometry_fn read;
    const void *context;
} tkui_breadcrumb_geometry;

/** @brief Collapse result; first_visible == 0 means no dot. */
typedef struct tkui_breadcrumb_layout
{
    tkui_core_rect bounds, overflow;
    int first_visible, separator;
} tkui_breadcrumb_layout;

/** @brief Semantic direction, independent of the backend key codes. */
typedef enum tkui_breadcrumb_navigation
{
    TKUI_BREADCRUMB_NORMALIZE,
    TKUI_BREADCRUMB_LEFT,
    TKUI_BREADCRUMB_RIGHT,
    TKUI_BREADCRUMB_HOME,
    TKUI_BREADCRUMB_END
} tkui_breadcrumb_navigation;

/**
 * @brief Collapses the initial ancestors, leaving space for the current item.
 * @param geometry Not NULL; count/total/separator/overflow_width are non-negative; read is
 *     required if count > 0. total — full width with saturation to INT_MAX.
 * @param bounds Not NULL; ordered coordinates in pixels, width not greater than INT_MAX.
 * @param result Mandatory output; saved on error, alias bounds allowed.
 * @return OK or ARGUMENT; no memory allocations and no model changes.
 */
tkui_status tkui_core_breadcrumb_layout(const tkui_breadcrumb_geometry *geometry,
                                        const tkui_core_rect *bounds,
                                        tkui_breadcrumb_layout *result);

/**
 * @brief Finds the cropped area of a point or polygon.
 * @param geometry Same borrowed dimensions as in the layout calculation; not NULL.
 * @param layout The agreed calculation result for this model; not NULL.
 * @param index The source index or TKUI_CORE_BREADCRUMB_OVERFLOW.
 * @param result Mandatory exit; reset if hidden or wrong target.
 * @return 1 for non-empty area, otherwise 0; no memory allocations.
 */
int tkui_core_breadcrumb_item_rect(const tkui_breadcrumb_geometry *geometry,
                                   const tkui_breadcrumb_layout *layout,
                                   int index,
                                   tkui_core_rect *result);

/**
 * @brief Selects the visible target of the keyboard, including the ellipses.
 * @param count A non-negative number of points.
 * @param first_visible First visible index: 0 for empty model, otherwise 0..count-1.
 * @param current The original index or NONE/OVERFLOW; the outdated index is normalized.
 * @param command The semantic command NORMALIZE..END.
 * @return Visible index, OVERFLOW or NONE with empty model/error arguments.
 */
int tkui_core_breadcrumb_navigate(int count,
                                  int first_visible,
                                  int current,
                                  tkui_breadcrumb_navigation command);
#ifdef __cplusplus
}
#endif
#endif
