/** @file tkui_text.c @brief General FreeType/HarfBuzz/FriBidi text geometry without window system. */
#include "tkui_text.h"
#include "tkui_text_internal.h"
#include "../core/tkui_raster_internal.h"
#include "../core/tkui_grapheme.h"
#include "../core/tkui_raster_image.h"
#include "tactik/tkui_unicode.h"
#include <ft2build.h>
#include FT_FREETYPE_H
#include FT_TRUETYPE_TABLES_H
#include <hb-ft.h>
#include <hb-ot.h>
#include <fribidi.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

/** @brief The restrictions protect the intermediate arrays and the total bitmap size. */
enum
{
    TEXT_MAX_FILE_BYTES = 32 * 1024 * 1024,
    TEXT_MAX_FONT_CHAIN_BYTES = 64 * 1024 * 1024,
    TEXT_MAX_FONT_CACHE_BYTES = 64 * 1024 * 1024,
    TEXT_MAX_FONT_CACHE_FILES = 64,
    TEXT_MAX_FALLBACKS = 16,
    TEXT_MAX_BYTES = 65536,
    TEXT_MAX_GLYPHS = 131072,
    TEXT_GLYPH_CACHE_SLOTS = 64,
    TEXT_MAX_BITMAP_BYTES = 64 * 1024 * 1024,
    TEXT_MAX_COORDINATE = 64 * 1024 * 1024
};

/** @brief Fixed bytes and path; cache and each font own a separate reference. */
typedef struct text_font_blob
{
    struct text_font_blob *next;
    unsigned char *data;
    size_t bytes, references;
    char path[];
} text_font_blob;

/** @brief Single owner snapshots without global/TLS state and changing FT faces. */
struct tkui_text_font_cache
{
    text_font_blob *files;
    size_t bytes, count, references;
};

/** @brief The font has separate FreeType/HarfBuzz and private or partitionable bytes. */
struct tkui_text_font
{
    FT_Library library;
    FT_Face face;
    hb_font_t *shaper;
    unsigned char *data;
    text_font_blob *blob;
    tkui_text_font_cache *cache;
    tkui_text_font *fallbacks[TEXT_MAX_FALLBACKS];
    size_t fallback_count, chain_bytes;
    int pixel_size, raster_ppem, color_enabled;
    int underline, strikeout;
    tkui_text_font_resolver resolver;
    tkui_text_font_resolver_destroy resolver_destroy;
    void *resolver_context;
};

/**
 * @brief Releases a single reference to a non-modifiable file.
 * @param blob The owner reference passed is either NULL; the counter is positive.
 * @return Nothing; the last owner releases the bytes and key.
 */
static void text_blob_release(text_font_blob *blob)
{
    if (blob && --blob->references == 0)
    {
        free(blob->data);
        free(blob);
    }
}

/**
 * @brief Creates a limited cache of a single thread with a single owner link.
 * @param result Required output pointer. Receives an owned object on success or NULL on error.
 * @return OK, ARGUMENT or MEMORY.
 */
tkui_text_status tkui_text_font_cache_create(tkui_text_font_cache **result)
{
    if (!result)
    {
        return TKUI_TEXT_ARGUMENT;
    }
    *result = (tkui_text_font_cache *)calloc(1, sizeof(**result));
    if (!*result)
    {
        return TKUI_TEXT_MEMORY;
    }
    (*result)->references = 1;
    return TKUI_TEXT_OK;
}

/**
 * @brief Disconnects all entries without changing the live fonts.
 * @param cache Borrowed cache or NULL; the only owner thread.
 * @return Nothing; subsequent opening updates the snapshot file.
 */
void tkui_text_font_cache_clear(tkui_text_font_cache *cache)
{
    if (cache)
    {
        text_font_blob *blob = cache->files;
        cache->files = NULL;
        cache->bytes = 0;
        cache->count = 0;
        while (blob)
        {
            text_font_blob *next = blob->next;
            text_blob_release(blob);
            blob = next;
        }
    }
}

/**
 * @brief Releases a link to the owner or a single font.
 * @param cache The owner reference passed is either NULL.
 * @return Nothing; the last owner frees all records and the cache itself.
 */
void tkui_text_font_cache_destroy(tkui_text_font_cache *cache)
{
    if (cache && --cache->references == 0)
    {
        tkui_text_font_cache_clear(cache);
        free(cache);
    }
}

/**
 * @brief Reads the current budget of unique images.
 * @param cache Borrowed cache or NULL.
 * @return Bytes of current records, 0 if NULL; old pinned files are not counted.
 */
size_t tkui_text_font_cache_bytes(const tkui_text_font_cache *cache)
{
    return cache ? cache->bytes : 0;
}

/**
 * @brief Saves only the successfully prepared file, passing bytes from the font to the blob.
 * @param font Borrowed ready font from cache, not yet blob; not NULL.
 * @param path Borrowed validated UTF-8 key with zero.
 * @return OK or MEMORY/LIMIT; if failed, the private font remains valid.
 */
static tkui_text_status text_cache_store(tkui_text_font *font, const char *path)
{
    tkui_text_font_cache *cache = font->cache;
    text_font_blob *blob;
    size_t length;
    if (cache->count == TEXT_MAX_FONT_CACHE_FILES ||
        font->chain_bytes > TEXT_MAX_FONT_CACHE_BYTES - cache->bytes)
    {
        /* The cache restriction does not prohibit the allowed standalone font. */
        return TKUI_TEXT_OK;
    }
    length = strlen(path);
    if (length > SIZE_MAX - sizeof(*blob) - 1)
    {
        return TKUI_TEXT_LIMIT;
    }
    blob = (text_font_blob *)malloc(sizeof(*blob) + length + 1);
    if (!blob)
    {
        return TKUI_TEXT_MEMORY;
    }
    memcpy(blob->path, path, length + 1);
    blob->data = font->data;
    blob->bytes = font->chain_bytes;
    blob->references = 2;
    blob->next = cache->files;
    cache->files = blob;
    cache->bytes += blob->bytes;
    ++cache->count;
    font->blob = blob;
    return TKUI_TEXT_OK;
}

/** @brief Glyph position and mask in the string. The first entry has shared pixels. */
typedef struct text_glyph
{
    int x, y, width, height;
    unsigned char *coverage;
    unsigned char colored, owns_coverage;
} text_glyph;

/** @brief An entry for a single plot with a common font. A NULL-holder means an empty cell. */
typedef struct text_cached_glyph
{
    hb_codepoint_t glyph_index;
    const text_glyph *owner;
    int64_t bearing_x, bearing_y;
} text_cached_glyph;

/** @brief One allowed limit: position 26.6 and the original UTF-8 offset in bytes. */
typedef struct text_stop
{
    int64_t x;
    size_t byte_offset;
    tkui_text_affinity affinity;
} text_stop;

/** @brief Visual advance of a single logic grapheme for highlighting areas. */
typedef struct text_selection_span
{
    int64_t left, right;
    size_t first, last;
} text_selection_span;

/** @brief Full geometry of the shaping cluster and the single glyph for reading GDEF. */
typedef struct text_cluster_geometry
{
    size_t first, last;
    int64_t start, end, glyph_origin;
    hb_codepoint_t glyph;
    int rtl, single_glyph;
} text_cluster_geometry;

/** @brief The finished string does not retain the FreeType face and may survive the source font. */
struct tkui_text_layout
{
    tkui_text_metrics metrics;
    tkui_text_direction paragraph_direction;
    text_glyph *glyphs;
    size_t glyph_capacity;
    text_stop *stops;
    size_t stop_count, stop_capacity;
    size_t bitmap_bytes;
    size_t *graphemes, grapheme_count;
    text_stop *grapheme_stops;
    size_t grapheme_stop_count, grapheme_stop_capacity;
    text_selection_span *selection_spans;
    size_t selection_span_count;
    int font_top, font_bottom;
    /* Independent snapshot of decorations relative to baseline, without borrowing FT face. */
    int decoration_enabled[2], decoration_top[2], decoration_thickness[2];
};

/**
 * @brief Returns the bitmap budget for the composite text constraints.
 * @param layout Borrowing ready string or NULL.
 * @return The number of bitmap bytes to retain or 0 if NULL; does not allocate memory.
 */
size_t tkui_text_layout_bitmap_bytes(const tkui_text_layout *layout)
{
    return layout ? layout->bitmap_bytes : 0;
}

/**
 * @brief Returns the base direction preserved before the visual rearrangement.
 * @param layout Borrowing ready string or NULL.
 * @return LTR/RTL, with NULL LTR; no allocations.
 */
tkui_text_direction tkui_text_layout_direction(const tkui_text_layout *layout)
{
    return layout ? layout->paragraph_direction : TKUI_TEXT_LTR;
}

/** @brief A logical area with common bidi level and writing. */
typedef struct text_run
{
    int first, end;
    FriBidiLevel level;
    hb_script_t script;
    tkui_text_font *font;
} text_run;

/** @brief Temporary arrays of a single paragraph; each is released at any result. */
typedef struct text_input
{
    FriBidiChar *characters;
    FriBidiCharType *types;
    FriBidiBracketType *brackets;
    FriBidiLevel *levels;
    hb_script_t *scripts;
    size_t *offsets;
    text_run *runs;
    tkui_text_font **fonts;
    tkui_text_direction paragraph_direction;
    int count, run_count;
    int bidi_resolved;
} text_input;

/** @brief Paragraph has UTF-8, graphem map and logical bidi levels up to line reordering. */
struct tkui_text_paragraph
{
    char *text;
    size_t bytes, grapheme_count;
    size_t *graphemes;
    text_input input;
};

/**
 * @brief Rounds coordinate 26.6 downwards, including negative projections.
 * @param value Coordinate with a verified range of 1/64 pixels.
 * @return The whole coordinate of the physical pixel.
 */
static int text_floor(int64_t value)
{
    return value >= 0 ? (int)(value / 64) : -(int)((-value + 63) / 64);
}

/**
 * @brief Converts the metric of the selected bitmap strike to the requested em without changing the scalable metric.
 * @param font Borrowed open font from raster_ppem from 1 to 65535; not NULL.
 * @param value FreeType/HarfBuzz metrics are limited to 26.6, module not greater than 2^32.
 * @return Scaled coordinates 26.6; fraction cut to zero.
 */
static int64_t text_scale_metric(const tkui_text_font *font, int64_t value)
{
    return value * font->pixel_size / font->raster_ppem;
}

/**
 * @brief Selects the outline size or the nearest fixed strike bitmap-only font.
 * @param font A changeable font with a Unicode face; not NULL.
 * @param pixel_size Required em from 1 to 512 pixels.
 * @return 0 on success, non-zero code if no size allowed.
 */
static FT_Error text_select_size(tkui_text_font *font, int pixel_size)
{
    int index, selected = -1;
    int64_t distance = INT64_MAX;
    FT_Error error;
    font->raster_ppem = pixel_size;
    if (FT_IS_SCALABLE(font->face))
    {
        return FT_Set_Pixel_Sizes(font->face, 0, (FT_UInt)pixel_size);
    }
    if (font->face->num_fixed_sizes < 1 || font->face->num_fixed_sizes > 4096)
    {
        return FT_Err_Invalid_Pixel_Size;
    }
    for (index = 0; index < font->face->num_fixed_sizes; ++index)
    {
        int64_t ppem = font->face->available_sizes[index].y_ppem;
        int64_t difference = ppem - (int64_t)pixel_size * 64;
        difference = difference < 0 ? -difference : difference;
        if (ppem > 0 &&
            (difference < distance || (difference == distance && selected >= 0 &&
                                       ppem > font->face->available_sizes[selected].y_ppem)))
        {
            selected = index;
            distance = difference;
        }
    }
    if (selected < 0)
    {
        return FT_Err_Invalid_Pixel_Size;
    }
    error = FT_Select_Size(font->face, selected);
    if (!error)
    {
        font->raster_ppem = font->face->size->metrics.y_ppem;
        if (!font->raster_ppem)
        {
            return FT_Err_Invalid_Pixel_Size;
        }
    }
    return error;
}

/**
 * @brief Opens the UTF-8 path through the platform-specific CRT.
 * @param path A valid UTF-8 string with zero; not NULL.
 * @return Owner FILE or NULL; caller closes with fclose.
 */
static FILE *text_open_file(const char *path)
{
#ifdef _WIN32
    size_t capacity = tkui_utf8_to_utf16(path, NULL, 0);
    uint16_t *wide = (uint16_t *)malloc(capacity * sizeof(*wide));
    FILE *file = NULL;
    if (!wide)
    {
        return NULL;
    }
    tkui_utf8_to_utf16(path, wide, capacity);
    _wfopen_s(&file, (const wchar_t *)wide, L"rb");
    free(wide);
    return file;
#else
    return fopen(path, "rb");
#endif
}

/**
 * @brief Releases all font resources in the reverse order of dependencies.
 * @param font A partially or fully prepared object to be passed, or NULL.
 * @return Returns nothing; the finished layouts remain independent.
 */
void tkui_text_font_destroy(tkui_text_font *font)
{
    size_t index;
    if (!font)
    {
        return;
    }
    for (index = 0; index < font->fallback_count; ++index)
    {
        tkui_text_font_destroy(font->fallbacks[index]);
    }
    if (font->resolver_destroy)
    {
        font->resolver_destroy(font->resolver_context);
    }
    if (font->shaper)
    {
        hb_font_destroy(font->shaper);
    }
    if (font->face)
    {
        FT_Done_Face(font->face);
    }
    if (font->library)
    {
        FT_Done_FreeType(font->library);
    }
    if (font->blob)
    {
        text_blob_release(font->blob);
    }
    else
    {
        free(font->data);
    }
    tkui_text_font_cache_destroy(font->cache);
    free(font);
}

/**
 * @brief Reads a restricted file and creates a fixed pixel size font.
 * @param cache The borrowed cache is either NULL; font retains its reference until destroy.
 * @param path The checked path is UTF-8 with zero; not NULL.
 * @param face_index Face index from 0 to 65535; named variation instances are excluded.
 * @param pixel_size Size em from 1 to 512 physical pixels.
 * @param budget The maximum source bytes available to the chain before the file is allocated.
 * @param result Required possessive output; NULL on error.
 * @return OK either ARGUMENT, IO, LIMIT, MEMORY or FORMAT.
 */
