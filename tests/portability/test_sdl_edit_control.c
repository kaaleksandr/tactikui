/** @file test_sdl_edit_control.c @brief Tests the composer through the tree, router and SDL window. */
#define SDL_MAIN_HANDLED
#include "../../src/platform/tkui_sdl_edit_control.h"
#include "../../src/platform/tkui_sdl_input.h"
#include "../../src/platform/tkui_sdl_canvas.h"
#include <tactik/core/tkui_events.h>
#include <tactik/core/tkui_theme.h>
#include <tactik/core/tkui_validation.h>
#include <tactik/core/tkui_app_state.h>
#include "../tkui_test_hooks.h"
#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>
#include <stdio.h>
#include <string.h>

/** @brief Minimal real node backend without HWND and system EDIT. */
struct tkui_widget
{
    tkui_widget_state state;
    tkui_core_rect bounds;
    tkui_edit_model *model;
    tkui_sdl_edit_control *control;
};

/** @brief All router borrowings live until detach; removal is postponed until dispatch exits. */
typedef struct editor_scene
{
    tkui_sdl_window *window;
    tkui_sdl_canvas *canvas;
    tkui_sdl_input input;
    tkui_core_tree tree;
    tkui_widget root, fields[2];
    tkui_binding bindings[2];
    tkui_app_state app; /**< The same common entry used by the current Windows backend. */
    int changes[2], delete_on_change;
    int validating[2], finished[2], finish_reason[2], reject_validation;
    tkui_status finish_status[2];
    tkui_text_validation_rules rules[2];
    tkui_text_validation_error rule_error[2];
    char finished_text[2][513];
} editor_scene;

/** @brief The check borrowings are valid until the synchronous finish returns. */
typedef struct field_validation
{
    editor_scene *scene;
    tkui_widget *field;
} field_validation;

/** @brief The contract break counter. */
static int failures;

/**
 * @brief Logs a violation with an expression and a string.
 * @param condition Nonzero on success.
 * @param expression Borrowed expression; not NULL.
 * @param line Source line number of the check.
 * @return No return value. Increments failures on error.
 */
static void check(int condition, const char *expression, int line)
{
    if (!condition)
    {
        ++failures;
        fprintf(stderr, "%d: %s; SDL: %s\n", line, expression, SDL_GetError());
    }
}

/** @brief Calculates the expression once. */
#define CHECK(expression) check((expression) != 0, #expression, __LINE__)

/**
 * @brief Reads the actual node state relationships.
 * @param node Borrowed tkui_widget; not NULL.
 * @param state Obligatory output of the picture.
 * @param context Unused. May be NULL.
 * @return Returns nothing; the tree is not changed.
 */
static void read_tree(const void *node, tkui_core_tree_state *state, void *context)
{
    const tkui_widget *widget = (const tkui_widget *)node;
    (void)context;
    tkui_widget_state_read_tree(&widget->state, state);
}

/**
 * @brief Writes only the general state links of the host.
 * @param node Modifiable tkui_widget; not NULL.
 * @param links Borrowing new links; not NULL.
 * @param context Unused. May be NULL.
 * @return Returns nothing; host memory is preserved.
 */
static void write_tree(void *node, const tkui_core_tree_links *links, void *context)
{
    tkui_widget *widget = (tkui_widget *)node;
    (void)context;
    tkui_widget_state_write_links(&widget->state, links);
}

/**
 * @brief Allows physical geometry and focus editors with parenting.
 * @param node Borrowed tkui_widget; not NULL.
 * @param target Full exit is mandatory.
 * @param context Borrowed editor_scene; not NULL.
 * @return Returns nothing; callbacks are not called.
 */
static void read_target(void *node, tkui_sdl_input_target *target, void *context)
{
    tkui_widget *widget = (tkui_widget *)node;
    editor_scene *scene = (editor_scene *)context;
    memset(target, 0, sizeof(*target));
    target->state = &widget->state;
    target->hit.bounds = target->hit.clip = widget->bounds;
    target->hit.alive = !widget->state.dead;
    target->hit.visible = tkui_core_tree_visible(&scene->tree, widget, NULL, NULL);
    target->hit.enabled = tkui_core_tree_enabled(&scene->tree, widget);
    target->hit.target = widget->control != NULL;
    target->focus.policy = TKUI_FOCUS_STRONG;
    target->focus.alive = target->hit.alive;
    target->focus.visible = target->hit.visible;
    target->focus.enabled = target->hit.enabled;
    target->focus.focusable = target->focus.tab_stop = target->hit.target;
    /* Router gives mouse capture, but Enter/Space handles text editor. */
    target->pressable = target->hit.target;
}

/**
 * @brief Gets UTF-8 CHANGE/VALIDATING/FINISHED under the general guard lifetime.
 * @param event Borrowed UTF-8 modifiable event; not NULL, snapshot lives until returned.
 * @param context Borrowed editor_scene; not NULL.
 * @return Returns nothing; controller memory is released after dispatch.
 */
