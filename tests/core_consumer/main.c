/**
 * @file main.c
 * @brief Checks the headers and linking of all modules of the installed kernel in C99 without display.
 */
#include <tactik/core/tkui_image_decode.h>
#include <tactik/version.h>
#include <tactik/core/tkui_gif_clock.h>
#include <tactik/core/tkui_number_model.h>
#include <tactik/core/tkui_list_model.h>
#include <tactik/core/tkui_list_selection.h>
#include <tactik/core/tkui_sort.h>
#include <tactik/core/tkui_list_sort.h>
#include <tactik/core/tkui_list_layout.h>
#include <tactik/core/tkui_number_text.h>
#include <tactik/core/tkui_number_layout.h>
#include <tactik/core/tkui_number_edit.h>
#include <tactik/core/tkui_layout.h>
#include <tactik/core/tkui_lifetime.h>
#include <tactik/core/tkui_motion.h>
#include <tactik/core/tkui_theme.h>
#include <tactik/core/tkui_menu_visual.h>
#include <tactik/core/tkui_tree.h>
#include <tactik/core/tkui_events.h>
#include <tactik/core/tkui_focus.h>
#include <tactik/core/tkui_widget_state.h>
#include <tactik/core/tkui_hit.h>
#include <tactik/core/tkui_press.h>
#include <tactik/core/tkui_choice.h>
#include <tactik/core/tkui_raster.h>
#include <tactik/core/tkui_raster_marks.h>
#include <tactik/core/tkui_raster_image.h>
#include <tactik/core/tkui_grapheme.h>
#include <tactik/core/tkui_word.h>
#include <tactik/core/tkui_line_break.h>
#include <tactik/core/tkui_edit_model.h>
#include <tactik/core/tkui_validation.h>
#include <tactik/core/tkui_field_edit.h>
#include <tactik/core/tkui_app_state.h>
#include <tactik/core/tkui_app_loop.h>
#include <tactik/core/tkui_system.h>
#include <tactik/core/tkui_caret.h>
#include <tactik/tkui_unicode.h>
#include <tactik/core/tkui_label_model.h>
#include <tactik/core/tkui_theme_utf8.h>
#include <tactik/core/tkui_button_visual.h>
#include <tactik/core/tkui_file.h>
#include <tactik/core/tkui_button_content.h>
#include <stdio.h>
#include <string.h>
#include <tactik/core/tkui_menu_utf8.h>
#include <tactik/core/tkui_menu_layout.h>
#include <tactik/core/tkui_menu_search.h>
#include <tactik/core/tkui_progress_visual.h>
#include <tactik/core/tkui_spinner_visual.h>
#include <tactik/core/tkui_raster_arc.h>
#include <tactik/core/tkui_slider_model.h>
#include <tactik/core/tkui_slider_visual.h>
#include <tactik/core/tkui_slider_input.h>
#include <tactik/core/tkui_combo_search.h>
#include <tactik/core/tkui_list_source_state.h>
#include "tree_consumer.h"
#include "event_consumer.h"

/**
 * @brief Returns a unique caption to validate the established common lookup.
 * @param context Borrowed strict UTF-8, not NULL.
 * @param index Let only zero be used; other indices return NULL.
 * @return Borrowed caption without transfer of ownership or NULL.
 */
static const char *prefix_text(const void *context, int index)
{
    return index == 0 ? (const char *)context : NULL;
}

/**
 * @brief Checks the installed UTF-8 model, word segment and CRLF literal copy.
 * @return 1 if C99 header, linking and source bytes are correct, otherwise 0; no leaks.
 */
static int check_label_model(void)
{
    tkui_label_model *model = NULL;
    char text[8];
    size_t first, last;
    int valid;
    if (tkui_label_model_create("A\r\n\xd0\x96", &model) != TKUI_OK)
    {
        return 0;
    }
    if (tkui_label_model_word_range(model, 3, &first, &last) != TKUI_OK || first != 3 || last != 5)
    {
        tkui_label_model_destroy(model);
        return 0;
    }
    valid = tkui_label_model_revision(model) != 0 &&
            tkui_label_model_select(model, 5, 1) == TKUI_OK &&
            tkui_label_model_selected_text(model, text, sizeof(text)) == 5 && text[0] == '\r' &&
            text[1] == '\n' && (unsigned char)text[2] == 0xd0 && (unsigned char)text[3] == 0x96 &&
            text[4] == 0;
    tkui_label_model_destroy(model);
    return valid;
}

/**
 * @brief Receives UTF-8 event directly from the installed kernel.
 * @param event Borrowed modifiable event; not NULL.
 * @param context The borrowed counter address is int; not NULL.
 * @return Returns nothing; increases the counter and cancels the check.
 */
static void receive_utf8(tkui_event_utf8 *event, void *context)
{
    ++*(int *)context;
    event->cancel = 1;
}

/** @brief Minimum Queue Context: The record is processed exactly once. */
typedef struct consumer_lifetime
{
    int pending, disposed, depth, collecting;
} consumer_lifetime;

