/** @file sdl_editor_view.h @brief General view of the experimental SDL editor for C99/C++14. */
#ifndef TACTIK_EXAMPLES_SDL_EDITOR_VIEW_H
#define TACTIK_EXAMPLES_SDL_EDITOR_VIEW_H
#include "tkui_sdl_loop.h"
#include "tkui_sdl_input.h"
#include "tkui_sdl_canvas.h"
#include "tkui_sdl_edit_control.h"
#include "tkui_sdl_preferences.h"
#include "tkui_sdl_label.h"
#ifdef TACTIK_SDL_SYSTEM_FONTS
#include "tkui_font_locator.h"
#include "tkui_system_text.h"
#endif
#include <tactik/core/tkui_events.h>
#include <tactik/core/tkui_theme.h>
#include <tactik/core/tkui_raster_marks.h>
#include <SDL3/SDL.h>
#include <stdio.h>
#include <string.h>

/** @brief A logical node of the scene; it is the internal backend of the example, not a public SDL factory. */
struct tkui_widget
{
    tkui_widget_state state;
    tkui_core_rect bounds;
    tkui_edit_model *model;
    tkui_sdl_edit_control *editor;
    tkui_sdl_label *label;
};

/** @brief Owner of all borrowings; released only after window cycle return. */
typedef struct sdl_editor_demo
{
    tkui_app_state app;
    tkui_system_preferences preferences;
    tkui_sdl_window *window;
    tkui_sdl_canvas *canvas;
    tkui_sdl_input input;
    tkui_core_tree tree;
    tkui_text_font *font;
    tkui_label_model *footer_model;
    tkui_sdl_label *footer;
    const char *font_path;
    int font_face, font_color, footer_width;
#ifdef TACTIK_SDL_SYSTEM_FONTS
    tkui_font_locator *locator;
    tkui_font_match *font_match;
#endif
    tkui_widget root, fields[2], caption;
    tkui_binding bindings[2];
    tkui_status error;
    int pixel_size, caret[2], changes, finished, frames, smoke, label_copies, label_word_commands;
    uint64_t smoke_deadline;
} sdl_editor_demo;

/**
 * @brief Saves the first error of the scene until exiting the router and finishing the run.
 * @param demo A changeable scene; not NULL.
 * @param status The result of the operation; OK does not delete the previous failure.
 * @return Nothing is returned; callbacks and memory are not changed.
 */
static void sdl_demo_remember(sdl_editor_demo *demo, tkui_status status)
{
    if (status != TKUI_OK && demo->error == TKUI_OK)
    {
        demo->error = status;
    }
}

/**
 * @brief Provides the shared tree with the only node links.
 * @param node Borrowed tkui_widget; not NULL.
 * @param state Obligatory output of the picture.
 * @param context Unused. May be NULL.
 * @return Returns nothing; the tree is not changed.
 */
static void sdl_demo_read(const void *node, tkui_core_tree_state *state, void *context)
{
    (void)context;
    tkui_widget_state_read_tree(&((const tkui_widget *)node)->state, state);
}

/**
 * @brief Writes the links of the shared tree without a separate copy.
 * @param node Modifiable tkui_widget; not NULL.
 * @param links Borrowing links; not NULL.
 * @param context Unused. May be NULL.
 * @return Returns nothing; host memory is preserved.
 */
static void sdl_demo_write(void *node, const tkui_core_tree_links *links, void *context)
{
    (void)context;
    tkui_widget_state_write_links(&((tkui_widget *)node)->state, links);
}

/**
 * @brief Provides the router with real physical geometry and focus properties.
 * @param node Borrowed tkui_widget; not NULL.
 * @param target Full exit is mandatory.
 * @param context Borrowed scene; not NULL.
 * @return Returns nothing; input and model remain unchanged.
 */
static void sdl_demo_target(void *node, tkui_sdl_input_target *target, void *context)
{
    tkui_widget *widget = (tkui_widget *)node;
    sdl_editor_demo *demo = (sdl_editor_demo *)context;
    memset(target, 0, sizeof(*target));
    target->state = &widget->state;
    target->hit.bounds = target->hit.clip = widget->bounds;
    target->hit.alive = !widget->state.dead;
    target->hit.visible = tkui_core_tree_visible(&demo->tree, widget, NULL, NULL);
    target->hit.enabled = tkui_core_tree_enabled(&demo->tree, widget);
    target->hit.target =
        widget->editor != NULL || (widget->label && widget->bounds.right > widget->bounds.left &&
                                   widget->bounds.bottom > widget->bounds.top);
    target->focus.policy = TKUI_FOCUS_STRONG;
    target->focus.alive = target->hit.alive;
    target->focus.visible = target->hit.visible;
    target->focus.enabled = target->hit.enabled;
    target->focus.focusable = target->focus.tab_stop = target->hit.target;
    target->pressable = target->hit.target;
}

