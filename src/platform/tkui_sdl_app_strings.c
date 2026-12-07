/** @file tkui_sdl_app_strings.c @brief Classic wchar_t adapters to the single UTF-8 SDL backend. */
#include "tkui_sdl_app_internal.h"
#ifdef TACTIK_SDL_APP_TEXT
#include "tkui_sdl_app_edit_internal.h"
#include "tkui_sdl_app_tree_internal.h"
#endif
#include <tactik/tkui_utf8.h>
#include <tactik/tkui_unicode.h>

/**
 * @brief Creates an independent UTF-8 copy of the platform string with a shared resource limit.
 * @param text Borrowed UTF-16 with wchar_t=2 or scalars with wchar_t=4; not NULL.
 * @param result Required possessive output for tkui_free; NULL on error.
 * @param large A non-zero value resolves a document larger than 65536 bytes.
 * @return OK, ARGUMENT for incorrect Unicode, FORMAT over 65536 UTF-8 bytes or MEMORY.
 */
static tkui_status strings_copy_limit(const wchar_t *text, char **result, int large)
{
    size_t required = tkui_wide_to_utf8(text, NULL, 0);
    *result = NULL;
    if (!required)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    if (!large && required > 65537)
    {
        return TKUI_ERROR_FORMAT;
    }
    *result = (char *)tkui_alloc(required);
    if (!*result)
    {
        return TKUI_ERROR_MEMORY;
    }
    tkui_wide_to_utf8(text, *result, required);
    return TKUI_OK;
}

/**
 * @brief Copy the caption of a component with a general length limit.
 * @param text Borrowing wchar_t with zero.
 * @param result Mandatory exit of ownership for tkui_free.
 * @return OK or error in encoding, size or memory.
 */
static tkui_status strings_copy(const wchar_t *text, char **result)
{
    return strings_copy_limit(text, result, 0);
}

/**
 * @brief Creates an SDL component of the specified type with a strict classic-adapter to the common UTF-8 factory.
 * @param parent A live window or a valid UI thread container, not NULL; owns the result.
 * @param kind Child component type; WINDOW, unknown types and incorrect parents are prohibited.
 * @param text Strict UTF-16 with wchar_t=2 or scalars with wchar_t=4, not NULL; copied.
 * @return Borrowed component or NULL; conversion/creation error is saved in app.
 */
tkui_widget *tkui_create(tkui_widget *parent, tkui_widget_kind kind, const wchar_t *text)
{
    tkui_widget *widget;
    char *copy;
    tkui_status status = tkui_sdl_app_widget_check(parent);
    if (status != TKUI_OK)
    {
        return NULL;
    }
    status = strings_copy_limit(text, &copy, kind == TKUI_CODE_EDITOR);
    if (status != TKUI_OK)
    {
        tkui_sdl_app_remember(parent->state.app, status);
        return NULL;
    }
    widget = tkui_create_utf8(parent, kind, copy);
    tkui_free(copy);
    return widget;
}

/**
 * @brief Adds a classic page header via a single UTF-8 factory.
 * @param view A live TabView UI thread, not NULL; owns the result.
 * @param header A strict string wchar_t with zero, not NULL; converted and copied.
 * @return Borrowed page or NULL on error/deletion from CHANGE.
 */
tkui_widget *tkui_tab_view_add_item(tkui_widget *view, const wchar_t *header)
{
    tkui_widget *page;
    char *copy;
    tkui_status status = tkui_sdl_app_widget_check(view);
    if (status != TKUI_OK)
    {
        return NULL;
    }
    status = strings_copy(header, &copy);
    if (status != TKUI_OK)
    {
        tkui_sdl_app_remember(view->state.app, status);
        return NULL;
    }
    page = tkui_tab_view_add_item_utf8(view, copy);
    tkui_free(copy);
    return page;
}

/**
 * @brief Inserts the classic TreeView caption through the single UTF-8 model.
 * @param widget A non-null, live TreeView on its UI thread.
 * @param parent_item_id Alive parent or -1 for roots.
 * @param before_item_id Alive child of parent or -1 for end.
 * @param text Borrowing wchar_t text, not NULL; strictly transformed and copied.
 * @param data Borrowing data is either NULL; ownership is not transferred.
 * @return Persistent ID or -1 with reason in last_status.
 */
int tkui_tree_view_insert_item(
    tkui_widget *widget, int parent_item_id, int before_item_id, const wchar_t *text, void *data)
{
    char *copy;
    int item;
    tkui_status status = tkui_sdl_app_widget_check(widget);
    if (status != TKUI_OK)
    {
        return -1;
    }
    status = strings_copy(text, &copy);
    if (status != TKUI_OK)
    {
        tkui_sdl_app_remember(widget->state.app, status);
        return -1;
    }
    item = tkui_tree_view_insert_item_utf8(widget, parent_item_id, before_item_id, copy, data);
    tkui_free(copy);
    return item;
}

