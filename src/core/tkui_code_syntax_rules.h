/** @file tkui_code_syntax_rules.h @brief Ownership and analysis of user schemes. */
#ifndef TACTIK_CORE_TKUI_CODE_SYNTAX_RULES_H
#define TACTIK_CORE_TKUI_CODE_SYNTAX_RULES_H
#include "tactik/tkui_code_syntax.h"

/**
 * @brief Checks the rules and creates an independent copy of the rules.
 * @param rules Borrowed array; NULL allowed if count=0.
 * @param count Number of rules.
 * @param context Mandatory context output, NULL on error.
 * @return OK or argument, UTF-8 or memory error.
 */
tkui_status tkui_code_rules_copy(const tkui_code_syntax_rule *rules, size_t count, void **context);

/**
 * @brief Releases a copy of the rules when the workflow is stopped.
 * @param context The owner context from rules_copy or NULL.
 * @return Returns nothing; frees the array and all the strings.
 */
void tkui_code_rules_destroy(void *context);

/**
 * @brief Decomposes the entire snapshot by user rules.
 * @param context The unchangeable context from rules_copy, not NULL.
 * @param text Borrowing strict UTF-8 with zero, not NULL.
 * @param length The length of text in non-zero bytes.
 * @param edit Not used, let's say NULL.
 * @param emit The recipient of non-intersecting tokens, not NULL.
 * @param sink Borrowing context emit, let's say NULL.
 * @return 1 on success, 0 on failure emit.
 */
int tkui_code_rules_parse(void *context,
                          const char *text,
                          size_t length,
                          const tkui_code_parse_edit *edit,
                          tkui_code_emit_fn emit,
                          void *sink);
#endif
