/** @file tkui_sdl_edit.c @brief The SDL TEXT/COMPOSITION path to the common model without premature commit. */
#include "tkui_sdl_edit.h"
#include "tactik/tkui_unicode.h"
#include <string.h>

/** @brief Committed text lives in the model; preedit has an independent lifetime. */
struct tkui_sdl_edit
{
    tkui_edit_model *model;
    char *preedit;
    int start, length;
    tkui_sdl_edit_clipboard clipboard;
};

/**
 * @brief Converts system clipboard errors to the general editor status.
 * @param status The result of the SDL service.
 * @return The corresponding general error code or OK.
 */
static tkui_status sdl_edit_status(tkui_sdl_status status)
{
    if (status == TKUI_SDL_OK)
    {
        return TKUI_OK;
    }
    if (status == TKUI_SDL_MEMORY)
    {
        return TKUI_ERROR_MEMORY;
    }
    if (status == TKUI_SDL_THREAD)
    {
        return TKUI_ERROR_THREAD;
    }
    return TKUI_ERROR_PLATFORM;
}

/**
 * @brief Copy service callbacks or return the handler to the system SDL.
 * @param editor Changeable handler; not NULL.
 * @param clipboard Borrowed entry of mandatory callbacks or NULL for SDL.
 * @return OK or ARGUMENT without changing the settings.
 */
tkui_status tkui_sdl_edit_set_clipboard(tkui_sdl_edit *editor,
                                        const tkui_sdl_edit_clipboard *clipboard)
{
    if (!editor || (clipboard && (!clipboard->read || !clipboard->write || !clipboard->release)))
    {
        return TKUI_ERROR_ARGUMENT;
    }
    if (clipboard)
    {
        editor->clipboard = *clipboard;
    }
    else
    {
        memset(&editor->clipboard, 0, sizeof(editor->clipboard));
    }
    return TKUI_OK;
}

/**
 * @brief Performs copy/cut/paste with password export prohibited and text saving on error.
 * @param editor Changeable UI thread handler; not NULL, held by owner.
 * @param operation 0 for Copy, 1 for Cut, 2 for Paste; other values are prohibited.
 * @return OK or error; successful clipboard writing is saved if Cut fails.
 * @note Paste inserts the first line; an empty line preserves the selection. SDK guard sets the owner.
 */
tkui_status tkui_sdl_edit_clipboard_command(tkui_sdl_edit *editor, int operation)
{
    tkui_sdl_edit_clipboard *clipboard;
    char *text = NULL;
    tkui_status status;
    size_t first, last;
    if (!editor || operation < 0 || operation > 2)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    clipboard = &editor->clipboard;
    if (operation != 2 && tkui_edit_model_is_password(editor->model))
    {
        return TKUI_ERROR_VALIDATION;
    }
    if (operation && tkui_edit_model_is_read_only(editor->model))
    {
        return TKUI_ERROR_VALIDATION;
    }
    if (operation == 2)
    {
        status = clipboard->read ? clipboard->read(clipboard->context, &text)
                                 : sdl_edit_status(tkui_sdl_clipboard_get(&text));
        if (status == TKUI_OK && text && *text)
        {
            if (!tkui_utf8_validate(text))
            {
                status = TKUI_ERROR_ARGUMENT;
            }
            else
            {
                size_t prefix = 0;
                char saved;
                while (text[prefix] && text[prefix] != '\r' && text[prefix] != '\n' &&
                       !((unsigned char)text[prefix] == 0xe2 &&
                         (unsigned char)text[prefix + 1] == 0x80 &&
                         ((unsigned char)text[prefix + 2] == 0xa8 ||
                          (unsigned char)text[prefix + 2] == 0xa9)))
                {
                    ++prefix;
                }
                /* Snapshot belongs to read/release; return the separator before release callback. */
                saved = text[prefix];
                text[prefix] = 0;
                if (prefix)
                {
                    status = tkui_edit_model_insert(editor->model, text);
                }
                text[prefix] = saved;
            }
        }
        if (text)
        {
            if (clipboard->release)
            {
                clipboard->release(clipboard->context, text);
            }
            else
            {
                tkui_sdl_release_text(text);
            }
        }
        return status;
    }
    tkui_edit_model_selection(editor->model, &first, &last);
    if (first > last)
    {
        size_t temporary = first;
        first = last;
        last = temporary;
    }
    if (first == last)
    {
        return TKUI_OK;
    }
    text = (char *)tkui_alloc(last - first + 1);
    if (!text)
    {
        return TKUI_ERROR_MEMORY;
    }
    memcpy(text, tkui_edit_model_text(editor->model) + first, last - first);
    text[last - first] = 0;
    status = clipboard->write ? clipboard->write(clipboard->context, text)
                              : sdl_edit_status(tkui_sdl_clipboard_set(text));
    tkui_free(text);
    if (status == TKUI_OK && operation == 1)
    {
        status = tkui_edit_model_insert(editor->model, "");
    }
    return status;
}