/**
 * @brief Adds the classic caption to the last child via UTF-8 insertion.
 * @param widget A non-null, live TreeView on its UI thread.
 * @param parent_item_id Alive parent or -1 for roots.
 * @param text Borrowing strict wchar_t text, not NULL; is being copied.
 * @param data Borrowing data is either NULL.
 * @return Permanent ID or -1 on error; data is not released.
 */
int tkui_tree_view_add_item(tkui_widget *widget,
                            int parent_item_id,
                            const wchar_t *text,
                            void *data)
{
    return tkui_tree_view_insert_item(widget, parent_item_id, -1, text, data);
}

/**
 * @brief Replaces the classic tree caption with an atomic UTF-8 way.
 * @param widget A non-null, live TreeView on its UI thread.
 * @param item_id Live Permanent ID.
 * @param text Borrowing strict wchar_t text, not NULL; is being copied.
 * @return OK or conversion/model/resource error; the previous text is retained on failure.
 */
tkui_status tkui_tree_view_set_item_text(tkui_widget *widget, int item_id, const wchar_t *text)
{
    char *copy;
    tkui_status status = tkui_sdl_app_widget_check(widget);
    if (status != TKUI_OK)
    {
        return status;
    }
    status = strings_copy(text, &copy);
    if (status != TKUI_OK)
    {
        return tkui_sdl_app_remember(widget->state.app, status);
    }
    status = tkui_tree_view_set_item_text_utf8(widget, item_id, copy);
    tkui_free(copy);
    return status;
}

/**
 * @brief Reads the classic caption directly from the single UTF-8 model.
 * @param widget A non-null, live TreeView on its UI thread.
 * @param item_id Live Permanent ID.
 * @param buffer Output wchar_t or NULL for size request; ownership is not passed.
 * @param capacity Capacity in wchar_t with zero; small buffer is not changed.
 * @return Required capacity with zero or 0 in case of error.
 */
size_t tkui_tree_view_get_item_text(const tkui_widget *widget,
                                    int item_id,
                                    wchar_t *buffer,
                                    size_t capacity)
{
    if (!tkui_tree_view_get_item_text_utf8(widget, item_id, NULL, 0))
    {
        return 0;
    }
#ifdef TACTIK_SDL_APP_TEXT
    return tkui_utf8_to_wide(widget->tree->model.items[item_id].text, buffer, capacity);
#else
    (void)buffer;
    (void)capacity;
    return 0;
#endif
}

/**
 * @brief Looks for the exact classic caption among the immediate children of the parent.
 * @param widget A non-null, live TreeView on its UI thread.
 * @param parent_item_id Alive parent or -1 for roots.
 * @param text Borrowed strict wchar_t text, not NULL.
 * @return First matching ID or -1 if last_status is missing/error.
 */
int tkui_tree_view_find_text(const tkui_widget *widget, int parent_item_id, const wchar_t *text)
{
    char *copy;
    int item;
    tkui_status status = tkui_sdl_app_widget_check((tkui_widget *)widget);
    if (status != TKUI_OK)
    {
        return -1;
    }
    status = strings_copy(text, &copy);
    if (status != TKUI_OK)
    {
        tkui_sdl_app_remember(widget->state.app, status);
        return -1;
    }
    item = tkui_tree_view_find_text_utf8(widget, parent_item_id, copy);
    tkui_free(copy);
    return item;
}

/**
 * @brief Creates a component through an existing UTF-8 factory.
 * @param parent Borrowed live parent of UI thread; not NULL.
 * @param text Copyable UTF-8 before return; not NULL.
 * @return Borrowed component owned by parent or NULL with error in app.
 */
typedef tkui_widget *(*strings_factory_fn)(tkui_widget *parent, const char *text);

/**
 * @brief Checks the life of the parent and calls the UTF-8 factory with a single check of its type.
 * @param parent A live parent of the UI thread, not NULL; the permitted type is factory.
 * @param text Borrowed platform-dependent string wchar_t; not NULL.
 * @param factory Mandatory UTF-8 text component factory.
 * @return Borrowed component or NULL; the copy is also released when the factory fails.
 */
static tkui_widget *strings_create(tkui_widget *parent,
                                   const wchar_t *text,
                                   strings_factory_fn factory)
{
    tkui_widget *result;
    char *copy;
    tkui_status status = tkui_sdl_app_widget_check(parent);
    if (status != TKUI_OK)
    {
        return NULL;
    }
    status = strings_copy(text, &copy);
    if (status != TKUI_OK)
    {
        tkui_sdl_app_remember(parent->state.app, status);
        return NULL;
    }
    result = factory(parent, copy);
    tkui_free(copy);
    return result;
}

