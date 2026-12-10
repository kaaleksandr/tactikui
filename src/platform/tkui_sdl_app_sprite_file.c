/** @file tkui_sdl_app_sprite_file.c @brief Reads versioned sprite maps and their atlases. */
#include "tkui_sdl_app_sprite_internal.h"
#include "../core/tkui_unicode_internal.h"
#include <tactik/core/tkui_file.h>
#include <limits.h>
#include <string.h>

/** @brief Size limit for a sprite map in encoded bytes. */
enum
{
    SPRITE_MAP_LIMIT = 1024 * 1024
};

/** @brief Borrowed half-open map, line or token without a required NUL terminator. */
typedef struct sprite_map_span
{
    const unsigned char *begin, *end;
} sprite_map_span;

/** @brief Names corresponding to the public widget kind values. */
static const char *const sprite_kind_names[] = { [TKUI_WINDOW] = "window",
                                                 [TKUI_COLUMN_LAYOUT] = "column_layout",
                                                 [TKUI_ROW_LAYOUT] = "row_layout",
                                                 [TKUI_LABEL] = "label",
                                                 [TKUI_BUTTON] = "button",
                                                 [TKUI_CHECKBOX] = "checkbox",
                                                 [TKUI_EDIT_LINE] = "edit_line",
                                                 [TKUI_SLIDER] = "slider",
                                                 [TKUI_PROGRESS_BAR] = "progress_bar",
                                                 [TKUI_SPACER] = "spacer",
                                                 [TKUI_RADIO_BUTTON] = "radio_button",
                                                 [TKUI_COMBO_BOX] = "combo_box",
                                                 [TKUI_PICTURE_BOX] = "picture_box",
                                                 [TKUI_GIF_ANIMATION] = "gif_animation",
                                                 [TKUI_BADGE] = "badge",
                                                 [TKUI_LIST_VIEW] = "list_view",
                                                 [TKUI_TREE_VIEW] = "tree_view",
                                                 [TKUI_PROGRESS_SPINNER] = "progress_spinner",
                                                 [TKUI_CALENDAR] = "calendar",
                                                 [TKUI_REPEAT_BUTTON] = "repeat_button",
                                                 [TKUI_HYPERLINK_BUTTON] = "hyperlink_button",
                                                 [TKUI_DROP_DOWN_BUTTON] = "drop_down_button",
                                                 [TKUI_SPLIT_BUTTON] = "split_button",
                                                 [TKUI_TOGGLE_SPLIT_BUTTON] = "toggle_split_button",
                                                 [TKUI_TOGGLE_BUTTON] = "toggle_button",
                                                 [TKUI_LIST_BOX] = "list_box",
                                                 [TKUI_RATING_CONTROL] = "rating_control",
                                                 [TKUI_TOGGLE_SWITCH] = "toggle_switch",
                                                 [TKUI_NUMBER_BOX] = "number_box",
                                                 [TKUI_TAB_VIEW] = "tab_view",
                                                 [TKUI_TAB_VIEW_ITEM] = "tab_view_item",
                                                 [TKUI_MENU_FLYOUT] = "menu_flyout",
                                                 [TKUI_MENU_BAR] = "menu_bar",
                                                 [TKUI_BREADCRUMB_BAR] = "breadcrumb_bar",
                                                 [TKUI_CALENDAR_DATE_PICKER] =
                                                     "calendar_date_picker",
                                                 [TKUI_DATE_PICKER] = "date_picker",
                                                 [TKUI_TIME_PICKER] = "time_picker",
                                                 [TKUI_SCROLL_VIEW] = "scroll_view",
                                                 [TKUI_GRID_LAYOUT] = "grid_layout",
                                                 [TKUI_FORM_LAYOUT] = "form_layout",
                                                 [TKUI_SPLITTER] = "splitter",
                                                 [TKUI_TOOL_BAR] = "tool_bar",
                                                 [TKUI_CODE_EDITOR] = "code_editor",
                                                 [TKUI_CHART] = "chart" };