static void changed(tkui_event_utf8 *event, void *context)
{
    editor_scene *scene = (editor_scene *)context;
    int index = event->source == &scene->fields[0] ? 0 : 1;
    CHECK(scene->app.dispatch_depth > 0);
    if (event->type == TKUI_VALIDATING)
    {
        CHECK(event->text != NULL);
        CHECK(tkui_sdl_edit_control_destroy(event->source->control) == TKUI_ERROR_ARGUMENT);
        ++scene->validating[index];
        event->cancel |= scene->reject_validation;
    }
    else if (event->type == TKUI_EDITING_FINISHED)
    {
        CHECK(event->text != NULL && event->index == -1);
        ++scene->finished[index];
        scene->finish_reason[index] = event->value;
        strcpy(scene->finished_text[index], event->text);
    }
    else
    {
        CHECK(event->type == TKUI_CHANGE);
        ++scene->changes[index];
        if (scene->delete_on_change)
        {
            event->source->state.dead = 1;
        }
    }
}

/**
 * @brief Apply the general rules and send VALIDATING with an independent UTF-8 snapshot.
 * @param context Borrowed field_validation until the end of finish; not NULL.
 * @return OK, VALIDATION or argument/memory error; built-in deviation cannot be removed by callback.
 */
static tkui_status validate_field(void *context)
{
    field_validation *validation = (field_validation *)context;
    editor_scene *scene = validation->scene;
    tkui_widget *field = validation->field;
    int index = field == &scene->fields[0] ? 0 : 1;
    const char *text = tkui_edit_model_text(field->model);
    size_t bytes = strlen(text) + 1;
    char *snapshot;
    tkui_event_utf8 event = { 0 };
    tkui_status status =
        tkui_core_validate_utf8(text, &scene->rules[index], &scene->rule_error[index]);
    if (status != TKUI_OK)
    {
        return status;
    }
    snapshot = (char *)tkui_alloc(bytes);
    if (!snapshot)
    {
        return TKUI_ERROR_MEMORY;
    }
    memcpy(snapshot, text, bytes);
    event.type = TKUI_VALIDATING;
    event.source = field;
    event.text = snapshot;
    event.index = -1;
    event.cancel = scene->rule_error[index] != TKUI_TEXT_VALIDATION_ERROR_NONE;
    tkui_events_dispatch_utf8(&scene->app.dispatch_depth, field->state.binding, &event);
    tkui_free(snapshot);
    return event.cancel || scene->rule_error[index] != TKUI_TEXT_VALIDATION_ERROR_NONE
               ? TKUI_ERROR_VALIDATION
               : TKUI_OK;
}

/**
 * @brief Exit the source model via the common UTF-8 protocol after Enter or before focus lost.
 * @param scene Borrowed backend with dispatch counter; not NULL.
 * @param field Borrowed live node; not NULL, memory is held until the router exits.
 * @param reason ENTER or FOCUS_LOST.
 * @return The completion status, also saved for script testing.
 */
static tkui_status finish_field(editor_scene *scene,
                                tkui_widget *field,
                                tkui_edit_finish_reason reason)
{
    field_validation validation = { scene, field };
    const tkui_field_edit_utf8_source source = {
        &field->state,  field,       field->model, &scene->app.dispatch_depth,
        validate_field, &validation, NULL
    };
    int index = field == &scene->fields[0] ? 0 : 1;
    scene->finish_status[index] =
        tkui_sdl_edit_control_finish(field->control,
                                     &source,
                                     reason,
                                     tkui_core_tree_enabled(&scene->tree, field),
                                     tkui_core_tree_visible(&scene->tree, field, NULL, NULL));
    return scene->finish_status[index];
}

/**
 * @brief Links the router to the editor and UTF-8 CHANGE/check/complete.
 * @param node Borrowed tkui_widget; not NULL, lives until the end of dispatch.
 * @param notice Router effect; EVENT can be absorbed.
 * @param event The borrowed image is either NULL outside EVENT.
 * @param context Borrowed editor_scene; not NULL.
 * @return A non-zero value absorbs the command, but not the pointer down with the capture assignment.
 */
static int notify(void *node,
                  tkui_sdl_input_notice notice,
                  const tkui_sdl_event *event,
                  void *context)
{
    tkui_widget *widget = (tkui_widget *)node;
    editor_scene *scene = (editor_scene *)context;
    unsigned actions = 0;
    if (!widget->control)
    {
        return 0;
    }
    if (notice == TKUI_SDL_INPUT_FOCUS_GAINED || notice == TKUI_SDL_INPUT_FOCUS_LOST)
    {
        if (notice == TKUI_SDL_INPUT_FOCUS_LOST)
        {
            finish_field(scene, widget, TKUI_EDIT_FINISH_FOCUS_LOST);
        }
        CHECK(tkui_sdl_edit_control_focus(widget->control, notice == TKUI_SDL_INPUT_FOCUS_GAINED) ==
              TKUI_OK);
        if (notice == TKUI_SDL_INPUT_FOCUS_LOST)
        {
            widget->state.edit.composing = 0;
        }
    }
    else if (notice == TKUI_SDL_INPUT_REDRAW && !widget->state.pressed)
    {
        tkui_sdl_edit_control_cancel_pointer(widget->control);
    }
    else if (notice == TKUI_SDL_INPUT_EVENT)
    {
        char previous[1024];
        strcpy(previous, tkui_edit_model_text(widget->model));
        CHECK(tkui_sdl_edit_control_handle(widget->control, event, &actions) == TKUI_OK);
        {
            int start, length;
            widget->state.edit.composing =
                *tkui_sdl_edit_preedit(
                    tkui_sdl_edit_control_editor(widget->control), &start, &length) != 0;
        }
        if ((actions & TKUI_SDL_EDIT_TEXT) &&
            strcmp(previous, tkui_edit_model_text(widget->model)) != 0)
        {
            tkui_event_utf8 change = { 0 };
            widget->state.edit.pending = 1;
            change.type = TKUI_CHANGE;
            change.source = widget;
            CHECK(tkui_events_dispatch_utf8(
                &scene->app.dispatch_depth, widget->state.binding, &change));
        }
        if ((actions & TKUI_SDL_EDIT_SUBMIT) && !widget->state.dead)
        {
            finish_field(scene, widget, TKUI_EDIT_FINISH_ENTER);
        }
    }
    return (actions & TKUI_SDL_EDIT_HANDLED) != 0;
}