/**
 * @brief Applies string encoding through an existing UTF-8 setter.
 * @param widget Borrowed live node of UI thread; not NULL.
 * @param text Borrowed UTF-8 before return; NULL is allowed under the setter contract.
 * @return The result of setter; callback can close the widget before returning.
 */
typedef tkui_status (*strings_setter_fn)(tkui_widget *widget, const char *text);

/**
 * @brief Performs classic writing via strict conversion and existing UTF-8 setter.
 * @param widget Borrowed live node of UI thread; not NULL.
 * @param text Borrowing wchar_t text; NULL is only allowed with nullable.
 * @param setter Required UTF-8 setter with self-checking of component type.
 * @param nullable A non-zero value allows a NULL to be passed without an allocation to clean the message.
 * @return The result of the conversion/setter; the source handle is not used after the callback setter.
 */
static tkui_status strings_set(tkui_widget *widget,
                               const wchar_t *text,
                               strings_setter_fn setter,
                               int nullable)
{
    char *copy;
    tkui_status status = tkui_sdl_app_widget_check(widget);
    if (status != TKUI_OK)
    {
        return status;
    }
    if (!text && nullable)
    {
        return setter(widget, NULL);
    }
    if (text && !*text)
    {
        return setter(widget, "");
    }
    status = strings_copy_limit(text, &copy, widget->state.kind == TKUI_CODE_EDITOR);
    if (status != TKUI_OK)
    {
        return tkui_sdl_app_remember(widget->state.app, status);
    }
    status = setter(widget, copy);
    /* Setter can close the tree from CHANGE: after returning use only your copy. */
    tkui_free(copy);
    return status;
}

/**
 * @brief Creates an SDL window from the classic header via the UTF-8 factory.
 * @param app Borrowed live application of UI thread; not NULL, owns result.
 * @param title Copy valid wchar_t header; not NULL, up to 65536 UTF-8 bytes.
 * @param width Client area width 1..16000 DIP.
 * @param height Client area height 1..16000 DIP.
 * @return Borrowed hidden window or NULL; error is saved in app with allowed stream.
 */
tkui_window *tkui_window_create(tkui_app *app, const wchar_t *title, int width, int height)
{
    tkui_window *window;
    char *copy;
    tkui_status status = tkui_sdl_app_check(app);
    if (status != TKUI_OK)
    {
        tkui_sdl_app_remember(app, status);
        return NULL;
    }
    if (width < 1 || width > 16000 || height < 1 || height > 16000)
    {
        tkui_sdl_app_remember(app, TKUI_ERROR_ARGUMENT);
        return NULL;
    }
    status = strings_copy(title, &copy);
    if (status != TKUI_OK)
    {
        tkui_sdl_app_remember(app, status);
        return NULL;
    }
    window = tkui_window_create_utf8(app, copy, width, height);
    tkui_free(copy);
    return window;
}

/**
 * @brief Creates a hidden classic dialog by strictly converting the header to UTF-8.
 * @param app Live application UI thread; not NULL, owns the result.
 * @param owner A live window of the same app or NULL; borrowed.
 * @param title Valid wchar_t header with zero; not NULL, copying.
 * @param width Client width 1..16000 DIP.
 * @param height Client height 1..16000 DIP.
 * @return Hidden window or NULL with error in app; time string is released.
 */
tkui_window *tkui_dialog_create(
    tkui_app *app, tkui_window *owner, const wchar_t *title, int width, int height)
{
    tkui_window *window;
    char *copy;
    tkui_status status = tkui_sdl_app_check(app);
    if (status != TKUI_OK)
    {
        tkui_sdl_app_remember(app, status);
        return NULL;
    }
    status = strings_copy(title, &copy);
    if (status != TKUI_OK)
    {
        tkui_sdl_app_remember(app, status);
        return NULL;
    }
    window = tkui_dialog_create_utf8(app, owner, copy, width, height);
    tkui_free(copy);
    return window;
}

/**
 * @brief Creates a classic Button through the single UTF-8 factory and model.
 * @param parent Borrowed live window or UI thread container; not NULL, owns the result.
 * @param text Copy valid wchar_t text; not NULL, up to 65536 UTF-8 bytes.
 * @return Borrowed Button or NULL; without APP_TEXT — UNSUPPORTED after conversion.
 */
tkui_widget *tkui_button(tkui_widget *parent, const wchar_t *text)
{
    return strings_create(parent, text, tkui_button_utf8);
}