/**
 * @brief Considers UTF-8 events without outputting the contents of the password field.
 * @param event Borrowed UTF-8 event before return; not NULL.
 * @param context Borrowed scene before returning run; not NULL.
 * @return Returns nothing; the example does not remove nodes from the callback.
 */
static void sdl_demo_changed(tkui_event_utf8 *event, void *context)
{
    sdl_editor_demo *demo = (sdl_editor_demo *)context;
    if (event->type == TKUI_CHANGE)
    {
        ++demo->changes;
    }
    else if (event->type == TKUI_EDITING_FINISHED)
    {
        ++demo->finished;
    }
}

/**
 * @brief Link router notifications to the controller and public UTF-8 events.
 * @param node Borrowed live tkui_widget until end of dispatch; not NULL.
 * @param notice Notification of input/focus/redrawing.
 * @param event A snapshot of the event before returning NULL outside EVENT.
 * @param context Borrowed scene before returning run; not NULL.
 * @return A non-zero value absorbs the command; the pointer down remains with the shared router.
 */
static int sdl_demo_notify(void *node,
                           tkui_sdl_input_notice notice,
                           const tkui_sdl_event *event,
                           void *context)
{
    tkui_widget *widget = (tkui_widget *)node;
    sdl_editor_demo *demo = (sdl_editor_demo *)context;
    unsigned actions = 0;
    int finish = notice == TKUI_SDL_INPUT_FOCUS_LOST;
    if (widget->label)
    {
        if (notice == TKUI_SDL_INPUT_EVENT)
        {
            sdl_demo_remember(demo, tkui_sdl_label_handle(widget->label, event, &actions));
            if (demo->smoke && event->type == TKUI_SDL_EVENT_KEY_DOWN &&
                event->key == TKUI_SDL_KEY_RIGHT && (event->modifiers & TKUI_SDL_MOD_CONTROL))
            {
                size_t anchor, caret;
                tkui_label_model_selection(demo->footer_model, &anchor, &caret);
                /* The initial Tab tip contains the first word in the source bytes 0..3. */
                if (!(actions & TKUI_SDL_LABEL_HANDLED) || anchor != 3 || caret != 3)
                {
                    sdl_demo_remember(demo, TKUI_ERROR_VALIDATION);
                }
                ++demo->label_word_commands;
            }
        }
        if (notice == TKUI_SDL_INPUT_FOCUS_GAINED || notice == TKUI_SDL_INPUT_FOCUS_LOST)
        {
            sdl_demo_remember(
                demo, tkui_sdl_label_focus(widget->label, notice == TKUI_SDL_INPUT_FOCUS_GAINED));
        }
        if (notice == TKUI_SDL_INPUT_REDRAW && !widget->state.pressed)
        {
            sdl_demo_remember(demo, tkui_sdl_label_cancel_pointer(widget->label));
        }
        if (demo->canvas &&
            (notice != TKUI_SDL_INPUT_EVENT || (actions & TKUI_SDL_LABEL_SELECTION)) &&
            tkui_sdl_canvas_invalidate(demo->canvas, &widget->bounds) != TKUI_SDL_OK)
        {
            demo->error = TKUI_ERROR_PLATFORM;
        }
        return (actions & TKUI_SDL_LABEL_HANDLED) != 0;
    }
    if (!widget->editor)
    {
        return 0;
    }
    if (notice == TKUI_SDL_INPUT_EVENT)
    {
        char previous[513];
        size_t bytes = strlen(tkui_edit_model_text(widget->model)) + 1;
        memcpy(previous, tkui_edit_model_text(widget->model), bytes);
        sdl_demo_remember(demo, tkui_sdl_edit_control_handle(widget->editor, event, &actions));
        if ((actions & TKUI_SDL_EDIT_TEXT) &&
            strcmp(previous, tkui_edit_model_text(widget->model)) != 0)
        {
            tkui_event_utf8 change;
            memset(&change, 0, sizeof(change));
            change.type = TKUI_CHANGE;
            change.source = widget;
            widget->state.edit.pending = 1;
            tkui_events_dispatch_utf8(&demo->app.dispatch_depth, widget->state.binding, &change);
        }
        finish = (actions & TKUI_SDL_EDIT_SUBMIT) != 0;
    }
    if (finish)
    {
        tkui_field_edit_utf8_source source;
        memset(&source, 0, sizeof(source));
        source.state = &widget->state;
        source.widget = widget;
        source.model = widget->model;
        source.dispatch_depth = &demo->app.dispatch_depth;
        /* No validation rules are specified in this example; the model has already checked Unicode/length. */
        sdl_demo_remember(demo,
                          tkui_sdl_edit_control_finish(widget->editor,
                                                       &source,
                                                       notice == TKUI_SDL_INPUT_FOCUS_LOST
                                                           ? TKUI_EDIT_FINISH_FOCUS_LOST
                                                           : TKUI_EDIT_FINISH_ENTER,
                                                       1,
                                                       1));
    }
    if (notice == TKUI_SDL_INPUT_FOCUS_GAINED || notice == TKUI_SDL_INPUT_FOCUS_LOST)
    {
        sdl_demo_remember(
            demo,
            tkui_sdl_edit_control_focus(widget->editor, notice == TKUI_SDL_INPUT_FOCUS_GAINED));
    }
    if (notice == TKUI_SDL_INPUT_REDRAW && !widget->state.pressed)
    {
        tkui_sdl_edit_control_cancel_pointer(widget->editor);
    }
    if (demo->canvas &&
        (notice != TKUI_SDL_INPUT_EVENT ||
         (actions & (TKUI_SDL_EDIT_TEXT | TKUI_SDL_EDIT_SELECTION | TKUI_SDL_EDIT_PREEDIT))))
    {
        if (tkui_sdl_canvas_invalidate(demo->canvas, &widget->bounds) != TKUI_SDL_OK)
        {
            demo->error = TKUI_ERROR_PLATFORM;
        }
    }
    return (actions & TKUI_SDL_EDIT_HANDLED) != 0;
}