/**
 * @brief Draws both fields with common shapes and a composite text controller.
 * @param surface Borrowed SDL canvas from dirty clip; not NULL.
 * @param context Borrowed editor_scene; not NULL.
 * @return OK or PLATFORM on controller error; UI callbacks are not called.
 */
static tkui_sdl_status draw(tkui_raster_surface *surface, void *context)
{
    editor_scene *scene = (editor_scene *)context;
    tkui_sdl_edit_colors colors = { { scene->app.theme.text,
                                      scene->app.theme.accent,
                                      scene->app.theme.accent_text,
                                      scene->app.theme.text },
                                    scene->app.theme.muted };
    int index;
    for (index = 0; index < 2; ++index)
    {
        tkui_widget *field = &scene->fields[index];
        if (!field->control || field->state.dead)
        {
            continue;
        }
        CHECK(tkui_raster_box(surface,
                              &field->bounds,
                              scene->app.theme.surface,
                              scene->app.theme.control_border,
                              scene->app.theme.radius));
        if (tkui_sdl_edit_control_draw(field->control, surface, &colors, 1) != TKUI_OK)
        {
            return TKUI_SDL_PLATFORM;
        }
    }
    return TKUI_SDL_OK;
}

/**
 * @brief Sends the semantic snapshot to the router without transferring ownership of its text.
 * @param scene A changeable scene; not NULL.
 * @param event Borrowed snapshot; not NULL, window is specified by the scene.
 * @return Returns nothing; checks for dispatch_depth recovery.
 */
static void route(editor_scene *scene, tkui_sdl_event *event)
{
    event->window = scene->window;
    CHECK(tkui_sdl_input_handle(&scene->input, event) == TKUI_SDL_OK);
    CHECK(scene->app.dispatch_depth == 0);
}

/**
 * @brief Checks the SDL queue -> router -> control -> model -> CHANGE chain.
 * @param scene A changeable scene with the first field focus; not NULL.
 * @param native Borrowed SDL window of the scene; not NULL.
 * @return Returns nothing; the wait snapshot is released before returning.
 */
static void queue_text(editor_scene *scene, SDL_Window *native)
{
    SDL_Event input = { 0 };
    tkui_sdl_event event = { 0 };
    uint64_t started = tkui_sdl_ticks();
    int received = 0;
    input.type = SDL_EVENT_TEXT_INPUT;
    input.text.windowID = SDL_GetWindowID(native);
    input.text.text = "ab";
    CHECK(SDL_PushEvent(&input));
    while (tkui_sdl_ticks() - started < 1000)
    {
        tkui_sdl_status status = tkui_sdl_wait(&event, 20);
        if (status == TKUI_SDL_OK && event.type == TKUI_SDL_EVENT_TEXT)
        {
            route(scene, &event);
            received = 1;
            break;
        }
    }
    CHECK(received && scene->changes[0] == 1);
    CHECK(strcmp(tkui_edit_model_text(scene->fields[0].model), "ab") == 0);
    tkui_sdl_event_clear(&event);
}

/**
 * @brief Compares the placeholder to a separate text reference, leaving the model empty.
 * @param scene Editable scene with prepared editors; not NULL, focus can be assigned.
 * @param font Borrowing font of first field; not NULL.
 * @return Returns nothing; restores bounds and leaves a hint for SDL frames.
 */