/**
 * @brief Makes the classic Checkbox a strict adaptor to the single UTF-8 factory.
 * @param parent A live window or UI thread container; not NULL, owns the result.
 * @param text Valid UTF-16 Windows/Linux scalars up to 65536 UTF-8 bytes; not NULL, are copied.
 * @return Borrowed Checkbox or NULL with error in app; locale not used.
 */
tkui_widget *tkui_checkbox(tkui_widget *parent, const wchar_t *text)
{
    return strings_create(parent, text, tkui_checkbox_utf8);
}

/**
 * @brief Creates classic ToggleSwitch through a single UTF-8 backend.
 * @param parent A live window or UI thread container; not NULL, owns the result.
 * @param header Valid wchar_t=2/4 up to 65536 UTF-8 bytes; not NULL, empty hides the header.
 * @return Borrowed ToggleSwitch or NULL with error in app.
 */
tkui_widget *tkui_toggle_switch(tkui_widget *parent, const wchar_t *header)
{
    return strings_create(parent, header, tkui_toggle_switch_utf8);
}

/**
 * @brief Assigns the enabled classic caption to a strict UTF-8 adapter without CHANGE.
 * @param widget Live ToggleSwitch UI thread; not NULL.
 * @param content Valid wchar_t=2/4 up to 65536 UTF-8 bytes; not NULL, are copied.
 * @return OK or error; refusal preserves the previous caption and layout.
 */
tkui_status tkui_toggle_switch_set_on_content(tkui_widget *widget, const wchar_t *content)
{
    return strings_set(widget, content, tkui_toggle_switch_set_on_content_utf8, 0);
}

/**
 * @brief Assigns the disabled classic caption to a strict UTF-8 adapter without CHANGE.
 * @param widget Live ToggleSwitch UI thread; not NULL.
 * @param content Valid wchar_t=2/4 up to 65536 UTF-8 bytes; not NULL, are copied.
 * @return OK or error; refusal preserves the previous caption and layout.
 */
tkui_status tkui_toggle_switch_set_off_content(tkui_widget *widget, const wchar_t *content)
{
    return strings_set(widget, content, tkui_toggle_switch_set_off_content_utf8, 0);
}

/**
 * @brief Creates classic Radio as a strict adapter to the single UTF-8 factory.
 * @param parent A live window or UI thread container; not NULL, owns the result.
 * @param text Valid UTF-16 Windows/Linux scalars up to 65536 UTF-8 bytes; not NULL, are copied.
 * @return Borrowed Radio or NULL with error in app; locale not used.
 */
tkui_widget *tkui_radio_button(tkui_widget *parent, const wchar_t *text)
{
    return strings_create(parent, text, tkui_radio_button_utf8);
}

/**
 * @brief Creates a classic DropDownButton with a strict adaptor to the UTF-8 SDL factory.
 * @param parent A live window or UI thread container; not NULL, owns the result.
 * @param text Copiable UTF-16 Windows/Linux scalars up to 65536 UTF-8 bytes; not NULL.
 * @return Borrowed button either NULL with error in app; without text returns UNSUPPORTED.
 */
tkui_widget *tkui_drop_down_button(tkui_widget *parent, const wchar_t *text)
{
    return strings_create(parent, text, tkui_drop_down_button_utf8);
}

/**
 * @brief Creates a classic SplitButton strict adaptor to the UTF-8 SDL factory.
 * @param parent A live window or UI thread container; not NULL, owns the result.
 * @param text Copiable UTF-16 Windows/Linux scalars up to 65536 UTF-8 bytes; not NULL.
 * @return Borrowed button or NULL with error in app; partial nodes do not publish.
 */
tkui_widget *tkui_split_button(tkui_widget *parent, const wchar_t *text)
{
    return strings_create(parent, text, tkui_split_button_utf8);
}

/**
 * @brief Creates a classic ToggleSplitButton strict adaptor to the UTF-8 SDL factory.
 * @param parent A live window or UI thread container; not NULL, owns the result.
 * @param text Copiable UTF-16 Windows/Linux scalars up to 65536 UTF-8 bytes; not NULL.
 * @return Borrowed button or NULL with error in app; source check mark UNCHECKED.
 */
tkui_widget *tkui_toggle_split_button(tkui_widget *parent, const wchar_t *text)
{
    return strings_create(parent, text, tkui_toggle_split_button_utf8);
}

/**
 * @brief Creates a classic ToggleButton through strict conversion and a single UTF-8 factory.
 * @param parent Borrowed live window or UI thread container; not NULL, owns the result.
 * @param text Copy valid wchar_t text up to 65536 UTF-8 bytes; not NULL.
 * @return Borrowed ToggleButton or NULL; without APP_TEXT — UNSUPPORTED after conversion.
 */