/**
 * @brief Draws the prepared fields with the same shapes and text as tested by SDL regressions.
 * @param surface Borrowed CPU canvas from dirty clip; not NULL.
 * @param context Borrowed scene; not NULL.
 * @return OK or PLATFORM when rendering fails; background/frame uses the theme roles.
 */
static tkui_sdl_status sdl_demo_draw(tkui_raster_surface *surface, void *context)
{
    sdl_editor_demo *demo = (sdl_editor_demo *)context;
    tkui_sdl_edit_colors colors;
    int index;
    colors.value.text = demo->app.effective_theme.text;
    colors.value.selection_background = demo->app.effective_theme.accent;
    colors.value.selection_text = demo->app.effective_theme.accent_text;
    colors.value.caret = demo->app.effective_theme.text;
    colors.placeholder = demo->app.effective_theme.muted;
    ++demo->frames;
    for (index = 0; index < 2; ++index)
    {
        tkui_widget *field = &demo->fields[index];
        if (!tkui_raster_box(surface,
                             &field->bounds,
                             demo->app.effective_theme.surface,
                             demo->app.effective_theme.control_border,
                             (demo->app.effective_theme.radius * demo->app.dpi + 48) / 96) ||
            tkui_sdl_edit_control_draw(field->editor, surface, &colors, demo->caret[index]) !=
                TKUI_OK)
        {
            return TKUI_SDL_PLATFORM;
        }
    }
    if (demo->footer)
    {
        const tkui_label_view_colors label_colors = { colors.value.text,
                                                      colors.value.selection_background,
                                                      colors.value.selection_text };
        if (tkui_sdl_label_draw(demo->footer, surface, &label_colors) != TKUI_OK)
        {
            return TKUI_SDL_PLATFORM;
        }
        if (demo->input.focused == demo->caption.state.id &&
            !tkui_raster_outline(surface,
                                 &demo->caption.bounds,
                                 1,
                                 (demo->app.effective_theme.radius * demo->app.dpi + 48) / 96,
                                 demo->app.effective_theme.focus))
        {
            return TKUI_SDL_PLATFORM;
        }
    }
    return TKUI_SDL_OK;
}

/**
 * @brief Reads the existence of the top window of the example.
 * @param context Borrowed scene; not NULL.
 * @return A non-zero value for a live window; no user code is called.
 */
static int sdl_demo_pending(void *context)
{
    return ((sdl_editor_demo *)context)->window != NULL;
}

/**
 * @brief Updates the physical font when DPI/HC changes and preserves independent layouts.
 * @param demo A changeable scene with two live controllers; not NULL.
 * @param scale Positive SDL scale; unacceptable values are replaced by a unit.
 * @return OK or loading/controller error; previously finished layouts are released by controllers.
 */