static tkui_text_status text_font_open(tkui_text_font_cache *cache,
                                       const char *path,
                                       int face_index,
                                       int pixel_size,
                                       size_t budget,
                                       tkui_text_font **result)
{
    FILE *file = NULL;
    text_font_blob *blob = cache ? cache->files : NULL;
    long bytes;
    tkui_text_font *font;
    size_t received;
    int close_result;
    FT_Error font_error;
    if (!result)
    {
        return TKUI_TEXT_ARGUMENT;
    }
    *result = NULL;
    if (!tkui_utf8_validate(path) || !*path || face_index < 0 || face_index > 65535 ||
        pixel_size < 1 || pixel_size > 512)
    {
        return TKUI_TEXT_ARGUMENT;
    }
    if (cache && cache->references == SIZE_MAX)
    {
        return TKUI_TEXT_LIMIT;
    }
    while (blob && strcmp(blob->path, path))
    {
        blob = blob->next;
    }
    if (blob && blob->references == SIZE_MAX)
    {
        return TKUI_TEXT_LIMIT;
    }
    if (blob)
    {
        bytes = (long)blob->bytes;
    }
    else
    {
        file = text_open_file(path);
        if (!file)
        {
            return TKUI_TEXT_IO;
        }
        if (fseek(file, 0, SEEK_END))
        {
            fclose(file);
            return TKUI_TEXT_IO;
        }
        bytes = ftell(file);
        if (bytes < 0)
        {
            fclose(file);
            return TKUI_TEXT_IO;
        }
        if (fseek(file, 0, SEEK_SET))
        {
            fclose(file);
            return TKUI_TEXT_IO;
        }
    }
    if (!bytes || bytes > TEXT_MAX_FILE_BYTES || (size_t)bytes > budget)
    {
        if (file)
        {
            fclose(file);
        }
        return bytes ? TKUI_TEXT_LIMIT : TKUI_TEXT_FORMAT;
    }
    font = (tkui_text_font *)calloc(1, sizeof(*font));
    if (!font)
    {
        if (file)
        {
            fclose(file);
        }
        return TKUI_TEXT_MEMORY;
    }
    font->cache = cache;
    if (cache)
    {
        ++cache->references;
    }
    if (blob)
    {
        font->blob = blob;
        ++blob->references;
        font->data = blob->data;
    }
    else
    {
        font->data = (unsigned char *)malloc((size_t)bytes);
        if (!font->data)
        {
            fclose(file);
            tkui_text_font_destroy(font);
            return TKUI_TEXT_MEMORY;
        }
        received = fread(font->data, 1, (size_t)bytes, file);
        close_result = fclose(file);
        if (received != (size_t)bytes || close_result)
        {
            tkui_text_font_destroy(font);
            return TKUI_TEXT_IO;
        }
    }
    font_error = FT_Init_FreeType(&font->library);
    if (!font_error)
    {
        font_error = FT_New_Memory_Face(font->library, font->data, bytes, face_index, &font->face);
    }
    if (!font_error)
    {
        font_error = FT_Select_Charmap(font->face, FT_ENCODING_UNICODE);
    }
    if (!font_error)
    {
        font_error = text_select_size(font, pixel_size);
    }
    if (font_error)
    {
        tkui_text_font_destroy(font);
        return TKUI_TEXT_FORMAT;
    }
    font->shaper = hb_ft_font_create_referenced(font->face);
    if (font->shaper == hb_font_get_empty())
    {
        tkui_text_font_destroy(font);
        return TKUI_TEXT_MEMORY;
    }
    hb_ft_font_set_load_flags(font->shaper, FT_LOAD_DEFAULT);
    font->pixel_size = pixel_size;
    font->color_enabled = 1;
    font->chain_bytes = (size_t)bytes;
    if (cache && !blob)
    {
        tkui_text_status status = text_cache_store(font, path);
        if (status != TKUI_TEXT_OK)
        {
            tkui_text_font_destroy(font);
            return status;
        }
    }
    *result = font;
    return TKUI_TEXT_OK;
}

/**
 * @brief Opens a basic Unicode font with a separate file size limit.
 * @param path The UTF-8 path to be copied with zero; not NULL.
 * @param pixel_size Size em from 1 to 512 physical pixels.
 * @param result Required output pointer. Receives an owned object on success or NULL on error.
 * @return OK or ARGUMENT, IO, FORMAT, MEMORY, LIMIT.
 */
tkui_text_status tkui_text_font_open(const char *path, int pixel_size, tkui_text_font **result)
{
    return tkui_text_font_open_face(path, 0, pixel_size, result);
}

/**
 * @brief Opens the selected person with the previous read and ownership restrictions.
 * @param path Borrowed UTF-8 path with zero; not NULL.
 * @param face_index Face index 0..65535, no named variation instance.
 * @param pixel_size Size em from 1 to 512 physical pixels.
 * @param result Mandatory possessive output; NULL on failure.
 * @return OK or argument, read, format, memory, or limit error.
 */
tkui_text_status tkui_text_font_open_face(const char *path,
                                          int face_index,
                                          int pixel_size,
                                          tkui_text_font **result)
{
    return text_font_open(NULL, path, face_index, pixel_size, TEXT_MAX_FILE_BYTES, result);
}

/**
 * @brief Opens an independent font, separating the unchangeable bytes of the specified cache.
 * @param cache Borrowing cache of single thread or NULL for normal read.
 * @param path Borrowing non-empty UTF-8 path with zero; key byte.
 * @param face_index TTC index 0..65535 without named variations.
 * @param pixel_size Size em 1..512 physical pixels.
 * @param result Mandatory possessive output; NULL on failure.
 * @return OK or ARGUMENT/IO/FORMAT/MEMORY/LIMIT; the source image is unchanged until clear.
 */
tkui_text_status tkui_text_font_open_face_cached(tkui_text_font_cache *cache,
                                                 const char *path,
                                                 int face_index,
                                                 int pixel_size,
                                                 tkui_text_font **result)
{
    return text_font_open(cache, path, face_index, pixel_size, TEXT_MAX_FILE_BYTES, result);
}

/**
 * @brief Determines the actual bold drawing of the loaded face.
 * @param font Borrowed font or NULL; ownership is not passed.
 * @return 1 for bold face, 0 for plain face, or NULL; no memory is allocated.
 */
int tkui_text_font_is_bold(const tkui_text_font *font)
{
    return font && (font->face->style_flags & FT_STYLE_FLAG_BOLD) != 0;
}

/**
 * @brief Adds the file to the restricted owner chain without changing the default layouts.
 * @param font The basic font to change; not NULL.
 * @param path The copyable UTF-8 path to the fallback face 0; not NULL.
 * @return OK or error; failure preserves the previous chain and its budget.
 */
tkui_text_status tkui_text_font_add_fallback(tkui_text_font *font, const char *path)
{
    return tkui_text_font_add_fallback_face(font, path, 0);
}

/**
 * @brief Publishes a new fallback face only after all its resources have been successfully loaded.
 * @param font The basic font to change; not NULL.
 * @param path Borrowed UTF-8 path with zero; not NULL.
 * @param face_index The person index is 0 to 65535; the person does not have to be zero.
 * @return OK or error with saving the previous chain and its budget.
 */
tkui_text_status tkui_text_font_add_fallback_face(tkui_text_font *font,
                                                  const char *path,
                                                  int face_index)
{
    tkui_text_font *fallback = NULL;
    tkui_text_status status;
    if (!font || !tkui_utf8_validate(path) || !*path || face_index < 0 || face_index > 65535)
    {
        return TKUI_TEXT_ARGUMENT;
    }
    if (font->fallback_count == TEXT_MAX_FALLBACKS ||
        font->chain_bytes >= TEXT_MAX_FONT_CHAIN_BYTES)
    {
        return TKUI_TEXT_LIMIT;
    }
    status = text_font_open(font->cache,
                            path,
                            face_index,
                            font->pixel_size,
                            TEXT_MAX_FONT_CHAIN_BYTES - font->chain_bytes,
                            &fallback);
    if (status == TKUI_TEXT_OK)
    {
        fallback->color_enabled = font->color_enabled;
        font->fallbacks[font->fallback_count++] = fallback;
        font->chain_bytes += fallback->chain_bytes;
    }
    return status;
}

/**
 * @brief Sets the color of the future layouts of the main and already loaded fallback faces.
 * @param font The changing base font outside layout/callback; not NULL.
 * @param enabled 0 preserves only the alpha of the colored glyph, 1 preserves its own color.
 * @return OK or ARGUMENT; already finished layouts are not changed, view requires disabilitation.
 */
tkui_text_status tkui_text_font_set_color(tkui_text_font *font, int enabled)
{
    size_t index;
    if (!font || (enabled != 0 && enabled != 1))
    {
        return TKUI_TEXT_ARGUMENT;
    }
    font->color_enabled = enabled;
    for (index = 0; index < font->fallback_count; ++index)
    {
        font->fallbacks[index]->color_enabled = enabled;
    }
    return TKUI_TEXT_OK;
}

/**
 * @brief Sets the decoration of subsequent layouts without changing the finished snapshots.
 * @param font The main font to be changed outside of shaping/callback; not NULL.
 * @param underline Only 0/1 for emphasis.
 * @param strikeout Only 0/1 for highlighting.
 * @return OK without allocations or ARGUMENT; error saves previous settings.
 */
tkui_text_status tkui_text_font_set_decorations(tkui_text_font *font, int underline, int strikeout)
{
    if (!font || (underline != 0 && underline != 1) || (strikeout != 0 && strikeout != 1))
    {
        return TKUI_TEXT_ARGUMENT;
    }
    font->underline = underline;
    font->strikeout = strikeout;
    return TKUI_TEXT_OK;
}

/**
 * @brief Releases all masks and arrays regardless of the readiness of the string.
 * @param layout The passed layout is either NULL.
 * @return Returns nothing; font memory is not affected.
 */
void tkui_text_layout_destroy(tkui_text_layout *layout)
{
    size_t index;
    if (!layout)
    {
        return;
    }
    for (index = 0; index < layout->metrics.glyph_count; ++index)
    {
        if (layout->glyphs[index].owns_coverage)
        {
            free(layout->glyphs[index].coverage);
        }
    }
    free(layout->glyphs);
    free(layout->stops);
    free(layout->graphemes);
    free(layout->grapheme_stops);
    free(layout->selection_spans);
    free(layout);
}

/**
 * @brief Releases bidi and scripts working arrays.
 * @param input Borrowing a reset or prepared set; not NULL.
 * @return Returns nothing; all fields are discarded.
 */
static void text_input_clear(text_input *input)
{
    free(input->characters);
    free(input->types);
    free(input->brackets);
    free(input->levels);
    free(input->scripts);
    free(input->offsets);
    free(input->runs);
    free(input->fonts);
    memset(input, 0, sizeof(*input));
}

/**
 * @brief Decodes the already checked UTF-8 and extracts the single-line working arrays.
 * @param text Valid UTF-8 string with zero; not NULL.
 * @param bytes Size of text not zero, up to TEXT_MAX_BYTES or triple mask limit.
 * @param input Required reset output; text_input_clear is cleared even on error.
 * @return OK, MEMORY or ARGUMENT for control characters/string separators.
 */
static tkui_text_status text_decode(const char *text, size_t bytes, text_input *input)
{
    size_t offset = 0;
    input->characters = (FriBidiChar *)malloc(bytes * sizeof(*input->characters));
    input->types = (FriBidiCharType *)malloc(bytes * sizeof(*input->types));
    input->brackets = (FriBidiBracketType *)malloc(bytes * sizeof(*input->brackets));
    input->levels = (FriBidiLevel *)malloc(bytes * sizeof(*input->levels));
    input->scripts = (hb_script_t *)malloc(bytes * sizeof(*input->scripts));
    input->offsets = (size_t *)malloc((bytes + 1) * sizeof(*input->offsets));
    input->runs = (text_run *)malloc(bytes * sizeof(*input->runs));
    if (!input->characters || !input->types || !input->brackets || !input->levels ||
        !input->scripts || !input->offsets || !input->runs)
    {
        return TKUI_TEXT_MEMORY;
    }
    while (offset < bytes)
    {
        const unsigned char *source = (const unsigned char *)text + offset;
        unsigned count = source[0] < 0x80 ? 1 : (source[0] < 0xe0 ? 2 : (source[0] < 0xf0 ? 3 : 4));
        uint32_t character = source[0] & (count == 1 ? 0x7fu : (0x7fu >> count));
        unsigned index;
        for (index = 1; index < count; ++index)
        {
            character = (character << 6) | (source[index] & 0x3fu);
        }
        if (character < 32 || (character >= 0x7f && character <= 0x9f) || character == 0x2028 ||
            character == 0x2029)
        {
            return TKUI_TEXT_ARGUMENT;
        }
        input->offsets[input->count] = offset;
        input->characters[input->count] = character;
        input->scripts[input->count] = hb_unicode_script(hb_unicode_funcs_get_default(), character);
        ++input->count;
        offset += count;
    }
    input->offsets[input->count] = bytes;
    return TKUI_TEXT_OK;
}

/**
 * @brief Specifies the script to inherit from the neighboring text.
 * @param script The HarfBuzz value for a single code point.
 * @return 1 for Common/Inherited/Unknown, otherwise 0.
 */
static int text_script_neutral(hb_script_t script)
{
    return script == HB_SCRIPT_COMMON || script == HB_SCRIPT_INHERITED ||
           script == HB_SCRIPT_UNKNOWN;
}

/**
 * @brief Selects one font for the entire grapheme, taking into account the coverage of all visible scalars.
 * @param font Borrowing base font with fallback string; not NULL.
 * @param input Borrowing decoded scalars; not NULL.
 * @param first Index of the first scalar of the graphem.
 * @param last The end of the grapheme's scalars, not less than first.
 * @param complete Required output: 1 for full coverage, otherwise 0.
 * @return Borrowing font with full or greatest coverage; first in case of equal coverage.
 */
static tkui_text_font *text_choose_grapheme_font(
    tkui_text_font *font, const text_input *input, int first, int last, int *complete)
{
    tkui_text_font *best = font;
    int best_score = -1;
    size_t candidate;
    *complete = 0;
    for (candidate = 0; candidate <= font->fallback_count; ++candidate)
    {
        tkui_text_font *current = candidate ? font->fallbacks[candidate - 1] : font;
        int index, required = 0, supported = 0;
        for (index = first; index < last; ++index)
        {
            uint32_t codepoint = input->characters[index];
            if (tkui_unicode_is_default_ignorable(codepoint))
            {
                continue;
            }
            ++required;
            if (FT_Get_Char_Index(current->face, codepoint))
            {
                ++supported;
            }
        }
        if (supported > best_score)
        {
            best = current;
            best_score = supported;
        }
        if (supported == required)
        {
            *complete = 1;
            return current;
        }
    }
    return best;
}

/**
 * @brief Replaces resolver and releases the previously accepted context.
 * @param font The main font outside the layout; not NULL.
 * @param resolver New callback or NULL for disconnect.
 * @param context New context; must be NULL when disconnected.
 * @param destroy Release of new context; must be NULL when disconnected.
 * @return OK or ARGUMENT without changing the previous settings.
 */
