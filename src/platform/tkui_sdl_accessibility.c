/** @file tkui_sdl_accessibility.c @brief Common widget tree for UI Automation and AT-SPI. */
#include "tkui_sdl_accessibility.h"
#include "tkui_sdl_app_internal.h"
#include "tkui_sdl_app_button_internal.h"
#include "tkui_sdl_app_edit_internal.h"
#include "tkui_sdl_app_list_internal.h"
#include "tkui_sdl_app_tab_internal.h"
#include "tkui_sdl_code_editor.h"
#include "../core/tkui_unicode_internal.h"
#include "../core/tkui_word.h"
#include <tactik/tkui_utf8.h>
#include <SDL3/SDL.h>
#include <accesskit.h>
#include <limits.h>
#include <stdlib.h>
#include <string.h>

/** @brief The queue owns the AccessKit request before it is executed on the UI thread. */
typedef struct accessibility_request
{
    accesskit_action_request *action;
    struct accessibility_request *next;
} accessibility_request;

/** @brief System callbacks receive only the registry key, without borrowing widgets. */
typedef struct tkui_accessibility
{
#ifdef _WIN32
    accesskit_windows_subclassing_adapter *adapter;
#else
    accesskit_unix_adapter *adapter;
#endif
    uintptr_t token;
    SDL_WindowID native_id;
    accessibility_request *first, *last;
    struct tkui_accessibility *next;
} tkui_accessibility;

static SDL_SpinLock registry_lock;
static tkui_accessibility *registry;
static uintptr_t last_token;

/**
 * @brief Returns a fixed number of the widget or its semantic part.
 * @param node Borrowed live node of UI thread, not NULL.
 * @param part A non-zero value selects a radio group field or container row.
 * @return A number that is unique within the application for the life of the record.
 */
static uint64_t semantic_id(tkui_widget *node, int part)
{
    uint64_t *id = part ? &node->semantic_part_id : &node->semantic_id;
    if (!*id)
    {
        *id = ++node->state.app->last_semantic_id;
    }
    return *id;
}

/**
 * @brief Finds the explicitly specified caption or FormLayout cell caption.
 * @param window Borrowed UI thread window, not NULL.
 * @param node The widget of this window is not NULL.
 * @return The visible live caption is either NULL.
 */
static tkui_widget *field_label(tkui_window *window, tkui_widget *node)
{
    tkui_widget *label = NULL;
    if (node->labelled_by)
    {
        label = tkui_core_tree_find(&tkui_sdl_app_tree, window, node->labelled_by);
    }
    else if (node->state.parent && node->state.parent->state.kind == TKUI_FORM_LAYOUT &&
             node->grid_cell.resolved_column == 1)
    {
        for (label = node->state.parent->state.first_child; label; label = label->state.next)
        {
            if (label->state.kind == TKUI_LABEL && label->grid_cell.resolved_column == 0 &&
                label->grid_cell.resolved_row == node->grid_cell.resolved_row)
            {
                break;
            }
        }
    }
    return label && tkui_core_tree_visible(&tkui_sdl_app_tree, label, NULL, NULL) ? label : NULL;
}

/**
 * @brief Preserves the ID of existing columns when adding new ones.
 * @param ids The owner array is either NULL, not NULL as output.
 * @param count Requires output of the current number of numbers.
 * @param required Required non-negative length of the internal model.
 * @return 1 for success, 0 for failure of allocation, then the previous numbers are retained.
 */
static int ensure_ids(uint64_t **ids, int *count, int required)
{
    if (*count != required)
    {
        uint64_t *next = required ? tkui_alloc((size_t)required * sizeof(*next)) : NULL;
        if (required && !next)
        {
            return 0;
        }
        if (*ids && next)
        {
            int shared = *count < required ? *count : required;
            memcpy(next, *ids, (size_t)shared * sizeof(*next));
        }
        tkui_free(*ids);
        *ids = next;
        *count = required;
    }
    return 1;
}

/**
 * @brief Orders cached semantic rows by stable source ID for binary lookup.
 * @param first Borrowed row record, not NULL.
 * @param second Borrowed row record, not NULL.
 * @return Negative, zero or positive according to source ID order.
 */
static int compare_source_rows(const void *first, const void *second)
{
    const tkui_sdl_list_semantic_row *left = first;
    const tkui_sdl_list_semantic_row *right = second;
    return (left->source_id > right->source_id) - (left->source_id < right->source_id);
}

/**
 * @brief Positions a list row or header using the geometry of the painted viewport.
 * @param node Borrowed live list, not NULL.
 * @param item Borrowed semantic node under construction, not NULL.
 * @param row Zero-based row, or -1 for a header.
 * @param column Zero-based logical column.
 * @return No return value. Offscreen items keep their default bounds.
 */
static void set_list_bounds(const tkui_widget *node,
                            accesskit_node_builder *item,
                            int row,
                            int column)
{
    tkui_pixel_rect box;
    if (tkui_sdl_list_view_rect(node->list->view,
                                row,
                                column,
                                row < 0 ? TKUI_LIST_VIEW_HIT_HEADER : TKUI_LIST_VIEW_HIT_ROW,
                                &box) == TKUI_OK)
    {
        double x = (double)node->state.layout_bounds.left + box.x;
        double y = (double)node->state.layout_bounds.top + box.y;
        accesskit_rect bounds = { x, y, x + box.width, y + box.height };
        accesskit_node_builder_set_bounds(item, bounds);
    }
}

