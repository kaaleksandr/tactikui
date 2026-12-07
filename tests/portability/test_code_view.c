/** @file test_code_view.c @brief Tests editor pixels, annotations, clipping and hit test. */
#include "../../src/platform/tkui_code_view.h"
#include "../../src/core/tkui_theme.h"
#include "../tkui_test_hooks.h"
#include <stdio.h>
#include <string.h>

/** @brief Violation counter; surfaces are fixed to not occupy the Windows x86 stack. */
static int failures;
static uint32_t full[360 * 180], partial[360 * 180];

/**
 * @brief Logs the failure of a single claim.
 * @param pass A non-zero value for a valid result.
 * @param name Expression for the log, not NULL.
 * @param line A string of source code.
 * @return Returns nothing; increases the number of errors.
 */
static void check(int pass, const char *name, int line)
{
    if (!pass)
    {
        ++failures;
        fprintf(stderr, "%d: %s\n", line, name);
    }
}

/** @brief Calculates the test condition once. */
#define CHECK(x) check(!!(x), #x, __LINE__)

/**
 * @brief Checks for full print of the letters of the user category when padding is high.
 * @param font Borrowed font with valid metrics, not NULL.
 * @return Returns nothing; stores the number of errors.
 */
static void test_compact(tkui_text_font *font)
{
    tkui_code_document *doc = NULL;
    tkui_code_view *v = NULL;
    tkui_theme theme;
    tkui_style style = { 0 };
    tkui_code_view_options o = { 0 };
    tkui_code_span span = { 0, strlen("Ágjf"), TKUI_CODE_TOKEN_CUSTOM_FIRST };
    tkui_code_token_style_entry token_style = {
        TKUI_CODE_TOKEN_CUSTOM_FIRST, TKUI_CODE_TOKEN_PLAIN, 0, { 0, 0, 0 }
    };
    tkui_raster_surface image = { full, 360, 180, 360, { 0, 0, 360, 180 }, 0xff000000u };
    tkui_core_rect tall, compact, right;
    int y, found = 0;
    CHECK(tkui_theme_resolve_preset(&theme, TKUI_THEME_BLUE, TKUI_THEME_MODE_LIGHT, 0) == TKUI_OK);
    CHECK(tkui_code_document_create("Ágjf", &doc) == TKUI_OK);
    CHECK(tkui_code_view_create(&v) == TKUI_OK);
    style.override_mask = TKUI_STYLE_PADDING | TKUI_STYLE_RADIUS;
    style.padding = 28;
    o.document = doc;
    o.spans = &span;
    o.span_count = 1;
    o.token_styles = &token_style;
    o.token_style_count = 1;
    o.fonts[0] = font;
    o.theme = &theme;
    o.style = &style;
    o.scale = 1;
    o.enabled = 1;
    o.tab_width = 4;
    o.bounds.right = 360;
    o.bounds.bottom = 180;
    CHECK(tkui_code_view_prepare(v, &o) == TKUI_OK);
    CHECK(tkui_code_view_anchor(v, 0, &tall));
    CHECK(tkui_code_view_anchor(v, strlen("Ágjf"), &right));
    CHECK(tkui_code_view_draw(v, &image) == TKUI_OK);
    o.bounds.bottom = tall.bottom - tall.top + 2;
    CHECK(tkui_code_view_prepare(v, &o) == TKUI_OK);
    image.pixels = partial;
    CHECK(tkui_code_view_draw(v, &image) == TKUI_OK);
    CHECK(tkui_code_view_anchor(v, 0, &compact));
    CHECK(compact.bottom - compact.top == tall.bottom - tall.top);
    for (y = 0; y < compact.bottom - compact.top; ++y)
    {
        int x;
        for (x = tall.left; x < right.left + 2; ++x)
        {
            uint32_t pixel = full[(tall.top + y) * 360 + x];
            CHECK(pixel == partial[(compact.top + y) * 360 + x]);
            if (pixel != full[tall.top * 360 + right.left + 6])
            {
                ++found;
            }
        }
    }
    CHECK(found > 3);
    tkui_code_view_destroy(v);
    tkui_code_document_destroy(doc);
}

/** @brief The geometry of the square button found in the independent drawing list. */
typedef struct fold_button_capture
{
    const tkui_code_view *view;
    tkui_core_rect box;
    tkui_color fill, border;
    unsigned count;
} fold_button_capture;

/**
 * @brief Finds the square button in the scroll bar through the common renderer and hit test.
 * @param context Borrowed fold_button_capture, not NULL.
 * @param command The borrowed command of the current frame, not NULL.
 * @return Returns nothing; preserves the button geometry and colors.
 */
static void capture_fold_button(void *context, const tkui_code_draw_command *command)
{
    fold_button_capture *capture = (fold_button_capture *)context;
    const tkui_core_rect *box = &command->bounds;
    size_t line, byte;
    /* The output of hit test is of the int type regardless of the enum character in the ABI of the compiler. */
    int gutter;
    int size = box->right - box->left;
    if (command->kind == TKUI_CODE_DRAW_BOX && command->radius == 0 && size >= 7 &&
        size == box->bottom - box->top &&
        tkui_code_view_hit(capture->view,
                           box->left + size / 2,
                           box->top + size / 2,
                           &line,
                           &byte,
                           &gutter,
                           NULL) &&
        gutter == TKUI_CODE_GUTTER_FOLD)
    {
        CHECK(line == 0);
        capture->box = *box;
        capture->fill = command->fill;
        capture->border = command->border;
        ++capture->count;
    }
}

/**
 * @brief Checks the actual plus/minus pixels in all themes, DPI and accessibility states.
 * @param font Borrowed font with valid metrics, not NULL.
 * @return Returns nothing; checks for hit, square frame, and dirty redraw.
 */
static void test_fold_buttons(tkui_text_font *font)
{
    tkui_code_document *document = NULL;
    tkui_code_view *view = NULL;
    tkui_code_view_options options = { 0 };
    tkui_theme theme;
    tkui_code_theme palette;
    tkui_style style = { 0 };
    tkui_code_annotation fold = { TKUI_CODE_ANNOTATION_FOLD, 0, 5, NULL, 0 };
    tkui_raster_surface image = { full, 360, 180, 360, { 0, 0, 360, 180 }, 0xff000000u };
    int preset, mode, state, collapsed;
    CHECK(tkui_code_document_create("{\nx\n}", &document) == TKUI_OK);
    CHECK(tkui_code_view_create(&view) == TKUI_OK);
    options.document = document;
    options.fonts[0] = font;
    options.theme = &theme;
    options.style = &style;
    options.tab_width = 4;
    options.bounds = image.clip;
    options.annotations = &fold;
    options.annotation_count = 1;
    for (preset = 0; preset < TKUI_THEME_PRESET_COUNT; ++preset)
    {
        for (mode = TKUI_THEME_MODE_LIGHT; mode <= TKUI_THEME_MODE_DARK; ++mode)
        {
            CHECK(tkui_theme_resolve_preset(
                      &theme, (tkui_theme_preset)preset, (tkui_theme_mode)mode, 0) == TKUI_OK);
            CHECK(tkui_code_theme_init(&palette, &theme, 0) == TKUI_OK);
            palette.gutter = 0xff203040u;
            palette.gutter_text = 0xfff0e0d0u;
            for (state = 0; state < 4; ++state)
            {
                options.scale = state == 3 ? 2.0f : 1.0f;
                options.enabled = state != 1;
                options.high_contrast = state == 2;
                options.palette = state >= 2 ? &palette : NULL;
                for (collapsed = 0; collapsed <= 1; ++collapsed)
                {
                    fold_button_capture capture = { 0 };
                    int x, y, middle;
                    fold.collapsed = collapsed;
                    CHECK(tkui_code_view_prepare(view, &options) == TKUI_OK);
                    capture.view = view;
                    CHECK(tkui_code_view_render(
                              view, &options.bounds, capture_fold_button, &capture) == TKUI_OK);
                    CHECK(capture.count == 1);
                    image.pixels = full;
                    image.clip = options.bounds;
                    CHECK(tkui_code_view_draw(view, &image) == TKUI_OK);
                    middle = (capture.box.left + capture.box.right - 1) / 2;
                    x = middle;
                    y = capture.box.top + (capture.box.bottom - capture.box.top) / 3;
                    CHECK((full[y * 360 + x] & 0xffffffu) ==
                          ((collapsed ? capture.border : capture.fill) & 0xffffffu));
                    y = (capture.box.top + capture.box.bottom - 1) / 2;
                    CHECK((full[y * 360 + x] & 0xffffffu) == (capture.border & 0xffffffu));
                    memset(partial, 0, sizeof(partial));
                    image.pixels = partial;
                    image.clip = capture.box;
                    image.clip.left = middle;
                    CHECK(tkui_code_view_draw(view, &image) == TKUI_OK);
                    for (y = capture.box.top; y < capture.box.bottom; ++y)
                    {
                        for (x = capture.box.left; x < capture.box.right; ++x)
                        {
                            CHECK(partial[y * 360 + x] == (x >= middle ? full[y * 360 + x] : 0));
                        }
                    }
                }
            }
        }
    }
    tkui_code_view_destroy(view);
    tkui_code_document_destroy(document);
}