static void test_placeholder(editor_scene *scene, tkui_text_font *font)
{
    const char *hint = "\xd0\x92\xd0\xb2\xd0\xb5\xd0\xb4\xd0\xb8\xd1\x82\xd0\xb5 gj e\xcc\x81 name";
    tkui_widget *field = &scene->fields[0];
    tkui_edit_view *reference_view = NULL;
    tkui_text_layout *layout = NULL;
    tkui_text_placement placement;
    tkui_core_rect bounds = field->bounds;
    tkui_text_validation_rules rules;
    tkui_text_validation_error error;
    const tkui_sdl_edit_colors colors = { { 0x172233u, 0xaacceeu, 0x0b1220u, 0x203040u },
                                          0x657080u };
    uint32_t actual[160 * 96], expected[160 * 96], partial[160 * 96];
    tkui_raster_surface surface = { 0 };
    int compact, alignment, mode, split, truncated;
    unsigned flags = scene->input.focused == field->state.id ? 3u : 0u;
    CHECK(tkui_sdl_edit_control_set_placeholder(field->control, hint) == TKUI_OK);
    tkui_test_fail_allocations_after(0);
    CHECK(tkui_sdl_edit_control_set_placeholder(field->control, "replacement") ==
          TKUI_ERROR_MEMORY);
    tkui_test_reset_allocations();
    CHECK(strcmp(tkui_sdl_edit_control_placeholder(field->control), hint) == 0);
    CHECK(tkui_sdl_edit_control_set_placeholder(field->control, "bad\nline") ==
          TKUI_ERROR_ARGUMENT);
    CHECK(strcmp(tkui_sdl_edit_control_placeholder(field->control), hint) == 0);
    CHECK(!*tkui_edit_model_text(field->model) && !tkui_edit_model_is_modified(field->model));
    tkui_edit_model_password(field->model, 1);
    CHECK(tkui_sdl_edit_control_refresh(field->control) == TKUI_OK);
    tkui_text_validation_rules_init(&rules);
    rules.required = 1;
    CHECK(tkui_core_validate_utf8(tkui_edit_model_text(field->model), &rules, &error) == TKUI_OK &&
          error == TKUI_TEXT_VALIDATION_ERROR_REQUIRED);
    CHECK(tkui_edit_view_create(field->model, font, &reference_view) == TKUI_OK);
    if (!reference_view)
    {
        return;
    }
    surface.width = 160;
    surface.height = 96;
    surface.stride_pixels = 160;
    surface.clip.right = 160;
    surface.clip.bottom = 96;
    for (compact = 0; compact < 2; ++compact)
    {
        bounds.right = compact ? 65 : field->bounds.right;
        bounds.bottom = bounds.top + (compact ? 18 : 38);
        for (alignment = TKUI_TEXT_ALIGN_LEFT; alignment <= TKUI_TEXT_ALIGN_RIGHT; ++alignment)
        {
            CHECK(tkui_sdl_edit_control_prepare(field->control, &bounds, 4, 100, alignment, 1) ==
                  TKUI_OK);
            CHECK(tkui_text_layout_create_ellipsized(font,
                                                     hint,
                                                     TKUI_TEXT_AUTO,
                                                     bounds.right - bounds.left - 8,
                                                     &layout,
                                                     &truncated) == TKUI_TEXT_OK);
            CHECK(tkui_text_place_line(layout, &bounds, 4, 100, alignment, &placement) ==
                  TKUI_TEXT_OK);
            CHECK(tkui_edit_view_prepare(reference_view, &bounds, 4, 100, alignment, flags != 0) ==
                  TKUI_OK);
            for (mode = 0; mode < 2; ++mode)
            {
                memset(actual, 0x5a, sizeof(actual));
                memset(expected, 0x5a, sizeof(expected));
                memset(partial, 0x5a, sizeof(partial));
                surface.alpha = mode ? 0xff000000u : 0;
                surface.pixels = actual;
                tkui_test_fail_allocations_after(0);
                CHECK(tkui_sdl_edit_control_draw(field->control, &surface, &colors, 1) == TKUI_OK);
                tkui_test_reset_allocations();
                surface.pixels = expected;
                CHECK(tkui_text_draw_placed(layout, &surface, &placement, colors.placeholder) ==
                      TKUI_TEXT_OK);
                CHECK(tkui_edit_view_draw(reference_view, &surface, &colors.value, flags) ==
                      TKUI_OK);
                CHECK(memcmp(actual, expected, sizeof(actual)) == 0);
                surface.pixels = partial;
                for (split = 0; split < 2; ++split)
                {
                    surface.clip.left = split ? 36 : 0;
                    surface.clip.right = split ? 160 : 36;
                    CHECK(tkui_sdl_edit_control_draw(field->control, &surface, &colors, 1) ==
                          TKUI_OK);
                }
                surface.clip.left = 0;
                surface.clip.right = 160;
                CHECK(memcmp(actual, partial, sizeof(actual)) == 0);
            }
            tkui_text_layout_destroy(layout);
            layout = NULL;
        }
    }
    /* The actual value hides the hint, including the password policy of the empty field. */
    CHECK(tkui_edit_model_set(field->model, "x") == TKUI_OK);
    CHECK(tkui_sdl_edit_control_refresh(field->control) == TKUI_OK);
    CHECK(tkui_sdl_edit_control_prepare(
              field->control, &field->bounds, 4, 100, TKUI_TEXT_ALIGN_LEFT, 1) == TKUI_OK);
    CHECK(tkui_edit_view_prepare(
              reference_view, &field->bounds, 4, 100, TKUI_TEXT_ALIGN_LEFT, flags != 0) == TKUI_OK);
    memset(actual, 0x5a, sizeof(actual));
    memset(expected, 0x5a, sizeof(expected));
    surface.pixels = actual;
    CHECK(tkui_sdl_edit_control_draw(field->control, &surface, &colors, 1) == TKUI_OK);
    surface.pixels = expected;
    CHECK(tkui_edit_view_draw(reference_view, &surface, &colors.value, flags) == TKUI_OK);
    CHECK(memcmp(actual, expected, sizeof(actual)) == 0);
    CHECK(tkui_edit_model_set(field->model, "") == TKUI_OK);
    tkui_edit_model_password(field->model, 0);
    CHECK(tkui_sdl_edit_control_refresh(field->control) == TKUI_OK);
    CHECK(tkui_sdl_edit_control_set_font(field->control, font) == TKUI_OK);
    CHECK(tkui_sdl_edit_control_prepare(
              field->control, &field->bounds, 4, 100, TKUI_TEXT_ALIGN_LEFT, 1) == TKUI_OK);
    CHECK(tkui_sdl_edit_control_set_placeholder(scene->fields[1].control, "Optional") == TKUI_OK);
    tkui_edit_view_destroy(reference_view);
}