/**
 * @brief Adds a source-backed table's visible rows without invoking application callbacks.
 * @param node Borrowed live list with an external source, not NULL.
 * @param parent Borrowed table builder, not NULL.
 * @param update Borrowed snapshot that takes ownership of built nodes, not NULL.
 * @return No return value. Allocation failure omits the rows until the next snapshot.
 */
static void add_source_rows(tkui_widget *node,
                            accesskit_node_builder *parent,
                            accesskit_tree_update *update)
{
    tkui_sdl_app_list *list = node->list;
    tkui_sdl_list_semantic_row *rows = NULL;
    int first, end, count = 0;
    tkui_sdl_list_view_visible_rows(list->view, &first, &end);
    if (end > first && (size_t)(end - first) <= SIZE_MAX / sizeof(*rows))
    {
        rows = tkui_alloc((size_t)(end - first) * sizeof(*rows));
    }
    if (rows)
    {
        for (int position = first; position < end; ++position)
        {
            tkui_sdl_list_semantic_row row = { 0, 0 };
            int selected;
            const char *name =
                tkui_sdl_list_view_virtual_row(list->view, position, &row.source_id, &selected);
            accesskit_node_builder *item;
            if (!name || !row.source_id)
            {
                continue;
            }
            if (list->semantic_source_count)
            {
                tkui_sdl_list_semantic_row *previous = bsearch(&row,
                                                               list->semantic_source_rows,
                                                               (size_t)list->semantic_source_count,
                                                               sizeof(*rows),
                                                               compare_source_rows);
                if (previous)
                {
                    row.semantic_id = previous->semantic_id;
                    /* A malformed source returning duplicate IDs must still produce a valid tree. */
                    previous->semantic_id = 0;
                }
            }
            if (!row.semantic_id)
            {
                row.semantic_id = ++node->state.app->last_semantic_id;
            }
            rows[count++] = row;
            item = accesskit_node_builder_new(ACCESSKIT_ROLE_ROW);
            accesskit_node_builder_set_name(item, name);
            accesskit_node_builder_set_row_index(item, (size_t)position);
            accesskit_node_builder_set_selected(item, selected != 0);
            accesskit_node_builder_add_action(item, ACCESSKIT_ACTION_DEFAULT);
            accesskit_node_builder_set_default_action_verb(item,
                                                           ACCESSKIT_DEFAULT_ACTION_VERB_SELECT);
            set_list_bounds(node, item, position, 0);
            accesskit_node_builder_push_child(parent, row.semantic_id);
            accesskit_tree_update_push_node(
                update, row.semantic_id, accesskit_node_builder_build(item));
        }
        qsort(rows, (size_t)count, sizeof(*rows), compare_source_rows);
    }
    tkui_free(list->semantic_source_rows);
    list->semantic_source_rows = rows;
    list->semantic_source_count = count;
}

/**
 * @brief Adds headers and rows to the custom list model.
 * @param node Live list of UI thread, not NULL.
 * @param parent The parent that is changing in the system tree, not NULL.
 * @param update A snapshot for transferring ownership, not NULL.
 * @return Nothing returned, external sources are not called from the snapshot preparation.
 */
static void add_list(tkui_widget *node,
                     accesskit_node_builder *parent,
                     accesskit_tree_update *update)
{
    tkui_sdl_app_list *list = node->list;
    int source_active = node->state.list.source_active;
    int headers, position;
    if (!ensure_ids(
            &list->semantic_columns, &list->semantic_column_count, list->model.column_count) ||
        !ensure_ids(
            &list->semantic_rows, &list->semantic_row_count, source_active ? 0 : list->model.count))
    {
        return;
    }
    accesskit_node_builder_set_row_count(
        parent, (size_t)(source_active ? list->source_count : list->model.count));
    accesskit_node_builder_set_column_count(parent, (size_t)list->model.column_count);
    for (headers = 1; headers >= 0; --headers)
    {
        int count = headers ? list->model.column_count : list->semantic_row_count;
        for (position = 0; position < count; ++position)
        {
            int column = headers ? list->model.columns[position].order : 0;
            uint64_t *id =
                headers ? &list->semantic_columns[column] : &list->semantic_rows[position];
            accesskit_role role =
                headers ? ACCESSKIT_ROLE_COLUMN_HEADER
                        : (node->state.kind == TKUI_LIST_BOX ? ACCESSKIT_ROLE_LIST_BOX_OPTION
                                                             : ACCESSKIT_ROLE_ROW);
            accesskit_node_builder *item = accesskit_node_builder_new(role);
            if (!*id)
            {
                *id = ++node->state.app->last_semantic_id;
            }
            if (headers)
            {
                accesskit_node_builder_set_name(item, list->model.columns[column].text);
                accesskit_node_builder_set_column_index(item, (size_t)position);
            }
            else
            {
                accesskit_node_builder_set_name(
                    item, tkui_core_list_model_cell(&list->model, position, 0));
                accesskit_node_builder_set_row_index(item, (size_t)position);
                accesskit_node_builder_set_selected(item, list->model.rows[position].selected != 0);
                accesskit_node_builder_add_action(item, ACCESSKIT_ACTION_DEFAULT);
                accesskit_node_builder_set_default_action_verb(
                    item, ACCESSKIT_DEFAULT_ACTION_VERB_SELECT);
            }
            set_list_bounds(node, item, headers ? -1 : position, column);
            accesskit_node_builder_push_child(parent, *id);
            accesskit_tree_update_push_node(update, *id, accesskit_node_builder_build(item));
        }
    }
    if (source_active)
    {
        add_source_rows(node, parent, update);
    }
}