/**
 * @brief Checks the size, color, cut-off, and position of space and TAB markers.
 * @param font Borrowed font, not NULL.
 * @param scale DPI scale, 1 or 2, corresponding to the font size.
 * @return Returns nothing; preserves pixel and coordinate comparison errors.
 */
static void test_whitespace(tkui_text_font *font, int scale)
{
    tkui_code_document *doc = NULL;
    tkui_code_view *view = NULL;
    tkui_code_view_options o = { 0 };
    tkui_code_selection selection = { 0, 2 };
    tkui_theme theme;
    tkui_code_theme palette, custom_palette;
    tkui_style style = { 0 };
    tkui_core_rect anchors[3], anchor;
    tkui_raster_surface image = { full, 360, 180, 360, { 0, 0, 360, 180 }, 0xff000000u };
    int variant, x, y, i;
    CHECK(tkui_code_document_create(" \tÁgjf", &doc) == TKUI_OK);
    CHECK(tkui_code_view_create(&view) == TKUI_OK);
    o.document = doc;
    o.fonts[0] = font;
    o.theme = &theme;
    o.style = &style;
    o.scale = (float)scale;
    o.tab_width = 2;
    o.bounds = image.clip;
    style.override_mask = TKUI_STYLE_PADDING;
    style.padding = 28;
    for (variant = 0; variant < 6; ++variant)
    {
        int center, tip, dot_size = 2 * scale;
        uint32_t dot, arrow, pixels[16];
        tkui_core_rect dot_bounds = { 0, 0, dot_size, dot_size };
        tkui_raster_surface dot_image = {
            pixels, dot_size, dot_size, dot_size, { 0, 0, dot_size, dot_size }, 0xff000000u
        };
        CHECK(tkui_theme_resolve_preset(&theme,
                                        TKUI_THEME_BLUE,
                                        variant % 2 ? TKUI_THEME_MODE_DARK : TKUI_THEME_MODE_LIGHT,
                                        0) == TKUI_OK);
        o.enabled = variant != 2;
        o.high_contrast = variant == 3;
        o.palette = variant == 3 || variant == 4 ? &custom_palette : NULL;
        o.bounds.bottom = 180;
        CHECK(tkui_code_theme_init(&palette, &theme, o.high_contrast) == TKUI_OK);
        custom_palette = palette;
        custom_palette.hint = 0x9a396fu;
        selection.anchor = variant == 1 ? 1 : variant == 5 ? 0 : 2;
        selection.caret = variant == 5 ? 1 : 2;
        CHECK(tkui_code_document_set_selections(doc, &selection, 1) == TKUI_OK);
        o.show_whitespace = 0;
        CHECK(tkui_code_view_prepare(view, &o) == TKUI_OK);
        CHECK(tkui_code_view_anchor(view, 0, &anchor));
        o.bounds.bottom = anchor.bottom - anchor.top + 2;
        CHECK(tkui_code_view_prepare(view, &o) == TKUI_OK);
        for (i = 0; i < 3; ++i)
        {
            CHECK(tkui_code_view_anchor(view, (size_t)i, &anchors[i]));
        }
        /* The smoothed outline of the window blends with the source buffer pixels. */
        memset(partial, 0, sizeof(partial));
        memset(full, 0, sizeof(full));
        image.pixels = partial;
        CHECK(tkui_code_view_draw(view, &image) == TKUI_OK);
        o.show_whitespace = 1;
        CHECK(tkui_code_view_prepare(view, &o) == TKUI_OK);
        for (i = 0; i < 3; ++i)
        {
            CHECK(tkui_code_view_anchor(view, (size_t)i, &anchor));
            CHECK(anchor.left == anchors[i].left && anchor.top == anchors[i].top &&
                  anchor.bottom == anchors[i].bottom);
        }
        image.pixels = full;
        CHECK(tkui_code_view_draw(view, &image) == TKUI_OK);

        dot = variant == 5   ? palette.selection_text
              : variant == 4 ? custom_palette.hint
              : !o.enabled   ? theme.disabled
                             : palette.hint;
        arrow = 0xff000000u | (variant == 1   ? palette.selection_text
                               : variant == 5 ? palette.hint
                                              : dot);
        if (variant < 2)
        {
            dot = tkui_core_color_mix(palette.hint, palette.background, 64);
            CHECK(dot != palette.hint);
            CHECK(tkui_color_contrast(dot, palette.current_line) >= 3);
            CHECK(tkui_color_contrast(dot, palette.background) >= 3);
        }
        center = (anchors[0].top + anchors[0].bottom) / 2;
        x = anchors[0].left + (anchors[1].left - anchors[0].left - dot_size) / 2;
        {
            int dot_top = center - scale;
            /* Compare the smoothed pixels of the point on the actual cell substrate. */
            for (i = 0; i < dot_size * dot_size; ++i)
            {
                pixels[i] = partial[(dot_top + i / dot_size) * 360 + x + i % dot_size];
            }
            CHECK(tkui_raster_box(&dot_image, &dot_bounds, dot, dot, scale));
            for (y = anchors[0].top; y < anchors[0].bottom; ++y)
            {
                for (i = anchors[0].left; i < anchors[1].left; ++i)
                {
                    int inside =
                        i >= x && i < x + dot_size && y >= dot_top && y < dot_top + dot_size;
                    CHECK(full[y * 360 + i] == (inside ? pixels[(y - dot_top) * dot_size + i - x]
                                                       : partial[y * 360 + i]));
                }
            }
        }

        /* TAB takes up one cell, but the arrow keeps the rod and the bevels. */
        tip = anchors[2].left - 1;
        while (tip > anchors[1].left && full[center * 360 + tip] != arrow)
        {
            --tip;
        }
        CHECK(tip >= anchors[1].left + 3);
        CHECK(full[(center - 1) * 360 + tip] == arrow);
        CHECK(full[(center - scale - 1) * 360 + tip - 1] == arrow);
        CHECK(full[(center - scale - 1) * 360 + tip] != arrow);
        CHECK(partial[center * 360 + tip] != arrow);

        /* Compare the adjacent glyphs entirely and reproduce the cut through both markers. */
        for (y = anchors[0].top; y < anchors[0].bottom; ++y)
        {
            size_t start = (size_t)y * 360 + (size_t)anchors[2].left;
            CHECK(memcmp(full + start,
                         partial + start,
                         (360 - (size_t)anchors[2].left) * sizeof(*full)) == 0);
        }
        image.pixels = partial;
        image.clip = (tkui_core_rect){ x, center, tip, center + 1 };
        memset(partial + center * 360, 0, 360 * sizeof(*partial));
        CHECK(tkui_code_view_draw(view, &image) == TKUI_OK);
        for (x = 0; x < 360; ++x)
        {
            CHECK(partial[center * 360 + x] ==
                  (x >= image.clip.left && x < tip ? full[center * 360 + x] : 0));
        }
        image.clip = (tkui_core_rect){ 0, 0, 360, 180 };
    }
    tkui_code_view_destroy(view);
    tkui_code_document_destroy(doc);
}