static tkui_status sdl_demo_metrics(sdl_editor_demo *demo, float scale)
{
    int wanted, index;
    tkui_text_font *font;
    tkui_text_status status;
    if (!(scale > 0))
    {
        scale = 1;
    }
    if (scale > 16)
    {
        scale = 16;
    }
    demo->app.dpi = (int)(96 * scale + 0.5f);
    wanted = (demo->app.theme.font_size * demo->app.dpi + 36) / 72;
    wanted = wanted < 1 ? 1 : (wanted > 512 ? 512 : wanted);
    if (wanted == demo->pixel_size && demo->font_color == !demo->app.high_contrast)
    {
        return TKUI_OK;
    }
    status = tkui_text_font_open_face(demo->font_path, demo->font_face, wanted, &font);
    if (status != TKUI_TEXT_OK)
    {
        return status == TKUI_TEXT_MEMORY ? TKUI_ERROR_MEMORY : TKUI_ERROR_PLATFORM;
    }
    tkui_text_font_set_color(font, !demo->app.high_contrast);
#ifdef TACTIK_SDL_SYSTEM_FONTS
    {
        tkui_status fallback_status = tkui_text_font_enable_system_fallback(font, NULL, 400, 0);
        if (fallback_status != TKUI_OK)
        {
            tkui_text_font_destroy(font);
            return fallback_status;
        }
    }
#endif
    for (index = 0; index < 2; ++index)
    {
        sdl_demo_remember(demo, tkui_sdl_edit_control_set_font(demo->fields[index].editor, font));
    }
    sdl_demo_remember(demo, tkui_sdl_label_set_font(demo->footer, font));
    tkui_text_font_destroy(demo->font);
    demo->footer_width = -1;
    demo->font = font;
    demo->pixel_size = wanted;
    demo->font_color = !demo->app.high_contrast;
    return demo->error;
}

/**
 * @brief Prepares a hint label for the general geometry, preserving the font when resize.
 * @param demo A modifiable scene with live model/view and prepared bounds fields; not NULL.
 * @param width The available width after horizontal indentation, non-negative, in pixels.
 * @return OK or error in preparation/disablement; font/selection model is not changed.
 */
static tkui_status sdl_demo_footer(sdl_editor_demo *demo, int width)
{
    tkui_core_rect bounds;
    tkui_status status;
    int margin = (demo->app.theme.spacing * demo->app.dpi + 48) / 96;
    margin = margin < 4 ? 4 : margin;
    bounds.left = demo->fields[0].bounds.left;
    bounds.right = bounds.left + width;
    bounds.top = demo->fields[1].bounds.bottom + margin;
    bounds.bottom = demo->root.bounds.bottom > bounds.top ? demo->root.bounds.bottom : bounds.top;
    status = tkui_sdl_label_prepare(
        demo->footer, &bounds, 0, 0, TKUI_TEXT_ALIGN_LEFT, TKUI_LABEL_WRAP_UNICODE);
    if (status != TKUI_OK)
    {
        return status;
    }
    if (demo->footer_width == width && memcmp(&demo->caption.bounds, &bounds, sizeof(bounds)) == 0)
    {
        return status;
    }
    demo->caption.bounds = bounds;
    demo->footer_width = width;
    return tkui_sdl_canvas_invalidate(demo->canvas, NULL) == TKUI_SDL_OK ? TKUI_OK
                                                                         : TKUI_ERROR_PLATFORM;
}

/**
 * @brief Allows system palette priority and cart timer requests without changing the OS.
 * @param demo Scene to be modified; not NULL, canvas already created.
 * @return OK or read/thread/disable error; smoke HC uses the local test palette.
 */
static tkui_status sdl_demo_policy(sdl_editor_demo *demo)
{
    tkui_system_preferences preferences;
    tkui_status status;
    if (tkui_sdl_preferences_read(&preferences) != TKUI_SDL_OK)
    {
        return TKUI_ERROR_PLATFORM;
    }
    if (demo->smoke == 2)
    {
        /* Local impersonation does not change the desktop settings or impersonate the OS. */
        preferences.known &= ~(unsigned)(TKUI_SYSTEM_HIGH_CONTRAST | TKUI_SYSTEM_ANIMATIONS |
                                         TKUI_SYSTEM_CARET | TKUI_SYSTEM_COLORS);
        preferences.high_contrast = 1;
        preferences.animations = 0;
        preferences.window = preferences.highlight_text = 0;
        preferences.text = preferences.disabled_text = preferences.highlight = 0xffffffu;
    }
    status =
        tkui_system_effective_theme(&demo->app.theme, &preferences, &demo->app.effective_theme);
    if (status != TKUI_OK)
    {
        return status;
    }
    if (memcmp(&demo->preferences, &preferences, sizeof(preferences)) != 0 &&
        tkui_sdl_canvas_invalidate(demo->canvas, NULL) != TKUI_SDL_OK)
    {
        return TKUI_ERROR_PLATFORM;
    }
    demo->preferences = preferences;
    demo->app.high_contrast = preferences.high_contrast;
    demo->app.animate_controls = preferences.animations && !preferences.high_contrast;
    return TKUI_OK;
}