/**
 * @brief Creates an AT-SPI Text/UIA TextPattern string and converts the model selection to a string position.
 * @param node A borrowed field with plain open text, not NULL.
 * @param builder The parent of the string to change, not NULL.
 * @param update A snapshot to transfer ownership of a string, not NULL.
 * @param bounds Published physical boundaries of the field.
 * @return Returns nothing, if memory is short, the simple Value property remains.
 */
static void add_edit_text(tkui_widget *node,
                          accesskit_node_builder *builder,
                          accesskit_tree_update *update,
                          accesskit_rect bounds)
{
    const char *text = tkui_edit_model_text(node->edit->model);
    size_t bytes = strlen(text), offset = 0, count = 0, words = 0, word_start = 0;
    size_t anchor, caret;
    uint8_t *lengths = SDL_malloc(bytes + 1), *word_lengths = SDL_malloc(bytes + 1);
    unsigned char *breaks = SDL_calloc(bytes / 8 + 1, 1);
    accesskit_text_selection selection = { { semantic_id(node, 1), 0 },
                                           { semantic_id(node, 1), 0 } };
    if (lengths && word_lengths && breaks && tkui_word_grapheme_bits(text, bytes, breaks) &&
        tkui_edit_model_selection(node->edit->model, &anchor, &caret) == TKUI_OK)
    {
        accesskit_node_builder *line = accesskit_node_builder_new(ACCESSKIT_ROLE_INLINE_TEXT_BOX);
        /* AT-SPI indexes Unicode scalars, the source model stores UTF-8 offsets. */
        while (offset < bytes)
        {
            uint32_t scalar;
            size_t length = tkui_utf8_decode_scalar(
                (const unsigned char *)text + offset, bytes - offset, &scalar);
            if (offset < anchor)
            {
                ++selection.anchor.character_index;
            }
            if (offset < caret)
            {
                ++selection.focus.character_index;
            }
            lengths[count++] = (uint8_t)length;
            offset += length;
            if ((breaks[offset / 8] & (1u << (offset % 8))) || count - word_start == UINT8_MAX)
            {
                word_lengths[words++] = (uint8_t)(count - word_start);
                word_start = count;
            }
        }
        accesskit_node_builder_set_value(line, text);
        accesskit_node_builder_set_bounds(line, bounds);
        accesskit_node_builder_set_character_lengths(line, count, lengths);
        accesskit_node_builder_set_word_lengths(line, words, word_lengths);
        accesskit_node_builder_push_child(builder, node->semantic_part_id);
        accesskit_node_builder_set_text_selection(builder, selection);
        accesskit_node_builder_add_action(builder, ACCESSKIT_ACTION_SET_TEXT_SELECTION);
        accesskit_tree_update_push_node(
            update, node->semantic_part_id, accesskit_node_builder_build(line));
    }
    SDL_free(breaks);
    SDL_free(word_lengths);
    SDL_free(lengths);
}

/**
 * @brief Asks the UI thread to publish a snapshot or perform an action.
 * @param token A non-reusable window key passed to the adapter.
 * @param item The forwarded request is either NULL for a single alarm.
 * @return Returns nothing, obsolete requests are released.
 */
static void accessibility_wake(uintptr_t token, accessibility_request *item)
{
    SDL_Event event = { 0 };
    tkui_accessibility *state;
    SDL_LockSpinlock(&registry_lock);
    for (state = registry; state; state = state->next)
    {
        if (state->token == token)
        {
            event.type = SDL_EVENT_WINDOW_EXPOSED;
            event.window.windowID = state->native_id;
            if (item)
            {
                if (state->last)
                {
                    state->last->next = item;
                }
                else
                {
                    state->first = item;
                }
                state->last = item;
                item = NULL;
            }
            break;
        }
    }
    SDL_UnlockSpinlock(&registry_lock);
    if (event.type)
    {
        SDL_PushEvent(&event);
    }
    if (item)
    {
        accesskit_action_request_free(item->action);
        SDL_free(item);
    }
}

/**
 * @brief Postpones the first snapshot until exiting the system callback.
 * @param context Subscription key, no borrowing record window.
 * @return NULL tells the adapter to provide the entire tree asynchronously.
 */
static accesskit_tree_update *activate(void *context)
{
    accessibility_wake((uintptr_t)context, NULL);
    return NULL;
}

/**
 * @brief Passes an action from an arbitrary stream to an SDL queue.
 * @param action A non-null AccessKit request to pass.
 * @param context The subscription key of the window.
 * @return Returns nothing, the request is released even if memory allocation is refused.
 */
static void request_action(accesskit_action_request *action, void *context)
{
    accessibility_request *item = SDL_calloc(1, sizeof(*item));
    if (item)
    {
        item->action = action;
        accessibility_wake((uintptr_t)context, item);
    }
    else
    {
        accesskit_action_request_free(action);
    }
}

#ifndef _WIN32
/**
 * @brief Completes snapshot requests when the AT-SPI client exits.
 * @param context The unused window subscription key.
 * @return Does not return anything, the publish pause is owned by the adapter.
 */
