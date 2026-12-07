/** @file tkui_text_block.h @brief A multiline UTF-8 block with common geometry, clip and cart. */
#ifndef TACTIK_PLATFORM_TKUI_TEXT_BLOCK_H
#define TACTIK_PLATFORM_TKUI_TEXT_BLOCK_H
#include "tkui_text.h"
#ifdef __cplusplus
extern "C"
{
#endif
/** @brief Owning an independent set of strings; the source text/font can be destroyed. */
typedef struct tkui_text_block tkui_text_block;

/** @brief The size of the bounds in pixels; width takes into account the wrap clip, blank text contains one line. */
typedef struct tkui_text_block_metrics
{
    int width, height;
    size_t line_count, byte_length;
} tkui_text_block_metrics;

/**
 * @brief A string with the original borders without hard break and frame alignment within the
 * full layout. Without removing the final SP content_left=0, content_width=metrics.width.
 */
typedef struct tkui_text_block_line
{
    size_t first, last, next;
    int left, top;
    tkui_text_metrics metrics;
    int content_left, content_width; /**< Bounds for alignment without final SP in Unicode wrap. */
} tkui_text_block_line;

/** @brief Line number and graphem carriage with global source UTF-8 offset. */
typedef struct tkui_text_block_caret
{
    size_t line;
    tkui_text_caret caret;
} tkui_text_block_caret;

/** @brief Physical arrows and line edges; Home/End means left/right visible edge. */
typedef enum tkui_text_block_motion
{
    TKUI_TEXT_BLOCK_LEFT,
    TKUI_TEXT_BLOCK_RIGHT,
    TKUI_TEXT_BLOCK_UP,
    TKUI_TEXT_BLOCK_DOWN,
    TKUI_TEXT_BLOCK_HOME,
    TKUI_TEXT_BLOCK_END
} tkui_text_block_motion;

/**
 * @brief Finds the string of the global graphem boundary without changing the block.
 * @param block Borrowed block; not NULL.
 * @param caret Global source boundary and side; not NULL, not allowed within hard break. On the
 * common soft boundary UPSTREAM selects the previous string, DOWNSTREAM the next.
 * @param result Mandatory line/cart output; saved on error, allows alias.
 * @return OK or ARGUMENT; no allocations.
 */
tkui_text_status tkui_text_block_locate(const tkui_text_block *block,
                                        const tkui_text_caret *caret,
                                        tkui_text_block_caret *result);
/**
 * @brief Moves the visual graphem cart within a line and between lines.
 * @param block Borrowed block; not NULL.
 * @param caret Current string and global boundary; not NULL.
 * @param motion LEFT/RIGHT/UP/DOWN/HOME/END; arrows do not separate grapheme.
 * @param preferred_x The physical x stored by the owner relative to the block for UP/DOWN;
 * other commands ignore the value. Outside bounds allowed.
 * @param result Required output, may be the same as caret; saved on error.
 * @return OK or ARGUMENT; the outer edge position is retained. LEFT/RIGHT on the edge of the
 * row moves to the opposite physical edge of the neighboring row on the base LTR/RTL. The row
 * number retains two different positions of the same soft-boundary; no allocations.
 */
tkui_text_status tkui_text_block_move(const tkui_text_block *block,
                                      const tkui_text_block_caret *caret,
                                      tkui_text_block_motion motion,
                                      int preferred_x,
                                      tkui_text_block_caret *result);
/**
 * @brief Moves the cart to the nearest visual border of the source word map across the lines.
 * @param block Borrowed block; not NULL.
 * @param caret The current global graphem cart with the row number; not NULL.
 * @param boundaries A global strictly incremental map of common word/grapheme boundaries; not
 * NULL, starts at 0 and ends at byte_length, all boundaries are outside the hard break.
 * @param count Number of map elements, not less than 1; blank text is represented by a single 0.
 * @param direction -1 left, +1 right physically; bidi/soft wrap are accounted for by the overall block.
 * @param result Required output, may be the same as caret; error saves output.
 * @return OK or ARGUMENT; outer edges are preserved. Spaces/punctuation are not omitted. No
 * allocations; map is checked before navigation, each visited line is scanned once.
 */
tkui_text_status tkui_text_block_move_words(const tkui_text_block *block,
                                            const tkui_text_block_caret *caret,
                                            const size_t *boundaries,
                                            size_t count,
                                            int direction,
                                            tkui_text_block_caret *result);

/**
 * @brief Forms independent strings on LF/CR/CRLF/VT/FF/NEL/U+2028/U+2029 without soft wrap.
 * @param font Borrowed font before return; not NULL, resolver allowed.
 * @param text Borrowed UTF-8 with zero up to 65536 bytes; not NULL, copied at build time.
 * @param direction AUTO/LTR/RTL; AUTO is allowed separately for each explicit string.
 * @param line_gap The additional space between the bounds of the lines, from 0 to 4096 physical pixels.
 * @param result Required possessive output, NULL on error.
 * @return OK or ARGUMENT/FORMAT/MEMORY/LIMIT/error resolver. Up to 4096 lines, 64 MiB bitmap
 * total and 64 million pixels per axis; line does not reduce font.
 * @note The empty line is kept after the final translation. Width translation is added separately.
 */
tkui_text_status tkui_text_block_create(tkui_text_font *font,
                                        const char *text,
                                        tkui_text_direction direction,
                                        int line_gap,
                                        tkui_text_block **result);
/**
 * @brief Adds soft wrap on whole grapheme with preserving the bidi-state of each paragraph.
 * @param font Borrowed font before return; not NULL.
 * @param text Borrowed UTF-8 with hard breaks, up to 65536 bytes; not NULL.
 * @param direction AUTO/LTR/RTL for each paragraph between hard breaks.
 * @param line_gap Additional line spacing from 0 to 4096 physical pixels.
 * @param maximum_width The allowed width is 0 to 64 million physical pixels.
 * @param result Required output pointer. Receives an owned object on success or NULL on error.
 * @return OK or text/memory/limit/resolver error; total block budgets are saved.
 * @note Break is allowed on any grapheme border; this is an explicit grapheme policy, not UAX
 * #14. At least one grapheme remains in the string even when width is short: font is not
 * reduced, drawing is limited by maximum_width, the geometry of the string/carret retains its
 * actual size. Soft break has next=last; the line number distinguishes two carrets on the
 * common border. Search checks for real shaping/bounds, but does not guarantee the longest
 * prefix for non-monotonic kerning. Word highlighting/preferred Unicode breaks are added
 * separately.
 */
tkui_text_status tkui_text_block_create_wrapped(tkui_text_font *font,
                                                const char *text,
                                                tkui_text_direction direction,
                                                int line_gap,
                                                int maximum_width,
                                                tkui_text_block **result);
/**
 * @brief Wraps paragraphs along the preferred UAX #14 Unicode 17.0 borders.
 * @param font Borrowed font before return; not NULL.
 * @param text Borrowed UTF-8 with zero up to 65536 bytes; not NULL.
 * @param direction AUTO/LTR/RTL for each source paragraph.
 * @param line_gap Additional line spacing from 0 to 4096 physical pixels.
 * @param maximum_width Width from 0 to 64 million physical pixels.
 * @param result Required possessive output, NULL on error.
 * @return OK or text/memory/limit/resolver error; budgets match graphem mode.
 * @note Preferred breaks intersect with the graphem map. If no suitable break is found, a
 * emergency graphem fit is applied, including non-interruptible sequences. End-single ASCII
 * spaces are retained on the previous line and do not limit the fit; their advance/source bytes
 * are retained, drawing is limited by maximum_width. Insertion of visible hyphens for SHY,
 * dictionaries and locale tailoring is excluded. The nearest next integer segment is also
 * checked for non-monotonic ligature widths; the search does not guarantee the globally longest
 * prefix for arbitrary kerning.
 */
tkui_text_status tkui_text_block_create_unicode_wrapped(tkui_text_font *font,
                                                        const char *text,
                                                        tkui_text_direction direction,
                                                        int line_gap,
                                                        int maximum_width,
                                                        tkui_text_block **result);
/**
 * @brief Releases all independent strings and the block array.
 * @param block The block to be passed is either NULL; no active calls.
 * @return Returns nothing; the source font/text is not affected.
 */
void tkui_text_block_destroy(tkui_text_block *block);
/**
 * @brief Copy full bounds and row count without memory allocation.
 * @param block Borrowed block; not NULL.
 * @param result Mandatory exit, saved in case of error.
 * @return OK or ARGUMENT if NULL.
 */
tkui_text_status tkui_text_block_measure(const tkui_text_block *block,
                                         tkui_text_block_metrics *result);
/**
 * @brief Reads the source boundary and geometry of the string.
 * @param block Borrowed block; not NULL.
 * @param index The line number from 0 to line_count-1.
 * @param result Required output, saved on error; next includes the entire translation of the string.
 * @return OK or ARGUMENT; for the last string next=last=byte_length.
 */
tkui_text_status tkui_text_block_get_line(const tkui_text_block *block,
                                          size_t index,
                                          tkui_text_block_line *result);
/**
 * @brief Aligns the finished lines in the specified area without changing the font/highlighting and without reflow.
 * @param block A modifiable block outside drawing/other calls; not NULL.
 * @param width The width of the area from 0 to 64 million physical pixels; becomes metrics.width/clip.
 * @param alignment LEFT/CENTER/RIGHT for each line. A string that is too wide may have a
 * negative left at CENTER/RIGHT and is truncated by the area, the font is not reduced.
 * @return OK or ARGUMENT; error saves all geometry. No allocations.
 * @note The origins, hit, cart and selection areas are changed in accordance; to re-wrap the
 * width, you need to re-create the wrapped block.
 */
tkui_text_status tkui_text_block_set_alignment(tkui_text_block *block,
                                               int width,
                                               tkui_text_alignment alignment);

/**
 * @brief Draws the block lines from top to bottom by the common renderer, preserving the clip surface.
 * @param block Borrowed block; not NULL.
 * @param surface Changeable active framebuffer; not NULL, alpha 0 or 0xff000000.
 * @param x The left border of the frame in physical pixels relative to the framebuffer.
 * @param y The upper limit of the frame in physical pixels relative to the framebuffer.
 * @param rgb RGB color masks; colored glyphs preserve the palette.
 * @return OK, including empty clip/invisible block; ARGUMENT if wrong surface.
 * @note The wrapped-block further limits the drawing to the given maximum_width.
 */
tkui_text_status tkui_text_block_draw(
    const tkui_text_block *block, tkui_raster_surface *surface, int x, int y, uint32_t rgb);
/**
 * @brief Finds the nearest string and visual graphem cart in the block coordinates.
 * @param block Borrowed block; not NULL.
 * @param x Horizontal coordinate in physical pixels, allowed outside the bounds.
 * @param y Vertical coordinate, allowed outside bounds; space selects the nearest string.
 * @param result Required output with global source byte_offset; saved on error.
 * @return OK or ARGUMENT; if the vertical distance is equal, the previous row is selected.
 */
tkui_text_status tkui_text_block_hit(const tkui_text_block *block,
                                     int x,
                                     int y,
                                     tkui_text_block_caret *result);
/**
 * @brief Finds the source grapheme under the pointer by the visual advance of the selected string.
 * @param block Borrowed block; not NULL.
 * @param x Physical x blocks, allowed outside bounds.
 * @param y The physical y block; the string is selected as in hit, including spaces.
 * @param first A mandatory output of the global start, separate from the last.
 * @param last Requires global end output; error preserves both outputs.
 * @return OK or ARGUMENT; empty string returns first=last=original beginning of the string, no allocations.
 */
tkui_text_status tkui_text_block_hit_range(
    const tkui_text_block *block, int x, int y, size_t *first, size_t *last);
/**
 * @brief Returns a graphem cart rectangle with one physical pixel width.
 * @param block Borrowed block; not NULL.
 * @param caret Borrowing line number and global graphem offset/page; not NULL. Offsets within
 * the translation of the string are not accepted; the end of the string contents is allowed.
 * @param result Mandatory output in the bounds coordinates of the block; saved on error.
 * @return OK or ARGUMENT if the string/border/side is incorrect.
 */
tkui_text_status tkui_text_block_caret_geometry(const tkui_text_block *block,
                                                const tkui_text_block_caret *caret,
                                                tkui_text_rect *result);
/**
 * @brief Returns the visual areas of logical selection through hard/soft strings.
 * @param block Borrowed block; not NULL, not changing, no allocations.
 * @param anchor The source UTF-8 grapheme boundary of the fixed end, outside the line separator.
 * @param caret The source UTF-8 grapheme boundary of the floating end; the order of the ends is arbitrary.
 * @param rectangles The output array or NULL to request the number of areas. Coordinates
 * relative to the block; ordering top down, inside the row from left to right, bidi breaks are
 * taken into account. Geometry preserves the actual size of the grapheme that is too wide;
 * drawing clips its owner.
 * @param capacity The array capacity in rectangles; the short buffer is preserved in its entirety.
 * @param required Mandatory output of quantity; saved if arguments are wrong.
 * @return OK or ARGUMENT; if insufficient returns OK and required without writing the array.
 * Empty range/selection only string translations do not create areas; byte range is kept for
 * owner copying even if the selection does not contain visible glyphs.
 */
tkui_text_status tkui_text_block_selection_rects(const tkui_text_block *block,
                                                 size_t anchor,
                                                 size_t caret,
                                                 tkui_text_rect *rectangles,
                                                 size_t capacity,
                                                 size_t *required);
#ifdef __cplusplus
}
#endif
#endif
