/**
 * @file tkui_raster_marks.h
 * @brief Common smoothed marks, chevrons and focus contours without window system.
 */
#ifndef TACTIK_CORE_RASTER_MARKS_H
#define TACTIK_CORE_RASTER_MARKS_H

#include "tkui_raster.h"

#ifdef __cplusplus
extern "C"
{
#endif

/** @brief The vertex of the broken in physical pixels of the full framebuffer. */
typedef struct tkui_raster_point
{
    int32_t x, y;
} tkui_raster_point;

/**
 * @brief Leaves the rectangular content inside the inner arc of the rounded frame.
 * @param radius The radius in physical pixels; negative values are considered zero.
 * @return Indent not less than 1; supports all positive int without overflow.
 */
int tkui_raster_frame_inset(int radius);

/**
 * @brief Calculates two lines of plus or minus signs for TabView/Toolbar.
 * @param slot Full ordered borders in physical pixels, not NULL.
 * @param requested_size Requested side from 0 to 32767 physical pixels.
 * @param diagonal A non-zero value is selected by X, zero is selected by a plus sign.
 * @param actual_size The required output of the actual side is not less than 4; saved in case of error.
 * @param points Required independent array of two three-vertices broken; the last vertices
 *     repeats the second, the array does not intersect with slot/actual_size.
 * @return 1 on success, otherwise 0 without changing output; all arithmetic supports int32_t slot.
 */
int tkui_raster_cross_geometry(const tkui_core_rect *slot,
                               int requested_size,
                               int diagonal,
                               int *actual_size,
                               tkui_raster_point points[2][3]);

/**
 * @brief Calculates the Calendar/TabView side arrow with the original integer rounding.
 * @param slot Full ordered borders in physical pixels, not NULL.
 * @param requested_size Requested side from 0 to 32767 pixels.
 * @param direction Negative values point to the left, the rest to the right.
 * @param bounds A square arrow output is required; alias slot is allowed.
 * @param points A mandatory independent array of three vertices, not intersecting with slot/bounds.
 * @return 1 if side is not less than 4, otherwise 0 with outputs retained.
 */
int tkui_raster_navigation_geometry(const tkui_core_rect *slot,
                                    int requested_size,
                                    int direction,
                                    tkui_core_rect *bounds,
                                    tkui_raster_point points[3]);

/**
 * @brief Calculates the previous TreeView/Menu chevron geometry without dependence on renderer.
 * @param slot An ordered semi-open rect of placement; not NULL, allows the whole int32_t.
 * @param requested_size The desired side in physical pixels is 0..32767 after DPI.
 * @param expanded A non-zero value points the arrow down, a zero point to the right.
 * @param bounds Full arrow area output required; alias slot allowed.
 * @param points Required three-vertical output for tkui_raster_stroke or system fallback. The
 * array does not intersect with slot/bounds; ownership of the outputs is not passed.
 * @return 1 for ready geometry; 0 for error or side less than 4 px, outputs are preserved.
 * Centering and integer fractions of the source native renderer are preserved without clipping.
 */
int tkui_raster_chevron_geometry(const tkui_core_rect *slot,
                                 int requested_size,
                                 int expanded,
                                 tkui_core_rect *bounds,
                                 tkui_raster_point points[3]);

/**
 * @brief Draws two thick sections as one smoothed fractal with rounded ends.
 * @param surface Borrowed framebuffer; not NULL, respects tkui_raster_surface contract.
 * @param bounds Borrowing cut-off area in physical pixels; not NULL. Empty area is skipped,
 * inverted borders are not allowed.
 * @param points Borrowing three consecutive vertices; not NULL. The span on each axis is no
 * more than 32767 pixels; position allows the whole int32_t.
 * @param thickness Thickness in physical pixels from 1 to 32767 inclusive.
 * @param color RGB color; the older byte is replaced by surface->alpha.
 * @return 1 for success, including empty clip; 0 for invalid arguments without writing.
 * @note The two layers are combined before mixing, so the seam does not darken.
 */
int tkui_raster_stroke(tkui_raster_surface *surface,
                       const tkui_core_rect *bounds,
                       const tkui_raster_point points[3],
                       int thickness,
                       uint32_t color);

/**
 * @brief Draws the standard Checkbox with the previous geometry of the Windows renderer.
 * @param surface Borrowed framebuffer; not NULL.
 * @param box Full borders of the indicator; not NULL, positive dimensions. The smaller side is
 * no more than 32767; if the side is less than 4, the drawing is omitted.
 * @param thickness The requested width in pixels; limited to 1..size/4.
 * @param color RGB color; the older byte is replaced by surface->alpha.
 * @return 1 for success or too small indicator; 0 for error without writing.
 */
int tkui_raster_tick(tkui_raster_surface *surface,
                     const tkui_core_rect *box,
                     int thickness,
                     uint32_t color);

/**
 * @brief Draws a horizontal partial checkbox or tree node.
 * @param surface Borrowed framebuffer; not NULL, clip includes component constraints.
 * @param box Full borders of the indicator; not NULL, positive dimensions. The smaller side is
 * no more than 32767; if the side is less than 4, the drawing is omitted.
 * @param thickness The requested width in pixels; limited to 1..size/2.
 * @param color RGB color; the older byte is replaced by surface->alpha.
 * @return 1 for success or too small indicator; 0 for error without writing.
 */
int tkui_raster_indeterminate(tkui_raster_surface *surface,
                              const tkui_core_rect *box,
                              int thickness,
                              uint32_t color);

/**
 * @brief Draws only a smooth rounded outline, preserving the inner pixels.
 * @param surface Borrowed framebuffer; not NULL.
 * @param bounds Full boundary of the loop; non-NULL, positive sizes in the int32_t range.
 * @param thickness The thickness in physical pixels; limited from 1 to the rounded up half of
 * the smaller side and a maximum of 32767. Tight geometry is filled entirely.
 * @param radius The radius in pixels; limited from 0 to half the smaller side and 32767.
 * @param color Already selected semantic RGB color; the older byte is replaced by surface->alpha.
 * @return 1 for success, including empty clip; 0 for invalid arguments without writing.
 * @note Decisions about focus, accessibility, theme, contrast and DPI are made by the calling backend.
 */
int tkui_raster_outline(tkui_raster_surface *surface,
                        const tkui_core_rect *bounds,
                        int thickness,
                        int radius,
                        uint32_t color);

/**
 * @brief Paints a feathered focus glow inside the full outline of a control.
 * @param surface Borrowed framebuffer; not NULL.
 * @param bounds Full positive control or item bounds in physical pixels; not NULL.
 * @param radius Corner radius in physical pixels, limited as in tkui_raster_outline.
 * @param scale Physical pixels per DIP, in (0, 512].
 * @param theme Borrowed resolved theme; not NULL.
 * @param background RGB of the underlying control, used to resolve contrast.
 * @param high_contrast Nonzero for a solid outline using the system palette.
 * @return 1 for success, including an empty clip; 0 for invalid arguments.
 */
int tkui_raster_focus(tkui_raster_surface *surface,
                      const tkui_core_rect *bounds,
                      int radius,
                      float scale,
                      const tkui_theme *theme,
                      tkui_color background,
                      int high_contrast);

#ifdef __cplusplus
}
#endif
#endif
