/** @file tkui_sdl_datetime_view.h @brief Independent CPU snapshot of the date/time list pane. */
#ifndef TACTIK_SDL_DATETIME_VIEW_H
#define TACTIK_SDL_DATETIME_VIEW_H
#include "tkui_sdl_datetime_lists.h"
#include "tkui_sdl_picker_view.h"
#ifdef __cplusplus
extern "C"
{
#endif

/** @brief The image owns the text, font and frames, without holding the source lists. */
typedef struct tkui_sdl_datetime_view tkui_sdl_datetime_view;

/** @brief All pointers are borrowed only until the create returns. */
typedef struct tkui_sdl_datetime_view_options
{
    const tkui_theme *theme;
    const tkui_style *style;
    const tkui_sdl_datetime_lists *lists;
    const char *path;
    float scale;
    int high_contrast, animate;
} tkui_sdl_datetime_view_options;

/**
 * @brief Copy selected captions and prepare natural panel geometry.
 * @param options Valid theme/style/lists, not NULL; scale (0,512]. path — UTF-8 path of the
 *     font to be copied or NULL for the system directory.
 * @param result Required possessive output; NULL on error, destroy required.
 * @return OK or argument/memory/font/text error; caller is not held.
 */
tkui_status tkui_sdl_datetime_view_create(const tkui_sdl_datetime_view_options *options,
                                          tkui_sdl_datetime_view **result);

/**
 * @brief Releases frames before custom models and fonts.
 * @param view The transferred ownership is either NULL; invalid after call.
 * @return Returns nothing; the source lists and windows are unaffected.
 */
void tkui_sdl_datetime_view_destroy(tkui_sdl_datetime_view *view);

/**
 * @brief Atomically replaces geometry, captions and frames of fields when resize.
 * @param view Live own snapshot, not NULL.
 * @param width Width 0..32767 physical pixels.
 * @param height Height 0..32767 physical pixels.
 * @return OK or error saving previous frame; resize does not allocate memory.
 */
tkui_status tkui_sdl_datetime_view_prepare(tkui_sdl_datetime_view *view, int width, int height);

/**
 * @brief Reads the natural size of the panel from the real font metrics.
 * @param view Borrowed ready snapshot, not NULL.
 * @param width Required output width 1..32767 physical pixels.
 * @param height Required independent output height 1..32767 pixels.
 * @return OK or ARGUMENT without changing outputs; no memory is allocated.
 */
tkui_status tkui_sdl_datetime_view_metrics(const tkui_sdl_datetime_view *view,
                                           int *width,
                                           int *height);

/**
 * @brief Reads the same area of the field or button that the renderer and hit test use.
 * @param view The borrowed ready snapshot is either NULL.
 * @param target Part index: 0..2 field, 3 OK, 4 Cancel; other index is rejected.
 * @param bounds Mandatory physical boundary exit; reset if part is absent.
 * @return One for non-empty visible part, otherwise zero; NULL bounds are rejected.
 */
int tkui_sdl_datetime_view_rect(const tkui_sdl_datetime_view *view,
                                int target,
                                tkui_core_rect *bounds);

/**
 * @brief Finds a field or button by the physical coordinates of the panel.
 * @param view The borrowed ready snapshot is either NULL.
 * @param x Horizontal coordinate relative to the panel, any int.
 * @param y Vertical coordinate relative to the panel, any int.
 * @return 0..2 for field, 3 OK, 4 Cancel, -1 outside available areas.
 */
int tkui_sdl_datetime_view_hit(const tkui_sdl_datetime_view *view, int x, int y);

/**
 * @brief Instantly matches field arrows to the only open nested list.
 * @param view The snapshot that can be changed or NULL.
 * @param target Visible part 0..2 or -1 for closing; hidden/other target closes all parts.
 * @return Returns nothing; captions/geometry/channels are preserved, no memory is allocated.
 */
void tkui_sdl_datetime_view_open(tkui_sdl_datetime_view *view, int target);

/**
 * @brief Continues the general hover/pressed transitions, immediately refreshing the focus.
 * @param view Live snapshot or NULL.
 * @param hovered Target 0..4 or -1 for no guidance.
 * @param pressed Target 0..4 or -1 for no push.
 * @param focus Target 0..4 or -1 for no keyboard focus.
 * @param now The monotonous time in milliseconds modulo uint32_t.
 * @return One when animation is active, otherwise zero; HC/reduced motion are instantaneous.
 */
int tkui_sdl_datetime_view_motion(
    tkui_sdl_datetime_view *view, int hovered, int pressed, int focus, uint32_t now);

/**
 * @brief Moves the current channels when replacing the working model snapshot.
 * @param target Changeable own shot or NULL; HC/reduced motion suppresses the transfer.
 * @param source The borrowed previous snapshot is either NULL; can be deleted after call.
 * @return Returns nothing; transfer is only possible between visible homonymous parts.
 */
void tkui_sdl_datetime_view_copy_motion(tkui_sdl_datetime_view *target,
                                        const tkui_sdl_datetime_view *source);

/**
 * @brief Immediately removes hover/pressed and their timeouts when canceling panels.
 * @param view Live snapshot or NULL for no-op.
 * @param now Monotone milliseconds modulo uint32_t for resetting field channels.
 * @return Returns nothing; no memory is allocated, captions and keyboard focus are preserved.
 */
void tkui_sdl_datetime_view_reset_motion(tkui_sdl_datetime_view *view, uint32_t now);

/**
 * @brief Draws the panel using common picker/caption/raster paths without allocating memory.
 * @param view Borrowed ready snapshot, not NULL.
 * @param surface Borrowed framebuffer from dirty clip, not NULL; settings are saved.
 * @param now The monotonous time in milliseconds modulo uint32_t for channels.
 * @return OK or ARGUMENT/renderer error; empty viewport allowed, clip respected.
 */
tkui_status tkui_sdl_datetime_view_draw(const tkui_sdl_datetime_view *view,
                                        tkui_raster_surface *surface,
                                        uint32_t now);
#ifdef __cplusplus
}
#endif
#endif