static void deactivate(void *context)
{
    (void)context;
}
#endif

/**
 * @brief Selects a system role based on the widget model.
 * @param node A live borrowed node of the UI thread, not NULL.
 * @return AccessKit role, placement containers are transparent to the client.
 */
static accesskit_role widget_role(const tkui_widget *node)
{
    switch (node->state.kind)
    {
        case TKUI_WINDOW:
            return node->modal_active ? ACCESSKIT_ROLE_DIALOG : ACCESSKIT_ROLE_WINDOW;
        case TKUI_LABEL:
        case TKUI_BADGE:
            return ACCESSKIT_ROLE_LABEL;
        case TKUI_EDIT_LINE:
            return tkui_edit_model_is_password(node->edit->model) ? ACCESSKIT_ROLE_PASSWORD_INPUT
                                                                  : ACCESSKIT_ROLE_TEXT_INPUT;
        case TKUI_CODE_EDITOR:
            return ACCESSKIT_ROLE_MULTILINE_TEXT_INPUT;
        case TKUI_TAB_VIEW_ITEM:
            return ACCESSKIT_ROLE_TAB_PANEL;
        case TKUI_CHECKBOX:
            return ACCESSKIT_ROLE_CHECK_BOX;
        case TKUI_RADIO_BUTTON:
            return ACCESSKIT_ROLE_RADIO_BUTTON;
        case TKUI_TOGGLE_SWITCH:
            return ACCESSKIT_ROLE_SWITCH;
        case TKUI_SLIDER:
            return ACCESSKIT_ROLE_SLIDER;
        case TKUI_PROGRESS_BAR:
        case TKUI_PROGRESS_SPINNER:
            return ACCESSKIT_ROLE_PROGRESS_INDICATOR;
        case TKUI_LIST_VIEW:
            return ACCESSKIT_ROLE_TABLE;
        case TKUI_LIST_BOX:
            return ACCESSKIT_ROLE_LIST_BOX;
        case TKUI_TREE_VIEW:
            return ACCESSKIT_ROLE_TREE;
        case TKUI_NUMBER_BOX:
            return ACCESSKIT_ROLE_NUMBER_INPUT;
        case TKUI_COMBO_BOX:
            return ACCESSKIT_ROLE_COMBO_BOX;
        case TKUI_HYPERLINK_BUTTON:
            return ACCESSKIT_ROLE_LINK;
        case TKUI_TOOL_BAR:
            return ACCESSKIT_ROLE_TOOLBAR;
        case TKUI_PICTURE_BOX:
        case TKUI_GIF_ANIMATION:
        case TKUI_CHART:
            return ACCESSKIT_ROLE_IMAGE;
        default:
            return node->button ? ACCESSKIT_ROLE_BUTTON : ACCESSKIT_ROLE_GENERIC_CONTAINER;
    }
}

/**
 * @brief Publishes the strip and its headers independently of the active content panel.
 * @param node Borrowed live tab view, not NULL.
 * @param parent Borrowed builder for the tab view, not NULL.
 * @param update Borrowed tree update that takes ownership of built headers, not NULL.
 * @return No return value. An offscreen header can still be selected by a client.
 */
static void add_tabs(tkui_widget *node,
                     accesskit_node_builder *parent,
                     accesskit_tree_update *update)
{
    const uint64_t strip_id = semantic_id(node, 1);
    accesskit_node_builder *strip = accesskit_node_builder_new(ACCESSKIT_ROLE_TAB_LIST);
    tkui_tab_layout layout;
    int scroll, index = 0;
    if (tkui_sdl_tab_view_metrics(node->tab->view, &layout, &scroll) == TKUI_OK)
    {
        accesskit_rect bounds = {
            layout.strip.left, layout.strip.top, layout.strip.right, layout.strip.bottom
        };
        accesskit_node_builder_set_bounds(strip, bounds);
    }
    for (tkui_widget *page = node->state.first_child; page; page = page->state.next, ++index)
    {
        accesskit_node_builder *header;
        tkui_core_rect box;
        uint64_t id;
        if (page->state.kind != TKUI_TAB_VIEW_ITEM || !page->state.visible || page->state.dead)
        {
            continue;
        }
        id = semantic_id(page, 1);
        header = accesskit_node_builder_new(ACCESSKIT_ROLE_TAB);
        accesskit_node_builder_set_name(header, tkui_sdl_app_widget_text(page));
        accesskit_node_builder_set_selected(header, index == node->state.tab_view.current);
        accesskit_node_builder_add_action(header, ACCESSKIT_ACTION_FOCUS);
        accesskit_node_builder_add_action(header, ACCESSKIT_ACTION_DEFAULT);
        accesskit_node_builder_set_default_action_verb(header,
                                                       ACCESSKIT_DEFAULT_ACTION_VERB_SELECT);
        if (!tkui_core_tree_enabled(&tkui_sdl_app_tree, page))
        {
            accesskit_node_builder_set_disabled(header);
        }
        if (tkui_sdl_tab_view_header_bounds(node->tab->view, index, &box))
        {
            accesskit_rect bounds = { box.left, box.top, box.right, box.bottom };
            accesskit_node_builder_set_bounds(header, bounds);
        }
        accesskit_node_builder_push_child(strip, id);
        accesskit_tree_update_push_node(update, id, accesskit_node_builder_build(header));
    }
    accesskit_node_builder_push_child(parent, strip_id);
    accesskit_tree_update_push_node(update, strip_id, accesskit_node_builder_build(strip));
}