/** @brief Names corresponding to the public sprite part values. */
static const char *const sprite_part_names[] = { [TKUI_SPRITE_BODY] = "body",
                                                 [TKUI_SPRITE_TRACK] = "track",
                                                 [TKUI_SPRITE_THUMB] = "thumb",
                                                 [TKUI_SPRITE_FILL] = "fill",
                                                 [TKUI_SPRITE_INDICATOR] = "indicator" };

/**
 * @brief Compares a nonterminated span to a literal.
 * @param span Borrowed map bytes, possibly empty.
 * @param literal NUL-terminated ASCII text, never NULL.
 * @return 1 for an exact match, otherwise 0.
 */
static int sprite_map_equals(sprite_map_span span, const char *literal)
{
    size_t length = (size_t)(span.end - span.begin);
    return length == strlen(literal) && memcmp(span.begin, literal, length) == 0;
}

/**
 * @brief Validates the file encoding, including text in comments.
 * @param bytes Borrowed map bytes after any leading BOM, possibly empty.
 * @return 1 for strict UTF-8 without embedded NULs, otherwise 0.
 */
static int sprite_map_utf8(sprite_map_span bytes)
{
    while (bytes.begin < bytes.end)
    {
        uint32_t scalar;
        size_t length =
            tkui_utf8_decode_scalar(bytes.begin, (size_t)(bytes.end - bytes.begin), &scalar);
        if (!length || !scalar)
        {
            return 0;
        }
        bytes.begin += length;
    }
    return 1;
}

/**
 * @brief Takes the next LF- or CRLF-terminated line, or the remaining final line.
 * @param file Borrowed mutable span of unconsumed file bytes, never NULL.
 * @return Line bytes with their terminator excluded; file advances to the following line.
 */
static sprite_map_span sprite_map_line(sprite_map_span *file)
{
    const unsigned char *newline = memchr(file->begin, '\n', (size_t)(file->end - file->begin));
    sprite_map_span line = { file->begin, newline ? newline : file->end };
    file->begin = newline ? newline + 1 : file->end;
    if (newline && line.end > line.begin && line.end[-1] == '\r')
    {
        --line.end;
    }
    return line;
}

/**
 * @brief Takes a space- or tab-delimited token and handles trailing comments.
 * @param line Borrowed mutable span of unconsumed line bytes, never NULL.
 * @return Token bytes, empty at the end of the line or before a comment.
 */
static sprite_map_span sprite_map_token(sprite_map_span *line)
{
    const unsigned char *start;
    while (line->begin < line->end && (*line->begin == ' ' || *line->begin == '\t'))
    {
        ++line->begin;
    }
    start = line->begin;
    while (line->begin < line->end && *line->begin != ' ' && *line->begin != '\t' &&
           *line->begin != '#')
    {
        ++line->begin;
    }
    return (sprite_map_span){ start, line->begin };
}

/**
 * @brief Finds the index of a named value.
 * @param token Borrowed token span, possibly empty.
 * @param names Borrowed table of ASCII literals; NULL entries are skipped.
 * @param count Number of entries in names, at most INT_MAX.
 * @return Zero-based table index or -1 for an unknown name.
 */
static int sprite_map_named(sprite_map_span token, const char *const *names, size_t count)
{
    size_t index;
    for (index = 0; index < count; ++index)
    {
        if (names[index] && sprite_map_equals(token, names[index]))
        {
            return (int)index;
        }
    }
    return -1;
}

/**
 * @brief Parses an ASCII unsigned decimal token into a signed integer range.
 * @param token Borrowed token span with no whitespace.
 * @param result Required output of the value in 0..INT_MAX; unchanged on failure.
 * @return 1 for a nonempty sequence of decimal digits in range, otherwise 0.
 */
static int sprite_map_integer(sprite_map_span token, int *result)
{
    int number = 0;
    if (token.begin == token.end)
    {
        return 0;
    }
    for (; token.begin < token.end; ++token.begin)
    {
        int digit = *token.begin - '0';
        if (digit < 0 || digit > 9 || number > (INT_MAX - digit) / 10)
        {
            return 0;
        }
        number = number * 10 + digit;
    }
    *result = number;
    return 1;
}