/** @brief The number of text and circle primitives in the independent drawing list. */
typedef struct command_count
{
    unsigned texts, circles;
} command_count;

/**
 * @brief Checks the independent renderer contract and counts frame primitives.
 * @param context Borrowed counter, not NULL.
 * @param cmd A command with a non-empty clip, not NULL.
 * @return Returns nothing; refreshes the counter.
 */
static void count_commands(void *context, const tkui_code_draw_command *cmd)
{
    command_count *count = (command_count *)context;
    CHECK(cmd->clip.left < cmd->clip.right && cmd->clip.top < cmd->clip.bottom);
    if (cmd->kind == TKUI_CODE_DRAW_TEXT)
    {
        ++count->texts;
        CHECK(cmd->layout != NULL);
    }
    if (cmd->kind == TKUI_CODE_DRAW_CIRCLE)
    {
        ++count->circles;
    }
}

/**
 * @brief Checks positions with hints, hidden lines, topics, isolated dirty redraw.
 * @param font Borrowed actor, not NULL.
 * @return Returns nothing; saves the test errors.
 */
static void test_editor(tkui_text_font *font)
{
    const char *source = "int main() {\r\n\treturn 42;\r\n}\nlast";
    tkui_code_document *doc = NULL;
    tkui_code_view *v = NULL;
    tkui_code_view_options o = { 0 };
    tkui_code_annotation marks[] = { { TKUI_CODE_ANNOTATION_BREAKPOINT, 0, 0, NULL, 0 },
                                     { TKUI_CODE_ANNOTATION_INLAY, 4, 4, "fn", 0 },
                                     { TKUI_CODE_ANNOTATION_FOLD, 0, 0, NULL, 1 },
                                     { TKUI_CODE_ANNOTATION_LENS, 0, 0, "references", 0 },
                                     { TKUI_CODE_ANNOTATION_ERROR, 4, 8, NULL, 0 },
                                     { TKUI_CODE_ANNOTATION_DIFF, 0, 0, NULL, 0 } };
    tkui_code_span spans[] = { { 0, 3, TKUI_CODE_TOKEN_TYPE } };
    tkui_core_rect base, after, below;
    tkui_theme theme;
    tkui_code_theme palette;
    tkui_raster_surface frame = { full, 360, 180, 360, { 0, 0, 360, 180 }, 0xff000000u };
    int g, x, y, preset, mode, wave = 0;
    size_t byte, line;
    command_count commands = { 0 };
    CHECK(tkui_code_document_create(source, &doc) == TKUI_OK);
    CHECK(tkui_code_view_create(&v) == TKUI_OK);
    marks[2].last = tkui_code_document_line_start(doc, 2);
    o.document = doc;
    o.fonts[0] = font;
    o.theme = &theme;
    o.scale = 1;
    o.enabled = o.focused = o.show_whitespace = o.show_guides = 1;
    o.tab_width = 4;
    o.spans = spans;
    o.span_count = 1;
    o.annotations = marks;
    o.annotation_count = sizeof(marks) / sizeof(marks[0]);
    o.bounds.right = 360;
    o.bounds.bottom = 180;
    for (preset = 0; preset < TKUI_THEME_PRESET_COUNT; ++preset)
    {
        for (mode = TKUI_THEME_MODE_LIGHT; mode <= TKUI_THEME_MODE_DARK; ++mode)
        {
            CHECK(tkui_theme_resolve_preset(
                      &theme, (tkui_theme_preset)preset, (tkui_theme_mode)mode, 0) == TKUI_OK);
            CHECK(tkui_code_theme_init(&palette, &theme, 0) == TKUI_OK);
            CHECK(tkui_code_view_prepare(v, &o) == TKUI_OK);
            CHECK(tkui_code_view_draw(v, &frame) == TKUI_OK);
        }
    }
    CHECK(tkui_code_view_anchor(v, 0, &base));
    CHECK(tkui_code_view_anchor(v, 4, &after));
    CHECK(after.left > base.left);
    for (y = after.bottom - 3; y < after.bottom; ++y)
    {
        for (x = after.left; x < after.left + 8; ++x)
        {
            if (full[y * 360 + x] == (0xff000000u | palette.error))
            {
                ++wave;
            }
        }
    }
    CHECK(wave >= 3);
    CHECK(tkui_code_view_anchor(v, tkui_code_document_line_start(doc, 3), &below));
    CHECK(below.top == base.bottom && base.top > 5);
    CHECK(!tkui_code_view_anchor(v, tkui_code_document_line_start(doc, 1), &below));
    CHECK(tkui_code_view_hit(v, after.left, after.top, &line, &byte, &g, NULL));
    CHECK(line == 0 && byte == 4 && g == TKUI_CODE_GUTTER_NONE);
    CHECK(tkui_code_view_hit(v, 3, after.top, &line, &byte, &g, NULL));
    CHECK(g == TKUI_CODE_GUTTER_MARKER && line == 0);
    tkui_test_fail_allocations_after(0);
    CHECK(tkui_code_view_render(v, &frame.clip, count_commands, &commands) == TKUI_OK);
    CHECK(commands.circles == 1 && commands.texts >= 7);
    CHECK(tkui_code_view_prepare(v, &o) == TKUI_ERROR_MEMORY);
    memset(partial, 0, sizeof(partial));
    frame.pixels = partial;
    frame.clip.left = 43;
    frame.clip.right = 105;
    frame.clip.top = 15;
    frame.clip.bottom = 69;
    CHECK(tkui_code_view_draw(v, &frame) == TKUI_OK);
    tkui_test_reset_allocations();
    for (y = 0; y < 180; ++y)
    {
        for (x = 0; x < 360; ++x)
        {
            int inside = x >= 43 && x < 105 && y >= 15 && y < 69;
            CHECK(partial[y * 360 + x] == (inside ? full[y * 360 + x] : 0));
        }
    }
    o.preedit = "仮入力";
    CHECK(tkui_code_view_prepare(v, &o) == TKUI_OK);
    CHECK(tkui_code_view_anchor(v, 0, &after));
    CHECK(after.top == base.top && after.left > base.left);
    CHECK(tkui_code_document_length(doc) == strlen(source));
    o.preedit = NULL;
    o.first_column = 4;
    marks[2].collapsed = 0;
    o.high_contrast = 1;
    o.enabled = 0;
    o.palette = &palette;
    CHECK(tkui_code_view_prepare(v, &o) == TKUI_OK);
    CHECK(tkui_code_view_anchor(v, tkui_code_document_line_start(doc, 1) + 4, &base));
    CHECK(!tkui_code_view_anchor(v, 1, &base));
    tkui_code_view_destroy(v);
    tkui_code_document_destroy(doc);
}

/**
 * @brief Checks direct access to the remote area of the string and protection of the grapheme boundaries.
 * @param font Borrowed actor, not NULL.
 * @return Returns nothing; saves the test errors.
 */