/**
 * @brief Checks the actual change of the cart pattern and the stop of wakes by policy.
 * @param scene Borrowed scene with empty first editor prepared; not NULL.
 * @return Returns nothing; leaves the field unfocused and without composition.
 */
static void test_caret(editor_scene *scene)
{
    tkui_sdl_edit_control *control = scene->fields[0].control;
    uint32_t shown[160 * 96], hidden[160 * 96], reference[160 * 96];
    tkui_raster_surface surface = { 0 };
    const tkui_sdl_edit_colors colors = { { 0x172233u, 0xaacceeu, 0x0b1220u, 0x203040u },
                                          0x657080u };
    tkui_sdl_event event = { 0 };
    uint32_t delay;
    unsigned actions;
    int phase;
    surface.width = 160;
    surface.height = 96;
    surface.stride_pixels = 160;
    surface.clip.right = 160;
    surface.clip.bottom = 96;
    memset(shown, 255, sizeof(shown));
    memset(hidden, 255, sizeof(hidden));
    memset(reference, 255, sizeof(reference));
    CHECK(tkui_sdl_edit_control_focus(control, 1) == TKUI_OK);
    phase = tkui_sdl_edit_control_caret(control, 100, 500, 1, 1, &delay);
    CHECK(phase && delay == 500);
    surface.pixels = shown;
    CHECK(tkui_sdl_edit_control_draw(control, &surface, &colors, phase) == TKUI_OK);
    phase = tkui_sdl_edit_control_caret(control, 600, 500, 1, 1, &delay);
    CHECK(!phase && delay == 500);
    surface.pixels = hidden;
    CHECK(tkui_sdl_edit_control_draw(control, &surface, &colors, phase) == TKUI_OK);
    surface.pixels = reference;
    CHECK(tkui_sdl_edit_control_draw(control, &surface, &colors, 0) == TKUI_OK);
    CHECK(memcmp(hidden, reference, sizeof(hidden)) == 0);
    CHECK(memcmp(shown, hidden, sizeof(shown)) != 0);
    /* Resetting the same focus does not keep the cart in the visible phase. */
    CHECK(tkui_sdl_edit_control_focus(control, 1) == TKUI_OK);
    CHECK(!tkui_sdl_edit_control_caret(control, 601, 500, 1, 1, &delay) && delay == 499);
    event.window = scene->window;
    event.type = TKUI_SDL_EVENT_KEY_DOWN;
    event.key = TKUI_SDL_KEY_RIGHT;
    CHECK(tkui_sdl_edit_control_handle(control, &event, &actions) == TKUI_OK);
    CHECK(tkui_sdl_edit_control_caret(control, 602, 500, 1, 1, &delay) && delay == 500);
    CHECK(!tkui_sdl_edit_control_caret(control, 1102, 500, 1, 1, &delay));
    event.type = TKUI_SDL_EVENT_COMPOSITION;
    event.text = "e\xcc\x81";
    event.text_start = 2;
    event.text_length = 0;
    CHECK(tkui_sdl_edit_control_handle(control, &event, &actions) == TKUI_OK);
    CHECK(tkui_sdl_edit_control_caret(control, 1103, 500, 1, 1, &delay) && delay == 500);
    CHECK(!tkui_sdl_edit_control_caret(control, 1104, 500, 0, 1, &delay) && !delay);
    CHECK(tkui_sdl_edit_control_caret(control, 1105, 500, 1, 1, &delay) && delay == 500);
    CHECK(!tkui_sdl_edit_control_caret(control, 1106, 500, 1, 0, &delay) && !delay);
    CHECK(tkui_sdl_edit_control_caret(control, 1107, 0, 1, 1, &delay) && !delay);
    tkui_test_fail_allocations_after(0);
    CHECK(tkui_sdl_edit_control_caret(control, 9000, 0, 1, 1, &delay) && !delay);
    tkui_test_reset_allocations();
    CHECK(tkui_sdl_edit_control_focus(control, 0) == TKUI_OK);
    CHECK(!tkui_sdl_edit_control_caret(control, 9001, 500, 1, 1, &delay) && !delay);
}

/**
 * @brief Checks Enter, repeat, VALIDATING failure, retry and skip finish during IME.
 * @param scene A changeable scene with text ab and focus on first field; not NULL.
 * @return Returns nothing; restores focus/value and leaves pending unchecked.
 */
