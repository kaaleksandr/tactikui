/** @file tkui_system_text.c @brief Ownership of a directory and selection of one file for a whole grapheme. */
#include "tkui_system_text.h"
#include "tkui_font_locator_internal.h"
#include <string.h>

/** @brief A custom snapshot of the directory; the path is valid until the next request/destruction. */
typedef struct system_text_context
{
    tkui_font_locator *locator;
    tkui_font_match *match;
    char family[257];
    int weight, italic;
} system_text_context;

/**
 * @brief Releases the last path, system directory and accepted context.
 * @param context Passed system_text_context or NULL.
 * @return Nothing returned; font files and pre-layout are not affected.
 */
static void system_text_destroy(void *context)
{
    system_text_context *state = (system_text_context *)context;
    if (state)
    {
        tkui_font_match_destroy(state->match);
        tkui_font_locator_destroy(state->locator);
        tkui_free(state);
    }
}

/**
 * @brief Selects a local face that fully covers the grapheme with the previous style preference.
 * @param context Borrowed live system_text_context; not NULL.
 * @param codepoints Borrowing visible scalars before returning; not NULL.
 * @param count Number of scalars from 1 to 64.
 * @param path Required output path to the next request, NULL if not.
 * @param face_index Mandatory output of TTC-index when path is non-zero.
 * @return OK, MEMORY or ARGUMENT; the unavailable system candidate does not interrupt the input.
 */
static tkui_text_status system_text_resolve(
    void *context, const uint32_t *codepoints, size_t count, const char **path, int *face_index)
{
    system_text_context *state = (system_text_context *)context;
    tkui_font_request request;
    tkui_status status;
    *path = NULL;
    *face_index = 0;
    tkui_font_match_destroy(state->match);
    state->match = NULL;
    request.family = state->family;
    request.weight = state->weight;
    request.italic = state->italic;
    request.codepoints = codepoints;
    request.count = count;
    status = tkui_font_locator_match(state->locator, &request, &state->match);
    if (status == TKUI_ERROR_MEMORY)
    {
        return TKUI_TEXT_MEMORY;
    }
    if (status == TKUI_ERROR_ARGUMENT)
    {
        return TKUI_TEXT_ARGUMENT;
    }
    if (status == TKUI_OK)
    {
        *path = state->match->path;
        *face_index = state->match->face_index;
    }
    return TKUI_TEXT_OK;
}

/**
 * @brief Creates a directory for the text and passes it to the font only after successful configuration.
 * @param font The base font outside the callback; not NULL.
 * @param family Copyable UTF-8 up to 256 bytes; NULL/empty means system-ui.
 * @param weight Preferred OpenType weight 1..1000 or 0 for 400.
 * @param italic Preference of slope 0/1.
 * @return OK or ARGUMENT/MEMORY/PLATFORM, without changing the previous resolver in case of
 *     error. Windows uses the current DirectWrite cache without re-checking font installation.
 */
tkui_status tkui_text_font_enable_system_fallback(tkui_text_font *font,
                                                  const char *family,
                                                  int weight,
                                                  int italic)
{
    tkui_font_request request = { family, weight, italic, NULL, 0 };
    system_text_context *state;
    tkui_status status;
    if (!font || !tkui_font_request_valid(&request))
    {
        return TKUI_ERROR_ARGUMENT;
    }
    state = (system_text_context *)tkui_alloc(sizeof(*state));
    if (!state)
    {
        return TKUI_ERROR_MEMORY;
    }
    memset(state, 0, sizeof(*state));
    if (family)
    {
        memcpy(state->family, family, strlen(family) + 1);
    }
    state->weight = weight;
    state->italic = italic;
    status = tkui_font_locator_create_for_text(&state->locator);
    if (status != TKUI_OK)
    {
        system_text_destroy(state);
        return status;
    }
    if (tkui_text_font_set_resolver(font, system_text_resolve, state, system_text_destroy) !=
        TKUI_TEXT_OK)
    {
        system_text_destroy(state);
        return TKUI_ERROR_ARGUMENT;
    }
    return TKUI_OK;
}