/** @brief The borrowed recipient state and the active delivery counter of the event. */
typedef struct consumer_input
{
    tkui_widget_state *state;
    int *depth;
    int calls;
} consumer_input;

/**
 * @brief Applies the test event value only under the protection of the general dispatch_depth.
 * @param event The TKUI_CLICK event is modifiable; not NULL, borrowed until returned.
 * @param context Borrowed consumer_input with state/depth valid; not NULL.
 * @return Returns nothing; writes value, counts the call, and sets cancel.
 */
static void receive_input(tkui_event *event, void *context)
{
    consumer_input *input = (consumer_input *)context;
    if (*input->depth == 1 && event->type == TKUI_CLICK)
    {
        input->state->value = event->value;
        ++input->calls;
        event->cancel = 1;
    }
}

/**
 * @brief Checks the state, focus, pointer geometry, pressing and delivery of the installed core.
 * @return 1 if the path from the coordinates to the event is correct; otherwise 0.
 */
static int check_input_modules(void)
{
    tkui_widget_state state;
    tkui_core_tree_state snapshot;
    tkui_core_focus_state focus;
    const tkui_core_rect bounds = { 20, 10, 40, 30 };
    tkui_event event = { 0 };
    int depth = 0;
    int32_t pixel_x = 0, pixel_y = 0;
    unsigned actions;
    consumer_input input = { &state, &depth, 0 };
    const tkui_binding binding = { receive_input, NULL, &input, NULL, NULL };
    tkui_widget_state_init(&state, NULL, NULL, TKUI_BUTTON, 99);
    /* The installed C99 ABI contains the only defaults of the future SDL Slider. */
    if (state.slider.single_step != 1 || state.slider.page_step != 10 || !state.slider.tracking)
    {
        return 0;
    }
    tkui_widget_state_read_tree(&state, &snapshot);
    focus.policy = TKUI_FOCUS_NONE;
    focus.alive = snapshot.alive;
    focus.enabled = snapshot.enabled;
    focus.visible = snapshot.visible;
    focus.focusable = 1;
    focus.tab_stop = 1;
    if (snapshot.id != 99 || !tkui_core_focus_allowed(&focus, TKUI_CORE_FOCUS_PROGRAMMATIC) ||
        tkui_core_focus_allowed(&focus, TKUI_CORE_FOCUS_TAB))
    {
        return 0;
    }
    /* The window coordinates are converted to the physical grid before the hit and click check. */
    if (!tkui_core_point_to_pixels(12.75f, 8.5f, 100, 50, 200, 100, &pixel_x, &pixel_y) ||
        pixel_x != 25 || pixel_y != 17 || !tkui_core_rect_contains(&bounds, pixel_x, pixel_y))
    {
        return 0;
    }
    actions = tkui_press_pointer_down(&state, 1);
    if (!(actions & TKUI_PRESS_CAPTURE) || !state.pressed)
    {
        return 0;
    }
    actions =
        tkui_press_pointer_up(&state, 1, tkui_core_rect_contains(&bounds, pixel_x, pixel_y), 1);
    if (!(actions & TKUI_PRESS_ACTIVATE) || !(actions & TKUI_PRESS_RELEASE) || state.pressed)
    {
        return 0;
    }
    event.type = TKUI_CLICK;
    event.value = 17;
    return tkui_events_dispatch(&depth, &binding, &event) && !depth && input.calls == 1 &&
           state.value == 17 && event.cancel == 1;
}

/**
 * @brief Checks the model of the mark, shape, outline and image from the installed C99 package.
 * @return 1 if link and result are correct; otherwise 0. Windows and SDL are not required.
 */
static int check_choice_raster_modules(void)
{
    tkui_widget_state state;
    uint32_t pixels[25];
    const tkui_core_rect shape = { 1, 1, 4, 4 };
    const uint32_t source_pixel = 0xff708090u;
    const tkui_raster_image image = { &source_pixel, 1, 1, 1 };
    tkui_raster_surface surface = { pixels, 5, 5, 5, { 0, 0, 5, 5 }, 0xff000000u };
    tkui_widget_state_init(&state, NULL, NULL, TKUI_CHECKBOX, 1);
    if (!tkui_core_choice_set_three_state(&state, 1) ||
        !tkui_core_choice_set_state(&state, TKUI_CHECKED) || !tkui_core_choice_advance(&state) ||
        state.checked != TKUI_INDETERMINATE || !tkui_raster_fill(&surface, 0x102030u) ||
        !tkui_raster_box(&surface, &shape, 0x304050u, 0x506070u, 1))
    {
        return 0;
    }
    if (pixels[0] != 0xff102030u || pixels[12] != 0xff304050u)
    {
        return 0;
    }
    return tkui_raster_outline(&surface, &shape, 1, 0, 0x204060u) && pixels[6] == 0xff204060u &&
           pixels[12] == 0xff304050u &&
           tkui_raster_image_draw(&surface, &image, &shape, NULL, 0, 1, 0) &&
           pixels[12] == source_pixel && pixels[0] == 0xff102030u;
}

