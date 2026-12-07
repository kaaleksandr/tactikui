/** @file tkui_sdl_app_calendar_internal.h @brief Public SDL Calendar resources and transactions. */
#ifndef TACTIK_SDL_APP_CALENDAR_INTERNAL_H
#define TACTIK_SDL_APP_CALENDAR_INTERNAL_H
#include "tkui_sdl_app_internal.h"
#ifdef TACTIK_SDL_APP_TEXT
#include "tkui_sdl_calendar_view.h"
#include "tkui_calendar_locale.h"

/** @brief The model is stored only in widget.state.calendar; here are the derived snapshots and locale. */
typedef struct tkui_sdl_app_calendar
{
    tkui_sdl_calendar_view *view, *pending;
    tkui_calendar_locale *locale;
    char *locale_name;
    tkui_theme theme;
    tkui_style style;
    float scale;
    int high_contrast, staged;
    int motion_active; /**< The last frame of the transition also needs to be redrawn. */
    double
        wheel_y; /**< Fractional balance in SDL units; the native wheel of the common model is not duplicated. */
    uint64_t
        input_serial; /**< Changing the model cancels the continuation of the previous user gesture. */
} tkui_sdl_app_calendar;

/**
 * @brief Releases the current/prepared frames and your own snapshot locale.
 * @param resource The transferred ownership is either NULL; invalid after call.
 * @return Returns nothing; the overall state of the widget is not released.
 */
void tkui_sdl_app_calendar_destroy(tkui_sdl_app_calendar *resource);

/**
 * @brief Prepares an independent frame for the window's general transaction; adds a local date when created.
 * @param node Live Calendar, not NULL; no resources allowed only at creation.
 * @param theme Borrowed effective theme, not NULL.
 * @param scale The window scale is checked (0.512)].
 * @param high_contrast A non-zero value uses system colors.
 * @return OK or memory/locale/time/text error; committed frame saved.
 */
tkui_status tkui_sdl_app_calendar_stage(tkui_widget *node,
                                        const tkui_theme *theme,
                                        float scale,
                                        int high_contrast);

/**
 * @brief Prepares the frame in the final geometry of the overall layout.
 * @param window Live UI thread window, not NULL.
 * @param node A hosted Calendar with resources, not NULL.
 * @return OK or error; the committed frame is replaced only after success.
 */
tkui_status tkui_sdl_app_calendar_prepare(tkui_window *window, tkui_widget *node);

/**
 * @brief Publish or discard a prepared frame without events.
 * @param node A held host, not NULL; no resources allowed.
 * @param commit A non-zero value publishes pending.
 * @return Returns nothing; no memory is allocated.
 */
void tkui_sdl_app_calendar_finish(tkui_widget *node, int commit);

/**
 * @brief Reads the natural size of the current frame for the overall layout.
 * @param node Live Calendar with resources, not NULL.
 * @param width Available width or -1; not used.
 * @param vertical A non-zero value selects the height.
 * @param extent Required output physical size with limitation of overall layout.
 * @param context Not used, NULL is allowed.
 * @return OK or metric error; no state changes.
 */
tkui_status tkui_sdl_app_calendar_measure(
    const tkui_widget *node, int width, int vertical, int *extent, void *context);

/**
 * @brief Atomically changes the style or alignment of Calendar and neighboring frames.
 * @param node Verified live Calendar UI thread with resources not NULL.
 * @param style Borrowed valid style or NULL to change alignment.
 * @param alignment Checked LEFT/CENTER/RIGHT; used with NULL style.
 * @return OK or error with restoring properties/frame/geometry; no CHANGE.
 */
tkui_status tkui_sdl_app_calendar_set_appearance(tkui_widget *node,
                                                 const tkui_style *style,
                                                 tkui_text_align alignment);

/**
 * @brief Publishes the modified model/layout in the general layout or active update package.
 * @param node The Calendar held under the SDK guard, not NULL; the caller rolls back the properties on failure.
 * @return OK or error with commit frame/geometry save; no invalidation and events.
 */
tkui_status tkui_sdl_app_calendar_publish(tkui_widget *node);

/**
 * @brief Cancels the previous gesture, channels and the corresponding Calendar capture after successful model change.
 * @param node A held live Calendar with resources, not NULL; called in the UI thread.
 * @return Returns nothing; increases input generation, no memory is allocated.
 */
void tkui_sdl_app_calendar_cancel(tkui_widget *node);

/**
 * @brief Apply the Calendar keyboard/pointer and deliver the events of the selection.
 * @param node Live Calendar under lifetime guard router, not NULL.
 * @param notice Notification to the router, including focus change.
 * @param event Borrowed snapshot or NULL outside EVENT.
 * @param window Live window router, not NULL; gets input_status.
 * @return One for the processed command, otherwise zero; the callback can delete the source.
 */
int tkui_sdl_app_calendar_notify(tkui_widget *node,
                                 tkui_sdl_input_notice notice,
                                 const tkui_sdl_event *event,
                                 tkui_window *window);

/**
 * @brief Updates the hover/pressed targets and the nearest frame of the Calendar common transitions.
 * @param node A retained Calendar UI thread, not NULL; dead allowed before collector.
 * @param now Monotone milliseconds; channels use the lower 32 bits.
 * @param deadline Minimum absolute duration or NULL; rest does not change output.
 * @param reset A non-zero value removes the gesture and immediately ends the transitions.
 * @return One if switching is active, otherwise zero; no memory and system timers are created.
 */
int tkui_sdl_app_calendar_motion(tkui_widget *node, uint64_t now, uint64_t *deadline, int reset);
#endif
#endif