static void test_long_line(tkui_text_font *font)
{
    static char source[200032];
    const size_t prefix = 200000;
    tkui_code_document *doc = NULL;
    tkui_code_view *v = NULL;
    tkui_code_view_options o = { 0 };
    tkui_theme theme;
    tkui_core_rect anchor, end;
    command_count commands = { 0 };
    size_t offset, line;
    int gutter;
    const char tail[] = "e\xcc\x81\xc2\x85()";
    memset(source, 'm', prefix);
    memcpy(source + prefix, tail, sizeof(tail));
    CHECK(tkui_theme_resolve_preset(&theme, TKUI_THEME_OLIVE, TKUI_THEME_MODE_DARK, 0) == TKUI_OK);
    CHECK(tkui_code_document_create(source, &doc) == TKUI_OK);
    CHECK(tkui_code_view_create(&v) == TKUI_OK);
    o.document = doc;
    o.fonts[0] = font;
    o.theme = &theme;
    o.bounds.right = 280;
    o.bounds.bottom = 80;
    o.scale = 1;
    o.tab_width = 4;
    o.enabled = 1;
    o.first_column = prefix;
    CHECK(tkui_code_view_prepare(v, &o) == TKUI_OK);
    CHECK(!tkui_code_view_anchor(v, 0, &anchor));
    CHECK(tkui_code_view_anchor(v, prefix, &anchor));
    CHECK(!tkui_code_view_anchor(v, prefix + 1, &end));
    CHECK(tkui_code_view_anchor(v, prefix + 3, &end));
    CHECK(tkui_code_view_hit(v, end.left, end.top, &line, &offset, &gutter, NULL));
    CHECK(line == 0 && offset == prefix + 3);
    CHECK(tkui_code_view_render(v, &o.bounds, count_commands, &commands) == TKUI_OK);
    CHECK(commands.texts >= 3 && commands.texts < 12);
    tkui_code_view_destroy(v);
    tkui_code_document_destroy(doc);
}

/**
 * @brief Compares the annotation index with the direct regression, including preparation errors and hit test.
 * @param font Borrowed active font; not NULL, ownership retains the calling code.
 * @param sorted A non-zero value checks an already ordered array of annotations.
 * @return Returns nothing; checks pixels, coordinates, and the previous frame.
 */
static void test_annotation_index(tkui_text_font *font, int sorted)
{
    const char *source = "above\nabove\nÁgjf first\nsecond\nthird\nlast";
    tkui_code_annotation marks[128] = { { TKUI_CODE_ANNOTATION_WARNING, 15, 35, NULL, 0 },
                                        { TKUI_CODE_ANNOTATION_LENS, 19, 19, "later", 0 },
                                        { TKUI_CODE_ANNOTATION_ERROR, 0, 34, NULL, 0 },
                                        { TKUI_CODE_ANNOTATION_LENS, 12, 12, "earlier", 0 },
                                        { TKUI_CODE_ANNOTATION_INLAY, 17, 17, "hint", 0 },
                                        { TKUI_CODE_ANNOTATION_DIFF, 23, 23, NULL, 0 },
                                        { TKUI_CODE_ANNOTATION_BREAKPOINT, 12, 12, NULL, 0 },
                                        { TKUI_CODE_ANNOTATION_WARNING, 0, 12, NULL, 0 },
                                        { TKUI_CODE_ANNOTATION_FOLD, 24, 31, NULL, 1 } };
    tkui_code_document *doc = NULL;
    tkui_code_view *view = NULL, *reference = NULL;
    tkui_code_view_options o = { 0 };
    tkui_theme theme;
    tkui_raster_surface image = { full, 360, 180, 360, { 0, 0, 360, 180 }, 0xff000000u };
    size_t i;
    int y;
    CHECK(tkui_code_document_create(source, &doc) == TKUI_OK);
    CHECK(tkui_code_view_create(&view) == TKUI_OK);
    CHECK(tkui_code_view_create(&reference) == TKUI_OK);
    CHECK(tkui_theme_resolve_preset(&theme, TKUI_THEME_BLUE, TKUI_THEME_MODE_LIGHT, 0) == TKUI_OK);
    o.document = doc;
    o.fonts[0] = font;
    o.theme = &theme;
    o.scale = 1;
    o.enabled = o.focused = o.show_whitespace = o.show_guides = 1;
    o.tab_width = 4;
    o.bounds = image.clip;
    o.first_line = 2;
    o.annotations = marks;
    o.annotation_count = 9;
    if (sorted)
    {
        /* Stable sorting maintains the priority of annotations with the same beginning. */
        for (i = 1; i < o.annotation_count; ++i)
        {
            tkui_code_annotation a = marks[i];
            size_t j = i;
            while (j && marks[j - 1].first > a.first)
            {
                marks[j] = marks[j - 1];
                --j;
            }
            marks[j] = a;
        }
    }
    CHECK(tkui_code_view_prepare(reference, &o) == TKUI_OK);
    /* The rounded edges are mixed with the substrate, so both standards start from zero. */
    memset(full, 0, sizeof(full));
    memset(partial, 0, sizeof(partial));
    CHECK(tkui_code_view_draw(reference, &image) == TKUI_OK);
    for (i = o.annotation_count; i < sizeof(marks) / sizeof(marks[0]); ++i)
    {
        /* The unsorted version checks invisible annotations on both sides of the viewport. */
        marks[i].kind = TKUI_CODE_ANNOTATION_DIFF;
        marks[i].first = !sorted && i % 2 ? 0 : strlen(source) + i;
    }
    o.annotation_count = sizeof(marks) / sizeof(marks[0]);
    CHECK(tkui_code_view_prepare(view, &o) == TKUI_OK);
    image.pixels = partial;
    CHECK(tkui_code_view_draw(view, &image) == TKUI_OK);
    CHECK(memcmp(full, partial, sizeof(full)) == 0);
    for (y = -1; y <= 181; ++y)
    {
        size_t line, byte, expected_line, expected_byte;
        int gutter, expected_gutter;
        CHECK(tkui_code_view_hit(
            reference, 140, y, &expected_line, &expected_byte, &expected_gutter, NULL));
        CHECK(tkui_code_view_hit(view, 140, y, &line, &byte, &gutter, NULL));
        CHECK(line == expected_line && byte == expected_byte && gutter == expected_gutter);
        if (y > 0 && y < 180)
        {
            /* The narrow dirty strips should reproduce the same pattern, including CodeLens. */
            image.clip.top = y;
            image.clip.bottom = y + 1;
            memset(partial, 0, sizeof(partial));
            CHECK(tkui_code_view_draw(view, &image) == TKUI_OK);
            CHECK(memcmp(full + y * 360, partial + y * 360, 360 * sizeof(*full)) == 0);
        }
    }
    image.clip = o.bounds;
    for (i = 0; i < 24; ++i)
    {
        tkui_status status;
        tkui_test_fail_allocations_after(i);
        status = tkui_code_view_prepare(view, &o);
        tkui_test_reset_allocations();
        CHECK(status == TKUI_ERROR_MEMORY || status == TKUI_OK);
        memset(partial, 0, sizeof(partial));
        CHECK(tkui_code_view_draw(view, &image) == TKUI_OK);
        CHECK(memcmp(full, partial, sizeof(full)) == 0);
    }
    tkui_code_view_destroy(reference);
    tkui_code_view_destroy(view);
    tkui_code_document_destroy(doc);
}

/** @brief Bold bracket standard and text area excluding line numbers. */
typedef struct bracket_check
{
    tkui_text_font *bold;
    tkui_core_rect anchors[2];
    tkui_color background;
    const char *source; /**< The source string with a pair of bytes 0 and 2. */
    int texts;
} bracket_check;

/**
 * @brief Compares the actual pixels of both bold brackets without background fill.
 * @param context Borrowing reference and parentheses positions, not NULL.
 * @param cmd Borrowed command of the ready frame, not NULL.
 * @return Returns nothing; takes into account any parentheses and rasterization errors found.
 */