tkui_widget *tkui_toggle_button(tkui_widget *parent, const wchar_t *text)
{
    return strings_create(parent, text, tkui_toggle_button_utf8);
}

/**
 * @brief Creates a classic RepeatButton through strict conversion and a single UTF-8 factory.
 * @param parent Borrowed live window or UI thread container; not NULL, owns the result.
 * @param text Copy valid wchar_t text up to 65536 UTF-8 bytes; not NULL.
 * @return Borrowed RepeatButton or NULL; without APP_TEXT - UNSUPPORTED after conversion.
 */
tkui_widget *tkui_repeat_button(tkui_widget *parent, const wchar_t *text)
{
    return strings_create(parent, text, tkui_repeat_button_utf8);
}

/**
 * @brief Creates a classic HyperlinkButton through strict conversion and UTF-8 factory.
 * @param parent Borrowed live window or UI thread container; not NULL, owns the result.
 * @param text Copy valid wchar_t text up to 65536 UTF-8 bytes; not NULL.
 * @return Borrowed HyperlinkButton or NULL; without APP_TEXT - UNSUPPORTED after conversion.
 */
tkui_widget *tkui_hyperlink_button(tkui_widget *parent, const wchar_t *text)
{
    return strings_create(parent, text, tkui_hyperlink_button_utf8);
}

/**
 * @brief Loads the button image from the classic path through a strict UTF-8/CRT reader.
 * @param widget Borrowed live UI thread button; not NULL, owns the result.
 * @param path Borrowed non-empty valid wchar_t path; not NULL.
 * @return OK or check/conversion/CRT/decoder/layout error; previous drawing saved on failure.
 */
tkui_status tkui_button_load_file(tkui_widget *widget, const wchar_t *path)
{
    return strings_set(widget, path, tkui_button_load_file_utf8, 0);
}

/**
 * @brief Creates a classic Label with a single UTF-8 model and renderer.
 * @param parent Borrowed live window or UI thread container; not NULL, owns the result.
 * @param text Copy valid wchar_t text; not NULL, up to 65536 UTF-8 bytes.
 * @return Borrowing Label or NULL; without APP_TEXT — UNSUPPORTED after conversion.
 */
tkui_widget *tkui_label(tkui_widget *parent, const wchar_t *text)
{
    return strings_create(parent, text, tkui_label_utf8);
}

/**
 * @brief Creates a classic Badge through a single UTF-8 factory and a common caption model.
 * @param parent A live window or UI thread container, not NULL; owns the result.
 * @param text Copy valid wchar_t text up to 65536 UTF-8 bytes, not NULL.
 * @return Borrowed Badge or NULL with conversion/factory error in the application.
 */
tkui_widget *tkui_badge(tkui_widget *parent, const wchar_t *text)
{
    return strings_create(parent, text, tkui_badge_utf8);
}

/**
 * @brief Creates a classic EditLine with a common UTF-8 model, UTF-16 limit and SDL input.
 * @param parent Borrowed live window or UI thread container; not NULL, owns the result.
 * @param text Copyable valid single-line wchar_t text; not NULL, up to 65536 UTF-8 bytes.
 * @return Borrowed EditLine or NULL; without APP_TEXT - UNSUPPORTED after conversion.
 */
tkui_widget *tkui_edit_line(tkui_widget *parent, const wchar_t *text)
{
    return strings_create(parent, text, tkui_edit_line_utf8);
}

/**
 * @brief Creates a multi-line source code editor with built-in C/C++ highlighting.
 * @param parent A borrowed UI thread container that takes ownership of a component.
 * @param text Valid wchar_t with a terminating NUL, copied; NULL is not allowed.
 * @return Borrowed editor or NULL; error is available via tkui_app_last_status.
 */
tkui_widget *tkui_code_editor(tkui_widget *parent, const wchar_t *text)
{
    return tkui_create(parent, TKUI_CODE_EDITOR, text);
}

/**
 * @brief Assigns classic text through the common UTF-8 setter without CHANGE.
 * @param widget Borrowed Live Window/Label/EditLine of UI thread; not NULL.
 * @param text The wchar_t string to be copied, not NULL. The captions are limited to 65536
 *     UTF-8 bytes; the multiline editor accepts the entire document.
 * @return Conversion result/setter; history/select policy is the same as UTF-8 setter.
 */
tkui_status tkui_set_text(tkui_widget *widget, const wchar_t *text)
{
    return strings_set(widget, text, tkui_set_text_utf8, 0);
}

/**
 * @brief Reads the committed text in wchar_t; creates a temporary UTF-8 snapshot for the code tree.
 * @param widget Borrowed live node of UI thread; not NULL, container has empty text.
 * @param buffer Non-intersecting output or NULL for capacity request.
 * @param capacity Capacity wchar_t with zero; small buffer is not changed, NULL is ignored.
 * @return Required wchar_t with zero or 0 if validation/Unicode fails.
 */
