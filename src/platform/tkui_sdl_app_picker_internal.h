/** @file tkui_sdl_app_picker_internal.h @brief Resources and transactions of public SDL date/time fields. */
#ifndef TACTIK_SDL_APP_PICKER_INTERNAL_H
#define TACTIK_SDL_APP_PICKER_INTERNAL_H
#include "tkui_sdl_app_internal.h"
#ifdef TACTIK_SDL_APP_TEXT
#include "tkui_sdl_picker_view.h"
#include "tkui_calendar_locale.h"

/**
 * @brief Closes the calendar or list pane without changing the value.
 * @param app A non-null, live application on its UI thread.
 * @return OK or SDL error with remaining ownership retained for replay. Each released pointer
 *     is immediately reset; the nested list is deleted before owner.
 */
tkui_status tkui_sdl_app_picker_popup_cancel(tkui_app *app);

/**
 * @brief Closes any view of the workspace before changing or removing its anchor/parent.
 * @param root The root of the live or closing branch of the UI thread, not NULL.
 * @return OK or SDL error; callbacks are not called.
 */
tkui_status tkui_sdl_app_picker_popup_cancel_branch(tkui_widget *root);

/**
 * @brief Prepares and displays an independent working panel relative to the field.
 * @param node Live DatePicker/CalendarDatePicker/TimePicker under external lifetime guard, not NULL.
 * @return OK or error; the old panel is saved if the new one is not prepared.
 */
tkui_status tkui_sdl_app_picker_popup_open(tkui_widget *node);

/**
 * @brief Checks the anchor relevance and maintains frames/transitions of the main and nested panels.
 * @param app A non-null, live application on its UI thread.
 * @param now SDL monotonous milliseconds.
 * @param deadline Optional minimum time of next frame; NULL is allowed.
 * @return OK or error; the obsolete panel is deleted without changing the value.
 */
tkui_status tkui_sdl_app_picker_popup_frame(tkui_app *app, uint64_t now, uint64_t *deadline);

/**
 * @brief Deliver input from the main/nested panel and accepts value via the common protocol.
 * @param app A non-null, live application on its UI thread.
 * @param event Borrowed SDL event, not NULL.
 * @param handled Required event absorption output, not NULL.
 * @return OK or error; callbacks can remove the field/window, the previous panel is not used.
 */
tkui_status tkui_sdl_app_picker_popup_event(tkui_app *app,
                                            const tkui_sdl_event *event,
                                            int *handled);

/** @brief The model is stored only in widget.state.calendar/datetime; here are the derived snapshots and locale. */
typedef struct tkui_sdl_app_picker
{
    tkui_sdl_picker_view *view, *pending;
    tkui_calendar_locale *locale;
    char *locale_name; /**< The proper explicit UTF-8 name or NULL for the system name. */
    char *placeholder; /**< Custom tooltip; NULL selects the built-in one. */
    tkui_theme theme;
    tkui_style style;
    float scale;
    int high_contrast, staged;
    uint64_t
        input_serial;  /**< Changing the model cancels the continuation of the previous event. */
    int motion_active; /**< Completing the transition also requires the last frame. */
} tkui_sdl_app_picker;

/**
 * @brief Releases the current/prepared frames and your own snapshot locale.
 * @param resource The transferred ownership is either NULL; invalid after call.
 * @return Returns nothing; the overall state of the widget is not released.
 */
void tkui_sdl_app_picker_destroy(tkui_sdl_app_picker *resource);

/**
 * @brief Prepares an independent frame for the window's general transaction; adds a local date when created.
 * @param node A live date/time field, not NULL; no resources allowed only at creation.
 * @param theme Borrowed effective theme, not NULL.
 * @param scale The window scale is checked (0.512)].
 * @param high_contrast A non-zero value uses system colors.
 * @return OK or memory/locale/time/text error; committed frame saved.
 */
tkui_status tkui_sdl_app_picker_stage(tkui_widget *node,
                                      const tkui_theme *theme,
                                      float scale,
                                      int high_contrast);

