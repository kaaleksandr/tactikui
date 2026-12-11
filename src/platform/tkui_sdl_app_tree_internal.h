/** @file tkui_sdl_app_tree_internal.h @brief Ownership of the model and snapshots of the public SDL TreeView. */
#ifndef TACTIK_SDL_APP_TREE_INTERNAL_H
#define TACTIK_SDL_APP_TREE_INTERNAL_H
#include "tkui_sdl_app_internal.h"
#include "tkui_sdl_tree_view.h"
#include "tkui_sdl_edit_session.h"

/** @brief The node owns the model and two images; the user data remains borrowed. */
typedef struct tkui_sdl_app_tree
{
    tkui_tree_model model;
    tkui_tree_projection projection;
    uint64_t *semantic_items; /**< AccessKit IDs keyed by permanent model ID. */
    int semantic_count;
    tkui_sdl_tree_view *view, *pending;
    tkui_sdl_tree_view *batch_view; /**< Source drawing until external end_update. */
    tkui_tree_check_state *batch_selection;
    int batch_count;
    tkui_theme theme;
    tkui_style style;
    float scale;
    int high_contrast, staged, motion_active;
    uint64_t input_serial; /**< The new pointer event cancels the continuation of the old DOWN. */
    double wheel_x,
        wheel_y; /**< The detailed steps are published only after successful scrolling. */
    tkui_sdl_edit_session *search_session;
    int composing;
    tkui_widget *edit_control; /**< Borrowing the EditLine child, released by the widgets tree. */
    char *edit_original;
    struct tkui_sdl_tree_expansion *expanding; /**< Borrowed chain of active callbacks. */
} tkui_sdl_tree_resources;

/**
 * @brief Releases the model, projection and both images without user events.
 * @param tree The ownership passed on success is either NULL; on failure remains valid.
 * @return OK or session stop error; if the session fails, resources are saved for retry.
 */
tkui_status tkui_sdl_app_tree_destroy(tkui_sdl_tree_resources *tree);

/**
 * @brief Saves the original package drawing and creates an independent working snapshot.
 * @param node Live TreeView UI thread under SDK guard, not NULL; batch_view must be NULL.
 * @return OK or error; failure saves the original view, model, and resources.
 */
tkui_status tkui_sdl_app_tree_freeze(tkui_widget *node);

/**
 * @brief Prepares independent theme/style resources, keeping committed on error.
 * @param node Live TreeView UI thread, not NULL; tree can be NULL when created.
 * @param theme A resolved topic, not NULL; copying.
 * @param scale The window scale in the range (0.512].
 * @param high_contrast A non-zero value selects the system palette.
 * @return OK or memory/text error; partial resources are released by destroy.
 */
tkui_status tkui_sdl_app_tree_stage(tkui_widget *node,
                                    const tkui_theme *theme,
                                    float scale,
                                    int high_contrast);

/**
 * @brief Prepares the snapshot after positioning in the window coordinates.
 * @param window A live scale owner, not NULL.
 * @param node A TreeView hosted with resources, not NULL.
 * @return OK or error; within the transaction only changes pending.
 */
tkui_status tkui_sdl_app_tree_prepare(tkui_window *window, tkui_widget *node);

/**
 * @brief Publishes pending and limited scroll or cancels preparation.
 * @param node A live node, not NULL; no tree is allowed.
 * @param commit A non-zero value publishes the snapshot.
 * @return Returns nothing; no events or memory allocations.
 */
void tkui_sdl_app_tree_finish(tkui_widget *node, int commit);

/**
 * @brief Returns the natural size of the tree by window scale.
 * @param node Live TreeView, not NULL.
 * @param width Available width or -1; not used.
 * @param vertical A non-zero value requests height.
 * @param extent Required output size in px.
 * @param context Unused. May be NULL.
 * @return OK; the tree and resources remain unchanged.
 */
tkui_status tkui_sdl_app_tree_measure(
    const tkui_widget *node, int width, int vertical, int *extent, void *context);

/**
 * @brief Publishes the controller scroll without changing the selection.
 * @param node Live TreeView UI thread outside SDK guard, not NULL.
 * @param top Non-negative top row index; is limited by renderer.
 * @param left Non-negative horizontal position in physical px.
 * @return OK or error; OOM saves the snapshot and state.
 */
tkui_status tkui_sdl_app_tree_position(tkui_widget *node, int top, int left);

