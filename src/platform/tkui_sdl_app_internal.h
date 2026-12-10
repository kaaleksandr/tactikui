/** @file tkui_sdl_app_internal.h @brief Public SDL backend resources without Windows types. */
#ifndef TACTIK_PLATFORM_TKUI_SDL_APP_INTERNAL_H
#define TACTIK_PLATFORM_TKUI_SDL_APP_INTERNAL_H
#include "tkui_sdl.h"
#include "tkui_sdl_canvas.h"
#include "tkui_sdl_input.h"
#include "tkui_sdl_preferences.h"
#include "tkui_sdl_app_grid_internal.h"
#include <tactik/core/tkui_app_state.h>
#include <tactik/core/tkui_widget_state.h>
#include <tactik/core/tkui_choice.h>
#include <tactik/core/tkui_combo_model.h>
#include <tactik/core/tkui_splitter_layout.h>
#include <tactik/core/tkui_rating_visual.h>
#include <tactik/core/tkui_scroll_motion.h>
#include <tactik/core/tkui_data_drag.h>

/** @brief Unchangeable font snapshots belong to the app only with a full text backend. */
struct tkui_text_font_cache;

/** @brief ScrollView own geometry; coordinates are physical, wheel stores fractional steps. */
typedef struct tkui_sdl_app_scroll
{
    tkui_core_rect page;
    int axes, bars, width, height;
    int x, y, visual_x, visual_y;
    int drag_axis, drag_grip, hover_axis, pressed_axis, dirty;
    double wheel_x, wheel_y;
    tkui_scroll_channel motion_x, motion_y;
} tkui_sdl_app_scroll;

/**
 * @brief Handles input for a modal scene before the common router.
 * @param window Borrowed window under lifetime guard, not NULL; can be closed from callback.
 * @param event Borrowed event snapshot, not NULL, valid until the handler returns.
 * @param context Borrowing context before window removal; NULL allowed to handle.
 * @return A non-zero value absorbs the command; zero continues normal delivery.
 */
typedef int (*tkui_sdl_app_modal_input_fn)(tkui_window *window,
                                           const tkui_sdl_event *event,
                                           void *context);

/**
 * @brief Consent pointer with acceptance of data drag, current hover or resize-capture.
 * @param window Borrowed UI thread window, not NULL; closed allowed.
 * @return OK or SDL error; SDK callbacks are protected from reentry.
 */
tkui_status tkui_sdl_app_refresh_cursor(tkui_window *window);

/**
 * @brief Reconciliates hover/focus/capture, cancels lost drag and refreshes cursor.
 * @param window A held UI thread window, not NULL; input before initialize is allowed to be empty.
 * @return OK or SDK/handler error; hover callback may close the window or change the tree.
 * @note The nested call changes the revision; the normal focus transfer should not call it.
 */
tkui_status tkui_sdl_app_refresh_input(tkui_window *window);

/** @brief The application owns the SDL link and all window records, including closed tombstones. */
struct tkui_app
{
    tkui_app_state state;
    tkui_system_preferences preferences;
    struct tkui_app *next_app;
    uint64_t
        last_semantic_id; /**< The common space of widget numbers and parts of the accessible tree. */
    int busy;
    /* Distinguishes the refusal of the common runner until callbacks from the user exit_code=-1. */
    int run_entered;
    /* Unmounted dead branches wait for the SDK to stop before releasing the owner window. */
    tkui_widget *pending_branches;
    /* A common pending/active port with its own immutable package reference. */
    tkui_data_drag_state data_drag;
    /* The source owns the capture; the receiver uses its own physical coordinates. */
    tkui_widget_id data_drag_window;
    tkui_widget_id data_drag_target_window;
    tkui_data_drag_point data_drag_target_point;
#ifdef TACTIK_SDL_APP_TEXT
    struct tkui_sdl_sprite_atlas *sprite_atlas; /**< Owned decoded atlas and region map, or NULL. */
    tkui_color recent_colors[10];               /**< Confirmed editor colors, most recent first. */
    int recent_color_count;
    /* The common source bytes are limited by cache; each component has its own modifiable FT face. */
    struct tkui_text_font_cache *font_cache;
    /* All picker types use one independent work panel owner until confirmed. */
    tkui_widget *picker_active;
    struct tkui_sdl_calendar_panel *picker_popup;
    struct tkui_sdl_datetime_panel *picker_list_popup; /**< The owner list toolbar. */
    tkui_core_rect picker_anchor;
    uint64_t picker_serial;
    /* Only one numeric popup; owner is held by the tree until cancel_branch/collector. */
    tkui_widget *number_active;
    struct tkui_sdl_number_panel *number_popup;
    tkui_core_rect number_anchor;
    /* Combo popup stores an independent snapshot; revision overrides obsolete commands. */
    tkui_widget *combo_active;
    struct tkui_sdl_combo_panel *combo_popup;
    tkui_core_rect combo_anchor;
    uint64_t combo_revision;
#endif
};