size_t tkui_get_text(const tkui_widget *widget, wchar_t *buffer, size_t capacity)
{
    if (tkui_sdl_app_widget_check((tkui_widget *)widget) != TKUI_OK)
    {
        return 0;
    }
#ifdef TACTIK_SDL_APP_TEXT
    if (widget->code)
    {
        /* Flat UTF-8 is only needed when a classical representation is explicitly requested. */
        size_t bytes = tkui_get_text_utf8(widget, NULL, 0);
        size_t required;
        char *text = (char *)tkui_alloc(bytes);
        if (!text)
        {
            tkui_sdl_app_remember(widget->state.app, TKUI_ERROR_MEMORY);
            return 0;
        }
        tkui_get_text_utf8(widget, text, bytes);
        required = tkui_utf8_to_wide(text, buffer, capacity);
        tkui_free(text);
        return required;
    }
#endif
    return tkui_utf8_to_wide(tkui_sdl_app_widget_text(widget), buffer, capacity);
}

/**
 * @brief Assigns a classic placeholder through an existing UTF-8 setter without CHANGE.
 * @param widget A non-null, borrowed EditLine on its UI thread.
 * @param text Copy valid wchar_t text; not NULL, up to 65536 UTF-8 bytes.
 * @return Conversion/setter result; model/text history state remains unchanged.
 */
tkui_status tkui_edit_line_set_placeholder(tkui_widget *widget, const wchar_t *text)
{
    return strings_set(widget, text, tkui_edit_line_set_placeholder_utf8, 0);
}

/**
 * @brief Reads the placeholder in the platform wchar_t without allocations.
 * @param widget A non-null, borrowed EditLine on its UI thread.
 * @param buffer Non-intersecting output or NULL for capacity request.
 * @param capacity Capacity wchar_t with zero; small buffer is not changed, NULL is ignored.
 * @return Required wchar_t with zero or 0 if validation/Unicode fails.
 */
size_t tkui_edit_line_get_placeholder(const tkui_widget *widget, wchar_t *buffer, size_t capacity)
{
    if (!tkui_edit_line_get_placeholder_utf8(widget, NULL, 0))
    {
        return 0;
    }
#ifdef TACTIK_SDL_APP_TEXT
    return tkui_utf8_to_wide(
        tkui_sdl_edit_control_placeholder(widget->edit->control), buffer, capacity);
#else
    (void)buffer;
    (void)capacity;
    return 0;
#endif
}

/**
 * @brief Replaces the classic selection with a string via the common UTF-8 command with undo/CHANGE.
 * @param widget Borrowed from the live EditLine UI thread; not NULL, callback can close the tree.
 * @param text Copyable valid single-line wchar_t text; not NULL, up to 65536 UTF-8 bytes.
 * @return Conversion result/command; readonly/disabled/max_length are taken into account.
 */
tkui_status tkui_edit_line_replace_selection(tkui_widget *widget, const wchar_t *text)
{
    return strings_set(widget, text, tkui_edit_line_replace_selection_utf8, 0);
}

/**
 * @brief Assigns a manual message classic to a string through the common UTF-8 setter without events.
 * @param widget Borrowed live node of UI thread; not NULL.
 * @param message Copy valid wchar_t text up to 65536 UTF-8 bytes; NULL/empty removes error.
 * @return The result of the conversion/setter; NULL clears without additional allocation.
 */
tkui_status tkui_set_validation_error(tkui_widget *widget, const wchar_t *message)
{
    return strings_set(widget, message, tkui_set_validation_error_utf8, 1);
}

/**
 * @brief Loads PictureBox file after strict conversion of wchar_t path to UTF-8.
 * @param widget Borrowed live PictureBox UI thread; not NULL.
 * @param path A non-empty path is borrowed; not NULL, not retained after return.
 * @return OK or check/conversion/file/decoder/layout error; old image saved.
 */
tkui_status tkui_picture_box_load_file(tkui_widget *widget, const wchar_t *path)
{
    return strings_set(widget, path, tkui_picture_box_load_file_utf8, 0);
}

/**
 * @brief Loads GIF after strict conversion of wchar_t path to UTF-8.
 * @param widget Borrowed from the live GifAnimation UI thread; not NULL.
 * @param path A non-empty path is borrowed; not NULL, not used after return.
 * @return OK or check/conversion/IO/decoder/layout error; previous model is retained.
 */
tkui_status tkui_gif_animation_load_file(tkui_widget *widget, const wchar_t *path)
{
    return strings_set(widget, path, tkui_gif_animation_load_file_utf8, 0);
}

