/** @file tkui_app_state.h @brief The overall state of the application without window system resources. */
#ifndef TACTIK_CORE_TKUI_APP_STATE_H
#define TACTIK_CORE_TKUI_APP_STATE_H
#include <tactik/tui.h>

struct tkui_binding;

/**
 * @brief The only state of the UI thread; the backend owns the clock, stream, and OS resources.
 * @note The entry is first reset; the backend then resolves the theme, DPI, and system policy.
 * Write-invalid pointers: release is performed by the common collector via the backend
 * operations. Removed widgets remain alive until dispatch_depth exits. Fields do not form a new
 * public ABI tkui_app and do not give access to the system window.
 */
typedef struct tkui_app_state
{
    tkui_status last_status;       /**< The last result of the operation; a zero state means OK. */
    tkui_widget_id last_widget_id; /**< Issued identifiers are not reused. */
    tkui_theme theme,
        effective_theme; /**< The requested and resolved topic by the system policy. */
    tkui_theme_preset theme_preset;
    tkui_theme_mode theme_mode;
    unsigned theme_revision; /**< Changing the layout disables text dimensions. */
    int theme_uses_preset, notifying_theme, pending_theme_notification;
    int dpi, high_contrast; /**< Allowed backend metrics and system color priority. */
    int dispatch_depth, running, exit_code; /**< Guard lifetime and window cycle status. */
    int animate_controls; /**< System policy of short transitions with high contrast. */
    int collecting, destroying, quit_requested;
    int modal_depth,
        modal_cancel_depth; /**< Nesting of impressions and prohibition of re-entry on cancellation. */
    tkui_widget *windows, *garbage; /**< Live top windows and deferred removal queue. */
    tkui_widget *active_drop_down, *menu_active; /**< Logical owners of the current popup chains. */
    struct tkui_binding *retired;                /**< Replaced callbacks before safe assembly. */
} tkui_app_state;
#endif
