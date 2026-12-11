/** @file tkui_sdl_accessibility.c @brief Common widget tree for UI Automation and AT-SPI. */
#include "tkui_sdl_accessibility.h"
#include "tkui_sdl_app_internal.h"
#include "tkui_sdl_app_button_internal.h"
#include "tkui_sdl_app_edit_internal.h"
#include "tkui_sdl_app_list_internal.h"
#include "tkui_sdl_app_tab_internal.h"
#include "tkui_sdl_app_tree_internal.h"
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
    uint64_t snapshots;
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
 * @brief Keeps semantic IDs for existing indices when resizing a model ID array.
 * @param ids The owner array is either NULL, not NULL as output.
 * @param count Requires output of the current number of numbers.
 * @param required Required non-negative length of the internal model.
 * @return 1 for success, 0 for failure of allocation, then the previous numbers are retained.
 */
static int ensure_ids(uint64_t **ids, int *count, int required)
{
    if (*count != required)
    {
        if ((size_t)required > SIZE_MAX / sizeof(**ids))
        {
            return 0;
        }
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
 * @brief Assigns a stable ID to a TreeView item within the owning accessibility tree.
 * @param node Borrowed live TreeView with the ID array already sized, not NULL.
 * @param index Permanent model item ID within the allocated array.
 * @return Nonzero semantic ID, retained until the tree is destroyed.
 */
static uint64_t tree_item_id(tkui_widget *node, int index)
{
    uint64_t *id = &node->tree->semantic_items[index];
    if (!*id)
    {
        *id = ++node->state.app->last_semantic_id;
    }
    return *id;
}

/**
 * @brief Adds the expanded model hierarchy, with bounds for the rows that are on screen.
 * @param node Borrowed live TreeView, not NULL.
 * @param parent Borrowed tree builder, not NULL.
 * @param update Borrowed snapshot that takes ownership of built nodes, not NULL.
 * @return No return value. Omits model nodes when allocating their ID array fails.
 */
static void add_tree(tkui_widget *node,
                     accesskit_node_builder *parent,
                     accesskit_tree_update *update)
{
    tkui_sdl_tree_resources *tree = node->tree;
    const tkui_tree_model *model = &tree->model;
    tkui_tree_view_selection_mode mode = node->state.tree_view.selection_mode;
    int enabled = tkui_core_tree_enabled(&tkui_sdl_app_tree, node);
    if (!ensure_ids(&tree->semantic_items, &tree->semantic_count, model->next_id))
    {
        return;
    }
    if (mode == TKUI_TREE_VIEW_MULTIPLE_SELECTION)
    {
        accesskit_node_builder_set_multiselectable(parent);
    }
    for (int root = model->first; root >= 0; root = model->items[root].next)
    {
        accesskit_node_builder_push_child(parent, tree_item_id(node, root));
    }
    for (int row = 0; row < tree->projection.count; ++row)
    {
        int index = tree->projection.rows[row].item;
        const tkui_core_tree_item *item = &model->items[index];
        int branch = item->first_child >= 0 || item->has_children_hint;
        int toggle_branch = 0;
#ifndef _WIN32
        /* AT-SPI exposes the default action instead of a separate ExpandCollapse pattern. */
        toggle_branch = branch;
#endif
        accesskit_node_builder *builder = accesskit_node_builder_new(ACCESSKIT_ROLE_TREE_ITEM);
        tkui_core_rect box;
        accesskit_node_builder_set_name(builder, item->text);
        accesskit_node_builder_set_level(builder, (size_t)item->depth + 1);
        if (!enabled)
        {
            accesskit_node_builder_set_disabled(builder);
        }
        else
        {
            accesskit_node_builder_add_action(builder, ACCESSKIT_ACTION_FOCUS);
            accesskit_node_builder_add_action(builder, ACCESSKIT_ACTION_SCROLL_INTO_VIEW);
        }
        if (tkui_sdl_tree_view_text_rect(tree->view, index, &box) == TKUI_OK)
        {
            accesskit_node_builder_set_bounds(
                builder, (accesskit_rect){ box.left, box.top, box.right, box.bottom });
        }
        if (mode != TKUI_TREE_VIEW_NONE_SELECTION)
        {
            accesskit_node_builder_set_selected(builder,
                                                mode == TKUI_TREE_VIEW_SINGLE_SELECTION
                                                    ? node->state.tree_view.current == index
                                                    : item->selection_state == TKUI_TREE_CHECKED);
        }
        if (branch)
        {
            accesskit_node_builder_set_expanded(builder, item->expanded != 0);
            if (enabled)
            {
                accesskit_node_builder_add_action(
                    builder, item->expanded ? ACCESSKIT_ACTION_COLLAPSE : ACCESSKIT_ACTION_EXPAND);
            }
        }
        if (enabled && (toggle_branch || mode != TKUI_TREE_VIEW_NONE_SELECTION))
        {
            accesskit_node_builder_add_action(builder, ACCESSKIT_ACTION_DEFAULT);
            accesskit_node_builder_set_default_action_verb(
                builder,
                toggle_branch ? ACCESSKIT_DEFAULT_ACTION_VERB_CLICK
                              : ACCESSKIT_DEFAULT_ACTION_VERB_SELECT);
        }
        if (item->expanded)
        {
            for (int child = item->first_child; child >= 0; child = model->items[child].next)
            {
                accesskit_node_builder_push_child(builder, tree_item_id(node, child));
            }
        }
        accesskit_tree_update_push_node(
            update, tree_item_id(node, index), accesskit_node_builder_build(builder));
    }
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
 * @brief Positions a list row, cell or header using the geometry of the painted viewport.
 * @param node Borrowed live list, not NULL.
 * @param item Borrowed semantic node under construction, not NULL.
 * @param row Zero-based row, or -1 for a header.
 * @param column Zero-based logical column.
 * @param part Which part of the list to locate.
 * @return No return value. Offscreen items keep their default bounds.
 */
static void set_list_bounds(const tkui_widget *node,
                            accesskit_node_builder *item,
                            int row,
                            int column,
                            tkui_list_view_hit_part part)
{
    tkui_pixel_rect box;
    if (tkui_sdl_list_view_rect(node->list->view, row, column, part, &box) == TKUI_OK)
    {
        double x = (double)node->state.layout_bounds.left + box.x;
        double y = (double)node->state.layout_bounds.top + box.y;
        accesskit_rect bounds = { x, y, x + box.width, y + box.height };
        accesskit_node_builder_set_bounds(item, bounds);
    }
}

/**
 * @brief Publishes the cached virtual cells in visual column order.
 * @param node Borrowed live list, not NULL.
 * @param row Borrowed row builder, not NULL.
 * @param update Borrowed snapshot which takes ownership of built nodes, not NULL.
 * @param ids Borrowed IDs indexed by logical column, with 0 for a new cell.
 * @param position Zero-based absolute row index in the source.
 * @return No return value. Columns with no cached text are omitted.
 */
static void add_source_cells(tkui_widget *node,
                             accesskit_node_builder *row,
                             accesskit_tree_update *update,
                             uint64_t *ids,
                             int position)
{
    tkui_sdl_app_list *list = node->list;
    for (int visual = 0; visual < list->model.column_count; ++visual)
    {
        int column = list->model.columns[visual].order;
        const char *text = tkui_sdl_list_view_virtual_cell(list->view, position, column);
        if (!text)
        {
            continue;
        }
        if (!ids[column])
        {
            ids[column] = ++node->state.app->last_semantic_id;
        }
        accesskit_node_builder *cell = accesskit_node_builder_new(ACCESSKIT_ROLE_CELL);
        accesskit_node_builder_set_name(cell, text);
        accesskit_node_builder_set_description(cell, list->model.columns[column].text);
        accesskit_node_builder_set_row_index(cell, (size_t)position);
        accesskit_node_builder_set_column_index(cell, (size_t)visual);
        set_list_bounds(node, cell, position, column, TKUI_LIST_VIEW_HIT_CELL);
        accesskit_node_builder_push_child(row, ids[column]);
        accesskit_tree_update_push_node(update, ids[column], accesskit_node_builder_build(cell));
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
    int columns = list->model.column_count;
    int first, end, count = 0;
    tkui_sdl_list_view_visible_rows(list->view, &first, &end);
    size_t visible = (size_t)(end - first);
    if (visible && visible <= SIZE_MAX / sizeof(*rows) &&
        (size_t)columns <= (SIZE_MAX / visible - sizeof(*rows)) / sizeof(uint64_t))
    {
        rows = tkui_alloc(visible * (sizeof(*rows) + (size_t)columns * sizeof(uint64_t)));
    }
    if (rows)
    {
        for (int position = first; position < end; ++position)
        {
            uint64_t *cells = (uint64_t *)(rows + visible) + (size_t)count * columns;
            tkui_sdl_list_semantic_row row = { 0, 0, cells };
            int selected;
            const char *name =
                tkui_sdl_list_view_virtual_row(list->view, position, &row.source_id, &selected);
            accesskit_node_builder *item;
            if (!name || !row.source_id)
            {
                continue;
            }
            memset(cells, 0, (size_t)columns * sizeof(*cells));
            if (list->semantic_source_count)
            {
                tkui_sdl_list_semantic_row *previous = bsearch(&row,
                                                               list->semantic_source_rows,
                                                               (size_t)list->semantic_source_count,
                                                               sizeof(*rows),
                                                               compare_source_rows);
                if (previous && previous->semantic_id)
                {
                    row.semantic_id = previous->semantic_id;
                    int shared = columns < list->semantic_source_columns
                                     ? columns
                                     : list->semantic_source_columns;
                    memcpy(cells, previous->cells, (size_t)shared * sizeof(*cells));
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
            set_list_bounds(node, item, position, 0, TKUI_LIST_VIEW_HIT_ROW);
            add_source_cells(node, item, update, cells, position);
            accesskit_node_builder_push_child(parent, row.semantic_id);
            accesskit_tree_update_push_node(
                update, row.semantic_id, accesskit_node_builder_build(item));
        }
        qsort(rows, (size_t)count, sizeof(*rows), compare_source_rows);
    }
    tkui_free(list->semantic_source_rows);
    list->semantic_source_rows = rows;
    list->semantic_source_count = count;
    list->semantic_source_columns = columns;

    /* A finite set of actions lets clients reach new rows without materializing the source. */
    for (int forward = 0; end > first && forward < 2; ++forward)
    {
        uint64_t *id = &list->semantic_scroll[forward];
        accesskit_node_builder *button = accesskit_node_builder_new(ACCESSKIT_ROLE_BUTTON);
        if (!*id)
        {
            *id = ++node->state.app->last_semantic_id;
        }
        accesskit_node_builder_set_name(button, forward ? "Show next rows" : "Show previous rows");
        if ((forward ? end < list->source_count : first > 0) &&
            tkui_core_tree_enabled(&tkui_sdl_app_tree, node))
        {
            accesskit_node_builder_add_action(button, ACCESSKIT_ACTION_DEFAULT);
            accesskit_node_builder_set_default_action_verb(button,
                                                           ACCESSKIT_DEFAULT_ACTION_VERB_CLICK);
        }
        else
        {
            accesskit_node_builder_set_disabled(button);
        }
        accesskit_node_builder_push_child(parent, *id);
        accesskit_tree_update_push_node(update, *id, accesskit_node_builder_build(button));
    }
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
            set_list_bounds(node,
                            item,
                            headers ? -1 : position,
                            column,
                            headers ? TKUI_LIST_VIEW_HIT_HEADER : TKUI_LIST_VIEW_HIT_ROW);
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
 * @brief Builds a separate text run for one logical editor line, including its line ending.
 * @param text Borrowed NUL-terminated line, not NULL.
 * @param bytes UTF-8 length excluding NUL.
 * @param scratch Borrowed workspace of at least twice bytes plus bytes/8 + 1.
 * @return Owned AccessKit text node. Character indices count Unicode scalars.
 */
static accesskit_node *code_text_line(const char *text, size_t bytes, uint8_t *scratch)
{
    uint8_t *lengths = scratch, *word_lengths = lengths + bytes, *breaks = word_lengths + bytes;
    size_t offset = 0, count = 0, words = 0, word_start = 0;
    accesskit_node_builder *line = accesskit_node_builder_new(ACCESSKIT_ROLE_INLINE_TEXT_BOX);
    int has_words = tkui_word_grapheme_bits(text, bytes, breaks);
    while (offset < bytes)
    {
        uint32_t scalar;
        size_t length =
            tkui_utf8_decode_scalar((const unsigned char *)text + offset, bytes - offset, &scalar);
        lengths[count++] = (uint8_t)length;
        offset += length;
        if (offset == bytes || count - word_start == UINT8_MAX ||
            (has_words && (breaks[offset / 8] & (1u << (offset % 8)))))
        {
            word_lengths[words++] = (uint8_t)(count - word_start);
            word_start = count;
        }
    }
    accesskit_node_builder_set_value(line, text);
    accesskit_node_builder_set_character_lengths(line, count, lengths);
    accesskit_node_builder_set_word_lengths(line, words, word_lengths);
    return accesskit_node_builder_build(line);
}

/**
 * @brief Converts a model byte offset to a position on a published semantic line.
 * @param code Borrowed live editor with current semantic text, not NULL.
 * @param byte UTF-8 byte offset within the document.
 * @return Text position containing the line ID and its Unicode scalar offset.
 */
static accesskit_text_position code_text_position(const tkui_sdl_code_editor *code, size_t byte)
{
    size_t line = tkui_code_document_line_at(code->document, byte);
    size_t first = tkui_code_document_line_start(code->document, line);
    accesskit_text_position position = { code->semantic_children[line], 0 };
    for (size_t i = first; i < byte; ++i)
    {
        if (((unsigned char)code->semantic_text[i] & 0xC0) != 0x80)
        {
            ++position.character_index;
        }
    }
    return position;
}

/**
 * @brief Reserves space for the published line IDs without changing their order.
 * @param code Borrowed live editor, not NULL.
 * @param lines Required capacity in logical lines.
 * @return 1 on success, or 0 on allocation failure with the previous array intact.
 */
static int reserve_code_lines(tkui_sdl_code_editor *code, size_t lines)
{
    if (lines > code->semantic_capacity)
    {
        size_t limit = SIZE_MAX / sizeof(*code->semantic_children);
        if (lines > limit)
        {
            return 0;
        }
        size_t capacity = lines + (lines / 2 <= limit - lines ? lines / 2 : 0);
        uint64_t *children = tkui_alloc(capacity * sizeof(*children));
        if (!children)
        {
            return 0;
        }
        if (code->semantic_lines)
        {
            memcpy(children, code->semantic_children, code->semantic_lines * sizeof(*children));
        }
        tkui_free(code->semantic_children);
        code->semantic_children = children;
        code->semantic_capacity = capacity;
    }
    return 1;
}

/**
 * @brief Publishes the multiline value, per-line ranges and primary selection of a CodeEditor.
 * @param node Borrowed live editor, not NULL.
 * @param state Attached adapter, not NULL, recording the current snapshot number.
 * @param builder Borrowed editor node, not NULL.
 * @param update Borrowed snapshot that takes ownership of built nodes, not NULL.
 * @return No return value. If line workspace allocation fails, the plain value is still published.
 */
static void add_code_text(tkui_widget *node,
                          const tkui_accessibility *state,
                          accesskit_node_builder *builder,
                          accesskit_tree_update *update)
{
    tkui_sdl_code_editor *code = node->code;
    uint64_t revision = tkui_code_document_revision(code->document);
    size_t size = tkui_code_document_length(code->document);
    size_t lines = tkui_code_document_line_count(code->document);
    int changed = !code->semantic_text || code->semantic_revision != revision;
    int reuse =
        code->semantic_token == state->token && code->semantic_snapshot + 1 == state->snapshots;
    char *text = changed ? tkui_alloc(size + 1) : code->semantic_text;
    if (code->read_only)
    {
        accesskit_node_builder_set_read_only(builder);
    }
    if (!text)
    {
        return;
    }
    if (changed)
    {
        tkui_code_document_read(code->document, 0, text, size);
        text[size] = '\0';
    }
    accesskit_node_builder_set_value(builder, text);
    if (!code->read_only)
    {
        accesskit_node_builder_add_action(builder, ACCESSKIT_ACTION_SET_VALUE);
    }
    if (changed || !reuse)
    {
        size_t first_line = 0, last_line = lines, old_last_line = code->semantic_lines;
        size_t start = 0, scan_end = size;
        size_t change_start, old_end, new_end;
        int adjacent = reuse && code->semantic_revision + 1 == revision &&
                       tkui_code_document_change(code->document, &change_start, &old_end, &new_end);
        if (adjacent)
        {
            if (lines != code->semantic_lines && !change_start && old_end == code->semantic_size &&
                new_end == size)
            {
                /* Undo and redo report the whole document. Recover the shared prefix and suffix. */
                while (change_start < old_end && change_start < new_end &&
                       code->semantic_text[change_start] == text[change_start])
                {
                    ++change_start;
                }
                while (old_end > change_start && new_end > change_start &&
                       code->semantic_text[old_end - 1] == text[new_end - 1])
                {
                    --old_end;
                    --new_end;
                }
            }
            first_line = tkui_code_document_line_at(code->document, change_start);
            last_line = tkui_code_document_line_at(code->document, new_end);
            /* The shared suffix starts in an unchanged line only if both ends are at line starts. */
            if ((old_end && code->semantic_text[old_end - 1] != '\n') ||
                (new_end && text[new_end - 1] != '\n'))
            {
                ++last_line;
            }
            old_last_line = code->semantic_lines - (lines - last_line);
            start = tkui_code_document_line_start(code->document, first_line);
            scan_end = tkui_code_document_line_start(code->document, last_line);
        }
        size_t widest = 0, line_start = start;
        for (size_t end = start; end < scan_end; ++end)
        {
            if (text[end] == '\n')
            {
                if (end + 1 - line_start > widest)
                {
                    widest = end + 1 - line_start;
                }
                line_start = end + 1;
            }
        }
        if (scan_end - line_start > widest)
        {
            widest = scan_end - line_start;
        }
        uint8_t *scratch = widest < SIZE_MAX / 4 ? SDL_malloc(widest * 4 + 1) : NULL;
        if (!scratch || !reserve_code_lines(code, lines))
        {
            SDL_free(scratch);
            if (changed)
            {
                tkui_free(text);
            }
            return;
        }
        uint64_t *children = code->semantic_children;
        if (adjacent && last_line != old_last_line)
        {
            memmove(children + last_line,
                    children + old_last_line,
                    (lines - last_line) * sizeof(*children));
        }
        for (size_t line = old_last_line; line < last_line; ++line)
        {
            children[line] = ++node->state.app->last_semantic_id;
        }
        size_t previous = 0;
        for (size_t line = first_line; line < last_line; ++line)
        {
            char *newline = memchr(text + start, '\n', size - start);
            size_t end = newline ? (size_t)(newline - text) + 1 : size;
            size_t bytes = end - start;
            size_t old_bytes = 0;
            if (!adjacent && reuse && line < code->semantic_lines)
            {
                const char *old_newline =
                    memchr(code->semantic_text + previous, '\n', code->semantic_size - previous);
                old_bytes = old_newline ? (size_t)(old_newline - code->semantic_text) + 1 - previous
                                        : code->semantic_size - previous;
            }
            if (adjacent || !reuse || line >= code->semantic_lines || bytes != old_bytes ||
                memcmp(text + start, code->semantic_text + previous, bytes))
            {
                /* The C builder copies the NUL-terminated run synchronously. */
                char after = text[end];
                text[end] = '\0';
                accesskit_tree_update_push_node(
                    update, children[line], code_text_line(text + start, bytes, scratch));
                text[end] = after;
            }
            previous += old_bytes;
            start = end;
        }
        SDL_free(scratch);
    }
    if (changed)
    {
        tkui_free(code->semantic_text);
        code->semantic_text = text;
        code->semantic_size = size;
        code->semantic_revision = revision;
    }
    code->semantic_snapshot = state->snapshots;
    code->semantic_token = state->token;
    code->semantic_lines = lines;
    accesskit_node_builder_set_children(builder, lines, code->semantic_children);
    tkui_code_selection selected = tkui_code_document_selection(code->document, 0);
    accesskit_text_selection selection = { code_text_position(code, selected.anchor),
                                           code_text_position(code, selected.caret) };
    accesskit_node_builder_set_text_selection(builder, selection);
    accesskit_node_builder_add_action(builder, ACCESSKIT_ACTION_SET_TEXT_SELECTION);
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
        add_code_text(node, window->accessibility, builder, update);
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
    if (node->tree)
    {
        add_tree(node, builder, update);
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
 * @brief Resolves keyboard focus to the active tab header or current TreeView item.
 * @param node Borrowed visible focused widget, not NULL.
 * @return Application-local semantic focus ID, allocating an ID on first use.
 */
static uint64_t focus_id(tkui_widget *node)
{
    if (node->tree)
    {
        int current = node->state.tree_view.current;
        if (tkui_core_tree_projection_index(&node->tree->projection, current) >= 0 &&
            current < node->tree->semantic_count && node->tree->semantic_items[current])
        {
            return node->tree->semantic_items[current];
        }
    }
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
    ++window->accessibility->snapshots;
    tkui_widget *node;
    tkui_widget *focused = tkui_core_tree_find(&tkui_sdl_app_tree, window, window->input.focused);
    uint64_t root = semantic_id(window, 0);
    accesskit_tree_update *update = accesskit_tree_update_with_focus(root);
    accesskit_tree *tree = accesskit_tree_new(root);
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
    if (focused && tkui_core_tree_visible(&tkui_sdl_app_tree, focused, NULL, NULL))
    {
        accesskit_tree_update_set_focus(update, focus_id(focused));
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
 * @return Nonzero if the active adapter requested a snapshot, zero otherwise.
 */
int tkui_accessibility_update(tkui_window *window)
{
    tkui_accessibility *state = window->accessibility;
    if (!state)
    {
        return 0;
    }
    uint64_t previous = state->snapshots;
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
    return state->snapshots != previous;
}

/**
 * @brief Maps a published line and scalar index back to the current document's grapheme boundary.
 * @param code Borrowed editor whose semantic revision is current, not NULL.
 * @param position Position received from the platform text provider.
 * @return UTF-8 byte offset, or SIZE_MAX when the line or scalar index is invalid.
 */
static size_t code_selection_byte(const tkui_sdl_code_editor *code,
                                  accesskit_text_position position)
{
    size_t line = 0;
    while (line < code->semantic_lines && code->semantic_children[line] != position.node)
    {
        ++line;
    }
    if (line == code->semantic_lines)
    {
        return SIZE_MAX;
    }
    size_t byte = tkui_code_document_line_start(code->document, line);
    size_t end = tkui_code_document_line_start(code->document, line + 1);
    for (size_t index = 0; index < position.character_index; ++index)
    {
        uint32_t scalar;
        if (byte == end)
        {
            return SIZE_MAX;
        }
        byte += tkui_utf8_decode_scalar(
            (const unsigned char *)code->semantic_text + byte, end - byte, &scalar);
    }
    line = tkui_code_document_line_at(code->document, byte);
    return tkui_code_document_offset(
        code->document, line, tkui_code_document_column(code->document, byte));
}

/**
 * @brief Applies the directional selection requested by a platform text client.
 * @param document Borrowed live CodeEditor document, not NULL.
 * @param context Borrowed converted selection for the duration of this call, not NULL.
 * @return Document status. An unsuccessful selection leaves the existing selections intact.
 */
static tkui_status set_code_selection(tkui_code_document *document, void *context)
{
    return tkui_code_document_set_selections(document, context, 1);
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
    else if (action->action == ACCESSKIT_ACTION_SET_TEXT_SELECTION && node->code &&
             action->data.has_value &&
             action->data.value.tag == ACCESSKIT_ACTION_DATA_SET_TEXT_SELECTION)
    {
        tkui_sdl_code_editor *code = node->code;
        accesskit_text_selection range = action->data.value.set_text_selection;
        if (code->semantic_text &&
            code->semantic_revision == tkui_code_document_revision(code->document))
        {
            tkui_code_selection selection = { code_selection_byte(code, range.anchor),
                                              code_selection_byte(code, range.focus) };
            if (selection.anchor != SIZE_MAX && selection.caret != SIZE_MAX)
            {
                tkui_code_editor_apply(node, set_code_selection, &selection);
            }
        }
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
 * @brief Routes an accessible TreeView item action through the public controller.
 * @param node Borrowed live enabled TreeView, not NULL, retained by dispatch.
 * @param index Model ID of a currently exposed item.
 * @param action Supported system action. Unknown actions have no effect.
 * @return No return value. The action may emit events and remove the widget.
 */
static void perform_tree_action(tkui_widget *node, int index, accesskit_action action)
{
    const tkui_core_tree_item *item = tkui_core_tree_model_item(&node->tree->model, index);
    if (!item || tkui_core_tree_projection_index(&node->tree->projection, index) < 0)
    {
        return;
    }
    if (action == ACCESSKIT_ACTION_FOCUS)
    {
        if (tkui_tree_view_set_current_item(node, index) == TKUI_OK && !node->state.dead)
        {
            tkui_focus(node);
        }
    }
    else if (action == ACCESSKIT_ACTION_SCROLL_INTO_VIEW)
    {
        tkui_tree_view_ensure_visible(node, index);
    }
    else if (action == ACCESSKIT_ACTION_EXPAND || action == ACCESSKIT_ACTION_COLLAPSE)
    {
        if (item->first_child >= 0 || item->has_children_hint)
        {
            tkui_tree_view_set_expanded(node, index, action == ACCESSKIT_ACTION_EXPAND);
        }
    }
    else if (action == ACCESSKIT_ACTION_DEFAULT)
    {
#ifndef _WIN32
        if (item->first_child >= 0 || item->has_children_hint)
        {
            tkui_tree_view_set_expanded(node, index, !item->expanded);
            return;
        }
#endif
        tkui_tree_view_set_item_selected(node, index, 1);
    }
}

/**
 * @brief Reveals an adjacent page of a source-backed list without changing selection.
 * @param node Borrowed live enabled list using an external data source, not NULL.
 * @param forward Nonzero to reveal the next page, zero for the previous page.
 * @return No return value. The scroll may invoke source callbacks.
 */
static void perform_source_scroll(tkui_widget *node, int forward)
{
    int first, end;
    tkui_list_layout layout;
    tkui_sdl_list_view_visible_rows(node->list->view, &first, &end);
    if (end > first && (forward ? end < node->list->source_count : first > 0) &&
        tkui_sdl_list_view_metrics(node->list->view, &layout) == TKUI_OK)
    {
        /* Match ensure_visible's full row count so a partially clipped row does not shift a page. */
        int page = (layout.body.bottom - layout.body.top) / layout.row_height;
        page = page > 0 ? page : 1;
        int64_t target = forward ? first + 2 * (int64_t)page - 1 : first - page;
        if (target < 0)
        {
            target = 0;
        }
        if (target >= node->list->source_count)
        {
            target = node->list->source_count - 1;
        }
        tkui_list_view_ensure_visible(node, (int)target);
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
        int tree_item = -1;
        int source_scroll = -1;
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
            if (node->tree)
            {
                for (int index = 0; index < node->tree->semantic_count; ++index)
                {
                    if (node->tree->semantic_items[index] == item->action->target)
                    {
                        tree_item = index;
                        break;
                    }
                }
                if (tree_item >= 0)
                {
                    break;
                }
            }
            if (node->list && item->action->action == ACCESSKIT_ACTION_DEFAULT)
            {
                int index;
                if (node->state.list.source_active)
                {
                    for (int direction = 0; direction < 2; ++direction)
                    {
                        if (node->list->semantic_scroll[direction] == item->action->target)
                        {
                            source_scroll = direction;
                            break;
                        }
                    }
                    if (source_scroll >= 0)
                    {
                        break;
                    }
                }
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
            else if (tree_item >= 0)
            {
                perform_tree_action(node, tree_item, item->action->action);
            }
            else if (source_scroll >= 0)
            {
                perform_source_scroll(node, source_scroll);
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