/**
 * @brief Parses normal or a plus-separated set of distinct state flags.
 * @param token Borrowed state token span, possibly empty.
 * @param result Required output of the flags; unchanged on failure.
 * @return 1 for recognized states without duplicate flag names, otherwise 0.
 */
static int sprite_map_state(sprite_map_span token, unsigned *result)
{
    static const char *const names[] = {
        "checked", "indeterminate", "disabled", "hover", "pressed"
    };
    static const unsigned flags[] = { TKUI_SPRITE_CHECKED,
                                      TKUI_SPRITE_INDETERMINATE,
                                      TKUI_SPRITE_DISABLED,
                                      TKUI_SPRITE_HOVER,
                                      TKUI_SPRITE_PRESSED };
    unsigned state = TKUI_SPRITE_NORMAL;
    if (!sprite_map_equals(token, "normal"))
    {
        for (;;)
        {
            const unsigned char *plus = memchr(token.begin, '+', (size_t)(token.end - token.begin));
            sprite_map_span part = { token.begin, plus ? plus : token.end };
            int index = sprite_map_named(part, names, sizeof(names) / sizeof(*names));
            if (index < 0 || (state & flags[index]))
            {
                return 0;
            }
            state |= flags[index];
            if (!plus)
            {
                break;
            }
            token.begin = plus + 1;
        }
    }
    *result = state;
    return 1;
}

/**
 * @brief Parses a widget, part, state, source bounds and nine-slice insets.
 * @param kind Borrowed widget name token already read at the beginning of the line.
 * @param line Borrowed remainder of the same line, possibly empty.
 * @param result Required output of the region; unchanged on failure.
 * @return 1 for a complete row without extra fields, otherwise 0.
 */
static int sprite_map_region(sprite_map_span kind, sprite_map_span line, tkui_sprite_region *result)
{
    tkui_sprite_region region;
    int *values[] = { &region.source.x,      &region.source.y, &region.source.width,
                      &region.source.height, &region.left,     &region.top,
                      &region.right,         &region.bottom };
    int widget = sprite_map_named(
        kind, sprite_kind_names, sizeof(sprite_kind_names) / sizeof(*sprite_kind_names));
    int part = sprite_map_named(sprite_map_token(&line),
                                sprite_part_names,
                                sizeof(sprite_part_names) / sizeof(*sprite_part_names));
    sprite_map_span extra;
    size_t index;
    if (widget < 0 || part < 0 || !sprite_map_state(sprite_map_token(&line), &region.state))
    {
        return 0;
    }
    region.kind = (tkui_widget_kind)widget;
    region.part = (tkui_sprite_part)part;
    for (index = 0; index < sizeof(values) / sizeof(*values); ++index)
    {
        if (!sprite_map_integer(sprite_map_token(&line), values[index]))
        {
            return 0;
        }
    }
    extra = sprite_map_token(&line);
    if (extra.begin != extra.end)
    {
        return 0;
    }
    *result = region;
    return 1;
}

/**
 * @brief Parses version 1 map settings and rows into an optional region array.
 * @param file Borrowed map bytes, after optional UTF-8 BOM, never NULL.
 * @param regions Borrowed region array with space for every row, or NULL to count them.
 * @param count Required output of the nonzero region count; unchanged on failure.
 * @param dpi Required output of the atlas DPI; unchanged on failure.
 * @return 1 for valid syntax with at least one row, otherwise 0.
 */
