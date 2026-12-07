/** @file tkui_sdl_code_minimal.c @brief Editor contracts for minimal assembly without text. */
#include "tkui_sdl_app_internal.h"
#include <tactik/tkui_code_editor.h>

/**
 * @brief Returns an error when accessing the editor in the minimal backend.
 * @param widget The borrowed checked node is either NULL.
 * @return The live host has either the verification status or UNSUPPORTED.
 */
static tkui_status code_unavailable(tkui_widget *widget)
{
    tkui_status status = tkui_sdl_app_widget_check(widget);
    return status == TKUI_OK ? tkui_sdl_app_remember(widget->state.app, TKUI_ERROR_UNSUPPORTED)
                             : status;
}

/**
 * @brief Gives access to read lines, selections, and revisions.
 * @param widget A non-null, live editor on its UI thread.
 * @return Borrowing document before component removal or NULL for incorrect type.
 */
const tkui_code_document *tkui_code_editor_document(tkui_widget *widget)
{
    code_unavailable(widget);
    return NULL;
}

/**
 * @brief Executes model commands and synchronizes events, highlights, and carts.
 * @param widget A non-null, live editor on its UI thread.
 * @param operation A mandatory UI thread function. It only addresses the submitted document.
 * @param context The borrowed argument of the operation before returning; assume NULL.
 * @return The status of the transaction. Already accepted changes are also visible in the case of partial rejection.
 */
tkui_status tkui_code_editor_apply(tkui_widget *widget,
                                   tkui_code_operation_fn operation,
                                   void *context)
{
    (void)operation;
    (void)context;
    return code_unavailable(widget);
}

/**
 * @brief Reports the unavailability of editor commands without a text backend.
 * @param widget The UI thread element to check, let's say NULL.
 * @param command Not used; model command value.
 * @param extend Not used; flag of selection extension.
 * @return Access error or UNSUPPORTED on the live host.
 */
tkui_status tkui_code_editor_command(tkui_widget *widget, tkui_code_command command, int extend)
{
    (void)command;
    (void)extend;
    return code_unavailable(widget);
}

/**
 * @brief Assigns the editor colors and token layout.
 * @param widget A non-null, live editor on its UI thread.
 * @param theme The palette to be copied or NULL for the auto theme.
 * @return OK on success, or a validation or allocation error.
 */
tkui_status tkui_code_editor_set_theme(tkui_widget *widget, const tkui_code_theme *theme)
{
    (void)theme;
    return code_unavailable(widget);
}

/**
 * @brief Reports that setting the Tab focus requires a text backend.
 * @param widget The UI thread widget to check, let's say NULL.
 * @param moves_focus Not used; focus transfer flag.
 * @return Access error or UNSUPPORTED on the live widget.
 */
tkui_status tkui_code_editor_set_tab_focus(tkui_widget *widget, int moves_focus)
{
    (void)moves_focus;
    return code_unavailable(widget);
}

/**
 * @brief Returns the default flag of the unavailable Tab setting.
 * @param widget The UI thread widget to check, let's say NULL.
 * @return 0; the unavailability status is retained in the application.
 */
int tkui_code_editor_get_tab_focus(tkui_widget *widget)
{
    code_unavailable(widget);
    return 0;
}

/**
 * @brief Displays indentation guides and invisible symbols.
 * @param widget A non-null, live editor on its UI thread.
 * @param guides A non-zero value includes guides.
 * @param whitespace A non-zero value displays spaces and tabs.
 * @return OK on success, or a validation or allocation error.
 */
tkui_status tkui_code_editor_set_guides(tkui_widget *widget, int guides, int whitespace)
{
    (void)guides;
    (void)whitespace;
    return code_unavailable(widget);
}

/**
 * @brief Atomically replaces the diagnostics, wrappers, tags, and virtual text of the current revision.
 * @param widget A non-null, live editor on its UI thread.
 * @param items Copyable UTF-8 ranges and caption strings; NULL only if count is zero.
 * @param count Number of records. New revision of text removes obsolete annotations.
 * @return OK on success, or a validation or allocation error.
 */
tkui_status tkui_code_editor_set_annotations(tkui_widget *widget,
                                             const tkui_code_annotation *items,
                                             size_t count)
{
    (void)items;
    (void)count;
    return code_unavailable(widget);
}