/**
 * @brief Provides the CodeEditor document as a multiline field value.
 * @param code Borrowed editor state under the UI thread, not NULL.
 * @param builder Borrowed semantic editor node, not NULL.
 * @return No return value. The editable value is omitted if allocating its copy fails.
 */
static void add_code_value(const tkui_sdl_code_editor *code, accesskit_node_builder *builder)
{
    size_t size = tkui_code_document_length(code->document);
    char *text = SDL_malloc(size + 1);
    if (code->read_only)
    {
        accesskit_node_builder_set_read_only(builder);
    }
    if (text)
    {
        tkui_code_document_read(code->document, 0, text, size);
        text[size] = '\0';
        accesskit_node_builder_set_value(builder, text);
        if (!code->read_only)
        {
            accesskit_node_builder_add_action(builder, ACCESSKIT_ACTION_SET_VALUE);
        }
        SDL_free(text);
    }
}

/**
 * @brief Adds the radio group once next to its first visible member.
 * @param window The root of the logical search field, a live borrowed window.
 * @param radio A live visible participant, not NULL.
 * @param parent The parent provider of the first participant, not NULL.
 * @param update A snapshot to transfer ownership of a group host, not NULL.
 * @return Returns nothing. Individual button IDs are preserved when regrouping.
 */
static void add_radio_group(tkui_window *window,
                            tkui_widget *radio,
                            accesskit_node_builder *parent,
                            accesskit_tree_update *update)
{
    tkui_widget *candidate;
    accesskit_node_builder *group = NULL;
    for (candidate = window; candidate;
         candidate = tkui_core_tree_next(&tkui_sdl_app_tree, candidate, window))
    {
        if (tkui_core_choice_radio_matches(&tkui_sdl_app_choice, candidate, radio) &&
            tkui_core_tree_visible(&tkui_sdl_app_tree, candidate, NULL, NULL))
        {
            if (!group)
            {
                if (candidate != radio)
                {
                    /* The first participant has already published the entire group under his parent. */
                    return;
                }
                group = accesskit_node_builder_new(ACCESSKIT_ROLE_RADIO_GROUP);
            }
            accesskit_node_builder_push_child(group, semantic_id(candidate, 0));
        }
    }
    if (group)
    {
        /* The second ID for Radio belongs to the group, for the text field - to the string. */
        uint64_t id = semantic_id(radio, 1);
        accesskit_node_builder_push_child(parent, id);
        accesskit_tree_update_push_node(update, id, accesskit_node_builder_build(group));
    }
}

/**
 * @brief Creates a system node from the current model and placement.
 * @param window A live borrowed window, not NULL.
 * @param node The tree-accessible live node of this window is not NULL.
 * @param update The parent snapshot for the child text nodes, not NULL.
 * @return Owner node for immediate transfer to snapshot.
 */