/**
 * @brief Measures the content of the inner leaf component without changing the tree.
 * @param widget Borrowed live sheet of UI thread; not NULL.
 * @param available_width The physical internal width for vertical=1; -1 for natural width.
 * @param vertical Zero requests width, one height after width distribution.
 * @param extent Required output of non-negative pixels up to TKUI_LAYOUT_MAX_EXTENT.
 * @param context Borrowing component context, live before the node is removed; NULL is allowed to the adapter.
 * @return OK or measurement error; callback does not trigger public events/tree changes.
 */
typedef tkui_status (*tkui_sdl_app_measure_fn)(
    const tkui_widget *widget, int available_width, int vertical, int *extent, void *context);

/** @brief Single handle; native/canvas belongs only to the window, root does not create OS windows. */
struct tkui_widget
{
    tkui_widget_state state;
    tkui_sdl_window *native;
    tkui_sdl_canvas *canvas;
    struct tkui_accessibility *accessibility; /**< System adapter only for the top window. */
    uint64_t semantic_id, semantic_part_id;   /**< The host ID and its string or radio group. */
    tkui_widget_id labelled_by;               /**< Weak link to the caption of the same window. */
    char *text;
    char *tooltip; /**< A custom UTF-8 hint; NULL means no. */
    /* A single UTF-8 ComboBox list; user data is borrowed. */
    tkui_combo_model combo_items;
    tkui_sdl_grid *grid;          /**< Custom track buffer and GridLayout/FormLayout map. */
    tkui_sdl_grid_cell grid_cell; /**< Assign the immediate child of the grid. */
    tkui_rating_state rating;     /**< General numerical evaluation settings and preselection. */
    tkui_splitter_state
        splitter; /**< The common model of DIP and gesture generations of two panels. */
    tkui_sdl_app_scroll scroll; /**< Geometry, target and visual position only ScrollView. */
    /* The manual UTF-8 message belongs to the backend; rules and flags are in state.validation. */
    char *validation_error;
    tkui_sdl_size size;
    /* The router belongs only to the window and is disabled until system resources are released. */
    tkui_sdl_input input;
    tkui_status input_status;
    /* The logical tree is already closed; SDK resources are waiting for a return from the router/public callback. */
    int close_pending;
    /* The CLOSE software and SDK use one guard of re-request from the handler. */
    int requesting_close;
    /* Number of modal hold: an inline callback does not unlock another input lock. */
    int dialog_blocked;
    /* Reserved until owner is prepared; hidden does not allow re-entry to the same record. */
    int modal_active;
    int public_modal; /**< The public sync/async display saves the window after CLOSE. */
    /* The designated owner borrows from the tombstone registry of the app until it is destroyed. */
    tkui_window *dialog_owner;
    tkui_dialog_result
        dialog_result; /**< The response of the window or the assigned response of the normal button. */
    int dialog_window; /**< The hidden window is created by the public dialogue factory. */
    /* Persistent IDs do not hold remote buttons and are only resolved in their own tree. */
    tkui_widget_id dialog_accept, dialog_cancel;
    /* Temporary common UI only: context is borrowed until the window is removed by the calling function. */
    tkui_sdl_app_modal_input_fn modal_key;
    tkui_sdl_app_modal_input_fn modal_pointer;
    void *modal_context;
    tkui_sdl_app_measure_fn measure;
    void *measure_context;
#ifdef TACTIK_SDL_APP_TEXT
    /* Only the window owns the popup; the permanent ID does not hold the pointer to the target. */
    struct tkui_sdl_app_tooltip *tooltip_popup;
    tkui_widget_id tooltip_target;
    uint64_t tooltip_since;
    float tooltip_x, tooltip_y;
    int tooltip_ready;
    int text_update_branch; /**< The branch published components with text updates. */
    struct tkui_sdl_app_label *label;
    struct tkui_sdl_app_edit *edit;
    struct tkui_sdl_code_editor *code; /**< Document, Visible Area, and Highlight Session. */
    struct tkui_sdl_app_chart *chart;  /**< Owned data and prepared chart captions. */
    /* The window restores the logical focus after a deferred return from the ComboBox popup. */
    tkui_widget_id combo_restore_focus;
    struct tkui_sdl_app_button *button;
    struct tkui_sdl_app_progress *progress;
    struct tkui_sdl_app_slider *slider;
    struct tkui_sdl_app_list *list; /**< Own model and committed/pending snapshot list. */
    struct tkui_sdl_app_tree *tree; /**< TreeView's own UTF-8 model and snapshots. */
    struct tkui_sdl_app_breadcrumb *breadcrumb; /**< Own way and pictures BreadcrumbBar. */
    struct tkui_sdl_app_picker *picker;         /**< Custom frames of the closed date/time field. */
    struct tkui_sdl_app_calendar *calendar; /**< Derivative frames and locale of common Calendar. */
    struct tkui_sdl_app_tab *tab;           /**< Custom current and test frames of TabView bar. */
    char *tab_icon;      /**< The page's own UTF-8 icon; NULL means an empty icon. */
    int activity_active; /**< Deadline movement ProgressBar/Spinner, without its own SDK timer. */
    /* Only SDK marks GIF; model and logical remainder are in state.gif. */
    uint64_t gif_started_at, gif_deadline;
    int gif_active;
    struct tkui_sdl_menu_bar_view *menu_bar, *pending_menu_bar;
    /* Item numbers are independent of the widget ID and are retained until the Menu model changes. */
    int menu_current, menu_hover, menu_pressed;
    struct tkui_sdl_menu_panel *menu_popup;
    tkui_widget_id menu_anchor;
    /* The focus ID owner is temporarily transferred to the native keyboard focus popup window. */
    tkui_widget_id menu_restore_focus;
    /* The previous logical focus before entering the MenuBar; the handle is not held or reused. */
    tkui_widget_id menu_previous_focus;
#endif
};

