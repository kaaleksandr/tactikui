/** @file tkui_sdl_app_font.c @brief Preparation of physical font without changing the app/widget. */
#include "tkui_sdl_app_text_internal.h"
#include <tactik/core/tkui_theme.h>
#include <tactik/core/tkui_theme_utf8.h>
#include <tactik/tkui_unicode.h>
#ifdef TACTIK_SDL_APP_SYSTEM_FONTS
#include "tkui_font_locator_internal.h"
#include "tkui_system_text.h"
#endif

/**
 * @brief Reconcils text engine errors with public backend statuses.
 * @param status The result of the operation text.
 * @return Public status; LIMIT is FORMAT, unknown value is PLATFORM.
 */
tkui_status tkui_sdl_app_text_status(tkui_text_status status)
{
    switch (status)
    {
        case TKUI_TEXT_OK:
            return TKUI_OK;
        case TKUI_TEXT_ARGUMENT:
            return TKUI_ERROR_ARGUMENT;
        case TKUI_TEXT_MEMORY:
            return TKUI_ERROR_MEMORY;
        case TKUI_TEXT_IO:
            return TKUI_ERROR_IO;
        case TKUI_TEXT_FORMAT:
        case TKUI_TEXT_LIMIT:
            return TKUI_ERROR_FORMAT;
        default:
            return TKUI_ERROR_PLATFORM;
    }
}

/**
 * @brief Prepares a standalone font with DPI/style/fallback/HC before publishing to the owner.
 * @param cache Borrowed cache of one UI thread or NULL; lives until destroy result.
 * @param theme Borrowed valid topic; not NULL.
 * @param style Borrowed valid style or NULL for the theme.
 * @param scale Positive final scale; the final em should be rounded to 1..512 px.
 * @param high_contrast A non-zero value disables colored glyphs.
 * @param path Borrowed UTF-8 file or NULL for directory; owner keeps string until return.
 * @param face TTC index 0..65535; without path must be 0.
 * @param result Required possessive output; NULL on failure, font does not borrow inputs.
 * @return OK or check/file/directory/memory error; all intermediate resources are released.
 *     Windows system pick uses cache; explicit directory is updated by separate public create.
 */
tkui_status tkui_sdl_app_font_open(tkui_text_font_cache *cache,
                                   const tkui_theme *theme,
                                   const tkui_style *style,
                                   float scale,
                                   int high_contrast,
                                   const char *path,
                                   int face,
                                   tkui_text_font **result)
{
    tkui_theme requested;
    tkui_theme_utf8 utf8;
    tkui_status status;
    tkui_text_font *font = NULL;
    unsigned mask = style ? style->override_mask : 0;
    int pixels;
    double size;
#ifdef TACTIK_SDL_APP_SYSTEM_FONTS
    tkui_font_locator *locator = NULL;
    tkui_font_match *match = NULL;
#endif
    if (!result)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    *result = NULL;
    if (!tkui_core_theme_valid(theme) || (style && !tkui_core_style_valid(style)) || face < 0 ||
        face > 65535 || (!path && face) || (path && (!*path || !tkui_utf8_validate(path))))
    {
        return TKUI_ERROR_ARGUMENT;
    }
    requested = *theme;
    if ((mask & TKUI_STYLE_FONT_FAMILY) && style->font_family[0])
    {
        size_t index;
        for (index = 0; index < TKUI_FONT_FAMILY_CAPACITY; ++index)
        {
            requested.font_family[index] = style->font_family[index];
        }
    }
    requested.font_size = mask & TKUI_STYLE_FONT_SIZE ? style->font_size : theme->font_size;
    requested.font_weight = mask & TKUI_STYLE_FONT_WEIGHT ? style->font_weight : theme->font_weight;
    requested.font_italic = mask & TKUI_STYLE_FONT_ITALIC ? style->font_italic : theme->font_italic;
    requested.font_underline =
        mask & TKUI_STYLE_FONT_UNDERLINE ? style->font_underline : theme->font_underline;
    requested.font_strikeout =
        mask & TKUI_STYLE_FONT_STRIKEOUT ? style->font_strikeout : theme->font_strikeout;
    size = (double)requested.font_size * scale;
    if (!(size > 0 && size < 512.5))
    {
        return TKUI_ERROR_ARGUMENT;
    }
    pixels = (int)(size + 0.5);
    if (pixels < 1)
    {
        pixels = 1;
    }
    status = tkui_core_theme_to_utf8(&requested, &utf8);
    if (status != TKUI_OK)
    {
        return status;
    }
    if (!path)
    {
#ifdef TACTIK_SDL_APP_SYSTEM_FONTS
        tkui_font_request query = { 0 };
        query.family = utf8.font_family;
        query.weight = requested.font_weight;
        query.italic = requested.font_italic;
        status = tkui_font_locator_create_for_text(&locator);
        if (status == TKUI_OK)
        {
            status = tkui_font_locator_match(locator, &query, &match);
        }
        tkui_font_locator_destroy(locator);
        if (status != TKUI_OK)
        {
            return status;
        }
        path = match->path;
        face = match->face_index;
#else
        return TKUI_ERROR_UNSUPPORTED;
#endif
    }
    status =
        tkui_sdl_app_text_status(tkui_text_font_open_face_cached(cache, path, face, pixels, &font));
#ifdef TACTIK_SDL_APP_SYSTEM_FONTS
    tkui_font_match_destroy(match);
    if (status == TKUI_OK)
    {
        status = tkui_text_font_enable_system_fallback(
            font, utf8.font_family, requested.font_weight, requested.font_italic);
    }
#endif
    if (status == TKUI_OK)
    {
        status = tkui_sdl_app_text_status(tkui_text_font_set_color(font, !high_contrast));
    }
    if (status == TKUI_OK)
    {
        status = tkui_sdl_app_text_status(tkui_text_font_set_decorations(
            font, requested.font_underline, requested.font_strikeout));
    }
    if (status != TKUI_OK)
    {
        tkui_text_font_destroy(font);
        return status;
    }
    *result = font;
    return TKUI_OK;
}