/**
 * @brief Cancels uncommitted text without changing the model and its history.
 * @param editor Changeable handler; not NULL.
 * @return Returns nothing; cleans the composition's owner snapshot.
 */
static void sdl_edit_clear(tkui_sdl_edit *editor)
{
    tkui_free(editor->preedit);
    editor->preedit = NULL;
    editor->start = editor->length = -1;
}

/**
 * @brief Creates a handler with an empty composition.
 * @param model Borrowed model; not NULL, lives longer than the processor.
 * @param result Required output pointer. Receives an owned object on success or NULL on error.
 * @return OK, ARGUMENT or MEMORY.
 */
tkui_status tkui_sdl_edit_create(tkui_edit_model *model, tkui_sdl_edit **result)
{
    tkui_sdl_edit *editor;
    if (!result)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    *result = NULL;
    if (!model)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    editor = (tkui_sdl_edit *)tkui_alloc(sizeof(*editor));
    if (!editor)
    {
        return TKUI_ERROR_MEMORY;
    }
    editor->model = model;
    editor->start = editor->length = -1;
    *result = editor;
    return TKUI_OK;
}

/**
 * @brief Releases only the handler data, without touching the borrowed model.
 * @param editor The passed handler is either NULL.
 * @return Returns nothing; preedit and handler are released.
 */
void tkui_sdl_edit_destroy(tkui_sdl_edit *editor)
{
    if (editor)
    {
        sdl_edit_clear(editor);
        tkui_free(editor);
    }
}

/**
 * @brief Returns the snapshot of the composition and the range specified by the IME.
 * @param editor Borrowed handler; not NULL.
 * @param start The mandatory exit starts in the scalars.
 * @param length Obligatory output of length in scalars.
 * @return Borrowing string, including empty, or NULL if arguments are invalid.
 */
const char *tkui_sdl_edit_preedit(const tkui_sdl_edit *editor, int *start, int *length)
{
    if (!editor || !start || !length)
    {
        return NULL;
    }
    *start = editor->start;
    *length = editor->length;
    return editor->preedit ? editor->preedit : "";
}

/**
 * @brief Checks and atomically replaces a single composition.
 * @param editor Changeable handler; not NULL.
 * @param event Borrowed COMPOSITION event from UTF-8; not NULL.
 * @return OK, ARGUMENT, FORMAT or MEMORY; error saves the previous composition.
 */
static tkui_status sdl_edit_composition(tkui_sdl_edit *editor, const tkui_sdl_event *event)
{
    size_t bytes = 0, scalars = 0;
    char *copy;
    if (!event->text)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    while (event->text[bytes])
    {
        if (bytes == 65536)
        {
            return TKUI_ERROR_FORMAT;
        }
        if (((unsigned char)event->text[bytes] & 0xc0) != 0x80)
        {
            ++scalars;
        }
        ++bytes;
    }
    if (!tkui_utf8_validate(event->text) || event->text_start < -1 || event->text_length < -1 ||
        (event->text_start >= 0 && (size_t)event->text_start > scalars) ||
        (event->text_length >= 0 &&
         (size_t)event->text_length >
             scalars - (event->text_start >= 0 ? (size_t)event->text_start : 0)))
    {
        return TKUI_ERROR_ARGUMENT;
    }
    if (!bytes)
    {
        sdl_edit_clear(editor);
        return TKUI_OK;
    }
    copy = (char *)tkui_alloc(bytes + 1);
    if (!copy)
    {
        return TKUI_ERROR_MEMORY;
    }
    memcpy(copy, event->text, bytes + 1);
    sdl_edit_clear(editor);
    editor->preedit = copy;
    editor->start = event->text_start;
    editor->length = event->text_length;
    return TKUI_OK;
}

/**
 * @brief Handles semantic events without calling user callbacks.
 * @param editor The changing handler of the focused component; not NULL.
 * @param event The borrowed snapshot of the event; not NULL.
 * @param actions Mandatory exit flags; reset on entry.
 * @return OK or error; failure commit saves the model and preedit.
 */