/**
 * @brief Changes current under the pointer without moving the target by scrolling until released.
 * @param node Live TreeView UI thread outside SDK guard, not NULL.
 * @param item Live visible ID or -1 when pressing the blank space.
 * @return OK or error; OOM saves the model, current and drawing.
 */
tkui_status tkui_sdl_app_tree_pointer_current(tkui_widget *node, int item);

/**
 * @brief Displays the found visible node, keeping the already prepared Unicode prefix.
 * @param node Live TreeView UI thread outside SDK guard, not NULL.
 * @param item The live visible ID of the found host.
 * @return OK or error; fail saves current and snapshot, callbacks can delete the tree.
 */
tkui_status tkui_sdl_app_tree_search_current(tkui_widget *node, int item);

/**
 * @brief Match ownership of the SDL search session with the available focus of the active window.
 * @param node Live TreeView UI thread under SDK guard, not NULL.
 * @param window Its live window is not NULL; the geometry is already prepared.
 * @return OK or session/area error; loss of focus drops the prefix and composition.
 */
tkui_status tkui_sdl_app_tree_text_update(tkui_widget *node, tkui_window *window);

/**
 * @brief Separates confirmed text and IME composition, supports Escape and focus change.
 * @param node Live TreeView under router lifetime/SDK guard, not NULL.
 * @param notice Notification to the router.
 * @param event Borrowed snapshot or NULL outside EVENT.
 * @param window Live window router, not NULL; gets input_status.
 * @return 1 for input consumed, otherwise 0; CHANGE can delete the tree.
 */
int tkui_sdl_app_tree_text_notify(tkui_widget *node,
                                  tkui_sdl_input_notice notice,
                                  const tkui_sdl_event *event,
                                  tkui_window *window);

/**
 * @brief Cancels the caption preparation/session before mutation, saving the model.
 * @param node Live TreeView under lifetime guard, not NULL; SDK guard is preserved.
 * @param notify A non-zero value returns FINISHED.cancel=1; zero cancels silently.
 * @return OK or editor stop error; callback can close the window only when notify.
 */
tkui_status tkui_sdl_app_tree_edit_cancel(tkui_widget *node, int notify);

/**
 * @brief Places the EditLine child on the prepared caption from the tree clip.
 * @param node Live TreeView under SDK/lifetime guard, not NULL.
 * @return OK; no visible caption removes layout_placed editor from sync.
 */
tkui_status tkui_sdl_app_tree_edit_place(tkui_widget *node);

/**
 * @brief Confirms or revokes the caption from the router, temporarily removing the SDK guard.
 * @param editor Borrowed EditLine child tree under lifetime guard, not NULL.
 * @param cancel 0 confirms; 1 explicitly cancels; 2 cancels tacitly if access is lost.
 * @return The result is commit/cancel; the external SDK guard is restored.
 */
tkui_status tkui_sdl_app_tree_edit_finish(tkui_widget *editor, int cancel);

/**
 * @brief Publish the checked text without automatically canceling the active editor.
 * @param node Live TreeView under lifetime guard outside SDK guard, not NULL.
 * @param text Independent strict UTF-8 before return, not NULL; copied by model.
 * @return OK or error preparation; OOM saves the model and editor.
 */
tkui_status tkui_sdl_app_tree_edit_write(tkui_widget *node, const char *text);

/**
 * @brief Conciliates hover/press permanent IDs and short string transitions.
 * @param node The live or deferred TreeView UI thread, not NULL.
 * @param now SDL monotonous milliseconds; the younger word is used.
 * @param deadline Optional entry/exit of the nearest term; UINT64_MAX means no.
 * @param reset A non-zero value immediately ends visual transitions.
 * @return 1 when transitions are active, otherwise 0; no events and memory allocations.
 */
int tkui_sdl_app_tree_motion(tkui_widget *node, uint64_t now, uint64_t *deadline, int reset);

/**
 * @brief Passes the keyboard and pointer to the general tree action scheduler.
 * @param node Live TreeView under router lifetime guard, not NULL.
 * @param notice Notification to the router; changes in availability cancel clicks and jumps.
 * @param event The borrowed image is either NULL outside EVENT.
 * @param window Live window router, not NULL; gets input_status.
 * @return 1 for processed command, otherwise 0; callbacks may remove the tree.
 */
int tkui_sdl_app_tree_notify(tkui_widget *node,
                             tkui_sdl_input_notice notice,
                             const tkui_sdl_event *event,
                             tkui_window *window);
#endif
