/** @file tkui_font_locator_fc.c @brief Linux-directory of families and selection through own FcConfig. */
#include "tkui_font_locator_internal.h"
#include <fontconfig/fontconfig.h>

/** @brief The directory belongs to the context; FcConfigSetCurrent/FcFini are not called. */
struct tkui_font_locator
{
    FcConfig *config;
};

/**
 * @brief Creates an independent directory from the system configuration Fontconfig.
 * @param result Required output pointer. Receives an owned object on success or NULL on error.
 * @return OK or ARGUMENT/MEMORY/PLATFORM; window and graphical display not required.
 */
tkui_status tkui_font_locator_create(tkui_font_locator **result)
{
    tkui_font_locator *locator;
    if (!result)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    *result = NULL;
    locator = (tkui_font_locator *)tkui_alloc(sizeof(*locator));
    if (!locator)
    {
        return TKUI_ERROR_MEMORY;
    }
    locator->config = FcInitLoadConfigAndFonts();
    if (!locator->config)
    {
        tkui_free(locator);
        return TKUI_ERROR_PLATFORM;
    }
    *result = locator;
    return TKUI_OK;
}

/**
 * @brief Creates an independent Fontconfig directory for the text resolver without a global cache.
 * @param result Mandatory possessive output; NULL on failure.
 * @return OK or ARGUMENT/MEMORY/PLATFORM; ownership is the same as the public create.
 */
tkui_status tkui_font_locator_create_for_text(tkui_font_locator **result)
{
    return tkui_font_locator_create(result);
}

/**
 * @brief Releases only your own configuration without changing the global data of other users.
 * @param locator The context to be passed is either NULL, or no active match.
 * @return Returns nothing; previously copied results are preserved.
 */
void tkui_font_locator_destroy(tkui_font_locator *locator)
{
    if (locator)
    {
        FcConfigDestroy(locator->config);
        tkui_free(locator);
    }
}

/**
 * @brief Copy the first names of Fontconfig families to an independent orderly snapshot.
 * @param locator Borrowed current directory; not NULL, used sequentially.
 * @param result Required possessive output; NULL on error, empty list is allowed.
 * @return OK or ARGUMENT/MEMORY/PLATFORM/UNSUPPORTED; display and font loading are not required.
 */
tkui_status tkui_font_locator_list_families(tkui_font_locator *locator,
                                            tkui_font_family_list **result)
{
    FcPattern *pattern = NULL;
    FcObjectSet *objects = NULL;
    FcFontSet *fonts = NULL;
    tkui_font_family_list *families = NULL;
    tkui_status status;
    int index;
    if (!result)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    *result = NULL;
    if (!locator)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    status = tkui_font_family_list_create(&families);
    if (status != TKUI_OK)
    {
        return status;
    }
    pattern = FcPatternCreate();
    objects = FcObjectSetBuild(FC_FAMILY, NULL);
    status = TKUI_ERROR_MEMORY;
    if (!pattern || !objects)
    {
        goto cleanup;
    }
    fonts = FcFontList(locator->config, pattern, objects);
    if (!fonts)
    {
        goto cleanup;
    }
    if (fonts->nfont < 0 || fonts->nfont > 65536)
    {
        status = TKUI_ERROR_UNSUPPORTED;
        goto cleanup;
    }
    status = TKUI_OK;
    for (index = 0; index < fonts->nfont && status == TKUI_OK; ++index)
    {
        FcChar8 *name = NULL;
        if (FcPatternGetString(fonts->fonts[index], FC_FAMILY, 0, &name) == FcResultMatch && name)
        {
            status = tkui_font_family_list_add(families, (const char *)name);
            if (status == TKUI_ERROR_FORMAT)
            {
                /* Incorrect/too long metadata cannot be submitted in the font request. */
                status = TKUI_OK;
            }
        }
    }
cleanup:
    if (fonts)
    {
        FcFontSetDestroy(fonts);
    }
    if (objects)
    {
        FcObjectSetDestroy(objects);
    }
    if (pattern)
    {
        FcPatternDestroy(pattern);
    }
    if (status == TKUI_OK)
    {
        *result = families;
    }
    else
    {
        tkui_font_family_list_destroy(families);
    }
    return status;
}

/**
 * @brief Picks the system face and checks the coverage of each visible Unicode scalar.
 * @param locator Borrowed own directory; not NULL.
 * @param request Borrowed request before return; not NULL.
 * @param result Mandatory possessive output; NULL on failure.
 * @return OK or ARGUMENT/MEMORY/PLATFORM/FORMAT/UNSUPPORTED; Fontconfig pointers are not retained.
 */
tkui_status tkui_font_locator_match(tkui_font_locator *locator,
                                    const tkui_font_request *request,
                                    tkui_font_match **result)
{
    FcPattern *pattern = NULL, *matched = NULL;
    FcCharSet *required = NULL, *provided = NULL;
    FcChar8 *path = NULL;
    FcResult found;
    tkui_status status = TKUI_ERROR_MEMORY;
    size_t index;
    int face_index = 0;
    const char *family;
    if (!result)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    *result = NULL;
    if (!locator || !tkui_font_request_valid(request))
    {
        return TKUI_ERROR_ARGUMENT;
    }
    family = request->family && *request->family ? request->family : "system-ui";
    pattern = FcPatternCreate();
    required = FcCharSetCreate();
    if (!pattern || !required)
    {
        goto cleanup;
    }
    for (index = 0; index < request->count; ++index)
    {
        if (!tkui_unicode_is_default_ignorable(request->codepoints[index]) &&
            !FcCharSetAddChar(required, request->codepoints[index]))
        {
            goto cleanup;
        }
    }
    if (!FcPatternAddString(pattern, FC_FAMILY, (const FcChar8 *)family) ||
        !FcPatternAddInteger(
            pattern, FC_WEIGHT, FcWeightFromOpenType(request->weight ? request->weight : 400)) ||
        !FcPatternAddInteger(
            pattern, FC_SLANT, request->italic ? FC_SLANT_ITALIC : FC_SLANT_ROMAN) ||
        !FcPatternAddCharSet(pattern, FC_CHARSET, required) ||
        !FcConfigSubstitute(locator->config, pattern, FcMatchPattern))
    {
        goto cleanup;
    }
    FcDefaultSubstitute(pattern);
    matched = FcFontMatch(locator->config, pattern, &found);
    if (!matched)
    {
        status = found == FcResultOutOfMemory ? TKUI_ERROR_MEMORY : TKUI_ERROR_UNSUPPORTED;
        goto cleanup;
    }
    status = TKUI_ERROR_UNSUPPORTED;
    if (FcPatternGetCharSet(matched, FC_CHARSET, 0, &provided) != FcResultMatch ||
        !FcCharSetIsSubset(required, provided))
    {
        goto cleanup;
    }
    if (FcPatternGetString(matched, FC_FILE, 0, &path) != FcResultMatch ||
        FcPatternGetInteger(matched, FC_INDEX, 0, &face_index) != FcResultMatch)
    {
        status = TKUI_ERROR_FORMAT;
        goto cleanup;
    }
    status = tkui_font_match_copy((const char *)path, face_index, result);
cleanup:
    if (matched)
    {
        FcPatternDestroy(matched);
    }
    if (required)
    {
        FcCharSetDestroy(required);
    }
    if (pattern)
    {
        FcPatternDestroy(pattern);
    }
    return status;
}