/**
 * @brief Prepares the geometry/carriage and draws only the accumulated dirty area.
 * @param context Borrowed scene; not NULL.
 * @param now Monotonic SDL ms.
 * @param deadline Mandatory nearest-time output; UINT64_MAX means no timer.
 * @return OK or policy/geometry/drawing error; desktop settings are not changed.
 */
static tkui_status sdl_demo_prepare(void *context, uint64_t now, uint64_t *deadline)
{
    sdl_editor_demo *demo = (sdl_editor_demo *)context;
    tkui_sdl_size size;
    int index, margin, height, padding, caret_width;
    tkui_status status;
    if (demo->error != TKUI_OK)
    {
        return demo->error;
    }
    if (tkui_sdl_window_size(demo->window, &size) != TKUI_SDL_OK)
    {
        return TKUI_ERROR_PLATFORM;
    }
    status = sdl_demo_policy(demo);
    if (status != TKUI_OK)
    {
        return status;
    }
    status = sdl_demo_metrics(demo, size.display_scale);
    if (status != TKUI_OK)
    {
        return status;
    }
    margin = (demo->app.theme.spacing * demo->app.dpi + 48) / 96;
    margin = margin < 4 ? 4 : margin;
    height = (demo->app.theme.control_height * demo->app.dpi + 48) / 96;
    height = height < 1 ? 1 : height;
    padding = margin / 2;
    caret_width = (demo->app.dpi + 48) / 96;
    demo->root.bounds.right = size.pixel_width;
    demo->root.bounds.bottom = size.pixel_height;
    for (index = 0; index < 2; ++index)
    {
        tkui_widget *field = &demo->fields[index];
        tkui_core_rect bounds;
        uint32_t delay;
        int phase;
        bounds.left = margin;
        bounds.right = size.pixel_width > 2 * margin ? size.pixel_width - margin : margin + 1;
        bounds.top = margin + index * (height + margin);
        bounds.bottom = bounds.top + height;
        if (memcmp(&bounds, &field->bounds, sizeof(bounds)) != 0)
        {
            field->bounds = bounds;
            if (tkui_sdl_canvas_invalidate(demo->canvas, NULL) != TKUI_SDL_OK)
            {
                return TKUI_ERROR_PLATFORM;
            }
        }
        status = tkui_sdl_edit_control_prepare(
            field->editor, &bounds, margin, padding, TKUI_TEXT_ALIGN_LEFT, caret_width);
        if (status != TKUI_OK)
        {
            return status;
        }
        phase = tkui_sdl_edit_control_caret(field->editor,
                                            (uint32_t)now,
                                            tkui_system_caret_interval(&demo->preferences),
                                            1,
                                            demo->input.visible,
                                            &delay);
        if (phase != demo->caret[index])
        {
            demo->caret[index] = phase;
            if (tkui_sdl_canvas_invalidate(demo->canvas, &field->bounds) != TKUI_SDL_OK)
            {
                return TKUI_ERROR_PLATFORM;
            }
        }
        if (delay && now + delay < *deadline)
        {
            *deadline = now + delay;
        }
    }
    status =
        sdl_demo_footer(demo, size.pixel_width > 2 * margin ? size.pixel_width - 2 * margin : 0);
    if (status != TKUI_OK)
    {
        return status;
    }
    if (tkui_sdl_input_refresh(&demo->input) != TKUI_SDL_OK)
    {
        return TKUI_ERROR_PLATFORM;
    }
    if (demo->smoke)
    {
        if (now >= demo->smoke_deadline)
        {
            return TKUI_ERROR_PLATFORM;
        }
        if (demo->smoke_deadline < *deadline)
        {
            *deadline = demo->smoke_deadline;
        }
    }
    return tkui_sdl_canvas_render(
               demo->canvas, demo->app.effective_theme.background, sdl_demo_draw, demo) ==
                   TKUI_SDL_OK
               ? TKUI_OK
               : TKUI_ERROR_PLATFORM;
}

