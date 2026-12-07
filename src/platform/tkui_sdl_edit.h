/** @file tkui_sdl_edit.h @brief SDL command input and separate IME composition of the general editor model. */
#ifndef TACTIK_PLATFORM_TKUI_SDL_EDIT_H
#define TACTIK_PLATFORM_TKUI_SDL_EDIT_H
#include "tkui_sdl.h"
#include <tactik/core/tkui_edit_model.h>
#ifdef __cplusplus
extern "C"
{
#endif
/** @brief Owner input handler; borrows the model, but not the window and not the focus. */
typedef struct tkui_sdl_edit tkui_sdl_edit;
/**
 * @brief Reads an independent UTF-8 clipboard snapshot; the callback does not change or destroy the editor/model.
 * @param context Borrowing context from the provider; NULL is allowed by its contract.
 * @param text Required owner modifiable snapshot for release; NULL on error.
 * @return OK or error code; a string with zero lives until release.
 * @note The handler may temporarily cut off the first line; before release the original bytes are restored.
 */
typedef tkui_status (*tkui_sdl_edit_clipboard_read)(void *context, char **text);
/**
 * @brief Copy UTF-8 to the clipboard; callback does not change or destroy the editor/model.
 * @param context Borrowing context from the provider.
 * @param text Borrowed UTF-8 with zero before return; not NULL.
 * @return OK or provider error code.
 */
typedef tkui_status (*tkui_sdl_edit_clipboard_write)(void *context, const char *text);
/**
 * @brief Releases the read snapshot without changing the editor/model.
 * @param context Borrowing context from the provider.
 * @param text The forwarded snapshot read; not NULL.
 * @return Returns nothing; the snapshot no longer belongs to the caller.
 */
typedef void (*tkui_sdl_edit_clipboard_release)(void *context, char *text);

/** @brief Borrowed clipboard service; all three callbacks are required, re-entry is prohibited. */
typedef struct tkui_sdl_edit_clipboard
{
    void *context;
    tkui_sdl_edit_clipboard_read read;
    tkui_sdl_edit_clipboard_write write;
    tkui_sdl_edit_clipboard_release release;
} tkui_sdl_edit_clipboard;

/**
 * @brief Specifies a clipboard provider for system access isolation and failover checks.
 * @param editor Changeable handler; not NULL.
 * @param clipboard Copyable callbacks record with borrowed context or NULL for SDL.
 * @return OK or ARGUMENT; error keeps the old provider.
 * @note By default, tkui_sdl_clipboard_get/set/release_text is used in the UI thread.
 */
tkui_status tkui_sdl_edit_set_clipboard(tkui_sdl_edit *editor,
                                        const tkui_sdl_edit_clipboard *clipboard);
/**
 * @brief Executes an explicit clipboard command without requiring keyboard focus.
 * @param editor Borrowed live UI thread handler; not NULL, held by owner.
 * @param operation 0 - copy, 1 - cut, 2 - paste; other values are prohibited.
 * @return OK or model/clipboard error; password prohibits export, readonly prohibits writing.
 * @note Paste uses the first line; an empty snapshot preserves the selection. The calling code
 * protects the SDK from reentry, cancels preedit, and sends CHANGE after return.
 */
tkui_status tkui_sdl_edit_clipboard_command(tkui_sdl_edit *editor, int operation);

/** @brief Results to the owner of the component; callbacks are called by him after return. */
enum
{
    TKUI_SDL_EDIT_HANDLED = 1,
    TKUI_SDL_EDIT_TEXT = 2,
    TKUI_SDL_EDIT_SELECTION = 4,
    TKUI_SDL_EDIT_PREEDIT = 8,
    TKUI_SDL_EDIT_SUBMIT = 16,
    TKUI_SDL_EDIT_CANCEL = 32
};

/**
 * @brief Creates a handler for a single model without activating the system IME.
 * @param model Borrowed active model before destroy of the handler; not NULL.
 * @param result Required output pointer. Receives an owned object on success or NULL on error.
 * @return OK, ARGUMENT or MEMORY.
 */
tkui_status tkui_sdl_edit_create(tkui_edit_model *model, tkui_sdl_edit **result);
/**
 * @brief Releases the processor and composition, saving the model.
 * @param editor The passed handler is either NULL; no further use allowed.
 * @return Returns nothing; the system text input is completed by the window owner.
 */
void tkui_sdl_edit_destroy(tkui_sdl_edit *editor);
/**
 * @brief Handles an event sent by the owner to the focused editor.
 * @param editor Changeable handler; not NULL, used in the UI thread.
 * @param event Borrowing SDL snapshot before return; not NULL, text is copied.
 * @param actions Mandatory output of executed TKUI_SDL_EDIT_* command bits; 0 for foreign
 * command. TEXT/SELECTION do not guarantee difference of value after no-op; the owner compares
 * the model before sending change events.
 * @return OK or model/memory/arguments error; committed text changes only on TEXT and commands,
 * not on the KEY_DOWN key. During Enter composition, navigation and undo do not change model;
 * Escape, focus lost and hidden cancel preedit.
 * @note The owner routes only events of its window/focus and controls
 * tkui_sdl_text_input/candidate area. Visual bidi-navigation is out yet. Ctrl+C/X/V,
 * Ctrl+Insert, Shift+Insert/Delete use the configured clipboard; error saves the model, but a
 * successful copy of the clipboard on a subsequent Cut failure remains. Paste uses the first
 * line; an empty clipboard saves the model and selection.
 */
tkui_status tkui_sdl_edit_handle(tkui_sdl_edit *editor,
                                 const tkui_sdl_event *event,
                                 unsigned *actions);
/**
 * @brief Reads a single uncommitted composition without changing the committed value.
 * @param editor Borrowed handler; not NULL.
 * @param start Mandatory output of the beginning of the range in the code points, -1 if not.
 * @param length Mandatory output of the range length in code points, -1 if not.
 * @return Borrowing UTF-8 until next handle/destroy; NULL on invalid argument.
 */
const char *tkui_sdl_edit_preedit(const tkui_sdl_edit *editor, int *start, int *length);
#ifdef __cplusplus
}
#endif
#endif