static void check_bracket_command(void *context, const tkui_code_draw_command *cmd)
{
    bracket_check *test = (bracket_check *)context;
    static uint32_t actual[128 * 128], expected[128 * 128];
    int index;
    if (cmd->kind == TKUI_CODE_DRAW_FILL && cmd->bounds.left >= test->anchors[0].left)
    {
        CHECK(cmd->fill == test->background);
    }
    if (cmd->kind != TKUI_CODE_DRAW_TEXT)
    {
        return;
    }
    for (index = 0; index < 2; ++index)
    {
        tkui_text_layout *reference = NULL;
        tkui_text_metrics metrics, reference_metrics;
        char symbol[2] = { test->source[index * 2], 0 };
        if (cmd->bounds.left < test->anchors[index].left - 2 ||
            cmd->bounds.left > test->anchors[index].left + 2)
        {
            continue;
        }
        CHECK(tkui_text_layout_create(test->bold, symbol, TKUI_TEXT_LTR, &reference) ==
              TKUI_TEXT_OK);
        tkui_text_layout_metrics(cmd->layout, &metrics);
        tkui_text_layout_metrics(reference, &reference_metrics);
        CHECK(metrics.advance == reference_metrics.advance);
        memset(actual, 0, sizeof(actual));
        memset(expected, 0, sizeof(expected));
        CHECK(tkui_text_draw(cmd->layout, actual, 128, 128, 128, 0, 0, cmd->fill, NULL) ==
              TKUI_TEXT_OK);
        CHECK(tkui_text_draw(reference, expected, 128, 128, 128, 0, 0, cmd->fill, NULL) ==
              TKUI_TEXT_OK);
        CHECK(memcmp(actual, expected, sizeof(actual)) == 0);
        tkui_text_layout_destroy(reference);
        ++test->texts;
    }
}

/**
 * @brief Checks for fat pair, cart stability and partial drawing in all themes.
 * @param font Borrowed regular font, not NULL.
 * @param bold Borrowing bold font of the same size, not NULL.
 * @param source UTF-8 string with brackets in bytes 0 and 2, not NULL.
 * @return Returns nothing; checks pixels and releases images.
 */
static void test_brackets(tkui_text_font *font, tkui_text_font *bold, const char *source)
{
    tkui_code_document *doc = NULL;
    tkui_code_view *view = NULL;
    tkui_code_view_options o = { 0 };
    tkui_code_selection selection = { 0, 0 };
    tkui_theme theme;
    tkui_code_theme palette;
    tkui_style style = { 0 };
    tkui_core_rect before[4], after;
    tkui_raster_surface image = { full, 360, 180, 360, { 0, 0, 360, 180 }, 0xff000000u };
    bracket_check test = { 0 };
    int preset, mode, state, index, x, y;
    CHECK(tkui_code_document_create(source, &doc) == TKUI_OK);
    CHECK(tkui_code_view_create(&view) == TKUI_OK);
    o.document = doc;
    o.fonts[0] = font;
    o.fonts[1] = bold;
    o.theme = &theme;
    o.palette = &palette;
    o.scale = 1;
    o.tab_width = 4;
    o.bounds = image.clip;
    test.bold = bold;
    test.source = source;
    for (preset = 0; preset < TKUI_THEME_PRESET_COUNT; ++preset)
    {
        for (mode = TKUI_THEME_MODE_LIGHT; mode <= TKUI_THEME_MODE_DARK; ++mode)
        {
            for (state = 0; state < 4; ++state)
            {
                o.high_contrast = state == 3;
                o.enabled = state != 2;
                CHECK(tkui_theme_resolve_preset(&theme,
                                                (tkui_theme_preset)preset,
                                                (tkui_theme_mode)mode,
                                                o.high_contrast) == TKUI_OK);
                CHECK(tkui_code_theme_init(&palette, &theme, o.high_contrast) == TKUI_OK);
                /* The same background allows you to compare the drawing when moving the cart. */
                palette.current_line = palette.background;
                style.override_mask = TKUI_STYLE_PADDING;
                style.padding = 20;
                o.style = state == 1 ? &style : NULL;
                selection.anchor = selection.caret = strlen(source);
                CHECK(tkui_code_document_set_selections(doc, &selection, 1) == TKUI_OK);
                CHECK(tkui_code_view_prepare(view, &o) == TKUI_OK);
                for (index = 0; index < 4; ++index)
                {
                    CHECK(tkui_code_view_anchor(view, (size_t)index, &before[index]));
                }
                selection.anchor = selection.caret = 0;
                CHECK(tkui_code_document_set_selections(doc, &selection, 1) == TKUI_OK);
                CHECK(tkui_code_view_prepare(view, &o) == TKUI_OK);
                for (index = 0; index < 4; ++index)
                {
                    CHECK(tkui_code_view_anchor(view, (size_t)index, &after));
                    CHECK(after.left == before[index].left && after.top == before[index].top);
                }
                test.anchors[0] = before[0];
                test.anchors[1] = before[2];
                test.background = palette.background;
                test.texts = 0;
                CHECK(tkui_code_view_render(view, &o.bounds, check_bracket_command, &test) ==
                      TKUI_OK);
                CHECK(test.texts == 2);
                image.pixels = full;
                image.clip = o.bounds;
                CHECK(tkui_code_view_draw(view, &image) == TKUI_OK);
                image.pixels = partial;
                image.clip = before[0];
                image.clip.right = before[3].left;
                memset(partial, 0, sizeof(partial));
                CHECK(tkui_code_view_draw(view, &image) == TKUI_OK);
                for (y = image.clip.top; y < image.clip.bottom; ++y)
                {
                    for (x = image.clip.left; x < image.clip.right; ++x)
                    {
                        CHECK(full[y * 360 + x] == partial[y * 360 + x]);
                    }
                }
            }
        }
    }
    /* A plain file can give a normal face in all slots: the stroke is still strengthened. */
    o.fonts[1] = font;
    test.bold = font;
    test.texts = 0;
    CHECK(tkui_code_view_prepare(view, &o) == TKUI_OK);
    CHECK(tkui_code_view_render(view, &o.bounds, check_bracket_command, &test) == TKUI_OK);
    CHECK(test.texts == 4);
    o.fonts[1] = bold;

    /* The hidden phase only changes the pixels of the cart, keeping its anchor for the IME. */
    o.focused = o.enabled = 1;
    CHECK(tkui_code_view_prepare(view, &o) == TKUI_OK);
    CHECK(tkui_code_view_anchor(view, 0, &after));
    /* Both phases receive the same substrate, including smoothed corners of the frame. */
    memset(full, 0, sizeof(full));
    memset(partial, 0, sizeof(partial));
    image.pixels = full;
    image.clip = o.bounds;
    CHECK(tkui_code_view_draw(view, &image) == TKUI_OK);
    tkui_code_view_set_caret_visible(view, 0);
    image.pixels = partial;
    CHECK(tkui_code_view_draw(view, &image) == TKUI_OK);
    index = 0;
    for (y = 0; y < 180; ++y)
    {
        for (x = 0; x < 360; ++x)
        {
            if (full[y * 360 + x] != partial[y * 360 + x])
            {
                CHECK(x == after.left && y >= after.top && y < after.bottom);
                ++index;
            }
        }
    }
    CHECK(index > 0);
    tkui_code_view_set_caret_visible(view, 1);
    memset(partial, 0, sizeof(partial));
    CHECK(tkui_code_view_draw(view, &image) == TKUI_OK);
    CHECK(memcmp(full, partial, sizeof(full)) == 0);
    tkui_code_view_destroy(view);
    tkui_code_document_destroy(doc);
}

/**
 * @brief Checks for straight corners and partial redrawing in all themes.
 * @param font Borrowed font with valid metrics, not NULL.
 * @return Returns nothing; stores the number of pixel comparison errors.
 */