/**
 * @brief Directs live SDL events to the tree; F6 switches light/dark theme.
 * @param context Borrowed scene; not NULL.
 * @param event The borrowed snapshot before return; not NULL.
 * @return OK or input/canvas error; CLOSE/QUIT terminate run with code 0.
 */
static tkui_status sdl_demo_event(void *context, const tkui_sdl_event *event)
{
    sdl_editor_demo *demo = (sdl_editor_demo *)context;
    if (event->type == TKUI_SDL_EVENT_QUIT || event->type == TKUI_SDL_EVENT_CLOSE)
    {
        tkui_app_loop_quit(&demo->app, 0, 0);
        return TKUI_OK;
    }
    /* Auto-check sets the logical focus explicitly, regardless of the desktop activation. */
    if (demo->smoke &&
        (event->type == TKUI_SDL_EVENT_FOCUS_GAINED || event->type == TKUI_SDL_EVENT_FOCUS_LOST))
    {
        return TKUI_OK;
    }
    if (event->type == TKUI_SDL_EVENT_KEY_DOWN && event->key == TKUI_SDL_KEY_F6 && !event->repeat)
    {
        demo->app.theme_mode = demo->app.theme_mode == TKUI_THEME_MODE_DARK ? TKUI_THEME_MODE_LIGHT
                                                                            : TKUI_THEME_MODE_DARK;
        /* When changing the brightness, the editor keeps the blue accent of the start palette. */
        tkui_theme_resolve_preset(&demo->app.theme, TKUI_THEME_BLUE, demo->app.theme_mode, 0);
        if (tkui_sdl_canvas_invalidate(demo->canvas, NULL) != TKUI_SDL_OK)
        {
            return TKUI_ERROR_PLATFORM;
        }
    }
    if (tkui_sdl_canvas_handle(demo->canvas, event) != TKUI_SDL_OK ||
        tkui_sdl_input_handle(&demo->input, event) != TKUI_SDL_OK)
    {
        return TKUI_ERROR_PLATFORM;
    }
    return demo->error;
}

/**
 * @brief Checks the copy hints in the CI without changing the system clipboard.
 * @param context Borrowed scene; not NULL, lives until the end of smoke.
 * @param text Borrowed UTF-8 snapshot before return; not NULL.
 * @return OK if caption is literally matched, otherwise FORMAT; takes into account only copy.
 */
static tkui_status sdl_demo_label_copy(void *context, const char *text)
{
    sdl_editor_demo *demo = (sdl_editor_demo *)context;
    if (strcmp(text, tkui_label_model_text(demo->footer_model)) != 0)
    {
        return TKUI_ERROR_FORMAT;
    }
    ++demo->label_copies;
    return TKUI_OK;
}

/**
 * @brief Places the user sequence in the current SDL queue for the CI.
 * @param demo Borrowed prepared scene; not NULL.
 * @return 1 for success; 0 for queue/window/focus failure.
 */
static int sdl_demo_smoke(sdl_editor_demo *demo)
{
    SDL_Window **windows;
    SDL_WindowID id = 0;
    SDL_Event event;
    tkui_sdl_event semantic;
    int count;
    memset(&semantic, 0, sizeof(semantic));
    while (tkui_sdl_wait(&semantic, 0) == TKUI_SDL_OK)
    {
        tkui_sdl_event_clear(&semantic);
    }
    windows = SDL_GetWindows(&count);
    if (windows && count == 1)
    {
        id = SDL_GetWindowID(windows[0]);
    }
    SDL_free(windows);
    if (!id)
    {
        return 0;
    }
    semantic.window = demo->window;
    semantic.type = TKUI_SDL_EVENT_SHOWN;
    if (tkui_sdl_input_handle(&demo->input, &semantic) != TKUI_SDL_OK)
    {
        return 0;
    }
    semantic.type = TKUI_SDL_EVENT_FOCUS_GAINED;
    if (tkui_sdl_input_handle(&demo->input, &semantic) != TKUI_SDL_OK ||
        tkui_sdl_input_focus(&demo->input, 2) != TKUI_SDL_OK)
    {
        return 0;
    }
    memset(&event, 0, sizeof(event));
    event.type = SDL_EVENT_TEXT_INPUT;
    event.text.windowID = id;
    event.text.text = "\xd0\x96"
                      "e\xcc\x81\xf0\x9f\x9a\x80";
    if (!SDL_PushEvent(&event))
    {
        return 0;
    }
    memset(&event, 0, sizeof(event));
    event.type = SDL_EVENT_KEY_DOWN;
    event.key.windowID = id;
    event.key.key = SDLK_TAB;
    if (!SDL_PushEvent(&event))
    {
        return 0;
    }
    memset(&event, 0, sizeof(event));
    event.type = SDL_EVENT_TEXT_INPUT;
    event.text.windowID = id;
    event.text.text = "secret";
    if (!SDL_PushEvent(&event))
    {
        return 0;
    }
    memset(&event, 0, sizeof(event));
    event.type = SDL_EVENT_KEY_DOWN;
    event.key.windowID = id;
    event.key.key = SDLK_RETURN;
    if (!SDL_PushEvent(&event))
    {
        return 0;
    }
    memset(&event, 0, sizeof(event));
    event.type = SDL_EVENT_KEY_DOWN;
    event.key.windowID = id;
    event.key.key = SDLK_TAB;
    if (!SDL_PushEvent(&event))
    {
        return 0;
    }
    {
        const SDL_Keycode commands[] = { SDLK_HOME, SDLK_RIGHT, SDLK_HOME, SDLK_END, SDLK_C };
        size_t index;
        for (index = 0; index < sizeof(commands) / sizeof(commands[0]); ++index)
        {
            memset(&event, 0, sizeof(event));
            event.type = SDL_EVENT_KEY_DOWN;
            event.key.windowID = id;
            event.key.key = commands[index];
            event.key.mod = SDL_KMOD_CTRL;
            if (index == 3)
            {
                event.key.mod |= SDL_KMOD_SHIFT;
            }
            if (!SDL_PushEvent(&event))
            {
                return 0;
            }
        }
    }
    memset(&event, 0, sizeof(event));
    event.type = SDL_EVENT_QUIT;
    return SDL_PushEvent(&event) ? 1 : 0;
}