/**
 * @brief Converts the classic NumberBox tooltip to a single UTF-8 setter.
 * @param widget Live NumberBox UI thread, not NULL.
 * @param text Borrowed wchar_t string with zero, not NULL; copying.
 * @return OK or error check, Unicode, memory or write hint.
 */
tkui_status tkui_number_box_set_placeholder(tkui_widget *widget, const wchar_t *text)
{
    return strings_set(widget, text, tkui_number_box_set_placeholder_utf8, 0);
}

/**
 * @brief Converts the classic page icon to a single transactional UTF-8 setter.
 * @param item A live TabViewItem UI thread, not NULL.
 * @param icon_text Strict wchar_t text with zero, not NULL; empty string removes the icon.
 * @return OK or check/convert/prepare error; old icon is retained on failure.
 */
tkui_status tkui_tab_view_item_set_icon_text(tkui_widget *item, const wchar_t *icon_text)
{
    return strings_set(item, icon_text, tkui_tab_view_item_set_icon_text_utf8, 0);
}

/**
 * @brief Reads the NumberBox hint through a single UTF-8 entry.
 * @param widget Live NumberBox UI thread, not NULL.
 * @param buffer Output wchar_t or NULL for size query.
 * @param capacity Capacity in wchar_t with zero; small buffer is not changed.
 * @return Required wchar_t with zero or 0 on error.
 */
size_t tkui_number_box_get_placeholder(const tkui_widget *widget, wchar_t *buffer, size_t capacity)
{
    if (!tkui_number_box_get_placeholder_utf8(widget, NULL, 0))
    {
        return 0;
    }
#ifdef TACTIK_SDL_APP_TEXT
    return tkui_utf8_to_wide(
        tkui_sdl_edit_control_placeholder(widget->edit->control), buffer, capacity);
#else
    (void)buffer;
    (void)capacity;
    return 0;
#endif
}

/**
 * @brief Converts the classic caption of the ComboBox to a single UTF-8 path.
 * @param widget A non-null, live ComboBox on its UI thread.
 * @param index Index according to insert/replace operation.
 * @param text Borrowing wchar_t text, not NULL; copying.
 * @param data Borrowing data is either NULL.
 * @return OK or conversion/model error; callback can close the window.
 */
tkui_status tkui_combo_box_insert_item(tkui_widget *widget,
                                       int index,
                                       const wchar_t *text,
                                       void *data)
{
    char *copy;
    tkui_status status = tkui_sdl_app_widget_check(widget);
    if (status != TKUI_OK)
    {
        return status;
    }
    status = strings_copy(text, &copy);
    if (status != TKUI_OK)
    {
        return tkui_sdl_app_remember(widget->state.app, status);
    }
    status = tkui_combo_box_insert_item_utf8(widget, index, copy, data);
    tkui_free(copy);
    return status;
}

/**
 * @brief Converts the classic caption of the ComboBox to a single UTF-8 path.
 * @param widget A non-null, live ComboBox on its UI thread.
 * @param text Borrowing wchar_t text, not NULL; copying.
 * @param data Borrowing data is either NULL.
 * @return OK or conversion/model error; callback can close the window.
 */
tkui_status tkui_combo_box_add_item(tkui_widget *widget, const wchar_t *text, void *data)
{
    char *copy;
    tkui_status status = tkui_sdl_app_widget_check(widget);
    if (status != TKUI_OK)
    {
        return status;
    }
    status = strings_copy(text, &copy);
    if (status != TKUI_OK)
    {
        return tkui_sdl_app_remember(widget->state.app, status);
    }
    status = tkui_combo_box_add_item_utf8(widget, copy, data);
    tkui_free(copy);
    return status;
}

/**
 * @brief Converts the classic caption of the ComboBox to a single UTF-8 path.
 * @param widget A non-null, live ComboBox on its UI thread.
 * @param index Index according to insert/replace operation.
 * @param text Borrowing wchar_t text, not NULL; copying.
 * @return OK or conversion/model error; callback can close the window.
 */
tkui_status tkui_combo_box_set_item_text(tkui_widget *widget, int index, const wchar_t *text)
{
    char *copy;
    tkui_status status = tkui_sdl_app_widget_check(widget);
    if (status != TKUI_OK)
    {
        return status;
    }
    status = strings_copy(text, &copy);
    if (status != TKUI_OK)
    {
        return tkui_sdl_app_remember(widget->state.app, status);
    }
    status = tkui_combo_box_set_item_text_utf8(widget, index, copy);
    tkui_free(copy);
    return status;
}

/**
 * @brief Reads the classic caption directly from the UTF-8 model without a temporary copy.
 * @param widget A live ComboBox, not NULL.
 * @param index Existing index.
 * @param buffer Output wchar_t or NULL for size query.
 * @param capacity Capacity in wchar_t with zero; small buffer is not changed.
 * @return Required capacity or 0 in case of error.
 */
