/** @file tkui_tab_visual.h @brief Common colors of TabView parts with page text inheritance. */
#ifndef TACTIK_CORE_TAB_VISUAL_H
#define TACTIK_CORE_TAB_VISUAL_H
#include "tkui_theme.h"
#ifdef __cplusplus
extern "C"
{
#endif

/**
 * @brief Combines the soft states of the header, close and service bar button.
 * @param theme Borrowed resolved topic, not NULL.
 * @param base RGB fills up to state; custom background is already enabled by caller.
 * @param high_contrast A non-zero value selects the system accent for both states.
 * @param enabled Total availability of part and ancestors.
 * @param hover Guidance degree from 0 to 255.
 * @param pressed Pressure degree from 0 to 255 after guidance.
 * @return RGB fill; the disabled part keeps the base without backlighting.
 */
tkui_color tkui_core_tab_fill(const tkui_theme *theme,
                              tkui_color base,
                              int high_contrast,
                              int enabled,
                              int hover,
                              int pressed);

/**
 * @brief Selects the text part with the custom page style overriding the placeholder style.
 * @param theme Borrowed resolved topic, not NULL.
 * @param view Borrowed valid container style, not NULL.
 * @param item Borrowed valid page style, not NULL; for button equals view.
 * @param fill RGB actual fill part, including intermediate state.
 * @param high_contrast A non-zero value disables custom text colors.
 * @param enabled Total availability of part and ancestors.
 * @return RGB text: muted for disabled, clear color outside HC or semantic with contrast 4.5:1.
 */
tkui_color tkui_core_tab_text(const tkui_theme *theme,
                              const tkui_style *view,
                              const tkui_style *item,
                              tkui_color fill,
                              int high_contrast,
                              int enabled);
#ifdef __cplusplus
}
#endif
#endif