/**
 * @brief Connects the background parser of the specific language.
 * @param widget A non-null, live editor on its UI thread.
 * @param parser A workflow function or NULL for C/C++ lexicals.
 * @param context The context lives until the parser is replaced or the component is removed; NULL is allowed.
 * @return OK on success, or a validation or allocation error.
 */
tkui_status tkui_code_editor_set_parser(tkui_widget *widget,
                                        tkui_code_parse_fn parser,
                                        void *context)
{
    (void)parser;
    (void)context;
    return code_unavailable(widget);
}

/**
 * @brief Reports that custom editor schemas require a text backend.
 * @param widget The UI thread element to check, let's say NULL.
 * @param rules Not used; assume NULL.
 * @param count Not used; number of rules.
 * @return An unavailable component or argument failed.
 */
tkui_status tkui_code_editor_set_syntax_rules(tkui_widget *widget,
                                              const tkui_code_syntax_rule *rules,
                                              size_t count)
{
    (void)rules;
    (void)count;
    return code_unavailable(widget);
}

/**
 * @brief Scrolls through the visible area, preserving the selections.
 * @param widget A non-null, live editor on its UI thread.
 * @param line The first logical string from zero, limited to the end of the document.
 * @param column First grapheme from zero.
 * @return OK on success, or a validation or allocation error.
 */
tkui_status tkui_code_editor_scroll(tkui_widget *widget, size_t line, size_t column)
{
    (void)line;
    (void)column;
    return code_unavailable(widget);
}

/**
 * @brief Reports that the range display is unavailable without a text backend.
 * @param widget The UI thread element to check, let's say NULL.
 * @param first Not used; start of range in bytes.
 * @param last Not used; excluded end of range in bytes.
 * @param type Not used; display strategy.
 * @return Access error or UNSUPPORTED on the live host.
 */
tkui_status tkui_code_editor_reveal_range(tkui_widget *widget,
                                          size_t first,
                                          size_t last,
                                          tkui_code_reveal_type type)
{
    (void)first;
    (void)last;
    (void)type;
    return code_unavailable(widget);
}

/**
 * @brief Finds a tooltip, autocomplete, or CodeLens on-screen binding.
 * @param widget A non-null, live editor on its UI thread.
 * @param byte Shift UTF-8 in the current document.
 * @param rect Required output in physical pixels of the client area of the window.
 * @return 1 for visible position, 0 for out of range or error.
 */
int tkui_code_editor_anchor(tkui_widget *widget, size_t byte, tkui_pixel_rect *rect)
{
    (void)byte;
    (void)rect;
    code_unavailable(widget);
    return 0;
}

/**
 * @brief Reads the position of the last pointing or clicking on the field.
 * @param widget A non-null, live editor on its UI thread.
 * @return UTF-8 or SIZE_MAX offset when no position.
 */
size_t tkui_code_editor_hover(tkui_widget *widget)
{
    code_unavailable(widget);
    return SIZE_MAX;
}

/**
 * @brief Replaces the default combinations with a custom table with priority.
 * @param widget A non-null, live editor on its UI thread.
 * @param items Copyable combinations; NULL with zero count returns the default layout.
 * @param count Number of settings. The first match overrides the default action.
 * @return OK on success, or a validation or allocation error.
 */
tkui_status tkui_code_editor_set_keymap(tkui_widget *widget,
                                        const tkui_code_binding *items,
                                        size_t count)
{
    (void)items;
    (void)count;
    return code_unavailable(widget);
}

/**
 * @brief Highlights the next match with a passing over the end of the document.
 * @param widget A non-null, live editor on its UI thread.
 * @param pattern A required UTF-8 string.
 * @param flags TKUI_CODE_SEARCH_* flags.
 * @return 1 for match, 0 for absence, -1 for incorrect pattern or error.
 */
int tkui_code_editor_find(tkui_widget *widget, const char *pattern, unsigned flags)
{
    (void)pattern;
    (void)flags;
    code_unavailable(widget);
    return -1;
}

/* The contract is described in tkui_code_editor.h; in the minimal build search is not available. */
int tkui_code_editor_find_previous(tkui_widget *widget, const char *pattern, unsigned flags)
{
    return tkui_code_editor_find(widget, pattern, flags);
}

/* The argument contract is described in tkui_code_editor.h; search without engine is not available. */
int tkui_code_editor_find_in_range(tkui_widget *widget,
                                   const char *pattern,
                                   unsigned flags,
                                   const tkui_code_selection *range,
                                   int reverse)
{
    (void)range;
    (void)reverse;
    return tkui_code_editor_find(widget, pattern, flags);
}

