/** @file tkui_system_text.h @brief An explicit system directory adapter to the resolver text engine. */
#ifndef TACTIK_PLATFORM_TKUI_SYSTEM_TEXT_H
#define TACTIK_PLATFORM_TKUI_SYSTEM_TEXT_H
#include "tkui_text.h"
#include <tactik/tui.h>
#ifdef __cplusplus
extern "C"
{
#endif
/**
 * @brief Connects to your own system directory for automatic fallback of integer graphs.
 * @param font Borrowing the changing base font outside of layout/callback; not NULL.
 * @param family Copyable preference UTF-8 up to 256 bytes; NULL/empty is system-ui.
 * @param weight Preferred OpenType weight 1..1000; 0 means 400.
 * @param italic Incline preference 0/1; no synthetic drawings are created.
 * @return OK or ARGUMENT/MEMORY/PLATFORM; in case of error, the previous resolver is retained.
 * @note Font owns the directory until resolver/destruction replaces it; ready layouts are
 * independent. Unsupported/missing grapheme retains the best coverage of the open string.
 * Limits apply to resolver: 64 requests per layout, 64 visible scalars per grapheme, 16
 * fallbacks and 64 MiB of string. Color/bitmap-only faces are not yet guaranteed.
 */
tkui_status tkui_text_font_enable_system_fallback(tkui_text_font *font,
                                                  const char *family,
                                                  int weight,
                                                  int italic);
#ifdef __cplusplus
}
#endif
#endif