static accesskit_node *build_node(tkui_window *window,
                                  tkui_widget *node,
                                  accesskit_tree_update *update)
{
    accesskit_role role = widget_role(node);
    accesskit_node_builder *builder = accesskit_node_builder_new(role);
    const char *text = tkui_sdl_app_widget_text(node);
    tkui_sdl_input_target input;
    tkui_widget *child;
    tkui_widget *label = field_label(window, node);
    tkui_core_rect box = node->state.layout_bounds;
    accesskit_rect bounds = { box.left, box.top, box.right, box.bottom };
    tkui_sdl_app_input_read(node, &input, window);
    accesskit_node_builder_set_bounds(builder, bounds);
    if (!input.focus.enabled)
    {
        accesskit_node_builder_set_disabled(builder);
    }
    if (input.focus.focusable)
    {
        accesskit_node_builder_add_action(builder, ACCESSKIT_ACTION_FOCUS);
    }
    if (label)
    {
        accesskit_node_builder_push_labelled_by(builder, semantic_id(label, 0));
    }
    if (node->edit)
    {
        if (!tkui_edit_model_is_password(node->edit->model))
        {
            accesskit_node_builder_set_value(builder, text);
            add_edit_text(node, builder, update, bounds);
        }
        if (tkui_edit_model_is_read_only(node->edit->model))
        {
            accesskit_node_builder_set_read_only(builder);
        }
        else
        {
            accesskit_node_builder_add_action(builder, ACCESSKIT_ACTION_SET_VALUE);
        }
    }
    else if (node->code)
    {
        add_code_value(node->code, builder);
    }
    else if (*text && !label && role != ACCESSKIT_ROLE_TAB_PANEL)
    {
        accesskit_node_builder_set_name(builder, text);
    }
    else if (node->button && !label && node->tooltip && *node->tooltip)
    {
        /* Swatch and icon buttons can provide their accessible name through the visible hint. */
        accesskit_node_builder_set_name(builder, node->tooltip);
    }
    if (node->state.validation.invalid)
    {
        accesskit_node_builder_set_invalid(builder, ACCESSKIT_INVALID_TRUE);
        accesskit_node_builder_set_description(builder, tkui_sdl_app_validation_message(node));
    }
    if (node->button && role != ACCESSKIT_ROLE_LABEL)
    {
        accesskit_node_builder_add_action(builder, ACCESSKIT_ACTION_DEFAULT);
        accesskit_node_builder_set_default_action_verb(builder,
                                                       ACCESSKIT_DEFAULT_ACTION_VERB_CLICK);
    }
    if (role == ACCESSKIT_ROLE_RADIO_BUTTON || role == ACCESSKIT_ROLE_CHECK_BOX ||
        role == ACCESSKIT_ROLE_SWITCH || node->state.kind == TKUI_TOGGLE_BUTTON ||
        node->state.kind == TKUI_TOGGLE_SPLIT_BUTTON)
    {
        accesskit_node_builder_set_toggled(builder,
                                           node->state.checked == TKUI_INDETERMINATE
                                               ? ACCESSKIT_TOGGLED_MIXED
                                           : node->state.checked ? ACCESSKIT_TOGGLED_TRUE
                                                                 : ACCESSKIT_TOGGLED_FALSE);
    }
    if (role == ACCESSKIT_ROLE_SLIDER || node->state.kind == TKUI_PROGRESS_BAR)
    {
        accesskit_node_builder_set_min_numeric_value(builder, node->state.minimum);
        accesskit_node_builder_set_max_numeric_value(builder, node->state.maximum);
        accesskit_node_builder_set_numeric_value(builder, node->state.value);
        if (role == ACCESSKIT_ROLE_SLIDER)
        {
            accesskit_node_builder_add_action(builder, ACCESSKIT_ACTION_SET_VALUE);
        }
    }
    if (node->modal_active)
    {
        accesskit_node_builder_set_modal(builder);
    }
    if (role == ACCESSKIT_ROLE_RADIO_BUTTON)
    {
        int count = 0, position = 0;
        for (child = window; child; child = tkui_core_tree_next(&tkui_sdl_app_tree, child, window))
        {
            if (tkui_core_choice_radio_matches(&tkui_sdl_app_choice, child, node) &&
                tkui_core_tree_visible(&tkui_sdl_app_tree, child, NULL, NULL))
            {
                ++count;
                if (child == node)
                {
                    position = count;
                }
            }
        }
        if (count)
        {
            accesskit_node_builder_set_size_of_set(builder, (size_t)count);
            accesskit_node_builder_set_position_in_set(builder, (size_t)position);
        }
    }
    if (node->list)
    {
        add_list(node, builder, update);
    }
    if (node->tab)
    {
        add_tabs(node, builder, update);
    }
    if (role == ACCESSKIT_ROLE_TAB_PANEL)
    {
        accesskit_node_builder_push_labelled_by(builder, semantic_id(node, 1));
    }
    for (child = node->state.first_child; child; child = child->state.next)
    {
        if (tkui_core_tree_visible(&tkui_sdl_app_tree, child, NULL, NULL))
        {
            if (child->state.kind == TKUI_RADIO_BUTTON && child->state.radio_group_id >= 0)
            {
                add_radio_group(window, child, builder, update);
            }
            else
            {
                accesskit_node_builder_push_child(builder, semantic_id(child, 0));
            }
        }
    }
    return accesskit_node_builder_build(builder);
}

/**
 * @brief Resolves keyboard focus to the tab header when its strip owns widget focus.
 * @param node Borrowed visible focused widget, not NULL.
 * @return Application-local semantic focus ID, allocating an ID on first use.
 */
static uint64_t focus_id(tkui_widget *node)
{
    if (node->tab)
    {
        int index = 0;
        for (tkui_widget *page = node->state.first_child; page; page = page->state.next, ++index)
        {
            if (index == node->state.tab_view.focus && page->state.kind == TKUI_TAB_VIEW_ITEM &&
                page->state.visible && !page->state.dead)
            {
                return semantic_id(page, 1);
            }
        }
    }
    return semantic_id(node, 0);
}

/**
 * @brief Publishes a complete agreed picture, including the removal of missing children.
 * @param context Borrowed UI thread window visible at call time.
 * @return The owner snapshot passed to the platform adapter.
 */
static accesskit_tree_update *snapshot(void *context)
{
    tkui_window *window = context;
    tkui_widget *node;
    tkui_widget *focused = tkui_core_tree_find(&tkui_sdl_app_tree, window, window->input.focused);
    accesskit_tree_update *update = accesskit_tree_update_with_focus(
        focused && tkui_core_tree_visible(&tkui_sdl_app_tree, focused, NULL, NULL)
            ? focus_id(focused)
            : semantic_id(window, 0));
    accesskit_tree *tree = accesskit_tree_new(semantic_id(window, 0));
    accesskit_tree_set_toolkit_name(tree, "Tactik UI");
    accesskit_tree_set_app_name(tree, tkui_sdl_app_widget_text(window));
    accesskit_tree_update_set_tree(update, tree);
    for (node = window; node; node = tkui_core_tree_next(&tkui_sdl_app_tree, node, window))
    {
        if (tkui_core_tree_visible(&tkui_sdl_app_tree, node, NULL, NULL))
        {
            accesskit_tree_update_push_node(
                update, semantic_id(node, 0), build_node(window, node, update));
        }
    }
    return update;
}

/**
 * @brief Connects the provider to an existing SDL window.
 * @param window Borrowed live window of UI thread, not NULL.
 * @return Returns nothing, no system window allowed.
 */