/** @brief The previous state of prohibiting public reentry during SDL operations. */
typedef struct tkui_sdl_app_sdk_guard
{
    int transaction, busy;
} tkui_sdl_app_sdk_guard;

#ifdef __cplusplus
extern "C"
{
#endif
/** @brief A common failed adapter of the single SDL UI thread tree. */
extern const tkui_core_tree tkui_sdl_app_tree;
/**
 * @brief Reads the single input snapshot for the router and hit test hints.
 * @param item Borrowed live tree node, not NULL.
 * @param target Required output state and clip.
 * @param context Window router or NULL to search for a window in the tree.
 * @return It returns nothing; it does not call user code or allocate memory.
 */
void tkui_sdl_app_input_read(void *item, tkui_sdl_input_target *target, void *context);
/** @brief The unauthorized adapter of the bookmarks and radio groups of the single SDL tree of the UI thread. */
extern const tkui_core_choice tkui_sdl_app_choice;

/**
 * @brief Deliver a numeric event through the common callback guard backend.
 * @param widget Live UI thread source under dispatch_depth; not NULL.
 * @param type The event type without a string payload.
 * @param value The numeric value of the int event.
 * @return The cancel flag of the handler; the source can be tombstone before returning.
 */
int tkui_sdl_app_value_event(tkui_widget *widget, tkui_event_type type, int value);

#ifdef TACTIK_SDL_APP_TEXT
/**
 * @brief Transactionally replaces the common caption entry of the header or Off/On caption.
 * @param widget A live verified UI owner; not NULL, owns a caption record.
 * @param button The custom caption entry of the widget; not NULL, ownership is retained.
 * @param text Verified strict UTF-8 up to 65536 bytes with zero; not NULL, copied.
 * @return OK or error without model and geometry change on failure; CHANGE is not created.
 */
tkui_status tkui_sdl_app_caption_set_text(tkui_widget *widget,
                                          struct tkui_sdl_app_button *button,
                                          const char *text);
#endif

/**
 * @brief Define the components of the selection with the indicator and the common single-line caption.
 * @param kind Any type of component; unknown values are allowed.
 * @return 1 for Checkbox/Radio, otherwise 0; does not read resources.
 */
static inline int tkui_sdl_app_choice_kind(tkui_widget_kind kind)
{
    return kind == TKUI_CHECKBOX || kind == TKUI_RADIO_BUTTON;
}

/**
 * @brief Define the types of buttons with their own command area/list.
 * @param kind Any type of component; unknown values are allowed.
 * @return 1 for DropDown/Split/ToggleSplit, otherwise 0; does not read states and resources.
 */
static inline int tkui_sdl_app_button_menu_kind(tkui_widget_kind kind)
{
    return kind == TKUI_DROP_DOWN_BUTTON || kind == TKUI_SPLIT_BUTTON ||
           kind == TKUI_TOGGLE_SPLIT_BUTTON;
}

/**
 * @brief Forbids public changes from synchronous SDL callbacks, while retaining the nested guard.
 * @param app Borrowing UI thread application retained by the calling code; not NULL.
 * @return A snapshot of the previous guard for the required sdk_leave pair; no memory is allocated.
 */
tkui_sdl_app_sdk_guard tkui_sdl_app_sdk_enter(tkui_app *app);
/**
 * @brief Restores the SDK reentry prohibition after the internal operation is completed.
 * @param app Borrowing application after sdk_enter; not NULL.
 * @param previous The corresponding sdk_enter snapshot is used exactly once.
 * @return It returns nothing; collector and user callbacks are not called.
 */
void tkui_sdl_app_sdk_leave(tkui_app *app, tkui_sdl_app_sdk_guard previous);
/**
 * @brief Discards owner input accumulated during the synchronous system dialog.
 * @param native Borrowed SDL_Window or NULL; called in the UI thread under SDK guard.
 * @param started Start time of SDL_GetTicksNS, in nanoseconds.
 * @return Returns nothing; the previous input, other windows, and lifecycle events are preserved.
 */
void tkui_sdl_app_dialog_discard_input(void *native, uint64_t started);
/**
 * @brief Cancels the owner input and popup before the system dialog under lifetime guard.
 * @param owner A checked live UI thread window or NULL for display without owner.
 * @return OK or error; closing/disconnecting the owner from the callback prevents the SDK from being displayed.
 */
tkui_status tkui_sdl_app_dialog_prepare(tkui_window *owner);
/**
 * @brief Retains application resources during an asynchronous system dialog.
 * @param app Verified live application UI thread outside SDK guard; not NULL.
 * @return OK or ARGUMENT when the system SDK/cleanup/overflow is active; OK requires a pair of
 *     dialog_end. A shared host can contain one such session.
 */
tkui_status tkui_sdl_app_dialog_begin(tkui_app *app);
/**
 * @brief It handles frames and new events of other windows under external lifetime/SDK guard.
 * @param app The UI thread application held by the dialog_begin application; not NULL.
 * @param owner The window is either NULL or dead until dialog_end.
 * @param started Start showed SDK in nanoseconds SDL.
 * @param delay Mandatory output delay until next SDK response check, 0..16ms.
 * @return OK or runner error; SDK guard restores even after user events.
 */
tkui_status tkui_sdl_app_dialog_step(tkui_app *app,
                                     tkui_window *owner,
                                     uint64_t started,
                                     unsigned *delay);
/**
 * @brief Ends waiting after releasing the temporary results of the system dialog.
 * @param app App held after dialog_begin; not NULL, SDK guard has already been removed.
 * @param status The primary result that takes precedence over the deferred deletion error.
 * @return Output status; calls deferred collector, unbans nested dialog.
 */
tkui_status tkui_sdl_app_dialog_end(tkui_app *app, tkui_status status);
/**
 * @brief Displays the internal general dialog with modality only relative to owner.
 * @param window The own hidden available window of the UI thread outside update; not NULL. The
 *     host hides it after waiting; the calling code releases the window and binding context.
 * @param owner Available window of the same application or NULL; closing cancels the dialog.
 * @param result A mandatory entry with the value NONE, living until returned; window handlers
 *     assign OK/CANCEL to exit. When quitting the result is CANCEL.
 * @return OK or error in preparation/runner/SDL; if error result=NONE. Processes events and
 *     frames of other windows, waits for the general deadline without constant query. Shared
 *     hosts allow nesting; reuse of active record, active SDK and cleanup are rejected.
 */
tkui_status tkui_sdl_app_modal_run(tkui_window *window,
                                   tkui_window *owner,
                                   tkui_dialog_result *result);
/**
 * @brief Closes the active menu chain without public verification, including when closing the tree.
 * @param menu Borrowed Menu node of UI thread until collector or NULL; dead is allowed.
 * @return OK or SDK error; on failure, retains unreleased ownership for retry.
 */
tkui_status tkui_sdl_app_menu_cancel(tkui_widget *menu);
/**
 * @brief Closes the active menu when the model or anchor is inside the branch being modified.
 * @param root Borrowing live or closing node of UI thread; not NULL.
 * @return OK or SDK error; branch is not released and user events are not generated.
 */
tkui_status tkui_sdl_app_menu_cancel_branch(tkui_widget *root);
/**
 * @brief Prepares the geometry and the first owner frame before creating the child popup.
 * @param window Borrowed live window of UI thread under SDK/lifetime guard; not NULL.
 * @return OK or layout/font/canvas error; update packages are not allowed.
 */
tkui_status tkui_sdl_app_menu_prepare_owner(tkui_window *window);
/**
 * @brief Draws active popup applications before waiting for the general queue.
 * @param app Borrowed UI thread application under SDK guard; not NULL.
 * @param now Absolute monotonous milliseconds SDL.
 * @param deadline Minimum absolute duration or NULL; changes only when the transition is active.
 * @return OK or renderer error; loss of current scale closes the menu without a command.
 */
tkui_status tkui_sdl_app_menu_frame(tkui_app *app, uint64_t now, uint64_t *deadline);
/**
 * @brief Handles events of its own popups and closes the chain when cancelled.
 * @param app Borrowed UI thread application; not NULL.
 * @param event Borrowed snapshot of the common queue; not NULL, not retained.
 * @param handled Required output 1 for absorbed event, otherwise 0.
 * @return OK or SDK error; no public commands on this path yet.
 */
tkui_status tkui_sdl_app_menu_event(tkui_app *app, const tkui_sdl_event *event, int *handled);

#ifdef TACTIK_SDL_APP_TEXT
/**
 * @brief Performs no more than one repeat of each RepeatButton held per frame.
 * @param window Borrowed live window of UI thread; not NULL, can close from CLICK.
 * @param now Absolute monotonous SDL milliseconds; controlled test time allowed.
 * @param deadline Mandatory minimum timeout; UINT64_MAX means no timeout.
 * @return OK or canvas/collector error; callback holds the entire tree until bypass is complete.
 */
tkui_status tkui_sdl_app_repeat_frame(tkui_window *window, uint64_t now, uint64_t *deadline);
#endif

/**
 * @brief Conciliates hover/pressed channels with current flags and system policies.
 * @param widget Borrowed UI thread node before collector; not NULL, app is alive.
 * @param now Monotonic milliseconds modulo 2^32.
 * @return 1 for active transition, otherwise 0; does not change input flags, does not create timers.
 */
int tkui_sdl_app_motion_update(tkui_widget *widget, uint32_t now);
/**
 * @brief Immediately ends subtree transitions when policy changes/closes.
 * @param root Borrowed UI thread root to collector; not NULL, app is alive.
 * @return Returns nothing; channels show the current targets without changing the input flags.
 */
void tkui_sdl_app_motion_reset(tkui_widget *root);
/**
 * @brief Schedules frames of active transitions through the SDL general expectation.
 * @param window Borrowed live window from canvas UI thread; not NULL.
 * @param now Absolute monotonous milliseconds SDL.
 * @param deadline Minimum next frame time or NULL without waiting schedule.
 * @return OK or canvas error; completed transition disables the last frame without a new time.
 */
tkui_status tkui_sdl_app_motion_frame(tkui_window *window, uint64_t now, uint64_t *deadline);
/**
 * @brief Checks the UI thread and the absence of an SDK transaction before reading the application state.
 * @param app Borrowed application or NULL.
 * @return OK or ARGUMENT/THREAD/PLATFORM; does not change the state.
 */
tkui_status tkui_sdl_app_check(const tkui_app *app);
/**
 * @brief Borrows the current committed UTF-8 value of the verified host without SDK/allotments.
 * @param widget Borrowed live UI thread node after widget_check; not NULL.
 * @return UTF-8 until value change/destroy; containers return an empty string, NULL is not returned.
 */
const char *tkui_sdl_app_widget_text(const tkui_widget *widget);
/**
 * @brief Reads the text of a manual or built-in validation error.
 * @param widget Borrowed live node of UI thread, not NULL.
 * @return Borrowed UTF-8 until the next change of field, without error blank string.
 */
const char *tkui_sdl_app_validation_message(const tkui_widget *widget);
/**
 * @brief Checks for liveliness, UI threads and absence of prohibited SDK reentry.
 * @param widget Borrowed handle or NULL.
 * @return OK or check error saved in the app with the allowed stream.
 */
tkui_status tkui_sdl_app_widget_check(tkui_widget *widget);

/**
 * @brief Tests the UI thread and the ported button family with the live caption resource.
 * @param widget Borrowed live handle of UI thread or NULL.
 * @return OK or ARGUMENT/THREAD/PLATFORM; the cause is saved in the app.
 */
tkui_status tkui_sdl_app_button_check(const tkui_widget *widget);

/**
 * @brief Places the text and logical tree or puts the layout inside the update package.
 * @param window Borrowed validated live root of UI thread; not NULL.
 * @return OK or layout/view/input error; SDK guard is preserved, callbacks can close the window.
 */
tkui_status tkui_sdl_app_layout_window(tkui_window *window);
/**
 * @brief Saves the result of the operation in the application.
 * @param app Borrowed current owner of the UI thread; not NULL.
 * @param status The result to be saved.
 * @return Status passed.
 */
tkui_status tkui_sdl_app_remember(tkui_app *app, tkui_status status);
/**
 * @brief Retrieves the resources that have been in the backlog since the last widget call.
 * @param app Borrowed UI thread application; not NULL.
 * @param status The main output with priority over the collector error.
 * @return The final result saved in the app.
 */
tkui_status tkui_sdl_app_complete(tkui_app *app, tkui_status status);
/**
 * @brief Passes the disconnected subtree to deferred removal and removes input paths.
 * @param root The live root of the UI thread, not NULL; parent saved via tree_detach(..., 1).
 * @return OK or argument/input error; after accepting root becomes dead even with SDK error.
 * @note The caller holds the dispatch and SDK guard, pre-cancels the popup of the still linked branch.
 * @note The window and its mandatory root are deleted only by closing the window.
 */
tkui_status tkui_sdl_app_retire_subtree(tkui_widget *root);
/**
 * @brief Keeps the application and tree during external callbacks.
 * @param app Borrowed live application UI thread; not NULL.
 * @return Returns nothing; requires a pair of dispatch_end.
 */
void tkui_sdl_app_dispatch_begin(tkui_app *app);
/**
 * @brief Updates the common error sign of the field after checking or changing the mode of the ComboBox.
 * @param widget Borrowed live component of UI thread; not NULL.
 * @return Returns nothing. In the ordinary ComboBox it only clears the default rules.
 */
void tkui_sdl_app_validation_refresh(tkui_widget *widget);
/**
 * @brief Unholds callbacks and collects reserved resources.
 * @param app Borrowing application after dispatch_begin; not NULL.
 * @param status The main result of the operation.
 * @return The end result; widgets that have closed callbacks can now be released.
 */
tkui_status tkui_sdl_app_dispatch_end(tkui_app *app, tkui_status status);
/**
 * @brief Converts the tested UTF-8 range to platform wchar_t without allocations.
 * @param text Borrowed valid UTF-8; not NULL.
 * @param first The initial scalar limit in bytes.
 * @param last The finite scalar limit, not less than first.
 * @param buffer Output of sufficient size or NULL for counting.
 * @return Required wchar_t with zero; UTF-16 on Windows, scalars on Linux.
 */
size_t tkui_sdl_app_wide_range(const char *text, size_t first, size_t last, wchar_t *buffer);
/**
 * @brief Provides an independent text snapshot of the current classic/UTF-8 binding outside the SDK guard.
 * @param widget Borrowing live source under dispatch_begin; not NULL.
 * @param type VALIDATING, EDITING_FINISHED or TEXT_SUBMITTED.
 * @param text Independent UTF-8 snapshot before return; not NULL.
 * @param value The event value, such as the reason for completion.
 * @param cancel Optional output cancel callback; without handler gets zero.
 * @param handled Optional output handled callback; without handle gets zero.
 * @return OK or MEMORY; wchar_t snapshot is released after callback.
 */
tkui_status tkui_sdl_app_text_event(tkui_widget *widget,
                                    tkui_event_type type,
                                    const char *text,
                                    int value,
                                    int *cancel,
                                    int *handled);
/**
 * @brief Converts non-negative DIP to pixels of a single window with saturation.
 * @param window Borrowed window with display_scale confirmed; not NULL.
 * @param value Non-negative DIP size; AUTO/FILL not allowed.
 * @return Pixels 0..MAX_EXTENT; incorrect scale returns 0, half rounded up.
 */
int tkui_sdl_app_px(const tkui_window *window, int value);
/**
 * @brief Calculates the required size of the live node along one axis after measuring the children.
 * @param window Borrowed window with current zoom, not NULL.
 * @param node Borrowed node with current layout properties, not NULL.
 * @param vertical Zero for width, one for height, with the width of the selected area taken into account.
 * @return OK with the size in pixels or error of component measurement.
 */
tkui_status tkui_sdl_app_measure_axis(const tkui_window *window, tkui_widget *node, int vertical);
/**
 * @brief Converts the client area DIP to SDL coordinates by scale and pixel density.
 * @param size Borrowed positive actual window size and content display scale; not NULL.
 * @param width Requested width from 1 to 16000 DIP.
 * @param height Requested height from 1 to 16000 DIP.
 * @param window_width A mandatory width output in SDL coordinates, separate from window_height.
 * @param window_height Required altitude output in SDL coordinates; outputs are saved on error.
 * @return 1 on success, otherwise 0; rounds to the nearest integer without assuming density=scale.
 */
int tkui_sdl_app_window_units(
    const tkui_sdl_size *size, int width, int height, int *window_width, int *window_height);
/**
 * @brief Converts confirmed SDL physical sizes to DIP without changing the window cache.
 * @param size Borrowing image; pixel size is non-negative, scale is positive and finite.
 * @param width Mandatory separate DIP width output, saved in case of error.
 * @param height Mandatory separate DIP height output, saved in case of error.
 * @return 1 if successful with rounding to the nearest DIP, otherwise 0; zero client is allowed.
 */
int tkui_sdl_app_client_dip(const tkui_sdl_size *size, int *width, int *height);

/**
 * @brief Converts client DIP constraints to SDL units while retaining the removed boundaries.
 * @param size Borrowing geometry with positive dimensions and scale; not NULL.
 * @param limits Borrowing limits 0..16000 DIP; not NULL.
 * @param mapped Required output; limits allowed, not changed on error.
 * @return 1 on success, otherwise 0; without limitations, a non-zero pointer size is sufficient.
 */
int tkui_sdl_app_limits_units(const tkui_sdl_size *size,
                              const tkui_window_limits *limits,
                              tkui_window_limits *mapped);
/**
 * @brief Distributes widths, then measures and places heights with internal leaf adapters.
 * @param window Borrowed live UI thread window with size confirmed; not NULL.
 * @return OK or error leaf measurement; no drawing until success, recall refreshes everything.
 * The bypass itself does not allocate memory and does not use recursion; bounds are set in
 * canvas pixels.
 */
tkui_status tkui_sdl_app_layout(tkui_window *window);
/**
 * @brief Recalculates the size and placement of the children within the root boundaries.
 * @param window Borrowed live UI thread window with confirmed scale, not NULL.
 * @param root Borrowing node inside the window, not NULL. Parent location must be current.
 * @return OK or error of measurement or placement. After the error, you need to revert or re-layout.
 */
tkui_status tkui_sdl_app_layout_branch(tkui_window *window, tkui_widget *root);
#ifdef TACTIK_SDL_APP_TEXT
/**
 * @brief Measures the content of Label as an internal leaf-adapter layout.
 * @param widget Borrowed live Label; not NULL.
 * @param width Internal physical width of height-pass, -1 for width.
 * @param vertical Zero for width, one for height.
 * @param extent Required output size without padding; saved on error.
 * @param context Borrowed from tkui_sdl_app_label, owned by widget.
 * @return OK or text/memory preparation error; public events are not called.
 */
tkui_status tkui_sdl_app_text_measure(
    const tkui_widget *widget, int width, int vertical, int *extent, void *context);
/**
 * @brief Measures Badge/Button by current/pending font, keeping minimums only for buttons.
 * @param widget Borrowed live Badge/Button UI thread; not NULL.
 * @param width Internal physical width of the height-pass; does not affect the height of a single row.
 * @param vertical Zero for natural width, one for height.
 * @param extent Required output size without padding; saved on error.
 * @param context Borrowed tkui_sdl_app_button owned by widget; not NULL.
 * @return OK or text preparation error; no events or model changes.
 */
tkui_status tkui_sdl_app_button_measure_leaf(
    const tkui_widget *widget, int width, int vertical, int *extent, void *context);
/**
 * @brief Measures the EditLine single-line value against current/pending font and theme metrics.
 * @param widget Borrowed live EditLine; not NULL.
 * @param width Internal physical width of the height-pass; does not affect the single-line height.
 * @param vertical Zero for natural width, one for height.
 * @param extent Required output size without padding; saved on error.
 * @param context Borrowed tkui_sdl_app_edit owned by widget; not NULL.
 * @return OK or text/memory error; the source model is not changed.
 */
tkui_status tkui_sdl_app_edit_measure_leaf(
    const tkui_widget *widget, int width, int vertical, int *extent, void *context);
/**
 * @brief Places the tree and prepares the final boundaries of the text resources before drawing.
 * @param root Borrowing window or node within already selected borders, not NULL.
 * @return OK or layout/view error; if error, frame cannot be shown.
 */
tkui_status tkui_sdl_app_text_layout(tkui_widget *root);
/**
 * @brief Prepares independent text resources of a window or a separate subtree.
 * @param root The borrowed root of the subtree in the window with the current zoom is not NULL.
 * @param theme Borrowed new valid topic; not NULL.
 * @param high_contrast A non-zero value disables custom glyph colors.
 * @return OK or first failure; the caller must commit/discard all nodes even after failure.
 */
tkui_status tkui_sdl_app_text_stage(tkui_widget *root, const tkui_theme *theme, int high_contrast);
/**
 * @brief Prepares the resources of the new theme, preserving the fonts of the captions when changing the palette.
 * @param root Borrowed live root of the window, not NULL.
 * @param theme Borrowed valid topic, not NULL.
 * @param high_contrast A non-zero value disables colored glyphs.
 * @param stage_labels A non-zero value requires new fonts and label displays.
 * @return OK or the first preparation error requiring a rollback.
 */
tkui_status tkui_sdl_app_text_stage_resources(tkui_widget *root,
                                              const tkui_theme *theme,
                                              int high_contrast,
                                              int stage_labels);
/**
 * @brief Publish or discard prepared subtree resources.
 * @param root The borrowed root of the prepared UI thread subtree, not NULL.
 * @param commit Zero for discard, non-zero for commit; no pending is acceptable.
 * @return Returns nothing; no public events or allocations.
 */
void tkui_sdl_app_text_finish(tkui_widget *root, int commit);
/**
 * @brief Match text input/cart activity and next one-time wake.
 * @param window Borrowed live window of UI thread under SDK guard; not NULL.
 * @param now SDL monotonous milliseconds.
 * @param deadline Required minimum time entry/exit; UINT64_MAX means no.
 * @return OK or focus/prepare error; does not call public callbacks or create timers.
 */
tkui_status tkui_sdl_app_text_update(tkui_window *window, uint64_t now, uint64_t *deadline);
/**
 * @brief Draws a tree through a common raster/view with ancestor clip and semantic colors.
 * @param surface Borrowed canvas framebuffer; not NULL, clip already restricted dirty.
 * @param context Borrowed live tkui_window before return; not NULL, app holds SDK guard.
 * @return SDL_OK or drawing error; no model/geometry changes, no allocations, no events.
 */
tkui_sdl_status tkui_sdl_app_text_draw(tkui_raster_surface *surface, void *context);
/**
 * @brief Measures the source image with the frame without external padding.
 * @param widget Borrowed PictureBox of current thread; not NULL.
 * @param width The available width in pixels or -1; does not affect the result.
 * @param vertical Zero selects width, one selects height.
 * @param extent Required output of physical pixels without external padding.
 * @param context Unused. May be NULL.
 * @return OK; no memory is allocated, no state changes.
 */
tkui_status tkui_sdl_app_picture_measure(
    const tkui_widget *widget, int width, int vertical, int *extent, void *context);
/**
 * @brief Draws PictureBox with common geometry and PBGRA renderer.
 * @param surface Borrowed framebuffer from ancestor/dirty clip; not NULL.
 * @param window Live frame window under SDK guard; not NULL.
 * @param node Placed PictureBox; not NULL, pixels are borrowed until returned.
 * @return SDL_OK or PLATFORM; no memory is allocated and no callbacks are called.
 */
tkui_sdl_status tkui_sdl_app_picture_draw(tkui_raster_surface *surface,
                                          tkui_window *window,
                                          tkui_widget *node);
/**
 * @brief Publishes model/image and mixed-tree layout atomically, consuming separate resources.
 * @param widget Verified PictureBox/GIF UI thread; not NULL, borrowed.
 * @param next Picture; a single pixel is passed on any result for PictureBox.
 * @param gif GIF image or NULL for PictureBox; separate data is passed on any result.
 * @return OK or error with previous model/layout/deadline; GIF pixels borrowing frame data.
 */
tkui_status tkui_sdl_app_image_publish(tkui_widget *widget,
                                       tkui_picture_state next,
                                       const tkui_gif_state *gif);
/**
 * @brief Saves the logical remainder of the GIF and removes the backend deadline.
 * @param node Borrowed GIF of UI thread; not NULL, model lives until returned.
 * @param now SDL monotonous milliseconds; time decrease does not deduct the remainder.
 * @return Returns nothing; the play request and the current frame are saved.
 */
void tkui_sdl_app_gif_suspend(tkui_widget *node, uint64_t now);
/**
 * @brief Supports one GIF frame and minimum timeout without SDK timer/thread.
 * @param node Borrowed GIF UI thread; not NULL, dead allowed before collector.
 * @param now SDL monotonous milliseconds without absolute time cutoff.
 * @param deadline Minimum absolute time or NULL; idle does not change output.
 * @param pause A non-zero value preserves the balance and deactivates the activity.
 * @return Returns nothing; hidden/disabled/minimized/HC/reduced motion removes deadline.
 */
void tkui_sdl_app_gif_frame(tkui_widget *node, uint64_t now, uint64_t *deadline, int pause);
/**
 * @brief Checks the active deadline and actual availability of the GIF without changing the frame.
 * @param node Borrowed live GIF of the UI thread; not NULL.
 * @return 1 for actual reproduction, otherwise 0; model and balance remain unchanged.
 */
int tkui_sdl_app_gif_running(const tkui_widget *node);
/**
 * @brief Reconciliates GIF timelines of branches immediately after visibility/availability changes.
 * @param root Borrowed live root of UI thread; not NULL.
 * @return Returns nothing; the already active frame is not switched from the setter, no allocations.
 */
void tkui_sdl_app_gif_refresh(tkui_widget *root);

#endif
#ifdef __cplusplus
}
#endif
#endif