/**
 * @brief Creates two UTF-8 fields and a selectable Label in the blue palette, clears the scene after run.
 * @param smoke A non-zero value starts the automatic sequence and checks the result.
 * @return 0 with default smoke shutdown/success, otherwise 1 with diagnostics in stderr.
 * @note TACTIK_SDL_FONT specifies an explicit UTF-8 file. Optional directory is chosen by
 * system-ui; fallback graph is connected separately; smoke copies Label to the local test
 * callback.
 */
static int sdl_editor_demo_run(int smoke)
{
    static const tkui_sdl_loop_ops operations = {
        sdl_demo_pending, sdl_demo_prepare, sdl_demo_event, NULL, NULL
    };
    sdl_editor_demo demo;
    int index, result = 1;
    memset(&demo, 0, sizeof(demo));
    demo.smoke = smoke;
    demo.app.theme_mode = TKUI_THEME_MODE_LIGHT;
    tkui_theme_resolve_preset(&demo.app.theme, TKUI_THEME_BLUE, TKUI_THEME_MODE_LIGHT, 0);
    demo.tree.read = sdl_demo_read;
    demo.tree.write = sdl_demo_write;
    if (tkui_sdl_initialize() != TKUI_SDL_OK)
    {
        return 1;
    }
    demo.font_path = SDL_GetEnvironmentVariable(SDL_GetEnvironment(), "TACTIK_SDL_FONT");
    if (!demo.font_path || !*demo.font_path)
    {
#ifdef TACTIK_SDL_SYSTEM_FONTS
        tkui_font_request request;
        memset(&request, 0, sizeof(request));
        request.weight = demo.app.theme.font_weight;
        request.italic = demo.app.theme.font_italic;
        if (tkui_font_locator_create(&demo.locator) != TKUI_OK ||
            tkui_font_locator_match(demo.locator, &request, &demo.font_match) != TKUI_OK)
        {
            goto cleanup;
        }
        demo.font_path = demo.font_match->path;
        demo.font_face = demo.font_match->face_index;
#else
#ifdef _WIN32
        demo.font_path = "C:/Windows/Fonts/segoeui.ttf";
#else
        demo.font_path = "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf";
#endif
#endif
    }
    demo.pixel_size = 21;
    demo.font_color = 1;
    if (tkui_sdl_window_create("UTF-8 SDL3 editor | Tab | Enter | F6",
                               480,
                               200,
                               TKUI_SDL_WINDOW_RESIZABLE,
                               &demo.window) != TKUI_SDL_OK ||
        tkui_text_font_open_face(demo.font_path, demo.font_face, demo.pixel_size, &demo.font) !=
            TKUI_TEXT_OK ||
        tkui_sdl_canvas_create(demo.window, &demo.canvas) != TKUI_SDL_OK)
    {
        goto cleanup;
    }
#ifdef TACTIK_SDL_SYSTEM_FONTS
    if (tkui_text_font_enable_system_fallback(demo.font, NULL, 400, 0) != TKUI_OK)
    {
        goto cleanup;
    }
#endif
    if (tkui_label_model_create("Tab: next control\nF6: light / dark theme", &demo.footer_model) !=
            TKUI_OK ||
        tkui_sdl_label_create(demo.window, demo.footer_model, demo.font, &demo.footer) != TKUI_OK)
    {
        goto cleanup;
    }
    tkui_widget_state_init(&demo.root.state, NULL, NULL, TKUI_WINDOW, 1);
    for (index = 0; index < 2; ++index)
    {
        tkui_widget *field = &demo.fields[index];
        tkui_widget_state_init(
            &field->state, NULL, NULL, TKUI_EDIT_LINE, (tkui_widget_id)index + 2);
        demo.bindings[index].handler_utf8 = sdl_demo_changed;
        demo.bindings[index].context = &demo;
        field->state.binding = &demo.bindings[index];
        if (!tkui_core_tree_append(&demo.tree, &demo.root, field) ||
            tkui_edit_model_create(128, &field->model) != TKUI_OK ||
            tkui_sdl_edit_control_create(demo.window, field->model, demo.font, &field->editor) !=
                TKUI_OK ||
            tkui_sdl_edit_control_set_placeholder(
                field->editor, index ? "Password" : "UTF-8: \xd0\x92\xd0\xb2\xd0\xbe\xd0\xb4") !=
                TKUI_OK)
        {
            goto cleanup;
        }
        tkui_edit_model_password(field->model, index == 1);
    }
    tkui_widget_state_init(&demo.caption.state, NULL, NULL, TKUI_LABEL, 4);
    demo.caption.label = demo.footer;
    if (!tkui_core_tree_append(&demo.tree, &demo.root, &demo.caption) ||
        (smoke && tkui_sdl_label_set_clipboard(demo.footer, sdl_demo_label_copy, &demo) != TKUI_OK))
    {
        goto cleanup;
    }
    if (tkui_sdl_input_initialize(&demo.input,
                                  demo.window,
                                  &demo.root,
                                  &demo.tree,
                                  sdl_demo_target,
                                  sdl_demo_notify,
                                  &demo,
                                  &demo.app.dispatch_depth) != TKUI_SDL_OK)
    {
        goto cleanup;
    }
    demo.smoke_deadline = tkui_sdl_ticks() + 5000;
    if (smoke && !sdl_demo_smoke(&demo))
    {
        goto cleanup;
    }
    result = tkui_sdl_loop_run(&demo.app, &operations, &demo) == 0 ? 0 : 1;
    if (smoke &&
        (demo.changes != 2 || demo.finished != 2 || !demo.frames || demo.label_copies != 1 ||
         demo.label_word_commands != 1 || demo.input.focused != demo.caption.state.id ||
         strcmp(tkui_edit_model_text(demo.fields[0].model),
                "\xd0\x96"
                "e\xcc\x81\xf0\x9f\x9a\x80") != 0 ||
         strcmp(tkui_edit_model_text(demo.fields[1].model), "secret") != 0))
    {
        fprintf(stderr,
                "smoke status=%d changes=%d finished=%d copies=%d focus=%llu frames=%d\n",
                (int)demo.error,
                demo.changes,
                demo.finished,
                demo.label_copies,
                (unsigned long long)demo.input.focused,
                demo.frames);
        result = 1;
    }
    if (smoke == 2 && (!demo.app.high_contrast || demo.app.animate_controls ||
                       tkui_system_caret_interval(&demo.preferences) != 0 ||
                       demo.app.effective_theme.radius != 0))
    {
        result = 1;
    }
cleanup:
    tkui_sdl_input_detach(&demo.input);
    for (index = 0; index < 2; ++index)
    {
        tkui_sdl_edit_control_destroy(demo.fields[index].editor);
        tkui_edit_model_destroy(demo.fields[index].model);
    }
    tkui_sdl_canvas_destroy(demo.canvas);
    tkui_sdl_label_destroy(demo.footer);
    tkui_label_model_destroy(demo.footer_model);
    tkui_text_font_destroy(demo.font);
#ifdef TACTIK_SDL_SYSTEM_FONTS
    tkui_font_match_destroy(demo.font_match);
    tkui_font_locator_destroy(demo.locator);
#endif
    tkui_sdl_window_destroy(demo.window);
    tkui_sdl_shutdown();
    if (result)
    {
        fprintf(stderr, "SDL editor failed: %s\n", SDL_GetError());
    }
    return result;
}
#endif