tkui_status tkui_sdl_edit_handle(tkui_sdl_edit *editor,
                                 const tkui_sdl_event *event,
                                 unsigned *actions)
{
    tkui_status status = TKUI_OK;
    size_t anchor, caret, end;
    int control, shift;
    if (!actions)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    *actions = 0;
    if (!editor || !event)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    if (event->type == TKUI_SDL_EVENT_FOCUS_LOST || event->type == TKUI_SDL_EVENT_HIDDEN)
    {
        if (editor->preedit)
        {
            sdl_edit_clear(editor);
            *actions = TKUI_SDL_EDIT_PREEDIT;
        }
        return TKUI_OK;
    }
    if (event->type == TKUI_SDL_EVENT_COMPOSITION)
    {
        status = sdl_edit_composition(editor, event);
        *actions = TKUI_SDL_EDIT_HANDLED | (status == TKUI_OK ? TKUI_SDL_EDIT_PREEDIT : 0);
        return status;
    }
    if (event->type == TKUI_SDL_EVENT_TEXT)
    {
        status = tkui_edit_model_insert(editor->model, event->text);
        *actions = TKUI_SDL_EDIT_HANDLED;
        if (status == TKUI_OK)
        {
            sdl_edit_clear(editor);
            *actions |= TKUI_SDL_EDIT_TEXT | TKUI_SDL_EDIT_SELECTION | TKUI_SDL_EDIT_PREEDIT;
        }
        return status;
    }
    if (event->type != TKUI_SDL_EVENT_KEY_DOWN)
    {
        return TKUI_OK;
    }
    if (event->key == TKUI_SDL_KEY_ESCAPE)
    {
        *actions = TKUI_SDL_EDIT_HANDLED |
                   (editor->preedit ? TKUI_SDL_EDIT_PREEDIT : TKUI_SDL_EDIT_CANCEL);
        sdl_edit_clear(editor);
        return TKUI_OK;
    }
    /* IME itself interprets commands before confirmation; Enter does not finish editing in advance. */
    if (editor->preedit)
    {
        *actions = TKUI_SDL_EDIT_HANDLED;
        return TKUI_OK;
    }
    if (event->modifiers & (TKUI_SDL_MOD_ALT | TKUI_SDL_MOD_SUPER))
    {
        return TKUI_OK;
    }
    control = (event->modifiers & TKUI_SDL_MOD_CONTROL) != 0;
    shift = (event->modifiers & TKUI_SDL_MOD_SHIFT) != 0;
    tkui_edit_model_selection(editor->model, &anchor, &caret);
    end = strlen(tkui_edit_model_text(editor->model));
    if ((control &&
         (event->key == 'c' || event->key == 'C' || event->key == 'x' || event->key == 'X' ||
          event->key == 'v' || event->key == 'V' || event->key == TKUI_SDL_KEY_INSERT)) ||
        (shift && (event->key == TKUI_SDL_KEY_INSERT || event->key == TKUI_SDL_KEY_DELETE)))
    {
        int operation = 0;
        if (event->key == 'x' || event->key == 'X' || event->key == TKUI_SDL_KEY_DELETE)
        {
            operation = 1;
        }
        else if (event->key == 'v' || event->key == 'V' ||
                 (shift && !control && event->key == TKUI_SDL_KEY_INSERT))
        {
            operation = 2;
        }
        status = tkui_sdl_edit_clipboard_command(editor, operation);
        *actions =
            TKUI_SDL_EDIT_HANDLED | (operation ? TKUI_SDL_EDIT_TEXT | TKUI_SDL_EDIT_SELECTION : 0);
    }
    else if (control && (event->key == 'a' || event->key == 'A'))
    {
        status = tkui_edit_model_select(editor->model, 0, end);
        *actions = TKUI_SDL_EDIT_HANDLED | TKUI_SDL_EDIT_SELECTION;
    }
    else if (control &&
             (event->key == 'z' || event->key == 'Z' || event->key == 'y' || event->key == 'Y'))
    {
        int redo = shift || event->key == 'y' || event->key == 'Y';
        status = redo ? tkui_edit_model_redo(editor->model) : tkui_edit_model_undo(editor->model);
        *actions = TKUI_SDL_EDIT_HANDLED | TKUI_SDL_EDIT_TEXT | TKUI_SDL_EDIT_SELECTION;
    }
    else if (!control && (event->key == TKUI_SDL_KEY_LEFT || event->key == TKUI_SDL_KEY_RIGHT))
    {
        status =
            tkui_edit_model_move(editor->model, event->key == TKUI_SDL_KEY_LEFT ? -1 : 1, shift);
        *actions = TKUI_SDL_EDIT_HANDLED | TKUI_SDL_EDIT_SELECTION;
    }
    else if (event->key == TKUI_SDL_KEY_HOME || event->key == TKUI_SDL_KEY_END)
    {
        caret = event->key == TKUI_SDL_KEY_HOME ? 0 : end;
        status = tkui_edit_model_select(editor->model, shift ? anchor : caret, caret);
        *actions = TKUI_SDL_EDIT_HANDLED | TKUI_SDL_EDIT_SELECTION;
    }
    else if (!control &&
             (event->key == TKUI_SDL_KEY_BACKSPACE || event->key == TKUI_SDL_KEY_DELETE))
    {
        status =
            tkui_edit_model_delete(editor->model, event->key == TKUI_SDL_KEY_BACKSPACE ? -1 : 1);
        *actions = TKUI_SDL_EDIT_HANDLED | TKUI_SDL_EDIT_TEXT | TKUI_SDL_EDIT_SELECTION;
    }
    else if (event->key == TKUI_SDL_KEY_ENTER)
    {
        *actions = TKUI_SDL_EDIT_HANDLED | (event->repeat ? 0 : TKUI_SDL_EDIT_SUBMIT);
    }
    if (status != TKUI_OK)
    {
        *actions &= TKUI_SDL_EDIT_HANDLED;
    }
    return status;
}