tkui_text_status tkui_text_font_set_resolver(tkui_text_font *font,
                                             tkui_text_font_resolver resolver,
                                             void *context,
                                             tkui_text_font_resolver_destroy destroy)
{
    if (!font || (!resolver && (context || destroy)) ||
        (context && context == font->resolver_context && font->resolver_destroy))
    {
        return TKUI_TEXT_ARGUMENT;
    }
    if (font->resolver_destroy)
    {
        font->resolver_destroy(font->resolver_context);
    }
    font->resolver = resolver;
    font->resolver_context = context;
    font->resolver_destroy = destroy;
    return TKUI_TEXT_OK;
}

/**
 * @brief Requests and atomically adds a cover face with the cache of the main font.
 * @param font The basic font with a resolver and a free slot; not NULL.
 * @param input Decoded scalars; not NULL.
 * @param first Start of grapheme in scalars array.
 * @param last End of grapheme, not less than first.
 * @return OK if a file is added/not found; callback or MEMORY error.
 */
static tkui_text_status text_resolve_grapheme(tkui_text_font *font,
                                              const text_input *input,
                                              int first,
                                              int last)
{
    uint32_t codepoints[64];
    size_t count = 0, index;
    const char *path = NULL;
    int face_index = 0, scalar;
    tkui_text_font *candidate = NULL;
    tkui_text_status status;
    for (scalar = first; scalar < last; ++scalar)
    {
        if (tkui_unicode_is_default_ignorable(input->characters[scalar]))
        {
            continue;
        }
        if (count == sizeof(codepoints) / sizeof(codepoints[0]))
        {
            return TKUI_TEXT_OK;
        }
        codepoints[count++] = input->characters[scalar];
    }
    if (!count)
    {
        return TKUI_TEXT_OK;
    }
    status = font->resolver(font->resolver_context, codepoints, count, &path, &face_index);
    if (status != TKUI_TEXT_OK || !path)
    {
        return status;
    }
    if (!tkui_utf8_validate(path) || !*path || face_index < 0 || face_index > 65535)
    {
        return TKUI_TEXT_ARGUMENT;
    }
    status = text_font_open(font->cache,
                            path,
                            face_index,
                            font->pixel_size,
                            TEXT_MAX_FONT_CHAIN_BYTES - font->chain_bytes,
                            &candidate);
    if (status != TKUI_TEXT_OK)
    {
        /* A failed system candidate should not break the input; memory failures are visible to the owner. */
        return status == TKUI_TEXT_MEMORY ? status : TKUI_TEXT_OK;
    }
    for (index = 0; index < count; ++index)
    {
        if (!FT_Get_Char_Index(candidate->face, codepoints[index]))
        {
            tkui_text_font_destroy(candidate);
            return TKUI_TEXT_OK;
        }
    }
    candidate->color_enabled = font->color_enabled;
    font->fallbacks[font->fallback_count++] = candidate;
    font->chain_bytes += candidate->chain_bytes;
    return TKUI_TEXT_OK;
}

/**
 * @brief Splits the selected fonts into scalars without dividing the grapheme between files.
 * @param layout Borrowed layout with Unicode map; not NULL.
 * @param font Borrowing base font; not NULL.
 * @param input Variable decoded arrays; not NULL.
 * @return OK or resolver/memory error; memory cleared via text_input_clear.
 */
static tkui_text_status text_choose_fonts(const tkui_text_layout *layout,
                                          tkui_text_font *font,
                                          text_input *input)
{
    size_t graph, attempts = 0;
    int first = 0;
    if (!font->fallback_count && !font->resolver)
    {
        return TKUI_TEXT_OK;
    }
    input->fonts = (tkui_text_font **)malloc((size_t)input->count * sizeof(tkui_text_font *));
    if (!input->fonts)
    {
        return TKUI_TEXT_MEMORY;
    }
    /* The main font is defined even before bypassing the graph and calling the external resolver. */
    for (first = 0; first < input->count; ++first)
    {
        input->fonts[first] = font;
    }
    first = 0;
    for (graph = 1; graph < layout->grapheme_count; ++graph)
    {
        int last = first, index, complete;
        tkui_text_font *selected;
        while (last < input->count && input->offsets[last] < layout->graphemes[graph])
        {
            ++last;
        }
        selected = text_choose_grapheme_font(font, input, first, last, &complete);
        if (!complete && font->resolver && attempts < 64 &&
            font->fallback_count < TEXT_MAX_FALLBACKS &&
            font->chain_bytes < TEXT_MAX_FONT_CHAIN_BYTES)
        {
            tkui_text_status status;
            ++attempts;
            status = text_resolve_grapheme(font, input, first, last);
            if (status != TKUI_TEXT_OK)
            {
                return status;
            }
            selected = text_choose_grapheme_font(font, input, first, last, &complete);
        }
        for (index = first; index < last; ++index)
        {
            input->fonts[index] = selected;
        }
        first = last;
    }
    return TKUI_TEXT_OK;
}

/**
 * @brief Allows logical bidi-levels of the entire paragraph before changing the trailing whitespace line.
 * @param input Decoded non-empty paragraph; not NULL, memory belongs to the caller.
 * @param direction AUTO/LTR/RTL for the entire paragraph.
 * @return OK or MEMORY; on success, input is marked as allowed, levels are not reset.
 */
static tkui_text_status text_resolve_bidi(text_input *input, tkui_text_direction direction)
{
    FriBidiParType base = direction == TKUI_TEXT_LTR   ? FRIBIDI_PAR_LTR
                          : direction == TKUI_TEXT_RTL ? FRIBIDI_PAR_RTL
                                                       : FRIBIDI_PAR_ON;
    fribidi_get_bidi_types(input->characters, input->count, input->types);
    fribidi_get_bracket_types(input->characters, input->count, input->types, input->brackets);
    if (!fribidi_get_par_embedding_levels_ex(
            input->types, input->brackets, input->count, &base, input->levels))
    {
        return TKUI_TEXT_MEMORY;
    }
    input->paragraph_direction = FRIBIDI_IS_RTL(base) ? TKUI_TEXT_RTL : TKUI_TEXT_LTR;
    input->bidi_resolved = 1;
    return TKUI_TEXT_OK;
}

/**
 * @brief Releases its own source paragraph and all intermediate arrays.
 * @param paragraph The partially/fully created snapshot to be passed or NULL.
 * @return Returns nothing; finished fragments retain the bitmap and geometry.
 */
void tkui_text_paragraph_destroy(tkui_text_paragraph *paragraph)
{
    if (paragraph)
    {
        text_input_clear(&paragraph->input);
        free(paragraph->graphemes);
        free(paragraph->text);
        free(paragraph);
    }
}

/**
 * @brief Creates a limited independent paragraph for subsequent soft wrap without changing bidi.
 * @param text Borrowing single-line UTF-8 with zero up to 65536 bytes; not NULL.
 * @param direction AUTO/LTR/RTL for a whole paragraph.
 * @param result Required output pointer. Receives an owned object on success or NULL on error.
 * @return OK or ARGUMENT/MEMORY/LIMIT; font/raster not required.
 */
tkui_text_status tkui_text_paragraph_create(const char *text,
                                            tkui_text_direction direction,
                                            tkui_text_paragraph **result)
{
    tkui_text_paragraph *paragraph;
    size_t bytes;
    tkui_text_status status = TKUI_TEXT_OK;
    if (!result)
    {
        return TKUI_TEXT_ARGUMENT;
    }
    *result = NULL;
    if (!tkui_utf8_validate(text) || direction < TKUI_TEXT_AUTO || direction > TKUI_TEXT_RTL)
    {
        return TKUI_TEXT_ARGUMENT;
    }
    bytes = strlen(text);
    if (bytes > TEXT_MAX_BYTES)
    {
        return TKUI_TEXT_LIMIT;
    }
    paragraph = (tkui_text_paragraph *)calloc(1, sizeof(*paragraph));
    if (!paragraph)
    {
        return TKUI_TEXT_MEMORY;
    }
    paragraph->bytes = bytes;
    paragraph->text = (char *)malloc(bytes + 1);
    paragraph->grapheme_count = tkui_grapheme_boundaries(text, bytes, NULL, 0);
    paragraph->graphemes = (size_t *)malloc(paragraph->grapheme_count * sizeof(size_t));
    if (!paragraph->text || !paragraph->graphemes)
    {
        tkui_text_paragraph_destroy(paragraph);
        return TKUI_TEXT_MEMORY;
    }
    memcpy(paragraph->text, text, bytes + 1);
    tkui_grapheme_boundaries(text, bytes, paragraph->graphemes, paragraph->grapheme_count);
    paragraph->input.paragraph_direction =
        direction == TKUI_TEXT_RTL ? TKUI_TEXT_RTL : TKUI_TEXT_LTR;
    if (bytes)
    {
        status = text_decode(text, bytes, &paragraph->input);
        if (status == TKUI_TEXT_OK)
        {
            status = text_resolve_bidi(&paragraph->input, direction);
        }
    }
    if (status != TKUI_TEXT_OK)
    {
        tkui_text_paragraph_destroy(paragraph);
        return status;
    }
    *result = paragraph;
    return TKUI_TEXT_OK;
}

/**
 * @brief Builds logical sections and rearranges them by Unicode bidi levels.
 * @param input Decoded non-empty string; not NULL, arrays belong to the caller.
 * @param direction Requested baseline.
 * @param font The base font for strings without a fallback string; not NULL.
 * @return OK or MEMORY when FriBidi fails.
 */
static tkui_text_status text_build_runs(text_input *input,
                                        tkui_text_direction direction,
                                        tkui_text_font *font)
{
    FriBidiParType base;
    hb_script_t previous = HB_SCRIPT_UNKNOWN;
    int index, maximum = 0, lowest_odd = INT_MAX;
    if (!input->bidi_resolved)
    {
        tkui_text_status status = text_resolve_bidi(input, direction);
        if (status != TKUI_TEXT_OK)
        {
            return status;
        }
    }
    base = input->paragraph_direction == TKUI_TEXT_RTL ? FRIBIDI_PAR_RTL : FRIBIDI_PAR_LTR;
    if (!fribidi_reorder_line(0, input->types, input->count, 0, base, input->levels, NULL, NULL))
    {
        return TKUI_TEXT_MEMORY;
    }
    /* Common and combining marks inherit the adjacent script before shaping. */
    for (index = 0; index < input->count; ++index)
    {
        if (text_script_neutral(input->scripts[index]))
        {
            input->scripts[index] = previous;
        }
        else
        {
            previous = input->scripts[index];
        }
    }
    previous = HB_SCRIPT_LATIN;
    for (index = input->count - 1; index >= 0; --index)
    {
        if (text_script_neutral(input->scripts[index]))
        {
            input->scripts[index] = previous;
        }
        else
        {
            previous = input->scripts[index];
        }
    }
    for (index = 0; index < input->count;)
    {
        text_run *run = &input->runs[input->run_count++];
        run->first = index;
        run->level = input->levels[index];
        run->script = input->scripts[index];
        run->font = input->fonts ? input->fonts[index] : font;
        ++index;
        while (index < input->count && input->levels[index] == run->level &&
               input->scripts[index] == run->script &&
               (!input->fonts || input->fonts[index] == run->font))
        {
            ++index;
        }
        run->end = index;
        if (run->level > maximum)
        {
            maximum = run->level;
        }
        if ((run->level & 1) && run->level < lowest_odd)
        {
            lowest_odd = run->level;
        }
    }
    /* L2 rearranges whole sections; within the RTL section the order of glyphs is set by HarfBuzz. */
    for (; maximum >= lowest_odd; --maximum)
    {
        for (index = 0; index < input->run_count;)
        {
            int first, last;
            while (index < input->run_count && input->runs[index].level < maximum)
            {
                ++index;
            }
            first = index;
            while (index < input->run_count && input->runs[index].level >= maximum)
            {
                ++index;
            }
            last = index - 1;
            while (first < last)
            {
                text_run temporary = input->runs[first];
                input->runs[first++] = input->runs[last];
                input->runs[last--] = temporary;
            }
        }
    }
    return TKUI_TEXT_OK;
}

/**
 * @brief Adds the allowed limit of the source UTF-8 to the overall visual geometry.
 * @param layout A modifiable layout; not NULL.
 * @param position Pen position in 1/64 pixels.
 * @param byte_offset The shift of the UTF-8 boundary in bytes.
 * @param affinity End of the previous or start of the next logical cluster.
 * @param grapheme A nonzero value selects a separate array of boundary graphs.
 * @return OK or MEMORY/LIMIT when array expansion fails.
 */
static tkui_text_status text_add_stop(tkui_text_layout *layout,
                                      int64_t position,
                                      size_t byte_offset,
                                      tkui_text_affinity affinity,
                                      int grapheme)
{
    text_stop **stops = grapheme ? &layout->grapheme_stops : &layout->stops;
    size_t *count = grapheme ? &layout->grapheme_stop_count : &layout->stop_count;
    size_t *allocated = grapheme ? &layout->grapheme_stop_capacity : &layout->stop_capacity;
    if (*count == *allocated)
    {
        size_t capacity = *allocated ? *allocated * 2 : 32;
        text_stop *replacement;
        if (capacity > TEXT_MAX_GLYPHS * 2u)
        {
            return TKUI_TEXT_LIMIT;
        }
        replacement = (text_stop *)realloc(*stops, capacity * sizeof(*replacement));
        if (!replacement)
        {
            return TKUI_TEXT_MEMORY;
        }
        *stops = replacement;
        *allocated = capacity;
    }
    (*stops)[*count].x = position;
    (*stops)[*count].byte_offset = byte_offset;
    (*stops)[*count].affinity = affinity;
    ++*count;
    return TKUI_TEXT_OK;
}

/**
 * @brief Finds the first logical boundary not to the left of the byte position.
 * @param layout Borrowed layout with a ready-made graph map; not NULL.
 * @param offset Byte position within the source string.
 * @return The lower_bound or grapheme_count index at the end of the map.
 */
static size_t text_grapheme_lower_bound(const tkui_text_layout *layout, size_t offset)
{
    size_t first = 0, end = layout->grapheme_count;
    while (first < end)
    {
        size_t middle = first + (end - first) / 2;
        if (layout->graphemes[middle] < offset)
        {
            first = middle + 1;
        }
        else
        {
            end = middle;
        }
    }
    return first;
}

/**
 * @brief Tests the applicability of GDEF to the single glyph and the cluster global grapheme.
 * @param font Borrowed font with unchangeable data; not NULL.
 * @param cluster Borrowed full cluster geometry; not NULL.
 * @param divisions The number of graphem parts within a complete cluster, not less than 1.
 * @return 1 for the exact number of strictly increasing internal carets, otherwise 0 for fallback.
 */