void tkui_accessibility_attach(tkui_window *window)
{
    void *native;
    tkui_accessibility *state;
#ifdef _WIN32
    HWND hwnd;
#endif
    if (window->accessibility || last_token == UINTPTR_MAX ||
        tkui_sdl_window_native_handle(window->native, &native) != TKUI_SDL_OK)
    {
        return;
    }
#ifdef _WIN32
    hwnd = SDL_GetPointerProperty(
        SDL_GetWindowProperties(native), SDL_PROP_WINDOW_WIN32_HWND_POINTER, NULL);
    if (!hwnd)
    {
        return;
    }
#endif
    state = SDL_calloc(1, sizeof(*state));
    if (!state)
    {
        return;
    }
    state->native_id = SDL_GetWindowID(native);
    state->token = ++last_token;
    SDL_LockSpinlock(&registry_lock);
    state->next = registry;
    registry = state;
    SDL_UnlockSpinlock(&registry_lock);
#ifdef _WIN32
    state->adapter = accesskit_windows_subclassing_adapter_new(
        hwnd, activate, (void *)state->token, request_action, (void *)state->token);
#else
    state->adapter = accesskit_unix_adapter_new(
        activate, (void *)state->token, request_action, (void *)state->token, deactivate, NULL);
#endif
    window->accessibility = state;
}

/**
 * @brief Removes the subscription before releasing the window, including outdated actions.
 * @param window Borrowed UI thread window, not NULL.
 * @return Returns nothing, the system callback will no longer find the key record.
 */
void tkui_accessibility_detach(tkui_window *window)
{
    tkui_accessibility *state = window->accessibility;
    tkui_accessibility **link;
    if (!state)
    {
        return;
    }
    window->accessibility = NULL;
    SDL_LockSpinlock(&registry_lock);
    for (link = &registry; *link != state; link = &(*link)->next)
    {
        /* The entry remains in the registry until the only detach on the UI thread. */
    }
    *link = state->next;
    SDL_UnlockSpinlock(&registry_lock);
#ifdef _WIN32
    accesskit_windows_subclassing_adapter_free(state->adapter);
#else
    accesskit_unix_adapter_free(state->adapter);
#endif
    while (state->first)
    {
        accessibility_request *item = state->first;
        state->first = item->next;
        accesskit_action_request_free(item->action);
        SDL_free(item);
    }
    SDL_free(state);
}

/**
 * @brief Updates the system focus, geometry and tree for the placed scene.
 * @param window Live visible window of UI thread, not NULL.
 * @return Returns nothing, system queues are handled by the adapter.
 */
void tkui_accessibility_update(tkui_window *window)
{
    tkui_accessibility *state = window->accessibility;
    if (!state)
    {
        return;
    }
#ifdef _WIN32
    accesskit_windows_queued_events *events =
        accesskit_windows_subclassing_adapter_update_if_active(state->adapter, snapshot, window);
    if (events)
    {
        accesskit_windows_queued_events_raise(events);
    }
#else
    SDL_Window *native = SDL_GetWindowFromID(state->native_id);
    int x = 0, y = 0;
    accesskit_rect bounds;
    SDL_GetWindowPosition(native, &x, &y);
    bounds = (accesskit_rect){ x, y, x + window->size.pixel_width, y + window->size.pixel_height };
    accesskit_unix_adapter_set_root_window_bounds(state->adapter, bounds, bounds);
    accesskit_unix_adapter_update_window_focus_state(state->adapter,
                                                     SDL_GetKeyboardFocus() == native);
    accesskit_unix_adapter_update_if_active(state->adapter, snapshot, window);
#endif
}

/**
 * @brief Performs a system action after re-checking the availability of the target and its ancestors.
 * @param node Borrowed live target under the UI thread tree retention, not NULL.
 * @param action Borrowed request, not NULL, strings are available until returned.
 * @return Nothing returned, callback of application can close the window.
 */
static void perform_action(tkui_widget *node, const accesskit_action_request *action)
{
    if (action->action == ACCESSKIT_ACTION_FOCUS)
    {
        tkui_focus(node);
    }
    else if (action->action == ACCESSKIT_ACTION_DEFAULT && node->button &&
             node->state.kind != TKUI_BADGE)
    {
        tkui_window *window = tkui_core_tree_root(&tkui_sdl_app_tree, node);
        window->input.notify(node, TKUI_SDL_INPUT_ACTIVATE, NULL, window);
    }
    else if (action->action == ACCESSKIT_ACTION_SET_TEXT_SELECTION && node->edit &&
             action->data.has_value &&
             action->data.value.tag == ACCESSKIT_ACTION_DATA_SET_TEXT_SELECTION &&
             !tkui_edit_model_is_password(node->edit->model))
    {
        accesskit_text_selection selection = action->data.value.set_text_selection;
        const char *text = tkui_edit_model_text(node->edit->model);
        size_t bytes = strlen(text), offset = 0, index = 0;
        int units = 0, anchor = -1, caret = -1;
        if (selection.anchor.node != node->semantic_part_id ||
            selection.focus.node != node->semantic_part_id)
        {
            return;
        }
        for (;;)
        {
            uint32_t scalar;
            if (index == selection.anchor.character_index)
            {
                anchor = units;
            }
            if (index == selection.focus.character_index)
            {
                caret = units;
            }
            if (offset == bytes || (anchor >= 0 && caret >= 0))
            {
                break;
            }
            offset += tkui_utf8_decode_scalar(
                (const unsigned char *)text + offset, bytes - offset, &scalar);
            units += scalar > 0xffff ? 2 : 1;
            ++index;
        }
        if (anchor >= 0 && caret >= 0)
        {
            tkui_edit_line_set_selection(node,
                                         anchor < caret ? anchor : caret,
                                         anchor < caret ? caret - anchor : anchor - caret);
        }
    }
    else if (action->action == ACCESSKIT_ACTION_SET_VALUE && action->data.has_value)
    {
        const accesskit_action_data *data = &action->data.value;
        if (node->edit && !tkui_edit_model_is_read_only(node->edit->model) &&
            data->tag == ACCESSKIT_ACTION_DATA_VALUE)
        {
            tkui_set_text_utf8(node, data->value);
        }
        else if (node->code && !node->code->read_only && data->tag == ACCESSKIT_ACTION_DATA_VALUE)
        {
            const tkui_code_document *document = node->code->document;
            tkui_code_text_edit edit = { 0, tkui_code_document_length(document), data->value };
            tkui_code_editor_apply_edits(node, &edit, 1, tkui_code_document_revision(document));
        }
        else if (node->state.kind == TKUI_SLIDER &&
                 data->tag == ACCESSKIT_ACTION_DATA_NUMERIC_VALUE &&
                 data->numeric_value >= INT_MIN && data->numeric_value <= INT_MAX)
        {
            tkui_set_value(node, (int)data->numeric_value);
        }
    }
}

