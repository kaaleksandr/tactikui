/** @file tkui_sdl_tab_view.h @brief Independent CPU snapshot of the TabView page bar and frame. */
#ifndef TACTIK_PLATFORM_SDL_TAB_VIEW_H
#define TACTIK_PLATFORM_SDL_TAB_VIEW_H
#include "tkui_caption_view.h"
#include <tactik/core/tkui_tab_layout.h>
#ifdef __cplusplus
extern "C"
{
#endif

/** @brief Semantic purposes of the strip; header indices are non-negative. */
enum
{
    TKUI_SDL_TAB_NONE = TKUI_CORE_TAB_NONE,
    TKUI_SDL_TAB_ADD = TKUI_CORE_TAB_ADD,
    TKUI_SDL_TAB_PREVIOUS = TKUI_CORE_TAB_PREVIOUS,
    TKUI_SDL_TAB_NEXT = TKUI_CORE_TAB_NEXT
};

/** @brief The borrowed page data is valid until create returns; the ID is unique and non-zero. */
typedef struct tkui_sdl_tab_entry
{
    tkui_widget_id id;
    const char *text, *icon;
    const tkui_style *style;
    tkui_text_alignment alignment;
    int visible, enabled, closable;
} tkui_sdl_tab_entry;

/** @brief A snapshot of the configuration; theme/style/state and path are borrowed only until create returns. */
typedef struct tkui_sdl_tab_options
{
    const tkui_theme *theme;
    const tkui_style *style;
    const tkui_tab_view_state *state;
    const char *path;
    tkui_core_rect bounds;
    float scale;
    int face, high_contrast, enabled, padding;
    /* Preparation reveals either current or focus; ordinary resize preserves manual scrolling. */
    int reveal_current, reveal_focus;
} tkui_sdl_tab_options;

/** @brief The opaque image holds captions, fonts and geometry without holding pages. */
typedef struct tkui_sdl_tab_view tkui_sdl_tab_view;

/**
 * @brief Copy the headers and prepare an independent strip with common geometry and real fonts.
 * @param entries An array of state.count items; NULL is allowed if zero. text is not NULL,
 *     icon/style is allowed NULL for empty icon/style; strings are strict UTF-8, alignment
 *     LEFT/CENTER/RIGHT. Each id is non-zero and unique; the input page order is preserved.
 * @param options Not NULL; theme/style/state is allowed, scale (0.512), sides bounds 0..32767
 *     px, padding is non-negative in DIP, state.scroll >= 0. path/face corresponds to
 *     font_open.
 * @param result Required possessive output; NULL on failure, destroy required.
 * @return OK or ARGUMENT/MEMORY/text error; source and its data are not retained after return.
 */
tkui_status tkui_sdl_tab_view_create(const tkui_sdl_tab_entry *entries,
                                     const tkui_sdl_tab_options *options,
                                     tkui_sdl_tab_view **result);

/**
 * @brief Releases a complete or partial snapshot in the order of ownership.
 * @param view The transferred ownership is either NULL; invalid after call.
 * @return Returns nothing; the source pages are not affected.
 */
void tkui_sdl_tab_view_destroy(tkui_sdl_tab_view *view);

/**
 * @brief Draws the page frame, headers and service buttons with common shapes and caption renderer.
 * @param view A non-null, initialized snapshot.
 * @param surface Borrowed framebuffer from ancestor/dirty clip, not NULL; fields are preserved.
 * @param now Monotonic milliseconds modulo 2^32 for transitions.
 * @param focused A non-zero value indicates the keyboard focus state.focus.
 * @return OK or renderer/caption error; no memory, events, or source page reading.
 */
tkui_status tkui_sdl_tab_view_draw(const tkui_sdl_tab_view *view,
                                   tkui_raster_surface *surface,
                                   uint32_t now,
                                   int focused);

/**
 * @brief Reads calculated strip/page geometry and limited scroll.
 * @param view A non-null, initialized snapshot.
 * @param result Required output of physical metrics, saved on error.
 * @param scroll Mandatory output of actual offset in pixels, saved on error.
 * @return OK or ARGUMENT; no memory and no events.
 */
tkui_status tkui_sdl_tab_view_metrics(const tkui_sdl_tab_view *view,
                                      tkui_tab_layout *result,
                                      int *scroll);

/**
 * @brief Reads the visible part of a tab header for the accessibility tree.
 * @param view Borrowed strip snapshot or NULL.
 * @param index Zero-based logical tab index.
 * @param result Required output in window framebuffer pixels, preserved on failure.
 * @return Nonzero if the header intersects the viewport, zero otherwise.
 */
int tkui_sdl_tab_view_header_bounds(const tkui_sdl_tab_view *view,
                                    int index,
                                    tkui_core_rect *result);

/**
 * @brief Calculates the page area for the already measured fonts for the test layout of the tree.
 * @param view A ready, non-NULL, unchangeable snapshot; no source pages needed.
 * @param bounds Borrowed ordered borders, not NULL; sides 0..32767 pixels.
 * @param result A bound output of the content area, saved on error; alias bounds are allowed.
 * @return OK or ARGUMENT; without memory allocation, image modification, or captioning.
 */
tkui_status tkui_sdl_tab_view_content_bounds(const tkui_sdl_tab_view *view,
                                             const tkui_core_rect *bounds,
                                             tkui_core_rect *result);

/**
 * @brief Immediately moves only the keyboard focus outline without selecting a document.
 * @param view A ready-to-edit snapshot, not NULL.
 * @param target Source index, NONE or visible ADD button; header visible and enabled.
 * @return OK or ARGUMENT with the previous focus; no memory, events, or scroll.
 */
tkui_status tkui_sdl_tab_view_set_focus(tkui_sdl_tab_view *view, int target);

/**
 * @brief Returns the visible accessible part below the dot, excluding the page content.
 * @param view The finished snapshot is either NULL.
 * @param x The horizontal coordinate of the framebuffer in physical pixels.
 * @param y The vertical coordinate of the framebuffer in physical pixels.
 * @param close Mandatory output of the closing sign; on failure is zero.
 * @return Header index, ADD/PREVIOUS/NEXT or NONE; takes into account clipping and disabled.
 */
int tkui_sdl_tab_view_hit(const tkui_sdl_tab_view *view, int x, int y, int *close);

/**
 * @brief Redirects the header/close and three service button channels from their current values.
 * @param view A non-null, initialized snapshot.
 * @param hover Index or service target; NONE removes guidance.
 * @param hover_close A non-zero value highlights the hover close button of the header.
 * @param pressed Index or service target; NONE releases the press.
 * @param pressed_close A non-zero value highlights the pressed close button of the header.
 * @param enabled The total availability of the component and ancestors.
 * @param animate A non-zero value allows 120/85 ms transitions; HC always disables them.
 * @param now Monotonic milliseconds modulo 2^32.
 * @return 1, if the next frame is needed, otherwise 0; no timers are created.
 */
int tkui_sdl_tab_view_motion(tkui_sdl_tab_view *view,
                             int hover,
                             int hover_close,
                             int pressed,
                             int pressed_close,
                             int enabled,
                             int animate,
                             uint32_t now);

/**
 * @brief Saves state channels when atomic replacing a snapshot by stable page IDs.
 * @param view New snapshot, not NULL.
 * @param previous Old snapshot or NULL; ownership and geometry remain unchanged.
 * @return Returns nothing; new pages start without a transition. Index merger is performed in
 *     O(count + previous_count) without memory allocation.
 */
void tkui_sdl_tab_view_copy_motion(tkui_sdl_tab_view *view, const tkui_sdl_tab_view *previous);
#ifdef __cplusplus
}
#endif
#endif