static int text_ligature_carets_valid(tkui_text_font *font,
                                      const text_cluster_geometry *cluster,
                                      size_t divisions)
{
    unsigned total, index;
    int64_t previous = cluster->start;
    hb_direction_t direction = cluster->rtl ? HB_DIRECTION_RTL : HB_DIRECTION_LTR;
    if (!cluster->single_glyph || divisions <= 1)
    {
        return 0;
    }
    total =
        hb_ot_layout_get_ligature_carets(font->shaper, direction, cluster->glyph, 0, NULL, NULL);
    if ((size_t)total != divisions - 1)
    {
        return 0;
    }
    /* The GDEF values are given in ascending visual order, independent of the RTL. */
    for (index = 0; index < total; ++index)
    {
        hb_position_t value = 0;
        unsigned count = 1;
        int64_t position;
        hb_ot_layout_get_ligature_carets(
            font->shaper, direction, cluster->glyph, index, &count, &value);
        position = cluster->glyph_origin + text_scale_metric(font, value);
        if (count != 1 || position <= previous || position >= cluster->end)
        {
            return 0;
        }
        previous = position;
    }
    return 1;
}

/**
 * @brief Attaches global grapheme to advance shaping cluster, including ligatures.
 * @param layout The layout is changeable with Unicode map; not NULL.
 * @param font Borrowed font; not NULL, used for GDEF caret tables.
 * @param cluster Borrowed shaped cluster geometry; not NULL.
 * @return OK or MEMORY/LIMIT; error leaves the layout available for destroy.
 * @note If no suitable GDEF is available, the shaped advance is used.
 */
static tkui_text_status text_grapheme_cluster(tkui_text_layout *layout,
                                              tkui_text_font *font,
                                              const text_cluster_geometry *cluster)
{
    size_t first = cluster->first, last = cluster->last;
    int64_t start = cluster->start, end = cluster->end;
    int rtl = cluster->rtl;
    size_t begin = text_grapheme_lower_bound(layout, first);
    size_t finish = text_grapheme_lower_bound(layout, last), index, divisions;
    int has_first, has_last, use_gdef;
    if (first >= last)
    {
        return TKUI_TEXT_OK;
    }
    if (finish < layout->grapheme_count && layout->graphemes[finish] == last)
    {
        ++finish;
    }
    if (begin == finish)
    {
        return TKUI_TEXT_OK;
    }
    has_first = layout->graphemes[begin] == first;
    has_last = layout->graphemes[finish - 1] == last;
    divisions = finish - begin + 1 - (size_t)has_first - (size_t)has_last;
    use_gdef = has_first && has_last && text_ligature_carets_valid(font, cluster, divisions);
    for (index = begin; index < finish; ++index)
    {
        size_t offset = layout->graphemes[index];
        size_t rank = index - begin + (has_first ? 0 : 1);
        int64_t advance = (end - start) * (int64_t)rank / (int64_t)divisions;
        int64_t position = rtl ? end - advance : start + advance;
        tkui_text_status status = TKUI_TEXT_OK;
        if (use_gdef && rank && rank < divisions)
        {
            unsigned caret_index = (unsigned)(rtl ? divisions - rank - 1 : rank - 1);
            unsigned caret_count = 1;
            hb_position_t value = 0;
            hb_ot_layout_get_ligature_carets(font->shaper,
                                             rtl ? HB_DIRECTION_RTL : HB_DIRECTION_LTR,
                                             cluster->glyph,
                                             caret_index,
                                             &caret_count,
                                             &value);
            if (caret_count == 1)
            {
                /* x_offset GPOS is already in glyph_origin; carets do not lose kerning. */
                position = cluster->glyph_origin + text_scale_metric(font, value);
            }
        }
        if (offset > first)
        {
            status = text_add_stop(layout, position, offset, TKUI_TEXT_UPSTREAM, 1);
        }
        if (status == TKUI_TEXT_OK && offset < last)
        {
            status = text_add_stop(layout, position, offset, TKUI_TEXT_DOWNSTREAM, 1);
        }
        if (status != TKUI_TEXT_OK)
        {
            return status;
        }
    }
    return TKUI_TEXT_OK;
}

/**
 * @brief Compares visual areas with a graph for one-time sorting during shaping.
 * @param first Borrowed text_selection_span; not NULL.
 * @param second Borrowed text_selection_span; not NULL.
 * @return -1, 0 or 1 in the order left, right and logical start.
 */
static int text_compare_selection_spans(const void *first, const void *second)
{
    const text_selection_span *left = (const text_selection_span *)first;
    const text_selection_span *right = (const text_selection_span *)second;
    if (left->left != right->left)
    {
        return left->left < right->left ? -1 : 1;
    }
    if (left->right != right->right)
    {
        return left->right < right->right ? -1 : 1;
    }
    return left->first < right->first ? -1 : left->first != right->first;
}

/**
 * @brief Prepares visual areas with a graph once, without allocations when selecting.
 * @param layout The finished layout after normalization bounds; not NULL.
 * @return OK, MEMORY or FORMAT when the graph geometry is incomplete.
 */
static tkui_text_status text_prepare_selection(tkui_text_layout *layout)
{
    size_t index;
    if (layout->grapheme_count <= 1)
    {
        return TKUI_TEXT_OK;
    }
    layout->selection_span_count = layout->grapheme_count - 1;
    layout->selection_spans =
        (text_selection_span *)malloc(layout->selection_span_count * sizeof(text_selection_span));
    if (!layout->selection_spans)
    {
        return TKUI_TEXT_MEMORY;
    }
    for (index = 0; index < layout->selection_span_count; ++index)
    {
        text_selection_span *span = &layout->selection_spans[index];
        span->first = layout->graphemes[index];
        span->last = layout->graphemes[index + 1];
        span->left = span->right = INT64_MIN;
    }
    for (index = 0; index < layout->grapheme_stop_count; ++index)
    {
        const text_stop *stop = &layout->grapheme_stops[index];
        size_t boundary = text_grapheme_lower_bound(layout, stop->byte_offset);
        if (stop->affinity == TKUI_TEXT_DOWNSTREAM && boundary < layout->selection_span_count)
        {
            layout->selection_spans[boundary].left = stop->x;
        }
        if (stop->affinity == TKUI_TEXT_UPSTREAM && boundary)
        {
            layout->selection_spans[boundary - 1].right = stop->x;
        }
    }
    for (index = 0; index < layout->selection_span_count; ++index)
    {
        text_selection_span *span = &layout->selection_spans[index];
        if (span->left == INT64_MIN || span->right == INT64_MIN)
        {
            return TKUI_TEXT_FORMAT;
        }
        if (span->left > span->right)
        {
            int64_t temporary = span->left;
            span->left = span->right;
            span->right = temporary;
        }
    }
    qsort(layout->selection_spans,
          layout->selection_span_count,
          sizeof(text_selection_span),
          text_compare_selection_spans);
    return TKUI_TEXT_OK;
}

/**
 * @brief Scales the finished bitmap strike by pixel centers without changing channels/alpha.
 * @param font Borrowed open font with positive raster_ppem; not NULL.
 * @param glyph The changeable owner source bitmap; not NULL.
 * @param budget Available bytes of the ready layout, no more than 64 MiB.
 * @param bytes Variable number of glyph bytes; updates only on success.
 * @return OK or LIMIT/MEMORY; in case of error the source glyph remains free.
 */
static tkui_text_status text_scale_bitmap(const tkui_text_font *font,
                                          text_glyph *glyph,
                                          size_t budget,
                                          size_t *bytes)
{
    int width, height, row, column;
    size_t channels = glyph->colored ? 4u : 1u, scaled_bytes;
    unsigned char *scaled;
    if (font->pixel_size == font->raster_ppem || !*bytes)
    {
        return TKUI_TEXT_OK;
    }
    width = (glyph->width * font->pixel_size + font->raster_ppem / 2) / font->raster_ppem;
    height = (glyph->height * font->pixel_size + font->raster_ppem / 2) / font->raster_ppem;
    width = width < 1 ? 1 : width;
    height = height < 1 ? 1 : height;
    if (width > 4096 || height > 4096)
    {
        return TKUI_TEXT_LIMIT;
    }
    scaled_bytes = (size_t)width * (size_t)height * channels;
    if (scaled_bytes > budget || scaled_bytes > TEXT_MAX_BITMAP_BYTES - *bytes)
    {
        return TKUI_TEXT_LIMIT;
    }
    scaled = (unsigned char *)malloc(scaled_bytes);
    if (!scaled)
    {
        return TKUI_TEXT_MEMORY;
    }
    /* Nearest preserves its own discrete pixel bitmap font and premultiplied channels. */
    for (row = 0; row < height; ++row)
    {
        size_t source_y = ((size_t)row * 2 + 1) * (size_t)glyph->height / ((size_t)height * 2);
        for (column = 0; column < width; ++column)
        {
            size_t source_x = ((size_t)column * 2 + 1) * (size_t)glyph->width / ((size_t)width * 2);
            memcpy(scaled + ((size_t)row * (size_t)width + (size_t)column) * channels,
                   glyph->coverage + (source_y * (size_t)glyph->width + source_x) * channels,
                   channels);
        }
    }
    free(glyph->coverage);
    glyph->coverage = scaled;
    glyph->width = width;
    glyph->height = height;
    *bytes = scaled_bytes;
    return TKUI_TEXT_OK;
}

/**
 * @brief Creates a mask or colored BGRA and preserves the offsets until the position is rounded.
 * @param font Borrowing font of fixed size; not NULL.
 * @param glyph_index The number of the formed FreeType glyph; 0 means .notdef.
 * @param budget The remaining string mask budget in bytes, no more than 64 MiB.
 * @param cached Mandatory cell for 1/64 pixel offsets, borrowed.
 * @param result Mandatory exit. If successful, gets possession of the finished mask.
 * @param retained Mandatory output of the number of bytes to be retained on success.
 * @return OK or FORMAT, LIMIT or MEMORY. In case of error the mask is released.
 */
static tkui_text_status text_raster_glyph(tkui_text_font *font,
                                          hb_codepoint_t glyph_index,
                                          size_t budget,
                                          text_cached_glyph *cached,
                                          text_glyph *result,
                                          size_t *retained)
{
    FT_Bitmap *bitmap;
    text_glyph glyph = { 0 };
    size_t bytes;
    int64_t bearing_x, bearing_y;
    tkui_text_status status;
    unsigned row, column;
    if (FT_Load_Glyph(font->face, glyph_index, FT_LOAD_DEFAULT | FT_LOAD_COLOR) ||
        FT_Render_Glyph(font->face->glyph, FT_RENDER_MODE_NORMAL))
    {
        return TKUI_TEXT_FORMAT;
    }
    bitmap = &font->face->glyph->bitmap;
    bearing_x = text_scale_metric(font, (int64_t)font->face->glyph->bitmap_left * 64);
    bearing_y = text_scale_metric(font, (int64_t)font->face->glyph->bitmap_top * 64);
    if (bearing_x < -(int64_t)TEXT_MAX_COORDINATE * 64 ||
        bearing_x > (int64_t)TEXT_MAX_COORDINATE * 64 ||
        bearing_y < -(int64_t)TEXT_MAX_COORDINATE * 64 ||
        bearing_y > (int64_t)TEXT_MAX_COORDINATE * 64)
    {
        return TKUI_TEXT_LIMIT;
    }
    if (bitmap->width > 4096 || bitmap->rows > 4096)
    {
        return TKUI_TEXT_LIMIT;
    }
    if (bitmap->width && bitmap->rows && bitmap->pixel_mode != FT_PIXEL_MODE_GRAY &&
        bitmap->pixel_mode != FT_PIXEL_MODE_MONO && bitmap->pixel_mode != FT_PIXEL_MODE_BGRA)
    {
        return TKUI_TEXT_FORMAT;
    }
    glyph.colored = bitmap->pixel_mode == FT_PIXEL_MODE_BGRA && font->color_enabled;
    bytes = (size_t)bitmap->width * bitmap->rows * (glyph.colored ? 4u : 1u);
    if (bytes > budget)
    {
        return TKUI_TEXT_LIMIT;
    }
    if (bytes)
    {
        if (bitmap->pixel_mode == FT_PIXEL_MODE_GRAY && bitmap->num_grays < 2)
        {
            return TKUI_TEXT_FORMAT;
        }
        glyph.coverage = (unsigned char *)malloc(bytes);
        if (!glyph.coverage)
        {
            return TKUI_TEXT_MEMORY;
        }
        for (row = 0; row < bitmap->rows; ++row)
        {
            const unsigned char *source =
                bitmap->buffer + (bitmap->pitch >= 0
                                      ? (size_t)row * bitmap->pitch
                                      : (size_t)(bitmap->rows - 1 - row) * -(int64_t)bitmap->pitch);
            /* Full-color and regular 256-level strings already have a target format. */
            if (glyph.colored ||
                (bitmap->pixel_mode == FT_PIXEL_MODE_GRAY && bitmap->num_grays == 256))
            {
                size_t row_bytes = glyph.colored ? (size_t)bitmap->width * 4 : bitmap->width;
                memcpy(glyph.coverage + (size_t)row * row_bytes, source, row_bytes);
                continue;
            }
            for (column = 0; column < bitmap->width; ++column)
            {
                unsigned value;
                if (bitmap->pixel_mode == FT_PIXEL_MODE_BGRA)
                {
                    value = source[column * 4 + 3];
                }
                else if (bitmap->pixel_mode == FT_PIXEL_MODE_MONO)
                {
                    value = (source[column / 8] & (0x80u >> (column % 8))) ? 255u : 0u;
                }
                else
                {
                    value = (unsigned)source[column] * 255u / (bitmap->num_grays - 1u);
                }
                glyph.coverage[(size_t)row * bitmap->width + column] = (unsigned char)value;
            }
        }
    }
    glyph.width = (int)bitmap->width;
    glyph.height = (int)bitmap->rows;
    status = text_scale_bitmap(font, &glyph, budget, &bytes);
    if (status != TKUI_TEXT_OK)
    {
        free(glyph.coverage);
        return status;
    }
    cached->bearing_x = bearing_x;
    cached->bearing_y = bearing_y;
    glyph.owns_coverage = bytes != 0;
    *retained = bytes;
    *result = glyph;
    return TKUI_TEXT_OK;
}

/**
 * @brief Places a glyph, re-using a pre-made mask of the same face in the current area.
 * @param layout A string with a place for the next item, has all masks; not NULL.
 * @param font Borrowing font from the site, with constant size and color mode; not NULL.
 * @param glyph_index The FreeType glyph number, including 0 for .notdef.
 * @param cached A mandatory temporary cache cell selected by the glyph number.
 * @param x The position of the beginning of the glyph in 1/64 pixels before adding bearing.
 * @param y Shift up from the baseline by 1/64 pixels.
 * @return OK or FORMAT, LIMIT or MEMORY. All the already added masks belong to the string.
 */
