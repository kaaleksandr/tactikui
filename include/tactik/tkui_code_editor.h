/** @file tkui_code_editor.h @brief Multiline editor and IDE extension points. */
#ifndef TACTIK_CODE_EDITOR_H
#define TACTIK_CODE_EDITOR_H
#include "tkui_code_document.h"
#include "tkui_code_syntax.h"
#include "tkui_code_view.h"
#ifdef __cplusplus
extern "C"
{
#endif

/** @brief Combination modifiers; CapsLock and NumLock are not involved. */
enum
{
    TKUI_CODE_KEY_SHIFT = 1,
    TKUI_CODE_KEY_CTRL = 2,
    TKUI_CODE_KEY_ALT = 4,
    TKUI_CODE_KEY_SUPER = 8,
    TKUI_CODE_KEY_AFTER_CTRL_K = 16 /**< The second key of the Code View sequence. */
};

/** @brief Special keys; Unicode bar code points are used for letters. */
typedef enum tkui_code_key
{
    TKUI_CODE_KEY_ENTER = 0x110000,
    TKUI_CODE_KEY_ESCAPE,
    TKUI_CODE_KEY_TAB,
    TKUI_CODE_KEY_BACKSPACE,
    TKUI_CODE_KEY_DELETE,
    TKUI_CODE_KEY_INSERT,
    TKUI_CODE_KEY_LEFT,
    TKUI_CODE_KEY_RIGHT,
    TKUI_CODE_KEY_UP,
    TKUI_CODE_KEY_DOWN,
    TKUI_CODE_KEY_HOME,
    TKUI_CODE_KEY_END,
    TKUI_CODE_KEY_PAGE_UP,
    TKUI_CODE_KEY_PAGE_DOWN,
    TKUI_CODE_KEY_F1,
    TKUI_CODE_KEY_F2,
    TKUI_CODE_KEY_F3,
    TKUI_CODE_KEY_F4,
    TKUI_CODE_KEY_F5,
    TKUI_CODE_KEY_F6,
    TKUI_CODE_KEY_F7,
    TKUI_CODE_KEY_F8,
    TKUI_CODE_KEY_F9,
    TKUI_CODE_KEY_F10,
    TKUI_CODE_KEY_F11,
    TKUI_CODE_KEY_F12
} tkui_code_key;

/** @brief UI actions complement the tkui_code_command commands. */
typedef enum tkui_code_action
{
    TKUI_CODE_ACTION_COPY = 1000,
    TKUI_CODE_ACTION_CUT,
    TKUI_CODE_ACTION_PASTE,
    TKUI_CODE_ACTION_SAVE,
    TKUI_CODE_ACTION_FIND,
    TKUI_CODE_ACTION_REPLACE,
    TKUI_CODE_ACTION_COMPLETE,
    TKUI_CODE_ACTION_PAGE_UP,
    TKUI_CODE_ACTION_PAGE_DOWN,
    TKUI_CODE_ACTION_TOGGLE_TAB_FOCUS, /**< Toggles Tab and Shift+Tab between indentation and focus. */
    TKUI_CODE_ACTION_NEXT_DIAGNOSTIC, /**< Next diagnostics position with a transition through the end. */
    TKUI_CODE_ACTION_PREVIOUS_DIAGNOSTIC, /**< Previous diagnostics item. */
    TKUI_CODE_ACTION_GOTO_BRACKET,     /**< Move to the parenthesis; extend preserves the anchor. */
    TKUI_CODE_ACTION_SCROLL_LINE_UP,   /**< Scrolls up one visible line. */
    TKUI_CODE_ACTION_SCROLL_LINE_DOWN, /**< Scrolls down one visible line. */
    TKUI_CODE_ACTION_SCROLL_PAGE_UP,   /**< Scrolls up one visible page. */
    TKUI_CODE_ACTION_SCROLL_PAGE_DOWN, /**< Scrolls down one visible page. */
    TKUI_CODE_ACTION_FOLD,             /**< Collapses the nearest block of the main cart. */
    TKUI_CODE_ACTION_UNFOLD,           /**< Unlocks the nearest closed block. */
    TKUI_CODE_ACTION_TOGGLE_FOLD,      /**< Switches to the nearest main cart unit. */
    TKUI_CODE_ACTION_FOLD_ALL,         /**< Finds blocks by indentation and collapses them. */
    TKUI_CODE_ACTION_UNFOLD_ALL,       /**< Expand all collapsed blocks. */
    TKUI_CODE_ACTION_FOLD_RECURSIVELY, /**< Collapses the current frame and nested frames. */
    TKUI_CODE_ACTION_UNFOLD_RECURSIVELY, /**< Expand the current frame and nested frames. */
    TKUI_CODE_ACTION_FOLD_LEVEL_1,       /**< Collapses first-level blocks outside the cart. */
    TKUI_CODE_ACTION_FOLD_LEVEL_2,       /**< Collapses second-level blocks outside the cart. */
    TKUI_CODE_ACTION_FOLD_LEVEL_3,       /**< Collapses third-level blocks outside the cart. */
    TKUI_CODE_ACTION_FOLD_LEVEL_4,       /**< Collapses the fourth-level blocks outside the cart. */
    TKUI_CODE_ACTION_FOLD_LEVEL_5,       /**< Collapses the fifth-level blocks outside the cart. */
    TKUI_CODE_ACTION_FOLD_LEVEL_6,       /**< Collapses the sixth-level blocks outside the cart. */
    TKUI_CODE_ACTION_FOLD_LEVEL_7,       /**< Collapses seventh-level blocks outside the cart. */
    TKUI_CODE_ACTION_TOGGLE_OVERWRITE,   /**< Toggles keyboard input substitution. */
    TKUI_CODE_ACTION_GOTO_PARENT_FOLD,   /**< Moves to the header of the containing block. */
    TKUI_CODE_ACTION_GOTO_PREVIOUS_FOLD, /**< Moves to the previous block heading. */
    TKUI_CODE_ACTION_GOTO_NEXT_FOLD,     /**< Moves to the next block heading. */
    TKUI_CODE_ACTION_FOLD_ALL_EXCEPT,    /**< Collapses blocks outside the selected branches. */
    TKUI_CODE_ACTION_UNFOLD_ALL_EXCEPT   /**< Expand blocks outside the selected branches. */
} tkui_code_action;

/** @brief Application command range: create TKUI_CODE_COMMAND without changing the document themselves. */
enum
{
    TKUI_CODE_ACTION_CUSTOM_FIRST = 2000,
    TKUI_CODE_ACTION_CUSTOM_LAST = 65535
};

/** @brief Binding a model command or UI action to a key and precise modifiers. */
typedef struct tkui_code_binding
{
    uint32_t key;
    unsigned modifiers; /**< Modifier keys, for Code View allow AFTER_CTRL_K. */
    int command;        /**< Model command, UI action, or application command number 2000..65535. */
    int extend;         /**< A non-zero value expands the selection when moved. */
} tkui_code_binding;

/**
 * @brief Assigns the EditLine field the application command keys for the editor panel.
 * @param widget The EditLine live field of the UI thread, not NULL.
 * @param items Copyable combinations CUSTOM_FIRST..CUSTOM_LAST with extend=0; NULL clears the
 * table at count=0. The first match wins.
 * @param count The number of combinations in items.
 * @return OK either check or memory error; the previous table is saved in case of error.
 * @note The TKUI_CODE_COMMAND event is received by the field handler. The active IME
 * composition has priority. The table absorbs the keystrokes and auto-repeats. Use combinations
 * for commands that do not create separate text input events.
 */
tkui_status tkui_edit_line_set_command_keymap(tkui_widget *widget,
                                              const tkui_code_binding *items,
                                              size_t count);

/** @brief A way to display the range without changing the carts and keyboard focus. */
typedef enum tkui_code_reveal_type
{
    TKUI_CODE_REVEAL_DEFAULT,           /**< Minimum scroll to range. */
    TKUI_CODE_REVEAL_CENTER,            /**< Center the range vertically. */
    TKUI_CODE_REVEAL_CENTER_IF_OUTSIDE, /**< Centering only outside the visible area. */
    TKUI_CODE_REVEAL_TOP                /**< The first row of the range at the top. */
} tkui_code_reveal_type;

/**
 * @brief Edits the model in the UI thread before publishing events.
 * @param document Borrowed modifiable model, not NULL; do not destroy or save.
 * @param context The borrowed argument of the caller code or NULL.
 * @return The result of the model commands.
 */
typedef tkui_status (*tkui_code_operation_fn)(tkui_code_document *document, void *context);

/**
 * @brief Creates a UTF-8 editor with C/C++ background highlighting.
 * @param parent The UI thread container that takes ownership of the component.
 * @param text Source UTF-8 string with zero, copied. Empty string allowed.
 * @return Borrowed editor or NULL with reason in last_status.
 */
tkui_widget *tkui_code_editor_utf8(tkui_widget *parent, const char *text);

/**
 * @brief Gives access to read lines, selections, and revisions.
 * @param widget A non-null, live editor on its UI thread.
 * @return Borrowing document before component removal or NULL for incorrect type.
 */
const tkui_code_document *tkui_code_editor_document(tkui_widget *widget);

/**
 * @brief Toggles the disable of user editing, while preserving navigation and selection.
 * @param widget A non-null, live editor on its UI thread.
 * @param read_only A non-zero value enables mode; disabled by default.
 * @return OK or access/platform error. Successful enable terminates the user's own text input
 *     and cancels the IME composition without changing the text, selections, and history. The
 *     set_text, apply, apply_edits, and replace_all program keys remain available to the
 *     application. Rendering retains normal colors; standard Tab/Shift+Tab passes focus to
 *     neighbors.
 */
tkui_status tkui_code_editor_set_read_only(tkui_widget *widget, int read_only);

/**
 * @brief Reads the user-edit-prohibited mode.
 * @param widget A non-null, live editor on its UI thread.
 * @return 1 in read-only mode, 0 in normal mode or error; the access error is stored in the
 *     last_status of the application if it is available.
 */
int tkui_code_editor_get_read_only(tkui_widget *widget);

/**
 * @brief Toggles the substitution mode for plain text input.
 * @param widget Live UI thread editor, not NULL; ownership is not passed.
 * @param overwrite A non-zero value includes the mode that is disabled by default.
 * @return OK or check error; when changing mode publishes TKUI_CODE_OVERWRITE_CHANGED.
 */
tkui_status tkui_code_editor_set_overwrite(tkui_widget *widget, int overwrite);

/**
 * @brief Reads the override configuration of this editor.
 * @param widget Live UI thread editor, not NULL; ownership is not passed.
 * @return 1 in substitution mode, otherwise 0; incorrect access saves application error.
 */
int tkui_code_editor_get_overwrite(tkui_widget *widget);

/**
 * @brief Switches Tab and Shift+Tab between editing indents and focus navigation.
 * @param widget Live UI thread editor, not NULL; ownership is not passed.
 * @param moves_focus A non-zero value selects focus navigation.
 * @return OK or check or handler error TKUI_CODE_TAB_FOCUS_CHANGED.
 */
tkui_status tkui_code_editor_set_tab_focus(tkui_widget *widget, int moves_focus);

/**
 * @brief Reads the specified Tab and Shift+Tab behavior.
 * @param widget A non-null, live editor on its UI thread.
 * @return 1 in focus navigation mode, 0 in normal mode or error. Read-only mode passes focus
 *     regardless of this setting.
 */
int tkui_code_editor_get_tab_focus(tkui_widget *widget);

/**
 * @brief Configures the distribution of the clipboard lines across multiple selections.
 * @param widget Live UI thread editor, not NULL; ownership is not passed.
 * @param spread A non-zero value spreads lines with equal number of selections. On by default.
 *     Zero inserts full text at each selection.
 * @return OK or access check failed.
 */
tkui_status tkui_code_editor_set_paste_spread(tkui_widget *widget, int spread);

/**
 * @brief Reads the buffer string allocation configuration.
 * @param widget A non-null, live editor on its UI thread.
 * @return 1 if distribution is enabled, otherwise 0; the error is stored in the application.
 */
int tkui_code_editor_get_paste_spread(tkui_widget *widget);

/**
 * @brief Executes model commands and synchronizes events, highlights, and carts.
 * @param widget A non-null, live editor on its UI thread.
 * @param operation A mandatory UI thread function. It only addresses the submitted document.
 * @param context The borrowed argument of the operation before returning; assume NULL.
 * @return The status of the transaction. Already accepted changes are also visible in the case of
 *     partial rejection.
 */
tkui_status tkui_code_editor_apply(tkui_widget *widget,
                                   tkui_code_operation_fn operation,
                                   void *context);

/**
 * @brief Executes a single model command through the common event and update mechanism of the view.
 * @param widget A non-null, live editor on its UI thread.
 * @param command The value of tkui_code_command, without UI actions TKUI_CODE_ACTION_*.
 * @param extend A non-zero value expands the selection during navigation; ignored during editing.
 * @return The status of the model command or access error. The document_command contract is
 *     valid; the CHANGE/CURSOR_MOVED user handlers can remove the component. This is a software
 *     operation: allowed in read-only, like apply. The user edit buttons must respect
 *     get_read_only; keyboard input checks it automatically.
 */
tkui_status tkui_code_editor_command(tkui_widget *widget, tkui_code_command command, int extend);

/**
 * @brief Apply a replacement pack with a single undo and synchronize highlighting and events.
 * @param widget A non-null, live editor on its UI thread.
 * @param edits The array borrowed before returning under the document_apply_edits contract;
 *     NULL is allowed only with count=0. Text and ranges refer to the source revision.
 * @param count Number of substitutions in random order.
 * @param expected_revision The expected revision of the document or 0 without check for obsolete.
 * @return OK, ARGUMENT, VALIDATION, MEMORY or a thread error; failure does not change the document.
 */
tkui_status tkui_code_editor_apply_edits(tkui_widget *widget,
                                         const tkui_code_text_edit *edits,
                                         size_t count,
                                         uint64_t expected_revision);

/**
 * @brief Assigns the editor colors and token layout.
 * @param widget A non-null, live editor on its UI thread.
 * @param theme The palette to be copied or NULL for the auto theme.
 * @return OK on success, or a validation or allocation error.
 */
tkui_status tkui_code_editor_set_theme(tkui_widget *widget, const tkui_code_theme *theme);

/**
 * @brief Atomically sets the layout of the user categories highlight.
 * @param widget A non-null, live editor on its UI thread.
 * @param items Copiable entries with unique kind, order arbitrary; NULL is allowed only with
 *     count=0. The tkui_code_token_style_entry contract is valid.
 * @param count Number of categories; zero clears the table. Without entry, the category is drawn as
 *     PLAIN.
 * @return OK, ARGUMENT, MEMORY or thread error; failure saves the previous table. Text,
 *     highlights, parser, annotations, and history are not changed. The theme changes the
 *     inherited fields.
 */
tkui_status tkui_code_editor_set_token_styles(tkui_widget *widget,
                                              const tkui_code_token_style_entry *items,
                                              size_t count);

/**
 * @brief Displays indentation guides and invisible symbols.
 * @param widget A non-null, live editor on its UI thread.
 * @param guides A non-zero value includes guides.
 * @param whitespace A non-zero value displays spaces and tabs.
 * @return OK on success, or a validation or allocation error.
 */
tkui_status tkui_code_editor_set_guides(tkui_widget *widget, int guides, int whitespace);

/**
 * @brief Atomically replaces the diagnostics, wrappers, tags, and virtual text of the current
 *     revision.
 * @param widget A non-null, live editor on its UI thread.
 * @param items Copyable UTF-8 ranges and caption strings; NULL only if count is zero.
 * @param count Number of records. Edits move adjacent tags and remove affected ones.
 * @return OK on success, or a validation or allocation error.
 */
tkui_status tkui_code_editor_set_annotations(tkui_widget *widget,
                                             const tkui_code_annotation *items,
                                             size_t count);

/**
 * @brief Atomarno replaces a separate collection of diagnostics, while retaining the usual
 *     annotations.
 * @param widget A non-null, live editor on its UI thread.
 * @param items Copied entries and strings are UTF-8; NULL is allowed only with count=0.
 * @param count Number of records in random order; zero clears the diagnostics.
 * @param expected_revision Expected revision of the text; 0 disables the obsolescence check.
 * @return OK, ARGUMENT, VALIDATION for outdated revision, MEMORY, or thread error. If failed,
 *     the previous collection is retained. Text, selections, and undo are not changed.
 */
tkui_status tkui_code_editor_set_diagnostics(tkui_widget *widget,
                                             const tkui_code_diagnostic *items,
                                             size_t count,
                                             uint64_t expected_revision);

/**
 * @brief Reads the current diagnostics collection in the order of last installation.
 * @param widget A non-null, live editor on its UI thread.
 * @param count Required output of the number of records; returns zero on error.
 * @return Borrowing array before replacing, editing text, or removing a widget; NULL if
 *     collection is empty or error. Editing moves adjacent and deletes affected records.
 */
const tkui_code_diagnostic *tkui_code_editor_diagnostics(tkui_widget *widget, size_t *count);

/**
 * @brief Finds diagnostics in the position of the cart or guidance.
 * @param widget A non-null, live editor on its UI thread.
 * @param byte UTF-8 offset; for non-empty ranges, end is omitted.
 * @return The borrowed record before the collection/text change or widget removal; NULL if not.
 *     If crossed, the error is selected, then the shortest range, then the first record. Empty
 *     diagnostics match only its position.
 */
const tkui_code_diagnostic *tkui_code_editor_diagnostic_at(tkui_widget *widget, size_t byte);

/**
 * @brief Highlights the nearest diagnostics at the start position, revealing the hidden wraps.
 * @param widget A non-null, live editor on its UI thread.
 * @param previous A non-zero value selects the previous position, a zero value selects the next
 *     position.
 * @return 1 for transition, 0 for empty collection, -1 for error. Search goes strictly from the
 *     cart and goes through the end/beginning of the document; equal beginnings are considered
 *     as one position. Publishes the move event, does not change text and history; scroll is
 *     performed at frame.
 */
int tkui_code_editor_goto_diagnostic(tkui_widget *widget, int previous);

/**
 * @brief Moves the carriages to the pair of brackets ()/[]/{}, excluding lines and comments.
 * @param widget Live UI thread editor, not NULL; read-only mode allowed.
 * @param extend A non-zero value preserves the anchor; zero collapses the found selections.
 * @return 1 when at least one carriage is crossing, 0 without a pair or until the backlight is
 *     ready,
 *     -1 on error. The right bracket is checked, then the left; the transition keeps the side
 *     of the cart relative to the bracket and unfolds the scroll. Text and undo/redo are not
 *     changed. User categories are considered on the basis of STRING/COMMENT. The move event
 *     may delete the editor or window; check the lifetime of your pointers after the call.
 */
int tkui_code_editor_goto_bracket(tkui_widget *widget, int extend);

/**
 * @brief Changes the wrap in the main cart row or the nearest containing block.
 * @param widget Live UI thread editor, not NULL; read-only mode enabled.
 * @param action FOLD, UNFOLD, TOGGLE_FOLD, FOLD_RECURSIVELY or UNFOLD_RECURSIVELY from the
 *     tkui_code_action enumeration. Recursive collapse searches for blocks by indentation, and
 *     for a string without a block found, checks for square brackets in the header.
 * @return OK, even if there is no block, or an access, argument, or memory error. When
 *     collapsed, the hidden ends of the selections move to the end of the header.
 */
tkui_status tkui_code_editor_fold_at_caret(tkui_widget *widget, tkui_code_action action);

/**
 * @brief Collapses blocks by annotations and indents or expands all the folds.
 * @param widget Live UI thread editor, not NULL; read-only mode enabled.
 * @param collapsed A non-zero value collapses the blocks, a zero value unfolds them.
 * @return OK or access or memory error. Hidden ends of selections are moved to the end of the
 *     visible header. Explicit wrapping has priority on its own line; memory failure preserves
 *     the selections and wrappings.
 */
tkui_status tkui_code_editor_fold_all(tkui_widget *widget, int collapsed);

/**
 * @brief Collapses the blocks of the specified level, keeping the block below the main cart.
 * @param widget Live UI thread editor, not NULL; read-only mode enabled.
 * @param level The nesting level, starting at 1 for outer units.
 * @return OK or access, argument or memory error. Saves rolls and selections on memory failure.
 *     Blockless level is acceptable.
 */
tkui_status tkui_code_editor_fold_level(tkui_widget *widget, unsigned level);

/**
 * @brief Moves the main cart to the beginning of the block header line.
 * @param widget Live UI thread editor, not NULL; read-only mode enabled.
 * @param action One of the actions of TKUI_CODE_ACTION_GOTO_*_FOLD.
 * @return OK (including without target) or access, argument, or memory error. When switching,
 *     one carriage remains and blocks that hide the target are revealed.
 */
tkui_status tkui_code_editor_goto_fold(tkui_widget *widget, tkui_code_action action);

/**
 * @brief Changes the wrappings outside the blocks at the beginning of the selections, their
 *     ancestors and attachments.
 * @param widget Live UI thread editor, not NULL; read-only mode enabled.
 * @param collapsed A non-zero value collapses the blocks, a zero value unfolds them.
 * @return OK or access or memory error; fails to save selections and rolls.
 */
tkui_status tkui_code_editor_fold_all_except(tkui_widget *widget, int collapsed);

/**
 * @brief Connects the background parser of the specific language.
 * @param widget A non-null, live editor on its UI thread.
 * @param parser A workflow function or NULL for C/C++ lexicals.
 * @param context The context lives until the parser is replaced or the component is removed; NULL
 *     is allowed.
 * @return OK on success, or a validation or allocation error.
 */
tkui_status tkui_code_editor_set_parser(tkui_widget *widget,
                                        tkui_code_parse_fn parser,
                                        void *context);

/**
 * @brief Atomarly selects the ready-made highlighting and comment/autopair rules of the same
 *     language.
 * @param widget A non-null, live editor on its UI thread.
 * @param language The language from TKUI_CODE_LANGUAGE_* to COUNT.
 * @return OK, ARGUMENT, MEMORY or thread error; failure keeps the previous language. Text,
 *     selections, history, diagnostics, and indentation settings are not changed.
 */
tkui_status tkui_code_editor_set_language(tkui_widget *widget, tkui_code_language language);

/**
 * @brief Copy input rules regardless of the highlighting parser installed.
 * @param widget A non-null, live editor on its UI thread.
 * @param rules Borrowing configuration from the tkui_code_editing_rules contract; NULL restores
 *     C/C++ rules. The previous lines can be released after return.
 * @return OK, ARGUMENT, MEMORY or thread error; if failed, the previous configuration is
 *     retained. Text, selections, history, and configure flags are not changed; the call group
 *     is terminated.
 */
tkui_status tkui_code_editor_set_editing_rules(tkui_widget *widget,
                                               const tkui_code_editing_rules *rules);

/**
 * @brief Atomarly replaces the highlighting with its own scheme without changing the text or
 *     history.
 * @param widget A non-null, live editor on its UI thread.
 * @param rules The array of rules and rows to be copied; NULL is allowed only if count=0.
 * @param count Number of rules, zero turns off the highlighting. First match has priority.
 * @return OK or check/memory error; if error, the previous schema is saved. To return to the
 * finished schema, use set_parser with a callback from syntax_preset.
 */
tkui_status tkui_code_editor_set_syntax_rules(tkui_widget *widget,
                                              const tkui_code_syntax_rule *rules,
                                              size_t count);

/**
 * @brief Scrolls through the visible area, preserving the selections.
 * @param widget A non-null, live editor on its UI thread.
 * @param line The first logical string from zero, limited to the end of the document.
 * @param column First grapheme from zero.
 * @return OK on success, or a validation or allocation error.
 */
tkui_status tkui_code_editor_scroll(tkui_widget *widget, size_t line, size_t column);

/**
 * @brief Orders the range to be displayed at the next frame training, preserving the selections.
 * @param widget Live UI thread editor, not NULL; read-only mode enabled.
 * @param first The beginning of the semi-open UTF-8 range at the grapheme boundary.
 * @param last End at the grapheme boundary: first <= last <= length; equality shows position.
 * @param type TKUI_CODE_REVEAL_* strategy. Centering is evaluated in text strings.
 * @return OK or Access Error/ARGUMENT; invalid arguments save the previous request. Shows the
 *     hidden range wraps. If the range is not fitted, the start has priority. Horizontally
 *     shows the start, for a single line also the end if sufficient width. The last request
 *     overrides the previous one; editing, reselection, or explicit scrolling cancels the
 *     request. The hidden component executes it when it appears. Events are not published.
 */
tkui_status tkui_code_editor_reveal_range(tkui_widget *widget,
                                          size_t first,
                                          size_t last,
                                          tkui_code_reveal_type type);

/**
 * @brief Finds a tooltip, autocomplete, or CodeLens on-screen binding.
 * @param widget A non-null, live editor on its UI thread.
 * @param byte Shift UTF-8 in the current document.
 * @param rect Required output in physical pixels of the client area of the window.
 * @return 1 for visible position, 0 for out of range or error.
 */
int tkui_code_editor_anchor(tkui_widget *widget, size_t byte, tkui_pixel_rect *rect);

/**
 * @brief Reads the position of the last pointing or clicking on the field.
 * @param widget A non-null, live editor on its UI thread.
 * @return UTF-8 or SIZE_MAX offset when no position.
 */
size_t tkui_code_editor_hover(tkui_widget *widget);

/**
 * @brief Returns the area of the last pointer hit.
 * @param widget A non-null, live editor on its UI thread.
 * @return The field number or TKUI_CODE_GUTTER_NONE for text or invalid widget.
 */
tkui_code_gutter tkui_code_editor_gutter(tkui_widget *widget);

/**
 * @brief Reads active annotations, including the state of the packages.
 * @param widget A non-null, live editor on its UI thread.
 * @param count Mandatory output of the number of records.
 * @return The borrowed array until the next edit of the document or annotations; NULL for an empty
 *     array.
 */
const tkui_code_annotation *tkui_code_editor_annotations(tkui_widget *widget, size_t *count);

/**
 * @brief Replaces the default combinations with a custom table with priority.
 * @param widget A non-null, live editor on its UI thread.
 * @param items Copyable combinations; NULL with zero count returns the default layout.
 * @param count Number of settings. The first match overrides the default action.
 * @return OK or check or memory error. The CUSTOM_FIRST..CUSTOM_LAST commands create
 *     TKUI_CODE_COMMAND with a number in value and also work in read-only. They do not change
 *     the document themselves; the read-only check before user edits such a command is on the
 *     application.
 */
tkui_status tkui_code_editor_set_keymap(tkui_widget *widget,
                                        const tkui_code_binding *items,
                                        size_t count);

/**
 * @brief Highlights the next match with a passing over the end of the document.
 * @param widget A non-null, live editor on its UI thread.
 * @param pattern A required UTF-8 string.
 * @param flags TKUI_CODE_SEARCH_* flags.
 * @return 1 for match, 0 for absence, -1 for incorrect pattern or error.
 */
int tkui_code_editor_find(tkui_widget *widget, const char *pattern, unsigned flags);

/**
 * @brief Selects the previous match from the beginning of the main selection with a cross-section
 *     through the beginning.
 * @param widget Live UI thread editor, not NULL; read-only mode allowed.
 * @param pattern Borrowing UTF-8 pattern with zero, not NULL.
 * @param flags TKUI_CODE_SEARCH_* flags.
 * @return 1 for match, 0 for absence, -1 for incorrect pattern or error.
 */
int tkui_code_editor_find_previous(tkui_widget *widget, const char *pattern, unsigned flags);

/**
 * @brief Highlights the closest match to a loop transition within the range.
 * @param widget Live UI thread editor, not NULL; enabled read-only.
 * @param pattern Borrowed UTF-8 pattern with zero, not NULL.
 * @param flags TKUI_CODE_SEARCH_* bits.
 * @param range The borrowed anchor..caret range in bytes on the graphics borders; NULL means
 *     the entire document.
 * @param reverse At 0 searches forward, otherwise backward.
 * @return 1 for match, 0 for absence, -1 for invalid arguments or error.
 */
int tkui_code_editor_find_in_range(tkui_widget *widget,
                                   const char *pattern,
                                   unsigned flags,
                                   const tkui_code_selection *range,
                                   int reverse);

/**
 * @brief Selects all non-empty matches on the graph boundary, including read-only mode.
 * @param widget A non-null, live editor on its UI thread.
 * @param pattern Borrowed UTF-8 pattern with zero, not NULL.
 * @param flags TKUI_CODE_SEARCH_* bits.
 * @param count Mandatory output of number of created allocations, saved in case of error.
 * @return OK or error; if no match, save the current selection.
 */
tkui_status tkui_code_editor_select_matches(tkui_widget *widget,
                                            const char *pattern,
                                            unsigned flags,
                                            size_t *count);

/**
 * @brief Selects all non-empty matches on the boundaries of the graphs within the domain.
 * @param widget Live UI thread editor, not NULL; enabled read-only.
 * @param pattern Borrowed UTF-8 pattern with zero, not NULL.
 * @param flags TKUI_CODE_SEARCH_* bits.
 * @param range The borrowed anchor..caret range in bytes on the graphics borders; NULL means
 *     the entire document.
 * @param count Mandatory exit of the number of allocations on success.
 * @return OK or error; if no match, save the current selection.
 */
tkui_status tkui_code_editor_select_matches_in_range(tkui_widget *widget,
                                                     const char *pattern,
                                                     unsigned flags,
                                                     const tkui_code_selection *range,
                                                     size_t *count);

/**
 * @brief Replaces all matches with one history operation.
 * @param widget A non-null, live editor on its UI thread.
 * @param pattern Required UTF-8 search string.
 * @param replacement Required UTF-8 substitution string.
 * @param flags TKUI_CODE_SEARCH_* flags.
 * @param count Mandatory exit number of replacements.
 * @return OK on success, or a validation or allocation error.
 */
tkui_status tkui_code_editor_replace_all(tkui_widget *widget,
                                         const char *pattern,
                                         const char *replacement,
                                         unsigned flags,
                                         size_t *count);

/**
 * @brief Replaces matches in the area of one undo operation, like a software edit.
 * @param widget A non-null, live editor on its UI thread.
 * @param pattern Borrowed UTF-8 pattern with zero, not NULL.
 * @param replacement Borrowing UTF-8 substitution string with zero, not NULL.
 * @param flags TKUI_CODE_SEARCH_* bits.
 * @param range The borrowed anchor..caret area in bytes at the edge of the graph; NULL means
 *     the entire document. An empty match at the right edge is included.
 * @param count Mandatory exit number of replacements on success.
 * @return OK on success, or a validation or allocation error.
 */
tkui_status tkui_code_editor_replace_all_in_range(tkui_widget *widget,
                                                  const char *pattern,
                                                  const char *replacement,
                                                  unsigned flags,
                                                  const tkui_code_selection *range,
                                                  size_t *count);

/**
 * @brief Programmatically replaces the nearest match to the right with a loop search within the
 *     range. With REPLACE_CURRENT a non-empty primary selection is checked for an exact match
 *     first.
 * @param widget A non-null, live editor on its UI thread.
 * @param pattern Borrowed UTF-8 pattern with zero, not NULL.
 * @param replacement Borrowing UTF-8 string with zero, not NULL; syntax as in replace_all.
 * @param flags TKUI_CODE_SEARCH_* bits.
 * @param range The borrowed anchor..caret range in bytes on the graphics borders; NULL means
 *     the entire document.
 * @param count Mandatory output of the number of processed matches (0 or 1) on success.
 * @return OK on success or widget error or replacement handling without partial editing.
 */
tkui_status tkui_code_editor_replace_next_in_range(tkui_widget *widget,
                                                   const char *pattern,
                                                   const char *replacement,
                                                   unsigned flags,
                                                   const tkui_code_selection *range,
                                                   size_t *count);

#ifdef __cplusplus
}
#endif
#endif