/**
 * @brief Reads the single state of a simple user backend.
 * @param node Borrowed tkui_core_tree_state; not NULL.
 * @param state Required photo receiver.
 * @param context Not used; assume NULL.
 * @return Returns nothing; the tree is not changed.
 */
static void read_node(const void *node, tkui_core_tree_state *state, void *context)
{
    (void)context;
    *state = *(const tkui_core_tree_state *)node;
}

/**
 * @brief Writes simple backend connections without dependency on platform descriptors.
 * @param node Variable tkui_core_tree_state; not NULL.
 * @param links A mandatory borrowed set of links.
 * @param context Not used; assume NULL.
 * @return Returns nothing; the remaining node fields are preserved.
 */
static void write_links(void *node, const tkui_core_tree_links *links, void *context)
{
    (void)context;
    ((tkui_core_tree_state *)node)->links = *links;
}

/**
 * @brief An empty queue of nodes.
 * @param owner Not used; assume NULL.
 * @return NULL, because the user only checks the handler queue.
 */
static void *take_none(void *owner)
{
    (void)owner;
    return NULL;
}

/**
 * @brief Extracts a single record before calling its processing.
 * @param owner Valid consumer_lifetime; not NULL, borrowed.
 * @return owner as a test record or NULL after it is retrieved.
 */
static void *take_once(void *owner)
{
    consumer_lifetime *state = (consumer_lifetime *)owner;
    if (!state->pending)
    {
        return NULL;
    }
    state->pending = 0;
    return owner;
}

/**
 * @brief Considers the execution of callback under the protection of the common dispatching counter.
 * @param owner Valid consumer_lifetime; not NULL.
 * @param item The extracted test record matches owner; ownership of the memory is not passed.
 * @return Returns nothing; increases disposed if the kernel is in a correct state.
 */
static void dispose_once(void *owner, void *item)
{
    consumer_lifetime *state = (consumer_lifetime *)owner;
    if (item == owner && state->depth == 1 && state->collecting)
    {
        ++state->disposed;
    }
}

/**
 * @brief Reports the existence of a single queue record.
 * @param owner Valid consumer_lifetime; not NULL, borrowed.
 * @return Non-zero pending until record retrieval, then zero.
 */
static int has_pending(void *owner)
{
    return ((consumer_lifetime *)owner)->pending;
}

/**
 * @brief Groups the source indices by evenness to check the established stable sorting.
 * @param context Not used, NULL allowed.
 * @param left First reference index 0..3.
 * @param right Second reference index 0..3.
 * @param result The required output of the evenness comparison.
 * @return OK; the callback does not change the model or allocate memory.
 */
static tkui_status compare_parity(void *context, int left, int right, int *result)
{
    (void)context;
    *result = left % 2 - right % 2;
    return TKUI_OK;
}

/**
 * @brief Checks the installed version, core models, selection, sorting and TreeView projection.
 * @return 0 on success; 1 also indicates a version or constraint/button view error; 1..7 are themes,
 * layout, tree, lifetime, motion, Unicode, or decoder errors respectively; 8 indicates a state,
 * focus, pointer, or event error; 9 is a mark model or CPU rendering error.
 */
