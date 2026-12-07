/** @file tkui_code_view.h @brief Editor styling and extensions for the source-code view. */
#ifndef TACTIK_TKUI_CODE_VIEW_PUBLIC_H
#define TACTIK_TKUI_CODE_VIEW_PUBLIC_H

#include <tactik/tkui_code_syntax.h>
#include <tactik/tui.h>

#ifdef __cplusplus
extern "C"
{
#endif

/** @brief The style of a single token class; non-zero bold and italic select the appropriate face. */
typedef struct tkui_code_token_style
{
    tkui_color color;
    int bold, italic;
} tkui_code_token_style;

/** @brief Custom style fields that override the theme's base style. */
enum
{
    TKUI_CODE_TOKEN_STYLE_COLOR = 1,
    TKUI_CODE_TOKEN_STYLE_BOLD = 2,
    TKUI_CODE_TOKEN_STYLE_ITALIC = 4
};

/**
 * @brief Design the application category without expanding the built-in theme color array.
 * @note kind is in CUSTOM_FIRST..CUSTOM_LAST; fallback is built-in style before TOKEN_COUNT.
 * Unspecified fields are inherited from the fallback. COLOR is ignored in high contrast and
 * disabled. The STRING/COMMENT base also excludes token brackets from pair search and auto
 * wraps. For specified BOLD/ITALIC only 0 and 1 are allowed, for COLOR — RGB
 * 0x000000..0xffffff.
 */
typedef struct tkui_code_token_style_entry
{
    tkui_code_token_kind kind;
    tkui_code_token_kind fallback;
    unsigned override_mask;
    tkui_code_token_style style;
} tkui_code_token_style_entry;

/** @brief The editor palette is in RGB; high contrast sets the system palette entirely. */
typedef struct tkui_code_theme
{
    tkui_color background, gutter, gutter_text, border, current_line, guide;
    tkui_color selection, selection_text, caret, bracket, error, warning, diff, hint;
    tkui_code_token_style tokens[TKUI_CODE_TOKEN_COUNT];
} tkui_code_theme;

/**
 * @brief Initializes the editor colors from the light, dark or system theme of the application.
 * @param result Mandatory full palette output; belongs to the calling party.
 * @param theme Borrowed valid topic; not NULL.
 * @param high_contrast A non-zero value limits colors to system semantic roles.
 * @return OK or ARGUMENT without changing the result.
 */
tkui_status tkui_code_theme_init(tkui_code_theme *result,
                                 const tkui_theme *theme,
                                 int high_contrast);

/** @brief Types of annotations of visible source text and editor fields. */
typedef enum tkui_code_annotation_kind
{
    TKUI_CODE_ANNOTATION_FOLD,
    TKUI_CODE_ANNOTATION_BREAKPOINT,
    TKUI_CODE_ANNOTATION_DIFF,
    TKUI_CODE_ANNOTATION_ERROR,
    TKUI_CODE_ANNOTATION_WARNING,
    TKUI_CODE_ANNOTATION_INLAY,
    TKUI_CODE_ANNOTATION_LENS,
    TKUI_CODE_ANNOTATION_MARKER
} tkui_code_annotation_kind;

/**
 * @brief Annotation by borders UTF-8 graph of current revision, rows and columns are numbered from
 *     0.
 * @note The diagnostics covers [first,last]. FOLD shows the first string and hides the
 * following strings after the last string inclusively when collapsed=1. BREAKPOINT, DIFF,
 * MARKER refer to the first string. INLAY inserts text before the first, LENS occupies the line
 * above it, MARKER outputs text in the field. For these three types of text, borrowed
 * single-line UTF-8, for the rest, allow NULL.
 */
typedef struct tkui_code_annotation
{
    tkui_code_annotation_kind kind;
    size_t first, last;
    const char *text;
    int collapsed;
} tkui_code_annotation;

/** @brief Supported diagnostic levels with separate range layout. */
typedef enum tkui_code_diagnostic_severity
{
    TKUI_CODE_DIAGNOSTIC_ERROR,
    TKUI_CODE_DIAGNOSTIC_WARNING
} tkui_code_diagnostic_severity;

/**
 * @brief Diagnostics of semi-open UTF-8 range on the boundary of the current revision graph.
 * @note The message is required and not empty, allows multiple lines; source and code allow
 * NULL.
 */
typedef struct tkui_code_diagnostic
{
    size_t first, last;
    tkui_code_diagnostic_severity severity;
    const char *message;
    const char *source;
    const char *code;
} tkui_code_diagnostic;

/** @brief Mouse hit area for navigation, debugging and collapse. */
typedef enum tkui_code_gutter
{
    TKUI_CODE_GUTTER_NONE,
    TKUI_CODE_GUTTER_MARKER,
    TKUI_CODE_GUTTER_FOLD,
    TKUI_CODE_GUTTER_NUMBER
} tkui_code_gutter;

#ifdef __cplusplus
}
#endif
#endif
