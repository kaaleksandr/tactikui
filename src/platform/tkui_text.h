/**
 * @file tkui_text.h
 * @brief Portable single-line layout, rasterization and position search of UTF-8 text.
 * @note FreeType, HarfBuzz and FriBidi are hidden behind opaque objects. One font is used in
 * sequence; the finished layouts are not dependent on its further lifetime.
 */
#ifndef TACTIK_TKUI_TEXT_H
#define TACTIK_TKUI_TEXT_H

#include <stddef.h>
#include <stdint.h>
#include <tactik/core/tkui_raster.h>

#ifdef __cplusplus
extern "C"
{
#endif

/** @brief A proprietary fixed-size font with a fallback string and an optional resolver. */
typedef struct tkui_text_font tkui_text_font;
/** @brief Independent snapshot of glyphs and cluster borders of a single formed row. */
typedef struct tkui_text_layout tkui_text_layout;

/** @brief Text preparation result; FORMAT includes an unsupported bitmap type of font. */
typedef enum tkui_text_status
{
    TKUI_TEXT_OK,
    TKUI_TEXT_ARGUMENT,
    TKUI_TEXT_MEMORY,
    TKUI_TEXT_IO,
    TKUI_TEXT_FORMAT,
    TKUI_TEXT_LIMIT
} tkui_text_status;

/**
 * @brief Manages the saving of custom glyph colors in future layouts.
 * @param font Main font to change; not NULL, out of layout/callback.
 * @param enabled 1 (default) preserves the color, 0 converts the colored glyph to an alpha mask.
 * @return OK or ARGUMENT; ready layouts are saved. For HC set 0 and disable view.
 * @note Applies to existing and new fallbacks. Color is taken from font palette 0; BGRA
 * supported, including COLR v0. COLR v1/SVG require a separate renderer.
 */
tkui_text_status tkui_text_font_set_color(tkui_text_font *font, int enabled);
/**
 * @brief Sets the decorations of future layouts; completed independent layouts retain the previous design.
 * @param font The main font to be changed outside of shaping/resolver; not NULL.
 * @param underline Zero turns off underline, one turns on.
 * @param strikeout Zero turns off highlighting, one turns on.
 * @return OK without allocations or ARGUMENT; view/block is re-created by owner after change.
 * @note Positions/thickness are taken from the main face metrics; em-ratios are used for the bitmap.
 */
tkui_text_status tkui_text_font_set_decorations(tkui_text_font *font, int underline, int strikeout);

/**
 * @brief Finds a file for a whole grapheme without the engine's dependency on the system directory.
 * @param context Borrowing context of the installed resolver; NULL is allowed.
 * @param codepoints Borrowing visible Unicode scalars grapheme, from 1 to 64.
 * @param count Number of codepoints; default-ignorable already excluded.
 * @param path Required UTF-8 output of the path; NULL means no matching file. The path is valid
 * until the next resolver call or its context is destroyed.
 * @param face_index Required face index output 0..65535 with non-zero path.
 * @return OK (including missing file) or error interrupting layout.
 * @note Re-entry into the layout and changing the font from the callback are forbidden.
 */
typedef tkui_text_status (*tkui_text_font_resolver)(
    void *context, const uint32_t *codepoints, size_t count, const char **path, int *face_index);

/**
 * @brief Releases the context resolver accepted by the font.
 * @param context The passed context, including NULL; is no longer used by the font.
 * @return Returns nothing; reuse/modification of the font is prohibited.
 */
typedef void (*tkui_text_font_resolver_destroy)(void *context);

/**
 * @brief Sets optional selection of new fallbacks for integer graphs.
 * @param font Main font to change; not NULL, out of layout/callback.
 * @param resolver Callback or NULL for disconnect; already loaded fallbacks are preserved.
 * @param context Context; ownership is accepted only with OK and non-zero destroy. The previous
 * owner context cannot be passed on when reinstalling.
 * @param destroy Release context when replacing/destroying font; NULL leaves ownership outside.
 * @return OK or ARGUMENT; on error the previous resolver/context is not changed.
 * @note Up to 64 requests per layout and 64 visible scalars per grapheme; above this limit the
 * previous best coverage is maintained. Up to 16 fallback/64 MiB of string. Incomplete, missing
 * or unsupported file is not added; MEMORY interrupts the layout. The directory does not
 * guarantee FreeType support. Completed layouts are saved after resolver replacement.
 */
tkui_text_status tkui_text_font_set_resolver(tkui_text_font *font,
                                             tkui_text_font_resolver resolver,
                                             void *context,
                                             tkui_text_font_resolver_destroy destroy);

/**
 * @brief Forms an LTR mask U+25CF one per grapheme, without passing the source text shaping.
 * @param font Borrowed font with fallback string; not NULL.
 * @param text Borrowing single-line UTF-8 with zero up to 65536 bytes; not NULL.
 * @param result Required output pointer. Receives an owned object on success or NULL on error.
 * @return OK or format/limit/memory error; the cart and selection use the source byte
 * boundaries of the graph. The direction and width of the source characters do not affect the
 * mask.
 * @note The layout does not store the source bytes; it is a drawing mask, not a model memory encryption.
 */
tkui_text_status tkui_text_layout_create_password(tkui_text_font *font,
                                                  const char *text,
                                                  tkui_text_layout **result);

/** @brief The basic direction of the paragraph; AUTO is defined by strong characters. */
typedef enum tkui_text_direction
{
    TKUI_TEXT_AUTO,
    TKUI_TEXT_LTR,
    TKUI_TEXT_RTL
} tkui_text_direction;

/** @brief A rectangle of physical pixels; dimensions are non-negative. */
typedef struct tkui_text_rect
{
    int x, y, width, height;
} tkui_text_rect;

/** @brief Logical boundary side: the end of the previous cluster or the beginning of the next cluster. */
typedef enum tkui_text_affinity
{
    TKUI_TEXT_UPSTREAM,
    TKUI_TEXT_DOWNSTREAM
} tkui_text_affinity;

/** @brief Byte boundary and its side if bidi is ambiguous; the boundary type is specified by the function. */
typedef struct tkui_text_caret
{
    size_t byte_offset;
    tkui_text_affinity affinity;
} tkui_text_caret;

/**
 * @brief Reads the geometry of the cart with the explicit side of the logical boundary.
 * @param layout Borrowed layout; not NULL.
 * @param caret Borrowing shaping cluster boundary and UPSTREAM/DOWNSTREAM; not NULL.
 * @param x Requires physical pixels to be output relative to bounds; saved if error.
 * @return OK or ARGUMENT. The existing side is used at the start/end if the other is not available.
 * @note These are the boundaries of the shaping clusters; navigation within the ligature requires a separate graph geometry.
 */
tkui_text_status tkui_text_caret_geometry(const tkui_text_layout *layout,
                                          const tkui_text_caret *caret,
                                          int *x);

/**
 * @brief Finds the nearest visual boundary while preserving its bidi-side.
 * @param layout Borrowed layout; not NULL.
 * @param x The horizontal coordinate in physical pixels relative to the bounds.
 * @param result Mandatory exit of position; saved in case of error.
 * @return OK or ARGUMENT; the first visual boundary at equal distance is selected.
 */
tkui_text_status tkui_text_hit_caret(const tkui_text_layout *layout,
                                     int x,
                                     tkui_text_caret *result);

/**
 * @brief Moves the cart to the next different visual coordinate.
 * @param layout Borrowed layout; not NULL.
 * @param caret Borrowed active boundary of shaping cluster; not NULL.
 * @param direction -1 for left-handed movement, +1 for right-handed movement.
 * @param result Required output; can be a caret, saved if error.
 * @return OK or ARGUMENT. On the visual edge the position is retained; zero advances are skipped.
 */
tkui_text_status tkui_text_move_caret(const tkui_text_layout *layout,
                                      const tkui_text_caret *caret,
                                      int direction,
                                      tkui_text_caret *result);

/**
 * @brief Reads the geometry of the Unicode 17.0 grapheme boundary, including the position inside the ligature.
 * @param layout Borrowed layout; not NULL.
 * @param caret Borrowing boundary of grapheme from UPSTREAM/DOWNSTREAM; not NULL.
 * @param x Requires physical pixels to be output relative to bounds; saved if error.
 * @return OK or ARGUMENT; within combining/ZWJ-graph position is rejected.
 * @note For single-glyph ligatures, correct GDEF carets are used with GPOS x_offset; in the
 * absence/discordance of data, shaped advance is divided equally between the grapheme.
 */
tkui_text_status tkui_text_grapheme_geometry(const tkui_text_layout *layout,
                                             const tkui_text_caret *caret,
                                             int *x);
/**
 * @brief Finds the nearest visual boundary of a grapheme without separating emoji and combining marks.
 * @param layout Borrowed layout; not NULL.
 * @param x The horizontal coordinate in physical pixels relative to the bounds.
 * @param result Mandatory output of byte boundary and side; saved on error.
 * @return OK or ARGUMENT; if the distance is equal, the first saved boundary is selected.
 */
tkui_text_status tkui_text_hit_grapheme(const tkui_text_layout *layout,
                                        int x,
                                        tkui_text_caret *result);
/**
 * @brief Finds the source grapheme under x by visual advance regions, including part of the ligature.
 * @param layout Borrowing ready string; not NULL.
 * @param x Physical x relative to the string; the nearest area is selected out of advance.
 * @param first Required output of the beginning UTF-8 grapheme, separate from the last.
 * @param last Mandatory output of the UTF-8 end of the grapheme; both outputs are saved on error.
 * @return OK or ARGUMENT; empty string returns 0,0. Zero advance does not displace visible
 * areas; on the common border the area to the right is selected. This is an advance hit, not an
 * ink bitmap hit.
 */
tkui_text_status tkui_text_hit_grapheme_range(const tkui_text_layout *layout,
                                              int x,
                                              size_t *first,
                                              size_t *last);
/**
 * @brief Moves the cart between different visual coordinates of the graph.
 * @param layout Borrowed layout; not NULL.
 * @param caret Borrowing boundary of a grapheme with a bidi-side; not NULL.
 * @param direction -1 for left-handed movement, +1 for right-handed movement.
 * @param result Required output; can be a caret, saved if error.
 * @return OK or ARGUMENT; on the visual edge the position is retained.
 */
tkui_text_status tkui_text_move_grapheme(const tkui_text_layout *layout,
                                         const tkui_text_caret *caret,
                                         int direction,
                                         tkui_text_caret *result);

/**
 * @brief Returns the visual rectangles of the logical selection, including bidi breaks.
 * @param layout Borrowed layout; not NULL, function does not allocate memory.
 * @param anchor The byte boundary of the grapheme of the fixed end of the selection.
 * @param caret Byte limit of floating-end grapheme; reverse order is allowed.
 * @param rectangles Borrowed output of rectangles or NULL for quantity queries. Coordinates
 * relative to bounds; height equals metrics.height, indents are added by the owner.
 * @param capacity Output capacity in rectangles; if shortage, the output is preserved in its entirety.
 * @param required Mandatory output of the required quantity; saved in case of error.
 * @return OK or ARGUMENT for invalid borders/output. Empty selection returns 0 areas.
 * @note Areas are sorted from left to right, touching/overlapping are merged; zero advances do
 * not create areas, grapheme inside ligatures use common caret advance.
 */
tkui_text_status tkui_text_selection_rects(const tkui_text_layout *layout,
                                           size_t anchor,
                                           size_t caret,
                                           tkui_text_rect *rectangles,
                                           size_t capacity,
                                           size_t *required);

/** @brief Dimensions in physical pixels; bounds/ink takes into account glyphs and included decorations. */
typedef struct tkui_text_metrics
{
    int width, height;
    int baseline_x,
        baseline_y; /**< Start of the line within the bounds, with the left overlay taken into account. */
    int advance; /**< Rounded up pen movement across the entire line. */
    int ink_x, ink_y, ink_width, ink_height;
    size_t glyph_count;
    size_t missing_glyphs; /**< .notdef glyphs left after applying a fallback chain. */
} tkui_text_metrics;

/** @brief Horizontal alignment of the finished line within the indentation of the element. */
typedef enum tkui_text_alignment
{
    TKUI_TEXT_ALIGN_LEFT,
    TKUI_TEXT_ALIGN_CENTER,
    TKUI_TEXT_ALIGN_RIGHT
} tkui_text_alignment;

/** @brief Position of the full bounds of the line and clip; coordinates in physical pixels of the window. */
typedef struct tkui_text_placement
{
    int x, y;
    tkui_core_rect clip;
} tkui_text_placement;

/**
 * @brief Spaces a single line by real metrics without changing the font size.
 * @param layout Borrowed layout; not NULL.
 * @param bounds The complete ordered boundaries of the element; not NULL, empty is allowed.
 * @param padding_x Non-negative symmetric offset in physical pixels.
 * @param padding_y Non-negative vertical indentation; decreases to accommodate glyphs.
 * @param alignment LEFT, CENTER or RIGHT; the text is centered vertically.
 * @param result Mandatory exit; on error, retains, ownership is not transferred.
 * @return OK, ARGUMENT if incorrect input or LIMIT if origin is not int.
 * @note A string that is too high is cut off by the element borders; the colon is not added.
 */
tkui_text_status tkui_text_place_line(const tkui_text_layout *layout,
                                      const tkui_core_rect *bounds,
                                      int padding_x,
                                      int padding_y,
                                      tkui_text_alignment alignment,
                                      tkui_text_placement *result);

/**
 * @brief Draws a line on the ready geometry with the intersection of the clip element and the surface.
 * @param layout Borrowing layout used for placement; not NULL.
 * @param surface Borrowed variable framebuffer; not NULL.
 * @param placement Borrowing geometry tkui_text_place_line; not NULL.
 * @param rgb The text color is RGB; the older byte is set by the surface.
 * @return OK, including an empty clip, or ARGUMENT without writing if input is incorrect.
 */
tkui_text_status tkui_text_draw_placed(const tkui_text_layout *layout,
                                       tkui_raster_surface *surface,
                                       const tkui_text_placement *placement,
                                       uint32_t rgb);

/**
 * @brief Emphasizes the graphem range, keeping bidi and clip breaks without allocations.
 * @param layout Borrowed layout; not NULL.
 * @param surface Borrowed modifiable surface from dirty clip; not NULL.
 * @param placement Borrowed origin and ordered clip of the element; not NULL.
 * @param first Byte boundary of grapheme; ends are arbitrarily arranged.
 * @param last The second byte boundary of the grapheme; equality results in an empty graph.
 * @param thickness Thickness from 1 to 32767 physical pixels; limited by clip height.
 * @param rgb The RGB color resolved by the theme; the senior byte is set by the surface.
 * @return OK or ARGUMENT without writing; the line below baseline is limited by the height of the row.
 */
tkui_text_status tkui_text_draw_underline(const tkui_text_layout *layout,
                                          tkui_raster_surface *surface,
                                          const tkui_text_placement *placement,
                                          size_t first,
                                          size_t last,
                                          int thickness,
                                          uint32_t rgb);

/**
 * @brief Loads a single font file, saving its bytes until the font is destroyed.
 * @param path Borrowed UTF-8 path with zero before return; not NULL, including Windows outside ASCII.
 * @param pixel_size The height of em in physical pixels from 1 to 512.
 * @param result Required output pointer. Receives an owned object on success or NULL on error.
 * @return OK or error code; files larger than 32 MiB are rejected with LIMIT.
 * @note The face 0 is selected from the Unicode charmap; fallbacks are added explicitly or via
 * the resolver. The system resolver is connected separately. Color BGRA/COLR v0 is supported.
 * For bitmap-only, the nearest strike is selected, and the larger one if equal; its pixels,
 * metrics and advance are scaled to the requested em. The nearest filter preserves the original
 * pixels.
 */
tkui_text_status tkui_text_font_open(const char *path, int pixel_size, tkui_text_font **result);

/**
 * @brief Opens Unicode-face outline/bitmap, including TTF/OTF/TTC/BDF, without system search.
 * @param path Borrowed UTF-8 path with zero before return; not NULL.
 * @param face_index The face index of the collection is 0 to 65535; named variation instances are not encoded.
 * @param pixel_size Height em from 1 to 512 physical pixels.
 * @param result Mandatory owner output; NULL on error, source bytes belong to font.
 * @return OK or ARGUMENT, IO, FORMAT, MEMORY, LIMIT. Missing person gives FORMAT; numeric index
 * outside the allowed range is ARGUMENT. Maximum 32 MiB of source bytes.
 */
tkui_text_status tkui_text_font_open_face(const char *path,
                                          int face_index,
                                          int pixel_size,
                                          tkui_text_font **result);

/**
 * @brief Adds a custom fallback font of the same em-size to an explicit UTF-8 path.
 * @param font The primary font to change; not NULL, used in sequence.
 * @param path Borrowed UTF-8 path with zero before return; not NULL, face 0.
 * @return OK or ARGUMENT, IO, FORMAT, MEMORY, LIMIT; error saves the chain. Maximum 16 fallback
 * files and 64 MiB of source data of the entire chain, before file allocation.
 * @note One font is selected for each Unicode coverage grapheme. The ready layouts are not
 * changed; system selection is connected separately via resolver.
 */
tkui_text_status tkui_text_font_add_fallback(tkui_text_font *font, const char *path);

/**
 * @brief Atomarly adds the specified face of the collection to an explicit fallback chain.
 * @param font The primary font to change; not NULL, used in sequence.
 * @param path Borrowed UTF-8 path with zero before return; not NULL.
 * @param face_index Index from 0 to 65535, without named variation instance.
 * @return OK or ARGUMENT, IO, FORMAT, MEMORY, LIMIT; error saves string/budget. Maximum 16
 * fallback faces and 64 MiB of actual retained source data of the entire chain; reopening
 * different faces of the same file is counted as separate byte ownership.
 */
tkui_text_status tkui_text_font_add_fallback_face(tkui_text_font *font,
                                                  const char *path,
                                                  int face_index);

/**
 * @brief Releases the font and its source bytes; the finished layouts are saved.
 * @param font The font to pass is either NULL.
 * @return Returns nothing; further use of the font is prohibited.
 */
void tkui_text_font_destroy(tkui_text_font *font);

/**
 * @brief Forms and rasterizes a single line with mixed directions and scripts.
 * @param font Borrowed current font; not NULL, used in sequence.
 * @param text The content to be copied is UTF-8 with zero; not NULL, up to 65536 bytes non-zero.
 * @param direction AUTO, LTR or RTL for the base paragraph direction.
 * @param result Required possessive output; NULL on error.
 * @return OK or error code; CR, LF, TAB and line separators are rejected.
 * @note The original caret functions work with HarfBuzz clusters; the grapheme functions use
 * separate Unicode 17.0 borders. Affinity is available in both versions; there is no string
 * wrapping and no automatic font search.
 */
tkui_text_status tkui_text_layout_create(tkui_text_font *font,
                                         const char *text,
                                         tkui_text_direction direction,
                                         tkui_text_layout **result);

/**
 * @brief Forms a placeholder graphem prefix with U+2026 for caption/placeholder.
 * @param font Borrowed font; not NULL.
 * @param text Borrowing single-line UTF-8 with zero up to 65536 bytes; not NULL.
 * @param direction AUTO, LTR or RTL; when cropping, the base direction of the original is retained.
 * @param maximum_width The non-negative available width in physical pixels.
 * @param result Required output pointer. Receives an owned object on success or NULL on error.
 * @param truncated Required output 0 for whole string, 1 for truncation; saved on error.
 * @return If even U+2026 is not fitted, an empty layout is returned. The search is limited by
 * the logarithmic number of shaping; the maximum prefix for non-monotonic ligature metrics is
 * not guaranteed, the total width is limited.
 * @note The indexes refer to the displayed string with the synthetic U+2026, not to the editable model.
 */
tkui_text_status tkui_text_layout_create_ellipsized(tkui_text_font *font,
                                                    const char *text,
                                                    tkui_text_direction direction,
                                                    int maximum_width,
                                                    tkui_text_layout **result,
                                                    int *truncated);

/**
 * @brief Releases independent bitmap glyphs and cluster string boundaries.
 * @param layout The passed layout is either NULL.
 * @return Returns nothing; the source font is not affected.
 */
void tkui_text_layout_destroy(tkui_text_layout *layout);

/**
 * @brief Reads real metrics of the entire drawing, including top and bottom throws.
 * @param layout Borrowed current layout; not NULL.
 * @param metrics Mandatory output; not changed on error.
 * @return OK or ARGUMENT if NULL.
 */
tkui_text_status tkui_text_layout_metrics(const tkui_text_layout *layout,
                                          tkui_text_metrics *metrics);

/**
 * @brief Blend ready-made masks and colored glyphs with opaque framebuffer 0xFFRRGGBB.
 * @param layout Borrowed current layout; not NULL.
 * @param pixels Borrowed top-down variable buffer; not NULL, contains height strings.
 * @param width Positive framebuffer width in physical pixels.
 * @param height Positive framebuffer height in physical pixels.
 * @param stride_pixels The string pitch in uint32_t; not less than width.
 * @param x The position of the left bounds, including the protrusions, relative to the framebuffer.
 * @param y The position of the upper bounds relative to the framebuffer.
 * @param rgb Mask color 0xRRGGBB; colored glyphs retain their own palette.
 * @param clip Additional clip in pixels framebuffer or NULL for the entire surface.
 * @return OK, including an empty visible area, or ARGUMENT if the buffer/clip is incorrect.
 */
tkui_text_status tkui_text_draw(const tkui_text_layout *layout,
                                uint32_t *pixels,
                                int width,
                                int height,
                                size_t stride_pixels,
                                int x,
                                int y,
                                uint32_t rgb,
                                const tkui_text_rect *clip);

/**
 * @brief Draws the finished string on the common surface of the CPU renderer with its alpha and clip.
 * @param layout Borrowed current layout; not NULL, font may already be destroyed.
 * @param surface Borrowed modifiable surface; not NULL, raster contract is in effect.
 * @param x The left border bounds in physical pixels relative to the surface.
 * @param y The upper limit bounds in physical pixels relative to the surface.
 * @param rgb Mask color 0xRRGGBB; colored glyphs preserve palette, alpha sets surface.
 * @return OK, including empty clip, or ARGUMENT without writing if wrong surface.
 */
tkui_text_status tkui_text_draw_surface(
    const tkui_text_layout *layout, tkui_raster_surface *surface, int x, int y, uint32_t rgb);

/**
 * @brief Finds the nearest visual boundary of the formed cluster.
 * @param layout Borrowed current layout; not NULL.
 * @param x The horizontal coordinate in pixels relative to the left bounds.
 * @param byte_offset Required output: UTF-8 offset in bytes, from 0 to the length of the string.
 * @return OK or ARGUMENT; the first visual boundary at equal distance is selected.
 */
tkui_text_status tkui_text_hit_test(const tkui_text_layout *layout, int x, size_t *byte_offset);

/**
 * @brief Finds the visual coordinate of an existing UTF-8 cluster boundary.
 * @param layout Borrowed current layout; not NULL.
 * @param byte_offset UTF-8 offset in bytes; boundaries within the cluster are rejected.
 * @param x Mandatory output in pixels relative to bounds; not changed on error.
 * @return OK or ARGUMENT; in bidi ambiguity, the first visual boundary is selected.
 */
tkui_text_status tkui_text_caret_x(const tkui_text_layout *layout, size_t byte_offset, int *x);

#ifdef __cplusplus
}
#endif
#endif