static tkui_text_status text_add_glyph(tkui_text_layout *layout,
                                       tkui_text_font *font,
                                       hb_codepoint_t glyph_index,
                                       text_cached_glyph *cached,
                                       int64_t x,
                                       int64_t y)
{
    text_glyph glyph;
    if (x < -(int64_t)TEXT_MAX_COORDINATE * 64 || x > (int64_t)TEXT_MAX_COORDINATE * 64 ||
        y < -(int64_t)TEXT_MAX_COORDINATE * 64 || y > (int64_t)TEXT_MAX_COORDINATE * 64)
    {
        return TKUI_TEXT_LIMIT;
    }
    if (cached->owner && cached->glyph_index == glyph_index)
    {
        /* The array of positions is reserved for the entire site and is not moved until the cache is cleared. */
        glyph = *cached->owner;
        glyph.owns_coverage = 0;
    }
    else
    {
        size_t bytes;
        tkui_text_status status = text_raster_glyph(font,
                                                    glyph_index,
                                                    TEXT_MAX_BITMAP_BYTES - layout->bitmap_bytes,
                                                    cached,
                                                    &glyph,
                                                    &bytes);
        if (status != TKUI_TEXT_OK)
        {
            return status;
        }
        layout->bitmap_bytes += bytes;
        cached->glyph_index = glyph_index;
        cached->owner = &layout->glyphs[layout->metrics.glyph_count];
    }
    glyph.x = text_floor(x + cached->bearing_x);
    glyph.y = text_floor(-y - cached->bearing_y);
    layout->glyphs[layout->metrics.glyph_count++] = glyph;
    if (!glyph_index)
    {
        ++layout->metrics.missing_glyphs;
    }
    return TKUI_TEXT_OK;
}

/**
 * @brief Forms one logical section and adds it from left to right to the visual string.
 * @param layout A modifiable layout; not NULL.
 * @param font Borrowed font; not NULL.
 * @param text The source validated string is UTF-8; not NULL.
 * @param bytes The full length of text in bytes without zero.
 * @param input Ready code points and offsets; not NULL.
 * @param run The logical area in the selected visual order; not NULL.
 * @param pen Adjustable horizontal shift in 1/64 pixels; not NULL.
 * @return OK or Shaping, Memory, Format or Limitation error code.
 */
static tkui_text_status text_shape_run(tkui_text_layout *layout,
                                       tkui_text_font *font,
                                       const char *text,
                                       size_t bytes,
                                       const text_input *input,
                                       const text_run *run,
                                       int64_t *pen)
{
    hb_buffer_t *buffer = hb_buffer_create();
    /* One plot is used by exactly one person. Confluence of numbers of different fonts is excluded. */
    text_cached_glyph cache[TEXT_GLYPH_CACHE_SLOTS] = { 0 };
    hb_glyph_info_t *glyphs;
    hb_glyph_position_t *positions;
    unsigned count = 0, index = 0;
    size_t previous_cluster = input->offsets[run->end];
    int rtl = run->level & 1;
    int font_top = text_floor(text_scale_metric(font, -font->face->size->metrics.ascender));
    int font_bottom = -text_floor(text_scale_metric(font, font->face->size->metrics.descender));
    tkui_text_status status = TKUI_TEXT_OK;
    layout->font_top = font_top < layout->font_top ? font_top : layout->font_top;
    layout->font_bottom = font_bottom > layout->font_bottom ? font_bottom : layout->font_bottom;
    hb_buffer_set_direction(buffer, rtl ? HB_DIRECTION_RTL : HB_DIRECTION_LTR);
    hb_buffer_set_script(buffer, run->script);
    hb_buffer_set_language(buffer, hb_language_from_string("und", -1));
    hb_buffer_set_cluster_level(buffer, HB_BUFFER_CLUSTER_LEVEL_MONOTONE_GRAPHEMES);
    hb_buffer_add_utf8(buffer,
                       text,
                       (int)bytes,
                       (unsigned)input->offsets[run->first],
                       (int)(input->offsets[run->end] - input->offsets[run->first]));
    hb_shape(font->shaper, buffer, NULL, 0);
    if (!hb_buffer_allocation_successful(buffer))
    {
        hb_buffer_destroy(buffer);
        return TKUI_TEXT_MEMORY;
    }
    glyphs = hb_buffer_get_glyph_infos(buffer, &count);
    positions = hb_buffer_get_glyph_positions(buffer, &count);
    if (count > TEXT_MAX_GLYPHS - layout->metrics.glyph_count)
    {
        hb_buffer_destroy(buffer);
        return TKUI_TEXT_LIMIT;
    }
    if (layout->metrics.glyph_count + count > layout->glyph_capacity)
    {
        /* For the first record we take the exact size, for the next we increase the array geometrically,
           keeping the general limit. */
        size_t required = layout->metrics.glyph_count + count;
        size_t capacity = layout->glyph_capacity * 2;
        text_glyph *replacement;
        if (capacity < required)
        {
            capacity = required;
        }
        if (capacity > TEXT_MAX_GLYPHS)
        {
            capacity = TEXT_MAX_GLYPHS;
        }
        replacement = (text_glyph *)realloc(layout->glyphs, capacity * sizeof(*replacement));
        if (!replacement)
        {
            hb_buffer_destroy(buffer);
            return TKUI_TEXT_MEMORY;
        }
        layout->glyphs = replacement;
        layout->glyph_capacity = capacity;
    }
    while (index < count && status == TKUI_TEXT_OK)
    {
        unsigned end = index + 1;
        size_t cluster = glyphs[index].cluster;
        size_t cluster_end;
        int64_t start = *pen;
        text_cluster_geometry geometry;
        while (end < count && glyphs[end].cluster == cluster)
        {
            ++end;
        }
        cluster_end =
            rtl ? previous_cluster : (end < count ? glyphs[end].cluster : input->offsets[run->end]);
        geometry.first = cluster;
        geometry.last = cluster_end;
        geometry.start = start;
        geometry.glyph_origin = start + text_scale_metric(font, positions[index].x_offset);
        geometry.glyph = glyphs[index].codepoint;
        geometry.rtl = rtl;
        geometry.single_glyph = end - index == 1;
        status = text_add_stop(layout,
                               start,
                               rtl ? cluster_end : cluster,
                               rtl ? TKUI_TEXT_UPSTREAM : TKUI_TEXT_DOWNSTREAM,
                               0);
        for (; index < end && status == TKUI_TEXT_OK; ++index)
        {
            status = text_add_glyph(layout,
                                    font,
                                    glyphs[index].codepoint,
                                    &cache[glyphs[index].codepoint % TEXT_GLYPH_CACHE_SLOTS],
                                    *pen + text_scale_metric(font, positions[index].x_offset),
                                    text_scale_metric(font, positions[index].y_offset));
            *pen += text_scale_metric(font, positions[index].x_advance);
        }
        if (*pen < 0 || *pen > (int64_t)TEXT_MAX_COORDINATE * 64)
        {
            status = TKUI_TEXT_LIMIT;
        }
        if (status == TKUI_TEXT_OK)
        {
            status = text_add_stop(layout,
                                   *pen,
                                   rtl ? cluster : cluster_end,
                                   rtl ? TKUI_TEXT_DOWNSTREAM : TKUI_TEXT_UPSTREAM,
                                   0);
        }
        if (status == TKUI_TEXT_OK)
        {
            geometry.end = *pen;
            status = text_grapheme_cluster(layout, font, &geometry);
        }
        previous_cluster = cluster;
    }
    hb_buffer_destroy(buffer);
    return status;
}

/**
 * @brief Preserves the physical decorations of the main person for an independent finished line.
 * @param layout A snapshot of the string that can be changed; not NULL.
 * @param font Borrowed base font with em set; not NULL.
 * @return Returns nothing; pathological metrics are limited to two em from baseline.
 */
static void text_decoration_metrics(tkui_text_layout *layout, const tkui_text_font *font)
{
    int index;
    int size = font->pixel_size;
    int thickness = size / 16 > 0 ? size / 16 : 1;
    int position[2] = { size / 12 > 0 ? size / 12 : 1, -size / 3 };
    int widths[2] = { thickness, thickness };
    layout->decoration_enabled[0] = font->underline;
    layout->decoration_enabled[1] = font->strikeout;
    if (!font->underline && !font->strikeout)
    {
        return;
    }
    if (FT_IS_SCALABLE(font->face))
    {
        TT_OS2 *table = (TT_OS2 *)FT_Get_Sfnt_Table(font->face, ft_sfnt_os2);
        FT_Short values[2] = { font->face->underline_position,
                               table ? table->yStrikeoutPosition : 0 };
        FT_Short sizes[2] = { font->face->underline_thickness, table ? table->yStrikeoutSize : 0 };
        for (index = 0; index < 2; ++index)
        {
            if (sizes[index] > 0)
            {
                widths[index] =
                    -text_floor(-FT_MulFix(sizes[index], font->face->size->metrics.y_scale));
            }
            if (sizes[index] > 0 && (index == 0 || table))
            {
                position[index] =
                    text_floor(-FT_MulFix(values[index], font->face->size->metrics.y_scale));
            }
        }
    }
    for (index = 0; index < 2; ++index)
    {
        int width = widths[index] < 1 ? 1 : widths[index] > size ? size : widths[index];
        int center = position[index] < -2 * size  ? -2 * size
                     : position[index] > 2 * size ? 2 * size
                                                  : position[index];
        layout->decoration_thickness[index] = width;
        /* FreeType sets the center underline, OS/2 the upper edge strikeout. */
        layout->decoration_top[index] = center - (index == 0 ? width / 2 : 0);
    }
}

/**
 * @brief Merges ink glyphs/decorations with string metrics without trimming outline elements.
 * @param layout Predefined glyphs with coordinates relative to the baseline; not NULL.
 * @param font Borrowed font with fixed size; not NULL.
 * @param advance Total advance in 1/64 pixels.
 * @return Returns nothing; glyphs and caret stops are converted to bounds coordinates.
 */
static void text_finish_metrics(tkui_text_layout *layout, tkui_text_font *font, int64_t advance)
{
    int left = 0, right = -text_floor(-advance);
    int top = text_floor(text_scale_metric(font, -font->face->size->metrics.ascender));
    int bottom = -text_floor(text_scale_metric(font, font->face->size->metrics.descender));
    int ink_left = INT_MAX, ink_top = INT_MAX, ink_right = INT_MIN, ink_bottom = INT_MIN;
    size_t index;
    text_decoration_metrics(layout, font);
    /* The metrics of the selected fallback files also determine the row height and the cart area. */
    top = layout->font_top < top ? layout->font_top : top;
    bottom = layout->font_bottom > bottom ? layout->font_bottom : bottom;
    for (index = 0; index < layout->metrics.glyph_count; ++index)
    {
        const text_glyph *glyph = &layout->glyphs[index];
        if (!glyph->width || !glyph->height)
        {
            continue;
        }
        ink_left = glyph->x < ink_left ? glyph->x : ink_left;
        ink_top = glyph->y < ink_top ? glyph->y : ink_top;
        ink_right = glyph->x + glyph->width > ink_right ? glyph->x + glyph->width : ink_right;
        ink_bottom = glyph->y + glyph->height > ink_bottom ? glyph->y + glyph->height : ink_bottom;
    }
    for (index = 0; index < 2; ++index)
    {
        if (layout->decoration_enabled[index] && advance > 0)
        {
            int band_top = layout->decoration_top[index];
            int band_bottom = band_top + layout->decoration_thickness[index];
            ink_left = ink_left < 0 ? ink_left : 0;
            ink_right = ink_right > right ? ink_right : right;
            ink_top = ink_top < band_top ? ink_top : band_top;
            ink_bottom = ink_bottom > band_bottom ? ink_bottom : band_bottom;
        }
    }
    if (ink_left != INT_MAX)
    {
        left = ink_left < left ? ink_left : left;
        top = ink_top < top ? ink_top : top;
        right = ink_right > right ? ink_right : right;
        bottom = ink_bottom > bottom ? ink_bottom : bottom;
        layout->metrics.ink_x = ink_left - left;
        layout->metrics.ink_y = ink_top - top;
        layout->metrics.ink_width = ink_right - ink_left;
        layout->metrics.ink_height = ink_bottom - ink_top;
    }
    layout->metrics.width = right - left;
    layout->metrics.height = bottom > top ? bottom - top : 1;
    layout->metrics.baseline_x = -left;
    layout->metrics.baseline_y = -top;
    layout->metrics.advance = -text_floor(-advance);
    for (index = 0; index < layout->metrics.glyph_count; ++index)
    {
        layout->glyphs[index].x -= left;
        layout->glyphs[index].y -= top;
    }
    for (index = 0; index < layout->stop_count; ++index)
    {
        layout->stops[index].x -= (int64_t)left * 64;
    }
    for (index = 0; index < layout->grapheme_stop_count; ++index)
    {
        layout->grapheme_stops[index].x -= (int64_t)left * 64;
    }
}

/**
 * @brief Creates an independent layout with an inner border for plain text or mask.
 * @param font Borrowed current font; not NULL, used in sequence.
 * @param text The string to check is UTF-8 with zero; not NULL, up to maximum bytes.
 * @param direction Base direction AUTO, LTR or RTL.
 * @param maximum Byte limit: normal, plus U+2026 or triple for U+25CF mask.
 * @param paragraph A snapshot of the source bidi-levels or NULL for a stand-alone paragraph.
 * @param source_scalar Index of the first scalar in the paragraph, 0 if NULL; range checked by the adapter.
 * @param result Required possessive output; NULL on error.
 * @return OK or error code; all partial allocations are released.
 */
