/** @file tkui_sdl_calendar_panel.h @brief Owned SDL popup with independent Calendar snapshot. */
#ifndef TACTIK_SDL_CALENDAR_PANEL_H
#define TACTIK_SDL_CALENDAR_PANEL_H
#include "tkui_sdl_calendar_view.h"
#include "tkui_sdl_canvas.h"
#include "tkui_calendar_locale.h"

/** @brief Borrowing parameters are only valid until create returns. */
typedef struct tkui_sdl_calendar_panel_options
{
    const tkui_theme *theme;
    const tkui_style *style;
    const tkui_calendar_state *state;
    const char *locale, *path;
    tkui_date today;
    int high_contrast, animate;
} tkui_sdl_calendar_panel_options;

/** @brief The panel owns the window, canvas, locale, font path and working snapshot. */
typedef struct tkui_sdl_calendar_panel
{
    tkui_sdl_window *native;
    tkui_sdl_canvas *canvas;
    tkui_sdl_calendar_view *view;
    tkui_calendar_locale *locale;
    char *path;
    tkui_calendar_state state;
    tkui_theme theme;
    tkui_style style;
    tkui_sdl_size size;
    tkui_date today;
    int high_contrast, animate, hovered, pressed, captured, motion_active;
    uint32_t now;
    double wheel_y; /**< A small balance of pages; published with a successful frame. */
} tkui_sdl_calendar_panel;

/** @brief Caller commands; the selected date is stored in the independent working model panel.state. */
enum
{
    TKUI_CALENDAR_PANEL_CANCEL = 1,
    TKUI_CALENDAR_PANEL_ACCEPT = 2
};

/**
 * @brief Changes the working selection by keyboard/mouse and scrolls the wheel without callbacks.
 * @param panel Live UI thread popup, not NULL.
 * @param event Borrowed event, not NULL; other windows are ignored.
 * @param actions Mandatory CANCEL/ACCEPT output, not NULL; reset before processing.
 * @return OK or error of preparation with saving the working model/frame; field remains
 *     unchanged. Enter/Space without repeat and release over the original target confirms the
 *     day. Escape lowers the level or cancels days. Focus lost/hide/close removes capture.
 *     Wheel does not change the selected date and does not return ACCEPT; fractions are dropped
 *     on cancel/model.
 */
tkui_status tkui_sdl_calendar_panel_handle(tkui_sdl_calendar_panel *panel,
                                           const tkui_sdl_event *event,
                                           unsigned *actions);

/**
 * @brief Prepares a hidden full-size popup without holding caller data.
 * @param owner Live displayed UI thread window, not NULL; live until destroy panel.
 * @param x The shift from owner to horizontal in SDL window units.
 * @param y Vertical shift from owner in SDL window units.
 * @param options Theme/style/model is not NULL; locale/path is UTF-8 or NULL for system. today
 *     is an existing date or null fields for missing today.
 * @param result Required possession output; NULL on failure, destroy required.
 * @return OK or argument/font/locale/memory/SDL error; owner is not changed.
 */
tkui_status tkui_sdl_calendar_panel_create(tkui_sdl_window *owner,
                                           int x,
                                           int y,
                                           const tkui_sdl_calendar_panel_options *options,
                                           tkui_sdl_calendar_panel **result);

/**
 * @brief Displays the prepared popup and matches the frame with the actual WM geometry.
 * @param panel Live custom UI thread panel, not NULL.
 * @return OK or SDL/prep error; caller retains ownership with any result.
 */
tkui_status tkui_sdl_calendar_panel_show(tkui_sdl_calendar_panel *panel);

/**
 * @brief Atomically replaces the working model and frame without events and owner field changes.
 * @param panel Live UI thread panel, not NULL.
 * @param state Borrowed valid model; alias panel.state is acceptable.
 * @return OK or error without changing previous model/image/geometry when preparation fails.
 *     Successful model change removes previous pointer gesture and capture; repeat does not
 *     allocate memory.
 */
tkui_status tkui_sdl_calendar_panel_update(tkui_sdl_calendar_panel *panel,
                                           const tkui_calendar_state *state);

/**
 * @brief It adjusts the WM size, draws a dirty frame and supports 120/85ms overall transitions.
 * @param panel Live UI thread panel, not NULL.
 * @param now SDL monotonous milliseconds; channels use the lower 32 bits.
 * @param deadline Minimum absolute duration or NULL; rest preserves output.
 * @return OK or error; the last frame of the transition is requested without the next wake.
 */
tkui_status tkui_sdl_calendar_panel_frame(tkui_sdl_calendar_panel *panel,
                                          uint64_t now,
                                          uint64_t *deadline);

/**
 * @brief Releases the canvas before the popup window, then independent text resources.
 * @param panel Ownership transferred or NULL for no-op; owner still alive.
 * @return OK on release; SDL error saves remaining ownership for replay.
 */
tkui_status tkui_sdl_calendar_panel_destroy(tkui_sdl_calendar_panel *panel);
#endif
