/** @file tkui_validation.h @brief General text/int32 rules and form validation without GUI and locale. */
#ifndef TACTIK_CORE_TKUI_VALIDATION_H
#define TACTIK_CORE_TKUI_VALIDATION_H
#include <tactik/tui.h>
#include "tkui_tree.h"
#ifdef __cplusplus
extern "C"
{
#endif
/**
 * @brief Checks the consistency of the copied rules without changing the values.
 * @param rules Borrowing rules are either NULL.
 * @return 1 for allowed rules, otherwise 0; required is treated as a logical flag.
 */
int tkui_core_validation_rules_valid(const tkui_text_validation_rules *rules);
/**
 * @brief Checks UTF-8: binding, encoding, scalar length, and integer.
 * @param text Borrowed UTF-8 with zero; not NULL, not changing.
 * @param rules Borrowing agreed rules; not NULL.
 * @param error Mandatory cause output; preserved if argument fails.
 * @return OK, including the rejection of the value in error, or ARGUMENT for invalid arguments.
 * @note An empty optional value omits length/number; spaces are not removed. No memory is
 * allocated, no callbacks are called, no uncommitted preedit is passed.
 */
tkui_status tkui_core_validate_utf8(const char *text,
                                    const tkui_text_validation_rules *rules,
                                    tkui_text_validation_error *error);
/**
 * @brief Checks UTF-16 with the same algorithm, including the integrity of surrogate pairs.
 * @param text Borrowing 16-bit code units with zero; not NULL.
 * @param rules Borrowing agreed rules; not NULL.
 * @param error Mandatory cause output; preserved if argument fails.
 * @return OK with reason for rejection or ARGUMENT for incorrect arguments; no allocations.
 */
tkui_status tkui_core_validate_utf16(const uint16_t *text,
                                     const tkui_text_validation_rules *rules,
                                     tkui_text_validation_error *error);
/**
 * @brief Reads the current validity of a field without changing the tree and calling user code.
 * @param node Borrowed node under owner retention; not NULL.
 * @param context Borrowing backend context before returning bypass; NULL allowed to the adapter.
 * @return A non-zero value for the live available visible field, otherwise zero.
 */
typedef int (*tkui_validation_candidate_fn)(const void *node, void *context);
/**
 * @brief Checks a single locked field; callbacks can change the tree.
 * @param node Borrowed valid node under owner retention; not NULL.
 * @param context Borrowing backend context before returning bypass; NULL allowed to the adapter.
 * @return OK, VALIDATION or a fatal error interrupting the bypass.
 */
typedef tkui_status (*tkui_validation_field_fn)(void *node, void *context);
/**
 * @brief Checks independent snapshot of subtree fields without focus and recursive bypass.
 * @param tree Borrowed adapter with read; not NULL.
 * @param root Borrowed live root; not NULL, removing it interrupts the check.
 * @param candidate Mandatory read-only filter; re-called before checking each field.
 * @param validate Mandatory check of fields with possible user callbacks.
 * @param context Borrowing context of both callbacks; NULL is allowed under their contract.
 * @param first_invalid Optional first failure ID output; is zero before verification.
 * @return OK, VALIDATION, MEMORY, ARGUMENT when removing root or validate code.
 * @note The owner keeps the memory of all nodes and guards the form until returned. New fields
 * are not included in the snapshot; invalid ones are skipped. After garbage collection the
 * backend resolves first_invalid through the current tree without using the saved pointers.
 */
tkui_status tkui_core_validate_form(const tkui_core_tree *tree,
                                    void *root,
                                    tkui_validation_candidate_fn candidate,
                                    tkui_validation_field_fn validate,
                                    void *context,
                                    uint64_t *first_invalid);
#ifdef __cplusplus
}
#endif
#endif