static tkui_text_status text_layout_create(tkui_text_font *font,
                                           const char *text,
                                           tkui_text_direction direction,
                                           size_t maximum,
                                           const tkui_text_paragraph *paragraph,
                                           size_t source_scalar,
                                           tkui_text_layout **result)
{
    tkui_text_layout *layout;
    text_input input = { 0 };
    tkui_text_status status = TKUI_TEXT_OK;
    size_t bytes;
    int index;
    int64_t advance = 0;
    if (!result)
    {
        return TKUI_TEXT_ARGUMENT;
    }
    *result = NULL;
    if (!font || !tkui_utf8_validate(text) || direction < TKUI_TEXT_AUTO ||
        direction > TKUI_TEXT_RTL)
    {
        return TKUI_TEXT_ARGUMENT;
    }
    bytes = strlen(text);
    if (bytes > maximum)
    {
        return TKUI_TEXT_LIMIT;
    }
    layout = (tkui_text_layout *)calloc(1, sizeof(*layout));
    if (!layout)
    {
        return TKUI_TEXT_MEMORY;
    }
    layout->grapheme_count = tkui_grapheme_boundaries(text, bytes, NULL, 0);
    layout->paragraph_direction = direction == TKUI_TEXT_RTL ? TKUI_TEXT_RTL : TKUI_TEXT_LTR;
    layout->font_top = text_floor(text_scale_metric(font, -font->face->size->metrics.ascender));
    layout->font_bottom = -text_floor(text_scale_metric(font, font->face->size->metrics.descender));
    layout->graphemes = (size_t *)malloc(layout->grapheme_count * sizeof(size_t));
    if (!layout->graphemes)
    {
        tkui_text_layout_destroy(layout);
        return TKUI_TEXT_MEMORY;
    }
    tkui_grapheme_boundaries(text, bytes, layout->graphemes, layout->grapheme_count);
    if (bytes)
    {
        status = text_decode(text, bytes, &input);
        if (status == TKUI_TEXT_OK && paragraph)
        {
            const text_input *source = &paragraph->input;
            /* Copy allows L1 to change the trailing whitespace of a line while retaining the paragraph snapshot. */
            memcpy(input.types,
                   source->types + source_scalar,
                   (size_t)input.count * sizeof(*input.types));
            memcpy(input.levels,
                   source->levels + source_scalar,
                   (size_t)input.count * sizeof(*input.levels));
            input.paragraph_direction = source->paragraph_direction;
            input.bidi_resolved = 1;
        }
        if (status == TKUI_TEXT_OK)
        {
            status = text_choose_fonts(layout, font, &input);
        }
        if (status == TKUI_TEXT_OK)
        {
            status = text_build_runs(&input, direction, font);
            layout->paragraph_direction = input.paragraph_direction;
        }
        for (index = 0; index < input.run_count && status == TKUI_TEXT_OK; ++index)
        {
            status = text_shape_run(
                layout, input.runs[index].font, text, bytes, &input, &input.runs[index], &advance);
        }
    }
    else
    {
        status = text_add_stop(layout, 0, 0, TKUI_TEXT_DOWNSTREAM, 0);
        if (status == TKUI_TEXT_OK)
        {
            status = text_add_stop(layout, 0, 0, TKUI_TEXT_DOWNSTREAM, 1);
        }
    }
    text_input_clear(&input);
    if (status != TKUI_TEXT_OK)
    {
        tkui_text_layout_destroy(layout);
        return status;
    }
    text_finish_metrics(layout, font, advance);
    status = text_prepare_selection(layout);
    if (status != TKUI_TEXT_OK)
    {
        tkui_text_layout_destroy(layout);
        return status;
    }
    *result = layout;
    return TKUI_TEXT_OK;
}

/**
 * @brief Forms a regular string with a public UTF-8 boundary and the selected direction.
 * @param font Borrowed current font; not NULL.
 * @param text Borrowed single-line string with zero; not NULL, up to 65536 bytes.
 * @param direction AUTO, LTR or RTL.
 * @param result Required output pointer. Receives an owned object on success or NULL on error.
 * @return OK or error; the source text is shaped by normal shaping.
 */
tkui_text_status tkui_text_layout_create(tkui_text_font *font,
                                         const char *text,
                                         tkui_text_direction direction,
                                         tkui_text_layout **result)
{
    return text_layout_create(font, text, direction, TEXT_MAX_BYTES, NULL, 0, result);
}

/**
 * @brief Checks the exact byte boundary in the invariant graphem map of the paragraph.
 * @param paragraph Borrowed snapshot; not NULL.
 * @param offset The checked offset from 0 to bytes.
 * @return 1 for grapheme boundary, otherwise 0; does not allocate memory.
 */
static int text_paragraph_boundary(const tkui_text_paragraph *paragraph, size_t offset)
{
    size_t first = 0, end = paragraph->grapheme_count;
    while (first < end)
    {
        size_t middle = first + (end - first) / 2;
        if (paragraph->graphemes[middle] < offset)
        {
            first = middle + 1;
        }
        else
        {
            end = middle;
        }
    }
    return first < paragraph->grapheme_count && paragraph->graphemes[first] == offset;
}

/**
 * @brief Forms a fragment with the logical levels of the source paragraph and local bitmaps.
 * @param font Borrowed font before return; not NULL.
 * @param paragraph Borrowed snapshot; not NULL, remains unchanged.
 * @param first The initial graphem boundary of the start in bytes.
 * @param last The source graphem boundary ends, not less than first and not more than bytes.
 * @param result Required output pointer. Receives an owned object on success or NULL on error.
 * @return OK or argument/memory/format/limit/resolver error; the carts are fragment-local.
 */
tkui_text_status tkui_text_paragraph_layout(tkui_text_font *font,
                                            const tkui_text_paragraph *paragraph,
                                            size_t first,
                                            size_t last,
                                            tkui_text_layout **result)
{
    char *copy;
    size_t scalar = 0, end;
    tkui_text_status status;
    if (!result)
    {
        return TKUI_TEXT_ARGUMENT;
    }
    *result = NULL;
    if (!font || !paragraph || first > last || last > paragraph->bytes ||
        !text_paragraph_boundary(paragraph, first) || !text_paragraph_boundary(paragraph, last))
    {
        return TKUI_TEXT_ARGUMENT;
    }
    end = (size_t)paragraph->input.count;
    while (scalar < end)
    {
        size_t middle = scalar + (end - scalar) / 2;
        if (paragraph->input.offsets[middle] < first)
        {
            scalar = middle + 1;
        }
        else
        {
            end = middle;
        }
    }
    copy = (char *)malloc(last - first + 1);
    if (!copy)
    {
        return TKUI_TEXT_MEMORY;
    }
    memcpy(copy, paragraph->text + first, last - first);
    copy[last - first] = 0;
    status = text_layout_create(font,
                                copy,
                                paragraph->input.paragraph_direction,
                                TEXT_MAX_BYTES,
                                paragraph,
                                scalar,
                                result);
    free(copy);
    return status;
}

/**
 * @brief Picks the placement graphem prefix by a limited number of full shapings.
 * @param font Borrowed font; not NULL.
 * @param text Borrowing single-line UTF-8 with zero; not NULL, up to 65536 bytes.
 * @param direction AUTO, LTR or RTL.
 * @param maximum_width A non-negative available physical width.
 * @param result Required output pointer. Receives an owned object on success or NULL on error.
 * @param truncated Mandatory output of the clipping mark, retained on error.
 * @return OK or error; the original base bidi is retained, the resulting width is limited.
 */
tkui_text_status tkui_text_layout_create_ellipsized(tkui_text_font *font,
                                                    const char *text,
                                                    tkui_text_direction direction,
                                                    int maximum_width,
                                                    tkui_text_layout **result,
                                                    int *truncated)
{
    tkui_text_layout *full = NULL, *best = NULL, *candidate = NULL;
    tkui_text_status status;
    char *buffer = NULL;
    size_t first, last;
    if (!result)
    {
        return TKUI_TEXT_ARGUMENT;
    }
    *result = NULL;
    if (!truncated || maximum_width < 0)
    {
        return TKUI_TEXT_ARGUMENT;
    }
    status = tkui_text_layout_create(font, text, direction, &full);
    if (status != TKUI_TEXT_OK)
    {
        return status;
    }
    if (full->metrics.width <= maximum_width)
    {
        *result = full;
        *truncated = 0;
        return TKUI_TEXT_OK;
    }
    direction = full->paragraph_direction;
    status = tkui_text_layout_create(font, "\xe2\x80\xa6", direction, &best);
    if (status != TKUI_TEXT_OK)
    {
        goto cleanup;
    }
    if (best->metrics.width > maximum_width)
    {
        tkui_text_layout_destroy(best);
        best = NULL;
        status = tkui_text_layout_create(font, "", direction, &best);
        goto finish;
    }
    buffer = (char *)malloc(strlen(text) + 4);
    if (!buffer)
    {
        status = TKUI_TEXT_MEMORY;
        goto cleanup;
    }
    first = 0;
    last = full->grapheme_count - 2;
    while (first <= last)
    {
        size_t middle = first + (last - first) / 2;
        size_t bytes = full->graphemes[middle];
        memcpy(buffer, text, bytes);
        memcpy(buffer + bytes, "\xe2\x80\xa6", 4);
        status =
            text_layout_create(font, buffer, direction, TEXT_MAX_BYTES + 3, NULL, 0, &candidate);
        if (status != TKUI_TEXT_OK)
        {
            goto cleanup;
        }
        if (candidate->metrics.width <= maximum_width)
        {
            tkui_text_layout_destroy(best);
            best = candidate;
            candidate = NULL;
            first = middle + 1;
        }
        else
        {
            tkui_text_layout_destroy(candidate);
            candidate = NULL;
            if (!middle)
            {
                break;
            }
            last = middle - 1;
        }
    }
finish:
    if (status == TKUI_TEXT_OK)
    {
        *result = best;
        best = NULL;
        *truncated = 1;
    }
cleanup:
    free(buffer);
    tkui_text_layout_destroy(full);
    tkui_text_layout_destroy(best);
    tkui_text_layout_destroy(candidate);
    return status;
}

/**
 * @brief Forms a mask from U+25CF, then returns geometry in the source byte boundaries.
 * @param font Borrowed current font; not NULL.
 * @param text Borrowing single-line UTF-8 with zero; not NULL, up to 65536 bytes.
 * @param result Required output pointer. Receives an owned object on success or NULL on error.
 * @return OK or error; the source characters are not included in the shaping and bitmap data.
 */
tkui_text_status tkui_text_layout_create_password(tkui_text_font *font,
                                                  const char *text,
                                                  tkui_text_layout **result)
{
    text_input input = { 0 };
    tkui_text_layout *layout = NULL;
    tkui_text_status status;
    size_t bytes, count, index;
    size_t *boundaries;
    char *mask;
    if (!result)
    {
        return TKUI_TEXT_ARGUMENT;
    }
    *result = NULL;
    if (!font || !tkui_utf8_validate(text))
    {
        return TKUI_TEXT_ARGUMENT;
    }
    bytes = strlen(text);
    if (bytes > TEXT_MAX_BYTES)
    {
        return TKUI_TEXT_LIMIT;
    }
    /* The control character check matches the normal string, but shaping does not get it. */
    status = bytes ? text_decode(text, bytes, &input) : TKUI_TEXT_OK;
    text_input_clear(&input);
    if (status != TKUI_TEXT_OK)
    {
        return status;
    }
    count = tkui_grapheme_boundaries(text, bytes, NULL, 0);
    boundaries = (size_t *)malloc(count * sizeof(*boundaries));
    mask = (char *)malloc((count - 1) * 3 + 1);
    if (!boundaries || !mask)
    {
        free(boundaries);
        free(mask);
        return TKUI_TEXT_MEMORY;
    }
    tkui_grapheme_boundaries(text, bytes, boundaries, count);
    for (index = 0; index + 1 < count; ++index)
    {
        memcpy(mask + index * 3, "\xe2\x97\x8f", 3);
    }
    mask[(count - 1) * 3] = 0;
    status = text_layout_create(font, mask, TKUI_TEXT_LTR, TEXT_MAX_BYTES * 3, NULL, 0, &layout);
    free(mask);
    if (status == TKUI_TEXT_OK)
    {
        /* Each mask boundary is a multiple of three: the source bytes are only needed for indexes. */
        for (index = 0; index < layout->stop_count; ++index)
        {
            layout->stops[index].byte_offset = boundaries[layout->stops[index].byte_offset / 3];
        }
        for (index = 0; index < layout->grapheme_stop_count; ++index)
        {
            layout->grapheme_stops[index].byte_offset =
                boundaries[layout->grapheme_stops[index].byte_offset / 3];
        }
        for (index = 0; index < layout->grapheme_count; ++index)
        {
            layout->graphemes[index] = boundaries[layout->graphemes[index] / 3];
        }
        for (index = 0; index < layout->selection_span_count; ++index)
        {
            text_selection_span *span = &layout->selection_spans[index];
            span->first = boundaries[span->first / 3];
            span->last = boundaries[span->last / 3];
        }
        *result = layout;
    }
    free(boundaries);
    return status;
}

/**
 * @brief Returns the metrics without reshaping or referring to the font.
 * @param layout Borrowed layout; not NULL.
 * @param metrics Mandatory exit; changes only on success.
 * @return OK or ARGUMENT if NULL.
 */
tkui_text_status tkui_text_layout_metrics(const tkui_text_layout *layout,
                                          tkui_text_metrics *metrics)
{
    if (!layout || !metrics)
    {
        return TKUI_TEXT_ARGUMENT;
    }
    *metrics = layout->metrics;
    return TKUI_TEXT_OK;
}

/**
 * @brief Blends a glyph mask with a framebuffer pixel.
 * @param destination Existing pixel; only its lower 24 bits are used.
 * @param source Text color; only its lower 24 bits are used.
 * @param alpha Coverage from 0 to 255.
 * @return RGB channels rounded to the nearest integer, with the upper byte clear.
 */
static inline uint32_t text_blend(uint32_t destination, uint32_t source, unsigned alpha)
{
    const uint32_t red_blue_mask = 0x00ff00ffu;
    unsigned inverse = 255u - alpha;
    uint32_t red_blue =
        (destination & red_blue_mask) * inverse + (source & red_blue_mask) * alpha + 0x00800080u;
    uint32_t green = ((destination >> 8) & 255u) * inverse + ((source >> 8) & 255u) * alpha + 128u;

    /* For a channel sum s, ((s + 128) + ((s + 128) >> 8)) >> 8 equals
     * (s + 127) / 255. Both additions fit in each 16-bit lane. */
    red_blue += (red_blue >> 8) & red_blue_mask;
    green += green >> 8;
    return ((red_blue >> 8) & red_blue_mask) | (green & 0x0000ff00u);
}

/**
 * @brief Draws independent glyphs and decorations with a common clip and safe coordinates.
 * @param layout Borrowed ready layout; not NULL.
 * @param pixels Borrowed writable RGB framebuffer; not NULL, with height rows.
 * @param width Positive framebuffer width in pixels.
 * @param height Positive framebuffer height in pixels.
 * @param stride_pixels The string pitch in uint32_t, not less than width.
 * @param x The position of the left bounds in physical pixels.
 * @param y The position of the upper bounds in physical pixels.
 * @param rgb Masks and decorations color 0xRRGGBB; colored glyphs retain their own colors.
 * @param clip Additional clip framebuffer or NULL; sizes are non-negative.
 * @param destination_alpha Result alpha byte, positioned in the upper byte of the pixel.
 * @return OK for any valid clip or ARGUMENT for incorrect arguments.
 */