static void test_finish(editor_scene *scene)
{
    tkui_widget *field = &scene->fields[0];
    tkui_sdl_event event = { 0 };
    int validations = scene->validating[0], finished = scene->finished[0];
    event.type = TKUI_SDL_EVENT_KEY_DOWN;
    event.key = TKUI_SDL_KEY_ENTER;
    route(scene, &event);
    CHECK(scene->validating[0] == validations + 1 && scene->finished[0] == finished + 1);
    CHECK(scene->finish_reason[0] == TKUI_EDIT_FINISH_ENTER &&
          strcmp(scene->finished_text[0], "ab") == 0 && !field->state.edit.pending);
    event.repeat = 1;
    route(scene, &event);
    CHECK(scene->validating[0] == validations + 1 && scene->finished[0] == finished + 1);
    event.repeat = 0;
    scene->reject_validation = 1;
    route(scene, &event);
    CHECK(scene->finish_status[0] == TKUI_ERROR_VALIDATION && field->state.edit.pending);
    CHECK(scene->finished[0] == finished + 1);
    scene->reject_validation = 0;
    route(scene, &event);
    CHECK(scene->validating[0] == validations + 3 && scene->finished[0] == finished + 2);
    CHECK(scene->finish_status[0] == TKUI_OK && !field->state.edit.pending);
    event.type = TKUI_SDL_EVENT_COMPOSITION;
    event.text = "\xd0\x96";
    event.text_start = 0;
    event.text_length = 1;
    route(scene, &event);
    event.type = TKUI_SDL_EVENT_KEY_DOWN;
    route(scene, &event);
    CHECK(finish_field(scene, field, TKUI_EDIT_FINISH_ENTER) == TKUI_OK);
    CHECK(scene->validating[0] == validations + 3 && scene->finished[0] == finished + 2);
    event.key = TKUI_SDL_KEY_ESCAPE;
    route(scene, &event);
    event.key = TKUI_SDL_KEY_TAB;
    route(scene, &event);
    CHECK(scene->input.focused == scene->fields[1].state.id);
    CHECK(scene->finished[0] == finished + 2);
    CHECK(tkui_sdl_input_focus(&scene->input, field->state.id) == TKUI_SDL_OK);
    CHECK(strcmp(tkui_edit_model_text(field->model), "ab") == 0);
}

/**
 * @brief Checks composition, view failures, keyboard, Tab, read-only and drag in the tree.
 * @param scene Editable prepared scene; not NULL.
 * @param font Borrowing font from both editors; not NULL.
 * @return Returns nothing; the last action removes the first node from the callback.
 */