static int sprite_map_parse(sprite_map_span file,
                            tkui_sprite_region *regions,
                            size_t *count,
                            int *dpi)
{
    size_t used = 0;
    int density = 0;
    if (!sprite_map_equals(sprite_map_line(&file), "TactikUI Sprites 1"))
    {
        return 0;
    }
    while (file.begin < file.end)
    {
        sprite_map_span line = sprite_map_line(&file);
        sprite_map_span first = sprite_map_token(&line);
        tkui_sprite_region region;
        if (first.begin == first.end)
        {
            continue;
        }
        if (sprite_map_equals(first, "dpi"))
        {
            sprite_map_span extra;
            if (density || !sprite_map_integer(sprite_map_token(&line), &density) || !density)
            {
                return 0;
            }
            extra = sprite_map_token(&line);
            if (extra.begin != extra.end)
            {
                return 0;
            }
            continue;
        }
        if (!sprite_map_region(first, line, &region))
        {
            return 0;
        }
        if (regions)
        {
            regions[used] = region;
        }
        ++used;
    }
    if (!used)
    {
        return 0;
    }
    *count = used;
    *dpi = density ? density : 96;
    return 1;
}

/**
 * @brief Validates the map and allocates its exact-size region table.
 * @param data Borrowed complete map bytes, never NULL.
 * @param size Number of map bytes, as limited by SPRITE_MAP_LIMIT.
 * @param theme Borrowed configuration output, updated on success.
 * @param regions Required ownership output for the region table, unchanged on failure.
 * @return TKUI_OK, TKUI_ERROR_FORMAT, or TKUI_ERROR_MEMORY.
 */
static tkui_status sprite_map_read(const unsigned char *data,
                                   size_t size,
                                   tkui_sprite_theme *theme,
                                   tkui_sprite_region **regions)
{
    static const unsigned char bom[] = { 0xef, 0xbb, 0xbf };
    sprite_map_span bytes = { data, data + size };
    tkui_sprite_region *table;
    size_t count;
    int dpi;
    if (size >= sizeof(bom) && memcmp(data, bom, sizeof(bom)) == 0)
    {
        bytes.begin += sizeof(bom);
    }
    if (!sprite_map_utf8(bytes) || !sprite_map_parse(bytes, NULL, &count, &dpi))
    {
        return TKUI_ERROR_FORMAT;
    }

    /* Each region consumes its own input line, so the file limit also bounds this allocation. */
    table = (tkui_sprite_region *)tkui_alloc(count * sizeof(*table));
    if (!table)
    {
        return TKUI_ERROR_MEMORY;
    }
    if (!sprite_map_parse(bytes, table, &count, &dpi))
    {
        tkui_free(table);
        return TKUI_ERROR_FORMAT;
    }
    theme->regions = table;
    theme->region_count = count;
    theme->atlas_dpi = dpi;
    *regions = table;
    return TKUI_OK;
}

/**
 * @brief Reads an atlas and a version 1 sprite map, then installs the theme atomically.
 * @param app Borrowed validated application of the current UI thread, never NULL.
 * @param atlas_path Borrowed nonempty UTF-8 path to encoded image bytes.
 * @param map_path Borrowed nonempty UTF-8 path to a sprite map no larger than 1 MiB.
 * @return TKUI_OK or an argument, I/O, format, unsupported image, allocation, or platform error.
 */
tkui_status tkui_sdl_app_sprite_load(tkui_app *app, const char *atlas_path, const char *map_path)
{
    unsigned char *map = NULL, *atlas = NULL;
    tkui_sprite_region *regions = NULL;
    tkui_sprite_theme theme = { 0 };
    size_t length;
    tkui_status status;
    if (!atlas_path || !*atlas_path || !map_path || !*map_path)
    {
        return TKUI_ERROR_ARGUMENT;
    }

    status = tkui_core_read_file_utf8(map_path, SPRITE_MAP_LIMIT, &map, &length);
    if (status == TKUI_OK)
    {
        status = sprite_map_read(map, length, &theme, &regions);
        tkui_free(map);
    }
    if (status == TKUI_OK)
    {
        status = tkui_core_read_file_utf8(atlas_path, INT_MAX, &atlas, &theme.atlas_size);
    }
    if (status == TKUI_OK)
    {
        theme.atlas = atlas;
        status = tkui_app_set_sprite_theme(app, &theme);
        if (status == TKUI_ERROR_ARGUMENT)
        {
            /* Duplicate keys and invalid geometry are format errors when they come from a file. */
            status = TKUI_ERROR_FORMAT;
        }
    }
    tkui_free(atlas);
    tkui_free(regions);
    return status;
}