static tkui_text_status text_draw(const tkui_text_layout *layout,
                                  uint32_t *pixels,
                                  int width,
                                  int height,
                                  size_t stride_pixels,
                                  int x,
                                  int y,
                                  uint32_t rgb,
                                  const tkui_text_rect *clip,
                                  uint32_t destination_alpha)
{
    int64_t left = 0, top = 0, right = width, bottom = height;
    size_t index;
    if (!layout || !pixels || width <= 0 || height <= 0 || stride_pixels < (size_t)width ||
        stride_pixels > SIZE_MAX / sizeof(*pixels) / (size_t)height ||
        (clip && (clip->width < 0 || clip->height < 0)))
    {
        return TKUI_TEXT_ARGUMENT;
    }
    if (clip)
    {
        left = clip->x > 0 ? clip->x : 0;
        top = clip->y > 0 ? clip->y : 0;
        right = (int64_t)clip->x + clip->width < right ? (int64_t)clip->x + clip->width : right;
        bottom =
            (int64_t)clip->y + clip->height < bottom ? (int64_t)clip->y + clip->height : bottom;
    }
    if (right <= left || bottom <= top)
    {
        return TKUI_TEXT_OK;
    }
    for (index = 0; index < layout->metrics.glyph_count; ++index)
    {
        const text_glyph *glyph = &layout->glyphs[index];
        int64_t origin_x = (int64_t)x + glyph->x, origin_y = (int64_t)y + glyph->y;
        int64_t first_x = origin_x > left ? origin_x : left;
        int64_t first_y = origin_y > top ? origin_y : top;
        int64_t last_x = origin_x + glyph->width < right ? origin_x + glyph->width : right;
        int64_t last_y = origin_y + glyph->height < bottom ? origin_y + glyph->height : bottom;
        int row, column, columns;
        if (first_x >= last_x || first_y >= last_y)
        {
            continue;
        }
        /* After the intersection, the coordinates belong to the framebuffer, and the length of the string
           is no longer than the width of the glyph. */
        columns = (int)(last_x - first_x);
        for (row = (int)first_y; row < (int)last_y; ++row)
        {
            size_t offset = (size_t)(row - origin_y) * glyph->width + (size_t)(first_x - origin_x);
            uint32_t *destination = pixels + (size_t)row * stride_pixels + (size_t)first_x;
            if (glyph->colored)
            {
                const unsigned char *source = glyph->coverage + offset * 4;
                for (column = 0; column < columns; ++column)
                {
                    uint32_t pixel = (uint32_t)source[0] | ((uint32_t)source[1] << 8) |
                                     ((uint32_t)source[2] << 16) | ((uint32_t)source[3] << 24);
                    destination[column] = tkui_raster_image_composite(
                        destination[column], pixel, 16, 1, destination_alpha);
                    source += 4;
                }
            }
            else
            {
                const unsigned char *source = glyph->coverage + offset;
                for (column = 0; column < columns; ++column)
                {
                    destination[column] =
                        text_blend(destination[column], rgb, source[column]) | destination_alpha;
                }
            }
        }
    }
    for (index = 0; index < 2; ++index)
    {
        if (layout->decoration_enabled[index] && layout->metrics.advance > 0)
        {
            /* The stripe also passes through the gaps; selection changes its color with the same clip-pass. */
            int64_t first_x = (int64_t)x + layout->metrics.baseline_x;
            int64_t last_x = first_x + layout->metrics.advance;
            int64_t first_y =
                (int64_t)y + layout->metrics.baseline_y + layout->decoration_top[index];
            int64_t last_y = first_y + layout->decoration_thickness[index];
            int64_t row, column;
            first_x = first_x > left ? first_x : left;
            last_x = last_x < right ? last_x : right;
            first_y = first_y > top ? first_y : top;
            last_y = last_y < bottom ? last_y : bottom;
            for (row = first_y; row < last_y; ++row)
            {
                for (column = first_x; column < last_x; ++column)
                {
                    pixels[(size_t)row * stride_pixels + (size_t)column] =
                        (rgb & 0xffffffu) | destination_alpha;
                }
            }
        }
    }
    return TKUI_TEXT_OK;
}

/**
 * @brief Preserves the old interface for drawing opaque text through a common glyph loop.
 * @param layout Borrowed layout; not NULL.
 * @param pixels The variable pixels are 0xFFRRGGBB; not NULL.
 * @param width The positive width of the surface in pixels.
 * @param height Positive height of the surface in pixels.
 * @param stride_pixels The string pitch in uint32_t, not less than width.
 * @param x Left border bounds in pixels.
 * @param y The upper limit of bounds in pixels.
 * @param rgb Text color RGB, senior byte ignored.
 * @param clip Borrowed additional clip or NULL for the entire surface.
 * @return OK or ARGUMENT for incorrect arguments without changing the pixels.
 */
tkui_text_status tkui_text_draw(const tkui_text_layout *layout,
                                uint32_t *pixels,
                                int width,
                                int height,
                                size_t stride_pixels,
                                int x,
                                int y,
                                uint32_t rgb,
                                const tkui_text_rect *clip)
{
    return text_draw(layout, pixels, width, height, stride_pixels, x, y, rgb, clip, 0xff000000u);
}

/**
 * @brief Checks the common surface and passes the safe clip to the single drawing cycle.
 * @param layout Borrowed layout; not NULL.
 * @param surface Borrowed variable framebuffer from clip and alpha; not NULL.
 * @param x The left border bounds in physical pixels.
 * @param y The upper limit of bounds in physical pixels.
 * @param rgb Text color RGB, senior byte ignored.
 * @return OK, including an empty intersection, or ARGUMENT without writing.
 */
tkui_text_status tkui_text_draw_surface(
    const tkui_text_layout *layout, tkui_raster_surface *surface, int x, int y, uint32_t rgb)
{
    tkui_core_rect bounds;
    tkui_text_rect clip;
    if (!layout || !tkui_raster_internal_surface_clip(surface, &bounds))
    {
        return TKUI_TEXT_ARGUMENT;
    }
    if (bounds.right <= bounds.left || bounds.bottom <= bounds.top)
    {
        return TKUI_TEXT_OK;
    }
    clip.x = bounds.left;
    clip.y = bounds.top;
    clip.width = bounds.right - bounds.left;
    clip.height = bounds.bottom - bounds.top;
    return text_draw(layout,
                     surface->pixels,
                     surface->width,
                     surface->height,
                     surface->stride_pixels,
                     x,
                     y,
                     rgb,
                     &clip,
                     surface->alpha);
}

/**
 * @brief Centers the line and preserves visible ink that fits within a compact clip.
 * @param layout Borrowed layout; not NULL.
 * @param bounds Borrowed ordered boundaries of the element; not NULL.
 * @param padding_x Non-negative horizontal indentation in pixels.
 * @param padding_y A non-negative vertical offset in pixels.
 * @param alignment Horizontal alignment LEFT/CENTER/RIGHT.
 * @param result Required exit; saved if error.
 * @return OK, ARGUMENT on incorrect input, LIMIT on unrepresented origin.
 */
tkui_text_status tkui_text_place_line(const tkui_text_layout *layout,
                                      const tkui_core_rect *bounds,
                                      int padding_x,
                                      int padding_y,
                                      tkui_text_alignment alignment,
                                      tkui_text_placement *result)
{
    tkui_text_placement placement;
    int64_t width, height, horizontal, vertical, x, y, available;
    if (!layout || !bounds || !result || padding_x < 0 || padding_y < 0 ||
        bounds->right < bounds->left || bounds->bottom < bounds->top ||
        alignment < TKUI_TEXT_ALIGN_LEFT || alignment > TKUI_TEXT_ALIGN_RIGHT)
    {
        return TKUI_TEXT_ARGUMENT;
    }
    width = (int64_t)bounds->right - bounds->left;
    height = (int64_t)bounds->bottom - bounds->top;
    horizontal = padding_x < width / 2 ? padding_x : width / 2;
    available = height > layout->metrics.height ? (height - layout->metrics.height) / 2 : 0;
    vertical = padding_y < available ? padding_y : available;
    placement.clip.left = (int32_t)(bounds->left + horizontal);
    placement.clip.right = (int32_t)(bounds->right - horizontal);
    placement.clip.top = (int32_t)(bounds->top + vertical);
    placement.clip.bottom = (int32_t)(bounds->bottom - vertical);
    x = placement.clip.left;
    if (alignment == TKUI_TEXT_ALIGN_CENTER)
    {
        x += (width - 2 * horizontal - layout->metrics.width) / 2;
    }
    else if (alignment == TKUI_TEXT_ALIGN_RIGHT)
    {
        x = (int64_t)placement.clip.right - layout->metrics.width;
    }
    y = (int64_t)bounds->top + (height - layout->metrics.height) / 2;
    if (layout->metrics.ink_height > 0 &&
        layout->metrics.ink_height <= (int64_t)placement.clip.bottom - placement.clip.top)
    {
        /* Keep the usual baseline unless the font's unused ascent or descent clips ink. */
        int64_t first = (int64_t)placement.clip.top - layout->metrics.ink_y;
        int64_t last =
            (int64_t)placement.clip.bottom - layout->metrics.ink_y - layout->metrics.ink_height;
        y = y < first ? first : y > last ? last : y;
    }
    if (x < INT_MIN || x > INT_MAX || y < INT_MIN || y > INT_MAX)
    {
        return TKUI_TEXT_LIMIT;
    }
    placement.x = (int)x;
    placement.y = (int)y;
    *result = placement;
    return TKUI_TEXT_OK;
}

/**
 * @brief Intersects clips without changing the source surface and draws a finished line.
 * @param layout Borrowed layout; not NULL.
 * @param surface Borrowed variable surface; not NULL.
 * @param placement Borrowed origin and ordered clip of the element; not NULL.
 * @param rgb The RGB text color; the older byte is ignored.
 * @return OK or ARGUMENT without writing if the surface or geometry is incorrect.
 */
tkui_text_status tkui_text_draw_placed(const tkui_text_layout *layout,
                                       tkui_raster_surface *surface,
                                       const tkui_text_placement *placement,
                                       uint32_t rgb)
{
    tkui_raster_surface clipped;
    if (!surface || !placement || placement->clip.right < placement->clip.left ||
        placement->clip.bottom < placement->clip.top)
    {
        return TKUI_TEXT_ARGUMENT;
    }
    clipped = *surface;
    clipped.clip.left = tkui_raster_internal_max(clipped.clip.left, placement->clip.left);
    clipped.clip.top = tkui_raster_internal_max(clipped.clip.top, placement->clip.top);
    clipped.clip.right = tkui_raster_internal_min(clipped.clip.right, placement->clip.right);
    clipped.clip.bottom = tkui_raster_internal_min(clipped.clip.bottom, placement->clip.bottom);
    return tkui_text_draw_surface(layout, &clipped, placement->x, placement->y, rgb);
}

/**
 * @brief Creates a borrowed graph representation of geometry for common caret algorithms.
 * @param layout Borrowed current layout; not NULL.
 * @param view Required local output; does not have copied pointers.
 * @return Returns nothing; view is not allowed to pass to destroy.
 */
static void text_grapheme_view(const tkui_text_layout *layout, tkui_text_layout *view)
{
    *view = *layout;
    view->stops = layout->grapheme_stops;
    view->stop_count = layout->grapheme_stop_count;
    view->stop_capacity = layout->grapheme_stop_capacity;
}

/**
 * @brief Reads the visual position of the global boundary of the grapheme through the common caret algorithm.
 * @param layout Borrowed layout; not NULL.
 * @param caret Borrowing boundary of a grapheme with a bidi-side; not NULL.
 * @param x Mandatory output pixels relative to bounds; saved if error.
 * @return OK or ARGUMENT; position within graphem is rejected.
 */
tkui_text_status tkui_text_grapheme_geometry(const tkui_text_layout *layout,
                                             const tkui_text_caret *caret,
                                             int *x)
{
    tkui_text_layout view;
    if (!layout)
    {
        return TKUI_TEXT_ARGUMENT;
    }
    text_grapheme_view(layout, &view);
    return tkui_text_caret_geometry(&view, caret, x);
}

/**
 * @brief Selects the nearest global boundary of the grapheme in the same drawing geometry.
 * @param layout Borrowed layout; not NULL.
 * @param x Horizontal coordinate in physical pixels.
 * @param result Mandatory border/side exit; saved if error.
 * @return OK or ARGUMENT; the equal spacing rules match hit_caret.
 */
tkui_text_status tkui_text_hit_grapheme(const tkui_text_layout *layout,
                                        int x,
                                        tkui_text_caret *result)
{
    tkui_text_layout view;
    if (!layout)
    {
        return TKUI_TEXT_ARGUMENT;
    }
    text_grapheme_view(layout, &view);
    return tkui_text_hit_caret(&view, x, result);
}

/**
 * @brief Selects the actual visual area of the grapheme instead of the nearest cart.
 * @param layout Borrowing string; not NULL.
 * @param x The physical x of the string, allowed outside it.
 * @param first Mandatory start output, separate from last; saved on error.
 * @param last Mandatory end output; saved on error.
 * @return OK or ARGUMENT; empty string returns 0,0, no allocations.
 */
tkui_text_status tkui_text_hit_grapheme_range(const tkui_text_layout *layout,
                                              int x,
                                              size_t *first,
                                              size_t *last)
{
    size_t index, chosen = 0;
    int64_t position = (int64_t)x * 64, best = INT64_MAX;
    if (!layout || !first || !last || first == last)
    {
        return TKUI_TEXT_ARGUMENT;
    }
    if (!layout->selection_span_count)
    {
        *first = 0;
        *last = 0;
        return TKUI_TEXT_OK;
    }
    for (index = 0; index < layout->selection_span_count; ++index)
    {
        const text_selection_span *span = &layout->selection_spans[index];
        int64_t distance;
        if (span->left == span->right)
        {
            continue;
        }
        if (position >= span->left && position < span->right)
        {
            chosen = index;
            break;
        }
        distance = position < span->left ? span->left - position : position - span->right;
        if (distance < best)
        {
            best = distance;
            chosen = index;
        }
    }
    *first = layout->selection_spans[chosen].first;
    *last = layout->selection_spans[chosen].last;
    return TKUI_TEXT_OK;
}

/**
 * @brief Moves the visual cart along the global boundaries of the graph.
 * @param layout Borrowed layout; not NULL.
 * @param caret Borrowing current position; not NULL.
 * @param direction -1 or +1.
 * @param result A mandatory output that allows a caret match.
 * @return OK or ARGUMENT; zero advances are skipped by the general algorithm.
 */
tkui_text_status tkui_text_move_grapheme(const tkui_text_layout *layout,
                                         const tkui_text_caret *caret,
                                         int direction,
                                         tkui_text_caret *result)
{
    tkui_text_layout view;
    if (!layout)
    {
        return TKUI_TEXT_ARGUMENT;
    }
    text_grapheme_view(layout, &view);
    return tkui_text_move_caret(&view, caret, direction, result);
}

