/** @file tkui_menu_model.h @brief Common ID, topology, navigation and radio groups menu without windows. */
#ifndef TACTIK_CORE_MENU_MODEL_H
#define TACTIK_CORE_MENU_MODEL_H
#include "tactik/tui.h"

#ifdef __cplusplus
extern "C"
{
#endif

/** @brief The item's permanent number is retained after neighbors are removed; item holds copies of the rows. */
typedef struct tkui_menu_node
{
    tkui_menu_item item;
    /* The lines are released by the model; navigation does not change them, item.data is always borrowed. */
    int parent, alive;
    int next_alive, previous_alive, first_child, last_child, next_sibling, previous_sibling;
    /* Integer placement caches do not require GDI/SDL and are reset by the backend when changed. */
    int bar_left, bar_right, popup_top;
} tkui_menu_node;

/** @brief The only record of its own array and strings; core supports links and ownership. */
typedef struct tkui_menu_model
{
    tkui_menu_node *items;
    /* The array covers [item_base, next_item_id]; clear does not reuse the given IDs. */
    int item_count, item_capacity, item_base, next_item_id;
    int first_alive, last_alive, first_root, last_root;
} tkui_menu_model;

/** @brief Independent payload of the command before closing the popup; text own, data borrowed. */
typedef struct tkui_menu_command
{
    int item_id, command_id;
    void *data;
    wchar_t *text;
} tkui_menu_command;

/**
 * @brief Prepares the independent payload of the available command before changing the mark and callback.
 * @param model Borrowed valid model; not NULL.
 * @param id The live ID enabled COMMAND/CHECK/RADIO; SUBMENU/SEPARATOR are not commands.
 * @param command Null or its own previous payload; error retains it.
 * @return OK or ARGUMENT/MEMORY; model remains unchanged, success replaces the previous payload.
 */
tkui_status tkui_core_menu_command_prepare(const tkui_menu_model *model,
                                           int id,
                                           tkui_menu_command *command);

/**
 * @brief Apply the CHECK/RADIO action after preparing the payload, before closing the popup/callback.
 * @param model Mandatory modifiable correct model.
 * @param id Live ID enabled COMMAND/CHECK/RADIO.
 * @return OK or ARGUMENT; without allocation/events, COMMAND does not change state.
 */
tkui_status tkui_core_menu_command_apply(tkui_menu_model *model, int id);

/**
 * @brief Releases the own payload text and reset the record.
 * @param command Null/own previous payload or NULL; recall is allowed.
 * @return Returns nothing; data is not released.
 */
void tkui_core_menu_command_dispose(tkui_menu_command *command);

/**
 * @brief Initializes the model without allocating memory or system resources.
 * @param model A mandatory record without its owned resources; the old array is not released.
 * @return Returns nothing; model is empty, chains have sentinel -1, first ID is 0.
 */
void tkui_core_menu_model_init(tkui_menu_model *model);

/**
 * @brief Creates an independent custom copy of the model for atomic preparation of UI changes.
 * @param source Borrowed valid model with its own strings; not NULL.
 * @param result A valid initialized model is required; the old ownership is replaced only on
 * success. Except for source==result, the ownership of the two models must not overlap.
 * @return OK or ARGUMENT/MEMORY; failure preserves both models, data remains borrowed.
 * @note Preserves persistent IDs, deleted record skips, array backup, topology, and caches.
 * source==result does not successfully change anything and does not allocate memory.
 */
tkui_status tkui_core_menu_model_clone(const tkui_menu_model *source, tkui_menu_model *result);

/**
 * @brief Copy the properties and three wchar_t strings through the CRT/TUI allocator without backend.
 * @param source Borrowing properties of the valid kind; are not NULL, NULL strings mean empty.
 * @param copy Mandatory exit without own resources; changes only on success.
 * @return OK or ARGUMENT/MEMORY; enabled/checked normalizes, data remains borrowed.
 * @note Successful strings belong to copy before tkui_core_menu_item_dispose; locale is not used.
 */
tkui_status tkui_core_menu_item_copy(const tkui_menu_item *source, tkui_menu_item *copy);

/**
 * @brief Releases the lines of the copy item without affecting the borrowed data.
 * @param item The own entry of tkui_core_menu_item_copy is either null; not NULL.
 * @return Returns nothing; the record is reset, re-release is allowed.
 */
void tkui_core_menu_item_dispose(tkui_menu_item *item);

/**
 * @brief Checks whether the following ID can be issued without changing the model and allocations.
 * @param model Borrowed valid model; not NULL.
 * @param parent The live SUBMENU ID or -1 for the root.
 * @return OK, ARGUMENT for wrong parent or MEMORY when array ID/size is exhausted.
 */
tkui_status tkui_core_menu_can_append(const tkui_menu_model *model, int parent);

/**
 * @brief Reserves the next item until the previous popup panel is permanently closed.
 * @param model Required valid modifiable model; strings and IDs are not changed.
 * @param parent The live SUBMENU ID or -1 for the root.
 * @return OK or ARGUMENT/MEMORY; failure saves the model, success can only override storage.
 * The next append_owned of a valid item does not allocate memory if the model remains
 * unchanged.
 */
tkui_status tkui_core_menu_prepare_append(tkui_menu_model *model, int parent);

/**
 * @brief Adds the pre-copied properties after the array is successfully expanded.
 * @param model Mandatory modifiable correct model.
 * @param parent Live SUBMENU ID or -1 for root; depth not greater than 31.
 * @param item A separate copy of item_copy, not inside the model; consumed on success.
 * @param id Requires the output of a new persistent ID; saved on failure.
 * @return OK or ARGUMENT/MEMORY; if failed, model/item/id is not changed, callback is not called.
 */
tkui_status tkui_core_menu_append_owned(tkui_menu_model *model,
                                        int parent,
                                        tkui_menu_item *item,
                                        int *id);

/**
 * @brief Replaces the properties of the live item without changing the ID, kind and topology.
 * @param model Mandatory modifiable correct model.
 * @param id The ID of an existing live item.
 * @param item An independent own copy of the former kind; not inside the model, consumed on success.
 * @return OK or ARGUMENT; error saves model/item, successful call updates radio group.
 */
tkui_status tkui_core_menu_replace_owned(tkui_menu_model *model, int id, tkui_menu_item *item);

/**
 * @brief Removes the branch and all its items, while retaining the sequence of permanent IDs.
 * @param model A mandatory modifiable valid model with its own strings.
 * @param id The live root ID of the branch being deleted.
 * @return OK or ARGUMENT; no allocations/events, no data released, empty array deleted.
 */
tkui_status tkui_core_menu_remove(tkui_menu_model *model, int id);

/**
 * @brief Releases all items and delete history, keeping next_item_id.
 * @param model A valid model with its own strings or an empty entry is required.
 * @return Returns nothing; data is not released, the next ID does not reuse the old ones.
 */
void tkui_core_menu_clear(tkui_menu_model *model);

/**
 * @brief Frees all rows/array and returns the model to its original state.
 * @param model A valid model or already released/initialized record is required.
 * @return Returns nothing; data is not released, recall is safe.
 */
void tkui_core_menu_model_dispose(tkui_menu_model *model);

/**
 * @brief Addresses an existing record by a persistent ID without re-searching.
 * @param model Borrowed model with valid array; not NULL.
 * @param item ID in [item_base, next_item_id]; the animation checks the calling code.
 * @return Borrowed record; ownership of array and strings remains unchanged.
 */
static inline tkui_menu_node *tkui_core_menu_node_at(const tkui_menu_model *model, int item)
{
    return &model->items[item - model->item_base];
}

/**
 * @brief Verifies that the persistent ID is relevant to the live record of the model.
 * @param model Borrowing valid model or NULL.
 * @param item Arbitrary ID; negative/deleted/unissued are rejected.
 * @return 1 for live item, otherwise 0; no allocations.
 */
int tkui_core_menu_has_item(const tkui_menu_model *model, int item);

/**
 * @brief Checks the availability of a selection without referring to the window.
 * @param model Borrowing valid model or NULL.
 * @param item Arbitrary ID.
 * @return 1 for live enabled item, except SEPARATOR, otherwise 0.
 */
int tkui_core_menu_selectable(const tkui_menu_model *model, int item);

/**
 * @brief Checks the parent SUBMENU and depth before adding a child item.
 * @param model Borrowed valid model; not NULL.
 * @param parent The live SUBMENU ID or -1 for the root; ancestors must be live SUBMENUs.
 * @return 1 for chains shorter than 32 levels, otherwise 0; no memory is allocated.
 */
int tkui_core_menu_parent_valid(const tkui_menu_model *model, int parent);

/**
 * @brief Unchecks the remaining RADIO checkboxes with the same parent and radio_group.
 * @param model Mandatory modifiable correct model.
 * @param selected The ID of the live item; if it is not RADIO, nothing changes.
 * @return Nothing is returned; events are not called, disabled items are also included in the group.
 */
void tkui_core_menu_radio_group(tkui_menu_model *model, int selected);

/**
 * @brief Checks the membership of a branch item, including the parent itself.
 * @param model Borrowed valid model; not NULL, depth limited by parent_valid.
 * @param item The live item ID or -1 for an empty string.
 * @param ancestor The ID of the alleged ancestor.
 * @return 1 if match or branch belonging, otherwise 0; no allocations.
 */
int tkui_core_menu_item_descends(const tkui_menu_model *model, int item, int ancestor);

/**
 * @brief Finds the next accessible point of one level with a cross-over.
 * @param model Borrowed valid model; not NULL.
 * @param parent The live SUBMENU ID or -1 for the root.
 * @param current Current item ID or -1/remote/other level to start from the edge.
 * @param direction 1 forward or -1 backward; other values are not allowed.
 * @return The ID of the available item or -1 if no matching items; no allocations.
 */
int tkui_core_menu_next(const tkui_menu_model *model, int parent, int current, int direction);

#ifdef __cplusplus
}
#endif
#endif