int main(void)
{
    const char text[] = "\xd0\x96\xf0\x9f\x98\x80";
    tkui_theme theme;
    tkui_layout_axis_state axis;
    tkui_core_tree_state root = { 0 }, child = { 0 };
    const tkui_core_tree tree = { read_node, write_links, NULL };
    const tkui_lifetime_ops operations = {
        take_none, dispose_once, take_once, dispose_once, has_pending
    };
    consumer_lifetime lifetime = { 1, 0, 0, 0 };
    tkui_motion_channel motion = { 0 };
    uint16_t wide[8];
    wchar_t platform_wide[8];
    char buffer[sizeof(text)];
    uint32_t *pixels = NULL;
    tkui_decoded_gif *gif = NULL;
    int first, second, offset, width = 7, height = 9;
    size_t boundaries[3];

    if (TKUI_VERSION_MAJOR != TACTIK_EXPECTED_MAJOR ||
        TKUI_VERSION_MINOR != TACTIK_EXPECTED_MINOR ||
        TKUI_VERSION_PATCH != TACTIK_EXPECTED_PATCH ||
        strcmp(TKUI_VERSION_STRING, TACTIK_EXPECTED_VERSION) != 0 ||
        strcmp(TKUI_VERSION_TAG, "v" TACTIK_EXPECTED_VERSION) != 0)
    {
        return 1;
    }

    /* The installed color renderer is available in C99 without a window and text stack. */
    {
        tkui_theme button_theme;
        tkui_style style = { 0 };
        tkui_button_appearance appearance = { 0 };
        tkui_color fill;
        if (tkui_theme_resolve_preset(&button_theme, TKUI_THEME_GOLD, TKUI_THEME_MODE_LIGHT, 0) !=
            TKUI_OK)
        {
            return 1;
        }
        appearance.theme = &button_theme;
        appearance.style = &style;
        appearance.background = button_theme.background;
        appearance.parent_background = button_theme.background;
        appearance.enabled = 1;
        fill = tkui_core_button_fill(&appearance, 0, 0);
        if (fill != button_theme.accent ||
            tkui_color_contrast(tkui_core_button_text(&appearance, fill), fill) < 4.5 ||
            (tkui_core_button_border(&appearance, fill) & 0xff000000u) ||
            tkui_color_contrast(tkui_core_hyperlink_text(&appearance, 128, 128),
                                button_theme.background) < 4.5 ||
            tkui_core_hyperlink_border(&appearance) != button_theme.background)
        {
            return 1;
        }
    }

    /* The new restrictions are available from the installed library with the usual C99 linking. */
    {
        tkui_window_limits limits = { 100, 80, 300, 0 };
        if (!tkui_core_button_is_kind(TKUI_BUTTON) || !tkui_core_window_limits_valid(&limits) ||
            tkui_core_window_limit(500, limits.min_width, limits.max_width) != 300)
        {
            return 1;
        }
    }

    /* Installed app/caret modules are available without the platform runtime. */
    {
        tkui_app_state app_state = { 0 };
        tkui_caret_clock caret = { 0 };
        uint32_t delay;
        tkui_system_preferences preferences;
        tkui_system_preferences_init(&preferences);
        if (!tkui_app_loop_quit(&app_state, 7, 1) || app_state.exit_code != 7 ||
            !tkui_caret_sample(&caret, 0, 1, tkui_system_caret_interval(&preferences), 0, &delay) ||
            delay != 500)
        {
            return 1;
        }
    }

    if (tkui_grapheme_boundaries(text, sizeof(text) - 1, boundaries, 3) != 3 ||
        tkui_grapheme_next(boundaries, 3, 0) != 2 ||
        tkui_grapheme_previous(boundaries, 3, 6) != 2 ||
        !tkui_unicode_is_default_ignorable(0x200d) || tkui_unicode_is_default_ignorable(0x600))
    {
        return 1;
    }

    /* Fixed word boundaries preserve the apostrophe inside the word without locale/dictionary. */
    if (tkui_word_boundaries("can't", 5, boundaries, 3) != 2 || boundaries[0] != 0 ||
        boundaries[1] != 5)
    {
        return 1;
    }

    /* The installed UAX #14 API returns the end of non-empty text as a mandatory break. */
    {
        tkui_line_break boundary;
        size_t required;
        if (tkui_line_breaks("AA", 2, &boundary, 1, &required) != TKUI_OK || required != 1 ||
            boundary.byte_offset != 2 || boundary.kind != TKUI_LINE_BREAK_MANDATORY)
        {
            return 1;
        }
    }

    if (tkui_theme_resolve_preset(&theme, TKUI_THEME_BLUE, TKUI_THEME_MODE_DARK, 0) != TKUI_OK ||
        !tkui_core_theme_valid(&theme) || tkui_color_contrast(theme.background, theme.text) < 4.5)
    {
        return 1;
    }
    tkui_layout_axis_reset(&axis);
    tkui_layout_axis_add(&axis, 10, 1, 1);
    tkui_layout_axis_add(&axis, 20, 1, 1);
    tkui_layout_axis_begin(&axis, 52, 2, 0);
    first = tkui_layout_axis_next(&axis, 10, 1, 1, &offset);
    second = tkui_layout_axis_next(&axis, 20, 1, 1, &offset);
    if (first != 20 || second != 30 || offset != 22)
    {
        return 2;
    }
    root.alive = child.alive = 1;
    child.id = 42;
    if (!tkui_core_tree_append(&tree, &root, &child) ||
        tkui_core_tree_find(&tree, &root, 42) != &child ||
        !tkui_core_tree_detach(&tree, &child, 0) || root.links.first_child)
    {
        return 3;
    }
    tkui_lifetime_collect(&lifetime, &lifetime.depth, &lifetime.collecting, &operations);
    if (lifetime.disposed != 1 || lifetime.pending || lifetime.depth || lifetime.collecting)
    {
        return 4;
    }
    if (!tkui_motion_retarget(&motion, 255, TKUI_HOVER_DURATION_MS, 0) ||
        tkui_motion_sample(&motion, TKUI_HOVER_DURATION_MS) != 255)
    {
        return 5;
    }
    if (!tkui_utf8_validate(text) || tkui_utf8_to_utf16(text, wide, 8) != 4 ||
        tkui_utf16_to_utf8(wide, buffer, sizeof(buffer)) != sizeof(text) ||
        strcmp(buffer, text) != 0)
    {
        return 6;
    }
    /* wchar_t is platform-dependent, but the installed C99 ABI preserves the original UTF-8 bytes. */
    if (tkui_utf8_to_wide(text, platform_wide, 8) != (sizeof(wchar_t) == 2 ? 4u : 3u) ||
        tkui_wide_to_utf8(platform_wide, buffer, sizeof(buffer)) != sizeof(text) ||
        strcmp(buffer, text) != 0)
    {
        return 6;
    }
    if (tkui_decode_image_memory(NULL, 0, &pixels, &width, &height) != TKUI_ERROR_ARGUMENT ||
        pixels || width != 7 || height != 9 ||
        tkui_decode_gif_memory(NULL, 0, &gif) != TKUI_ERROR_ARGUMENT || gif)
    {
        return 7;
    }
    tkui_decoded_gif_destroy(gif);
    if (!check_input_modules())
    {
        return 8;
    }
    if (!check_choice_raster_modules())
    {
        return 9;
    }
    {
        /* The installed package provides the model and rules without the SDL/text stack. */
        tkui_edit_model *model = NULL;
        tkui_text_validation_rules rules;
        tkui_text_validation_error error;
        tkui_field_edit_state edit = { 0 };
        int started;
        int valid;
        if (tkui_field_edit_begin(&edit, TKUI_EDIT_FINISH_ENTER, 0, 1, 1, &started) != TKUI_OK ||
            !started)
        {
            return 10;
        }
        tkui_field_edit_end(&edit, TKUI_ERROR_VALIDATION);
        if (!edit.pending || edit.finishing)
        {
            return 10;
        }
        tkui_text_validation_rules_init(&rules);
        rules.kind = TKUI_TEXT_VALIDATION_INTEGER;
        if (tkui_edit_model_create(32, &model) != TKUI_OK)
        {
            return 10;
        }
        tkui_edit_model_password(model, 1);
        valid = tkui_edit_model_set(model, "2147483647") == TKUI_OK &&
                tkui_edit_model_is_password(model) &&
                tkui_core_validate_utf8(tkui_edit_model_text(model), &rules, &error) == TKUI_OK &&
                error == TKUI_TEXT_VALIDATION_ERROR_NONE;
        tkui_edit_model_destroy(model);
        if (!valid)
        {
            return 10;
        }
    }
    {
        /* The UTF-8 record and its queue are available without the Windows event adapter. */
        tkui_binding *binding = NULL, *retired = NULL;
        tkui_event_utf8 event = { 0 };
        int depth = 0, calls = 0, valid;
        event.text = "\xd0\x96\xf0\x9f\x9a\x80";
        if (tkui_events_replace_utf8(&binding, &retired, receive_utf8, &calls, NULL) != TKUI_OK)
        {
            return 11;
        }
        valid = tkui_events_dispatch_utf8(&depth, binding, &event) && !depth && calls == 1 &&
                event.cancel;
        tkui_events_replace_utf8(&binding, &retired, NULL, NULL, NULL);
        tkui_events_dispose(tkui_events_take_retired(&retired));
        if (!valid)
        {
            return 11;
        }
    }
    {
        /* The installed package binds the UTF-8 theme without GUI and dependence on the size of wchar_t. */
        tkui_theme_utf8 utf8;
        tkui_theme converted;
        tkui_theme_light_utf8(&utf8);
        if (tkui_core_theme_from_utf8(&utf8, &converted) != TKUI_OK ||
            tkui_core_theme_to_utf8(&converted, &utf8) != TKUI_OK)
        {
            return 13;
        }
    }
    if (!check_label_model() || !check_installed_event_snapshot())
    {
        return 12;
    }
    {
        /* Both CRT signatures are exported by the installed core with the normal C ABI. */
        unsigned char *data = NULL;
        size_t bytes = 23;
        if (tkui_core_read_file_utf8(NULL, 10, &data, &bytes) != TKUI_ERROR_ARGUMENT ||
            tkui_core_read_file_wide(NULL, 10, &data, &bytes) != TKUI_ERROR_ARGUMENT || data ||
            bytes != 23)
        {
            return 1;
        }
        /* The new DIB API is exported by the installed kernel without the SDK and saves the output. */
        if (tkui_image_wrap_dib(NULL, 0, &data, &bytes) != TKUI_ERROR_ARGUMENT || data)
        {
            return 1;
        }
        {
            /* The installed menu model does not need the platform API and the string allocator. */
            tkui_menu_model menu;
            tkui_menu_item source = tkui_menu_item_default(), copy;
            tkui_menu_command command = { 0 };
            int item_id = -1;
            tkui_core_menu_model_init(&menu);
            if (tkui_core_menu_has_item(&menu, 0) || tkui_core_menu_next(&menu, -1, -1, 1) != -1)
            {
                return 1;
            }
            if (tkui_core_menu_item_copy(&source, &copy) != TKUI_OK)
            {
                return 1;
            }
            if (tkui_core_menu_append_owned(&menu, -1, &copy, &item_id) != TKUI_OK)
            {
                tkui_core_menu_item_dispose(&copy);
                tkui_core_menu_model_dispose(&menu);
                return 1;
            }
            if (tkui_core_menu_command_prepare(&menu, item_id, &command) != TKUI_OK ||
                tkui_core_menu_command_apply(&menu, item_id) != TKUI_OK)
            {
                tkui_core_menu_command_dispose(&command);
                tkui_core_menu_model_dispose(&menu);
                return 1;
            }
            if (item_id != 0 || tkui_core_menu_remove(&menu, item_id) != TKUI_OK ||
                menu.next_item_id != 1)
            {
                tkui_core_menu_command_dispose(&command);
                tkui_core_menu_model_dispose(&menu);
                return 1;
            }
            tkui_core_menu_command_dispose(&command);
            tkui_core_menu_model_dispose(&menu);
            {
                /* The installed UTF-8 snapshot lives after the wchar_t source is released. */
                tkui_menu_item_utf8 utf8 = tkui_menu_item_default_utf8();
                tkui_menu_item wide;
                tkui_menu_item_snapshot_utf8 snapshot = { 0 };
                utf8.text = "A\xd0\x96";
                if (tkui_core_menu_item_from_utf8(&utf8, &wide) != TKUI_OK)
                {
                    return 1;
                }
                if (tkui_core_menu_item_to_utf8(&wide, &snapshot) != TKUI_OK)
                {
                    tkui_core_menu_item_dispose(&wide);
                    return 1;
                }
                tkui_core_menu_item_dispose(&wide);
                if (!snapshot.item.text || strcmp(snapshot.item.text, utf8.text))
                {
                    tkui_menu_item_snapshot_clear_utf8(&snapshot);
                    return 1;
                }
                tkui_menu_item_snapshot_clear_utf8(&snapshot);
            }
        }
    }
    {
        /* The group geometry is available without a renderer, font, and separate window dependency. */
        tkui_button_content_input input = { 0 };
        tkui_button_content_placement result;
        if (!tkui_core_button_content_layout(&input, &result) || result.clip.right)
        {
            return 1;
        }
    }
    {
        /* The popup geometry is exported without font and does not require GUI connection. */
        tkui_menu_metrics_input input = { 0 };
        tkui_menu_metrics metrics;
        int top = -1;
        input.font_height = 16;
        if (!tkui_core_menu_metrics_begin(&input, &metrics) ||
            !tkui_core_menu_metrics_add(&metrics, TKUI_MENU_COMMAND, 32, 0, 0, &top) ||
            !tkui_core_menu_metrics_finish(&metrics) || metrics.width != 48 ||
            metrics.height != 16 || top != 0)
        {
            return 1;
        }
    }
    {
        /* The installed menu palette does not require SDL and retains the available contrast. */
        tkui_style style = { 0 };
        tkui_menu_colors colors = tkui_core_menu_colors(&theme, &style, 0, 1, 1, 1, 128, 85);
        if (tkui_color_contrast(colors.text, colors.fill) < 4.5)
        {
            return 1;
        }
    }
    /* The installed search menu uses Unicode without system locale. */
    if (!tkui_core_menu_character_matches(L"&\x0416", 0x0436) ||
        tkui_core_menu_find_character(NULL, -1, -1, 'a', NULL) != -1)
    {
        return 1;
    }
    /* ProgressBar geometry and rounding are also available without window system resources. */
    {
        tkui_progress_layout_input input = { 0 };
        tkui_progress_placement output;
        if (!tkui_core_progress_layout(&input, &output) || output.percentage ||
            tkui_core_progress_value_pixels(0, 100, 50, 10) != 5)
        {
            return 1;
        }
    }
    {
        /* The circular geometry is set with the same independent C99 ABI. */
        tkui_spinner_layout_input input = { 0 };
        tkui_spinner_placement output;
        input.bounds.right = input.bounds.bottom = 40;
        if (!tkui_core_spinner_layout(&input, &output) || output.stroke != 4 ||
            tkui_core_spinner_sine(900) != 16384)
        {
            return 1;
        }
    }
    {
        /* The installed CPU renderer ring uses the usual aggregate C99 types. */
        uint32_t pixels[16] = { 0 };
        tkui_core_rect ring = { 0, 0, 4, 4 };
        tkui_raster_surface surface = { pixels, 4, 4, 4, { 0, 0, 4, 4 }, 0 };
        if (!tkui_raster_arc(&surface, &ring, 1, 0, 900, 0xffffff, 0x777777))
        {
            return 1;
        }
    }
    {
        /* The installed UTF-8 model Slider has captions without window/font resources. */
        tkui_slider_model model = { 0 };
        const tkui_slider_tick_utf8 ticks[] = { { 20, "left" }, { 80, "right" } };
        int valid = tkui_core_slider_model_set_ticks(&model, ticks, 2) == TKUI_OK &&
                    tkui_core_slider_model_snap(&model, 0, 100, 50, 0, 1) == 20;
        tkui_core_slider_model_dispose(&model);
        if (!valid)
        {
            return 1;
        }
    }
    {
        /* The geometry of the installed Slider works without a window and a font gauge. */
        tkui_slider_layout_input input = { 0 };
        tkui_slider_placement placement;
        int width, height;
        input.bounds.right = 100;
        input.bounds.bottom = 20;
        input.maximum = 100;
        input.value = 50;
        input.diameter = 20;
        input.thickness = 4;
        input.preferred_axis = 160;
        input.preferred_lane = 30;
        if (!tkui_core_slider_layout(&input, &placement) || placement.center != 50 ||
            !tkui_core_slider_measure(&input, &width, &height) || width != 160 || height != 30)
        {
            return 1;
        }
    }
    {
        /* The external C99 consumer uses common commands and coordinate input without a window. */
        tkui_slider_input input = { 0 };
        tkui_slider_placement placement = { 0 };
        input.maximum = 100;
        input.value = 50;
        input.single_step = 1;
        input.page_step = 10;
        placement.axis_end = 100;
        if (tkui_core_slider_command_value(&input, TKUI_SLIDER_PAGE_NEXT) != 60 ||
            tkui_core_slider_point_value(&input, &placement, 75, 0) != 75)
        {
            return 1;
        }
    }
    {
        /* The installed Slider palette is calculated without the backend and OS state. */
        tkui_style style = { 0 };
        tkui_slider_appearance appearance = { 0 };
        tkui_slider_colors colors;
        tkui_slider_tick_colors label;
        appearance.theme = &theme;
        appearance.style = &style;
        appearance.background = theme.background;
        appearance.enabled = 1;
        colors = tkui_core_slider_colors(&appearance, 128, 128);
        label = tkui_core_slider_tick_colors(&appearance, 1);
        if (colors.active != theme.accent || tkui_color_contrast(label.text, label.selection) < 4.5)
        {
            return 1;
        }
    }
    {
        /* The installed GIF clock is linked without SDK clock, window and separate runtime. */
        tkui_decoded_gif_frame frames[2] = { { NULL, 40 }, { NULL, 70 } };
        tkui_decoded_gif data = { frames, 2, 1, 1, 1 };
        tkui_gif_state clock = { 0 };
        clock.data = &data;
        clock.speed_percent = 333;
        clock.requested_playback_state = TKUI_ANIMATION_PLAYING;
        if (tkui_core_gif_delay(3101, 333) != 10 || !tkui_core_gif_reset_delay(&clock) ||
            !tkui_core_gif_consume(&clock, 1) || clock.remaining_delay_units != 3667 ||
            tkui_core_gif_advance(&clock) != 1 || clock.frame_index != 1 ||
            tkui_core_gif_advance(&clock) != 0 || !clock.playback_finished)
        {
            return 1;
        }
    }
    {
        /* The installed numerical model works without an editor and math runtime. */
        tkui_number_state model;
        tkui_core_number_init(&model);
        if (!tkui_core_number_is_empty(model.value) || !tkui_core_number_finite(model.maximum) ||
            !tkui_core_number_same(model.value, tkui_core_number_empty()))
        {
            return 1;
        }
        model.value = 1.5;
        model.small_change = 0.25;
        model.maximum = 2.0;
        if (!tkui_core_number_can_step(&model, 1) ||
            tkui_core_number_step_value(&model, 1, 0) != 1.75 ||
            tkui_core_number_clamp(&model, 3.0) != 2.0 || model.value != 1.5)
        {
            return 1;
        }
    }
    {
        /* Common NumberBox strings are accessible through the installed C ABI without windows. */
        double value;
        char text[40];
        if (!tkui_core_number_parse("2^3+0.5", 1, &value) || value != 8.5 ||
            tkui_core_number_format(value, text, sizeof(text)) != 4 || text[0] != '8' ||
            text[1] != '.' || text[2] != '5' || text[3] != 0)
        {
            return 1;
        }
    }
    {
        /* The installed NumberBox geometry is linked to C99/C++14 without SDK. */
        tkui_core_rect bounds = { 0, 0, 100, 31 }, down, up;
        if (!tkui_core_number_buttons(&bounds, TKUI_NUMBER_SPIN_INLINE, 28, 0, &down, &up) ||
            down.left != 44 || up.left != 72 || tkui_core_number_hit(&down, &up, 72, 30) != 1)
        {
            return 1;
        }
    }
    {
        /* The number editor uses the installed core without SDL and a separate copy of the number. */
        tkui_edit_model *editor = NULL;
        tkui_number_state number;
        int changed = 0;
        int valid;
        tkui_core_number_init(&number);
        if (tkui_edit_model_create(4096, &editor) != TKUI_OK)
        {
            return 1;
        }
        valid = tkui_core_number_edit_set(&number, editor, 4) == TKUI_OK &&
                tkui_core_number_edit_range(&number, editor, 0, 3) == TKUI_OK &&
                number.value == 3 &&
                tkui_core_number_edit_commit(&number, editor, &changed) == TKUI_OK && !changed;
        tkui_edit_model_destroy(editor);
        if (!valid)
        {
            return 1;
        }
    }
    {
        /* Strings and sparse cells use the installed UTF-8 API without HWND/SDL. */
        tkui_list_model model;
        int valid;
        tkui_core_list_model_init(&model);
        valid = tkui_core_list_model_insert(&model, 0, "row", NULL) == TKUI_OK &&
                tkui_core_list_model_add_column(&model, "Name", 80, TKUI_TEXT_LEFT) == TKUI_OK &&
                tkui_core_list_model_add_column(&model, "Value", 60, TKUI_TEXT_RIGHT) == TKUI_OK &&
                tkui_core_list_model_set_cell(&model, 0, 1, "42") == TKUI_OK &&
                tkui_core_list_model_cell(&model, 0, 1)[0] == '4';
        {
            /* The general option links the installed model to a state without a window backend. */
            tkui_widget_state state;
            tkui_list_selection selection;
            tkui_widget_state_init(&state, NULL, NULL, TKUI_LIST_VIEW, 1);
            selection = tkui_core_list_selection_model(&state.list, &model);
            valid = valid && tkui_core_list_choose(&selection, 0, 0, 0, 1) == 1 &&
                    state.list.current == 0 && model.rows[0].selected;
            {
                int changed = 0;
                /* Sorting preserves the selection of the source row and its additional cells. */
                valid = valid && tkui_core_list_model_insert(&model, 1, "aaa", NULL) == TKUI_OK &&
                        tkui_core_list_sort(&state.list,
                                            &model,
                                            0,
                                            TKUI_LIST_VIEW_SORT_ASCENDING,
                                            NULL,
                                            NULL,
                                            &changed) == TKUI_OK &&
                        changed && state.list.current == 1 && model.rows[1].selected &&
                        tkui_core_list_model_cell(&model, 1, 1)[0] == '4';
            }
        }
        {
            /* The independent copy saves the rows/selection and exports from the C ABI. */
            tkui_list_model copy;
            tkui_core_list_model_init(&copy);
            valid = valid && tkui_core_list_model_clone(&model, &copy) == TKUI_OK &&
                    copy.count == model.count && copy.rows != model.rows && copy.rows[1].selected &&
                    tkui_core_list_model_cell(&copy, 1, 1)[0] == '4';
            tkui_core_list_model_dispose(&copy);
        }
        tkui_core_list_model_dispose(&model);
        if (!valid)
        {
            return 1;
        }
    }
    {
        /* Check the C ABI sorting and the order of equal keys in the external consumer. */
        int entries[] = { 0, 1, 2, 3 };
        if (tkui_core_sort_indices(
                entries, 4, compare_parity, NULL, TKUI_LIST_VIEW_SORT_ASCENDING) != TKUI_OK ||
            entries[0] != 0 || entries[1] != 2 || entries[2] != 1 || entries[3] != 3)
        {
            return 1;
        }
    }
    {
        /* The geometry of the installed core is available to both ABIs without the window SDK measurements. */
        tkui_core_rect bounds = { 0, 0, 200, 100 };
        tkui_list_layout layout;
        tkui_core_rect clipped;
        if (tkui_core_list_layout(&bounds, 16, 4, 28, 0, 1, 300, &layout) != TKUI_OK ||
            layout.body.top != 29 ||
            tkui_core_list_row_at(&layout.body, layout.row_height, 10, 27, 1, 30) != 1 ||
            !tkui_core_list_clip(-100, 20, 50, 200, &layout.body, &clipped) || clipped.left != 1 ||
            clipped.top != 29 || clipped.right != 50 || clipped.bottom != 99)
        {
            return 1;
        }
    }
    {
        /* New common search symbols are exported without dependence on SDL and ComboBox model. */
        tkui_prefix_search search = { 0 };
        tkui_prefix_source source = { "Alpha", prefix_text, 1, 1 };
        int found = 42;
        /* The search callback API is also available to the installed C99 user. */
        if (tkui_core_prefix_search_query(&search, NULL, -1, 'a', 0, &found) !=
                TKUI_ERROR_ARGUMENT ||
            found != -1)
        {
            return 1;
        }
        if (tkui_core_prefix_search_character(&search, &source, -1, 'a', 0) != 0)
        {
            return 1;
        }
        tkui_core_prefix_search_reset(&search);
        if (search.length != 0)
        {
            return 1;
        }
    }
    /* Check the C ABI recovery and prepared virtual choice transaction. */
    if (tkui_core_list_source_choose(NULL, NULL, NULL, 0, -1, 0, 0, 0, NULL) != TKUI_ERROR_ARGUMENT)
    {
        return 1;
    }
    if (tkui_core_list_source_rebase(
            NULL, NULL, NULL, 0, TKUI_SELECTION_AFTER_REMOVE_CLEAR, NULL, NULL, NULL, NULL) !=
        TKUI_ERROR_ARGUMENT)
    {
        return 1;
    }
    /* The new TreeView model should also run from a separate installed C99 package. */
    if (!check_installed_tree())
    {
        return 1;
    }
    puts("Installed Tactik core C99 consumer passed.");
    return 0;
}