/**
 * @brief Handles an accessibility request for a tab header using the regular tab API.
 * @param page Borrowed header's page under the lifetime guard, not NULL.
 * @param action Borrowed request, not NULL.
 * @return No return value. A selection callback can remove the tab view.
 */
static void perform_tab_action(tkui_widget *page, const accesskit_action_request *action)
{
    tkui_widget *tabs = page->state.parent;
    int index = 0;
    if (!tabs || !tabs->tab || !page->state.visible ||
        !tkui_core_tree_visible(&tkui_sdl_app_tree, tabs, NULL, NULL))
    {
        return;
    }
    for (tkui_widget *item = tabs->state.first_child; item; item = item->state.next, ++index)
    {
        if (item == page)
        {
            if (tkui_tab_view_set_current_index(tabs, index) == TKUI_OK &&
                action->action == ACCESSKIT_ACTION_FOCUS && !tabs->state.dead)
            {
                tkui_focus(tabs);
            }
            return;
        }
    }
}

/**
 * @brief Separates the current queue to user callbacks and resolves live targets by ID.
 * @param window Borrowed UI thread window under dispatch guard, not NULL.
 * @return Returns nothing, new requests are serviced by the next event.
 */
void tkui_accessibility_dispatch(tkui_window *window)
{
    tkui_accessibility *state = window->accessibility;
    accessibility_request *item;
    SDL_LockSpinlock(&registry_lock);
    item = state->first;
    state->first = state->last = NULL;
    SDL_UnlockSpinlock(&registry_lock);
    while (item)
    {
        accessibility_request *next = item->next;
        tkui_widget *node;
        int row = -1;
        int tab = 0;
        tkui_list_view_item_id source_id = 0;
        for (node = window; node; node = tkui_core_tree_next(&tkui_sdl_app_tree, node, window))
        {
            if (node->semantic_id == item->action->target)
            {
                break;
            }
            if (node->state.kind == TKUI_TAB_VIEW_ITEM &&
                node->semantic_part_id == item->action->target &&
                (item->action->action == ACCESSKIT_ACTION_DEFAULT ||
                 item->action->action == ACCESSKIT_ACTION_FOCUS))
            {
                tab = 1;
                break;
            }
            if (node->list && item->action->action == ACCESSKIT_ACTION_DEFAULT)
            {
                int index;
                for (index = 0; index < node->list->semantic_source_count; ++index)
                {
                    if (node->list->semantic_source_rows[index].semantic_id == item->action->target)
                    {
                        source_id = node->list->semantic_source_rows[index].source_id;
                        break;
                    }
                }
                if (source_id)
                {
                    break;
                }
                for (index = 0; index < node->list->semantic_row_count; ++index)
                {
                    if (node->list->semantic_rows[index] == item->action->target)
                    {
                        row = index;
                        break;
                    }
                }
                if (row >= 0)
                {
                    break;
                }
            }
        }
        if (!window->state.dead && !window->dialog_blocked && node &&
            tkui_core_tree_enabled(&tkui_sdl_app_tree, node) &&
            (tab || tkui_core_tree_visible(&tkui_sdl_app_tree, node, NULL, NULL)))
        {
            if (tab)
            {
                perform_tab_action(node, item->action);
            }
            else if (source_id)
            {
                row = tkui_list_view_find_item_id(node, source_id);
                if (row >= 0 && !window->state.dead && !node->state.dead &&
                    !window->dialog_blocked && tkui_core_tree_enabled(&tkui_sdl_app_tree, node) &&
                    tkui_core_tree_visible(&tkui_sdl_app_tree, node, NULL, NULL))
                {
                    tkui_list_view_set_item_selected(node, row, 1);
                }
            }
            else if (row < 0)
            {
                perform_action(node, item->action);
            }
            else if (node->state.kind == TKUI_LIST_BOX)
            {
                tkui_list_box_set_item_selected(node, row, 1);
            }
            else
            {
                tkui_list_view_set_item_selected(node, row, 1);
            }
        }
        accesskit_action_request_free(item->action);
        SDL_free(item);
        item = next;
    }
}