static void test_input(editor_scene *scene, tkui_text_font *font)
{
    tkui_sdl_event event = { 0 };
    tkui_widget *first = &scene->fields[0], *second = &scene->fields[1];
    uint32_t pixels[160 * 96], expected[160 * 96];
    tkui_edit_model *reference = NULL;
    tkui_edit_view *reference_view = NULL;
    tkui_text_caret composition_caret = { 2, TKUI_TEXT_DOWNSTREAM };
    tkui_raster_surface surface = { 0 };
    const tkui_sdl_edit_colors colors = { { 0x172233u, 0xaacceeu, 0x0b1220u, 0x203040u },
                                          0x657080u };
    tkui_sdl_size size;
    size_t index, anchor, caret;
    event.type = TKUI_SDL_EVENT_COMPOSITION;
    event.text = "\xd0\x96";
    event.text_start = 0;
    event.text_length = 1;
    route(scene, &event);
    CHECK(scene->changes[0] == 1 && strcmp(tkui_edit_model_text(first->model), "ab") == 0);
    surface.pixels = pixels;
    surface.width = 160;
    surface.height = 96;
    surface.stride_pixels = 160;
    surface.clip.right = 160;
    surface.clip.bottom = 96;
    surface.alpha = 0xff000000u;
    memset(pixels, 0x5a, sizeof(pixels));
    for (index = 0; index < 5; ++index)
    {
        size_t pixel;
        tkui_test_fail_allocations_after(index);
        CHECK(tkui_sdl_edit_control_draw(first->control, &surface, &colors, 1) ==
              TKUI_ERROR_MEMORY);
        tkui_test_reset_allocations();
        for (pixel = 0; pixel < 160 * 96; ++pixel)
        {
            CHECK(pixels[pixel] == 0x5a5a5a5au);
        }
    }
    CHECK(tkui_sdl_edit_control_draw(first->control, &surface, &colors, 1) == TKUI_OK);
    CHECK(tkui_edit_model_create(128, &reference) == TKUI_OK);
    if (reference)
    {
        /* The reference sets the expected string/target directly, without controller/session. */
        CHECK(tkui_edit_model_set(reference, "ab\xd0\x96") == TKUI_OK);
        CHECK(tkui_edit_model_select(reference, 2, 4) == TKUI_OK);
        CHECK(tkui_edit_view_create(reference, font, &reference_view) == TKUI_OK);
    }
    if (reference_view)
    {
        memset(expected, 0x5a, sizeof(expected));
        surface.pixels = expected;
        CHECK(tkui_edit_view_prepare(
                  reference_view, &first->bounds, 4, 100, TKUI_TEXT_ALIGN_LEFT, 1) == TKUI_OK);
        CHECK(tkui_edit_view_set_caret_override(reference_view, &composition_caret) == TKUI_OK);
        CHECK(tkui_edit_view_draw(reference_view, &surface, &colors.value, 3) == TKUI_OK);
        CHECK(tkui_edit_view_draw_preedit(reference_view, &surface, 2, 4, 1, colors.value.text) ==
              TKUI_OK);
        CHECK(memcmp(pixels, expected, sizeof(pixels)) == 0);
        surface.pixels = pixels;
    }
    tkui_edit_view_destroy(reference_view);
    tkui_edit_model_destroy(reference);
    tkui_test_fail_allocations_after(0);
    CHECK(tkui_sdl_edit_control_draw(first->control, &surface, &colors, 1) == TKUI_OK);
    tkui_test_reset_allocations();
    CHECK(tkui_sdl_window_size(scene->window, &size) == TKUI_SDL_OK);
    event.type = TKUI_SDL_EVENT_POINTER_DOWN;
    event.button = TKUI_SDL_BUTTON_LEFT;
    event.x = 10.0f * size.width / size.pixel_width;
    event.y = 20.0f * size.height / size.pixel_height;
    route(scene, &event);
    CHECK(scene->input.captured == first->state.id);
    {
        int start, length;
        CHECK(
            !*tkui_sdl_edit_preedit(tkui_sdl_edit_control_editor(first->control), &start, &length));
    }
    event.type = TKUI_SDL_EVENT_POINTER_UP;
    route(scene, &event);
    CHECK(tkui_edit_model_select(first->model, 2, 2) == TKUI_OK);
    CHECK(tkui_sdl_edit_control_refresh(first->control) == TKUI_OK);
    event.type = TKUI_SDL_EVENT_COMPOSITION;
    route(scene, &event);
    event.type = TKUI_SDL_EVENT_KEY_DOWN;
    event.key = TKUI_SDL_KEY_ESCAPE;
    route(scene, &event);
    event.key = TKUI_SDL_KEY_LEFT;
    event.modifiers = TKUI_SDL_MOD_SHIFT;
    route(scene, &event);
    CHECK(tkui_edit_model_selection(first->model, &anchor, &caret) == TKUI_OK && anchor == 2 &&
          caret == 1);
    event.key = TKUI_SDL_KEY_DELETE;
    event.modifiers = 0;
    route(scene, &event);
    CHECK(strcmp(tkui_edit_model_text(first->model), "a") == 0 && scene->changes[0] == 2);
    event.key = TKUI_SDL_KEY_TAB;
    route(scene, &event);
    CHECK(scene->input.focused == second->state.id);
    CHECK(scene->finish_reason[0] == TKUI_EDIT_FINISH_FOCUS_LOST &&
          strcmp(scene->finished_text[0], "a") == 0);
    event.type = TKUI_SDL_EVENT_TEXT;
    event.text = "second";
    route(scene, &event);
    CHECK(strcmp(tkui_edit_model_text(second->model), "second") == 0 && scene->changes[1] == 1);
    tkui_edit_model_read_only(second->model, 1);
    CHECK(tkui_sdl_edit_control_refresh(second->control) == TKUI_OK);
    event.text = "ignored";
    route(scene, &event);
    CHECK(strcmp(tkui_edit_model_text(second->model), "second") == 0);
    event.type = TKUI_SDL_EVENT_KEY_DOWN;
    event.key = TKUI_SDL_KEY_ENTER;
    route(scene, &event);
    CHECK(!scene->validating[1] && !scene->finished[1]);
    CHECK(tkui_sdl_window_size(scene->window, &size) == TKUI_SDL_OK);
    event.type = TKUI_SDL_EVENT_POINTER_DOWN;
    event.button = TKUI_SDL_BUTTON_LEFT;
    event.x = 10.0f * size.width / size.pixel_width;
    event.y = 20.0f * size.height / size.pixel_height;
    route(scene, &event);
    CHECK(scene->input.focused == first->state.id && scene->input.captured == first->state.id);
    event.type = TKUI_SDL_EVENT_POINTER_MOVE;
    event.buttons = TKUI_SDL_BUTTON_LEFT;
    event.x = 140.0f * size.width / size.pixel_width;
    route(scene, &event);
    event.type = TKUI_SDL_EVENT_POINTER_UP;
    event.buttons = 0;
    route(scene, &event);
    CHECK(!scene->input.captured);
    CHECK(tkui_edit_model_selection(first->model, &anchor, &caret) == TKUI_OK && anchor == 0 &&
          caret == 1);
    /* The deletion from CHANGE is done after the command; the memory is kept until the end of the router dispatch. */
    scene->delete_on_change = 1;
    event.type = TKUI_SDL_EVENT_TEXT;
    event.text = "z";
    route(scene, &event);
    CHECK(first->state.dead && scene->changes[0] == 3);
    CHECK(tkui_sdl_input_refresh(&scene->input) == TKUI_SDL_OK);
    CHECK(tkui_sdl_edit_control_destroy(first->control) == TKUI_OK);
    first->control = NULL;
}

/**
 * @brief Creates two editors of the actual SDL window and checks input/resources without system EDIT.
 * @return 0 on success, otherwise 1; window is destroyed after detach and controllers.
 */