/**
 * @brief Converts the continuous area advance to a covering integer rectangle.
 * @param layout Borrowed layout with predefined metrics; not NULL.
 * @param left Left coordinate in 1/64 pixels.
 * @param right Right coordinate in 1/64 pixels, strictly more left.
 * @param rectangle Mandatory geometry output.
 * @return Returns nothing; rounds out to avoid losing edge pixels.
 */
static void text_selection_rectangle(const tkui_text_layout *layout,
                                     int64_t left,
                                     int64_t right,
                                     tkui_text_rect *rectangle)
{
    rectangle->x = text_floor(left);
    rectangle->y = 0;
    rectangle->width = -text_floor(-right) - rectangle->x;
    rectangle->height = layout->metrics.height;
}

/**
 * @brief Combines selected grapheme in visual order without allocating memory.
 * @param layout Borrowed layout with sorted spans; not NULL.
 * @param first A smaller byte allocation limit.
 * @param last Large byte allocation limit.
 * @param rectangles Output of sufficient capacity or NULL for counting.
 * @return The number of non-empty merged regions.
 */
static size_t text_collect_selection(const tkui_text_layout *layout,
                                     size_t first,
                                     size_t last,
                                     tkui_text_rect *rectangles)
{
    size_t index, count = 0;
    int active = 0;
    int64_t left = 0, right = 0;
    for (index = 0; index < layout->selection_span_count; ++index)
    {
        const text_selection_span *span = &layout->selection_spans[index];
        if (span->first < first || span->last > last || span->right <= span->left)
        {
            continue;
        }
        if (active && span->left <= right)
        {
            right = span->right > right ? span->right : right;
        }
        else
        {
            if (active)
            {
                if (rectangles)
                {
                    text_selection_rectangle(layout, left, right, &rectangles[count]);
                }
                ++count;
            }
            left = span->left;
            right = span->right;
            active = 1;
        }
    }
    if (active)
    {
        if (rectangles)
        {
            text_selection_rectangle(layout, left, right, &rectangles[count]);
        }
        ++count;
    }
    return count;
}

/**
 * @brief Produces an atomic snapshot of the visual areas of the logical selection.
 * @param layout Borrowed current layout; not NULL.
 * @param anchor The byte boundary of the grapheme.
 * @param caret Byte boundary of grapheme; ends are arbitrarily arranged.
 * @param rectangles The output array or NULL for counting.
 * @param capacity The number of available rectangles in the output.
 * @param required Mandatory output of quantity; saved in case of error.
 * @return OK or ARGUMENT; short buffer is not changed, no allocations.
 */
tkui_text_status tkui_text_selection_rects(const tkui_text_layout *layout,
                                           size_t anchor,
                                           size_t caret,
                                           tkui_text_rect *rectangles,
                                           size_t capacity,
                                           size_t *required)
{
    size_t first_index, last_index, count;
    if (!layout || !required)
    {
        return TKUI_TEXT_ARGUMENT;
    }
    first_index = text_grapheme_lower_bound(layout, anchor);
    last_index = text_grapheme_lower_bound(layout, caret);
    if (first_index >= layout->grapheme_count || last_index >= layout->grapheme_count ||
        layout->graphemes[first_index] != anchor || layout->graphemes[last_index] != caret)
    {
        return TKUI_TEXT_ARGUMENT;
    }
    if (anchor > caret)
    {
        size_t temporary = anchor;
        anchor = caret;
        caret = temporary;
    }
    if (anchor == caret)
    {
        /* A single border check should not scan all spans when validating a word map. */
        *required = 0;
        return TKUI_TEXT_OK;
    }
    count = text_collect_selection(layout, anchor, caret, NULL);
    if (rectangles && capacity >= count)
    {
        text_collect_selection(layout, anchor, caret, rectangles);
    }
    *required = count;
    return TKUI_TEXT_OK;
}

/**
 * @brief Draws opaque highlights of visual spans without time arrays.
 * @param layout Borrowed layout; not NULL.
 * @param surface Borrowed variable framebuffer from dirty clip; not NULL.
 * @param placement Borrowed origin and clip elements; not NULL.
 * @param first The byte boundary of the grapheme.
 * @param last Second boundary; the order is arbitrary.
 * @param thickness Thickness from 1 to 32767 physical pixels.
 * @param rgb The allowed RGB color of the line; alpha is taken from surface.
 * @return OK or ARGUMENT without pixel change; empty range is allowed.
 */
tkui_text_status tkui_text_draw_underline(const tkui_text_layout *layout,
                                          tkui_raster_surface *surface,
                                          const tkui_text_placement *placement,
                                          size_t first,
                                          size_t last,
                                          int thickness,
                                          uint32_t rgb)
{
    tkui_core_rect frame;
    tkui_raster_surface clipped;
    size_t count, index;
    int64_t top, bottom, limit;
    if (!placement || placement->clip.right < placement->clip.left ||
        placement->clip.bottom < placement->clip.top || thickness < 1 || thickness > 32767 ||
        !tkui_raster_internal_surface_clip(surface, &frame) ||
        tkui_text_selection_rects(layout, first, last, NULL, 0, &count) != TKUI_TEXT_OK)
    {
        return TKUI_TEXT_ARGUMENT;
    }
    if (first > last)
    {
        size_t temporary = first;
        first = last;
        last = temporary;
    }
    /* The position depends on the line and component, but never on the dirty clip of the current frame. */
    limit = (int64_t)placement->y + layout->metrics.height;
    limit = limit < placement->clip.bottom ? limit : placement->clip.bottom;
    top = (int64_t)placement->y + layout->metrics.baseline_y + 1;
    top = top < limit - thickness ? top : limit - thickness;
    top = top > placement->clip.top ? top : placement->clip.top;
    bottom = top + thickness;
    bottom = bottom < limit ? bottom : limit;
    top = top > frame.top ? top : frame.top;
    bottom = bottom < frame.bottom ? bottom : frame.bottom;
    if (!count || bottom <= top)
    {
        return TKUI_TEXT_OK;
    }
    clipped = *surface;
    clipped.clip.top = (int32_t)top;
    clipped.clip.bottom = (int32_t)bottom;
    for (index = 0; index < layout->selection_span_count; ++index)
    {
        const text_selection_span *span = &layout->selection_spans[index];
        int64_t left, right;
        if (span->first < first || span->last > last || span->right <= span->left)
        {
            continue;
        }
        left = (int64_t)placement->x + text_floor(span->left);
        right = (int64_t)placement->x - text_floor(-span->right);
        left = left > placement->clip.left ? left : placement->clip.left;
        right = right < placement->clip.right ? right : placement->clip.right;
        left = left > frame.left ? left : frame.left;
        right = right < frame.right ? right : frame.right;
        if (right > left)
        {
            /* Re-fill of intersecting spans is ineffective for RGB/alpha surfaces. */
            clipped.clip.left = (int32_t)left;
            clipped.clip.right = (int32_t)right;
            tkui_raster_fill(&clipped, rgb);
        }
    }
    return TKUI_TEXT_OK;
}

/**
 * @brief Finds the index of the boundary side, keeping a fallback for the beginning and end of the string.
 * @param layout Borrowed layout or NULL.
 * @param caret The borrowed byte boundary and side is either NULL.
 * @return Index of the appropriate stop or SIZE_MAX if the position is incorrect.
 */
static size_t text_caret_index(const tkui_text_layout *layout, const tkui_text_caret *caret)
{
    size_t index, fallback = SIZE_MAX;
    if (!layout || !caret ||
        (caret->affinity != TKUI_TEXT_UPSTREAM && caret->affinity != TKUI_TEXT_DOWNSTREAM))
    {
        return SIZE_MAX;
    }
    for (index = 0; index < layout->stop_count; ++index)
    {
        if (layout->stops[index].byte_offset == caret->byte_offset)
        {
            if (layout->stops[index].affinity == caret->affinity)
            {
                return index;
            }
            if (fallback == SIZE_MAX)
            {
                fallback = index;
            }
        }
    }
    return fallback;
}

/**
 * @brief Returns the coordinate of the explicitly selected side of a bidi-boundary.
 * @param layout Borrowed layout; not NULL.
 * @param caret Borrowed byte_offset and affinity; not NULL.
 * @param x Required physical pixel output; saved if error.
 * @return OK or ARGUMENT for missing border or wrong side.
 */
tkui_text_status tkui_text_caret_geometry(const tkui_text_layout *layout,
                                          const tkui_text_caret *caret,
                                          int *x)
{
    size_t index = text_caret_index(layout, caret);
    if (index == SIZE_MAX || !x)
    {
        return TKUI_TEXT_ARGUMENT;
    }
    *x = text_floor(layout->stops[index].x + 32);
    return TKUI_TEXT_OK;
}

/**
 * @brief Selects the nearest stop with its logical side in the common geometry.
 * @param layout Borrowed layout; not NULL.
 * @param x The physical horizontal coordinate relative to the bounds.
 * @param result Mandatory exit of position; saved in case of error.
 * @return OK or ARGUMENT; the same distance preserves the first visual stop.
 */
tkui_text_status tkui_text_hit_caret(const tkui_text_layout *layout, int x, tkui_text_caret *result)
{
    size_t index, chosen = 0;
    int64_t best = INT64_MAX;
    if (!layout || !result || !layout->stop_count)
    {
        return TKUI_TEXT_ARGUMENT;
    }
    for (index = 0; index < layout->stop_count; ++index)
    {
        int64_t distance = (int64_t)x * 64 - layout->stops[index].x;
        distance = distance < 0 ? -distance : distance;
        if (distance < best)
        {
            best = distance;
            chosen = index;
        }
    }
    result->byte_offset = layout->stops[chosen].byte_offset;
    result->affinity = layout->stops[chosen].affinity;
    return TKUI_TEXT_OK;
}

/**
 * @brief Finds the nearest next coordinate to the left or right without losing the bidi-side.
 * @param layout Borrowed layout; not NULL.
 * @param caret Borrowed current boundary; not NULL.
 * @param direction -1 or +1.
 * @param result Required output; may match caret.
 * @return OK or ARGUMENT; on the edge keeps the initial position.
 */
tkui_text_status tkui_text_move_caret(const tkui_text_layout *layout,
                                      const tkui_text_caret *caret,
                                      int direction,
                                      tkui_text_caret *result)
{
    size_t index, chosen = text_caret_index(layout, caret);
    int64_t best = INT64_MAX, origin;
    if (chosen == SIZE_MAX || !result || (direction != -1 && direction != 1))
    {
        return TKUI_TEXT_ARGUMENT;
    }
    origin = layout->stops[chosen].x;
    for (index = 0; index < layout->stop_count; ++index)
    {
        int64_t distance = (layout->stops[index].x - origin) * direction;
        if (distance > 0 && distance < best)
        {
            best = distance;
            chosen = index;
        }
    }
    if (best == INT64_MAX)
    {
        *result = *caret;
    }
    else
    {
        result->byte_offset = layout->stops[chosen].byte_offset;
        result->affinity = layout->stops[chosen].affinity;
    }
    return TKUI_TEXT_OK;
}

/**
 * @brief Filters ready visual graphem stops against the global source map.
 * @param layout Borrowing ready string; not NULL.
 * @param caret Borrowed local graphem cart; not NULL.
 * @param boundaries Owner-validated global rising map; not NULL.
 * @param count Number of map elements, not less than 1.
 * @param source_first The original beginning of the string; the addition with the local boundary is not overflown.
 * @param direction -1 left, +1 right.
 * @param result Requires local position output; allows alias, error saves output.
 * @return OK or ARGUMENT; one pass stops with binary map search, no allocations.
 */
tkui_text_status tkui_text_move_boundaries(const tkui_text_layout *layout,
                                           const tkui_text_caret *caret,
                                           const size_t *boundaries,
                                           size_t count,
                                           size_t source_first,
                                           int direction,
                                           tkui_text_caret *result)
{
    tkui_text_layout view;
    size_t origin_index, index, chosen = SIZE_MAX;
    int64_t origin, best = INT64_MAX;
    if (!layout || !caret || !boundaries || !count || !result ||
        (direction != -1 && direction != 1))
    {
        return TKUI_TEXT_ARGUMENT;
    }
    text_grapheme_view(layout, &view);
    origin_index = text_caret_index(&view, caret);
    if (origin_index == SIZE_MAX)
    {
        return TKUI_TEXT_ARGUMENT;
    }
    origin = view.stops[origin_index].x;
    for (index = 0; index < view.stop_count; ++index)
    {
        const text_stop *stop = &view.stops[index];
        int64_t distance = (stop->x - origin) * direction;
        size_t low = 0, end = count;
        size_t source_offset = source_first + stop->byte_offset;
        if (distance <= 0 || distance >= best)
        {
            continue;
        }
        while (low < end)
        {
            size_t middle = low + (end - low) / 2;
            if (boundaries[middle] < source_offset)
            {
                low = middle + 1;
            }
            else
            {
                end = middle;
            }
        }
        if (low < count && boundaries[low] == source_offset)
        {
            best = distance;
            chosen = index;
        }
    }
    if (chosen == SIZE_MAX)
    {
        *result = *caret;
    }
    else
    {
        result->byte_offset = view.stops[chosen].byte_offset;
        result->affinity = view.stops[chosen].affinity;
    }
    return TKUI_TEXT_OK;
}

/**
 * @brief Finds the nearest geometric boundary without re-measurement of the text.
 * @param layout Borrowed ready layout; not NULL.
 * @param x Horizontal coordinate relative to bounds in pixels.
 * @param byte_offset Required output in UTF-8 bytes; not changed on error.
 * @return OK or ARGUMENT; equality of distances preserves the first visual boundary.
 */
tkui_text_status tkui_text_hit_test(const tkui_text_layout *layout, int x, size_t *byte_offset)
{
    tkui_text_caret caret;
    tkui_text_status status;
    if (!byte_offset)
    {
        return TKUI_TEXT_ARGUMENT;
    }
    status = tkui_text_hit_caret(layout, x, &caret);
    if (status == TKUI_TEXT_OK)
    {
        *byte_offset = caret.byte_offset;
    }
    return status;
}

/**
 * @brief Returns the position of the allowable boundary in the same geometry as the drawing.
 * @param layout Borrowed layout; not NULL.
 * @param byte_offset The UTF-8 offset in bytes that coincides with the boundary of the formed cluster.
 * @param x The required output in physical pixels relative to the bounds.
 * @return OK or ARGUMENT if NULL or no boundary; output is saved on error.
 */
tkui_text_status tkui_text_caret_x(const tkui_text_layout *layout, size_t byte_offset, int *x)
{
    size_t index;
    if (!layout || !x)
    {
        return TKUI_TEXT_ARGUMENT;
    }
    for (index = 0; index < layout->stop_count; ++index)
    {
        if (layout->stops[index].byte_offset == byte_offset)
        {
            *x = text_floor(layout->stops[index].x + 32);
            return TKUI_TEXT_OK;
        }
    }
    return TKUI_TEXT_ARGUMENT;
}