/**
 * @brief Reuses the current frame or prepares it in the final layout geometry.
 * @param window Live UI thread window, not NULL.
 * @param node Hosted date/time field with resources, not NULL.
 * @return OK or error; the committed frame is replaced only after success. The matched area
 *     saves the image without allocations; model/design changes are pre-prepared via stage.
 */
tkui_status tkui_sdl_app_picker_prepare(tkui_window *window, tkui_widget *node);

/**
 * @brief Publish or discard a prepared frame without events.
 * @param node A held host, not NULL; no resources allowed.
 * @param commit A non-zero value publishes pending.
 * @return Returns nothing; no memory is allocated.
 */
void tkui_sdl_app_picker_finish(tkui_widget *node, int commit);

/**
 * @brief Reads the natural size of the current frame for the overall layout.
 * @param node A live date/time field with resources, not NULL.
 * @param width Available width or -1; not used.
 * @param vertical A non-zero value selects the height.
 * @param extent Required output physical size with limitation of overall layout.
 * @param context Not used, NULL is allowed.
 * @return OK or metric error; no state changes.
 */
tkui_status tkui_sdl_app_picker_measure(
    const tkui_widget *node, int width, int vertical, int *extent, void *context);

/**
 * @brief Atomically changes the style or alignment of date/time fields and neighboring frames.
 * @param node The validated live date/time field of the UI thread with resources is not NULL.
 * @param style Borrowed valid style or NULL to change alignment.
 * @param alignment Checked LEFT/CENTER/RIGHT; used with NULL style.
 * @return OK or error with restoring properties/frame/geometry; no CHANGE. Successful layout
 *     change cancels the open work panel of this field.
 */
tkui_status tkui_sdl_app_picker_set_appearance(tkui_widget *node,
                                               const tkui_style *style,
                                               tkui_text_align alignment);

/**
 * @brief Publishes the modified model/layout in the general layout or active update package.
 * @param node The held date/time field under the SDK guard, not NULL; the caller rolls back the properties on failure.
 * @return OK or error with commit frame/geometry save; no invalidation and events.
 */
tkui_status tkui_sdl_app_picker_publish(tkui_widget *node);

/**
 * @brief Coordinates the field detection and channels with the input and the common runner of single wakes.
 * @param node A held field of the UI thread with resources, not NULL; dead allowed before collector.
 * @param now Monotone milliseconds; channels use the lower 32 bits.
 * @param deadline Minimum absolute duration or NULL; rest preserves output.
 * @param reset A non-zero value immediately removes visual targets and transitions.
 * @return One if switching is active, otherwise zero; no memory and system timers are created.
 */
int tkui_sdl_app_picker_motion(tkui_widget *node, uint64_t now, uint64_t *deadline, int reset);

/**
 * @brief Atomically confirms user choices and delivers independent events.
 * @param node A live available field of the UI thread outside the SDK guard, not NULL; held until returned.
 * @param date Borrowing date for date field if has_value; otherwise NULL is allowed. Saved date
 *     alias allowed, value is limited to range.
 * @param time Borrowing time for TimePicker if has_value; otherwise NULL is allowed. Alias of
 *     saved time allowed, minutes rounded down by step.
 * @param has_value A non-zero value accepts the choice, zero clears the field.
 * @return OK or error with saving model/frame when preparing fails; CHANGE occurs only when
 *     changing, ACTIVATE also when re-selecting. Reentry from CHANGE cancels an obsolete
 *     ACTIVATE; callbacks can remove a field or window.
 */
tkui_status tkui_sdl_app_picker_accept(tkui_widget *node,
                                       const tkui_date *date,
                                       const tkui_time *time,
                                       int has_value);

/**
 * @brief Handles the clearing and opening of three types of picker popup via a shared router.
 * @param node A held field of the UI thread with resources, not NULL.
 * @param notice Notification of the common router.
 * @param event Borrowed snapshot or NULL for status notification.
 * @param window The live owner of input_status under the external lifetime guard, not NULL.
 * @return 1 if key is absorbed, otherwise zero; callback can delete field/window.
 */
int tkui_sdl_app_picker_notify(tkui_widget *node,
                               tkui_sdl_input_notice notice,
                               const tkui_sdl_event *event,
                               tkui_window *window);

#endif
#endif
