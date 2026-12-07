/** @file tkui_sdl_app_tab_internal.h @brief Strip snapshots and layout of public SDL pages. */
#ifndef TACTIK_PLATFORM_SDL_APP_TAB_INTERNAL_H
#define TACTIK_PLATFORM_SDL_APP_TAB_INTERNAL_H
#include "tkui_sdl_app_internal.h"
#ifdef TACTIK_SDL_APP_TEXT
#include "tkui_sdl_tab_view.h"

/** @brief Current and test frames bars; pages belong to the single widgets tree. */
typedef struct tkui_sdl_app_tab
{
    tkui_sdl_tab_view *view, *pending;
    tkui_theme theme;
    tkui_style style;
    float scale;
    int high_contrast, staged, reveal, layout_staged;
    /* ID and revision prevent another document from being activated after a callback or reset. */
    tkui_widget_id pressed_id;
    uint64_t input_serial;
    int motion_active;
    /* The repeat lives only while the hand is held; the wheel remains are counted by axes. */
    uint64_t repeat_at;
    int repeat_inside;
    double wheel_x, wheel_y;
} tkui_sdl_app_tab;

/**
 * @brief Releases the current and unfinished snapshot tape.
 * @param resource Ownership to be transferred is either NULL; child pages are not affected.
 * @return Returns nothing; custom fonts and captions are deleted.
 */
void tkui_sdl_app_tab_destroy(tkui_sdl_app_tab *resource);
/**
 * @brief Prepares an independent snapshot of all headings for the new layout.
 * @param node A live TabView under SDK guard, not NULL; its count corresponds to children.
 * @param theme Borrowed verified theme, not NULL.
 * @param scale Positive verified DPI scale.
 * @param high_contrast A non-zero value includes system layout.
 * @return OK or error without replacing current frame; partial pending requires finish.
 */
tkui_status tkui_sdl_app_tab_stage(tkui_widget *node,
                                   const tkui_theme *theme,
                                   float scale,
                                   int high_contrast);
/**
 * @brief Prepares headers after the container is finally placed.
 * @param window Live UI thread window under SDK guard, not NULL.
 * @param node A live hosted TabView with resources, not NULL.
 * @return OK or error; only pending changes during the transaction.
 */
tkui_status tkui_sdl_app_tab_prepare(tkui_window *window, tkui_widget *node);
/**
 * @brief Publishes or discards a test frame without callbacks.
 * @param node A live UI thread node, not NULL; no tab is allowed.
 * @param commit A non-zero value publishes a snapshot and limited scroll.
 * @return Returns nothing; the test resource is cleared, reveal is removed.
 */
void tkui_sdl_app_tab_finish(tkui_widget *node, int commit);
/**
 * @brief Calculates the area of the selected page without changing the finished frame.
 * @param node A live TabView with a current or test snapshot, not NULL.
 * @param bounds Verified physical container boundaries, not NULL.
 * @param result Mandatory output of the content area, saved in case of error.
 * @return OK or argument/geometry error; no allocations.
 */
tkui_status tkui_sdl_app_tab_content(const tkui_widget *node,
                                     const tkui_core_rect *bounds,
                                     tkui_core_rect *result);
/**
 * @brief Adds a strip and safe indentation to the natural size of the contents.
 * @param node Live TabView with scaled fonts, not NULL.
 * @param vertical Zero measures width, one measures height.
 * @param natural The non-negative size of the selected page in pixels.
 * @param result Required output size up to TKUI_LAYOUT_MAX_EXTENT.
 * @return OK or geometry error; no allocations and no image modification.
 */
tkui_status tkui_sdl_app_tab_extent(const tkui_widget *node,
                                    int vertical,
                                    int natural,
                                    int *result);
/**
 * @brief Atomically changes the page title without a selection event.
 * @param page Verified live TabViewItem UI thread, not NULL.
 * @param text Verified strict UTF-8 to 65536 bytes with zero, not NULL; is being copied.
 * @return OK or error of preparation without text/frame change when memory fails.
 */
tkui_status tkui_sdl_app_tab_set_header(tkui_widget *page, const char *text);
/**
 * @brief Atomically changes the style or alignment of TabView/page with all fonts being scaled.
 * @param node The validated live TabView or TabViewItem of the UI thread is not NULL.
 * @param style Checked style or NULL to change only alignment.
 * @param alignment LEFT/CENTER/RIGHT; only applicable when style == NULL.
 * @return OK or preparation error with properties/frame saved on memory failure.
 */
tkui_status tkui_sdl_app_tab_set_appearance(tkui_widget *node,
                                            const tkui_style *style,
                                            tkui_text_align alignment);
/**
 * @brief Supports mouse/keyboard bars and Ctrl-commands of descendants under router hold.
 * @param node The retained live TabView UI thread is not NULL.
 * @param notice Notification to the router; loss of focus cancels all bar gestures.
 * @param event A borrowed pointer/key snapshot or NULL outside EVENT.
 * @param window Owner window held, not NULL; gets errors in input_status.
 * @return 1 for the absorbed command, otherwise 0; callbacks may change the tree/close the window.
 */
int tkui_sdl_app_tab_notify(tkui_widget *node,
                            tkui_sdl_input_notice notice,
                            const tkui_sdl_event *event,
                            tkui_window *window);
/**
 * @brief Removes the gesture of the strip and its own grab without user events.
 * @param node A retained TabView UI thread with a tab resource, not NULL.
 * @return Returns nothing; keyboard and mouse clicks are cancelled.
 */
void tkui_sdl_app_tab_cancel(tkui_widget *node);
/**
 * @brief Supports header/button transitions and arrow repeats without system timers.
 * @param node A retained TabView UI thread with a tab resource, not NULL.
 * @param now SDL monotonous milliseconds.
 * @param deadline Optional closest absolute expiration; NULL skips the record.
 * @param reset A non-zero value cancels the gesture/repeat and immediately ends the transitions.
 * @return 1 during transition, otherwise 0; inaccessible nodes release the capture.
 */
int tkui_sdl_app_tab_motion(tkui_widget *node, uint64_t now, uint64_t *deadline, int reset);
#endif
/**
 * @brief Checks the additional visibility of a page without changing its own visible.
 * @param node A live node of the UI thread tree, not NULL; any type is allowed.
 * @return 1 for normal node or selected page, otherwise 0; window is ignored.
 */
int tkui_sdl_app_tab_page_active(const tkui_widget *node);
#endif