static void test_selection(tkui_text_font *font)
{
    tkui_code_document *doc = NULL;
    tkui_code_view *view = NULL;
    tkui_code_view_options o = { 0 };
    tkui_code_selection selection = { 0, 14 };
    tkui_code_span span = { 1, 3, TKUI_CODE_TOKEN_TYPE };
    tkui_theme theme;
    tkui_style style = { 0 };
    tkui_core_rect start, end, middle, last, last_end;
    tkui_raster_surface image = { full, 360, 180, 360, { 0, 0, 360, 180 }, 0xff000000u };
    int preset, mode, variant, x, y;
    CHECK(tkui_code_document_create("    \n    \n    ", &doc) == TKUI_OK);
    CHECK(tkui_code_document_set_selections(doc, &selection, 1) == TKUI_OK);
    CHECK(tkui_code_view_create(&view) == TKUI_OK);
    o.document = doc;
    o.fonts[0] = font;
    o.theme = &theme;
    o.style = &style;
    o.scale = 1;
    o.tab_width = 4;
    o.spans = &span;
    o.span_count = 1;
    o.bounds.right = 360;
    o.bounds.bottom = 180;
    for (preset = 0; preset < TKUI_THEME_PRESET_COUNT; ++preset)
    {
        for (mode = TKUI_THEME_MODE_LIGHT; mode <= TKUI_THEME_MODE_DARK; ++mode)
        {
            CHECK(tkui_theme_resolve_preset(
                      &theme, (tkui_theme_preset)preset, (tkui_theme_mode)mode, 0) == TKUI_OK);
            for (variant = 0; variant < 4; ++variant)
            {
                /* The drag direction does not change the logical edges of the selection. */
                selection.anchor = variant & 1 ? 14 : 0;
                selection.caret = variant & 1 ? 0 : 14;
                CHECK(tkui_code_document_set_selections(doc, &selection, 1) == TKUI_OK);
                o.enabled = variant != 1;
                o.high_contrast = variant == 2;
                style.override_mask = variant == 3 ? TKUI_STYLE_RADIUS | TKUI_STYLE_PADDING : 0;
                style.radius = 12;
                style.padding = 16;
                CHECK(tkui_code_view_prepare(view, &o) == TKUI_OK);
                CHECK(tkui_code_view_anchor(view, 0, &start));
                CHECK(tkui_code_view_anchor(view, 4, &end));
                CHECK(tkui_code_view_anchor(view, 5, &middle));
                CHECK(tkui_code_view_anchor(view, 10, &last));
                CHECK(tkui_code_view_anchor(view, 14, &last_end));
                memset(full, 0, sizeof(full));
                image.pixels = full;
                image.clip = o.bounds;
                CHECK(tkui_code_view_draw(view, &image) == TKUI_OK);
                /* Spaces eliminate the effect of glyphs: the angle coincides with the middle of the fill. */
                CHECK(full[start.top * 360 + start.left] ==
                      full[start.top * 360 + (start.left + end.left) / 2]);
                /* The corners remain straight at the intersections of lines and at the ends of the selection. */
                CHECK(full[middle.top * 360 + middle.left] ==
                      full[middle.top * 360 + (start.left + end.left) / 2]);
                CHECK(full[last.top * 360 + last.left] ==
                      full[last.top * 360 + (last.left + last_end.left) / 2]);
                CHECK(full[last.top * 360 + last_end.left - 1] ==
                      full[last.top * 360 + (last.left + last_end.left) / 2]);
                CHECK(full[(last.bottom - 1) * 360 + last.left] ==
                      full[last.top * 360 + (last.left + last_end.left) / 2]);
                CHECK(full[(last.bottom - 1) * 360 + last_end.left - 1] ==
                      full[last.top * 360 + (last.left + last_end.left) / 2]);
                CHECK(full[(start.bottom - 1) * 360 + start.left] ==
                      full[start.top * 360 + (start.left + end.left) / 2]);
                CHECK(full[(middle.bottom - 1) * 360 + middle.left] ==
                      full[middle.top * 360 + (start.left + end.left) / 2]);
                /* Find the right edge of the line translation fill along its solid middle. */
                for (y = start.top; y <= middle.top; y += middle.top - start.top)
                {
                    int center = y + (start.bottom - start.top) / 2;
                    uint32_t color = full[center * 360 + end.left];
                    x = end.left;
                    while (x + 1 < 360 && full[center * 360 + x + 1] == color)
                    {
                        ++x;
                    }
                    CHECK(full[y * 360 + x] == color);
                    CHECK(full[(center + (start.bottom - start.top) / 2 - 1) * 360 + x] == color);
                }
                /* On the inner boundaries of the tokens, the upper edge remains continuous. */
                for (x = start.left + (start.bottom - start.top) / 4; x < end.left; ++x)
                {
                    CHECK(full[start.top * 360 + x] ==
                          full[start.top * 360 + (start.left + end.left) / 2]);
                }
                /* Redrawing a narrow strip crossing the boundaries of all three lines. */
                memset(partial, 0, sizeof(partial));
                image.pixels = partial;
                image.clip.left = start.left;
                image.clip.right = end.left + 2;
                CHECK(tkui_code_view_draw(view, &image) == TKUI_OK);
                for (y = 0; y < 180; ++y)
                {
                    for (x = image.clip.left; x < image.clip.right; ++x)
                    {
                        CHECK(full[y * 360 + x] == partial[y * 360 + x]);
                    }
                }
            }
        }
    }
    tkui_code_view_destroy(view);
    tkui_code_document_destroy(doc);
}

/**
 * @brief Tests searching through hundreds of fragments, including hints and horizontal scrolling.
 * @param font Borrowed current font, not NULL; ownership remains with the calling code.
 * @return Returns nothing; writes coordinate and tab boundary errors.
 */
static void test_fragment_lookup(tkui_text_font *font)
{
    char source[513];
    tkui_code_document *doc = NULL;
    tkui_code_view *view = NULL;
    tkui_code_view_options o = { 0 };
    tkui_code_annotation marks[] = { { TKUI_CODE_ANNOTATION_INLAY, 128, 128, "hint", 0 },
                                     { TKUI_CODE_ANNOTATION_INLAY, 512, 512, "end", 0 } };
    tkui_theme theme;
    size_t i, column;
    for (i = 0; i < 512; ++i)
    {
        source[i] = i % 2 ? 'x' : '\t';
    }
    source[512] = 0;
    CHECK(tkui_code_document_create(source, &doc) == TKUI_OK);
    CHECK(tkui_code_view_create(&view) == TKUI_OK);
    CHECK(tkui_theme_resolve_preset(&theme, TKUI_THEME_BLUE, TKUI_THEME_MODE_LIGHT, 0) == TKUI_OK);
    o.document = doc;
    o.fonts[0] = font;
    o.theme = &theme;
    o.scale = 1;
    o.enabled = o.focused = 1;
    o.tab_width = 4;
    o.bounds.right = 30000;
    o.bounds.bottom = 100;
    o.annotations = marks;
    o.annotation_count = sizeof(marks) / sizeof(marks[0]);
    /* IMEs and text hints add zero byte ranges between source fragments. */
    o.preedit = "Ágjf";
    for (column = 0; column <= 120; column += 120)
    {
        o.first_column = column;
        CHECK(tkui_code_view_prepare(view, &o) == TKUI_OK);
        for (i = tkui_code_document_offset(doc, 0, column); i <= 512; ++i)
        {
            tkui_core_rect start, end;
            size_t line, byte;
            int gutter, x;
            CHECK(tkui_code_view_anchor(view, i, &start));
            CHECK(tkui_code_view_hit(view, start.left, start.top, &line, &byte, &gutter, NULL));
            CHECK(line == 0 && byte == i && gutter == TKUI_CODE_GUTTER_NONE);
            if (i < 512 && source[i] == '\t')
            {
                CHECK(tkui_code_view_anchor(view, i + 1, &end));
                /* For tabulation, we independently check each pixel and the exact middle. */
                for (x = start.left; x < end.left; ++x)
                {
                    size_t expected = x < start.left + (end.left - start.left) / 2 ? i : i + 1;
                    CHECK(tkui_code_view_hit(view, x, start.top, &line, &byte, &gutter, NULL));
                    CHECK(line == 0 && byte == expected && gutter == TKUI_CODE_GUTTER_NONE);
                }
            }
        }
    }
    tkui_code_view_destroy(view);
    tkui_code_document_destroy(doc);
}

/**
 * @brief Compares the user category to the equivalent built-in style by pixels.
 * @param font The borrowed basic font of the selected size, not NULL.
 * @param bold Borrowing contrast font of the same size, not NULL.
 * @return Returns nothing, checks themes, explicit style, disabled, high contrast and dirty clip.
 */
