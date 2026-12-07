/** @file tkui_sdl_datetime_panel.h @brief Working SDL popup of the list DatePicker and TimePicker. */
#ifndef TACTIK_SDL_DATETIME_PANEL_H
#define TACTIK_SDL_DATETIME_PANEL_H
#include "tkui_sdl_datetime_view.h"
#include "tkui_sdl_combo_panel.h"

/** @brief Entries are borrowed only until create returns; date/time is an independent working choice. */
typedef struct tkui_sdl_datetime_panel_options
{
    const tkui_theme *theme;
    const tkui_style *style;
    const tkui_calendar_state *calendar;
    const tkui_datetime_state *datetime;
    tkui_widget_kind kind;
    tkui_date date;
    tkui_time time;
    const char *locale, *path;
    int high_contrast, animate;
} tkui_sdl_datetime_panel_options;

/** @brief The panel owns the window, canvas, images, and nested list; owner is not held. */
typedef struct tkui_sdl_datetime_panel
{
    tkui_sdl_window *native;
    tkui_sdl_canvas *canvas;
    tkui_sdl_datetime_view *view;
    tkui_sdl_datetime_lists *lists;
    tkui_sdl_combo_panel *combo;
    tkui_calendar_state calendar;
    tkui_datetime_state datetime;
    tkui_theme theme;
    tkui_style style;
    tkui_sdl_size size;
    char *locale_name, *path;
    int high_contrast, animate, hovered, pressed, captured, focus, combo_field, motion_active;
    int cancelled; /**< The finish command immediately cancels subsequent animation deadlines. */
    uint32_t now;
} tkui_sdl_datetime_panel;

/** @brief Caller commands; the confirmed date/time is in an independent panel.lists. */
enum
{
    TKUI_DATETIME_PANEL_CANCEL = 1,
    TKUI_DATETIME_PANEL_ACCEPT = 2
};

/**
 * @brief Creates a hidden child popup and independent work lists/first frame.
 * @param owner The displayed UI thread window is not NULL; it lives until the destroy panel.
 * @param x The horizontal offset from owner in SDL units.
 * @param y Vertical offset from owner in SDL units.
 * @param options Required are theme, style, calendar/datetime, and DatePicker/TimePicker type.
 *     locale/path - strict UTF-8 or NULL for system; all inputs are copied.
 * @param result Required possessive output; NULL on failure, destroy on success.
 * @return OK or argument/locale/font/memory/SDL error; owner and its value remain unchanged.
 */
tkui_status tkui_sdl_datetime_panel_create(tkui_sdl_window *owner,
                                           int x,
                                           int y,
                                           const tkui_sdl_datetime_panel_options *options,
                                           tkui_sdl_datetime_panel **result);

/**
 * @brief Displays the prepared panel and matches the frame with the confirmed WM geometry.
 * @param panel Live custom UI thread panel, not NULL.
 * @return OK or error; caller retains possession in any outcome.
 */
tkui_status tkui_sdl_datetime_panel_show(tkui_sdl_datetime_panel *panel);

/**
 * @brief Destroys the nested list, then the canvas and popup before releasing the images.
 * @param panel Ownership transferred or NULL for no-op; owner still alive.
 * @return OK on release; error saves remaining possession for replay.
 */
tkui_status tkui_sdl_datetime_panel_destroy(tkui_sdl_datetime_panel *panel);

/**
 * @brief Changes part of the working date/time and atomically prepares the dependent lists and frame.
 * @param panel Live UI thread panel, not NULL.
 * @param field Visible part 0..2: year/month/day or hours/minutes/period.
 * @param index The existing index of the corresponding list, 0..count-1.
 * @return OK or error; OOM saves the working value, frame, and open nested list. Repeating the
 *     current index does not allocate memory; the public value and events are not changed.
 */
tkui_status tkui_sdl_datetime_panel_select(tkui_sdl_datetime_panel *panel, int field, int index);

/**
 * @brief Handles input from the panel and its nested list without user callbacks.
 * @param panel Live custom UI thread panel, not NULL.
 * @param event Borrowed SDL snapshot, not NULL; foreign windows are ignored.
 * @param actions Mandatory CANCEL/ACCEPT output; reset before processing.
 * @return OK or error; with OOM the selection can be repeated, commands are not given. Tab
 *     cyclically changes part/button, Escape first closes the nested list.
 */
tkui_status tkui_sdl_datetime_panel_handle(tkui_sdl_datetime_panel *panel,
                                           const tkui_sdl_event *event,
                                           unsigned *actions);

/**
 * @brief It reconciles geometry, draws dirty frames and maintains transitions only until complete.
 * @param panel Live custom UI thread panel, not NULL.
 * @param now SDL monotonous milliseconds; channels use the lower 32 bits.
 * @param deadline Optional minimum of next frame time; rest preserves output.
 * @return OK or error; OOM alignment saves the previous image/size for replay.
 */
tkui_status tkui_sdl_datetime_panel_frame(tkui_sdl_datetime_panel *panel,
                                          uint64_t now,
                                          uint64_t *deadline);
#endif