int main(void)
{
    editor_scene scene = { 0 };
    tkui_text_font *font = NULL;
    SDL_Window *native = NULL;
    SDL_Window **windows;
    tkui_sdl_event event = { 0 };
    size_t baseline = tkui_test_live_allocations();
    int count, index, preset, mode;
#ifdef _WIN32
    const char *font_path = "C:/Windows/Fonts/segoeui.ttf";
#else
    const char *font_path = "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf";
#endif
    SDL_SetMainReady();
    CHECK(tkui_sdl_initialize() == TKUI_SDL_OK);
    CHECK(tkui_sdl_window_create("Composed SDL editors", 160, 96, 0, &scene.window) == TKUI_SDL_OK);
    windows = SDL_GetWindows(&count);
    if (windows && count == 1)
    {
        native = windows[0];
    }
    SDL_free(windows);
    CHECK(native != NULL);
    CHECK(tkui_text_font_open(font_path, 21, &font) == TKUI_TEXT_OK);
    scene.tree.read = read_tree;
    scene.tree.write = write_tree;
    tkui_widget_state_init(&scene.root.state, NULL, NULL, TKUI_WINDOW, 1);
    scene.root.bounds.right = 160;
    scene.root.bounds.bottom = 96;
    for (index = 0; index < 2 && font && scene.window; ++index)
    {
        tkui_widget *field = &scene.fields[index];
        tkui_widget_state_init(
            &field->state, NULL, NULL, TKUI_EDIT_LINE, (tkui_widget_id)index + 2);
        field->bounds.left = 7;
        field->bounds.right = 153;
        field->bounds.top = 7 + index * 44;
        field->bounds.bottom = field->bounds.top + 38;
        scene.bindings[index].handler_utf8 = changed;
        scene.bindings[index].context = &scene;
        tkui_text_validation_rules_init(&scene.rules[index]);
        field->state.binding = &scene.bindings[index];
        CHECK(tkui_core_tree_append(&scene.tree, &scene.root, field));
        CHECK(tkui_edit_model_create(128, &field->model) == TKUI_OK);
        {
            size_t attempt, live = tkui_test_live_allocations();
            for (attempt = 0; attempt < 4; ++attempt)
            {
                tkui_test_fail_allocations_after(attempt);
                CHECK(tkui_sdl_edit_control_create(
                          scene.window, field->model, font, &field->control) == TKUI_ERROR_MEMORY &&
                      !field->control);
                tkui_test_reset_allocations();
                CHECK(tkui_test_live_allocations() == live);
            }
        }
        CHECK(tkui_sdl_edit_control_create(scene.window, field->model, font, &field->control) ==
              TKUI_OK);
        CHECK(tkui_sdl_edit_control_prepare(
                  field->control, &field->bounds, 4, 100, TKUI_TEXT_ALIGN_LEFT, 1) == TKUI_OK);
    }
    if (scene.fields[0].control && scene.fields[1].control && native)
    {
        test_caret(&scene);
        test_placeholder(&scene, font);
        CHECK(tkui_sdl_input_initialize(&scene.input,
                                        scene.window,
                                        &scene.root,
                                        &scene.tree,
                                        read_target,
                                        notify,
                                        &scene,
                                        &scene.app.dispatch_depth) == TKUI_SDL_OK);
        event.type = TKUI_SDL_EVENT_SHOWN;
        route(&scene, &event);
        event.type = TKUI_SDL_EVENT_FOCUS_GAINED;
        route(&scene, &event);
        CHECK(tkui_sdl_input_focus(&scene.input, 2) == TKUI_SDL_OK);
        test_placeholder(&scene, font);
        scene.rules[0].required = 1;
        event.type = TKUI_SDL_EVENT_KEY_DOWN;
        event.key = TKUI_SDL_KEY_ENTER;
        route(&scene, &event);
        CHECK(scene.finish_status[0] == TKUI_ERROR_VALIDATION &&
              scene.rule_error[0] == TKUI_TEXT_VALIDATION_ERROR_REQUIRED && !scene.finished[0]);
        queue_text(&scene, native);
        test_finish(&scene);
        CHECK(tkui_sdl_canvas_create(scene.window, &scene.canvas) == TKUI_SDL_OK);
        for (preset = 0; preset < TKUI_THEME_PRESET_COUNT; ++preset)
        {
            for (mode = TKUI_THEME_MODE_LIGHT; mode <= TKUI_THEME_MODE_DARK; ++mode)
            {
                CHECK(tkui_theme_resolve_preset(&scene.app.theme, preset, mode, 0) == TKUI_OK);
                CHECK(tkui_sdl_canvas_invalidate(scene.canvas, NULL) == TKUI_SDL_OK);
                CHECK(tkui_sdl_canvas_render(
                          scene.canvas, scene.app.theme.background, draw, &scene) == TKUI_SDL_OK);
            }
        }
        test_input(&scene, font);
        tkui_sdl_input_detach(&scene.input);
    }
    CHECK(tkui_sdl_canvas_destroy(scene.canvas) == TKUI_SDL_OK);
    for (index = 0; index < 2; ++index)
    {
        CHECK(tkui_sdl_edit_control_destroy(scene.fields[index].control) == TKUI_OK);
        tkui_edit_model_destroy(scene.fields[index].model);
    }
    tkui_text_font_destroy(font);
    CHECK(tkui_test_live_allocations() == baseline);
    CHECK(tkui_sdl_window_destroy(scene.window) == TKUI_SDL_OK);
    CHECK(tkui_sdl_shutdown() == TKUI_SDL_OK);
    return failures ? 1 : 0;
}