static void test_custom_token_styles(tkui_text_font *font, tkui_text_font *bold)
{
    tkui_code_document *document = NULL;
    tkui_code_view *view = NULL;
    tkui_code_view_options options = { 0 };
    tkui_code_span span = { 0, strlen("Ágjf"), TKUI_CODE_TOKEN_CUSTOM_FIRST };
    tkui_code_token_style_entry entry = { TKUI_CODE_TOKEN_CUSTOM_FIRST,
                                          TKUI_CODE_TOKEN_KEYWORD,
                                          TKUI_CODE_TOKEN_STYLE_COLOR,
                                          { 0x3271a4, 0, 1 } };
    tkui_style style = { 0 };
    tkui_theme theme;
    tkui_code_theme expected_palette;
    tkui_code_theme explicit_palette;
    tkui_raster_surface image = { full, 360, 180, 360, { 0, 0, 360, 180 }, 0xff000000u };
    int preset, mode, state;
    CHECK(tkui_code_document_create("Ágjf", &document) == TKUI_OK);
    CHECK(tkui_code_view_create(&view) == TKUI_OK);
    options.document = document;
    options.fonts[0] = font;
    /* Only face 2 is contrastive: loss of any of the two override flags will change the print. */
    options.fonts[1] = font;
    options.fonts[2] = bold;
    options.fonts[3] = font;
    options.theme = &theme;
    options.style = &style;
    options.scale = 1;
    options.tab_width = 4;
    options.spans = &span;
    options.span_count = 1;
    options.bounds.right = 360;
    for (preset = 0; preset < TKUI_THEME_PRESET_COUNT; ++preset)
    {
        for (mode = 0; mode < 2; ++mode)
        {
            CHECK(tkui_theme_resolve_preset(&theme,
                                            (tkui_theme_preset)preset,
                                            mode ? TKUI_THEME_MODE_DARK : TKUI_THEME_MODE_LIGHT,
                                            0) == TKUI_OK);
            for (state = 0; state < 4; ++state)
            {
                options.enabled = state != 1;
                options.high_contrast = state == 2;
                options.bounds.bottom = state == 3 ? 48 : 180;
                style.override_mask = state == 3 ? TKUI_STYLE_PADDING | TKUI_STYLE_TEXT : 0;
                style.padding = 28;
                style.text = 0x554433;
                CHECK(tkui_code_theme_init(&expected_palette, &theme, 0) == TKUI_OK);
                explicit_palette = expected_palette;
                explicit_palette.tokens[TKUI_CODE_TOKEN_KEYWORD].color = 0x67452a;
                options.palette = state == 3 ? &explicit_palette : NULL;
                entry.override_mask = TKUI_CODE_TOKEN_STYLE_COLOR;
                if (state == 0)
                {
                    entry.override_mask |=
                        TKUI_CODE_TOKEN_STYLE_BOLD | TKUI_CODE_TOKEN_STYLE_ITALIC;
                    expected_palette.tokens[TKUI_CODE_TOKEN_KEYWORD].bold = 0;
                    expected_palette.tokens[TKUI_CODE_TOKEN_KEYWORD].italic = 1;
                }
                expected_palette.tokens[TKUI_CODE_TOKEN_KEYWORD].color = entry.style.color;
                span.kind = entry.kind;
                options.token_styles = &entry;
                options.token_style_count = 1;
                CHECK(tkui_code_view_prepare(view, &options) == TKUI_OK);
                memset(full, 0, sizeof(full));
                image.pixels = full;
                image.clip.right = 360;
                image.clip.left = 0;
                CHECK(tkui_code_view_draw(view, &image) == TKUI_OK);
                /* The two partial redrawings must reproduce the same prepared image. */
                memset(partial, 0, sizeof(partial));
                image.pixels = partial;
                image.clip.right = 180;
                CHECK(tkui_code_view_draw(view, &image) == TKUI_OK);
                image.clip.left = 180;
                image.clip.right = 360;
                CHECK(tkui_code_view_draw(view, &image) == TKUI_OK);
                CHECK(memcmp(full, partial, sizeof(full)) == 0);
                span.kind = TKUI_CODE_TOKEN_KEYWORD;
                options.token_styles = NULL;
                options.token_style_count = 0;
                options.palette = &expected_palette;
                CHECK(tkui_code_view_prepare(view, &options) == TKUI_OK);
                memset(partial, 0, sizeof(partial));
                image.clip.left = 0;
                CHECK(tkui_code_view_draw(view, &image) == TKUI_OK);
                CHECK(memcmp(full, partial, sizeof(full)) == 0);
            }
        }
    }
    /* The unknown category stores text and uses PLAIN without indexing the subject array. */
    options.enabled = 1;
    options.high_contrast = 0;
    options.palette = NULL;
    span.kind = TKUI_CODE_TOKEN_CUSTOM_LAST;
    CHECK(tkui_code_view_prepare(view, &options) == TKUI_OK);
    memset(full, 0, sizeof(full));
    image.pixels = full;
    CHECK(tkui_code_view_draw(view, &image) == TKUI_OK);
    span.kind = TKUI_CODE_TOKEN_PLAIN;
    CHECK(tkui_code_view_prepare(view, &options) == TKUI_OK);
    memset(partial, 0, sizeof(partial));
    image.pixels = partial;
    CHECK(tkui_code_view_draw(view, &image) == TKUI_OK);
    CHECK(memcmp(full, partial, sizeof(full)) == 0);
    /* A user comment does not create a pair of brackets or an automatic wrap marker. */
    CHECK(tkui_code_document_set_text(document, "{ Ágjf }") == TKUI_OK);
    span.end = strlen("{ Ágjf }");
    span.kind = entry.kind;
    entry.fallback = TKUI_CODE_TOKEN_COMMENT;
    entry.override_mask = 0;
    options.token_styles = &entry;
    options.token_style_count = 1;
    CHECK(tkui_code_view_prepare(view, &options) == TKUI_OK);
    memset(full, 0, sizeof(full));
    image.pixels = full;
    CHECK(tkui_code_view_draw(view, &image) == TKUI_OK);
    span.kind = TKUI_CODE_TOKEN_COMMENT;
    options.token_styles = NULL;
    options.token_style_count = 0;
    CHECK(tkui_code_view_prepare(view, &options) == TKUI_OK);
    memset(partial, 0, sizeof(partial));
    image.pixels = partial;
    CHECK(tkui_code_view_draw(view, &image) == TKUI_OK);
    CHECK(memcmp(full, partial, sizeof(full)) == 0);
    entry.fallback = TKUI_CODE_TOKEN_CUSTOM_FIRST;
    options.token_styles = &entry;
    options.token_style_count = 1;
    CHECK(tkui_code_view_prepare(view, &options) == TKUI_ERROR_ARGUMENT);
    memset(full, 0, sizeof(full));
    image.pixels = full;
    CHECK(tkui_code_view_draw(view, &image) == TKUI_OK);
    CHECK(memcmp(full, partial, sizeof(full)) == 0);
    tkui_code_view_destroy(view);
    tkui_code_document_destroy(document);
}

/**
 * @brief Checks the general bracket search: insertion, boundaries, tokens, and full document.
 * @return Returns nothing; errors are logged via CHECK.
 */
