/** @file tkui_sdl_calendar_view.h @brief Independent CPU snapshot of three levels of Calendar. */
#ifndef TACTIK_PLATFORM_SDL_CALENDAR_VIEW_H
#define TACTIK_PLATFORM_SDL_CALENDAR_VIEW_H
#include "tkui_caption_view.h"
#include "tkui_sdl.h"
#include <tactik/core/tkui_calendar_input.h>
#include <tactik/core/tkui_calendar_visual.h>

/** @brief Localized UTF-8 adapter captions; all required strings are non-NULL. */
typedef struct tkui_sdl_calendar_labels
{
    const char *title, *today;
    const char *weekdays[7]; /**< Monday..Sunday, regardless of the first column. */
    const char *months[12];  /**< Abbreviated month names for the MONTHS level. */
} tkui_sdl_calendar_labels;

/** @brief Borrowing parameters are only valid until create returns. */
typedef struct tkui_sdl_calendar_options
{
    const tkui_theme *theme;
    const tkui_style *style;
    const tkui_calendar_state *state;
    const tkui_sdl_calendar_labels *labels;
    const char *path;
    tkui_core_rect bounds;
    tkui_date today;
    tkui_text_alignment alignment;
    float scale;
    int face, first_weekday, high_contrast, enabled;
} tkui_sdl_calendar_options;

/** @brief Owner snapshot; does not retain the source model, strings, or adapter data. */
typedef struct tkui_sdl_calendar_view tkui_sdl_calendar_view;

/**
 * @brief Converts the SDL key to a common command for both normal and expanded Calendar.
 * @param key A special TKUI_SDL_KEY or Unicode scalar value.
 * @param command Requires command exit; saved for unsupported key.
 * @return 1 for known command, otherwise 0; no state and no allocations.
 */
int tkui_sdl_calendar_command(uint32_t key, tkui_calendar_key_command *command);

/**
 * @brief Copy the status and the required captions, measure the font and prepare the general Calendar layout.
 * @param options Not NULL; theme/style/state are valid, selected date and month displayed are
 *     available. bounds are arranged, sides 0..32767 px, scale (0,512), first_weekday 0..6;
 *     alignment LEFT/CENTER/RIGHT, path/face match font_open. today — date or null fields.
 *     labels.title is required; today is required in today_visible, weekdays are required in
 *     DAYS, months — in MONTHS. All strings used are strict UTF-8.
 * @param result Required possessive output; NULL on failure, destroy required.
 * @return OK or ARGUMENT/MEMORY/font or text error; the source resources are not changed.
 */
tkui_status tkui_sdl_calendar_view_create(const tkui_sdl_calendar_options *options,
                                          tkui_sdl_calendar_view **result);

/**
 * @brief Releases a full or partial snapshot, saving the caller resources.
 * @param view The transferred ownership is either NULL; the pointer is invalid after the call.
 * @return Returns nothing; caption models and fonts are released in order of ownership.
 */
void tkui_sdl_calendar_view_destroy(tkui_sdl_calendar_view *view);

/**
 * @brief Draws the finished Calendar with common palette, shapes and caption renderer.
 * @param view A non-null, initialized snapshot.
 * @param surface Borrowed framebuffer from dirty/ancestor clip, not NULL; fields are preserved.
 * @param now Monotonic milliseconds by module 2^32 for transition channels.
 * @param focused A non-zero value shows the focus of the selected date/period.
 * @return OK or renderer/caption error; memory not allocated, source data not read.
 */
tkui_status tkui_sdl_calendar_view_draw(const tkui_sdl_calendar_view *view,
                                        tkui_raster_surface *surface,
                                        uint32_t now,
                                        int focused);

/**
 * @brief Finds the available part of the image by the general hit test.
 * @param view The snapshot is either NULL; disabled has no available targets.
 * @param x The horizontal coordinate of the framebuffer in physical pixels.
 * @param y The vertical coordinate of the framebuffer in physical pixels.
 * @return Index or TKUI_CORE_CALENDAR_*; NONE out of available targets/with NULL.
 */
int tkui_sdl_calendar_view_hit(const tkui_sdl_calendar_view *view, int x, int y);

/**
 * @brief Changes the final accessibility of the snapshot without reopening the font or layout.
 * @param view A non-null, initialized snapshot.
 * @param enabled A non-zero value enables the component; zero selects disabled/muted and unmutes the channels.
 * @return Returns nothing; the palette is resolved by its own theme/style/HC without allocations.
 */
void tkui_sdl_calendar_view_enabled(tkui_sdl_calendar_view *view, int enabled);

/**
 * @brief Reads general geometry and natural size by font and theme.
 * @param view A non-null, initialized snapshot.
 * @param layout Required output of the overall geometry in physical pixels.
 * @param width Required output of natural width in physical pixels.
 * @param height Required output of natural height in physical pixels.
 * @return OK or ARGUMENT; if error, the output is saved.
 */
tkui_status tkui_sdl_calendar_view_metrics(const tkui_sdl_calendar_view *view,
                                           tkui_calendar_layout *layout,
                                           int *width,
                                           int *height);

/**
 * @brief Changes the targets of common transitions from the current share, without system timers.
 * @param view A non-null, initialized snapshot.
 * @param hover The index or negative code of the target; inaccessible targets are ignored.
 * @param pressed The index or negative code of the target; inaccessible targets are ignored.
 * @param enabled Total availability; zero clears channels, snapshot availability has priority.
 * @param animate A non-zero value enables animations; HC always disables them.
 * @param now Monotonic milliseconds modulo 2^32.
 * @return One until the next frame is needed, otherwise zero; no memory is allocated.
 */
int tkui_sdl_calendar_view_motion(
    tkui_sdl_calendar_view *view, int hover, int pressed, int enabled, int animate, uint32_t now);

/**
 * @brief Transfers transitions between snapshots of the same period, range and today's date.
 * @param view New finished snapshot, not NULL.
 * @param previous Old snapshot or NULL; changing period/range/today does not transfer gestures.
 *     New disabled/HC snapshot does not inherit channels.
 * @return Returns nothing; resources and geometry are preserved.
 */
void tkui_sdl_calendar_view_copy_motion(tkui_sdl_calendar_view *view,
                                        const tkui_sdl_calendar_view *previous);
#endif