size_t tkui_combo_box_get_item_text(const tkui_widget *widget,
                                    int index,
                                    wchar_t *buffer,
                                    size_t capacity)
{
    if (!tkui_combo_box_get_item_text_utf8(widget, index, NULL, 0))
    {
        return 0;
    }
    return tkui_utf8_to_wide(widget->combo_items.items[index].text, buffer, capacity);
}

/**
 * @brief Looks for a full case-sensitive classic caption through a common UTF-8 list.
 * @param widget A live ComboBox, not NULL.
 * @param text Borrowing wchar_t text, not NULL.
 * @return Index either -1; the conversion error is saved in the app.
 */
int tkui_combo_box_find_text(const tkui_widget *widget, const wchar_t *text)
{
    char *copy;
    int index;
    tkui_status status = tkui_sdl_app_widget_check((tkui_widget *)widget);
    if (status != TKUI_OK)
    {
        return -1;
    }
    status = strings_copy(text, &copy);
    if (status != TKUI_OK)
    {
        tkui_sdl_app_remember(widget->state.app, status);
        return -1;
    }
    index = tkui_combo_box_find_text_utf8(widget, copy);
    tkui_free(copy);
    return index;
}

/**
 * @brief Assigns the classic tooltip to the ComboBox via UTF-8.
 * @param widget A live ComboBox, not NULL.
 * @param text The wchar_t text to be copied, not NULL.
 * @return OK or conversion/controller error.
 */
tkui_status tkui_combo_box_set_placeholder(tkui_widget *widget, const wchar_t *text)
{
    return strings_set(widget, text, tkui_combo_box_set_placeholder_utf8, 0);
}

/**
 * @brief Reads the classic ComboBox tooltip from a single UTF-8 string.
 * @param widget A live ComboBox, not NULL.
 * @param buffer Output either NULL for size; small buffer is not changed.
 * @param capacity Capacity in wchar_t with zero.
 * @return Required wchar_t or 0 on error.
 */
size_t tkui_combo_box_get_placeholder(const tkui_widget *widget, wchar_t *buffer, size_t capacity)
{
    if (!tkui_combo_box_get_placeholder_utf8(widget, NULL, 0))
    {
        return 0;
    }
#ifdef TACTIK_SDL_APP_TEXT
    return tkui_utf8_to_wide(
        tkui_sdl_edit_control_placeholder(widget->edit->control), buffer, capacity);
#else
    (void)buffer;
    (void)capacity;
    return 0;
#endif
}

/**
 * @brief Adapts the classic ContentDialog to the common UTF-8 scene with strict string conversion.
 * @param app Borrowed UI thread application, not NULL.
 * @param owner Required accessible window app, borrowed until return.
 * @param options Borrowing parameters; wchar_t=2 is treated as UTF-16, wchar_t=4 as scalars.
 * @return PRIMARY/SECONDARY or NONE on shutdown/error; the reason is stored in last_status.
 */
tkui_content_dialog_result tkui_content_dialog_show(tkui_app *app,
                                                    tkui_window *owner,
                                                    const tkui_content_dialog_options *options)
{
    tkui_content_dialog_options_utf8 converted = { 0 };
    tkui_content_dialog_result result = TKUI_CONTENT_DIALOG_NONE;
    const wchar_t *strings[5];
    char *copies[5] = { 0 };
    tkui_status status = tkui_sdl_app_check(app);
    int index;
    if (status != TKUI_OK)
    {
        tkui_sdl_app_remember(app, status);
        return result;
    }
    if (!options)
    {
        tkui_sdl_app_remember(app, TKUI_ERROR_ARGUMENT);
        return result;
    }
    strings[0] = options->title;
    strings[1] = options->content;
    strings[2] = options->primary_button_text;
    strings[3] = options->secondary_button_text;
    strings[4] = options->close_button_text;
    for (index = 0; index < 5 && status == TKUI_OK; ++index)
    {
        if (strings[index])
        {
            status = strings_copy(strings[index], &copies[index]);
        }
    }
    converted.title = copies[0];
    converted.content = copies[1];
    converted.primary_button_text = copies[2];
    converted.secondary_button_text = copies[3];
    converted.close_button_text = copies[4];
    converted.default_button = options->default_button;
    if (status == TKUI_OK)
    {
        result = tkui_content_dialog_show_utf8(app, owner, &converted);
    }
    else
    {
        tkui_sdl_app_remember(app, status);
    }
    for (index = 0; index < 5; ++index)
    {
        tkui_free(copies[index]);
    }
    return result;
}