static void test_bracket_matching(void)
{
    tkui_code_document *document = NULL;
    tkui_code_view_options options = { 0 };
    tkui_code_span span = { 2, 3, TKUI_CODE_TOKEN_STRING };
    tkui_code_token_style_entry custom = {
        TKUI_CODE_TOKEN_CUSTOM_FIRST, TKUI_CODE_TOKEN_COMMENT, 0, { 0, 0, 0 }
    };
    size_t pair[2], i;
    CHECK(tkui_code_document_create("(x [y] {z})", &document) == TKUI_OK);
    options.document = document;
    CHECK(tkui_code_view_match_bracket(&options, 0, 0, 11, SIZE_MAX, pair));
    CHECK(pair[0] == 0 && pair[1] == 10);
    CHECK(tkui_code_view_match_bracket(&options, 1, 0, 11, SIZE_MAX, pair));
    CHECK(pair[0] == 0 && pair[1] == 10);
    CHECK(tkui_code_view_match_bracket(&options, 11, 0, 11, SIZE_MAX, pair));
    CHECK(pair[0] == 10 && pair[1] == 0);
    CHECK(tkui_code_view_match_bracket(&options, 3, 0, 11, SIZE_MAX, pair));
    CHECK(pair[0] == 3 && pair[1] == 5);
    CHECK(!tkui_code_view_match_bracket(&options, 0, 0, 10, SIZE_MAX, pair));
    CHECK(pair[0] == SIZE_MAX && pair[1] == SIZE_MAX);
    CHECK(!tkui_code_view_match_bracket(&options, 0, 0, 11, 4, pair));
    CHECK(!tkui_code_view_match_bracket(&options, 0, 1, 11, SIZE_MAX, pair));
    CHECK(tkui_code_document_set_text(document, "( ) )") == TKUI_OK);
    options.spans = &span;
    options.span_count = 1;
    for (i = 0; i < 3; ++i)
    {
        /* A COMMENT-based user category protects parentheses in the same way as a built-in category. */
        span.kind = i == 0   ? TKUI_CODE_TOKEN_STRING
                    : i == 1 ? TKUI_CODE_TOKEN_COMMENT
                             : TKUI_CODE_TOKEN_CUSTOM_FIRST;
        options.token_styles = &custom;
        options.token_style_count = 1;
        CHECK(tkui_code_view_match_bracket(&options, 0, 0, 5, SIZE_MAX, pair));
        CHECK(pair[0] == 0 && pair[1] == 4);
        CHECK(!tkui_code_view_match_bracket(&options, 2, 0, 5, SIZE_MAX, pair));
        CHECK(tkui_code_view_match_bracket(&options, 4, 0, 5, SIZE_MAX, pair));
        CHECK(pair[0] == 4 && pair[1] == 0);
    }
    {
        char *text = tkui_alloc(70003);
        CHECK(text != NULL);
        if (text)
        {
            memset(text, 'x', 70002);
            text[0] = '(';
            text[70001] = ')';
            text[70002] = 0;
            CHECK(tkui_code_document_set_text(document, text) == TKUI_OK);
            options.span_count = 0;
            CHECK(!tkui_code_view_match_bracket(&options, 0, 0, 70002, 65536, pair));
            CHECK(tkui_code_view_match_bracket(&options, 0, 0, 70002, SIZE_MAX, pair));
            CHECK(pair[1] == 70001);
            CHECK(tkui_code_view_match_bracket(&options, 70002, 0, 70002, SIZE_MAX, pair));
            CHECK(pair[1] == 0);
            tkui_free(text);
        }
    }
    tkui_code_document_destroy(document);
}

/**
 * @brief Compares the pixels of the substitution cart in the compact editor and when cropping.
 * @param font Borrowed font with valid metrics, not NULL.
 * @param scale The device scale in physical pixels on the DIP.
 * @return Returns nothing; errors are logged via CHECK.
 */
static void test_overwrite_caret(tkui_text_font *font, float scale)
{
    tkui_code_document *doc = NULL;
    tkui_code_view *view = NULL;
    tkui_code_view_options options = { 0 };
    tkui_raster_surface image = { full, 360, 180, 360, { 0, 0, 360, 180 }, 0xff000000u };
    tkui_style style = { 0 };
    tkui_theme theme;
    int preset, mode, state;
    CHECK(tkui_code_document_create("Á\tgjf", &doc) == TKUI_OK);
    CHECK(tkui_code_view_create(&view) == TKUI_OK);
    style.override_mask = TKUI_STYLE_PADDING;
    style.padding = 20;
    options.document = doc;
    options.fonts[0] = font;
    options.theme = &theme;
    options.style = &style;
    options.scale = scale;
    options.tab_width = 4;
    options.focused = options.overwrite = 1;
    options.bounds = image.clip;
    options.bounds.bottom = (int)(26 * scale);
    for (preset = 0; preset < TKUI_THEME_PRESET_COUNT; ++preset)
    {
        for (mode = TKUI_THEME_MODE_LIGHT; mode <= TKUI_THEME_MODE_DARK; ++mode)
        {
            CHECK(tkui_theme_resolve_preset(
                      &theme, (tkui_theme_preset)preset, (tkui_theme_mode)mode, 0) == TKUI_OK);
            for (state = 0; state < 3; ++state)
            {
                tkui_core_rect anchor = { 0 }, next = { 0 };
                int x, y, changed = 0;
                options.enabled = state != 1;
                options.high_contrast = state == 2;
                CHECK(tkui_code_view_prepare(view, &options) == TKUI_OK);
                CHECK(tkui_code_view_anchor(view, 0, &anchor));
                CHECK(tkui_code_view_anchor(view, strlen("Á"), &next));
                memset(full, 0, sizeof(full));
                memset(partial, 0, sizeof(partial));
                image.clip = options.bounds;
                image.pixels = full;
                CHECK(tkui_code_view_draw(view, &image) == TKUI_OK);
                tkui_code_view_set_caret_visible(view, 0);
                image.pixels = partial;
                CHECK(tkui_code_view_draw(view, &image) == TKUI_OK);
                for (y = 0; y < options.bounds.bottom; ++y)
                {
                    for (x = 0; x < 360; ++x)
                    {
                        if (full[y * 360 + x] != partial[y * 360 + x])
                        {
                            CHECK(x >= anchor.left && x < next.left);
                            CHECK(y >= anchor.bottom - (int)scale && y < anchor.bottom);
                            ++changed;
                        }
                    }
                }
                CHECK(options.enabled ? changed > 1 : changed == 0);
                tkui_code_view_set_caret_visible(view, 1);
                image.clip = anchor;
                image.clip.right = next.left;
                CHECK(tkui_code_view_draw(view, &image) == TKUI_OK);
                CHECK(memcmp(full, partial, sizeof(full)) == 0);
            }
        }
    }
    tkui_code_view_destroy(view);
    tkui_code_document_destroy(doc);
}

/**
 * @brief Checks fonts, space markers, bracket search, highlighting and editor drawing.
 * @param argc The number of CRT arguments.
 * @param argv If argv[1] is present, specifies an alternative UTF-8 path to the font file.
 * @return 0 for success, 1 for error or memory leak.
 */
int main(int argc, char **argv)
{
#ifdef _WIN32
    const char *path = "C:/Windows/Fonts/segoeui.ttf";
    const char *bold_path = "C:/Windows/Fonts/segoeuib.ttf";
#else
    const char *path = "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf";
    const char *bold_path = "/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf";
#endif
    size_t baseline = tkui_test_live_allocations();
    int size;
    test_bracket_matching();
    if (argc > 1)
    {
        path = argv[1];
    }
    for (size = 14; size <= 28; size += 14)
    {
        tkui_text_font *font = NULL;
        CHECK(tkui_text_font_open(path, size, &font) == TKUI_TEXT_OK);
        if (font)
        {
            tkui_text_font *bold = NULL;
            CHECK(tkui_text_font_open(bold_path, size, &bold) == TKUI_TEXT_OK);
            if (bold)
            {
                test_custom_token_styles(font, bold);
                test_brackets(font, bold, "( ) Ágjf");
                test_brackets(font, bold, "[ ] Ágjf");
                test_brackets(font, bold, "{ } Ágjf");
                tkui_text_font_destroy(bold);
            }
            test_compact(font);
            test_overwrite_caret(font, (float)size / 14.0f);
            test_whitespace(font, size / 14);
            test_fold_buttons(font);
            test_selection(font);
            test_fragment_lookup(font);
            test_annotation_index(font, 0);
            test_annotation_index(font, 1);
            if (size == 14)
            {
                test_editor(font);
                test_long_line(font);
            }
            tkui_text_font_destroy(font);
        }
    }
    CHECK(tkui_test_live_allocations() == baseline);
    return failures ? 1 : 0;
}