/**
 * @brief Reports that the template selection is not available without a text engine.
 * @param widget A live UI thread widget, not NULL.
 * @param pattern Unused search pattern.
 * @param flags Unused search flags.
 * @param count Fixed output number of selections.
 * @return Editor unavailability error or access error.
 */
tkui_status tkui_code_editor_select_matches(tkui_widget *widget,
                                            const char *pattern,
                                            unsigned flags,
                                            size_t *count)
{
    (void)pattern;
    (void)flags;
    (void)count;
    return code_unavailable(widget);
}

/* The argument contract is described in tkui_code_editor.h; no-engine highlighting is not available. */
tkui_status tkui_code_editor_select_matches_in_range(tkui_widget *widget,
                                                     const char *pattern,
                                                     unsigned flags,
                                                     const tkui_code_selection *range,
                                                     size_t *count)
{
    (void)range;
    return tkui_code_editor_select_matches(widget, pattern, flags, count);
}

/**
 * @brief Reports the unavailability of packages in a build without a text engine.
 * @param widget A live UI thread widget, not NULL.
 * @param level The requested level of nesting, starting at 1.
 * @return Editor unavailability error or access error.
 */
tkui_status tkui_code_editor_fold_level(tkui_widget *widget, unsigned level)
{
    (void)level;
    return code_unavailable(widget);
}

/**
 * @brief Reports that the scroll navigation is not available without a text engine.
 * @param widget A live UI thread widget, not NULL.
 * @param action Unused action to jump to the block header.
 * @return Editor unavailability error or access error.
 */
tkui_status tkui_code_editor_goto_fold(tkui_widget *widget, tkui_code_action action)
{
    (void)action;
    return code_unavailable(widget);
}

/**
 * @brief Reports that the conditional wrap without a text engine is unavailable.
 * @param widget A live UI thread widget, not NULL.
 * @param collapsed The unused state of the blocks.
 * @return Editor unavailability error or access error.
 */
tkui_status tkui_code_editor_fold_all_except(tkui_widget *widget, int collapsed)
{
    (void)collapsed;
    return code_unavailable(widget);
}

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
                                         size_t *count)
{
    (void)pattern;
    (void)replacement;
    (void)flags;
    (void)count;
    return code_unavailable(widget);
}

/* The argument contract is described in tkui_code_editor.h; no-engine substitution is not available. */
tkui_status tkui_code_editor_replace_all_in_range(tkui_widget *widget,
                                                  const char *pattern,
                                                  const char *replacement,
                                                  unsigned flags,
                                                  const tkui_code_selection *range,
                                                  size_t *count)
{
    (void)range;
    return tkui_code_editor_replace_all(widget, pattern, replacement, flags, count);
}

/**
 * @brief Reports that a single replacement is unavailable in a build without an editor.
 * @param widget UI thread widget, not NULL.
 * @param pattern Borrowed UTF-8 with zero; not readable.
 * @param replacement Borrowed UTF-8 substitution string with zero; unreadable.
 * @param flags TKUI_CODE_SEARCH_* bits; ignored.
 * @param range Borrowing area or NULL; not read.
 * @param count Output of the number of matches; saved on error.
 * @return UNSUPPORTED or widget error.
 */
tkui_status tkui_code_editor_replace_next_in_range(tkui_widget *widget,
                                                   const char *pattern,
                                                   const char *replacement,
                                                   unsigned flags,
                                                   const tkui_code_selection *range,
                                                   size_t *count)
{
    (void)range;
    return tkui_code_editor_replace_all(widget, pattern, replacement, flags, count);
}

/**
 * @brief Returns the area of the last pointer hit.
 * @param widget A non-null, live editor on its UI thread.
 * @return The field number or TKUI_CODE_GUTTER_NONE for text or invalid widget.
 */
tkui_code_gutter tkui_code_editor_gutter(tkui_widget *widget)
{
    code_unavailable(widget);
    return TKUI_CODE_GUTTER_NONE;
}

/**
 * @brief Reads active annotations, including the state of the packages.
 * @param widget A non-null, live editor on its UI thread.
 * @param count Mandatory output of the number of records.
 * @return The borrowed array until the next edit of the document or annotations; NULL for an empty array.
 */
const tkui_code_annotation *tkui_code_editor_annotations(tkui_widget *widget, size_t *count)
{
    if (count)
    {
        *count = 0;
    }
    code_unavailable(widget);
    return NULL;
}
